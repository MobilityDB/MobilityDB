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

#ifndef __MEOS_CBUFFER_H__
#define __MEOS_CBUFFER_H__

/* C */
#include <stdbool.h>
#include <stdint.h>

/* MEOS */
#include <meos.h>
#include <meos_geo.h>

/* The functions declared below are the MEOS API, which the MobilityDB
 * extension exports as libmeos does, so that another extension loaded in the
 * backend can call them; every other function of the extension stays hidden */
#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility push(default)
#endif


/*****************************************************************************
 * Type definitions
 *****************************************************************************/

/* Structure to represent circular buffers */

typedef struct Cbuffer
{
  int32 vl_len_;        /**< Varlena header (do not touch directly!) */
  int32 srid;           /**< Spatial reference identifier */
  double radius;        /**< Radius */
  double x;             /**< X coordinate of the centre point */
  double y;             /**< Y coordinate of the centre point */
} Cbuffer;

/*****************************************************************************
 * Validity macros and functions
 *****************************************************************************/

/**
 * @brief Macro for ensuring that the set passed as argument is a circular
 * buffer set
 */
#if MEOS
  #define VALIDATE_CBUFFERSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_CBUFFERSET) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_CBUFFERSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_CBUFFERSET); \
    } while (0)
#endif /* MEOS */

/**
 * @brief Macro for ensuring that the temporal value passed as argument is a
 * temporal circular buffer
 * @note The macro works for the Temporal type and its subtypes TInstant,
 * TSequence, and TSequenceSet
 */
#if MEOS
  #define VALIDATE_TCBUFFER(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TCBUFFER) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TCBUFFER(temp, ret) \
    do { \
      assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TCBUFFER); \
    } while (0)
#endif /* MEOS */

/******************************************************************************
 * Functions for circular buffers
 ******************************************************************************/

/* Input and output functions */

extern uint8 *cbuffer_as_ewkb(const Cbuffer *cb, uint8 variant, size_t *size_out);
extern char *cbuffer_as_ewkt(const Cbuffer *cb, int maxdd, size_t *size_out);
extern char *cbuffer_as_hexewkb(const Cbuffer *cb, uint8 variant, size_t *size_out);
extern char *cbuffer_as_hexwkb(const Cbuffer *cb, uint8 variant, size_t *size_out);
extern char *cbuffer_as_text(const Cbuffer *cb, int maxdd, size_t *size_out);
extern char **cbufferarr_as_ewkt(const Cbuffer **cbarr, int count, int maxdd);
extern char **cbufferarr_as_text(const Cbuffer **cbarr, int count, int maxdd);
extern uint8 *cbuffer_as_wkb(const Cbuffer *cb, uint8 variant, size_t *size_out);
extern Cbuffer *cbuffer_from_hexwkb(const char *hexwkb);
extern Cbuffer *cbuffer_from_wkb(const uint8 *wkb, size_t size);
extern Cbuffer *cbuffer_in(const char *str);
extern char *cbuffer_out(const Cbuffer *cb, int maxdd, size_t *size_out);

/* Constructor functions */

extern Cbuffer *cbuffer_copy(const Cbuffer *cb);
extern Cbuffer *cbuffer_make(const GSERIALIZED *point, double radius);

/* Conversion functions */

extern GSERIALIZED *cbuffer_to_geom(const Cbuffer *cb);
extern GSERIALIZED *cbuffer_to_geog(const Cbuffer *cb);
extern STBox *cbuffer_to_stbox(const Cbuffer *cb);
extern GSERIALIZED *cbufferarr_to_geom(const Cbuffer **cbarr, int count);
extern Cbuffer *geom_to_cbuffer(const GSERIALIZED *gs);

/* Accessor functions */

extern uint32 cbuffer_hash(const Cbuffer *cb);
extern uint64 cbuffer_hash_extended(const Cbuffer *cb, uint64 seed);
extern int cbuffer_mem_size(const Cbuffer *cb);
extern GSERIALIZED *cbuffer_point(const Cbuffer *cb);
extern double cbuffer_radius(const Cbuffer *cb);

/* Transformation functions */

extern Cbuffer *cbuffer_round(const Cbuffer *cb, int maxdd);
extern Cbuffer **cbufferarr_round(const Cbuffer **cbarr, int count, int maxdd);

/* Spatial reference system functions */

extern Cbuffer *cbuffer_set_srid(const Cbuffer *cb, int32 srid);
extern int32 cbuffer_srid(const Cbuffer *cb);
extern Cbuffer *cbuffer_transform(const Cbuffer *cb, int32 srid);
extern Cbuffer *cbuffer_transform_pipeline(const Cbuffer *cb, const char *pipelinestr, int32 srid, bool is_forward);

/* Spatial relationship functions */

extern int contains_cbuffer_cbuffer(const Cbuffer *cb1, const Cbuffer *cb2);
extern int covers_cbuffer_cbuffer(const Cbuffer *cb1, const Cbuffer *cb2);
extern int disjoint_cbuffer_cbuffer(const Cbuffer *cb1, const Cbuffer *cb2);
extern int dwithin_cbuffer_cbuffer(const Cbuffer *cb1, const Cbuffer *cb2, double dist);
extern int intersects_cbuffer_cbuffer(const Cbuffer *cb1, const Cbuffer *cb2);
extern int touches_cbuffer_cbuffer(const Cbuffer *cb1, const Cbuffer *cb2);

