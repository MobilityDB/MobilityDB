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

/**
 * @brief Return the dot product of the quaternions of a 3D pose segment, the
 * second brought to the hemisphere of the first, and set in @p sign the sign
 * that brings it there
 * @details The hemisphere that the relative rotation of a segment
 * (#pose3d_relative_halfangle) and the 3D meeting (#pose3dsegm_meet_place) read,
 * and with them the interpolation, the angle between two poses and the travel
 * of a rigid geometry. The sign
 * is that of the exact dot product, -1 where it is negative: the sum of the
 * four products in doubles decides it where it lies beyond the bound of its
 * rounding, and the exact sum (#square_products_sign) elsewhere, so that the
 * hemisphere, and with it the direction of the turn, is that of the stored
 * quaternions
 * @param[in] q1,q2 The quaternions (W, X, Y, Z)
 * @param[out] sign 1, or -1 where the exact dot product is negative
 */
double
pose3d_quaternion_dot(const double *q1, const double *q2, double *sign)
{
  double dot = q1[0] * q2[0] + q1[1] * q2[1] + q1[2] * q2[2] + q1[3] * q2[3];
  double mag = fabs(q1[0] * q2[0]) + fabs(q1[1] * q2[1]) +
    fabs(q1[2] * q2[2]) + fabs(q1[3] * q2[3]);
  /* The filter of #point_segment_dot_sign_inputs, then the exact sign */
  double bound = 8.0 * DBL_EPSILON * mag + DBL_MIN;
  int sg;
  if (isfinite(bound) && fabs(dot) > bound)
    sg = (dot > 0.0) - (dot < 0.0);
  else
  {
    const double factor[4] = {1.0, 1.0, 1.0, 1.0};
    sg = square_products_sign(q1, q2, factor, 4);
  }
  *sign = (sg < 0) ? -1.0 : 1.0;
  return (sg < 0) ? - dot : dot;
}

/**
 * @brief Return the half-angle by which a 3D pose segment turns, setting in
 * @p pw and @p pv its relative rotation `s q2 q1*` in doubles
 * @details The rotation of the segment, the second quaternion brought to the
 * hemisphere of the first by the exact sign of their dot product
 * (#pose3d_quaternion_dot), turns about the axis @p pv by twice
 * `atan2(|pv|, pw)`, in [0, 90] degrees, the angle #posesegm_interpolate
 * turns by at one rate and the angle between the two orientations
 * (#pose_angular_distance)
 * @param[in] q1,q2 The quaternions (W, X, Y, Z)
 * @param[out] pw,pv The scalar and vector parts of the relative rotation
 * @param[out] pnorm The norm of @p pv, where not NULL
 */
double
pose3d_relative_halfangle(const double *q1, const double *q2, double *pw,
  double *pv, double *pnorm)
{
  double s;
  (void) pose3d_quaternion_dot(q1, q2, &s);
  /* (s q2) q1*, the conjugate of q1 negating its vector part */
  pose_quaternion_mul(s * q2[0], s * q2[1], s * q2[2], s * q2[3], q1[0],
    - q1[1], - q1[2], - q1[3], pw, &pv[0], &pv[1], &pv[2]);
  double sv = sqrt(pv[0] * pv[0] + pv[1] * pv[1] + pv[2] * pv[2]);
  if (pnorm)
    *pnorm = sv;
  return atan2(sv, *pw);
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
     * #pose2dsegm_meet_place reads it: the difference of two distinct doubles
     * is never 0. It turns the shortest way, a half turn counter-clockwise,
     * the way decided on the exact difference of its angles
     * (#angle_step_turns), as #pose2dsegm_meet_place decides it */
    int turns = angle_step_turns(start->data[2], end->data[2]);
    if (theta_delta == 0.0)
      theta = start->data[2];
    else if (turns == 0)
      theta = start->data[2] + theta_delta * ratio;
    else if (turns < 0)
      theta = end->data[2] + (2 * M_PI - theta_delta) * (1 - ratio);
    else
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
    /* The rotation turns about one axis at one rate by the half-angle
     * alpha of the relative rotation p = (pw, pv) = s q2 q1*, s the
     * hemisphere of q2 (#pose3d_quaternion_dot): the pose at the ratio is
     * (cos(ratio alpha), sin(ratio alpha) pv / |pv|) q1, at every angle */
    const double *q1 = start->data + 3;
    double pw, pv[3], sv;
    double alpha = pose3d_relative_halfangle(q1, end->data + 3, &pw, pv,
      &sv);
    double W = q1[0], X = q1[1], Y = q1[2], Z = q1[3];
    if (sv > 0.0)
    {
      double phi = ratio * alpha;
      double c = cos(phi), k = sin(phi) / sv;
      pose_quaternion_mul(c, k * pv[0], k * pv[1], k * pv[2], q1[0], q1[1],
        q1[2], q1[3], &W, &X, &Y, &Z);
    }
    /* The constructor stores the unit quaternion of the product
     * (#pose_quaternion_unit) */
    result = pose_make_3d(x, y, z, W, X, Y, Z,
      MEOS_FLAGS_GET_GEODETIC(start->flags), pose_srid(start));
  }
  return result;
}

/**
 * @brief Return the step of the angle of a 2D pose segment,
 * `a1 - a0 + turns T`, exactly
 */
const DyadicWide *
pose2d_step_wide(DyadicWideArena *ar, double a0, double a1, int64 turns)
{
  const DyadicWide *d = dyadic_wide_add_double(ar,
    dyadic_wide_of_double(ar, a1), a0, -1);
  if (turns == 0)
    return d;
  return dyadic_wide_add(ar, d, dyadic_wide_mul(ar,
    dyadic_wide_of_int64(ar, turns), dyadic_wide_of_double(ar, 2.0 * M_PI)));
}

/*****************************************************************************
 * The exact parameter of a 3D pose
 *
 * A 3D pose segment from q1 to q2 turns about one axis at one rate
 * (#posesegm_interpolate): with p = s q2 q1* = (w, v), s the sign of the exact
 * dot product of q1 and q2, the pose at the ratio t is
 * (cos(t alpha), sin(t alpha) v / |v|) q1, alpha = atan2(|v|, w), the
 * half-angle of p, in [0, 90] degrees. A quaternion q, brought to the
 * hemisphere of q1, lies on that curve at the ratio t where its relative
 * rotation pn = q q1* = (wn, vn) turns about the same axis in the same
 * direction, vn = lambda v with lambda >= 0, and by the half-angle t alpha.
 * Every component of p and pn is a sum of products of the stored doubles,
 * held exactly, so the axis is two exact signs, and whether the half-angles
 * are in the ratio t = p / q is decided in the imaginary quadratic field
 * F = Q(sqrt(-S)), S = v . v (#atan2_ratio_eq_exact): z = w + sqrt(-S)
 * and zn = S wn + (vn . v) sqrt(-S) have the arguments alpha and alpha_n, and
 * q alpha_n = p alpha holds where zn^(2q) conj(z)^(2p) is a positive real
 * number of F and |q alpha_n - p alpha| < 90 degrees, which certified bounds
 * on the two angles tell.
 *
 * The exponents are bounded where e = z / conj(z) = e^(2 i alpha) is not a
 * root of unity. With gcd(p, q) = 1, en^q = e^p gives u in F with en = u^p
 * and e = u^q, so the absolute heights satisfy h(e) = q h(u). The primitive
 * polynomial of e is A x^2 - B x + A, A and B the integers w^2 + S and
 * 2 (w^2 - S) brought to coprime terms, and both its roots lie on the unit
 * circle, so h(e) = log(A) / 2. A number u of F on the unit circle that is not
 * a root of unity is not an algebraic integer (Kronecker's theorem: an
 * algebraic integer all of whose conjugates lie on the unit circle is a root
 * of unity), so its primitive polynomial has a leading coefficient of at least
 * 2 and h(u) >= log 2 / 2. Hence q <= log2(A): a ratio of the position with a
 * larger denominator is not the parameter of the rotation, and p is bounded
 * the same way by en. By Niven's theorem e is a root of unity, its cosine
 * (w^2 - S) / (w^2 + S) being rational, only where that cosine is 1, 1/2, 0,
 * -1/2 or -1, 2 alpha being 0, 60, 90, 120 or 180 degrees, recognized
 * exactly; two such angles compare in integers.
 *
 * The arithmetic of F is the shared tower of square roots (#Tower) at depth
 * 1, a + b sqrt(-S), in a wide #DyadicCtx, and the ratio of the position is
 * recognized as p / q by #wide_frac_small_denominator.
 *****************************************************************************/

/* Set @p r to the rotation `b a*` of an exact quaternion @p b relative to
 * @p a, @p b brought to the hemisphere of @p a by the exact sign of their dot
 * product where @p hemi, 1 at 0 */
void
pose3d_rotation_relative(DyadicWideArena *ar, DyadicWide *const *a,
  DyadicWide *const *b, bool hemi, DyadicWide **r)
{
  DyadicWide *bs[4];
  bool neg = hemi && wide_sign(wide_dot(ar, b, a, 4)) < 0;
  for (int i = 0; i < 4; i++)
    bs[i] = neg ? dyadic_wide_neg(ar, b[i]) : b[i];
  wide_quat_mul(ar, bs, a, true, r);
  return;
}

