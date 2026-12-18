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

#ifndef __POSE_H__
#define __POSE_H__

/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_pose.h>

/*****************************************************************************
 * Struct definitions
 *****************************************************************************/

/**
 * @brief Structure to represent pose values
 * @details
 * flags (8 bits, x = unused): xxZXxxxx
 * data: 2D: [x, y, theta]
 *       3D: [x, y, z, W, X, Z, Y]
 *
 */
struct Pose
{
  int32         vl_len_;       /**< varlena header (do not touch directly!) */
  int8          flags;         /**< flags */
  uint8_t       srid[3];       /**< srid */
  double        data[];        /**< position and orientation values */
};

/*****************************************************************************
 * fmgr macros
 *****************************************************************************/

#define DatumGetPoseP(X)         ((Pose *) DatumGetPointer(X))
#define PosePGetDatum(X)         PointerGetDatum(X)
#define PG_GETARG_POSE_P(X)      DatumGetPoseP(PG_GETARG_DATUM(X))
#define PG_RETURN_POSE_P(X)      PG_RETURN_POINTER(X)

/*****************************************************************************/

/* Validity functions */

extern bool ensure_valid_pose_geo(const Pose *pose, const GSERIALIZED *gs);
extern bool ensure_valid_pose_stbox(const Pose *pose, const STBox *box);
extern bool ensure_valid_pose_pose(const Pose *pose1, const Pose *pose2);
extern double pose3d_quaternion_dot(const double *q1, const double *q2,
  double *sign);
extern double pose3d_relative_halfangle(const double *q1, const double *q2,
  double *pw, double *pv, double *pnorm);
extern bool pose3d_segment_translates(const Pose *pose1, const Pose *pose2);
extern size_t pose_sortkey_size(const Pose *pose);
extern uint8_t *pose_sortkey_put(const Pose *pose, uint8_t *out);
extern bool ensure_valid_poseset_pose(const Set *s, const Pose *pose);

/* Composition functions */

extern void quaternion_rotate_vector(double W, double X, double Y, double Z,
  double vx, double vy, double vz, double *rx, double *ry, double *rz);
extern void geodetic_to_ecef(const SPHEROID *s, double lon, double lat,
  double h, double *X, double *Y, double *Z);
extern void ecef_to_geodetic(const SPHEROID *s, double X, double Y, double Z,
  double *lon, double *lat, double *h);
extern void pose_compose_values(const double *parent, const double *child,
  bool hasz, bool geodetic, double *result);

/* Collinear and interpolation functions */

extern bool pose_collinear(const Pose *pose1, const Pose *pose2,
  const Pose *pose3, TimestampTz t1, TimestampTz t2, TimestampTz t3);
extern Pose *posesegm_interpolate(const Pose *start, const Pose *end,
  double ratio);
extern bool pose_uniform(const Pose *p1, const Pose *p2, const Pose *p3,
  TimestampTz t1, TimestampTz t2, TimestampTz t3);
extern int pose_split_run(const Pose **poses, int count, Pose **values);
/**
 * @brief The ratio at which a 2D pose lies along one coordinate of a 2D pose
 * segment, `(v + kn T - v0) / (v1 + kd T - v0)` with `T = 2 M_PI`, each term
 * a sum of doubles held exactly (#pose2dsegm_ratio)
 */
typedef struct
{
  double v0;      /**< The coordinate at the start */
  double v1;      /**< The coordinate at the end */
  double v;       /**< The coordinate of the pose located */
  int kd;         /**< Whole turns added to the end: the angle's shortest turn */
  int kn;         /**< Whole turns added to the pose: the angle read unwrapped */
} PoseRatio;

extern int pose_ratio_cmp(const PoseRatio *a, const PoseRatio *b);
extern bool pose2dsegm_ratio(const Pose *start, const Pose *end,
  const Pose *value, PoseRatio *ratio);
extern bool pose2dsegm_meet(const Pose *start1, const Pose *end1,
  const Pose *start2, const Pose *end2, TimestampTz lower, TimestampTz upper,
  TimestampTz *t);
