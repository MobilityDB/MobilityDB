/*****************************************************************************
 *
 * This MobilityDB code is provided under The PostgreSQL License.
 * Copyright (c) 2016-2026, Université libre de Bruxelles and MobilityDB
 * contributors
 *
 * MobilityDB includes portions of PostGIS version 3 source code released
 * under the GNU General Public License (GPLv2 or later).
 * Copyright (c) 2001-2026, PostGIS contributors
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose, without fee, and without a written
 * agreement is hereby granted, provided that the above copyright notice and
 * this paragraph and the following two paragraphs appear in all copies.
 *
 * IN NO EVENT SHALL UNIVERSITE LIBRE DE BRUXELLES BE LIABLE TO ANY PARTY FOR
 * DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES, INCLUDING
 * LOST PROFITS, ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION,
 * EVEN IF UNIVERSITE LIBRE DE BRUXELLES HAS BEEN ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 *
 * UNIVERSITE LIBRE DE BRUXELLES SPECIFICALLY DISCLAIMS ANY WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY
 * AND FITNESS FOR A PARTICULAR PURPOSE. THE SOFTWARE PROVIDED HEREUNDER IS ON
 * AN "AS IS" BASIS, AND UNIVERSITE LIBRE DE BRUXELLES HAS NO OBLIGATIONS TO
 * PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
 *
 *****************************************************************************/

/**
 * @file
 * @brief Basic functions for static pose objects
 */

/* C */
#include <math.h>
#include <float.h>
#include <limits.h>
/* Postgres */
#include <postgres.h>
#include <pgtypes.h>
#include <varatt.h>
#include <common/hashfn.h>
#include <utils/float.h>
/* MEOS */
#include <meos.h>
#include <meos_pose.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/tsequence.h"
#include "temporal/type_inout.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/geo_dyadic.h"
#include "geo/meos_transform.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial.h"
#include "geo/tspatial_parser.h"
#include "pose/pose.h"

/** Buffer size for input and output of pose values */
#define MAXPOSELEN    256

/*****************************************************************************
 * Validity functions
 *****************************************************************************/

/**
 * @brief Ensure the validity of a pose and a geometry/geography
 */
bool
ensure_valid_pose_geo(const Pose *pose, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, false); VALIDATE_NOT_NULL(gs, false); 
  if (! ensure_same_srid(pose_srid(pose), gserialized_get_srid(gs)))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a pose and a spatiotemporal box
 */
bool
ensure_valid_pose_stbox(const Pose *pose, const STBox *box)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, false); VALIDATE_NOT_NULL(box, false);
  if (! ensure_has_X(T_STBOX, box->flags) ||
      ! ensure_same_srid(pose_srid(pose), box->srid))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of two circular poses
 */
bool
ensure_valid_pose_pose(const Pose *pose1, const Pose *pose2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose1, false); VALIDATE_NOT_NULL(pose2, false); 
  if (! ensure_same_srid(pose_srid(pose1), pose_srid(pose2)))
    return false;
  /* The dimension is stated as the SRID is: a rejection carries its reason,
   * so that a caller reads why the two poses do not go together rather than
   * only that they do not */
  if (MEOS_FLAGS_GET_Z(pose1->flags) != MEOS_FLAGS_GET_Z(pose2->flags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Operation on mixed 2D/3D dimensions");
    return false;
  }
  return true;
}

/**
 * @brief Return true if a set and a pose are valid for set operations
 * @param[in] s Set
 * @param[in] pose Value
 */
bool
ensure_valid_poseset_pose(const Set *s, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_POSESET(s, false); VALIDATE_NOT_NULL(pose, false);
  if (! ensure_same_srid(spatialset_srid(s), pose_srid(pose)) ||
      MEOS_FLAGS_GET_Z(pose->flags) != MEOS_FLAGS_GET_Z(s->flags))
    return false;
  return true;
}

/*****************************************************************************
 * Composition of two poses
 *
 * A pose names a frame, so composing two of them carries the inner one into
 * the frame of the outer. A pose chain is the fold of this operation over its
 * links, so the two share one definition, which lives here because the chain
 * is built on the pose and not the other way round.
 *****************************************************************************/

/** Semi-major axis of the WGS-84 ellipsoid, in metres */
#define WGS84_A       6378137.0
/** Flattening of the WGS-84 ellipsoid */
#define WGS84_F       (1.0 / 298.257223563)

/**
 * @brief Rotate a vector by a unit quaternion
 * @details Applies v' = v + 2 u x (u x v + w v), where (w, u) is the
 * quaternion, which is the rotation written without forming the matrix
 */
void
quaternion_rotate_vector(double W, double X, double Y, double Z,
  double vx, double vy, double vz, double *ox, double *oy, double *oz)
{
  /* t = u x v + w v */
  double tx = Y * vz - Z * vy + W * vx;
  double ty = Z * vx - X * vz + W * vy;
  double tz = X * vy - Y * vx + W * vz;
  /* v' = v + 2 u x t */
  *ox = vx + 2.0 * (Y * tz - Z * ty);
  *oy = vy + 2.0 * (Z * tx - X * tz);
  *oz = vz + 2.0 * (X * ty - Y * tx);
}

/**
 * @brief Convert a geographic position into geocentric Cartesian coordinates
 * @details The ellipsoid is an argument; #geopose_geodetic_to_ecef is the
 * WGS-84 form that the GeoPose reader keeps
 * @param[in] s Ellipsoid
 * @param[in] lon,lat Longitude and latitude in degrees
 * @param[in] h Height above the ellipsoid in metres
 * @param[out] X,Y,Z Geocentric coordinates in metres
 */
void
geodetic_to_ecef(const SPHEROID *s, double lon, double lat, double h,
  double *X, double *Y, double *Z)
{
  double lam = lon * (M_PI / 180.0), phi = lat * (M_PI / 180.0);
  double sphi = sin(phi), cphi = cos(phi);
  double N = prime_vertical_radius(s->a, s->e_sq, sphi);
  *X = (N + h) * cphi * cos(lam);
  *Y = (N + h) * cphi * sin(lam);
  *Z = (N * (1.0 - s->e_sq) + h) * sphi;
}

/**
 * @brief Convert geocentric Cartesian coordinates into a geographic position
 * @details Uses Bowring's formula, whose one pass is exact to well below a
 * micrometre for any point at terrestrial altitude. The ellipsoid is an
 * argument; #geopose_ecef_to_geodetic is the WGS-84 form that the GeoPose
 * reader keeps
 * @param[in] s Ellipsoid
 * @param[in] X,Y,Z Geocentric coordinates in metres
 * @param[out] lon,lat Longitude and latitude in degrees
 * @param[out] h Height above the ellipsoid in metres
 */
void
ecef_to_geodetic(const SPHEROID *s, double X, double Y, double Z,
  double *lon, double *lat, double *h)
{
  double a = s->a, b = s->b, e2 = s->e_sq;
  double p = hypot(X, Y);
  double lam = atan2(Y, X);
  double phi;
  if (p < DBL_EPSILON * a)
    /* On the polar axis, where the parametric latitude is undefined */
    phi = (Z >= 0.0) ? M_PI_2 : -M_PI_2;
  else
  {
    double theta = atan2(Z * a, p * b);
    double st = sin(theta), ct = cos(theta);
    double ep2 = e2 / (1.0 - e2);
    phi = atan2(Z + ep2 * b * st * st * st, p - e2 * a * ct * ct * ct);
  }
  double sphi = sin(phi), cphi = cos(phi);
  double N = prime_vertical_radius(a, e2, sphi);
  /* Near the poles the height is read along the axis, since p / cos(phi)
   * loses all of its precision there */
  *h = (fabs(cphi) > 0.1) ? p / cphi - N : Z / sphi - N * (1.0 - e2);
  *lon = lam * (180.0 / M_PI);
  *lat = phi * (180.0 / M_PI);
}

/**
 * @brief Compose a parent pose with a child pose expressed in the parent's
 * frame, writing the result in the frame of the parent
 * @details This is the rigid composition every frame relationship rests on:
 * a chain folds it from the outside in, and #pose_compose() answers it for
 * two poses.
 * @param[in] parent Values of the parent link, already composed
 * @param[in] child Values of the child link
 * @param[in] hasz True when the chain is three-dimensional
 * @param[in] geodetic True when the outer frame of the chain is geographic
 * @param[out] result Values of the composed link
 * @details In a projected frame the composition is the ordinary rigid one,
 * the child's translation rotated by the parent's orientation and added to
 * the parent's position. In a geographic frame the parent's position is in
 * degrees while the child's translation is in metres along the local
 * East-North-Up axes, so the sum is taken in geocentric coordinates, which
 * is exact and needs no projection.
 */
void
pose_compose_values(const double *parent, const double *child, bool hasz,
  bool geodetic, double *result)
{
  /* A geographic chain is composed on the WGS-84 ellipsoid */
  SPHEROID wgs84;
  spheroid_init(&wgs84, WGS84_A, WGS84_A * (1.0 - WGS84_F));
  if (! hasz)
  {
    /* The orientation of a two-dimensional pose is one angle about the
     * vertical, so the rotation of the child's translation is planar */
    double th = parent[2], s = sin(th), c = cos(th);
    double dx = c * child[0] - s * child[1];
    double dy = s * child[0] + c * child[1];
    double theta = th + child[2];
    /* Wrap into the (-pi, pi] interval the constructor accepts */
    theta = fmod(theta + M_PI, 2.0 * M_PI);
    if (theta <= 0.0)
      theta += 2.0 * M_PI;
    theta -= M_PI;
    if (! geodetic)
    {
      result[0] = parent[0] + dx;
      result[1] = parent[1] + dy;
    }
    else
    {
      /* The offset lies in the tangent plane at the parent, on the
       * ellipsoid surface */
      double Rw, Rx, Ry, Rz, ex, ey, ez, px, py, pz, dummy;
      geodetic_to_ecef(&wgs84, parent[0], parent[1], 0.0, &px, &py, &pz);
      pose_enu_to_ecef_quaternion(parent[1] * (M_PI / 180.0),
        parent[0] * (M_PI / 180.0), &Rw, &Rx, &Ry, &Rz);
      quaternion_rotate_vector(Rw, Rx, Ry, Rz, dx, dy, 0.0, &ex, &ey, &ez);
      ecef_to_geodetic(&wgs84, px + ex, py + ey, pz + ez, &result[0],
        &result[1], &dummy);
    }
    result[2] = theta;
    return;
  }

  /* The body-to-parent rotation of the child, seen from the frame of the
   * chain, is the parent's rotation followed by the child's */
  double qw, qx, qy, qz;
  pose_quaternion_mul(parent[3], parent[4], parent[5], parent[6],
    child[3], child[4], child[5], child[6], &qw, &qx, &qy, &qz);
  /* The child's translation is given in the axes of the parent's body */
  double dx, dy, dz;
  quaternion_rotate_vector(parent[3], parent[4], parent[5], parent[6],
    child[0], child[1], child[2], &dx, &dy, &dz);

  if (! geodetic)
  {
    result[0] = parent[0] + dx;
    result[1] = parent[1] + dy;
    result[2] = parent[2] + dz;
  }
  else
  {
    /* The parent's orientation is referred to the East-North-Up basis at
     * the parent's position, so the offset is an ENU vector there. Add it
     * in geocentric coordinates, then read the position back */
    double Rw, Rx, Ry, Rz, ex, ey, ez, px, py, pz;
    geodetic_to_ecef(&wgs84, parent[0], parent[1], parent[2], &px, &py, &pz);
    pose_enu_to_ecef_quaternion(parent[1] * (M_PI / 180.0),
      parent[0] * (M_PI / 180.0), &Rw, &Rx, &Ry, &Rz);
    quaternion_rotate_vector(Rw, Rx, Ry, Rz, dx, dy, dz, &ex, &ey, &ez);
    ecef_to_geodetic(&wgs84, px + ex, py + ey, pz + ez, &result[0],
      &result[1], &result[2]);
    /* The ENU basis has turned between the two positions, so the rotation
     * is re-expressed against the basis at the position it now has */
    double Sw, Sx, Sy, Sz, aw, ax, ay, az;
    pose_enu_to_ecef_quaternion(result[1] * (M_PI / 180.0),
      result[0] * (M_PI / 180.0), &Sw, &Sx, &Sy, &Sz);
    /* Take the rotation to the geocentric basis, then back to the new one */
    pose_quaternion_mul(Rw, Rx, Ry, Rz, qw, qx, qy, qz, &aw, &ax, &ay, &az);
    pose_quaternion_mul(Sw, -Sx, -Sy, -Sz, aw, ax, ay, az, &qw, &qx, &qy, &qz);
  }
  result[3] = qw;
  result[4] = qx;
  result[5] = qy;
  result[6] = qz;
}

/*****************************************************************************
 * Interpolation function
 *****************************************************************************/

/* The dot product of the quaternions of a 3D pose segment above which
 * #posesegm_interpolate interpolates them linearly and normalizes (NLERP),
 * and below which spherically (SLERP) */
#define POSE_NLERP_DOT 0.9995

/**
 * @brief Return the dot product of the quaternions of a 3D pose segment, the
 * second brought to the hemisphere of the first, and set in @p sign the sign
 * that brings it there
 * @details The one evaluation of the dot product that #posesegm_interpolate
 * and the 3D locate (#posesegm_locate) read, so that the curve the locate
 * follows is the one the interpolation takes, NLERP above #POSE_NLERP_DOT,
 * SLERP below, and the angle between two poses (#pose_angular_distance) and
 * the travel of a rigid geometry read too
 * @param[in] q1,q2 The quaternions (W, X, Y, Z)
 * @param[out] sign 1, or -1 where the dot product is negative
 */
double
pose3d_quaternion_dot(const double *q1, const double *q2, double *sign)
{
  double dot = q1[0] * q2[0] + q1[1] * q2[1] + q1[2] * q2[2] + q1[3] * q2[3];
  *sign = 1.0;
  if (dot < 0.0)
  {
    *sign = -1.0;
    dot = -dot;
  }
  return dot;
}

/**
 * @brief Return true if a segment between two poses with Z translates
 * @details A pose with Z holds its orientation in a quaternion, the data after
 * its position, and the segment translates where the two quaternions are
 * equal or opposite, one rotation
 */
bool
pose3d_segment_translates(const Pose *pose1, const Pose *pose2)
{
  const double *q1 = &pose1->data[3], *q2 = &pose2->data[3];
  bool same = true, opposite = true;
  for (int k = 0; k < 4; k++)
  {
    same &= q1[k] == q2[k];
    opposite &= q1[k] == -q2[k];
  }
  return same || opposite;
}

/**
 * @brief Return the pose value interpolated from the two poses and a ratio
 * @param[in] start,end Poses
 * @param[in] ratio Value in [0,1] representing the duration of the
 * timestamps associated to `p1` and `p2` divided by the duration
 * of the timestamps associated to `p1` and `p3`
 */
Pose *
posesegm_interpolate(const Pose *start, const Pose *end, double ratio)
{
  if (! ensure_valid_pose_pose(start, end))
    return NULL; 
  Pose *result;
  if (! MEOS_FLAGS_GET_Z(start->flags))
  {
    /* The position is interpolated as #interpolate_point4d interpolates a
     * point, which keeps a coordinate that does not change exact */
    double x = start->data[0] + (end->data[0] - start->data[0]) * ratio;
    double y = start->data[1] + (end->data[1] - start->data[1]) * ratio;
    double theta;
    double theta_delta = end->data[2] - start->data[2];
    /* The pose turns where its two angles differ, however little, as
     * #posesegm_locate reads it: the difference of two distinct doubles is
     * never 0. If fabs(theta_delta) == M_PI: Always turn counter-clockwise */
    if (theta_delta == 0.0)
      theta = start->data[2];
    else if (theta_delta > 0 && fabs(theta_delta) <= M_PI)
      theta = start->data[2] + theta_delta * ratio;
    else if (theta_delta > 0 && fabs(theta_delta) > M_PI)
      theta = end->data[2] + (2 * M_PI - theta_delta) * (1 - ratio);
    else if (theta_delta < 0 && fabs(theta_delta) < M_PI)
      theta = start->data[2] + theta_delta * ratio;
    else /* (theta_delta < 0 && fabs(theta_delta) >= M_PI) */
      theta = start->data[2] + (2 * M_PI + theta_delta) * ratio;
    if (theta > M_PI)
      theta = theta - 2 * M_PI;
    result = pose_make_2d(x, y, theta, MEOS_FLAGS_GET_GEODETIC(start->flags),
      pose_srid(start));
  }
  else
  {
    double x = start->data[0] + (end->data[0] - start->data[0]) * ratio;
    double y = start->data[1] + (end->data[1] - start->data[1]) * ratio;
    double z = start->data[2] + (end->data[2] - start->data[2]) * ratio;
    double W, W1 = start->data[3], W2 = end->data[3];
    double X, X1 = start->data[4], X2 = end->data[4];
    double Y, Y1 = start->data[5], Y2 = end->data[5];
    double Z, Z1 = start->data[6], Z2 = end->data[6];
    double sign;
    double dot = pose3d_quaternion_dot(start->data + 3, end->data + 3, &sign);
    W2 *= sign;
    X2 *= sign;
    Y2 *= sign;
    Z2 *= sign;
    if (dot > POSE_NLERP_DOT)
    {
      W = W1 + (W2 - W1) * ratio;
      X = X1 + (X2 - X1) * ratio;
      Y = Y1 + (Y2 - Y1) * ratio;
      Z = Z1 + (Z2 - Z1) * ratio;
    }
    else
    {
      double theta_0 = acos(dot);
      double theta = theta_0 * ratio;
      double sin_theta = sin(theta);
      double sin_theta_0 = sin(theta_0);
      double s1 = cos(theta) - dot * sin_theta / sin_theta_0;
      double s2 = sin_theta / sin_theta_0;
      W = W1 * s1 + W2 * s2;
      X = X1 * s1 + X2 * s2;
      Y = Y1 * s1 + Y2 * s2;
      Z = Z1 * s1 + Z2 * s2;
    }
    /* Normalise back to unit norm to absorb the floating-point drift the
     * SLERP / LERP step introduces. Divide by sqrt(|q|^2) — the previous
     * code divided by |q|^2 itself, which is a no-op on an exact unit
     * quaternion and over-corrects by ~2x on small drift, and so failed
     * to keep |q| = 1 over long compositions. */
    double norm = sqrt(W * W + X * X + Y * Y + Z * Z);
    W /= norm;
    X /= norm;
    Y /= norm;
    Z /= norm;
    result = pose_make_3d(x, y, z, W, X, Y, Z,
      MEOS_FLAGS_GET_GEODETIC(start->flags), pose_srid(start));
  }
  return result;
}