/* Bounding box functions */

extern STBox *cbuffer_tstzspan_to_stbox(const Cbuffer *cb, const Span *s);
extern STBox *cbuffer_timestamptz_to_stbox(const Cbuffer *cb, TimestampTz t);

/* Distance functions */

extern double distance_cbuffer_cbuffer(const Cbuffer *cb1, const Cbuffer *cb2);
extern double distance_cbuffer_geo(const Cbuffer *cb, const GSERIALIZED *gs);
extern double distance_cbuffer_stbox(const Cbuffer *cb, const STBox *bbox);

/* Comparison functions */

extern int cbuffer_cmp(const Cbuffer *cb1, const Cbuffer *cb2);
extern bool cbuffer_eq(const Cbuffer *cb1, const Cbuffer *cb2);
extern bool cbuffer_ge(const Cbuffer *cb1, const Cbuffer *cb2);
extern bool cbuffer_gt(const Cbuffer *cb1, const Cbuffer *cb2);
extern bool cbuffer_le(const Cbuffer *cb1, const Cbuffer *cb2);
extern bool cbuffer_lt(const Cbuffer *cb1, const Cbuffer *cb2);
extern bool cbuffer_ne(const Cbuffer *cb1, const Cbuffer *cb2);

/******************************************************************************
 * Functions for circular buffer sets
 ******************************************************************************/

/* Input and output functions */

extern Set *cbufferset_in(const char *str);

/* Constructor functions */

extern Set *cbufferset_make(const Cbuffer *values, int count);

/* Conversion functions */

extern Set *cbuffer_to_set(const Cbuffer *cb);

/* Accessor functions */

extern Cbuffer *cbufferset_end_value(const Set *s);
extern Cbuffer *cbufferset_start_value(const Set *s);
extern bool cbufferset_value_n(const Set *s, int n, Cbuffer **result);
extern Cbuffer **cbufferset_values(const Set *s, int *count);

/* Set operations */

extern Set *cbuffer_union_transfn(Set *state, const Cbuffer *cb);
extern bool contained_cbuffer_set(const Cbuffer *cb, const Set *s);
extern bool contains_set_cbuffer(const Set *s, Cbuffer *cb);
extern Set *intersection_cbuffer_set(const Cbuffer *cb, const Set *s);
extern Set *intersection_set_cbuffer(const Set *s, const Cbuffer *cb);
extern Set *minus_cbuffer_set(const Cbuffer *cb, const Set *s);
extern Set *minus_set_cbuffer(const Set *s, const Cbuffer *cb);
extern Set *union_cbuffer_set(const Cbuffer *cb, const Set *s);
extern Set *union_set_cbuffer(const Set *s, const Cbuffer *cb);

/* Distance functions */

extern double distance_set_cbuffer(const Set *s, const Cbuffer *cb);
extern double distance_cbufferset_cbufferset(const Set *s1, const Set *s2);

/*===========================================================================*
 * Functions for temporal types
 *===========================================================================*/

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

extern Temporal *tcbuffer_in(const char *str);
extern Temporal *tcbuffer_from_mfjson(const char *mfjson);

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

extern TInstant *tcbufferinst_make(const Cbuffer *cb, TimestampTz t);
extern Temporal *tcbuffer_make(const Temporal *tpoint, const Temporal *tfloat);
extern Temporal *tcbuffer_from_base_temp(const Cbuffer *cb, const Temporal *temp);
extern TSequence *tcbufferseq_from_base_tstzset(const Cbuffer *cb, const Set *s);
extern TSequence *tcbufferseq_from_base_tstzspan(const Cbuffer *cb, const Span *s, interpType interp);
extern TSequenceSet *tcbufferseqset_from_base_tstzspanset(const Cbuffer *cb, const SpanSet *ss, interpType interp);

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

extern Cbuffer *tcbuffer_end_value(const Temporal *temp);
extern Set *tcbuffer_points(const Temporal *temp);
extern Set *tcbuffer_radius(const Temporal *temp);
extern double tcbuffer_space_time_volume(const Temporal *temp);
extern GSERIALIZED *tcbuffer_traversed_area(const Temporal *temp, bool unary_union);
extern GSERIALIZED *tcbuffer_convex_hull(const Temporal *temp);
extern Cbuffer *tcbuffer_start_value(const Temporal *temp);
extern Cbuffer *tcbuffer_value(const Temporal *temp);
extern bool tcbuffer_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict, Cbuffer **value);
extern bool tcbuffer_value_n(const Temporal *temp, int n, Cbuffer **result);
extern Cbuffer **tcbuffer_values(const Temporal *temp, int *count);
extern SpanSet **tcbuffer_unnest(const Temporal *temp, Cbuffer ***values, int *count);

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

