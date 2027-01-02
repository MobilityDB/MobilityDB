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
 * @brief API of the Mobility Engine Open Source (MEOS) library
 */

#ifndef __MEOS_GEO_H__
#define __MEOS_GEO_H__

/* C */
#include <stdbool.h>
#include <stdint.h>

/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>

/* The functions declared below are the MEOS API, which the MobilityDB
 * extension exports as libmeos does, so that another extension loaded in the
 * backend can call them; every other function of the extension stays hidden */
#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility push(default)
#endif

/**
 * Structure for the statistics of an array of spatial or spatiotemporal
 * values, from which the selectivity of their operators is estimated
 */
typedef struct NDStats NDStats;

/*****************************************************************************
 * Validity macros
 *****************************************************************************/

/**
 * @brief Macro ensuring that a set is a geometry set
 */
#if MEOS
  #define VALIDATE_GEOMSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type(set, T_GEOMSET) ) \
            return (ret); \
    } while (0)
#else
  #define VALIDATE_GEOMSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_GEOMSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a set is a geography set
 */
#if MEOS
  #define VALIDATE_GEOGSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type(set, T_GEOGSET) ) \
            return (ret); \
    } while (0)
#else
  #define VALIDATE_GEOGSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_GEOGSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a set is of a geometry or geography set
 */
#if MEOS
  #define VALIDATE_GEOSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_geoset_type((set)->settype) ) \
            return (ret); \
    } while (0)
#else
  #define VALIDATE_GEOSET(set, ret) \
    do { \
      assert(set); \
      assert(geoset_type((set)->settype)); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a set is of a spatial set
 */
#if MEOS
  #define VALIDATE_SPATIALSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_spatialset_type((set)->settype) ) \
            return (ret); \
    } while (0)
#else
  #define VALIDATE_SPATIALSET(set, ret) \
    do { \
      assert(set); \
      assert(spatialset_type((set)->settype)); \
    } while (0)
#endif /* MEOS */

/*****************************************************************************/

/**
 * @brief Macro ensuring that a temporal value is a temporal geometry
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TGEOMETRY(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TGEOMETRY) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TGEOMETRY(temp, ret) \
    do { \
      assert(temp); \
      assert((temp)->temptype == T_TGEOMETRY); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is a temporal geography
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TGEOGRAPHY(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TGEOGRAPHY) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TGEOGRAPHY(temp, ret) \
    do { \
      assert(temp); \
      assert((temp)->temptype == T_TGEOGRAPHY); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is a temporal geometry point
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TGEOMPOINT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TGEOMPOINT) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TGEOMPOINT(temp, ret) \
    do { \
      assert(temp); \
      assert((temp)->temptype == T_TGEOMPOINT); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is a temporal geography point
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TGEOGPOINT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TGEOGPOINT) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TGEOGPOINT(temp, ret) \
    do { \
      assert(temp); \
      assert((temp)->temptype == T_TGEOGPOINT); \
      (void) (temp); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is a temporal geometry or
 * geography
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TGEO(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_tgeo_type_all(((Temporal *) (temp))->temptype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TGEO(temp, ret) \
    do { \
      assert(temp); \
      assert(tgeo_type_all(((Temporal *) (temp))->temptype)); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is a temporal geometry
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TGEOM(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_tgeometry_type(((Temporal *) (temp))->temptype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TGEOM(temp, ret) \
    do { \
      assert(temp); \
      assert(tgeometry_type(((Temporal *) (temp))->temptype)); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is of a temporal geography
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TGEOG(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_tgeodetic_type(((Temporal *) (temp))->temptype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TGEOG(temp, ret) \
    do { \
      assert(temp); \
      assert(tgeodetic_type(((Temporal *) (temp))->temptype)); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is of a temporal
 * geometry/geography point
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TPOINT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_tpoint_type(((Temporal *) (temp))->temptype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TPOINT(temp, ret) \
    do { \
      assert(temp); \
      assert(tpoint_type(((Temporal *) (temp))->temptype)); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro ensuring that a temporal value is of a spatiotemporal type
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TSPATIAL(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_tspatial_type(((Temporal *) (temp))->temptype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TSPATIAL(temp, ret) \
    do { \
      assert(temp); \
      assert(tspatial_type(((Temporal *) (temp))->temptype)); \
    } while (0)
#endif /* MEOS */

/*===========================================================================*
 * Functions for static geometries
 *===========================================================================*/

/* Input and output functions */

extern BOX3D *box3d_make(double xmin, double xmax, double ymin, double ymax,
  double zmin, double zmax, int32 srid);
extern BOX3D *box3d_in(const char *str);
extern char *box3d_out(const BOX3D *bbox, int maxdd, size_t *size_out);
extern GBOX *gbox_make(bool hasz, bool hasm, bool geodetic, double xmin,
  double xmax, double ymin, double ymax, double zmin, double zmax, double mmin,
  double mmax);
