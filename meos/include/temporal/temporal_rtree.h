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
 * @brief In memory index for STBox based on RTree
 */

#ifndef __TEMPORAL_RTREE__
#define __TEMPORAL_RTREE__

/* MEOS */
#include <meos.h>

#include "temporal/meos_catalog.h"

/*****************************************************************************
 * RTree
 *****************************************************************************/

#define MAXITEMS 64
#define MINITEMS_PERCENTAGE 10
#define MINITEMS ((MAXITEMS) * (MINITEMS_PERCENTAGE) / 100 + 1)

/**
 * @brief Enumeration that defines the node types for an RTree.
 */
typedef enum
{
  RTREE_LEAF,
  RTREE_INNER
} RTreeNodeType;

/**
 * @brief Internal representation of an RTree node.
 */
typedef struct RTreeNode
{
  size_t bboxsize;            /**< Size of the bouding box */
  int count;                  /**< Number of bouding boxes */
  RTreeNodeType node_type;
  union 
  {
    struct RTreeNode *nodes[MAXITEMS];
    int64 ids[MAXITEMS];
  };
  /* The bounding boxes can be of type Span, TBox, or STBox */
  char boxes[];
} RTreeNode;

/**
 * @brief Rtree in-memory index basic structure.
 * @details It works based on Span, TBox and STBox. 
 * - The spliting criteria is based on the largest axis. 
 * - The inserting criteria is based on least enlarging square.
 * - The get axis function makes it ease to implement with X,Y,Z and time or any
 *   combination that you may want.
 */
struct RTree
{
  size_t bboxsize;       /**< Size of the bouding box */
  MeosType bboxtype;     /**< Type of the bouding box */
  int dims;              /**< Number of axes the boxes carry */
  uint8 axes[4];         /**< The axis @p get_axis reads for each of the
                              @p dims axes the boxes carry */
  RTreeNode *root;
  struct RTree *next;    /**< The tree holding the boxes of the next structure
                              the index holds, see #bbox_same_structure, or
                              @p NULL @nullable */
  double (*get_axis)(const void *, int, bool);
  void (*bbox_expand)(const void *, void *);
  bool (*bbox_contains)(const void *, const void *);
  bool (*bbox_overlaps)(const void *, const void *);
  /** Whether the two boxes share a boundary and no point, which overlap does
   * not answer: a span meeting another at an excluded bound overlaps it in
   * no point at all */
  bool (*bbox_adjacent)(const void *, const void *);
  /** Position of the first box with respect to the second one, for the
   * operations that order a dimension. NULL for a box type with none @nullable */
  bool (*bbox_position)(const void *, const void *, IndexSearchOp);
  char box[];
};

/**
 * @brief Return a pointer to the n-th bounding box of a node
 * @details The bouding boxes of a node can be of type Span, TBox, or STBox
 */
#define RTREE_NODE_BBOX_N(node, n) ( (void *)( \
  ((char *) &((node)->boxes)) + (n) * (node)->bboxsize ) )

/*****************************************************************************/

#endif /* __TEMPORAL_RTREE__ */
