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
 * @brief SP-GiST implementation of 8-dimensional quad-tree over temporal
 * spatial values
 * @details  This module provides SP-GiST implementation for boxes using an
 * oct-tree analogy in 8-dimensional space. SP-GiST does not allow indexing of
 * overlapping objects. We are making 4D objects never-overlapping in
 * 8D space.  This technique has some benefits compared to traditional
 * R-Tree which is implemented as GiST. The performance tests reveal
 * that this technique especially beneficial with too much overlapping
 * objects, so called "spaghetti data".
 *
 * Unlike the original oct-tree, we are splitting the tree into 256
 * quadrants in 8D space.  It is easier to imagine it as splitting space
 * four times into four:
 * @code
 * |      |                        |      |
 * |      |                        |      |
 * | -----+-----                   | -----+-----
 * |      |                        |      |
 * |      |                        |      |
 * -------------+------------- -+- -------------+-------------
 * |                               |
 * |                               |
 * |                               |
 * |                               |
 * |                               |
 * FRONT                           BACK
 * @endcode
 * We are using STBox data type as the prefix, but we are treating them
 * as points in 8-dimensional space, because 4D boxes are not enough
 * to represent the quadrant boundaries in 8D space.  They however are
 * sufficient to point out the additional boundaries of the next
 * quadrant.
 *
 * We are using traversal values provided by SP-GiST to calculate and
 * to store the bounds of the quadrants, while traversing into the tree.
 * Traversal value has all the boundaries in the 8D space, and is is
 * capable of transferring the required boundaries to the following
 * traversal values.  In conclusion, three things are necessary
 * to calculate the next traversal value:
 *
 * 1. the traversal value of the parent
 * 2. the quadrant of the current node
 * 3. the prefix of the current node
 *
 * If we visualize them on our simplified drawing (see the drawing above);
 * transferred boundaries of (1) would be the outer axis, relevant part
 * of (2) would be the up range_y part of the other axis, and (3) would be
 * the inner axis.
 *
 * For example, consider the case of overlapping.  When recursion
 * descends deeper and deeper down the tree, all quadrants in
 * the current node will be checked for overlapping.  The boundaries
 * will be re-calculated for all quadrants.  Overlap check answers
 * the question: can any box from this quadrant overlap with the given
 * box?  If yes, then this quadrant will be walked.  If no, then this
 * quadrant will be skipped.
 *
 * This method provides restrictions for minimum and maximum values of
 * every dimension of every corner of the box on every level of the tree
 * except the root.  For the root node, we are setting the boundaries
 * that we don't yet have as infinity.
 */

/* C */
#include <assert.h>
#include <float.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/float.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/stratnum.h"
#include "temporal/temporal.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"   /* prime_vertical_radius */
#include "geo/stbox.h"
#include "geo/stbox_index.h"
#include "temporal/tcellindex.h"
#if POINTCLOUD
  #include <meos_pointcloud.h>             /* TPCBox, DatumGetTpcboxP */
  #include "pointcloud/tpcbox.h"
  #include "pointcloud/tpc_boxops.h"       /* tpcbox_set_stbox */
#endif

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @brief Copy an @p STboxNode
 */
STboxNode *
stboxnode_copy(const STboxNode *box)
{
  STboxNode *result = palloc(sizeof(STboxNode));
  memcpy(result, box, sizeof(STboxNode));
  return result;
}

/**
 * @brief Return the number of dimensions a spatiotemporal box is partitioned
 * on: the bounds of the axes the box carries
 * @details Four for X (xmin, xmax, ymin, ymax), two more for Z and two for T.
 * An index over boxes lacking an axis never splits on it: a quad-tree node has
 * one child per combination of the bounds present, and a k-d tree cycles over
 * those bounds only. The axes of a node are those of its centroid.
 * @param[in] flags Flags of the box
 */
int
stbox_index_dims(int16 flags)
{
  return (MEOS_FLAGS_GET_X(flags) ? 4 : 0) + (MEOS_FLAGS_GET_Z(flags) ? 2 : 0) +
    (MEOS_FLAGS_GET_T(flags) ? 2 : 0);
}

/**
 * @brief Return the bound a k-d tree level of spatiotemporal boxes splits on
 * @details The levels cycle over the bounds of the axes the box carries in the
 * order xmin, xmax, ymin, ymax, zmin, zmax, lower and upper period bound
 * @param[in] flags Flags of the centroid of the level
 * @param[in] level Level
 */
