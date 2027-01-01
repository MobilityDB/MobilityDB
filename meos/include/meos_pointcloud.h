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
 * @brief API of the MEOS library for the pgpointcloud types
 * @details API of the Mobility Engine Open Source (MEOS) library —
 * pgpointcloud
 * base types (pcpoint, pcpatch), set types (pcpointset, pcpatchset), the
 * TPCBox bounding box, and the lifted temporal types tpcpoint / tpcpatch.
 */

#ifndef __MEOS_POINTCLOUD_H__
#define __MEOS_POINTCLOUD_H__

/* C */
#include <assert.h>      /* for static_assert on STBox/TPCBox layout */
#include <stdbool.h>
#include <stddef.h>      /* for offsetof in the static asserts below */
#include <stdint.h>

/* MEOS */
#include <meos.h>
#include <meos_geo.h>   /* GSERIALIZED — needed by tpcpoint × geometry bridge */

/* The functions declared below are the MEOS API, which the MobilityDB
 * extension exports as libmeos does, so that another extension loaded in the
 * backend can call them; every other function of the extension stays hidden */
#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility push(default)
#endif


/*****************************************************************************
 * Type definitions
 *
 * Opaque structures — binary-compatible with pgpointcloud's SERIALIZED_POINT
 * and SERIALIZED_PATCH varlena layouts (see pointcloud-pg/pgsql/pc_pgsql.h).
 * At the MEOS layer they are handled as opaque byte blobs; dimension-level
 * access requires the pgpointcloud schema (looked up by pcid from the
 * pointcloud_formats PG catalog table) and is not exposed here.
 *****************************************************************************/

typedef struct Pcpoint Pcpoint;
typedef struct Pcpatch Pcpatch;
/* Forward decl for the parsed pgpointcloud schema; full layout is in
 * libpc.a's @c pc_api.h.  Schema-aware MEOS helpers take this opaque
 * pointer; obtain one via @ref meos_pc_schema. */
typedef struct PCSCHEMA PCSCHEMA;

/* @p TPCBox is declared in @p meos.h beside the three other bounding boxes
 * (@p Span, @p TBox, @p STBox), so that every box type is one member of
 * @p bboxunion. Its flag bits live in @p MEOS_FLAGS_* (see
 * @p meos_internal.h): @p X (bounds present), @p Z (z-dimension present),
 * @p T (time span present), @p GEODETIC (geographic coords). A TPCBox must
 * have at least one of X or T. */

/* A TPCBox begins with a whole STBox: every STBox field sits at the same
 * offset, so the shared spatiotemporal code reads a TPCBox through an
 * @p STBox pointer, and a TPCBox is projected to an STBox by dropping the
 * trailing pcid. The layout-compatibility cast (CREATE CAST tpcbox AS
 * stbox) relies on this, as does the SRID accessor.
 *
 * ⛔ The flags offset is the one that matters most: nearly every box
 * operation reads the X / Z / T / GEODETIC bits, so a divergence there
 * silently misreads every box rather than failing loudly. */
static_assert(offsetof(TPCBox, period) == offsetof(STBox, period),
               "TPCBox and STBox must share the period offset");
static_assert(offsetof(TPCBox, xmin) == offsetof(STBox, xmin),
               "TPCBox and STBox must share the xmin offset");
static_assert(offsetof(TPCBox, ymin) == offsetof(STBox, ymin),
               "TPCBox and STBox must share the ymin offset");
static_assert(offsetof(TPCBox, zmin) == offsetof(STBox, zmin),
               "TPCBox and STBox must share the zmin offset");
static_assert(offsetof(TPCBox, xmax) == offsetof(STBox, xmax),
               "TPCBox and STBox must share the xmax offset");
static_assert(offsetof(TPCBox, ymax) == offsetof(STBox, ymax),
               "TPCBox and STBox must share the ymax offset");
static_assert(offsetof(TPCBox, zmax) == offsetof(STBox, zmax),
               "TPCBox and STBox must share the zmax offset");
static_assert(offsetof(TPCBox, srid) == offsetof(STBox, srid),
               "TPCBox and STBox must share the srid offset");
static_assert(offsetof(TPCBox, flags) == offsetof(STBox, flags),
               "TPCBox and STBox must share the flags offset");
static_assert(offsetof(TPCBox, pcid) >= sizeof(STBox),
               "the pcid of a TPCBox must follow the whole STBox prefix");

/*****************************************************************************
 * Validity macros
 *****************************************************************************/