/* The numerator `v + kn T - v0` and the denominator `v1 + kd T - v0` of a
 * #PoseRatio, `T = 2 M_PI`, exactly */
static void
pose_ratio_wide(DyadicWideArena *ar, const PoseRatio *r, const DyadicWide **num,
  const DyadicWide **den)
{
  const double turn = 2.0 * M_PI;
  const DyadicWide *n = dyadic_wide_add_double(ar,
    dyadic_wide_of_double(ar, r->v), r->v0, -1);
  const DyadicWide *d = dyadic_wide_add_double(ar,
    dyadic_wide_of_double(ar, r->v1), r->v0, -1);
  if (r->kn)
    n = dyadic_wide_add_double(ar, n, turn, r->kn);
  if (r->kd)
    d = dyadic_wide_add_double(ar, d, turn, r->kd);
  *num = n;
  *den = d;
  return;
}

/* The ratio of a #PoseRatio as a #WideFrac, its denominator not zero and
 * made positive */
static WideFrac
pose_ratio_frac(DyadicWideArena *ar, const PoseRatio *r)
{
  const DyadicWide *n, *d;
  pose_ratio_wide(ar, r, &n, &d);
  WideFrac f = {n, d};
  if (d->sign < 0)
  {
    f.p = dyadic_wide_signed(ar, n, -1);
    f.q = dyadic_wide_signed(ar, d, -1);
  }
  return f;
}

/**
 * @brief Return -1, 0 or 1 as the ratio of a #PoseRatio is below, equal to or
 * above that of another, exactly (#wide_frac_cmp), their denominators not
 * zero
 */
int
pose_ratio_cmp(const PoseRatio *a, const PoseRatio *b)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  WideFrac fa = pose_ratio_frac(ar, a), fb = pose_ratio_frac(ar, b);
  int s = wide_frac_cmp(ar, &fa, &fb);
  dyadic_wide_arena_free(ar);
  return s;
}

/* Whether the ratio of a #PoseRatio lies strictly inside (0, 1), exactly
 * (#wide_frac_cmp), its denominator not zero */
static bool
pose_ratio_inside(const PoseRatio *r)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  WideFrac f = pose_ratio_frac(ar, r);
  const DyadicWide *one = dyadic_wide_of_double(ar, 1.0);
  WideFrac zero = {dyadic_wide_of_double(ar, 0.0), one}, unit = {one, one};
  bool in = wide_frac_cmp(ar, &f, &zero) > 0 &&
    wide_frac_cmp(ar, &f, &unit) < 0;
  dyadic_wide_arena_free(ar);
  return in;
}

/**
 * @brief Return true where the position of a pose lies on the segment of two
 * others as a point does, exactly (#pointsegm_meet_coord), setting in @p pos
 * the coordinate its ratio is read on and in @p moves whether the segment
 * moves; a segment at rest holds only its own position
 * @details The one position step of the 2D and the 3D locate: a locate is a
 * meeting with the segment standing still at the value
 */
static bool
pose_position_locate(const double *p0, const double *p1, const double *p,
  int ndims, PoseRatio *pos, bool *moves)
{
  *pos = (PoseRatio) {0.0, 0.0, 0.0, 0, 0};
  *moves = false;
  for (int i = 0; i < ndims; i++)
    *moves |= p0[i] != p1[i];
  if (*moves)
  {
    int k = pointsegm_meet_coord(p0, p1, p, p, ndims);
    if (k < 0)
      return false;
    pos->v0 = p0[k];
    pos->v1 = p1[k];
    pos->v = p[k];
    return true;
  }
  for (int i = 0; i < ndims; i++)
    if (p[i] != p0[i])
      return false;
  return true;
}

/**
 * @brief Return true where a 2D pose lies strictly inside a 2D pose segment,
 * decided exactly, setting in @p ratio the ratio it lies at
 * @details The segment moves the position along the line through its two
 * ends and the angle along the shortest turn, the whole turn `T = 2 M_PI` as
 * #posesegm_interpolate turns it: with `D = a1 - a0` exactly, the step is `D`
 * where `0 < D <= M_PI` or `-M_PI < D < 0`, `D - T` where `D > M_PI` and
 * `D + T` where `D <= -M_PI`. The position is located as a point is
 * (#pointsegm_meet_coord), strictly inside the segment, and the angle of the
 * pose, read as it is or a whole turn more or less (#PoseRatio), lies at the
 * ratio of the position, compared exactly (#pose_ratio_cmp), or strictly
 * inside (0, 1) where the position stands still. Every term is a sum of
 * doubles, held exactly, so no rounded difference or constant decides it,
 * and a pose that rounding puts off the segment is not on it, as a point is
 * not
 * @param[in] start,end The 2D poses of the segment
 * @param[in] value The 2D pose to locate
 * @param[out] ratio The ratio of a coordinate that moves
 */
bool
pose2dsegm_ratio(const Pose *start, const Pose *end, const Pose *value,
  PoseRatio *ratio)
{
  /* The position is located as a point is (#pose_position_locate) */
  const double *p0 = start->data, *p1 = end->data, *p = value->data;
  PoseRatio pos;
  bool moves;
  if (! pose_position_locate(p0, p1, p, 2, &pos, &moves))
    return false;
  /* An angle that does not turn is the value's, at the ratio of the
   * position */
  if (p0[2] == p1[2])
  {
    if (p[2] != p0[2] || ! moves)
      return false;
    *ratio = pos;
    return true;
  }
  /* The whole turns of the angle's step, `D = a1 - a0` against M_PI: the
   * double nearest D is above or below M_PI only where D is, rounding being
   * monotone, so D is read exactly only where that double is +-M_PI */
  int kd = 0;
  double dd = p1[2] - p0[2];
  if (dd > M_PI)
    kd = -1;
  else if (dd < -M_PI)
    kd = 1;
  else if (dd == M_PI || dd == -M_PI)
  {
    DyadicWideArena arena, *ar = &arena;
    dyadic_wide_arena_init(ar);
    const DyadicWide *d = dyadic_wide_add_double(ar,
      dyadic_wide_of_double(ar, p1[2]), p0[2], -1);
    if (dyadic_wide_add_double(ar, d, M_PI, -1)->sign > 0)
      kd = -1;
    else if (dyadic_wide_add_double(ar, d, M_PI, 1)->sign <= 0)
      kd = 1;
    dyadic_wide_arena_free(ar);
  }
  PoseRatio ang = {p0[2], p1[2], p[2], kd, 0};
  /* A step taking no whole turn keeps the angles in (-M_PI, M_PI], so the
   * value's angle is read as it is: it lies strictly between the two where
   * the position stands still, and at the ratio of the position where the
   * three poses are collinear in the coordinate that moves and the angle
   * (#cross_product_sign), the position lying strictly inside */
  if (kd == 0)
  {
    bool on = moves ?
      cross_product_sign(pos.v, p[2], pos.v0, p0[2], pos.v, p[2], pos.v1,
        p1[2]) == 0 :
      (p0[2] < p[2] && p[2] < p1[2]) || (p1[2] < p[2] && p[2] < p0[2]);
    if (on)
      *ratio = ang;
    return on;
  }
  /* A step across the turn: the value's angle read as it is or a whole turn
   * off, the ratios compared exactly (#pose_ratio_cmp) */
  const int kns[3] = {0, 1, -1};
  for (int j = 0; j < 3; j++)
  {
    ang.kn = kns[j];
    if (moves ? pose_ratio_cmp(&pos, &ang) == 0 : pose_ratio_inside(&ang))
    {
      *ratio = ang;
      return true;
    }
  }
  return false;
}

/* The ratio a #PoseRatio states, as a long double */
long double
pose_ratio_value(const PoseRatio *r)
{
  const long double turn = 2.0L * (long double) M_PI;
  long double num = (long double) r->v - (long double) r->v0 + r->kn * turn;
  long double den = (long double) r->v1 - (long double) r->v0 + r->kd * turn;
  return num / den;
}

/*****************************************************************************
 * The exact SLERP parameter of a 3D pose
 *
 * On the SLERP side of a 3D pose segment, #posesegm_interpolate turns from
 * q1 by t theta0, theta0 = acos(d) for the dot product d it computes, a double
 * in [0, 0.9995], so the quaternion a q1 + b q2, a and b positive, lies at the
 * parameter t where phi = t theta0, phi = atan2(b s, a + b d), s = sqrt(1 -
 * d^2). Whether that t is the ratio p / q of the position, in lowest terms, is
 * decided exactly in the imaginary quadratic field F = Q(sqrt(D)), D = d^2 -
 * 1, where sqrt(D) is i s: z = d + sqrt(D) = e^(i theta0) and
 * w^2 = (X + b sqrt(D)) / (X - b sqrt(D)) = e^(2 i phi), X = a + b d, are
 * numbers of F, and q phi = p theta0 holds where (w^2)^q = (z^2)^p, that is
 * (X + b sqrt(D))^q = (z^2)^p (X - b sqrt(D))^q, and |q phi - p theta0| < 90
 * degrees, which certified bounds on the two angles tell.
 *
 * The denominator q is bounded where z is not a root of unity. With
 * gcd(p, q) = 1 and a p + b' q = 1, u = (w^2)^a (z^2)^b' is a number of F with
 * u^q = z^2, so the absolute heights satisfy h(z^2) = q h(u). The minimal
 * polynomial of z is 2^(k-1) x^2 - m x + 2^(k-1) for d = m / 2^k, m odd, and
 * both its roots lie on the unit circle, so h(z) = (k - 1) log 2 / 2. A number
 * u of F on the unit circle that is not a root of unity is not an algebraic
 * integer (Kronecker's theorem: an algebraic integer all of whose conjugates
 * lie on the unit circle is a root of unity), so its minimal polynomial has a
 * leading coefficient of at least 2 and h(u) >= log 2 / 2. Hence
 * q <= 2 (k - 1): a ratio of the position with a larger denominator is not
 * the parameter of the rotation. By Niven's theorem z is a root of unity, d
 * being rational and in [0, 1), only for d = 0 and d = 1/2, theta0 being 90
 * and 60 degrees; there (w^2)^q is a root of unity, so w^2 is a root of unity
 * of F, of order dividing 12, and phi is a multiple of 15 degrees.
 *
 * The arithmetic of F is the shared tower of square roots (#Tower) at depth
 * 1, a + b sqrt(D), in a wide #DyadicCtx, and the ratio of the position is
 * recognized as p / q by #wide_frac_small_denominator.
 *****************************************************************************/

/**
 * @brief Return true where the SLERP parameter of the quaternion a q1 + b q2,
 * a and b positive, equals the ratio N / Dn of the position, decided exactly
 * @details As the section above states: the ratio as p / q in lowest terms,
 * which a denominator above 2 (k - 1) cannot be where z is not a root of
 * unity, and the equality (X + b sqrt(D))^q = (z^2)^p (X - b sqrt(D))^q in
 * the field with |q phi - p theta0| < 90 degrees by certified bounds; for
 * d = 0 and 1/2, w^2 a root of unity and phi = 15 j degrees
 * @param[in] ctx The wide context of the exact numbers (#DyadicCtx), whose
 * arena holds them
 * @param[in] A,B The positive coefficients a and b, exact
 * @param[in] d The dot product the interpolation computes, in [0, 0.9995]
 * @param[in] r The ratio of the position, exact, its denominator positive
 * @param[in] t That ratio, as a long double
 * @param[in] phi,theta The bounds on phi and theta0 in degrees the caller
 * holds
 */
static bool
pose_slerp_ratio_exact(DyadicCtx *ctx, const DyadicWide *A,
  const DyadicWide *B, double d, const WideFrac *r, long double t,
  DDBound phi, DDBound theta)
{
  DyadicWideArena *ar = &ctx->warena;
  const DyadicWide *dw = dyadic_wide_of_double(ar, d);
  const DyadicWide *d2 = dyadic_wide_mul(ar, dw, dw);
  const DyadicWide *D = dyadic_wide_add_signed(ar, d2, 1,
    dyadic_wide_of_int64(ar, 1), -1);
  const DyadicWide *X = dyadic_wide_add_signed(ar, A, 1,
    dyadic_wide_mul(ar, B, dw), 1);
  /* F as the tower of the one root sqrt(D) (#Tower), its numbers
   * a + b sqrt(D) */
  Tower tw = {0};
  tw.depth = 1;
  tower_set(ctx, dx_of_wide(D), 0, tw.h[0].c);
  DyadicX wp[2] = {dx_of_wide(X), dx_of_wide(B)};
  DyadicX wm[2] = {dx_of_wide(X), dx_of_wide(dyadic_wide_signed(ar, B, -1))};
  DyadicX lhs[2], rhs[2], prod[2], gap[2];
  if (d == 0.0 || d == 0.5)
  {
    /* z is a root of unity: w^2 must be one of F, of order dividing 12 */
    tower_pow_k(ctx, &tw, wp, 12, 1, lhs);
    tower_pow_k(ctx, &tw, wm, 12, 1, rhs);
    tower_sub_k(ctx, lhs, rhs, 1, gap);
    if (! tower_zero_k(ctx, gap, 1))
      return false;
    /* phi = 15 j degrees, j read on the bound of phi */
    long double v = (long double) phi.hi + phi.lo;
    int64 j = llrintl(v / 15.0L);
    if (fabsl(v - 15.0L * j) + phi.e >= 7.5L)
      return false;
    /* t = 15 j / theta0 */
    WideFrac tj = {dyadic_wide_of_int64(ar, 15 * j),
      dyadic_wide_of_int64(ar, (d == 0.0) ? 90 : 60)};
    return wide_frac_cmp(ar, r, &tj) == 0;
  }
  /* The bound on the denominator: q <= 2 (k - 1), d = m / 2^k, m odd */
  int64 k = - double_lowest_set_bit(d);
  if (k <= 1)
    return false;
  /* The ratio as p / q, q <= 2 (k - 1) */
  int64 p, q, qmax = 2 * (k - 1);
  if (! wide_frac_small_denominator(ar, r, t, qmax, &p, &q))
    return false;
  /* (X + b sqrt(D))^q = (z^2)^p (X - b sqrt(D))^q, z^2 = 2 d^2 - 1 +
   * 2 d sqrt(D) */
  DyadicX z[2] = {dx_of_wide(dw), dx_val(ctx, 1.0)}, z2[2], z2p[2];
  tower_mul_k(ctx, &tw, z, z, 1, z2);
  tower_pow_k(ctx, &tw, wp, q, 1, lhs);
  tower_pow_k(ctx, &tw, z2, p, 1, z2p);
  tower_pow_k(ctx, &tw, wm, q, 1, rhs);
  tower_mul_k(ctx, &tw, z2p, rhs, 1, prod);
  tower_sub_k(ctx, lhs, prod, 1, gap);
  if (! tower_zero_k(ctx, gap, 1))
    return false;
  /* q phi = p theta0 modulo 180 degrees: the bounds tell they differ by less
   * than 90 */
  DDBound qb, pb;
  if (! ddb_set_int64(q, &qb) || ! ddb_set_int64(p, &pb))
    return false;
  DDBound diff = ddb_sub(ddb_mul(qb, phi), ddb_mul(pb, theta));
  DDBound right = {90.0, 0.0, 0.0};
  return ddb_sign(ddb_sub(right, diff)) > 0 &&
    ddb_sign(ddb_add(right, diff)) > 0;
}