STboxDim
stbox_kd_dim(int16 flags, int level)
{
  STboxDim dims[8];
  int n = 0;
  if (MEOS_FLAGS_GET_X(flags))
  {
    dims[n++] = STBOX_XMIN; dims[n++] = STBOX_XMAX;
    dims[n++] = STBOX_YMIN; dims[n++] = STBOX_YMAX;
  }
  if (MEOS_FLAGS_GET_Z(flags))
  {
    dims[n++] = STBOX_ZMIN; dims[n++] = STBOX_ZMAX;
  }
  if (MEOS_FLAGS_GET_T(flags))
  {
    dims[n++] = STBOX_TMIN; dims[n++] = STBOX_TMAX;
  }
  assert(n > 0);
  return dims[level % n];
}

/**
 * @brief Return the quadrant bit carrying a bound of a spatiotemporal box
 * @details The bounds present are packed from the lowest bit: the upper and
 * lower period bound, then xmax, xmin, ymax, ymin, then zmax, zmin. A box
 * carrying X and T, or X, Z and T, keeps the numbering of the full layout
 * @param[in] flags Flags of the centroid
 * @param[in] dim Bound
 */
int
stbox_quadrant_bit(int16 flags, STboxDim dim)
{
  int base = 0;
  if (MEOS_FLAGS_GET_T(flags))
  {
    if (dim == STBOX_TMAX)
      return 0;
    if (dim == STBOX_TMIN)
      return 1;
    base = 2;
  }
  if (MEOS_FLAGS_GET_X(flags))
  {
    switch (dim)
    {
      case STBOX_XMAX: return base;
      case STBOX_XMIN: return base + 1;
      case STBOX_YMAX: return base + 2;
      case STBOX_YMIN: return base + 3;
      default: break;
    }
    base += 4;
  }
  assert(MEOS_FLAGS_GET_Z(flags) && (dim == STBOX_ZMAX || dim == STBOX_ZMIN));
  return (dim == STBOX_ZMAX) ? base : base + 1;
}

/**
 * @brief Calculate the quadrant
 * @details One bit per bound of the axes the centroid carries, set where the
 * box is above the centroid on that bound, packed as #stbox_quadrant_bit
 * states: 16 quadrants for X, 4 for T, 64 for X and T, 256 for X, Z and T
 */
uint8
getQuadrant8D(const STBox *centroid, const STBox *inBox)
{
  uint8 quadrant = 0;
  int16 flags = centroid->flags;
  int b = 0;
  if (MEOS_FLAGS_GET_T(flags))
  {
    if (datum_gt(inBox->period.upper, centroid->period.upper, T_TIMESTAMPTZ))
      quadrant |= 0x01;
    if (datum_gt(inBox->period.lower, centroid->period.lower, T_TIMESTAMPTZ))
      quadrant |= 0x02;
    b = 2;
  }
  if (MEOS_FLAGS_GET_X(flags))
  {
    if (inBox->xmax > centroid->xmax)
      quadrant |= (uint8) (1 << b);
    if (inBox->xmin > centroid->xmin)
      quadrant |= (uint8) (1 << (b + 1));
    if (inBox->ymax > centroid->ymax)
      quadrant |= (uint8) (1 << (b + 2));
    if (inBox->ymin > centroid->ymin)
      quadrant |= (uint8) (1 << (b + 3));
    b += 4;
  }
  if (MEOS_FLAGS_GET_Z(flags))
  {
    if (inBox->zmax > centroid->zmax)
      quadrant |= (uint8) (1 << b);
    if (inBox->zmin > centroid->zmin)
      quadrant |= (uint8) (1 << (b + 1));
  }
  return quadrant;
}

/**
 * @brief Initialize the traversal value
 * @details In the beginning, we don't have any restrictions.  We have to
 * initialize the struct to cover the whole 8D space.
 */
void
stboxnode_init(const STBox *centroid, STboxNode *nodebox)
{
  memset(nodebox, 0, sizeof(STboxNode));
  double infinity = get_float8_infinity();

  nodebox->left.xmin = nodebox->right.xmin = -infinity;
  nodebox->left.xmax = nodebox->right.xmax = infinity;

  nodebox->left.ymin = nodebox->right.ymin = -infinity;
  nodebox->left.ymax = nodebox->right.ymax = infinity;

  nodebox->left.zmin = nodebox->right.zmin = -infinity;
  nodebox->left.zmax = nodebox->right.zmax = infinity;

  nodebox->left.period.lower = nodebox->right.period.lower =
    TimestampTzGetDatum(DT_NOBEGIN);
  nodebox->left.period.upper = nodebox->right.period.upper =
    TimestampTzGetDatum(DT_NOEND);
  nodebox->left.period.spantype = nodebox->right.period.spantype =
    centroid->period.spantype;
  nodebox->left.period.basetype = nodebox->right.period.basetype =
    centroid->period.basetype;

  nodebox->left.srid = nodebox->right.srid = centroid->srid;
  nodebox->left.flags = nodebox->right.flags = centroid->flags;

  return;
}