/**
 * @brief Set @p r to the relative rotation `b a*` of two quaternions,
 * exactly, @p b already brought to the hemisphere of @p a
 * @details The quaternion product of @p b and the conjugate of @p a
 * (#pose3d_rotation_relative), each component a sum of products of doubles;
 * its scalar part is the dot product of the two, at least 0
 * @param[in] ar Arena of the result
 * @param[in] a,b The quaternions (W, X, Y, Z)
 * @param[out] r The components (W, X, Y, Z) of the relative rotation
 */
static void
pose3d_relative_wide(DyadicWideArena *ar, const double *a, const double *b,
  DyadicWide **r)
{
  DyadicWide *aw[4], *bw[4];
  wide_vec_of_double(ar, a, aw, 4);
  wide_vec_of_double(ar, b, bw, 4);
  pose3d_rotation_relative(ar, aw, bw, false, r);
  return;
}

/**
 * @brief Return true where two relative rotations turn about one axis in one
 * direction, decided exactly: the cross product of their vector parts is 0
 * and, where the first turns, their dot product is positive
 * @param[in] ar The arena of the exact numbers
 * @param[in] pn,pd The relative rotations (W, X, Y, Z), exact
 */
static bool
pose3d_same_axis(DyadicWideArena *ar, DyadicWide *const *pn,
  DyadicWide *const *pd)
{
  DyadicWide *n[3];
  wide_cross3(ar, pn + 1, pd + 1, n);
  return wide_vec_is_zero(n, 3) && (wide_vec_is_zero(pn + 1, 3) ||
    wide_sign(wide_dot(ar, pn + 1, pd + 1, 3)) > 0);
}

/* The second vector `(0, v) q` spanning the plane of a turn about the axis
 * @p v from @p q (#wide_quat_mul) */
static void
pose3d_turn_plane(DyadicWideArena *ar, DyadicWide *const *v,
  DyadicWide *const *q, DyadicWide **r)
{
  DyadicWide *v0[4] = {dyadic_wide_of_int64(ar, 0), v[0], v[1], v[2]};
  wide_quat_mul(ar, v0, q, false, r);
  return;
}

/**
 * @brief Set @p r to the rotation of @p q2 relative to @p q1, the second
 * brought to the hemisphere of the first (#pose3d_rotation_relative)
 */
static void
pose3d_relative_hemi(DyadicWideArena *ar, const double *q1, const double *q2,
  DyadicWide **r)
{
  DyadicWide *a[4], *b[4];
  wide_vec_of_double(ar, q1, a, 4);
  wide_vec_of_double(ar, q2, b, 4);
  pose3d_rotation_relative(ar, a, b, true, r);
  return;
}

/* Set the squares of the norms of the vector parts of a place */
void
pose3d_turn_ratio_norms(DyadicWideArena *ar, Pose3dTurnRatio *r)
{
  r->Sn = wide_dot(ar, r->pn + 1, r->pn + 1, 3);
  r->S = wide_dot(ar, r->pd + 1, r->pd + 1, 3);
  return;
}

/**
 * @brief Return the sign of `alpha_n - t alpha_d`, the half-angles of two
 * rotations about one axis in one direction against the ratio @p t, or 2
 * where it is not decided: the bounded pairs of doubles of the two angles
 * (#atan2_ratio_cmp, its first tier) separate most ratios that differ, the
 * field of the rotation decides whether the ratio holds
 * (#atan2_ratio_eq_exact), so that a ratio which holds is never read at a
 * precision raised in vain, and certified enclosures of the angles give the
 * sign of one that does not
 * @param[in] ctx The wide context of the exact numbers
 * @param[in] pn,pd The relative rotations (W, X, Y, Z), exact, `vd` not 0
 * @param[in] Sn,S The squares of the norms of their vector parts
 * @param[in] t The ratio, in [0, 1], its denominator positive
 * @param[in] tval That ratio, as a long double
 */
static int
pose3d_halfangle_ratio_cmp(DyadicCtx *ctx, DyadicWide *const *pn,
  DyadicWide *const *pd, const DyadicWide *Sn, const DyadicWide *S,
  const WideFrac *t, long double tval)
{
  DyadicWideArena *ar = &ctx->warena;
  if (Sn->sign != 0)
  {
    int result = atan2_ratio_cmp(S, pd[0], Sn, pn[0], t, 0);
    if (result != 2)
      return result;
  }
  /* The vector parts are parallel in one direction, so |vn| |vd| = vn . vd */
  if (atan2_ratio_eq_exact(ctx, S, pd[0], Sn, pn[0],
      wide_dot(ar, pn + 1, pd + 1, 3), t, tval))
    return 0;
  return (Sn->sign != 0) ?
    atan2_ratio_cmp(S, pd[0], Sn, pn[0], t, ANGLE_LAST_BITS) : 2;
}

/* True where the rotation of a place turns about the axis of its turn, in
 * its direction, by more than 0 (#pose3d_same_axis) */
static bool
pose3d_turn_ratio_on(DyadicWideArena *ar, const Pose3dTurnRatio *r)
{
  return r->Sn->sign != 0 && pose3d_same_axis(ar, r->pn, r->pd);
}

/* True where the half-angle of the rotation of a place lies below that of
 * its turn: sin(alpha - alpha_n) > 0, the sign of `S wn - (vn . vd) wd`, and
 * always for a half turn */
static bool
pose3d_turn_ratio_below(DyadicWideArena *ar, const Pose3dTurnRatio *r)
{
  if (r->halfturn)
    return true;
  return dyadic_wide_cmp(dyadic_wide_mul(ar, r->S, r->pn[0]),
    dyadic_wide_mul(ar, wide_dot(ar, r->pn + 1, r->pd + 1, 3),
    r->pd[0])) > 0;
}

/* The terms `(S, wd)` of the half-angle `atan2(sqrt(S), wd)` of the turn of
 * a place, `(0, -1)` for a half turn of 180 degrees */
static void
pose3d_turn_ratio_den(DyadicWideArena *ar, const Pose3dTurnRatio *r,
  const DyadicWide **S, const DyadicWide **wd)
{
  *S = r->halfturn ? dyadic_wide_of_int64(ar, 0) : r->S;
  *wd = r->halfturn ? dyadic_wide_of_int64(ar, -1) : r->pd[0];
  return;
}

/**
 * @brief Return the sign of the ratio of a place on a turn minus @p t, or 2
 * where it is not decided
 * @details The ratio of two half-angles is compared by
 * #pose3d_halfangle_ratio_cmp. Against a half turn, the half-angle is
 * compared with `180 t` (#atan2_ratio_cmp, the half turn atan2(0, -1)), and
 * the ratio is rational exactly where twice the half-angle is a whole number
 * of degrees of a root of unity (#atan2_niven_class_signed), compared in
 * integers
 * @param[in] ctx The wide context of the exact numbers
 * @param[in] r The place
 * @param[in] t The ratio, in [0, 1], its denominator positive
 * @param[in] tval That ratio, as a long double
 */
static int
pose3d_turn_ratio_cmp(DyadicCtx *ctx, const Pose3dTurnRatio *r,
  const WideFrac *t, long double tval)
{
  if (! r->halfturn)
    return pose3d_halfangle_ratio_cmp(ctx, r->pn, r->pd, r->Sn, r->S, t,
      tval);
  DyadicWideArena *ar = &ctx->warena;
  const DyadicWide *S, *wd;
  pose3d_turn_ratio_den(ar, r, &S, &wd);
  int result = atan2_ratio_cmp(S, wd, r->Sn, r->pn[0], t, 0);
  if (result != 2)
    return result;
  int k = atan2_niven_class_signed(ar, r->pn[0], r->Sn);
  if (k >= 0)
  {
    WideFrac q = wide_frac_of_int64(ar, k, 360);
    return wide_frac_cmp(ar, &q, t);
  }
  return atan2_ratio_cmp(S, wd, r->Sn, r->pn[0], t, ANGLE_LAST_BITS);
}

/* The ratio of a place as a long double, the estimate a search of its
 * instant starts from */
static long double
pose3d_turn_ratio_value(const Pose3dTurnRatio *r)
{
  long double an = atan2l(sqrtl(dyadic_wide_approx(r->Sn)),
    dyadic_wide_approx(r->pn[0]));
  long double ad = r->halfturn ? (long double) M_PI :
    atan2l(sqrtl(dyadic_wide_approx(r->S)), dyadic_wide_approx(r->pd[0]));
  return an / ad;
}

/*****************************************************************************
 * Meeting of two 3D pose segments
 *
 * A 3D pose segment turns its quaternion q1 about the axis of its rotation
 * pd = s q2 q1* (#pose3d_relative_hemi), so its quaternions lie on the plane
 * of R^4 spanned by q1 and (0, vd) q1, vd the vector part of pd, and two
 * segments that both turn take one rotation only on a line both planes hold.
 * Every vector below is a sum of products of doubles, held exactly.
 *****************************************************************************/



/* The operands of #pose3d_turn_offset_sign */
typedef struct
{
  DyadicCtx *ctx;              /**< The wide context of the exact numbers */
  const Pose3dTurnRatio *r;    /**< The place */
  int64 d;                     /**< Duration of the segment in microseconds */
} Pose3dTurnDating;

/* The exact sign of `x / d - place` at the offset `x = m + half`, the twin
 * of #wide_frac_half_sign for a place on a turn (#pose3d_turn_ratio_cmp);
 * where it is not decided, an error is raised */