#if MEOS
  #define VALIDATE_PCPOINTSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_PCPOINTSET) ) \
           return (ret); \
    } while (0)
  #define VALIDATE_PCPATCHSET(set, ret) \
    do { \
          if (! ensure_not_null((void *) (set)) || \
              ! ensure_set_isof_type((set), T_PCPATCHSET) ) \
           return (ret); \
    } while (0)
  #define VALIDATE_TPCBOX(box, ret) \
    do { \
          if (! ensure_not_null((void *) (box)) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_PCPOINTSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_PCPOINTSET); \
    } while (0)
  #define VALIDATE_PCPATCHSET(set, ret) \
    do { \
      assert(set); \
      assert((set)->settype == T_PCPATCHSET); \
    } while (0)
  #define VALIDATE_TPCBOX(box, ret) \
    do { assert(box); } while (0)
#endif /* MEOS */

/******************************************************************************
 * Functions for pcpoint
 ******************************************************************************/

/* Input and output */

extern Pcpoint *pcpoint_hex_in(const char *str);
extern char *pcpoint_hex_out(const Pcpoint *pt, int maxdd, size_t *size_out);
extern char *pcpoint_as_hexwkb(const Pcpoint *pt, uint8 variant, size_t *size_out);
extern uint8 *pcpoint_as_wkb(const Pcpoint *pt, uint8 variant, size_t *size_out);
extern Pcpoint *pcpoint_from_hexwkb(const char *hexwkb);
extern Pcpoint *pcpoint_from_wkb(const uint8 *wkb, size_t size);

/* Constructor */

extern Pcpoint *pcpoint_make(uint32 pcid, const double *values, int count);
extern Pcpoint *pcpoint_copy(const Pcpoint *pt);

/* Accessor */

extern uint32 pcpoint_get_pcid(const Pcpoint *pt);
extern int32 pcpoint_srid(const Pcpoint *pt);
extern uint32 pcpoint_hash(const Pcpoint *pt);
extern uint64 pcpoint_hash_extended(const Pcpoint *pt, uint64 seed);
extern int pcpoint_mem_size(const Pcpoint *pt);

/* Coordinate accessors, reading the point in the schema its pcid names.
 * All write the result through @p out and return @p true on success;
 * @p false when the requested dimension is absent from the schema or could
 * not be read. A pcid naming no registered schema is an error. */

extern bool pcpoint_get_x(const Pcpoint *pt, double *output);
extern bool pcpoint_get_y(const Pcpoint *pt, double *output);
extern bool pcpoint_get_z(const Pcpoint *pt, double *output);
extern bool pcpoint_get_dim(const Pcpoint *pt, const char *name, double *output);

/* Conversion to TPCBox (degenerate single-point bbox), in the schema the
 * pcid of the point names. Returns @p NULL if the schema lacks the required
 * X/Y dimensions. */

extern TPCBox *pcpoint_to_tpcbox(const Pcpoint *pt);

/* Transformation into the schema of another pcid, which states the SRID */

extern Pcpoint *pcpoint_transform(const Pcpoint *pt, uint32 pcid);

/* Schema cache — process-global lookup table of parsed PCSCHEMA values
 * keyed by pcid.  In a PG backend the cache is populated lazily via the
 * hook installed by @c mobilitydb_init (catalog scan of
 * @c pointcloud_formats).  In standalone-MEOS programs, the application
 * registers schemas explicitly before calling schema-aware helpers. */

/**
 * @brief One dimension of a point cloud schema, as it is stated
 *
 * The fields are the ones a schema states; @p size and @p byteoffset are
 * absent because the engine computes them from @p interpretation and from
 * the dimensions before this one.
 */
typedef struct
{
  const char *name;           /**< Dimension name, unique within the schema @sqlname dim_name */
  const char *description;    /**< Dimension description @nullable @sqlname description */
  int32 position;             /**< Position within the schema, from 1 @sqlname dim_no */
  const char *interpretation; /**< Name of the numeric type stored @sqlname interpretation */
  double scale;               /**< Factor a stored value is multiplied by @sqlname dim_scale */
  double offset;              /**< Value added to a scaled stored value @sqlname dim_offset */
  bool active;                /**< True when the dimension holds values @sqlname active */
} PCDimensionSpec;

extern PCSCHEMA *meos_pc_schema(uint32 pcid);
extern void meos_pc_schema_register(uint32 pcid, PCSCHEMA *schema);
extern PCSCHEMA *meos_pc_schema_from_dims(uint32 pcid, int32 srid,
  const char *compression, const PCDimensionSpec *dims, int ndims);
