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
 * @brief In-memory space-partitioning index (quad-tree and k-d tree) for MEOS
 * bounding boxes, i.e., for Span and TBox
 * @details Each node is a data box (its centroid) that partitions the space
 * into `2^dims` quadrants (quad-tree) or two halves alternating one dimension
 * per level (k-d tree). Insertion descends to an empty child slot and stores
 * the box there; a search descends every child whose region is consistent with
 * the query, collecting the ids of the stored boxes that match. The family
 * geometry — quadrant assignment, child region, and the consistency tests — is
 * the same as the SP-GiST operator classes, reused through function pointers.
 */

/* C */
#include <stdlib.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/tpc_boxops.h"
#endif
#include "temporal/temporal.h"
#include "temporal/span.h"
#include "temporal/span_index.h"
#include "temporal/tbox.h"
#include "temporal/tbox_index.h"
#include "temporal/type_util.h"
#include "geo/stbox.h"
#include "geo/stbox_index.h"
#include "geo/geo_funcs.h"
#include "temporal/temporal_sptree.h"

/*****************************************************************************
 * k-d split dimensions
 *
 * A k-d level stores a box under one bit of its quadrant code, and the search
 * then narrows the node region on one dimension. The two must be the same
 * dimension: the tables below give, for each family, the quadrant bit carrying
 * the dimension that `*node_kdtree_next` narrows at that level.
 *
 * The bits are those the matching getQuadrant assigns, and the order is the one
 * the matching *node_kdtree_next walks, so the two orders being different — as
 * they are for the spatiotemporal box, whose bits run Z, Y, X, period while its
 * search narrows X, Y, Z, period — is carried by the table rather than by a
 * rule. `*node_kdtree_next` is shared with the SP-GiST operator classes, whose
 * descent is PostgreSQL's, so the order it walks is fixed and this side adapts.
 *****************************************************************************/

/* upper, lower: #spannode_kdtree_next narrows an even level on the upper
 * bound and an odd one on the lower bound */
static const uint8 SPAN_KD_BITS[2] = {0, 1};
/* The temporal and spatiotemporal boxes read their bits from the axes their
 * boxes carry, through #tbox_kd_dim and #tbox_quadrant_bit or #stbox_kd_dim
 * and #stbox_quadrant_bit, when the tree receives its first box
 * (#sptree_set_dims) */

/*****************************************************************************
 * Family-specific adapters (Span)
 *****************************************************************************/

static uint8
span_get_quadrant(const void *centroid, const void *key)
{
  return getQuadrant2D((const Span *) centroid, (const Span *) key);
}

static void
span_nodebox_init(void *nodebox, const void *centroid UNUSED,
  const struct SPTree *sptree)
{
  spannode_init((SpanNode *) nodebox, sptree->spantype, sptree->basetype);
}

static void
span_quadtree_next(const void *nodebox, const void *centroid, uint8 quadrant,
  void *next)
{
  spannode_quadtree_next((const SpanNode *) nodebox, (const Span *) centroid,
    quadrant, (SpanNode *) next);
}

static void
span_kdtree_next(const void *nodebox, const void *centroid, uint8 node,
  int level, void *next)
{
  spannode_kdtree_next((const SpanNode *) nodebox, (const Span *) centroid,
    node, level, (SpanNode *) next);
}

static bool
span_inner_consistent(const void *nodebox, const void *query, IndexSearchOp op)
{
  const SpanNode *n = (const SpanNode *) nodebox;
  const Span *q = (const Span *) query;
  switch (op)
  {
    case INDEX_CONTAINS:
    case INDEX_SAME:
      return contain2D(n, q);
    case INDEX_ADJACENT:
      /* A span meeting another at an excluded bound shares a boundary with it
       * and no point of it, so overlap alone would prune the very entries an
       * adjacency search looks for */
      return adjacent2D(n, q) || overlap2D(n, q);
    case INDEX_LEFT:      return ! overRight2D(n, q);
    case INDEX_OVERLEFT:  return ! right2D(n, q);
    case INDEX_RIGHT:     return ! overLeft2D(n, q);
    case INDEX_OVERRIGHT: return ! left2D(n, q);
    default:
      /* INDEX_OVERLAPS and INDEX_CONTAINED_BY prune on overlap */
      return overlap2D(n, q);
  }
}

/**
 * @brief Return true if a leaf entry satisfies the search operation
 * @details A tree stores spans of one span type, the structure
 * #bbox_same_structure states, so the internal predicates, which assert that
 * contract, are what the descent calls
 * @param[in] key,query Spans
 * @param[in] op Search operation
 */
static bool
span_leaf_consistent(const void *key, const void *query, IndexSearchOp op)
{
  const Span *k = (const Span *) key;
  const Span *q = (const Span *) query;
  switch (op)
  {
    case INDEX_CONTAINS:      return span_contains(k, q);
    case INDEX_CONTAINED_BY:  return span_contains(q, k);
    case INDEX_SAME:          return span_contains(k, q) && span_contains(q, k);
    case INDEX_ADJACENT:      return span_adjacent(k, q);
    case INDEX_OVERLAPS:      return span_overlaps(k, q);
    case INDEX_LEFT:          return span_left(k, q);
    case INDEX_OVERLEFT:      return span_overleft(k, q);
    case INDEX_RIGHT:         return span_right(k, q);
    case INDEX_OVERRIGHT:     return span_overright(k, q);
    default:
      /* A span has one dimension, which the value operations order */
      return false;
  }
}

/*****************************************************************************
 * Family-specific adapters (TBox)
 *****************************************************************************/

static int
tbox_box_dims(const void *box)
{
  return tbox_index_dims(((const TBox *) box)->flags);
}

static uint8
tbox_get_quadrant(const void *centroid, const void *key)
{
  return getQuadrant4D((const TBox *) centroid, (const TBox *) key);
}

static void
tbox_nodebox_init(void *nodebox, const void *centroid,
  const struct SPTree *sptree UNUSED)
{
  tboxnode_init((TBox *) centroid, (TboxNode *) nodebox);
}

static void
tbox_quadtree_next(const void *nodebox, const void *centroid, uint8 quadrant,
  void *next)
{
  tboxnode_quadtree_next((const TboxNode *) nodebox, (const TBox *) centroid,
    quadrant, (TboxNode *) next);
}

static void
tbox_kdtree_next(const void *nodebox, const void *centroid, uint8 node,
  int level, void *next)
{
  tboxnode_kdtree_next((const TboxNode *) nodebox, (const TBox *) centroid,
    node, level, (TboxNode *) next);
}

static bool
tbox_inner_consistent(const void *nodebox, const void *query, IndexSearchOp op)
{
  const TboxNode *n = (const TboxNode *) nodebox;
  const TBox *q = (const TBox *) query;
  switch (op)
  {
    case INDEX_CONTAINS:
    case INDEX_SAME:
      return contain4D(n, q);
    case INDEX_LEFT:       return ! overRight4D(n, q);
    case INDEX_OVERLEFT:   return ! right4D(n, q);
    case INDEX_RIGHT:      return ! overLeft4D(n, q);
    case INDEX_OVERRIGHT:  return ! left4D(n, q);
    case INDEX_BEFORE:     return ! overAfter4D(n, q);
    case INDEX_OVERBEFORE: return ! after4D(n, q);
    case INDEX_AFTER:      return ! overBefore4D(n, q);
    case INDEX_OVERAFTER:  return ! before4D(n, q);
    default:
      /* INDEX_OVERLAPS, INDEX_CONTAINED_BY and INDEX_ADJACENT prune on
       * overlap, the region being compared on its bounds rather than on the
       * spans holding them, so a region meeting the query overlaps it here */
      return overlap4D(n, q);
  }
}

static bool
tbox_leaf_consistent(const void *key, const void *query, IndexSearchOp op)
{
  const TBox *k = (const TBox *) key;
  const TBox *q = (const TBox *) query;
  switch (op)
  {
    case INDEX_CONTAINS:      return tbox_contains(k, q);
    case INDEX_CONTAINED_BY:  return tbox_contains(q, k);
    case INDEX_SAME:          return tbox_contains(k, q) && tbox_contains(q, k);
    case INDEX_ADJACENT:      return tbox_adjacent(k, q);
    case INDEX_OVERLAPS:      return tbox_overlaps(k, q);
    case INDEX_LEFT:          return tbox_left(k, q);
    case INDEX_OVERLEFT:      return tbox_overleft(k, q);
    case INDEX_RIGHT:         return tbox_right(k, q);
    case INDEX_OVERRIGHT:     return tbox_overright(k, q);
    case INDEX_BEFORE:        return tbox_before(k, q);
    case INDEX_OVERBEFORE:    return tbox_overbefore(k, q);
    case INDEX_AFTER:         return tbox_after(k, q);
    case INDEX_OVERAFTER:     return tbox_overafter(k, q);
    default:
      /* A temporal box has no spatial dimension to be below or in front of */
      return false;
  }
}

/*****************************************************************************
 * Family-specific adapters (STBox)
 *****************************************************************************/

static int
stbox_box_dims(const void *box)
{
  return stbox_index_dims(((const STBox *) box)->flags);
}

static uint8
stbox_get_quadrant(const void *centroid, const void *key)
{
  return getQuadrant8D((const STBox *) centroid, (const STBox *) key);
}

static void
stbox_nodebox_init(void *nodebox, const void *centroid,
  const struct SPTree *sptree UNUSED)
{
  stboxnode_init((const STBox *) centroid, (STboxNode *) nodebox);
}

static void
stbox_quadtree_next(const void *nodebox, const void *centroid, uint8 quadrant,
  void *next)
{
  stboxnode_quadtree_next((const STboxNode *) nodebox, (const STBox *) centroid,
    quadrant, (STboxNode *) next);
}

static void
stbox_kdtree_next(const void *nodebox, const void *centroid, uint8 node,
  int level, void *next)
{
  stboxnode_kdtree_next((const STboxNode *) nodebox, (const STBox *) centroid,
    node, level, (STboxNode *) next);
}

static bool
stbox_inner_consistent(const void *nodebox, const void *query, IndexSearchOp op)
{
  const STboxNode *n = (const STboxNode *) nodebox;
  const STBox *q = (const STBox *) query;
  switch (op)
  {
    case INDEX_CONTAINS:
    case INDEX_SAME:
      return contain8D(n, q);
    case INDEX_OVERLAPS:
    case INDEX_CONTAINED_BY:
    case INDEX_ADJACENT:
      /* The region is compared on its bounds rather than on the spans holding
       * them, so a region meeting the query is a region overlapping it here */
      return overlap8D(n, q);
    /* A region can hold a box on one side of the query only when the region
     * itself reaches that side, which is the negation of the opposite
     * relation. The same descent the SP-GiST operator classes make */
    case INDEX_LEFT:       return ! overRight8D(n, q);
    case INDEX_OVERLEFT:   return ! right8D(n, q);
    case INDEX_RIGHT:      return ! overLeft8D(n, q);
    case INDEX_OVERRIGHT:  return ! left8D(n, q);
    case INDEX_BELOW:      return ! overAbove8D(n, q);
    case INDEX_OVERBELOW:  return ! above8D(n, q);
    case INDEX_ABOVE:      return ! overBelow8D(n, q);
    case INDEX_OVERABOVE:  return ! below8D(n, q);
    case INDEX_FRONT:      return ! overBack8D(n, q);
    case INDEX_OVERFRONT:  return ! back8D(n, q);
    case INDEX_BACK:       return ! overFront8D(n, q);
    case INDEX_OVERBACK:   return ! front8D(n, q);
    case INDEX_BEFORE:     return ! overAfter8D(n, q);
    case INDEX_OVERBEFORE: return ! after8D(n, q);
    case INDEX_AFTER:      return ! overBefore8D(n, q);
    case INDEX_OVERAFTER:  return ! before8D(n, q);
  }
  return false;
}