extern bool pose3dsegm_meet(const Pose *start1, const Pose *end1,
  const Pose *start2, const Pose *end2, TimestampTz lower, TimestampTz upper,
  TimestampTz *t);
extern long double pose_ratio_value(const PoseRatio *r);

/**
 * @brief The exact place of a pose on a pose segment (#posesegm_location):
 * the ratio of a coordinate or of the angle (#PoseRatio), or, for a 3D pose
 * whose position stands still, the ratio of the half-angle of its rotation
 * relative to the start to that of the segment's
 */
typedef struct
{
  bool halfangle;   /**< Placed by the ratio of two half-angles */
  PoseRatio r;      /**< The ratio, where not placed by half-angles */
  double q1[4];     /**< The quaternion of the start, by half-angles */
  double q2[4];     /**< That of the end */
  double q[4];      /**< That of the pose */
} PoseLocation;

extern bool posesegm_location(const Pose *start, const Pose *end,
  const Pose *value, PoseLocation *loc);
extern long double pose_location_value(const PoseLocation *loc);
extern int pose_location_cmp(const PoseLocation *loc, int64 m, double half,
  int64 d);
extern long double posesegm_locate(const Pose *start, const Pose *end,
  const Pose *value);

/* Input/output functions */

extern char *pose_wkt_out(const Pose *pose, bool extended, int maxdd,
  size_t *size_out);

extern Pose *pose_parse(const char **str, bool end);

extern Datum datum_pose_point(Datum pose);
extern Datum datum_pose_geopoint(Datum pose);
extern Datum datum_pose_yaw(Datum pose);
extern Datum datum_pose_pitch(Datum pose);
extern Datum datum_pose_roll(Datum pose);
extern Datum datum_pose_apply_geo(Datum pose, Datum body);
extern Datum datum_pose_compose(Datum body, Datum frame);
extern Datum datum_pose_inverse(Datum pose);

/* Transformation functions */

extern Pose *pose_motion(const Pose *pose, const Pose *frame);
extern Datum datum_pose_motion(Datum pose, Datum frame);
extern Pose *pose_motion_translate(double deltax, double deltay,
  double deltaz, int32_t srid);
extern Pose *pose_motion_rotate(double angle, double x0, double y0,
  int32_t srid);
extern Pose *pose_motion_rotate_x(double angle, int32_t srid);
extern Pose *pose_motion_rotate_y(double angle, int32_t srid);

extern Datum datum_pose_round(Datum pose, Datum size);
extern void pose_quaternion_unit(double *q);
extern void pose_quaternion_mul(double aw, double ax, double ay, double az,
  double bw, double bx, double by, double bz,
  double *ow, double *ox, double *oy, double *oz);
extern void pose_ypr_to_quaternion(double yaw_rad, double pitch_rad,
  double roll_rad, double *W, double *X, double *Y, double *Z);
extern void pose_quaternion_to_ypr(double W, double X, double Y, double Z,
  double *yaw_rad, double *pitch_rad, double *roll_rad);
extern void pose_enu_to_ecef_quaternion(double lat_rad, double lon_rad,
  double *W, double *X, double *Y, double *Z);
extern Pose *pose_transf_pj(const Pose *pose, int32_t srid_to,
  const LWPROJ *pj);

/* Spatial reference system functions */

extern void pose_set_srid_intl(Pose *pose, int32_t srid);

/* Distance */

extern double pose_geo_distance(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2);
extern Datum pose_distance(Datum pose1, Datum pose2);

/* Box functions */

extern void lwgeom_apply_pose(const Pose *pose, LWGEOM *geom);
extern bool pose_set_stbox(const Pose *pose, STBox *box);
extern void posearr_set_stbox(const Datum *values, int count, STBox *box);
extern bool pose_timestamptz_set_stbox(const Pose *pose, TimestampTz t,
  STBox *box);
extern bool pose_tstzspan_set_stbox(const Pose *pose, const Span *p,
  STBox *box);

/*****************************************************************************/

#endif /* __POSE_H__ */