/**
 * @brief Calculate the next traversal value for an oct-tree
 * @details All centroids are bounded by STboxNode, but SP-GiST only keeps
 * boxes. When we are traversing the tree, we must calculate STboxNode,
 * using centroid and quadrant.
 */
void
stboxnode_quadtree_next(const STboxNode *nodebox, const STBox *centroid,
  uint8 quadrant, STboxNode *next_nodebox)
{
  memcpy(next_nodebox, nodebox, sizeof(STboxNode));
  int16 flags = centroid->flags;
  int b = 0;
  if (MEOS_FLAGS_GET_T(flags))
  {
    if (quadrant & 0x01)
      next_nodebox->right.period.lower = centroid->period.upper;
    else
      next_nodebox->right.period.upper = centroid->period.upper;
    if (quadrant & 0x02)
      next_nodebox->left.period.lower = centroid->period.lower;
    else
      next_nodebox->left.period.upper = centroid->period.lower;
    b = 2;
  }
  if (MEOS_FLAGS_GET_X(flags))
  {
    if (quadrant & (1 << b))
      next_nodebox->right.xmin = centroid->xmax;
    else
      next_nodebox->right.xmax = centroid->xmax;
    if (quadrant & (1 << (b + 1)))
      next_nodebox->left.xmin = centroid->xmin;
    else
      next_nodebox->left.xmax = centroid->xmin;
    if (quadrant & (1 << (b + 2)))
      next_nodebox->right.ymin = centroid->ymax;
    else
      next_nodebox->right.ymax = centroid->ymax;
    if (quadrant & (1 << (b + 3)))
      next_nodebox->left.ymin = centroid->ymin;
    else
      next_nodebox->left.ymax = centroid->ymin;
    b += 4;
  }
  if (MEOS_FLAGS_GET_Z(flags))
  {
    if (quadrant & (1 << b))
      next_nodebox->right.zmin = centroid->zmax;
    else
      next_nodebox->right.zmax = centroid->zmax;
    if (quadrant & (1 << (b + 1)))
      next_nodebox->left.zmin = centroid->zmin;
    else
      next_nodebox->left.zmax = centroid->zmin;
  }
  return;
}

/**
 * @brief Compute the next traversal value for a k-d tree given the bounding box
 * and the centroid of the current node, and the level
 */
void
stboxnode_kdtree_next(const STboxNode *nodebox, const STBox *centroid,
  uint8 node, int level, STboxNode *next_nodebox)
{
  memcpy(next_nodebox, nodebox, sizeof(STboxNode));
  /* Node 0 holds the boxes below the centroid on the bound of the level, node
   * 1 those above it */
  switch (stbox_kd_dim(centroid->flags, level))
  {
    case STBOX_XMIN:
      if (node == 0)
        next_nodebox->right.xmin = centroid->xmin;
      else
        next_nodebox->left.xmin = centroid->xmin;
      break;
    case STBOX_XMAX:
      if (node == 0)
        next_nodebox->right.xmax = centroid->xmax;
      else
        next_nodebox->left.xmax = centroid->xmax;
      break;
    case STBOX_YMIN:
      if (node == 0)
        next_nodebox->right.ymin = centroid->ymin;
      else
        next_nodebox->left.ymin = centroid->ymin;
      break;
    case STBOX_YMAX:
      if (node == 0)
        next_nodebox->right.ymax = centroid->ymax;
      else
        next_nodebox->left.ymax = centroid->ymax;
      break;
    case STBOX_ZMIN:
      if (node == 0)
        next_nodebox->right.zmin = centroid->zmin;
      else
        next_nodebox->left.zmin = centroid->zmin;
      break;
    case STBOX_ZMAX:
      if (node == 0)
        next_nodebox->right.zmax = centroid->zmax;
      else
        next_nodebox->left.zmax = centroid->zmax;
      break;
    case STBOX_TMIN:
      if (node == 0)
        next_nodebox->right.period.lower = centroid->period.lower;
      else
        next_nodebox->left.period.lower = centroid->period.lower;
      break;
    case STBOX_TMAX:
      if (node == 0)
        next_nodebox->right.period.upper = centroid->period.upper;
      else
        next_nodebox->left.period.upper = centroid->period.upper;
      break;
  }
  return;
}

/**
 * @brief Can any box from a nodebox overlap with a query?
 */
bool
overlap8D(const STboxNode *nodebox, const STBox *query)
{
  bool result = true;
  /* Result value is computed only for the dimensions of the query */
  if (MEOS_FLAGS_GET_X(query->flags))
    result &= nodebox->left.xmin <= query->xmax &&
      nodebox->right.xmax >= query->xmin &&
      nodebox->left.ymin <= query->ymax &&
      nodebox->right.ymax >= query->ymin;
  if (MEOS_FLAGS_GET_Z(query->flags))
    result &= nodebox->left.zmin <= query->zmax &&
      nodebox->right.zmax >= query->zmin;
  if (MEOS_FLAGS_GET_T(query->flags))
    result &=
      datum_le(nodebox->left.period.lower, query->period.upper, T_TIMESTAMPTZ) &&
      datum_ge(nodebox->right.period.upper, query->period.lower, T_TIMESTAMPTZ);
  return result;
}