static bool
stbox_leaf_consistent(const void *key, const void *query, IndexSearchOp op)
{
  const STBox *k = (const STBox *) key;
  const STBox *q = (const STBox *) query;
  switch (op)
  {
    case INDEX_CONTAINS:      return stbox_contains(k, q);
    case INDEX_CONTAINED_BY:  return stbox_contains(q, k);
    case INDEX_SAME:          return stbox_contains(k, q) && stbox_contains(q, k);
    case INDEX_ADJACENT:      return stbox_adjacent(k, q);
    case INDEX_OVERLAPS:      return stbox_overlaps(k, q);
    case INDEX_LEFT:          return stbox_left(k, q);
    case INDEX_OVERLEFT:      return stbox_overleft(k, q);
    case INDEX_RIGHT:         return stbox_right(k, q);
    case INDEX_OVERRIGHT:     return stbox_overright(k, q);
    case INDEX_BELOW:         return stbox_below(k, q);
    case INDEX_OVERBELOW:     return stbox_overbelow(k, q);
    case INDEX_ABOVE:         return stbox_above(k, q);
    case INDEX_OVERABOVE:     return stbox_overabove(k, q);
    case INDEX_FRONT:         return stbox_front(k, q);
    case INDEX_OVERFRONT:     return stbox_overfront(k, q);
    case INDEX_BACK:          return stbox_back(k, q);
    case INDEX_OVERBACK:      return stbox_overback(k, q);
    case INDEX_BEFORE:        return stbox_before(k, q);
    case INDEX_OVERBEFORE:    return stbox_overbefore(k, q);
    case INDEX_AFTER:         return stbox_after(k, q);
    case INDEX_OVERAFTER:     return stbox_overafter(k, q);
  }
  return false;
}

#if POINTCLOUD
/*****************************************************************************
 * Family-specific adapters (TPCBox)
 *
 * A TPCBox carries the same spatial and temporal bounds as an STBox plus a
 * trailing pcid, so a tpcbox tree is internally an STBox tree: every incoming
 * box and query is projected to an STBox on entry through #tpcbox_to_stbox
 * and the STBox adapters above do the rest. Only the projection is specific
 * to the type.
 *****************************************************************************/

/**
 * @brief Project a TPCBox onto an STBox held in caller-provided memory
 */
static void
tpcbox_project(const void *in, void *out)
{
  STBox *box = tpcbox_to_stbox((const TPCBox *) in);
  memcpy(out, box, sizeof(STBox));
  pfree(box);
  return;
}
#endif /* POINTCLOUD */

/*****************************************************************************
 * Creation
 *****************************************************************************/

/**
 * @brief Return true if a value names a kind of space-partitioning tree
 * @param[in] kind Kind of tree
 */
static bool
sptree_kind_is_valid(SPTreeKind kind)
{
  return kind == SPTREE_QUADTREE || kind == SPTREE_KDTREE;
}

/**
 * @brief Return true if a value names a kind of space-partitioning tree,
 * report an error otherwise
 * @details The check belongs to the constructors a user calls
 * @param[in] kind Kind of tree
 */
pg_nodiscard static bool
ensure_valid_sptree_kind(SPTreeKind kind)
{
  if (sptree_kind_is_valid(kind))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The kind of a space-partitioning tree is a quad-tree or a k-d tree");
  return false;
}

/**
 * @ingroup meos_internal_box_index
 * @brief Create an in-memory space-partitioning index for a bounding box type
 * @details A host creates the index of a column of any type with the key
 * #type_bboxtype states for it
 * @param[in] bboxtype Type of the bounding box (a span type, @p T_TBOX,
 * @p T_STBOX or @p T_TPCBOX)
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 */
SPTree *
sptree_create(MeosType bboxtype, SPTreeKind kind)
{
  assert(span_type(bboxtype) || bboxtype == T_TBOX || bboxtype == T_STBOX
#if POINTCLOUD
    || bboxtype == T_TPCBOX
#endif
    );
  assert(sptree_kind_is_valid(kind));
  SPTree *sptree = palloc0(sizeof(SPTree));
  sptree->bboxtype = bboxtype;
  sptree->boxsize = bbox_get_size(bboxtype);
  sptree->kind = kind;
  sptree->root = NULL;
  if (span_type(bboxtype))
  {
    sptree->spantype = bboxtype;
    sptree->basetype = spantype_basetype(bboxtype);
    sptree->dims = 2;
    sptree->kd_bits = SPAN_KD_BITS;
    sptree->nodeboxsize = sizeof(SpanNode);
    sptree->get_quadrant = &span_get_quadrant;
    sptree->nodebox_init = &span_nodebox_init;
    sptree->quadtree_next = &span_quadtree_next;
    sptree->kdtree_next = &span_kdtree_next;
    sptree->inner_consistent = &span_inner_consistent;
    sptree->leaf_consistent = &span_leaf_consistent;
  }
  else if (bboxtype == T_TBOX)
  {
    /* The dimensions (2 for X or T, 4 for X and T) and hence the number of
     * children are determined at the first insertion from the axes of the
     * box */
    sptree->dims = -1;
    sptree->box_dims = &tbox_box_dims;
    sptree->nodeboxsize = sizeof(TboxNode);
    sptree->get_quadrant = &tbox_get_quadrant;
    sptree->nodebox_init = &tbox_nodebox_init;
    sptree->quadtree_next = &tbox_quadtree_next;
    sptree->kdtree_next = &tbox_kdtree_next;
    sptree->inner_consistent = &tbox_inner_consistent;
    sptree->leaf_consistent = &tbox_leaf_consistent;
  }
#if POINTCLOUD
  else if (bboxtype == T_TPCBOX)
  {
    /* A tpcbox tree is internally an STBox tree: boxes and queries are
     * projected through #tpcbox_project on entry, so the box storage, the
     * node regions and every adapter are the STBox ones */
    sptree->boxsize = sizeof(STBox);
    sptree->dims = -1;
    sptree->nodeboxsize = sizeof(STboxNode);
    sptree->project = &tpcbox_project;
    sptree->box_dims = &stbox_box_dims;
    sptree->get_quadrant = &stbox_get_quadrant;
    sptree->nodebox_init = &stbox_nodebox_init;
    sptree->quadtree_next = &stbox_quadtree_next;
    sptree->kdtree_next = &stbox_kdtree_next;
    sptree->inner_consistent = &stbox_inner_consistent;
    sptree->leaf_consistent = &stbox_leaf_consistent;
  }
#endif /* POINTCLOUD */
  else /* bboxtype == T_STBOX */
  {
    /* The dimensions (4 for X, 2 for T, 6 for X and T, 8 for X, Z and T) and
     * hence the number of children are determined at the first insertion from
     * the axes of the box */
    sptree->dims = -1;
    sptree->nodeboxsize = sizeof(STboxNode);
    sptree->box_dims = &stbox_box_dims;
    sptree->get_quadrant = &stbox_get_quadrant;
    sptree->nodebox_init = &stbox_nodebox_init;
    sptree->quadtree_next = &stbox_quadtree_next;
    sptree->kdtree_next = &stbox_kdtree_next;
    sptree->inner_consistent = &stbox_inner_consistent;
    sptree->leaf_consistent = &stbox_leaf_consistent;
  }
  sptree->nchild = (sptree->dims < 0) ? -1 :
    ((kind == SPTREE_QUADTREE) ? (1 << sptree->dims) : 2);
  assert(sptree->nodeboxsize <= SPTREE_NODEBOX_MAXSIZE);
  return sptree;
}

/* GENERATED-INDEXTREES-BEGIN sptree — tools/codegen/inherited/generate.py from templates/sptree_create.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/indextrees.yaml and re-run. */
/**
 * @ingroup meos_misc
 * @brief Create an in-memory space-partitioning index for integer spans
 * @details Pair with @ref sptree_insert_stbox and the inserts of the other box
 * types, or @ref sptree_insert_temporal, to populate, and with
 * @ref sptree_search_stbox and the searches of the other box types, or
 * @ref sptree_search_temporal, to query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_intspan(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_INTSPAN, kind);
}

/**
 * @ingroup meos_misc
 * @brief Create an in-memory space-partitioning index for big integer spans
 * @details Pair with @ref sptree_insert_stbox and the inserts of the other box
 * types, or @ref sptree_insert_temporal, to populate, and with
 * @ref sptree_search_stbox and the searches of the other box types, or
 * @ref sptree_search_temporal, to query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_bigintspan(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_BIGINTSPAN, kind);
}

/**
 * @ingroup meos_misc
 * @brief Create an in-memory space-partitioning index for float spans
 * @details Pair with @ref sptree_insert_stbox and the inserts of the other box
 * types, or @ref sptree_insert_temporal, to populate, and with
 * @ref sptree_search_stbox and the searches of the other box types, or
 * @ref sptree_search_temporal, to query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_floatspan(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_FLOATSPAN, kind);
}

/**
 * @ingroup meos_misc
 * @brief Create an in-memory space-partitioning index for date spans
 * @details Pair with @ref sptree_insert_stbox and the inserts of the other box
 * types, or @ref sptree_insert_temporal, to populate, and with
 * @ref sptree_search_stbox and the searches of the other box types, or
 * @ref sptree_search_temporal, to query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_datespan(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_DATESPAN, kind);
}

/**
 * @ingroup meos_misc
 * @brief Create an in-memory space-partitioning index for timestamptz spans
 * @details Pair with @ref sptree_insert_stbox and the inserts of the other box
 * types, or @ref sptree_insert_temporal, to populate, and with
 * @ref sptree_search_stbox and the searches of the other box types, or
 * @ref sptree_search_temporal, to query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_tstzspan(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_TSTZSPAN, kind);
}

/**
 * @ingroup meos_misc
 * @brief Create an in-memory space-partitioning index for temporal boxes
 * @details Pair with @ref sptree_insert_stbox and the inserts of the other box
 * types, or @ref sptree_insert_temporal, to populate, and with
 * @ref sptree_search_stbox and the searches of the other box types, or
 * @ref sptree_search_temporal, to query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_tbox(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_TBOX, kind);
}

/**
 * @ingroup meos_misc
 * @brief Create an in-memory space-partitioning index for spatiotemporal boxes
 * @details Pair with @ref sptree_insert_stbox and the inserts of the other box
 * types, or @ref sptree_insert_temporal, to populate, and with
 * @ref sptree_search_stbox and the searches of the other box types, or
 * @ref sptree_search_temporal, to query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_stbox(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_STBOX, kind);
}

#if POINTCLOUD
/**
 * @ingroup meos_pointcloud_box
 * @brief Create an in-memory space-partitioning index for point cloud boxes
 * @details The boxes are projected to spatiotemporal boxes on entry, so the
 * tree reuses the spatiotemporal box partitioning unchanged. Pair with
 * @ref sptree_insert_stbox and the inserts of the other box types, or
 * @ref sptree_insert_temporal, to populate, and with @ref sptree_search_stbox
 * and the searches of the other box types, or @ref sptree_search_temporal, to
 * query.
 * @param[in] kind Quad-tree or k-d tree
 * @return SPTree initialized
 * @errval NULL
 */
SPTree *
sptree_create_tpcbox(SPTreeKind kind)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_sptree_kind(kind))
    return NULL;
  return sptree_create(T_TPCBOX, kind);
}
#endif /* POINTCLOUD */
/* GENERATED-INDEXTREES-END sptree */

/*****************************************************************************
 * Insertion
 *****************************************************************************/

/**
 * @brief Return a new node holding a bounding box
 * @details The node holds no child slots. A node acquires them when a descent
 * first passes through it, so a node that never gains a child never holds one.
 */
static SPNode *
spnode_make(const SPTree *sptree, const void *box, int64 id)
{
  SPNode *node = palloc0(sizeof(SPNode) + sptree->boxsize);
  node->id = id;
  memcpy(node->centroid, box, sptree->boxsize);
  return node;
}

/**
 * @brief Return the child slots of a node, creating them on first use
 * @details The slots a node holds are as many as the quadrants of the space it
 * partitions, which for an STBox is 64 at 6 dimensions and 256 at 8, while the
 * nodes a tree ends in hold none of them. Reading the slots of a node that has
 * no child therefore spends the whole array on nothing, so the array is
 * created by the descent that places the first child rather than by the node.
 */
static SPNode **
spnode_children(const SPTree *sptree, SPNode *node)
{
  if (! node->children)
    node->children = palloc0((size_t) sptree->nchild * sizeof(SPNode *));
  return node->children;
}

/**
 * @brief Return the number of dimensions a box type carries, for a type that
 * determines it from the data rather than from the type
 * @details A TBox or STBox tree partitions on the bounds of the axes its boxes
 * carry (#tbox_index_dims, #stbox_index_dims): 2 for X or T, 4 for X and T for
 * a temporal box, 4 for X, 2 for T, 6 for X and T, 8 for X, Z and T for a
 * spatiotemporal box. The dimensions, the bit each level narrows and the
 * number of children per node are all read from the first box the tree
 * receives.
 */
