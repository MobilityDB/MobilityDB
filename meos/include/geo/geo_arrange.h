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
 * @brief The arrangement of closed curves of segments and circular arcs, and
 * the boundary of the region they wind around
 */

#ifndef __GEO_ARRANGE_H__
#define __GEO_ARRANGE_H__

/* C */
#include <stdbool.h>
#include <stdint.h>
/* MEOS */
#include <meos.h>
#include "geo/geo_funcs.h"
#include "geo/geo_ival.h"

/**
 * @brief What an arrangement answers, or the question it leaves unanswered
 */
typedef enum
{
  ARR_ANSWERED,     /**< The boundary is answered */
  ARR_NOT_CLOSED,   /**< The edges are not closed curves sharing their ends */
  ARR_OVERLAP,      /**< Two arcs run along each other */
  ARR_MEETING,      /**< Where two edges meet is not decided */
  ARR_ORDER,        /**< The order of two meetings along an edge is not
                         decided */
  ARR_TURN,         /**< The order of the edges around a node is not decided */
  ARR_DEPTH,        /**< The winding numbers do not agree around a node */
  ARR_SHELLS        /**< The boundary is not one shell and its holes */
} ArrangeStatus;

/**
 * @brief A piece of a ring an arrangement answers, in the direction it is
 * walked: a segment from its start to its end, or an arc through its start,
 * a middle and its end
 */
typedef struct
{
  double x1, y1;   /**< Start */
  double x2, y2;   /**< End */
  double mx, my;   /**< Middle of an arc */
  bool arc;        /**< An arc rather than a segment */
  bool past;       /**< An arc whose positions show it pass half a turn, asked
                        of one whose ends are close beside its radius */
} ArrangePiece;

/* What is told of a pair of segments between tangent points by the
 * orientations of the ends of the second against the line of the first
 * (#arr_pairs_apart), which #arr_merge_stretches and #arr_stretches_apart
 * read in their place */
#define ARR_TOLD_NONE   0   /* Not told */
#define ARR_TOLD_APART  1   /* Both ends strictly on one side */
#define ARR_TOLD_SIDES  2   /* Not both strictly on one side */
#define ARR_TOLD_LINE   3   /* Not both strictly on one side, and neither told
                               off the line */

/**
 * @brief A pair of edges whose boxes meet (#arr_box_pairs)
 */
typedef struct
{
  uint32_t i, j;  /**< Positions of the two edges, in the order of the sweep */
  uint8_t told;   /**< What is told of them, #ARR_TOLD_NONE to
                       #ARR_TOLD_LINE */
} ArrPair;

/* What a rise of the winding number of the second operand of a matrix weighs
 * beside one of the first (#arrange_relate_areas) */
#define ARR_SECOND 65536

extern ArrangeStatus arrange_relate_areas(const MeosArray *edges,
  const int32_t *weights, const int32_t members[2], int8_t cells[3][3]);
extern ArrangeStatus arrange_relate_line_area(const MeosArray *edges,
  uint32_t nline, const int32_t *weights, int32_t members, int8_t cells[3][3]);
/**
 * @brief What is handed each stretch of the boundary of a region, the part of
 * one edge between two meetings, in the sense of the edge
 * (#arrange_region_stretches)
 */
typedef void (*ArrStretchFn)(void *state, const Edge *e,
  const MeetPoint *from, const MeetPoint *to);

extern ArrangeStatus arrange_region_stretches(const MeosArray *edges,
  const int32_t *weights, int32_t members, ArrStretchFn fn, void *state);
extern ArrangeStatus arrange_wound_boundary(const MeosArray *edges,
  MeosArray ***rings, uint32_t *nrings);
extern ArrangeStatus arrange_wound_surfaces(const MeosArray *edges,
  MeosArray ***rings, uint32_t *nrings, int32_t **owner);
extern ArrangeStatus arrange_weighted_surfaces(const MeosArray *edges,
  const int32_t *weights, int outside, MeosArray ***rings, uint32_t *nrings,
  int32_t **owner);
extern ArrangeStatus arrange_union_surfaces(const MeosArray *edges,
  const uint32_t *soff, uint32_t nsurf, MeosArray ***rings, uint32_t *nrings,
  int32_t **owner);
extern ArrangeStatus arrange_union_surfaces_lines(const MeosArray *edges,
  const uint32_t *soff, uint32_t nsurf, const Edge *lines, uint32_t nlines,
  const POINT2D *pts, uint32_t npts, MeosArray ***rings, uint32_t *nrings,
  int32_t **owner, MeosArray **lout, bool *pkeep);
/**
 * @brief The rounding certificate of the rings an arrangement writes in
 * doubles, as the buffer of a line asks for it: the places its bounds leave
 * to the exact checks of the written rings, and whether a bound fails
 */
typedef struct
{
  double scale;        /**< Largest coordinate the rings can be written at */
  double radius;       /**< Distance of the buffer */
  double (*places)[6]; /**< A written vertex and the two written ends of a
                            piece it may lie too near */
  uint32_t nplaces;    /**< Number of places */
  uint32_t capplaces;  /**< Room for places */
  bool failed;         /**< A bound no exact check of the written rings
                            replaces fails */
} ArrangeCert;

extern ArrangeStatus arrange_wound_tangent_surfaces(const MeosArray *edges,
  MeosArray ***rings, uint32_t *nrings, int32_t **owner, ArrangeCert *cert);
extern ArrangeStatus arrange_wound_tangent_surfaces_signed(
  const MeosArray *edges, int sense, MeosArray ***rings, uint32_t *nrings,
  int32_t **owner);
extern bool point_segment_far_exact(double px, double py, double ax,
  double ay, double bx, double by, double d);
extern void arrange_rings_free(MeosArray **rings, uint32_t nrings);
extern Ival arr_segment_position(const Edge *s, Ival px, Ival py);
extern void arr_circle(const Edge *arc, Ival *cx, Ival *cy, Ival *r2);
extern void arr_box(const Edge *e, double box[4]);
extern ArrPair *arr_box_pairs(const double (*box)[4], uint32_t n,
  uint32_t *npairs);
extern Ival arr_segarc_position(const Edge *s, Ival ccx, Ival ccy, Ival cr2,
  bool smaller);
extern void arr_cross_ivals(const Edge *p, const Edge *q, Ival *tp, Ival *tq,
  Ival *bx, Ival *by);

#endif /* __GEO_ARRANGE_H__ */