/**
 * @brief Can any box from a nodebox overlap with a query?
 */
bool
overlapKD(const STboxNode *nodebox, const STBox *query, int level)
{
  /* The result is read only on the dimensions of the query */
  int16 q = query->flags;
  switch (stbox_kd_dim(nodebox->left.flags, level))
  {
    case STBOX_XMIN:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->left.xmin <= query->xmax;
    case STBOX_XMAX:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->right.xmax >= query->xmin;
    case STBOX_YMIN:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->left.ymin <= query->ymax;
    case STBOX_YMAX:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->right.ymax >= query->ymin;
    case STBOX_ZMIN:
      return ! MEOS_FLAGS_GET_Z(q) || nodebox->left.zmin <= query->zmax;
    case STBOX_ZMAX:
      return ! MEOS_FLAGS_GET_Z(q) || nodebox->right.zmax >= query->zmin;
    case STBOX_TMIN:
      return ! MEOS_FLAGS_GET_T(q) || datum_le(nodebox->left.period.lower,
        query->period.upper, T_TIMESTAMPTZ);
    case STBOX_TMAX:
      return ! MEOS_FLAGS_GET_T(q) || datum_ge(nodebox->right.period.upper,
        query->period.lower, T_TIMESTAMPTZ);
  }
  return true;
}

/**
 * @brief Can any box from a nodebox contain a query?
 */
bool
contain8D(const STboxNode *nodebox, const STBox *query)
{
  bool result = true;
  /* Result value is computed only for the dimensions of the query */
  if (MEOS_FLAGS_GET_X(query->flags))
    result &= nodebox->right.xmax >= query->xmax &&
      nodebox->left.xmin <= query->xmin &&
      nodebox->right.ymax >= query->ymax &&
      nodebox->left.ymin <= query->ymin;
  if (MEOS_FLAGS_GET_Z(query->flags))
    result &= nodebox->right.zmax >= query->zmax &&
      nodebox->left.zmin <= query->zmin;
  if (MEOS_FLAGS_GET_T(query->flags))
    result &=
      datum_ge(nodebox->right.period.upper, query->period.upper, T_TIMESTAMPTZ) &&
      datum_le(nodebox->left.period.lower, query->period.lower, T_TIMESTAMPTZ);
  return result;
}

/**
 * @brief Can any box from a nodebox contain a query?
 */
bool
containKD(const STboxNode *nodebox, const STBox *query, int level)
{
  /* The result is read only on the dimensions of the query */
  int16 q = query->flags;
  switch (stbox_kd_dim(nodebox->left.flags, level))
  {
    case STBOX_XMIN:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->left.xmin <= query->xmin;
    case STBOX_XMAX:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->right.xmax >= query->xmax;
    case STBOX_YMIN:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->left.ymin <= query->ymin;
    case STBOX_YMAX:
      return ! MEOS_FLAGS_GET_X(q) || nodebox->right.ymax >= query->ymax;
    case STBOX_ZMIN:
      return ! MEOS_FLAGS_GET_Z(q) || nodebox->left.zmin <= query->zmin;
    case STBOX_ZMAX:
      return ! MEOS_FLAGS_GET_Z(q) || nodebox->right.zmax >= query->zmax;
    case STBOX_TMIN:
      return ! MEOS_FLAGS_GET_T(q) || datum_le(nodebox->left.period.lower,
        query->period.lower, T_TIMESTAMPTZ);
    case STBOX_TMAX:
      return ! MEOS_FLAGS_GET_T(q) || datum_ge(nodebox->right.period.upper,
        query->period.upper, T_TIMESTAMPTZ);
  }
  return true;
}

/**
 * @brief Can any box from a nodebox be to the left of a query?
 */
bool
left8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->right.xmax < query->xmin);
}

/**
 * @brief Can any box from a nodebox does not extend to the right of a query?
 */
bool
overLeft8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->right.xmax <= query->xmax);
}

/**
 * @brief Can any box from a nodebox be to the right of a query?
 */
bool
right8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->left.xmin > query->xmax);
}

/**
 * @brief Can any box from a nodebox does not extend to the left of a query?
 */
bool
overRight8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->left.xmin >= query->xmin);
}

/**
 * @brief Can any box from a nodebox be below a query?
 */
bool
below8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->right.ymax < query->ymin);
}

/**
 * @brief Can any box from a nodebox does not extend above a query?
 */