static void
sptree_set_dims(SPTree *sptree, const void *box)
{
  sptree->dims = sptree->box_dims(box);
  if (sptree->bboxtype == T_TBOX)
  {
    int16 flags = ((const TBox *) box)->flags;
    for (int level = 0; level < sptree->dims; level++)
      sptree->kd_bits_box[level] = (uint8) tbox_quadrant_bit(flags,
        tbox_kd_dim(flags, level));
  }
  else
  {
    int16 flags = ((const STBox *) box)->flags;
    for (int level = 0; level < sptree->dims; level++)
      sptree->kd_bits_box[level] = (uint8) stbox_quadrant_bit(flags,
        stbox_kd_dim(flags, level));
  }
  sptree->kd_bits = sptree->kd_bits_box;
  sptree->nchild = (sptree->kind == SPTREE_QUADTREE) ? (1 << sptree->dims) : 2;
  return;
}

/**
 * @brief Return the child slot a box occupies under a node at a given level
 * @details A quad-tree slot is the whole quadrant of the box with respect to
 * the centroid. A k-d tree slot is the single bit of that quadrant carrying
 * the dimension the search narrows at this level, so that the region a search
 * descends into is the region the box was partitioned by.
 * @param[in] sptree The SPTree
 * @param[in] centroid The bounding box held by the node
 * @param[in] box The bounding box being placed or sought
 * @param[in] level The depth of the node
 */
static int
spnode_child(const SPTree *sptree, const void *centroid, const void *box,
  int level)
{
  uint8 quadrant = sptree->get_quadrant(centroid, box);
  return (sptree->kind == SPTREE_QUADTREE) ? (int) quadrant :
    (int) ((quadrant >> sptree->kd_bits[level % sptree->dims]) & 1);
}

/**
 * @brief Return the tree of an SPTree index holding the boxes of the
 * structure of a box, appending an empty one when no tree does
 * @details As #rtree_part for an RTree index. A tree keeps a box of its
 * structure as received, since it may hold its boxes projected
 */
static SPTree *
sptree_part(SPTree *sptree, const void *box)
{
  SPTree *last = sptree;
  for (SPTree *part = sptree; part; part = part->next)
  {
    if (! part->root ||
        bbox_same_structure(sptree->bboxtype, &part->structure, box))
      return part;
    last = part;
  }
  last->next = sptree_create(sptree->bboxtype, sptree->kind);
  return last->next;
}

/**
 * @brief Return true if a search operation applied to the boxes of every
 * tree of an SPTree index and a query raises no error, raise the error of the
 * operation otherwise
 * @details As #ensure_rtree_op_box for an RTree index, on the box each tree
 * keeps of its structure as received, the first box stored in the tree
 * @param[in] sptree SPTree index
 * @param[in] op Search operation
 * @param[in] query Query box, or a box stored in another SPTree index
 */
pg_nodiscard static bool
ensure_sptree_op_box(const SPTree *sptree, IndexSearchOp op,
  const void *query)
{
  if (! ensure_index_op(sptree->bboxtype, op))
    return false;
  for (const SPTree *part = sptree; part; part = part->next)
    if (part->root &&
        ! index_op_is_valid(sptree->bboxtype, op, &part->structure, query))
    {
      (void) index_op_apply(sptree->bboxtype, op, &part->structure, query);
      return false;
    }
  return true;
}

/**
 * @ingroup meos_internal_box_index
 * @brief Insert a bounding box into an in-memory space-partitioning index
 * @details The box is stored at the first empty child slot reached while
 * descending from the root by quadrant. Equal boxes chain through the first
 * child, so the search still finds every id.
 *
 * The depth a box reaches depends on the order the boxes arrive in, so a tree
 * grown from an ordered set is deep and prunes little. #sptree_load builds the
 * same index from a whole entry set at once and chooses the depth itself.
 * @param[in] sptree The SPTree previously initialized
 * @param[in] bbox The bounding box to insert
 * @param[in] id The id associated with the box
 */
bool
sptree_insert(SPTree *sptree, void *bbox, int64 id)
{
  /* Ensure the validity of the arguments */
  if (! ensure_not_null((void *) sptree) || ! ensure_not_null((void *) bbox))
    return false;

  sptree = sptree_part(sptree, bbox);
  if (! sptree->root)
    memcpy(&sptree->structure, bbox, bbox_get_size(sptree->bboxtype));
  /* Project the incoming box into the internal box type (TPCBox: STBox) */
  bboxunion proj;
  if (sptree->project)
  {
    sptree->project(bbox, &proj);
    bbox = &proj;
  }
  if (sptree->dims < 0)
    sptree_set_dims(sptree, bbox);
  SPNode **slot = &sptree->root;
  int level = 0;
  while (*slot != NULL)
  {
    SPNode *cur = *slot;
    slot = &spnode_children(sptree, cur)[spnode_child(sptree, cur->centroid,
      bbox, level)];
    level++;
  }
  *slot = spnode_make(sptree, bbox, id);
  return true;
}

/*****************************************************************************
 * Build from a whole entry set
 *****************************************************************************/

/* The build releases the nodes the tree holds, which the recursive release
 * below it does */
static void spnode_free(const SPTree *sptree, SPNode *node);

/**
 * @brief The entries a build is arranging, and the scratch it arranges them in
 * @details The boxes are held in the internal box type and are permuted in
 * place, each permutation carrying its id along, so that the entries of a
 * subtree occupy a contiguous range and a node is described by a position and
 * a count.
 */
typedef struct
{
  SPTree *sptree;
  char *boxes;        /**< The entries, in the internal box type */
  int64 *ids;         /**< The id of each entry, permuted with the boxes */
  void *tmpbox;       /**< Holds one box while two entries are exchanged */
  void *pivotbox;     /**< Holds the box a selection compares against */
  char *scratchboxes; /**< Receives one range while it is being bucketed */
  int64 *scratchids;
} SPBuild;

/**
 * @brief Return the address of the n-th box of an array of internal boxes
 */
static void *
spbox_n(const SPTree *sptree, char *boxes, int n)
{
  return (void *) (boxes + (size_t) n * sptree->boxsize);
}

/**
 * @brief Exchange two entries
 */
static void
spitems_swap(SPBuild *build, int i, int j)
{
  const SPTree *sptree = build->sptree;
  if (i == j)
    return;
  void *boxi = spbox_n(sptree, build->boxes, i);
  void *boxj = spbox_n(sptree, build->boxes, j);
  memcpy(build->tmpbox, boxi, sptree->boxsize);
  memcpy(boxi, boxj, sptree->boxsize);
  memcpy(boxj, build->tmpbox, sptree->boxsize);
  int64 id = build->ids[i];
  build->ids[i] = build->ids[j];
  build->ids[j] = id;
  return;
}

/**
 * @brief Return true if @p box is above @p base on the dimension a quadrant
 * bit carries
 * @details The order is the one the tree itself partitions by: the quadrant of
 * @p box with respect to @p base carries the bit exactly when @p box is above
 * @p base on that dimension. Reading it in both directions distinguishes the
 * boxes that tie on the dimension from those that are below.
 */
static bool
spbox_above(const SPTree *sptree, const void *box, const void *base, uint8 bit)
{
  return ((sptree->get_quadrant(base, box) >> bit) & 1) != 0;
}

/**
 * @brief Reorder a range so that the entry at position @p k is the one the
 * dimension of @p bit orders there
 * @details Every entry before @p k is then no higher on that dimension and
 * every entry after it is no lower, which is all a build needs to choose a
 * centroid that halves the range. The entries that tie with the one compared
 * against are gathered in one pass, so a range that ties throughout is
 * recognised at once rather than peeled one entry at a time.
 * @param[in] build The entries being arranged
 * @param[in] from,count The range
 * @param[in] k Position, relative to @p from, to settle
 * @param[in] bit Quadrant bit carrying the dimension to order on
 */
static void
spitems_select(SPBuild *build, int from, int count, int k, uint8 bit)
{
  const SPTree *sptree = build->sptree;
  int lo = from, hi = from + count - 1;
  k += from;
  while (lo < hi)
  {
    /* Compare against the middle entry of the range, held aside since its
     * position takes part in the exchanges below */
    spitems_swap(build, lo + (hi - lo) / 2, lo);
    memcpy(build->pivotbox, spbox_n(sptree, build->boxes, lo),
      sptree->boxsize);
    /* Gather the range into the entries below the one compared against, those
     * tying with it, and those above it */
    int lt = lo, i = lo, gt = hi;
    while (i <= gt)
    {
      const void *box = spbox_n(sptree, build->boxes, i);
      if (spbox_above(sptree, build->pivotbox, box, bit))
        spitems_swap(build, lt++, i++);
      else if (spbox_above(sptree, box, build->pivotbox, bit))
        spitems_swap(build, i, gt--);
      else
        i++;
    }
    if (k < lt)
      hi = lt - 1;
    else if (k > gt)
      lo = gt + 1;
    else
      return;
  }
  return;
}

/**
 * @brief Gather a range into contiguous buckets, one per child slot of a node
 * @param[in] build The entries being arranged
 * @param[in] from,count The range
 * @param[in] centroid The bounding box held by the node
 * @param[in] level The depth of the node
 * @param[out] counts Number of entries of each child slot, in slot order
 */
static void
spitems_bucket(SPBuild *build, int from, int count, const void *centroid,
  int level, int *counts)
{
  const SPTree *sptree = build->sptree;
  int nchild = sptree->nchild;
  memset(counts, 0, (size_t) nchild * sizeof(int));
  for (int i = 0; i < count; i++)
    counts[spnode_child(sptree, centroid,
      spbox_n(sptree, build->boxes, from + i), level)]++;
  /* The first position of each bucket, which filling it then advances */
  int *cursor = palloc((size_t) nchild * sizeof(int));
  int offset = 0;
  for (int c = 0; c < nchild; c++)
  {
    cursor[c] = offset;
    offset += counts[c];
  }
  for (int i = 0; i < count; i++)
  {
    const void *box = spbox_n(sptree, build->boxes, from + i);
    int pos = cursor[spnode_child(sptree, centroid, box, level)]++;
    memcpy(spbox_n(sptree, build->scratchboxes, pos), box, sptree->boxsize);
    build->scratchids[pos] = build->ids[from + i];
  }
  memcpy(spbox_n(sptree, build->boxes, from), build->scratchboxes,
    (size_t) count * sptree->boxsize);
  memcpy(build->ids + from, build->scratchids,
    (size_t) count * sizeof(int64));
  pfree(cursor);
  return;
}

/**
 * @brief Build the subtree holding a range of entries
 * @details The centroid is the entry the level's dimension orders in the
 * middle, so a k-d node hands half the range to each of its two children and
 * the depth is logarithmic in the number of entries whatever order they
 * arrive in. The remaining entries go to the child slot an insertion would
 * descend into at this level, which is what makes the result a tree the search
 * reads like any other.
 *
 * Entries that a slot cannot separate, equal boxes above all, descend as a
 * chain, exactly as inserting them one by one produces.
 * @param[in] build The entries being arranged
 * @param[in] from,count The range
 * @param[in] level The depth of the subtree root
 */
static SPNode *
spnode_build(SPBuild *build, int from, int count, int level)
{
  SPTree *sptree = build->sptree;
  if (count <= 0)
    return NULL;

  int mid = count / 2;
  spitems_select(build, from, count, mid,
    sptree->kd_bits[level % sptree->dims]);
  SPNode *node = spnode_make(sptree,
    spbox_n(sptree, build->boxes, from + mid), build->ids[from + mid]);

  /* The node holds a copy of its centroid, so the entry it was taken from
   * leaves the range through its end */
  spitems_swap(build, from + mid, from + count - 1);
  int rest = count - 1;
  if (rest > 0)
  {
    int *counts = palloc((size_t) sptree->nchild * sizeof(int));
    spitems_bucket(build, from, rest, node->centroid, level, counts);
    SPNode **children = spnode_children(sptree, node);
    int offset = 0;
    for (int c = 0; c < sptree->nchild; c++)
    {
      if (counts[c] > 0)
        children[c] = spnode_build(build, from + offset, counts[c],
          level + 1);
      offset += counts[c];
    }
    pfree(counts);
  }
  return node;
}

static void sptree_part_load(SPTree *sptree, const void *boxes,
  const int64 *ids, int count);

/**
 * @ingroup meos_internal_box_index
 * @brief Build an in-memory space-partitioning index from all of its entries
 * at once
 * @details Top-down median partitioning. The result answers the same queries
 * as inserting every entry one by one, but the whole set is known in advance,
 * so each node halves what is left of its range on the dimension its level
 * narrows and the depth no longer depends on the order the entries arrive in.
 * The kind of tree given at creation is the kind that is built: a quad-tree
 * node hands the entries to one of its @p 2^dims quadrant slots, a k-d tree
 * node to one of its two.
 *
 * The tree ends up holding exactly the entries given, whatever it holds on
 * entry, so this is both the fast first build and the only way to make an
 * index smaller: an index has no removal entry point, and a caller that has to
 * drop entries rebuilds from the ones it keeps. Loading no entries leaves an
 * empty tree.
 * @param[in] sptree An SPTree of the appropriate bounding box type
 * @param[in] boxes Contiguous array of @p count boxes of the tree bbox size
 * @param[in] ids The id of each box
 * @param[in] count Number of entries
 */