/**
 * @brief Return whether a 3D pose lies strictly inside a 3D pose segment,
 * decided exactly, setting in @p ratio the ratio it lies at
 * @details The segment moves its position linearly and its quaternion along
 * the short arc from q1 to q2, the second brought to the hemisphere of the
 * first, normalized linearly (NLERP) or spherically (SLERP) as
 * #pose3d_quaternion_dot decides for #posesegm_interpolate. The position is
 * located as a point is (#pointsegm_meet_coord). Both curves run in the plane
 * of q1 and q2 between them, so the quaternion q of the pose lies on the
 * segment where `q = a q1 + b q2` with a and b of one strict sign, a negative
 * pair being the same rotation: a and b are ratios of 2x2 determinants of
 * doubles, and the plane is the remaining 3x3 determinants being zero, each an
 * exact sign. The parameter of the rotation is then `b / (a + b)` on the NLERP
 * side, compared with the ratio of the position by an exact sign. On the SLERP
 * side #posesegm_interpolate turns by `t acos(d)`, d the dot product it
 * computes, so `a q1 + b q2` lies at `t = atan2(b s, a + b d) / atan2(s, d)`,
 * `s = sqrt(1 - d^2)`, compared with the ratio of the position first through
 * certified bounds on the two angles (#ddb_atan2_degrees_bound), which
 * decide every ratio they separate from the position's, and else exactly in
 * the field of the rotation (#pose_slerp_ratio_exact)
 * @param[in] start,end The 3D poses of the segment
 * @param[in] value The 3D pose to locate
 * @param[out] ratio The ratio it lies at
 * @return True where the pose lies on the segment
 */
static bool
pose3dsegm_locate(const Pose *start, const Pose *end, const Pose *value,
  long double *ratio)
{
  const double *p0 = start->data, *p1 = end->data, *p = value->data;
  /* The position, located as a point is (#pose_position_locate) */
  PoseRatio pos;
  bool moves;
  if (! pose_position_locate(p0, p1, p, 3, &pos, &moves))
    return false;
  /* The quaternions, the second in the hemisphere of the first */
  const double *a = p0 + 3, *q = p + 3;
  double sign;
  double dot = pose3d_quaternion_dot(a, p1 + 3, &sign);
  double b[4];
  for (int i = 0; i < 4; i++)
    b[i] = sign * p1[3 + i];
  /* A segment whose quaternions are one rotation translates, and holds the
   * poses of that rotation only (#pose3d_segment_translates) */
  if (pose3d_segment_translates(start, end))
  {
    if (! pose3d_segment_translates(start, value) || ! moves)
      return false;
    *ratio = pose_ratio_value(&pos);
    return true;
  }
  /* A pair of coordinates in which q1 and q2 span the plane */
  int ci = -1, cj = -1, ms = 0;
  for (int i = 0; i < 4 && ms == 0; i++)
    for (int j = i + 1; j < 4 && ms == 0; j++)
    {
      ms = cross_product_sign(0.0, 0.0, a[i], a[j], 0.0, 0.0, b[i], b[j]);
      if (ms != 0)
      {
        ci = i;
        cj = j;
      }
    }
  if (ms == 0)
    return false;
  /* q = alpha q1 + beta q2 in those coordinates, alpha and beta of one
   * strict sign */
  int sa = cross_product_sign(0.0, 0.0, q[ci], q[cj], 0.0, 0.0, b[ci], b[cj]) *
    ms;
  int sb = cross_product_sign(0.0, 0.0, a[ci], a[cj], 0.0, 0.0, q[ci], q[cj]) *
    ms;
  if (sa == 0 || sb == 0 || sa != sb)
    return false;
  /* The other two coordinates in the plane: q lies in the plane of q1 and q2
   * where, in each, the determinant of the rows q, q1, q2 over the columns
   * (l, ci, cj) is zero (#vector_triple_sign) */
  const double origin[3] = {0.0, 0.0, 0.0};
  for (int l = 0; l < 4; l++)
  {
    if (l == ci || l == cj)
      continue;
    const double qv[3] = {q[l], q[ci], q[cj]}, av[3] = {a[l], a[ci], a[cj]},
      bv[3] = {b[l], b[ci], b[cj]};
    if (vector_triple_sign(origin, qv, origin, av, origin, bv) != 0)
      return false;
  }
  /* The parameter of the rotation on its curve, for a position at rest */
  if (! moves)
  {
    long double na = fabsl((long double) q[ci] * b[cj] -
      (long double) q[cj] * b[ci]);
    long double nb = fabsl((long double) a[ci] * q[cj] -
      (long double) a[cj] * q[ci]);
    long double sd = sqrtl(1.0L - (long double) dot * dot);
    *ratio = (dot > POSE_NLERP_DOT) ? nb / (na + nb) :
      atan2l(nb * sd, na + nb * dot) / atan2l(sd, (long double) dot);
    return true;
  }
  /* The rotation at the ratio of the position: N / D */
  if (dot > POSE_NLERP_DOT)
  {
    /* numB D - (numA + numB) N = 0, numA = q_i b_j - q_j b_i,
     * numB = a_i q_j - a_j q_i, D = p1_k - p0_k, N = p_k - p0_k */
    ExactSum sums[18];
    PolyTerm terms[6];
    const double fq[6][2] = {
      {a[ci], q[cj]}, {a[cj], q[ci]}, {q[ci], b[cj]}, {q[cj], b[ci]},
      {a[ci], q[cj]}, {a[cj], q[ci]}};
    const double coef[6] = {1.0, -1.0, -1.0, 1.0, -1.0, 1.0};
    const double dn[2][2] = {{pos.v1, - pos.v0}, {pos.v, - pos.v0}};
    for (int t = 0; t < 6; t++)
    {
      exact_sum_set(&sums[3 * t], &fq[t][0], 1);
      exact_sum_set(&sums[3 * t + 1], &fq[t][1], 1);
      exact_sum_set(&sums[3 * t + 2], dn[t < 2 ? 0 : 1], 2);
      terms[t].coef = coef[t];
      terms[t].deg = 3;
      terms[t].sum[0] = 3 * t;
      terms[t].sum[1] = 3 * t + 1;
      terms[t].sum[2] = 3 * t + 2;
    }
    if (polynomial_sign_exact(sums, terms, 6) != 0)
      return false;
  }
  else
  {
    /* The coefficients of q = a q1 + b q2 up to a positive factor,
     * A = |numA| and B = |numB|, the ratio of the position N / Dn, its
     * denominator brought positive, and s^2 = 1 - d^2, as bounded pairs */
    double fl = (sa * ms < 0) ? -1.0 : 1.0, fr = (pos.v1 < pos.v0) ? -1.0 : 1.0;
    DDBound A = ddb_mul((DDBound) {fl, 0.0, 0.0}, ddb_sub(
      ddb_mul((DDBound) {q[ci], 0.0, 0.0}, (DDBound) {b[cj], 0.0, 0.0}),
      ddb_mul((DDBound) {q[cj], 0.0, 0.0}, (DDBound) {b[ci], 0.0, 0.0})));
    DDBound B = ddb_mul((DDBound) {fl, 0.0, 0.0}, ddb_sub(
      ddb_mul((DDBound) {a[ci], 0.0, 0.0}, (DDBound) {q[cj], 0.0, 0.0}),
      ddb_mul((DDBound) {a[cj], 0.0, 0.0}, (DDBound) {q[ci], 0.0, 0.0})));
    DDBound d = {dot, 0.0, 0.0}, one = {1.0, 0.0, 0.0};
    DDBound s2 = ddb_sub(one, ddb_mul(d, d));
    DDBound P = ddb_mul((DDBound) {fr, 0.0, 0.0},
      ddb_sub((DDBound) {pos.v, 0.0, 0.0}, (DDBound) {pos.v0, 0.0, 0.0}));
    DDBound Q = ddb_mul((DDBound) {fr, 0.0, 0.0},
      ddb_sub((DDBound) {pos.v1, 0.0, 0.0}, (DDBound) {pos.v0, 0.0, 0.0}));
    /* The filter: phi / theta0 against N / Dn, phi = atan2(B s, A + B d),
     * theta0 = atan2(s, d), by the shared comparison of two angles, first
     * on the bounded pairs (#atan2_ratio_cmp_ddb) */
    DDBound th, av, sd = {0.0, 0.0, INFINITY};
    int cmp = ddb_sqrt(s2, &sd) ? atan2_ratio_cmp_ddb(sd, d, ddb_mul(B, sd),
      ddb_add(A, ddb_mul(B, d)), P, Q, &th, &av) : 2;
    if (! isfinite(sd.e))
      th = av = sd;
    bool on = false;
    if (cmp == 2)
    {
      /* Two ratios the bounds do not separate are equal or within their
       * bound of each other, which the field of the rotation decides
       * (#pose_slerp_ratio_exact) with the bound on phi it reads, which at
       * 45 degrees exactly the bounded pairs cannot keep; a higher precision
       * could only separate ratios the field decides anyway, so none is
       * read */
      DyadicCtx ctx;
      dyadic_ctx_init(&ctx, true);
      DyadicWideArena *ar = &ctx.warena;
      const double fa[2] = {fl, - fl};
      const double la[2] = {q[ci], q[cj]}, ra[2] = {b[cj], b[ci]};
      const double lb[2] = {a[ci], a[cj]}, rb[2] = {q[cj], q[ci]};
      const DyadicWide *Aw = square_products_wide(ar, la, ra, fa, 2);
      const DyadicWide *Bw = square_products_wide(ar, lb, rb, fa, 2);
      WideFrac r = pose_ratio_frac(ar, &pos);
      /* An angle the bounded pairs did not keep is bounded from its exact
       * values (#atan2_degrees_bound_exact), for any magnitudes and at 45
       * degrees too */
      const DyadicWide *dw = dyadic_wide_of_double(ar, dot);
      const DyadicWide *s2w = dyadic_wide_add_signed(ar,
        dyadic_wide_of_int64(ar, 1), 1, dyadic_wide_mul(ar, dw, dw), -1);
      if (! isfinite(th.e))
        atan2_degrees_bound_exact(s2w, dw, &th);
      if (! isfinite(av.e))
        atan2_degrees_bound_exact(dyadic_wide_mul(ar,
          dyadic_wide_mul(ar, Bw, Bw), s2w), dyadic_wide_add_signed(ar, Aw,
          1, dyadic_wide_mul(ar, Bw, dw), 1), &av);
      on = pose_slerp_ratio_exact(&ctx, Aw, Bw, dot, &r,
        pose_ratio_value(&pos), av, th);
      dyadic_ctx_free(&ctx);
    }
    if (! on)
      return false;
  }
  *ratio = pose_ratio_value(&pos);
  return true;
}

/**
 * @brief Return the location of a pose in a pose segment
 * @details The location is a float in (0,1) if the segment intersects the
 * pose. The function returns -1.0 if the pose is not located in the segment or
 * if it is approximately equal to the start or the end values.
 * @param[in] start,end Values defining the segment
 * @param[in] value Value to locate
 * @note The function returns -1.0 if the network point is approximately equal 
 * to the start or the end network points since it is used in the lifting
 * infrastructure for determining the crossings or the turning points after
 * verifying that the bounds of the segment are not equal to the value.
 */
long double
posesegm_locate(const Pose *start, const Pose *end, const Pose *value)
{
  /* The public entries state the SRID and the dimension of the value as the
   * sequence states those of the start and the end (#ensure_valid_tpose_pose,
   * #temporal_restrict_value) */
  assert(pose_srid(start) == pose_srid(end));
  assert(pose_srid(start) == pose_srid(value));
  assert(MEOS_FLAGS_GET_Z(start->flags) == MEOS_FLAGS_GET_Z(end->flags));
  assert(MEOS_FLAGS_GET_Z(start->flags) == MEOS_FLAGS_GET_Z(value->flags));
  /* A 2D pose is located exactly (#pose2dsegm_ratio) */
  if (! MEOS_FLAGS_GET_Z(start->flags))
  {
    PoseRatio r;
    return pose2dsegm_ratio(start, end, value, &r) ? pose_ratio_value(&r) :
      -1.0;
  }

  /* A 3D pose is located exactly (#pose3dsegm_locate) */
  long double r;
  return pose3dsegm_locate(start, end, value, &r) ? r : -1.0;
}

/*****************************************************************************
 * Collinear function
 *****************************************************************************/

/**
 * @brief Return true if the three values are collinear
 * @details A pose interpolates its position linearly, so each coordinate of
 * it is collinear exactly as #float_collinear decides it. In 2D it turns its
 * angle linearly where the angles differ by up to half a turn counter-clockwise
 * or by less than half a turn clockwise (#posesegm_interpolate), so the angle
 * is collinear as #float_collinear decides it there; a turn the other way
 * round crosses the cut of the angles, and an orientation it holds is kept. In 3D it interpolates its
 * quaternion spherically, a value the engine constructs, so a middle
 * orientation is collinear only where the three quaternions are equal
 * @param[in] p1,p2,p3 Poses
 * @param[in] t1,t2,t3 Timestamps of the values, in increasing order
 */
bool
pose_collinear(const Pose *p1, const Pose *p2, const Pose *p3, TimestampTz t1,
  TimestampTz t2, TimestampTz t3)
{
  assert(p1); assert(p2); assert(p3);
  bool hasz = MEOS_FLAGS_GET_Z(p1->flags);
  /* The position is stated by data[0..1] in 2D and by data[0..2] in 3D, the
   * orientation by the angle data[2] in 2D and by the quaternion data[3..6]
   * in 3D */
  int npos = hasz ? 3 : 2, nvalues = hasz ? 7 : 3;
  for (int i = 0; i < npos; i++)
  {
    if (! float_collinear(p1->data[i], p2->data[i], p3->data[i], t1, t2, t3))
      return false;
  }
  if (! hasz)
  {
    /* The branches of #posesegm_interpolate that turn the angle linearly */
    double delta = p3->data[2] - p1->data[2];
    bool linear = delta == 0.0 || (delta > 0.0 && delta <= M_PI) ||
      (delta < 0.0 && delta > - M_PI);
    return linear &&
      float_collinear(p1->data[2], p2->data[2], p3->data[2], t1, t2, t3);
  }
  for (int i = npos; i < nvalues; i++)
  {
    if (p1->data[i] != p2->data[i] || p2->data[i] != p3->data[i])
      return false;
  }
  return true;
}

/*****************************************************************************
 * Parameter tests
 *****************************************************************************/

/**
 * @brief Ensure that a 3D orientation has a unit norm
 */
bool
ensure_valid_rotation(double theta)
{
  if (theta < -M_PI || theta > M_PI)
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
      "Rotation angle must be in ]-pi, pi]. Received: %f", theta);
    return false;
  }
  return true;
}

/* Tolerance for the |q|=1 check on input. Real sensor-fusion clients
 * (IMUs, AR/VR runtimes, third-party physics engines) routinely deliver
 * quaternions with drift of 1e-9 to 1e-6 in |q| because they don't
 * renormalize on every frame. The previous MEOS_EPSILON (1e-7) bound
 * rejected these as malformed, forcing every caller to renormalize
 * client-side. The wider bound below accepts any quaternion within 0.1%
 * of unit norm — enough to absorb the worst integrator drift seen in
 * practice — while still catching obvious bugs (an unnormalized
 * (1,1,1,1) is at |q|=2 and gets rejected). pose_make_3d will
 * renormalize on acceptance so the on-disk representation is always
 * exactly unit norm. */
#define POSE_QUATERNION_NORM_TOLERANCE 1e-3

/* Band within which |q|^2 counts as one, so that pose_make_3d leaves an
 * already-normalized quaternion untouched and is therefore a fixed point of
 * itself. Scaling a quaternion to unit norm leaves a residual |q|^2-1 of at
 * most 3 * DBL_EPSILON, so a band twice that admits every quaternion the
 * scaling produces while still normalizing every input that carries real
 * drift: the widest quaternion it passes through is within 4 * DBL_EPSILON
 * of unit norm. */
#define POSE_QUATERNION_NORM_EPSILON (8 * DBL_EPSILON)

/**
 * @brief Ensure that a 3D orientation has a unit norm (within
 * @p POSE_QUATERNION_NORM_TOLERANCE of 1)
 */
bool
ensure_unit_norm(double W, double X, double Y, double Z)
{
  double norm = sqrt(W * W + X * X + Y * Y + Z * Z);
  if (! isfinite(norm) || norm == 0.0)
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
      "Rotation quaternion must be a finite, non-zero unit quaternion");
    return false;
  }
  if (fabs(norm - 1.0) > POSE_QUATERNION_NORM_TOLERANCE)
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
      "Rotation quaternion must be of unit norm (within %g). Received |q|=%f",
      POSE_QUATERNION_NORM_TOLERANCE, norm);
    return false;
  }
  return true;
}

