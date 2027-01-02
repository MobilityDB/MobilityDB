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
 * @brief Internal API of the Mobility Engine Open Source(MEOS) library
 */

#ifndef __MEOS_INTERNAL_GEO_H__
#define __MEOS_INTERNAL_GEO_H__

/* C */
#include <stddef.h>
/* JSON-C */
#include <json-c/json.h>
/* PROJ */
#include <proj.h>
/* PostgreSQL */
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>

/* The functions declared below are the MEOS API, which the MobilityDB
 * extension exports as libmeos does, so that another extension loaded in the
 * backend can call them; every other function of the extension stays hidden */
#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility push(default)
#endif


/*****************************************************************************
 * Type definitions
 *****************************************************************************/

/**
 * @brief Enumeration that defines the spatial relationships answered by
 * #geom_spatialrel
 */
typedef enum
{
  INTERSECTS =     0,
  CONTAINS =       1,
  TOUCHES =        2,
  COVERS =         3,
} spatialRel;

/*****************************************************************************
 * Direct access to a single point in the GSERIALIZED struct
 *****************************************************************************/

/*
 * Obtain a geometry/geography point from the GSERIALIZED WITHOUT creating
 * the corresponding LWGEOM. These functions constitute a **SERIOUS**
 * break of encapsulation but it is the only way to achieve reasonable
 * performance when manipulating mobility data.
 * The datum_* functions suppose that the GSERIALIZED has been already
 * detoasted. This is typically the case when the datum is within a Temporal*
 * that has been already detoasted with PG_GETARG_TEMPORAL*
 * The first variant (e.g. datum_point2d) is slower than the second (e.g.
 * datum_point2d_p) since the point is passed by value and thus the bytes
 * are copied. The second version is declared const because you aren't allowed
 * to modify the values, only read them.
 */

/**
 * @brief Macro for accessing the GSERIALIZED value of a temporal point.
 * @pre It is assumed that the geometry/geography IS NOT TOASTED
 */
#define DatumGetGserializedP(X)      ((GSERIALIZED *) DatumGetPointer(X))
#define GserializedPGetDatum(X)      PointerGetDatum(X)

/**
 * @brief Flag of the serialized form stating that eight bytes of extended
 * flags follow its SRID, as the vendored liblwgeom's gserialized2.h names it
 */
#ifndef G2FLAG_EXTENDED
#define G2FLAG_EXTENDED  0x10
#endif

/**
 * @brief Return the position of the geometry in its serialized form, after
 * the extended flags and the bounding box the form carries, as
 * #gserialized2_get_geometry_p reads it
 * @details The offset is set by the five low flags (Z, M, bounding box,
 * geodetic, extended), so it is read from a table indexed by the whole byte
 * of the flags, whose higher bits leave the offset as it is, which spares
 * every read the mask of the five. Any geometry, a point included, carries
 * the extended flags where its own flags hold more than Z, M, a bounding box
 * and the geodetic flag
 */
static inline const uint8 *
gs_geometry_ptr(const GSERIALIZED *gs)
{
#define GS_GEOM_OFFSET(f) ((((f) & G2FLAG_EXTENDED) ? 8 : 0) + \
  (FLAGS_GET_BBOX(f) ? 2 * FLAGS_NDIMS_BOX(f) * sizeof(float) : 0))
#define GS_GEOM_OFFSET4(f) GS_GEOM_OFFSET(f), GS_GEOM_OFFSET(f + 1), \
  GS_GEOM_OFFSET(f + 2), GS_GEOM_OFFSET(f + 3)