bool
sptree_load(SPTree *sptree, const void *boxes, const int64 *ids, int count)
{
  /* Ensure the validity of the arguments */
  if (! ensure_not_null((void *) sptree) || ! ensure_not_null((void *) boxes) ||
      ! ensure_not_null((void *) ids))
    return false;

  /* The build assigns the roots, so the trees the index holds are released
   * before it does, and are released whatever the number of entries given: an
   * empty entry set leaves an empty index rather than the previous one */
  if (sptree->root)
  {
    spnode_free(sptree, sptree->root);
    sptree->root = NULL;
  }
  if (sptree->next)
  {
    sptree_free(sptree->next);
    sptree->next = NULL;
  }
  if (count <= 0)
    return true;

  /* The boxes of each structure are built into a tree of their own, in the
   * order they are given, read at the stride of their type */
  size_t insize = bbox_get_size(sptree->bboxtype);
  const char *base = (const char *) boxes;
  bool *done = palloc0((size_t) count * sizeof(bool));
  char *pboxes = palloc((size_t) count * insize);
  int64 *pids = palloc((size_t) count * sizeof(int64));
  for (int i = 0; i < count; i++)
  {
    if (done[i])
      continue;
    const void *first = base + (size_t) i * insize;
    int n = 0;
    for (int j = i; j < count; j++)
    {
      const void *box = base + (size_t) j * insize;
      if (done[j] || ! bbox_same_structure(sptree->bboxtype, first, box))
        continue;
      memcpy(pboxes + (size_t) n * insize, box, insize);
      pids[n++] = ids[j];
      done[j] = true;
    }
    SPTree *part = sptree_part(sptree, first);
    memcpy(&part->structure, first, insize);
    sptree_part_load(part, pboxes, pids, n);
  }
  pfree(done); pfree(pboxes); pfree(pids);
  return true;
}

/**
 * @brief Build the boxes of one structure into an empty tree of an SPTree
 * index
 */
static void
sptree_part_load(SPTree *sptree, const void *boxes, const int64 *ids,
  int count)
{

  /* A type indexed through a projection is given boxes of its own type and
   * holds them as the type it partitions (TPCBox: STBox), so the entries are
   * read at the stride of the type and held at the stride of the tree */
  size_t insize = bbox_get_size(sptree->bboxtype);
  SPBuild build;
  build.sptree = sptree;
  build.boxes = palloc((size_t) count * sptree->boxsize);
  for (int i = 0; i < count; i++)
  {
    const void *in = (const char *) boxes + (size_t) i * insize;
    void *out = spbox_n(sptree, build.boxes, i);
    if (sptree->project)
      sptree->project(in, out);
    else
      memcpy(out, in, sptree->boxsize);
  }

  if (sptree->dims < 0)
    sptree_set_dims(sptree, build.boxes);

  build.ids = palloc((size_t) count * sizeof(int64));
  memcpy(build.ids, ids, (size_t) count * sizeof(int64));
  build.tmpbox = palloc(sptree->boxsize);
  build.pivotbox = palloc(sptree->boxsize);
  build.scratchboxes = palloc((size_t) count * sptree->boxsize);
  build.scratchids = palloc((size_t) count * sizeof(int64));

  sptree->root = spnode_build(&build, 0, count, 0);

  pfree(build.scratchids);
  pfree(build.scratchboxes);
  pfree(build.pivotbox);
  pfree(build.tmpbox);
  pfree(build.ids);
  pfree(build.boxes);
  return;
}

/*****************************************************************************
 * Search
 *****************************************************************************/

/**
 * @brief Recursively collect the ids of the boxes consistent with the query
 * @param[in] sptree The SPTree
 * @param[in] node The node being visited
 * @param[in] nodebox The region covered by @p node
 * @param[in] op The search operation
 * @param[in] query The query bounding box
 * @param[in] level The depth of @p node (drives the k-d tree dimension)
 * @param[out] result MeosArray collecting the matching ids
 */
static void
spnode_search(const SPTree *sptree, const SPNode *node, const void *nodebox,
  IndexSearchOp op, const void *query, int level, MeosArray *result)
{
  if (sptree->leaf_consistent(node->centroid, query, op))
  {
    int64 id = node->id;
    meos_array_add_intl(result, &id);
  }
  for (int quadrant = 0; node->children && quadrant < sptree->nchild;
    quadrant++)
  {
    const SPNode *child = node->children[quadrant];
    if (! child)
      continue;
    char next[SPTREE_NODEBOX_MAXSIZE];
    if (sptree->kind == SPTREE_QUADTREE)
      sptree->quadtree_next(nodebox, node->centroid, (uint8) quadrant, next);
    else
      sptree->kdtree_next(nodebox, node->centroid, (uint8) quadrant, level,
        next);
    if (sptree->inner_consistent(next, query, op))
      spnode_search(sptree, child, next, op, query, level + 1, result);
  }
  return;
}

/**
 * @brief Return true if a stored spatiotemporal box overlaps a query on the
 * axes both carry
 * @details The test #stbox_overlaps makes, with the axes decided once for the
 * whole search
 */
static inline bool
spnode_stbox_overlaps(const STBox *key, const STBox *query, bool x, bool z,
  bool t)
{
  if (x && (key->xmax < query->xmin || key->xmin > query->xmax ||
      key->ymax < query->ymin || key->ymin > query->ymax))
    return false;
  if (z && (key->zmax < query->zmin || key->zmin > query->zmax))
    return false;
  if (t && ! span_overlaps(&key->period, &query->period))
    return false;
  return true;
}

/**
 * @brief Return true if a region can hold a box overlapping a query
 * @details The test #overlap8D makes, read on the axes both the query and the
 * stored boxes carry
 */
static inline bool
spnode_region_overlaps(const STboxNode *n, const STBox *query, bool x, bool z,
  bool t)
{
  if (x && ! (n->left.xmin <= query->xmax && n->right.xmax >= query->xmin &&
      n->left.ymin <= query->ymax && n->right.ymax >= query->ymin))
    return false;
  if (z && ! (n->left.zmin <= query->zmax && n->right.zmax >= query->zmin))
    return false;
  if (t && ! (DatumGetTimestampTz(n->left.period.lower) <=
        DatumGetTimestampTz(query->period.upper) &&
      DatumGetTimestampTz(n->right.period.upper) >=
        DatumGetTimestampTz(query->period.lower)))
    return false;
  return true;
}

/**
 * @brief Return true if the first spatiotemporal box contains the second one
 * on the axes both carry
 * @details The test #stbox_contains makes, with the axes decided once for the
 * whole search
 */
static inline bool
spnode_stbox_contains(const STBox *b1, const STBox *b2, bool x, bool z, bool t)
{
  if (x && (b2->xmin < b1->xmin || b2->xmax > b1->xmax ||
      b2->ymin < b1->ymin || b2->ymax > b1->ymax))
    return false;
  if (z && (b2->zmin < b1->zmin || b2->zmax > b1->zmax))
    return false;
  if (t && ! span_contains(&b1->period, &b2->period))
    return false;
  return true;
}

/**
 * @brief Return true if a region can hold a box containing a query
 * @details The test #contain8D makes, read on the axes both the query and the
 * stored boxes carry
 */
static inline bool
spnode_region_contains(const STboxNode *n, const STBox *query, bool x, bool z,
  bool t)
{
  if (x && ! (n->right.xmax >= query->xmax && n->left.xmin <= query->xmin &&
      n->right.ymax >= query->ymax && n->left.ymin <= query->ymin))
    return false;
  if (z && ! (n->right.zmax >= query->zmax && n->left.zmin <= query->zmin))
    return false;
  if (t && ! (DatumGetTimestampTz(n->right.period.upper) >=
        DatumGetTimestampTz(query->period.upper) &&
      DatumGetTimestampTz(n->left.period.lower) <=
        DatumGetTimestampTz(query->period.lower)))
    return false;
  return true;
}

/**
 * @brief Search a node of a tree of spatiotemporal boxes for the boxes
 * overlapping a query
 * @details The search #spnode_search makes for #INDEX_OVERLAPS, with the
 * leaf and region tests and the next region read directly instead of through
 * the tree's function pointers, and the stored boxes compared by the internal
 * test once the entry point has checked the query against the tree
 * @param[in] sptree The SPTree
 * @param[in] node The node being visited
 * @param[in] nodebox The region covered by @p node
 * @param[in] query The query box
 * @param[in] level The depth of @p node (drives the k-d tree dimension)
 * @param[in] x,z,t The axes both the query and the stored boxes carry
 * @param[out] result MeosArray collecting the matching ids
 */
static void
spnode_search_overlaps_stbox(const SPTree *sptree, const SPNode *node,
  const STboxNode *nodebox, const STBox *query, int level, bool x, bool z,
  bool t, MeosArray *result)
{
  const STBox *centroid = (const STBox *) node->centroid;
  if (spnode_stbox_overlaps(centroid, query, x, z, t))
  {
    int64 id = node->id;
    meos_array_add_intl(result, &id);
  }
  if (! node->children)
    return;
  bool quad = (sptree->kind == SPTREE_QUADTREE);
  for (int quadrant = 0; quadrant < sptree->nchild; quadrant++)
  {
    const SPNode *child = node->children[quadrant];
    if (! child)
      continue;
    STboxNode next;
    if (quad)
      stboxnode_quadtree_next(nodebox, centroid, (uint8) quadrant, &next);
    else
      stboxnode_kdtree_next(nodebox, centroid, (uint8) quadrant, level,
        &next);
    if (spnode_region_overlaps(&next, query, x, z, t))
      spnode_search_overlaps_stbox(sptree, child, &next, query, level + 1,
        x, z, t, result);
  }
  return;
}

/**
 * @brief Search a node of a tree of spatiotemporal boxes for the boxes
 * containing a query, or contained by it
 * @details The search #spnode_search makes for #INDEX_CONTAINS and
 * #INDEX_CONTAINED_BY, read as #spnode_search_overlaps_stbox reads overlaps.
 * A region can hold a box containing the query only where it can contain the
 * query, and a box contained by the query only where it overlaps the query
 * @param[in] sptree The SPTree
 * @param[in] node The node being visited
 * @param[in] nodebox The region covered by @p node
 * @param[in] query The query box
 * @param[in] contains True for the boxes containing the query, false for the
 * boxes it contains
 * @param[in] level The depth of @p node (drives the k-d tree dimension)
 * @param[in] x,z,t The axes both the query and the stored boxes carry
 * @param[out] result MeosArray collecting the matching ids
 */
static void
spnode_search_contain_stbox(const SPTree *sptree, const SPNode *node,
  const STboxNode *nodebox, const STBox *query, bool contains, int level,
  bool x, bool z, bool t, MeosArray *result)
{
  const STBox *centroid = (const STBox *) node->centroid;
  if (contains ? spnode_stbox_contains(centroid, query, x, z, t) :
      spnode_stbox_contains(query, centroid, x, z, t))
  {
    int64 id = node->id;
    meos_array_add_intl(result, &id);
  }
  if (! node->children)
    return;
  bool quad = (sptree->kind == SPTREE_QUADTREE);
  for (int quadrant = 0; quadrant < sptree->nchild; quadrant++)
  {
    const SPNode *child = node->children[quadrant];
    if (! child)
      continue;
    STboxNode next;
    if (quad)
      stboxnode_quadtree_next(nodebox, centroid, (uint8) quadrant, &next);
    else
      stboxnode_kdtree_next(nodebox, centroid, (uint8) quadrant, level,
        &next);
    if (contains ? spnode_region_contains(&next, query, x, z, t) :
        spnode_region_overlaps(&next, query, x, z, t))
      spnode_search_contain_stbox(sptree, child, &next, query, contains,
        level + 1, x, z, t, result);
  }
  return;
}

/**
 * @brief Return true if a stored temporal box overlaps a query on the axes
 * both carry
 * @details The test #tbox_overlaps makes, with the axes decided once for the
 * whole search
 */
static inline bool
spnode_tbox_overlaps(const TBox *key, const TBox *query, bool x, bool t)
{
  if (x && ! span_overlaps(&key->span, &query->span))
    return false;
  if (t && ! span_overlaps(&key->period, &query->period))
    return false;
  return true;
}