/**
 * @brief Write in place the one of the two quaternions q and -q, which state
 * the same rotation, that a pose stores
 * @details The first nonzero component of (W, X, Y, Z) is made positive, so
 * that a rotation by half a turn, whose W is zero, is stored in one form as
 * every other rotation is, as #pose_make_2d stores the planar half turn -pi
 * as pi, and two poses holding the same rotation are equal. A zero component
 * is written as 0.0, never -0.0, so that the stored bytes, which #pose_hash
 * reads, are also those of one form
 */
static void
pose_quaternion_canon(double *W, double *X, double *Y, double *Z)
{
  double *q[4] = { W, X, Y, Z };
  double first = 0.0;
  for (int i = 0; i < 4 && first == 0.0; i++)
    first = *q[i];
  for (int i = 0; i < 4; i++)
  {
    if (first < 0.0)
      *q[i] = - *q[i];
    /* Adding 0.0 writes -0.0 as 0.0 and leaves every other number as it is */
    *q[i] += 0.0;
  }
  return;
}

/**
 * @brief Write in place every zero value of a pose, its position and its
 * orientation, as 0.0, never -0.0
 * @details #pose_eq holds -0.0 and 0.0 equal, as #float8_eq does, while
 * #pose_hash reads the stored bytes, so a pose is stored in one form, as
 * #pose_quaternion_canon stores a quaternion
 */
static void
pose_zero_canon(Pose *pose)
{
  int count = MEOS_FLAGS_GET_Z(pose->flags) ? 7 : 3;
  for (int i = 0; i < count; i++)
    /* Adding 0.0 writes -0.0 as 0.0 and leaves every other number as it is */
    pose->data[i] += 0.0;
  return;
}

/*****************************************************************************
 * Orientation encodings
 *
 * The OGC GeoPose v1.0 standard prescribes two encodings of the same
 * orientation, a unit quaternion and a yaw / pitch / roll triple, and the
 * conversion between them has a single home here. Everything that needs
 * either direction — the accessors, the constructors, and the GeoPose JSON
 * reader and writer — goes through these two functions.
 *****************************************************************************/

/**
 * @brief Convert (yaw, pitch, roll) in radians, ZYX intrinsic Tait-Bryan
 * convention, to a unit quaternion (W, X, Y, Z) in Hamilton convention
 * @details ZYX order is the one the OGC GeoPose standard prescribes: yaw
 * about Z, then pitch about the new Y, then roll about the new X. The
 * output is unit-norm by construction, modulo float rounding.
 * @param[in] yaw_rad,pitch_rad,roll_rad Angles in radians
 * @param[out] W,X,Y,Z Quaternion components
 */
void
pose_ypr_to_quaternion(double yaw_rad, double pitch_rad, double roll_rad,
  double *W, double *X, double *Y, double *Z)
{
  assert(W); assert(X); assert(Y); assert(Z);
  double cy = cos(yaw_rad   * 0.5), sy = sin(yaw_rad   * 0.5);
  double cp = cos(pitch_rad * 0.5), sp = sin(pitch_rad * 0.5);
  double cr = cos(roll_rad  * 0.5), sr = sin(roll_rad  * 0.5);
  *W = cr * cp * cy + sr * sp * sy;
  *X = sr * cp * cy - cr * sp * sy;
  *Y = cr * sp * cy + sr * cp * sy;
  *Z = cr * cp * sy - sr * sp * cy;
  return;
}

/**
 * @brief Convert a unit quaternion (W, X, Y, Z) in Hamilton convention to
 * (yaw, pitch, roll) in radians, ZYX intrinsic Tait-Bryan convention
 * @details The pitch term is clamped to @p [-1, 1] before @p asin to absorb
 * the small numeric drift @p |q| - 1 that long quaternion compositions can
 * introduce.
 * @param[in] W,X,Y,Z Quaternion components
 * @param[out] yaw_rad,pitch_rad,roll_rad Angles in radians
 */
void
pose_quaternion_to_ypr(double W, double X, double Y, double Z,
  double *yaw_rad, double *pitch_rad, double *roll_rad)
{
  assert(yaw_rad); assert(pitch_rad); assert(roll_rad);
  double sinp = 2.0 * (W * Y - Z * X);
  if (sinp >  1.0) sinp =  1.0;
  if (sinp < -1.0) sinp = -1.0;
  *pitch_rad = asin(sinp);
  *roll_rad  = atan2(2.0 * (W * X + Y * Z), 1.0 - 2.0 * (X * X + Y * Y));
  *yaw_rad   = atan2(2.0 * (W * Z + X * Y), 1.0 - 2.0 * (Y * Y + Z * Z));
  return;
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @brief Parse a pose value from the buffer
 */
Pose *
pose_parse(const char **str, bool end)
{
  assert(str);
  Pose *result;
  const char *type_str = meostype_name(T_POSE);

  /* Determine whether the pose has an SRID */
  int32_t srid;
  srid_parse(str, &srid);
  /* White space may follow the SRID, as it may at the start of a value */
  p_whitespace(str);

  /* Determine whether the pose is geodetic from its GeodPose / Pose prefix */
  bool geodetic = (pg_strncasecmp(*str, "GEODPOSE", 8) == 0);
  const char *kw = geodetic ? "GEODPOSE" : "POSE";
  int kwlen = geodetic ? 8 : 4;

  /* The keyword follows the SRID: any other text before it is refused */
  if (pg_strncasecmp(*str, kw, kwlen) == 0)
  {
    *str += kwlen;
    p_whitespace(str);
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing prefix 'Pose'",
      meostype_name(T_POSE));
    return NULL;
  }

  /* Parse opening parenthesis */
  if (! ensure_oparen(str, type_str))
    return NULL;

  /* Parse geo */
  p_whitespace(str);
  GSERIALIZED *point;
  if (! geo_parse(str, T_GEOMETRY, ',', &srid, &point))
    return NULL;
  if (! ensure_point_type(point) || ! ensure_not_empty(point) ||
      ! ensure_has_not_M_geo(point))
  {
    pfree(point);
    return NULL;
  }

  bool hasZ = FLAGS_GET_Z(point->gflags);

  /* A geodetic pose that states no SRID has the one of a geography, as a
   * geodetic box has (#stbox_in) */
  srid = srid_geodetic_default(srid, geodetic);

  if (! hasZ)
  {
    double theta;
    p_whitespace(str); p_comma(str); p_whitespace(str);
    if (! double_parse(str, &theta) || ! ensure_valid_rotation(theta))
    {
      pfree(point);
      return NULL;
    }
    const POINT4D *p = (const POINT4D *) GS_POINT_PTR(point);
    result = pose_make_2d(p->x, p->y, theta, geodetic, srid);
  }
  else
  {
    double W, X, Y, Z;
    p_whitespace(str); p_comma(str); p_whitespace(str);
    bool ok = double_parse(str, &W);
    if (ok)
    {
      p_whitespace(str); p_comma(str); p_whitespace(str);
      ok = double_parse(str, &X);
    }
    if (ok)
    {
      p_whitespace(str); p_comma(str); p_whitespace(str);
      ok = double_parse(str, &Y);
    }
    if (ok)
    {
      p_whitespace(str); p_comma(str); p_whitespace(str);
      ok = double_parse(str, &Z);
    }
    if (! ok || ! ensure_unit_norm(W, X, Y, Z))
    {
      pfree(point);
      return NULL;
    }
    const POINT4D *p = (const POINT4D *) GS_POINT_PTR(point);
    result = pose_make_3d(p->x, p->y, p->z, W, X, Y, Z, geodetic, srid);
  }
  pfree(point);

  /* Parse closing parenthesis */
  p_whitespace(str);
  if (! ensure_cparen(str, type_str) ||
        (end && ! ensure_end_input(str, type_str)))
  {
    pfree(result);
    return NULL;
  }

  return result;
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return a pose from its string representation
 * @param[in] str String
 * @csqlfn #Pose_in()
 */
Pose *
pose_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  /* A leading brace marks a GeoPose document: the text form of a pose starts
   * with POSE or GEODPOSE, so no pose text begins with one. The geometry input
   * reads GeoJSON the same way */
  if (str[0] == '{')
    return pose_from_geopose(str);
  return pose_parse(&str, true);
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return a pose from its Well-Known Text (WKT) or Extended Well-Known
 * Text (EWKT) representation
 * @details The text form alone, as #geo_from_text reads it beside #geom_in:
 * a GeoPose document, which #pose_in also reads, is read by
 * #pose_from_geopose
 * @param[in] str String
 * @csqlfn #Pose_from_ewkt()
 */
Pose *
pose_from_text(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return pose_parse(&str, true);
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the string representation of a pose
 * @param[in] pose Pose
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Pose_out()
 */
char *
pose_out(const Pose *pose, int maxdd, size_t *size_out)
{
  size_t part_size;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(pose, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  char *result = palloc(MAXPOSELEN);
  GSERIALIZED *gs = pose_to_point(pose);
  char *point = basetype_out(PointerGetDatum(gs), T_GEOMETRY, maxdd);
  const char *posetype = MEOS_FLAGS_GET_GEODETIC(pose->flags) ?
    "GEODPOSE" : "POSE";
  if (!MEOS_FLAGS_GET_Z(pose->flags))
  {
    char *theta = float8_out(pose->data[2], maxdd, &part_size); /* theta if 2D*/
    snprintf(result, MAXPOSELEN - 1, "%s (%s, %s)", posetype, point, theta);
    pfree(theta);
  }
  else
  {
    char *W = float8_out(pose->data[3], maxdd, &part_size);
    char *X = float8_out(pose->data[4], maxdd, &part_size);
    char *Y = float8_out(pose->data[5], maxdd, &part_size);
    char *Z = float8_out(pose->data[6], maxdd, &part_size);
    snprintf(result, MAXPOSELEN - 1, "%s(%s, %s, %s, %s, %s)",
      posetype, point, W, X, Y, Z);
    pfree(W); pfree(X); pfree(Y); pfree(Z);
  }
  pfree(gs); pfree(point);
  return cstring_size(result, size_out);
}

/*****************************************************************************
 * Output in WKT and EWKT format
 *****************************************************************************/

/**
 * @brief Output a pose in the Well-Known Text (WKT) representation
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
pose_wkt_out(const Pose *pose, bool extended, int maxdd, size_t *size_out)
{
  size_t part_size;
  assert(pose); assert(maxdd >= 0);

  /* Write the pose */
  bool hasz = MEOS_FLAGS_GET_Z(pose->flags);
  const char *posetype = MEOS_FLAGS_GET_GEODETIC(pose->flags) ?
    "GeodPose" : "Pose";
  int32_t srid = pose_srid(pose);
  GSERIALIZED *gs = hasz ?
    geopoint_make(pose->data[0], pose->data[1], pose->data[2], true, false,
      srid) :
    geopoint_make(pose->data[0], pose->data[1], 0.0, false, false, srid);
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  size_t len;
  char *wkt_point = lwgeom_to_wkt(geom, extended ? WKT_EXTENDED : WKT_ISO,
    maxdd, &len);
  /* Previous call added 1 (i.e., '\0') to len */
  len--;
  char *W, *X, *Y, *Z, *theta;
  if (hasz)
  {
    W = float8_out(pose->data[3], maxdd, &part_size);
    X = float8_out(pose->data[4], maxdd, &part_size);
    Y = float8_out(pose->data[5], maxdd, &part_size);
    Z = float8_out(pose->data[6], maxdd, &part_size);
    len += strlen(W) + strlen(X) + strlen(Y) + strlen(Z) + 4; // Four ','
  }
  else
  {
    theta = float8_out(pose->data[2], maxdd, &part_size);
    len += strlen(theta) + 1; // One ','
  }
  len += strlen(posetype) + 3; // Type() + '\0' at the end
  char *result = palloc(len);
  int n;
  if (hasz)
  {
    n = snprintf(result, len, "%s(%s,%s,%s,%s,%s)", posetype, wkt_point, W, X,
      Y, Z);
    pfree(W); pfree(X); pfree(Y); pfree(Z);
  }
  else
  {
    n = snprintf(result, len, "%s(%s,%s)", posetype, wkt_point, theta);
    pfree(theta);
  }
  lwgeom_free(geom); pfree(gs); pfree(wkt_point);
  if (size_out)
    *size_out = (size_t) n + 1;
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the Well-Known Text (WKT) representation of a pose
 * @param[in] pose Pose
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Pose_as_text()
 */
char *
pose_as_text(const Pose *pose, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(pose, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return pose_wkt_out(pose, false, maxdd, size_out);
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a pose
 * @param[in] pose Pose
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Pose_as_ewkt()
 */
char *
pose_as_ewkt(const Pose *pose, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(pose, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;
  return spatialbase_as_ewkt(PointerGetDatum(pose), T_POSE, maxdd, size_out);
}

/**
 * @brief Return the (Extended) Well-Known Text (WKT or EWKT) representation
 * of an array of poses, each written by #pose_as_text or #pose_as_ewkt
 * @param[in] posearr Array of poses
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @param[in] extended True when the output is in EWKT
 */
static char **
posearr_wkt_out(const Pose **posearr, int count, int maxdd, bool extended)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(posearr, NULL);
  if (! ensure_positive(count) || ! ensure_not_negative(maxdd))
    return NULL;

  char **result = palloc(sizeof(char *) * count);
  size_t size_out;
  for (int i = 0; i < count; i++)
    result[i] = extended ? pose_as_ewkt(posearr[i], maxdd, &size_out) :
      pose_as_text(posearr[i], maxdd, &size_out);
  return result;
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the Well-Known Text (WKT) representation of an array of
 * poses
 * @param[in] posearr Array of poses
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Spatialarr_as_text()
 */
char **
posearr_as_text(const Pose **posearr, int count, int maxdd)
{
  return posearr_wkt_out(posearr, count, maxdd, false);
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of an
 * array of poses
 * @param[in] posearr Array of poses
 * @param[in] count Number of elements in the input array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Spatialarr_as_ewkt()
 */
char **
posearr_as_ewkt(const Pose **posearr, int count, int maxdd)
{
  return posearr_wkt_out(posearr, count, maxdd, true);
}

/*****************************************************************************
 * WKB and HexWKB input/output functions for poses
 *****************************************************************************/

/**
 * @ingroup meos_pose_base_inout
 * @brief Return a pose from its Well-Known Binary (WKB) representation
 * @param[in] wkb WKB string
 * @param[in] size Size of the string
 * @csqlfn #Pose_recv(), #Pose_from_wkb()
 */
Pose *
pose_from_wkb(const uint8_t *wkb, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(wkb, NULL);
  return DatumGetPoseP(type_from_wkb(wkb, size, T_POSE));
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return a pose from its ASCII hex-encoded Well-Known Binary (WKB)
 * representation
 * @param[in] hexwkb HexWKB string
 * @csqlfn #Pose_from_hexwkb()
 */
Pose *
pose_from_hexwkb(const char *hexwkb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(hexwkb, NULL);
  size_t size = strlen(hexwkb);
  return DatumGetPoseP(type_from_hexwkb(hexwkb, size, T_POSE));
}

/*****************************************************************************/

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the Well-Known Binary (WKB) representation of a pose
 * @param[in] pose Pose
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Pose_send(), #Pose_as_wkb()
 */
uint8_t *
pose_as_wkb(const Pose *pose, uint8_t variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(pose), T_POSE, variant, size_out);
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a pose
 * @param[in] pose Pose
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Pose_as_hexwkb()
 */
char *
pose_as_hexwkb(const Pose *pose, uint8_t variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(pose), T_POSE,
    variant | (uint8_t) WKB_HEX, size_out);
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the Extended Well-Known Binary (EWKB) representation of a pose
 * @details It is the WKB representation carrying the SRID, whatever the
 * variant states
 * @param[in] pose Pose
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Pose_as_ewkb()
 */
uint8_t *
pose_as_ewkb(const Pose *pose, uint8_t variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return datum_as_wkb(PointerGetDatum(pose), T_POSE,
    variant | (uint8_t) WKB_EXTENDED, size_out);
}

/**
 * @ingroup meos_pose_base_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB) representation of a pose
 * @details It is the HexWKB representation carrying the SRID, whatever the
 * variant states
 * @param[in] pose Pose
 * @param[in] variant Output variant
 * @param[out] size_out Size of the output
 * @csqlfn #Pose_as_hexewkb()
 */
char *
pose_as_hexewkb(const Pose *pose, uint8_t variant, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  return (char *) datum_as_wkb(PointerGetDatum(pose), T_POSE,
    variant | (uint8_t) (WKB_EXTENDED | WKB_HEX), size_out);
}

/*****************************************************************************
 * Constructors
 *****************************************************************************/

/**
 * @ingroup meos_pose_base_constructor
 * @brief Construct a 2D pose value from the arguments
 * @param[in] x,y Position
 * @param[in] theta Orientation
 * @param[in] srid SRID
 * @csqlfn #Pose_constructor_2d()
 */
Pose *
pose_make_2d(double x, double y, double theta, bool geodetic, int32_t srid)
{
  /* Ensure the validity of the arguments: finite numbers, as #cbuffer_make
   * requires of its centre and radius, since the range test of the
   * rotation lets a NaN through */
  if (! ensure_finite(x) || ! ensure_finite(y) || ! ensure_finite(theta))
    return NULL;
  if (! ensure_finite(x) || ! ensure_finite(y) || ! ensure_finite(theta) ||
      ! ensure_valid_rotation(theta))
    return NULL;

  /* Ensure a unique representation for theta */
  if (theta == -M_PI)
    theta = M_PI;

  size_t memsize = DOUBLE_PAD(sizeof(Pose)) + 3 * sizeof(double);
  Pose *result = palloc0(memsize);
  SET_VARSIZE(result, memsize);
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags, false);
  MEOS_FLAGS_SET_GEODETIC(result->flags, geodetic);
  pose_set_srid_intl(result, srid);
  result->data[0] = x;
  result->data[1] = y;
  result->data[2] = theta;
  pose_zero_canon(result);
  return result;
}

/**
 * @ingroup meos_pose_base_constructor
 * @brief Construct a 2D pose value from a 2D point and a rotation angle
 * @param[in] gs 2D Point
 * @param[in] theta Orientation
 * @csqlfn #Pose_constructor_point2d()
 */
Pose *
pose_make_point2d(const GSERIALIZED *gs, double theta)
{
  /* Ensure the validity of parameters */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_finite(theta))
    return NULL;
  if (! ensure_valid_rotation(theta) || ! ensure_not_empty(gs) ||
      ! ensure_has_not_Z_geo(gs) || ! ensure_has_not_M_geo(gs))
    return NULL;

  /* Ensure a unique representation for theta */
  if (theta == -M_PI)
    theta = M_PI;

  const POINT4D *p = (const POINT4D *) GS_POINT_PTR(gs);
  const double *coordarr = (const double *) p;
  size_t memsize = DOUBLE_PAD(sizeof(Pose)) + 3 * sizeof(double);
  Pose *result = palloc0(memsize);
  SET_VARSIZE(result, memsize);
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags, false);
  MEOS_FLAGS_SET_GEODETIC(result->flags, FLAGS_GET_GEODETIC(gs->gflags));
  pose_set_srid_intl(result, gserialized_get_srid(gs));
  result->data[0] = coordarr[0];
  result->data[1] = coordarr[1];
  result->data[2] = theta;
  pose_zero_canon(result);
  return result;
}

/**
 * @ingroup meos_pose_base_constructor
 * @brief Construct a 3D pose value from the arguments
 * @param[in] x,y,z Position
 * @param[in] W,X,Y,Z Orientation
 * @param[in] srid SRID
 * @csqlfn #Pose_constructor_3d()
 */
Pose *
pose_make_3d(double x, double y, double z, double W, double X, double Y,
  double Z, bool geodetic, int32_t srid)
{
  /* Ensure the validity of the arguments: finite numbers, as #cbuffer_make
   * requires of its centre and radius, since the norm test of the
   * quaternion lets a NaN through */
  if (! ensure_finite(x) || ! ensure_finite(y) || ! ensure_finite(z) ||
      ! ensure_finite(W) || ! ensure_finite(X) || ! ensure_finite(Y) ||
      ! ensure_finite(Z))
    return NULL;
  if (! ensure_finite(x) || ! ensure_finite(y) || ! ensure_finite(z) ||
      ! ensure_finite(W) || ! ensure_finite(X) || ! ensure_finite(Y) ||
      ! ensure_finite(Z) || ! ensure_unit_norm(W, X, Y, Z))
    return NULL;

  /* Renormalize to absorb the small input drift permitted by
   * POSE_QUATERNION_NORM_TOLERANCE. After this step |q|=1 to machine
   * precision regardless of the caller's floating-point hygiene, so
   * cmp/hash byte-equality and SLERP/Euler-decomposition correctness
   * are independent of input quality.
   * A quaternion that is already of unit norm is left alone: scaling it
   * rounds every component afresh, so the stored representation would not
   * be a fixed point of this function and reading back a value written by
   * it would not return that value. The band is the residual |q|^2-1 that
   * the scaling itself leaves, measured at no more than 3 * DBL_EPSILON. */
  double norm2 = W * W + X * X + Y * Y + Z * Z;
  if (fabs(norm2 - 1.0) > POSE_QUATERNION_NORM_EPSILON)
  {
    double inv_norm = 1.0 / sqrt(norm2);
    W *= inv_norm; X *= inv_norm; Y *= inv_norm; Z *= inv_norm;
  }

  /* Ensure a unique representation for the quaternion (q ↔ -q). */
  pose_quaternion_canon(&W, &X, &Y, &Z);

  size_t memsize = DOUBLE_PAD(sizeof(Pose)) + 7 * sizeof(double);
  Pose *result = palloc0(memsize);
  SET_VARSIZE(result, memsize);
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags, true);
  MEOS_FLAGS_SET_GEODETIC(result->flags, geodetic);
  pose_set_srid_intl(result, srid);
  result->data[0] = x;
  result->data[1] = y;
  result->data[2] = z;
  result->data[3] = W;
  result->data[4] = X;
  result->data[5] = Y;
  result->data[6] = Z;
  pose_zero_canon(result);
  return result;
}

/**
 * @ingroup meos_pose_base_constructor
 * @brief Construct a 3D pose value from the arguments
 * @param[in] gs 3D Point
 * @param[in] W,X,Y,Z Orientation
 * @csqlfn #Pose_constructor_point3d()
 */
Pose *
pose_make_point3d(const GSERIALIZED *gs, double W, double X, double Y,
  double Z)
{
  /* Ensure the validity of parameters */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_finite(W) || ! ensure_finite(X) || ! ensure_finite(Y) ||
      ! ensure_finite(Z))
    return NULL;
  if (! ensure_unit_norm(W, X, Y, Z) || ! ensure_not_empty(gs) ||
      ! ensure_has_Z_geo(gs) || ! ensure_has_not_M_geo(gs))
    return NULL;

  /* The point supplies the position, the frame and the geodetic flag; the
   * quaternion is renormalized and canonicalized by the constructor that
   * owns those invariants. */
  const POINT4D *p = (const POINT4D *) GS_POINT_PTR(gs);
  const double *coordarr = (const double *) p;
  return pose_make_3d(coordarr[0], coordarr[1], coordarr[2], W, X, Y, Z,
    FLAGS_GET_GEODETIC(gs->gflags), gserialized_get_srid(gs));
}

/**
 * @ingroup meos_pose_base_constructor
 * @brief Construct a 3D pose value from a 3D point and a yaw / pitch / roll
 * triple
 * @details The angles are in radians and are read in the ZYX intrinsic
 * Tait-Bryan convention the OGC GeoPose Basic-YPR conformance class
 * prescribes, the same convention #pose_ypr() decomposes into. This is the
 * inverse of that accessor: a pose built here and decomposed there returns
 * the angles it was given, modulo the wrap the decomposition applies and
 * the gimbal-lock degeneracy at @p pitch = ±π/2, where yaw and roll are no
 * longer separable.
 * @param[in] gs 3D Point
 * @param[in] yaw,pitch,roll Angles in radians
 * @csqlfn #Pose_constructor_point_ypr()
 */
Pose *
pose_make_point3d_ypr(const GSERIALIZED *gs, double yaw, double pitch,
  double roll)
{
  /* Ensure the validity of parameters */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_finite(yaw) || ! ensure_finite(pitch) ||
      ! ensure_finite(roll))
    return NULL;
  if (! ensure_not_empty(gs) || ! ensure_has_Z_geo(gs) ||
      ! ensure_has_not_M_geo(gs))
    return NULL;
  if (! isfinite(yaw) || ! isfinite(pitch) || ! isfinite(roll))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The yaw, pitch and roll angles must be finite");
    return NULL;
  }

  double W, X, Y, Z;
  pose_ypr_to_quaternion(yaw, pitch, roll, &W, &X, &Y, &Z);
  return pose_make_point3d(gs, W, X, Y, Z);
}

/**
 * @ingroup meos_pose_base_constructor
 * @brief Copy a pose value
 * @param[in] pose Pose
 */
Pose *
pose_copy(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  Pose *result = palloc(VARSIZE(pose));
  memcpy(result, pose, VARSIZE(pose));
  return result;
}

/**
 * @ingroup meos_pose_base_accessor
 * @brief Return the size in bytes of a pose
 * @details The size is the number of bytes of the flat memory image of the
 * value, which #pose_copy duplicates
 * @param[in] pose Pose
 * @errval INT_MAX
 */
int
pose_mem_size(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, INT_MAX);
  return (int) VARSIZE(pose);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_pose_base_conversion
 * @brief Convert a pose into a geometry point
 * @param[in] pose Pose
 * @csqlfn #Pose_to_point(), #Pose_point()
 */
GSERIALIZED *
pose_to_point(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);

  LWPOINT *point;
  if (MEOS_FLAGS_GET_Z(pose->flags))
    point = lwpoint_make3dz(pose_srid(pose), pose->data[0], pose->data[1],
      pose->data[2]);
  else
    point = lwpoint_make2d(pose_srid(pose), pose->data[0], pose->data[1]);
  GSERIALIZED *gs = geo_serialize((LWGEOM *) point);
  lwpoint_free(point);
  return gs;
}