extern GBOX *gbox_in(const char *str);
extern char *gbox_out(const GBOX *bbox, int maxdd, size_t *size_out);
extern uint8 *geo_as_ewkb(const GSERIALIZED *gs, uint8 variant, size_t *size);
extern char **geoarr_as_ewkt(const GSERIALIZED **geoarr, int count, int maxdd);
extern char **geoarr_as_text(const GSERIALIZED **geoarr, int count, int maxdd);
extern char *geo_as_ewkt(const GSERIALIZED *gs, int maxdd, size_t *size_out);
extern char *geo_as_geojson(const GSERIALIZED *gs, int option, int maxdd, const char *srs, size_t *size_out);
extern char *geo_as_hexewkb(const GSERIALIZED *gs, uint8 variant, size_t *size_out);
extern char *geo_as_hexwkb(const GSERIALIZED *gs, uint8 variant, size_t *size_out);
extern char *geo_as_svg(const GSERIALIZED *gs, bool relative, int maxdd, size_t *size_out);
extern char *geo_as_text(const GSERIALIZED *gs, int maxdd, size_t *size_out);
extern uint8 *geo_as_wkb(const GSERIALIZED *gs, uint8 variant, size_t *size);
extern GSERIALIZED *geo_from_ewkb(const uint8 *wkb, size_t wkb_size, int32 srid);
extern GSERIALIZED *geo_from_geojson(const char *geojson);
extern GSERIALIZED *geo_from_text(const char *wkt, int32 srid);
extern char *geo_out(const GSERIALIZED *gs, size_t *size_out);
extern GSERIALIZED *geog_from_ewkb(const uint8 *wkb, size_t wkb_size);
extern GSERIALIZED *geog_from_ewkt(const char *ewkt);
extern GSERIALIZED *geog_from_geojson(const char *geojson);
extern GSERIALIZED *geog_from_hexewkb(const char *hexwkb);
extern GSERIALIZED *geog_in(const char *str, int32 typmod);
extern GSERIALIZED *geom_from_ewkt(const char *ewkt);
extern GSERIALIZED *geom_from_hexewkb(const char *hexwkb);
extern GSERIALIZED *geom_in(const char *str, int32 typmod);

/* Constructor functions */

extern GSERIALIZED *geo_copy(const GSERIALIZED *gs);
extern GSERIALIZED *geogpoint_make2d(int32 srid, double x, double y);
extern GSERIALIZED *geogpoint_make3d(int32 srid, double x, double y, double z);
extern GSERIALIZED *geompoint_make2d(int32 srid, double x, double y);
extern GSERIALIZED *geompoint_make3d(int32 srid, double x, double y, double z);

/* Conversion functions */

extern GSERIALIZED *geom_to_geog(const GSERIALIZED *geom);
extern GSERIALIZED *geog_to_geom(const GSERIALIZED *geog);

/* Accessor functions */

extern bool geo_is_empty(const GSERIALIZED *gs);
extern bool geo_is_unitary(const GSERIALIZED *gs);
extern int geo_mem_size(const GSERIALIZED *gs);
extern double geo_area(const GSERIALIZED *gs, bool spheroid);
extern GSERIALIZED *geo_centroid(const GSERIALIZED *gs, bool spheroid);
extern double geo_length(const GSERIALIZED *gs, bool spheroid);
extern double geo_perimeter(const GSERIALIZED *gs, bool spheroid);
extern const char *geo_typename(int geotype);
extern bool geom_azimuth(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double *result);
extern int line_num_points(const GSERIALIZED *gs);
extern GSERIALIZED *line_point_n(const GSERIALIZED *geom, int n);

/* Transformation functions */

extern GSERIALIZED *geo_affine(const GSERIALIZED *gs, double a, double b, double c, double d, double e, double f, double g, double h, double i, double xoff, double yoff, double zoff);
extern GSERIALIZED *geo_reverse(const GSERIALIZED *gs);
extern GSERIALIZED *geo_rotate(const GSERIALIZED *gs, double angle, double x0, double y0);
extern GSERIALIZED *geo_rotate_origin(const GSERIALIZED *gs, double angle, const GSERIALIZED *origin);
extern GSERIALIZED *geo_rotate_x(const GSERIALIZED *gs, double angle);
extern GSERIALIZED *geo_rotate_y(const GSERIALIZED *gs, double angle);
extern GSERIALIZED *geo_rotate_z(const GSERIALIZED *gs, double angle);
extern GSERIALIZED *geo_round(const GSERIALIZED *gs, int maxdd);
extern GSERIALIZED *geo_scale(const GSERIALIZED *gs, double xfactor, double yfactor, double zfactor);
extern GSERIALIZED *geo_scale_geo(const GSERIALIZED *gs, const GSERIALIZED *scale);
extern GSERIALIZED *geo_scale_geo_origin(const GSERIALIZED *gs, const GSERIALIZED *scale, const GSERIALIZED *sorigin);
extern GSERIALIZED *geo_segmentize(const GSERIALIZED *gs, double max_seg_length);
extern GSERIALIZED *geo_translate(const GSERIALIZED *gs, double deltax, double deltay, double deltaz);
extern GSERIALIZED *geo_transscale(const GSERIALIZED *gs, double deltax, double deltay, double xfactor, double yfactor);

/* Spatial reference system functions */

extern GSERIALIZED *geo_set_srid(const GSERIALIZED *gs, int32 srid);
extern int32 geo_srid(const GSERIALIZED *gs);
extern const char *srid_srs(int32 srid, bool short_crs);
extern int32 srs_srid(const char *srs);
extern GSERIALIZED *geo_transform(const GSERIALIZED *geom, int32 srid_to);
extern GSERIALIZED *geo_transform_pipeline(const GSERIALIZED *gs, const char *pipelinestr, int32 srid, bool is_forward);

/* Spatial processing functions */