/**
 * @brief Return true if the first temporal box contains the second one on the
 * axes both carry
 * @details The test #tbox_contains makes, with the axes decided once for the
 * whole search
 */
static inline bool
spnode_tbox_contains(const TBox *b1, const TBox *b2, bool x, bool t)
{
  if (x && ! span_contains(&b1->span, &b2->span))
    return false;
  if (t && ! span_contains(&b1->period, &b2->period))
    return false;
  return true;
}

/**
 * @brief Return true if a region can hold a box overlapping a query
 * @details The test #overlap4D makes, read on the axes both the query and the
 * stored boxes carry
 */
static inline bool
spnode_tregion_overlaps(const TboxNode *n, const TBox *query, bool x, bool t)
{
  MeosType basetype = query->span.basetype;
  if (x && ! (datum_cmp(n->left.span.lower, query->span.upper, basetype) <= 0 &&
      datum_cmp(n->right.span.upper, query->span.lower, basetype) >= 0))
    return false;
  if (t && ! (DatumGetTimestampTz(n->left.period.lower) <=
        DatumGetTimestampTz(query->period.upper) &&
      DatumGetTimestampTz(n->right.period.upper) >=
        DatumGetTimestampTz(query->period.lower)))
    return false;
  return true;
}

/**
 * @brief Return true if a region can hold a box containing a query
 * @details The test #contain4D makes, read on the axes both the query and the
 * stored boxes carry
 */
static inline bool
spnode_tregion_contains(const TboxNode *n, const TBox *query, bool x, bool t)
{
  MeosType basetype = query->span.basetype;
  if (x && ! (datum_cmp(n->left.span.lower, query->span.lower, basetype) <= 0 &&
      datum_cmp(n->right.span.upper, query->span.upper, basetype) >= 0))
    return false;
  if (t && ! (DatumGetTimestampTz(n->left.period.lower) <=
        DatumGetTimestampTz(query->period.lower) &&
      DatumGetTimestampTz(n->right.period.upper) >=
        DatumGetTimestampTz(query->period.upper)))
    return false;
  return true;
}

/**
 * @brief Search a node of a tree of temporal boxes for the boxes overlapping
 * a query, containing it, or contained by it
 * @details The search #spnode_search makes for #INDEX_OVERLAPS,
 * #INDEX_CONTAINS and #INDEX_CONTAINED_BY, with the leaf and region tests and
 * the next region read directly instead of through the tree's function
 * pointers, and the stored boxes compared by the internal tests once the
 * entry point has checked the query against the tree. A region can hold a box
 * containing the query only where it can contain the query, and a box
 * overlapping the query or contained by it only where it overlaps the query
 * @param[in] sptree The SPTree
 * @param[in] node The node being visited
 * @param[in] nodebox The region covered by @p node
 * @param[in] query The query box
 * @param[in] op #INDEX_OVERLAPS, #INDEX_CONTAINS or #INDEX_CONTAINED_BY
 * @param[in] level The depth of @p node (drives the k-d tree dimension)
 * @param[in] x,t The axes both the query and the stored boxes carry
 * @param[out] result MeosArray collecting the matching ids
 */
static void
spnode_search_tbox(const SPTree *sptree, const SPNode *node,
  const TboxNode *nodebox, const TBox *query, IndexSearchOp op, int level,
  bool x, bool t, MeosArray *result)
{
  const TBox *centroid = (const TBox *) node->centroid;
  bool found = (op == INDEX_OVERLAPS) ?
    spnode_tbox_overlaps(centroid, query, x, t) :
    ((op == INDEX_CONTAINS) ? spnode_tbox_contains(centroid, query, x, t) :
      spnode_tbox_contains(query, centroid, x, t));
  if (found)
  {
    int64 id = node->id;
    meos_array_add_intl(result, &id);
  }
  if (! node->children)
    return;
  bool quad = (sptree->kind == SPTREE_QUADTREE);
  for (int quadrant = 0; quadrant < sptree->nchild; quadrant++)
  {
    const SPNode *child = node->children[quadrant];
    if (! child)
      continue;
    TboxNode next;
    if (quad)
      tboxnode_quadtree_next(nodebox, centroid, (uint8) quadrant, &next);
    else
      tboxnode_kdtree_next(nodebox, centroid, (uint8) quadrant, level, &next);
    if ((op == INDEX_CONTAINS) ? spnode_tregion_contains(&next, query, x, t) :
        spnode_tregion_overlaps(&next, query, x, t))
      spnode_search_tbox(sptree, child, &next, query, op, level + 1, x, t,
        result);
  }
  return;
}

static void sptree_part_search(const SPTree *sptree, IndexSearchOp op,
  const void *query, MeosArray *result);

/**
 * @ingroup meos_internal_box_index
 * @brief Search an SPTree with a bounding box, collecting matching ids into
 * a MeosArray, for a caller that has validated the arguments
 * @details The search #sptree_search makes once it has checked the query
 * against the tree, for the callers inside MEOS that ask an index many times
 * with query boxes they build themselves
 * @param[in] sptree The SPTree to query
 * @param[in] op The search operation
 * @param[in] query The bounding box that serves as query
 * @param[out] result Array collecting the matching ids, made by
 * #index_result_create
 * @return Number of matching ids
 */
int
sptree_search_intl(const SPTree *sptree, IndexSearchOp op, const void *query,
  MeosArray *result)
{
  assert(sptree); assert(query); assert(result);
  meos_array_reset(result);
  /* Project the query box into the internal box type (TPCBox: STBox) */
  bboxunion proj;
  if (sptree->project)
  {
    sptree->project(query, &proj);
    query = &proj;
  }
  for (const SPTree *part = sptree; part; part = part->next)
    if (part->root)
      sptree_part_search(part, op, query, result);
  return (int) result->count;
}

/**
 * @brief Append to an array the ids of the boxes of one tree of an SPTree
 * index answering a search operation
 * @details The boxes of the tree share their structure, the query is given in
 * the internal box type, and the operation applies to them and the query, as
 * #ensure_sptree_op_box states
 */
static void
sptree_part_search(const SPTree *sptree, IndexSearchOp op, const void *query,
  MeosArray *result)
{
  char rootbox[SPTREE_NODEBOX_MAXSIZE];
  sptree->nodebox_init(rootbox, sptree->root->centroid, sptree);
  /* The stored boxes share their axes, which the root carries, so the query
   * is compared on the axes it shares with them, read once here rather than
   * once per box. A tree holding its boxes projected holds spatiotemporal
   * boxes, see #tpcbox_project */
  bboxunion proj;
  index_query_project(sptree->project ? T_STBOX : sptree->bboxtype, query,
    sptree->root->centroid, &proj);
  query = &proj;
  if (sptree->bboxtype == T_STBOX && (op == INDEX_OVERLAPS ||
      op == INDEX_CONTAINS || op == INDEX_CONTAINED_BY))
  {
    const STBox *q = (const STBox *) query;
    bool x = MEOS_FLAGS_GET_X(q->flags), z = MEOS_FLAGS_GET_Z(q->flags),
      t = MEOS_FLAGS_GET_T(q->flags);
    if (op == INDEX_OVERLAPS)
      spnode_search_overlaps_stbox(sptree, sptree->root,
        (const STboxNode *) rootbox, q, 0, x, z, t, result);
    else
      spnode_search_contain_stbox(sptree, sptree->root,
        (const STboxNode *) rootbox, q, op == INDEX_CONTAINS, 0, x, z, t,
        result);
  }
  else if (sptree->bboxtype == T_TBOX && (op == INDEX_OVERLAPS ||
      op == INDEX_CONTAINS || op == INDEX_CONTAINED_BY))
  {
    const TBox *q = (const TBox *) query;
    spnode_search_tbox(sptree, sptree->root, (const TboxNode *) rootbox, q,
      op, 0, MEOS_FLAGS_GET_X(q->flags), MEOS_FLAGS_GET_T(q->flags), result);
  }
  else
    spnode_search(sptree, sptree->root, rootbox, op, query, 0, result);
  return;
}

/**
 * @ingroup meos_internal_box_index
 * @brief Search an in-memory space-partitioning index with a bounding box,
 * collecting matching ids into a MeosArray
 * @details The result array is reset before the search.
 * @param[in] sptree The SPTree to query
 * @param[in] op The search operation: @p INDEX_OVERLAPS finds boxes that
 * overlap the query, @p INDEX_CONTAINS finds boxes that contain the query,
 * @p INDEX_CONTAINED_BY finds boxes contained by the query
 * @param[in] query The bounding box that serves as query
 * @param[out] result Array collecting the matching ids, made by
 * #index_result_create
 * @return Number of matching ids
 * @errval -1
 */
int
sptree_search(const SPTree *sptree, IndexSearchOp op, const void *query,
  MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1); VALIDATE_NOT_NULL(query, -1);
  VALIDATE_NOT_NULL(result, -1);
  if (! ensure_sptree_op_box(sptree, op, query) ||
      ! ensure_index_result(result))
    return -1;
  return sptree_search_intl(sptree, op, query, result);
}

/*****************************************************************************
 * Join
 *****************************************************************************/

/**
 * @brief Return the operation read with its arguments exchanged
 * @details One index is searched for the entries an entry of the other pairs
 * with, and a search reads its own entry first, so the operation is turned
 * round
 */
static IndexSearchOp
index_op_converse(IndexSearchOp op)
{
  switch (op)
  {
    case INDEX_CONTAINS:     return INDEX_CONTAINED_BY;
    case INDEX_CONTAINED_BY: return INDEX_CONTAINS;
    default:                 return INDEX_OVERLAPS;
  }
}

/**
 * @brief Report the pairs every entry of a subtree makes with the entries of
 * another index
 * @details The entries of the subtree are walked, and each is used as the query
 * of a search of the other index, which prunes the subtrees its region excludes
 * exactly as any search does. The operation is read from the side the search
 * stands on, so the pairs it collects are turned round: the entry of the first
 * index opens each pair.
 *
 * A space-partitioning index stores a box at every node and not only at its
 * leaves, so the two indexes are not descended together. A pair descent visits
 * the node pairs of equal depth, which leaves the pairs of two entries of
 * unequal depth to a probe made at every node pair it reaches, and the node
 * pairs are the product of the two levels where the entries are their sum.
 * Measured on 10000 by 10000 spatiotemporal boxes, that costs 2.6 to 3.0 times
 * what probing the entries costs, for the same answer.
 * @param[in] sptree1 The SPTree whose entries are walked
 * @param[in] node1 The node being visited
 * @param[in] sptree2 The SPTree being searched
 * @param[in] rootbox2 The region covered by the root of @p sptree2
 * @param[in] opconv The join operation, read from the side of @p sptree2
 * @param[in,out] found MeosArray the searches collect their ids into, reused
 * across the entries
 * @param[out] result MeosArray collecting the two ids of each pair
 */
static void
spnode_join(const SPTree *sptree1, const SPNode *node1, const SPTree *sptree2,
  const void *rootbox2, IndexSearchOp opconv, MeosArray *found,
  MeosArray *result)
{
  meos_array_reset(found);
  spnode_search(sptree2, sptree2->root, rootbox2, opconv, node1->centroid, 0,
    found);
  int count = meos_array_count_intl(found);
  for (int k = 0; k < count; k++)
  {
    int64 id1 = node1->id;
    int64 id2 = INDEX_RESULT_ID_N(found, k);
    meos_array_add_intl(result, &id1);
    meos_array_add_intl(result, &id2);
  }
  for (int quadrant = 0; node1->children && quadrant < sptree1->nchild;
    quadrant++)
  {
    const SPNode *child = node1->children[quadrant];
    if (child)
      spnode_join(sptree1, child, sptree2, rootbox2, opconv, found, result);
  }
  return;
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Join two in-memory space-partitioning indexes, collecting the ids of
 * every qualifying pair into a MeosArray
 * @details Every entry of the first index is read against the second one,
 * which skips the subtrees its regions exclude, so a join reads far fewer pairs
 * than comparing every entry of one index with every entry of the other. An
 * index holds the boxes it was given, so a join needs nothing of the caller
 * beyond the two indexes.
 *
 * The result array is reset before the join. It receives two ids per pair, the
 * entry of @p sptree1 followed by the entry of @p sptree2, so pair `k` is read
 * with #index_result_id at positions `2 * k` and `2 * k + 1`.
 * @param[in] sptree1,sptree2 The SPTrees to join, of the same bounding box
 * type. They need not be of the same kind
 * @param[in] op The join operation: @p INDEX_OVERLAPS pairs entries that
 * overlap, @p INDEX_CONTAINS pairs entries of @p sptree1 that contain an entry
 * of @p sptree2, @p INDEX_CONTAINED_BY pairs entries of @p sptree1 contained by
 * an entry of @p sptree2
 * @param[out] result Array collecting the ids, made by #index_result_create
 * @return Number of qualifying pairs, half the number of collected ids, on
 * error -1
 * @errval -1
 */
int
sptree_join(const SPTree *sptree1, const SPTree *sptree2, IndexSearchOp op,
  MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree1, -1); VALIDATE_NOT_NULL(sptree2, -1);
  VALIDATE_NOT_NULL(result, -1);
  if (! ensure_same_index_bboxtype(sptree1->bboxtype, sptree2->bboxtype) ||
      ! ensure_index_join_op(op) || ! ensure_index_result(result))
    return -1;
  for (const SPTree *part2 = sptree2; part2; part2 = part2->next)
    if (part2->root &&
        ! ensure_sptree_op_box(sptree1, op, &part2->structure))
      return -1;

  meos_array_reset(result);
  MeosArray *found = index_result_create();
  for (const SPTree *part1 = sptree1; part1; part1 = part1->next)
    for (const SPTree *part2 = sptree2; part2; part2 = part2->next)
      if (part1->root && part2->root)
      {
        char rootbox2[SPTREE_NODEBOX_MAXSIZE];
        part2->nodebox_init(rootbox2, part2->root->centroid, part2);
        spnode_join(part1, part1->root, part2, rootbox2,
          index_op_converse(op), found, result);
      }
  meos_array_destroy(found);
  return meos_array_count_intl(result) / 2;
}