/**
 * @ingroup meos_pose_base_conversion
 * @brief Convert a pose, planar or geodetic, into a geography point
 * @details The point of the pose becomes a geography as #geom_to_geog makes one
 * of a geometry, and #pose_to_point is the conversion the other way, which
 * reads a planar or a geodetic pose as well.
 * @param[in] pose Pose
 * @errval NULL
 * @csqlfn #Pose_to_geog()
 */
GSERIALIZED *
pose_to_geog(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  GSERIALIZED *point = pose_to_point(pose);
  GSERIALIZED *result = geom_to_geog(point);
  pfree(point);
  return result;
}

/**
 * @brief Convert a pose into a geometry point
 */
Datum
datum_pose_point(Datum pose)
{
  return GserializedPGetDatum(pose_to_point(DatumGetPoseP(pose)));
}

/**
 * @brief Convert a pose into a point that is geography when the pose is
 * geodetic and geometry otherwise
 */
Datum
datum_pose_geopoint(Datum pose)
{
  const Pose *p = DatumGetPoseP(pose);
  bool hasz = MEOS_FLAGS_GET_Z(p->flags);
  GSERIALIZED *gs = geopoint_make(p->data[0], p->data[1],
    hasz ? p->data[2] : 0.0, hasz, MEOS_FLAGS_GET_GEODETIC(p->flags),
    pose_srid(p));
  return GserializedPGetDatum(gs);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_pose_conversion
 * @brief Return a geometry multipoint converted from an array of poses
 * @param[in] posearr Array of poses
 * @param[in] count Number of elements in the input array
 * @pre The argument @p count is greater than 1
 */
GSERIALIZED *
posearr_points(Pose **posearr, int count)
{
  assert(posearr); assert(count > 1);
  GSERIALIZED **geoms = palloc(sizeof(GSERIALIZED *) * count);
  /* SRID of the first element of the array */
  int32_t srid = pose_srid(posearr[0]);
  for (int i = 0; i < count; i++)
  {
    int32_t srid_elem = pose_srid(posearr[i]);
    if (! ensure_same_srid(srid, srid_elem))
    {
      for (int j = 0; j < i; j++)
        pfree(geoms[j]);
      pfree(geoms);
      return NULL;
    }
    geoms[i] = pose_to_point(posearr[i]);
  }
  GSERIALIZED *result = geoarr_collect(geoms, count);
  pfree_array((void **) geoms, count);
  return result;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @brief Datum-typed wrappers for the Euler-angle accessors used by the
 * temporal lifting infrastructure (tpose -> tfloat).
 */
/**
 * @brief Datum-typed wrapper of the composition of two poses, used by the
 * temporal lifting infrastructure
 */
Datum
datum_pose_compose(Datum body, Datum frame)
{
  return PointerGetDatum(pose_compose(DatumGetPoseP(body),
    DatumGetPoseP(frame)));
}

/**
 * @brief Datum-typed wrapper of the inverse of a pose, used by the temporal
 * lifting infrastructure
 */
Datum
datum_pose_inverse(Datum pose)
{
  return PointerGetDatum(pose_inverse(DatumGetPoseP(pose)));
}

Datum
datum_pose_yaw(Datum pose)
{
  return Float8GetDatum(pose_yaw(DatumGetPoseP(pose)));
}

Datum
datum_pose_pitch(Datum pose)
{
  return Float8GetDatum(pose_pitch(DatumGetPoseP(pose)));
}

Datum
datum_pose_roll(Datum pose)
{
  return Float8GetDatum(pose_roll(DatumGetPoseP(pose)));
}

/**
 * @ingroup meos_pose_base_accessor
 * @brief Return the orientation quaternion of a pose
 * @details The four components are returned in the order @p W, @p X, @p Y,
 * @p Z, the Hamilton convention in which a 3D pose stores them. This is
 * defined for both dimensions: the orientation of a 2D pose is a turn about
 * the local vertical by its stored angle, which is the quaternion
 * @p (cos(theta/2), 0, 0, sin(theta/2)) that the GeoPose encoder writes for
 * it. The yaw / pitch / roll encoding of the same orientation, the other
 * representation the OGC GeoPose standard prescribes, is returned by
 * #pose_ypr().
 * @param[in] pose Pose
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Pose_quaternion()
 */
double *
pose_quaternion(const Pose *pose, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);

  double *result = palloc(sizeof(double) * 4);
  if (! MEOS_FLAGS_GET_Z(pose->flags))
    pose_ypr_to_quaternion(pose->data[2], 0.0, 0.0, &result[0], &result[1],
      &result[2], &result[3]);
  else
  {
    result[0] = pose->data[3];
    result[1] = pose->data[4];
    result[2] = pose->data[5];
    result[3] = pose->data[6];
  }
  *count = 4;
  return result;
}

/**
 * @ingroup meos_pose_base_accessor
 * @brief Return the orientation of a pose as a yaw / pitch / roll triple,
 * in radians
 * @details The three angles are returned in the order @p yaw, @p pitch,
 * @p roll, the ZYX intrinsic Tait-Bryan decomposition the OGC GeoPose
 * Basic-YPR conformance class prescribes. Like #pose_quaternion(), the other
 * encoding the standard prescribes, this is defined for both dimensions: a
 * 2D pose yaws by its stored angle and neither pitches nor rolls. The angles
 * are in radians, where the GeoPose JSON encoding writes them in degrees.
 * @param[in] pose Pose
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Pose_ypr()
 */
double *
pose_ypr(const Pose *pose, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);

  double *result = palloc(sizeof(double) * 3);
  if (! MEOS_FLAGS_GET_Z(pose->flags))
  {
    result[0] = pose->data[2];
    result[1] = result[2] = 0.0;
  }
  else
    pose_quaternion_to_ypr(pose->data[3], pose->data[4], pose->data[5],
      pose->data[6], &result[0], &result[1], &result[2]);
  *count = 3;
  return result;
}

/**
 * @ingroup meos_pose_base_geopose
 * @brief Return the yaw angle of a pose, in radians
 * @details For a 2D pose this is the stored rotation @p theta, which is by
 * convention the yaw of the body frame. For a 3D pose this is the @p Z
 * component of the (yaw, pitch, roll) ZYX intrinsic Tait-Bryan decomposition
 * of the orientation quaternion (the convention required by OGC GeoPose).
 * @param[in] pose Pose
 * @errval DBL_MAX
 * @csqlfn #Pose_yaw()
 */
double
pose_yaw(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, DBL_MAX);

  if (! MEOS_FLAGS_GET_Z(pose->flags))
    return pose->data[2];
  double yaw, pitch, roll;
  pose_quaternion_to_ypr(pose->data[3], pose->data[4], pose->data[5],
    pose->data[6], &yaw, &pitch, &roll);
  return yaw;
}

/**
 * @ingroup meos_pose_base_geopose
 * @brief Return the pitch angle of a pose, in radians
 * @details A 2D pose has no pitch and returns @p 0. A 3D pose returns the
 * pitch component of the ZYX intrinsic Tait-Bryan decomposition; the
 * @p asin term is clamped to @p [-1, 1] to absorb the small numeric drift
 * @p |q| - 1 that long quaternion compositions can introduce.
 * @param[in] pose Pose
 * @errval DBL_MAX
 * @csqlfn #Pose_pitch()
 */
double
pose_pitch(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, DBL_MAX);

  if (! MEOS_FLAGS_GET_Z(pose->flags))
    return 0.0;
  double yaw, pitch, roll;
  pose_quaternion_to_ypr(pose->data[3], pose->data[4], pose->data[5],
    pose->data[6], &yaw, &pitch, &roll);
  return pitch;
}

/**
 * @ingroup meos_pose_base_geopose
 * @brief Return the roll angle of a pose, in radians
 * @details A 2D pose has no roll and returns @p 0. A 3D pose returns the
 * roll component of the ZYX intrinsic Tait-Bryan decomposition.
 * @param[in] pose Pose
 * @errval DBL_MAX
 * @csqlfn #Pose_roll()
 */