extern GSERIALIZED *geo_collect_garray(GSERIALIZED **gsarr, int count);
extern GSERIALIZED *geo_makeline_garray(GSERIALIZED **gsarr, int count);
extern int geo_num_points(const GSERIALIZED *gs);
extern int geo_num_geometries(const GSERIALIZED *gs);
extern GSERIALIZED *geo_geometry_n(const GSERIALIZED *geom, int n);
extern GSERIALIZED **geo_pointarr(const GSERIALIZED *gs, int *count);
extern GSERIALIZED *geo_points(const GSERIALIZED *gs);
extern GSERIALIZED *geom_array_union(GSERIALIZED **gsarr, int count);
extern GSERIALIZED *geog_array_union(GSERIALIZED **gsarr, int count);
extern GSERIALIZED *geom_boundary(const GSERIALIZED *gs);
extern GSERIALIZED *geom_buffer(const GSERIALIZED *gs, double size, const char *options);
extern GSERIALIZED *geom_convex_hull(const GSERIALIZED *gs);
extern GSERIALIZED *geom_difference2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geom_is_simple(const GSERIALIZED *gs);
extern GSERIALIZED *geom_intersection2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern GSERIALIZED *geom_intersection2d_coll(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern GSERIALIZED *geom_minimum_bounding_radius(const GSERIALIZED *geom, double *radius);
extern GSERIALIZED *geom_oriented_envelope(const GSERIALIZED *gs);
extern GSERIALIZED *geom_symdifference2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern GSERIALIZED *geom_unary_union(const GSERIALIZED *gs);
extern GSERIALIZED *geom_union2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern GSERIALIZED *line_interpolate_point(const GSERIALIZED *gs, double distance_fraction, bool repeat, bool spheroid);
extern double line_locate_point(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid);
extern GSERIALIZED *line_substring(const GSERIALIZED *gs, double origin, double to, bool spheroid);

/* Spatial relationship functions */

extern bool geo_contains(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_covers(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_disjoint(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid);
extern bool geo_dwithin(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double dist, bool spheroid);
extern bool geo_equals(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_intersects(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid);
extern char *geo_relate(const GSERIALIZED *gs1, const GSERIALIZED *gs2, size_t *size_out);
extern bool geo_relate_pattern(const GSERIALIZED *gs1, const GSERIALIZED *gs2, const char *patt);
extern bool geo_touches(const GSERIALIZED *gs1, const GSERIALIZED *gs2);

/* Bounding box functions */

extern STBox *geo_stboxes(const GSERIALIZED *gs, int *count);
extern STBox *geo_merge_each_n_stboxes(const GSERIALIZED *gs, int elem_count, int *count);
extern STBox *geo_merge_n_stboxes(const GSERIALIZED *gs, int box_count, int *count);
extern STBox *geo_merge_query_stboxes(const GSERIALIZED *gs, const STBox *query, int *count);
extern STBox *geo_split_each_n_stboxes(const GSERIALIZED *gs, int elem_count, int *count);
extern STBox *geo_split_n_stboxes(const GSERIALIZED *gs, int box_count, int *count);

/* Distance functions */

extern double geo_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid);
extern double geo_max_distance(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern GSERIALIZED *geo_shortestline(const GSERIALIZED *gs1, const GSERIALIZED *gs2, bool spheroid);

/* Comparison functions */

extern int geo_cmp(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_eq(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_ge(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_gt(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern uint32 geo_hash(const GSERIALIZED *gs);
extern uint64 geo_hash_extended(const GSERIALIZED *gs, uint64 seed);
extern bool geo_le(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_lt(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_ne(const GSERIALIZED *gs1, const GSERIALIZED *gs2);

/*****************************************************************************
 * Functions for spatial sets
 *****************************************************************************/

/* Input and output functions */

extern Set *geogset_in(const char *str);
extern Set *geomset_in(const char *str);
extern char *spatialset_as_text(const Set *set, int maxdd, size_t *size_out);
extern uint8 *spatialset_as_ewkb(const Set *s, uint8 variant, size_t *size_out);
extern char *spatialset_as_ewkt(const Set *set, int maxdd, size_t *size_out);
extern char *spatialset_as_hexewkb(const Set *s, uint8 variant, size_t *size_out);

/* Constructor functions */

extern Set *geoset_make(GSERIALIZED **values, int count);

/* Conversion functions */

extern Set *geo_to_set(const GSERIALIZED *gs);
extern GSERIALIZED *geoset_to_geo(const Set *s);
extern GSERIALIZED *spatialset_to_geom(const Set *s);
extern GSERIALIZED *spatialset_to_geog(const Set *s);
extern Set *geomset_to_geogset(const Set *s);
extern Set *geogset_to_geomset(const Set *s);

/* Accessor functions */

extern GSERIALIZED *geoset_end_value(const Set *s);
extern GSERIALIZED *geoset_start_value(const Set *s);
extern bool geoset_value_n(const Set *s, int n, GSERIALIZED **result);
extern GSERIALIZED **geoset_values(const Set *s, int *count);

/* Set operations */

extern bool contained_geo_set(const GSERIALIZED *gs, const Set *s);
extern bool contains_set_geo(const Set *s, GSERIALIZED *gs);
extern Set *geo_union_transfn(Set *state, const GSERIALIZED *gs);
extern Set *intersection_geo_set(const GSERIALIZED *gs, const Set *s);
extern Set *intersection_set_geo(const Set *s, const GSERIALIZED *gs);
extern Set *minus_geo_set(const GSERIALIZED *gs, const Set *s);
extern Set *minus_set_geo(const Set *s, const GSERIALIZED *gs);
extern Set *union_geo_set(const GSERIALIZED *gs, const Set *s);
extern Set *union_set_geo(const Set *s, const GSERIALIZED *gs);

/* Distance functions */

extern double distance_geoset_geoset(const Set *s1, const Set *s2, bool spheroid);
extern double distance_set_geo(const Set *s, const GSERIALIZED *gs, bool spheroid);

/* SRID functions */

extern Set *spatialset_set_srid(const Set *s, int32 srid);
extern int32 spatialset_srid(const Set *s);
extern Set *spatialset_transform(const Set *s, int32 srid);
extern Set *spatialset_transform_pipeline(const Set *s, const char *pipelinestr, int32 srid, bool is_forward);

/*****************************************************************************
 * Functions for spatiotemporal boxes
 *****************************************************************************/

/* Input/output functions */

extern uint8 *stbox_as_ewkb(const STBox *bbox, uint8 variant, size_t *size_out);
extern char *stbox_as_hexewkb(const STBox *bbox, uint8 variant, size_t *size_out);
extern char *stbox_as_hexwkb(const STBox *bbox, uint8 variant, size_t *size_out);
extern char *stbox_as_text(const STBox *bbox, int maxdd, size_t *size_out);
extern uint8 *stbox_as_wkb(const STBox *bbox, uint8 variant, size_t *size_out);
extern STBox *stbox_from_hexwkb(const char *hexwkb);
extern STBox *stbox_from_wkb(const uint8 *wkb, size_t size);
extern STBox *stbox_in(const char *str);
extern char *stbox_out(const STBox *bbox, int maxdd, size_t *size_out);

/* Constructor functions */

extern STBox *geo_timestamptz_to_stbox(const GSERIALIZED *gs, TimestampTz t);
extern STBox *geo_tstzspan_to_stbox(const GSERIALIZED *gs, const Span *s);
extern STBox *stbox_copy(const STBox *bbox);
extern STBox *stbox_make(bool hasx, bool hasz, bool geodetic, int32 srid, double xmin, double xmax, double ymin, double ymax, double zmin, double zmax, const Span *s);

/* Conversion functions */

extern STBox *geo_to_stbox(const GSERIALIZED *gs);
extern STBox *spatialset_to_stbox(const Set *s);
extern BOX3D *stbox_to_box3d(const STBox *bbox);
extern GBOX *stbox_to_gbox(const STBox *bbox);
extern GSERIALIZED *stbox_to_geo(const STBox *bbox);
extern GSERIALIZED *stbox_to_geom(const STBox *bbox);
extern GSERIALIZED *stbox_to_geog(const STBox *bbox);
extern Span *stbox_to_tstzspan(const STBox *bbox);
extern STBox *timestamptz_to_stbox(TimestampTz t);
extern STBox *tstzset_to_stbox(const Set *s);
extern STBox *tstzspan_to_stbox(const Span *s);
extern STBox *tstzspanset_to_stbox(const SpanSet *ss);

/* Accessor functions */

extern double stbox_area(const STBox *bbox, bool spheroid);
extern uint32 stbox_hash(const STBox *bbox);
extern uint64 stbox_hash_extended(const STBox *bbox, uint64 seed);
extern bool stbox_hast(const STBox *bbox);
extern bool stbox_hasx(const STBox *bbox);
extern bool stbox_hasz(const STBox *bbox);
extern bool stbox_isgeodetic(const STBox *bbox);
extern double stbox_perimeter(const STBox *bbox, bool spheroid);
extern bool stbox_tmax(const STBox *bbox, TimestampTz *result);
extern bool stbox_tmax_inc(const STBox *bbox, bool *result);
extern bool stbox_tmin(const STBox *bbox, TimestampTz *result);
extern bool stbox_tmin_inc(const STBox *bbox, bool *result);
extern double stbox_volume(const STBox *bbox);
extern bool stbox_xmax(const STBox *bbox, double *result);
extern bool stbox_xmin(const STBox *bbox, double *result);
extern bool stbox_ymax(const STBox *bbox, double *result);
extern bool stbox_ymin(const STBox *bbox, double *result);
extern bool stbox_zmax(const STBox *bbox, double *result);
extern bool stbox_zmin(const STBox *bbox, double *result);

/* Transformation functions */

extern STBox *stbox_expand_space(const STBox *bbox, double d);
extern STBox *stbox_expand_time(const STBox *bbox, const Interval *interv);
extern STBox *stbox_get_space(const STBox *bbox);
extern STBox *stbox_quad_split(const STBox *bbox, int *count);
extern STBox *stbox_round(const STBox *bbox, int maxdd);
extern STBox *stbox_scale_time(const STBox *bbox, const Interval *duration);
extern STBox *stbox_shift_scale_time(const STBox *bbox, const Interval *shift, const Interval *duration);
extern STBox *stbox_shift_time(const STBox *bbox, const Interval *shift);
extern STBox *stboxarr_round(const STBox *boxarr, int count, int maxdd);

/* SRID functions */

extern STBox *stbox_set_srid(const STBox *bbox, int32 srid);
extern int32 stbox_srid(const STBox *bbox);
extern STBox *stbox_transform(const STBox *bbox, int32 srid);
extern STBox *stbox_transform_pipeline(const STBox *bbox, const char *pipelinestr, int32 srid, bool is_forward);

/* Topological functions */

extern bool adjacent_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool contained_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool contains_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overlaps_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool same_stbox_stbox(const STBox *box1, const STBox *box2);

/* Position functions */

extern bool above_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool after_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool back_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool before_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool below_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool front_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool left_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overabove_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overafter_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overback_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overbefore_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overbelow_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overfront_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overleft_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool overright_stbox_stbox(const STBox *box1, const STBox *box2);
extern bool right_stbox_stbox(const STBox *box1, const STBox *box2);

/* Topological functions for a span and a spatiotemporal box */

extern bool adjacent_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool adjacent_tstzspan_stbox(const Span *s, const STBox *bbox);
extern bool contained_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool contained_tstzspan_stbox(const Span *s, const STBox *bbox);
extern bool contains_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool contains_tstzspan_stbox(const Span *s, const STBox *bbox);
extern bool overlaps_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool overlaps_tstzspan_stbox(const Span *s, const STBox *bbox);
extern bool same_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool same_tstzspan_stbox(const Span *s, const STBox *bbox);

/* Position functions for a span and a spatiotemporal box */

extern bool after_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool after_tstzspan_stbox(const Span *s, const STBox *bbox);
extern bool before_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool before_tstzspan_stbox(const Span *s, const STBox *bbox);
extern bool overafter_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool overafter_tstzspan_stbox(const Span *s, const STBox *bbox);
extern bool overbefore_stbox_tstzspan(const STBox *bbox, const Span *s);
extern bool overbefore_tstzspan_stbox(const Span *s, const STBox *bbox);

/* Topological functions for a span set and a spatiotemporal box */

extern bool adjacent_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool adjacent_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern bool contained_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool contained_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern bool contains_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool contains_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern bool overlaps_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool overlaps_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern bool same_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool same_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);

/* Position functions for a span set and a spatiotemporal box */

extern bool after_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool after_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern bool before_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool before_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern bool overafter_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool overafter_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern bool overbefore_stbox_tstzspanset(const STBox *bbox, const SpanSet *ss);
extern bool overbefore_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);

/* Set functions */

extern STBox *union_stbox_stbox(const STBox *box1, const STBox *box2, bool strict);
extern STBox *intersection_stbox_stbox(const STBox *box1, const STBox *box2);

/* Comparisons */

extern int stbox_cmp(const STBox *box1, const STBox *box2);
extern bool stbox_eq(const STBox *box1, const STBox *box2);
extern bool stbox_ge(const STBox *box1, const STBox *box2);
extern bool stbox_gt(const STBox *box1, const STBox *box2);
extern bool stbox_le(const STBox *box1, const STBox *box2);
extern bool stbox_lt(const STBox *box1, const STBox *box2);
extern bool stbox_ne(const STBox *box1, const STBox *box2);
extern uint8 *stbox_sortkey(const STBox *bbox, size_t *size);

/*****************************************************************************
 * Functions for temporal geometries/geographies
 *****************************************************************************/

/* Input and output functions */

extern Temporal *tgeogpoint_from_mfjson(const char *str);
extern Temporal *tgeogpoint_in(const char *str);
extern Temporal *tgeography_from_mfjson(const char *mfjson);
extern Temporal *tgeography_in(const char *str);
extern Temporal *tgeometry_from_mfjson(const char *str);
extern Temporal *tgeometry_in(const char *str);
extern Temporal *tgeompoint_from_mfjson(const char *str);
extern Temporal *tgeompoint_in(const char *str);
extern uint8 *tspatial_as_ewkb(const Temporal *temp, uint8 variant, size_t *size_out);
extern char *tspatial_as_ewkt(const Temporal *temp, int maxdd, size_t *size_out);
extern char *tspatial_as_hexewkb(const Temporal *temp, uint8 variant, size_t *size_out);
extern char *tspatial_as_text(const Temporal *temp, int maxdd, size_t *size_out);
extern char **tspatialarr_as_ewkt(const Temporal **temparr, int count, int maxdd);
extern char **tspatialarr_as_text(const Temporal **temparr, int count, int maxdd);

/* Constructor functions */

extern Temporal *tgeo_from_base_temp(const GSERIALIZED *gs, const Temporal *temp);
extern TInstant *tgeoinst_make(const GSERIALIZED *gs, TimestampTz t);
extern TSequence *tgeoseq_from_base_tstzset(const GSERIALIZED *gs, const Set *s);
extern TSequence *tgeoseq_from_base_tstzspan(const GSERIALIZED *gs, const Span *s, interpType interp);
extern TSequenceSet *tgeoseqset_from_base_tstzspanset(const GSERIALIZED *gs, const SpanSet *ss, interpType interp);
extern Temporal *tpoint_from_base_temp(const GSERIALIZED *gs, const Temporal *temp);
extern TInstant *tpointinst_make(const GSERIALIZED *gs, TimestampTz t);
extern TSequence *tpointseq_from_base_tstzset(const GSERIALIZED *gs, const Set *s);
extern TSequence *tpointseq_from_base_tstzspan(const GSERIALIZED *gs, const Span *s, interpType interp);
extern TSequence *tpointseq_make_coords(const double *xcoords, const double *ycoords, const double *zcoords, const TimestampTz *times, int count, int32 srid, bool geodetic, bool lower_inc, bool upper_inc, interpType interp, bool normalize);
extern TSequenceSet *tpointseqset_from_base_tstzspanset(const GSERIALIZED *gs, const SpanSet *ss, interpType interp);

/* Conversion functions */

extern STBox *box3d_to_stbox(const BOX3D *bbox);
extern STBox *gbox_to_stbox(const GBOX *bbox);
extern Temporal *geomeas_to_tpoint(const GSERIALIZED *gs);
extern Temporal *tgeogpoint_to_tgeography(const Temporal *temp);
extern Temporal *tgeography_to_tgeogpoint(const Temporal *temp);
extern Temporal *tgeography_to_tgeometry(const Temporal *temp);
extern Temporal *tgeometry_to_tgeography(const Temporal *temp);
extern Temporal *tgeogpoint_to_tgeompoint(const Temporal *temp);
extern Temporal *tgeompoint_to_tgeogpoint(const Temporal *temp);
extern Temporal *tgeometry_to_tgeompoint(const Temporal *temp);
extern Temporal *tgeompoint_to_tgeometry(const Temporal *temp);
extern GSERIALIZED *tpoint_as_mvtgeom(const Temporal *temp, const STBox *bounds, int32 extent, int32 buffer, bool clip_geom, bool syncdist, int64 **timesarr, int *count);
extern bool tpoint_tfloat_to_geomeas(const Temporal *tpoint, const Temporal *measure, bool segmentize, GSERIALIZED **result);
extern GSERIALIZED *tgeo_to_geomeas(const Temporal *temp);
extern GSERIALIZED *tpoint_to_geomeas(const Temporal *tpoint, bool segmentize);
extern STBox *tspatial_to_stbox(const Temporal *temp);

/* Accessor functions */

extern bool bearing_point_point(const GSERIALIZED *gs1, const GSERIALIZED *gs2, double *result);
extern Temporal *bearing_point_tpoint(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *bearing_tpoint_point(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *bearing_tpoint_tpoint(const Temporal *temp1, const Temporal *temp2);
extern Temporal *tgeo_centroid(const Temporal *temp, bool spheroid);
extern GSERIALIZED *tgeo_convex_hull(const Temporal *temp);
extern GSERIALIZED *tgeo_end_value(const Temporal *temp);
extern double tgeo_space_time_volume(const Temporal *temp, bool spheroid);
extern GSERIALIZED *tgeo_start_value(const Temporal *temp);
extern GSERIALIZED *tgeo_traversed_area(const Temporal *temp, bool unary_union);
extern GSERIALIZED *tgeo_value(const Temporal *temp);
extern bool tgeo_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict, GSERIALIZED **result);
extern bool tgeo_value_n(const Temporal *temp, int n, GSERIALIZED **result);
extern GSERIALIZED **tgeo_values(const Temporal *temp, int *count);
extern SpanSet **tgeo_unnest(const Temporal *temp, GSERIALIZED ***values, int *count);
extern Temporal *tpoint_angular_difference(const Temporal *temp);
extern Temporal *tpoint_azimuth(const Temporal *temp);
extern Temporal *tpoint_cumulative_length(const Temporal *temp, bool spheroid);
extern bool tpoint_direction(const Temporal *temp, double *result);
extern Temporal *tpoint_get_x(const Temporal *temp);
extern Temporal *tpoint_get_y(const Temporal *temp);
extern Temporal *tpoint_get_z(const Temporal *temp);
extern double *tpoint_coords(const Temporal *temp, double **ycoords, double **zcoords, TimestampTz **times, int *count);
extern bool tpoint_is_simple(const Temporal *temp);
extern double tpoint_length(const Temporal *temp, bool spheroid);
extern Temporal *tpoint_speed(const Temporal *temp, bool spheroid);
extern GSERIALIZED *tpoint_trajectory(const Temporal *temp, bool unary_union);
extern GSERIALIZED *tpoint_twcentroid(const Temporal *temp);

/* Transformation functions */

extern Temporal *tgeo_affine(const Temporal *temp, double a, double b, double c, double d, double e, double f, double g, double h, double i, double xoff, double yoff, double zoff);
extern Temporal *tgeo_force2d(const Temporal *temp);
extern Temporal *tgeo_force3d(const Temporal *temp, double zvalue);
extern Temporal *tgeo_rotate(const Temporal *temp, double angle, double x0, double y0);
extern Temporal *tgeo_rotate_origin(const Temporal *temp, double angle, const GSERIALIZED *origin);
extern Temporal *tgeo_rotate_x(const Temporal *temp, double angle);
extern Temporal *tgeo_rotate_y(const Temporal *temp, double angle);
extern Temporal *tgeo_rotate_z(const Temporal *temp, double angle);
extern Temporal *tgeo_scale(const Temporal *temp, double xfactor, double yfactor, double zfactor);
extern Temporal *tgeo_scale_geo(const Temporal *temp, const GSERIALIZED *scale);
extern Temporal *tgeo_scale_geo_origin(const Temporal *temp, const GSERIALIZED *scale, const GSERIALIZED *sorigin);
extern Temporal *tgeo_translate(const Temporal *temp, double deltax, double deltay, double deltaz);
extern Temporal *tgeo_transscale(const Temporal *temp, double deltax, double deltay, double xfactor, double yfactor);
extern Temporal **tpoint_make_simple(const Temporal *temp, int *count);

/* SRID functions */

extern int32 tspatial_srid(const Temporal *temp);
extern Temporal *tspatial_set_srid(const Temporal *temp, int32 srid);
extern Temporal *tspatial_transform(const Temporal *temp, int32 srid);
extern Temporal *tspatial_transform_pipeline(const Temporal *temp, const char *pipelinestr, int32 srid, bool is_forward);

/* Restriction functions */

extern Temporal *tgeo_at_geom(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tgeo_at_stbox(const Temporal *temp, const STBox *bbox, bool border_inc);
extern Temporal *tgeo_at_value(const Temporal *temp, GSERIALIZED *gs);
extern Temporal *tgeo_minus_geom(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tgeo_minus_stbox(const Temporal *temp, const STBox *bbox, bool border_inc);
extern Temporal *tgeo_minus_value(const Temporal *temp, GSERIALIZED *gs);
extern Temporal *tpoint_at_elevation(const Temporal *temp, const Span *s);
extern Temporal *tpoint_minus_elevation(const Temporal *temp, const Span *s);

/* Ever and always comparisons */

extern int always_eq_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int always_eq_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int always_eq_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int always_ne_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int always_ne_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int always_ne_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int always_overlaps_stbox_tgeo(const STBox *bbox, const Temporal *temp);
extern int always_overlaps_tgeo_stbox(const Temporal *temp, const STBox *bbox);
extern int always_overlaps_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int ever_eq_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int ever_eq_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int ever_eq_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int ever_ne_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int ever_ne_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int ever_ne_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int ever_overlaps_stbox_tgeo(const STBox *bbox, const Temporal *temp);
extern int ever_overlaps_tgeo_stbox(const Temporal *temp, const STBox *bbox);
extern int ever_overlaps_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);

/* Temporal comparisons */

extern Temporal *teq_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *teq_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tne_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tne_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);

/* Bounding box functions */

extern STBox *tgeo_stboxes(const Temporal *temp, int *count);
extern STBox *tgeo_space_boxes(const Temporal *temp, double xsize, double ysize, double zsize, const GSERIALIZED *sorigin, bool bitmatrix, bool border_inc, int *count);
extern STBox *tgeo_time_boxes(const Temporal *temp, const Interval *duration, TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone, int *count);
extern STBox *tgeo_space_time_boxes(const Temporal *temp, double xsize, double ysize, double zsize, const Interval *duration, const GSERIALIZED *sorigin, TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone, int *count);
extern STBox *tgeo_merge_each_n_stboxes(const Temporal *temp, int elem_count, int *count);
extern STBox *tgeo_merge_n_stboxes(const Temporal *temp, int box_count, int *count);
extern STBox *tgeo_merge_query_stboxes(const Temporal *temp, const STBox *query, int *count);
extern STBox *tgeo_split_each_n_stboxes(const Temporal *temp, int elem_count, int *count);
extern STBox *tgeo_split_n_stboxes(const Temporal *temp, int box_count, int *count);

/* Topological functions */

extern bool adjacent_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool adjacent_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool adjacent_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool contained_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool contained_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool contained_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool contains_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool contains_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool contains_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overlaps_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overlaps_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overlaps_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool same_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool same_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool same_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);

/* Position functions */

extern bool above_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool above_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool above_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool after_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool after_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool after_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool back_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool back_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool back_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool before_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool before_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool before_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool below_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool below_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool below_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool front_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool front_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool front_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool left_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool left_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool left_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overabove_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overabove_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overabove_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overafter_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overafter_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overafter_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overback_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overback_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overback_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overbefore_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overbefore_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overbefore_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overbelow_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overbelow_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overbelow_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overfront_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overfront_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overfront_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overleft_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overleft_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overleft_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool overright_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool overright_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool overright_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);
extern bool right_stbox_tspatial(const STBox *bbox, const Temporal *temp);
extern bool right_tspatial_stbox(const Temporal *temp, const STBox *bbox);
extern bool right_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2);

/* Ever and always spatial relationships */

extern int acontains_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int acontains_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int acontains_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int acovers_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int acovers_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int acovers_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int adisjoint_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int adisjoint_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int adisjoint_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int adwithin_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, double dist, bool spheroid);
extern int adwithin_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist, bool spheroid);
extern int adwithin_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, double dist, bool spheroid);
extern int aintersects_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int aintersects_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int aintersects_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int atouches_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int atouches_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int atouches_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int atouches_tpoint_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int atouches_geo_tpoint(const GSERIALIZED *gs, const Temporal *temp);
extern int econtains_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int econtains_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int econtains_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int ecovers_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int ecovers_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int ecovers_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int edisjoint_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int edisjoint_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int edisjoint_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int edwithin_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, double dist, bool spheroid);
extern int edwithin_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist, bool spheroid);
extern int edwithin_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, double dist, bool spheroid);
extern int eintersects_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int eintersects_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int eintersects_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int etouches_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern int etouches_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int etouches_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern int etouches_tpoint_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int etouches_geo_tpoint(const GSERIALIZED *gs, const Temporal *temp);