/*****************************************************************************
 * Temporal and multi-entry (MEST) functions
 *
 * The bounding box of a temporal value is extracted (single-box path) or the
 * value is decomposed into several tight per-segment boxes sharing one id
 * (multi-entry path), reusing the same per-type splitters as the R-tree index.
 * The tree and search algorithms are unchanged; only the build-side
 * decomposition and a search-time deduplication of repeated ids are added.
 *****************************************************************************/

/**
 * @ingroup meos_temporal_box_index
 * @brief Insert a temporal value into an in-memory space-partitioning index
 * @details The bounding box is automatically extracted from the temporal value.
 * The temporal type must be compatible with the SPTree's bounding box type:
 * temporal alphas (tbool, ttext) require a timestamptz-span-based SPTree and
 * temporal numbers (tint, tfloat) require a TBox-based SPTree.
 * @param[in] sptree The SPTree previously initialized
 * @param[in] temp The temporal value to be inserted
 * @param[in] id The id of the temporal value being inserted
 */
bool
sptree_insert_temporal(SPTree *sptree, const Temporal *temp, int64 id)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(temp, false);
  if (! ensure_bbox_temporal_compatible(sptree->bboxtype, temp))
    return false;
  /* Use a stack buffer large enough for any MEOS bounding box type */
  bboxunion buf;
  memset(&buf, 0, sizeof(buf));
  temporal_set_bbox(temp, &buf);
  return sptree_insert(sptree, &buf, id);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Search an in-memory space-partitioning index using a temporal value's
 * bounding box, collecting matching ids into a MeosArray
 * @details The bounding box is automatically extracted from the temporal value
 * and used as the search query. The result array is reset before the search.
 * @param[in] sptree The SPTree to query
 * @param[in] op The search operation
 * @param[in] temp The temporal value whose bounding box serves as query
 * @param[out] result Array collecting the matching ids, made by
 * #index_result_create
 * @return Number of matching ids
 * @errval -1
 */
int
sptree_search_temporal(const SPTree *sptree, IndexSearchOp op,
  const Temporal *temp, MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1); VALIDATE_NOT_NULL(temp, -1);
  VALIDATE_NOT_NULL(result, -1);
  if (! ensure_bbox_temporal_compatible(sptree->bboxtype, temp))
  {
    meos_array_reset(result);
    return 0;
  }
  /* Use a stack buffer large enough for any MEOS bounding box type */
  bboxunion buf;
  memset(&buf, 0, sizeof(buf));
  temporal_set_bbox(temp, &buf);
  return sptree_search(sptree, op, &buf, result);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Insert a temporal value into an in-memory space-partitioning index as
 * several tight per-segment bounding boxes sharing the same id (multi-entry)
 * @details The temporal value is decomposed into at most `maxboxes` tight
 * per-segment bounding boxes, all inserted under `id`. This yields a more
 * selective index than #sptree_insert_temporal for wiggly or high-extent
 * temporal values. When `maxboxes <= 1` or the temporal value is an instant,
 * the behaviour is identical to #sptree_insert_temporal. Search results may
 * contain the same id several times; use #sptree_search_temporal_dedup to
 * collapse them.
 * @param[in] sptree The SPTree previously initialized
 * @param[in] temp The temporal value to be inserted
 * @param[in] id The id shared by every box produced for `temp`
 * @param[in] maxboxes Maximum number of bounding boxes produced for `temp`
 * @see sptree_insert_temporal
 */
bool
sptree_insert_temporal_split(SPTree *sptree, const Temporal *temp, int64 id,
  int maxboxes)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(temp, false);
  if (! ensure_bbox_temporal_compatible(sptree->bboxtype, temp))
    return false;
  int count;
  void *boxes = bbox_temporal_split_boxes(sptree->bboxtype, sizeof(bboxunion), temp, maxboxes, &count);
  if (! boxes)
    return true;
  for (int i = 0; i < count; i++)
    sptree_insert(sptree, (char *) boxes + (size_t) i * sptree->boxsize, id);
  pfree(boxes);
  return true;
}

/**
 * @brief Order two indexed ids, in the form @p qsort takes
 */
static int
sptree_id_cmp(const void *a, const void *b)
{
  int64 l = *(const int64 *) a, r = *(const int64 *) b;
  return (l < r) ? -1 : ((l > r) ? 1 : 0);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Search an in-memory space-partitioning index using a temporal value,
 * returning each matching id exactly once
 * @details The index is built with #sptree_insert_temporal_split. The query
 * temporal value is decomposed into the same tight per-segment bounding boxes
 * as #sptree_insert_temporal_split, the existing #sptree_search is run for
 * every query box, and the union of matching ids is deduplicated so that each
 * surviving id appears exactly once. The result array is reset before the
 * search.
 * @param[in] sptree The SPTree to query
 * @param[in] op The search operation
 * @param[in] temp The temporal value whose per-segment bounding boxes serve as
 * queries
 * @param[in] maxboxes Maximum number of query boxes derived from `temp`
 * @param[out] result Array collecting the deduplicated matching ids, made by
 * #index_result_create
 * @return Number of distinct matching ids
 * @errval -1
 * @see sptree_search_temporal
 */
int
sptree_search_temporal_dedup(const SPTree *sptree, IndexSearchOp op,
  const Temporal *temp, int maxboxes, MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1); VALIDATE_NOT_NULL(temp, -1);
  VALIDATE_NOT_NULL(result, -1);
  if (! ensure_index_result(result))
    return -1;

  meos_array_reset(result);
  if (! ensure_bbox_temporal_compatible(sptree->bboxtype, temp))
    return 0;
  /* Every box split off the value carries the SRID, the dimensions and the
   * point cloud schema of the box of the whole value, so the query is checked
   * against the tree once, on that box, and the split boxes are searched by
   * the internal twin */
  bboxunion whole;
  memset(&whole, 0, sizeof(whole));
  temporal_set_bbox(temp, &whole);
  if (! ensure_sptree_op_box(sptree, op, &whole))
    return -1;

  int count;
  void *boxes = bbox_temporal_split_boxes(sptree->bboxtype, sizeof(bboxunion), temp, maxboxes, &count);
  if (! boxes)
    return 0;

  /* Accumulate the raw (possibly duplicated) candidate ids of every query box */
  MeosArray *raw = index_result_create();
  MeosArray *hits = index_result_create();
  for (int i = 0; i < count; i++)
  {
    int nhits = sptree_search_intl(sptree, op,
      (char *) boxes + (size_t) i * sptree->boxsize, hits);
    for (int j = 0; j < nhits; j++)
    {
      int64 id = INDEX_RESULT_ID_N(hits, j);
      meos_array_add_intl(raw, &id);
    }
  }
  pfree(boxes);
  meos_array_destroy(hits);

  /* Collapse duplicates by sorting, so the memory is proportional to the
   * NUMBER of candidate ids rather than to their magnitude */
  int nraw = meos_array_count_intl(raw);
  if (nraw > 0)
  {
    int64 *ids = palloc((size_t) nraw * sizeof(int64));
    for (int i = 0; i < nraw; i++)
      ids[i] = INDEX_RESULT_ID_N(raw, i);
    qsort(ids, (size_t) nraw, sizeof(int64), sptree_id_cmp);
    for (int i = 0; i < nraw; i++)
      if (i == 0 || ids[i] != ids[i - 1])
        meos_array_add_intl(result, &ids[i]);
    pfree(ids);
  }
  meos_array_destroy(raw);
  return meos_array_count_intl(result);
}

/*****************************************************************************
 * Free
 *****************************************************************************/

/**
 * @brief Free a node and its children
 * @details The walk carries its own stack. The depth a node reaches is the
 * order the entries arrived in, so a tree grown from an ordered entry set is a
 * chain of one node per entry, and a walk that recurses once per level ends the
 * process on a tree the library itself builds. The stack holds the children
 * still to visit, whose pointers are read before the node holding them is
 * released.
 */
static void
spnode_free(const SPTree *sptree, SPNode *node)
{
  if (! node)
    return;

  size_t cap = 64, top = 0;
  SPNode **stack = palloc(cap * sizeof(SPNode *));
  stack[top++] = node;
  while (top > 0)
  {
    SPNode *cur = stack[--top];
    if (cur->children)
    {
      for (int i = 0; i < sptree->nchild; i++)
      {
        SPNode *child = cur->children[i];
        if (! child)
          continue;
        if (top == cap)
        {
          cap *= 2;
          stack = repalloc(stack, cap * sizeof(SPNode *));
        }
        stack[top++] = child;
      }
      pfree(cur->children);
    }
    pfree(cur);
  }
  pfree(stack);
  return;
}

/*****************************************************************************
 * What an index holds
 *
 * An SPTree is an opaque handle, so the size and the shape of the tree are
 * reported by the index itself rather than read from its layout, as the RTree
 * reports them.
 *****************************************************************************/

/**
 * @brief Accumulate the entries, the bytes and the depth of a subtree
 * @details Every node of a space-partitioning index holds one entry, its
 * centroid, so the entries are the nodes
 */
static void
spnode_stats(const SPTree *sptree, const SPNode *node, int level, int *entries,
  int64 *bytes, int *height)
{
  if (! node)
    return;

  /* The walk carries its own stack for the reason #spnode_free does: the
   * height of a tree grown from an ordered entry set is the number of entries,
   * and a walk that recurses once per level ends the process on it. */
  typedef struct
  {
    const SPNode *node;
    int level;
  } SPNodeLevel;

  size_t cap = 64, top = 0;
  SPNodeLevel *stack = palloc(cap * sizeof(SPNodeLevel));
  stack[top].node = node;
  stack[top++].level = level;
  while (top > 0)
  {
    SPNodeLevel cur = stack[--top];
    (*entries)++;
    *bytes += (int64) (sizeof(SPNode) + sptree->boxsize);
    if (cur.node->children)
      *bytes += (int64) ((size_t) sptree->nchild * sizeof(SPNode *));
    if (cur.level > *height)
      *height = cur.level;
    for (int i = 0; cur.node->children && i < sptree->nchild; i++)
    {
      const SPNode *child = cur.node->children[i];
      if (! child)
        continue;
      if (top == cap)
      {
        cap *= 2;
        stack = repalloc(stack, cap * sizeof(SPNodeLevel));
      }
      stack[top].node = child;
      stack[top++].level = cur.level + 1;
    }
  }
  pfree(stack);
  return;
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Return the number of entries an SPTree holds
 * @param[in] sptree The SPTree
 * @errval -1
 */
int
sptree_num_entries(const SPTree *sptree)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1);
  int entries = 0, height = 0;
  int64 bytes = 0;
  for (const SPTree *part = sptree; part; part = part->next)
    spnode_stats(part, part->root, 1, &entries, &bytes, &height);
  return entries;
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Return the number of bytes an SPTree holds
 * @details The nodes of the tree and the tree itself, which is what a caller
 * accounting for the memory of an index reports
 * @param[in] sptree The SPTree
 * @errval -1
 */