extern bool meos_pc_schema_register_dims(uint32 pcid, int32 srid,
  const char *compression, const PCDimensionSpec *dims, int ndims);
extern void meos_pc_schema_register_xml(uint32 pcid, PCSCHEMA *schema,
  const char *xml_text);
extern const char *meos_pc_schema_xml(uint32 pcid);
extern void meos_pc_schema_clear(void);
extern int32 meos_pc_schema_srid(uint32 pcid);
extern const char *meos_pc_schema_compression(uint32 pcid);
extern int32 meos_pc_schema_ndims(uint32 pcid);
extern void meos_set_pointcloud_schemas_xml(const char *path);
extern void meos_initialize_pointcloud(void);

/* Indexes of TPCBox values */

extern RTree *rtree_create_tpcbox(void);
extern SPTree *sptree_create_tpcbox(SPTreeKind kind);
extern bool rtree_insert_tpcbox(RTree *rtree, const TPCBox *bbox, int64 id);
extern bool rtree_load_tpcbox(RTree *rtree, const TPCBox *boxes, const int64 *ids, int count);
extern int rtree_search_tpcbox(const RTree *rtree, IndexSearchOp op, const TPCBox *query, MeosArray *result);
extern RTreeNNCursor *rtree_nn_cursor_open_tpcbox(const RTree *rtree, const TPCBox *query);
extern bool sptree_insert_tpcbox(SPTree *sptree, const TPCBox *bbox, int64 id);
extern bool sptree_load_tpcbox(SPTree *sptree, const TPCBox *boxes, const int64 *ids, int count);
extern int sptree_search_tpcbox(const SPTree *sptree, IndexSearchOp op, const TPCBox *query, MeosArray *result);
extern SPNNCursor *sptree_nn_cursor_open_tpcbox(const SPTree *sptree, const TPCBox *query);

/* Comparison */

extern int pcpoint_cmp(const Pcpoint *pt1, const Pcpoint *pt2);
extern bool pcpoint_eq(const Pcpoint *pt1, const Pcpoint *pt2);
extern bool pcpoint_ne(const Pcpoint *pt1, const Pcpoint *pt2);
extern bool pcpoint_lt(const Pcpoint *pt1, const Pcpoint *pt2);
extern bool pcpoint_le(const Pcpoint *pt1, const Pcpoint *pt2);
extern bool pcpoint_gt(const Pcpoint *pt1, const Pcpoint *pt2);
extern bool pcpoint_ge(const Pcpoint *pt1, const Pcpoint *pt2);

/******************************************************************************
 * Functions for pcpatch
 ******************************************************************************/

/* Input and output */

extern Pcpatch *pcpatch_hex_in(const char *str);
extern char *pcpatch_hex_out(const Pcpatch *pa, int maxdd, size_t *size_out);
extern char *pcpatch_as_hexwkb(const Pcpatch *pa, uint8 variant, size_t *size_out);
extern uint8 *pcpatch_as_wkb(const Pcpatch *pa, uint8 variant, size_t *size_out);
extern Pcpatch *pcpatch_from_hexwkb(const char *hexwkb);
extern Pcpatch *pcpatch_from_wkb(const uint8 *wkb, size_t size);

/* Constructor */

extern Pcpatch *pcpatch_make(const Pcpoint **points, int count);
extern Pcpatch *pcpatch_make_coords(uint32 pcid, const double *values,
  int count);
extern Pcpatch *pcpatch_copy(const Pcpatch *pa);

/* Accessor */

extern uint32 pcpatch_get_pcid(const Pcpatch *pa);
extern int32 pcpatch_srid(const Pcpatch *pa);
extern uint32 pcpatch_num_points(const Pcpatch *pa);
extern Pcpoint *pcpatch_point_n(const Pcpatch *pa, int n);
extern Pcpoint **pcpatch_points(const Pcpatch *pa, int *count);
extern uint32 pcpatch_hash(const Pcpatch *pa);
extern uint64 pcpatch_hash_extended(const Pcpatch *pa, uint64 seed);
extern int pcpatch_mem_size(const Pcpatch *pa);

/* Conversion */

extern GSERIALIZED *pcpatch_to_geom(const Pcpatch *pa);
extern GSERIALIZED *pcpatch_to_geog(const Pcpatch *pa);

/* Transformation into the schema of another pcid, which states the SRID */

extern Pcpatch *pcpatch_transform(const Pcpatch *pa, uint32 pcid);

/* Comparison */