/* Spatiotemporal relationships */

extern Temporal *tcontains_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tcontains_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tcontains_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern Temporal *tcovers_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tcovers_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tcovers_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern Temporal *tdisjoint_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tdisjoint_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tdisjoint_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern Temporal *tdwithin_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, double dist, bool spheroid);
extern Temporal *tdwithin_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist, bool spheroid);
extern Temporal *tdwithin_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, double dist, bool spheroid);
extern Temporal *tintersects_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tintersects_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tintersects_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);
extern Temporal *ttouches_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *ttouches_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *ttouches_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2);

/* Set-set spatial join */

extern int *edwithin_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, double dist, bool spheroid, int *count);
extern int *adwithin_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, double dist, bool spheroid, int *count);
extern int *eintersects_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *aintersects_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *etouches_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *atouches_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *econtains_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *acontains_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *ecovers_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *acovers_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *edisjoint_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *adisjoint_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count);
extern int *tdwithin_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, double dist, bool spheroid, int *count, SpanSet ***periods);
extern int *tintersects_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count, SpanSet ***periods);
extern int *ttouches_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count, SpanSet ***periods);
extern int *tcontains_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count, SpanSet ***periods);
extern int *tcovers_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count, SpanSet ***periods);
extern int *tdisjoint_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, int *count, SpanSet ***periods);