static int
pose3d_turn_offset_sign(const void *arg, int64 m, double half)
{
  const Pose3dTurnDating *c = (const Pose3dTurnDating *) arg;
  DyadicWideArena *ar = &c->ctx->warena;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  WideFrac t = wide_frac_offset(ar, m, half, c->d);
  int result = pose3d_turn_ratio_cmp(c->ctx, c->r, &t,
    ((long double) m + half) / (long double) c->d);
  dyadic_wide_arena_release(ar, mark);
  if (result == 2)
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Cannot separate the place of a pose from a ratio of %lld / %lld",
      (long long) m, (long long) c->d);
    return 0;
  }
  return - result;
}

/* The microsecond nearest to the instant at the ratio of a place, a tie
 * going to the even timestamp, false where it is a bound
 * (#linear_crossing_nearest), as #wide_frac_nearest dates a fraction */
static bool
pose3d_turn_date(DyadicCtx *ctx, const Pose3dTurnRatio *r,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  Pose3dTurnDating c = {ctx, r, upper - lower};
  double x = (double) (pose3d_turn_ratio_value(r) * (long double) c.d);
  return linear_crossing_nearest(&pose3d_turn_offset_sign, &c, -1, 1, x,
    -1.0, lower, upper, t);
}

/* The operands of #pose3d_turn_ratios_at */
typedef struct
{
  DyadicCtx *ctx;              /**< The wide context of the exact numbers */
  const Pose3dTurnRatio *r1;   /**< The first place */
  const Pose3dTurnRatio *r2;   /**< The second place */
} Pose3dTurnRatios;

/* True where the ratios of both places are `h / k`, strictly inside (0, 1),
 * decided exactly (#pose3d_turn_ratio_cmp) */
static bool
pose3d_turn_ratios_at(const void *arg, int64 h, int64 k)
{
  const Pose3dTurnRatios *c = (const Pose3dTurnRatios *) arg;
  if (h >= k)
    return false;
  DyadicWideArena *ar = &c->ctx->warena;
  WideFrac t = wide_frac_of_int64(ar, h, k);
  long double tval = (long double) h / k;
  return pose3d_turn_ratio_cmp(c->ctx, c->r1, &t, tval) == 0 &&
    pose3d_turn_ratio_cmp(c->ctx, c->r2, &t, tval) == 0;
}

/**
 * @brief Return the sign of the ratio of the first place minus that of the
 * second, 0 where they are one, or 2 where it is not decided; where they are
 * one rational, @p p and @p q state it, and @p q is 0 otherwise
 * @details Certified enclosures of the four half-angles separate two ratios
 * that differ (#atan2_ratios_cmp), a few hundred bits first. Two ratios they
 * do not separate are one where the half-angles of the two rotations are one
 * and those of the two turns are one (#atan2_sqrt_eq), or where each
 * is one rational of a denominator up to 2^20, a convergent of the estimate
 * of the first (#frac_convergent_find) that both places take exactly
 * (#pose3d_turn_ratios_at). The enclosures are then raised to
 * #ANGLE_LAST_BITS
 */
static int
pose3d_turn_ratios_cmp(DyadicCtx *ctx, const Pose3dTurnRatio *r1,
  const Pose3dTurnRatio *r2, int64 *p, int64 *q)
{
  DyadicWideArena *ar = &ctx->warena;
  const DyadicWide *S1, *wd1, *S2, *wd2;
  pose3d_turn_ratio_den(ar, r1, &S1, &wd1);
  pose3d_turn_ratio_den(ar, r2, &S2, &wd2);
  int result = atan2_ratios_cmp(S1, wd1, r1->Sn, r1->pn[0], S2, wd2, r2->Sn,
    r2->pn[0], 4 * ANGLE_FIRST_BITS);
  if (result != 2)
    return result;
  *q = 0;
  if (atan2_sqrt_eq(ar, r1->Sn, r1->pn[0], r2->Sn, r2->pn[0]) &&
      atan2_sqrt_eq(ar, S1, wd1, S2, wd2))
    return 0;
  Pose3dTurnRatios c = {ctx, r1, r2};
  if (frac_convergent_find(pose3d_turn_ratio_value(r1),
      INT64CONST(1) << 20, &pose3d_turn_ratios_at, &c, p, q))
    return 0;
  *q = 0;
  result = atan2_ratios_cmp(S1, wd1, r1->Sn, r1->pn[0], S2, wd2, r2->Sn,
    r2->pn[0], ANGLE_LAST_BITS);
  return (result == 0) ? 2 : result;
}

/* The place of two segments whose orientations are one throughout: the
 * fraction @p F of the positions where they move, throughout where they
 * stand still */
static void
pose_meet_positions(bool still, const WideFrac *F, PoseMeetPlace *pl)
{
  pl->kind = still ? POSE_MEET_ALL : POSE_MEET_FRAC;
  if (! still)
    pl->f = *F;
  return;
}

/* The place where a place @p r on a turn meets the positions: the fraction
 * @p F where they move and @p r takes it, the ratio of @p r strictly inside
 * the period where they stand still, nowhere where @p r is off its turn */
void
pose3d_turn_meet_place(DyadicCtx *ctx, const Pose3dTurnRatio *r, bool still,
  const WideFrac *F, PoseMeetPlace *pl)
{
  DyadicWideArena *ar = &ctx->warena;
  pl->kind = POSE_MEET_NONE;
  if (! pose3d_turn_ratio_on(ar, r))
    return;
  if (still)
  {
    if (pose3d_turn_ratio_below(ar, r))
    {
      pl->kind = POSE_MEET_TURN;
      pl->r = *r;
    }
  }
  else if (pose3d_turn_ratio_cmp(ctx, r, F, wide_frac_approx(F)) == 0)
    pose_meet_positions(false, F, pl);
  return;
}

/* 1 where two places where pose segments meet are one, 0 where they are
 * not, decided exactly, and -1 where it is not decided: two fractions
 * (#wide_frac_cmp), a fraction and the ratio of a place on a turn
 * (#pose3d_turn_ratio_cmp), two ratios of places on turns
 * (#pose3d_turn_ratios_cmp), the first place becoming the rational they are
 * where they are one; the fraction of an angle (#POSE_MEET_ANGLE) is the
 * place of 2D bodies, which never reach here */
static int
pose_meet_place_eq(DyadicCtx *ctx, PoseMeetPlace *a, const PoseMeetPlace *b)
{
  assert(a->kind != POSE_MEET_ANGLE && b->kind != POSE_MEET_ANGLE);
  DyadicWideArena *ar = &ctx->warena;
  if (a->kind == POSE_MEET_FRAC && b->kind == POSE_MEET_FRAC)
    return wide_frac_cmp(ar, &a->f, &b->f) == 0;
  if (a->kind == POSE_MEET_TURN && b->kind == POSE_MEET_TURN)
  {
    int64 p = 0, q = 0;
    int cmp = pose3d_turn_ratios_cmp(ctx, &a->r, &b->r, &p, &q);
    if (cmp == 2)
      return -1;
    if (cmp != 0)
      return 0;
    if (q > 0)
    {
      a->kind = POSE_MEET_FRAC;
      a->f = wide_frac_of_int64(ar, p, q);
    }
    return 1;
  }
  const PoseMeetPlace *fr = (a->kind == POSE_MEET_FRAC) ? a : b,
    *tu = (a->kind == POSE_MEET_FRAC) ? b : a;
  return pose3d_turn_ratio_cmp(ctx, &tu->r, &fr->f,
    wide_frac_approx(&fr->f)) == 0;
}

/* Narrow the place @p place where pairs of pose segments meet to where the
 * pair of @p pl also meets: a pair that is one throughout leaves it, a pair
 * that never meets empties it, and two places are kept where they are one
 * (#pose_meet_place_eq); false where that is not decided, an error being
 * raised */
bool
pose_meet_place_and(DyadicCtx *ctx, PoseMeetPlace *place,
  const PoseMeetPlace *pl)
{
  if (pl->kind == POSE_MEET_ALL || place->kind == POSE_MEET_NONE)
    return true;
  if (pl->kind == POSE_MEET_NONE || place->kind == POSE_MEET_ALL)
  {
    *place = *pl;
    return true;
  }
  int eq = pose_meet_place_eq(ctx, place, pl);
  if (eq < 0)
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Cannot decide whether two pose segments standing at one position "
      "meet");
    return false;
  }
  if (eq == 0)
    place->kind = POSE_MEET_NONE;
  return true;
}

/* Return false where the positions of two pose segments over one period
 * never meet, setting in @p still whether they are one throughout and, where
 * they move apart, in @p F the one fraction every coordinate shares
 * (#pointsegm_meet_coord, #pointsegm_meet_frac) */
static bool
posesegm_positions_meet(DyadicWideArena *ar, const double *a0,
  const double *a1, const double *b0, const double *b1, int n, bool *still,
  WideFrac *F)
{
  *still = true;
  for (int i = 0; i < n; i++)
    *still &= a0[i] == b0[i] && a1[i] == b1[i];
  F->p = F->q = NULL;
  if (*still)
    return true;
  int k = pointsegm_meet_coord(a0, a1, b0, b1, n);
  if (k < 0)
    return false;
  *F = pointsegm_meet_frac(ar, a0, a1, b0, b1, k);
  return true;
}