bool
overBelow8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->right.ymax <= query->ymax);
}

/**
 * @brief Can any box from a nodebox be above a query?
 */
bool
above8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->left.ymin > query->ymax);
}

/**
 * @brief Can any box from a nodebox does not extend below a query?
 */
bool
overAbove8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->left.ymin >= query->ymin);
}

/**
 * @brief Can any box from a nodebox be in front of a query?
 */
bool
front8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->right.zmax < query->zmin);
}

/**
 * @brief Can any box from a nodebox does not extend to the back of a query?
 */
bool
overFront8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->right.zmax <= query->zmax);
}

/**
 * @brief Can any box from a nodebox be back to a query?
 */
bool
back8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->left.zmin > query->zmax);
}

/**
 * @brief Can any box from a nodebox does not extend to the front of a query?
 */
bool
overBack8D(const STboxNode *nodebox, const STBox *query)
{
  return (nodebox->left.zmin >= query->zmin);
}

/**
 * @brief Can any box from a nodebox be before a query?
 */
bool
before8D(const STboxNode *nodebox, const STBox *query)
{
  return datum_lt(nodebox->right.period.upper, query->period.lower,
    T_TIMESTAMPTZ);
}

/**
 * @brief Does no box from a nodebox extend after a query?
 * @details The bound of the node box is read as included, since the boxes of
 * the node may reach it, so a box ending on an upper bound the query excludes
 * extends after the query, as #overBefore4D reads it
 */
bool
overBefore8D(const STboxNode *nodebox, const STBox *query)
{
  int cmp = datum_cmp(nodebox->right.period.upper, query->period.upper,
    T_TIMESTAMPTZ);
  return cmp < 0 || (cmp == 0 && query->period.upper_inc);
}

/**
 * @brief Can any box from a nodebox be after a query?
 */
bool
after8D(const STboxNode *nodebox, const STBox *query)
{
  return datum_gt(nodebox->left.period.lower, query->period.upper,
    T_TIMESTAMPTZ);
}

/**
 * @brief Does no box from a nodebox extend before a query?
 * @details The bound of the node box is read as included, since the boxes of
 * the node may reach it, so a box starting on a lower bound the query excludes
 * extends before the query, as #overAfter4D reads it
 */
bool
overAfter8D(const STboxNode *nodebox, const STBox *query)
{
  int cmp = datum_cmp(nodebox->left.period.lower, query->period.lower,
    T_TIMESTAMPTZ);
  return cmp > 0 || (cmp == 0 && query->period.lower_inc);
}

/**
 * @brief Return a distance an index may report for a pair, lowered so that it
 * cannot exceed the distance the ordering operator computes for that pair
 * @details A kNN index distance is a LOWER BOUND: PostgreSQL orders the scan by
 * it and, where the entry carries a bounding box rather than the value, rechecks
 * the ordering operator and re-sorts. It refuses a recomputed distance below the
 * one the index reported. Index and operator reach the same quantity by
 * different arithmetic — box coordinates here, geometry there — so for an entry
 * whose box IS its value, a single instant say, the two agree to within their
 * rounding and the index can land one unit in the last place above.
 * The margin is eight units in the last place of the larger of the distance and
 * the coordinate magnitude, which covers the four roundings each side
 * accumulates over the axis differences, their squares, the sum and the square
 * root. ⛔ It scales with the COORDINATE magnitude, not with the distance alone:
 * a gap of a metre between coordinates of 1e7 carries the rounding of 1e7, and
 * an absolute margin would be inert there and enormous near the origin.
 * @param[in] dist Distance the index computes
 * @param[in] box1,box2 Boxes the distance is computed from
 */
double
stbox_index_distance_bound(double dist, const STBox *box1, const STBox *box2)
{
  if (! (dist > 0.0) || dist == DBL_MAX)
    return dist;
  double scale = dist;
  const STBox *boxes[2] = { box1, box2 };
  for (int i = 0; i < 2; i++)
  {
    if (! boxes[i])
      continue;
    scale = fmax(scale, fmax(fabs(boxes[i]->xmin), fabs(boxes[i]->xmax)));
    scale = fmax(scale, fmax(fabs(boxes[i]->ymin), fabs(boxes[i]->ymax)));
    if (MEOS_FLAGS_GET_Z(boxes[i]->flags))
      scale = fmax(scale, fmax(fabs(boxes[i]->zmin), fabs(boxes[i]->zmax)));
  }
  return fmax(dist - 8 * DBL_EPSILON * scale, 0.0);
}

/* The semi-major axis and the flattening of the WGS84 spheroid */
#define WGS84_A 6378137.0
#define WGS84_F (1.0 / 298.257223563)