/* Distance */

extern Temporal *tdistance_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool spheroid);
extern Temporal *tdistance_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool spheroid);
extern Interval *distance_tstzspan_stbox(const Span *s, const STBox *bbox);
extern Interval *distance_tstzspanset_stbox(const SpanSet *ss, const STBox *bbox);
extern double nad_stbox_geo(const STBox *bbox, const GSERIALIZED *gs, bool spheroid);
extern double nad_stbox_stbox(const STBox *box1, const STBox *box2, bool spheroid);
extern double stbox_spatial_distance(const STBox *box1, const STBox *box2);
extern double nad_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool spheroid);
extern double nad_tgeo_stbox(const Temporal *temp, const STBox *bbox, bool spheroid);
extern double nad_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool spheroid);
extern TInstant *nai_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool spheroid);
extern TInstant *nai_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool spheroid);
extern GSERIALIZED *shortestline_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool spheroid);
extern GSERIALIZED *shortestline_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool spheroid);
extern double mindistance_tgeoarr_tgeoarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2, bool spheroid);

/* Aggregates */

extern SkipList *tpoint_tcentroid_combinefn(SkipList *state1, SkipList *state2);
extern Temporal *tpoint_tcentroid_finalfn(SkipList *state);
extern SkipList *tpoint_tcentroid_transfn(SkipList *state, const Temporal *temp);
extern STBox *stbox_extent_transfn(STBox *state, const STBox *bbox);
extern STBox *tspatial_extent_transfn(STBox *state, const Temporal *temp);