extern int pcpatch_cmp(const Pcpatch *pa1, const Pcpatch *pa2);
extern bool pcpatch_eq(const Pcpatch *pa1, const Pcpatch *pa2);
extern bool pcpatch_ne(const Pcpatch *pa1, const Pcpatch *pa2);
extern bool pcpatch_lt(const Pcpatch *pa1, const Pcpatch *pa2);
extern bool pcpatch_le(const Pcpatch *pa1, const Pcpatch *pa2);
extern bool pcpatch_gt(const Pcpatch *pa1, const Pcpatch *pa2);
extern bool pcpatch_ge(const Pcpatch *pa1, const Pcpatch *pa2);

/******************************************************************************
 * Functions for pcpoint sets
 ******************************************************************************/

/* Input and output */

extern Set *pcpointset_in(const char *str);

/* Constructor */

extern Set *pcpointset_make(Pcpoint **values, int count);

/* Conversion */

extern Set *pcpoint_to_set(const Pcpoint *pt);

/* Accessor */

extern Pcpoint *pcpointset_start_value(const Set *s);
extern Pcpoint *pcpointset_end_value(const Set *s);
extern bool pcpointset_value_n(const Set *s, int n, Pcpoint **result);
extern Pcpoint **pcpointset_values(const Set *s, int *count);

/* Set operations */

extern bool contains_set_pcpoint(const Set *s, Pcpoint *pt);
extern bool contained_pcpoint_set(const Pcpoint *pt, const Set *s);
extern Set *intersection_pcpoint_set(const Pcpoint *pt, const Set *s);
extern Set *intersection_set_pcpoint(const Set *s, const Pcpoint *pt);
extern Set *minus_pcpoint_set(const Pcpoint *pt, const Set *s);
extern Set *minus_set_pcpoint(const Set *s, const Pcpoint *pt);
extern Set *union_pcpoint_set(const Pcpoint *pt, const Set *s);
extern Set *union_set_pcpoint(const Set *s, const Pcpoint *pt);

/* Aggregate transition */

extern Set *pcpoint_union_transfn(Set *state, const Pcpoint *pt);

/******************************************************************************
 * Functions for pcpatch sets
 ******************************************************************************/

/* Input and output */

extern Set *pcpatchset_in(const char *str);

/* Constructor */

extern Set *pcpatchset_make(Pcpatch **values, int count);

/* Conversion */

extern Set *pcpatch_to_set(const Pcpatch *pa);

/* Accessor */

extern Pcpatch *pcpatchset_start_value(const Set *s);
extern Pcpatch *pcpatchset_end_value(const Set *s);
extern bool pcpatchset_value_n(const Set *s, int n, Pcpatch **result);
extern Pcpatch **pcpatchset_values(const Set *s, int *count);

/* Set operations */

extern bool contains_set_pcpatch(const Set *s, Pcpatch *pa);
extern bool contained_pcpatch_set(const Pcpatch *pa, const Set *s);
extern Set *intersection_pcpatch_set(const Pcpatch *pa, const Set *s);
extern Set *intersection_set_pcpatch(const Set *s, const Pcpatch *pa);
extern Set *minus_pcpatch_set(const Pcpatch *pa, const Set *s);
extern Set *minus_set_pcpatch(const Set *s, const Pcpatch *pa);
extern Set *union_pcpatch_set(const Pcpatch *pa, const Set *s);
extern Set *union_set_pcpatch(const Set *s, const Pcpatch *pa);

/* Aggregate transition */

extern Set *pcpatch_union_transfn(Set *state, const Pcpatch *pa);

/* Transformation of a set of pcpoints or pcpatches into the schema of
 * another pcid, which states the SRID */

extern Set *pointcloudset_transform(const Set *s, uint32 pcid);

/******************************************************************************
 * Functions for the TPCBox bounding box
 ******************************************************************************/

/* Input and output */

extern uint8 *tpcbox_as_ewkb(const TPCBox *bbox, uint8 variant, size_t *size_out);
extern char *tpcbox_as_hexewkb(const TPCBox *bbox, uint8 variant, size_t *size_out);
extern char *tpcbox_as_hexwkb(const TPCBox *bbox, uint8 variant, size_t *size_out);
extern uint8 *tpcbox_as_wkb(const TPCBox *bbox, uint8 variant, size_t *size_out);
extern TPCBox *tpcbox_from_hexwkb(const char *hexwkb);
extern TPCBox *tpcbox_from_wkb(const uint8 *wkb, size_t size);
extern char *tpcbox_as_text(const TPCBox *bbox, int maxdd, size_t *size_out);
extern TPCBox *tpcbox_in(const char *str);
extern char *tpcbox_out(const TPCBox *bbox, int maxdd, size_t *size_out);