double
pose_roll(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, DBL_MAX);

  if (! MEOS_FLAGS_GET_Z(pose->flags))
    return 0.0;
  double yaw, pitch, roll;
  pose_quaternion_to_ypr(pose->data[3], pose->data[4], pose->data[5],
    pose->data[6], &yaw, &pitch, &roll);
  return roll;
}

/**
 * @ingroup meos_pose_base_geopose
 * @brief Return the shortest-arc angular distance (radians) between two
 * poses' orientations
 * @details For 2D poses this is the shortest-arc difference in @p theta,
 * accounting for the @p (-π, π] wrap. For 3D poses this is the SLERP arc
 * angle @p 2 · acos(|q1 · q2|) under the quaternion double-cover
 * convention (the absolute value gives the shortest of the two equivalent
 * representations). The dot product is clamped to @p [-1, 1] to absorb
 * the small numeric drift @p |q| - 1 that long compositions can
 * introduce.
 * @param[in] pose1,pose2 Poses (must agree on dimension)
 * @errval -1.0
 * @note A distance is never negative, so -1.0 states an error
 */
double
pose_angular_distance(const Pose *pose1, const Pose *pose2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_pose_pose(pose1, pose2) ||
      MEOS_FLAGS_GET_Z(pose1->flags) != MEOS_FLAGS_GET_Z(pose2->flags))
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
      "Cannot compute the angular distance between a 2D and a 3D pose");
    return -1.0;
  }
  if (! MEOS_FLAGS_GET_Z(pose1->flags))
  {
    double d = fabs(pose2->data[2] - pose1->data[2]);
    return (d > M_PI) ? 2.0 * M_PI - d : d;
  }
  /* The dot product of the quaternions in one hemisphere, as the
   * interpolation reads it (#pose3d_quaternion_dot) */
  double sign;
  double dot = pose3d_quaternion_dot(pose1->data + 3, pose2->data + 3, &sign);
  if (dot >= 1.0) return 0.0;
  return 2.0 * acos(dot);
}

/**
 * @brief Apply an affine transformation to a geometry
 * @param[in,out] geom Geometry transformed in place
 * @param[in] a,b,c,d,e,f,g,h,i Rows of the 3x3 linear part
 * @param[in] xoff,yoff,zoff Translation
 */
static void
lwgeom_affine_transform(LWGEOM *geom,
  double a, double b, double c,
  double d, double e, double f,
  double g, double h, double i,
  double xoff, double yoff, double zoff)
{
  AFFINE affine;
  affine.afac =  a;
  affine.bfac =  b;
  affine.cfac =  c;
  affine.dfac =  d;
  affine.efac =  e;
  affine.ffac =  f;
  affine.gfac =  g;
  affine.hfac =  h;
  affine.ifac =  i;
  affine.xoff =  xoff;
  affine.yoff =  yoff;
  affine.zoff =  zoff;
  lwgeom_affine(geom, &affine);
  return;
}

/**
 * @brief Apply to a body-frame geometry the rigid-body transform encoded by a
 * pose, producing the corresponding world-frame geometry
 * @details The transform is @p world = R(q) · body + p, where (p, q) are the
 * pose's position and orientation. It is applied to every coordinate of the
 * geometry, whatever its type, so the shape is carried into the pose's frame
 * unchanged.
 * @param[in] pose Pose
 * @param[in,out] geom Geometry transformed in place
 */
void
lwgeom_apply_pose(const Pose *pose, LWGEOM *geom)
{
  if (! MEOS_FLAGS_GET_Z(pose->flags))
  {
    double a = cos(pose->data[2]);
    double b = sin(pose->data[2]);

    lwgeom_affine_transform(geom,
      a, -b, 0,
      b, a, 0,
      0, 0, 1,
      pose->data[0], pose->data[1], 0);
  }
  else
  {
    double W = pose->data[3];
    double X = pose->data[4];
    double Y = pose->data[5];
    double Z = pose->data[6];

    double a = W*W + X*X - Y*Y - Z*Z;
    double b = 2*X*Y - 2*W*Z;
    double c = 2*X*Z + 2*W*Y;
    double d = 2*X*Y + 2*W*Z;
    double e = W*W - X*X + Y*Y - Z*Z;
    double f = 2*Y*Z - 2*W*X;
    double g = 2*X*Z - 2*W*Y;
    double h = 2*Y*Z + 2*W*X;
    double i = W*W - X*X - Y*Y + Z*Z;

    lwgeom_affine_transform(geom,
      a, b, c,
      d, e, f,
      g, h, i,
      pose->data[0], pose->data[1], pose->data[2]);
  }
  return;
}

/**
 * @ingroup meos_pose_base_geopose
 * @brief Return the world-frame geometry obtained by applying a pose's
 * rigid-body transform to a body-frame geometry
 * @details The transform is @p world = R(q) · body + p where (p, q) are
 * the pose's position and orientation. It is applied to every coordinate of
 * the body geometry, whatever its type, so a shape is carried into the pose's
 * frame with its form unchanged. The pose and the body geometry must have the
 * same dimensionality, and their SRIDs must agree; an unknown SRID on either
 * one adopts the other, and the result carries the SRID they agree on.
 * @param[in] pose Pose
 * @param[in] body Body-frame geometry
 * @errval NULL
 * @csqlfn #Pose_apply_geo()
 */
GSERIALIZED *
pose_apply_geo(const Pose *pose, const GSERIALIZED *body)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(body, NULL);
  if (gserialized_is_empty(body))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The body geometry must not be empty");
    return NULL;
  }
  if (MEOS_FLAGS_GET_Z(pose->flags) != (bool) FLAGS_GET_Z(body->gflags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The pose and the body geometry must have the same dimensionality");
    return NULL;
  }
  /* The pose names the frame the result is expressed in, so the two SRIDs must
   * agree; an unknown one adopts the other */
  int32_t srid;
  if (! ensure_srid_reconcile(gserialized_get_srid(body), pose_srid(pose),
      &srid))
    return NULL;
  /* The LWGEOM of a serialized geometry points into its buffer, and the
   * transform writes the coordinates in place, so the copy is what keeps the
   * body geometry unchanged */
  LWGEOM *lw = lwgeom_from_gserialized(body);
  if (! lw)
    return NULL;
  LWGEOM *world = lwgeom_clone_deep(lw);
  lwgeom_apply_pose(pose, world);
  if (world->bbox)
    lwgeom_refresh_bbox(world);
  lwgeom_set_srid(world, srid);
  GSERIALIZED *result = geo_serialize(world);
  lwgeom_free(lw); lwgeom_free(world);
  return result;
}

/**
 * @brief Datum-typed wrapper used by the temporal lifting infrastructure
 * @details Captures the body geometry as a parameter via @p
 * LiftedFunctionInfo's argument (Datum) array.
 */
Datum
datum_pose_apply_geo(Datum pose, Datum body)
{
  GSERIALIZED *r = pose_apply_geo(DatumGetPoseP(pose),
    DatumGetGserializedP(body));
  return GserializedPGetDatum(r);
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @ingroup meos_pose_base_transf
 * @brief Return the composition of two poses
 * @details A pose names a frame, so composing carries @p body, which is
 * expressed in the frame @p frame names, into the frame @p frame itself is
 * expressed in. Writing @p P_WV for the frame and @p P_VS for the body, the
 * result is @p P_WS. This is the same operation a pose chain folds over its
 * links, so a two-link chain composes to what this returns.
 * @param[in] body Pose expressed in the frame the other one names
 * @param[in] frame Pose naming that frame
 * @errval NULL
 * @csqlfn #Pose_apply_pose()
 */
Pose *
pose_compose(const Pose *body, const Pose *frame)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_pose_pose(frame, body))
    return NULL;

  bool hasz = MEOS_FLAGS_GET_Z(frame->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(frame->flags);
  double result[7];
  pose_compose_values(frame->data, body->data, hasz, geodetic, result);
  return hasz ?
    pose_make_3d(result[0], result[1], result[2], result[3], result[4],
      result[5], result[6], geodetic, pose_srid(frame)) :
    pose_make_2d(result[0], result[1], result[2], geodetic, pose_srid(frame));
}

/**
 * @ingroup meos_pose_base_transf
 * @brief Return the inverse of a pose
 * @details The inverse reverses the frame relationship: where @p pose carries
 * a value from the frame it names into the frame it is expressed in, the
 * inverse carries it back. It is @p R_BA = R_AB^T and
 * @p t_BA = −R_AB^T t_AB, so composing a pose with its inverse gives the
 * identity.
 * @param[in] pose Pose
 * @errval NULL
 * @csqlfn #Pose_inverse()
 */
Pose *
pose_inverse(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  if (MEOS_FLAGS_GET_GEODETIC(pose->flags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The inverse of a pose over a geographic frame is not defined: the "
      "frame it would name is not a frame of the ellipsoid");
    return NULL;
  }

  if (! MEOS_FLAGS_GET_Z(pose->flags))
  {
    /* The rotation of the inverse is the opposite angle, and the position
     * is the current one carried back through it */
    double th = -pose->data[2], s = sin(th), c = cos(th);
    double x = -(c * pose->data[0] - s * pose->data[1]);
    double y = -(s * pose->data[0] + c * pose->data[1]);
    return pose_make_2d(x, y, th, false, pose_srid(pose));
  }

  /* The inverse of a unit quaternion is its conjugate */
  double W = pose->data[3], X = -pose->data[4];
  double Y = -pose->data[5], Z = -pose->data[6];
  double x, y, z;
  quaternion_rotate_vector(W, X, Y, Z, pose->data[0], pose->data[1],
    pose->data[2], &x, &y, &z);
  return pose_make_3d(-x, -y, -z, W, X, Y, Z, false, pose_srid(pose));
}

/*****************************************************************************
 * Rigid motion functions
 *****************************************************************************/

/**
 * @brief Set in @p result the values of a pose read in three dimensions
 * @details A two-dimensional pose lies in the plane z = 0 and its angle turns
 * it about the vertical, so its quaternion is the rotation by that angle about
 * the z axis
 */
static void
pose_values_3d(const double *values, bool hasz, double *result)
{
  if (hasz)
  {
    memcpy(result, values, sizeof(double) * 7);
    return;
  }
  result[0] = values[0];
  result[1] = values[1];
  result[2] = 0.0;
  result[3] = cos(values[2] / 2.0);
  result[4] = 0.0;
  result[5] = 0.0;
  result[6] = sin(values[2] / 2.0);
  return;
}

/**
 * @brief Return a pose moved by the rigid motion a frame states
 * @details The motion carries the pose into the frame, as #pose_compose
 * composes a body with its frame. A two-dimensional pose moved by a
 * three-dimensional frame leaves the plane, so both are read in three
 * dimensions, and a three-dimensional pose reads a two-dimensional frame the
 * same way
 * @param[in] pose Pose
 * @param[in] frame Pose stating the motion
 * @pre The two poses share their SRID and neither is geodetic
 */
Pose *
pose_motion(const Pose *pose, const Pose *frame)
{
  assert(pose); assert(frame);
  bool posez = MEOS_FLAGS_GET_Z(pose->flags);
  bool framez = MEOS_FLAGS_GET_Z(frame->flags);
  double result[7];
  if (posez == framez)
    pose_compose_values(frame->data, pose->data, posez, false, result);
  else
  {
    double p[7], f[7];
    pose_values_3d(pose->data, posez, p);
    pose_values_3d(frame->data, framez, f);
    pose_compose_values(f, p, true, false, result);
  }
  int32_t srid = pose_srid(pose);
  if (posez || framez)
    return pose_make_3d(result[0], result[1], result[2], result[3], result[4],
      result[5], result[6], false, srid);
  return pose_make_2d(result[0], result[1], result[2], false, srid);
}

/**
 * @brief Datum-typed wrapper of the rigid motion of a pose, used by the
 * temporal lifting infrastructure
 */
Datum
datum_pose_motion(Datum pose, Datum frame)
{
  return PointerGetDatum(pose_motion(DatumGetPoseP(pose),
    DatumGetPoseP(frame)));
}

/**
 * @brief Return an angle in the interval ]-pi, pi] a two-dimensional pose
 * accepts
 */
static double
pose_angle_wrap(double angle)
{
  double result = fmod(angle + M_PI, 2.0 * M_PI);
  if (result <= 0.0)
    result += 2.0 * M_PI;
  return result - M_PI;
}

/**
 * @brief Return the pose stating a translation
 * @details A translation with no vertical offset keeps a value in its plane,
 * so its frame is two-dimensional; one with a vertical offset moves it out of
 * the plane
 * @param[in] deltax,deltay,deltaz Offsets
 * @param[in] srid SRID of the value moved
 */
Pose *
pose_motion_translate(double deltax, double deltay, double deltaz,
  int32_t srid)
{
  if (deltaz == 0.0)
    return pose_make_2d(deltax, deltay, 0.0, false, srid);
  return pose_make_3d(deltax, deltay, deltaz, 1.0, 0.0, 0.0, 0.0, false,
    srid);
}

/**
 * @brief Return the pose stating a counter-clockwise rotation about the
 * vertical through a point
 * @details The rotation carries the point @p (x0, y0) to itself, so the
 * position of the frame is that point minus its image by the rotation about
 * the origin
 * @param[in] angle Angle in radians
 * @param[in] x0,y0 Coordinates of the centre of the rotation
 * @param[in] srid SRID of the value moved
 */
Pose *
pose_motion_rotate(double angle, double x0, double y0, int32_t srid)
{
  double s = sin(angle), c = cos(angle);
  return pose_make_2d(x0 - (c * x0 - s * y0), y0 - (s * x0 + c * y0),
    pose_angle_wrap(angle), false, srid);
}

/**
 * @brief Return the pose stating a counter-clockwise rotation about the x
 * axis
 * @param[in] angle Angle in radians
 * @param[in] srid SRID of the value moved
 */
Pose *
pose_motion_rotate_x(double angle, int32_t srid)
{
  return pose_make_3d(0.0, 0.0, 0.0, cos(angle / 2.0), sin(angle / 2.0), 0.0,
    0.0, false, srid);
}

/**
 * @brief Return the pose stating a counter-clockwise rotation about the y
 * axis
 * @param[in] angle Angle in radians
 * @param[in] srid SRID of the value moved
 */
Pose *
pose_motion_rotate_y(double angle, int32_t srid)
{
  return pose_make_3d(0.0, 0.0, 0.0, cos(angle / 2.0), 0.0, sin(angle / 2.0),
    0.0, false, srid);
}

/**
 * @ingroup meos_pose_base_geopose
 * @brief Return a pose whose orientation quaternion has been renormalized
 * to unit norm
 * @details A 2D pose is returned as a copy since its orientation is a single
 * angle that does not drift. A 3D pose has its quaternion divided by its
 * Euclidean norm so that long compositions of SLERPs (or any other path that
 * accumulates floating-point drift in @p |q|) can be brought back to the
 * @p |q| = 1 invariant required by the SLERP and Euler-decomposition code.
 * @param[in] pose Pose
 * @csqlfn #Pose_normalize()
 */
Pose *
pose_normalize(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);

  if (! MEOS_FLAGS_GET_Z(pose->flags))
    return pose_copy(pose);

  double W = pose->data[3], X = pose->data[4];
  double Y = pose->data[5], Z = pose->data[6];
  double norm = sqrt(W * W + X * X + Y * Y + Z * Z);
  if (norm == 0.0)
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
      "Cannot normalize a pose with a zero-norm quaternion");
    return NULL;
  }
  return pose_make_3d(pose->data[0], pose->data[1], pose->data[2],
    W / norm, X / norm, Y / norm, Z / norm,
    MEOS_FLAGS_GET_GEODETIC(pose->flags), pose_srid(pose));
}

/**
 * @ingroup meos_pose_base_transf
 * @brief Return a pose with the precision of the values set to a number of
 * decimal places
 * @details The rotation of a 3D pose is normalized to unit length after its
 * components are rounded
 * @param[in] pose Poses
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Pose_round()
 */
Pose *
pose_round(const Pose *pose, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  /* Set precision of the values */
  Pose *result;
  if (MEOS_FLAGS_GET_Z(pose->flags))
  {
    double x = float8_round(pose->data[0], maxdd);
    double y = float8_round(pose->data[1], maxdd);
    double z = float8_round(pose->data[2], maxdd);
    double W = float8_round(pose->data[3], maxdd);
    double X = float8_round(pose->data[4], maxdd);
    double Y = float8_round(pose->data[5], maxdd);
    double Z = float8_round(pose->data[6], maxdd);
    /* Each component is rounded alone, so the rotation is normalized back
     * to unit length, as #pose_normalize does; a zero quaternion is left to
     * the refusal of #pose_make_3d */
    double norm = sqrt(W * W + X * X + Y * Y + Z * Z);
    if (norm > 0.0)
    {
      W /= norm; X /= norm; Y /= norm; Z /= norm;
    }
    result = pose_make_3d(x, y, z, W, X, Y, Z,
      MEOS_FLAGS_GET_GEODETIC(pose->flags), pose_srid(pose));
  }
  else
  {
    double x = float8_round(pose->data[0], maxdd);
    double y = float8_round(pose->data[1], maxdd);
    double theta = float8_round(pose->data[2], maxdd);
    result = pose_make_2d(x, y, theta, MEOS_FLAGS_GET_GEODETIC(pose->flags),
      pose_srid(pose));
  }
  return result;
}