#define GS_GEOM_OFFSET16(f) GS_GEOM_OFFSET4(f), GS_GEOM_OFFSET4(f + 4), \
  GS_GEOM_OFFSET4(f + 8), GS_GEOM_OFFSET4(f + 12)
  static const uint8 offsets[256] = {
    GS_GEOM_OFFSET16(0), GS_GEOM_OFFSET16(16), GS_GEOM_OFFSET16(32),
    GS_GEOM_OFFSET16(48), GS_GEOM_OFFSET16(64), GS_GEOM_OFFSET16(80),
    GS_GEOM_OFFSET16(96), GS_GEOM_OFFSET16(112), GS_GEOM_OFFSET16(128),
    GS_GEOM_OFFSET16(144), GS_GEOM_OFFSET16(160), GS_GEOM_OFFSET16(176),
    GS_GEOM_OFFSET16(192), GS_GEOM_OFFSET16(208), GS_GEOM_OFFSET16(224),
    GS_GEOM_OFFSET16(240)
  };
#undef GS_GEOM_OFFSET16
#undef GS_GEOM_OFFSET4
#undef GS_GEOM_OFFSET
  return (const uint8 *) gs->data + offsets[gs->gflags];
}

/**
 * @brief Return the coordinates of the non-empty point serialized in a
 * geometry, after its type and its number of points (#gs_geometry_ptr)
 */
#define GS_POINT_PTR(gs)    ( (uint8 *) gs_geometry_ptr(gs) + 8 )

/**
 * @brief Return a pointer to a 2D/3DZ point from the datum/GSERIALIZED
 */
#define DATUM_POINT2D_P(gs)  ( (POINT2D *) GS_POINT_PTR(DatumGetGserializedP(gs)) )
#define DATUM_POINT3DZ_P(gs) ( (POINT3DZ *) GS_POINT_PTR(DatumGetGserializedP(gs)) )

#define GSERIALIZED_POINT2D_P(gs)  ( (POINT2D *) GS_POINT_PTR((gs)) )
#define GSERIALIZED_POINT3DZ_P(gs) ( (POINT3DZ *) GS_POINT_PTR((gs)) )
#define GSERIALIZED_POINT3DM_P(gs) ( (POINT3DM *) GS_POINT_PTR((gs)) )
#define GSERIALIZED_POINT4D_P(gs)  ( (POINT4D *) GS_POINT_PTR((gs)) )

/**
 * @brief Return the coordinates of the point of an instant of a temporal
 * point, read in place on the serialized point the instant carries
 * @details The value of a temporal point is passed by reference, so it is the
 * point serialized in the instant, as #tinstant_value_p reads it
 */
static inline const POINT2D *
tpointinst_point2d(const TInstant *inst)
{
  assert(! MEOS_FLAGS_GET_BYVAL(inst->flags));
  return GSERIALIZED_POINT2D_P((const GSERIALIZED *) &inst->value);
}

/*****************************************************************************
 * Internal function accessing the PROJ library
 *****************************************************************************/

extern PJ_CONTEXT *meos_proj_get_context(void);

/*****************************************************************************
 * Round functions
 *****************************************************************************/

extern Datum datum_geo_round(Datum value, Datum size);
extern GSERIALIZED *point_round(const GSERIALIZED *gs, int maxdd);

/*****************************************************************************
 * Base geometry functions a public function chooses between: the planar
 * and the geodetic computation of geo_area, geo_centroid, geo_contains,
 * geo_covers, geo_disjoint, geo_distance, geo_dwithin, geo_intersects,
 * geo_length, geo_perimeter, geo_shortestline and geo_touches, the planar one
 * of geo_max_distance, geo_relate and geo_relate_pattern, and the 2D and the
 * 3D computation of the planar ones
 *****************************************************************************/