/**
 * @brief Set the least and the greatest of the cosine (@p sine false) or the
 * sine of the longitudes of [@p lon1, @p lon2] in degrees, the extremes at
 * the ends of the interval or at a multiple of 90 inside it
 */
static void
lon_trig_range(double lon1, double lon2, bool sine, double *lo, double *hi)
{
  double r1 = lon1 * M_PI / 180.0, r2 = lon2 * M_PI / 180.0;
  double a = sine ? sin(r1) : cos(r1);
  double b = sine ? sin(r2) : cos(r2);
  *lo = fmin(a, b); *hi = fmax(a, b);
  /* The multiples of 90 from -180 to 180: cosines 1, 0, -1 and sines 0, 1,
   * 0, -1 in the order of the table */
  static const double mult[5] = { -180.0, -90.0, 0.0, 90.0, 180.0 };
  static const double cosv[5] = { -1.0, 0.0, 1.0, 0.0, -1.0 };
  static const double sinv[5] = { 0.0, -1.0, 0.0, 1.0, 0.0 };
  for (int k = 0; k < 5; k++)
  {
    if (mult[k] <= lon1 || mult[k] >= lon2)
      continue;
    double v = sine ? sinv[k] : cosv[k];
    *lo = fmin(*lo, v); *hi = fmax(*hi, v);
  }
}

/**
 * @brief Set in @p lo and @p hi the earth-centred box holding every point of
 * the WGS84 spheroid whose longitude and latitude lie in the planar extent of
 * the geodetic box @p box, or in the polygon of that extent
 * @details The nearest approach of geodetic boxes, which is the distance of
 * a set of geographies, measures the polygon #stbox_geo builds on the corners
 * of the box, whose top and bottom edges are great-circle arcs: such an arc
 * rises above the latitudes of its ends toward the pole, as
 * #dggs_lonlat_segment_extend_box states, so the latitudes are first extended
 * to hold it, and an extent of half the longitudes or more reaches the pole.
 * The distance of a point to the polar axis, N cos(lat), decreases
 * with the absolute latitude and its height on the axis, N (1 - e^2) sin(lat),
 * increases with the latitude, so each takes its extremes at the ends of the
 * latitudes or at the equator; x and y are that distance times the cosine and
 * the sine of the longitude, whose extremes #lon_trig_range gives
 */
static void
geodstbox_ecef_box(const STBox *box, double *lo, double *hi)
{
  double e2 = WGS84_F * (2.0 - WGS84_F);
  /* An extent reaching past the earth, as the unbounded node of a space
   * partitioning tree does, is read up to the poles and over every longitude,
   * and so is a longitude extent wrapping the antimeridian */
  double ymin = fmax(box->ymin, -90.0), ymax = fmin(box->ymax, 90.0);
  double lon1 = box->xmin, lon2 = box->xmax;
  if (lon1 > lon2 || lon1 < -180.0 || lon2 > 180.0)
  {
    lon1 = -180.0; lon2 = 180.0;
  }
  /* The top and bottom edges of the polygon of the extent */
  if (lon2 - lon1 >= 180.0)
  {
    if (ymax > 0.0)
      ymax = 90.0;
    if (ymin < 0.0)
      ymin = -90.0;
  }
  else
  {
    double xmin = lon1, xmax = lon2, ylo = ymin, yhi = ymax;
    dggs_lonlat_segment_extend_box(lon1, yhi, lon2, yhi, &xmin, &ymin, &xmax,
      &ymax);
    dggs_lonlat_segment_extend_box(lon1, ylo, lon2, ylo, &xmin, &ymin, &xmax,
      &ymax);
  }
  const double lats[3] = { ymin, ymax, 0.0 };
  int nlat = (ymin < 0.0 && ymax > 0.0) ? 3 : 2;
  double rlo = DBL_MAX, rhi = 0.0, zlo = DBL_MAX, zhi = -DBL_MAX;
  for (int i = 0; i < nlat; i++)
  {
    double phi = lats[i] * M_PI / 180.0;
    double n = prime_vertical_radius(WGS84_A, e2, sin(phi));
    double r = n * cos(phi), z = n * (1.0 - e2) * sin(phi);
    rlo = fmin(rlo, r); rhi = fmax(rhi, r);
    zlo = fmin(zlo, z); zhi = fmax(zhi, z);
  }
  double clo, chi, slo, shi;
  lon_trig_range(lon1, lon2, false, &clo, &chi);
  lon_trig_range(lon1, lon2, true, &slo, &shi);
  lo[0] = fmin(rlo * clo, rhi * clo); hi[0] = fmax(rlo * chi, rhi * chi);
  lo[1] = fmin(rlo * slo, rhi * slo); hi[1] = fmax(rlo * shi, rhi * shi);
  lo[2] = zlo; hi[2] = zhi;
}

