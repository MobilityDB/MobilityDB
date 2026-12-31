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
 * @brief Spatial functions for temporal points
 */

#ifndef __TGEO_SPATIALFUNCS_H__
#define __TGEO_SPATIALFUNCS_H__

/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include "geo/geo_funcs.h"
#include "temporal/lifting.h"
#include "temporal/temporal.h"

/** Symbolic constants for transforming tgeompoint <-> tgeogpoint */
#define TGEOMP_TO_TGEOGP    true
#define TGEOGP_TO_TGEOMP    false

/** Symbolic constants for transforming tgeompoint <-> tgeogpoint */
#define TGEOM_TO_TGEOG      true
#define TGEOG_TO_TGEOM      false

/** Symbolic constants for transforming tgeo <-> tpoint */
#define TGEO_TO_TPOINT      true
#define TPOINT_TO_TGEO      false

/*****************************************************************************/

/* Constructor functions */

extern double timestamptz_to_measure(TimestampTz t);
extern size_t tpointinst_coords_size(bool hasz);
extern void tpointinst_coords_set(TInstant *inst, const TInstant *model,
  double x, double y, double z, bool hasz, bool geodetic, int32_t srid,
  TimestampTz t);
extern TInstant *tpointinst_make_coords(double x, double y, double z,
  bool hasz, bool geodetic, int32_t srid, TimestampTz t);

/* Utility functions */

extern GSERIALIZED *geo_values_collect(const Temporal *temp, bool unary_union);
extern GSERIALIZED *geoarr_collect(GSERIALIZED **gsarr, int count);

extern void datum_point4d(Datum value, POINT4D *p);
extern bool datum_point_eq(Datum point1, Datum point2);
extern bool datum_point_eq_intl(Datum point1, Datum point2);
extern Datum datum2_point_eq(Datum point1, Datum point2);
extern Datum datum2_point_ne(Datum point1, Datum point2);
extern Datum datum2_geom_centroid(Datum geo);
extern Datum datum2_geog_centroid(Datum geo, Datum spheroid);

/* Generic functions */

extern varfunc geo_distance_fn(int16 flags);
extern varfunc pt_distance_fn(int16 flags);
extern void geo_distance_lfinfo(int16 flags, bool spheroid,
  LiftedFunctionInfo *lfinfo);
extern void pt_distance_lfinfo(int16 flags, bool spheroid,
  LiftedFunctionInfo *lfinfo);
extern Datum datum_geo_distance(Datum value1, Datum value2, int16 flags,
  bool spheroid);
extern Datum datum_pt_distance(Datum value1, Datum value2, int16 flags,
  bool spheroid);
extern Datum datum_geom_distance2d(Datum geom1, Datum geom2);
extern Temporal *tgeo_scale_pow2(const Temporal *temp, double scale);
extern double tspatial_magnitude(const Temporal *temp);
extern Datum datum_geom_distance3d(Datum geom1, Datum geom2);
extern Datum datum_geog_distance(Datum geog1, Datum geog2, Datum spheroid);
extern Datum datum_pt_distance2d(Datum geom1, Datum geom2);
extern Datum datum_pt_distance3d(Datum geom1, Datum geom2);
extern int16 spatial_flags(Datum d, MeosType basetype);

/* Validity functions */

pg_nodiscard extern bool ensure_spatial_validity(const Temporal *temp1,
  const Temporal *temp2);