/* Constructor */

extern TPCBox *tpcbox_make(bool hasx, bool hasz, bool geodetic,
  uint32 pcid, double xmin, double xmax, double ymin, double ymax,
  double zmin, double zmax, const Span *period);
extern TPCBox *tpcbox_copy(const TPCBox *bbox);

/* Conversion */

extern TPCBox *pcpatch_to_tpcbox(const Pcpatch *pa);
extern TPCBox *tpointcloud_to_tpcbox(const Temporal *temp);
extern Temporal *tpointcloud_transform(const Temporal *temp, uint32 pcid);
extern TPCBox *tpointcloud_tpcboxes(const Temporal *temp, int *count);
extern TPCBox *tpointcloud_split_n_tpcboxes(const Temporal *temp, int box_count, int *count);
extern TPCBox *tpointcloud_split_each_n_tpcboxes(const Temporal *temp, int elem_count, int *count);
extern TPCBox *tpointcloud_merge_n_tpcboxes(const Temporal *temp, int box_count, int *count);
extern TPCBox *tpointcloud_merge_query_tpcboxes(const Temporal *temp, const TPCBox *query, int *count);
extern TPCBox *tpointcloud_merge_each_n_tpcboxes(const Temporal *temp, int elem_count, int *count);

/* Accessors */

extern bool tpcbox_hasx(const TPCBox *bbox);
extern bool tpcbox_hasz(const TPCBox *bbox);
extern bool tpcbox_hast(const TPCBox *bbox);
extern bool tpcbox_geodetic(const TPCBox *bbox);
extern bool tpcbox_xmin(const TPCBox *bbox, double *result);
extern bool tpcbox_xmax(const TPCBox *bbox, double *result);
extern bool tpcbox_ymin(const TPCBox *bbox, double *result);
extern bool tpcbox_ymax(const TPCBox *bbox, double *result);
extern bool tpcbox_zmin(const TPCBox *bbox, double *result);
extern bool tpcbox_zmax(const TPCBox *bbox, double *result);
extern bool tpcbox_tmin(const TPCBox *bbox, TimestampTz *result);
extern bool tpcbox_tmin_inc(const TPCBox *bbox, bool *result);
extern bool tpcbox_tmax(const TPCBox *bbox, TimestampTz *result);
extern bool tpcbox_tmax_inc(const TPCBox *bbox, bool *result);
extern int32 tpcbox_srid(const TPCBox *bbox);
extern uint32 tpcbox_pcid(const TPCBox *bbox);
extern STBox *tpcbox_to_stbox(const TPCBox *bbox);

/* Transformation */

extern TPCBox *tpcbox_round(const TPCBox *bbox, int maxdd);
extern TPCBox *tpcbox_transform(const TPCBox *bbox, uint32 pcid);

/* Set operations (same-pcid / same-srid required) */

extern TPCBox *union_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2,
  bool strict);
extern bool inter_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2,
  TPCBox *result);
extern TPCBox *intersection_tpcbox_tpcbox(const TPCBox *box1,
  const TPCBox *box2);

/* Topological predicates */

extern bool contains_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool contained_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overlaps_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool same_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool adjacent_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);

/* Comparison */

extern int tpcbox_cmp(const TPCBox *box1, const TPCBox *box2);
extern bool tpcbox_eq(const TPCBox *box1, const TPCBox *box2);
extern bool tpcbox_ne(const TPCBox *box1, const TPCBox *box2);
extern uint8 *tpcbox_sortkey(const TPCBox *bbox, size_t *size);
extern bool tpcbox_lt(const TPCBox *box1, const TPCBox *box2);
extern bool tpcbox_le(const TPCBox *box1, const TPCBox *box2);
extern bool tpcbox_gt(const TPCBox *box1, const TPCBox *box2);
extern bool tpcbox_ge(const TPCBox *box1, const TPCBox *box2);

/* Position predicates — strict and overlap variants across X / Y / Z
 * / time. A predicate evaluates only on dimensions both operands
 * carry; returns false otherwise. */

extern bool left_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overleft_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool right_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overright_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool below_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overbelow_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool above_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overabove_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool front_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overfront_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool back_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overback_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool before_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overbefore_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool after_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern bool overafter_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);

/* Validity helpers */


/*****************************************************************************
 * Temporal pgpointcloud types (tpcpoint / tpcpatch) — value surface
 *****************************************************************************/