/* Statistics functions */

extern NDStats *geo_stats_deserialize(const uint8 *bytes, size_t size);
extern NDStats *geo_stats_finalfn(const StatsState *state);
extern void geo_stats_free(NDStats *stats);
extern STBox *geo_stats_histogram(const NDStats *stats, double **values, int *count);
extern double geo_stats_joinsel(const NDStats *stats1, MeosOper oper, const NDStats *stats2);
extern NDStats *geo_stats_make(const GSERIALIZED **geoarr, int count, int nbins);
extern double geo_stats_sel(const NDStats *stats, MeosOper oper, const STBox *bbox);
extern uint8 *geo_stats_serialize(const NDStats *stats, size_t *size_out);
extern StatsState *geo_stats_transfn(StatsState *state, const GSERIALIZED *gs, int nbins);
extern NDStats *tspatial_stats_deserialize(const uint8 *bytes, size_t size);
extern NDStats *tspatial_stats_finalfn(const StatsState *state);
extern void tspatial_stats_free(NDStats *stats);
extern STBox *tspatial_stats_histogram(const NDStats *stats, double **values, int *count);
extern double tspatial_stats_joinsel(const NDStats *space1, const TemporalStats *time1, MeosOper oper, const NDStats *space2, const TemporalStats *time2);
extern NDStats *tspatial_stats_make(Temporal **temparr, int count, int nbins);
extern double tspatial_stats_sel(const NDStats *space, const TemporalStats *time, MeosOper oper, const STBox *bbox);
extern uint8 *tspatial_stats_serialize(const NDStats *stats, size_t *size_out);
extern StatsState *tspatial_stats_transfn(StatsState *state, const Temporal *temp, int nbins);