/**
 * @brief Return a pose with the precision of the values set to a number of
 * decimal places
 * @note Funcion used by the lifting infrastructure
 */
Datum
datum_pose_round(Datum pose, Datum size)
{
  /* Set precision of the values */
  return PointerGetDatum(pose_round(DatumGetPoseP(pose), DatumGetInt32(size)));
}

/**
 * @ingroup meos_pose_base_transf
 * @brief Return an array of poses with the precision of the vales set to a
 * number of decimal places
 * @param[in] posearr Array of poses
 * @param[in] count Number of elements in the array
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Posearr_round()
 */
Pose **
posearr_round(const Pose **posearr, int count, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(posearr, NULL);
  if (! ensure_positive(count) || ! ensure_not_negative(maxdd))
    return NULL;

  Pose **result = palloc(sizeof(Pose *) * count);
  for (int i = 0; i < count; i++)
    result[i] = pose_round(posearr[i], maxdd);
  return result;
}

/*****************************************************************************
 * SRID functions
 *****************************************************************************/

/**
 * @ingroup meos_pose_base_srid
 * @brief Return the SRID
 * @param[in] pose Pose
 * @csqlfn #Pose_srid()
 */
int32_t
pose_srid(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, SRID_INVALID);

  int32_t srid = 0;
  srid = (pose->srid[0] << 16);
  srid = srid | (pose->srid[1] << 8);
  srid = srid | (pose->srid[2]);
  /* Only the first 21 bits are set. Slide up and back to pull
     the negative bits down, if we need them. */
  srid = (srid<<11)>>11;

  /* 0 is our internal unknown value. We'll map back and forth here for now */
  if (srid == 0)
    return SRID_UNKNOWN;
  else
    return srid;
}

/**
 * @ingroup meos_internal_pose_base_srid
 * @brief Set the coordinates of a pose to an SRID
 * @param[in] pose Pose
 * @param[in] srid SRID
 * @csqlfn #Pose_set_srid()
 */
void
pose_set_srid_intl(Pose *pose, int32_t srid)
{
  assert(pose);
  /* 0 is our internal unknown value.
   * We'll map back and forth here for now */
  if (srid == SRID_UNKNOWN)
    srid = 0;
  pose->srid[0] = (srid & 0x001F0000) >> 16;
  pose->srid[1] = (srid & 0x0000FF00) >> 8;
  pose->srid[2] = (srid & 0x000000FF);
}

/**
 * @ingroup meos_pose_base_srid
 * @brief Return a pose with the coordinates set to an SRID
 * @details The invalid SRID is refused and any other SRID is clamped as
 * #geo_set_srid clamps it
 * @param[in] pose Pose
 * @param[in] srid SRID
 * @csqlfn #Pose_set_srid()
 */
Pose *
pose_set_srid(const Pose *pose, int32_t srid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  if (! ensure_srid_valid(srid))
    return NULL;
  Pose *result = pose_copy(pose);
  pose_set_srid_intl(result, clamp_srid(srid));
  return result;
}

/*****************************************************************************/

/**
 * @brief Compose two unit quaternions: out = a * b (Hamilton convention)
 */
void
pose_quaternion_mul(double aw, double ax, double ay, double az,
               double bw, double bx, double by, double bz,
               double *ow, double *ox, double *oy, double *oz)
{
  *ow = aw*bw - ax*bx - ay*by - az*bz;
  *ox = aw*bx + ax*bw + ay*bz - az*by;
  *oy = aw*by - ax*bz + ay*bw + az*bx;
  *oz = aw*bz + ax*by - ay*bx + az*bw;
}

/**
 * @brief Return in the last arguments the unit quaternion of a rotation
 * matrix
 * @details Shepperd's algorithm, taking the branch of the largest diagonal
 * term for numerical stability. It is the matrix step of
 * #pose_enu_to_ecef_quaternion, which calls it.
 * @param[in] R Row-major rotation matrix
 * @param[out] W,X,Y,Z Quaternion
 */
static void
pose_matrix_to_quaternion(const double R[3][3], double *W, double *X,
  double *Y, double *Z)
{
  double trace = R[0][0] + R[1][1] + R[2][2];
  if (trace > 0.0)
  {
    double S = 2.0 * sqrt(1.0 + trace);
    *W = 0.25 * S;
    *X = (R[2][1] - R[1][2]) / S;
    *Y = (R[0][2] - R[2][0]) / S;
    *Z = (R[1][0] - R[0][1]) / S;
  }
  else if (R[0][0] > R[1][1] && R[0][0] > R[2][2])
  {
    double S = 2.0 * sqrt(1.0 + R[0][0] - R[1][1] - R[2][2]);
    *W = (R[2][1] - R[1][2]) / S;
    *X = 0.25 * S;
    *Y = (R[0][1] + R[1][0]) / S;
    *Z = (R[0][2] + R[2][0]) / S;
  }
  else if (R[1][1] > R[2][2])
  {
    double S = 2.0 * sqrt(1.0 + R[1][1] - R[0][0] - R[2][2]);
    *W = (R[0][2] - R[2][0]) / S;
    *X = (R[0][1] + R[1][0]) / S;
    *Y = 0.25 * S;
    *Z = (R[1][2] + R[2][1]) / S;
  }
  else
  {
    double S = 2.0 * sqrt(1.0 + R[2][2] - R[0][0] - R[1][1]);
    *W = (R[1][0] - R[0][1]) / S;
    *X = (R[0][2] + R[2][0]) / S;
    *Y = (R[1][2] + R[2][1]) / S;
    *Z = 0.25 * S;
  }
  return;
}

/**
 * @brief Build the unit quaternion representing the rotation from the
 * East-North-Up basis to the WGS-84 ECEF basis
 * @details The East-North-Up basis is taken at geographic point
 * (@p lat_rad, @p lon_rad). The columns of the matrix are the East, North and
 * Up axes written in the ECEF basis, which is what carries an ENU vector into
 * ECEF:
 *   [ -sin λ     -sin φ · cos λ      cos φ · cos λ ]
 *   [  cos λ     -sin φ · sin λ      cos φ · sin λ ]
 *   [    0            cos φ               sin φ    ]
 * Converted to a quaternion by #pose_matrix_to_quaternion.
 */
void
pose_enu_to_ecef_quaternion(double lat_rad, double lon_rad,
  double *W, double *X, double *Y, double *Z)
{
  double sl = sin(lon_rad), cl = cos(lon_rad);
  double sp = sin(lat_rad), cp = cos(lat_rad);
  /* Row-major 3x3 matrix R[i][j] (R takes ENU column vectors to ECEF) */
  const double R[3][3] = {
    { -sl, -sp * cl, cp * cl },
    {  cl, -sp * sl, cp * sl },
    { 0.0,  cp,      sp      } };
  pose_matrix_to_quaternion(R, W, X, Y, Z);
  return;
}

/* Distance in metres from the position of a pose of the points whose images
 * measure the local linear map of a transformation */
#define POSE_FRAME_STEP 1.0

/**
 * @brief Return true when a reference system is geographic, writing in the
 * last arguments its ellipsoid and the East-North-Up frame at a position
 * @details A geographic system writes the orientation of a pose in the
 * East-North-Up frame at its position. The axes are returned as unit
 * vectors in the geocentric coordinates of the ellipsoid, the rows of
 * @p enu, which are the columns of the matrix of
 * #pose_enu_to_ecef_quaternion. At a pole the longitude of the position
 * names the East axis, as there. Any other system writes an orientation in
 * its coordinate axes.
 * @param[in] srid SRID
 * @param[in] coords Coordinates of the position
 * @param[out] s Ellipsoid
 * @param[out] enu East, North and Up axes
 */
static bool
pose_frame_enu(int32_t srid, const double *coords, SPHEROID *s,
  double enu[3][3])
{
  if (! spheroid_init_from_srid(srid, s))
    return false;
  double lam = coords[0] * (M_PI / 180.0), phi = coords[1] * (M_PI / 180.0);
  double sl = sin(lam), cl = cos(lam), sp = sin(phi), cp = cos(phi);
  enu[0][0] = -sl;      enu[0][1] = cl;       enu[0][2] = 0.0;
  enu[1][0] = -sp * cl; enu[1][1] = -sp * sl; enu[1][2] = cp;
  enu[2][0] = cp * cl;  enu[2][1] = cp * sl;  enu[2][2] = sp;
  return true;
}

/**
 * @brief Write in the last argument a position in the axes of the frame in
 * which a reference system writes orientations
 * @details For a geographic system these are its geocentric coordinates
 * along the East-North-Up axes returned by #pose_frame_enu, for any other
 * system its coordinates
 * @param[in] geo True when the system is geographic
 * @param[in] s Ellipsoid of a geographic system
 * @param[in] enu East-North-Up axes of a geographic system
 * @param[in] coords Coordinates of the position
 * @param[in] hasz True when the position has a Z coordinate
 * @param[out] m Position in the axes of the frame
 */
static void
pose_frame_coords(bool geo, const SPHEROID *s, const double enu[3][3],
  const double *coords, bool hasz, double *m)
{
  if (! geo)
  {
    m[0] = coords[0];
    m[1] = coords[1];
    m[2] = hasz ? coords[2] : 0.0;
    return;
  }
  double x[3];
  geodetic_to_ecef(s, coords[0], coords[1], hasz ? coords[2] : 0.0,
    &x[0], &x[1], &x[2]);
  for (int i = 0; i < 3; i++)
    m[i] = enu[i][0] * x[0] + enu[i][1] * x[1] + enu[i][2] * x[2];
  return;
}

/**
 * @brief Write in the result the orientation of a pose in the frame of the
 * reference system that its position is transformed to
 * @details Around the position of the pose, a change of reference system is
 * a linear map J, its Jacobian, that carries a displacement written in the
 * source frame into one written in the target frame. J is measured with the
 * transformation of the position: the points a step away from the position
 * along each axis of the source frame, on both sides, are transformed, and
 * their differences are written in the axes of the target frame. In a
 * geographic system the steps and the differences are taken in geocentric
 * coordinates, which are metric and continuous across the antimeridian and
 * the poles.
 * The images of the body axes of the pose are the columns of J · R(q). They
 * are made orthonormal from the first: the direction that the body faces is
 * carried exactly, the second axis is the part of its image orthogonal to
 * that direction, and the third completes a right-handed frame. When the map
 * preserves angles, as a conformal projection or the change between
 * geographic and geocentric coordinates do, J is a rotation times a scale
 * and the result is that rotation applied to the orientation. A
 * two-dimensional pose carries its facing direction alone.
 * @param[in] pose Pose
 * @param[in,out] result Pose whose position is the transformed one
 * @param[in] pj Information about the transformation
 */
static bool
pose_orientation_transf_pj(const Pose *pose, Pose *result, const LWPROJ *pj)
{
  bool hasz = MEOS_FLAGS_GET_Z(pose->flags);
  int dim = hasz ? 3 : 2;
  SPHEROID from_s, to_s;
  double from_enu[3][3], to_enu[3][3];
  bool from_geo = pose_frame_enu(pose_srid(pose), pose->data, &from_s,
    from_enu);
  bool to_geo = pose_frame_enu(pose_srid(result), result->data, &to_s,
    to_enu);
  double x0[3];
  if (from_geo)
    geodetic_to_ecef(&from_s, pose->data[0], pose->data[1],
      hasz ? pose->data[2] : 0.0, &x0[0], &x0[1], &x0[2]);

  /* The transformed position, in the axes of the target frame */
  double mc[3];
  pose_frame_coords(to_geo, &to_s, to_enu, result->data, hasz, mc);

  /* J[i][j] is the component along axis i of the target frame of the image
   * of the unit vector along axis j of the source frame */
  double J[3][3] = {{0.0}};
  for (int j = 0; j < dim; j++)
  {
    /* Images of the steps forward and backward, as offsets from the
     * transformed position in the axes of the target frame */
    double d[2][3], norm[2];
    for (int k = 0; k < 2; k++)
    {
      double step = (k == 0) ? POSE_FRAME_STEP : -POSE_FRAME_STEP;
      POINT4D pt;
      if (from_geo)
        ecef_to_geodetic(&from_s, x0[0] + step * from_enu[j][0],
          x0[1] + step * from_enu[j][1], x0[2] + step * from_enu[j][2],
          &pt.x, &pt.y, &pt.z);
      else
      {
        pt.x = pose->data[0];
        pt.y = pose->data[1];
        pt.z = hasz ? pose->data[2] : 0.0;
        ((double *) &pt)[j] += step;
      }
      if (! hasz)
        pt.z = 0.0;
      if (! point4d_transf_pj(&pt, hasz, pj))
        return false;
      double m[3];
      pose_frame_coords(to_geo, &to_s, to_enu, (double *) &pt, hasz, m);
      norm[k] = 0.0;
      for (int i = 0; i < 3; i++)
      {
        d[k][i] = (m[i] - mc[i]) / step;
        norm[k] += d[k][i] * d[k][i];
      }
    }
    /* A step whose image jumps across a seam of the target system, as the
     * antimeridian of a projection, is far longer than the other one, which
     * then measures the map alone */
    for (int i = 0; i < dim; i++)
    {
      if (norm[0] > 4.0 * norm[1])
        J[i][j] = d[1][i];
      else if (norm[1] > 4.0 * norm[0])
        J[i][j] = d[0][i];
      else
        J[i][j] = (d[0][i] + d[1][i]) / 2.0;
    }
  }

  if (! hasz)
  {
    double theta = pose->data[2];
    double c = cos(theta), s = sin(theta);
    /* Image of the direction that the body faces */
    double x = J[0][0] * c + J[0][1] * s;
    double y = J[1][0] * c + J[1][1] * s;
    /* Turn the angle by the one between the direction and its image, so that
     * a direction the map keeps is kept exactly */
    result->data[2] = pose_angle_wrap(theta +
      atan2(c * y - s * x, c * x + s * y));
    return true;
  }

  /* Rotation matrix of the orientation, as #lwgeom_apply_pose writes it */
  double W = pose->data[3], X = pose->data[4], Y = pose->data[5],
    Z = pose->data[6];
  const double R[3][3] = {
    { W*W + X*X - Y*Y - Z*Z, 2*X*Y - 2*W*Z, 2*X*Z + 2*W*Y },
    { 2*X*Y + 2*W*Z, W*W - X*X + Y*Y - Z*Z, 2*Y*Z - 2*W*X },
    { 2*X*Z - 2*W*Y, 2*Y*Z + 2*W*X, W*W - X*X - Y*Y + Z*Z } };
  /* Images of the first two body axes, the columns of J · R(q) */
  double u[3], v[3];
  for (int i = 0; i < 3; i++)
  {
    u[i] = J[i][0] * R[0][0] + J[i][1] * R[1][0] + J[i][2] * R[2][0];
    v[i] = J[i][0] * R[0][1] + J[i][1] * R[1][1] + J[i][2] * R[2][1];
  }
  double nu = sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
  for (int i = 0; i < 3; i++)
    u[i] /= nu;
  double uv = u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
  for (int i = 0; i < 3; i++)
    v[i] -= uv * u[i];
  double nv = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  for (int i = 0; i < 3; i++)
    v[i] /= nv;
  /* The columns of the rotation in the target frame are u, v and their
   * cross product */
  const double Rn[3][3] = {
    { u[0], v[0], u[1] * v[2] - u[2] * v[1] },
    { u[1], v[1], u[2] * v[0] - u[0] * v[2] },
    { u[2], v[2], u[0] * v[1] - u[1] * v[0] } };
  pose_matrix_to_quaternion(Rn, &W, &X, &Y, &Z);
  /* Renormalize and keep the representative a pose stores */
  double n = sqrt(W * W + X * X + Y * Y + Z * Z);
  W /= n; X /= n; Y /= n; Z /= n;
  pose_quaternion_canon(&W, &X, &Y, &Z);
  result->data[3] = W;
  result->data[4] = X;
  result->data[5] = Y;
  result->data[6] = Z;
  return true;
}

/**
 * @brief Return a pose transformed to another SRID
 * @details The position is transformed and the orientation is written in the
 * frame of the target system at the transformed position by
 * #pose_orientation_transf_pj. An orientation whose source or target frame
 * is not known, as the one of a pipeline without a target SRID, is kept.
 * @param[in] pose Pose
 * @param[in] srid_to Target SRID, may be @p SRID_UNKNOWN for pipeline
 * transformation
 * @param[in] pj Information about the transformation
 */