/**
 * @brief Return the distance an index reports for two spatiotemporal boxes:
 * a lower bound of the distance the ordering operator computes for any two
 * values the boxes bound
 * @details Boxes whose periods do not meet answer DBL_MAX. Two planar boxes
 * answer their nearest approach distance, lowered by
 * #stbox_index_distance_bound. Two geodetic boxes answer the distance between
 * the earth-centred boxes holding their points on the WGS84 spheroid
 * (#geodstbox_ecef_box): a straight line between two points of the spheroid
 * is never longer than the geodesic between them, so this bounds the
 * distance on the spheroid from below. The nearest approach of the boxes
 * themselves does not: it measures polygons whose edges are great-circle
 * arcs, which leave out parts of a box of longitudes and latitudes, a value
 * of which can then be nearer than its box
 * @param[in] box1,box2 Spatiotemporal boxes with a spatial extent
 */
double
stbox_index_distance(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  assert(MEOS_FLAGS_GET_X(box1->flags)); assert(MEOS_FLAGS_GET_X(box2->flags));
  if (MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags) &&
      ! overlaps_span_span(&box1->period, &box2->period))
    return DBL_MAX;
  if (! MEOS_FLAGS_GET_GEODETIC(box1->flags))
    return stbox_index_distance_bound(stbox_nad(box1, box2, true), box1,
      box2);
  double lo1[3], hi1[3], lo2[3], hi2[3], d2 = 0.0;
  geodstbox_ecef_box(box1, lo1, hi1);
  geodstbox_ecef_box(box2, lo2, hi2);
  for (int i = 0; i < 3; i++)
  {
    double d = fmax(fmax(lo1[i] - hi2[i], lo2[i] - hi1[i]), 0.0);
    d2 += d * d;
  }
  /* The rounding of coordinates of the order of the radius is taken from the
   * bound as #stbox_index_distance_bound takes it */
  return fmax(sqrt(d2) - 8 * DBL_EPSILON * WGS84_A, 0.0);
}

/**
 * @brief Return the lower bound for the distance between a query and a nodebox
 * @note The temporal dimension is only taken into account for returning
 * +infinity (which will be translated into NULL) if the boxes do not
 * intersect in time. Besides that, it is not possible to mix different
 * units in the computation. As a consequence, the filtering is not very
 * restrictive.
 */
double
distance_stbox_nodebox(const STBox *query, const STboxNode *nodebox)
{
  /* The query argument can be an empty geometry */
  if (! MEOS_FLAGS_GET_X(query->flags))
      return DBL_MAX;

  /* If the boxes do not intersect in the time dimension return infinity */
  bool hast = MEOS_FLAGS_GET_T(query->flags);
  if (hast && (
      datum_gt(query->period.lower, nodebox->right.period.upper, T_TIMESTAMPTZ) ||
      datum_gt(nodebox->left.period.lower, query->period.upper, T_TIMESTAMPTZ)))
    return DBL_MAX;

  /* A geodetic node is bounded as every geodetic box is, its extent being
   * the least and the greatest bounds of its two corner boxes */
  if (MEOS_FLAGS_GET_GEODETIC(query->flags))
  {
    STBox node = nodebox->left;
    node.xmax = nodebox->right.xmax;
    node.ymax = nodebox->right.ymax;
    node.zmax = nodebox->right.zmax;
    MEOS_FLAGS_SET_T(node.flags, false);
    STBox q = *query;
    MEOS_FLAGS_SET_T(q.flags, false);
    return stbox_index_distance(&q, &node);
  }

  double dx, dy, dz = 0; /* make compiler quiet */
  if (query->xmax < nodebox->left.xmin)
    dx = nodebox->left.xmin - query->xmax;
  else if (query->xmin > nodebox->right.xmax)
    dx = query->xmin - nodebox->right.xmax;
  else
    dx = 0;

  if (query->ymax < nodebox->left.ymin)
    dy = nodebox->left.ymin - query->ymax;
  else if (query->ymin > nodebox->right.ymax)
    dy = query->ymin - nodebox->right.ymax;
  else
    dy = 0;

  bool hasz = MEOS_FLAGS_GET_Z(nodebox->left.flags);
  if (hasz)
  {
    if (query->zmax < nodebox->left.zmin)
      dz = nodebox->left.zmin - query->zmax;
    else if (query->zmin > nodebox->right.zmax)
      dz = query->zmin - nodebox->right.zmax;
    else
      dz = 0;
  }

  /* A nodebox is a bound, never a value, so the reported distance is lowered
   * to stay under the one the ordering operator computes */
  double dist = hasz ? hypot3d(dx, dy, dz) : hypot(dx, dy);
  return stbox_index_distance_bound(dist, query, &nodebox->left);
}

/**
 * @brief Return in the last argument a spatiotemporal box obtained from a query
 */