/* Tile functions */

extern STBox *stbox_get_space_tile(const GSERIALIZED *point, double xsize, double ysize, double zsize, const GSERIALIZED *sorigin);
extern STBox *stbox_get_space_time_tile(const GSERIALIZED *point, TimestampTz t, double xsize, double ysize, double zsize, const Interval *duration, const GSERIALIZED *sorigin, TimestampTz torigin, const text *zone);
extern STBox *stbox_get_time_tile(TimestampTz t, const Interval *duration, TimestampTz torigin, const text *zone);
extern STBox *stbox_space_tiles(const STBox *bounds, double xsize, double ysize, double zsize, const GSERIALIZED *sorigin, bool border_inc, int *count);
extern STBox *stbox_space_time_tiles(const STBox *bounds, double xsize, double ysize, double zsize, const Interval *duration, const GSERIALIZED *sorigin, TimestampTz torigin, bool border_inc, const text *zone, int *count);
extern STBox *stbox_time_tiles(const STBox *bounds, const Interval *duration, TimestampTz torigin, bool border_inc, const text *zone, int *count);
extern Temporal **tgeo_space_split(const Temporal *temp, double xsize, double ysize, double zsize, const GSERIALIZED *sorigin, bool bitmatrix, bool border_inc, GSERIALIZED ***space_bins, int *count);
extern Temporal **tgeo_space_time_split(const Temporal *temp, double xsize, double ysize, double zsize, const Interval *duration, const GSERIALIZED *sorigin, TimestampTz torigin, bool bitmatrix, bool border_inc, const text *zone, GSERIALIZED ***space_bins, TimestampTz **time_bins, int *count);

/* Clustering functions */

extern int *geo_cluster_kmeans(const GSERIALIZED **geoms, uint32 ngeoms, uint32 k, int *count);
extern uint32 *geo_cluster_dbscan(const GSERIALIZED **geoms, uint32 ngeoms, double tolerance, int minpoints, int *count);
extern GSERIALIZED **geo_cluster_intersecting(const GSERIALIZED **geoms, uint32 ngeoms, int *count);
extern GSERIALIZED **geo_cluster_within(const GSERIALIZED **geoms, uint32 ngeoms, double tolerance, int *count);

/*****************************************************************************/

#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility pop
#endif

#endif