#if MEOS
  #define VALIDATE_TPCPOINT(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TPCPOINT) ) \
           return (ret); \
    } while (0)
  #define VALIDATE_TPCPATCH(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_temporal_isof_type((Temporal *) (temp), T_TPCPATCH) ) \
           return (ret); \
    } while (0)
  #define VALIDATE_TPOINTCLOUD(temp, ret) \
    do { \
          if (! ensure_not_null((void *) (temp)) || \
              ! ensure_tpointcloud_temptype(((Temporal *) (temp))->temptype) ) \
           return (ret); \
    } while (0)
#else
  #define VALIDATE_TPCPOINT(temp, ret) \
    do { assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TPCPOINT); } while (0)
  #define VALIDATE_TPCPATCH(temp, ret) \
    do { assert(temp); \
      assert(((Temporal *) (temp))->temptype == T_TPCPATCH); } while (0)
  #define VALIDATE_TPOINTCLOUD(temp, ret) \
    do { assert(temp); \
      assert(tpointcloud_temptype(((Temporal *) (temp))->temptype)); } while (0)
#endif

/* Input and output */

extern Temporal *tpcpoint_in(const char *str);
extern Temporal *tpcpoint_from_mfjson(const char *mfjson);
extern Temporal *tpcpatch_in(const char *str);
extern Temporal *tpcpatch_from_mfjson(const char *mfjson);

// Internal
extern TInstant *tpcpointinst_in(const char *str);
extern TSequence *tpcpointseq_in(const char *str, interpType interp);
extern TSequenceSet *tpcpointseqset_in(const char *str);
extern TInstant *tpcpatchinst_in(const char *str);
extern TSequence *tpcpatchseq_in(const char *str, interpType interp);
extern TSequenceSet *tpcpatchseqset_in(const char *str);

/* Conversion */

extern Temporal *tpcpoint_to_tgeompoint(const Temporal *temp);
extern Temporal *tpcpoint_to_tgeogpoint(const Temporal *temp);
extern Temporal *tpcpatch_to_tgeometry(const Temporal *temp);
extern Temporal *tpcpatch_to_tgeography(const Temporal *temp);

extern TInstant *tpcpointinst_make(const Pcpoint *pt, TimestampTz t);
extern TSequence *tpcpointseq_from_base_tstzset(const Pcpoint *pt, const Set *s);
extern TSequence *tpcpointseq_from_base_tstzspan(const Pcpoint *pt, const Span *sp, interpType interp);
extern TSequenceSet *tpcpointseqset_from_base_tstzspanset(const Pcpoint *pt, const SpanSet *ss, interpType interp);
extern Temporal *tpcpoint_from_base_temp(const Pcpoint *pt, const Temporal *temp);
extern Pcpoint *tpcpoint_start_value(const Temporal *temp);
extern Pcpoint *tpcpoint_end_value(const Temporal *temp);
extern Pcpoint *tpcpoint_value(const Temporal *temp);
extern Temporal *tpcpoint_get_x(const Temporal *temp);
extern Temporal *tpcpoint_get_y(const Temporal *temp);
extern Temporal *tpcpoint_get_z(const Temporal *temp);
extern Temporal *tpcpoint_get_dim(const Temporal *temp, const char *name);
extern bool tpcpoint_value_n(const Temporal *temp, int n, Pcpoint **result);
extern Pcpoint **tpcpoint_values(const Temporal *temp, int *count);
extern SpanSet **tpcpoint_unnest(const Temporal *temp, Pcpoint ***values, int *count);
extern bool tpcpoint_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict, Pcpoint **value);
extern Temporal *tpcpoint_at_value(const Temporal *temp, const Pcpoint *pt);
extern Temporal *tpcpoint_minus_value(const Temporal *temp, const Pcpoint *pt);
extern Temporal *tpcpoint_at_tpcbox(const Temporal *temp, const TPCBox *bbox, bool border_inc);
extern Temporal *tpcpoint_minus_tpcbox(const Temporal *temp, const TPCBox *bbox, bool border_inc);
extern uint32 tpcpoint_pcid(const Temporal *temp);