void
tspatial_spgist_get_stbox(Datum value, MeosType type, STBox *result)
{
  if (type == T_TSTZSPAN)
  {
    const Span *s = DatumGetSpanP(value);
    tstzspan_set_stbox(s, result);
  }
  else if (type == T_TSTZSPANSET)
    tstzspanset_set_stbox(DatumGetSpanSetP(value), result);
  else if (type == T_STBOX)
  {
    memcpy(result, DatumGetSTboxP(value), sizeof(STBox));
  }
  else if (spatial_basetype(type))
  {
    spatial_set_stbox(value, type, result);
  }
  else if (spatialset_type(type) && type_bboxtype(type) == T_STBOX)
  {
    spatialset_set_stbox(DatumGetSetP(value), result);
  }
  else if (tspatial_type(type))
  {
    const Temporal *temp = DatumGetTemporalP(value);
    tspatial_set_stbox(temp, result);
  }
#if POINTCLOUD
  else if (type == T_TPCBOX)
  {
    tpcbox_set_stbox(DatumGetTpcboxP(value), result);
  }
#endif
  else
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Unsupported type for indexing: %d", type);
    return;
  }
}

/**
 * @brief Comparator of spatiotemporal boxes based on their xmin value
 */
int
stbox_xmin_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags));
  if (box1->xmin == box2->xmin)
    return 0;
  return (box1->xmin > box2->xmin) ? 1 : -1;
}

/**
 * @brief Comparator of spatiotemporal boxes based on their xmax value
 */
int
stbox_xmax_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags));
  if (box1->xmax == box2->xmax)
    return 0;
  return (box1->xmax > box2->xmax) ? 1 : -1;
}

/**
 * @brief Comparator of spatiotemporal boxes based on their ymin value
 */
int
stbox_ymin_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags));
  if (box1->ymin == box2->ymin)
    return 0;
  return (box1->ymin > box2->ymin) ? 1 : -1;
}

/**
 * @brief Comparator of spatiotemporal boxes based on their ymax value
 */
int
stbox_ymax_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags));
  if (box1->ymax == box2->ymax)
    return 0;
  return (box1->ymax > box2->ymax) ? 1 : -1;
}

/**
 * @brief Comparator of spatiotemporal boxes based on their zmin value
 */
int
stbox_zmin_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags));
  if (box1->zmin == box2->zmin)
    return 0;
  return (box1->zmin > box2->zmin) ? 1 : -1;
}

/**
 * @brief Comparator of spatiotemporal boxes based on their zmax value
 */
int
stbox_zmax_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags));
  if (box1->zmax == box2->zmax)
    return 0;
  return (box1->zmax > box2->zmax) ? 1 : -1;
}

/**
 * @brief Comparator of spatiotemporal boxes based on their tmin value
 */
int
stbox_tmin_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags));
  if (datum_eq(box1->period.lower, box2->period.lower, box1->period.basetype))
    return 0;
  return datum_gt(box1->period.lower, box2->period.lower,
    box1->period.basetype) ? 1 : -1;
}

/**
 * @brief Comparator of spatiotemporal boxes based on their tmax value
 */
int
stbox_tmax_cmp(const STBox *box1, const STBox *box2)
{
  assert(MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags));
  if (datum_eq(box1->period.upper, box2->period.upper, box1->period.basetype))
    return 0;
  return datum_gt(box1->period.upper, box2->period.upper,
    box1->period.basetype) ? 1 : -1;
}

/**
 * @brief Return the comparator of spatiotemporal boxes on a bound
 */
qsort_comparator
stbox_dim_cmp(STboxDim dim)
{
  switch (dim)
  {
    case STBOX_XMIN: return (qsort_comparator) &stbox_xmin_cmp;
    case STBOX_XMAX: return (qsort_comparator) &stbox_xmax_cmp;
    case STBOX_YMIN: return (qsort_comparator) &stbox_ymin_cmp;
    case STBOX_YMAX: return (qsort_comparator) &stbox_ymax_cmp;
    case STBOX_ZMIN: return (qsort_comparator) &stbox_zmin_cmp;
    case STBOX_ZMAX: return (qsort_comparator) &stbox_zmax_cmp;
    case STBOX_TMIN: return (qsort_comparator) &stbox_tmin_cmp;
    case STBOX_TMAX: return (qsort_comparator) &stbox_tmax_cmp;
  }
  return NULL;
}

/**
 * @brief Compare a box with the centroid of a k-d tree level on the bound the
 * level splits on (#stbox_kd_dim)
 */
int
stbox_level_cmp(const STBox *centroid, const STBox *query, int level)
{
  qsort_comparator cmp = stbox_dim_cmp(stbox_kd_dim(centroid->flags, level));
  return cmp(query, centroid);
}

/*****************************************************************************/