/**
 * @brief Set in @p pl where two 2D pose segments over one period take one
 * pose strictly inside it, decided exactly
 * @details Each segment moves its position along a line and its angle along
 * its shortest turn (#posesegm_interpolate), so the difference of the two
 * angles, unwrapped, is `g(f) = a0 - b0 + (D1 - D2) f` with `D1` and `D2` the
 * steps of the angles (#pose2d_step_wide), and the two poses are one where
 * their positions are one and `g(f)` is a whole number `j` of turns
 * `T = 2 M_PI`, `j` in {-1, 0, 1} since `|g(f)| < 2 T`. Where the positions
 * move apart, they are one at the one fraction `F = p / q` that every
 * coordinate shares (#pointsegm_meet_coord), and the angles there where
 * `(a0 - b0 - j T) q + (D1 - D2) p` is 0. Where the positions are one
 * throughout, the angles alone decide: angles that turn as one are one
 * throughout where `g` is a whole number of turns, and never otherwise, and
 * angles that do not meet at the root of `g(f) - j T` strictly inside
 * (0, 1), one at most since the roots of consecutive `j` lie
 * `T / |D1 - D2| >= 1` apart. Every term is a sum of products of doubles,
 * held exactly
 * @param[in] ctx The wide context of the exact numbers
 * @param[in] start1,end1 Poses of the first segment
 * @param[in] start2,end2 Poses of the second segment
 * @param[out] pl The place where they meet
 * @pre The poses are 2D
 */
static void
pose2dsegm_meet_place(DyadicCtx *ctx, const Pose *start1, const Pose *end1,
  const Pose *start2, const Pose *end2, PoseMeetPlace *pl)
{
  const double *a0 = start1->data, *a1 = end1->data, *b0 = start2->data,
    *b1 = end2->data;
  pl->kind = POSE_MEET_NONE;
  DyadicWideArena *ar = &ctx->warena;
  bool still;
  WideFrac F;
  if (! posesegm_positions_meet(ar, a0, a1, b0, b1, 2, &still, &F))
    return;
  /* D1 - D2, the difference of the steps of the two angles, negated */
  const DyadicWide *ndstep = dyadic_wide_sub(ar,
    pose2d_step_wide(ar, b0[2], b1[2], angle_step_turns(b0[2], b1[2])),
    pose2d_step_wide(ar, a0[2], a1[2], angle_step_turns(a0[2], a1[2])));
  for (int j = -1; j <= 1; j++)
  {
    /* a0 - b0 - j T */
    const DyadicWide *g0 = pose2d_step_wide(ar, b0[2], a0[2], -j);
    if (! still)
    {
      /* The angles are one at the fraction of the positions */
      if (dyadic_wide_product_cmp(ar, g0, F.q, ndstep, F.p) == 0)
      {
        pose_meet_positions(false, &F, pl);
        return;
      }
      continue;
    }
    /* Angles that turn as one are one throughout or never */
    if (ndstep->sign == 0)
    {
      if (g0->sign == 0)
      {
        pl->kind = POSE_MEET_ALL;
        return;
      }
      continue;
    }
    /* The root g0 / (D2 - D1), its denominator positive */
    WideFrac r = wide_frac_make(ar, g0, ndstep);
    if (r.p->sign > 0 && dyadic_wide_cmp(r.p, r.q) < 0)
    {
      pl->kind = POSE_MEET_FRAC;
      pl->f = r;
      return;
    }
  }
  return;
}

/**
 * @brief Set in @p pl where the rotations of two 3D pose segments over one
 * period are one strictly inside it, the positions being one throughout
 * where @p still and at the fraction @p F otherwise, decided exactly
 * @details The segments turn the quaternions @p q1 to @p q2 and @p q3 to
 * @p q4, held exactly. A segment whose turn is 0 holds one rotation, which
 * the other takes where it lies on its turn at its ratio
 * (#pose3d_turn_meet_place). Two segments that turn hold their quaternions on
 * two planes of R^4, `P1` spanned by `a = q1` and `b = (0, v1) q1` and `P2` by
 * `c = q3` and `d = (0, v2) q3` (#pose3d_turn_plane):
 * - where `det(a, b, c, d)` is not 0 they share no line, and never meet;
 * - where `P1 = P2`, the two turns are about one axis and commute, the turn
 *   of the first relative to the second is `D = p1 p2*`, and the rotations
 *   are one where `D` turns by the ratio of the rotation `q3 q1*`, a half
 *   turn where `D` is a negative number;
 * - elsewhere they share one line, spanned by `X = (m . b) a - (m . a) b`,
 *   `m` the normal of `P2` in the space of the four (#wide_cross4), and the
 *   rotations are one where each turn takes X, at one ratio. That ratio is F
 *   where the positions move, and where they stand still the ratios of the
 *   two turns are compared (#pose3d_turn_ratios_cmp): two that differ are
 *   separated by their enclosures, two that are one rational are decided
 *   exactly, and two that the enclosures do not separate at #ANGLE_LAST_BITS
 *   and that are no rational of a denominator up to 2^20 raise an error
 * @param[in] ctx The wide context of the exact numbers
 * @param[in] q1,q2 Quaternions (W, X, Y, Z) of the first segment
 * @param[in] q3,q4 Quaternions (W, X, Y, Z) of the second segment
 * @param[in] still Whether the positions are one throughout
 * @param[in] F The fraction where the positions are one, unless @p still
 * @param[out] pl The place where they meet
 * @return False where an error is raised
 */
bool
pose3d_rotations_meet_place(DyadicCtx *ctx, DyadicWide *const *q1,
  DyadicWide *const *q2, DyadicWide *const *q3, DyadicWide *const *q4,
  bool still, const WideFrac *F, PoseMeetPlace *pl)
{
  pl->kind = POSE_MEET_NONE;
  DyadicWideArena *ar = &ctx->warena;
  /* The turns of the two segments */
  DyadicWide *p1[4], *p2[4];
  pose3d_rotation_relative(ar, q1, q2, true, p1);
  pose3d_rotation_relative(ar, q3, q4, true, p2);
  bool turns1 = ! wide_vec_is_zero(p1 + 1, 3),
    turns2 = ! wide_vec_is_zero(p2 + 1, 3);
  Pose3dTurnRatio r1, r2;
  memset(&r1, 0, sizeof(r1));
  memset(&r2, 0, sizeof(r2));
  if (! turns1 && ! turns2)
  {
    /* Each holds one rotation: one throughout or never */
    DyadicWide *r[4];
    pose3d_rotation_relative(ar, q1, q3, false, r);
    if (wide_vec_is_zero(r + 1, 3))
      pose_meet_positions(still, F, pl);
    return true;
  }
  if (! turns1 || ! turns2)
  {
    /* The one rotation of the first segment that holds one, placed on the
     * turn of the other */
    DyadicWide *const *qc = turns1 ? q3 : q1, *const *qs = turns1 ? q1 : q3;
    pose3d_rotation_relative(ar, qs, qc, true, r1.pn);
    memcpy(r1.pd, turns1 ? p1 : p2, sizeof(r1.pd));
    pose3d_turn_ratio_norms(ar, &r1);
    pose3d_turn_meet_place(ctx, &r1, still, F, pl);
    return true;
  }
  /* The planes of the two turns */
  DyadicWide *a[4], *b[4], *c[4], *d[4], *w[4];
  memcpy(a, q1, sizeof(a));
  memcpy(c, q3, sizeof(c));
  pose3d_turn_plane(ar, p1 + 1, a, b);
  pose3d_turn_plane(ar, p2 + 1, c, d);
  wide_cross4(ar, a, b, c, w);
  /* They share no line */
  if (wide_sign(wide_dot(ar, w, d, 4)) != 0)
    return true;
  bool cin = wide_vec_is_zero(w, 4);
  if (cin)
    wide_cross4(ar, a, b, d, w);
  if (cin && wide_vec_is_zero(w, 4))
  {
    /* One plane: the turn of the first relative to the second, and the
     * rotation of q3 relative to q1 */
    DyadicWide *D[4], *r[4];
    wide_quat_mul(ar, p1, p2, true, D);
    pose3d_rotation_relative(ar, q1, q3, false, r);
    bool halfturn = wide_vec_is_zero(D + 1, 3);
    if (halfturn && D[0]->sign > 0)
    {
      /* The two turn as one: one relative rotation throughout */
      if (wide_vec_is_zero(r + 1, 3))
        pose_meet_positions(still, F, pl);
    }
    else if (! wide_vec_is_zero(r + 1, 3))
    {
      /* A half turn is about the axis of the first turn */
      DyadicWide *const *axis = halfturn ? p1 : D;
      r1.halfturn = halfturn;
      memcpy(r1.pd, axis, sizeof(r1.pd));
      /* The rotation, or its opposite, about the axis of the turn */
      bool neg = wide_sign(wide_dot(ar, r + 1, axis + 1, 3)) < 0;
      for (int i = 0; i < 4; i++)
        r1.pn[i] = neg ? dyadic_wide_neg(ar, r[i]) : r[i];
      pose3d_turn_ratio_norms(ar, &r1);
      pose3d_turn_meet_place(ctx, &r1, still, F, pl);
    }
    return true;
  }
  /* One line: X, in P1 and orthogonal to the normal m of P2 */
  DyadicWide *m[4], *X[4];
  wide_cross4(ar, c, d, w, m);
  const DyadicWide *mb = wide_dot(ar, m, b, 4), *ma = wide_dot(ar, m, a, 4);
  for (int i = 0; i < 4; i++)
    X[i] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, mb, a[i]),
      dyadic_wide_mul(ar, ma, b[i]));
  pose3d_rotation_relative(ar, q1, X, true, r1.pn);
  memcpy(r1.pd, p1, sizeof(r1.pd));
  pose3d_turn_ratio_norms(ar, &r1);
  pose3d_rotation_relative(ar, q3, X, true, r2.pn);
  memcpy(r2.pd, p2, sizeof(r2.pd));
  pose3d_turn_ratio_norms(ar, &r2);
  /* Each turn takes X at its place: the segments meet where both do */
  pose3d_turn_meet_place(ctx, &r1, still, F, pl);
  if (pl->kind == POSE_MEET_NONE)
    return true;
  PoseMeetPlace other;
  pose3d_turn_meet_place(ctx, &r2, still, F, &other);
  return pose_meet_place_and(ctx, pl, &other);
}