int64
sptree_mem_size(const SPTree *sptree)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1);
  int entries = 0, height = 0;
  int64 bytes = 0;
  for (const SPTree *part = sptree; part; part = part->next)
  {
    bytes += (int64) sizeof(SPTree);
    spnode_stats(part, part->root, 1, &entries, &bytes, &height);
  }
  return bytes;
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Return the number of levels an SPTree holds
 * @details An empty tree has no levels and a tree of one entry has one
 * @param[in] sptree The SPTree
 * @errval -1
 */
int
sptree_height(const SPTree *sptree)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1);
  int result = 0;
  for (const SPTree *part = sptree; part; part = part->next)
  {
    int entries = 0, height = 0;
    int64 bytes = 0;
    spnode_stats(part, part->root, 1, &entries, &bytes, &height);
    if (height > result)
      result = height;
  }
  return result;
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Free an in-memory space-partitioning index
 * @param[in] sptree The SPTree to free @freed
 */
void
sptree_free(SPTree *sptree)
{
  while (sptree)
  {
    SPTree *next = sptree->next;
    spnode_free(sptree, sptree->root);
    pfree(sptree);
    sptree = next;
  }
  return;
}

/*****************************************************************************
 * Nearest-neighbour (kNN) cursor
 *
 * An incremental best-first traversal (Hjaltason and Samet) that yields the
 * stored ids in order of increasing distance to a query bounding box. A binary
 * min-heap holds two kinds of entries: tree nodes still to be expanded, keyed
 * by the distance from the query to the node's region, and stored ids ready to
 * be emitted, keyed by the distance from the query to the box stored at the
 * node. Because a node's region contains every box in its subtree, the region
 * distance is a lower bound on those box distances, so when an id reaches the
 * top of the heap nothing unexpanded is closer and ids pop in exact distance
 * order. The caller controls how many are consumed (e.g. to honour a `LIMIT
 * k`), so the traversal never materialises more of the tree than required. The
 * distance is the same one the SP-GiST operator class uses for its priority
 * queue: the region distance through #distance_span_nodespan,
 * #distance_tbox_nodebox and #distance_stbox_nodebox, and the distance to a
 * stored box through the same routines on the degenerate region equal to that
 * box.
 *****************************************************************************/

/**
 * @brief Return the distance from a query box to an inner node region of the
 * SPTree's box type
 * @param[in] sptree The SPTree providing the box type
 * @param[in] query The query bounding box
 * @param[in] nodebox The inner node region
 */
static double
sptree_nodebox_distance(const SPTree *sptree, const void *query,
  const void *nodebox)
{
  if (sptree->bboxtype == T_TBOX)
    return distance_tbox_nodebox((const TBox *) query,
      (const TboxNode *) nodebox);
  if (sptree->bboxtype == T_STBOX)
    return distance_stbox_nodebox((const STBox *) query,
      (const STboxNode *) nodebox);
#if POINTCLOUD
  if (sptree->bboxtype == T_TPCBOX)
    /* The boxes are stored internally as STBox (see tpcbox_project) */
    return distance_stbox_nodebox((const STBox *) query,
      (const STboxNode *) nodebox);
#endif
  /* Span types */
  return distance_span_nodespan((const Span *) query,
    (const SpanNode *) nodebox);
}

/**
 * @brief Fill @p nodebox with the degenerate node region equal to a single box
 * @details Every inner node region (SpanNode, TboxNode, STboxNode) is a pair of
 * boxes `{left, right}`; the region reduces to the single box @p box when both
 * halves equal it, so #sptree_nodebox_distance then returns the distance to
 * @p box exactly.
 * @param[in] sptree The SPTree providing the box size
 * @param[in] box The bounding box
 * @param[out] nodebox The degenerate node region
 */
static void
sptree_box_nodebox(const SPTree *sptree, const void *box, void *nodebox)
{
  memcpy(nodebox, box, sptree->boxsize);
  memcpy((char *) nodebox + sptree->boxsize, box, sptree->boxsize);
  return;
}

/**
 * @brief A single entry of the kNN cursor's priority queue
 * @details An entry is either a stored id ready to be emitted (@p is_emit true,
 * @p id set) or a tree node still to be expanded (@p is_emit false, @p node,
 * @p region and @p level set), keyed by @p dist.
 */
typedef struct SPNNEntry
{
  double dist;                 /**< Distance from the query to the entry */
  bool is_emit;                /**< True for an emittable id, false for a node */
  int64 id;                    /**< Stored id (when @p is_emit) */
  const SPNode *node;          /**< Tree node to expand (when not @p is_emit) */
  const SPTree *part;          /**< Tree holding @p node */
  int level;                   /**< Depth of @p node (drives the k-d dimension) */
  char region[SPTREE_NODEBOX_MAXSIZE];  /**< Region covered by @p node */
} SPNNEntry;

/**
 * @brief Incremental nearest-neighbour cursor over an SPTree
 */
struct SPNNCursor
{
  const SPTree *sptree;   /**< Indexed SPTree (borrowed, not owned) */
  void *query;            /**< Private copy of the query bounding box */
  SPNNEntry *heap;        /**< Binary min-heap keyed by distance */
  int count;              /**< Number of entries currently in the heap */
  int capacity;           /**< Allocated capacity of the heap array */
};

/**
 * @brief Push an entry onto the cursor's min-heap, growing it if needed
 */
static void
spnn_heap_push(SPNNCursor *cursor, const SPNNEntry *entry)
{
  if (cursor->count == cursor->capacity)
  {
    cursor->capacity *= 2;
    cursor->heap = repalloc(cursor->heap,
      (size_t) cursor->capacity * sizeof(SPNNEntry));
  }
  int i = cursor->count++;
  cursor->heap[i] = *entry;
  /* Sift up while the child is closer than its parent */
  while (i > 0)
  {
    int parent = (i - 1) / 2;
    if (cursor->heap[parent].dist <= cursor->heap[i].dist)
      break;
    SPNNEntry tmp = cursor->heap[parent];
    cursor->heap[parent] = cursor->heap[i];
    cursor->heap[i] = tmp;
    i = parent;
  }
  return;
}

/**
 * @brief Pop and return the minimum-distance entry of the cursor's heap
 * @pre `cursor->count > 0`
 */
static SPNNEntry
spnn_heap_pop(SPNNCursor *cursor)
{
  assert(cursor->count > 0);
  SPNNEntry top = cursor->heap[0];
  cursor->heap[0] = cursor->heap[--cursor->count];
  /* Sift down towards the closer child */
  int i = 0;
  while (true)
  {
    int left = 2 * i + 1, right = 2 * i + 2, smallest = i;
    if (left < cursor->count &&
        cursor->heap[left].dist < cursor->heap[smallest].dist)
      smallest = left;
    if (right < cursor->count &&
        cursor->heap[right].dist < cursor->heap[smallest].dist)
      smallest = right;
    if (smallest == i)
      break;
    SPNNEntry tmp = cursor->heap[i];
    cursor->heap[i] = cursor->heap[smallest];
    cursor->heap[smallest] = tmp;
    i = smallest;
  }
  return top;
}

/**
 * @ingroup meos_internal_box_index
 * @brief Open a nearest-neighbour cursor that yields the ids stored in an
 * SPTree in order of increasing distance to a query bounding box
 * @details The cursor performs an incremental best-first traversal: repeated
 * calls to #sptree_nn_cursor_next return the indexed ids from nearest to
 * farthest. The caller stops consuming when it has enough neighbours (e.g.
 * after `k` results), so no more of the tree is visited than required. The
 * query box is copied into the cursor, so the caller may free or reuse it
 * immediately. Close the cursor with #sptree_nn_cursor_close.
 *
 * As for #sptree_search, the query box is validated here, at the entry point,
 * so that every distance the traversal computes can assume it.
 * @param[in] sptree The SPTree to query, which the cursor reads until it is
 * closed @borrowed
 * @param[in] query The query bounding box of type @p sptree->bboxtype, of the
 * SRID of every box of the index carrying a spatial axis
 * @return A cursor to be freed with #sptree_nn_cursor_close
 * @errval NULL
 */
SPNNCursor *
sptree_nn_cursor_open(const SPTree *sptree, const void *query)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, NULL); VALIDATE_NOT_NULL(query, NULL);
  /* The distance raises an error on a pair of boxes by their structures
   * alone. Where it raises on the boxes of a tree, a box stored in it is
   * measured, which raises the error a scan of the boxes raises */
  for (const SPTree *part = sptree; part; part = part->next)
    if (part->root &&
        ! index_distance_is_valid(sptree->bboxtype, &part->structure, query))
    {
      (void) index_distance_apply(sptree->bboxtype, &part->structure, query);
      return NULL;
    }

  SPNNCursor *cursor = palloc0(sizeof(SPNNCursor));
  cursor->sptree = sptree;
  cursor->query = palloc(sptree->boxsize);
  /* Project the query box into the internal box type (TPCBox: STBox) */
  if (sptree->project)
    sptree->project(query, cursor->query);
  else
    memcpy(cursor->query, query, sptree->boxsize);
  cursor->capacity = 64;
  cursor->heap = palloc((size_t) cursor->capacity * sizeof(SPNNEntry));
  cursor->count = 0;
  /* Seed the heap with the root node of every tree, each covering the
   * infinite region: the distance of a region depends on the box type alone,
   * so one heap orders the entries of every tree */
  for (const SPTree *part = sptree; part; part = part->next)
    if (part->root)
    {
      SPNNEntry entry;
      memset(&entry, 0, sizeof(entry));
      entry.is_emit = false;
      entry.node = part->root;
      entry.part = part;
      entry.level = 0;
      part->nodebox_init(entry.region, part->root->centroid, part);
      entry.dist = sptree_nodebox_distance(part, cursor->query, entry.region);
      spnn_heap_push(cursor, &entry);
    }
  return cursor;
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Advance a nearest-neighbour cursor to the next closest id
 * @details Returns the next id in order of increasing distance to the query
 * box. When @p id_out or @p dist_out is not @p NULL it receives the id and its
 * distance.
 * @param[in] cursor The cursor previously opened with #sptree_nn_cursor_open
 * @param[out] id_out Receives the id of the next neighbour @nullable
 * @param[out] dist_out Receives the distance of the next neighbour @nullable
 * @return @p true if a neighbour was produced, @p false once exhausted or on
 * error
 */
bool
sptree_nn_cursor_next(SPNNCursor *cursor, int64 *id_out, double *dist_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(cursor, false);

  while (cursor->count > 0)
  {
    SPNNEntry entry = spnn_heap_pop(cursor);
    const SPTree *sptree = entry.part;
    if (entry.is_emit)
    {
      /* A stored id reached the top of the heap: nothing unexpanded is closer */
      if (id_out)
        *id_out = entry.id;
      if (dist_out)
        *dist_out = entry.dist;
      return true;
    }
    /* Expand the node: emit its stored box and push its children */
    const SPNode *node = entry.node;
    SPNNEntry emit;
    memset(&emit, 0, sizeof(emit));
    emit.is_emit = true;
    emit.id = node->id;
    char centroidbox[SPTREE_NODEBOX_MAXSIZE];
    sptree_box_nodebox(sptree, node->centroid, centroidbox);
    emit.dist = sptree_nodebox_distance(sptree, cursor->query, centroidbox);
    spnn_heap_push(cursor, &emit);
    for (int quadrant = 0; node->children && quadrant < sptree->nchild;
      quadrant++)
    {
      const SPNode *child = node->children[quadrant];
      if (! child)
        continue;
      SPNNEntry childentry;
      memset(&childentry, 0, sizeof(childentry));
      childentry.is_emit = false;
      childentry.node = child;
      childentry.part = sptree;
      childentry.level = entry.level + 1;
      if (sptree->kind == SPTREE_QUADTREE)
        sptree->quadtree_next(entry.region, node->centroid, (uint8) quadrant,
          childentry.region);
      else
        sptree->kdtree_next(entry.region, node->centroid, (uint8) quadrant,
          entry.level, childentry.region);
      childentry.dist = sptree_nodebox_distance(sptree, cursor->query,
        childentry.region);
      spnn_heap_push(cursor, &childentry);
    }
  }
  return false;
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Close a nearest-neighbour cursor and free its resources
 * @param[in] cursor The cursor to close; @p NULL is ignored @nullable @freed
 */
void
sptree_nn_cursor_close(SPNNCursor *cursor)
{
  if (! cursor)
    return;
  pfree(cursor->heap);
  pfree(cursor->query);
  pfree(cursor);
  return;
}

/*****************************************************************************
 * Typed entry points
 *****************************************************************************/

/* GENERATED-INDEXTYPED-BEGIN sptree — tools/codegen/inherited/generate.py from templates/indextree_typed.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/indextrees.yaml and re-run. */
/**
 * @ingroup meos_temporal_box_index
 * @brief Insert a span into a space-partitioning index
 * @details The box is copied into the index, which answers @p id for it in
 * its searches
 * @param[in] sptree Space-partitioning index of spans
 * @param[in] bbox Box to insert
 * @param[in] id Identifier of the box
 * @return True on success
 * @errval false
 */
bool
sptree_insert_span(SPTree *sptree, const Span *bbox, int64 id)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(bbox, sptree->bboxtype))
    return false;
  return sptree_insert(sptree, (void *) bbox, id);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Build a space-partitioning index from all of its spans at once
 * @details The index ends up holding exactly the boxes given, as
 * #sptree_load states
 * @param[in] sptree Space-partitioning index of spans
 * @param[in] boxes Array of @p count boxes
 * @param[in] ids Identifier of each box
 * @param[in] count Number of elements in the arrays
 * @return True on success
 * @errval false
 */
