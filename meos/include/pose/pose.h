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
#include "geo/geo_dyadic.h"

/*****************************************************************************
 * Struct definitions
 *****************************************************************************/

/**
 * @brief Structure to represent pose values
 * @details
 * flags (8 bits, x = unused): xxZXxxxx
 * data: 2D: [x, y, theta]
 *       3D: [x, y, z, W, X, Y, Z]
 *
 */
struct Pose
{
  int32         vl_len_;       /**< varlena header (do not touch directly!) */
  int8          flags;         /**< flags */
  uint8_t       srid[3];       /**< srid */
  double        data[];        /**< position and orientation values */
};

/**
 * @brief The place of a rotation on the turn of a 3D pose segment: the
 * ratio of the half-angle `atan2(sqrt(Sn), wn)` of the rotation @p pn to the
 * half-angle `atan2(sqrt(S), wd)` of the turn @p pd, both about one axis in
 * one direction, or, where @p halfturn holds, to a half turn of 180 degrees
 * about the axis of @p pd
 */
typedef struct
{
  DyadicWide *pn[4];  /**< The rotation placed (W, X, Y, Z), exact */
  DyadicWide *pd[4];  /**< The turn (W, X, Y, Z), exact */
  const DyadicWide *Sn; /**< The square of the norm of the vector of pn */
  const DyadicWide *S;  /**< The square of the norm of the vector of pd */
  bool halfturn;      /**< The turn is a half turn */
} Pose3dTurnRatio;

/**
 * @brief Where two pose segments over one period meet strictly inside it
 * (#pose2dsegm_meet_place, #pose3dsegm_meet_place)
 */
typedef enum
{
  POSE_MEET_NONE,   /**< They never meet strictly inside the period */
  POSE_MEET_ALL,    /**< They are one throughout */
  POSE_MEET_FRAC,   /**< They meet at an exact fraction */
  POSE_MEET_TURN,   /**< They meet at the ratio of a place on a turn */
  POSE_MEET_ANGLE,  /**< They meet at the fraction of an angle, in 2D */
} PoseMeetKind;

/**
 * @brief The fraction `(atan2(s, c) + coefpi pi + coef0) / G`, `G` not 0, at
 * which an angle turning at a rational rate reaches a target angle
 */
typedef struct
{
  const DyadicWide *s, *c, *coefpi, *coef0, *G;
} PoseAngleRoot;

/**
 * @brief The place where two pose segments over one period meet strictly
 * inside it, its terms held in the arena of a wide context
 */
typedef struct
{
  PoseMeetKind kind;  /**< Where they meet */
  WideFrac f;         /**< The fraction, for #POSE_MEET_FRAC */
  Pose3dTurnRatio r;  /**< The place on a turn, for #POSE_MEET_TURN */
  PoseAngleRoot a;    /**< The fraction of an angle, for #POSE_MEET_ANGLE */
} PoseMeetPlace;

/*****************************************************************************
 * fmgr macros
 *****************************************************************************/

#define DatumGetPoseP(X)         ((Pose *) DatumGetPointer(X))
#define PosePGetDatum(X)         PointerGetDatum(X)
#define PG_GETARG_POSE_P(X)      DatumGetPoseP(PG_GETARG_DATUM(X))
#define PG_RETURN_POSE_P(X)      PG_RETURN_POINTER(X)

/*****************************************************************************/

/* Validity functions */

pg_nodiscard extern bool ensure_valid_pose_geo(const Pose *pose, const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_pose_stbox(const Pose *pose, const STBox *box);
pg_nodiscard extern bool ensure_valid_pose_pose(const Pose *pose1, const Pose *pose2);
extern double pose3d_quaternion_dot(const double *q1, const double *q2,
  double *sign);
extern double pose3d_relative_halfangle(const double *q1, const double *q2,
  double *pw, double *pv, double *pnorm);
extern bool pose3d_segment_translates(const Pose *pose1, const Pose *pose2);
extern size_t pose_sortkey_size(const Pose *pose);
extern uint8_t *pose_sortkey_put(const Pose *pose, uint8_t *out);
pg_nodiscard extern bool ensure_valid_poseset_pose(const Set *s, const Pose *pose);

/* Composition functions */

extern void quaternion_rotate_vector(double W, double X, double Y, double Z,
  double vx, double vy, double vz, double *rx, double *ry, double *rz);
extern void geodetic_to_ecef(const SPHEROID *s, double lon, double lat,
  double h, double *X, double *Y, double *Z);
extern bool ecef_to_geodetic(const SPHEROID *s, double X, double Y, double Z,
  double *lon, double *lat, double *h);
extern bool pose_compose_values(const double *parent, const double *child,
  bool hasz, bool geodetic, double *result);

/* Collinear and interpolation functions */

extern bool pose_collinear(const Pose *pose1, const Pose *pose2,
  const Pose *pose3, TimestampTz t1, TimestampTz t2, TimestampTz t3);
extern Pose *posesegm_interpolate(const Pose *start, const Pose *end,
  double ratio);
extern bool pose_uniform(const Pose *p1, const Pose *p2, const Pose *p3,
  TimestampTz t1, TimestampTz t2, TimestampTz t3);
extern int pose_split_run(const Pose **poses, int count, Pose **values);
extern bool posesegms_meet(const Pose **start1, const Pose **end1,
  const Pose **start2, const Pose **end2, int count, TimestampTz lower,
  TimestampTz upper, TimestampTz *t);
extern const DyadicWide *pose2d_step_wide(DyadicWideArena *ar, double a0,
  double a1, int64 turns);
extern void pose3d_rotation_relative(DyadicWideArena *ar,
  DyadicWide *const *a, DyadicWide *const *b, bool hemi, DyadicWide **r);
extern void pose3d_turn_ratio_norms(DyadicWideArena *ar, Pose3dTurnRatio *r);
extern void pose3d_turn_meet_place(DyadicCtx *ctx, const Pose3dTurnRatio *r,
  bool still, const WideFrac *F, PoseMeetPlace *pl);
extern bool pose3d_rotations_meet_place(DyadicCtx *ctx, DyadicWide *const *q1,
  DyadicWide *const *q2, DyadicWide *const *q3, DyadicWide *const *q4,
  bool still, const WideFrac *F, PoseMeetPlace *pl);
extern bool pose_meet_place_and(DyadicCtx *ctx, PoseMeetPlace *place,
  const PoseMeetPlace *pl);
extern bool pose_meet_place_date(DyadicCtx *ctx, const PoseMeetPlace *pl,
  TimestampTz lower, TimestampTz upper, TimestampTz *t);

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