extern Temporal *tcbuffer_to_tfloat(const Temporal *temp);
extern GSERIALIZED *tcbuffer_to_geomeas(const Temporal *temp);
extern Temporal *tcbuffer_to_tgeompoint(const Temporal *temp);
extern Temporal *tcbuffer_to_tgeogpoint(const Temporal *temp);
extern Temporal *tgeometry_to_tcbuffer(const Temporal *temp);

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

extern Temporal *tcbuffer_expand(const Temporal *temp, double dist);
extern Temporal *tcbuffer_rotate(const Temporal *temp, double angle, double x0, double y0);
extern Temporal *tcbuffer_rotate_z(const Temporal *temp, double angle);
extern Temporal *tcbuffer_translate(const Temporal *temp, double deltax, double deltay);

/*****************************************************************************
 * Restriction functions
 *****************************************************************************/

extern Temporal *tcbuffer_at_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tcbuffer_at_geom(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tcbuffer_at_stbox(const Temporal *temp, const STBox *bbox, bool border_inc);
extern Temporal *tcbuffer_minus_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tcbuffer_minus_geom(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tcbuffer_minus_stbox(const Temporal *temp, const STBox *bbox, bool border_inc);

/*****************************************************************************
 * Distance functions
 *****************************************************************************/

extern Temporal *tdistance_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tdistance_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tdistance_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern double nad_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern double nad_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern double nad_tcbuffer_stbox(const Temporal *temp, const STBox *bbox);
extern double nad_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern double mindistance_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2, double threshold);
extern double mindistance_tcbufferarr_tcbufferarr(const Temporal **arr1, int count1, const Temporal **arr2, int count2);
extern TInstant *nai_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern TInstant *nai_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern TInstant *nai_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern GSERIALIZED *shortestline_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern GSERIALIZED *shortestline_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern GSERIALIZED *shortestline_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);

/*****************************************************************************
 * Comparison functions
 *****************************************************************************/

/* Ever/always comparison functions */

extern int always_eq_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int always_eq_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int always_eq_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int always_ne_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int always_ne_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int always_ne_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int always_overlaps_stbox_tcbuffer(const STBox *bbox, const Temporal *temp);
extern int always_overlaps_tcbuffer_stbox(const Temporal *temp, const STBox *bbox);
extern int always_overlaps_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int ever_eq_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int ever_eq_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int ever_eq_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int ever_ne_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int ever_ne_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int ever_ne_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int ever_overlaps_stbox_tcbuffer(const STBox *bbox, const Temporal *temp);
extern int ever_overlaps_tcbuffer_stbox(const Temporal *temp, const STBox *bbox);
extern int ever_overlaps_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);

/* Temporal comparison functions */

extern Temporal *teq_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern Temporal *teq_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tne_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern Temporal *tne_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);

/*****************************************************************************
 * Spatial relationship functions
 *****************************************************************************/

/* Ever and always spatial relationship functions */

extern int acontains_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int acontains_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int acontains_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int acontains_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int acontains_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int acovers_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int acovers_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int acovers_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int acovers_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int acovers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int adisjoint_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int adisjoint_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int adisjoint_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int adisjoint_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int adisjoint_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int adwithin_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp, double dist);
extern int adwithin_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, double dist);
extern int adwithin_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, double dist);
extern int adwithin_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb, double dist);
extern int adwithin_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2, double dist);
extern int aintersects_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int aintersects_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int aintersects_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int aintersects_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int aintersects_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int atouches_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int atouches_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int atouches_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int atouches_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int atouches_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int econtains_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int econtains_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int econtains_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int econtains_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int econtains_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int ecovers_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int ecovers_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int ecovers_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int ecovers_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int ecovers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int edisjoint_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int edisjoint_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int edisjoint_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int edisjoint_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int edisjoint_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int edwithin_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp, double dist);
extern int edwithin_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, double dist);
extern int edwithin_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, double dist);
extern int edwithin_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb, double dist);
extern int edwithin_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2, double dist);
extern int eintersects_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int eintersects_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int eintersects_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int eintersects_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int eintersects_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern int etouches_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern int etouches_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern int etouches_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern int etouches_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern int etouches_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);

/*****************************************************************************/

/* Spatiotemporal relationship functions */

extern Temporal *tcontains_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern Temporal *tcontains_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tcontains_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tcontains_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tcontains_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern Temporal *tcovers_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern Temporal *tcovers_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tcovers_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tcovers_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tcovers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern Temporal *tdwithin_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp, double dist);
extern Temporal *tdwithin_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, double dist);
extern Temporal *tdwithin_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, double dist);
extern Temporal *tdwithin_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb, double dist);
extern Temporal *tdwithin_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2, double dist);
extern Temporal *tdisjoint_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern Temporal *tdisjoint_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tdisjoint_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tdisjoint_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tdisjoint_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern Temporal *tintersects_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern Temporal *tintersects_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *tintersects_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tintersects_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *tintersects_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);
extern Temporal *ttouches_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp);
extern Temporal *ttouches_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *ttouches_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp);
extern Temporal *ttouches_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb);
extern Temporal *ttouches_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2);

/*****************************************************************************/

#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility pop
#endif

#endif /* __MEOS_CBUFFER_H__ */