/**
 * @brief Set in @p pl where two 3D pose segments over one period take one
 * pose strictly inside it, decided exactly
 * @details The twin of #pose2dsegm_meet_place. Two poses are one where their
 * positions are one and their quaternions one rotation. Where the positions
 * move apart, they are one at the one fraction `F = p / q` that every
 * coordinate shares (#pointsegm_meet_frac), and the rotations are compared
 * there; where they are one throughout, the rotations alone decide
 * (#pose3d_rotations_meet_place)
 * @param[in] ctx The wide context of the exact numbers
 * @param[in] start1,end1 Poses of the first segment
 * @param[in] start2,end2 Poses of the second segment
 * @param[out] pl The place where they meet
 * @return False where an error is raised
 * @pre The poses are 3D
 */
static bool
pose3dsegm_meet_place(DyadicCtx *ctx, const Pose *start1, const Pose *end1,
  const Pose *start2, const Pose *end2, PoseMeetPlace *pl)
{
  const double *a0 = start1->data, *a1 = end1->data, *b0 = start2->data,
    *b1 = end2->data;
  pl->kind = POSE_MEET_NONE;
  DyadicWideArena *ar = &ctx->warena;
  bool still;
  WideFrac F;
  if (! posesegm_positions_meet(ar, a0, a1, b0, b1, 3, &still, &F))
    return true;
  DyadicWide *q1[4], *q2[4], *q3[4], *q4[4];
  wide_vec_of_double(ar, a0 + 3, q1, 4);
  wide_vec_of_double(ar, a1 + 3, q2, 4);
  wide_vec_of_double(ar, b0 + 3, q3, 4);
  wide_vec_of_double(ar, b1 + 3, q4, 4);
  return pose3d_rotations_meet_place(ctx, q1, q2, q3, q4, still, &F, pl);
}

/* The microsecond nearest to a place where pose segments meet, a tie going
 * to the even timestamp, false where it is a bound: an exact fraction
 * (#wide_frac_nearest), the ratio of a place on a turn (#pose3d_turn_date) */
bool
pose_meet_place_date(DyadicCtx *ctx, const PoseMeetPlace *pl,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  assert(pl->kind == POSE_MEET_FRAC || pl->kind == POSE_MEET_TURN);
  return (pl->kind == POSE_MEET_FRAC) ?
    wide_frac_nearest(&ctx->warena, &pl->f, lower, upper, t) :
    pose3d_turn_date(ctx, &pl->r, lower, upper, t);
}

/**
 * @brief Return true where @p count pairs of pose segments over one period
 * each take one pose strictly inside it at one instant, decided exactly,
 * setting in @p t the microsecond nearest to that instant
 * @details The links of two pose chains, or the two segments of two poses,
 * where @p count is 1. Each pair meets at one place (#pose2dsegm_meet_place,
 * #pose3dsegm_meet_place): nowhere, throughout, at an exact fraction or at
 * the ratio of a place on a turn. A pair that is one throughout constrains no
 * instant, a pair that never meets leaves none, and the others meet at one
 * instant where their places are one (#pose_meet_place_eq). That instant is
 * dated at the microsecond nearest to it, a tie going to the even timestamp
 * (#wide_frac_nearest, #pose3d_turn_date); a meeting whose nearest
 * microsecond is a bound belongs to the bound, and the function returns
 * false, as it does where every pair is one throughout. Two ratios of places
 * on turns about different axes that the enclosures do not separate and that
 * are no rational of a denominator up to 2^20 raise an error
 * @param[in] start1,end1 Poses of the first segments
 * @param[in] start2,end2 Poses of the second segments
 * @param[in] count Number of pairs, at least 1
 * @param[in] lower,upper Timestamps of the period
 * @param[out] t Microsecond nearest to the meeting
 * @pre The poses have one dimension and `lower < upper`
 */
bool
posesegms_meet(const Pose **start1, const Pose **end1, const Pose **start2,
  const Pose **end2, int count, TimestampTz lower, TimestampTz upper,
  TimestampTz *t)
{
  assert(count > 0); assert(lower < upper); assert(t);
  bool hasz = MEOS_FLAGS_GET_Z(start1[0]->flags);
  DyadicCtx ctx;
  dyadic_ctx_init(&ctx, true);
  PoseMeetPlace place, pl;
  memset(&place, 0, sizeof(place));
  place.kind = POSE_MEET_ALL;
  bool result = true;
  for (int i = 0; i < count && result && place.kind != POSE_MEET_NONE; i++)
  {
    if (hasz)
      result = pose3dsegm_meet_place(&ctx, start1[i], end1[i], start2[i],
        end2[i], &pl);
    else
      pose2dsegm_meet_place(&ctx, start1[i], end1[i], start2[i], end2[i],
        &pl);
    if (result)
      result = pose_meet_place_and(&ctx, &place, &pl);
  }
  bool meets = place.kind == POSE_MEET_FRAC || place.kind == POSE_MEET_TURN;
  if (result)
    result = meets &&
      pose_meet_place_date(&ctx, &place, lower, upper, t);
  dyadic_ctx_free(&ctx);
  return result;
}

/*****************************************************************************
 * Collinear function
 *****************************************************************************/

/**
 * @brief Return true where the positions of three poses are collinear: a
 * pose interpolates its position linearly, so each of its coordinates is
 * collinear exactly as #float_collinear decides it
 * @param[in] p1,p2,p3 Poses
 * @param[in] t1,t2,t3 Timestamps of the values, in increasing order
 */