bool
sptree_load_span(SPTree *sptree, const Span *boxes, const int64 *ids,
  int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(boxes, false);
  VALIDATE_NOT_NULL(ids, false);
  if (! ensure_index_spans_type(sptree->bboxtype, boxes, count))
    return false;
  return sptree_load(sptree, boxes, ids, count);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Search a space-partitioning index with a span, collecting the identifiers of the
 * matching boxes into a MeosArray
 * @details The result array is reset before the search, so one array serves
 * several searches, as #sptree_search states
 * @param[in] sptree Space-partitioning index of spans
 * @param[in] op Search operation
 * @param[in] query Query box
 * @param[out] result Array collecting the matching identifiers, made by
 * #index_result_create
 * @return Number of matching identifiers
 * @errval -1
 */
int
sptree_search_span(const SPTree *sptree, IndexSearchOp op,
  const Span *query, MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1); VALIDATE_NOT_NULL(query, -1);
  if (! ensure_span_isof_type(query, sptree->bboxtype))
    return -1;
  return sptree_search(sptree, op, query, result);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Open a nearest-neighbour scan of a space-partitioning index from a span
 * @details The scan answers the boxes of the index by increasing distance to
 * the query, as #sptree_nn_cursor_open states
 * @param[in] sptree Space-partitioning index of spans, which
 * the cursor reads until it is closed @borrowed
 * @param[in] query Query box
 * @return Cursor of the scan
 * @errval NULL
 */
SPNNCursor *
sptree_nn_cursor_open_span(const SPTree *sptree, const Span *query)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, NULL); VALIDATE_NOT_NULL(query, NULL);
  if (! ensure_span_isof_type(query, sptree->bboxtype))
    return NULL;
  return sptree_nn_cursor_open(sptree, query);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Insert a temporal box into a space-partitioning index
 * @details The box is copied into the index, which answers @p id for it in
 * its searches
 * @param[in] sptree Space-partitioning index of temporal boxes
 * @param[in] bbox Box to insert
 * @param[in] id Identifier of the box
 * @return True on success
 * @errval false
 */
bool
sptree_insert_tbox(SPTree *sptree, const TBox *bbox, int64 id)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TBOX))
    return false;
  return sptree_insert(sptree, (void *) bbox, id);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Build a space-partitioning index from all of its temporal boxes at once
 * @details The index ends up holding exactly the boxes given, as
 * #sptree_load states
 * @param[in] sptree Space-partitioning index of temporal boxes
 * @param[in] boxes Array of @p count boxes
 * @param[in] ids Identifier of each box
 * @param[in] count Number of elements in the arrays
 * @return True on success
 * @errval false
 */
bool
sptree_load_tbox(SPTree *sptree, const TBox *boxes, const int64 *ids,
  int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(boxes, false);
  VALIDATE_NOT_NULL(ids, false);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TBOX))
    return false;
  return sptree_load(sptree, boxes, ids, count);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Search a space-partitioning index with a temporal box, collecting the identifiers of the
 * matching boxes into a MeosArray
 * @details The result array is reset before the search, so one array serves
 * several searches, as #sptree_search states
 * @param[in] sptree Space-partitioning index of temporal boxes
 * @param[in] op Search operation
 * @param[in] query Query box
 * @param[out] result Array collecting the matching identifiers, made by
 * #index_result_create
 * @return Number of matching identifiers
 * @errval -1
 */
int
sptree_search_tbox(const SPTree *sptree, IndexSearchOp op,
  const TBox *query, MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1); VALIDATE_NOT_NULL(query, -1);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TBOX))
    return -1;
  return sptree_search(sptree, op, query, result);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Open a nearest-neighbour scan of a space-partitioning index from a temporal box
 * @details The scan answers the boxes of the index by increasing distance to
 * the query, as #sptree_nn_cursor_open states
 * @param[in] sptree Space-partitioning index of temporal boxes, which
 * the cursor reads until it is closed @borrowed
 * @param[in] query Query box
 * @return Cursor of the scan
 * @errval NULL
 */
SPNNCursor *
sptree_nn_cursor_open_tbox(const SPTree *sptree, const TBox *query)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, NULL); VALIDATE_NOT_NULL(query, NULL);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TBOX))
    return NULL;
  return sptree_nn_cursor_open(sptree, query);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Insert a spatiotemporal box into a space-partitioning index
 * @details The box is copied into the index, which answers @p id for it in
 * its searches
 * @param[in] sptree Space-partitioning index of spatiotemporal boxes
 * @param[in] bbox Box to insert
 * @param[in] id Identifier of the box
 * @return True on success
 * @errval false
 */
bool
sptree_insert_stbox(SPTree *sptree, const STBox *bbox, int64 id)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_STBOX))
    return false;
  return sptree_insert(sptree, (void *) bbox, id);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Build a space-partitioning index from all of its spatiotemporal boxes at once
 * @details The index ends up holding exactly the boxes given, as
 * #sptree_load states
 * @param[in] sptree Space-partitioning index of spatiotemporal boxes
 * @param[in] boxes Array of @p count boxes
 * @param[in] ids Identifier of each box
 * @param[in] count Number of elements in the arrays
 * @return True on success
 * @errval false
 */
bool
sptree_load_stbox(SPTree *sptree, const STBox *boxes, const int64 *ids,
  int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(boxes, false);
  VALIDATE_NOT_NULL(ids, false);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_STBOX))
    return false;
  return sptree_load(sptree, boxes, ids, count);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Search a space-partitioning index with a spatiotemporal box, collecting the identifiers of the
 * matching boxes into a MeosArray
 * @details The result array is reset before the search, so one array serves
 * several searches, as #sptree_search states
 * @param[in] sptree Space-partitioning index of spatiotemporal boxes
 * @param[in] op Search operation
 * @param[in] query Query box
 * @param[out] result Array collecting the matching identifiers, made by
 * #index_result_create
 * @return Number of matching identifiers
 * @errval -1
 */
int
sptree_search_stbox(const SPTree *sptree, IndexSearchOp op,
  const STBox *query, MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1); VALIDATE_NOT_NULL(query, -1);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_STBOX))
    return -1;
  return sptree_search(sptree, op, query, result);
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Open a nearest-neighbour scan of a space-partitioning index from a spatiotemporal box
 * @details The scan answers the boxes of the index by increasing distance to
 * the query, as #sptree_nn_cursor_open states
 * @param[in] sptree Space-partitioning index of spatiotemporal boxes, which
 * the cursor reads until it is closed @borrowed
 * @param[in] query Query box
 * @return Cursor of the scan
 * @errval NULL
 */
SPNNCursor *
sptree_nn_cursor_open_stbox(const SPTree *sptree, const STBox *query)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, NULL); VALIDATE_NOT_NULL(query, NULL);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_STBOX))
    return NULL;
  return sptree_nn_cursor_open(sptree, query);
}

#if POINTCLOUD
/**
 * @ingroup meos_pointcloud_box
 * @brief Insert a point cloud box into a space-partitioning index
 * @details The box is copied into the index, which answers @p id for it in
 * its searches
 * @param[in] sptree Space-partitioning index of point cloud boxes
 * @param[in] bbox Box to insert
 * @param[in] id Identifier of the box
 * @return True on success
 * @errval false
 */
bool
sptree_insert_tpcbox(SPTree *sptree, const TPCBox *bbox, int64 id)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TPCBOX))
    return false;
  return sptree_insert(sptree, (void *) bbox, id);
}

/**
 * @ingroup meos_pointcloud_box
 * @brief Build a space-partitioning index from all of its point cloud boxes at once
 * @details The index ends up holding exactly the boxes given, as
 * #sptree_load states
 * @param[in] sptree Space-partitioning index of point cloud boxes
 * @param[in] boxes Array of @p count boxes
 * @param[in] ids Identifier of each box
 * @param[in] count Number of elements in the arrays
 * @return True on success
 * @errval false
 */
bool
sptree_load_tpcbox(SPTree *sptree, const TPCBox *boxes, const int64 *ids,
  int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, false); VALIDATE_NOT_NULL(boxes, false);
  VALIDATE_NOT_NULL(ids, false);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TPCBOX))
    return false;
  return sptree_load(sptree, boxes, ids, count);
}

/**
 * @ingroup meos_pointcloud_box
 * @brief Search a space-partitioning index with a point cloud box, collecting the identifiers of the
 * matching boxes into a MeosArray
 * @details The result array is reset before the search, so one array serves
 * several searches, as #sptree_search states
 * @param[in] sptree Space-partitioning index of point cloud boxes
 * @param[in] op Search operation
 * @param[in] query Query box
 * @param[out] result Array collecting the matching identifiers, made by
 * #index_result_create
 * @return Number of matching identifiers
 * @errval -1
 */
int
sptree_search_tpcbox(const SPTree *sptree, IndexSearchOp op,
  const TPCBox *query, MeosArray *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, -1); VALIDATE_NOT_NULL(query, -1);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TPCBOX))
    return -1;
  return sptree_search(sptree, op, query, result);
}

/**
 * @ingroup meos_pointcloud_box
 * @brief Open a nearest-neighbour scan of a space-partitioning index from a point cloud box
 * @details The scan answers the boxes of the index by increasing distance to
 * the query, as #sptree_nn_cursor_open states
 * @param[in] sptree Space-partitioning index of point cloud boxes, which
 * the cursor reads until it is closed @borrowed
 * @param[in] query Query box
 * @return Cursor of the scan
 * @errval NULL
 */
SPNNCursor *
sptree_nn_cursor_open_tpcbox(const SPTree *sptree, const TPCBox *query)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(sptree, NULL); VALIDATE_NOT_NULL(query, NULL);
  if (! ensure_same_index_bboxtype(sptree->bboxtype, T_TPCBOX))
    return NULL;
  return sptree_nn_cursor_open(sptree, query);
}
#endif /* POINTCLOUD */
/* GENERATED-INDEXTYPED-END sptree */

/*****************************************************************************/

/**
 * @brief Global constant array of the names of the kinds of an in-memory
 * space-partitioning index, corresponding to the enumeration SPTreeKind
 * defined in file `meos.h`
 */
static const char *MEOS_SPTREEKIND_NAMES[] =
{
  [SPTREE_QUADTREE] = "quadtree",
  [SPTREE_KDTREE] = "kdtree"
};

/**
 * @ingroup meos_temporal_box_index
 * @brief Return the name of the kind of an in-memory space-partitioning
 * index: `quadtree` or `kdtree`
 * @param[in] kind Kind of the index
 * @note This is the counterpart of #sptreekind_from_string()
 * @errval NULL
 */
const char *
sptreekind_name(SPTreeKind kind)
{
  const int n = (int) (sizeof(MEOS_SPTREEKIND_NAMES) / sizeof(char *));
  if ((int) kind < 0 || (int) kind >= n)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Unknown kind of space-partitioning index: %d", (int) kind);
    return NULL;
  }
  return MEOS_SPTREEKIND_NAMES[kind];
}

/**
 * @ingroup meos_temporal_box_index
 * @brief Return the kind of an in-memory space-partitioning index
 * corresponding to its name
 * @details The name is read without regard to case
 * @param[in] str Name of the kind: `quadtree` or `kdtree`
 * @note This is the parser counterpart of #sptreekind_name()
 * @errval -1
 */
SPTreeKind
sptreekind_from_string(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, (SPTreeKind) -1);

  const int n = (int) (sizeof(MEOS_SPTREEKIND_NAMES) / sizeof(char *));
  for (int i = 0; i < n; i++)
  {
    if (pg_strcasecmp(str, MEOS_SPTREEKIND_NAMES[i]) == 0)
      return (SPTreeKind) i;
  }
  /* Error */
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Unknown kind of space-partitioning index: %s", str);
  return (SPTreeKind) -1;
}

/*****************************************************************************/