extern TInstant *tpcpatchinst_make(const Pcpatch *pa, TimestampTz t);
extern TSequence *tpcpatchseq_from_base_tstzset(const Pcpatch *pa, const Set *s);
extern TSequence *tpcpatchseq_from_base_tstzspan(const Pcpatch *pa, const Span *sp);
extern TSequenceSet *tpcpatchseqset_from_base_tstzspanset(const Pcpatch *pa, const SpanSet *ss);
extern Temporal *tpcpatch_from_base_temp(const Pcpatch *pa, const Temporal *temp);
extern Pcpatch *tpcpatch_start_value(const Temporal *temp);
extern Pcpatch *tpcpatch_end_value(const Temporal *temp);
extern Pcpatch *tpcpatch_value(const Temporal *temp);
extern bool tpcpatch_value_n(const Temporal *temp, int n, Pcpatch **result);
extern Pcpatch **tpcpatch_values(const Temporal *temp, int *count);
extern SpanSet **tpcpatch_unnest(const Temporal *temp, Pcpatch ***values, int *count);
extern bool tpcpatch_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict, Pcpatch **value);
extern Temporal *tpcpatch_at_value(const Temporal *temp, const Pcpatch *pa);
extern Temporal *tpcpatch_minus_value(const Temporal *temp, const Pcpatch *pa);
extern Temporal *tpcpatch_at_tpcbox(const Temporal *temp, const TPCBox *bbox, bool border_inc);
extern Temporal *tpcpatch_minus_tpcbox(const Temporal *temp, const TPCBox *bbox, bool border_inc);
extern Temporal *tpcpatch_at_tpcbox_fine(const Temporal *temp, const TPCBox *bbox, bool border_inc);
extern Temporal *tpcpatch_minus_tpcbox_fine(const Temporal *temp, const TPCBox *bbox, bool border_inc);
extern Temporal *tpcpatch_at_geometry(const Temporal *temp, const GSERIALIZED *gs);
extern Temporal *tpcpatch_minus_geometry(const Temporal *temp, const GSERIALIZED *gs);
extern uint32 tpcpatch_pcid(const Temporal *temp);
extern uint32 tpcpatch_start_num_points(const Temporal *temp);
extern uint32 tpcpatch_end_num_points(const Temporal *temp);
extern int64 tpcpatch_num_points(const Temporal *temp);
extern Pcpoint **tpcpatch_points(const Temporal *temp, TimestampTz **times, int *count);
extern GSERIALIZED *tpcpatch_swath(const Temporal *temp, const Interval *maxt);

/*****************************************************************************
 * Ever/always and temporal comparisons
 *****************************************************************************/

/* Ever/always comparison functions */

extern int ever_eq_pcpoint_tpcpoint(const Pcpoint *pt, const Temporal *temp);
extern int ever_eq_tpcpoint_pcpoint(const Temporal *temp, const Pcpoint *pt);
extern int ever_eq_tpcpoint_tpcpoint(const Temporal *temp1,
  const Temporal *temp2);
extern int ever_ne_pcpoint_tpcpoint(const Pcpoint *pt, const Temporal *temp);
extern int ever_ne_tpcpoint_pcpoint(const Temporal *temp, const Pcpoint *pt);
extern int ever_ne_tpcpoint_tpcpoint(const Temporal *temp1,
  const Temporal *temp2);
extern int always_eq_pcpoint_tpcpoint(const Pcpoint *pt, const Temporal *temp);
extern int always_eq_tpcpoint_pcpoint(const Temporal *temp, const Pcpoint *pt);
extern int always_eq_tpcpoint_tpcpoint(const Temporal *temp1,
  const Temporal *temp2);
extern int always_ne_pcpoint_tpcpoint(const Pcpoint *pt, const Temporal *temp);
extern int always_ne_tpcpoint_pcpoint(const Temporal *temp, const Pcpoint *pt);
extern int always_ne_tpcpoint_tpcpoint(const Temporal *temp1,
  const Temporal *temp2);
extern int ever_overlaps_tpcbox_tpcpoint(const TPCBox *bbox, const Temporal *temp);
extern int ever_overlaps_tpcpoint_tpcbox(const Temporal *temp, const TPCBox *bbox);
extern int always_overlaps_tpcbox_tpcpoint(const TPCBox *bbox, const Temporal *temp);
extern int always_overlaps_tpcpoint_tpcbox(const Temporal *temp, const TPCBox *bbox);

extern int ever_eq_pcpatch_tpcpatch(const Pcpatch *pa, const Temporal *temp);
extern int ever_eq_tpcpatch_pcpatch(const Temporal *temp, const Pcpatch *pa);
extern int ever_eq_tpcpatch_tpcpatch(const Temporal *temp1,
  const Temporal *temp2);
extern int ever_ne_pcpatch_tpcpatch(const Pcpatch *pa, const Temporal *temp);
extern int ever_ne_tpcpatch_pcpatch(const Temporal *temp, const Pcpatch *pa);
extern int ever_ne_tpcpatch_tpcpatch(const Temporal *temp1,
  const Temporal *temp2);