Pose *
pose_transf_pj(const Pose *pose, int32_t srid_to, const LWPROJ *pj)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(pj, NULL);
  bool hasz = MEOS_FLAGS_GET_Z(pose->flags);
  POINT4D p = { pose->data[0], pose->data[1], hasz ? pose->data[2] : 0.0,
    0.0 };
  if (! point4d_transf_pj(&p, hasz, pj))
    return NULL;
  Pose *result = pose_copy(pose);
  result->data[0] = p.x;
  result->data[1] = p.y;
  if (hasz)
    result->data[2] = p.z;
  pose_set_srid_intl(result, srid_to);
  if (pose_srid(pose) != SRID_UNKNOWN && srid_to != SRID_UNKNOWN &&
      ! pose_orientation_transf_pj(pose, result, pj))
  {
    pfree(result);
    return NULL;
  }
  pose_zero_canon(result);
  return result;
}

/**
 * @ingroup meos_pose_base_srid
 * @brief Return a pose transformed to another SRID
 * @param[in] pose Pose
 * @param[in] srid_to Target SRID
 * @csqlfn #Pose_transform()
 */
Pose *
pose_transform(const Pose *pose, int32_t srid_to)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  int32_t srid_from = pose_srid(pose);
  if (! ensure_srid_known(srid_from) || ! ensure_srid_known(srid_to))
    return NULL;
    
  /* Input and output SRIDs are equal, noop */
  if (srid_from == srid_to)
    return pose_copy(pose);

  /* Get the structure with information about the projection */
  LWPROJ *pj;
  if (! lwproj_lookup(srid_from, srid_to, &pj))
    return NULL;

  /* Transform the pose */
  return pose_transf_pj(pose, srid_to, pj);
}

/**
 * @ingroup meos_pose_base_srid
 * @brief Return a pose transformed to another SRID using a
 * pipeline
 * @param[in] pose Pose
 * @param[in] pipelinestr Pipeline string
 * @param[in] srid Target SRID, may be @p SRID_UNKNOWN
 * @param[in] is_forward True when the transformation is forward
 * @csqlfn #Pose_transform_pipeline()
 */
Pose *
pose_transform_pipeline(const Pose *pose, const char *pipelinestr,
  int32_t srid, bool is_forward)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(pipelinestr, NULL);
  if (! ensure_srid_known(srid))
    return NULL;

  /* There is NO test verifying whether the input and output SRIDs are equal */

  /* Get the structure with information about the projection */
  LWPROJ *pj = lwproj_from_str_pipeline(pipelinestr, is_forward);
  if (! pj)
    return NULL;

  /* Transform the pose */
  Pose *result = pose_transf_pj(pose, srid, pj);

  /* Transform the pose */
  proj_destroy(pj->pj); pfree(pj);
  return result;
}

/*****************************************************************************
 * Distance function
 *****************************************************************************/

/**
 * @brief Return the flags selecting the distance of two spatial values: two
 * values with Z are measured in 3D and a geodetic value on the model of the earth
 * @param[in] gs1,gs2 Spatial values
 */
static int16
pose_geo_distance_flags(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  int16 flags = 0;
  MEOS_FLAGS_SET_Z(flags, FLAGS_GET_Z(gs1->gflags) && FLAGS_GET_Z(gs2->gflags));
  MEOS_FLAGS_SET_GEODETIC(flags, FLAGS_GET_GEODETIC(gs1->gflags));
  return flags;
}

/**
 * @brief Return the distance between the point or the trajectory of a pose and
 * another spatial value, as the temporal distance of #tdistance_tpose_geo does
 * @param[in] gs1,gs2 Spatial values
 */
double
pose_geo_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  return DatumGetFloat8(datum_geo_distance(PointerGetDatum(gs1),
    PointerGetDatum(gs2), pose_geo_distance_flags(gs1, gs2), true));
}

/**
 * @brief Return the distance between the two poses
 * @details The two points are measured by #datum_pt_distance
 */
Datum
pose_distance(Datum pose1, Datum pose2)
{
  GSERIALIZED *gs1 = DatumGetGserializedP(datum_pose_geopoint(pose1));
  GSERIALIZED *gs2 = DatumGetGserializedP(datum_pose_geopoint(pose2));
  Datum result = datum_pt_distance(PointerGetDatum(gs1), PointerGetDatum(gs2),
    pose_geo_distance_flags(gs1, gs2), true);
  pfree(gs1); pfree(gs2);
  return result;
}

/**
 * @ingroup meos_pose_base_dist
 * @brief Return the distance between two poses
 * @note Operands of different dimensions read the dimensions both have
 * @errval -1.0
 * @csqlfn #Distance_pose_pose()
 */
double
distance_pose_pose(const Pose *pose1, const Pose *pose2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose1, -1.0); VALIDATE_NOT_NULL(pose2, -1.0);
  if (! ensure_same_srid(pose_srid(pose1), pose_srid(pose2)))
    return -1.0;
  /* The following function assumes that all validity tests have been done */
  return DatumGetFloat8(pose_distance(PointerGetDatum(pose1),
    PointerGetDatum(pose2)));
}

/**
 * @ingroup meos_internal_pose_dist
 * @brief Return the distance between two poses
 * @param[in] pose1,pose2 Poses
 * @note The function assumes that all validity tests have been previously done
 */
Datum
datum_pose_distance(Datum pose1, Datum pose2)
{
  /* #pose_distance yields the distance already encoded as a Datum, so the
   * value is passed on rather than encoded a second time */
  return pose_distance(pose1, pose2);
}

/*****************************************************************************/

/**
 * @ingroup meos_pose_base_dist
 * @brief Return the distance between a pose and a geometry
 * @note Operands of different dimensions read the dimensions both have
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 * @csqlfn #Distance_pose_geo() #Distance_geo_pose()
 */
double
distance_pose_geo(const Pose *pose, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_pose_geo(pose, gs))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs))
    return -1.0;
  if (MEOS_FLAGS_GET_GEODETIC(pose->flags) != FLAGS_GET_GEODETIC(gs->gflags))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Operation on mixed planar and geodetic coordinates");
    return -1.0;
  }

  GSERIALIZED *geo = DatumGetGserializedP(
    datum_pose_geopoint(PointerGetDatum(pose)));
  double result = pose_geo_distance(geo, gs);
  pfree(geo);
  return result;
}

/**
 * @ingroup meos_pose_base_dist
 * @brief Return the distance between a pose and a spatiotemporal box
 * @errval -1.0
 * @csqlfn #NAD_pose_stbox() #NAD_stbox_pose()
 */
double
distance_pose_stbox(const Pose *pose, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_pose_stbox(pose, bbox))
    return -1.0;

  GSERIALIZED *geo1 = DatumGetGserializedP(
    datum_pose_geopoint(PointerGetDatum(pose)));
  GSERIALIZED *geo2 = stbox_geo(bbox);
  double result = pose_geo_distance(geo1, geo2);
  pfree(geo1); pfree(geo2); 
  return result;
}

/*****************************************************************************
 * Comparison functions for defining B-tree indexes
 *****************************************************************************/

/**
 * @ingroup meos_pose_base_comp
 * @brief Return true if the first pose is equal to the second one
 * @param[in] pose1,pose2 Poses
 * @csqlfn #Pose_eq()
 */
bool
pose_eq(const Pose *pose1, const Pose *pose2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose1, false); VALIDATE_NOT_NULL(pose2, false);

  if (MEOS_FLAGS_GET_Z(pose1->flags) != MEOS_FLAGS_GET_Z(pose2->flags) ||
      MEOS_FLAGS_GET_GEODETIC(pose1->flags) !=
        MEOS_FLAGS_GET_GEODETIC(pose2->flags) ||
      pose_srid(pose1) != pose_srid(pose2))
    return false;
  bool result = (
    float8_eq(pose1->data[0], pose2->data[0]) &&
    float8_eq(pose1->data[1], pose2->data[1]) &&
    float8_eq(pose1->data[2], pose2->data[2])
  );
  if (MEOS_FLAGS_GET_Z(pose1->flags))
    result &= (
      float8_eq(pose1->data[3], pose2->data[3]) &&
      float8_eq(pose1->data[4], pose2->data[4]) &&
      float8_eq(pose1->data[5], pose2->data[5]) &&
      float8_eq(pose1->data[6], pose2->data[6])
    );
  return result;
}

/**
 * @ingroup meos_pose_base_comp
 * @brief Return true if the first pose is not equal to the second one
 * @param[in] pose1,pose2 Poses
 * @csqlfn #Pose_ne()
 */
bool
pose_ne(const Pose *pose1, const Pose *pose2)
{
  return ! pose_eq(pose1, pose2);
}

/**
 * @ingroup meos_pose_base_comp
 * @brief Return -1, 0, or 1 depending on whether the first pose
 * is less than, equal to, or greater than the second one
 * @details The poses are ordered by their dimension, planar first, then by
 * whether they are geodetic, then by their SRID, then by their position and
 * their orientation, value by value as they are stored, -0.0 and 0.0 being
 * equal. A pose holds finite numbers, as every input of MEOS requires, so
 * the order is total and holds two poses equal exactly when #pose_eq does, which their
 * sort key (#pose_sortkey_put) requires
 * @param[in] pose1,pose2 Poses
 * @errval INT_MAX
 * @csqlfn #Pose_cmp()
 */
int
pose_cmp(const Pose *pose1, const Pose *pose2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose1, INT_MAX); VALIDATE_NOT_NULL(pose2, INT_MAX);

  /* Compare first the dimension, then whether the poses are geodetic, then
     the SRID, then the position, then the orientation */
  bool hasz1 = MEOS_FLAGS_GET_Z(pose1->flags),
       hasz2 = MEOS_FLAGS_GET_Z(pose2->flags);
  if (hasz1 != hasz2)
    return (hasz1 ? 1 : -1);
  bool geodetic1 = MEOS_FLAGS_GET_GEODETIC(pose1->flags),
       geodetic2 = MEOS_FLAGS_GET_GEODETIC(pose2->flags);
  if (geodetic1 != geodetic2)
    return (geodetic1 ? 1 : -1);

  int32_t srid1 = pose_srid(pose1),
        srid2 = pose_srid(pose2);
  if (srid1 < srid2)
    return -1;
  else if (srid1 > srid2)
    return 1;

  int count = hasz1 ? 7 : 3;
  for (int i = 0; i < count; i++)
  {
    if (pose1->data[i] < pose2->data[i])
      return -1;
    if (pose1->data[i] > pose2->data[i])
      return 1;
  }
  return 0;
}

/**
 * @brief Return the number of bytes of the sort key of a pose
 * @param[in] pose Pose
 */
size_t
pose_sortkey_size(const Pose *pose)
{
  assert(pose);
  int count = MEOS_FLAGS_GET_Z(pose->flags) ? 7 : 3;
  return 2 * datum_sortkey_size(T_BOOL) + datum_sortkey_size(T_INT4) +
    count * datum_sortkey_size(T_FLOAT8);
}

/**
 * @brief Write the sort key of a pose
 * @details A sort key is a string of bytes computed from a value so that
 * comparing the keys of two values byte by byte, as unsigned bytes and with a
 * key that is a prefix of a longer one coming first, gives the order of
 * #pose_cmp, and two keys are identical exactly when #pose_eq holds. An
 * engine that sorts, groups or joins values by comparing their bytes, as the
 * collation of MobilityDuck does and as MobilitySpark and MobilityFlink do,
 * then answers as MobilityDB does without calling MEOS for each comparison.
 * The key is computed for such an operation and never stored: a pose is
 * stored and exchanged in its well-known binary form.
 *
 * The key holds the fields in the order #pose_cmp compares them: whether the
 * pose is spatial and whether it is geodetic as one byte each, the SRID as a
 * 4-byte integer, then the 3 values of a planar pose (x, y and the angle) or
 * the 7 values of a spatial one (x, y, z and the quaternion) as 8-byte
 * doubles, each written as #datum_sortkey_put writes a Boolean, an integer
 * or a double: big endian with the sign bit flipped, -0.0 written as 0.0 and
 * every NaN as one NaN placed above infinity. Its length, which depends on
 * the dimension, is #pose_sortkey_size
 * @param[in] pose Pose
 * @param[out] out Buffer of #pose_sortkey_size bytes
 * @return The first byte after the key
 */
uint8_t *
pose_sortkey_put(const Pose *pose, uint8_t *out)
{
  assert(pose); assert(out);
  bool hasz = MEOS_FLAGS_GET_Z(pose->flags);
  datum_sortkey_put(BoolGetDatum(hasz), T_BOOL, out);
  out += datum_sortkey_size(T_BOOL);
  datum_sortkey_put(BoolGetDatum(MEOS_FLAGS_GET_GEODETIC(pose->flags)),
    T_BOOL, out);
  out += datum_sortkey_size(T_BOOL);
  datum_sortkey_put(Int32GetDatum(pose_srid(pose)), T_INT4, out);
  out += datum_sortkey_size(T_INT4);
  size_t n = datum_sortkey_size(T_FLOAT8);
  for (int i = 0; i < (hasz ? 7 : 3); i++)
  {
    datum_sortkey_put(Float8GetDatum(pose->data[i]), T_FLOAT8, out);
    out += n;
  }
  return out;
}

/**
 * @ingroup meos_pose_base_comp
 * @brief Return true if the first pose is less than the second one
 * @param[in] pose1,pose2 Poses
 * @csqlfn #Pose_lt()
 */
bool
pose_lt(const Pose *pose1, const Pose *pose2)
{
  return pose_cmp(pose1, pose2) < 0;
}

/**
 * @ingroup meos_pose_base_comp
 * @brief Return true if the first pose is less than or equal to the second one
 * @param[in] pose1,pose2 Poses
 * @csqlfn #Pose_le()
 */
bool
pose_le(const Pose *pose1, const Pose *pose2)
{
  return pose_cmp(pose1, pose2) <= 0;
}

/**
 * @ingroup meos_pose_base_comp
 * @brief Return true if the first pose is greater than the second one
 * @param[in] pose1,pose2 Poses
 * @csqlfn #Pose_gt()
 */
bool
pose_gt(const Pose *pose1, const Pose *pose2)
{
  return pose_cmp(pose1, pose2) > 0;
}

/**
 * @ingroup meos_pose_base_comp
 * @brief Return true if the first pose is greater than or equal to the second
 * one
 * @param[in] pose1,pose2 Poses
 * @csqlfn #Pose_ge()
 */
bool
pose_ge(const Pose *pose1, const Pose *pose2)
{
  return pose_cmp(pose1, pose2) >= 0;
}

/*****************************************************************************
 * Function for defining hash indexes
 * The function reuses the approach for span types for combining the hash of
 * the lower and upper bounds.
 *****************************************************************************/

/* Prototype for liblwgeom/lookup3.c */
/* key = the key to hash */
/* length = length of the key */
/* pc = IN: primary initval, OUT: primary hash */
/* pb = IN: secondary initval, OUT: secondary hash */
void hashlittle2(const void *key, size_t length, uint32_t *pc, uint32_t *pb);

/**
 * @ingroup meos_pose_base_comp
 * @brief Return the 32-bit hash value of a pose
 * @param[in] pose Pose
 * @errval UINT32_MAX
 * @csqlfn #Pose_hash()
 */
uint32
pose_hash(const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, UINT32_MAX);

  /* Use same code as gserialized2_hash */
  int32_t hval;
  int32_t pb = 0, pc = 0;
  /* Point to just the type/coordinate part of buffer */
  size_t hsz1 = 8; /* varsize (4) + flags (1) + srid(3) */
  const uint8_t *b1 = (const uint8_t *) pose + hsz1;
  /* Calculate size of type/coordinate buffer */
  size_t sz1 = VARSIZE(pose);
  size_t bsz1 = sz1 - hsz1;
  /* Calculate size of srid/type/coordinate buffer */
  int32_t srid = pose_srid(pose);
  size_t bsz2 = bsz1 + sizeof(int);
  uint8_t *b2 = palloc(bsz2);
  /* Copy srid into front of combined buffer */
  memcpy(b2, &srid, sizeof(int));
  /* Copy type/coordinates into rest of combined buffer */
  memcpy(b2 + sizeof(int), b1, bsz1);
  /* Hash combined buffer */
  hashlittle2(b2, bsz2, (uint32_t *) &pb, (uint32_t *) &pc);
  pfree(b2);
  hval = pb ^ pc;
  return hval;
}

/**
 * @ingroup meos_pose_base_comp
 * @brief Return the 64-bit hash value of a pose using a seed
 * @param[in] pose Pose
 * @param[in] seed Seed
 * csqlfn hash_extended
 * @csqlfn #Pose_hash_extended()
 * @errval UINT64_MAX
 */
uint64
pose_hash_extended(const Pose *pose, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, UINT64_MAX);
  /* PostGIS provides no extended hash function */
  return DatumGetUInt64(hash_any_extended(
    (unsigned char *) VARDATA_ANY(pose), VARSIZE_ANY_EXHDR(pose), seed));
}

/*****************************************************************************/