extern GSERIALIZED *geog_centroid(const GSERIALIZED *gs, bool use_spheroid);
extern GSERIALIZED *geog_shortestline(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool use_spheroid);
extern GSERIALIZED *geom_centroid(const GSERIALIZED *gs);
extern GSERIALIZED *geom_shortestline(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern GSERIALIZED *geom_shortestline2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern GSERIALIZED *geom_shortestline3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geog_contains(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geog_covers(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geog_disjoint(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool use_spheroid);
extern bool geog_dwithin(const GSERIALIZED *g1, const GSERIALIZED *g2, double tolerance, bool use_spheroid);
extern bool geog_intersects(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool use_spheroid);
extern bool geog_touches(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_contains(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_covers(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_disjoint(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_disjoint2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_dwithin(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist);
extern bool geom_dwithin2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist);
extern bool geom_dwithin3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist);
extern bool geom_intersects(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_intersects2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_intersects3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern char *geom_relate(const GSERIALIZED *gs1, const GSERIALIZED *gs2, size_t *size_out);
extern bool geom_relate_pattern(const GSERIALIZED *gs1, const GSERIALIZED *gs2, const char *patt);
extern bool geom_touches(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern double geog_area(const GSERIALIZED *gs, bool use_spheroid);
extern double geog_distance(const GSERIALIZED *g1, const GSERIALIZED *g2, bool use_spheroid);
extern double geog_length(const GSERIALIZED *gs, bool use_spheroid);
extern double geog_perimeter(const GSERIALIZED *gs, bool use_spheroid);
extern double geom_area(const GSERIALIZED *gs);
extern double geom_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern double geom_distance2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern double geom_distance3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern double geom_length(const GSERIALIZED *gs);
extern double geom_max_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern double geom_max_distance2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern double geom_max_distance3d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern double geom_perimeter(const GSERIALIZED *gs);

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

extern GSERIALIZED *geo_scale_geo_intl(const GSERIALIZED *gs, const GSERIALIZED *scale, const GSERIALIZED *sorigin);

/******************************************************************************
 * Functions for box types
 *****************************************************************************/

/* Constructor functions for box types */

extern void stbox_set(bool hasx, bool hasz, bool geodetic, int32 srid, double xmin, double xmax, double ymin, double ymax, double zmin, double zmax, const Span *s, STBox *result);

/*****************************************************************************/

/* Conversion functions for box types */

extern void gbox_set_stbox(const GBOX *bbox, int32 srid, STBox *result);
extern bool geo_set_stbox(const GSERIALIZED *gs, STBox *result);
extern void geoarr_set_stbox(const Datum *values, int count, STBox *result);
extern bool spatial_set_stbox(Datum d, MeosType basetype, STBox *result);
extern void spatialset_set_stbox(const Set *set, STBox *result);
extern Datum distance_spatialset_value(const Set *s, Datum value,
  bool spheroid);
extern Datum distance_spatialset_spatialset(const Set *s1, const Set *s2,
  bool spheroid);
extern void stbox_set_box3d(const STBox *bbox, BOX3D *result);
extern void stbox_set_gbox(const STBox *bbox, GBOX *result);
extern void tstzset_set_stbox(const Set *s, STBox *result);
extern void timestamptz_set_stbox(TimestampTz t, STBox *result);
extern void tstzspan_set_stbox(const Span *s, STBox *result);
extern void tstzspanset_set_stbox(const SpanSet *s, STBox *result);

/*****************************************************************************/

/* Transformation functions for box types */

extern void stbox_expand(const STBox *box1, STBox *box2);
extern bool stbox_expand_space_set(const STBox *bbox, double d, STBox *result);
extern STBox *stbox_shift_scale_time_intl(const STBox *bbox, const Interval *shift, const Interval *duration);

/*****************************************************************************/

/*****************************************************************************/

/* Bounding box operators for spatiotemporal box types */

extern bool stbox_contains(const STBox *box1, const STBox *box2);
extern bool stbox_contained(const STBox *box1, const STBox *box2);
extern bool stbox_overlaps(const STBox *box1, const STBox *box2);
extern bool stbox_same(const STBox *box1, const STBox *box2);
extern bool stbox_adjacent(const STBox *box1, const STBox *box2);
extern bool stbox_contiguous(const STBox *box1, const STBox *box2);
extern bool stbox_left(const STBox *box1, const STBox *box2);
extern bool stbox_right(const STBox *box1, const STBox *box2);
extern bool stbox_overleft(const STBox *box1, const STBox *box2);
extern bool stbox_overright(const STBox *box1, const STBox *box2);
extern bool stbox_below(const STBox *box1, const STBox *box2);
extern bool stbox_above(const STBox *box1, const STBox *box2);
extern bool stbox_overbelow(const STBox *box1, const STBox *box2);
extern bool stbox_overabove(const STBox *box1, const STBox *box2);
extern bool stbox_front(const STBox *box1, const STBox *box2);
extern bool stbox_back(const STBox *box1, const STBox *box2);
extern bool stbox_overfront(const STBox *box1, const STBox *box2);
extern bool stbox_overback(const STBox *box1, const STBox *box2);
extern bool stbox_before(const STBox *box1, const STBox *box2);
extern bool stbox_after(const STBox *box1, const STBox *box2);
extern bool stbox_overbefore(const STBox *box1, const STBox *box2);
extern bool stbox_overafter(const STBox *box1, const STBox *box2);

/*****************************************************************************/

/* Set functions for box types */

extern bool inter_stbox_stbox(const STBox *box1, const STBox *box2, STBox *result);
extern GSERIALIZED *stbox_geo(const STBox *bbox);

/* Comparison functions for box types */

extern uint8 *stbox_sortkey_intl(const STBox *bbox, size_t *size);

/*****************************************************************************
 * Functions for temporal types
 *****************************************************************************/

/* Input and output functions */

extern TInstant *tgeogpointinst_from_mfjson(json_object *mfjson, int32 srid);
extern TInstant *tgeogpointinst_in(const char *str);
extern TSequence *tgeogpointseq_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequence *tgeogpointseq_in(const char *str, interpType interp);
extern TSequenceSet *tgeogpointseqset_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequenceSet *tgeogpointseqset_in(const char *str);
extern TInstant *tgeompointinst_from_mfjson(json_object *mfjson, int32 srid);
extern TInstant *tgeompointinst_in(const char *str);
extern TSequence *tgeompointseq_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequence *tgeompointseq_in(const char *str, interpType interp);
extern TSequenceSet *tgeompointseqset_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequenceSet *tgeompointseqset_in(const char *str);
extern TInstant *tgeographyinst_from_mfjson(json_object *mfjson, int32 srid);
extern TInstant *tgeographyinst_in(const char *str);
extern TSequence *tgeographyseq_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequence *tgeographyseq_in(const char *str, interpType interp);
extern TSequenceSet *tgeographyseqset_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequenceSet *tgeographyseqset_in(const char *str);
extern TInstant *tgeometryinst_from_mfjson(json_object *mfjson, int32 srid);
extern TInstant *tgeometryinst_in(const char *str);
extern TSequence *tgeometryseq_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequence *tgeometryseq_in(const char *str, interpType interp);
extern TSequenceSet *tgeometryseqset_from_mfjson(json_object *mfjson, int32 srid, interpType interp);
extern TSequenceSet *tgeometryseqset_in(const char *str);

/*****************************************************************************/

/* Constructor functions */

/*****************************************************************************/

/* Conversion functions */

extern GSERIALIZED *tspatial_to_geomeas_intl(const Temporal *temp);
extern bool tpoint_tfloat_to_geomeas_intl(const Temporal *tpoint, const Temporal *meas, bool segmentize, GSERIALIZED **result);

/*****************************************************************************/

/* Accessor functions */

/*****************************************************************************/

/* Transformation functions */

extern Temporal *tgeo_scale_geo_intl(const Temporal *temp, const GSERIALIZED *scale, const GSERIALIZED *sorigin);

/*****************************************************************************/

/* Modification functions */

/*****************************************************************************/

/* Bounding box functions */

extern void tspatial_set_stbox(const Temporal *temp, STBox *result);
extern void tgeoinst_set_stbox(const TInstant *inst, STBox *bbox);
extern void tspatialseq_set_stbox(const TSequence *seq, STBox *bbox);
extern void tspatialseqset_set_stbox(const TSequenceSet *ss, STBox *bbox);

/*****************************************************************************/

/* Restriction functions */

extern Temporal *tgeo_restrict_elevation(const Temporal *temp, const Span *s, bool atfunc);
extern Temporal *tgeo_restrict_elevation_intl(const Temporal *temp, const Span *s, bool atfunc);
extern Temporal *tgeo_restrict_geom(const Temporal *temp, const GSERIALIZED *gs, bool atfunc);
extern Temporal *tgeo_restrict_stbox(const Temporal *temp, const STBox *bbox, bool border_inc, bool atfunc);
extern TInstant *tgeoinst_restrict_geom(const TInstant *inst, const GSERIALIZED *gs, bool atfunc);
extern TInstant *tgeoinst_restrict_stbox(const TInstant *inst, const STBox *bbox, bool border_inc, bool atfunc);
extern Temporal *tgeoseq_restrict_geom(const TSequence *seq, const GSERIALIZED *gs, bool atfunc);
extern Temporal *tgeoseq_restrict_stbox(const TSequence *seq, const STBox *bbox, bool border_inc, bool atfunc);
extern TSequenceSet *tgeoseqset_restrict_geom(const TSequenceSet *ss, const GSERIALIZED *gs, bool atfunc);
extern TSequenceSet *tgeoseqset_restrict_stbox(const TSequenceSet *ss, const STBox *bbox, bool border_inc, bool atfunc);

/* Native temporal-point geometry-clip engine */

extern void *geo_edge_ctx_make(const GSERIALIZED *gs);
extern bool geo_is_planar_linear(const GSERIALIZED *gs);
extern bool geo_clip_subject(const GSERIALIZED *gs);
extern bool geo_is_planar_areal(const GSERIALIZED *gs);
extern bool geo_every_part_bounds_area(const GSERIALIZED *gs);
extern bool geo_is_point_set(const GSERIALIZED *gs);
extern int geo_meos_coverage(const GSERIALIZED *gs);
extern GSERIALIZED *geo_points_covered(const GSERIALIZED *pts,
  const GSERIALIZED *gs, bool covered);
extern GSERIALIZED *geo_clip_linear_geom(const GSERIALIZED *line,
  const GSERIALIZED *gs, bool inside);
extern void geo_edge_ctx_free(void *ctx);
extern Temporal *tpoint_linear_inter_geom(const Temporal *temp, const GSERIALIZED *gs, bool clip);
extern Temporal *tpoint_linear_union_boundary(const Temporal *temp, const GSERIALIZED *gs, const GSERIALIZED *flat);
extern Temporal *tpoint_linear_inter_geom_ctx(const Temporal *temp, const void *ctx, bool clip);
extern Temporal *tpoint_linear_dwithin_geom(const Temporal *temp, const GSERIALIZED *gs, double dist);
extern Temporal *tpoint_linear_dwithin_geom_ctx(const Temporal *temp, const void *ctx, double dist);
extern Temporal *tpoint_linear_distance_geom(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tpoint_linear_restrict_geom(const Temporal *temp, const GSERIALIZED *gs, bool atfunc);
extern Temporal *tpoint_linear_restrict_geom3d(const Temporal *temp, const GSERIALIZED *gs, bool atfunc);
extern int geom_meos_coverage(const LWGEOM *geom);

/*****************************************************************************/

/* Traditional comparison functions */

/*****************************************************************************/

/* Ever/always functions */

/*****************************************************************************/

/* Mathematical functions */

/*****************************************************************************/

/* Distance functions */

extern double stbox_nad(const STBox *box1, const STBox *box2, bool spheroid);

/*****************************************************************************
 * Spatial functions for temporal points
 *****************************************************************************/

/* Spatial accessor functions for temporal points */

extern int32 spatial_srid(Datum d, MeosType basetype);
extern bool spatial_set_srid(Datum d, MeosType basetype, int32 srid);
extern int tspatialinst_srid(const TInstant *inst);
extern TSequenceSet *tpointseq_azimuth(const TSequence *seq);
extern TSequence *tpointseq_cumulative_length(const TSequence *seq, double prevlength, bool spheroid);
extern bool tpointseq_is_simple(const TSequence *seq);
extern double tpointseq_length(const TSequence *seq, bool spheroid);
extern GSERIALIZED *tpointseq_linear_trajectory(const TSequence *seq, bool unary_union);
extern STBox *tgeoinst_stboxes(const TInstant *inst);
extern STBox *tgeoseq_stboxes(const TSequence *seq, int *count);
extern STBox *tgeoseq_split_n_stboxes(const TSequence *seq, int max_count, int *count);
extern STBox *tgeoseq_split_each_n_stboxes(const TSequence *seq, int elem_count, int *count);
extern TSequenceSet *tpointseqset_azimuth(const TSequenceSet *ss);
extern TSequenceSet *tpointseqset_cumulative_length(const TSequenceSet *ss, bool spheroid);
extern bool tpointseqset_is_simple(const TSequenceSet *ss);
extern double tpointseqset_length(const TSequenceSet *ss, bool spheroid);
extern STBox *tgeoseqset_stboxes(const TSequenceSet *ss, int *count);
extern STBox *tgeoseqset_split_n_stboxes(const TSequenceSet *ss, int max_count, int *count);
extern STBox *tgeoseqset_split_each_n_stboxes(const TSequenceSet *ss, int elem_count, int *count);
extern STBox *tgeo_stboxes_intl(const Temporal *temp, int *count);
extern STBox *tgeo_split_n_stboxes_intl(const Temporal *temp, int box_count, int *count);
extern STBox *tgeo_split_each_n_stboxes_intl(const Temporal *temp, int elem_count, int *count);
extern STBox *tgeo_merge_n_stboxes_intl(const Temporal *temp, int box_count, int *count);
extern STBox *tgeo_merge_each_n_stboxes_intl(const Temporal *temp, int elem_count, int *count);
extern STBox *tgeo_merge_query_stboxes_intl(const Temporal *temp, const STBox *query, int *count);
extern Temporal *tpoint_get_coord(const Temporal *temp, int coord);

/*****************************************************************************/

/* Spatial transformation functions for temporal points */

extern TInstant *tgeominst_tgeoginst(const TInstant *inst, bool oper);
extern TSequence *tgeomseq_tgeogseq(const TSequence *seq, bool oper);
extern TSequenceSet *tgeomseqset_tgeogseqset(const TSequenceSet *ss, bool oper);
extern Temporal *tgeom_tgeog(const Temporal *temp, bool oper);
extern Temporal *tgeo_tpoint(const Temporal *temp, bool oper);
extern void tspatialinst_set_srid(TInstant *inst, int32 srid);
extern TSequence **tpointseq_make_simple(const TSequence *seq, int *count);
extern void tspatialseq_set_srid(TSequence *seq, int32 srid);
extern TSequence **tpointseqset_make_simple(const TSequenceSet *ss, int *count);
extern void tspatialseqset_set_srid(TSequenceSet *ss, int32 srid);

/*****************************************************************************/

/* Local aggregate functions */

extern GSERIALIZED *tpointseq_twcentroid(const TSequence *seq);
extern GSERIALIZED *tpointseqset_twcentroid(const TSequenceSet *ss);

/*****************************************************************************/

/* Compact functions for final append aggregate */


/*****************************************************************************/

/* Aggregate functions */


/*****************************************************************************/

/* Tile functions for span and temporal types */


/*****************************************************************************/

/* Similarity functions */


/*****************************************************************************/

#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility pop
#endif

#endif /* __MEOS_INTERNAL_GEO_H__ */