extern int always_eq_pcpatch_tpcpatch(const Pcpatch *pa, const Temporal *temp);
extern int always_eq_tpcpatch_pcpatch(const Temporal *temp, const Pcpatch *pa);
extern int always_eq_tpcpatch_tpcpatch(const Temporal *temp1,
  const Temporal *temp2);
extern int always_ne_pcpatch_tpcpatch(const Pcpatch *pa, const Temporal *temp);
extern int always_ne_tpcpatch_pcpatch(const Temporal *temp, const Pcpatch *pa);
extern int always_ne_tpcpatch_tpcpatch(const Temporal *temp1,
  const Temporal *temp2);
extern int ever_overlaps_tpcbox_tpcpatch(const TPCBox *bbox, const Temporal *temp);
extern int ever_overlaps_tpcpatch_tpcbox(const Temporal *temp, const TPCBox *bbox);
extern int always_overlaps_tpcbox_tpcpatch(const TPCBox *bbox, const Temporal *temp);
extern int always_overlaps_tpcpatch_tpcbox(const Temporal *temp, const TPCBox *bbox);

/* Temporal comparison functions */

extern Temporal *teq_pcpoint_tpcpoint(const Pcpoint *pt,
  const Temporal *temp);
extern Temporal *teq_tpcpoint_pcpoint(const Temporal *temp,
  const Pcpoint *pt);
extern Temporal *tne_pcpoint_tpcpoint(const Pcpoint *pt,
  const Temporal *temp);
extern Temporal *tne_tpcpoint_pcpoint(const Temporal *temp,
  const Pcpoint *pt);

extern Temporal *teq_pcpatch_tpcpatch(const Pcpatch *pa,
  const Temporal *temp);
extern Temporal *teq_tpcpatch_pcpatch(const Temporal *temp,
  const Pcpatch *pa);
extern Temporal *tne_pcpatch_tpcpatch(const Pcpatch *pa,
  const Temporal *temp);
extern Temporal *tne_tpcpatch_pcpatch(const Temporal *temp,
  const Pcpatch *pa);

/* Bounding box topological functions */

extern bool adjacent_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool adjacent_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool adjacent_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool contained_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool contained_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool contained_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool contains_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool contains_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool contains_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overlaps_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overlaps_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overlaps_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool same_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool same_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool same_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

/* Bounding box position functions */

extern bool left_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool left_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool left_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overleft_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overleft_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overleft_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool right_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool right_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool right_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overright_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overright_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overright_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool below_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool below_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool below_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overbelow_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overbelow_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overbelow_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool above_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool above_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool above_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overabove_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overabove_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overabove_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool front_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool front_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool front_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overfront_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overfront_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overfront_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool back_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool back_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool back_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overback_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overback_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overback_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool before_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool before_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool before_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overbefore_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overbefore_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overbefore_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool after_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool after_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool after_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

extern bool overafter_tpcbox_tpointcloud(const TPCBox *bbox,
  const Temporal *temp);
extern bool overafter_tpointcloud_tpcbox(const Temporal *temp,
  const TPCBox *bbox);
extern bool overafter_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

/* Distance functions */

extern double nad_tpcbox_tpcbox(const TPCBox *box1, const TPCBox *box2);
extern double nad_tpointcloud_tpcbox(const Temporal *temp, const TPCBox *bbox);
extern double nad_tpointcloud_tpointcloud(const Temporal *temp1,
  const Temporal *temp2);

/* Aggregate functions */

extern TPCBox *tpc_extent_transfn(TPCBox *state, const Temporal *temp);
extern TPCBox *tpcbox_extent_transfn(TPCBox *state, const TPCBox *bbox);
extern SkipList *tpcpatch_tdensity_transfn(SkipList *state, const Temporal *temp);
extern SkipList *tpcpatch_tnum_points_transfn(SkipList *state, const Temporal *temp);

/*****************************************************************************
 * tpcpoint and tpcpatch spatial predicates
 *****************************************************************************/

extern bool eintersects_tpcpoint_geo(const Temporal *temp,
  const GSERIALIZED *gs);
extern bool eintersects_tpcpatch_geo(const Temporal *temp,
  const GSERIALIZED *gs);
extern double nad_tpcpoint_geo(const Temporal *temp, const GSERIALIZED *gs);

/*****************************************************************************/

#if defined(__GNUC__) && ! defined(_WIN32) && ! defined(__CYGWIN__)
#pragma GCC visibility pop
#endif

#endif /* __MEOS_POINTCLOUD_H__ */