extern int spheroid_init_from_srid(int32_t srid, SPHEROID *s);
pg_nodiscard extern bool ensure_same_geodetic_tspatial_geo(const Temporal *temp,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_same_geodetic_set_geo(const Set *s,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_geoset_geo(const Set *s, const GSERIALIZED *gs);
extern bool same_dimensionality_tspatial_geo(const Temporal *temp,
  const GSERIALIZED *gs);
extern Temporal *tgeo_force2d_intl(const Temporal *temp);
extern Temporal *tgeo_tgeo_common_dims(const Temporal *temp1, const Temporal *temp2, const Temporal **out1, const Temporal **out2);
extern void *tgeo_geo_common_dims(const Temporal *temp, const GSERIALIZED *gs, const Temporal **outt, const GSERIALIZED **outg);
extern Temporal **tgeoarr_tgeoarr_common_dims(const Temporal **arr1, int count1, const Temporal **arr2, int count2, const Temporal ***out1, const Temporal ***out2);
pg_nodiscard extern bool ensure_same_dimensionality_tspatial_geo(const Temporal *temp,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_same_spatial_dimensionality_stbox_geo(const STBox *box,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_same_geodetic_stbox_geo(const STBox *box,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_stbox_geo(const STBox *box, const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_tspatial_geo(const Temporal *temp,
  const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_tspatial_stbox(const Temporal *temp,
  const STBox *box);
pg_nodiscard extern bool ensure_valid_tspatial_tspatial(const Temporal *temp1,
  const Temporal *temp2);
pg_nodiscard extern bool ensure_valid_tgeo_stbox(const Temporal *temp, const STBox *box);
pg_nodiscard extern bool ensure_valid_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_tgeo_tgeo(const Temporal *temp1,
  const Temporal *temp2);
pg_nodiscard extern bool ensure_valid_tpoint_geo(const Temporal *temp, const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_valid_tpoint_tpoint(const Temporal *temp1,
  const Temporal *temp2);


/* Functions for extracting coordinates */

extern Temporal *tpoint_get_coord(const Temporal *temp, int coord);

/* Ever/always comparisons */

extern int eacomp_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs,
  Datum (*func)(Datum, Datum, MeosType), bool ever);

/* Functions derived from PostGIS to increase floating-point precision */


/* Fractions of the length of a geography line */

extern POINTARRAY *geog_ptarray_interpolate_points(const POINTARRAY *pa,
  double fraction, const SPHEROID *s, bool repeat);
extern POINTARRAY *geog_ptarray_substring(const POINTARRAY *pa, double from,
  double to, const SPHEROID *s);
extern double geog_ptarray_locate_point(const POINTARRAY *pa,
  const POINT4D *p, const SPHEROID *s);

/* Functions specializing the PostGIS functions ST_LineInterpolatePoint and
 * ST_LineLocatePoint */

extern void point4dsegm_interpolate(const POINT4D *p1, const POINT4D *p2,
  bool geodetic, long double ratio, POINT4D *p);
extern Datum pointsegm_interpolate(Datum start, Datum end,
  long double ratio);
extern double geog_position_height_dist(const POINT4D *p1,
  const POINT4D *p2, const SPHEROID *s);
extern void interpolate_point4d_spheroid(const POINT4D *p1,
  const POINT4D *p2, POINT4D *p, const SPHEROID *s, double f);
extern long double geogpointsegm_closest(Datum start, Datum end, Datum point);
extern long double pointsegm_locate(Datum start, Datum end, Datum point,
  double *dist);

/* Intersection functions */

extern int pointsegm_meet_coord(const double *start1, const double *end1,
  const double *start2, const double *end2, int n);
extern WideFrac pointsegm_meet_frac(DyadicWideArena *ar,
  const double *start1, const double *end1, const double *start2,
  const double *end2, int k);
extern bool pointsegms_meet(const double *const v[4], const TimestampTz t[4],
  int n, TimestampTz lower, TimestampTz upper, int *slower, int *supper,
  TimestampTz *at);
extern int tgeompointsegms_meet(const Datum values[4],
  const TimestampTz t[4], TimestampTz lower, TimestampTz upper, int *slower,
  int *supper, TimestampTz *at);
extern bool tgeompointsegm_meet(Datum start1, Datum end1, Datum start2,
  Datum end2);
extern bool tgeompointsegm_crossing(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper, TimestampTz *t);
extern bool tgeogpointsegm_meet(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper);
extern bool tgeogpointsegm_crossing(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper, TimestampTz *t);
extern int tgeogpointsegm_intersection(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2);

extern bool geopoint_collinear(Datum value1, Datum value2, Datum value3,
  TimestampTz t1, TimestampTz t2, TimestampTz t3, bool hasz, bool geodetic);

/* Trajectory functions */

extern LWLINE *lwline_make(Datum value1, Datum value2);

/* Stop function */

int tpointseq_stops_iter(const TSequence *seq, double maxdist, int64 mintunits,
  TSequence **result);

/*****************************************************************************/

#endif