static bool
pose_position_collinear(const Pose *p1, const Pose *p2, const Pose *p3,
  TimestampTz t1, TimestampTz t2, TimestampTz t3)
{
  /* The position is stated by data[0..1] in 2D and by data[0..2] in 3D */
  int npos = MEOS_FLAGS_GET_Z(p1->flags) ? 3 : 2;
  for (int i = 0; i < npos; i++)
  {
    if (! float_collinear(p1->data[i], p2->data[i], p3->data[i], t1, t2, t3))
      return false;
  }
  return true;
}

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
  /* The orientation is stated by the angle data[2] in 2D and by the
   * quaternion data[3..6] in 3D (#pose_position_collinear) */
  int npos = hasz ? 3 : 2, nvalues = hasz ? 7 : 3;
  if (! pose_position_collinear(p1, p2, p3, t1, t2, t3))
    return false;
  if (! hasz)
  {
    /* The branches of #posesegm_interpolate that turn the angle linearly */
    double delta = p3->data[2] - p1->data[2];
    bool linear = delta == 0.0 || (delta > 0.0 && delta <= M_PI) ||
      (delta < 0.0 && delta > - M_PI);
    /* The rounded difference is +-M_PI where the exact one may lie past it:
     * the exact difference decides (#angle_step_turns) */
    if (fabs(delta) == M_PI)
      linear = angle_step_turns(p1->data[2], p3->data[2]) == 0;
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
 * Uniform rotations of 2D poses
 *
 * A 2D pose segment turns its angle by the step `a1 - a0 + k T`, `T = 2 M_PI`
 * and `k` its whole turns (#angle_step_turns), which lies in (-M_PI, M_PI], so
 * a uniform rotation of more than half a turn is recorded by several segments
 * whose middle instants a recording places anywhere. The normalization of a
 * sequence states such a rotation by its minimal equal split
 * (#tposeinstarr_split_runs), whose values are computed here exactly: every
 * step is a sum of doubles, held exactly as a #DyadicWide, and every value
 * stated is the double nearest the exact one (#dyadic_wide_nearest_quotient).
 *****************************************************************************/

/**
 * @brief Return true if two consecutive 2D pose segments turn their angle
 * at one rate, decided exactly
 * @details The angle turns at one rate where the steps of the two segments
 * (#angle_step_turns) are in the ratio of their durations,
 * `s1 (t3 - t2) = s2 (t2 - t1)`, compared exactly. A rotation
 * that crosses the cut of the angles is uniform as one that does not
 * @param[in] p1,p2,p3 Poses
 * @param[in] t1,t2,t3 Timestamps of the poses, in increasing order
 */
static bool
pose2d_uniform(const Pose *p1, const Pose *p2, const Pose *p3, TimestampTz t1,
  TimestampTz t2, TimestampTz t3)
{
  assert(! MEOS_FLAGS_GET_Z(p1->flags));
  int k1 = angle_step_turns(p1->data[2], p2->data[2]);
  int k2 = angle_step_turns(p2->data[2], p3->data[2]);
  /* Two steps that take no whole turn are those of the angles themselves */
  if (k1 == 0 && k2 == 0)
    return float_collinear(p1->data[2], p2->data[2], p3->data[2], t1, t2, t3);
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  const DyadicWide *s1 = pose2d_step_wide(ar, p1->data[2], p2->data[2], k1);
  const DyadicWide *s2 = pose2d_step_wide(ar, p2->data[2], p3->data[2], k2);
  bool result = dyadic_wide_cmp(
    dyadic_wide_mul(ar, s1, dyadic_wide_of_int64(ar, t3 - t2)),
    dyadic_wide_mul(ar, s2, dyadic_wide_of_int64(ar, t2 - t1))) == 0;
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Return the number of segments of the minimal equal split of a
 * uniform rotation of 2D poses, `n = floor(|theta| / M_PI) + 1`, decided
 * exactly
 * @details The rotation turns the angle by `theta = a1 - a0 + turns T`, the
 * sum of the steps of its segments, and its `n` equal segments each turn by
 * `theta / n`, strictly less than half a turn, the least number that does
 * @param[in] start,end Poses at the start and at the end of the rotation
 * @param[in] turns Sum of the whole turns of the steps of its segments
 */
static int
pose2d_split_count(const Pose *start, const Pose *end, int64 turns)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  const DyadicWide *theta = pose2d_step_wide(ar, start->data[2],
    end->data[2], turns);
  if (theta->sign < 0)
    theta = dyadic_wide_neg(ar, theta);
  const DyadicWide *half = dyadic_wide_of_double(ar, M_PI);
  /* The estimate in doubles, corrected by exact comparisons of the multiples
   * of half a turn around |theta| */
  double est = floor(dyadic_wide_approx(theta) / M_PI);
  int64 q = (est > 0.0 && est < 0x1p52) ? (int64) est : 0;
  while (dyadic_wide_cmp(theta, dyadic_wide_mul(ar,
      dyadic_wide_of_int64(ar, q + 1), half)) >= 0)
    q++;
  while (q > 0 && dyadic_wide_cmp(theta, dyadic_wide_mul(ar,
      dyadic_wide_of_int64(ar, q), half)) < 0)
    q--;
  dyadic_wide_arena_free(ar);
  return (q < INT_MAX) ? (int) (q + 1) : INT_MAX;
}

/**
 * @brief Set @p v to the position of the pose after @p k of the @p n
 * segments of an equal split, each coordinate the double nearest
 * `((n - k) p0 + k p1) / n`, decided exactly (#point_rational_nearest)
 * @param[in] start,end The poses at the ends of the split
 * @param[in] k,n The segment and their number, 0 < k < n
 * @param[in] dim The number of coordinates of the position
 * @param[out] v The coordinates
 */
static void
pose_split_position(const Pose *start, const Pose *end, int k, int n, int dim,
  double *v)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  /* The point a + u k / n, a the start and u the step to the end */
  DyadicWide *a[3], *u[3];
  wide_vec_of_double(ar, start->data, a, dim);
  wide_diff_from(ar, end->data, a, u, dim);
  point_rational_nearest(ar, a, u, dyadic_wide_of_int64(ar, k),
    dyadic_wide_of_int64(ar, n), dim, v);
  dyadic_wide_arena_free(ar);
}

/**
 * @brief Return the pose a uniform rotation of 2D poses takes after @p k of
 * its @p n equal segments, the double nearest each exact value
 * @details The position is `((n - k) p0 + k p1) / n` and the angle
 * `a0 + k theta / n`, `theta = a1 - a0 + turns T`, less the whole turns that
 * bring it into (-M_PI, M_PI], each the double nearest the exact quotient
 * (#dyadic_wide_nearest_quotient). An angle whose nearest double is -M_PI is
 * stated as M_PI, the same orientation in the interval the constructor
 * states
 * @param[in] start,end Poses at the start and at the end of the rotation
 * @param[in] turns Sum of the whole turns of the steps of its segments
 * @param[in] k,n Segments before the pose and segments of the split, 0 < k < n
 */
static Pose *
pose2d_split_value(const Pose *start, const Pose *end, int64 turns, int k,
  int n)
{
  assert(0 < k); assert(k < n);
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  const DyadicWide *wn = dyadic_wide_of_int64(ar, n);
  const DyadicWide *wk = dyadic_wide_of_int64(ar, k);
  double v[3];
  pose_split_position(start, end, k, n, 2, v);
  /* The angle times n, n a0 + k theta, brought into (-n M_PI, n M_PI] by
   * whole turns n T */
  const DyadicWide *num = dyadic_wide_add(ar,
    dyadic_wide_mul(ar, wn, dyadic_wide_of_double(ar, start->data[2])),
    dyadic_wide_mul(ar, wk, pose2d_step_wide(ar, start->data[2],
      end->data[2], turns)));
  const DyadicWide *nturn = dyadic_wide_mul(ar, wn,
    dyadic_wide_of_double(ar, 2.0 * M_PI));
  const DyadicWide *nhalf = dyadic_wide_mul(ar, wn,
    dyadic_wide_of_double(ar, M_PI));
  /* The whole turns estimated in doubles, corrected by the exact
   * comparisons */
  double est = nearbyint(dyadic_wide_approx(num) /
    dyadic_wide_approx(nturn));
  if (est != 0.0 && fabs(est) < 0x1p52)
    num = dyadic_wide_sub(ar, num, dyadic_wide_mul(ar,
      dyadic_wide_of_int64(ar, (int64) est), nturn));
  while (dyadic_wide_cmp(num, nhalf) > 0)
    num = dyadic_wide_sub(ar, num, nturn);
  while (dyadic_wide_cmp(num, dyadic_wide_neg(ar, nhalf)) <= 0)
    num = dyadic_wide_add(ar, num, nturn);
  v[2] = dyadic_wide_nearest_quotient(num, wn);
  dyadic_wide_arena_free(ar);
  return pose_make_2d(v[0], v[1], v[2], MEOS_FLAGS_GET_GEODETIC(start->flags),
    pose_srid(start));
}

/*****************************************************************************
 * Uniform rotations of 3D poses
 *
 * Three 3D poses at t1 < t2 < t3 turn uniformly where their positions move
 * linearly in time and the rotations of the two segments, relative to their
 * first quaternions (#pose3d_relative_wide), turn about one axis in one
 * direction (#pose3d_same_axis) by half-angles in the ratio of the durations
 * (#pose3d_halfangle_ratio_cmp), all decided exactly. A run of such segments
 * from q_s to q_e turns about the unit axis u = v1 / sqrt(S) of its first
 * segment, v1 the vector part of its rotation and S = v1 . v1, by the
 * half-angle A = gamma + K pi, gamma = atan2(ve . v1, sqrt(S) we) for
 * pe = q_e q_s* = (we, ve), K the integer nearest (sum of the half-angles of
 * the segments - gamma) / pi, and A depends on the motion alone. Its minimal
 * equal split has n = floor(2 A / pi) + 1 segments, the quadrant of gamma
 * read from the exact signs of ve . v1 and we, and the pose after k of them
 * is (cos phi, sin phi u) q_s / |q_s|, phi = A k / n, each component the
 * double nearest its exact value where certified bounds decide it.
 *****************************************************************************/

/**
 * @brief Return true where the two segments of three 3D poses turn about one
 * axis in one direction at one rate, decided exactly
 * @param[in] p1,p2,p3 The poses
 * @param[in] t1,t2,t3 Their instants, increasing
 */
static bool
pose3d_uniform(const Pose *p1, const Pose *p2, const Pose *p3, TimestampTz t1,
  TimestampTz t2, TimestampTz t3)
{
  assert(MEOS_FLAGS_GET_Z(p1->flags));
  DyadicCtx ctx;
  dyadic_ctx_init(&ctx, true);
  DyadicWideArena *ar = &ctx.warena;
  /* The turn of the second segment placed on that of the first, and the
   * reverse */
  Pose3dTurnRatio r21, r12;
  pose3d_relative_hemi(ar, p1->data + 3, p2->data + 3, r21.pd);
  pose3d_relative_hemi(ar, p2->data + 3, p3->data + 3, r21.pn);
  r21.halfturn = false;
  pose3d_turn_ratio_norms(ar, &r21);
  /* Two segments that both turn, about one axis in one direction */
  bool result = pose3d_turn_ratio_on(ar, &r21) && r21.S->sign > 0;
  if (result)
  {
    /* alpha2 (t2 - t1) = alpha1 (t3 - t2): the shorter segment's half-angle
     * is the ratio of the durations of the longer one's */
    int64 d1 = t2 - t1, d2 = t3 - t2;
    bool first = d2 <= d1;
    r12 = (Pose3dTurnRatio) {{r21.pd[0], r21.pd[1], r21.pd[2], r21.pd[3]},
      {r21.pn[0], r21.pn[1], r21.pn[2], r21.pn[3]}, r21.S, r21.Sn, false};
    WideFrac t = wide_frac_of_int64(ar, first ? d2 : d1, first ? d1 : d2);
    long double tval = first ? (long double) d2 / d1 : (long double) d1 / d2;
    result = pose3d_turn_ratio_cmp(&ctx, first ? &r21 : &r12, &t, tval) == 0;
  }
  dyadic_ctx_free(&ctx);
  return result;
}

/**
 * @brief Return true where `c q + (s / sqrt(S)) r` is 0, with `c` and `s`
 * the cosine and the sine of the angle `phi = A k / n` of an equal split and
 * `q` and `r` not both 0, decided exactly
 * @details The value is 0 where `e^(2 i phi) = conj(g) / g`, with
 * `g = r + q sqrt(-S)`. The end of the split, relative to its start, turns by
 * `A` with `e^(2 i A) = h / conj(h)`, `h = X S + Y sqrt(-S)`, so
 * `e^(2 i n phi) = (h / conj(h))^k`, and the value is 0 where `g^n h^k` is
 * real (#tower_root_pow_product, as #atan2_ratio_eq_exact computes in that
 * field) and `e^(2 i phi)` is the one of the
 * n roots of that power that lies nearest `conj(g) / g`, which the bounds of
 * the value tell where they place it within less than 1 / (4 n) of |g|:
 * the n roots lie 2 pi / n apart
 * @param[in] ctx The context of the exact numbers
 * @param[in] X,Y,S The end of the split relative to its start, `X` its scalar
 * part, `Y` its vector part along the axis `v1` and `S = |v1|^2`
 * @param[in] q The double multiplying the cosine
 * @param[in] r The exact value multiplying the sine
 * @param[in] k,n The segment and their number, 0 < k < n
 * @param[in] val,nqs,sqS The bounds of the value, of |q_s| and of sqrt(S)
 */
static bool
pose3d_split_component_zero(DyadicCtx *ctx, const DyadicWide *X,
  const DyadicWide *Y, const DyadicWide *S, double q, const DyadicWide *r,
  int k, int n, DDBound val, DDBound nqs, DDBound sqS)
{
  DyadicWideArena *ar = &ctx->warena;
  assert(q != 0.0 || r->sign != 0);
  /* An upper bound of |c q sqrt(S) + s r| = |val| |q_s| sqrt(S), 4 n times,
   * against a lower bound of |g| = sqrt(q^2 S + r^2), both certified
   * (#ddb_mag_up, #ddb_low) */
  double E = ddb_mag_up(ddb_mul(ddb_mul(val, nqs), sqS)) * (4.0 * n) * DDB_UP;
  const DyadicWide *qw = dyadic_wide_of_double(ar, q);
  DDBound g2, gn;
  if (! ddb_of_wide(dyadic_wide_add(ar, dyadic_wide_mul(ar,
        dyadic_wide_mul(ar, qw, qw), S), dyadic_wide_mul(ar, r, r)), &g2) ||
      ! ddb_sqrt(g2, &gn) || ! (E < ddb_low(gn)))
    return false;
  DyadicX g[2] = {dx_of_wide(r), dx_of_wide(dyadic_wide_of_double(ar, q))};
  DyadicX h[2] = {dx_of_wide(dyadic_wide_mul(ar, X, S)), dx_of_wide(Y)};
  DyadicX prod[2];
  tower_root_pow_product(ctx, S, g, n, h, k, prod);
  return tower_zero_k(ctx, &prod[1], 0);
}

/**
 * @brief Return the number of segments of the minimal equal split of a run
 * of 3D poses turning uniformly, 0 where it is not decided, and set the
 * values of its split in @p values
 * @details See the section comment. A run whose values the bounds do not
 * decide, or whose rounded values turn a segment off the direction of the
 * run, is kept as recorded: 0 is returned and no value is set
 * @param[in] poses The poses of the run, in order
 * @param[in] count Their number, at least 3
 * @param[out] values The n - 1 poses of the split, n the result
 */
static int
pose3d_split_run(const Pose **poses, int count, Pose **values)
{
  assert(count >= 3);
  const Pose *start = poses[0], *end = poses[count - 1];
  const double *qs = start->data + 3, *qe = end->data + 3;
  DyadicCtx ctx;
  dyadic_ctx_init(&ctx, true);
  DyadicWideArena *ar = &ctx.warena;
  DyadicWide *r1[4], *pe[4];
  pose3d_relative_hemi(ar, qs, poses[1]->data + 3, r1);
  pose3d_relative_wide(ar, qs, qe, pe);
  DyadicWide *const *v1 = r1 + 1;
  DyadicWide *S = wide_dot(ar, v1, v1, 3);
  DyadicWide *Y = wide_dot(ar, pe + 1, v1, 3);
  DyadicWide *X = pe[0];
  int n = 0;
  for (int k = 0; k < count - 1; k++)
    values[k] = NULL;
  /* gamma = atan2(Y, sqrt(S) X) in whole degrees where it lies on an axis, or
   * where its angle to the axis of X, atan2(|Y|, sqrt(S) |X|), is a rational
   * number of degrees, 30, 45 or 60 (#atan2_niven_class on S X^2 and Y^2):
   * there the bounds of the arctangent may touch a value they cannot place */
  int ys = Y->sign, xs = X->sign;
  int64 gexact = -1000;
  if (ys == 0)
    gexact = (xs > 0) ? 0 : 180;
  else if (xs == 0)
    gexact = (ys > 0) ? 90 : -90;
  else
  {
    int twice = atan2_niven_class(ar,
      dyadic_wide_mul(ar, S, dyadic_wide_mul(ar, X, X)),
      dyadic_wide_mul(ar, Y, Y));
    if (twice > 0)
    {
      int64 alpha = (xs > 0) ? twice / 2 : 180 - twice / 2;
      gexact = (ys > 0) ? alpha : - alpha;
    }
  }
  DDBound Sd, sqS, gamma;
  if (! ddb_of_wide(S, &Sd) || ! ddb_sqrt(Sd, &sqS))
    goto done;
  if (gexact != -1000)
    gamma = (DDBound) {(double) gexact, 0.0, 0.0};
  else
  {
    /* The bound of the sign of Y and of the magnitude
     * atan2(|Y| sqrt(S), S X) = atan2(sqrt(S Y^2), S X) */
    atan2_degrees_bound(dyadic_wide_mul(ar, S, dyadic_wide_mul(ar, Y, Y)),
      dyadic_wide_mul(ar, S, X), &gamma);
    if (ys < 0)
      gamma = (DDBound) {- gamma.hi, - gamma.lo, gamma.e};
  }
  /* K, the one whole number for which the sum A of the half-angles of the
   * segments, A = gamma + 180 K exactly, lies within 90 degrees of
   * gamma + 180 K: each half-angle atan2(|v|, w) of the relative rotation of
   * a segment in its hemisphere (#pose3d_relative_hemi), bounded
   * (#atan2_degrees_bound), the sum and the test on their bounds */
  DDBound sum = {0.0, 0.0, 0.0};
  for (int m = 0; m < count - 1; m++)
  {
    DyadicWide *rm[4];
    pose3d_relative_hemi(ar, poses[m]->data + 3, poses[m + 1]->data + 3, rm);
    DyadicWide *vv = wide_dot(ar, rm + 1, rm + 1, 3);
    DDBound half;
    /* A half turn, a quarter turn and no turn take 90, 45 and 0 degrees
     * exactly, |v| = w being decided on v . v = w^2 */
    if (rm[0]->sign == 0 || vv->sign == 0)
      half = (DDBound) {(rm[0]->sign == 0) ? 90.0 : 0.0, 0.0, 0.0};
    else if (dyadic_wide_cmp(vv, dyadic_wide_mul(ar, rm[0], rm[0])) == 0)
      half = (DDBound) {45.0, 0.0, 0.0};
    else
      atan2_degrees_bound(vv, rm[0], &half);
    sum = ddb_add(sum, half);
  }
  int64 K = llround((sum.hi - gamma.hi) / 180.0);
  DDBound off = ddb_add(ddb_add(sum, (DDBound) {- gamma.hi, - gamma.lo,
    gamma.e}), (DDBound) {-180.0 * (double) K, 0.0, 0.0});
  if (! (ddb_mag_up(off) < 90.0))
    goto done;
  /* The quarter of gamma, floor(gamma / 90), from the exact signs */
  int quarter;
  if (ys == 0)
    quarter = (xs > 0) ? 0 : 2;
  else if (ys > 0)
    quarter = (xs > 0) ? 0 : 1;
  else
    quarter = (xs >= 0) ? -1 : -2;
  n = (int) (quarter + 2 * K + 1);
  if (n < 1 || n > count)
  {
    n = 0;
    goto done;
  }
  /* The vector parts (0, v1) q_s, its norm and that of q_s */
  DyadicWide *rv[4], *qw[4];
  wide_vec_of_double(ar, qs, qw, 4);
  pose3d_turn_plane(ar, v1, qw, rv);
  DDBound rd[4], nq, nqs;
  const DyadicWide *n2 = wide_dot(ar, qw, qw, 4);
  bool ok = ddb_of_wide(n2, &nq) && ddb_sqrt(nq, &nqs);
  for (int i = 0; i < 4 && ok; i++)
    ok = ddb_of_wide(rv[i], &rd[i]);
  DDBound A = ddb_add(gamma, (DDBound) {180.0 * (double) K, 0.0, 0.0});
  for (int k = 1; k < n && ok; k++)
  {
    DDBound s, c;
    if (! ddb_sincos_degrees_fraction(A, k, n, &s, &c))
    {
      ok = false;
      break;
    }
    double q[4];
    for (int i = 0; i < 4 && ok; i++)
    {
      /* (c q_s + (s / sqrt(S)) (0, v1) q_s) / |q_s|, exactly 0 where both
       * of its terms are */
      if (qs[i] == 0.0 && rv[i]->sign == 0)
      {
        q[i] = 0.0;
        continue;
      }
      DDBound t1 = ddb_mul(c, (DDBound) {qs[i], 0.0, 0.0}), t2, val;
      ok = ddb_div(ddb_mul(s, rd[i]), sqS, &t2) &&
        ddb_div(ddb_add(t1, t2), nqs, &val);
      /* A value its bounds place about 0 is stated where it is 0 exactly */
      if (ok && ! ddb_nearest_double(val, &q[i]))
      {
        ok = pose3d_split_component_zero(&ctx, X, Y, S, qs[i], rv[i], k,
          n, val, nqs, sqS);
        q[i] = 0.0;
      }
    }
    if (! ok)
      break;
    double pos[3];
    pose_split_position(start, end, k, n, 3, pos);
    values[k - 1] = pose_make_3d(pos[0], pos[1], pos[2], q[0], q[1], q[2],
      q[3], MEOS_FLAGS_GET_GEODETIC(start->flags), pose_srid(start));
  }
  /* The rounded values turn every segment in the direction of the run */
  for (int k = 0; k < n && ok; k++)
  {
    const double *a = (k == 0) ? qs : values[k - 1]->data + 3;
    const double *b = (k == n - 1) ? qe : values[k]->data + 3;
    DyadicWide *rk[4];
    pose3d_relative_hemi(ar, a, b, rk);
    ok = wide_dot(ar, rk + 1, v1, 3)->sign > 0;
  }
  if (! ok)
  {
    for (int k = 1; k < n; k++)
      if (values[k - 1])
        pfree(values[k - 1]);
    n = 0;
  }
done:
  dyadic_ctx_free(&ctx);
  return n;
}

/*****************************************************************************
 * Minimal equal splits of either dimension
 *****************************************************************************/

/**
 * @brief Return the number of segments of the minimal equal split of a run
 * of 2D poses turning uniformly, 0 where its rounded values do not turn as
 * the run does, and set the values of its split in @p values
 */
static int
pose2d_split_run(const Pose **poses, int count, Pose **values)
{
  const Pose *start = poses[0], *end = poses[count - 1];
  int64 turns = 0;
  for (int m = 0; m < count - 1; m++)
    turns += angle_step_turns(poses[m]->data[2], poses[m + 1]->data[2]);
  int n = pose2d_split_count(start, end, turns);
  /* Each step turns by at most half a turn, so a run of count - 1 segments
   * turns by at most count - 1 half turns */
  assert(n <= count);
  int64 newturns = 0;
  const Pose *prev = start;
  for (int k = 1; k < n; k++)
  {
    values[k - 1] = pose2d_split_value(start, end, turns, k, n);
    newturns += angle_step_turns(prev->data[2], values[k - 1]->data[2]);
    prev = values[k - 1];
  }
  /* The rounded values turn as the run does, in total */
  newturns += angle_step_turns(prev->data[2], end->data[2]);
  if (newturns != turns)
  {
    for (int k = 1; k < n; k++)
      pfree(values[k - 1]);
    return 0;
  }
  return n;
}

/**
 * @brief Return true where three poses make one uniform motion: the
 * position moves along one line at one speed, each of its coordinates
 * collinear (#pose_position_collinear), and the orientation turns at one rate
 * (#pose2d_uniform, #pose3d_uniform)
 */
bool
pose_uniform(const Pose *p1, const Pose *p2, const Pose *p3, TimestampTz t1,
  TimestampTz t2, TimestampTz t3)
{
  if (! pose_position_collinear(p1, p2, p3, t1, t2, t3))
    return false;
  return MEOS_FLAGS_GET_Z(p1->flags) ? pose3d_uniform(p1, p2, p3, t1, t2, t3) :
    pose2d_uniform(p1, p2, p3, t1, t2, t3);
}

/**
 * @brief Return the number of segments n of the minimal equal split of a run
 * of poses turning uniformly, setting its n - 1 values in @p values, or 0
 * where the run is kept as recorded (#pose2d_split_run, #pose3d_split_run)
 * @param[in] poses The poses of the run, in order
 * @param[in] count Their number, at least 3
 * @param[out] values The values of the split, room for count - 1 of them
 */
int
pose_split_run(const Pose **poses, int count, Pose **values)
{
  return MEOS_FLAGS_GET_Z(poses[0]->flags) ?
    pose3d_split_run(poses, count, values) :
    pose2d_split_run(poses, count, values);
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

/* Distance from 1 of the norm of a quaternion a pose accepts: sensors and
 * physics engines deliver quaternions whose norm drifts from 1 by 1e-9 to
 * 1e-6, and an unnormalized one such as (1, 1, 1, 1), of norm 2, is refused.
 * An accepted quaternion is stored as a unit one (#pose_quaternion_unit) */
#define POSE_QUATERNION_NORM_TOLERANCE 1e-3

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

/* The sum of the squares of `|c| + n`, n the double next to |c| towards zero
 * (inner) or away from it, four times the square of the norm of the corner of
 * the cell of the doubles that round to @p q nearest to the origin or the
 * farthest from it */
static const DyadicWide *
pose_quaternion_cell_norm4(DyadicWideArena *ar, const double *q, bool outer)
{
  const DyadicWide *sum = dyadic_wide_of_double(ar, 0.0);
  for (int i = 0; i < 4; i++)
  {
    double c = fabs(q[i]);
    double n = nextafter(c, outer ? INFINITY : 0.0);
    const DyadicWide *e = dyadic_wide_add_double(ar,
      dyadic_wide_of_double(ar, c), n, 1);
    sum = dyadic_wide_add_signed(ar, sum, 1, dyadic_wide_mul(ar, e, e), 1);
  }
  return sum;
}

/**
 * @brief Write in place the unit quaternion a pose stores for a quaternion
 * @details A quaternion is a quadruple of doubles, which states a unit
 * quaternion where its cell, the doubles that round to it, meets the unit
 * sphere: it is kept as it is. Another one is stored as the doubles nearest
 * to the unit quaternion `q / |q|`, which state a unit quaternion, so a
 * stored quaternion is kept when it is read again. Both are decided exactly
 * @param[in,out] q The quaternion (W, X, Y, Z), not zero
 */
void
pose_quaternion_unit(double *q)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  const DyadicWide *four = dyadic_wide_of_double(ar, 4.0);
  if (dyadic_wide_cmp(pose_quaternion_cell_norm4(ar, q, false), four) > 0 ||
      dyadic_wide_cmp(pose_quaternion_cell_norm4(ar, q, true), four) < 0)
  {
    /* The double nearest to each component of q / |q|, |q|^2 exact
     * (#dyadic_wide_nearest_offset_root) */
    const DyadicWide *c[4];
    const DyadicWide *N = dyadic_wide_of_double(ar, 0.0);
    for (int i = 0; i < 4; i++)
    {
      c[i] = dyadic_wide_of_double(ar, q[i]);
      N = dyadic_wide_add_signed(ar, N, 1, dyadic_wide_mul(ar, c[i], c[i]), 1);
    }
    for (int i = 0; i < 4; i++)
      q[i] = (q[i] == 0.0) ? 0.0 :
        dyadic_wide_nearest_offset_root(ar, 0.0, c[i], N);
  }
  dyadic_wide_arena_free(ar);
  return;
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
pose_from_wkb(const uint8 *wkb, size_t size)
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
uint8 *
pose_as_wkb(const Pose *pose, uint8 variant, size_t *size_out)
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
pose_as_hexwkb(const Pose *pose, uint8 variant, size_t *size_out)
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
uint8 *
pose_as_ewkb(const Pose *pose, uint8 variant, size_t *size_out)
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
pose_as_hexewkb(const Pose *pose, uint8 variant, size_t *size_out)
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
pose_make_2d(double x, double y, double theta, bool geodetic, int32 srid)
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
  double Z, bool geodetic, int32 srid)
{
  /* Ensure the validity of the arguments: finite numbers, as #cbuffer_make
   * requires of its centre and radius, since the norm test of the
   * quaternion lets a NaN through */
  if (! ensure_finite(x) || ! ensure_finite(y) || ! ensure_finite(z) ||
      ! ensure_finite(W) || ! ensure_finite(X) || ! ensure_finite(Y) ||
      ! ensure_finite(Z) || ! ensure_unit_norm(W, X, Y, Z))
    return NULL;

  /* The unit quaternion the pose stores (#pose_quaternion_unit) */
  double q[4] = {W, X, Y, Z};
  pose_quaternion_unit(q);
  W = q[0]; X = q[1]; Y = q[2]; Z = q[3];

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
 * accounting for the @p (-π, π] wrap. For 3D poses this is the angle
 * @p 2 · atan2(|v|, w) of the relative rotation @p (w, v) = q2 · q1*, the
 * second quaternion taken in the hemisphere of the first, the shorter of
 * the two equivalent rotations (#pose3d_relative_halfangle); unlike
 * @p 2 · acos(|q1 · q2|) it keeps its precision at small angles and reads
 * no norm.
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
  /* Twice the half-angle the interpolation turns by
   * (#pose3d_relative_halfangle) */
  double pw, pv[3];
  return 2.0 * pose3d_relative_halfangle(pose1->data + 3, pose2->data + 3,
    &pw, pv, NULL);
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
 * angle. A 3D pose stores a unit quaternion (#pose_quaternion_unit), so it is
 * returned as it is stored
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

  return pose_make_3d(pose->data[0], pose->data[1], pose->data[2],
    pose->data[3], pose->data[4], pose->data[5], pose->data[6],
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
     * to unit length (#pose_quaternion_unit), as #pose_make_3d does; a zero
     * quaternion is left to the refusal of #pose_make_3d */
    double q[4] = {W, X, Y, Z};
    if (W != 0.0 || X != 0.0 || Y != 0.0 || Z != 0.0)
      pose_quaternion_unit(q);
    result = pose_make_3d(x, y, z, q[0], q[1], q[2], q[3],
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
 * @errval SRID_INVALID
 * @csqlfn #Pose_srid()
 */
int32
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
pose_set_srid(const Pose *pose, int32 srid)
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
  /* The unit quaternion and the representative a pose stores */
  double q[4] = {W, X, Y, Z};
  pose_quaternion_unit(q);
  W = q[0]; X = q[1]; Y = q[2]; Z = q[3];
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
pose_transform(const Pose *pose, int32 srid_to)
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
  int32 srid, bool is_forward)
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
