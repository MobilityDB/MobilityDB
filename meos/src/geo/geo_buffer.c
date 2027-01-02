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
 * @brief Native implementation of PostGIS function @p ST_Buffer() that do not
 * polygonizes arc segments
 * @details This is not yet a complete implementation
 */

/* C */
#include <math.h>
#include <stdlib.h>
/* PostgreSQL */
#include "postgres.h"
#include <utils/float.h>
#include <utils/timestamp.h>
/* PostGIS */
#include "liblwgeom.h"
#include "liblwgeom_internal.h"
#include <gserialized2.h>
/* MEOS */
#include "meos.h"
#include "meos_internal_geo.h"
#include "base/meos_error_internal.h"
#include "geo/geo_arrange.h"
#include "geo/geo_funcs.h"
#include "geo/geo_poly_clip.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo_spatialfuncs.h"
#include "temporal/temporal.h"

/*****************************************************************************
 * Data structures
 *****************************************************************************/

/**
 * @brief Join style for line buffering
 */
typedef enum
{
  JOIN_ROUND = 1,
  JOIN_MITRE = 2,
  JOIN_BEVEL = 3
} JoinStyle;

/**
 * @brief End-cap style for line buffering
 */
typedef enum
{
  ENDCAP_ROUND = 1,
  ENDCAP_FLAT = 2,
  ENDCAP_SQUARE = 3
} EndCapStyle;

/**
 * @brief An edge of a buffer boundary the overlay has selected, with the side
 * the answer lies on
 * @details The geometry is an #Edge, as every other part of the engine states a
 * boundary.  The selection knows which side of it the answer lies on and the
 * chaining walk needs it, and it is state of this overlay alone: see
 * #buffer_add_selected_piece()
 */
typedef struct
{
  Edge e;
  /* Set where, IN THE DIRECTION THIS EDGE IS STORED IN, the answer lies to
   * its left */
  bool answer_left;
} BufferSelected;

/**
 * @brief Add a selected piece to an array of them, the record of the fields
 * of its edge a plain segment does not hold copied with it (#edge_ext_own),
 * as #edge_array_add adds an edge to an edge array
 */
static void
buffer_selected_add(MeosArray *selected, const BufferSelected *piece)
{
  assert(selected->elem_size == sizeof(BufferSelected));
  meos_array_add_intl(selected, (void *) piece);
  BufferSelected *slot = (BufferSelected *) meos_array_get_intl(selected,
    (int) selected->count - 1);
  edge_ext_own(&slot->e);
  return;
}

/**
 * @brief Add a point to a local parameterized node array
 */
typedef struct
{
  POINT2D point;
  double parameter;
} BufferSplitPoint;

/**
 * @brief Classification of a split buffer boundary piece with respect to
 * another buffer
 */
typedef enum
{
  BUFFER_PIECE_EXTERIOR = 0,
  BUFFER_PIECE_INTERIOR = 1,
  BUFFER_PIECE_BOUNDARY = 2
} EdgeLocation;

/**
 * @brief Topological classification of a closed buffer boundary ring
 * @details
 * - ring Boundary ring
 * - pieces The ordered pieces used to construct the ring. The ring owns the
 *   geometric representation, while this array contains copies of the
 *   Edge descriptors needed by later topology stages.
 * - parent is the index of the immediately containing ring, or -1 when
 *   the ring has no containing ring.
 * - depth is the number of containing rings between the ring and the
 *   exterior. Even depth means shell, odd depth means hole.
 * - shell identifies the shell which directly owns the ring when the
 *   ring is a hole. It is -1 for shells.
 */
typedef struct
{
  LWCOMPOUND *ring;
  MeosArray *pieces;
  double x;
  double y;
  int32_t parent;
  uint32_t depth;
  int32_t shell;
} BufferRingInfo;
/* Temporary forward declaration */
extern LWGEOM *
meos_buffer(const LWGEOM *geom, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit);

/*****************************************************************************
 * Buffer utilities
 *****************************************************************************/

/* Limit of the mitre joins, in distances of the buffer, where none is given */
#define BUFFER_MITRE_LIMIT 5.0

/**
 * @brief Return the 2D cross product of two vectors
 */
static inline double
buffer_cross(double ax, double ay, double bx, double by)
{
  return ax * by - ay * bx;
}

/**
 * @brief Return a point displaced from another point
 */
static inline POINT2D
buffer_point_offset(double x, double y, double nx, double ny, double distance)
{
  POINT2D result;
  result.x = x + nx * distance;
  result.y = y + ny * distance;
  return result;
}

/**
 * @brief Append a 2D point to a point array
 */
static void
buffer_append_point(POINTARRAY *pa, double x, double y)
{
  POINT4D point;
  point.x = x;
  point.y = y;
  point.z = 0.0;
  point.m = 0.0;
  ptarray_append_point(pa, &point, LW_TRUE);
}

/**
 * @brief Compute the intersection of two infinite lines
 * @details The first line is P + tR and the second line is Q + uS.
 */
static bool
buffer_line_intersection(POINT2D p, double rx, double ry, POINT2D q,
  double sx, double sy, POINT2D *result)
{
  assert(result);
  double denominator = buffer_cross(rx, ry, sx, sy);
  if (fabs(denominator) <= MEOS_GEOM_TOLERANCE)
    return false;
  double qpx = q.x - p.x;
  double qpy = q.y - p.y;
  double t = buffer_cross(qpx, qpy, sx, sy) / denominator;
  result->x = p.x + t * rx;
  result->y = p.y + t * ry;
  return true;
}

/**
 * @brief Construct a 2D LINESTRING containing two points
 */
static LWLINE *
buffer_make_segment(int32_t srid, POINT2D p1, POINT2D p2)
{
  POINTARRAY *points = ptarray_construct_empty(LW_FALSE, LW_FALSE, 2);
  buffer_append_point(points, p1.x, p1.y);
  buffer_append_point(points, p2.x, p2.y);
  return lwline_construct(srid, NULL, points);
}

/**
 * @brief Construct a 3-point circular arc
 */
static LWCIRCSTRING *
buffer_make_arc(int32_t srid, double cx, double cy, double radius,
  double start_angle, double end_angle, bool ccw, const POINT2D *start,
  const POINT2D *end)
{
  double sweep, middle_angle;
  POINTARRAY *points;
  sweep = arc_span_sweep(start_angle, end_angle, ccw);
  if (sweep <= MEOS_GEOM_TOLERANCE)
    return NULL;

  /* A CIRCSTRING arc is represented by three points.
   * Split arcs larger than PI into several pieces in the caller.
   * An endpoint the caller knows exactly is taken from it: recomputing it
   * from its angle moves it by a rounding step, which leaves the ring the
   * arcs belong to unclosed. */
  middle_angle = ccw ? start_angle + sweep * 0.5 : start_angle - sweep * 0.5;
  points = ptarray_construct_empty(LW_FALSE, LW_FALSE, 3);
  if (start)
    buffer_append_point(points, start->x, start->y);
  else
    buffer_append_point(points, cx + radius * cos(start_angle),
      cy + radius * sin(start_angle));
  buffer_append_point(points, cx + radius * cos(middle_angle),
    cy + radius * sin(middle_angle));
  if (end)
    buffer_append_point(points, end->x, end->y);
  else
    buffer_append_point(points, cx + radius * cos(end_angle),
      cy + radius * sin(end_angle));
  return lwcircstring_construct(srid, NULL, points);
}

/**
 * @brief Add a straight segment to a compound curve
 */
/* Defined with the ring walk that shares its question of node identity */
static bool buffer_points_equal(POINT2D p1, POINT2D p2);
/* Defined with the ring walk, and read by the node index that precedes it */
static POINT2D buffer_piece_start(const Edge *piece);
static POINT2D buffer_piece_end(const Edge *piece);

/**
 * @brief Write a piece's start as the point the curve already ends at
 * @details The walk decides that two pieces meet by #buffer_points_equal, at
 * the tolerance the buffer places a node to, and #lwcompound_add_lwgeom
 * decides it AGAIN by liblwgeom's own `FP_EQUALS` -- an ABSOLUTE 1e-12 on a
 * coordinate, a thousand times finer than the last bit of a projected 6.4e6.
 * Two computations of one node therefore join for the walk and not for the
 * compound, which REFUSES the component; the refusal is a return value the
 * callers drop, so the piece leaves the ring without a word and the boundary
 * closes across the gap it left. Writing the shared node ONCE -- the
 * coordinates the curve already carries -- makes the two agree by
 * construction, which is what one node means
 */
static void
buffer_snap_to_curve_end(const LWCOMPOUND *curve, POINT2D *point)
{
  assert(curve); assert(point);
  if (curve->ngeoms == 0)
    return;
  /* A compound carries lines and circular strings, which hold their points
   * the same way, and this reads only the last of them */
  const LWLINE *prev = (const LWLINE *) curve->geoms[curve->ngeoms - 1];
  if (! prev || ! prev->points || prev->points->npoints == 0)
    return;
  POINT2D end = *getPoint2d_cp(prev->points, prev->points->npoints - 1);
  if (buffer_points_equal(end, *point))
    *point = end;
  return;
}

static void
buffer_add_segment(LWCOMPOUND *curve, int32_t srid, POINT2D p1, POINT2D p2)
{
  assert(curve);
  buffer_snap_to_curve_end(curve, &p1);
  if (hypot(p2.x - p1.x, p2.y - p1.y) <= MEOS_GEOM_TOLERANCE)
    return;
  /* A segment starting exactly where a straight member of the curve ends
   * continues that member: the line gains the one vertex, which is the
   * vertex the curve would carry as the end of one member and the start of
   * the next. A box already read off the line or the curve no longer holds
   * the vertex, so it is dropped */
  if (curve->ngeoms > 0 && curve->geoms[curve->ngeoms - 1] &&
      curve->geoms[curve->ngeoms - 1]->type == LINETYPE)
  {
    LWLINE *prev = (LWLINE *) curve->geoms[curve->ngeoms - 1];
    if (prev->points && prev->points->npoints > 0)
    {
      const POINT2D *end = getPoint2d_cp(prev->points,
        prev->points->npoints - 1);
      if (end->x == p1.x && end->y == p1.y)
      {
        buffer_append_point(prev->points, p2.x, p2.y);
        lwgeom_drop_bbox(lwline_as_lwgeom(prev));
        lwgeom_drop_bbox(lwcompound_as_lwgeom(curve));
        return;
      }
    }
  }
  LWLINE *line = buffer_make_segment(srid, p1, p2);
  if (lwcompound_add_lwgeom(curve, lwline_as_lwgeom(line)) != LW_SUCCESS)
    lwline_free(line);
}

/**
 * @brief Add circular arcs to a compound curve
 */
static void
buffer_add_arc(LWCOMPOUND *curve, int32_t srid, double cx, double cy,
  double radius, double start_angle, double end_angle, bool ccw,
  const POINT2D *start, const POINT2D *end)
{
  assert(curve);
  double sweep = arc_span_sweep(start_angle, end_angle, ccw);
  if (sweep <= MEOS_GEOM_TOLERANCE)
    return;

  /* PostGIS circular strings use three points per arc and an individual
   * arc must not exceed 180 degrees */
  int count = (int) ceil(sweep / M_PI);
  if (count < 1)
    count = 1;
  double delta = sweep / (double) count;
  POINT2D first;
  const POINT2D *snapped = start;
  if (start)
  {
    first = *start;
    buffer_snap_to_curve_end(curve, &first);
    snapped = &first;
  }
  /* How far each piece bulges from its chord */
  double half = sin(delta * 0.25);
  double bulge = 2.0 * radius * half * half;
  for (int i = 0; i < count; i++)
  {
    double a0 = ccw ? start_angle + delta * i : start_angle - delta * i;
    double a1 = ccw ? start_angle + delta * (i + 1) :
      start_angle - delta * (i + 1);
    /* A piece bulging from its chord by no more than the rounding of the
     * coordinates it is written at is that chord: every point of the arc lies
     * within the rounding of it, while three rounded points name the circle of
     * such an arc no better than they name a line, and read as a circle of
     * another radius */
    POINT2D p0, p1;
    if (i == 0 && snapped)
      p0 = *snapped;
    else
    {
      p0.x = cx + radius * cos(a0);
      p0.y = cy + radius * sin(a0);
    }
    if (i == count - 1 && end)
      p1 = *end;
    else
    {
      p1.x = cx + radius * cos(a1);
      p1.y = cy + radius * sin(a1);
    }
    if (bulge <= fmax(coordinate_tolerance(p0.x, p1.x),
          coordinate_tolerance(p0.y, p1.y)))
    {
      buffer_add_segment(curve, srid, p0, p1);
      continue;
    }
    LWCIRCSTRING *arc = buffer_make_arc(srid, cx, cy, radius, a0, a1, ccw,
      i == 0 ? snapped : NULL, i == count - 1 ? end : NULL);
    if (arc &&
        lwcompound_add_lwgeom(curve, lwcircstring_as_lwgeom(arc)) !=
          LW_SUCCESS)
      lwcircstring_free(arc);
  }
}

/**
 * @brief Add a round join
 */
static void
buffer_add_round_join(LWCOMPOUND *curve, int32_t srid, POINT2D vertex,
  POINT2D p1, POINT2D p2, double radius, bool ccw)
{
  assert(curve);
  double start_angle = atan2(p1.y - vertex.y, p1.x - vertex.x);
  double end_angle = atan2(p2.y - vertex.y, p2.x - vertex.x);
  buffer_add_arc(curve, srid, vertex.x, vertex.y, radius, start_angle,
    end_angle, ccw, &p1, &p2);
}

/**
 * @brief Add a bevel join
 */
static void
buffer_add_bevel_join(LWCOMPOUND *curve, int32_t srid, POINT2D p1, POINT2D p2)
{
  assert(curve);
  buffer_add_segment(curve, srid, p1, p2);
}

/**
 * @brief Add a mitre join
 */
static bool
buffer_add_mitre_join(LWCOMPOUND *curve, int32_t srid, POINT2D vertex,
  POINT2D p1, POINT2D p2, double radius, double mitre_limit)
{
  assert(curve);
  double r1x = p1.x - vertex.x;
  double r1y = p1.y - vertex.y;
  double r2x = p2.x - vertex.x;
  double r2y = p2.y - vertex.y;
  double l1 = hypot(r1x, r1y);
  double l2 = hypot(r2x, r2y);
  if (l1 <= MEOS_GEOM_TOLERANCE || l2 <= MEOS_GEOM_TOLERANCE)
    return false;
  r1x /= l1;
  r1y /= l1;
  r2x /= l2;
  r2y /= l2;
  POINT2D intersection;
  if (! buffer_line_intersection(p1, r1x, r1y, p2, r2x, r2y, &intersection))
    return false;
  double length = hypot(intersection.x - vertex.x, intersection.y - vertex.y);
  if (length > radius * mitre_limit + MEOS_GEOM_TOLERANCE)
    return false;
  buffer_add_segment(curve, srid, p1, intersection);
  buffer_add_segment(curve, srid, intersection, p2);
  return true;
}

/**
 * @brief Return true if the two ends of a join are one point
 * @details The ends of a join are the offsets of one vertex along the normals
 * of the two edges meeting there, each constructed and rounded to the
 * coordinates it is written at. Where the edges turn by less than that rounding
 * resolves, the two ends lie within it of each other and the join between them
 * has no extent the coordinates can carry: written as an arc, its three rounded
 * points name a circle of another radius altogether, and written as a segment
 * it is a sliver whose direction is the rounding. The two pieces it would join
 * meet at one point instead.
 */
static bool
buffer_join_is_point(POINT2D p1, POINT2D p2)
{
  double tol = fmax(coordinate_tolerance(p1.x, p2.x),
    coordinate_tolerance(p1.y, p2.y));
  return hypot(p2.x - p1.x, p2.y - p1.y) <= tol;
}

/**
 * @brief Add a join between two offset segments
 * @details A join whose ends are one point (#buffer_join_is_point) adds
 * nothing, and the piece after it starts from the point the curve ends at
 * (#buffer_snap_to_curve_end), so the two pieces share that joint rather than
 * each placing it where its own arithmetic rounds to
 */
static void
buffer_add_join(LWCOMPOUND *curve, int32_t srid, POINT2D vertex, POINT2D p1,
  POINT2D p2, double radius, JoinStyle join_style, double mitre_limit,
  bool outer)
{
  assert(curve);
  if (buffer_join_is_point(p1, p2))
    return;
  /* The inner side of a turn is always joined by the intersection
   * of the two offset lines */
  if (! outer)
  {
    double r1x = p1.x - vertex.x;
    double r1y = p1.y - vertex.y;
    double r2x = p2.x - vertex.x;
    double r2y = p2.y - vertex.y;
    POINT2D intersection;
    if (buffer_line_intersection(p1, r1x, r1y, p2, r2x, r2y, &intersection))
    {
      buffer_add_segment(curve, srid, p1, intersection);
      buffer_add_segment(curve, srid, intersection, p2);
    }
    else
      buffer_add_segment(curve, srid, p1, p2);
    return;
  }

  switch (join_style)
  {
    case JOIN_ROUND:
    {
      double cross = buffer_cross(p1.x - vertex.x, p1.y - vertex.y,
        p2.x - vertex.x, p2.y - vertex.y);
      buffer_add_round_join(curve, srid, vertex, p1, p2, radius, cross > 0.0);
      break;
    }
    case JOIN_MITRE:
      if (! buffer_add_mitre_join(curve, srid, vertex, p1, p2, radius,
          mitre_limit))
        buffer_add_bevel_join(curve, srid, p1, p2);
      break;
    case JOIN_BEVEL:
      buffer_add_bevel_join(curve, srid, p1, p2);
      break;
  }
}

/**
 * @brief Add a round cap
 */
static void
buffer_add_round_cap(LWCOMPOUND *curve, int32_t srid, POINT2D center,
  POINT2D p1, POINT2D p2, double radius, bool ccw)
{
  assert(curve);
  double start_angle = atan2(p1.y - center.y, p1.x - center.x);
  double end_angle = atan2( p2.y - center.y, p2.x - center.x);
  buffer_add_arc(curve, srid, center.x, center.y, radius, start_angle,
    end_angle, ccw, &p1, &p2);
}

/**
 * @brief Add the cap at a free end of a line or a curve, as
 * #buffer_add_round_cap adds the round one
 * @details A flat cap is the segment between the two offsets. A square cap
 * goes on past the end by the distance, so its boundary is three segments: out
 * along one side, across, and back along the other.
 * @param[in,out] curve Curve to add the cap to
 * @param[in] srid SRID of the curve
 * @param[in] center End the cap is about
 * @param[in] p1,p2 Offsets of the end the cap goes from and to
 * @param[in] dx,dy Unit direction pointing out of the line at the end
 * @param[in] radius Distance
 * @param[in] cap_style Cap style
 */
static void
buffer_add_cap(LWCOMPOUND *curve, int32_t srid, POINT2D center, POINT2D p1,
  POINT2D p2, double dx, double dy, double radius, EndCapStyle cap_style)
{
  assert(curve);
  if (cap_style == ENDCAP_ROUND)
  {
    buffer_add_round_cap(curve, srid, center, p1, p2, radius, false);
    return;
  }
  if (cap_style == ENDCAP_SQUARE)
  {
    POINT2D c1 = { p1.x + dx * radius, p1.y + dy * radius };
    POINT2D c2 = { p2.x + dx * radius, p2.y + dy * radius };
    buffer_add_segment(curve, srid, p1, c1);
    buffer_add_segment(curve, srid, c1, c2);
    buffer_add_segment(curve, srid, c2, p2);
    return;
  }
  buffer_add_segment(curve, srid, p1, p2);
}

/**
 * @brief Return the points of a piece of a compound curve
 */
static POINTARRAY *
buffer_curve_points(const LWGEOM *geom)
{
  assert(geom);
  switch (geom->type)
  {
    case LINETYPE:
      return ((const LWLINE *) geom)->points;
    case CIRCSTRINGTYPE:
      return ((const LWCIRCSTRING *) geom)->points;
    default:
      return NULL;
  }
}

/**
 * @brief Weld every piece of a ring to the one before it, and the ring to
 * itself
 * @details Every piece of a ring is placed from the geometry it offsets, the
 * arcs from the trigonometry of their centre and radius, so the point one
 * piece ends on is the point the next one starts from only up to the rounding
 * of the arithmetic that places it. Two pieces meeting a rounding step apart
 * are not one boundary, and a ring whose ends differ by such a step is not a
 * ring: the reader of a linear ring compares its endpoints exactly and
 * refuses one that misses its start at all, and a joint that misses by the
 * same residue reads as the boundary crossing itself there.
 *
 * The point a piece starts from is therefore taken from the piece before it
 * rather than computed a second time, and the point the ring closes on from
 * the piece it starts with.
 * @param[in,out] ring Ring to weld
 */
static void
buffer_ring_weld(LWCOMPOUND *ring)
{
  assert(ring);
  if (ring->ngeoms == 0)
    return;
  POINTARRAY *first = buffer_curve_points(ring->geoms[0]);
  if (! first || first->npoints == 0)
    return;
  /* Every piece starts where the one before it ends */
  POINTARRAY *prev = first;
  for (uint32_t i = 1; i < ring->ngeoms; i++)
  {
    POINTARRAY *points = buffer_curve_points(ring->geoms[i]);
    if (! points || points->npoints == 0)
      return;
    POINT4D end;
    getPoint4d_p(prev, prev->npoints - 1, &end);
    ptarray_set_point4d(points, 0, &end);
    prev = points;
  }
  /* And the ring ends where it starts */
  POINT4D start;
  getPoint4d_p(first, 0, &start);
  ptarray_set_point4d(prev, prev->npoints - 1, &start);
}

/**
 * @brief Add a ring to a curve polygon, closed on the point it starts from
 * @param[in,out] poly Curve polygon the ring is added to
 * @param[in,out] ring Ring to add
 */
static void
buffer_curvepoly_add_ring(LWCURVEPOLY *poly, LWCOMPOUND *ring)
{
  assert(poly); assert(ring);
  buffer_ring_weld(ring);
  lwcurvepoly_add_ring(poly, lwcompound_as_lwgeom(ring));
}

/*****************************************************************************
 * Buffer intersection
 *****************************************************************************/

/**
 * @brief Return true if two buffer geometries have overlapping interiors
 * @details This is used to determine whether individual line buffers can
 * be returned independently or whether an overlay/union operation is needed.
 *
 * This first implementation performs a boundary intersection test.
 */
static bool
buffer_geometries_intersect(const LWGEOM *geom1, const LWGEOM *geom2)
{
  assert(geom1); assert(geom2);
  MeosArray *a1 = geom_extract_edges(geom1);
  MeosArray *a2 = geom_extract_edges(geom2);
  int n1 = (int) a1->count;
  int n2 = (int) a2->count;
  Edge **e1 = palloc(sizeof(Edge *) * n1);
  Edge **e2 = palloc(sizeof(Edge *) * n2);
  for (int i = 0; i < n1; i++)
    e1[i] = (Edge *) meos_array_get_intl(a1, i);
  for (int i = 0; i < n2; i++)
    e2[i] = (Edge *) meos_array_get_intl(a2, i);
  bool result = false;
  for (int i = 0; i < n1 && ! result; i++)
  {
    const Edge *a = e1[i];
    if (a->etype != EDGE_POLYSEG && a->etype != EDGE_POLYARC &&
        a->etype != EDGE_LINEARC && a->etype != EDGE_LINESEG)
      continue;
    for (int j = 0; j < n2; j++)
    {
      const Edge *b = e2[j];
      if (b->etype != EDGE_POLYSEG && b->etype != EDGE_POLYARC &&
          b->etype != EDGE_LINEARC && b->etype != EDGE_LINESEG)
        continue;

      /* Two edges whose boxes lie apart cannot meet. The band is the one the
       * meeting test itself works to: each Edge carries the tolerance
       * #edge_set_tolerance reads off its OWN coordinates, so the reject and
       * the kernel behind it ask one question. Bounding the reject tighter --
       * by an absolute MEOS_GEOM_TOLERANCE, which at projected coordinates is
       * orders of magnitude smaller -- discards pairs the kernel answers */
      double band = Max(Max(a->tol, b->tol), MEOS_GEOM_TOLERANCE);
      if (a->xmax < b->xmin - band ||
          b->xmax < a->xmin - band ||
          a->ymax < b->ymin - band ||
          b->ymax < a->ymin - band)
        continue;

      /* Line / line */
      if (a->etype == EDGE_LINESEG && b->etype == EDGE_LINESEG)
      {
        IntersectResult r = linesegm_intersect(a->x1, a->y1,
          a->x2, a->y2, b->x1, b->y1, b->x2, b->y2);
        if (r.type != INTERSECT_NONE)
        {
          result = true;
          break;
        }
      }

      /* Line / arc */
      else if (a->etype == EDGE_LINESEG && b->etype == EDGE_LINEARC)
      {
        double roots[2];
        int n = arcsegm_intersect(a->x1, a->y1, a->dx, a->dy, b, roots);
        if (n > 0)
        {
          result = true;
          break;
        }
      }

      /* Arc / line */
      else if (a->etype == EDGE_LINEARC && b->etype == EDGE_LINESEG)
      {
        double roots[2];
        int n = arcsegm_intersect(b->x1, b->y1, b->dx, b->dy, a, roots);
        if (n > 0)
        {
          result = true;
          break;
        }
      }

      /* Arc / arc */
      else if (a->etype == EDGE_LINEARC && b->etype == EDGE_LINEARC)
      {
        if (arcarc_intersect(a, b))
        {
          result = true;
          break;
        }
      }

      /* Polygon boundary / polygon boundary.
       * The existing edge engine represents polygon straight boundaries as
       * EDGE_POLYSEG and curved boundaries as EDGE_POLYARC. */
      else if (a->etype == EDGE_POLYSEG && b->etype == EDGE_POLYSEG)
      {
        IntersectResult r = linesegm_intersect(a->x1, a->y1,
          a->x2, a->y2, b->x1, b->y1, b->x2, b->y2);
        if (r.type != INTERSECT_NONE)
        {
          result = true;
          break;
        }
      }
      else if (a->etype == EDGE_POLYSEG && b->etype == EDGE_POLYARC)
      {
        double roots[2];
        int n = arcsegm_intersect(a->x1, a->y1, a->dx, a->dy, b, roots);
        if (n > 0)
        {
          result = true;
          break;
        }
      }
      else if (a->etype == EDGE_POLYARC && b->etype == EDGE_POLYSEG)
      {
        double roots[2];
        int n = arcsegm_intersect(b->x1, b->y1, b->dx, b->dy, a, roots);
        if (n > 0)
        {
          result = true;
          break;
        }
      }
      else if (a->etype == EDGE_POLYARC && b->etype == EDGE_POLYARC)
      {
        if (arcarc_intersect(a, b))
        {
          result = true;
          break;
        }
      }
    }
  }
  /* Clean up and return */
  pfree(e1); pfree(e2); edge_array_destroy(a1); edge_array_destroy(a2);
  return result;
}

/*****************************************************************************
 * Buffer boundary intersection
 *****************************************************************************/

/**
 * @brief Return true if two buffer boundary edges intersect
 * @details Uses the line and circular-arc intersection engines.
 */
static bool
buffer_edges_intersect(const Edge *e1, const Edge *e2)
{
  if (! e1 || ! e2)
    return false;

  /* Line / Line */
  if (e1->etype == EDGE_POLYSEG && e2->etype == EDGE_POLYSEG)
  {
    IntersectResult r = linesegm_intersect(e1->x1, e1->y1,
      e1->x2, e1->y2, e2->x1, e2->y1, e2->x2, e2->y2);
    return r.type != INTERSECT_NONE;
  }

  /* Line / Arc */
  if (e1->etype == EDGE_POLYSEG && e2->etype == EDGE_POLYARC)
  {
    double roots[2];
    int n = arcsegm_intersect(e1->x1, e1->y1, e1->dx, e1->dy, e2, roots);
    return n > 0;
  }

  /* Arc / Line */
  if (e1->etype == EDGE_POLYARC && e2->etype == EDGE_POLYSEG)
  {
    double roots[2];
    int n = arcsegm_intersect(e2->x1, e2->y1, e2->dx, e2->dy, e1, roots);
    return n > 0;
  }

  /* Arc / Arc */
  if (e1->etype == EDGE_POLYARC && e2->etype == EDGE_POLYARC)
    return arcarc_intersect(e1, e2);

  return false;
}

/**
 * @brief An edge of a boundary as the pair sweep orders it
 */
typedef struct
{
  double xmin;      /**< Left end of its box */
  double xmax;      /**< Right end of its box */
  double ymin;      /**< Bottom of its box */
  double ymax;      /**< Top of its box */
  uint32_t id;      /**< Position of the edge in its array */
} BufferSweepEdge;

/**
 * @brief Order the edges of a sweep by the left end of their box, then by
 * their position, which makes the order total
 */
static inline int
buffer_sweep_edge_cmp(const BufferSweepEdge *e1, const BufferSweepEdge *e2)
{
  if (e1->xmin < e2->xmin)
    return -1;
  if (e1->xmin > e2->xmin)
    return 1;
  return (e1->id < e2->id) ? -1 : (e1->id > e2->id) ? 1 : 0;
}

/* Sort the edges of a sweep with their order written into the sort, which
 * spends on the record itself what a sort reached through a comparator
 * pointer spends on the call and on moving the record a word at a time */
#define ST_SORT buffer_sweep_edge_sort
#define ST_ELEMENT_TYPE BufferSweepEdge
#define ST_COMPARE(a, b) buffer_sweep_edge_cmp(a, b)
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/**
 * @brief Return true if two sets of buffer edges intersect
 * @details The edges are extracted from the two geometries and tested pairwise
 * using the line/arc intersection functions.
 */
static bool
buffer_boundaries_intersect(const LWGEOM *geom1, const LWGEOM *geom2)
{
  assert(geom1); assert(geom2);
  MeosArray *a1 = geom_extract_edges(geom1);
  MeosArray *a2 = geom_extract_edges(geom2);
  uint32_t n1 = a1->count;
  uint32_t n2 = a2->count;
  const Edge *all1 = (const Edge *) a1->elems;
  const Edge *all2 = (const Edge *) a2->elems;
  /* Whether any pair meets does not depend on the order the pairs are met
   * in, so the edges of both sets are swept together by the left end of
   * their box and only the pairs of one edge of each set whose boxes may
   * meet are read, as #buffer_edge_pairs reads the pairs of one set */
  uint32_t nsweep = n1 + n2;
  BufferSweepEdge *sweep = palloc(sizeof(BufferSweepEdge) * Max(nsweep, 1u));
  double bandmax = MEOS_GEOM_TOLERANCE;
  for (uint32_t k = 0; k < nsweep; k++)
  {
    const Edge *e = (k < n1) ? &all1[k] : &all2[k - n1];
    sweep[k].xmin = e->xmin; sweep[k].xmax = e->xmax;
    sweep[k].ymin = e->ymin; sweep[k].ymax = e->ymax;
    sweep[k].id = k;
    bandmax = Max(bandmax, e->tol);
  }
  buffer_sweep_edge_sort(sweep, nsweep);
  bool result = false;
  for (uint32_t a = 0; a < nsweep && ! result; a++)
  {
    for (uint32_t b = a + 1; b < nsweep; b++)
    {
      if (sweep[a].xmax < sweep[b].xmin - bandmax)
        break;
      /* A pair is one edge of each set */
      if ((sweep[a].id < n1) == (sweep[b].id < n1))
        continue;
      if (sweep[a].ymax < sweep[b].ymin - bandmax ||
          sweep[b].ymax < sweep[a].ymin - bandmax)
        continue;
      uint32_t i = Min(sweep[a].id, sweep[b].id);
      uint32_t j = Max(sweep[a].id, sweep[b].id) - n1;
      const Edge *e1 = &all1[i];
      const Edge *e2 = &all2[j];
      /* Two edges whose boxes lie apart cannot meet. The band is the one the
       * meeting test itself works to: each Edge carries the tolerance
       * #edge_set_tolerance reads off its OWN coordinates, so the reject and
       * the kernel behind it ask one question. Bounding the reject tighter --
       * by an absolute MEOS_GEOM_TOLERANCE, which at projected coordinates is
       * orders of magnitude smaller -- discards pairs the kernel answers */
      double band = Max(Max(e1->tol, e2->tol), MEOS_GEOM_TOLERANCE);
      if (e1->xmax < e2->xmin - band ||
          e2->xmax < e1->xmin - band ||
          e1->ymax < e2->ymin - band ||
          e2->ymax < e1->ymin - band)
        continue;
      if (buffer_edges_intersect(e1, e2))
      {
        result = true;
        break;
      }
    }
  }
  pfree(sweep);
  edge_array_destroy(a1); edge_array_destroy(a2);
  return result;
}

/*****************************************************************************
 * Buffer areal union
 *****************************************************************************/

/**
 * @brief Return a representative point of an areal geometry
 * @details The returned point is taken from the first boundary edge.
 * It is only used for containment tests and is therefore subsequently
 * verified against the complete geometry.
 */
static bool
buffer_areal_representative_point(const LWGEOM *geom, double *x, double *y)
{
  assert(geom); assert(x); assert(y);
  MeosArray *arr = geom_extract_edges(geom);
  if (arr->count == 0)
  {
    edge_array_destroy(arr);
    return false;
  }
  const Edge *edge = (const Edge *) meos_array_get_intl(arr, 0);
  if (edge->etype == EDGE_POLYSEG || edge->etype == EDGE_LINESEG)
  {
    *x = (edge->x1 + edge->x2) * 0.5;
    *y = (edge->y1 + edge->y2) * 0.5;
  }
  else if (edge->etype == EDGE_POLYARC || edge->etype == EDGE_LINEARC)
  {
    double sweep = arc_span_sweep(edge->ext->theta0, edge->ext->theta1, edge->ext->ccw);
    double theta = edge->ext->ccw ? edge->ext->theta0 + sweep * 0.5 :
      edge->ext->theta0 - sweep * 0.5;
    *x = edge->ext->cx + edge->ext->radius * cos(theta);
    *y = edge->ext->cy + edge->ext->radius * sin(theta);
  }
  else
  {
    edge_array_destroy(arr);
    return false;
  }
  edge_array_destroy(arr);
  return true;
}

/**
 * @brief Return true if the area the edges of an areal geometry bound
 * contains a point in its interior, a point on the boundary not being in it
 */
static bool
buffer_edges_contain_point(Edge **edges, int nedges, double x, double y)
{
  if (nedges == 0)
    return false;
  if (relate_point_on_boundary(x, y, edges, nedges, false))
    return false;
  return point_in_polygon(x, y, edges, nedges);
}

/**
 * @brief Return true if an areal geometry contains a point in its interior
 * @details This function deliberately treats boundary points as not being
 * interior. It is therefore suitable for determining strict containment.
 */
static bool
buffer_areal_contains_point(const LWGEOM *geom, double x, double y)
{
  assert(geom);
  MeosArray *arr = geom_extract_edges(geom);
  int nedges = (int) arr->count;
  Edge **edges = palloc(sizeof(Edge *) * Max(nedges, 1));
  for (int i = 0; i < nedges; i++)
    edges[i] = (Edge *) meos_array_get_intl(arr, i);
  bool result = buffer_edges_contain_point(edges, nedges, x, y);
  pfree(edges); edge_array_destroy(arr);
  return result;
}

/**
 * @brief Return true if an areal geometry completely contains another areal
 * geometry
 * @details This is an exact containment test for the supported geometry
 * representation. The boundary intersection test is performed first so
 * that touching geometries are not classified as containment.
 */
static bool
buffer_areal_contains(const LWGEOM *outer, const LWGEOM *inner)
{
  assert(outer); assert(inner);
  double x, y;
  if (! buffer_areal_representative_point(inner, &x, &y))
    return false;
  /* If the representative point is not in the interior, the inner
   * geometry cannot be strictly contained */
  if (! buffer_areal_contains_point(outer, x, y))
    return false;
  /* Verify that no boundary of the inner geometry intersects the
   * boundary of the outer geometry */
  if (buffer_geometries_intersect(outer, inner))
    return false;
  return true;
}

/**
 * @brief Construct a MULTISURFACE from two disjoint areal geometries
 */
static LWGEOM *
buffer_areal_collection(const LWGEOM *geom1, const LWGEOM *geom2)
{
  assert(geom1); assert(geom2);
  int32_t srid = lwgeom_get_srid(geom1);
  LWGEOM **geoms = palloc(sizeof(LWGEOM *) * 2);
  /* The caller releases both operands once it holds the answer, and
   * lwgeom_clone shares their point arrays rather than copying them */
  geoms[0] = lwgeom_clone_deep(geom1);
  geoms[1] = lwgeom_clone_deep(geom2);
  LWCOLLECTION *result = lwcollection_construct(MULTISURFACETYPE, srid,
    NULL, 2, geoms);
  return lwcollection_as_lwgeom(result);
}

/**
 * @brief Union two crossing buffer geometries while preserving circular arcs
 * @details The implementation is defined later in this file.
 */
static LWGEOM *
buffer_union_crossing(const LWGEOM *geom1, const LWGEOM *geom2,
  bool *touching);

/**
 * @brief Return whether a geometry covers a hole of another one
 * @details A hole is not part of the surface carrying it, so a geometry that
 * covers one adds area to it. Where the two boundaries do not cross, one point
 * of the hole's own ring says where the whole ring lies, and a hole the inner
 * geometry reaches at all is a hole it contains entirely.
 */
static bool
buffer_covers_hole(const LWGEOM *hole, const LWGEOM *inner)
{
  assert(hole); assert(inner);
  double hx, hy;
  if (! buffer_areal_representative_point(hole, &hx, &hy))
    return false;
  return buffer_areal_contains_point(inner, hx, hy);
}

/**
 * @brief Return a surface with every hole another geometry fills removed
 * @details The union of a surface with one that lies inside it is the surface
 * itself, except where the inner one covers a hole: the hole belongs to
 * neither until then, and covering it joins it to the surface around it. The
 * inner geometry's boundary does not cross the outer one's, so it contains
 * every hole it reaches, and dropping that hole's ring is the whole of the
 * union.
 * @return A deep copy of @p outer carrying only the holes @p inner leaves
 * empty, and NULL where @p outer is not a surface this understands
 */
static LWGEOM *
buffer_outer_without_filled_holes(const LWGEOM *outer, const LWGEOM *inner,
  int32_t srid)
{
  assert(outer); assert(inner);
  if (outer->type == MULTISURFACETYPE || outer->type == COLLECTIONTYPE)
  {
    const LWCOLLECTION *col = (const LWCOLLECTION *) outer;
    LWCOLLECTION *result = lwcollection_construct_empty(outer->type, srid,
      0, 0);
    for (uint32_t i = 0; i < col->ngeoms; i++)
    {
      LWGEOM *part = col->geoms[i] ?
        buffer_outer_without_filled_holes(col->geoms[i], inner, srid) : NULL;
      if (! part)
      {
        lwgeom_free(lwcollection_as_lwgeom(result));
        return NULL;
      }
      lwcollection_add_lwgeom(result, part);
    }
    return lwcollection_as_lwgeom(result);
  }
  if (outer->type == CURVEPOLYTYPE)
  {
    const LWCURVEPOLY *poly = (const LWCURVEPOLY *) outer;
    if (poly->nrings == 0)
      return lwgeom_clone_deep(outer);
    LWCURVEPOLY *result = lwcurvepoly_construct_empty(srid, 0, 0);
    lwcurvepoly_add_ring(result, lwgeom_clone_deep(poly->rings[0]));
    for (uint32_t i = 1; i < poly->nrings; i++)
    {
      if (! poly->rings[i] || buffer_covers_hole(poly->rings[i], inner))
        continue;
      lwcurvepoly_add_ring(result, lwgeom_clone_deep(poly->rings[i]));
    }
    return lwcurvepoly_as_lwgeom(result);
  }
  return NULL;
}

/**
 * @brief Return the union of two areal geometries for the disjoint/containment
 * cases
 * @details The following cases are handled exactly:
 *   A disjoint B: MULTISURFACE(A, B)
 *   A contains B: A
 *   B contains A: B
 * Boundary-touching and boundary-crossing cases are deliberately not
 * handled by this slice because they require boundary noding and face
 * extraction.
 */
static LWGEOM *
buffer_areal_union_simple(const LWGEOM *geom1, const LWGEOM *geom2,
  bool *touching)
{
  assert(geom1); assert(geom2); assert(touching);
  *touching = false;

  /* One inside the other: the answer is the outer surface, and the holes of
   * it that the inner one covers are joined to the surface around them */
  int32_t srid = lwgeom_get_srid(geom1);
  if (buffer_areal_contains(geom1, geom2))
  {
    LWGEOM *filled = buffer_outer_without_filled_holes(geom1, geom2, srid);
    return filled ? filled : lwgeom_clone_deep(geom1);
  }
  if (buffer_areal_contains(geom2, geom1))
  {
    LWGEOM *filled = buffer_outer_without_filled_holes(geom2, geom1, srid);
    return filled ? filled : lwgeom_clone_deep(geom2);
  }

  /* If the boundaries do not intersect, the geometries are disjoint */
  if (! buffer_geometries_intersect(geom1, geom2))
    return buffer_areal_collection(geom1, geom2);

  /* The boundaries intersect. Try the curved-boundary union.
   * At this stage #buffer_union_crossing() handles the case where
   * the boundaries cross at discrete intersection points and the
   * resulting exterior boundary consists of one connected component.
   * More difficult cases, such as coincident boundaries, touching
   * boundaries, and multiple resulting rings, return @p NULL
   * and will be handled by subsequent overlay slices. */
  return buffer_union_crossing(geom1, geom2, touching);
}

/*****************************************************************************
 * Buffer overlay - boundary intersection detection
 *****************************************************************************/

/**
 * @brief Return true if an edge belongs to a buffer boundary
 * @details Buffer boundaries can contain both straight segments and exact
 * circular arcs. The existing buffer implementation represents round joins
 * and caps using CircularStrings, which are exposed by geom_extract_edges()
 * as EDGE_POLYSEG and EDGE_POLYARC edges.
 */
static bool
buffer_is_boundary_edge(const Edge *edge)
{
  assert(edge);
  return edge->etype == EDGE_POLYSEG || edge->etype == EDGE_POLYARC;
}

/**
 * @brief Return the dimension of an intersection between two buffer edges
 * @return Return 0 if the intersection is a point, 1 if the intersection is a
 * curve, -1 if there is no intersection.
 */
static int
buffer_boundary_intersection(const Edge *e1, const Edge *e2)
{
  assert(e1); assert(e2);

  /* Straight segment / straight segment */
  if (e1->etype == EDGE_POLYSEG && e2->etype == EDGE_POLYSEG)
  {
    IntersectResult result = linesegm_intersect(e1->x1, e1->y1,
      e1->x2, e1->y2, e2->x1, e2->y1, e2->x2, e2->y2);
    if (result.type == INTERSECT_OVERLAP)
      return 1;
    if (result.type == INTERSECT_POINT)
      return 0;
    return -1;
  }

  /* Straight segment / circular arc */
  if (e1->etype == EDGE_POLYSEG && e2->etype == EDGE_POLYARC)
  {
    double roots[2];
    int n = arcsegm_intersect(e1->x1, e1->y1, e1->dx, e1->dy, e2, roots);
    return n > 0 ? 0 : -1;
  }

  /* Circular arc / straight segment */
  if (e1->etype == EDGE_POLYARC && e2->etype == EDGE_POLYSEG)
  {
    double roots[2];
    int n = arcsegm_intersect(e2->x1, e2->y1, e2->dx, e2->dy, e1, roots);
    return n > 0 ? 0 : -1;
  }

  /* Circular arc / circular arc */
  if (e1->etype == EDGE_POLYARC && e2->etype == EDGE_POLYARC)
  {
    return arcarc_intersect(e1, e2) ? 0 : -1;
  }

  return -1;
}


/**
 * @brief Return true if two coordinate pairs are the same topological node
 */
static inline bool
buffer_nodes_equal(double x1, double y1, double x2, double y2)
{
  return fabs(x1 - x2) <= MEOS_GEOM_TOLERANCE && fabs(y1 - y2) <= MEOS_GEOM_TOLERANCE;
}

/**
 * @brief A pair of edges, by their positions, the first below the second
 */
typedef struct
{
  uint32_t i;       /**< Position of the first edge */
  uint32_t j;       /**< Position of the second edge */
} BufferEdgePair;

static BufferEdgePair *buffer_edge_pairs_sort(BufferEdgePair *pairs,
  uint32_t count, uint32_t n);

/**
 * @brief Pairs of edges of two sets below which reading every pair costs less
 * than sweeping them, the rule #BUFFER_LOCATOR_INDEX_MIN_PAIRS states for an
 * index
 */
#define BUFFER_SWEEP_MIN_PAIRS 256

/**
 * @brief Pieces of two boundaries below which an overlay reads the side of
 * every piece it keeps rather than of those #buffer_frame_where_read() finds
 * the walk consults
 */
#define BUFFER_FRAME_MIN_PIECES 64

/**
 * @brief Return the pairs of boundary edges whose boxes may meet within the
 * band the meeting test reads, in the order a walk over every pair meets them
 * @details A walk over every pair of edges costs the square of their number
 * while the pairs whose boxes meet are few. Sorting the edges by the left end
 * of their box, the edges a given one can meet follow it until the left end
 * of one passes its right end by the widest band any pair reads, and none
 * after that can. THE SWEEP IS A FILTER AND NEVER A TEST: it keeps every pair
 * the caller's own box test keeps, since the band it stops at is no narrower
 * than the band of any pair and a subtraction rounds monotonically, and the
 * caller still decides each pair it returns. The pairs are returned sorted by
 * their positions, so a caller whose answer depends on the order it meets
 * them in meets them in the order of the walk it replaces.
 * @param[in] all Edges, held in place
 * @param[in] n Number of edges
 * @param[out] npairs Number of pairs returned
 * @return The pairs, to be freed by the caller, or @p NULL when there are none
 */
static BufferEdgePair *
buffer_edge_pairs(const Edge *all, uint32_t n, uint32_t *npairs)
{
  assert(all || n == 0); assert(npairs);
  *npairs = 0;
  BufferSweepEdge *sweep = palloc(sizeof(BufferSweepEdge) * Max(n, 1u));
  uint32_t nsweep = 0;
  double bandmax = MEOS_GEOM_TOLERANCE;
  for (uint32_t i = 0; i < n; i++)
  {
    if (! buffer_is_boundary_edge(&all[i]))
      continue;
    sweep[nsweep].xmin = all[i].xmin;
    sweep[nsweep].xmax = all[i].xmax;
    sweep[nsweep].ymin = all[i].ymin;
    sweep[nsweep].ymax = all[i].ymax;
    sweep[nsweep].id = i;
    nsweep++;
    bandmax = Max(bandmax, all[i].tol);
  }
  buffer_sweep_edge_sort(sweep, nsweep);
  uint32_t maxpairs = Max(nsweep, 16u), count = 0;
  BufferEdgePair *pairs = palloc(sizeof(BufferEdgePair) * maxpairs);
  for (uint32_t a = 0; a < nsweep; a++)
  {
    for (uint32_t b = a + 1; b < nsweep; b++)
    {
      if (sweep[a].xmax < sweep[b].xmin - bandmax)
        break;
      /* The boxes apart along y are dropped at the same widest band */
      if (sweep[a].ymax < sweep[b].ymin - bandmax ||
          sweep[b].ymax < sweep[a].ymin - bandmax)
        continue;
      if (count == maxpairs)
      {
        maxpairs *= 2;
        pairs = repalloc(pairs, sizeof(BufferEdgePair) * maxpairs);
      }
      uint32_t i = sweep[a].id, j = sweep[b].id;
      pairs[count].i = Min(i, j);
      pairs[count].j = Max(i, j);
      count++;
    }
  }
  pfree(sweep);
  if (count == 0)
  {
    pfree(pairs);
    return NULL;
  }
  *npairs = count;
  return buffer_edge_pairs_sort(pairs, count, n);
}

/**
 * @brief Put pairs of edges in the order a walk over every pair meets them
 * @details The ordering #buffer_edge_pairs() gives the pairs of one set, read
 * out of it so that #buffer_edge_pairs_across() gives the same to two
 * @param[in] pairs Pairs, consumed
 * @param[in] count Number of pairs, at least one
 * @param[in] n Number of places the first edge of a pair can take
 * @return The sorted pairs, to be freed by the caller
 */
static BufferEdgePair *
buffer_edge_pairs_sort(BufferEdgePair *pairs, uint32_t count, uint32_t n)
{
  assert(pairs); assert(count > 0);
  /* The pairs are put in the order of the walk by their first edge, counted
   * and placed, then by their second within each first, which a handful of
   * pairs share */
  uint32_t *start = palloc0(sizeof(uint32_t) * (n + 1));
  for (uint32_t k = 0; k < count; k++)
    start[pairs[k].i + 1]++;
  for (uint32_t i = 0; i < n; i++)
    start[i + 1] += start[i];
  BufferEdgePair *sorted = palloc(sizeof(BufferEdgePair) * count);
  uint32_t *fill = palloc(sizeof(uint32_t) * Max(n, 1u));
  memcpy(fill, start, sizeof(uint32_t) * n);
  for (uint32_t k = 0; k < count; k++)
    sorted[fill[pairs[k].i]++] = pairs[k];
  for (uint32_t i = 0; i < n; i++)
  {
    for (uint32_t k = start[i] + 1; k < start[i + 1]; k++)
    {
      BufferEdgePair p = sorted[k];
      uint32_t m = k;
      while (m > start[i] && sorted[m - 1].j > p.j)
      {
        sorted[m] = sorted[m - 1];
        m--;
      }
      sorted[m] = p;
    }
  }
  pfree(pairs); pfree(start); pfree(fill);
  return sorted;
}

/**
 * @brief Return the pairs of one edge of each of two sets whose boxes may
 * meet, in the order a walk over the first set, and for each of its edges over
 * the second, meets them
 * @details The sweep of #buffer_edge_pairs() over the edges of both sets
 * together, as #buffer_boundaries_intersect() sweeps them, keeping the pairs
 * that take one edge from each. Every edge is swept, whatever its type, so
 * that one sweep serves the callers that read every pair and those that read
 * the pairs of boundary edges alone. Where the two sets are small enough that
 * reading every pair costs less than sorting them, every pair is returned
 * instead: the caller's own box test decides each pair either way, so the two
 * routes answer alike
 * @param[in] a1,a2 Edges of the two sets
 * @param[out] npairs Number of pairs returned
 * @return The pairs, the first edge of each a place in @p a1 and the second a
 * place in @p a2, to be freed by the caller, or @p NULL when there are none
 */
static BufferEdgePair *
buffer_edge_pairs_across(const MeosArray *a1, const MeosArray *a2,
  uint32_t *npairs)
{
  assert(a1); assert(a2); assert(npairs);
  *npairs = 0;
  uint32_t n1 = a1->count, n2 = a2->count;
  const Edge *all1 = (const Edge *) a1->elems;
  const Edge *all2 = (const Edge *) a2->elems;
  if (n1 == 0 || n2 == 0)
    return NULL;
  uint32_t count = 0;
  BufferEdgePair *pairs;
  if ((double) n1 * (double) n2 < BUFFER_SWEEP_MIN_PAIRS)
  {
    /* Every pair, in the order of the walk */
    pairs = palloc(sizeof(BufferEdgePair) * n1 * n2);
    for (uint32_t i = 0; i < n1; i++)
      for (uint32_t j = 0; j < n2; j++)
      {
        pairs[count].i = i;
        pairs[count].j = j;
        count++;
      }
    *npairs = count;
    return pairs;
  }
  uint32_t nsweep = 0;
  BufferSweepEdge *sweep = palloc(sizeof(BufferSweepEdge) * (n1 + n2));
  double bandmax = MEOS_GEOM_TOLERANCE;
  for (uint32_t k = 0; k < n1 + n2; k++)
  {
    const Edge *e = (k < n1) ? &all1[k] : &all2[k - n1];
    sweep[nsweep].xmin = e->xmin; sweep[nsweep].xmax = e->xmax;
    sweep[nsweep].ymin = e->ymin; sweep[nsweep].ymax = e->ymax;
    sweep[nsweep].id = k;
    nsweep++;
    bandmax = Max(bandmax, e->tol);
  }
  buffer_sweep_edge_sort(sweep, nsweep);
  uint32_t maxpairs = Max(nsweep, 16u);
  pairs = palloc(sizeof(BufferEdgePair) * maxpairs);
  for (uint32_t a = 0; a < nsweep; a++)
  {
    for (uint32_t b = a + 1; b < nsweep; b++)
    {
      if (sweep[a].xmax < sweep[b].xmin - bandmax)
        break;
      /* A pair is one edge of each set */
      if ((sweep[a].id < n1) == (sweep[b].id < n1))
        continue;
      if (sweep[a].ymax < sweep[b].ymin - bandmax ||
          sweep[b].ymax < sweep[a].ymin - bandmax)
        continue;
      if (count == maxpairs)
      {
        maxpairs *= 2;
        pairs = repalloc(pairs, sizeof(BufferEdgePair) * maxpairs);
      }
      pairs[count].i = Min(sweep[a].id, sweep[b].id);
      pairs[count].j = Max(sweep[a].id, sweep[b].id) - n1;
      count++;
    }
  }
  pfree(sweep);
  if (count == 0)
  {
    pfree(pairs);
    return NULL;
  }
  *npairs = count;
  return buffer_edge_pairs_sort(pairs, count, n1);
}

/**
 * @brief Return true if any pair of edges of two sets meets
 * @details #buffer_boundaries_intersect() over the pairs
 * #buffer_edge_pairs_across() returns, which holds every pair whose boxes may
 * meet, so the two answer alike
 * @param[in] a1,a2 Edges of the two sets
 * @param[in] pairs,npairs The pairs
 */
static bool
buffer_pairs_meet(const MeosArray *a1, const MeosArray *a2,
  const BufferEdgePair *pairs, uint32_t npairs)
{
  assert(a1); assert(a2);
  for (uint32_t p = 0; p < npairs; p++)
  {
    const Edge *e1 = (const Edge *) meos_array_get_intl(a1, (int) pairs[p].i);
    const Edge *e2 = (const Edge *) meos_array_get_intl(a2, (int) pairs[p].j);
    /* The band the meeting test itself works to, as
     * #buffer_boundaries_intersect() reads it */
    double band = Max(Max(e1->tol, e2->tol), MEOS_GEOM_TOLERANCE);
    if (e1->xmax < e2->xmin - band ||
        e2->xmax < e1->xmin - band ||
        e1->ymax < e2->ymin - band ||
        e2->ymax < e1->ymin - band)
      continue;
    if (buffer_edges_intersect(e1, e2))
      return true;
  }
  return false;
}

/**
 * @brief Return true if a boundary read as edges crosses itself
 * @details Two edges of one ring that are not consecutive must not meet: an
 * offset ring that crosses itself does not bound a surface, and resolving it
 * into the surfaces it does bound needs the boundary overlay. Consecutive
 * edges meet at the node they share by construction and are skipped.
 *
 * The edges come from the caller because a caller that goes on to resolve the
 * ring holds them already, and reading them a second time off the same
 * geometry answers what the first reading answers. This is the pair
 * #buffer_edges_contain_point and #buffer_areal_contains_point make of the
 * same question: the worker takes the edges, and the wrapper below reads them
 * for a caller that holds none.
 */
static bool
buffer_edges_self_intersect(const MeosArray *edges)
{
  assert(edges);
  bool result = false;
  /* Whether any pair meets does not depend on the order the pairs are met
   * in, so only the pairs whose boxes may meet are read */
  const Edge *all = (const Edge *) edges->elems;
  uint32_t npairs;
  BufferEdgePair *pairs = buffer_edge_pairs(all, (uint32_t) edges->count,
    &npairs);
  for (uint32_t k = 0; k < npairs && ! result; k++)
  {
    const Edge *e1 = &all[pairs[k].i];
    const Edge *e2 = &all[pairs[k].j];
    /* Only two consecutive edges meet by construction, which is where the
     * end of one is the start of the other. Two that share a start or an
     * end point instead meet where the boundary touches itself. */
    if (buffer_nodes_equal(e1->x2, e1->y2, e2->x1, e2->y1) ||
        buffer_nodes_equal(e2->x2, e2->y2, e1->x1, e1->y1))
      continue;
    /* Two edges whose boxes lie apart cannot meet, read at the band the
     * meeting test itself works to */
    double band = Max(Max(e1->tol, e2->tol), MEOS_GEOM_TOLERANCE);
    if (e1->xmax < e2->xmin - band ||
        e2->xmax < e1->xmin - band ||
        e1->ymax < e2->ymin - band ||
        e2->ymax < e1->ymin - band)
      continue;
    if (buffer_boundary_intersection(e1, e2) >= 0)
      result = true;
  }
  if (pairs)
    pfree(pairs);
  return result;
}

/**
 * @brief Return true if the boundary of a geometry crosses itself
 * @details Reads the geometry as edges and asks #buffer_edges_self_intersect,
 * for a caller holding no edges of its own, as #buffer_areal_contains_point
 * reads them for #buffer_edges_contain_point
 */
static bool
buffer_boundary_self_intersects(const LWGEOM *geom)
{
  assert(geom);
  MeosArray *edges = geom_extract_edges(geom);
  if (! edges)
    return false;
  bool result = buffer_edges_self_intersect(edges);
  edge_array_destroy(edges);
  return result;
}

/*****************************************************************************
 * Buffer overlay - buffer piece geometry
 *****************************************************************************/

/**
 * @brief Return the parametric position of a point on a straight piece
 * @details The returned parameter is approximately in [0,1].
 */
static double
buffer_segment_parameter(const Edge *piece, double x, double y)
{
  assert(piece); assert(piece->etype == EDGE_POLYSEG);
  double dx = piece->x2 - piece->x1;
  double dy = piece->y2 - piece->y1;
  if (fabs(dx) >= fabs(dy))
  {
    if (fabs(dx) <= MEOS_GEOM_TOLERANCE)
      return 0.0;
    return (x - piece->x1) / dx;
  }
  if (fabs(dy) <= MEOS_GEOM_TOLERANCE)
    return 0.0;
  return (y - piece->y1) / dy;
}

/*****************************************************************************
 * Buffer overlay - containment detection
 *****************************************************************************/

/**
 * @brief Return a representative point on a buffer boundary
 * @details The returned point is guaranteed to lie on the first usable
 * boundary edge. For a circular arc, the midpoint of the arc is used.
 * For a straight segment, its midpoint is used.
 * @note The point is intentionally obtained from the edge
 * representation.
 */
static bool
buffer_boundary_representative_point(const LWGEOM *geom, double *x, double *y)
{
  assert(geom); assert(x); assert(y);
  MeosArray *edges = geom_extract_edges(geom);
  for (uint32_t i = 0; i < edges->count; i++)
  {
    const Edge *edge = (const Edge *) meos_array_get_intl(edges, i);
    if (! buffer_is_boundary_edge(edge))
      continue;

    if (edge->etype == EDGE_POLYSEG)
    {
      *x = (edge->x1 + edge->x2) * 0.5;
      *y = (edge->y1 + edge->y2) * 0.5;
      edge_array_destroy(edges);
      return true;
    }

    if (edge->etype == EDGE_POLYARC)
    {
      double sweep = arc_span_sweep(edge->ext->theta0, edge->ext->theta1,
        edge->ext->ccw);
      if (sweep <= MEOS_GEOM_TOLERANCE)
        continue;
      double theta;
      if (edge->ext->ccw)
        theta = edge->ext->theta0 + sweep * 0.5;
      else
        theta = edge->ext->theta0 - sweep * 0.5;
      *x = edge->ext->cx + edge->ext->radius * cos(theta);
      *y = edge->ext->cy + edge->ext->radius * sin(theta);
      edge_array_destroy(edges);
      return true;
    }
  }

  edge_array_destroy(edges);
  return false;
}

/**
 * @brief Return a small displacement suitable for probing around a boundary
 */
static double
buffer_containment_epsilon(const LWGEOM *geom)
{
  assert(geom);
  const GBOX *box = lwgeom_get_bbox(geom);
  if (box)
  {
    double dx = box->xmax - box->xmin;
    double dy = box->ymax - box->ymin;
    double scale = fmax(dx, dy);
    if (scale > MEOS_GEOM_TOLERANCE)
      return fmax(scale * MEOS_EPSILON, MEOS_GEOM_TOLERANCE * 10.0);
  }
  return MEOS_GEOM_TOLERANCE * 10.0;
}

/**
 * @brief Return the normal direction of a buffer boundary edge
 * @details The function returns both possible normals because the
 * orientation of an arbitrary buffer boundary cannot be assumed here.
 */
static bool
buffer_edge_normals(const Edge *edge, double *nx, double *ny)
{
  assert(edge); assert(nx); assert(ny);

  if (edge->etype == EDGE_POLYSEG)
  {
    double dx = edge->x2 - edge->x1;
    double dy = edge->y2 - edge->y1;
    double length = hypot(dx, dy);
    if (length <= MEOS_GEOM_TOLERANCE)
      return false;
    *nx = -dy / length;
    *ny = dx / length;
    return true;
  }

  if (edge->etype == EDGE_POLYARC)
  {
    /* Use the radial direction at the middle of the arc */
    double sweep = arc_span_sweep(edge->ext->theta0, edge->ext->theta1, edge->ext->ccw);
    if (sweep <= MEOS_GEOM_TOLERANCE)
      return false;
    double theta;
    if (edge->ext->ccw)
      theta = edge->ext->theta0 + sweep * 0.5;
    else
      theta = edge->ext->theta0 - sweep * 0.5;
    double rx = cos(theta);
    double ry = sin(theta);
    /* Radial direction is normal to the circular arc */
    *nx = rx;
    *ny = ry;
    return true;
  }
  return false;
}

/**
 * @brief The edges of one geometry, extracted once and reused by every point
 * located against it
 * @details Locating a point needs the whole edge set, and the overlay locates
 * MANY points against each of its two operands: a midpoint per piece to place
 * it, and up to eight more per coincident piece to find which side each
 * interior lies on. Extracting per point makes that cost pieces x edges, while
 * the answer extraction gives is the same every time. Holding it per operand
 * makes it edges + pieces.
 *
 * The extraction is LAZY -- deferred to the first point actually asked --
 * because a pair the overlay resolves without locating anything must not pay
 * for a set nobody reads. What it reads them into is the same #RelateEdges the
 * relate engine builds, so a question big enough to be worth an index is
 * answered out of one on the same terms, and one that is not reads the array
 * whole exactly as before
 */
/**
 * @brief Points located times edges at which a BufferLocator indexes its
 * edges
 * @details A buffer locates its points against the rings it is building, a few
 * hundred edges asked a few hundred points, where the relate engine's own
 * threshold leaves every point scanning every edge. The index costs a packing
 * of the edges once, which a hundred points against a hundred edges repay
 */
#define BUFFER_LOCATOR_INDEX_MIN_PAIRS 10000

typedef struct
{
  const LWGEOM *geom;   /**< The geometry points are located against */
  MeosArray *arr;       /**< Its edges, NULL until the first point asks */
  bool borrowed;        /**< True where @p arr is the caller's, not freed */
  Edge **edges;         /**< Pointers into @p arr, in its order */
  RelateEdges re;       /**< The edges and what reading them selectively needs */
  int npoints;          /**< Points the caller expects to locate against it */
  int nlocated;         /**< Points located against it so far */
  bool ready;           /**< True once @p re holds the edges */
} BufferLocator;

/**
 * @brief The rings an operand's boundary edges draw, for reading the side of
 * their pieces once per ring
 * @details See #buffer_ask_answer_left()
 */
typedef struct
{
  const MeosArray *edges;  /**< The operand's edges, as extracted */
  uint32_t *bnd;           /**< Places in @p edges of its boundary edges, in
                                the order they are extracted */
  int32_t *start;          /**< First boundary edge of each ring */
  int32_t *end;            /**< One past the last boundary edge of each ring */
  int8_t *simple;          /**< Each ring shown simple (1), not shown (0), or
                                not yet read (-1) */
  int8_t *side;            /**< The side the operand's interior lies on of
                                each ring's pieces, 0 left and 1 right, or -1
                                where it is not read */
  int32_t *nasks;          /**< Sides each ring has to read */
  int nrings;              /**< Number of rings */
} BufferOperandRings;

/**
 * @brief The side of a selected piece the overlay has still to read
 * @details See #buffer_frame_where_read()
 */
typedef struct
{
  uint32_t index;       /**< The piece, as its place among the selected */
  BufferLocator *own;   /**< The geometry the piece bounds */
  BufferOperandRings *rings; /**< The rings of that geometry @nullable */
  int32_t ring;         /**< The ring the piece is cut from, -1 where it is not
                             known */
} BufferSideAsk;

/**
 * @brief Prepare to locate points against a geometry, reading none of it yet
 * @param[out] loc Locator to prepare
 * @param[in] geom Geometry points are located against
 * @param[in] npoints How many points the caller expects to locate against it,
 * which together with the edge count is what decides whether an index earns
 * its build -- the product is the work an index removes, which is the rule
 * #relate_edges_init states for its own two arrays
 */
static void
buffer_locator_make(BufferLocator *loc, const LWGEOM *geom, int npoints)
{
  assert(loc); assert(geom);
  loc->geom = geom;
  loc->arr = NULL;
  loc->borrowed = false;
  loc->edges = NULL;
  loc->npoints = npoints;
  loc->nlocated = 0;
  loc->ready = false;
}

/**
 * @brief Prepare to locate points against a geometry whose edges the caller
 * has already extracted
 * @details #buffer_locator_make(), reading @p edges where it would otherwise
 * extract them, and leaving them to the caller
 * @param[out] loc Locator to prepare
 * @param[in] geom Geometry points are located against
 * @param[in] edges Its edges, as #geom_extract_edges() gives them, which must
 * outlive the locator
 * @param[in] npoints How many points the caller expects to locate against it
 */
static void
buffer_locator_make_edges(BufferLocator *loc, const LWGEOM *geom,
  MeosArray *edges, int npoints)
{
  assert(edges);
  buffer_locator_make(loc, geom, npoints);
  loc->arr = edges;
  loc->borrowed = true;
}

/**
 * @brief Release what a locator holds
 * @param[in,out] loc Locator to release
 */
static void
buffer_locator_free(BufferLocator *loc)
{
  assert(loc);
  if (loc->ready)
  {
    relate_edges_clear(&loc->re);
    loc->ready = false;
  }
  if (loc->edges)
  {
    pfree(loc->edges);
    loc->edges = NULL;
  }
  if (loc->arr && ! loc->borrowed)
    edge_array_destroy(loc->arr);
  loc->arr = NULL;
}

/**
 * @brief Return where a point stands with respect to a locator's geometry
 * @details 0 interior, 1 boundary, 2 exterior -- what
 * #relate_point_in_area_index answers, and what a geometry holding no edge answers
 * for every point
 * @param[in,out] loc Locator, whose edges are read on the first call
 * @param[in] x,y Point to locate
 * @param[in] vertex True if the point is an input vertex, which is on the
 * boundary exactly where its coordinates say so, rather than a point the
 * overlay constructs, which is on it within the rounding of its coordinates,
 * the flag #relate_point_in_area_index reads
 * @return
 *   0 = interior
 *   1 = boundary
 *   2 = exterior
 */
static int
buffer_locator_locate(BufferLocator *loc, double x, double y, bool vertex)
{
  assert(loc); assert(loc->geom);
  if (! loc->ready)
  {
    if (! loc->arr)
      loc->arr = geom_extract_edges(loc->geom);
    int nedges = (int) loc->arr->count;
    if (nedges > 0)
    {
      loc->edges = palloc(sizeof(Edge *) * nedges);
      for (int i = 0; i < nedges; i++)
        loc->edges[i] = (Edge *) meos_array_get_intl(loc->arr, i);
    }
    /* The index removes the product of the points asked and the edges each
     * one would otherwise walk, so that product is what has to clear the
     * threshold -- the same rule, on this engine's two quantities */
    bool index = nedges > 0 &&
      (double) loc->npoints * (double) nedges >= BUFFER_LOCATOR_INDEX_MIN_PAIRS;
    relate_edges_init(&loc->re, loc->edges, nedges, index);
    loc->ready = true;
  }
  if (loc->re.nedges == 0)
    return 2;
  /* The points a caller expects is an estimate, and a caller locating a
   * point per piece plus more for every coincident piece asks more than it
   * expected, so the index is built once the points located clear the same
   * threshold. The answer does not depend on whether the index is built,
   * which is what #RelateEdges guarantees */
  loc->nlocated++;
  if (! loc->re.index && (double) loc->nlocated * (double) loc->re.nedges >=
      BUFFER_LOCATOR_INDEX_MIN_PAIRS)
  {
    relate_edges_clear(&loc->re);
    relate_edges_init(&loc->re, loc->edges, loc->re.nedges, true);
  }
  return relate_point_in_area_index(x, y, &loc->re, vertex);
}

/**
 * @brief Return where a point the overlay constructs stands with respect to a
 * locator's geometry
 * @details #buffer_locator_locate() for a constructed point, as
 * #relate_point_on_boundary is asked for one
 */
static int
buffer_locator_point(BufferLocator *loc, double x, double y)
{
  return buffer_locator_locate(loc, x, y, false);
}

/**
 * @brief Determine whether one buffer is completely contained in another
 * @details This function assumes that the two buffer boundaries do not
 * intersect.
 * Since the boundary of a connected buffer is a closed curve, if its
 * boundary does not intersect the boundary of the other buffer, testing
 * one point immediately inside the boundary is sufficient to determine
 * whether the complete buffer lies inside the other buffer.
 */
static bool
buffer_is_contained(const LWGEOM *inner, const LWGEOM *outer)
{
  assert(inner); assert(outer);
  /* First obtain a point on the boundary of the candidate inner buffer */
  double x, y;
  if (! buffer_boundary_representative_point(inner, &x, &y))
    return false;
  /* Locate the corresponding edge again so that we can determine
   * its local normal */
  MeosArray *edges = geom_extract_edges(inner);
  const Edge *representative = NULL;
  for (uint32_t i = 0; i < edges->count; i++)
  {
    const Edge *edge = (const Edge *) meos_array_get_intl(edges, i);
    if (! buffer_is_boundary_edge(edge))
      continue;
    representative = edge;
    break;
  }
  if (! representative)
  {
    edge_array_destroy(edges);
    return false;
  }
  double nx, ny;
  if (! buffer_edge_normals(representative, &nx, &ny))
  {
    edge_array_destroy(edges);
    return false;
  }
  edge_array_destroy(edges);

  /* Move slightly to either side of the boundary. We test both sides because
   * we do not want to depend on the orientation of the curve ring. */
  double epsilon = buffer_containment_epsilon(inner);
  double x1 = x + nx * epsilon;
  double y1 = y + ny * epsilon;
  double x2 = x - nx * epsilon;
  double y2 = y - ny * epsilon;
  /* Both probes ask about the SAME geometry, so they share one locator, which
   * reads the edges of @p outer once and answers both from them. A locator per
   * point extracts that geometry once per point instead, which is what
   * #buffer_locator_point's own `ready` flag exists to avoid */
  BufferLocator outer_loc;
  buffer_locator_make(&outer_loc, outer, 2);
  int loc1 = buffer_locator_point(&outer_loc, x1, y1);
  int loc2 = buffer_locator_point(&outer_loc, x2, y2);
  buffer_locator_free(&outer_loc);

  /* If either side of the boundary is inside the outer buffer, the candidate
   * buffer is contained in it, provided the boundaries are known not to
   * intersect */
  if (loc1 == 0 || loc2 == 0)
    return true;
  return false;
}

/**
 * @brief Extent of a buffer surface as the tests relating two surfaces read it
 */
typedef struct
{
  double xmin, xmax, ymin, ymax; /**< Union of the boxes of its edges */
  double tol;                    /**< Largest tolerance an edge carries */
  double slack;                  /**< How far beyond the extent a point placed
                                      to probe containment may land */
  bool empty;                    /**< True when the surface has no edge */
} BufferExtent;

/**
 * @brief Set the extent of a buffer surface
 * @details The box is the union of the boxes #buffer_boundaries_intersect
 * compares, so two surfaces whose extents lie further apart than the larger
 * edge tolerance hold no pair of edges that test reaches. The slack bounds
 * where #buffer_is_contained places its probes: the representative point is
 * computed on an edge, on an arc as the centre plus the radius turned, and
 * each probe moves off it by #buffer_containment_epsilon, so a probe lies
 * within that offset plus the rounding of the coordinates and of the arcs
 * of the extent
 * @param[in] geom Buffer surface
 * @param[out] ext Extent
 */
static void
buffer_component_extent(const LWGEOM *geom, BufferExtent *ext)
{
  assert(geom); assert(ext);
  ext->xmin = ext->ymin = DBL_MAX;
  ext->xmax = ext->ymax = -DBL_MAX;
  ext->tol = 0.0;
  ext->empty = true;
  double arcs = 0.0;
  MeosArray *edges = geom_extract_edges(geom);
  for (uint32_t i = 0; i < edges->count; i++)
  {
    const Edge *e = (const Edge *) meos_array_get_intl(edges, i);
    if (! e)
      continue;
    ext->empty = false;
    ext->xmin = fmin(ext->xmin, e->xmin);
    ext->xmax = fmax(ext->xmax, e->xmax);
    ext->ymin = fmin(ext->ymin, e->ymin);
    ext->ymax = fmax(ext->ymax, e->ymax);
    ext->tol = fmax(ext->tol, e->tol);
    if (e->etype == EDGE_POLYARC || e->etype == EDGE_LINEARC)
      arcs = fmax(arcs, fabs(e->ext->cx) + fabs(e->ext->cy) + e->ext->radius);
  }
  edge_array_destroy(edges);
  double coords = fmax(fmax(fabs(ext->xmin), fabs(ext->xmax)),
    fmax(fabs(ext->ymin), fabs(ext->ymax)));
  ext->slack = buffer_containment_epsilon(geom) +
    8.0 * DBL_EPSILON * (arcs + coords);
  return;
}

/**
 * @brief Return true when two buffer surfaces are too far apart for their
 * boundaries to meet or for one to contain the other
 * @details #buffer_components_relation answers disjoint for such a pair: no
 * pair of their edges comes within the band #buffer_boundaries_intersect
 * reads, and no probe of #buffer_is_contained reaches the other surface
 */
static bool
buffer_extents_apart(const BufferExtent *ext1, const BufferExtent *ext2)
{
  assert(ext1); assert(ext2);
  if (ext1->empty || ext2->empty)
    return false;
  double pad = fmax(fmax(ext1->tol, ext2->tol), MEOS_GEOM_TOLERANCE) +
    ext1->slack + ext2->slack;
  return ext1->xmax + pad < ext2->xmin || ext2->xmax + pad < ext1->xmin ||
    ext1->ymax + pad < ext2->ymin || ext2->ymax + pad < ext1->ymin;
}

/**
 * @brief Classify the relationship between two buffer surfaces
 * @return
 *   0 = disjoint
 *   1 = boundary intersection
 *   2 = first buffer contained in second
 *   3 = second buffer contained in first
 *   4 = coincident/degenerate relationship
 */
static int
buffer_components_relation(const LWGEOM *geom1, const LWGEOM *geom2)
{
  assert(geom1); assert(geom2);
  /* Boundary intersection has priority */
  if (buffer_boundaries_intersect(geom1, geom2))
    return 1;
  /* Boundaries are disjoint. Therefore containment can be tested */
  if (buffer_is_contained(geom1, geom2))
    return 2;
  if (buffer_is_contained(geom2, geom1))
    return 3;
  return 0;
}

/*****************************************************************************
 * Buffer overlay - containment detection
 *****************************************************************************/

/*****************************************************************************
 * Buffer overlay - intersection point collection
 *****************************************************************************/

/**
 * @brief Return how far apart two computations of ONE boundary node may lie
 * @details Where two boundaries meet at a shallow angle their crossing is
 * ill-conditioned: moving either curve by the rounding of its own arithmetic
 * moves the crossing by the SQUARE ROOT of that rounding, so two routes to the
 * same node — one boundary's arc against the other's offset, and the mirror of
 * it — answer points that far apart. Deduplicating a node set at the tolerance
 * a coordinate is STORED to therefore keeps one node twice, and the piece
 * between the two copies is a sliver belonging to no boundary.
 */
static double
buffer_node_tolerance(double x, double y)
{
  /* The square root belongs to the ROUNDING the coordinates carry, not to the
   * epsilon alone with the coordinates multiplied in afterwards: an
   * ill-conditioned crossing moves by the square root of the rounding of its
   * inputs, and that rounding is `DBL_EPSILON * scale`. Taking the root of the
   * epsilon and scaling the result multiplies two unrelated magnitudes
   * together, which at a projected 6.4e6 bounds one node by 0.318 metres --
   * a third of a buffer of radius 1, so that two crossings a centimetre apart
   * read as one node and the ring closes around the wrong pieces. The two
   * forms agree at unit coordinates, where the distinction does not arise */
  double scale = Max(fabs(x), fabs(y));
  double tol = sqrt(4.0 * DBL_EPSILON * Max(scale, 1.0));
  return Max(tol, MEOS_GEOM_TOLERANCE);
}

/**
 * @brief Add an intersection point to an array
 * @details Duplicate points are ignored. This is important because
 * adjacent buffer segments may report the same topological node.
 */
static void
buffer_intersections_add(MeosArray *array, double x, double y)
{
  assert(array);
  /* Avoid inserting the same node more than once */
  for (uint32_t i = 0; i < array->count; i++)
  {
    const POINT2D *point = (POINT2D *) meos_array_get_intl(array, i);
    double tol = buffer_node_tolerance(x, y);
    if (fabs(point->x - x) <= tol && fabs(point->y - y) <= tol)
      return;
  }
  POINT2D new;
  new.x = x;
  new.y = y;
  meos_array_add_intl(array, &new);
}

/**
 * @brief Add an intersection point to an array if it is not already present
 */
static void
buffer_add_intersection_point(MeosArray *points, double x, double y)
{
  assert(points);
  for (uint32_t i = 0; i < points->count; i++)
  {
    const POINT2D *p = (const POINT2D *) meos_array_get_intl(points, i);
    double tol = buffer_node_tolerance(x, y);
    if (fabs(p->x - x) <= tol && fabs(p->y - y) <= tol)
      return;
  }
  POINT2D point;
  point.x = x;
  point.y = y;
  meos_array_add_intl(points, &point);
}

/**
 * @brief Collect the ends of two straight buffer edges that lie on the other
 * one, decided exactly
 * @details An end is an input vertex, so whether it lies on the other edge is
 * the sign of a cross product and comparisons of coordinates
 * (#point_on_segment_exact). An end found twice, the joint two edges share,
 * is collected once
 * @param[in] e1,e2 Straight edges
 * @param[out] ends Room for four points
 * @return The number of ends collected
 */
static int
buffer_segment_ends_on_segment(const Edge *e1, const Edge *e2, POINT2D *ends)
{
  assert(e1); assert(e2); assert(ends);
  const Edge *edges[2] = {e1, e2};
  int n = 0;
  for (int k = 0; k < 4; k++)
  {
    const Edge *own = edges[k / 2], *other = edges[1 - k / 2];
    POINT2D p = (k % 2 == 0) ? (POINT2D) {own->x1, own->y1} :
      (POINT2D) {own->x2, own->y2};
    if (! point_on_segment_exact(p.x, p.y, other->x1, other->y1, other->x2,
          other->y2))
      continue;
    bool seen = false;
    for (int m = 0; m < n && ! seen; m++)
      seen = (ends[m].x == p.x && ends[m].y == p.y);
    if (! seen)
      ends[n++] = p;
  }
  return n;
}

/**
 * @brief Collect intersections between two straight buffer edges
 * @details Two edges meeting at an end of one of them meet at that end, which
 * is an input vertex and is collected as it is: rebuilt from its position
 * along the other edge, it lands a rounding step away from itself, and the
 * node it stands for is computed twice. Only a crossing interior to both
 * edges is constructed, once, as the double nearest its exact point
 * (#linesegm_crossing_exact). Two edges
 * overlapping along a stretch meet at its two ends, which are ends of the
 * edges
 */
static void
buffer_collect_line_line_intersections(const Edge *e1, const Edge *e2,
  MeosArray *points)
{
  assert(e1); assert(e2); assert(points);
  IntersectResult result = linesegm_intersect(e1->x1, e1->y1,
    e1->x2, e1->y2, e2->x1, e2->y1, e2->x2, e2->y2);
  if (result.type == INTERSECT_NONE)
    return;
  POINT2D ends[4];
  int nends = buffer_segment_ends_on_segment(e1, e2, ends);
  for (int k = 0; k < nends; k++)
    buffer_add_intersection_point(points, ends[k].x, ends[k].y);
  if (result.type == INTERSECT_POINT && nends == 0)
  {
    const double a1[2] = {e1->x1, e1->y1}, b1[2] = {e1->x2, e1->y2},
      a2[2] = {e2->x1, e2->y1}, b2[2] = {e2->x2, e2->y2};
    double x, y;
    linesegm_crossing_exact(a1, b1, a2, b2, &x, &y);
    buffer_add_intersection_point(points, x, y);
  }
}

/**
 * @brief Collect intersections between a straight edge and an arc
 * @details arcsegm_intersect() returns parameters along the straight segment.
 * Therefore the exact intersection coordinates can be reconstructed
 * directly without approximating the circular arc.
 */
static void
buffer_collect_line_arc_intersections(const Edge *line, const Edge *arc,
  MeosArray *points)
{
  assert(line); assert(arc); assert(points);
  double roots[2];
  int n = arcsegm_intersect(line->x1, line->y1, line->dx, line->dy, arc,
    roots);
  for (int i = 0; i < n; i++)
  {
    double x = line->x1 + roots[i] * line->dx;
    double y = line->y1 + roots[i] * line->dy;
    buffer_add_intersection_point(points, x, y);
  }
}

/**
 * @brief Collect intersections between two circular arcs
 * @details This is the same geometric construction already used by
 * #arcarc_intersect(), but instead of returning only a Boolean,
 * this function records the actual intersection coordinates.
 */
static void
buffer_collect_arc_arc_intersections(const Edge *e1, const Edge *e2,
  MeosArray *points)
{
  assert(e1); assert(e2); assert(points);
  double dx = e2->ext->cx - e1->ext->cx;
  double dy = e2->ext->cy - e1->ext->cy;
  double d = hypot(dx, dy);
  /* Concentric circles.
   * Coincident arcs are not split here. Their common endpoints are
   * already existing boundary nodes and will be handled separately. */
  if (d < MEOS_GEOM_TOLERANCE)
  {
    double r1 = e1->ext->radius;
    double r2 = e2->ext->radius;
    if (fabs(r1 - r2) > MEOS_GEOM_TOLERANCE)
      return;

    /* Same supporting circle. Add common endpoints. */
    const double angles1[2] = {e1->ext->theta0, e1->ext->theta1};
    const double angles2[2] = {e2->ext->theta0, e2->ext->theta1};
    for (int i = 0; i < 2; i++)
    {
      double x = e1->ext->cx + r1 * cos(angles1[i]);
      double y = e1->ext->cy + r1 * sin(angles1[i]);
      if (point_on_arc(x, y, e2))
        buffer_add_intersection_point(points, x, y);
    }
    for (int i = 0; i < 2; i++)
    {
      double x = e2->ext->cx + r2 * cos(angles2[i]);
      double y = e2->ext->cy + r2 * sin(angles2[i]);
      if (point_on_arc(x, y, e1))
        buffer_add_intersection_point(points, x, y);
    }
    return;
  }

  /* Two circles that are not the same circle meet where
   * #relate_arc_arc_points() places them: the arithmetic that solves them and
   * keeps the solutions both angular spans hold is one computation, and the
   * overlay reads the points it answers. The coincident case above stays here,
   * since what the two engines want of it differs -- the overlay splits at the
   * ends of the shared stretch, the relate engine reads the stretch itself */
  double x[2], y[2];
  bool overlap = false;
  int n = relate_arc_arc_points(e1, e2, x, y, &overlap);
  for (int i = 0; i < n; i++)
    buffer_add_intersection_point(points, x[i], y[i]);
}

/**
 * @brief Test whether a point lies on a circular buffer arc
 * @details The radial distance is the caller's question, since what it is read
 * against depends on the coordinates the point is built from; this answers the
 * angular half through #arc_span_contains(), the one statement of it
 */
static bool
buffer_point_on_arc(const Edge *arc, double x, double y)
{
  assert(arc); assert(arc->etype == EDGE_POLYARC);
  return arc_span_contains(arc->ext->theta0, arc->ext->theta1, arc->ext->ccw,
    atan2(y - arc->ext->cy, x - arc->ext->cx));
}

/*****************************************************************************
 * Buffer overlay - coincident piece equivalence
 *****************************************************************************/

/**
 * @brief Return true if two scalar values are equal within the geometric
 * tolerance used by the buffer overlay
 */
static bool
buffer_values_equal(double a, double b)
{
  return fabs(a - b) <= MEOS_GEOM_TOLERANCE;
}

/**
 * @brief Return true if two points are equal within the geometric tolerance
 */
static bool
buffer_piece_points_equal(double x1, double y1, double x2, double y2)
{
  return buffer_values_equal(x1, x2) && buffer_values_equal(y1, y2);
}

/**
 * @brief Return true if two straight buffer pieces represent the same geometric
 * segment, independently of orientation
 */
static bool
buffer_segments_equal(const Edge *a, const Edge *b)
{
  assert(a); assert(b);
  if (a->etype != EDGE_POLYSEG || b->etype != EDGE_POLYSEG)
    return false;
  if (buffer_piece_points_equal(a->x1, a->y1, b->x1, b->y1) &&
      buffer_piece_points_equal(a->x2, a->y2, b->x2, b->y2))
    return true;
  return
    buffer_piece_points_equal(a->x1, a->y1, b->x2, b->y2) &&
    buffer_piece_points_equal(a->x2, a->y2, b->x1, b->y1);
}

/**
 * @brief Return true if two circular buffer pieces lie on the same circle
 */
static bool
buffer_arcs_same_circle(const Edge *a, const Edge *b)
{
  assert(a); assert(b);
  if (a->etype != EDGE_POLYARC || b->etype != EDGE_POLYARC)
    return false;
  return
    buffer_values_equal(a->ext->cx, b->ext->cx) &&
    buffer_values_equal(a->ext->cy, b->ext->cy) &&
    buffer_values_equal(a->ext->radius, b->ext->radius);
}

/**
 * @brief Return true if two circular arcs represent the same geometric arc,
 * independently of traversal direction
 */
static bool
buffer_arcs_equal(const Edge *a, const Edge *b)
{
  assert(a); assert(b);
  if (! buffer_arcs_same_circle(a, b))
    return false;

  /* The two endpoints must be the same geometric points. 
   * Orientation is deliberately ignored. */
  bool same_endpoints =
    buffer_piece_points_equal(a->x1, a->y1, b->x1, b->y1) &&
    buffer_piece_points_equal(a->x2, a->y2, b->x2, b->y2);
  bool reversed_endpoints =
    buffer_piece_points_equal(a->x1, a->y1, b->x2, b->y2) &&
    buffer_piece_points_equal(a->x2, a->y2, b->x1, b->y1);
  if (! same_endpoints && ! reversed_endpoints)
    return false;

  /* Equal endpoints alone are not enough for circles because there are two
   * possible arcs between two points. Check the midpoint of A  and verify
   * that it lies on B. */
  double sweep = arc_span_sweep(a->ext->theta0, a->ext->theta1, a->ext->ccw);
  double mid = a->ext->ccw ?
    a->ext->theta0 + sweep * 0.5 :
    a->ext->theta0 - sweep * 0.5;
  return arc_span_contains(b->ext->theta0, b->ext->theta1, b->ext->ccw, mid);
}

/**
 * @brief Return true if two buffer pieces represent the same geometric locus
 * @details The orientation of the pieces is ignored.
 */
static bool
buffer_pieces_equal(const Edge *a, const Edge *b)
{
  assert(a); assert(b);
  if (a->etype != b->etype)
    return false;
  if (a->etype == EDGE_POLYSEG)
    return buffer_segments_equal(a, b);
  if (a->etype == EDGE_POLYARC)
    return buffer_arcs_equal(a, b);
  return false;
}

/**
 * @brief Return the piece of an array equal to a given one, in the direction
 * the array holds it, or @p NULL where the array holds none
 * @details The walk #buffer_piece_array_contains reads, returning the piece it
 * finds, which #buffer_pieces_add_unique compares by #buffer_pieces_equal too
 */
static const Edge *
buffer_piece_array_find(const MeosArray *pieces, const Edge *piece)
{
  assert(pieces); assert(piece);
  for (uint32_t i = 0; i < pieces->count; i++)
  {
    const Edge *piece_i = (Edge *) meos_array_get_intl(pieces, i);
    if (buffer_pieces_equal(piece_i, piece))
      return piece_i;
  }
  return NULL;
}

/**
 * @brief Return true if a piece is already present in an array
 */
static bool
buffer_piece_array_contains(const MeosArray *pieces, const Edge *piece)
{
  return buffer_piece_array_find(pieces, piece) != NULL;
}

/**
 * @brief One node the index holds, and what stands at it
 */
typedef struct
{
  uint32_t id;     /**< What stands there: a piece, or an intersection */
  int32_t next;    /**< Next node in the same bucket, -1 at the end of a chain */
  double x;        /**< The node itself, which the index never rounds */
  double y;
  double ci;       /**< Cell the node stands in along x */
  double cj;       /**< Cell the node stands in along y */
} BufferNodeEnd;

/**
 * @brief A node of an index as a read over a box orders it
 */
typedef struct
{
  double x;        /**< The x of the node */
  uint32_t at;     /**< Where the index holds the node */
} BufferNodeByX;

/**
 * @brief Order the nodes of an index by their x, then by where the index
 * holds them, which makes the order total
 */
static inline int
buffer_node_byx_cmp(const BufferNodeByX *n1, const BufferNodeByX *n2)
{
  if (n1->x < n2->x)
    return -1;
  if (n1->x > n2->x)
    return 1;
  return (n1->at < n2->at) ? -1 : (n1->at > n2->at) ? 1 : 0;
}

/* Sort the nodes of an index with their order written into the sort */
#define ST_SORT buffer_node_byx_sort
#define ST_ELEMENT_TYPE BufferNodeByX
#define ST_COMPARE(a, b) buffer_node_byx_cmp(a, b)
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/* Sort the candidates of a box read into ascending node order */
#define ST_SORT buffer_node_id_sort
#define ST_ELEMENT_TYPE uint32_t
#define ST_COMPARE(a, b) ((*(a) > *(b)) - (*(a) < *(b)))
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/** Tolerances a cell of a node index spans along each axis */
#define BUFFER_NODE_CELL_TOLERANCES 16.0

/**
 * @brief The ends of a ring's boundary pieces, read by the node they sit at
 * @details Chaining a ring asks, once per step, which unused piece continues
 * the boundary at the node the walk stands on. Asking it of every piece makes
 * the walk quadratic in the pieces, which is where a buffer of a real polygon
 * spends most of its time.
 *
 * The index answers it from a uniform grid of square cells. THE GRID IS A
 * FILTER AND NEVER A TOLERANCE: it only narrows which ends are compared, and
 * #buffer_points_equal still decides every one of them, so a cell gathering
 * too much costs a comparison and never an answer. What the grid must
 * guarantee is the other direction, that it gathers ENOUGH, and it is sized
 * for that the way #relate_edges_init sizes the edge index: from the WIDEST
 * tolerance anything in the array is compared at, never from
 * @p MEOS_GEOM_TOLERANCE, which at projected coordinates is thousands of times
 * too small. Two ends #buffer_points_equal accepts differ by no more than
 * that WIDEST TOLERANCE along each axis, so reading every cell the square of
 * that half-width around a node touches is exhaustive. A cell is
 * #BUFFER_NODE_CELL_TOLERANCES such tolerances wide, so that square nearly
 * always lies in the one cell the node stands in: a node is read from one
 * bucket rather than nine, and the ends a cell gathers beyond the tolerance
 * cost a comparison each.
 */
typedef struct
{
  BufferNodeEnd *ends;  /**< Two per piece, its start and its end */
  int32_t *cells;       /**< First end of a bucket, -1 where it holds none */
  uint32_t ncells;      /**< Buckets, a power of two so the hash masks */
  uint32_t nends;       /**< Ends held, twice the pieces */
  double tol;           /**< Widest tolerance two ends are compared at */
  double cell;          /**< Side of a cell, a fixed number of tolerances */
  uint32_t *cand;       /**< Scratch the candidates of one node are read into */
  uint32_t *stamp;      /**< Generation a piece was last gathered in */
  uint32_t gen;         /**< Generation of the node being read */
  BufferNodeByX *byx;   /**< Nodes by x, built by the first box read */
  uint32_t nbyx;        /**< Nodes held by x */
  uint32_t *nanx;       /**< Nodes whose x is not a number */
  uint32_t nnanx;       /**< Nodes whose x is not a number */
} BufferNodeIndex;

/**
 * @brief Return which cell a coordinate falls in along one axis
 * @details The cell is counted as a whole number and carried as a double,
 * which holds one exactly and adds one exactly well past the count any extent
 * divided by its own tolerance reaches, so stepping to a neighbouring cell
 * lands on the number that cell's own points count themselves as. The zero
 * cell is returned with one sign, both zeroes standing for it.
 */
static double
buffer_node_cell(double v, double cell)
{
  double c = floor(v / cell);
  return (c == 0.0) ? 0.0 : c;
}

/**
 * @brief Return the bucket the cell (@p i, @p j) chains from
 * @details The cell numbers are hashed as the coordinates of a point are
 * (#point_coords_hash)
 */
static uint32_t
buffer_node_bucket(const BufferNodeIndex *ix, double i, double j)
{
  return point_coords_hash(i, j) & (ix->ncells - 1);
}

/**
 * @brief Add one end of a piece to a node index
 */
static void
buffer_node_index_add(BufferNodeIndex *ix, uint32_t id, POINT2D p)
{
  uint32_t at = ix->nends++;
  ix->ends[at].id = id;
  ix->ends[at].x = p.x;
  ix->ends[at].y = p.y;
  ix->ends[at].ci = buffer_node_cell(p.x, ix->cell);
  ix->ends[at].cj = buffer_node_cell(p.y, ix->cell);
  uint32_t b = buffer_node_bucket(ix, ix->ends[at].ci, ix->ends[at].cj);
  ix->ends[at].next = ix->cells[b];
  ix->cells[b] = (int32_t) at;
  return;
}

/**
 * @brief Give a node index its grid and its scratch
 * @param[out] ix Index to prepare
 * @param[in] nids Ids it reports, which is what one query can gather at most
 * @param[in] nnodes Nodes it holds
 * @param[in] scale Largest coordinate any of them carries, which is what the
 * cell is sized from
 */
static void
buffer_node_index_alloc(BufferNodeIndex *ix, uint32_t nids, uint32_t nnodes,
  double scale)
{
  assert(ix);
  ix->tol = buffer_node_tolerance(scale, scale);
  ix->cell = BUFFER_NODE_CELL_TOLERANCES * ix->tol;
  ix->ncells = 16;
  while (ix->ncells < 2 * nnodes)
    ix->ncells *= 2;
  ix->cells = palloc(sizeof(int32_t) * ix->ncells);
  for (uint32_t i = 0; i < ix->ncells; i++)
    ix->cells[i] = -1;
  ix->ends = palloc(sizeof(BufferNodeEnd) * Max(nnodes, 1u));
  ix->nends = 0;
  ix->cand = palloc(sizeof(uint32_t) * Max(nids, 1u));
  ix->stamp = palloc0(sizeof(uint32_t) * Max(nids, 1u));
  ix->gen = 0;
  ix->byx = NULL; ix->nbyx = 0;
  ix->nanx = NULL; ix->nnanx = 0;
  return;
}

/**
 * @brief Build the node index of a ring's boundary pieces
 * @param[out] ix Index to build
 * @param[in] pieces Boundary pieces, whose own order the index reports back
 */
static void
buffer_node_index_make(BufferNodeIndex *ix, const MeosArray *pieces)
{
  assert(ix); assert(pieces);
  uint32_t npieces = pieces->count;
  /* The cell is sized from the LARGEST coordinate any end carries, which
   * bounds the tolerance every comparison among them reads:
   * #buffer_node_tolerance grows with the coordinate and #buffer_points_equal
   * takes the larger of the two tolerances it is given */
  double scale = 0.0;
  for (uint32_t i = 0; i < npieces; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, i);
    POINT2D s = buffer_piece_start(piece), e = buffer_piece_end(piece);
    scale = Max(scale, Max(fabs(s.x), fabs(s.y)));
    scale = Max(scale, Max(fabs(e.x), fabs(e.y)));
  }
  buffer_node_index_alloc(ix, npieces, 2 * npieces, scale);
  for (uint32_t i = 0; i < npieces; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, i);
    buffer_node_index_add(ix, i, buffer_piece_start(piece));
    buffer_node_index_add(ix, i, buffer_piece_end(piece));
  }
  return;
}

/**
 * @brief Build the node index of the intersections a boundary is split at
 * @param[out] ix Index to build
 * @param[in] points Intersection points, whose own order the index reports back
 * @param[in] scale Largest coordinate of a point the index is asked at, zero
 * where it is only read over boxes. The cell is sized from it as well as from
 * the points held, as #buffer_node_index_make sizes it from every end it
 * holds, so that no tolerance a point asked reads is wider than a cell either
 */
static void
buffer_node_index_nodes(BufferNodeIndex *ix, const MeosArray *points,
  double scale)
{
  assert(ix); assert(points);
  uint32_t n = points->count;
  for (uint32_t i = 0; i < n; i++)
  {
    const POINT2D *p = (const POINT2D *) meos_array_get_intl(points, i);
    scale = Max(scale, Max(fabs(p->x), fabs(p->y)));
  }
  buffer_node_index_alloc(ix, n, n, scale);
  for (uint32_t i = 0; i < n; i++)
    buffer_node_index_add(ix, i, *(POINT2D *) meos_array_get_intl(points, i));
  return;
}

/**
 * @brief Release what a node index holds
 */
static void
buffer_node_index_free(BufferNodeIndex *ix)
{
  assert(ix);
  pfree(ix->cells); pfree(ix->ends); pfree(ix->cand); pfree(ix->stamp);
  ix->cells = NULL; ix->ends = NULL; ix->cand = NULL; ix->stamp = NULL;
  if (ix->byx)
    pfree(ix->byx);
  if (ix->nanx)
    pfree(ix->nanx);
  ix->byx = NULL; ix->nanx = NULL;
  return;
}

/**
 * @brief Return the pieces that can meet a node, in the order a walk over
 * every piece reaches them
 * @details The candidates are gathered from every cell touched by the square
 * around the node whose half-width is the widest tolerance, and reported in
 * ASCENDING PIECE ORDER, which is the order the pieces stand in.
 * #buffer_find_connected_piece keeps the FIRST of several candidates that tie,
 * so any other order decides a tie differently and chains another ring.
 * @param[in,out] ix Index to read
 * @param[in] point Node to read it at
 * @param[out] ncand Candidates gathered
 * @return The candidates, held in the index's own scratch
 */
static const uint32_t *
buffer_node_index_at(BufferNodeIndex *ix, POINT2D point, uint32_t *ncand)
{
  assert(ix); assert(ncand);
  double ci = buffer_node_cell(point.x, ix->cell);
  double cj = buffer_node_cell(point.y, ix->cell);
  /* Rounding to nearest is monotone, so an end within the tolerance of the
   * node stands in a cell from that of the node moved back by the tolerance
   * to that of the node moved on by it, the node's own cell or one touching
   * it, a cell being wider than the tolerance */
  int i0 = (buffer_node_cell(point.x - ix->tol, ix->cell) < ci) ? -1 : 0;
  int i1 = (buffer_node_cell(point.x + ix->tol, ix->cell) > ci) ? 1 : 0;
  int j0 = (buffer_node_cell(point.y - ix->tol, ix->cell) < cj) ? -1 : 0;
  int j1 = (buffer_node_cell(point.y + ix->tol, ix->cell) > cj) ? 1 : 0;
  uint32_t n = 0;
  ix->gen++;
  for (int di = i0; di <= i1; di++)
  {
    for (int dj = j0; dj <= j1; dj++)
    {
      uint32_t b = buffer_node_bucket(ix, ci + di, cj + dj);
      for (int32_t at = ix->cells[b]; at >= 0; at = ix->ends[at].next)
      {
        const BufferNodeEnd *end = &ix->ends[at];
        /* Both ends of one piece can reach the node, and a bucket gathers
         * whatever cells collide into it, so a piece is reported once */
        if (ix->stamp[end->id] == ix->gen)
          continue;
        /* A bucket gathers whatever cells collide into it, so an end is
         * kept only where the cell it truly sits in is one of those read */
        double ei = end->ci - ci;
        double ej = end->cj - cj;
        if (ei < i0 || ei > i1 || ej < j0 || ej > j1)
          continue;
        ix->stamp[end->id] = ix->gen;
        /* Ascending order, by insertion: a node holds two ends where the
         * boundary runs through it and a handful where it pinches */
        uint32_t k = n++;
        while (k > 0 && ix->cand[k - 1] > end->id)
        {
          ix->cand[k] = ix->cand[k - 1];
          k--;
        }
        ix->cand[k] = end->id;
      }
    }
  }
  *ncand = n;
  return ix->cand;
}

/**
 * @brief Add to an array of nodes each of the points given, in their order,
 * unless a node already added lies within the tolerance of it
 * @details The answer is the one #buffer_intersections_add gives called on
 * each point in turn: whether a node lies within the tolerance of a point
 * does not depend on the order the nodes are read in, and the points are
 * taken in the order given, which decides the copy a node found twice keeps.
 * The nodes are read out of a node index rather than all of them. Its cell
 * is sized from the largest coordinate of any point, and the tolerance grows
 * with the coordinate, so no tolerance a point reads is wider than a cell and
 * the cells #buffer_node_index_at reads hold every node within it; the test
 * itself decides each node the index gathers.
 * @param[in] points Points, in the order they are found
 * @param[in,out] nodes Array the nodes are added to, empty on entry
 */
static void
buffer_intersections_add_all(const MeosArray *points, MeosArray *nodes)
{
  assert(points); assert(nodes); assert(nodes->count == 0);
  uint32_t n = (uint32_t) points->count;
  if (n == 0)
    return;
  const POINT2D *pts = (const POINT2D *) points->elems;
  double scale = 0.0;
  for (uint32_t i = 0; i < n; i++)
    scale = Max(scale, Max(fabs(pts[i].x), fabs(pts[i].y)));
  BufferNodeIndex ix;
  buffer_node_index_alloc(&ix, n, n, scale);
  for (uint32_t i = 0; i < n; i++)
  {
    double x = pts[i].x, y = pts[i].y;
    double tol = buffer_node_tolerance(x, y);
    uint32_t ncand;
    const uint32_t *cand = buffer_node_index_at(&ix, pts[i], &ncand);
    const POINT2D *kept = (const POINT2D *) nodes->elems;
    bool found = false;
    for (uint32_t c = 0; c < ncand && ! found; c++)
    {
      const POINT2D *p = &kept[cand[c]];
      found = (fabs(p->x - x) <= tol && fabs(p->y - y) <= tol);
    }
    if (found)
      continue;
    buffer_node_index_add(&ix, (uint32) nodes->count, pts[i]);
    meos_array_add_intl(nodes, (void *) &pts[i]);
  }
  buffer_node_index_free(&ix);
  return;
}

/**
 * @brief Gather one node of an index into the candidates of a box read,
 * where it stands in the box and has not been gathered yet
 * @details The candidates are appended; #buffer_node_index_box sorts them
 * once they are all gathered
 */
static inline void
buffer_node_index_gather(BufferNodeIndex *ix, uint32_t at, double xmin,
  double ymin, double xmax, double ymax, uint32_t *n)
{
  const BufferNodeEnd *node = &ix->ends[at];
  if (node->x < xmin || node->x > xmax || node->y < ymin || node->y > ymax)
    return;
  if (ix->stamp[node->id] == ix->gen)
    return;
  ix->stamp[node->id] = ix->gen;
  ix->cand[(*n)++] = node->id;
  return;
}

/**
 * @brief Return the nodes standing in a box, in the order a walk over every
 * node reaches them
 * @details The box is the extent a piece is split along, grown by the caller
 * to cover whatever a node may stand off it by. The cells it spans are read
 * whole, so the answer holds every node of the box and some beyond it, which
 * the caller's own test then decides, and it is reported in ASCENDING NODE
 * ORDER, the order the nodes themselves stand in. A long piece gathers
 * many nodes, so they are appended as found and sorted once, never shifted
 * into place one at a time as #buffer_node_index_at places its handful.
 * @param[in,out] ix Index to read
 * @param[in] xmin,ymin,xmax,ymax Box to read it over
 * @param[out] ncand Nodes gathered
 * @return The nodes, held in the index's own scratch
 */
static const uint32_t *
buffer_node_index_box(BufferNodeIndex *ix, double xmin, double ymin,
  double xmax, double ymax, uint32_t *ncand)
{
  assert(ix); assert(ncand);
  double c0 = buffer_node_cell(xmin, ix->cell);
  double c1 = buffer_node_cell(xmax, ix->cell);
  double d0 = buffer_node_cell(ymin, ix->cell);
  double d1 = buffer_node_cell(ymax, ix->cell);
  uint32_t n = 0;
  ix->gen++;
  /* A piece spanning more cells than the index holds nodes is read by walking
   * the NODES instead, which costs what the grid is there to avoid only where
   * the grid would cost more */
  double cells = (c1 - c0 + 1.0) * (d1 - d0 + 1.0);
  if (cells > (double) ix->nends && ! isnan(xmin) && ! isnan(xmax))
  {
    /* The nodes are read by x, from the first at or past the left of the box
     * to the last at or before its right, which is every node the test below
     * keeps whose x is a number; one whose x is not passes the comparisons on
     * x and is read apart. The same test decides each, so the nodes gathered
     * are the ones a walk over every node gathers */
    if (! ix->byx)
    {
      ix->byx = palloc(sizeof(BufferNodeByX) * Max(ix->nends, 1u));
      ix->nanx = palloc(sizeof(uint32_t) * Max(ix->nends, 1u));
      for (uint32_t at = 0; at < ix->nends; at++)
      {
        if (isnan(ix->ends[at].x))
          ix->nanx[ix->nnanx++] = at;
        else
        {
          ix->byx[ix->nbyx].x = ix->ends[at].x;
          ix->byx[ix->nbyx++].at = at;
        }
      }
      buffer_node_byx_sort(ix->byx, ix->nbyx);
    }
    uint32_t lo = 0, hi = ix->nbyx;
    while (lo < hi)
    {
      uint32_t mid = lo + (hi - lo) / 2;
      if (ix->byx[mid].x < xmin)
        lo = mid + 1;
      else
        hi = mid;
    }
    for (uint32_t k = lo; k < ix->nbyx && ix->byx[k].x <= xmax; k++)
      buffer_node_index_gather(ix, ix->byx[k].at, xmin, ymin, xmax, ymax, &n);
    for (uint32_t k = 0; k < ix->nnanx; k++)
      buffer_node_index_gather(ix, ix->nanx[k], xmin, ymin, xmax, ymax, &n);
    buffer_node_id_sort(ix->cand, n);
    *ncand = n;
    return ix->cand;
  }
  if (cells > (double) ix->nends)
  {
    for (uint32_t at = 0; at < ix->nends; at++)
    {
      const BufferNodeEnd *node = &ix->ends[at];
      if (node->x < xmin || node->x > xmax || node->y < ymin || node->y > ymax)
        continue;
      if (ix->stamp[node->id] == ix->gen)
        continue;
      ix->stamp[node->id] = ix->gen;
      ix->cand[n++] = node->id;
    }
    buffer_node_id_sort(ix->cand, n);
    *ncand = n;
    return ix->cand;
  }
  for (double ci = c0; ci <= c1; ci += 1.0)
  {
    for (double cj = d0; cj <= d1; cj += 1.0)
    {
      uint32_t b = buffer_node_bucket(ix, ci, cj);
      for (int32_t at = ix->cells[b]; at >= 0; at = ix->ends[at].next)
      {
        const BufferNodeEnd *node = &ix->ends[at];
        if (ix->stamp[node->id] == ix->gen)
          continue;
        /* A bucket gathers whatever cells collide into it, so the node is
         * kept only where it stands in the box the caller asked about */
        if (node->x < xmin || node->x > xmax || node->y < ymin || node->y > ymax)
          continue;
        ix->stamp[node->id] = ix->gen;
        ix->cand[n++] = node->id;
      }
    }
  }
  buffer_node_id_sort(ix->cand, n);
  *ncand = n;
  return ix->cand;
}

/**
 * @brief Return the intersections that can lie on a piece, in the order a walk
 * over every intersection reaches them
 * @details The extent read is the piece's own, grown by the tolerance
 * #buffer_piece_contains_point accepts a node off it by, so every node that
 * test accepts is gathered and the test still decides each one. A segment is
 * bounded by its ends; an arc by its own extent, its ends and the extremes of
 * its circle it passes through, grown by what the test accepts a node off
 * the circle and past its ends by.
 */
static const uint32_t *
buffer_node_index_cand(const Edge *piece, BufferNodeIndex *ix,
  uint32_t *ncand)
{
  assert(piece); assert(ix); assert(ncand);
  double xmin, ymin, xmax, ymax;
  if (piece->etype == EDGE_POLYARC)
  {
    xmin = piece->ext->cx - piece->ext->radius; xmax = piece->ext->cx + piece->ext->radius;
    ymin = piece->ext->cy - piece->ext->radius; ymax = piece->ext->cy + piece->ext->radius;
  }
  else
  {
    xmin = Min(piece->x1, piece->x2); xmax = Max(piece->x1, piece->x2);
    ymin = Min(piece->y1, piece->y2); ymax = Max(piece->y1, piece->y2);
  }
  /* The tolerance the test reads grows with the coordinates, so the extent is
   * grown by the widest one anything in the box carries */
  double pad = Max(coordinate_tolerance(xmin, xmax),
    coordinate_tolerance(ymin, ymax));
  pad = Max(pad, MEOS_GEOM_TOLERANCE);
  if (piece->etype == EDGE_POLYARC)
  {
    /* An arc is read over its own extent rather than its whole circle. The
     * test keeps a node off the circle by at most the tolerance of the
     * coordinates, bounded by the pad read over the whole circle, and past
     * the end of the arc by at most the angle #arc_span_contains allows plus
     * the rounding of that angle, which along a circle is no longer than the
     * arc it subtends. The extent is grown by both */
    Edge arc = *piece;
    arc_set_bbox(&arc);
    double margin = 2.0 * pad + (piece->ext->radius + pad) *
      (MEOS_GEOM_TOLERANCE + 64.0 * DBL_EPSILON);
    return buffer_node_index_box(ix, arc.xmin - margin, arc.ymin - margin,
      arc.xmax + margin, arc.ymax + margin, ncand);
  }
  return buffer_node_index_box(ix, xmin - pad, ymin - pad, xmax + pad,
    ymax + pad, ncand);
}

/*****************************************************************************
 * Native buffer boundary splitting
 *****************************************************************************/

/**
 * @brief Add a piece to an array unless an equivalent geometric piece is
 * already present
 */
static void
buffer_pieces_add_unique(MeosArray *pieces, Edge *piece)
{
  assert(pieces); assert(piece);
  if (! buffer_piece_array_contains(pieces, piece))
    edge_array_add(pieces, piece);
}

/**
 * @brief Return the directed angular parameter of a point on an arc
 * @details The returned value is the angle the point stands from the start of
 * the arc, theta0, turned in the sense the arc is traversed and normalized to
 * [0, 2*pi) (#arc_span_offset)
 */
static double
buffer_arc_parameter(const Edge *piece, POINT2D *point)
{
  assert(piece); assert(point); assert(piece->etype == EDGE_POLYARC);
  double theta = atan2(point->y - piece->ext->cy, point->x - piece->ext->cx);
  return arc_span_offset(piece->ext->theta0, piece->ext->ccw, theta);
}

/**
 * @brief Return the total angular sweep of an arc
 */
static double
buffer_arc_sweep(const Edge *piece)
{
  assert(piece); assert(piece->etype == EDGE_POLYARC);
  return arc_span_sweep(piece->ext->theta0, piece->ext->theta1, piece->ext->ccw);
}

/**
 * @brief Return true if a point belongs to a buffer piece
 * @details This is a geometric test rather than an intersection test.
 * It is used to determine which collected nodes belong to a particular
 * boundary piece before splitting it.
 */
static bool
buffer_piece_contains_point(const Edge *piece, POINT2D *point)
{
  assert(piece); assert(point);
  if (piece->etype == EDGE_POLYSEG)
    /* The node the splitter asks about was placed by the arithmetic of the
     * boundary that produced it, so it lies off the piece by the rounding of
     * ITS OWN COORDINATES rather than by the size of the piece. Bounding the
     * collinearity by the piece's local lengths asks a node at a projected
     * 6.4e6 to be collinear to 1e-12 of a metre, which is a thousand times
     * finer than the last bit of the coordinates it is built from */
    return point_on_segment(point->x, point->y, piece->x1, piece->y1,
      piece->x2, piece->y2);

  if (piece->etype == EDGE_POLYARC)
  {
    double dx = point->x - piece->ext->cx;
    double dy = point->y - piece->ext->cy;
    double distance = hypot(dx, dy);
    /* The radial distance is read from the coordinates of the point and of
     * the centre, so it carries their rounding and not the arc's radius */
    if (fabs(distance - piece->ext->radius) >
        fmax(coordinate_tolerance(point->x, piece->ext->cx),
          coordinate_tolerance(point->y, piece->ext->cy)))
      return false;
    /* Then check that its angle lies within the finite arc */
    return buffer_point_on_arc(piece, point->x, point->y);
  }
  return false;
}

/**
 * @brief Sort split points according to their position on a boundary piece
 */
static inline int
buffer_split_point_cmp(const BufferSplitPoint *p1, const BufferSplitPoint *p2)
{
  assert(p1); assert(p2);
  if (p1->parameter < p2->parameter)
    return -1;
  if (p1->parameter > p2->parameter)
    return 1;
  return 0;
}

/* Sort the split points of a piece with their order written into the sort */
#define ST_SORT buffer_split_point_sort
#define ST_ELEMENT_TYPE BufferSplitPoint
#define ST_COMPARE(a, b) buffer_split_point_cmp(a, b)
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/**
 * @brief Add a split point if it is not already present
 */
static void
buffer_split_point_add(BufferSplitPoint *points, uint32_t *count,
  uint32_t capacity, POINT2D *point, double parameter)
{
  assert(points); assert(count); assert(point);
  /* Duplicate parameters correspond either to duplicate intersection
   * nodes or to an intersection occurring at an existing endpoint.
   * The parameter is normalised along the piece, so the SAME node reads a
   * parameter that differs by the distance between the two copies divided by
   * the piece's length, which is far above the tolerance a coordinate is
   * stored to. The points are therefore compared where they lie, at the
   * tolerance one boundary node is placed to. The piece's own ends are added
   * first, so a node that is one of them keeps the piece's own geometry and
   * splits nothing off it */
  double tol = buffer_node_tolerance(point->x, point->y);
  for (uint32_t i = 0; i < *count; i++)
  {
    if (fabs(points[i].parameter - parameter) <= MEOS_GEOM_TOLERANCE ||
        (fabs(points[i].point.x - point->x) <= tol &&
         fabs(points[i].point.y - point->y) <= tol))
      return;
  }
  if (*count >= capacity)
    return;
  points[*count].point = *point;
  points[*count].parameter = parameter;
  (*count)++;
}

/**
 * @brief Split a linear buffer piece at the supplied intersection nodes
 */
static void
buffer_split_segment(const Edge *piece, const MeosArray *intersections,
  BufferNodeIndex *ix, MeosArray *result)
{
  assert(piece); assert(intersections); assert(ix); assert(result);
  assert(piece->etype == EDGE_POLYSEG);
  uint32_t ncand;
  const uint32_t *cand = buffer_node_index_cand(piece, ix, &ncand);
  /* At most the nodes reaching this piece plus its two endpoints */
  uint32_t capacity = ncand + 2;
  BufferSplitPoint *points = palloc(sizeof(BufferSplitPoint) * capacity);
  uint32_t count = 0;
  POINT2D start = {piece->x1, piece->y1};
  POINT2D end = {piece->x2, piece->y2};
  buffer_split_point_add(points, &count, capacity, &start, 0.0);
  buffer_split_point_add(points, &count, capacity, &end, 1.0);
  for (uint32_t c = 0; c < ncand; c++)
  {
    POINT2D *point = (POINT2D *) meos_array_get_intl(intersections, cand[c]);
    if (! buffer_piece_contains_point(piece, point))
      continue;
    double parameter = buffer_segment_parameter(piece, point->x, point->y);
    /* Ignore nodes outside the segment due to numerical noise */
    if (parameter < -MEOS_GEOM_TOLERANCE || parameter > 1.0 + MEOS_GEOM_TOLERANCE)
      continue;
    if (parameter < 0.0)
      parameter = 0.0;
    else if (parameter > 1.0)
      parameter = 1.0;
    buffer_split_point_add(points, &count, capacity, point, parameter);
  }
  buffer_split_point_sort(points, count);

  /* Generate one segment between every pair of consecutive nodes */
  for (uint32_t i = 0; i + 1 < count; i++)
  {
    POINT2D p1 = points[i].point;
    POINT2D p2 = points[i + 1].point;
    if (hypot(p2.x - p1.x, p2.y - p1.y) <= MEOS_GEOM_TOLERANCE)
      continue;
    Edge split;
    memset(&split, 0, sizeof(Edge));
    split.ext = EDGE_NO_EXT;
    split.etype = EDGE_POLYSEG;
    split.x1 = p1.x;
    split.y1 = p1.y;
    split.x2 = p2.x;
    split.y2 = p2.y;
    edge_array_add(result, &split);
  }
  pfree(points);
}

/**
 * @brief Split a circular buffer piece at supplied intersection nodes
 */
static void
buffer_split_arc(const Edge *piece, const MeosArray *intersections,
  BufferNodeIndex *ix, MeosArray *result)
{
  assert(piece); assert(intersections); assert(ix); assert(result);
  assert(piece->etype == EDGE_POLYARC);
  uint32_t ncand;
  const uint32_t *cand = buffer_node_index_cand(piece, ix, &ncand);
  uint32_t capacity = ncand + 2;
  BufferSplitPoint *points = palloc(sizeof(BufferSplitPoint) * capacity);
  uint32_t count = 0;
  POINT2D start = {piece->x1, piece->y1};
  POINT2D end = {piece->x2, piece->y2};
  double sweep = buffer_arc_sweep(piece);
  buffer_split_point_add(points, &count, capacity, &start, 0.0);
  buffer_split_point_add(points, &count, capacity, &end, sweep);
  for (uint32_t c = 0; c < ncand; c++)
  {
    POINT2D *point = (POINT2D *) meos_array_get_intl(intersections, cand[c]);
    if (! buffer_piece_contains_point(piece, point))
      continue;
    double parameter = buffer_arc_parameter(piece, point);
    /* Ignore nodes outside the finite arc */
    if (parameter < -MEOS_GEOM_TOLERANCE || parameter > sweep + MEOS_GEOM_TOLERANCE)
      continue;
    if (parameter < 0.0)
      parameter = 0.0;
    else if (parameter > sweep)
      parameter = sweep;
    buffer_split_point_add(points, &count, capacity, point, parameter);
  }
  buffer_split_point_sort(points, count);
  /* Generate one circular arc between every consecutive pair of nodes */
  for (uint32_t i = 0; i + 1 < count; i++)
  {
    double theta_start, theta_end;
    if (piece->ext->ccw)
    {
      theta_start = piece->ext->theta0 + points[i].parameter;
      theta_end = piece->ext->theta0 + points[i + 1].parameter;
    }
    else
    {
      theta_start = piece->ext->theta0 - points[i].parameter;
      theta_end = piece->ext->theta0 - points[i + 1].parameter;
    }
    double sub_sweep = points[i + 1].parameter - points[i].parameter;
    if (sub_sweep <= MEOS_GEOM_TOLERANCE)
      continue;

    /* Use the actual sorted intersection coordinates as endpoints.
     * This avoids unnecessarily recomputing the coordinates and preserves
     * the exact node shared with another boundary piece. */
    POINT2D p1 = points[i].point;
    POINT2D p2 = points[i + 1].point;
    EdgeExt splitext;
    Edge split;
    memset(&split, 0, sizeof(Edge));
    edge_ext_attach(&split, &splitext);
    split.etype = EDGE_POLYARC;
    split.x1 = p1.x;
    split.y1 = p1.y;
    split.x2 = p2.x;
    split.y2 = p2.y;
    split.ext->cx = piece->ext->cx;
    split.ext->cy = piece->ext->cy;
    split.ext->radius = piece->ext->radius;
    split.ext->theta0 = theta_start;
    split.ext->theta1 = theta_end;
    split.ext->ccw = piece->ext->ccw;
    edge_array_add(result, &split);
  }
  pfree(points);
}

/**
 * @brief Collect the boundary pieces of an areal geometry
 * @details #geom_extract_edges() decomposes every geometry the clip engine
 * supports into straight and circular edges, whatever its ring count, its
 * component count, and whether a ring is a line string, a circular string or a
 * compound curve of both. An edge carries exactly what a piece holds, so
 * reading the boundary through it is what lets the overlay run on a geometry
 * that is not one circular ring: the buffer of a line string is a compound
 * curve, and the union of two buffers has holes and several surfaces.
 */
static void
buffer_piece_from_edge(const Edge *edge, Edge *piece, EdgeExt *ext)
{
  assert(edge); assert(piece); assert(ext);
  memset(piece, 0, sizeof(Edge));
  piece->ext = EDGE_NO_EXT;
  piece->x1 = edge->x1;
  piece->y1 = edge->y1;
  piece->x2 = edge->x2;
  piece->y2 = edge->y2;
  if (edge->etype == EDGE_POLYARC || edge->etype == EDGE_LINEARC)
  {
    edge_ext_attach(piece, ext);
    piece->etype = EDGE_POLYARC;
    piece->ext->cx = edge->ext->cx;
    piece->ext->cy = edge->ext->cy;
    piece->ext->radius = edge->ext->radius;
    piece->ext->theta0 = edge->ext->theta0;
    piece->ext->theta1 = edge->ext->theta1;
    piece->ext->ccw = edge->ext->ccw;
  }
  else
    piece->etype = EDGE_POLYSEG;
}

/**
 * @brief Collect the boundary pieces an edge set draws
 * @details See #buffer_piece_from_edge()
 * @param[in] edges Edges, as #geom_extract_edges() gives them
 * @param[in,out] pieces Pieces
 */
static bool
buffer_pieces_from_edges(const MeosArray *edges, MeosArray *pieces)
{
  assert(edges); assert(pieces);
  for (uint32_t i = 0; i < edges->count; i++)
  {
    const Edge *edge = (const Edge *) meos_array_get_intl(edges, i);
    if (! edge || ! buffer_is_boundary_edge(edge))
      continue;
    Edge piece;
    EdgeExt pieceext;
    buffer_piece_from_edge(edge, &piece, &pieceext);
    edge_array_add(pieces, &piece);
  }
  return meos_array_count_intl(pieces) > 0;
}

/**
 * @brief Collect the boundary pieces of an areal geometry
 * @details #buffer_pieces_from_edges() over its edges
 */
static bool
buffer_pieces_from_geometry(const LWGEOM *geom, MeosArray *pieces)
{
  assert(geom); assert(pieces);
  MeosArray *edges = geom_extract_edges(geom);
  bool result = buffer_pieces_from_edges(edges, pieces);
  edge_array_destroy(edges);
  return result;
}

/**
 * @brief Split all pieces of a buffer boundary at intersection nodes
 * @details Every resulting piece is either a straight segment or an exact
 * circular arc. A circular arc stays an arc, never a chord approximating it.
 */
static void
buffer_split_pieces(const MeosArray *pieces, const MeosArray *intersections,
  MeosArray *result)
{
  assert(pieces); assert(intersections); assert(result);
  /* Each piece yields itself, and each intersection splits about two pieces
   * once: the room is taken in one step (#edge_array_reserve) rather than
   * doubled from the array's first sixteen slots, each doubling copying every
   * piece split before */
  edge_array_reserve(result, pieces->count + 2 * (size_t) intersections->count);
  /* Every piece is split at the same intersections, so they are indexed once
   * for all of them rather than scanned once per piece */
  BufferNodeIndex ix;
  buffer_node_index_nodes(&ix, intersections, 0.0);
  for (uint32_t i = 0; i < pieces->count; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, i);
    if (! piece)
      continue;
    if (piece->etype == EDGE_POLYSEG)
      buffer_split_segment(piece, intersections, &ix, result);
    else if (piece->etype == EDGE_POLYARC)
      buffer_split_arc(piece, intersections, &ix, result);
  }
  buffer_node_index_free(&ix);
}

/*****************************************************************************
 * Native buffer boundary classification
 *****************************************************************************/

/**
 * @brief Compute a representative point in the interior of a buffer piece
 * @details For a segment the midpoint is used. For a circular arc the angular
 * midpoint is used. The returned point is therefore exactly on the supporting
 * circle and does not approximate the arc by a chord.
 */
static bool
buffer_piece_midpoint(const Edge *piece, POINT2D *point)
{
  assert(piece); assert(point);
  if (piece->etype == EDGE_POLYSEG)
  {
    point->x = (piece->x1 + piece->x2) * 0.5;
    point->y = (piece->y1 + piece->y2) * 0.5;
    return true;
  }
  if (piece->etype == EDGE_POLYARC)
  {
    double sweep = buffer_arc_sweep(piece);
    if (sweep <= MEOS_GEOM_TOLERANCE)
      return false;
    double theta;
    if (piece->ext->ccw)
      theta = piece->ext->theta0 + sweep * 0.5;
    else
      theta = piece->ext->theta0 - sweep * 0.5;
    point->x = piece->ext->cx + piece->ext->radius * cos(theta);
    point->y = piece->ext->cy + piece->ext->radius * sin(theta);
    return true;
  }
  return false;
}

/**
 * @brief Return true if a point is one of the nodes the boundaries were cut at
 * @details Two computations of one node are one node however far apart the
 * arithmetic leaves them, which is the question #buffer_points_equal asks the
 * chaining and the one asked here, on the same tolerance
 * @param[in] nodes Nodes, as #POINT2D
 * @param[in] point Point
 */
static bool
buffer_point_is_node(const MeosArray *nodes, POINT2D point)
{
  assert(nodes);
  double tol = buffer_node_tolerance(point.x, point.y);
  for (uint32_t i = 0; i < nodes->count; i++)
  {
    const POINT2D *node = (const POINT2D *) meos_array_get_intl(nodes, i);
    double ntol = Max(tol, buffer_node_tolerance(node->x, node->y));
    if (fabs(node->x - point.x) <= ntol && fabs(node->y - point.y) <= ntol)
      return true;
  }
  return false;
}

/**
 * @brief Classify one split boundary piece with respect to a geometry
 * @details The representative point is located against the complete other
 * buffer. This is a classification of the boundary itself:
 * - EXTERIOR  -> the piece lies outside the other buffer and may belong
 *   to the exterior union boundary.
 * - INTERIOR  -> the piece lies inside the other buffer and must not
 *   belong to the exterior union boundary.
 * - BOUNDARY  -> the piece coincides with, or touches, the other boundary.
 *   This case is retained for the later coincident-boundary handling.
 *
 * The midpoint is a point the overlay constructs, so it reads as ON the other
 * boundary within the rounding of its coordinates, and a piece running at an
 * angle of a rounding away from an edge of the other reads so as well as one
 * running along it. The two are told apart by the ends of the piece. A stretch
 * the two boundaries share is bounded by nodes, since the exact meeting of two
 * segments (#linesegm_intersect) reports both ends of their overlap, so a piece
 * lying along the other boundary ends at a node at both ends. An end that is
 * not a node is an input vertex, as every piece is an input edge cut at the
 * nodes alone, and the piece does not cross the other boundary between its
 * ends, so where that vertex stands is where the piece stands: it is located
 * exactly, as #relate_point_in_area_index locates an input vertex
 * @param[in] piece Piece
 * @param[in] other Locator of the other geometry
 * @param[in] nodes Nodes the boundaries were cut at, as #POINT2D
 */
static EdgeLocation
buffer_classify_piece(const Edge *piece, BufferLocator *other,
  const MeosArray *nodes)
{
  assert(piece); assert(other); assert(nodes);
  POINT2D midpoint;
  if (! buffer_piece_midpoint(piece, &midpoint))
    return BUFFER_PIECE_BOUNDARY;
  int location = buffer_locator_point(other, midpoint.x, midpoint.y);
  if (location == 1)
  {
    POINT2D ends[2] = {{piece->x1, piece->y1}, {piece->x2, piece->y2}};
    for (int k = 0; k < 2 && location == 1; k++)
    {
      if (buffer_point_is_node(nodes, ends[k]))
        continue;
      int at_end = buffer_locator_locate(other, ends[k].x, ends[k].y, true);
      if (at_end != 1)
        location = at_end;
    }
  }
  switch (location)
  {
    case 0:
      return BUFFER_PIECE_INTERIOR;
    case 1:
      return BUFFER_PIECE_BOUNDARY;
    case 2:
      return BUFFER_PIECE_EXTERIOR;
    default:
      return BUFFER_PIECE_BOUNDARY;
  }
}

/*****************************************************************************
 * Buffer overlay - coincident boundary classification
 *****************************************************************************/

/**
 * @brief Compute a point on the left/right side of a buffer piece
 * @details The piece orientation determines the tangent direction.
 * For a circular arc, the tangent is evaluated at the angular midpoint.
 * The returned points are very close to the boundary. They are used only to
 * determine which side of a coincident boundary the other buffer occupies.
 */
static bool
buffer_piece_side_points(const Edge *piece, double epsilon,
  POINT2D *left, POINT2D *right)
{
  assert(piece); assert(left); assert(right);
  POINT2D midpoint;
  if (! buffer_piece_midpoint(piece, &midpoint))
    return false;
  double tx, ty;
  if (piece->etype == EDGE_POLYSEG)
  {
    tx = piece->x2 - piece->x1;
    ty = piece->y2 - piece->y1;
  }
  else if (piece->etype == EDGE_POLYARC)
  {
    double sweep = buffer_arc_sweep(piece);
    if (sweep <= MEOS_GEOM_TOLERANCE)
      return false;
    double theta;
    if (piece->ext->ccw)
      theta = piece->ext->theta0 + sweep * 0.5;
    else
      theta = piece->ext->theta0 - sweep * 0.5;
    /* Tangent to a circle */
    if (piece->ext->ccw)
    {
      tx = -sin(theta);
      ty =  cos(theta);
    }
    else
    {
      tx =  sin(theta);
      ty = -cos(theta);
    }
  }
  else
  {
    return false;
  }
  double length = hypot(tx, ty);
  if (length <= MEOS_GEOM_TOLERANCE)
    return false;
  tx /= length;
  ty /= length;
  /* Left-hand normal */
  double nx = -ty;
  double ny =  tx;
  left->x  = midpoint.x + epsilon * nx;
  left->y  = midpoint.y + epsilon * ny;
  right->x = midpoint.x - epsilon * nx;
  right->y = midpoint.y - epsilon * ny;
  return true;
}

/**
 * @brief Determine which side of a boundary piece is inside a geometry
 * @return Return values:
 *   -1 : neither side is interior
 *    0 : left side is interior
 *    1 : right side is interior
 *    2 : both sides are interior
 * Boundary classification is treated conservatively: if an offset point
 * still falls on the boundary, the offset distance is increased.
 */
static int
buffer_piece_interior_side(const Edge *piece, BufferLocator *geom)
{
  assert(piece); assert(geom);
  /* Start with a small displacement relative to the piece itself */
  double scale = 1.0;
  if (piece->etype == EDGE_POLYARC)
    scale = piece->ext->radius;
  else
    scale = hypot(piece->x2 - piece->x1, piece->y2 - piece->y1);
  if (scale <= MEOS_GEOM_TOLERANCE)
    scale = 1.0;
  double epsilon = fmax(MEOS_GEOM_TOLERANCE * 100.0, scale * 1.0e-8);
  for (int attempt = 0; attempt < 4; attempt++)
  {
    POINT2D left, right;
    if (! buffer_piece_side_points(piece, epsilon, &left, &right))
      return -1;
    int left_loc = buffer_locator_point(geom, left.x, left.y);
    int right_loc = buffer_locator_point(geom, right.x, right.y);

    /* #buffer_locator_point():
     *   0 = interior
     *   1 = boundary
     *   2 = exterior */
    if (left_loc != 1 && right_loc != 1)
    {
      bool left_inside = left_loc == 0;
      bool right_inside = right_loc == 0;
      if (left_inside && right_inside)
        return 2;
      if (left_inside)
        return 0;
      if (right_inside)
        return 1;
      return -1;
    }
    epsilon *= 10.0;
  }
  return -1;
}

/**
 * @brief Determine whether a coincident boundary piece is an exterior boundary
 * of the union
 * @details This is based on the side occupied by the other geometry.
 * - If the other geometry occupies the same side as this buffer, the common
 *   boundary is external to the union.
 * - If the other geometry occupies the opposite side, the common boundary is
 *   internal to the union.
 */
static int
buffer_classify_coincident_piece(const Edge *piece, BufferLocator *owner,
  BufferLocator *other)
{
  assert(piece); assert(owner); assert(other);
  int owner_side = buffer_piece_interior_side(piece, owner);
  int other_side = buffer_piece_interior_side(piece, other);
  /* We need to know the side occupied by both geometries. */
  if (owner_side < 0 || other_side < 0)
    return -1;
  /* Both geometries occupy the same side of the boundary.
   * The boundary is external to their union. */
  if (owner_side == other_side)
    return 1;
  /* The geometries occupy opposite sides.
   * The coincident boundary lies inside the union. */
  if ((owner_side == 0 && other_side == 1) ||
      (owner_side == 1 && other_side == 0))
    return 0;
  /* Degenerate/tangential situation. Defer it. */
  return -1;
}

/**
 * @brief Collect the exact intersection nodes of two edge sets, read over the
 * pairs of their edges whose boxes may meet, into the intersection array
 * @details The existing low-level intersection routines operate on MeosArray,
 * so the points of one edge pair are collected into a scratch array and
 * transferred. That array is built ONCE for the whole walk and reset per pair:
 * it holds only the points of the pair being examined, so its contents are
 * per-pair while its storage is not, and #meos_array_create would otherwise
 * allocate MEOS_ARRAY_INITIAL_SIZE slots and free them again for every one of
 * the n*m pairs.
 * @param[in] a1,a2 Edges of the two sets
 * @param[in] pairs,npairs The pairs #buffer_edge_pairs_across() returns
 * @param[in,out] intersections Nodes
 */
static bool
buffer_pairs_collect(const MeosArray *a1, const MeosArray *a2,
  const BufferEdgePair *pairs, uint32_t npairs, MeosArray *intersections)
{
  assert(a1); assert(a2); assert(intersections);
  /* The scratch array the collectors write into, reused across the walk */
  MeosArray *points = meos_array_create(sizeof(POINT2D));
  if (! points)
    return false;
  /* The pairs whose boxes may meet are met in the order of a walk over every
   * pair, which is the order the nodes are collected in. A pair holding an
   * edge that bounds no surface is one no collector below reads */
  for (uint32_t p = 0; p < npairs; p++)
  {
    const Edge *e1 = (const Edge *) meos_array_get_intl(a1, (int) pairs[p].i);
    const Edge *e2 = (const Edge *) meos_array_get_intl(a2, (int) pairs[p].j);
    /* Two edges whose boxes lie apart cannot meet. The band is the one the
     * meeting test itself works to: each Edge carries the tolerance
     * #edge_set_tolerance reads off its OWN coordinates, so the reject and
     * the kernel behind it ask one question. Bounding the reject tighter --
     * by an absolute MEOS_GEOM_TOLERANCE, which at projected coordinates is
     * orders of magnitude smaller -- discards pairs the kernel answers */
    double band = Max(Max(e1->tol, e2->tol), MEOS_GEOM_TOLERANCE);
    if (e1->xmax < e2->xmin - band ||
        e2->xmax < e1->xmin - band ||
        e1->ymax < e2->ymin - band ||
        e2->ymax < e1->ymin - band)
      continue;
    /* The existing intersection collectors expect MeosArray, and each
     * appends to what it is given, so the pair starts from an empty one */
    meos_array_reset(points);

    if (e1->etype == EDGE_POLYSEG && e2->etype == EDGE_POLYSEG)
      buffer_collect_line_line_intersections(e1, e2, points);
    else if (e1->etype == EDGE_POLYSEG && e2->etype == EDGE_POLYARC)
      buffer_collect_line_arc_intersections(e1, e2, points);
    else if (e1->etype == EDGE_POLYARC && e2->etype == EDGE_POLYSEG)
      buffer_collect_line_arc_intersections(e2, e1, points);
    else if (e1->etype == EDGE_POLYARC && e2->etype == EDGE_POLYARC)
      buffer_collect_arc_arc_intersections(e1, e2, points);

    /* Transfer the points to the intersection array */
    for (uint32_t k = 0; k < points->count; k++)
    {
      const POINT2D *point = (const POINT2D *) meos_array_get_intl(points, k);
      if (point)
        buffer_intersections_add(intersections, point->x, point->y);
    }
  }
  meos_array_destroy(points);
  return true;
}

/*****************************************************************************
 * Buffer overlay - union relation dispatch
 *****************************************************************************/

/*****************************************************************************
 * Buffer overlay - union boundary selection
 *****************************************************************************/

/**
 * @brief Add a selected piece, recording which side of it the answer lies on
 * @details THE CHAINING WALK NEEDS ONE FRAME AND THE PIECES DO NOT CARRY ONE.
 * A piece arrives in the direction its OWN geometry happens to be written in,
 * and the two operands are written independently, so a walk crossing from one
 * boundary to the other reverses the side the answer sits on halfway round.
 * Where exactly two piece-ends meet that costs nothing, because there is no
 * choice to make. At a node FOUR of them share it decides the answer, and no
 * ordering rule alone can be right in both frames at once.
 * Near a piece the answer coincides with the piece's OWN geometry on one side,
 * and which side is #buffer_piece_interior_side().
 * THE PIECE IS STORED AS IT ARRIVES. Reversing it here answers the same
 * question and rotates the start vertex of every ring assembled from it, which
 * is a spelling change across the whole surface for a defect living at pinch
 * nodes alone.
 * A side that cannot be read leaves the flag false, and the walk falls back on
 * the ordering by itself, which is what it has to go on today.
 * @param[in,out] result Selected pieces
 * @param[in] piece Piece
 * @param[in] own Locator of the geometry the piece bounds
 * @param[in,out] deferred Where non-NULL, the side is not read here but asked
 * there, for #buffer_frame_where_read() to read where the walk consults it
 * @param[in,out] rings The rings of the geometry the piece bounds @nullable
 * @param[in] ring The ring the piece is cut from, -1 where it is not known
 */
static void
buffer_add_selected_piece(MeosArray *result, const Edge *piece,
  BufferLocator *own, MeosArray *deferred, BufferOperandRings *rings,
  int32_t ring)
{
  assert(result); assert(piece); assert(own);
  BufferSelected kept;
  kept.e = *piece;
  kept.answer_left = false;
  if (deferred)
  {
    BufferSideAsk ask = { meos_array_count_intl(result), own, rings, ring };
    meos_array_add_intl(deferred, &ask);
  }
  else
    /* 0 = the geometry's interior lies LEFT of the piece, 1 = RIGHT */
    kept.answer_left = (buffer_piece_interior_side(&kept.e, own) == 0);
  buffer_selected_add(result, &kept);
}

/**
 * @brief Resolve coincident pieces belonging to one buffer
 * @details Which side each interior lies on is the whole of what the operation
 * needs. Where both lie on THE SAME SIDE the two overlap along the piece, so
 * it bounds their union and their intersection alike. Where they lie on
 * OPPOSITE SIDES the interiors meet along it without overlapping: a union
 * reads it as interior, and an intersection as bounding a region that is not
 * there.
 * A piece kept is added with the side the answer lies on
 * (#buffer_add_selected_piece), and one both boundaries carry is added once.
 * @param[in] piece Piece of the boundary of @p owner
 * @param[in] owner,other Locators of the geometry the piece belongs to and of
 * the one it lies on
 * @param[out] result Selected pieces, an array of @p BufferSelected
 */
static bool
buffer_resolve_coincident_piece(Edge *piece, BufferLocator *owner,
  BufferLocator *other, MeosArray *result)
{
  assert(piece); assert(owner); assert(other); assert(result);
  int classification = buffer_classify_coincident_piece(piece, owner, other);
  /* Unknown / degenerate topology */
  if (classification < 0)
    return false;
  if (classification == 1 && ! buffer_piece_array_contains(result, piece))
    buffer_add_selected_piece(result, piece, owner, NULL, NULL, -1);
  return true;
}

/**
 * @brief Return true if a point is one of the nodes the boundaries were cut
 * at, read out of a node index of them
 * @details #buffer_point_is_node, asking only the nodes the index gathers,
 * which are every node the test can accept where the index was sized from
 * the point as well (#buffer_node_index_nodes)
 * @param[in,out] ix Node index of @p nodes
 * @param[in] nodes Nodes, as #POINT2D
 * @param[in] point Point
 */
static bool
buffer_node_index_holds(BufferNodeIndex *ix, const MeosArray *nodes,
  POINT2D point)
{
  assert(ix); assert(nodes);
  uint32_t ncand;
  const uint32_t *cand = buffer_node_index_at(ix, point, &ncand);
  for (uint32_t c = 0; c < ncand; c++)
  {
    if (buffer_points_equal(
          *(const POINT2D *) meos_array_get_intl(nodes, (int) cand[c]), point))
      return true;
  }
  return false;
}

/**
 * @brief Return the largest coordinate the ends of some pieces carry
 */
static double
buffer_pieces_scale(const MeosArray *pieces)
{
  assert(pieces);
  double scale = 0.0;
  for (uint32_t i = 0; i < pieces->count; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, (int) i);
    scale = Max(scale, Max(Max(fabs(piece->x1), fabs(piece->y1)),
      Max(fabs(piece->x2), fabs(piece->y2))));
  }
  return scale;
}

/**
 * @brief Classify the pieces of one boundary with respect to the other
 * geometry, in their order
 * @details A piece does not cross the other boundary between its ends, since
 * the boundaries were cut at every point they meet, so two pieces meeting at
 * a point that is not a node, where the other boundary does not pass, stand
 * on the same side of it: the first one's interior or exterior is the
 * second's. A piece starting where the one before it ends takes its location
 * there, and every other piece is located by #buffer_classify_piece, as is
 * every piece where @p ix is NULL. A piece lying on the other boundary ends at
 * nodes at both ends, and so does not take the location of the one before it
 * @param[in] pieces Pieces of the boundary
 * @param[in] other Locator of the other geometry
 * @param[in] nodes Nodes the boundaries were cut at, as #POINT2D
 * @param[in,out] ix Node index of @p nodes, sized from the pieces as well @nullable
 * @param[out] locations Location of each piece
 */
static void
buffer_classify_pieces(const MeosArray *pieces, BufferLocator *other,
  const MeosArray *nodes, BufferNodeIndex *ix, EdgeLocation *locations)
{
  assert(pieces); assert(other); assert(nodes); assert(locations);
  const Edge *prev = NULL;
  for (uint32_t i = 0; i < pieces->count; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, (int) i);
    POINT2D mid;
    if (ix && prev && prev->x2 == piece->x1 && prev->y2 == piece->y1 &&
        (locations[i - 1] == BUFFER_PIECE_INTERIOR ||
         locations[i - 1] == BUFFER_PIECE_EXTERIOR) &&
        buffer_piece_midpoint(piece, &mid) &&
        ! buffer_node_index_holds(ix, nodes, buffer_piece_start(piece)))
      locations[i] = locations[i - 1];
    else
      locations[i] = buffer_classify_piece(piece, other, nodes);
    prev = piece;
  }
  return;
}

/**
 * @brief Select the pieces of two boundaries that bound the overlay
 * @details A piece of one boundary bounds the answer when it lies on the side
 * of the other geometry that the operation keeps, and the operation is the
 * whole of what tells the two apart:
 *
 *     union         exterior(A wrt B) + exterior(B wrt A)
 *     intersection  interior(A wrt B) + interior(B wrt A)
 *
 * so nothing about the two shapes enters beyond where each piece sits.
 * A piece lying ON the other boundary is coincident, and
 * #buffer_resolve_coincident_piece places it from the side each interior
 * occupies. One it cannot place is returned in @p boundary, which the caller
 * reads as a pair this does not answer.
 * @param[out] shared The pieces BOTH boundaries carry, each once. Two
 * boundaries running along one another carry the same piece, so a piece only
 * one of them holds is not a stretch they share however it classifies: two
 * boundaries touching at a point can each report a piece there, and the two
 * are different curves rather than one shared with itself. A caller keeping no
 * piece reads this as the stretch the pair meets along.
 * @param[out] coincident Set where either boundary carries a piece lying ON
 * the other. A resolved coincident piece the operation drops leaves neither
 * @p result nor @p boundary anything, so this is the only report of it, and it
 * tells a caller that a pair with nothing in @p shared is one whose reported
 * coincidence does not resolve rather than one meeting at nodes
 * @param[in,out] deferred The sides of the pieces kept in @p result that are
 * left for #buffer_frame_where_read() to read
 */
static void
buffer_select_overlay_boundary(const MeosArray *pieces_a, BufferLocator *loc_b,
  const MeosArray *pieces_b, BufferLocator *loc_a, const MeosArray *nodes,
  ClipOper oper, MeosArray *result, MeosArray *boundary, MeosArray *shared,
  bool *coincident, MeosArray *deferred, BufferOperandRings *rings_a,
  const int32_t *ring_a, BufferOperandRings *rings_b, const int32_t *ring_b)
{
  assert(pieces_a); assert(loc_b); assert(pieces_b); assert(loc_a);
  assert(nodes);
  assert(result); assert(boundary); assert(shared); assert(coincident);
  *coincident = false;
  /* The pieces each boundary reports as lying on the other, kept apart so that
   * only what BOTH report reaches @p shared */
  MeosArray *bnd_a = meos_array_create(sizeof(Edge));
  /* The side of the other geometry each of the two boundaries contributes */
  EdgeLocation keep = (oper == CL_INTERSECTION) ?
    BUFFER_PIECE_INTERIOR : BUFFER_PIECE_EXTERIOR;
  /* The pieces are classified in their order, a piece taking the location of
   * the one before it where the two meet off the nodes, which is told from a
   * node index of the nodes; a few pieces are each located, which costs less
   * than indexing the nodes */
  BufferNodeIndex ix;
  bool chained = pieces_a->count + pieces_b->count >= BUFFER_FRAME_MIN_PIECES;
  if (chained)
    buffer_node_index_nodes(&ix, nodes, Max(buffer_pieces_scale(pieces_a),
      buffer_pieces_scale(pieces_b)));
  EdgeLocation *locations = palloc(sizeof(EdgeLocation) *
    Max(Max(pieces_a->count, pieces_b->count), 1u));
  buffer_classify_pieces(pieces_a, loc_b, nodes, chained ? &ix : NULL,
    locations);
  /* Pieces belonging to A */
  for (uint32_t i = 0; i < pieces_a->count; i++)
  {
    Edge *piece = (Edge *) meos_array_get_intl(pieces_a, i);
    EdgeLocation location = locations[i];
    if (location == keep)
      buffer_add_selected_piece(result, piece, loc_a, deferred, rings_a,
        ring_a ? ring_a[i] : -1);
    else if (location == BUFFER_PIECE_BOUNDARY)
    {
      *coincident = true;
      buffer_pieces_add_unique(bnd_a, piece);
      if (! buffer_resolve_coincident_piece(piece, loc_a, loc_b, result))
        edge_array_add(boundary, piece);
    }
  }
  /* Pieces belonging to B */
  buffer_classify_pieces(pieces_b, loc_a, nodes, chained ? &ix : NULL,
    locations);
  for (uint32_t i = 0; i < pieces_b->count; i++)
  {
    Edge *piece = (Edge *) meos_array_get_intl(pieces_b, i);
    EdgeLocation location = locations[i];
    if (location == keep)
      buffer_add_selected_piece(result, piece, loc_b, deferred, rings_b,
        ring_b ? ring_b[i] : -1);
    else if (location == BUFFER_PIECE_BOUNDARY)
    {
      *coincident = true;
      /* A piece of B that A reports too is one curve the two run along; one
       * only B reports is a curve of B alone, whatever put it here. The curve
       * the two share is read off the first one's boundary, so it is A's
       * piece, in A's direction, that is kept */
      const Edge *mine = buffer_piece_array_find(bnd_a, piece);
      if (mine)
      {
        Edge kept = *mine;
        buffer_pieces_add_unique(shared, &kept);
      }
      if (! buffer_resolve_coincident_piece(piece, loc_b, loc_a, result))
        edge_array_add(boundary, piece);
    }
  }
  pfree(locations);
  if (chained)
    buffer_node_index_free(&ix);
  edge_array_destroy(bnd_a);
}

/*****************************************************************************
 * Buffer overlay - boundary piece chaining
 *****************************************************************************/

/**
 * @brief Test whether two points represent the same topological node
 */
static bool
buffer_points_equal(POINT2D p1, POINT2D p2)
{
  /* The two pieces meeting at a node each compute it, and the two results are
   * one node of the boundary however far apart the arithmetic leaves them.
   * That is the question #buffer_node_tolerance answers, and the collection of
   * the intersections and the splitting of the pieces already ask it that way;
   * chaining asks the same question, so it reads the same tolerance. Bounding
   * by a coordinate's own storage tolerance instead reads the two copies of
   * one node as two nodes, and a ring whose pieces are all present fails to
   * close */
  double tol = Max(buffer_node_tolerance(p1.x, p1.y),
    buffer_node_tolerance(p2.x, p2.y));
  return fabs(p1.x - p2.x) <= tol && fabs(p1.y - p2.y) <= tol;
}

/**
 * @brief Return the start point of a buffer piece
 */
static POINT2D
buffer_piece_start(const Edge *piece)
{
  assert(piece);
  POINT2D result;
  result.x = piece->x1;
  result.y = piece->y1;
  return result;
}

/**
 * @brief Return the end point of a buffer piece
 */
static POINT2D
buffer_piece_end(const Edge *piece)
{
  assert(piece);
  POINT2D result;
  result.x = piece->x2;
  result.y = piece->y2;
  return result;
}

/**
 * @brief Reverse the orientation of a buffer piece
 * @details Reversing an arc also reverses its direction of traversal.
 * Therefore theta1/theta2 are exchanged and ccw is inverted.
 */
static void
buffer_piece_reverse(Edge *piece)
{
  assert(piece);
  double tmp;
  tmp = piece->x1;
  piece->x1 = piece->x2;
  piece->x2 = tmp;
  tmp = piece->y1;
  piece->y1 = piece->y2;
  piece->y2 = tmp;
  if (piece->etype == EDGE_POLYARC)
  {
    tmp = piece->ext->theta0;
    piece->ext->theta0 = piece->ext->theta1;
    piece->ext->theta1 = tmp;
    piece->ext->ccw = ! piece->ext->ccw;
  }
}

/**
 * @brief Append one buffer piece to a compound curve
 * @details The orientation of the piece is assumed to be the desired traversal
 * direction.
 */
static void
buffer_append_piece_to_curve(LWCOMPOUND *curve, int32_t srid,
  const Edge *piece)
{
  assert(curve); assert(piece);
  POINT2D p1 = buffer_piece_start(piece);
  POINT2D p2 = buffer_piece_end(piece);
  if (piece->etype == EDGE_POLYSEG)
    buffer_add_segment(curve, srid, p1, p2);
  else if (piece->etype == EDGE_POLYARC)
    buffer_add_arc(curve, srid, piece->ext->cx, piece->ext->cy, piece->ext->radius,
      piece->ext->theta0, piece->ext->theta1, piece->ext->ccw, &p1, &p2);
}

/**
 * @brief Find an unused piece whose endpoint is connected to point.
 * @details If reverse is returned true, the piece must be reversed before it
 * is appended to the boundary.
 */
/**
 * @brief Return the direction a piece leaves one of its ends in
 * @details The tangent of a segment is the segment; the tangent of an arc is
 * the sine and cosine at the angle of the end it leaves, turned the way the
 * arc sweeps. Reading it AT AN END rather than at the midpoint is what tells
 * two pieces apart where they meet: their midpoints say nothing about the node
 * they share. See #buffer_piece_side_points(), which reads the same tangent
 * at the middle to find the sides of a piece
 * @param[in] piece Boundary piece
 * @param[in] at_start Read the direction it leaves its START in, rather than
 * the direction it arrives at its END from
 * @param[out] dx,dy Unit direction
 */
static bool
buffer_piece_end_direction(const Edge *piece, bool at_start,
  double *dx, double *dy)
{
  assert(piece); assert(dx); assert(dy);
  double tx, ty;
  if (piece->etype == EDGE_POLYSEG)
  {
    tx = piece->x2 - piece->x1;
    ty = piece->y2 - piece->y1;
  }
  else if (piece->etype == EDGE_POLYARC)
  {
    double sweep = buffer_arc_sweep(piece);
    if (sweep <= MEOS_GEOM_TOLERANCE)
      return false;
    double theta = at_start ? piece->ext->theta0 :
      (piece->ext->ccw ? piece->ext->theta0 + sweep : piece->ext->theta0 - sweep);
    if (piece->ext->ccw)
    {
      tx = -sin(theta);
      ty =  cos(theta);
    }
    else
    {
      tx =  sin(theta);
      ty = -cos(theta);
    }
  }
  else
    return false;
  double length = hypot(tx, ty);
  if (length <= MEOS_GEOM_TOLERANCE)
    return false;
  /* Leaving the END means travelling back along the piece */
  double sign = at_start ? 1.0 : -1.0;
  *dx = sign * tx / length;
  *dy = sign * ty / length;
  return true;
}

/**
 * @brief Return the piece a boundary continues into at a node, and whether it
 * is traversed in reverse
 * @details WHERE MORE THAN TWO PIECE-ENDS MEET AT ONE NODE the boundary pinches
 * -- two regions of the answer touch there at a single point -- and which piece
 * the walk takes decides whether it closes the two rings that are really there
 * or ONE ring that visits the node twice. The ring is chosen by turning as
 * sharply as the node allows, clockwise from the direction the walk arrives in,
 * which is the traversal that keeps each face of the boundary to itself.
 * A node where exactly two ends meet has one candidate and the rule does not
 * arise
 * @param[in] pieces Boundary pieces
 * @param[in,out] ix The pieces read by the node they meet at, which reports
 * the ones that can meet this node in the order this walk reaches them
 * @param[in] used Which of them the walk has taken
 * @param[in] point The node the walk stands on
 * @param[in] from_dx,from_dy The direction the walk arrived in, zero for the
 * first piece of a ring, which has no direction to turn from
 * @param[out] reverse Set when the piece is traversed from its end
 */
static int
buffer_find_connected_piece(const MeosArray *pieces, BufferNodeIndex *ix,
  const bool *used, POINT2D point, double from_dx, double from_dy,
  bool want_left, bool *reverse)
{
  assert(pieces); assert(ix); assert(used); assert(reverse);
  int best = -1;
  bool best_reverse = false;
  double best_turn = 0.0;
  /* A candidate KEEPING THE ANSWER ON THE SIDE THIS RING IS TRACING IT ON is
   * preferred over one crossing to the other side, and the ordering below then
   * chooses among those. Only a node several pieces share offers both, so this
   * decides exactly the case the ordering cannot */
  bool have_framed = false;
  bool have_direction = (from_dx != 0.0 || from_dy != 0.0);
  uint32_t ncand;
  const uint32_t *cand = buffer_node_index_at(ix, point, &ncand);
  for (uint32_t c = 0; c < ncand; c++)
  {
    uint32_t i = cand[c];
    if (used[i])
      continue;
    const BufferSelected *sel =
      (BufferSelected *) meos_array_get_intl(pieces, i);
    const Edge *piece = &sel->e;
    POINT2D start = buffer_piece_start(piece);
    POINT2D end = buffer_piece_end(piece);
    bool rev;
    if (buffer_points_equal(start, point))
      rev = false;
    else if (buffer_points_equal(end, point))
      rev = true;
    else
      continue;
    /* Traversing a piece backwards puts the answer on its other side */
    bool framed = (sel->answer_left != rev) == want_left;
    if (have_framed && ! framed)
      continue;
    if (framed && ! have_framed)
    {
      /* The first candidate holding the frame discards every earlier one */
      have_framed = true;
      best = -1;
      best_turn = 0.0;
    }
    /* The first piece of a ring, and a node with one candidate, need no turn */
    if (! have_direction)
    {
      *reverse = rev;
      return (int) i;
    }
    double dx, dy;
    if (! buffer_piece_end_direction(piece, ! rev, &dx, &dy))
    {
      /* A direction this cannot read orders nothing, so it is taken only where
       * nothing else offers itself */
      if (best < 0)
      {
        best = (int) i;
        best_reverse = rev;
        best_turn = 10.0;
      }
      continue;
    }
    /* The turn from the arriving direction to the leaving one, measured
     * clockwise so that the sharpest right turn scores highest. The walk
     * arrives travelling along (from_dx,from_dy) and leaves along (dx,dy) */
    double cross = from_dx * dy - from_dy * dx;
    double dot = from_dx * dx + from_dy * dy;
    double turn = -atan2(cross, dot);
    /* Read the turn as a full circle so that the FIRST piece round from the
     * direction the walk came back along is the smallest, which is the one
     * that keeps the walk on the face it is tracing rather than crossing to
     * the other side of the node.
     * A piece leaving in the direction the walk arrived in makes no turn at
     * all, and is therefore the LAST one round rather than the first. That is
     * what two boundaries TANGENT at the node offer, since the arc's tangent
     * there equals the segment's, so the turn sits exactly on the 0 / 2*pi
     * boundary and the side round-off puts it on would otherwise decide it.
     * Both directions are unit, so the tolerance the engine reads a
     * coordinate at settles the boundary for either sign */
    if (turn <= MEOS_GEOM_TOLERANCE)
      turn += 2.0 * M_PI;
    if (best < 0 || turn < best_turn)
    {
      best = (int) i;
      best_reverse = rev;
      best_turn = turn;
    }
  }
  if (best < 0)
    return -1;
  *reverse = best_reverse;
  return best;
}

/**
 * @brief Chain one connected boundary component and retain its ordered pieces
 * @details The returned piece array contains copies of the pieces in exactly
 * the traversal order used to construct the compound curve.
 * The input array is never modified.
 */
static LWCOMPOUND *
buffer_chain_ring_with_pieces(const MeosArray *pieces, BufferNodeIndex *ix,
  bool *used, uint32_t start_index, int32_t srid, MeosArray *ordered)
{
  assert(pieces); assert(ix); assert(used); assert(ordered);
  assert(start_index < pieces->count);
  const BufferSelected *first =
    (const BufferSelected *) meos_array_get_intl(pieces, start_index);
  if (! first)
    return NULL;
  LWCOMPOUND *curve = lwcompound_construct_empty(srid, 0, 0);
  if (! curve)
    return NULL;
  BufferSelected oriented = *first;
  /* The ring takes its first piece as it stands, so THAT piece fixes the side
   * this ring keeps the answer on. Reading the frame off the ring rather than
   * imposing one leaves every start vertex where it was */
  bool want_left = oriented.answer_left;
  buffer_append_piece_to_curve(curve, srid, &oriented.e);
  buffer_selected_add(ordered, &oriented);
  used[start_index] = true;
  POINT2D start = buffer_piece_start(&oriented.e);
  POINT2D current = buffer_piece_end(&oriented.e);
  /* The direction the walk arrives in, which is what decides its turn at a
   * node several pieces share. It is read from the piece just taken, in the
   * orientation it was taken in */
  double from_dx = 0.0, from_dy = 0.0;
  if (! buffer_piece_end_direction(&oriented.e, false, &from_dx, &from_dy))
    from_dx = from_dy = 0.0;
  while (! buffer_points_equal(current, start))
  {
    bool reverse = false;
    int index = buffer_find_connected_piece(pieces, ix, used, current,
      -from_dx, -from_dy, want_left, &reverse);
    if (index < 0)
    {
      lwgeom_free(lwcompound_as_lwgeom(curve));
      return NULL;
    }
    const BufferSelected *next =
      (const BufferSelected *) meos_array_get_intl(pieces, (uint32_t) index);
    if (! next)
    {
      lwgeom_free(lwcompound_as_lwgeom(curve));
      return NULL;
    }
    oriented = *next;
    /* Reverse only the local copy, which reverses its own copy of the
     * record of its fields. The input pieces must remain unchanged. */
    EdgeExt orientedext;
    if (reverse)
    {
      edge_ext_copy_into(&oriented.e, &orientedext);
      buffer_piece_reverse(&oriented.e);
    }
    buffer_append_piece_to_curve(curve, srid, &oriented.e);
    buffer_selected_add(ordered, &oriented);
    used[(uint32_t) index] = true;
    current = buffer_piece_end(&oriented.e);
    if (! buffer_piece_end_direction(&oriented.e, false, &from_dx, &from_dy))
      from_dx = from_dy = 0.0;
  }
  return curve;
}

/**
 * @brief Add a chained ring to the rings, as the simple loops it is made of
 * @details A walk that passes a node twice closes a ring touching itself
 * there, which bounds the right points and is not a ring OGC admits: two
 * surfaces touching at a point, or a hole touching its shell, are each two
 * rings. The walk is read back piece by piece, and a piece ending on a node
 * it passed already closes the loop drawn since that node, which is taken out
 * as a ring of its own. The containment the rings are classified by then
 * makes a loop inside another a hole and a loop beside it a shell. A ring
 * that never returns to a node is one loop and is added as it was chained
 * @param[in] ring Chained ring, owned by the rings or freed here
 * @param[in] ordered Its pieces in the order chained, owned likewise
 * @param[in] srid Spatial reference identifier
 * @param[out] rings Rings, as #BufferRingInfo
 */
static void
buffer_rings_add_loops(LWCOMPOUND *ring, MeosArray *ordered, int32_t srid,
  MeosArray *rings)
{
  assert(ring); assert(ordered); assert(rings);
  uint32_t n = ordered->count;
  /* The node each piece starts on, and the stack of the pieces not yet
   * closed into a loop, whose first node is nodes[0] */
  POINT2D *nodes = palloc(sizeof(POINT2D) * (n + 1));
  uint32_t *stack = palloc(sizeof(uint32_t) * (n + 1));
  uint32_t depth = 0, nloops = 0;
  MeosArray **loops = palloc(sizeof(MeosArray *) * (n + 1));
  for (uint32_t i = 0; i < n; i++)
  {
    const BufferSelected *sel =
      (const BufferSelected *) meos_array_get_intl(ordered, i);
    if (depth == 0)
      nodes[0] = buffer_piece_start(&sel->e);
    stack[depth++] = i;
    POINT2D end = buffer_piece_end(&sel->e);
    for (uint32_t k = 0; k < depth; k++)
    {
      if (! buffer_points_equal(nodes[k], end))
        continue;
      /* The pieces from the one starting on node k close a loop */
      MeosArray *loop = meos_array_create(sizeof(BufferSelected));
      for (uint32 m = k; m < depth; m++)
        buffer_selected_add(loop,
          meos_array_get_intl(ordered, stack[m]));
      loops[nloops++] = loop;
      depth = k;
      break;
    }
    if (depth > 0)
      nodes[depth] = end;
  }
  /* A ring returning to no node but its start is the one loop chained */
  if (nloops == 1 && depth == 0)
  {
    edge_array_destroy(loops[0]);
    BufferRingInfo info;
    memset(&info, 0, sizeof(BufferRingInfo));
    info.ring = ring;
    info.pieces = ordered;
    info.parent = -1;
    info.shell = -1;
    meos_array_add_intl(rings, &info);
  }
  else
  {
    lwgeom_free(lwcompound_as_lwgeom(ring));
    edge_array_destroy(ordered);
    for (uint32_t l = 0; l < nloops; l++)
    {
      LWCOMPOUND *curve = lwcompound_construct_empty(srid, 0, 0);
      for (uint32_t m = 0; m < loops[l]->count; m++)
        buffer_append_piece_to_curve(curve, srid,
          &((const BufferSelected *) meos_array_get_intl(loops[l], m))->e);
      BufferRingInfo info;
      memset(&info, 0, sizeof(BufferRingInfo));
      info.ring = curve;
      info.pieces = loops[l];
      info.parent = -1;
      info.shell = -1;
      meos_array_add_intl(rings, &info);
    }
  }
  pfree(loops); pfree(stack); pfree(nodes);
}

/**
 * @brief Chain all selected boundary pieces into closed rings
 * @details The resulting BufferRingInfo objects retain both the geometric
 * ring and the ordered boundary pieces used to construct it.
 */
static bool
buffer_chain_ring_infos(const MeosArray *pieces, int32_t srid,
  MeosArray *rings)
{
  assert(pieces); assert(rings);
  /* Every piece is read as a #BufferSelected, so an array of anything
   * narrower would be read past each element */
  assert(pieces->elem_size == sizeof(BufferSelected));
  if (pieces->count == 0)
    return true;
  bool *used = palloc0(sizeof(bool) * pieces->count);
  /* Every ring chained here reads the same pieces, so the node index is built
   * once for all of them rather than once per ring */
  BufferNodeIndex ix;
  buffer_node_index_make(&ix, pieces);
  uint32_t used_count = 0;
  while (used_count < pieces->count)
  {
    uint32_t start_index = UINT32_MAX;
    for (uint32_t i = 0; i < pieces->count; i++)
    {
      if (! used[i])
      {
        start_index = i;
        break;
      }
    }
    if (start_index == UINT32_MAX)
      break;
    MeosArray *ordered = meos_array_create(sizeof(BufferSelected));
    if (! ordered)
    {
      pfree(used); buffer_node_index_free(&ix);
      return false;
    }
    LWCOMPOUND *ring = buffer_chain_ring_with_pieces(pieces, &ix, used,
      start_index, srid, ordered);
    if (! ring)
    {
      edge_array_destroy(ordered); pfree(used); buffer_node_index_free(&ix);
      return false;
    }
    /* Count the pieces consumed by this ring */
    uint32_t new_used_count = 0;
    for (uint32_t i = 0; i < pieces->count; i++)
    {
      if (used[i])
        new_used_count++;
    }
    if (new_used_count == used_count)
    {
      lwgeom_free(lwcompound_as_lwgeom(ring));
      edge_array_destroy(ordered); pfree(used); buffer_node_index_free(&ix);
      return false;
    }
    used_count = new_used_count;
    buffer_rings_add_loops(ring, ordered, srid, rings);
  }
  pfree(used); buffer_node_index_free(&ix);
  return used_count == pieces->count;
}

/**
 * @brief Find a point strictly inside a closed boundary ring, reading the
 * edges of the area it bounds
 * @details #buffer_ring_find_interior_point(), for a caller that holds the
 * edges #buffer_ring_edges() reads off the ring
 * @param[in] arr Edges of the area the ring bounds
 * @param[out] x,y Point found
 */
static bool
buffer_ring_find_interior_point_edges(const MeosArray *arr, double *x,
  double *y)
{
  assert(arr); assert(x); assert(y);
  /* Each candidate is read off a piece of the ring and located against the
   * area the ring bounds, and that area carries the SAME pieces: a curve
   * polygon whose one ring is this one. Its edges answer both questions, so
   * they are read once rather than once as the ring and again as the polygon.
   * The displacement a candidate stands at is taken along the piece's own
   * geometry, which an edge carries whichever of the two types the extraction
   * tags it with, and which is why the walk below reads both */
  if (arr->count == 0)
    return false;
  int npedges = (int) arr->count;
  Edge **pedges = palloc(sizeof(Edge *) * Max(npedges, 1));
  for (int e = 0; e < npedges; e++)
    pedges[e] = (Edge *) meos_array_get_intl(arr, e);
  for (uint32_t i = 0; i < arr->count; i++)
  {
    Edge *edge = (Edge *) meos_array_get_intl(arr, i);
    if (! edge)
      continue;

    double mx, my;
    double nx, ny;
    double scale;
    /* Straight edges */
    if (edge->etype == EDGE_POLYSEG || edge->etype == EDGE_LINESEG)
    {
      mx = (edge->x1 + edge->x2) * 0.5;
      my = (edge->y1 + edge->y2) * 0.5;
      double length = hypot(edge->x2 - edge->x1, edge->y2 - edge->y1);
      if (length <= 0.0)
        continue;
      /* Unit normal of the directed edge */
      nx = -(edge->y2 - edge->y1) / length;
      ny =  (edge->x2 - edge->x1) / length;
      scale = length;
    }
    /* Circular arcs */
    else if (edge->etype == EDGE_POLYARC || edge->etype == EDGE_LINEARC)
    {
      double sweep = arc_span_sweep(edge->ext->theta0, edge->ext->theta1,
        edge->ext->ccw);
      if (sweep <= 0.0 || edge->ext->radius <= 0.0)
        continue;
      double theta = edge->ext->ccw ?
        edge->ext->theta0 + sweep * 0.5 : edge->ext->theta0 - sweep * 0.5;
      mx = edge->ext->cx + edge->ext->radius * cos(theta);
      my = edge->ext->cy + edge->ext->radius * sin(theta);
      /* The radial direction, which is the normal of the arc there */
      nx = (mx - edge->ext->cx) / edge->ext->radius;
      ny = (my - edge->ext->cy) / edge->ext->radius;
      scale = edge->ext->radius;
    }
    else
      continue;

    /* Estimate a suitable displacement from the edge length or radius. The
     * progressively smaller ones keep the test usable in a narrow region, and
     * both sides are tried because which one the ring encloses depends on its
     * orientation. */
    double offsets[] = {
      scale * 1.0e-3,
      scale * 1.0e-4,
      scale * 1.0e-5,
      scale * 1.0e-6,
      scale * 1.0e-7
    };
    for (size_t k = 0; k < sizeof(offsets) / sizeof(offsets[0]); k++)
    {
      for (int side = 0; side < 2; side++)
      {
        double sign = side ? -1.0 : 1.0;
        double cx = mx + sign * nx * offsets[k];
        double cy = my + sign * ny * offsets[k];
        bool inside = buffer_edges_contain_point(pedges, npedges, cx, cy);
        if (inside)
        {
          *x = cx;
          *y = cy;
          pfree(pedges);
          return true;
        }
      }
    }
  }
  pfree(pedges);
  return false;
}

/**
 * @brief Return the edges of the area a closed boundary ring bounds
 * @details The edges of a curve polygon whose one ring is this one, welded as
 * #buffer_curvepoly_add_ring() welds the ring it adds, read off a polygon
 * that borrows the ring rather than one holding a copy of it: a copy shares
 * the points of the ring (#ptarray_clone), so welding it welds the ring, and
 * the edges are read off the same points either way
 * @param[in,out] ring Ring, welded here
 * @param[in] srid Spatial reference identifier
 */
static MeosArray *
buffer_ring_edges(LWCOMPOUND *ring, int32_t srid)
{
  assert(ring);
  buffer_ring_weld(ring);
  LWGEOM *member = lwcompound_as_lwgeom(ring);
  LWCURVEPOLY polygon;
  memset(&polygon, 0, sizeof(LWCURVEPOLY));
  polygon.type = CURVEPOLYTYPE;
  polygon.srid = srid;
  polygon.flags = lwflags(0, 0, 0);
  polygon.rings = &member;
  polygon.nrings = polygon.maxrings = 1;
  return geom_extract_edges(lwcurvepoly_as_lwgeom(&polygon));
}

/**
 * @brief Find a point strictly inside a closed boundary ring
 * @details A candidate point is generated close to the midpoint of a
 * boundary edge and displaced toward the interior. The candidate is
 * verified with the existing strict point-in-areal test.
 *
 * The displacement is progressively reduced if the initial candidate
 * is not suitable. This is important for narrow buffer regions where a
 * fixed displacement could cross the opposite boundary.
 */
static bool
buffer_ring_find_interior_point(LWCOMPOUND *ring, int32_t srid,
  double *x, double *y)
{
  assert(ring); assert(x); assert(y);
  MeosArray *arr = buffer_ring_edges(ring, srid);
  bool result = buffer_ring_find_interior_point_edges(arr, x, y);
  edge_array_destroy(arr);
  return result;
}

/**
 * @brief Compute a representative point strictly inside a boundary ring
 * @details The point is obtained from a boundary edge and verified using
 * strict interior containment.
 */
static bool
buffer_ring_representative_point(LWCOMPOUND *ring, int32_t srid,
  double *x, double *y)
{
  assert(ring); assert(x); assert(y);
  return buffer_ring_find_interior_point(ring, srid, x, y);
}

/**
 * @brief Test whether one boundary ring contains another ring
 * @details The representative point of the inner ring is tested against
 * the areal region bounded by the outer ring. The boundary is excluded
 * from the interior test, as #buffer_areal_contains_point() excludes it
 * @param[in,out] outer Locator over #buffer_ring_edges() of the outer ring
 * @param[in] inner Inner ring
 */
static bool
buffer_ring_contains_ring(BufferLocator *outer, const BufferRingInfo *inner)
{
  assert(outer); assert(inner);
  return buffer_locator_point(outer, inner->x, inner->y) == 0;
}

/**
 * @brief Release the ring and the pieces a boundary ring holds
 * @details A #BufferRingInfo owns the compound curve of its ring and the
 * array of pieces the ring is chained from, and neither is reachable from
 * anything else once the entry holding them goes. An entry whose ring has
 * moved to another array holds none, so releasing it again releases nothing
 * @param[in,out] info Boundary ring
 */
static void
buffer_ring_info_release(BufferRingInfo *info)
{
  assert(info);
  if (info->ring)
  {
    lwgeom_free(lwcompound_as_lwgeom(info->ring));
    info->ring = NULL;
  }
  if (info->pieces)
  {
    edge_array_destroy(info->pieces);
    info->pieces = NULL;
  }
  return;
}

/**
 * @brief Destroy an array of boundary rings together with what its entries
 * hold
 * @param[in] rings Array of boundary rings, owned by this function
 */
static void
buffer_ring_infos_destroy(MeosArray *rings)
{
  assert(rings);
  for (uint32_t i = 0; i < rings->count; i++)
  {
    BufferRingInfo *info = (BufferRingInfo *) meos_array_get_intl(rings, i);
    if (info)
      buffer_ring_info_release(info);
  }
  meos_array_destroy(rings);
  return;
}

/**
 * @brief Release the boundary rings a classification under construction holds
 * @param[in] infos Boundary rings, owned by this function
 * @param[in] count Number of rings the classification has taken
 */
static void
buffer_ring_infos_free(BufferRingInfo *infos, uint32_t count)
{
  assert(infos);
  for (uint32_t i = 0; i < count; i++)
    buffer_ring_info_release(&infos[i]);
  pfree(infos);
  return;
}

/**
 * @brief Release the edges of the rings a classification under construction
 * reads, as #buffer_ring_infos_free() releases the rings
 * @param[in] edges Edges of each ring, NULL where a ring has none, owned by
 * this function
 * @param[in] count Number of rings
 */
static void
buffer_ring_edges_free(MeosArray **edges, uint32_t count)
{
  assert(edges);
  for (uint32_t i = 0; i < count; i++)
    if (edges[i])
      edge_array_destroy(edges[i]);
  pfree(edges);
  return;
}

/**
 * @brief Build the containment hierarchy of closed boundary rings
 * @details For every ring, the immediate containing ring is identified
 * using the containment relation between rings. No ring orientation or
 * area calculation is required.
 * If A contains B and B contains C, then B is the parent of C even
 * though A also contains C. The depth is the number of ancestors:
 *   depth 0 -> shell
 *   depth 1 -> hole
 *   depth 2 -> shell
 *   depth 3 -> hole
 *   ...
 */
static bool
buffer_classify_rings(MeosArray *rings, int32_t srid,
  MeosArray *classified)
{
  assert(rings); assert(classified);
  uint32_t count = rings->count;
  if (count == 0)
    return true;
  BufferRingInfo *info = palloc0(sizeof(BufferRingInfo) * count);
  /* The edges of the area each ring bounds, read once for its interior point
   * and for the points of the other rings located against it */
  MeosArray **edges = palloc0(sizeof(MeosArray *) * count);

  /* Initialize the ring information and compute one representative
   * point strictly inside every ring */
  uint32_t kept = 0;
  for (uint32_t i = 0; i < count; i++)
  {
    BufferRingInfo *ring_info =
      (BufferRingInfo *) meos_array_get_intl(rings, i);
    if (! ring_info || ! ring_info->ring || ! ring_info->pieces)
    {
      buffer_ring_edges_free(edges, kept);
      buffer_ring_infos_free(info, kept);
      return false;
    }
    info[kept] = *ring_info;
    info[kept].parent = -1;
    info[kept].depth = 0;
    info[kept].shell = -1;
    /* A ring holding no point at all holds no area, which is what a boundary
     * pinched to zero width leaves behind: where a hole closes exactly, the
     * ring that bounded it survives the split with its two sides coincident.
     * Such a ring contributes no surface and no hole, so it is dropped and
     * the rest of the classification stands. Refusing it instead loses the
     * whole buffer over a ring that bounds nothing */
    edges[kept] = buffer_ring_edges(info[kept].ring, srid);
    if (! buffer_ring_find_interior_point_edges(edges[kept], &info[kept].x,
        &info[kept].y))
    {
      edge_array_destroy(edges[kept]);
      edges[kept] = NULL;
      continue;
    }
    /* The ring and its pieces are held by the classification from here, and
     * the chain they are taken from gives them up: one owner releases them */
    ring_info->ring = NULL;
    ring_info->pieces = NULL;
    kept++;
  }
  count = kept;
  if (count == 0)
  {
    pfree(edges); pfree(info);
    return true;
  }

  /* First determine all pairwise containment relationships.
   * contains[i * count + j] means that ring i strictly contains
   * the representative point of ring j. */
  bool *contains = palloc0(sizeof(bool) * count * count);
  /* A ring alone is asked nothing */
  for (uint32_t i = 0; i < count && count > 1; i++)
  {
    /* Ring i is asked about the point of every other ring, so the area it
     * bounds is read into one locator for all of them rather than extracted
     * again for each */
    BufferLocator loc;
    buffer_locator_make_edges(&loc, lwcompound_as_lwgeom(info[i].ring),
      edges[i], (int) count - 1);
    for (uint32_t j = 0; j < count; j++)
    {
      if (i == j)
        continue;
      contains[i * count + j] = buffer_ring_contains_ring(&loc, &info[j]);
    }
    buffer_locator_free(&loc);
  }
  buffer_ring_edges_free(edges, count);

  /* Determine the immediate parent.
   * Candidate j contains ring i. It is the immediate parent if there
   * is no third ring k such that:
   *   j contains k
   *   k contains i
   * In other words, no containing ring may lie strictly between j and i
   * in the containment hierarchy. */
  for (uint32_t i = 0; i < count; i++)
  {
    int32_t parent = -1;
    for (uint32_t j = 0; j < count; j++)
    {
      if (i == j)
        continue;
      if (! contains[j * count + i])
        continue;
      bool is_immediate = true;
      for (uint32_t k = 0; k < count; k++)
      {
        if (k == i || k == j)
          continue;

        /* k must be between j and i:
         *     j contains k
         *     k contains i */
        if (contains[j * count + k] && contains[k * count + i])
        {
          is_immediate = false;
          break;
        }
      }
      if (is_immediate)
      {
        /* There must be at most one immediate parent in a valid
         * non-intersecting ring hierarchy */
        if (parent >= 0)
        {
          pfree(contains); buffer_ring_infos_free(info, count);
          return false;
        }
        parent = (int32_t) j;
      }
    }
    info[i].parent = parent;
  }

  /* Derive the depth from the parent hierarchy */
  for (uint32_t i = 0; i < count; i++)
  {
    uint32_t depth = 0;
    int32_t current = info[i].parent;
    uint32_t steps = 0;
    while (current >= 0)
    {
      if ((uint32_t) current >= count)
      {
        pfree(contains); buffer_ring_infos_free(info, count);
        return false;
      }
      depth++;
      current = info[current].parent;
      /* A valid containment hierarchy is acyclic */
      if (++steps > count)
      {
        pfree(contains); buffer_ring_infos_free(info, count);
        return false;
      }
    }
    info[i].depth = depth;
  }

  /* Assign every hole to its immediate containing shell.
   * Because depth alternates between shells and holes, the parent
   * of every odd-depth ring must be an even-depth ring. */
  for (uint32_t i = 0; i < count; i++)
  {
    if ((info[i].depth & 1) == 0)
      continue;
    int32_t parent = info[i].parent;
    if (parent < 0 || (uint32_t) parent >= count)
    {
      pfree(contains); buffer_ring_infos_free(info, count);
      return false;
    }
    if ((info[parent].depth & 1) != 0)
    {
      pfree(contains); buffer_ring_infos_free(info, count);
      return false;
    }
    info[i].shell = parent;
  }
  /* Transfer the classification information into the generic array */
  for (uint32 i = 0; i < count; i++)
    meos_array_add_intl(classified, &info[i]);
  pfree(contains); pfree(info);
  return true;
}

/**
 * @brief Compute the signed area contribution of a straight buffer piece
 * @details The contribution is one half of the line integral
 *   x dy - y dx
 * along the segment, taken about the point (x0, y0)
 */
static double
buffer_segment_signed_area(const Edge *piece, double x0, double y0)
{
  assert(piece);
  assert(piece->etype == EDGE_POLYSEG);
  return 0.5 * ((piece->x1 - x0) * (piece->y2 - y0) -
    (piece->x2 - x0) * (piece->y1 - y0));
}

/**
 * @brief Compute the signed area contribution of a circular buffer arc
 * @details The arc contribution is obtained from the line integral
 *   1/2 * integral(x dy - y dx)
 * along the directed circular arc, taken about the point (x0, y0). The sign
 * of the angular sweep follows the traversal direction: positive for CCW and
 * negative for CW.
 */
static double
buffer_arc_signed_area(const Edge *piece, double x0, double y0)
{
  assert(piece); assert(piece->etype == EDGE_POLYARC);
  double theta1 = piece->ext->theta0;
  double theta2 = piece->ext->theta1;
  /* Directed angular sweep.
   * Unlike #buffer_arc_sweep(), the sign is retained because it
   * determines the orientation of the complete ring. */
  double delta = arc_span_sweep(theta1, theta2, piece->ext->ccw);
  if (! piece->ext->ccw)
    delta = -delta;
  /* Integral of x dy - y dx for
   *   x = cx + r cos(theta)
   *   y = cy + r sin(theta)
   * is
   *   r*cx*sin(theta)
   * - r*cy*cos(theta)
   * + r^2*theta */
  double cx = piece->ext->cx - x0, cy = piece->ext->cy - y0;
  double contribution = piece->ext->radius * cx * (sin(theta2) - sin(theta1)) +
    piece->ext->radius * cy * (cos(theta1) - cos(theta2)) +
    piece->ext->radius * piece->ext->radius * delta;
  return 0.5 * contribution;
}

/**
 * @brief Compute the signed area of an ordered buffer ring
 * @details The ring may contain both straight segments and exact circular
 * arcs. A positive value means counter-clockwise traversal and a negative
 * value means clockwise traversal.
 * The integral is taken about the start of the first piece, as
 * #ptarray_signed_area takes it about the first point: over a closed ring it
 * is the same about any point, and about the origin each term carries the
 * square of a coordinate, so at projected coordinates the area of a small ring
 * is lost in their difference
 */
static double
buffer_ring_signed_area(const MeosArray *pieces)
{
  assert(pieces);
  double area = 0.0;
  if (pieces->count == 0)
    return area;
  const Edge *first = (const Edge *) meos_array_get_intl(pieces, 0);
  double x0 = first->x1, y0 = first->y1;
  for (uint32_t i = 0; i < pieces->count; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, i);
    if (! piece)
      continue;
    if (piece->etype == EDGE_POLYSEG)
      area += buffer_segment_signed_area(piece, x0, y0);
    else if (piece->etype == EDGE_POLYARC)
      area += buffer_arc_signed_area(piece, x0, y0);
  }
  return area;
}

/**
 * @brief Reverse the traversal direction of a complete boundary ring
 * @details The piece order is reversed and every individual piece is
 * reversed. The resulting sequence represents exactly the same geometric
 * ring with the opposite orientation.
 */
static MeosArray *
buffer_reverse_ring_pieces(const MeosArray *pieces)
{
  assert(pieces);
  MeosArray *reversed = meos_array_create(sizeof(Edge));
  if (! reversed)
    return NULL;
  for (uint32_t i = pieces->count; i > 0; i--)
  {
    const Edge *source = 
      (const Edge *) meos_array_get_intl(pieces, i - 1);
    if (! source)
    {
      edge_array_destroy(reversed);
      return NULL;
    }
    Edge piece = *source;
    EdgeExt pieceext;
    edge_ext_copy_into(&piece, &pieceext);
    buffer_piece_reverse(&piece);
    edge_array_add(reversed, &piece);
  }
  return reversed;
}

/**
 * @brief Construct a compound curve from an ordered buffer-piece sequence
 */
static LWCOMPOUND *
buffer_build_ring_from_pieces(const MeosArray *pieces, int32_t srid)
{
  assert(pieces);
  if (pieces->count == 0)
    return NULL;
  LWCOMPOUND *ring = lwcompound_construct_empty(srid, 0, 0);
  if (! ring)
    return NULL;
  for (uint32_t i = 0; i < pieces->count; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, i);
    if (! piece)
    {
      lwgeom_free(lwcompound_as_lwgeom(ring));
      return NULL;
    }
    buffer_append_piece_to_curve(ring, srid, piece);
  }
  return ring;
}

/* Whether a piece of a ring an arrangement answers is written as an arc: an
 * arc whose three points are not on one line, which #cross_product_sign
 * decides on the doubles, or whose ends are one point and its middle
 * another, the whole circle through its middle, the circular string of a
 * full turn */
static inline bool
buffer_piece_writes_arc(const ArrangePiece *e)
{
  return e->arc && ((e->x1 == e->x2 && e->y1 == e->y2) ?
    (e->mx != e->x1 || e->my != e->y1) :
    cross_product_sign(e->x1, e->y1, e->x2, e->y2, e->x1, e->y1, e->mx,
      e->my) != 0);
}

/**
 * @brief Construct a compound curve from the pieces of a ring an
 * arrangement answers, as they are
 * @details The pieces meet at the nodes they share, so the curve is written
 * from their points alone: consecutive segments as one line, every arc as
 * the circular string of its three points (#arrange_wound_surfaces gives an
 * arc piece its ends and a middle). An arc whose three points are written on
 * one line, which #cross_product_sign decides on the doubles, is a segment.
 * This mirrors #buffer_build_ring_from_pieces, which writes pieces placed
 * from their angles
 */
static LWCOMPOUND *
buffer_ring_write(const MeosArray *pieces, int32_t srid)
{
  assert(pieces);
  uint32_t n = pieces->count;
  if (n == 0)
    return NULL;
  const ArrangePiece *e = (const ArrangePiece *) pieces->elems;
  bool *arc = palloc(sizeof(bool) * n);
  for (uint32_t i = 0; i < n; i++)
    arc[i] = buffer_piece_writes_arc(&e[i]);
  /* The members, counted first: every arc is one, and every run of
   * segments between two arcs */
  uint32_t nmembers = 0;
  for (uint32_t i = 0; i < n; i++)
    if (arc[i] || i == 0 || arc[i - 1])
      nmembers++;
  LWGEOM **members = lwalloc(sizeof(LWGEOM *) * nmembers);
  uint32_t k = 0;
  for (uint32_t i = 0; i < n; )
  {
    /* A member, its points written at once into an array of their number */
    POINTARRAY *pa;
    LWGEOM *member;
    if (arc[i])
    {
      pa = ptarray_construct(LW_FALSE, LW_FALSE, 3);
      double *d = (double *) pa->serialized_pointlist;
      d[0] = e[i].x1; d[1] = e[i].y1; d[2] = e[i].mx; d[3] = e[i].my;
      d[4] = e[i].x2; d[5] = e[i].y2;
      member = lwcircstring_as_lwgeom(lwcircstring_construct(srid, NULL, pa));
      i++;
    }
    else
    {
      uint32_t end = i;
      while (end < n && ! arc[end])
        end++;
      pa = ptarray_construct(LW_FALSE, LW_FALSE, end - i + 1);
      double *d = (double *) pa->serialized_pointlist;
      d[0] = e[i].x1; d[1] = e[i].y1;
      for (uint32_t m = i; m < end; m++)
      {
        d[2 * (m - i + 1)] = e[m].x2;
        d[2 * (m - i + 1) + 1] = e[m].y2;
      }
      member = lwline_as_lwgeom(lwline_construct(srid, NULL, pa));
      i = end;
    }
    members[k++] = member;
  }
  pfree(arc);
  /* The members meet end to end by construction, at the nodes the pieces
   * share, so the curve is made of them at once */
  return (LWCOMPOUND *) lwcollection_construct(COMPOUNDTYPE, srid, NULL,
    nmembers, members);
}


/**
 * @brief Normalize the orientation of one classified boundary ring
 * @details Shells are normalized to counter-clockwise traversal and holes
 * to clockwise traversal.
 * If the current orientation already matches the desired orientation,
 * the existing ring and piece sequence are retained.
 */
static bool
buffer_normalize_ring_orientation(BufferRingInfo *info, int32_t srid)
{
  assert(info); assert(info->ring); assert(info->pieces);
  double area =
    buffer_ring_signed_area(info->pieces);
  if (fabs(area) <= MEOS_GEOM_TOLERANCE)
    return false;
  /* Even depth = shell = CCW
   * Odd depth  = hole  = CW */
  bool want_ccw = (info->depth & 1) == 0;
  bool is_ccw = area > 0.0;
  if (is_ccw == want_ccw)
    return true;
  /* Reverse both the ordered pieces and the compound curve */
  MeosArray *reversed = buffer_reverse_ring_pieces(info->pieces);
  if (! reversed)
    return false;
  LWCOMPOUND *ring = buffer_build_ring_from_pieces(reversed, srid);
  if (! ring)
  {
    edge_array_destroy(reversed);
    return false;
  }
  lwgeom_free(lwcompound_as_lwgeom(info->ring));
  edge_array_destroy(info->pieces);
  info->ring = ring;
  info->pieces = reversed;
  /* Reversing a closed ring does not change its interior or its
   * containment relationship, so x/y, parent, depth and shell remain
   * unchanged. */
  return true;
}

/**
 * @brief Normalize the orientation of all classified boundary rings
 */
static bool
buffer_normalize_ring_orientations(MeosArray *classified, int32_t srid)
{
  assert(classified);
  for (uint32_t i = 0; i < classified->count; i++)
  {
    BufferRingInfo *info =
      (BufferRingInfo *) meos_array_get_intl(classified, i);
    if (! info)
      return false; 
    if (! buffer_normalize_ring_orientation(info, srid))
      return false;
  }
  return true;
}

/**
 * @brief Construct polygonal surfaces from classified boundary rings
 * @details The topology stage has already classified every ring as either
 * a shell or a hole and assigned every hole to its immediate shell.
 * This function therefore performs no further geometric reasoning.
 * It simply constructs one CURVEPOLYGON for every shell and attaches the
 * holes belonging directly to that shell.
 * Shells and holes are already oriented by the preceding topology stage.
 */
static LWGEOM *
buffer_build_surfaces_from_classified_rings(MeosArray *classified,
  int32_t srid)
{
  assert(classified);
  uint32_t nshells = 0;
  /* Count the shells */
  for (uint32_t i = 0; i < classified->count; i++)
  {
    const BufferRingInfo *info =
      (const BufferRingInfo *) meos_array_get_intl(classified, i);
    if (! info)
      return NULL;
    if ((info->depth & 1) == 0)
      nshells++;
  }
  /* No shells means that there is no areal result */
  if (nshells == 0)
    return NULL;
  LWGEOM **surfaces = palloc0(sizeof(LWGEOM *) * nshells);
  uint32_t surface_count = 0;
  /* Construct one CURVEPOLYGON for every shell */
  for (uint32_t i = 0; i < classified->count; i++)
  {
    BufferRingInfo *shell =
      (BufferRingInfo *) meos_array_get_intl(classified, i);
    if (! shell)
      goto fail;
    /* Odd depth means hole */
    if ((shell->depth & 1) != 0)
      continue;
    LWCURVEPOLY *polygon = lwcurvepoly_construct_empty(srid, 0, 0);
    if (! polygon)
      goto fail;
    /* Add the shell. A ring bounds exactly one surface, as a shell or as the
     * hole of one shell, so the surface TAKES the ring rather than copying it
     * and the classification gives it up. #lwgeom_clone() would share the
     * point arrays of the ring rather than copy them, leaving the surface
     * reading what releasing the classification releases */
    LWCOMPOUND *shell_ring = shell->ring;
    if (! shell_ring)
    {
      lwgeom_free(lwcurvepoly_as_lwgeom(polygon));
      goto fail;
    }
    shell->ring = NULL;
    buffer_curvepoly_add_ring(polygon, shell_ring);
    /* Attach only the holes whose immediate shell is this shell */
    for (uint32_t j = 0; j < classified->count; j++)
    {
      BufferRingInfo *hole =
        (BufferRingInfo *) meos_array_get_intl(classified, j);
      if (! hole)
      {
        lwgeom_free(lwcurvepoly_as_lwgeom(polygon));
        goto fail;
      }
      if ((hole->depth & 1) == 0)
        continue;
      if (hole->shell != (int32_t) i)
        continue;
      LWCOMPOUND *hole_ring = hole->ring;
      if (! hole_ring)
      {
        lwgeom_free(lwcurvepoly_as_lwgeom(polygon));
        goto fail;
      }
      hole->ring = NULL;
      buffer_curvepoly_add_ring(polygon, hole_ring);
    }
    surfaces[surface_count++] = lwcurvepoly_as_lwgeom(polygon);
  }

  /* Exactly one shell gives a single CURVEPOLYGON */
  if (surface_count == 1)
  {
    LWGEOM *result = surfaces[0];
    pfree(surfaces);
    return result;
  }
  /* Several independent shells give a MULTISURFACE. lwcollection_construct()
   * takes ownership of the geometry array, so surfaces must NOT be freed
   * after this call. */
  LWCOLLECTION *collection = lwcollection_construct(MULTISURFACETYPE, srid,
    NULL, surface_count, surfaces);
  if (! collection)
    goto fail;
  return lwcollection_as_lwgeom(collection);

fail:
  for (uint32_t i = 0; i < surface_count; i++)
    lwgeom_free(surfaces[i]);
  pfree(surfaces);
  return NULL;
}

/**
 * @brief Construct polygonal surfaces from closed boundary rings
 * @details Rings are classified according to their containment depth.
 * Even-depth rings are shells and odd-depth rings are holes.
 * Each hole is assigned to its immediate containing shell.
 */
static LWGEOM *
buffer_build_surfaces_from_rings(MeosArray *rings, int32_t srid)
{
  assert(rings);
  if (rings->count == 0)
  {
    LWCURVEPOLY *empty = lwcurvepoly_construct_empty(srid, 0, 0);
    return lwcurvepoly_as_lwgeom(empty);
  }
  /* The classification array contains one BufferRingInfo for each
   * closed boundary ring, and holds the ring and the pieces of every one it
   * takes from @p rings */
  MeosArray *classified = meos_array_create(sizeof(BufferRingInfo));
  if (! classified)
    return NULL;
  if (! buffer_classify_rings(rings, srid, classified))
  {
    buffer_ring_infos_destroy(classified);
    return NULL;
  }
  /* Normalize shell/hole orientation only after the containment
   * hierarchy has been established */
  if (! buffer_normalize_ring_orientations(classified, srid))
  {
    buffer_ring_infos_destroy(classified);
    return NULL;
  }
  /* The surfaces are built from copies of the rings, so the classification
   * still holds the rings themselves and releases them */
  LWGEOM *result = buffer_build_surfaces_from_classified_rings(classified,
    srid);
  buffer_ring_infos_destroy(classified);
  return result;
}

/**
 * @brief Construct a CURVEPOLYGON from selected boundary pieces
 * @details The selected pieces may form several disconnected boundary
 * components. Each component is first chained into a closed ring.
 * Shell/hole classification is handled by a later topology stage.
 */
static LWGEOM *
buffer_make_surfaces_from_pieces(const MeosArray *pieces, int32_t srid)
{
  assert(pieces);
  MeosArray *rings = meos_array_create(sizeof(BufferRingInfo));
  if (! rings)
    return NULL;
  if (! buffer_chain_ring_infos(pieces, srid, rings))
  {
    buffer_ring_infos_destroy(rings);
    return NULL;
  }
  LWGEOM *result = buffer_build_surfaces_from_rings(rings, srid);
  /* The classification holds the rings it takes, and what stays here is what
   * it leaves: a ring bounding no area, which it drops */
  buffer_ring_infos_destroy(rings);
  return result;
}

/*****************************************************************************
 * Buffer overlay - topology classification
 *****************************************************************************/

/**
 * @brief Determine whether two edge sets meet at nodes the overlay can split
 * them at
 * @details Two boundaries meet either at isolated POINTS or along a CURVE, and
 * both give the overlay something to work with: a point is a node, and a
 * coincident stretch is bounded by two of them, which
 * #buffer_collect_line_line_intersections() emits from the parameters of the
 * overlap. What follows splits both boundaries at those nodes and classifies
 * each piece, and a piece lying ON the other boundary is resolved by the side
 * each geometry occupies -- opposite sides put the stretch INSIDE the union,
 * so it is dropped, and the two surfaces come out as one.
 * A point-touch without interior overlap answers true here as well; it is the
 * boundary SELECTION that leaves such a pair as two surfaces, because every
 * piece of both boundaries survives it.
 * @param[in] a1,a2 Edges of the two boundaries
 * @param[in] pairs,npairs The pairs #buffer_edge_pairs_across() returns
 */
static bool
buffer_pairs_cross(const MeosArray *a1, const MeosArray *a2,
  const BufferEdgePair *pairs, uint32_t npairs)
{
  assert(a1); assert(a2);
  /* Whether any pair meets does not depend on the order the pairs are met in,
   * so only the pairs whose boxes may meet are read, and of those only the
   * pairs of two boundary edges */
  bool point_intersection = false;
  for (uint32_t p = 0; p < npairs && ! point_intersection; p++)
  {
    const Edge *e1 = (const Edge *) meos_array_get_intl(a1, (int) pairs[p].i);
    const Edge *e2 = (const Edge *) meos_array_get_intl(a2, (int) pairs[p].j);
    if (! buffer_is_boundary_edge(e1) || ! buffer_is_boundary_edge(e2))
      continue;
    /* Two edges whose boxes lie apart cannot meet, read at the band the
     * meeting test itself works to */
    double band = Max(Max(e1->tol, e2->tol), MEOS_GEOM_TOLERANCE);
    if (e1->xmax < e2->xmin - band ||
        e2->xmax < e1->xmin - band ||
        e1->ymax < e2->ymin - band ||
        e2->ymax < e1->ymin - band)
      continue;
    /* A curve the two boundaries share is bounded by two nodes, so it splits
     * like any other meeting and the stretch between them becomes a piece of
     * its own for the classification to place */
    if (buffer_boundary_intersection(e1, e2) >= 0)
      point_intersection = true;
  }
  return point_intersection;
}

/*****************************************************************************
 * Buffer overlay - first complete two-buffer union
 *****************************************************************************/

/**
 * @brief Read a set of nodes as the geometry it draws
 * @details One node draws a point and several draw a multipoint, which is the
 * shape #geo_points_covered gives the points it keeps of a point set.
 * @param[in] nodes Nodes, as #POINT2D
 * @param[in] srid Spatial reference identifier the answer carries
 */
static LWGEOM *
buffer_nodes_geometry(const MeosArray *nodes, int32_t srid)
{
  assert(nodes);
  uint32_t count = meos_array_count_intl(nodes);
  if (count == 0)
    return lwpoint_as_lwgeom(lwpoint_construct_empty(srid, 0, 0));
  if (count == 1)
  {
    const POINT2D *p = (const POINT2D *) meos_array_get_intl(nodes, 0);
    return lwpoint_as_lwgeom(lwpoint_make2d(srid, p->x, p->y));
  }
  LWGEOM **points = palloc(sizeof(LWGEOM *) * count);
  for (uint32_t i = 0; i < count; i++)
  {
    const POINT2D *p = (const POINT2D *) meos_array_get_intl(nodes, i);
    points[i] = lwpoint_as_lwgeom(lwpoint_make2d(srid, p->x, p->y));
  }
  /* #lwcollection_construct keeps the array it is given */
  return lwcollection_as_lwgeom(lwcollection_construct(MULTIPOINTTYPE, srid,
    NULL, count, points));
}

/**
 * @brief Test whether a piece draws a curve rather than a single point
 * @details Two boundaries touching at ONE point can be reported as sharing a
 * piece there, and such a piece turns through no angle or runs from a point to
 * itself. What it draws is that point and no curve, which is what the point
 * strictly inside it answers: an arc has one only where it turns. The ENDS
 * cannot be asked instead, since an arc closing on itself draws a whole circle
 * while carrying one point twice.
 */
static bool
buffer_piece_draws_a_curve(const Edge *piece)
{
  assert(piece);
  POINT2D mid;
  if (! buffer_piece_midpoint(piece, &mid))
    return false;
  if (piece->etype == EDGE_POLYARC)
    return true;
  return ! buffer_piece_points_equal(piece->x1, piece->y1, piece->x2,
    piece->y2);
}

/**
 * @brief Read the pieces two boundaries share as the geometry they draw
 * @details One piece draws the curve it is -- a segment a line, an arc a
 * circular string -- and several draw a multicurve, the shape this file gives
 * a set of curves elsewhere. A piece is drawn by appending it to a compound
 * curve, which is where the segment and the arc constructors of this file
 * write; a compound holding one curve is that curve wearing a wrapper, so the
 * curve is taken out and the wrapper released.
 * @param[in] pieces Pieces both boundaries carry
 * @param[in] srid Spatial reference identifier the answer carries
 * @return The curve the pieces draw, or @p NULL where none of them draws one,
 * which is two boundaries meeting at a point rather than along a stretch
 */
static LWGEOM *
buffer_shared_geometry(const MeosArray *pieces, int32_t srid)
{
  assert(pieces);
  uint32_t count = meos_array_count_intl(pieces);
  if (count == 0)
    return NULL;
  LWGEOM **curves = palloc(sizeof(LWGEOM *) * count);
  uint32_t ncurves = 0;
  for (uint32_t i = 0; i < count; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(pieces, i);
    if (! buffer_piece_draws_a_curve(piece))
      continue;
    LWCOMPOUND *curve = lwcompound_construct_empty(srid, 0, 0);
    if (! curve)
      continue;
    buffer_append_piece_to_curve(curve, srid, piece);
    if (curve->ngeoms == 1)
    {
      curves[ncurves++] = curve->geoms[0];
      /* The curve belongs to the answer now, so the wrapper is released
       * holding nothing */
      curve->ngeoms = 0;
      lwgeom_free(lwcompound_as_lwgeom(curve));
    }
    else if (curve->ngeoms == 0)
      lwgeom_free(lwcompound_as_lwgeom(curve));
    else
      curves[ncurves++] = lwcompound_as_lwgeom(curve);
  }
  if (ncurves == 0)
  {
    pfree(curves);
    return NULL;
  }
  if (ncurves == 1)
  {
    LWGEOM *result = curves[0];
    pfree(curves);
    return result;
  }
  /* #lwcollection_construct keeps the array it is given */
  return lwcollection_as_lwgeom(lwcollection_construct(MULTICURVETYPE, srid,
    NULL, ncurves, curves));
}

/**
 * @brief Return the root of a piece in a union-find forest, halving the path
 */
static uint32_t
buffer_piece_root(uint32_t *parent, uint32_t i)
{
  while (parent[i] != i)
  {
    parent[i] = parent[parent[i]];
    i = parent[i];
  }
  return i;
}

/**
 * @brief Read the rings an operand's boundary edges draw
 * @details The extraction gives the edges of a ring one after the other, each
 * starting where the one before it ends, and the ring closes at the edge
 * ending where its first edge starts, so the rings are read off the edges in
 * order. A run of edges that breaks off before it closes is a ring this does
 * not read, and is marked as not shown simple
 * @param[out] r Rings to fill in
 * @param[in] edges The operand's edges, as #geom_extract_edges() gives them
 */
static void
buffer_operand_rings_make(BufferOperandRings *r, const MeosArray *edges)
{
  assert(r); assert(edges);
  int n = (int) edges->count;
  r->edges = edges;
  r->bnd = palloc(sizeof(uint32_t) * Max(n, 1));
  int nb = 0;
  for (int i = 0; i < n; i++)
    if (buffer_is_boundary_edge((const Edge *) meos_array_get_intl(edges, i)))
      r->bnd[nb++] = (uint32_t) i;
  r->start = palloc(sizeof(int32_t) * Max(nb, 1));
  r->end = palloc(sizeof(int32_t) * Max(nb, 1));
  r->simple = palloc(sizeof(int8_t) * Max(nb, 1));
  r->side = palloc(sizeof(int8_t) * Max(nb, 1));
  r->nasks = palloc0(sizeof(int32_t) * Max(nb, 1));
  r->nrings = 0;
  int k = 0;
  while (k < nb)
  {
    const Edge *first = (const Edge *) meos_array_get_intl(edges,
      (int) r->bnd[k]);
    int j = k;
    bool closed = false;
    while (j < nb)
    {
      const Edge *e = (const Edge *) meos_array_get_intl(edges,
        (int) r->bnd[j]);
      j++;
      if (e->x2 == first->x1 && e->y2 == first->y1)
      {
        closed = true;
        break;
      }
      if (j == nb)
        break;
      const Edge *next = (const Edge *) meos_array_get_intl(edges,
        (int) r->bnd[j]);
      if (next->x1 != e->x2 || next->y1 != e->y2)
        break;
    }
    r->start[r->nrings] = k;
    r->end[r->nrings] = j;
    r->simple[r->nrings] = closed ? -1 : 0;
    r->side[r->nrings] = -1;
    r->nrings++;
    k = j;
  }
  return;
}

/**
 * @brief Release the rings of an operand
 */
static void
buffer_operand_rings_free(BufferOperandRings *r)
{
  assert(r);
  pfree(r->bnd); pfree(r->start); pfree(r->end); pfree(r->simple);
  pfree(r->side); pfree(r->nasks);
  return;
}

/**
 * @brief Return the ring each piece of an operand is cut from
 * @details The pieces are the boundary edges cut at the nodes, in the order of
 * the edges, so a ring's pieces follow one another as its edges do and the
 * last of them ends where its first starts. The rings are read off the pieces
 * as #buffer_operand_rings_make() reads them off the edges; where the two do
 * not count the same rings, no piece is given one
 * @param[in] r Rings of the operand
 * @param[in] pieces Its pieces
 * @return The ring of each piece, -1 where it is not known, to be freed by the
 * caller
 */
static int32_t *
buffer_pieces_rings(const BufferOperandRings *r, const MeosArray *pieces)
{
  assert(r); assert(pieces);
  int n = (int) pieces->count;
  int32_t *ring = palloc(sizeof(int32_t) * Max(n, 1));
  int nr = 0, k = 0;
  while (k < n && nr < r->nrings)
  {
    const Edge *first = (const Edge *) meos_array_get_intl(pieces, k);
    int j = k;
    while (j < n)
    {
      const Edge *e = (const Edge *) meos_array_get_intl(pieces, j);
      ring[j++] = nr;
      if (e->x2 == first->x1 && e->y2 == first->y1)
        break;
      if (j == n)
        break;
      const Edge *next = (const Edge *) meos_array_get_intl(pieces, j);
      if (next->x1 != e->x2 || next->y1 != e->y2)
        break;
    }
    nr++;
    k = j;
  }
  if (k < n || nr != r->nrings)
    for (int i = 0; i < n; i++)
      ring[i] = -1;
  return ring;
}

/**
 * @brief Return true if a ring of an operand is shown simple: its edges are
 * straight segments, no two of them meet but two that follow one another, and
 * those only at the vertex they share
 * @details The segments are read in pairs whose boxes meet
 * (#buffer_edge_pairs), and each pair by #linesegm_intersect, whose verdict on
 * the four input vertices is exact. A ring carrying an arc, or a segment of no
 * length, is not shown simple
 */
static bool
buffer_ring_simple(const BufferOperandRings *r, int ring)
{
  assert(r); assert(ring >= 0 && ring < r->nrings);
  int m = r->end[ring] - r->start[ring];
  if (m < 3)
    return false;
  Edge *ring_edges = palloc(sizeof(Edge) * m);
  for (int i = 0; i < m; i++)
  {
    const Edge *e = (const Edge *) meos_array_get_intl(r->edges,
      (int) r->bnd[r->start[ring] + i]);
    if (e->etype != EDGE_POLYSEG || (e->x1 == e->x2 && e->y1 == e->y2))
    {
      pfree(ring_edges);
      return false;
    }
    ring_edges[i] = *e;
  }
  uint32_t npairs;
  BufferEdgePair *pairs = buffer_edge_pairs(ring_edges, (uint32_t) m,
    &npairs);
  bool result = true;
  for (uint32_t p = 0; p < npairs && result; p++)
  {
    uint32_t i = pairs[p].i, j = pairs[p].j;
    const Edge *a = &ring_edges[i], *b = &ring_edges[j];
    IntersectResult meet = linesegm_intersect(a->x1, a->y1, a->x2, a->y2,
      b->x1, b->y1, b->x2, b->y2);
    if (meet.type == INTERSECT_NONE)
      continue;
    /* Two edges following one another share their vertex and nothing more */
    bool adjacent = (j == i + 1) || (i == 0 && j == (uint32_t) m - 1);
    if (! adjacent || meet.type == INTERSECT_OVERLAP)
      result = false;
  }
  if (pairs)
    pfree(pairs);
  pfree(ring_edges);
  return result;
}

/**
 * @brief Return whether the answer lies to the left of a selected piece, read
 * once for the ring the piece is cut from where that ring is shown simple
 * @details Along a ring that does not meet itself the interior of the
 * geometry lies on one side of every piece, read in the direction the ring
 * runs, so the side read off one of its pieces by
 * #buffer_piece_interior_side() is the side of all of them. A ring not shown
 * simple, as one crossing itself whose interior changes side where it
 * crosses, has the side of each piece read on its own, and so has a ring with
 * so few pieces to read that showing it simple costs more
 * @param[in] ask The piece's ask
 * @param[in] piece The piece
 */
static bool
buffer_ask_answer_left(const BufferSideAsk *ask, const Edge *piece)
{
  BufferOperandRings *r = ask->rings;
  int ring = ask->ring;
  /* Showing a ring simple sweeps its edges, which repays the two points
   * located beside each piece only where the ring has several to read */
  if (r && ring >= 0 && r->nasks[ring] >= 2 &&
      (int64) r->nasks[ring] * 32 >= (int64) (r->end[ring] - r->start[ring]))
  {
    if (r->simple[ring] < 0)
      r->simple[ring] = buffer_ring_simple(r, ring) ? 1 : 0;
    if (r->simple[ring] == 1)
    {
      if (r->side[ring] < 0)
      {
        int side = buffer_piece_interior_side(piece, ask->own);
        if (side != 0 && side != 1)
          return false;
        r->side[ring] = (int8_t) side;
      }
      return r->side[ring] == 0;
    }
  }
  return buffer_piece_interior_side(piece, ask->own) == 0;
}

/**
 * @brief Read the side the answer lies on of the selected pieces the walk
 * consults it for
 * @details #buffer_find_connected_piece() reads the side of a piece only to
 * choose among SEVERAL pieces leaving the node the walk stands on, and the
 * side of the first piece of a ring only to compare those with. A node where
 * no more than two piece ends meet offers the walk one piece at most, so a
 * ring whose every node is such a node is chained the same whatever its sides
 * read. The pieces are grouped by the nodes they share, as the walk reaches
 * them through #buffer_node_index_at() and #buffer_points_equal(), and the side
 * is read for every piece of a group holding a node where more than two ends
 * meet -- every ring the walk can draw through such a node lies in its group.
 * Locating two points beside every piece is most of what selecting a boundary
 * costs, and it is spent where nothing reads it.
 * @param[in,out] selected Selected pieces, as #BufferSelected
 * @param[in] deferred The sides #buffer_select_overlay_boundary() left unread
 */
static void
buffer_frame_where_read(MeosArray *selected, const MeosArray *deferred)
{
  assert(selected); assert(deferred);
  uint32_t count = meos_array_count_intl(selected);
  if (count == 0 || meos_array_count_intl(deferred) == 0)
    return;
  /* The side of a few pieces is read for every one of them, which costs less
   * than grouping them to find the ones the walk consults */
  if (count < BUFFER_FRAME_MIN_PIECES)
  {
    for (int d = 0; d < meos_array_count_intl(deferred); d++)
    {
      const BufferSideAsk *ask =
        (const BufferSideAsk *) meos_array_get_intl(deferred, d);
      if (ask->rings && ask->ring >= 0)
        ask->rings->nasks[ask->ring]++;
    }
    for (int d = 0; d < meos_array_count_intl(deferred); d++)
    {
      const BufferSideAsk *ask =
        (const BufferSideAsk *) meos_array_get_intl(deferred, d);
      BufferSelected *sel =
        (BufferSelected *) meos_array_get_intl(selected, (int) ask->index);
      sel->answer_left = buffer_ask_answer_left(ask, &sel->e);
    }
    return;
  }
  BufferNodeIndex ix;
  buffer_node_index_make(&ix, selected);
  uint32_t *parent = palloc(sizeof(uint32_t) * count);
  bool *branching = palloc0(sizeof(bool) * count);
  for (uint32_t i = 0; i < count; i++)
    parent[i] = i;
  for (uint32_t i = 0; i < count; i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(selected, i);
    POINT2D ends[2] = { buffer_piece_start(piece), buffer_piece_end(piece) };
    for (int k = 0; k < 2; k++)
    {
      uint32_t ncand;
      const uint32_t *cand = buffer_node_index_at(&ix, ends[k], &ncand);
      uint32_t nends = 0;
      for (uint32_t c = 0; c < ncand; c++)
      {
        const Edge *other =
          (const Edge *) meos_array_get_intl(selected, cand[c]);
        uint32_t at = (buffer_points_equal(buffer_piece_start(other), ends[k])
          ? 1 : 0) + (buffer_points_equal(buffer_piece_end(other), ends[k])
          ? 1 : 0);
        if (at == 0)
          continue;
        nends += at;
        uint32_t ri = buffer_piece_root(parent, i);
        uint32_t rc = buffer_piece_root(parent, cand[c]);
        if (ri != rc)
          parent[rc] = ri;
      }
      if (nends > 2)
        branching[i] = true;
    }
  }
  /* A group branches where any of its pieces does */
  for (uint32_t i = 0; i < count; i++)
    if (branching[i])
      branching[buffer_piece_root(parent, i)] = true;
  for (int d = 0; d < meos_array_count_intl(deferred); d++)
  {
    const BufferSideAsk *ask =
      (const BufferSideAsk *) meos_array_get_intl(deferred, d);
    if (branching[buffer_piece_root(parent, ask->index)] && ask->rings &&
        ask->ring >= 0)
      ask->rings->nasks[ask->ring]++;
  }
  for (int d = 0; d < meos_array_count_intl(deferred); d++)
  {
    const BufferSideAsk *ask =
      (const BufferSideAsk *) meos_array_get_intl(deferred, d);
    if (! branching[buffer_piece_root(parent, ask->index)])
      continue;
    BufferSelected *sel =
      (BufferSelected *) meos_array_get_intl(selected, ask->index);
    sel->answer_left = buffer_ask_answer_left(ask, &sel->e);
  }
  pfree(parent); pfree(branching);
  buffer_node_index_free(&ix);
}

/**
 * @brief Answer a Boolean operation on two areal geometries while preserving
 * circular arcs
 * @details One mechanism answers the union and the intersection, and the
 * boundary of the answer is always built the same way: the two boundaries are
 * cut at the nodes where they meet, every piece is placed inside or outside
 * the other geometry by its own midpoint, the operation says which side it
 * keeps (#buffer_select_overlay_boundary), and the kept pieces are chained
 * back into rings. An arc is cut into arcs of its own circle throughout, so
 * the answer carries the circles its operands do rather than the chords a
 * linearization would put in their place.
 *
 * Nothing here asks how the two geometries lie relative to one another. Where
 * their boundaries stay apart there is nothing to cut and every piece is
 * wholly inside or wholly outside, which is the containment and the disjoint
 * case answered by the same selection; and a geometry of several components is
 * read piece by piece, so one component inside and another outside need no
 * separate treatment.
 * @param[in] geom1,geom2 Areal geometries
 * @param[in] oper Operation, @p CL_UNION or @p CL_INTERSECTION
 * @param[out] touching Set when the two boundaries meet without their
 * interiors overlapping, which a union answers as two surfaces
 * A stretch the two boundaries SHARE is bounded by the nodes at its ends, so
 * it splits into a piece of its own and is placed like any other -- by the
 * side each interior occupies rather than by a midpoint that lies on both.
 * @return The overlay, an EMPTY geometry where it covers nothing, what an
 * intersection meets along where the two share no area -- the NODES where they
 * meet at isolated points and the STRETCH of boundary they share where they
 * meet along one -- or @p NULL for a pair this does not answer, which is a
 * shared piece whose sides do not resolve and a meeting that is not a crossing
 */
static LWGEOM *
buffer_areal_overlay(const LWGEOM *geom1, const LWGEOM *geom2, ClipOper oper,
  bool *touching)
{
  assert(geom1); assert(geom2); assert(touching);
  *touching = false;
  /* Each operand's edges are extracted once, and the pairs of them whose
   * boxes may meet are swept once, for every question below that reads them:
   * whether the boundaries meet, whether they cross, where, the pieces they
   * are cut into and the locators the pieces are placed by */
  MeosArray *edges_a = geom_extract_edges(geom1);
  MeosArray *edges_b = geom_extract_edges(geom2);
  uint32_t npairs;
  BufferEdgePair *pairs = buffer_edge_pairs_across(edges_a, edges_b, &npairs);
  bool crossing = buffer_pairs_meet(edges_a, edges_b, pairs, npairs);

  /* A point intersection by itself does not imply an overlapping union
   * boundary. In particular, two buffers may merely touch at one point.
   * Such components should remain separate surfaces. */
  if (crossing && ! buffer_pairs_cross(edges_a, edges_b, pairs, npairs))
  {
    if (pairs)
      pfree(pairs);
    edge_array_destroy(edges_a); edge_array_destroy(edges_b);
    return NULL;
  }

  /* Collect the exact intersection nodes. Boundaries that stay apart have
   * none, and the split below then leaves every piece whole */
  MeosArray *intersections = meos_array_create(sizeof(POINT2D));
  bool collected = ! crossing || buffer_pairs_collect(edges_a, edges_b,
    pairs, npairs, intersections);
  if (pairs)
    pfree(pairs);
  /* A boundary intersection reported with no discrete node is a
   * coincident/overlapping-boundary case, deferred to the next topology
   * layer */
  if (! collected || (crossing && meos_array_count_intl(intersections) == 0))
  {
    meos_array_destroy(intersections);
    edge_array_destroy(edges_a); edge_array_destroy(edges_b);
    return NULL;
  }

  /* Extract and split both complete boundaries */
  MeosArray *raw_a = meos_array_create(sizeof(Edge));
  MeosArray *raw_b = meos_array_create(sizeof(Edge));
  if (! buffer_pieces_from_edges(edges_a, raw_a) ||
      ! buffer_pieces_from_edges(edges_b, raw_b))
  {
    edge_array_destroy(raw_a); edge_array_destroy(raw_b);
    meos_array_destroy(intersections);
    edge_array_destroy(edges_a); edge_array_destroy(edges_b);
    return NULL;
  }

  MeosArray *split_a = meos_array_create(sizeof(Edge));
  MeosArray *split_b = meos_array_create(sizeof(Edge));
  buffer_split_pieces(raw_a, intersections, split_a);
  buffer_split_pieces(raw_b, intersections, split_b);

  /* Select the portions of both boundaries the operation keeps */
  MeosArray *selected = meos_array_create(sizeof(BufferSelected));
  MeosArray *boundary = meos_array_create(sizeof(Edge));
  MeosArray *shared = meos_array_create(sizeof(Edge));
  bool coincident;
  /* Each operand's edges are read at most once for the whole selection, which
   * locates a point per piece against one of them and up to eight more per
   * coincident piece */
  BufferLocator loc_a, loc_b;
  /* Each piece of one boundary asks at least one point of the other, and a
   * coincident piece asks up to eight more of both */
  int points_a = (int) meos_array_count_intl(split_b);
  int points_b = (int) meos_array_count_intl(split_a);
  buffer_locator_make_edges(&loc_a, geom1, edges_a, points_a);
  buffer_locator_make_edges(&loc_b, geom2, edges_b, points_b);
  MeosArray *deferred = meos_array_create(sizeof(BufferSideAsk));
  /* The rings each boundary draws, so that the side of a ring shown simple is
   * read once for all the pieces cut from it (#buffer_ask_answer_left) */
  /* A few pieces have their sides read one by one, which costs less than
   * reading the rings they are cut from */
  bool by_ring = points_a + points_b >= BUFFER_FRAME_MIN_PIECES;
  BufferOperandRings rings_a, rings_b;
  int32_t *ring_a = NULL, *ring_b = NULL;
  if (by_ring)
  {
    buffer_operand_rings_make(&rings_a, edges_a);
    buffer_operand_rings_make(&rings_b, edges_b);
    ring_a = buffer_pieces_rings(&rings_a, split_a);
    ring_b = buffer_pieces_rings(&rings_b, split_b);
  }
  buffer_select_overlay_boundary(split_a, &loc_b, split_b, &loc_a,
    intersections, oper, selected, boundary, shared, &coincident, deferred,
    by_ring ? &rings_a : NULL, ring_a, by_ring ? &rings_b : NULL, ring_b);
  /* A union of two surfaces that only touch keeps every piece and walks none
   * of them, so it reads no side */
  if (! crossing || oper != CL_UNION || meos_array_count_intl(selected) !=
      meos_array_count_intl(split_a) + meos_array_count_intl(split_b))
    buffer_frame_where_read(selected, deferred);
  meos_array_destroy(deferred);
  if (by_ring)
  {
    pfree(ring_a); pfree(ring_b);
    buffer_operand_rings_free(&rings_a); buffer_operand_rings_free(&rings_b);
  }
  buffer_locator_free(&loc_a);
  buffer_locator_free(&loc_b);

  /* Two boundaries that meet only at isolated points without their interiors
   * overlapping, as two discs touching at one point do, leave every piece of
   * both boundaries on the union boundary. There is nothing to dissolve, so
   * the pair is left to the caller as two surfaces. Boundaries that never meet
   * keep every piece for a union too, and that is an answer rather than a
   * refusal, so the question is only asked where they do.
   * IT IS THE UNION'S QUESTION AND ONLY THE UNION ASKS IT. What the flag
   * reports is that the pair does not MERGE into one surface.
   * #buffer_union_crossing() is the only site that passes CL_UNION, every
   * reader of the flag reaches here through it, and #buffer_union_components()
   * is what acts on it -- keeping the two components apart rather than
   * declining the whole union. #buffer_areal_operation() discards the flag and
   * passes CL_INTERSECTION */
  if (crossing && oper == CL_UNION && meos_array_count_intl(selected) ==
      meos_array_count_intl(split_a) + meos_array_count_intl(split_b))
  {
    *touching = true;
    edge_array_destroy(selected); edge_array_destroy(boundary);
    edge_array_destroy(shared);
    edge_array_destroy(split_a); edge_array_destroy(split_b);
    edge_array_destroy(raw_a); edge_array_destroy(raw_b);
    edge_array_destroy(edges_a); edge_array_destroy(edges_b);
    meos_array_destroy(intersections);
    return NULL;
  }

  /* We reject unresolved coincident pieces here */
  if (meos_array_count_intl(boundary) > 0)
  {
    edge_array_destroy(selected); edge_array_destroy(boundary);
    edge_array_destroy(shared);
    edge_array_destroy(split_a); edge_array_destroy(split_b);
    edge_array_destroy(raw_a); edge_array_destroy(raw_b);
    edge_array_destroy(edges_a); edge_array_destroy(edges_b);
    meos_array_destroy(intersections);
    return NULL;
  }
  /* An intersection keeping no piece of either boundary covers no area. Where
   * the boundaries stay apart the two share nothing and the region of no area
   * is right; but where they MEET, the two share exactly what they meet along
   * -- two discs touching at a point share that point, two surfaces meeting
   * along an edge share the edge. That answer is of lower dimension than the
   * surfaces this assembles, so it is read off the meeting itself.
   *
   * The two meetings are answered differently, and the difference is what
   * separates a point from a curve. Where no piece of either boundary lies ON
   * the other, the two meet at the isolated NODES collected above and those
   * nodes ARE the answer -- exactly, since each is solved on the circles the
   * operands carry. Where a piece does lie on the other, they meet along the
   * whole STRETCH that piece draws, and the pieces both boundaries carry ARE
   * that stretch -- the nodes there bound it rather than draw it, so they are
   * the wrong answer and the pieces are the right one. Each is a piece of a
   * boundary the operands carry, so an arc stays an arc of its own circle.
   * A union reaches this at all only where both boundaries lie wholly within
   * the other, which is a region rather than a meeting, so it is left to the
   * caller */
  int32_t srid = lwgeom_get_srid(geom1);
  if (meos_array_count_intl(selected) == 0 && crossing)
  {
    LWGEOM *meeting = NULL;
    if (oper == CL_INTERSECTION)
    {
      if (meos_array_count_intl(shared) > 0)
        meeting = buffer_shared_geometry(shared, srid);
      else if (! coincident)
        meeting = buffer_nodes_geometry(intersections, srid);
      /* A pair reported as coincident while the two boundaries carry no piece
       * in common is left as it is: what each reports there is a curve of its
       * own, so neither the pieces nor the nodes state what the two meet at */
    }
    edge_array_destroy(selected); edge_array_destroy(boundary);
    edge_array_destroy(shared);
    edge_array_destroy(split_a); edge_array_destroy(split_b);
    edge_array_destroy(raw_a); edge_array_destroy(raw_b);
    edge_array_destroy(edges_a); edge_array_destroy(edges_b);
    meos_array_destroy(intersections);
    return meeting;
  }

  /* Reconstruct the complete overlay boundary:
   * selected pieces
   * -> closed rings
   * -> containment hierarchy
   * -> shell/hole classification
   * -> orientation normalization
   * -> CURVEPOLYGON / MULTISURFACE
   */
  LWGEOM *result = meos_array_count_intl(selected) == 0 ?
    lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0)) :
    buffer_make_surfaces_from_pieces(selected, srid);
  /* Clean up and return */
  edge_array_destroy(selected); edge_array_destroy(boundary);
  edge_array_destroy(shared);
  edge_array_destroy(split_a); edge_array_destroy(split_b);
  edge_array_destroy(raw_a); edge_array_destroy(raw_b);
  edge_array_destroy(edges_a); edge_array_destroy(edges_b);
  meos_array_destroy(intersections);
  return result;
}

/**
 * @brief Union two crossing buffer surfaces while preserving circular arcs
 * @details The caller asks whether the two surfaces MERGE into one, so only
 * the proper crossing case answers it: a pair whose boundaries stay apart, or
 * one of which contains the other, is left to the caller to assemble.
 */
static LWGEOM *
buffer_union_crossing(const LWGEOM *geom1, const LWGEOM *geom2,
  bool *touching)
{
  assert(geom1); assert(geom2); assert(touching);
  *touching = false;
  if (buffer_components_relation(geom1, geom2) != 1)
    return NULL;
  return buffer_areal_overlay(geom1, geom2, CL_UNION, touching);
}

/*****************************************************************************
 * Polygon buffer
 *****************************************************************************/

/**
 * @brief Return the signed area of a ring
 * @details A positive value means counter-clockwise orientation and a
 * negative value means clockwise orientation. The shoelace sum is taken about
 * the first vertex, one product a vertex, as #ptarray_signed_area takes it:
 * about the origin each term would carry the square of a coordinate, and at
 * projected coordinates the area of a small ring would be lost in their
 * rounding. A measure in doubles: the orientation of a ring is read exactly
 * by #ring_area_sign, and a ring enclosing nothing by #ring_encloses_no_area
 */
static double
buffer_ring_area(const POINTARRAY *pa)
{
  assert(pa);
  if (pa->npoints < 3)
    return 0.0;
  const POINT2D *p0 = getPoint2d_cp(pa, 0);
  double x0 = p0->x, area = 0.0;
  for (uint32_t i = 1; i + 1 < pa->npoints; i++)
  {
    const POINT2D *a = getPoint2d_cp(pa, i - 1);
    const POINT2D *b = getPoint2d_cp(pa, i);
    const POINT2D *c = getPoint2d_cp(pa, i + 1);
    area += (b->x - x0) * (c->y - a->y);
  }
  return area * 0.5;
}

/**
 * @brief Return the effective outward side of a polygon ring
 * @details For a counter-clockwise ring the interior is on the left and
 * therefore the exterior is on the right. For a clockwise ring the interior
 * is on the right and therefore the exterior is on the left.
 */
static bool
buffer_ring_outward_left(const POINTARRAY *pa)
{
  assert(pa);
  return ring_area_sign(pa) < 0;
}


/**
 * @brief Construct the offset of a polygon ring
 * @details The offset of every segment is joined to the next one at the
 * vertex between them: on the side the ring turns away from, the two offset
 * segments leave a gap that the requested join style fills, and on the other
 * side they cross and their intersection is the single point the boundary
 * passes through.
 *
 * The ring therefore alternates straight portions with joins, which is a
 * compound curve, exactly as the boundary of a line buffer is. A circular
 * string cannot carry it, because every three consecutive points of one read
 * as an arc, so a straight portion would have to be written as a collinear
 * triple and every join would have to align with that parity.
 * @param[in] source Source polygon ring, explicitly closed
 * @param[in] radius Buffer distance
 * @param[in] outward_left True if the buffered side is left of the ring
 * traversal direction
 * @param[in] join_style Join style
 * @param[in] mitre_limit Maximum mitre ratio
 * @param[in] srid Spatial reference identifier
 * @return The offset ring, or @p NULL if it cannot be constructed
 */
static LWCOMPOUND *
buffer_ring(const POINTARRAY *source, double radius, bool outward_left,
  JoinStyle join_style, double mitre_limit, int32_t srid)
{
  assert(source); assert(radius > 0.0);
  /* The last point of a closed ring repeats the first one and is not a vertex
   * of its own, so four points are what carries the three distinct vertices a
   * ring must have */
  if (source->npoints < 4)
    return NULL;
  uint32_t n = source->npoints - 1;
  POINT2D *points = palloc(sizeof(POINT2D) * n);
  for (uint32_t i = 0; i < n; i++)
    points[i] = *getPoint2d_cp(source, i);

  /* The unit normal of every segment, pointing to the buffered side */
  double *nx = palloc(sizeof(double) * n);
  double *ny = palloc(sizeof(double) * n);
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t next = (i + 1) % n;
    double dx = points[next].x - points[i].x;
    double dy = points[next].y - points[i].y;
    double len = hypot(dx, dy);
    if (len <= MEOS_GEOM_TOLERANCE)
    {
      pfree(points); pfree(nx); pfree(ny);
      return NULL;
    }
    dx /= len;
    dy /= len;
    nx[i] = outward_left ? -dy : dy;
    ny[i] = outward_left ? dx : -dx;
  }

  LWCOMPOUND *ring = lwcompound_construct_empty(srid, 0, 0);
  POINT2D first = { 0, 0 }, cursor = { 0, 0 };
  bool started = false;
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t prev = (i + n - 1) % n;
    uint32_t next = (i + 1) % n;
    /* The boundary reaches the vertex along the offset of the segment ending
     * there and leaves it along the offset of the one starting there */
    POINT2D incoming, outgoing;
    incoming.x = points[i].x + radius * nx[prev];
    incoming.y = points[i].y + radius * ny[prev];
    outgoing.x = points[i].x + radius * nx[i];
    outgoing.y = points[i].y + radius * ny[i];

    double in_dx = points[i].x - points[prev].x;
    double in_dy = points[i].y - points[prev].y;
    double out_dx = points[next].x - points[i].x;
    double out_dy = points[next].y - points[i].y;
    double turn = buffer_cross(in_dx, in_dy, out_dx, out_dy);
    /* The buffered side is convex at the vertex when the ring turns away
     * from it, which is a right turn when that side is the left one */
    bool convex = outward_left ? turn < -MEOS_GEOM_TOLERANCE : turn > MEOS_GEOM_TOLERANCE;

    POINT2D enter = incoming, leave = outgoing;
    bool bridge = false;
    if (! convex)
    {
      /* The two offsets of a vertex the buffered side is concave at cross, and
       * the crossing is the point the boundary passes through — while it lies
       * on both of them. The two offset LINES always cross; a crossing further
       * from the vertex than either segment is long lies beyond an offset's
       * own end, so neither ever reaches it, and the boundary runs through the
       * points at the buffer distance from the vertex instead */
      POINT2D crossing;
      if (! buffer_line_intersection(incoming, in_dx, in_dy, outgoing, out_dx,
          out_dy, &crossing))
        bridge = true;
      else
      {
        double in_len = hypot(in_dx, in_dy), out_len = hypot(out_dx, out_dy);
        double ux = crossing.x - points[i].x, uy = crossing.y - points[i].y;
        double back = -(ux * in_dx + uy * in_dy) / in_len;
        double ahead = (ux * out_dx + uy * out_dy) / out_len;
        if (back > in_len + MEOS_GEOM_TOLERANCE ||
            ahead > out_len + MEOS_GEOM_TOLERANCE)
          bridge = true;
        else
          enter = leave = crossing;
      }
    }

    if (! started)
    {
      first = enter;
      started = true;
    }
    else
    {
      /* The offset of the segment ending at this vertex. An offset running
       * opposite to the segment it comes from has been consumed: the ring is
       * contracted past its own width there and bounds no surface, which the
       * boundary overlay would have to resolve. */
      buffer_add_segment(ring, srid, cursor, enter);
    }
    if (convex || bridge)
      buffer_add_join(ring, srid, points[i], incoming, outgoing, radius,
        join_style, mitre_limit, true);
    cursor = leave;
  }
  /* The offset of the segment closing the ring */
  buffer_add_segment(ring, srid, cursor, first);

  pfree(points); pfree(nx); pfree(ny);
  if (ring->ngeoms == 0)
  {
    lwgeom_free(lwcompound_as_lwgeom(ring));
    return NULL;
  }
  return ring;
}

/*****************************************************************************
 * Buffer - offsetting a chain of edges
 *****************************************************************************/

/**
 * @brief Offset one edge of a boundary
 * @details A straight edge moves along its normal, and a circular arc keeps
 * its centre and its angles and changes only its radius, which is what lets a
 * curved geometry be buffered without stroking it. The left of an arc
 * traversed counterclockwise points to its centre, so the radius decreases
 * there and increases on the other side.
 * @return False if the edge is degenerate, or if the arc is contracted past
 * its own radius and leaves no curve
 */
static bool
buffer_offset_edge(const Edge *edge, double radius, bool left,
  Edge *piece, EdgeExt *ext)
{
  assert(edge); assert(piece); assert(ext);
  memset(piece, 0, sizeof(Edge));
  piece->ext = EDGE_NO_EXT;
  if (edge->etype == EDGE_POLYSEG || edge->etype == EDGE_LINESEG)
  {
    double length = hypot(edge->x2 - edge->x1, edge->y2 - edge->y1);
    if (length <= MEOS_GEOM_TOLERANCE)
      return false;
    double nx = -(edge->y2 - edge->y1) / length;
    double ny =  (edge->x2 - edge->x1) / length;
    if (! left)
    {
      nx = -nx;
      ny = -ny;
    }
    piece->etype = EDGE_POLYSEG;
    piece->x1 = edge->x1 + radius * nx;
    piece->y1 = edge->y1 + radius * ny;
    piece->x2 = edge->x2 + radius * nx;
    piece->y2 = edge->y2 + radius * ny;
    return true;
  }
  if (edge->etype == EDGE_POLYARC || edge->etype == EDGE_LINEARC)
  {
    bool inward = edge->ext->ccw ? left : ! left;
    double r = inward ? edge->ext->radius - radius : edge->ext->radius + radius;
    /* Offsetting into an arc by more than it turns on carries the offset past
     * the centre, where it comes out on the far side at the distance it
     * overshot by and points the other way. That curve is nearer the arc than
     * the buffer distance, so it bounds nothing and
     * #buffer_ring_rebuild_at_nodes drops it; it is built rather than refused so that the ring it belongs
     * to is closed and the rest of it can be read */
    double half = 0.0;
    if (r <= MEOS_GEOM_TOLERANCE)
    {
      r = -r;
      half = M_PI;
      if (r <= MEOS_GEOM_TOLERANCE)
      {
        /* Offsetting into an arc by exactly what it turns on carries every
         * point of the offset onto the centre, so the offset IS that point.
         * A point bounds nothing, which is the case above one step further,
         * and it is emitted as a piece of no length for the same reason: the
         * ring stays closed and #buffer_ring_rebuild_at_nodes drops what
         * bounds nothing. Refusing it loses a buffer that exists on both sides of
         * this radius */
        piece->etype = EDGE_POLYSEG;
        piece->x1 = piece->x2 = edge->ext->cx;
        piece->y1 = piece->y2 = edge->ext->cy;
        return true;
      }
    }
    piece->etype = EDGE_POLYARC;
    edge_ext_attach(piece, ext);
    piece->ext->cx = edge->ext->cx;
    piece->ext->cy = edge->ext->cy;
    piece->ext->radius = r;
    piece->ext->theta0 = edge->ext->theta0 + half;
    piece->ext->theta1 = edge->ext->theta1 + half;
    piece->ext->ccw = edge->ext->ccw;
    piece->x1 = edge->ext->cx + r * cos(piece->ext->theta0);
    piece->y1 = edge->ext->cy + r * sin(piece->ext->theta0);
    piece->x2 = edge->ext->cx + r * cos(piece->ext->theta1);
    piece->y2 = edge->ext->cy + r * sin(piece->ext->theta1);
    return true;
  }
  return false;
}

/**
 * @brief Return the direction an edge runs in at one of its ends
 * @details A direction, so of unit length at both ends of both kinds of edge.
 * The tangent of an arc is a sine and a cosine and is already of unit length;
 * the chord of a straight edge is as long as the edge, and the turn between
 * two directions is read as a cross product, so leaving it unnormalized makes
 * that turn an area where two straight edges meet, a length where a straight
 * edge meets an arc, and a sine where two arcs do. Only the last is what the
 * one tolerance the turn is judged against can bound, so the other two shrink
 * with the geometry and a genuine turn between small edges reads as tangent.
 * @param[in] edge Edge
 * @param[in] at_start True for the direction it leaves its start point in,
 * false for the direction it arrives at its end point in
 * @param[out] dx,dy Direction, of unit length, or zero for an edge of no
 * length, which runs in no direction
 */
static void
buffer_edge_tangent(const Edge *edge, bool at_start, double *dx, double *dy)
{
  assert(edge); assert(dx); assert(dy);
  if (edge->etype == EDGE_POLYARC || edge->etype == EDGE_LINEARC)
  {
    double theta = at_start ? edge->ext->theta0 : edge->ext->theta1;
    double s = sin(theta), c = cos(theta);
    *dx = edge->ext->ccw ? -s : s;
    *dy = edge->ext->ccw ? c : -c;
    return;
  }
  double ex = edge->x2 - edge->x1, ey = edge->y2 - edge->y1;
  double len = hypot(ex, ey);
  if (len <= 0.0)
  {
    *dx = *dy = 0.0;
    return;
  }
  *dx = ex / len;
  *dy = ey / len;
}

/**
 * @brief Return the direction an edge leaves its start point in
 */
static void
buffer_edge_start_tangent(const Edge *edge, double *dx, double *dy)
{
  buffer_edge_tangent(edge, true, dx, dy);
}

/**
 * @brief Return the direction an edge arrives at its end point in
 */
static void
buffer_edge_end_tangent(const Edge *edge, double *dx, double *dy)
{
  buffer_edge_tangent(edge, false, dx, dy);
}

/**
 * @brief Move the end point of an offset piece onto a point of its support
 */
static void
buffer_piece_set_end(Edge *piece, double x, double y)
{
  assert(piece);
  piece->x2 = x;
  piece->y2 = y;
  if (piece->etype == EDGE_POLYARC)
    piece->ext->theta1 = atan2(y - piece->ext->cy, x - piece->ext->cx);
}

/**
 * @brief Move the start point of an offset piece onto a point of its support
 */
static void
buffer_piece_set_start(Edge *piece, double x, double y)
{
  assert(piece);
  piece->x1 = x;
  piece->y1 = y;
  if (piece->etype == EDGE_POLYARC)
    piece->ext->theta0 = atan2(y - piece->ext->cy, x - piece->ext->cx);
}

/**
 * @brief Keep the candidate closest to a point
 */
static void
buffer_keep_closest(double x, double y, double px, double py, double *bestx,
  double *besty, double *best, bool *found)
{
  double distance = hypot(x - px, y - py);
  if (! *found || distance < *best)
  {
    *found = true;
    *best = distance;
    *bestx = x;
    *besty = y;
  }
}

/**
 * @brief Return the point where the supports of two offset pieces meet
 * @details On the inner side of a turn the two offset pieces cross, and the
 * boundary passes through the crossing closest to the vertex between them.
 * The supports are a whole line and a whole circle, since the crossing may lie
 * beyond the ends of both pieces, which is what shortens them.
 */
static bool
buffer_pieces_meet(const Edge *a, const Edge *b, double vx,
  double vy, double *x, double *y)
{
  assert(a); assert(b); assert(x); assert(y);
  bool found = false;
  double best = 0.0;

  /* Two straight supports meet in one point */
  if (a->etype == EDGE_POLYSEG && b->etype == EDGE_POLYSEG)
  {
    POINT2D p = { a->x1, a->y1 }, q = { b->x1, b->y1 };
    POINT2D result;
    if (! buffer_line_intersection(p, a->x2 - a->x1, a->y2 - a->y1, q,
        b->x2 - b->x1, b->y2 - b->y1, &result))
      return false;
    *x = result.x;
    *y = result.y;
    return true;
  }

  /* A straight support and a circular one meet in at most two points */
  if (a->etype != b->etype)
  {
    const Edge *line = a->etype == EDGE_POLYSEG ? a : b;
    const Edge *arc = a->etype == EDGE_POLYSEG ? b : a;
    double dx = line->x2 - line->x1, dy = line->y2 - line->y1;
    double length = hypot(dx, dy);
    if (length <= MEOS_GEOM_TOLERANCE)
      return false;
    dx /= length;
    dy /= length;
    /* The projection of the centre on the line, and the half chord there */
    double t = (arc->ext->cx - line->x1) * dx + (arc->ext->cy - line->y1) * dy;
    double px = line->x1 + t * dx, py = line->y1 + t * dy;
    double gap = hypot(arc->ext->cx - px, arc->ext->cy - py);
    if (gap > arc->ext->radius + MEOS_GEOM_TOLERANCE)
      return false;
    double half = arc->ext->radius * arc->ext->radius - gap * gap;
    half = half > 0.0 ? sqrt(half) : 0.0;
    buffer_keep_closest(px + half * dx, py + half * dy, vx, vy, x, y, &best,
      &found);
    buffer_keep_closest(px - half * dx, py - half * dy, vx, vy, x, y, &best,
      &found);
    return found;
  }

  /* Two circular supports meet on their radical line */
  double dx = b->ext->cx - a->ext->cx, dy = b->ext->cy - a->ext->cy;
  double distance = hypot(dx, dy);
  if (distance <= MEOS_GEOM_TOLERANCE ||
      distance > a->ext->radius + b->ext->radius + MEOS_GEOM_TOLERANCE ||
      distance < fabs(a->ext->radius - b->ext->radius) - MEOS_GEOM_TOLERANCE)
    return false;
  double along = (distance * distance + a->ext->radius * a->ext->radius -
    b->ext->radius * b->ext->radius) / (2 * distance);
  double half = a->ext->radius * a->ext->radius - along * along;
  half = half > 0.0 ? sqrt(half) : 0.0;
  double ux = dx / distance, uy = dy / distance;
  double mx = a->ext->cx + along * ux, my = a->ext->cy + along * uy;
  buffer_keep_closest(mx - half * uy, my + half * ux, vx, vy, x, y, &best,
    &found);
  buffer_keep_closest(mx + half * uy, my - half * ux, vx, vy, x, y, &best,
    &found);
  return found;
}

/**
 * @brief Return whether a point of a piece's support lies on the piece itself
 * @details #buffer_pieces_meet answers where two offsets' SUPPORTS cross — two
 * whole lines, or two whole circles. A crossing bounds the buffer only where
 * it falls on the pieces those supports carry; one landing beyond an end
 * belongs to a part of the support the offset never reaches.
 */
static bool
buffer_piece_holds(const Edge *piece, double x, double y)
{
  assert(piece);
  if (piece->etype == EDGE_POLYARC)
    return arc_span_contains(piece->ext->theta0, piece->ext->theta1, piece->ext->ccw,
      atan2(y - piece->ext->cy, x - piece->ext->cx));
  double dx = piece->x2 - piece->x1, dy = piece->y2 - piece->y1;
  double length2 = dx * dx + dy * dy;
  if (length2 <= MEOS_GEOM_TOLERANCE)
    return true;
  double t = ((x - piece->x1) * dx + (y - piece->y1) * dy) / length2;
  double tol = MEOS_GEOM_TOLERANCE / sqrt(length2);
  return t >= -tol && t <= 1.0 + tol;
}

/**
 * @brief Offset a chain of edges onto one boundary
 * @details Every edge is offset on the given side, and consecutive offsets are
 * joined at the vertex between them: where the chain turns away from the
 * buffered side the two offsets leave a gap that the join style fills, and
 * where it turns towards it they cross and both are shortened to the crossing.
 * @param[in] edges Edges of the chain
 * @param[in] radius Buffer distance
 * @param[in] left True to offset to the left of the traversal direction
 * @param[in] join_style Join style
 * @param[in] mitre_limit Maximum mitre ratio
 * @param[in] closed True if the last edge of the chain meets the first one
 * @param[in] srid Spatial reference identifier
 * @param[out] curve Curve the offset is appended to
 * @param[out] first,last Points the offset starts and ends at, which a cap
 * joining two offsets must be given rather than recompute, since a point
 * recomputed from its angle lands a rounding step away and leaves the boundary
 * they belong to unclosed
 * @return False if an edge or a junction leaves no curve
 */
static bool
buffer_offset_edges(const MeosArray *edges, double radius, bool left,
  JoinStyle join_style, double mitre_limit, bool closed, int32_t srid,
  LWCOMPOUND *curve, POINT2D *first, POINT2D *last)
{
  assert(edges); assert(curve); assert(radius > 0.0);
  uint32_t count = edges->count;
  if (count == 0)
    return false;
  Edge *pieces = palloc(sizeof(Edge) * count);
  EdgeExt *piecesext = palloc(sizeof(EdgeExt) * count);
  bool *join = palloc0(sizeof(bool) * count);
  for (uint32_t i = 0; i < count; i++)
  {
    const Edge *edge = (const Edge *) meos_array_get_intl(edges, i);
    if (! edge || ! buffer_offset_edge(edge, radius, left, &pieces[i],
          &piecesext[i]))
    {
      pfree(pieces); pfree(piecesext); pfree(join);
      return false;
    }
  }

  /* Settle every junction between two consecutive offsets */
  uint32_t njunctions = closed ? count : count - 1;
  for (uint32_t i = 0; i < njunctions; i++)
  {
    uint32_t next = (i + 1) % count;
    const Edge *e1 = (const Edge *) meos_array_get_intl(edges, i);
    const Edge *e2 = (const Edge *) meos_array_get_intl(edges, next);
    double in_dx, in_dy, out_dx, out_dy;
    buffer_edge_end_tangent(e1, &in_dx, &in_dy);
    buffer_edge_start_tangent(e2, &out_dx, &out_dy);
    double turn = buffer_cross(in_dx, in_dy, out_dx, out_dy);
    /* The buffered side is convex at the vertex when the chain turns away
     * from it, which is a right turn when that side is the left one */
    if (left ? turn < -MEOS_GEOM_TOLERANCE : turn > MEOS_GEOM_TOLERANCE)
    {
      join[i] = true;
      continue;
    }
    /* Tangent edges continue into each other */
    if (fabs(turn) <= MEOS_GEOM_TOLERANCE)
      continue;
    double x, y;
    if (! buffer_pieces_meet(&pieces[i], &pieces[next], e1->x2, e1->y2, &x, &y)
        || ! buffer_piece_holds(&pieces[i], x, y)
        || ! buffer_piece_holds(&pieces[next], x, y))
    {
      /* The two offsets settle the junction where they cross, and a crossing
       * of their supports that lies beyond an offset's own end is one neither
       * ever reaches — as is the case of an offset into a turn tighter than
       * the buffer distance, which parts from its neighbour instead. What
       * spans the two is then the points at the buffer distance from the
       * vertex they turn about, which is the join the other side of a turn is
       * given */
      join[i] = true;
      continue;
    }
    buffer_piece_set_end(&pieces[i], x, y);
    buffer_piece_set_start(&pieces[next], x, y);
  }

  /* Emit the offsets and the joins between them */
  for (uint32_t i = 0; i < count; i++)
  {
    buffer_append_piece_to_curve(curve, srid, &pieces[i]);
    if (! join[i])
      continue;
    uint32_t next = (i + 1) % count;
    const Edge *edge = (const Edge *) meos_array_get_intl(edges, i);
    POINT2D vertex = { edge->x2, edge->y2 };
    POINT2D p1 = { pieces[i].x2, pieces[i].y2 };
    POINT2D p2 = { pieces[next].x1, pieces[next].y1 };
    buffer_add_join(curve, srid, vertex, p1, p2, radius, join_style,
      mitre_limit, true);
  }
  if (first)
  {
    first->x = pieces[0].x1;
    first->y = pieces[0].y1;
  }
  if (last)
  {
    last->x = pieces[count - 1].x2;
    last->y = pieces[count - 1].y2;
  }
  pfree(pieces); pfree(piecesext); pfree(join);
  return true;
}

/**
 * @brief Reverse the direction an edge is traversed in
 */
static void
buffer_edge_reverse(Edge *edge)
{
  assert(edge);
  double tmp = edge->x1;
  edge->x1 = edge->x2;
  edge->x2 = tmp;
  tmp = edge->y1;
  edge->y1 = edge->y2;
  edge->y2 = tmp;
  if (edge->etype == EDGE_POLYARC || edge->etype == EDGE_LINEARC)
  {
    tmp = edge->ext->theta0;
    edge->ext->theta0 = edge->ext->theta1;
    edge->ext->theta1 = tmp;
    edge->ext->ccw = ! edge->ext->ccw;
  }
  else
  {
    edge->dx = -edge->dx;
    edge->dy = -edge->dy;
  }
}

/**
 * @brief Return the edges of a chain traversed backwards
 */
static MeosArray *
buffer_edges_reversed(const MeosArray *edges)
{
  assert(edges);
  MeosArray *result = meos_array_create(sizeof(Edge));
  if (! result)
    return NULL;
  for (uint32_t i = edges->count; i > 0; i--)
  {
    const Edge *edge = (const Edge *) meos_array_get_intl(edges, i - 1);
    if (! edge)
      continue;
    /* The copy reverses its own copy of the record of its fields */
    Edge reversed = *edge;
    EdgeExt reversedext;
    edge_ext_copy_into(&reversed, &reversedext);
    buffer_edge_reverse(&reversed);
    edge_array_add(result, &reversed);
  }
  return result;
}

/**
 * @brief Return true if the exterior of a ring given as edges lies left of the
 * direction it is traversed in
 */
static bool
buffer_ring_edges_outward_left(const MeosArray *edges)
{
  assert(edges);
  MeosArray *pieces = meos_array_create(sizeof(Edge));
  if (! pieces)
    return false;
  for (uint32_t i = 0; i < edges->count; i++)
  {
    const Edge *edge = (const Edge *) meos_array_get_intl(edges, i);
    if (! edge)
      continue;
    Edge piece;
    EdgeExt pieceext;
    buffer_piece_from_edge(edge, &piece, &pieceext);
    edge_array_add(pieces, &piece);
  }
  /* A ring traversed clockwise, whose area is negative, has its exterior on
   * its left */
  double area = buffer_ring_signed_area(pieces);
  edge_array_destroy(pieces);
  return area < 0.0;
}

/*****************************************************************************
 * Buffer overlay - resolving an offset that runs into itself
 * The boundary of a buffer is the set of points at exactly the buffer
 * distance from the geometry. Offsetting each edge gives a curve every point
 * of which is that far from the edge it came from, which is not the same
 * thing: where the geometry turns tighter than the distance, the offset runs
 * past itself and encloses points nearer the geometry than that. Those parts
 * belong to no boundary and are dropped, which is what lets a curve be
 * buffered by more than the radius it turns on
 *****************************************************************************/

/**
 * @brief Collect the points at which two edges meet
 */
static void
buffer_collect_edge_intersections(const Edge *e1, const Edge *e2,
  MeosArray *points)
{
  assert(e1); assert(e2); assert(points);
  bool arc1 = e1->etype == EDGE_POLYARC || e1->etype == EDGE_LINEARC;
  bool arc2 = e2->etype == EDGE_POLYARC || e2->etype == EDGE_LINEARC;
  if (! arc1 && ! arc2)
    buffer_collect_line_line_intersections(e1, e2, points);
  else if (! arc1)
    buffer_collect_line_arc_intersections(e1, e2, points);
  else if (! arc2)
    buffer_collect_line_arc_intersections(e2, e1, points);
  else
    buffer_collect_arc_arc_intersections(e1, e2, points);
  return;
}

/**
 * @brief Return the distance from a point to an edge
 */
static double
buffer_point_edge_distance(double x, double y, const Edge *e)
{
  assert(e);
  double result = Min(hypot(x - e->x1, y - e->y1), hypot(x - e->x2, y - e->y2));
  if (e->etype == EDGE_POLYARC || e->etype == EDGE_LINEARC)
  {
    /* The nearest point of an arc is the one its span holds in the direction
     * of the point, and an end of it otherwise */
    if (arc_contains_angle(e, atan2(y - e->ext->cy, x - e->ext->cx)))
      result = Min(result, fabs(hypot(x - e->ext->cx, y - e->ext->cy) - e->ext->radius));
    return result;
  }
  double dx = e->x2 - e->x1, dy = e->y2 - e->y1;
  double len2 = dx * dx + dy * dy;
  if (len2 > 0)
  {
    double t = ((x - e->x1) * dx + (y - e->y1) * dy) / len2;
    if (t > 0 && t < 1)
      result = Min(result, fabs((x - e->x1) * dy - (y - e->y1) * dx) /
        sqrt(len2));
  }
  return result;
}

/**
 * @brief Return the distance from a point to the nearest edge of a geometry
 */
static double
buffer_point_edges_distance(double x, double y, const MeosArray *edges)
{
  assert(edges);
  double result = DBL_MAX;
  for (uint32_t i = 0; i < edges->count; i++)
  {
    const Edge *e = (const Edge *) meos_array_get_intl(edges, i);
    if (! e || e->etype == EDGE_POINT)
      continue;
    double d = buffer_point_edge_distance(x, y, e);
    if (d < result)
      result = d;
  }
  return result;
}

/**
 * @brief Return an R-tree of the boxes of the edges of a geometry, by their
 * position in the array
 * @details A box is widened by the rounding of the coordinates it is read
 * from, so the index admits every edge the distance of
 * #buffer_point_edge_distance reaches within a box query: an index may admit
 * more candidates than it needs, never fewer
 */
static RTree *
buffer_edges_index(const MeosArray *edges)
{
  RTree *index = rtree_create_stbox();
  /* Every box is known before the first query, so the tree is packed from
   * all of them at once rather than grown by one insertion each */
  uint32_t n = (uint32_t) edges->count;
  STBox *boxes = palloc(sizeof(STBox) * Max(n, 1u));
  int64 *ids = palloc(sizeof(int64) * Max(n, 1u));
  int count = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    const Edge *e = (const Edge *) meos_array_get_intl(edges, i);
    if (! e || e->etype == EDGE_POINT)
      continue;
    double pad = e->tol + 16.0 * DBL_EPSILON * (fabs(e->xmin) +
      fabs(e->xmax) + fabs(e->ymin) + fabs(e->ymax));
    if (e->etype == EDGE_POLYARC || e->etype == EDGE_LINEARC)
      pad += 16.0 * DBL_EPSILON * e->ext->radius;
    stbox_set(true, false, false, 0, e->xmin - pad, e->xmax + pad,
      e->ymin - pad, e->ymax + pad, 0, 0, NULL, &boxes[count]);
    ids[count++] = i;
  }
  if (count > 0)
    rtree_load(index, boxes, ids, count);
  pfree(boxes); pfree(ids);
  return index;
}

/**
 * @brief Return true when an edge of a geometry lies nearer a point than a
 * distance
 * @details The same answer as comparing #buffer_point_edges_distance with the
 * distance, read from the edges whose box reaches within the distance of the
 * point, and settled at the first edge found nearer
 * @param[in] index R-tree of #buffer_edges_index
 * @param[out] found Room for the positions the index answers
 */
static bool
buffer_point_edges_nearer(double x, double y, const MeosArray *edges,
  const RTree *index, double limit, MeosArray *found)
{
  /* The distance over no edge is DBL_MAX and over any edge at least 0, so
   * these two answers need no edge: every distance is below a limit beyond
   * DBL_MAX or not a number, and none is below a limit of 0 */
  if (! (limit <= DBL_MAX))
    return true;
  if (limit <= 0.0)
    return false;
  /* A distance computed below the limit may belong to a point that lies
   * beyond it by the rounding of that distance, which grows with the limit
   * and with the magnitude of the point, so the query reaches that far */
  double reach = limit + 16.0 * DBL_EPSILON * (limit + fabs(x) + fabs(y));
  STBox query;
  stbox_set(true, false, false, 0, nextafter(x - reach, -INFINITY),
    nextafter(x + reach, INFINITY), nextafter(y - reach, -INFINITY),
    nextafter(y + reach, INFINITY), 0, 0, NULL, &query);
  meos_array_reset(found);
  int nc = rtree_search_intl(index, INDEX_OVERLAPS, &query, found);
  for (int c = 0; c < nc; c++)
  {
    const Edge *e = (const Edge *) meos_array_get_intl(edges,
      (int) INDEX_RESULT_ID_N(found, c));
    if (e && e->etype != EDGE_POINT &&
        buffer_point_edge_distance(x, y, e) < limit)
      return true;
  }
  return false;
}

/**
 * @brief Return the boundary of the buffer of a geometry, given a ring of
 * offsets that may run into itself
 * @details Every piece of the ring is split where it meets any other piece of
 * it, which leaves pieces that are wholly on one side of the question, and a
 * piece is kept when the geometry is the buffer distance away from it rather
 * than nearer. The pieces kept chain into the rings of the answer
 *
 * The ring arrives as edges rather than as a geometry because its caller has
 * just read it as edges to ask #buffer_edges_self_intersect whether it runs
 * into itself at all, and reading the same geometry a second time answers
 * what the first reading answers. Taking the edges is the convention
 * #buffer_edges_self_intersect and #buffer_edges_contain_point follow
 * @param[in] arr Edges of the ring of offsets
 * @param[in] edges Edges of the geometry the buffer is taken of
 * @param[in] radius Buffer distance
 * @param[in] srid SRID of the answer
 * @return @p NULL when the pieces kept do not chain into a closed ring
 */
static LWGEOM *
buffer_ring_rebuild_at_nodes(const MeosArray *arr, const MeosArray *edges,
  double radius, int32_t srid)
{
  assert(arr); assert(edges); assert(radius > 0.0);
  uint32_t n = meos_array_count_intl(arr);

  /* Where the ring meets itself, every crossing as each pair finds it, then
   * each node once */
  MeosArray *crossings = meos_array_create(sizeof(POINT2D));
  MeosArray *nodes = meos_array_create(sizeof(POINT2D));
  MeosArray *pieces = meos_array_create(sizeof(Edge));
  /* The scratch array the collectors write into, reused across the walk: its
   * contents belong to the pair being examined, its storage to none of them */
  MeosArray *points = meos_array_create(sizeof(POINT2D));
  /* The edges are read where the array holds them rather than through a call
   * per read */
  const Edge *all = (const Edge *) arr->elems;
  for (uint32_t i = 0; i < n; i++)
  {
    if (! buffer_is_boundary_edge(&all[i]))
      continue;
    Edge piece;
    EdgeExt pieceext;
    buffer_piece_from_edge(&all[i], &piece, &pieceext);
    edge_array_add(pieces, &piece);
  }
  /* Only the pairs whose boxes may meet are read, in the order a walk over
   * every pair meets them: a node found twice keeps the first copy found, so
   * that order decides which coordinates the node carries */
  uint32_t npairs;
  BufferEdgePair *pairs = buffer_edge_pairs(all, n, &npairs);
  for (uint32_t k = 0; k < npairs; k++)
  {
    const Edge *e1 = &all[pairs[k].i];
    const Edge *e2 = &all[pairs[k].j];
    /* Two edges whose boxes lie apart cannot meet. The band is the one the
     * meeting test itself works to: each Edge carries the tolerance
     * #edge_set_tolerance reads off its OWN coordinates, so the reject and
     * the kernel behind it ask one question. Bounding the reject tighter --
     * by an absolute MEOS_GEOM_TOLERANCE, which at projected coordinates is
     * orders of magnitude smaller -- discards pairs the kernel answers */
    double band = Max(Max(e1->tol, e2->tol), MEOS_GEOM_TOLERANCE);
    if (e1->xmax < e2->xmin - band ||
        e2->xmax < e1->xmin - band ||
        e1->ymax < e2->ymin - band ||
        e2->ymax < e1->ymin - band)
      continue;
    /* #buffer_add_intersection_point scans up to the count to reject a
     * duplicate before adding, so a pair must start from an empty array or
     * a point of an earlier pair suppresses a genuine one of this pair */
    meos_array_reset(points);
    buffer_collect_edge_intersections(e1, e2, points);
    for (int m = 0; m < meos_array_count_intl(points); m++)
    {
      const POINT2D *p = (const POINT2D *) meos_array_get_intl(points,
        (uint32_t) m);
      if (p)
        meos_array_add_intl(crossings, (void *) p);
    }
  }
  if (pairs)
    pfree(pairs);
  meos_array_destroy(points);
  /* A node found by several pairs is kept once, as the first pair found it */
  buffer_intersections_add_all(crossings, nodes);
  meos_array_destroy(crossings);

  MeosArray *split = meos_array_create(sizeof(Edge));
  buffer_split_pieces(pieces, nodes, split);

  /* A piece the geometry comes nearer to than the buffer distance lies inside
   * the buffer rather than on its boundary. The distance is read at the
   * middle of the piece, which the splitting above leaves wholly on one side
   * of the question */
  double tol = Max(MEOS_GEOM_TOLERANCE, radius * 1.0e-9);
  /* The pieces are chained as the overlay's are
   * (#buffer_make_surfaces_from_pieces), which reads each as a
   * #BufferSelected. The buffer reads no side of its
   * pieces, so every one carries the same: the ring takes its frame from its
   * first piece, and a candidate then keeps that frame exactly where it is
   * taken in the direction it is stored in, which is the direction the offset
   * runs */
  MeosArray *keep = meos_array_create(sizeof(BufferSelected));
  RTree *index = buffer_edges_index(edges);
  MeosArray *found = index_result_create();
  for (int i = 0; i < meos_array_count_intl(split); i++)
  {
    const Edge *piece = (const Edge *) meos_array_get_intl(split,
      (uint32_t) i);
    POINT2D mid;
    if (! piece || ! buffer_piece_midpoint(piece, &mid))
      continue;
    /* The midpoint carries the magnitude the rounding is proportional to. A
     * piece kept here lies AT the buffer distance, and the distance deciding
     * it is read from the coordinates, so what it is rounded to is the size of
     * THEIR last bits and not of the radius. At a projected 6.4e6 a piece
     * lying exactly on the offset reads about 1e-09 below the radius, past a
     * bound of `radius * 1e-9` calibrated to a radius of 1, and the piece is
     * dropped: the ring it belongs to then reaches a point nothing continues */
    double mid_tol = Max(tol, coordinate_tolerance(mid.x, mid.y));
    if (! buffer_point_edges_nearer(mid.x, mid.y, edges, index,
        radius - mid_tol, found))
    {
      BufferSelected kept;
      kept.e = *piece;
      kept.answer_left = false;
      buffer_selected_add(keep, &kept);
    }
  }
  meos_array_destroy(found);
  rtree_free(index);

  LWGEOM *result = (meos_array_count_intl(keep) > 0) ?
    buffer_make_surfaces_from_pieces(keep, srid) : NULL;
  edge_array_destroy(keep); edge_array_destroy(split);
  edge_array_destroy(pieces); meos_array_destroy(nodes);
  return result;
}

/**
 * @brief Return the boundary of a buffer whose ring of offsets runs into
 * itself, resolved, and the ring itself when it does not
 * @details Where a geometry turns tighter than the buffer distance its
 * offsets cross, and the loop the crossing leaves lies inside the buffer
 * rather than on its boundary. Naming what the crossing leaves is what
 * #buffer_ring_rebuild_at_nodes does, so a ring meeting itself is resolved
 * rather than reported as not supported
 * @param[in] raw Ring of offsets, released here
 * @param[in] input Geometry the buffer is taken of
 * @param[in] radius Buffer distance
 * @param[in] srid SRID of the answer
 */
static LWGEOM *
buffer_ring_resolve(LWGEOM *raw, const LWGEOM *input, double radius,
  int32_t srid)
{
  assert(raw); assert(input);
  /* The ring is read as edges ONCE: whether it runs into itself and, where it
   * does, what it bounds are two questions about the same edges */
  MeosArray *arr = geom_extract_edges(raw);
  if (! arr)
    return raw;
  if (! buffer_edges_self_intersect(arr))
  {
    edge_array_destroy(arr);
    return raw;
  }
  /* The region the ring of offsets winds around, read off its arrangement */
  MeosArray **rings;
  uint32_t nrings;
  ArrangeStatus ast = arrange_wound_boundary(arr, &rings, &nrings);
  if (ast == ARR_ANSWERED)
  {
    LWCURVEPOLY *poly = lwcurvepoly_construct_empty(srid, 0, 0);
    bool ok = true;
    for (uint32_t i = 0; i < nrings && ok; i++)
    {
      LWCOMPOUND *ring = buffer_ring_write(rings[i], srid);
      if (ring)
        lwcurvepoly_add_ring(poly, lwcompound_as_lwgeom(ring));
      else
        ok = false;
    }
    arrange_rings_free(rings, nrings);
    if (ok)
    {
      edge_array_destroy(arr);
      lwgeom_free(raw);
      return lwcurvepoly_as_lwgeom(poly);
    }
    lwgeom_free(lwcurvepoly_as_lwgeom(poly));
  }
  MeosArray *edges = geom_extract_edges(input);
  LWGEOM *result = edges ?
    buffer_ring_rebuild_at_nodes(arr, edges, radius, srid) : NULL;
  if (edges)
    edge_array_destroy(edges);
  edge_array_destroy(arr);
  lwgeom_free(raw);
  return result;
}

/**
 * @brief Return whether a contracted ring has passed through itself
 * @details Contracting a ring by more than it encloses carries the contraction
 * through itself, and it comes back out inverted at the distance it overshot
 * by. That curve is nearer the input than the buffer distance, so it bounds
 * nothing and the hole it would stand for is gone rather than uncovered. The
 * point the ring holds is what says which of the two it is: an interior point
 * of a true hole lies further from the input than the distance, and an
 * interior point of the inverted curve lies nearer.
 * @param[in] ring Contracted ring
 * @param[in] edges Edges of the geometry being buffered
 * @param[in] radius Buffer distance
 * @param[in] srid Spatial reference identifier
 */
static bool
buffer_ring_inverted(LWCOMPOUND *ring, const MeosArray *edges, double radius,
  int32_t srid)
{
  double hx, hy;
  if (! ring || ! edges)
    return false;
  if (! buffer_ring_representative_point(ring, srid, &hx, &hy))
    return false;
  return buffer_point_edges_distance(hx, hy, edges) <
    radius - MEOS_GEOM_TOLERANCE;
}

/**
 * @brief Return whether a polygon is narrower than a disc of a radius in the
 * width or the height of its box
 * @details A disc inside the polygon lies inside its box, so where the box is
 * narrower than the diameter the polygon holds no such disc and its erosion
 * by the radius is empty. The box is read as #buffer_round_line_rings reads
 * it. The width is a rounded difference, within half a unit in the last
 * place of itself, and its product with 1 + 4 epsilon stands above the exact
 * width however both round, so the comparison answers only where the exact
 * width is narrower: where it does not, the erosion is built and decided as
 * before.
 * @param[in] poly Polygon
 * @param[in] radius Erosion distance
 */
static bool
buffer_poly_narrower_than_disc(const LWPOLY *poly, double radius)
{
  GBOX gb;
  if (poly->bbox)
    gb = *poly->bbox;
  else
    lwgeom_calculate_gbox((const LWGEOM *) poly, &gb);
  double diameter = 2.0 * radius;
  double margin = 1.0 + 4.0 * DBL_EPSILON;
  return (gb.xmax - gb.xmin) * margin < diameter ||
    (gb.ymax - gb.ymin) * margin < diameter;
}

/**
 * @brief Return whether a contracted ring that does not cross itself has
 * passed through itself
 * @details A contraction that does not cross itself is inverted as a whole
 * or not at all, and the point it holds says which (#buffer_ring_inverted);
 * one that crosses itself is left to the resolution of its crossings. The
 * crossing test reads the boundary of a surface, so the ring is asked as the
 * boundary of one, as #buffer_ring_encloses_no_area does. The edges of the
 * geometry are extracted on the first call and kept in @p edges.
 * @param[in] ring Contracted ring
 * @param[in] geom Geometry being buffered
 * @param[in,out] edges Edges of the geometry, NULL until extracted
 * @param[in] radius Buffer distance
 * @param[in] srid Spatial reference identifier
 */
static bool
buffer_contracted_ring_inverted(LWCOMPOUND *ring, const LWGEOM *geom,
  MeosArray **edges, double radius, int32_t srid)
{
  LWCURVEPOLY *probe = lwcurvepoly_construct_empty(srid, 0, 0);
  lwcurvepoly_add_ring(probe, lwgeom_clone_deep(lwcompound_as_lwgeom(ring)));
  LWGEOM *surface = lwcurvepoly_as_lwgeom(probe);
  bool crosses = buffer_boundary_self_intersects(surface);
  lwgeom_free(surface);
  if (crosses)
    return false;
  if (! *edges)
    *edges = geom_extract_edges(geom);
  return buffer_ring_inverted(ring, *edges, radius, srid);
}

/**
 * @brief Buffer a curve, which is a circular string or a compound curve
 * @details The boundary walks the offset of the curve on its left, caps the
 * far end, walks the offset of the reversed curve, which is its right, and
 * caps the near end, exactly as the boundary of a line buffer does. A curve
 * closing on itself has no end to cap and bounds a band instead, whose outer
 * boundary is the surface and whose inner one is its hole.
 */
static LWGEOM *
meos_buffer_curve(const LWGEOM *geom, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit)
{
  assert(geom); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid(geom);
  MeosArray *edges = geom_extract_edges(geom);
  if (! edges || edges->count == 0)
  {
    if (edges)
      edge_array_destroy(edges);
    return NULL;
  }
  const Edge *first = (const Edge *) meos_array_get_intl(edges, 0);
  const Edge *last =
    (const Edge *) meos_array_get_intl(edges, edges->count - 1);
  bool closed = buffer_nodes_equal(first->x1, first->y1, last->x2, last->y2);

  if (closed)
  {
    /* The ring bounds the surface on the side its exterior lies, which the
     * direction it is traversed in decides */
    bool outward = buffer_ring_edges_outward_left(edges);
    LWCOMPOUND *outer = lwcompound_construct_empty(srid, 0, 0);
    LWCOMPOUND *inner = lwcompound_construct_empty(srid, 0, 0);
    bool ok = buffer_offset_edges(edges, radius, outward, join_style,
      mitre_limit, true, srid, outer, NULL, NULL);
    bool has_hole = ok && buffer_offset_edges(edges, radius, ! outward,
      join_style, mitre_limit, true, srid, inner, NULL, NULL);
    /* A closed curve contracts into itself the same way a closed line does */
    if (has_hole && buffer_ring_inverted(inner, edges, radius, srid))
      has_hole = false;
    edge_array_destroy(edges);
    if (! ok)
    {
      lwgeom_free(lwcompound_as_lwgeom(outer));
      lwgeom_free(lwcompound_as_lwgeom(inner));
      return NULL;
    }
    LWCURVEPOLY *result = lwcurvepoly_construct_empty(srid, 0, 0);
    buffer_curvepoly_add_ring(result, outer);
    if (has_hole)
      buffer_curvepoly_add_ring(result, inner);
    else
      lwgeom_free(lwcompound_as_lwgeom(inner));
    return lwcurvepoly_as_lwgeom(result);
  }

  /* An open curve: the two offsets and the caps between them */
  MeosArray *backwards = buffer_edges_reversed(edges);
  LWCOMPOUND *ring = lwcompound_construct_empty(srid, 0, 0);
  LWCOMPOUND *back_curve = lwcompound_construct_empty(srid, 0, 0);
  POINT2D left_first, left_last, right_first, right_last;
  double start_dx, start_dy, end_dx, end_dy;
  buffer_edge_start_tangent(first, &start_dx, &start_dy);
  buffer_edge_end_tangent(last, &end_dx, &end_dy);
  POINT2D far_end = { last->x2, last->y2 };
  POINT2D near_end = { first->x1, first->y1 };
  bool ok = backwards &&
    buffer_offset_edges(edges, radius, true, join_style, mitre_limit, false,
      srid, ring, &left_first, &left_last) &&
    buffer_offset_edges(backwards, radius, true, join_style, mitre_limit,
      false, srid, back_curve, &right_first, &right_last);
  edge_array_destroy(edges);
  if (backwards)
    edge_array_destroy(backwards);
  if (! ok)
  {
    lwgeom_free(lwcompound_as_lwgeom(ring));
    lwgeom_free(lwcompound_as_lwgeom(back_curve));
    return NULL;
  }

  /* The cap at the far end, then the offset of the reversed curve, then the
   * cap at the near end */
  double length = hypot(end_dx, end_dy);
  buffer_add_cap(ring, srid, far_end, left_last, right_first, end_dx / length,
    end_dy / length, radius, cap_style);
  for (uint32_t i = 0; i < back_curve->ngeoms; i++)
    lwcompound_add_lwgeom(ring, back_curve->geoms[i]);
  /* The pieces belong to the ring now, so only the shell is released */
  lwfree(back_curve->geoms);
  lwfree(back_curve);
  length = hypot(start_dx, start_dy);
  buffer_add_cap(ring, srid, near_end, right_last, left_first,
    - start_dx / length, - start_dy / length, radius, cap_style);

  LWCURVEPOLY *curvepoly = lwcurvepoly_construct_empty(srid, 0, 0);
  buffer_curvepoly_add_ring(curvepoly, ring);
  LWGEOM *result = lwcurvepoly_as_lwgeom(curvepoly);
  return buffer_ring_resolve(result, geom, radius, srid);
}

/**
 * @brief Buffer a CURVEPOLYGON
 * @details Its rings are offset the way those of a polygon are, the exterior
 * one away from the surface and the holes into it, except that a ring holding
 * circular arcs is offset arc by arc rather than vertex by vertex.
 */
static LWGEOM *
meos_buffer_curvepoly(const LWCURVEPOLY *curvepoly, double radius,
  JoinStyle join_style, double mitre_limit, bool inward)
{
  assert(curvepoly); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid((const LWGEOM *) curvepoly);
  if (curvepoly->nrings == 0)
    return lwcollection_as_lwgeom(lwcollection_construct_empty(
      MULTISURFACETYPE, srid, 0, 0));
  LWCURVEPOLY *result = lwcurvepoly_construct_empty(srid, 0, 0);
  for (uint32_t i = 0; i < curvepoly->nrings; i++)
  {
    MeosArray *edges = geom_extract_edges(curvepoly->rings[i]);
    if (! edges || edges->count == 0)
    {
      if (edges)
        edge_array_destroy(edges);
      lwgeom_free(lwcurvepoly_as_lwgeom(result));
      return NULL;
    }
    /* The exterior ring is buffered away from the surface and a hole into it,
     * and an erosion reverses both */
    bool outward = buffer_ring_edges_outward_left(edges);
    bool left = (i == 0) ? outward : ! outward;
    if (inward)
      left = ! left;
    LWCOMPOUND *ring = lwcompound_construct_empty(srid, 0, 0);
    bool ok = buffer_offset_edges(edges, radius, left, join_style, mitre_limit,
      true, srid, ring, NULL, NULL);
    edge_array_destroy(edges);
    if (! ok)
    {
      lwgeom_free(lwcompound_as_lwgeom(ring));
      lwgeom_free(lwcurvepoly_as_lwgeom(result));
      return NULL;
    }
    buffer_curvepoly_add_ring(result, ring);
  }
  LWGEOM *geom = lwcurvepoly_as_lwgeom(result);
  return buffer_ring_resolve(geom, lwcurvepoly_as_lwgeom(
    (LWCURVEPOLY *) curvepoly), radius, srid);
}

/*****************************************************************************
 * Buffer - combining the component buffers
 *****************************************************************************/

/**
 * @brief Merge the buffers of the components of a geometry into their union
 * @details The buffers of two components overlap whenever the components lie
 * closer to each other than twice the buffer distance, while the surfaces of a
 * MULTISURFACE have disjoint interiors, so an overlapping pair is dissolved
 * into one surface. Every buffer is merged into the accumulated surface it
 * meets, and the enlarged surface may in turn meet one put aside earlier, so
 * the scan restarts on it until nothing more merges.
 * @param[in] buffers Component buffers, owned by this function
 * @param[in] count Number of component buffers, at least one
 * @param[in] srid Spatial reference identifier
 * @return The union, or @p NULL when the boundary overlay does not cover the
 * topology of one of the pairs. The array itself belongs to the caller.
 */
static LWGEOM *
buffer_union_components(LWGEOM **buffers, uint32_t count, int32_t srid)
{
  assert(buffers); assert(count > 0);
  LWGEOM **merged = palloc(sizeof(LWGEOM *) * count);
  /* The extent of each merged surface, read once, so that a pair lying apart
   * is answered without extracting the edges of either */
  BufferExtent *extents = palloc(sizeof(BufferExtent) * count);
  uint32_t nmerged = 0;
  for (uint32_t i = 0; i < count; i++)
  {
    LWGEOM *current = buffers[i];
    BufferExtent current_ext;
    buffer_component_extent(current, &current_ext);
    bool again = true;
    while (again)
    {
      again = false;
      for (uint32_t j = 0; j < nmerged; j++)
      {
        /* Disjoint surfaces stay apart */
        if (buffer_extents_apart(&current_ext, &extents[j]) ||
            buffer_components_relation(current, merged[j]) == 0)
          continue;
        bool touching = false;
        LWGEOM *both = buffer_areal_union_simple(current, merged[j],
          &touching);
        if (! both)
        {
          /* Their boundaries meet but their interiors do not, as those of two
           * discs touching at one point, and a MULTISURFACE only requires
           * disjoint interiors, so they stay apart */
          if (touching)
            continue;
          /* The overlay does not cover the topology of this pair */
          lwgeom_free(current);
          for (uint32_t k = 0; k < nmerged; k++)
            lwgeom_free(merged[k]);
          for (uint32_t k = i + 1; k < count; k++)
            lwgeom_free(buffers[k]);
          pfree(merged); pfree(extents);
          return NULL;
        }
        lwgeom_free(current); lwgeom_free(merged[j]);
        current = both;
        buffer_component_extent(current, &current_ext);
        /* The last surface takes the place of the one just consumed */
        merged[j] = merged[--nmerged];
        extents[j] = extents[nmerged];
        again = true;
        break;
      }
    }
    extents[nmerged] = current_ext;
    merged[nmerged++] = current;
  }
  pfree(extents);

  /* One surface needs no collection wrapper */
  if (nmerged == 1)
  {
    LWGEOM *result = merged[0];
    pfree(merged);
    return result;
  }
  /* The merge of two surfaces can answer several, where their boundaries meet
   * without their interiors overlapping along part of them, so a member may
   * itself be a collection of surfaces. The collection lists the surfaces
   * every member holds, as #buffer_outer_without_filled_holes() builds one */
  LWCOLLECTION *result = lwcollection_construct_empty(MULTISURFACETYPE, srid,
    0, 0);
  for (uint32_t k = 0; k < nmerged; k++)
  {
    uint8_t type = merged[k]->type;
    if (type == MULTISURFACETYPE || type == MULTIPOLYGONTYPE)
    {
      const LWCOLLECTION *col = (const LWCOLLECTION *) merged[k];
      for (uint32_t m = 0; m < col->ngeoms; m++)
        lwcollection_add_lwgeom(result, lwgeom_clone_deep(col->geoms[m]));
      lwgeom_free(merged[k]);
    }
    else
      lwcollection_add_lwgeom(result, merged[k]);
  }
  pfree(merged);
  return lwcollection_as_lwgeom(result);
}

/**
 * @brief Return whether the overlay reads a geometry as the surfaces it draws
 * @details The engine arranges boundaries that bound area, so what it reads is
 * a surface or a collection of surfaces and nothing besides: a member of any
 * other kind bounds none
 */
static bool
buffer_is_areal_geometry(const LWGEOM *geom)
{
  assert(geom);
  uint8_t type = geom->type;
  if (type == POLYGONTYPE || type == CURVEPOLYTYPE || type == TRIANGLETYPE)
    return true;
  /* A TIN and a polyhedral surface are collections of faces -- triangles and
   * polygons -- so what they draw is read the same way their multi- siblings
   * are, member by member. ⛔ Only where they are FLAT: both types name a
   * surface in space as readily as a region of the plane, and the faces of a
   * surface in space do not bound one region between them, so a Z one is not
   * a geometry this reads. The multi- siblings carry elevations on a planar
   * region instead, which is why the test is on these two types */
  if ((type == TINTYPE || type == POLYHEDRALSURFACETYPE) &&
      FLAGS_GET_Z(geom->flags))
    return false;
  if (type != MULTIPOLYGONTYPE && type != MULTISURFACETYPE &&
      type != COLLECTIONTYPE && type != TINTYPE &&
      type != POLYHEDRALSURFACETYPE)
    return false;
  const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
  if (coll->ngeoms == 0)
    return false;
  for (uint32_t i = 0; i < coll->ngeoms; i++)
  {
    uint8_t comp = coll->geoms[i]->type;
    if (comp != POLYGONTYPE && comp != CURVEPOLYTYPE && comp != TRIANGLETYPE)
      return false;
  }
  return true;
}

static LWGEOM *buffer_surfaces_from_rings(MeosArray **rings,
  uint32_t nrings, int32_t *owner, int32_t srid);

/**
 * @brief Add to an edge array the edges of a ring, turning in the sense
 * asked
 * @details The ring is read in its own order where it turns that way and in
 * the reverse order otherwise (#ring_area_sign, exact). A point repeating the
 * one before it draws no edge, and a ring enclosing no area draws none
 * @param[in] pa Points of the ring, closed
 * @param[in] ccw True for a ring turning counterclockwise
 * @param[in,out] edges Edges, appended to
 */
static void
buffer_ring_add_edges(const POINTARRAY *pa, bool ccw, MeosArray *edges)
{
  int sign = ring_area_sign(pa);
  if (sign == 0)
    return;
  bool reverse = (sign > 0) != ccw;
  uint32_t n = pa->npoints;
  for (uint32_t i = 0; i + 1 < n; i++)
  {
    uint32_t k = reverse ? n - 1 - i : i;
    uint32_t l = reverse ? k - 1 : k + 1;
    const POINT2D *a = getPoint2d_cp(pa, k);
    const POINT2D *b = getPoint2d_cp(pa, l);
    if (a->x != b->x || a->y != b->y)
      edges_add_segment(edges, a, b);
  }
  return;
}

/**
 * @brief Return the union of surfaces bounded by segments, merged pairwise in
 * exact arrangements of their boundaries
 * @details A point lies in the union where it lies in one of the surfaces at
 * least, which is where the rings of all of them, the shells turning
 * counterclockwise and the holes clockwise, wind around it at least once.
 * The surfaces are merged pairwise, each merge the arrangement of the
 * boundaries of two unions (#arrange_union_surfaces), which decides every
 * crossing, every order along an edge and every stretch two boundaries share
 * exactly, and only the last of them rounds the crossings it writes
 * @param[in] coll Surfaces, on the plane, none carrying an arc
 * @param[in] srid Spatial reference identifier
 * @return The union, or @p NULL where the arrangement leaves the region
 * unanswered
 */
static LWGEOM *
buffer_union_segment_surfaces(const LWCOLLECTION *coll, int32_t srid)
{
  assert(coll);
  MeosArray *edges = meos_array_create(sizeof(Edge));
  uint32_t *soff = palloc(sizeof(uint32_t) * (coll->ngeoms + 1));
  uint32_t nsurf = 0;
  soff[0] = 0;
  for (uint32_t i = 0; i < coll->ngeoms; i++)
  {
    const LWGEOM *g = coll->geoms[i];
    if (lwgeom_is_empty(g))
      continue;
    if (g->type == TRIANGLETYPE)
      buffer_ring_add_edges(((const LWTRIANGLE *) g)->points, true, edges);
    else
    {
      /* A curve polygon carrying no arc is the polygon of its points */
      LWGEOM *straight = (g->type == CURVEPOLYTYPE) ?
        lwgeom_stroke(g, 0) : NULL;
      const LWPOLY *poly = (const LWPOLY *) (straight ? straight : g);
      for (uint32_t r = 0; r < poly->nrings; r++)
        buffer_ring_add_edges(poly->rings[r], r == 0, edges);
      if (straight)
        lwgeom_free(straight);
    }
    soff[++nsurf] = edges->count;
  }
  LWGEOM *result = NULL;
  MeosArray **rings;
  uint32_t nrings;
  int32_t *owner;
  if (edges->count > 0 && arrange_union_surfaces(edges, soff, nsurf, &rings,
        &nrings, &owner) == ARR_ANSWERED)
    result = buffer_surfaces_from_rings(rings, nrings, owner, srid);
  edge_array_destroy(edges);
  pfree(soff);
  return result;
}

/* A disc of a sweep with its place in the sequence, ordered by its centre and
 * radius and then by that place, which puts the first placement of each disc
 * first among its repeats */
typedef struct
{
  double x, y, r;
  int idx;
} SweepDisc;

static int
sweep_disc_cmp(const void *p, const void *q)
{
  const SweepDisc *a = p, *b = q;
  if (a->x != b->x)
    return (a->x < b->x) ? -1 : 1;
  if (a->y != b->y)
    return (a->y < b->y) ? -1 : 1;
  if (a->r != b->r)
    return (a->r < b->r) ? -1 : 1;
  return (a->idx < b->idx) ? -1 : (a->idx > b->idx);
}

/* A pair of distinct discs, by their first placements, the smaller first */
typedef struct
{
  int a, b;
  int idx;
} SweepPair;

static int
sweep_pair_cmp(const void *p, const void *q)
{
  const SweepPair *s = p, *t = q;
  if (s->a != t->a)
    return (s->a < t->a) ? -1 : 1;
  if (s->b != t->b)
    return (s->b < t->b) ? -1 : 1;
  return (s->idx < t->idx) ? -1 : (s->idx > t->idx);
}

/* The start of a piece of linework, ordered by its coordinates as
 * #sweep_pair_cmp orders the pairs */
typedef struct
{
  double x, y;
  uint32_t idx;
} SweepEnd;

static int
sweep_end_cmp(const void *p, const void *q)
{
  const SweepEnd *s = p, *t = q;
  if (s->x != t->x)
    return (s->x < t->x) ? -1 : 1;
  if (s->y != t->y)
    return (s->y < t->y) ? -1 : 1;
  return (s->idx < t->idx) ? -1 : (s->idx > t->idx);
}

/**
 * @brief Return the lines the pieces of linework draw, as #buffer_ring_write
 * writes the pieces of a ring: each chain of pieces, one starting where
 * another ends, one line, as a line or a multiline; @p NULL where there is
 * none
 * @details Any such chaining covers the same points, so a piece is chained
 * on to the first unused piece starting where it ends
 */
static LWGEOM *
buffer_sweep_lines(const MeosArray *lout, int32_t srid)
{
  uint32_t n = lout ? lout->count : 0;
  if (n == 0)
    return NULL;
  const ArrangePiece *e = (const ArrangePiece *) lout->elems;
  SweepEnd *starts = palloc(sizeof(SweepEnd) * n);
  for (uint32_t i = 0; i < n; i++)
    starts[i] = (SweepEnd) {e[i].x1, e[i].y1, i};
  qsort(starts, n, sizeof(SweepEnd), sweep_end_cmp);
  bool *used = palloc0(sizeof(bool) * n);
  LWGEOM **geoms = palloc(sizeof(LWGEOM *) * n);
  POINT4D *chain = palloc(sizeof(POINT4D) * (n + 1));
  uint32_t ngeoms = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    if (used[i])
      continue;
    uint32_t np = 0;
    chain[np++] = (POINT4D) {e[i].x1, e[i].y1, 0.0, 0.0};
    chain[np++] = (POINT4D) {e[i].x2, e[i].y2, 0.0, 0.0};
    used[i] = true;
    for (;;)
    {
      /* The first unused piece starting where the chain ends */
      SweepEnd key = {chain[np - 1].x, chain[np - 1].y, 0};
      uint32_t lo = 0, hi = n;
      while (lo < hi)
      {
        uint32_t mid = (lo + hi) / 2;
        if (sweep_end_cmp(&starts[mid], &key) < 0)
          lo = mid + 1;
        else
          hi = mid;
      }
      uint32_t j = UINT32_MAX;
      for (uint32_t k = lo; k < n && starts[k].x == key.x &&
          starts[k].y == key.y && j == UINT32_MAX; k++)
        if (! used[starts[k].idx])
          j = starts[k].idx;
      if (j == UINT32_MAX)
        break;
      used[j] = true;
      chain[np++] = (POINT4D) {e[j].x2, e[j].y2, 0.0, 0.0};
    }
    POINTARRAY *pa = ptarray_construct_empty(LW_FALSE, LW_FALSE, np);
    for (uint32_t k = 0; k < np; k++)
      ptarray_append_point(pa, &chain[k], LW_TRUE);
    geoms[ngeoms++] = lwline_as_lwgeom(lwline_construct(srid, NULL, pa));
  }
  pfree(starts); pfree(used); pfree(chain);
  if (ngeoms == 1)
  {
    LWGEOM *line = geoms[0];
    pfree(geoms);
    return line;
  }
  return lwcollection_as_lwgeom(lwcollection_construct(MULTILINETYPE, srid,
    NULL, ngeoms, geoms));
}

/**
 * @brief Return the set of points a sweep covers from its surfaces, as
 * #buffer_surfaces_from_rings answers them, its linework and its points: the
 * one kind there is, else the collection of them; @p NULL where there is
 * nothing
 * @param[in] region The surfaces, owned by the answer @nullable
 * @param[in] lout The pieces of linework no surface covers @nullable
 * @param[in] pts,pkeep,npts The points, and whether each is kept
 * @param[in] srid Spatial reference identifier
 */
static LWGEOM *
buffer_sweep_assemble(LWGEOM *region, const MeosArray *lout,
  const POINT2D *pts, const bool *pkeep, uint32_t npts, int32_t srid)
{
  LWGEOM *parts[3];
  uint32_t nparts = 0;
  if (region)
    parts[nparts++] = region;
  LWGEOM *lines = buffer_sweep_lines(lout, srid);
  if (lines)
    parts[nparts++] = lines;
  uint32_t nkept = 0;
  for (uint32_t k = 0; k < npts; k++)
    nkept += pkeep[k];
  if (nkept > 0)
  {
    LWGEOM **pg = palloc(sizeof(LWGEOM *) * nkept);
    uint32_t m = 0;
    for (uint32_t k = 0; k < npts; k++)
      if (pkeep[k])
        pg[m++] = lwpoint_as_lwgeom(lwpoint_make2d(srid, pts[k].x,
          pts[k].y));
    if (nkept == 1)
    {
      parts[nparts++] = pg[0];
      pfree(pg);
    }
    else
      parts[nparts++] = lwcollection_as_lwgeom(lwcollection_construct(
        MULTIPOINTTYPE, srid, NULL, nkept, pg));
  }
  if (nparts == 0)
    return NULL;
  if (nparts == 1)
    return parts[0];
  LWGEOM **geoms = palloc(sizeof(LWGEOM *) * nparts);
  memcpy(geoms, parts, sizeof(LWGEOM *) * nparts);
  return lwcollection_as_lwgeom(lwcollection_construct(COLLECTIONTYPE, srid,
    NULL, nparts, geoms));
}

/**
 * @brief Return the region a sequence of discs sweeps, as the union of the
 * discs and of the convex hull of each linked pair, merged pairwise in exact
 * arrangements of their boundaries
 * @details The hull of two discs is both discs and the quadrilateral of the
 * points where their common outer tangents touch them, which exists where
 * neither disc lies within the other, |C2 - C1|^2 > (r1 - r2)^2, decided
 * exactly; otherwise it is the larger disc. Each disc is a whole circle given
 * by its centre and radius (#edges_add_circle) and each quadrilateral four
 * segments between tangent points (#edges_add_tangent_segment), so every
 * crossing, order and touching is decided in the towers of square roots
 * their points lie in, and only the vertices written are rounded, each once.
 * A disc placed again, and the hull of a pair met again in either order, as
 * where a sweep retraces its path, is read once. The union is merged as
 * #buffer_union_segment_surfaces merges surfaces bounded by segments
 * (#arrange_union_surfaces), the surfaces in the order of the sequence
 * @param[in] centres,radii The discs, in the order of the sequence
 * @param[in] link For every disc but the last, whether the sweep moves from
 * it to the next, or NULL where it never does @nullable
 * @param[in] count Number of discs
 * @param[in] srid Spatial reference identifier
 * @return The set of points swept: the surfaces, the linework of the moves
 * between two centres and the centres placed alone that no surface covers,
 * the one kind there is or the collection of them (#buffer_sweep_assemble);
 * @p NULL where a radius is negative or not finite, or where the
 * arrangement leaves the region unanswered -- a caller that has another way
 * to answer may take it
 */
LWGEOM *
meos_disc_sweep_union(const POINT2D *centres, const double *radii,
  const bool *link, int count, int32_t srid)
{
  assert(centres); assert(radii); assert(count > 0);
  for (int i = 0; i < count; i++)
    if (! (radii[i] >= 0.0) || ! isfinite(radii[i]) ||
        ! isfinite(centres[i].x) || ! isfinite(centres[i].y))
      return NULL;
  /* The first placement of every disc */
  SweepDisc *sd = palloc(sizeof(SweepDisc) * count);
  for (int i = 0; i < count; i++)
    sd[i] = (SweepDisc) {centres[i].x, centres[i].y, radii[i], i};
  qsort(sd, count, sizeof(SweepDisc), sweep_disc_cmp);
  int *first = palloc(sizeof(int) * count);
  for (int k = 0; k < count; k++)
    first[sd[k].idx] = (k > 0 && sd[k].x == sd[k - 1].x &&
      sd[k].y == sd[k - 1].y && sd[k].r == sd[k - 1].r) ?
      first[sd[k - 1].idx] : sd[k].idx;
  pfree(sd);
  /* The first link of every pair of distinct discs, in either order */
  SweepPair *sp = palloc(sizeof(SweepPair) * count);
  int npairs = 0;
  for (int i = 0; link && i + 1 < count; i++)
  {
    int a = first[i], b = first[i + 1];
    if (link[i] && a != b)
      sp[npairs++] = (SweepPair) {Min(a, b), Max(a, b), i};
  }
  qsort(sp, npairs, sizeof(SweepPair), sweep_pair_cmp);
  bool *hull = palloc0(sizeof(bool) * count);
  for (int k = 0; k < npairs; k++)
    if (k == 0 || sp[k].a != sp[k - 1].a || sp[k].b != sp[k - 1].b)
      hull[sp[k].idx] = true;
  pfree(sp);

  /* The surfaces, in the order of the sequence: a disc at its first
   * placement, then the hull of the move from it */
  MeosArray *edges = meos_array_create(sizeof(Edge));
  TangentPoint *tps = palloc(sizeof(TangentPoint) * 4 * Max(count, 1));
  uint32_t *soff = palloc(sizeof(uint32_t) * (2 * count + 1));
  uint32_t nsurf = 0;
  int ntp = 0;
  soff[0] = 0;
  /* A disc of radius zero is its centre: it bounds no surface, and is
   * covered where the hull of a move from or to it holds it, or the segment
   * a move between two centres sweeps */
  bool *covered = palloc0(sizeof(bool) * count);
  MeosArray *lines = meos_array_create(sizeof(Edge));
  for (int i = 0; i < count; i++)
  {
    if (first[i] == i && radii[i] > 0.0)
    {
      edges_add_circle(edges, centres[i].x, centres[i].y, radii[i], true,
        NULL);
      soff[++nsurf] = edges->count;
    }
    if (i + 1 == count || ! hull[i])
      continue;
    const POINT2D *c1 = &centres[i], *c2 = &centres[i + 1];
    double r1 = radii[i], r2 = radii[i + 1];
    /* A move between two centres sweeps the segment joining them */
    if (r1 == 0.0 && r2 == 0.0)
    {
      edges_add_segment(lines, c1, c2);
      covered[first[i]] = covered[first[i + 1]] = true;
      continue;
    }
    /* |C2 - C1|^2 - (r1 - r2)^2, exactly: no quadrilateral where it is not
     * positive, the hull the larger disc */
    double t[3][2] = {{c2->x, -c1->x}, {c2->y, -c1->y}, {r1, -r2}};
    ExactSum sums[3];
    for (int k = 0; k < 3; k++)
      exact_sum_set(&sums[k], t[k], 2);
    PolyTerm terms[3] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}},
      {-1.0, 2, {2, 2}}};
    covered[first[i]] = covered[first[i]] || r1 == 0.0;
    covered[first[i + 1]] = covered[first[i + 1]] || r2 == 0.0;
    if (polynomial_sign_exact(sums, terms, 3) <= 0)
      continue;
    TangentPoint base = {c1->x, c1->y, r1, c2->x, c2->y, r2, 1, 0, 0,
      NULL, NULL};
    TangentPoint *t1a = &tps[ntp++], *t2a = &tps[ntp++],
      *t2b = &tps[ntp++], *t1b = &tps[ntp++];
    *t1a = base; t1a->side = 1; t1a->k = 0;
    *t2a = base; t2a->side = 1; t2a->k = 1;
    *t2b = base; t2b->side = -1; t2b->k = 1;
    *t1b = base; t1b->side = -1; t1b->k = 0;
    /* Counterclockwise: along the right tangent, across the second circle,
     * back along the left tangent, across the first; where a radius is
     * zero both tangents touch its circle at its centre, the hull is the
     * triangle of that point and the other circle's tangent points, and the
     * chord across it is no segment */
    edges_add_tangent_segment(edges, t1b, t2b, NULL);
    if (r2 > 0.0)
      edges_add_tangent_segment(edges, t2b, t2a, NULL);
    edges_add_tangent_segment(edges, t2a, t1a, NULL);
    if (r1 > 0.0)
      edges_add_tangent_segment(edges, t1a, t1b, NULL);
    soff[++nsurf] = edges->count;
  }
  /* A centre no move sweeps along is a point */
  POINT2D *pts = palloc(sizeof(POINT2D) * count);
  uint32_t npts = 0;
  for (int i = 0; i < count; i++)
    if (first[i] == i && radii[i] == 0.0 && ! covered[i])
      pts[npts++] = centres[i];
  pfree(first); pfree(hull); pfree(covered);
  bool *pkeep = palloc(sizeof(bool) * Max(npts, 1u));
  for (uint32_t k = 0; k < npts; k++)
    pkeep[k] = true;
  /* The surfaces, the pieces of the linework no surface covers, and the
   * points off both, the region a sweep covers as a set of points */
  LWGEOM *region = NULL;
  MeosArray *lout = NULL;
  bool ok = true;
  if (nsurf > 0 || lines->count > 0)
  {
    MeosArray **rings;
    uint32_t nrings;
    int32_t *owner;
    ok = arrange_union_surfaces_lines(edges, soff, nsurf,
      (const Edge *) lines->elems, lines->count, pts, npts, &rings, &nrings,
      &owner, lines->count ? &lout : NULL, pkeep) == ARR_ANSWERED;
    if (ok && nrings > 0)
    {
      region = buffer_surfaces_from_rings(rings, nrings, owner, srid);
      ok = (region != NULL);
    }
    else if (ok)
    {
      arrange_rings_free(rings, nrings);
      if (owner)
        pfree(owner);
    }
  }
  LWGEOM *result = ok ?
    buffer_sweep_assemble(region, lout, pts, pkeep, npts, srid) : NULL;
  if (! ok && region)
    lwgeom_free(region);
  if (lout)
    meos_array_destroy(lout);
  edge_array_destroy(edges);
  edge_array_destroy(lines);
  pfree(soff); pfree(tps); pfree(pts); pfree(pkeep);
  return result;
}

/**
 * @brief Return a Boolean operation on areas, read off one exact arrangement
 * of their boundaries
 * @details Every surface raises the winding number by one where it lies, those
 * of the second operand of a difference lowering it instead, and the answer
 * is where it is at least one, starting beyond every surface from -1 for an
 * intersection (#arrange_weighted_surfaces). The arrangement decides every
 * crossing, every order along an edge and every nesting exactly, and only
 * the vertices of the answer are rounded, each once
 * @param[in] geom1 Areal geometry, its surfaces disjoint in their interiors
 * unless the operation is a union
 * @param[in] geom2 Areal geometry, its surfaces disjoint in their interiors,
 * or @p NULL for the union of the surfaces of the first @nullable
 * @param[in] oper Operation
 * @param[in] srid Spatial reference identifier
 * @param[out] result The region, or @p NULL for one holding no area
 * @return False where the arrangement leaves the operation unanswered
 */
static bool
buffer_areal_arranged(const LWGEOM *geom1, const LWGEOM *geom2, ClipOper oper,
  int32_t srid, LWGEOM **result)
{
  assert(geom1); assert(geom2 || oper == CL_UNION); assert(result);
  *result = NULL;
  MeosArray *edges = meos_array_create(sizeof(Edge));
  MeosArray *weights = meos_array_create(sizeof(int32_t));
  int32_t members = 0;
  bool answered = false;
  if (areal_add_weighted_edges(geom1, 1, true, NULL, edges, weights,
        &members) &&
      (! geom2 || areal_add_weighted_edges(geom2,
        (oper == CL_DIFFERENCE) ? -1 : 1, true, NULL, edges, weights,
        &members)))
  {
    MeosArray **rings;
    uint32_t nrings;
    int32_t *owner;
    if (arrange_weighted_surfaces(edges, (const int32_t *) weights->elems,
          (oper == CL_INTERSECTION) ? -1 : 0, &rings, &nrings,
          &owner) == ARR_ANSWERED)
    {
      if (nrings > 0)
      {
        *result = buffer_surfaces_from_rings(rings, nrings, owner, srid);
        answered = (*result != NULL);
      }
      else
      {
        arrange_rings_free(rings, nrings);
        pfree(owner);
        answered = true;
      }
    }
  }
  edge_array_destroy(edges);
  meos_array_destroy(weights);
  return answered;
}

static LWGEOM *buffer_arcless_as_polygons(LWGEOM *geom);

/**
 * @brief Return the union of the areal components of a geometry
 * @details The components are dissolved into the surfaces they cover: a pair
 * whose interiors meet becomes one surface, and a pair that only touches stays
 * apart, which is what a multisurface asks of its components. The answer
 * covers the same region the geometry does, read as the fewest surfaces it
 * takes. It is the dissolve the buffer of a geometry of several components
 * already performs, answered for a geometry a caller brings
 * @param[in] geom Geometry
 * @return The union, on the plane, or @p NULL when the geometry carries
 * something that is not a surface, or when the arrangement of the boundaries
 * leaves the union unanswered -- a caller that has another way to answer may
 * take it
 */
LWGEOM *
meos_areal_union(const LWGEOM *geom)
{
  assert(geom);
  if (lwgeom_is_empty(geom))
    return NULL;

  /* A point or a line has no area to dissolve, and a geometry carrying one is
   * not what this answers */
  if (! buffer_is_areal_geometry(geom))
    return NULL;

  /* The dissolve is a figure of the plane: every face is rebuilt from the
   * arrangement and carries no ordinate, while one surface returned whole
   * would carry the ones it came with. A geometry carrying Z or M is therefore
   * dissolved as its projection, as #geom_unary_union() reads it, and a caller
   * holding the ordinates reads them back onto the answer, see
   * #meos_lift_ordinates() */
  if (FLAGS_GET_Z(geom->flags) || FLAGS_GET_M(geom->flags))
  {
    LWGEOM *plane = lwgeom_force_2d(geom);
    LWGEOM *result = meos_areal_union(plane);
    lwgeom_free(plane);
    return result;
  }

  /* One surface is its own union */
  uint8_t type = geom->type;
  if (type == POLYGONTYPE || type == CURVEPOLYTYPE || type == TRIANGLETYPE)
    return lwgeom_clone_deep(geom);

  const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
  if (coll->ngeoms == 1)
    return lwgeom_clone_deep(coll->geoms[0]);

  /* Surfaces bounded by segments are dissolved exactly, merged pairwise in
   * arrangements of their boundaries, those holding arcs in one arrangement.
   * A union the arrangement leaves unanswered is left to the caller */
  bool arc = false;
  for (uint32_t i = 0; i < coll->ngeoms && ! arc; i++)
    arc = lwgeom_has_arc(coll->geoms[i]);
  LWGEOM *result;
  if (arc)
    (void) buffer_areal_arranged(geom, NULL, CL_UNION, lwgeom_get_srid(geom),
      &result);
  else
    result = buffer_union_segment_surfaces(coll, lwgeom_get_srid(geom));
  if (! result)
    return NULL;

  /* The boundary is welded out of pieces, so a surface comes back as a curve
   * polygon even where every piece of it is a segment. A caller that gave
   * polygons is answered with polygons: the conversion reads the pieces of a
   * ring that carries no arc into one point array and loses nothing */
  if (! lwgeom_has_arc(result))
  {
    LWGEOM *taken = buffer_arcless_as_polygons(result);
    if (taken)
      return taken;
    LWGEOM *straight = lwgeom_stroke(result, 0);
    if (straight)
    {
      lwgeom_free(result);
      result = straight;
    }
  }
  return result;
}

/**
 * @brief Return a geometry as the surfaces its parts COVER, or NULL where it
 * is one surface already
 * @details A geometry of several parts can carry an edge two of them SHARE,
 * and such an edge bounds nothing: it is interior to the region the parts
 * cover together, as the diagonal two triangles of a TIN meet along is to the
 * square they cover. What two areas sharing none meet at is read off their
 * boundaries (#buffer_areal_overlay), of which that edge is no part, and the
 * arrangement of an intersection or a difference reads the surfaces of one
 * operand disjoint in their interiors (#buffer_areal_arranged). The parts are
 * therefore dissolved first, by #meos_areal_union
 * @param[in] geom Areal geometry
 * @param[out] dissolved The dissolved geometry, owned by the caller, or NULL
 * where the geometry is a single surface and carries no shared edge
 * @return False where the parts do not dissolve, which is a geometry this
 * does not answer
 */
static bool
buffer_areal_dissolve(const LWGEOM *geom, LWGEOM **dissolved)
{
  assert(geom); assert(dissolved);
  *dissolved = NULL;
  uint8_t type = geom->type;
  /* One surface shares an edge with nothing */
  if (type == POLYGONTYPE || type == CURVEPOLYTYPE || type == TRIANGLETYPE)
    return true;
  /* Parts shown to meet nowhere but at vertices they share, with their
   * interiors apart there and everywhere else, are what a valid multipolygon
   * is: their union bounds exactly what they bound, and is the geometry
   * itself. The showing reads the pairs of parts whose extents meet, whose
   * boundaries the union below arranges whole, so it is given whatever work it
   * needs */
  if (relate_members_apart_within(geom, INT64_MAX))
    return true;
  *dissolved = meos_areal_union(geom);
  return *dissolved != NULL;
}

/* A ring of straight members as one point array: the points
 * lwcompound_linearize joins, its repeated points removed as it removes them,
 * the array of a single member taken rather than copied; NULL where a member
 * is not a line */
static POINTARRAY *
buffer_ring_points_take(LWGEOM *ring)
{
  if (ring->type == LINETYPE)
  {
    /* A line ring is copied as it is (lwcurvepoly_linearize) */
    LWLINE *line = (LWLINE *) ring;
    POINTARRAY *pa = line->points;
    line->points = NULL;
    return pa;
  }
  if (ring->type != COMPOUNDTYPE)
    return NULL;
  LWCOMPOUND *comp = (LWCOMPOUND *) ring;
  for (uint32_t i = 0; i < comp->ngeoms; i++)
    if (comp->geoms[i]->type != LINETYPE)
      return NULL;
  POINTARRAY *pa;
  if (comp->ngeoms == 1)
  {
    LWLINE *line = (LWLINE *) comp->geoms[0];
    pa = line->points;
    line->points = NULL;
  }
  else
  {
    pa = ptarray_construct_empty(FLAGS_GET_Z(comp->flags),
      FLAGS_GET_M(comp->flags), 64);
    for (uint32_t i = 0; i < comp->ngeoms; i++)
    {
      const POINTARRAY *member = ((const LWLINE *) comp->geoms[i])->points;
      for (uint32_t j = 0; j < member->npoints; j++)
      {
        POINT4D p;
        getPoint4d_p(member, j, &p);
        ptarray_append_point(pa, &p, LW_TRUE);
      }
    }
  }
  ptarray_remove_repeated_points_in_place(pa, 0.0, 2);
  return pa;
}

/* Whether every ring of a curve polygon is a line or a compound of lines */
static bool
buffer_curvepoly_straight(const LWCURVEPOLY *cp)
{
  for (uint32_t i = 0; i < cp->nrings; i++)
  {
    const LWGEOM *ring = cp->rings[i];
    if (ring->type == COMPOUNDTYPE)
    {
      const LWCOMPOUND *comp = (const LWCOMPOUND *) ring;
      for (uint32_t j = 0; j < comp->ngeoms; j++)
        if (comp->geoms[j]->type != LINETYPE)
          return false;
    }
    else if (ring->type != LINETYPE)
      return false;
  }
  return true;
}

/* A curve polygon of straight rings as a polygon, its rings' arrays taken */
static LWPOLY *
buffer_curvepoly_take(LWCURVEPOLY *cp)
{
  POINTARRAY **rings = lwalloc(sizeof(POINTARRAY *) * Max(cp->nrings, 1u));
  for (uint32_t i = 0; i < cp->nrings; i++)
    rings[i] = buffer_ring_points_take(cp->rings[i]);
  return lwpoly_construct(cp->srid, NULL, cp->nrings, rings);
}

/**
 * @brief Return an answer that carries no arc as the polygons it draws, or
 * NULL where it is not a surface this reads
 * @details The answer is #lwgeom_stroke of the curve welded out of the pieces
 * of the boundary, built from the same points: a curve polygon becomes a
 * polygon and a multi surface a multipolygon, every ring the points
 * lwcompound_linearize joins with its repeated points removed. The point
 * arrays of the curve are moved rather than copied, which #lwgeom_stroke does
 * twice per ring, and the curve is freed. Another type is left to
 * #lwgeom_stroke
 * @param[in] geom Answer carrying no arc, freed where a polygon is returned
 */
static LWGEOM *
buffer_arcless_as_polygons(LWGEOM *geom)
{
  if (geom->type == CURVEPOLYTYPE)
  {
    if (! buffer_curvepoly_straight((const LWCURVEPOLY *) geom))
      return NULL;
    LWPOLY *poly = buffer_curvepoly_take((LWCURVEPOLY *) geom);
    lwgeom_free(geom);
    return lwpoly_as_lwgeom(poly);
  }
  if (geom->type != MULTISURFACETYPE)
    return NULL;
  LWCOLLECTION *ms = (LWCOLLECTION *) geom;
  /* Every member is read before any array is taken, so a member this does
   * not read leaves the whole answer to #lwgeom_stroke */
  for (uint32_t i = 0; i < ms->ngeoms; i++)
  {
    const LWGEOM *g = ms->geoms[i];
    if (g->type != POLYGONTYPE && (g->type != CURVEPOLYTYPE ||
        ! buffer_curvepoly_straight((const LWCURVEPOLY *) g)))
      return NULL;
  }
  LWGEOM **polys = lwalloc(sizeof(LWGEOM *) * Max(ms->ngeoms, 1u));
  for (uint32_t i = 0; i < ms->ngeoms; i++)
  {
    LWGEOM *g = ms->geoms[i];
    if (g->type == POLYGONTYPE)
    {
      /* A polygon member is copied as it is (lwmsurface_linearize) */
      LWPOLY *p = (LWPOLY *) g;
      POINTARRAY **rings = lwalloc(sizeof(POINTARRAY *) *
        Max(p->nrings, 1u));
      for (uint32_t r = 0; r < p->nrings; r++)
      {
        rings[r] = p->rings[r];
        p->rings[r] = NULL;
      }
      polys[i] = lwpoly_as_lwgeom(lwpoly_construct(ms->srid, NULL,
        p->nrings, rings));
      p->nrings = 0;
    }
    else
      polys[i] = lwpoly_as_lwgeom(buffer_curvepoly_take((LWCURVEPOLY *) g));
  }
  LWGEOM *result = lwcollection_as_lwgeom(lwcollection_construct(
    MULTIPOLYGONTYPE, ms->srid, NULL, ms->ngeoms, polys));
  lwgeom_free(geom);
  return result;
}

/**
 * @brief Answer a Boolean operation on two areal geometries
 * @details The operands are read as the surfaces they draw and the answer is
 * built from their two boundaries, so an operand bounded by circular arcs is
 * answered on those circles. An operand carrying anything that is not a
 * surface is not one this reads
 * @param[in] geom1,geom2 Geometries
 * @param[in] oper Operation
 * @return The overlay, an EMPTY geometry where the operation covers nothing,
 * the point set an intersection meets at where the two share no area, or
 * @p NULL for a pair this does not answer -- a caller that has another way to
 * answer may take it
 */
static LWGEOM *
buffer_areal_operation(const LWGEOM *geom1, const LWGEOM *geom2,
  ClipOper oper)
{
  assert(geom1); assert(geom2);
  int32_t srid = lwgeom_get_srid(geom1);
  /* What an empty operand answers is the set identity of the operation:
   * nothing meets an empty region, and an empty region takes nothing from a
   * subject while leaving nothing of one */
  bool empty1 = lwgeom_is_empty(geom1);
  bool empty2 = lwgeom_is_empty(geom2);
  if (empty1 || empty2)
  {
    if (oper == CL_DIFFERENCE && ! empty1)
      return lwgeom_clone_deep(geom1);
    return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  }
  if (! buffer_is_areal_geometry(geom1) || ! buffer_is_areal_geometry(geom2))
    return NULL;

  /* The parts of each operand are dissolved into the surfaces they cover,
   * since the arrangement counts the surfaces over a point and reads those of
   * one operand disjoint in their interiors (#buffer_areal_arranged) */
  LWGEOM *dis1 = NULL, *dis2 = NULL;
  if (! buffer_areal_dissolve(geom1, &dis1) ||
      ! buffer_areal_dissolve(geom2, &dis2))
  {
    if (dis1) lwgeom_free(dis1);
    if (dis2) lwgeom_free(dis2);
    return NULL;
  }
  const LWGEOM *op1 = dis1 ? dis1 : geom1;
  const LWGEOM *op2 = dis2 ? dis2 : geom2;

  /* The operation is read off one exact arrangement. Where an intersection
   * holds no area, the points and the curves the two meet at are its answer,
   * and a surface told within a tolerance is none */
  LWGEOM *result;
  if (buffer_areal_arranged(op1, op2, oper, srid, &result) && ! result)
  {
    bool touching;
    result = (oper == CL_INTERSECTION) ?
      buffer_areal_overlay(op1, op2, oper, &touching) :
      lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
    if (result && ! lwgeom_is_empty(result) &&
        buffer_is_areal_geometry(result))
    {
      lwgeom_free(result);
      result = NULL;
    }
  }
  if (dis1) lwgeom_free(dis1);
  if (dis2) lwgeom_free(dis2);
  if (! result)
    return NULL;

  /* The boundary is welded out of pieces, so a surface comes back as a curve
   * polygon even where every piece of it is a segment. A pair of operands
   * carrying no arc is answered with polygons: the conversion reads the pieces
   * of a ring that carries no arc into one point array and loses nothing */
  if (! lwgeom_has_arc(result))
  {
    LWGEOM *taken = buffer_arcless_as_polygons(result);
    if (taken)
      return taken;
    LWGEOM *straight = lwgeom_stroke(result, 0);
    if (straight)
    {
      lwgeom_free(result);
      result = straight;
    }
  }
  return result;
}

/**
 * @brief Return the intersection of two areal geometries
 * @details See #buffer_areal_operation()
 * @param[in] geom1,geom2 Geometries
 * @return The region both cover; what they meet along where they share no area
 * -- a point set where they meet at isolated points, a curve where they meet
 * along a stretch of boundary; an EMPTY geometry where they share nothing; or
 * @p NULL for a pair this does not answer
 */
LWGEOM *
meos_areal_intersection(const LWGEOM *geom1, const LWGEOM *geom2)
{
  assert(geom1); assert(geom2);
  return buffer_areal_operation(geom1, geom2, CL_INTERSECTION);
}

/**
 * @brief Return the difference of two areal geometries
 * @details See #buffer_areal_operation()
 * @param[in] geom1,geom2 Geometries
 * @return The region the first covers and the second does not, an EMPTY
 * geometry where the second covers all of the first, or @p NULL for a pair
 * this does not answer
 */
LWGEOM *
meos_areal_difference(const LWGEOM *geom1, const LWGEOM *geom2)
{
  assert(geom1); assert(geom2);
  return buffer_areal_operation(geom1, geom2, CL_DIFFERENCE);
}

/*****************************************************************************
 * Buffer - POINT
 *****************************************************************************/

/**
 * @brief Construct a circle buffer around a POINT
 */
static LWGEOM *
meos_buffer_point(const LWPOINT *point, double radius)
{
  assert(point); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid((const LWGEOM *) point);
  const POINT2D *pt = getPoint2d_cp(point->point, 0);
  return lwcircle_make(pt->x, pt->y, radius, srid);
}

/*****************************************************************************
 * Buffer - MULTIPOINT
 *****************************************************************************/

/**
 * @brief Buffer a MULTIPOINT
 * @details Every point gives the disc of the buffer distance around it, and
 * two discs merge whenever their points lie closer than twice that distance.
 */
static LWGEOM *
meos_buffer_mpoint(const LWMPOINT *mpoint, double radius)
{
  assert(mpoint); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid((const LWGEOM *) mpoint);
  uint32_t ngeoms = mpoint->ngeoms;
  if (ngeoms == 0)
    return lwcollection_as_lwgeom(lwcollection_construct_empty(
      MULTISURFACETYPE, srid, 0, 0));

  LWGEOM **buffers = palloc(sizeof(LWGEOM *) * ngeoms);
  uint32_t count = 0;
  for (uint32_t i = 0; i < ngeoms; i++)
  {
    const LWGEOM *component = (const LWGEOM *) mpoint->geoms[i];
    if (! component || lwgeom_is_empty(component) ||
        component->type != POINTTYPE)
      continue;
    LWGEOM *buffer = meos_buffer_point((const LWPOINT *) component, radius);
    if (buffer)
      buffers[count++] = buffer;
  }
  if (count == 0)
  {
    pfree(buffers);
    return lwcollection_as_lwgeom(lwcollection_construct_empty(
      MULTISURFACETYPE, srid, 0, 0));
  }

  /* Dissolve the discs that overlap */
  LWGEOM *result = buffer_union_components(buffers, count, srid);
  pfree(buffers);
  return result;
}

/*****************************************************************************
 * Buffer - LINESTRING
 *****************************************************************************/

/**
 * @brief Construct a curved buffer around a LINESTRING by offsetting it
 * @details The boundary consists of LINESTRING and CIRCULARSTRING components.
 * Supported:
 *   - round joins
 *   - mitre joins
 *   - bevel joins
 *   - round caps
 *   - flat caps
 *   - square caps
 * @return The buffer, or @p NULL when the offset of the line crosses itself,
 * which leaves a ring bounding no surface. #meos_buffer_line answers that case
 * by cutting the line where it crosses itself.
 */
static LWGEOM *
meos_buffer_line_offset(const LWLINE *line, double radius,
  JoinStyle join_style, EndCapStyle cap_style, double mitre_limit)
{
  assert(line); assert(radius > 0.0);
  const int32_t srid = lwgeom_get_srid((const LWGEOM *) line);
  if (! line->points || line->points->npoints < 2)
  {
    LWPOLY *empty = lwpoly_construct_empty(srid, 0, 0);
    return lwpoly_as_lwgeom(empty);
  }
  uint32_t npoints = line->points->npoints;
  POINT2D *points = palloc(sizeof(POINT2D) * npoints);
  for (uint32_t i = 0; i < npoints; i++)
    points[i] = *getPoint2d_cp(line->points, i);

  /* Remove duplicate consecutive points */
  uint32_t nvalid = 0;
  for (uint32_t i = 0; i < npoints; i++)
  {
    if (nvalid == 0 ||
        hypot(points[i].x - points[nvalid - 1].x,
              points[i].y - points[nvalid - 1].y) >  MEOS_GEOM_TOLERANCE)
    {
      points[nvalid++] = points[i];
    }
  }
  if (nvalid < 2)
  {
    LWGEOM *result = lwcircle_make(points[0].x, points[0].y, radius, srid);
    pfree(points);
    return result;
  }
  npoints = nvalid;

  /* A closed line has no end to cap: its buffer is the band of twice the
   * distance centred on it, whose two boundaries are the line offset to either
   * side. The outer one bounds the surface and the inner one is its hole,
   * which the line encloses only while it stays wider than the distance. */
  if (npoints >= 4 && buffer_nodes_equal(points[0].x, points[0].y,
        points[npoints - 1].x, points[npoints - 1].y))
  {
    POINTARRAY *ring = ptarray_construct_empty(LW_FALSE, LW_FALSE, npoints);
    for (uint32_t i = 0; i < npoints; i++)
      buffer_append_point(ring, points[i].x, points[i].y);
    pfree(points);
    bool outward = buffer_ring_outward_left(ring);
    LWCOMPOUND *outer = buffer_ring(ring, radius, outward, join_style,
      mitre_limit, srid);
    if (! outer)
    {
      ptarray_free(ring);
      return NULL;
    }
    LWCURVEPOLY *result = lwcurvepoly_construct_empty(srid, 0, 0);
    buffer_curvepoly_add_ring(result, outer);
    LWCOMPOUND *inner = buffer_ring(ring, radius, ! outward, join_style,
      mitre_limit, srid);
    /* Contracting a ring by more than it encloses carries the contraction
     * through itself, and it comes back out inverted at the distance it
     * overshot by. That curve is nearer the line than the buffer distance, so
     * it bounds nothing and the hole it would stand for is gone rather than
     * uncovered. The point it holds is what says which of the two it is: an
     * interior point of a true hole lies further from the line than the
     * distance, and an interior point of the inverted curve lies nearer */
    bool inverted = false;
    if (inner)
    {
      MeosArray *ledges = geom_extract_edges((const LWGEOM *) line);
      if (buffer_ring_inverted(inner, ledges, radius, srid))
      {
        lwgeom_free(lwcompound_as_lwgeom(inner));
        inner = NULL;
        inverted = true;
      }
      if (ledges)
        edge_array_destroy(ledges);
    }
    if (inner)
      buffer_curvepoly_add_ring(result, inner);
    else if (! inverted && ! geom_ring_is_convex(ring))
    {
      /* The hole is uncovered rather than absent: contracting a ring that is
       * not convex may leave several holes, which the boundary overlay has to
       * name */
      lwgeom_free(lwcurvepoly_as_lwgeom(result));
      ptarray_free(ring);
      return NULL;
    }
    ptarray_free(ring);
    return lwcurvepoly_as_lwgeom(result);
  }

  /* Compute the direction and normal of every segment */
  double *dx = palloc(sizeof(double) * (npoints - 1));
  double *dy = palloc(sizeof(double) * (npoints - 1));
  double *nx = palloc(sizeof(double) * (npoints - 1));
  double *ny = palloc(sizeof(double) * (npoints - 1));
  double *len = palloc(sizeof(double) * (npoints - 1));
  for (uint32_t i = 0; i < npoints - 1; i++)
  {
    dx[i] = points[i + 1].x - points[i].x;
    dy[i] = points[i + 1].y - points[i].y;
    len[i] = hypot(dx[i], dy[i]);
    dx[i] /= len[i];
    dy[i] /= len[i];
    nx[i] = -dy[i];
    ny[i] = dx[i];
  }

  /* Offset points on the left and right side.
   * For vertices the intersection of the two offset lines is used.
   * This is important: simply averaging normals produces incorrect
   * buffer distances at sharp angles. */
  POINT2D *left = palloc(sizeof(POINT2D) * npoints);
  POINT2D *right = palloc(sizeof(POINT2D) * npoints);
  left[0] = buffer_point_offset(points[0].x, points[0].y, nx[0], ny[0],
    radius);
  right[0] = buffer_point_offset(points[0].x, points[0].y, -nx[0], -ny[0],
    radius);
  left[npoints - 1] = buffer_point_offset(points[npoints - 1].x,
    points[npoints - 1].y, nx[npoints - 2], ny[npoints - 2], radius);
  right[npoints - 1] = buffer_point_offset(points[npoints - 1].x,
    points[npoints - 1].y, -nx[npoints - 2], -ny[npoints - 2], radius);

  for (uint32_t i = 1; i < npoints - 1; i++)
  {
    POINT2D p1 = buffer_point_offset(points[i].x, points[i].y,
      nx[i - 1], ny[i - 1], radius);
    POINT2D p2 = buffer_point_offset(points[i].x, points[i].y,
      nx[i], ny[i], radius);
    if (! buffer_line_intersection(p1, dx[i - 1], dy[i - 1], p2, dx[i], dy[i],
      &left[i]))
    {
      /* Parallel segments. Use the second offset point */
      left[i] = p2;
    }

    POINT2D r1 = buffer_point_offset(points[i].x, points[i].y,
      -nx[i - 1], -ny[i - 1], radius);
    POINT2D r2 = buffer_point_offset(points[i].x, points[i].y,
      -nx[i], -ny[i], radius);
    if (! buffer_line_intersection(r1, dx[i - 1], dy[i - 1], r2, dx[i], dy[i],
      &right[i]))
    {
      right[i] = r2;
    }
  }

  /* The offsets of the two segments meeting at a vertex cross at the point
   * their two offset LINES share, and that point bounds the buffer only while
   * it lies on both offset SEGMENTS. It sits the same distance from the vertex
   * along each of them, so one comparison against each length answers it */
#define BUFFER_MITRE_ON_SEGMENTS(mitre, i)                                    \
  (Min(-(((mitre).x - points[i].x) * dx[(i) - 1] +                            \
         ((mitre).y - points[i].y) * dy[(i) - 1]),                            \
        (((mitre).x - points[i].x) * dx[i] +                                  \
         ((mitre).y - points[i].y) * dy[i]))                                  \
     <= Min(len[(i) - 1], len[i]) + MEOS_GEOM_TOLERANCE)

  /* Construct the outer boundary as a compound curve */
  LWCOMPOUND *ring = lwcompound_construct_empty(srid, 0, 0);

  /* Left side. On the outer side of a turn the two offset segments do not
   * meet and the join fills the gap between their endpoints; on the inner
   * side they cross and their intersection is the single shared endpoint. */
  POINT2D cursor = left[0];
  for (uint32_t i = 1; i < npoints - 1; i++)
  {
    /* A left turn leaves the left side concave, so its offset segments cross
     * and the join belongs to the right side, and conversely */
    double turn = buffer_cross(dx[i - 1], dy[i - 1], dx[i], dy[i]);
    if (turn < -MEOS_GEOM_TOLERANCE || ! BUFFER_MITRE_ON_SEGMENTS(left[i], i))
    {
      POINT2D p1 = buffer_point_offset(points[i].x, points[i].y, nx[i - 1],
        ny[i - 1], radius);
      POINT2D p2 = buffer_point_offset(points[i].x, points[i].y, nx[i], ny[i],
        radius);
      buffer_add_segment(ring, srid, cursor, p1);
      buffer_add_join(ring, srid, points[i], p1, p2, radius, join_style,
        mitre_limit, true);
      cursor = p2;
    }
    else
    {
      buffer_add_segment(ring, srid, cursor, left[i]);
      cursor = left[i];
    }
  }
  buffer_add_segment(ring, srid, cursor, left[npoints - 1]);

  /* End cap */
  buffer_add_cap(ring, srid, points[npoints - 1], left[npoints - 1],
    right[npoints - 1], dx[npoints - 2], dy[npoints - 2], radius, cap_style);

  /* Right side, walked backwards, where the outer side of a turn is the
   * other one */
  cursor = right[npoints - 1];
  for (int i = (int) npoints - 2; i > 0; i--)
  {
    double turn = buffer_cross(dx[i - 1], dy[i - 1], dx[i], dy[i]);
    if (turn > MEOS_GEOM_TOLERANCE || ! BUFFER_MITRE_ON_SEGMENTS(right[i], i))
    {
      POINT2D p1 = buffer_point_offset(points[i].x, points[i].y, -nx[i],
        -ny[i], radius);
      POINT2D p2 = buffer_point_offset(points[i].x, points[i].y, -nx[i - 1],
        -ny[i - 1], radius);
      buffer_add_segment(ring, srid, cursor, p1);
      buffer_add_join(ring, srid, points[i], p1, p2, radius, join_style,
        mitre_limit, true);
      cursor = p2;
    }
    else
    {
      buffer_add_segment(ring, srid, cursor, right[i]);
      cursor = right[i];
    }
  }
  buffer_add_segment(ring, srid, cursor, right[0]);

  /* Start cap */
  buffer_add_cap(ring, srid, points[0], right[0], left[0], - dx[0], - dy[0],
    radius, cap_style);

  /* A CURVEPOLYGON can directly contain the compound curve */
  LWCURVEPOLY *curvepoly = lwcurvepoly_construct_empty(srid, 0, 0);
  buffer_curvepoly_add_ring(curvepoly, ring);

  pfree(points); pfree(dx); pfree(dy); pfree(nx); pfree(ny); pfree(len);
  pfree(left); pfree(right);
#undef BUFFER_MITRE_ON_SEGMENTS

  /* The offsets of two segments meeting at a sharp turn cross on the inner
   * side, and the loop they leave is not part of the buffer */
  LWGEOM *result = lwcurvepoly_as_lwgeom(curvepoly);
  return buffer_ring_resolve(result, lwline_as_lwgeom((LWLINE *) line),
    radius, srid);
}

/**
 * @brief Construct a curved buffer around a LINESTRING that crosses itself
 * @details The offset of a line that crosses itself crosses itself too, and
 * the loop it leaves bounds no part of the buffer, so #meos_buffer_line_offset
 * declines the line as a whole. The buffer of a line is the set of points
 * within the distance of it, so the buffer of a union of lines is the union of
 * their buffers. The line is therefore cut where it crosses itself into
 * fragments that do not, each fragment is buffered on its own, and the
 * fragments' buffers are merged.
 *
 * A cut keeps its point in both fragments, so the fragments cover the whole
 * line, but the two round caps that meet at a cut cover the disk around it
 * only where the line runs straight through: where it turns, the caps leave
 * the wedge of the turn uncovered. The disk around a cut point is part of the
 * buffer because the point is on the line, so it is merged in as well, and
 * every cut is covered whatever the turn.
 *
 * The identity holds for round joins and round caps only. A flat or square
 * cap and a mitre or bevel join answer something other than the points within
 * the distance, and what they answer does not distribute over a union: the cut
 * would show up in the result as a notch or a spike. The caller applies this
 * only for the round styles.
 * @param[in] line LINESTRING to buffer, crossing itself
 * @param[in] radius Buffer radius
 * @param[in] join_style Join style
 * @param[in] cap_style End-cap style
 * @param[in] mitre_limit Mitre limit
 * @return The buffer, or @p NULL if the line does not cross itself, if a
 * fragment cannot be buffered, or if the union does not cover the topology
 */
static LWGEOM *
meos_buffer_line_split(const LWLINE *line, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit)
{
  assert(line); assert(radius > 0.0);
  const int32_t srid = lwgeom_get_srid((const LWGEOM *) line);
  if (! line->points || line->points->npoints < 3)
    return NULL;

  /* Collect the vertices, dropping a point that repeats the one before it so
   * that only a genuine crossing is reported as a cut */
  uint32_t npoints = line->points->npoints;
  POINT2D *points = palloc(sizeof(POINT2D) * npoints);
  uint32_t nvalid = 0;
  for (uint32_t i = 0; i < npoints; i++)
  {
    const POINT2D *point = getPoint2d_cp(line->points, i);
    if (nvalid == 0 ||
        hypot(point->x - points[nvalid - 1].x,
              point->y - points[nvalid - 1].y) > MEOS_GEOM_TOLERANCE)
      points[nvalid++] = *point;
  }
  npoints = nvalid;
  if (npoints < 3)
  {
    pfree(points);
    return NULL;
  }

  /* Find the vertices at which the line crosses itself */
  const POINT2D **ptrs = palloc(sizeof(POINT2D *) * npoints);
  for (uint32_t i = 0; i < npoints; i++)
    ptrs[i] = &points[i];
  int nsplits = 0;
  bool *splits = pointarr_find_splits(ptrs, (int) npoints, &nsplits);
  pfree(ptrs);
  if (nsplits == 0)
  {
    pfree(splits); pfree(points);
    return NULL;
  }

  /* One buffer per fragment, plus one disk per cut point */
  LWGEOM **buffers = palloc(sizeof(LWGEOM *) * (2 * (uint32_t) nsplits + 1));
  uint32_t count = 0;
  bool ok = true;
  uint32_t start = 0;
  while (ok && start < npoints - 1)
  {
    uint32_t end = start + 1;
    while (end < npoints - 1 && ! splits[end])
      end++;
    /* The fragment runs from start to end inclusive */
    POINTARRAY *pa = ptarray_construct_empty(0, 0, end - start + 1);
    POINT4D point;
    point.z = 0.0; point.m = 0.0;
    for (uint32_t i = start; i <= end; i++)
    {
      point.x = points[i].x; point.y = points[i].y;
      ptarray_append_point(pa, &point, LW_TRUE);
    }
    LWLINE *fragment = lwline_construct(srid, NULL, pa);
    LWGEOM *buffer = meos_buffer_line_offset(fragment, radius, join_style,
      cap_style, mitre_limit);
    lwline_free(fragment);
    if (! buffer)
      ok = false;
    else
    {
      buffers[count++] = buffer;
      /* The disk around the cut fills the wedge the two caps leave */
      if (end < npoints - 1)
        buffers[count++] = lwcircle_make(points[end].x, points[end].y, radius,
          srid);
    }
    start = end;
  }
  pfree(splits); pfree(points);

  if (! ok)
  {
    for (uint32_t i = 0; i < count; i++)
      lwgeom_free(buffers[i]);
    pfree(buffers);
    return NULL;
  }
  LWGEOM *result = buffer_union_components(buffers, count, srid);
  pfree(buffers);
  return result;
}

/**
 * @brief Construct a curved buffer around a LINESTRING
 * @details The line is offset to either side, and a line that crosses itself,
 * whose offset bounds no surface, is cut into fragments that do not.
 * @param[in] line LINESTRING to buffer
 * @param[in] radius Buffer radius
 * @param[in] join_style Join style
 * @param[in] cap_style End-cap style
 * @param[in] mitre_limit Mitre limit
 * @return The buffer, or @p NULL if it is not covered
 */
static LWGEOM *
meos_buffer_line(const LWLINE *line, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit)
{
  assert(line); assert(radius > 0.0);
  LWGEOM *result = meos_buffer_line_offset(line, radius, join_style, cap_style,
    mitre_limit);
  /* Cutting the line answers the points within the distance of it, which is
   * what the round styles ask for and the other styles do not */
  if (result || join_style != JOIN_ROUND || cap_style != ENDCAP_ROUND)
    return result;
  return meos_buffer_line_split(line, radius, join_style, cap_style,
    mitre_limit);
}

/*****************************************************************************
 * Buffer - MULTILINE
 *****************************************************************************/

/**
 * @brief Buffer a MULTILINESTRING
 * @details Each LINESTRING component is buffered independently.
 * Disjoint component buffers are returned as a MULTISURFACE.
 * Overlapping component buffers are also preserved as a MULTISURFACE
 * at this stage. The subsequent polygon-union layer is responsible for
 * dissolving overlapping components.
 * @param[in] mline MULTILINESTRING to buffer
 * @param[in] radius Buffer radius
 * @param[in] join_style Join style
 * @param[in] cap_style End-cap style
 * @param[in] mitre_limit Mitre limit
 * @return Buffered geometry, or an empty MULTISURFACE
 */
static LWGEOM *
meos_buffer_mline(const LWMLINE *mline, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit)
{
  assert(mline); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid((const LWGEOM *) mline);
  uint32_t ngeoms = mline->ngeoms;
  /* Empty MULTILINESTRING. */
  if (ngeoms == 0)
  {
    LWCOLLECTION *result = lwcollection_construct_empty(MULTISURFACETYPE,
      srid, 0, 0);
    return lwcollection_as_lwgeom(result);
  }

  /* Allocate space for the buffered components */
  LWGEOM **buffers = palloc(sizeof(LWGEOM *) * ngeoms);
  uint32_t count = 0;

  /* Buffer every LINESTRING component independently */
  for (uint32_t i = 0; i < ngeoms; i++)
  {
    const LWGEOM *component = (const LWGEOM *) mline->geoms[i];
    if (! component || lwgeom_is_empty(component))
      continue;
    /* LWMLINE components should be LINESTRINGs */
    if (component->type != LINETYPE)
      continue;

    LWGEOM *buffer = meos_buffer_line((const LWLINE *) component, radius,
      join_style, cap_style, mitre_limit);
    if (! buffer)
    {
      /* A component the buffer does not cover cannot be left out of the
       * answer: what is left is a geometry smaller than the buffer asked
       * for, valid and of the right shape and reported by nothing */
      for (uint32_t j = 0; j < count; j++)
        lwgeom_free(buffers[j]);
      pfree(buffers);
      return NULL;
    }
    buffers[count++] = buffer;
  }

  /* All components were empty */
  if (count == 0)
  {
    pfree(buffers);
    LWCOLLECTION *result = lwcollection_construct_empty(MULTISURFACETYPE,
      srid, 0, 0);
    return lwcollection_as_lwgeom(result);
  }

  /* A single component does not need a MULTISURFACE wrapper. */
  if (count == 1)
  {
    LWGEOM *result = buffers[0];
    pfree(buffers);
    return result;
  }

  /* Dissolve the component buffers that overlap */
  LWGEOM *result = buffer_union_components(buffers, count, srid);
  pfree(buffers);
  return result;
}

/*****************************************************************************
 * Buffer - POLYGON
 *****************************************************************************/

/**
 * @brief Return true if a boundary ring encloses no area
 * @details A ring contracted to exactly the width of the geometry it comes
 * from keeps its shape and its orientation and crosses itself nowhere, so only
 * the area it encloses tells it apart from one that still bounds a surface.
 */
static bool
buffer_ring_encloses_no_area(const LWCOMPOUND *ring, int32_t srid)
{
  assert(ring);
  LWCURVEPOLY *probe = lwcurvepoly_construct_empty(srid, 0, 0);
  lwcurvepoly_add_ring(probe, lwgeom_clone_deep(lwcompound_as_lwgeom(
    (LWCOMPOUND *) ring)));
  MeosArray *pieces = meos_array_create(sizeof(Edge));
  LWGEOM *geom = lwcurvepoly_as_lwgeom(probe);
  bool result = ! buffer_pieces_from_geometry(geom, pieces) ||
    fabs(buffer_ring_signed_area(pieces)) <= MEOS_GEOM_TOLERANCE;
  edge_array_destroy(pieces);
  lwgeom_free(geom);
  return result;
}

/* The turn of a walk of points at @p b, from @p a to @p c, and the sign of
 * the dot product of its two directions (#walk_turn_sign) */
static inline int
buffer_walk_turn(const POINT2D *a, const POINT2D *b, const POINT2D *c,
  int *dot)
{
  const double pa[2] = {a->x, a->y}, pb[2] = {b->x, b->y},
    pc[2] = {c->x, c->y};
  const double *const in[3] = {pa, pb, pb}, *const out[3] = {pb, pb, pc};
  return walk_turn_sign(in, 0, out, 0, dot);
}

/**
 * @brief Add to an edge array the offset curve of a closed ring with round
 * joins on the right of the ring, read in reverse where @p reverse, the
 * curve whose winding number is positive exactly over the ring's buffer on
 * that side
 * @details Every segment of the ring is offset by the radius to the
 * buffered side, the offset of its two ends written once and shared by the
 * pieces meeting there. At a vertex the turn of the ring, the exact sign of
 * the cross product of its input segments (#cross_product_sign), decides the
 * join: where the ring turns away from the buffered side the offsets are
 * joined by the arc about the vertex; where it turns towards it and the two
 * offsets cross within both, which #linesegm_intersect decides on their
 * doubles, both end at that crossing, written once; where they turn towards
 * it without crossing they are joined through the vertex itself, the
 * closing segments of GEOS's offset
 * curve, whose loop winds positively and lies within the buffer; where it
 * runs straight on they are joined by the segment between them, if they are
 * two doubles; and where it turns back on itself by the half circle about
 * the vertex. The pieces are those #edges_add_segment and #edges_add_arc
 * write, so no point is located again: the arrangement of the curve decides
 * every crossing of it. This mirrors #buffer_ring, which writes the offset
 * of a ring as a compound curve
 * @return False where the ring has fewer than three distinct vertices
 */
static bool
buffer_ring_offset_edges(const POINTARRAY *ring, double radius,
  bool reverse, MeosArray *edges)
{
  /* The distinct vertices, the closing one dropped */
  uint32_t m = ring->npoints;
  POINT2D *p = palloc(sizeof(POINT2D) * Max(m, 1u));
  uint32_t n = 0;
  for (uint32_t i = 0; i < m; i++)
  {
    const POINT2D *q = getPoint2d_cp(ring, reverse ? m - 1 - i : i);
    if (n > 0 && p[n - 1].x == q->x && p[n - 1].y == q->y)
      continue;
    p[n++] = *q;
  }
  while (n > 1 && p[n - 1].x == p[0].x && p[n - 1].y == p[0].y)
    n--;
  if (n < 3)
  {
    pfree(p);
    return false;
  }
  /* The room the curve takes at most, in one step: the offset of every
   * segment and two pieces at every vertex */
  edge_array_reserve(edges, 3 * (size_t) n);
  /* The offsets of the two ends of every segment */
  POINT2D *os = palloc(sizeof(POINT2D) * n), *oe = palloc(sizeof(POINT2D) * n);
  double *ux = palloc(sizeof(double) * n), *uy = palloc(sizeof(double) * n);
  for (uint32_t i = 0; i < n; i++)
  {
    const POINT2D *a = &p[i], *b = &p[(i + 1) % n];
    double dx = b->x - a->x, dy = b->y - a->y;
    double len = hypot(dx, dy);
    ux[i] = dx / len; uy[i] = dy / len;
    /* The normal on the right */
    double nx = uy[i], ny = - ux[i];
    os[i].x = a->x + radius * nx; os[i].y = a->y + radius * ny;
    oe[i].x = b->x + radius * nx; oe[i].y = b->y + radius * ny;
  }
  /* The turn at every vertex, and the crossing of the two offsets meeting
   * there where the ring turns towards the buffered side */
  int *turns = palloc(sizeof(int) * n), *dots = palloc(sizeof(int) * n);
  bool *trim = palloc(sizeof(bool) * n);
  POINT2D *xp = palloc(sizeof(POINT2D) * n);
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t prev = (i + n - 1) % n, next = (i + 1) % n;
    turns[i] = buffer_walk_turn(&p[prev], &p[i], &p[next], &dots[i]);
    trim[i] = false;
    if (turns[i] < 0)
    {
      const POINT2D *a = &os[prev], *b = &oe[prev], *c = &os[i], *d = &oe[i];
      int oc = cross_product_sign(a->x, a->y, b->x, b->y, a->x, a->y, c->x,
        c->y);
      int od = cross_product_sign(a->x, a->y, b->x, b->y, a->x, a->y, d->x,
        d->y);
      int oa = cross_product_sign(c->x, c->y, d->x, d->y, c->x, c->y, a->x,
        a->y);
      int ob = cross_product_sign(c->x, c->y, d->x, d->y, c->x, c->y, b->x,
        b->y);
      if (oc * od < 0 && oa * ob < 0)
      {
        const double pa[2] = {a->x, a->y}, pb[2] = {b->x, b->y},
          pc[2] = {c->x, c->y}, pd[2] = {d->x, d->y};
        trim[i] = true;
        linesegm_crossing_exact(pa, pb, pc, pd, &xp[i].x, &xp[i].y);
      }
    }
  }
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t prev = (i + n - 1) % n, next = (i + 1) % n;
    const POINT2D *v = &p[i], *e = &oe[prev], *st = &os[i];
    int turn = turns[i];
    if (trim[i])
      ;
    else if (turn == 0)
    {
      /* Collinear segments run on, or turn back where their directions
       * point apart (#walk_turn_sign) */
      if (dots[i] < 0)
      {
        POINT2D mid = {v->x + radius * ux[prev], v->y + radius * uy[prev]};
        edges_add_arc(edges, e, &mid, st);
      }
      else if (e->x != st->x || e->y != st->y)
        edges_add_segment(edges, e, st);
    }
    else if (turn > 0)
    {
      /* A left turn opens the right side: the arc about the vertex, through
       * the offset of the bisector of the two normals */
      double bx = uy[prev] + uy[i], by = - ux[prev] - ux[i];
      double blen = hypot(bx, by);
      POINT2D mid = {v->x + radius * bx / blen, v->y + radius * by / blen};
      edges_add_arc(edges, e, &mid, st);
    }
    else
    {
      edges_add_segment(edges, e, v);
      edges_add_segment(edges, v, st);
    }
    /* The offset of the segment, from the crossing at either end where
     * there is one */
    const POINT2D *from = trim[i] ? &xp[i] : &os[i];
    const POINT2D *to = trim[next] ? &xp[next] : &oe[i];
    if (from->x != to->x || from->y != to->y)
      edges_add_segment(edges, from, to);
  }
  pfree(p); pfree(os); pfree(oe); pfree(ux); pfree(uy);
  pfree(turns); pfree(dots); pfree(trim); pfree(xp);
  return true;
}

/**
 * @brief Add to an edge array the offset curves of a polygon with round
 * joins, whose winding number is positive exactly over its buffer
 * @details The exterior ring is read counterclockwise and every hole
 * clockwise, so that the buffered side is the right of each and the holes
 * wind against the exterior whatever the orientation the polygon stores
 * (#buffer_ring_offset_edges). A hole enclosing no area is left out as
 * #geom_extract_edges leaves it. A hole the buffer closes is a loop whose
 * winding adds to the exterior's rather than a region left out, so it needs
 * no test of its own
 * @return False where the exterior encloses no area or a ring cannot be
 * offset
 */
/*
 * Return true where the buffer fills a hole whole: a point within the hole
 * reaches its ring along the vertical within half the height of the ring's
 * box, and along the horizontal within half its width, so where twice the
 * radius exceeds either it lies nearer to the polygon than the radius. The
 * buffer of the polygon with the hole filled is then the same, a point
 * within the radius of the hole being within it of the hole's ring. The
 * side is rounded up, which leaves a tie to the arrangement
 */
static bool
buffer_hole_filled(const POINTARRAY *ring, double radius)
{
  if (! (radius > 0.0) || ring->npoints == 0)
    return false;
  double xmin = INFINITY, xmax = -INFINITY, ymin = INFINITY, ymax = -INFINITY;
  for (uint32_t i = 0; i < ring->npoints; i++)
  {
    const POINT2D *p = getPoint2d_cp(ring, i);
    xmin = Min(xmin, p->x); xmax = Max(xmax, p->x);
    ymin = Min(ymin, p->y); ymax = Max(ymax, p->y);
  }
  double side = Min(xmax - xmin, ymax - ymin);
  return side + (side * 0x1p-52 + 0x1p-1074) < 2.0 * radius;
}

static bool
buffer_poly_offset_edges(const LWPOLY *poly, double radius, MeosArray *edges)
{
  if (poly->nrings == 0)
    return true;
  int sign = ring_area_sign(poly->rings[0]);
  if (sign == 0)
    return false;
  if (! buffer_ring_offset_edges(poly->rings[0], radius, sign < 0, edges))
    return false;
  for (uint32_t i = 1; i < poly->nrings; i++)
  {
    int hs = ring_area_sign(poly->rings[i]);
    if (hs == 0 || buffer_hole_filled(poly->rings[i], radius))
      continue;
    if (! buffer_ring_offset_edges(poly->rings[i], radius, hs > 0, edges))
      return false;
  }
  return true;
}

/*
 * Merge into a box the one liblwgeom reads off the curve #buffer_ring_write
 * writes from the pieces of a ring: the box of its points, and of each arc
 * the box #lw_arc_calculate_gbox_cartesian_2d reads. That box reaches at
 * most twice the radius, and a rounding of the coordinates, beyond the
 * middle of the arc's chord, so an arc whose circle is that far within the
 * box already read adds nothing to it and is passed over: the box is the
 * one serializing the curve computes. The radius is read off the three
 * points only where their cross product is far from the rounding of its
 * terms, which holds it within a millionth
 */
static void
buffer_ring_box(const MeosArray *pieces, GBOX *box)
{
  uint32_t n = pieces->count;
  const ArrangePiece *e = (const ArrangePiece *) pieces->elems;
  double xmin = box->xmin, xmax = box->xmax;
  double ymin = box->ymin, ymax = box->ymax;
  for (uint32_t i = 0; i < n; i++)
  {
    xmin = Min(xmin, Min(e[i].x1, e[i].x2));
    xmax = Max(xmax, Max(e[i].x1, e[i].x2));
    ymin = Min(ymin, Min(e[i].y1, e[i].y2));
    ymax = Max(ymax, Max(e[i].y1, e[i].y2));
  }
  box->xmin = xmin; box->xmax = xmax;
  box->ymin = ymin; box->ymax = ymax;
  for (uint32_t i = 0; i < n; i++)
  {
    /* An arc whose three points are collinear is straight, but for one
     * whose ends are one point: it is its whole circle, on the diameter to
     * its middle, whose box #lw_arc_calculate_gbox_cartesian_2d reads */
    if (! e[i].arc)
      continue;
    bool whole = e[i].x1 == e[i].x2 && e[i].y1 == e[i].y2;
    double ax = e[i].x1 - e[i].mx, ay = e[i].y1 - e[i].my;
    double bx = e[i].x2 - e[i].mx, by = e[i].y2 - e[i].my;
    /* Far past the bound of its rounding, the cross product tells that the
     * three points are not collinear */
    double mag, cross = fabs(dbl_cross2(ax, ay, bx, by, &mag));
    bool told = cross > 1e-6 * mag;
    if (! told && ! whole && cross_product_sign(e[i].x1, e[i].y1,
          e[i].x2, e[i].y2, e[i].x1, e[i].y1, e[i].mx, e[i].my) == 0)
      continue;
    /* The radius is read where the product of the squared sides does not
     * underflow, which would make it too small */
    double cx2 = bx - ax, cy2 = by - ay;
    double sides = (ax * ax + ay * ay) * (bx * bx + by * by) *
      (cx2 * cx2 + cy2 * cy2);
    if (told && sides >= DBL_MIN)
    {
      double radius = sqrt(sides) / (2.0 * cross);
      double reach = 2.5 * radius + 1e-9 * (fabs(e[i].x1) + fabs(e[i].x2) +
        fabs(e[i].y1) + fabs(e[i].y2));
      double cx = 0.5 * (e[i].x1 + e[i].x2), cy = 0.5 * (e[i].y1 + e[i].y2);
      if (cx - reach > box->xmin && cx + reach < box->xmax &&
          cy - reach > box->ymin && cy + reach < box->ymax)
        continue;
    }
    POINT2D p1 = {e[i].x1, e[i].y1}, p2 = {e[i].mx, e[i].my},
      p3 = {e[i].x2, e[i].y2};
    GBOX arcbox;
    lw_arc_calculate_gbox_cartesian_2d(&p1, &p2, &p3, &arcbox);
    box->xmin = Min(box->xmin, arcbox.xmin);
    box->xmax = Max(box->xmax, arcbox.xmax);
    box->ymin = Min(box->ymin, arcbox.ymin);
    box->ymax = Max(box->ymax, arcbox.ymax);
  }
  return;
}

/**
 * @brief Return the region rings an arrangement answers bound, as a curve
 * polygon where it is one surface and a multisurface otherwise
 * @param[in] rings,nrings The rings, released here
 * @param[in] owner The shell owning each ring, -1 for a shell, released here
 * @param[in] srid Spatial reference identifier
 */
static LWGEOM *
buffer_surfaces_from_rings(MeosArray **rings, uint32_t nrings, int32_t *owner,
  int32_t srid)
{
  uint32_t nshells = 0;
  for (uint32_t i = 0; i < nrings; i++)
    if (owner[i] < 0)
      nshells++;
  LWCURVEPOLY **polys = palloc(sizeof(LWCURVEPOLY *) * Max(nshells, 1u));
  int32_t *slot = palloc(sizeof(int32_t) * Max(nrings, 1u));
  uint32_t k = 0;
  bool ok = true;
  /* Every shell first, then each hole into its shell's surface */
  for (uint32_t i = 0; i < nrings && ok; i++)
  {
    if (owner[i] >= 0)
      continue;
    LWCOMPOUND *ring = buffer_ring_write(rings[i], srid);
    if (! ring)
    {
      ok = false;
      break;
    }
    polys[k] = lwcurvepoly_construct_empty(srid, 0, 0);
    lwcurvepoly_add_ring(polys[k], lwcompound_as_lwgeom(ring));
    slot[i] = (int32_t) k++;
  }
  for (uint32_t i = 0; i < nrings && ok; i++)
  {
    if (owner[i] < 0)
      continue;
    LWCOMPOUND *ring = buffer_ring_write(rings[i], srid);
    if (! ring)
      ok = false;
    else
      lwcurvepoly_add_ring(polys[slot[owner[i]]], lwcompound_as_lwgeom(ring));
  }
  /* The box of every ring, which serializing the result would read */
  GBOX box;
  box.xmin = box.ymin = INFINITY;
  box.xmax = box.ymax = -INFINITY;
  for (uint32_t i = 0; i < nrings && ok; i++)
    buffer_ring_box(rings[i], &box);
  arrange_rings_free(rings, nrings);
  pfree(owner); pfree(slot);
  LWGEOM *result = NULL;
  if (ok && k == 1)
    result = lwcurvepoly_as_lwgeom(polys[0]);
  else if (ok)
  {
    LWCOLLECTION *coll = lwcollection_construct_empty(MULTISURFACETYPE,
      srid, 0, 0);
    for (uint32_t i = 0; i < k; i++)
      lwcollection_add_lwgeom(coll, lwcurvepoly_as_lwgeom(polys[i]));
    result = lwcollection_as_lwgeom(coll);
  }
  else
    for (uint32_t i = 0; i < k; i++)
      lwgeom_free(lwcurvepoly_as_lwgeom(polys[i]));
  pfree(polys);
  if (result && ! lwgeom_is_empty(result))
  {
    FLAGS_SET_BBOX(result->flags, 1);
    result->bbox = gbox_new(result->flags);
    result->bbox->xmin = box.xmin; result->bbox->xmax = box.xmax;
    result->bbox->ymin = box.ymin; result->bbox->ymax = box.ymax;
  }
  return result;
}

/* The size the members of a ring take serialized, as #buffer_ring_write
 * makes them: a type and a number of points, then the points */
static size_t
buffer_ring_serialized_size(const MeosArray *pieces, const bool *arc)
{
  uint32_t n = pieces->count;
  size_t size = 2 * sizeof(uint32_t);
  for (uint32_t i = 0; i < n; )
  {
    uint32_t end = i + 1;
    if (! arc[i])
      while (end < n && ! arc[end])
        end++;
    size += 2 * sizeof(uint32_t) + 2 * sizeof(double) *
      (arc[i] ? 3 : end - i + 1);
    i = end;
  }
  return size;
}

static inline uint8_t *
buffer_write_word(uint8_t *loc, uint32_t w)
{
  memcpy(loc, &w, sizeof(uint32_t));
  return loc + sizeof(uint32_t);
}

static inline uint8_t *
buffer_write_point(uint8_t *loc, double x, double y)
{
  memcpy(loc, &x, sizeof(double));
  memcpy(loc + sizeof(double), &y, sizeof(double));
  return loc + 2 * sizeof(double);
}

/* Write a ring serialized, as #gserialized2_from_lwgeom writes the compound
 * curve #buffer_ring_write makes of its pieces */
static uint8_t *
buffer_ring_serialize(const MeosArray *pieces, const bool *arc, uint8_t *loc)
{
  uint32_t n = pieces->count;
  const ArrangePiece *e = (const ArrangePiece *) pieces->elems;
  uint32_t nmembers = 0;
  for (uint32_t i = 0; i < n; i++)
    if (arc[i] || i == 0 || arc[i - 1])
      nmembers++;
  loc = buffer_write_word(loc, COMPOUNDTYPE);
  loc = buffer_write_word(loc, nmembers);
  for (uint32_t i = 0; i < n; )
  {
    if (arc[i])
    {
      loc = buffer_write_word(loc, CIRCSTRINGTYPE);
      loc = buffer_write_word(loc, 3);
      loc = buffer_write_point(loc, e[i].x1, e[i].y1);
      loc = buffer_write_point(loc, e[i].mx, e[i].my);
      loc = buffer_write_point(loc, e[i].x2, e[i].y2);
      i++;
      continue;
    }
    uint32_t end = i;
    while (end < n && ! arc[end])
      end++;
    loc = buffer_write_word(loc, LINETYPE);
    loc = buffer_write_word(loc, end - i + 1);
    loc = buffer_write_point(loc, e[i].x1, e[i].y1);
    for (uint32_t m = i; m < end; m++)
      loc = buffer_write_point(loc, e[m].x2, e[m].y2);
    i = end;
  }
  return loc;
}

/* The rounding certificate of the rings of the buffer of a line as written
 * in doubles (#buffer_line_rings_certified), whose bounds the arrangement
 * reads (#arrange_wound_tangent_surfaces) */

static inline int certa_sum2_sign(double a1, double a0, double b1,
  double b0, double c1, double c0, double d1, double d0);

/* Whether P, on the line of AB, lies within AB: strictly where @p strict,
 * the signs of (P - A).(B - A) and (P - B).(A - B) decided exactly */
static bool
certa_within(double px, double py, double ax, double ay, double bx,
  double by, int strict)
{
  int s1 = certa_sum2_sign(px, ax, bx, ax, py, ay, by, ay);
  int s2 = certa_sum2_sign(px, bx, ax, bx, py, by, ay, by);
  return strict ? (s1 > 0 && s2 > 0) : (s1 >= 0 && s2 >= 0);
}

/* Whether two written segments meet other than at an end both share,
 * decided by exact orientations (#cross_product_sign) */
static bool
cert_segs_meet(const ArrangePiece *p, const ArrangePiece *q)
{
  double ax = p->x1, ay = p->y1, bx = p->x2, by = p->y2;
  double cx = q->x1, cy = q->y1, dx = q->x2, dy = q->y2;
  int o1 = cross_product_sign(ax, ay, bx, by, ax, ay, cx, cy);
  int o2 = cross_product_sign(ax, ay, bx, by, ax, ay, dx, dy);
  int o3 = cross_product_sign(cx, cy, dx, dy, cx, cy, ax, ay);
  int o4 = cross_product_sign(cx, cy, dx, dy, cx, cy, bx, by);
  bool shared = (ax == cx && ay == cy) || (ax == dx && ay == dy) ||
    (bx == cx && by == cy) || (bx == dx && by == dy);
  if (o1 == 0 && o2 == 0)
  {
    /* Collinear: beyond a shared end they meet where an end of one lies
     * strictly within the other, and with no shared end where an end of
     * one lies on the other, each decided by the exact signs of two dot
     * products (#certa_within) */
    /* the same two ends: the one segment twice */
    if ((ax == cx && ay == cy && bx == dx && by == dy) ||
        (ax == dx && ay == dy && bx == cx && by == cy))
      return true;
    int strict = shared ? 1 : 0;
    return certa_within(cx, cy, ax, ay, bx, by, strict) ||
      certa_within(dx, dy, ax, ay, bx, by, strict) ||
      certa_within(ax, ay, cx, cy, dx, dy, strict) ||
      certa_within(bx, by, cx, cy, dx, dy, strict);
  }
  if (shared)
    return false;
  return o1 * o2 <= 0 && o3 * o4 <= 0;
}

/* The edges of a written piece, as #geom_extract_edges reads them: a
 * segment, or an arc by its three written points (two segments where they
 * are collinear) */
static MeosArray *
cert_piece_edges(const ArrangePiece *p)
{
  MeosArray *edges = meos_array_create(sizeof(Edge));
  POINT2D a = {p->x1, p->y1}, m = {p->mx, p->my}, b = {p->x2, p->y2};
  if (p->arc)
    edges_add_arc(edges, &a, &m, &b);
  else
    edges_add_segment(edges, &a, &b);
  return edges;
}

/* Whether the written forms of two neighbouring pieces meet other than at
 * the vertex w they share: 1 they do, 0 they do not, -1 not decided */
static int
cert_neighbours_meet(const ArrangePiece *p, const ArrangePiece *q, double wx,
  double wy)
{
  MeosArray *ep = cert_piece_edges(p), *eq = cert_piece_edges(q);
  int res = 0;
  for (uint32_t i = 0; i < ep->count && res == 0; i++)
    for (uint32_t j = 0; j < eq->count && res == 0; j++)
    {
      const Edge *a = &((const Edge *) ep->elems)[i];
      const Edge *b = &((const Edge *) eq->elems)[j];
      bool aarc = a->etype == EDGE_LINEARC || a->etype == EDGE_POLYARC;
      bool barc = b->etype == EDGE_LINEARC || b->etype == EDGE_POLYARC;
      if (! aarc && ! barc)
      {
        ArrangePiece sa = {a->x1, a->y1, a->x2, a->y2, 0, 0, false, false};
        ArrangePiece sb = {b->x1, b->y1, b->x2, b->y2, 0, 0, false, false};
        res = cert_segs_meet(&sa, &sb) ? 1 : 0;
      }
      else if (aarc != barc)
      {
        const Edge *sg = aarc ? b : a, *ar = aarc ? a : b;
        ArcsegMeet out[2];
        int nm = arcsegm_meet_exact(sg->x1, sg->y1, sg->x2, sg->y2, ar, out);
        if (nm < 0)
          res = -1;
        for (int k = 0; k < nm && res == 0; k++)
        {
          if (out[k].kind == ARCSEG_INTERIOR)
          { res = 1; break; }
          double px, py;
          arcsegm_meet_point(sg->x1, sg->y1, sg->x2, sg->y2, ar, &out[k],
            &px, &py);
          if (px != wx || py != wy)
            res = 1;
        }
      }
      else
      {
        if (a->ext->cx == b->ext->cx && a->ext->cy == b->ext->cy)
        {
          res = -1;
          break;
        }
        int meet, within[2][2];
        if (! arcarc_meet_exact(a, b, &meet, within))
        {
          res = -1;
          break;
        }
        /* w is one of the crossings, an end of both arcs, so on the chord of
         * each, which #arcarc_meet_exact never counts within an arc: any
         * crossing it finds within both arcs is another one, and they meet */
        if (meet > 0 && ((within[0][0] && within[0][1]) ||
            (within[1][0] && within[1][1])))
          res = 1;
      }
    }
  edge_array_destroy(ep);
  edge_array_destroy(eq);
  return res;
}

/* Whether a written ring turns in the sense @p sgn (1 counterclockwise for a
 * shell, -1 clockwise for a hole), as the exact ring does: where
 * sgn A_c > B, A_c the shoelace sum of its chords (twice their area,
 * decided exactly as the sign of one polynomial, #polynomial_sign_exact) and
 * B twice an upper bound of the area between its arcs and their chords, the
 * area of the ring has the sign of A_c. The bulge of an arc through a, m, b
 * is at most c s with s <= c |(b - a) x (m - a)| / (2 |m - a| |m - b|) where
 * the arc is minor ((a - m).(b - m) < 0, exact), the area of its disc
 * otherwise; B is computed in doubles and rounded up. False where it cannot
 * tell, a whole circle among its pieces included */
/* whether a written ring turns in the sense @p sgn
 * where every arc it writes bulges in that sense, (m - a) x (b - a) of the
 * sign sgn, exactly: the triangle a, m, b lies within the region between
 * the chord and the arc, so twice the area of the ring is the shoelace sum
 * S of its vertices with the middles of its arcs, plus what the arcs add
 * beyond their triangles, of the sign sgn; the ring turns in the sense sgn
 * where sgn S > 0, the sign of one polynomial (#polynomial_sign_exact) */
static bool
cert_ring_keeps_sense_mids(const MeosArray *ring, int sgn)
{
  const ArrangePiece *e = (const ArrangePiece *) ring->elems;
  uint32_t n = ring->count, np = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    bool arc = buffer_piece_writes_arc(&e[i]);
    if (arc && (e[i].x1 == e[i].x2 && e[i].y1 == e[i].y2))
      return false;
    if (arc && - cross_product_sign(e[i].x1, e[i].y1, e[i].x2, e[i].y2,
          e[i].x1, e[i].y1, e[i].mx, e[i].my) != sgn)
      return false;
    np += arc ? 2 : 1;
  }
  double *px = palloc(sizeof(double) * np), *py = palloc(sizeof(double) * np);
  np = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    px[np] = e[i].x1; py[np++] = e[i].y1;
    if (buffer_piece_writes_arc(&e[i]))
    {
      px[np] = e[i].mx; py[np++] = e[i].my;
    }
  }
  ExactSum *sm = palloc(sizeof(ExactSum) * 2 * np);
  PolyTerm *f = palloc(sizeof(PolyTerm) * 2 * np);
  for (uint32_t i = 0; i < np; i++)
  {
    exact_sum_set(&sm[2 * i], &px[i], 1);
    exact_sum_set(&sm[2 * i + 1], &py[i], 1);
  }
  for (uint32_t i = 0; i < np; i++)
  {
    uint32_t j = (i + 1 == np) ? 0 : i + 1;
    f[2 * i] = (PolyTerm) {(double) sgn, 2, {(int) (2 * i), (int) (2 * j + 1)}};
    f[2 * i + 1] = (PolyTerm) {(double) -sgn, 2,
      {(int) (2 * j), (int) (2 * i + 1)}};
  }
  int sign = polynomial_sign_exact(sm, f, (int) (2 * np));
  pfree(sm); pfree(f); pfree(px); pfree(py);
  return sign > 0;
}

static bool
cert_ring_keeps_sense(const MeosArray *ring, int sgn)
{
  const ArrangePiece *e = (const ArrangePiece *) ring->elems;
  uint32_t n = ring->count;
  double bulge = 0.0;
  for (uint32_t i = 0; i < n; i++)
  {
    if (! e[i].arc)
      continue;
    double ax = e[i].x1, ay = e[i].y1, bx = e[i].x2, by = e[i].y2;
    double mx = e[i].mx, my = e[i].my;
    if (ax == bx && ay == by)
      return false;
    double c = hypot(bx - ax, by - ay);
    double cr = fabs((bx - ax) * (my - ay) - (by - ay) * (mx - ax));
    double la = hypot(mx - ax, my - ay), lb = hypot(mx - bx, my - by);
    if (! (la > 0.0) || ! (lb > 0.0) || ! (cr > 0.0))
      return false;
    int minor = certa_sum2_sign(ax, mx, bx, mx, ay, my, by, my) < 0;
    double bi;
    if (minor)
      bi = c * c * cr / (2.0 * la * lb);
    else
    {
      double rr = c * la * lb / (2.0 * cr);
      bi = M_PI * rr * rr;
    }
    bulge += bi;
  }
  /* twice the bulge, with room for the rounding of each operation */
  double bb = nextafter(2.0 * bulge * (1.0 + 1e-10), INFINITY);
  /* First in doubles: each product is off by eps/2 of itself and the sum
   * by (2n) eps of the sum of the magnitudes, a bound taken twice over, each
   * term read with its bound by #dbl_cross2, whose DBL_MIN covers a product
   * that underflows */
  {
    double v = 0.0, mag = 0.0;
    for (uint32_t i = 0; i < n; i++)
    {
      uint32_t j = (i + 1 == n) ? 0 : i + 1;
      double m;
      v += dbl_cross2(e[i].x1, e[i].y1, e[j].x1, e[j].y1, &m);
      mag += m;
    }
    double err = 4.0 * (double) (2 * n + 2) * DBL_EPSILON * mag + DBL_MIN;
    double w = (double) sgn * v;
    if (w - err > bb * (1.0 + 4.0 * DBL_EPSILON))
      return true;
    if (w + err < bb * (1.0 - 4.0 * DBL_EPSILON) && w + err < 0.0)
      return false;
  }
  ExactSum *sm = palloc(sizeof(ExactSum) * 2 * n);
  PolyTerm *f = palloc(sizeof(PolyTerm) * (2 * n + 1));
  for (uint32_t i = 0; i < n; i++)
  {
    const double x[1] = {e[i].x1}, y[1] = {e[i].y1};
    exact_sum_set(&sm[2 * i], x, 1);
    exact_sum_set(&sm[2 * i + 1], y, 1);
  }
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t j = (i + 1 == n) ? 0 : i + 1;
    f[2 * i] = (PolyTerm) {(double) sgn, 2, {(int) (2 * i), (int) (2 * j + 1)}};
    f[2 * i + 1] = (PolyTerm) {(double) -sgn, 2,
      {(int) (2 * j), (int) (2 * i + 1)}};
  }
  f[2 * n] = (PolyTerm) {-bb, 0, {0}};
  int sign = polynomial_sign_exact(sm, f, (int) (2 * n + 1));
  pfree(sm);
  pfree(f);
  return sign > 0 || cert_ring_keeps_sense_mids(ring, sgn);
}

/* Append a ring and an index to an array of pairs, its room doubling as
 * #arr_cert_place doubles the places */
static void
buffer_cert_pair_add(uint32_t (**arr)[2], uint32_t *n, uint32_t *cap,
  uint32_t r, uint32_t i)
{
  if (*n == *cap)
  {
    *cap = *cap ? 2 * *cap : 16;
    *arr = *arr ? repalloc(*arr, sizeof(uint32_t[2]) * *cap) :
      palloc(sizeof(uint32_t[2]) * *cap);
  }
  (*arr)[*n][0] = r;
  (*arr)[(*n)++][1] = i;
}

/* Whether a written vertex of a place the arrangement's bounds leave against
 * two rings, or a vertex next to one, is the vertex (vx, vy) of a ring */
static bool
buffer_cert_vertex_flagged(const double *f, const ArrangePiece *e, uint32_t i,
  double vx, double vy)
{
  for (int q = 0; q < 3; q++)
    if (f[2 * q] == vx && f[2 * q + 1] == vy)
      return true;
  if (i > 0 && e[i - 1].x1 == f[0] && e[i - 1].y1 == f[1])
    return true;
  return e[i].x2 == f[0] && e[i].y2 == f[1];
}

/* Whether every place the certificate leaves is cleared by the exact checks
 * of the written rings: the written pieces at a vertex the
 * arrangement's bounds leave meet the other piece at their shared end alone
 * (#cert_neighbours_meet, #cert_segs_meet), and so do the neighbours at a
 * vertex the test of #buffer_cert_a leaves; and where a place lies on two
 * rings, each ring has a vertex in no such place against the other, whose
 * side of it never changes along the homotopy */
static bool
buffer_cert_places_clear(MeosArray **rings, uint32_t nrings,
  const ArrangeCert *cert, const uint32_t (*aflags)[2], uint32_t naflags)
{
  /* The two rings and the place of each place against two rings */
  uint32_t (*two)[2] = NULL, ntwo = 0, captwo = 0;
  uint32_t *twok = NULL;
  bool ok = true;
  for (uint32_t k = 0; k < cert->nplaces && ok; k++)
  {
    const double *f = cert->places[k];
    int rq = -1, iq = -1, rv = -1, iv = -1;
    for (uint32_t r = 0; r < nrings && (rq < 0 || rv < 0); r++)
    {
      const ArrangePiece *e = (const ArrangePiece *) rings[r]->elems;
      for (uint32_t i = 0; i < rings[r]->count; i++)
      {
        if (rq < 0 && ((e[i].x1 == f[2] && e[i].y1 == f[3] && e[i].x2 == f[4] &&
            e[i].y2 == f[5]) || (e[i].x1 == f[4] && e[i].y1 == f[5] &&
            e[i].x2 == f[2] && e[i].y2 == f[3])))
        {
          rq = (int) r; iq = (int) i;
        }
        if (rv < 0 && e[i].x2 == f[0] && e[i].y2 == f[1])
        {
          rv = (int) r; iv = (int) i;
        }
      }
    }
    /* A place written nowhere is not cleared */
    if (rq < 0 || rv < 0)
    {
      ok = false;
      break;
    }
    if (rq != rv)
    {
      uint32_t n0 = ntwo;
      buffer_cert_pair_add(&two, &ntwo, &captwo, (uint32_t) rv, (uint32_t) rq);
      twok = twok ? repalloc(twok, sizeof(uint32_t) * captwo) :
        palloc(sizeof(uint32_t) * captwo);
      twok[n0] = k;
    }
    const ArrangePiece *ev = (const ArrangePiece *) rings[rv]->elems;
    uint32_t nv = rings[rv]->count;
    const ArrangePiece *p1 = &ev[iv], *p2 = &ev[((uint32_t) iv + 1) % nv];
    const ArrangePiece *q = &((const ArrangePiece *) rings[rq]->elems)[iq];
    if (p1->arc || p2->arc || q->arc)
    {
      /* Decided by the exact meeting tests, a shared end the one point
       * allowed; a meeting not decided is not cleared */
      for (int l = 0; l < 2 && ok; l++)
      {
        const ArrangePiece *pp = l ? p2 : p1;
        if (pp == q)
          continue;
        double wx = NAN, wy = NAN;
        if ((pp->x1 == q->x1 && pp->y1 == q->y1) ||
            (pp->x1 == q->x2 && pp->y1 == q->y2))
        { wx = pp->x1; wy = pp->y1; }
        else if ((pp->x2 == q->x1 && pp->y2 == q->y1) ||
            (pp->x2 == q->x2 && pp->y2 == q->y2))
        { wx = pp->x2; wy = pp->y2; }
        ok = cert_neighbours_meet(pp, q, wx, wy) == 0;
      }
      continue;
    }
    ok = ! ((p1 != q && cert_segs_meet(p1, q)) ||
      (p2 != q && cert_segs_meet(p2, q)));
  }
  for (uint32_t k = 0; k < naflags && ok; k++)
  {
    uint32_t r = aflags[k][0], i = aflags[k][1];
    const ArrangePiece *e = (const ArrangePiece *) rings[r]->elems;
    uint32_t n = rings[r]->count;
    const ArrangePiece *p = &e[(i == 0) ? n - 1 : i - 1], *q = &e[i];
    ok = cert_neighbours_meet(p, q, q->x1, q->y1) == 0;
  }
  /* Nesting: each ring of a place against two rings has a vertex in no such
   * place against the other */
  for (uint32_t k = 0; k < ntwo && ok; k++)
    for (int dir = 0; dir < 2 && ok; dir++)
    {
      uint32_t ra = two[k][dir], rb = two[k][1 - dir];
      const ArrangePiece *ea = (const ArrangePiece *) rings[ra]->elems;
      bool found = false;
      for (uint32_t i = 0; i < rings[ra]->count && ! found; i++)
      {
        bool flagged = false;
        for (uint32_t l = 0; l < ntwo && ! flagged; l++)
          if ((two[l][0] == ra && two[l][1] == rb) ||
              (two[l][0] == rb && two[l][1] == ra))
            flagged = buffer_cert_vertex_flagged(cert->places[twok[l]], ea,
              i, ea[i].x1, ea[i].y1);
        found = ! flagged;
      }
      ok = found;
    }
  if (two)
  {
    pfree(two);
    pfree(twok);
  }
  return ok;
}

/* exact signs of the (A) test. The sign of
 * a x b + c x d where a..d are differences of doubles: the cross product of
 * (a, c) and (-d, b), which #cross_product_sign reads exactly for every
 * finite double */
static inline int
certa_sum2_sign(double a1, double a0, double b1, double b0, double c1,
  double c0, double d1, double d0)
{
  return cross_product_sign(a0, c0, a1, c1, d1, b0, d0, b1);
}

/* Whether |B - A|^2 > D^2, D not negative: the sign of the squared distance
 * between A and B less the square of D, which #point_within_distance_sign
 * reads exactly for every finite double */
static pg_attribute_always_inline bool
certa_longer(double ax, double ay, double bx, double by, double d)
{
  return point_within_distance_sign(ax, ay, bx, by, d) > 0;
}

/* the sign of
 * F = |e1|^2 (e2 . d) - |e2|^2 (e1 . d), e1 = m - v, e2 = o - v, d = s - v,
 * filtered by the bound of its ten roundings, 8 eps M with M the sum of
 * the magnitudes of its terms, where no intermediate leaves
 * [2^-500, 2^500], exactly otherwise (#polynomial_sign_exact) */
static int
certrj_f_sign(double vx, double vy, double mx, double my, double ox,
  double oy, double sx, double sy)
{
  double e1x = mx - vx, e1y = my - vy, e2x = ox - vx, e2y = oy - vy;
  double dx = sx - vx, dy = sy - vy;
  double a = e1x * e1x + e1y * e1y, c = e2x * e2x + e2y * e2y;
  double b = e2x * dx + e2y * dy, e = e1x * dx + e1y * dy;
  double bp = fabs(e2x * dx) + fabs(e2y * dy);
  double ep = fabs(e1x * dx) + fabs(e1y * dy);
  if (a > 0x1p-500 && a < 0x1p500 && c > 0x1p-500 && c < 0x1p500 &&
      bp > 0x1p-500 && bp < 0x1p500 && ep > 0x1p-500 && ep < 0x1p500)
  {
    double f = a * b - c * e;
    double bound = 8.0 * DBL_EPSILON * (a * bp + c * ep);
    if (f > bound)
      return 1;
    if (-f > bound)
      return -1;
  }
  double t[6][2] = {{mx, -vx}, {my, -vy}, {ox, -vx}, {oy, -vy}, {sx, -vx},
    {sy, -vy}};
  ExactSum sm[6];
  for (int k = 0; k < 6; k++)
    exact_sum_set(&sm[k], t[k], 2);
  /* e1x 0, e1y 1, e2x 2, e2y 3, dx 4, dy 5 */
  PolyTerm p[8] = {
    {1.0, 4, {0, 0, 2, 4}}, {1.0, 4, {0, 0, 3, 5}},
    {1.0, 4, {1, 1, 2, 4}}, {1.0, 4, {1, 1, 3, 5}},
    {-1.0, 4, {2, 2, 0, 4}}, {-1.0, 4, {2, 2, 1, 5}},
    {-1.0, 4, {3, 3, 0, 4}}, {-1.0, 4, {3, 3, 1, 5}}};
  return polynomial_sign_exact(sm, p, 8);
}

/* whether a written segment from v to s and a written
 * arc from v through m to o meet at v alone. The line of the segment meets
 * the circle of the arc at v and at one more point X = v + t d, d = s - v,
 * which lies on the segment only where t > 0. An arc of at most a half turn
 * ((v - m).(o - m) <= 0, exact) holds no point P with (P - v).T < 0, T its
 * direction leaving v, so X lies off it where d . T < 0. With N/D the
 * centre less v, T is sigma rot(N), sigma the sign of rot(N).e1, and
 * rot(N).w = F(w) = |e1|^2 (e2 . w) - |e2|^2 (e1 . w); F(e1) is
 * -|e1|^2 G with G = e2 . (e2 - e1), so d . T < 0 where F(d) G > 0, the
 * signs of D cancelling. Each sign is exact */
static bool
certrj_meet_alone(double vx, double vy, double mx, double my, double ox,
  double oy, double sx, double sy)
{
  if (certa_sum2_sign(vx, mx, ox, mx, vy, my, oy, my) > 0)
    return false;
  int g = certa_sum2_sign(ox, vx, ox, mx, oy, vy, oy, my);
  if (g == 0)
    return false;
  int f = certrj_f_sign(vx, vy, mx, my, ox, oy, sx, sy);
  return f * g > 0;
}

/* the sign of N1 . N2, N = (e2y |e1|^2 - e1y |e2|^2,
 * e1x |e2|^2 - e2x |e1|^2) the centre of the circle through v, v + e1 and
 * v + e2 less v times its denominator, for the arcs v, m1, o1 and v, m2, o2:
 * filtered by the bound of its fourteen roundings, 10 eps M with M the sum
 * of the magnitudes of its terms, where no intermediate leaves
 * [2^-500, 2^500], exactly otherwise (#polynomial_sign_exact) */
static int
certrj_nn_sign(double vx, double vy, double m1x, double m1y, double o1x,
  double o1y, double m2x, double m2y, double o2x, double o2y)
{
  const double e[4][2] = {{m1x - vx, m1y - vy}, {o1x - vx, o1y - vy},
    {m2x - vx, m2y - vy}, {o2x - vx, o2y - vy}};
  double n[2][2], np[2][2];
  bool ranged = true;
  for (int k = 0; k < 2; k++)
  {
    const double *a = e[2 * k], *b = e[2 * k + 1];
    double la = a[0] * a[0] + a[1] * a[1], lb = b[0] * b[0] + b[1] * b[1];
    n[k][0] = b[1] * la - a[1] * lb;
    n[k][1] = a[0] * lb - b[0] * la;
    np[k][0] = fabs(b[1]) * la + fabs(a[1]) * lb;
    np[k][1] = fabs(a[0]) * lb + fabs(b[0]) * la;
    for (int l = 0; l < 2; l++)
      ranged &= np[k][l] > 0x1p-500 && np[k][l] < 0x1p500;
  }
  if (ranged)
  {
    double f = n[0][0] * n[1][0] + n[0][1] * n[1][1];
    double bound = 10.0 * DBL_EPSILON *
      (np[0][0] * np[1][0] + np[0][1] * np[1][1]);
    if (f > bound)
      return 1;
    if (-f > bound)
      return -1;
  }
  /* e1x 0, e1y 1, e2x 2, e2y 3 of the first arc, 4 to 7 of the second */
  double t[8][2] = {{m1x, -vx}, {m1y, -vy}, {o1x, -vx}, {o1y, -vy},
    {m2x, -vx}, {m2y, -vy}, {o2x, -vx}, {o2y, -vy}};
  ExactSum sm[8];
  for (int k = 0; k < 8; k++)
    exact_sum_set(&sm[k], t[k], 2);
  /* The four terms of each component, N_x = e2y e1x e1x + e2y e1y e1y -
   * e1y e2x e2x - e1y e2y e2y and N_y = e1x e2x e2x + e1x e2y e2y -
   * e2x e1x e1x - e2x e1y e1y, as (coefficient, factor, square) */
  static const int cx[4][3] = {{1, 3, 0}, {1, 3, 1}, {-1, 1, 2}, {-1, 1, 3}};
  static const int cy[4][3] = {{1, 0, 2}, {1, 0, 3}, {-1, 2, 0}, {-1, 2, 1}};
  PolyTerm p[32];
  int np2 = 0;
  for (int c = 0; c < 2; c++)
  {
    const int (*tm)[3] = c ? cy : cx;
    for (int i = 0; i < 4; i++)
      for (int j = 0; j < 4; j++)
      {
        p[np2].coef = (double) (tm[i][0] * tm[j][0]);
        p[np2].deg = 6;
        p[np2].sum[0] = tm[i][1];
        p[np2].sum[1] = tm[i][2];
        p[np2].sum[2] = tm[i][2];
        p[np2].sum[3] = 4 + tm[j][1];
        p[np2].sum[4] = 4 + tm[j][2];
        p[np2].sum[5] = 4 + tm[j][2];
        np2++;
      }
  }
  return polynomial_sign_exact(sm, p, np2);
}

/* whether two written arcs from v, through m1 to o1
 * and through m2 to o2, meet at v alone. With T1 and T2 their directions
 * leaving v, the first, of at most a half turn, lies where
 * (P - v).T1 >= 0, at v and its antipode alone on the line. Along the
 * second, (P - v).T1 = 2 rho sin(t/2) (beta cos(t/2) - alpha sin(t/2)) at
 * the angle t from v, beta = T1.T2, which changes sign once at most on
 * (0, 2 pi): where beta < 0 and its end has (o2 - v).T1 < 0
 * (#certrj_meet_alone with o2 for the segment's end) it lies where
 * (P - v).T1 < 0 but at v. T1.T2 has the sign of
 * sigma1 sigma2 N1.N2, sigma the sign of -G (#certrj_meet_alone). Each
 * sign is exact */
static bool
certrj_arcs_meet_alone(double vx, double vy, double m1x, double m1y,
  double o1x, double o1y, double m2x, double m2y, double o2x, double o2y)
{
  if (! certrj_meet_alone(vx, vy, m1x, m1y, o1x, o1y, o2x, o2y))
    return false;
  int g1 = certa_sum2_sign(o1x, vx, o1x, m1x, o1y, vy, o1y, m1y);
  int g2 = certa_sum2_sign(o2x, vx, o2x, m2x, o2y, vy, o2y, m2y);
  if (g1 == 0 || g2 == 0)
    return false;
  int nn = certrj_nn_sign(vx, vy, m1x, m1y, o1x, o1y, m2x, m2y, o2x, o2y);
  return g1 * g2 * nn < 0;
}


static void
buffer_cert_a(MeosArray **rings, uint32_t nrings, double scale,
  uint32_t (**flags)[2], uint32_t *nflags)
{
  uint32_t cap = 0;
  double d = 16.0 * DBL_EPSILON * scale + 16.0 * DBL_MIN;
  for (uint32_t r = 0; r < nrings; r++)
  {
    uint32_t n = rings[r]->count;
    const ArrangePiece *e = (const ArrangePiece *) rings[r]->elems;
    /* The last piece, then each in turn, its vector and whether it is
     * longer than D (exactly, once a piece) carried to the next vertex */
    const double k = (3.0 + 16.0 * DBL_EPSILON) * DBL_EPSILON;
    double ux = e[n - 1].x2 - e[n - 1].x1, uy = e[n - 1].y2 - e[n - 1].y1;
    bool ulong = certa_longer(e[n - 1].x1, e[n - 1].y1, e[n - 1].x2,
      e[n - 1].y2, d);
    for (uint32_t i = 0; i < n; i++)
    {
      double vx = e[i].x2 - e[i].x1, vy = e[i].y2 - e[i].y1;
      bool vlong = certa_longer(e[i].x1, e[i].y1, e[i].x2, e[i].y2, d);
      bool fail;
      const ArrangePiece *p = &e[(i == 0) ? n - 1 : i - 1], *q = &e[i];
      bool parc = buffer_piece_writes_arc(p), qarc = buffer_piece_writes_arc(q);
      if (parc || qarc)
      {
        /* A written arc beside a written segment or arc meets it at the
         * vertex they share alone (#certrj_meet_alone,
         * #certrj_arcs_meet_alone); where neither order tells, the place is
         * flagged, to be decided by the exact meeting tests
         * (#cert_neighbours_meet) */
        if (p->x2 != q->x1 || p->y2 != q->y1)
          fail = true;
        else if (parc && qarc)
        {
          fail = ! certrj_arcs_meet_alone(q->x1, q->y1, q->mx, q->my, q->x2,
              q->y2, p->mx, p->my, p->x1, p->y1) &&
            ! certrj_arcs_meet_alone(q->x1, q->y1, p->mx, p->my, p->x1,
              p->y1, q->mx, q->my, q->x2, q->y2);
        }
        else if (qarc)
          fail = ! certrj_meet_alone(q->x1, q->y1, q->mx, q->my, q->x2,
            q->y2, p->x1, p->y1);
        else
          fail = ! certrj_meet_alone(p->x2, p->y2, p->mx, p->my, p->x1,
            p->y1, q->x2, q->y2);
      }
      else
      {
      /* The turn at the shared vertex is a right angle or more where
       * (P1 - W).(Q2 - W) = -(u . v) <= 0: filtered by Shewchuk's bound,
       * on the magnitude of #dbl_dot2, exactly where it cannot tell */
      double mdot;
      double dot = dbl_dot2(ux, uy, vx, vy, &mdot);
      double eb = k * mdot;
      int turn = (dot > eb) ? -1 : (-dot > eb) ? 1 :
        certa_sum2_sign(p->x1, p->x2, q->x2, q->x1, p->y1, p->y2, q->y2,
          q->y1);
      if (turn <= 0)
        fail = ! ulong || ! vlong;
      else
      {
        fail = ! point_segment_far_exact(q->x2, q->y2, p->x1, p->y1,
            p->x2, p->y2, d) ||
          ! point_segment_far_exact(p->x1, p->y1, q->x1, q->y1, q->x2,
            q->y2, d);
      }
      }
      if (fail)
        buffer_cert_pair_add(flags, nflags, &cap, r, i);
      ux = vx; uy = vy; ulong = vlong;
    }
  }
}

/**
 * @brief Return whether the rings of the buffer of a line, written in
 * doubles, keep the shape of the exact rings the arrangement answers: simple,
 * apart from one another and nested as they are, turning as they do, with
 * the line strictly inside
 * @details The rounding certificate. Each written vertex lies within delta of
 * its exact point, half the sum of the spacings of the doubles about its
 * coordinates, and each written piece within its bound H of its exact piece
 * (a segment delta, an arc the least of the chord bound H1, the bound H2 of
 * its written circle and the interpolation bound H3, #cert_arc_h). Move every
 * exact piece to its written form: two pieces of different rings, or a
 * ring's piece and the line's, that lie apart by more than the sum of their
 * bounds never meet on the way, so the winding number of each ring about a
 * point of another ring or of the line never changes, and where every H is
 * below the distance the line stays strictly inside. A ring touching itself
 * on the way changes no winding number about a point off it, so of one ring
 * it is enough that its written form is simple, decided exactly, and turns
 * as the exact ring does: the written rings are then simple, disjoint and
 * nested as the exact ones, with the line strictly inside.
 * Each written ring turns in the sense of its exact ring
 * (#cert_ring_keeps_sense); every bound the arrangement reads holds or leaves
 * a place that the exact checks of the written rings clear
 * (#buffer_cert_places_clear), and so does the test of the neighbours at
 * every written vertex (#buffer_cert_a)
 * @param[in] rings,nrings The rings as written
 * @param[in] owner The shell owning each ring, -1 for a shell
 * @param[in] cert The certificate the arrangement filled
 */
static bool
buffer_line_rings_certified(MeosArray **rings, uint32_t nrings,
  const int32_t *owner, const ArrangeCert *cert)
{
  if (cert->failed)
    return false;
  for (uint32_t r = 0; r < nrings; r++)
    if (! cert_ring_keeps_sense(rings[r], (owner[r] < 0) ? 1 : -1))
      return false;
  uint32_t (*aflags)[2] = NULL, naflags = 0;
  buffer_cert_a(rings, nrings, cert->scale, &aflags, &naflags);
  bool ok = buffer_cert_places_clear(rings, nrings, cert,
    (const uint32_t (*)[2]) aflags, naflags);
  if (aflags)
    pfree(aflags);
  return ok;
}

/**
 * @brief Return the region rings an arrangement answers bound, serialized
 * as #geo_serialize serializes the surfaces #buffer_surfaces_from_rings
 * makes of them, written at once rather than through them
 * @details Every shell its own curve polygon, its holes after it in their
 * order, one surface written alone and more as a multisurface, the box that
 * of every ring (#buffer_ring_box)
 * @param[in] rings,nrings The rings, released here unless @p NULL is returned
 * @param[in] owner The shell owning each ring, -1 for a shell, released here
 * unless @p NULL is returned
 * @param[in] srid Spatial reference identifier
 * @return @p NULL where a ring has no piece, which #buffer_ring_write does
 * not write, the rings then left to the caller
 */
static GSERIALIZED *
buffer_rings_serialize(MeosArray **rings, uint32_t nrings, int32_t *owner,
  int32_t srid)
{
  uint32_t total = 0, nshells = 0;
  for (uint32_t i = 0; i < nrings; i++)
  {
    if (rings[i]->count == 0)
      return NULL;
    total += rings[i]->count;
    if (owner[i] < 0)
      nshells++;
  }
  if (nshells == 0)
    return NULL;
  /* Where each ring's pieces are written as arcs, and the holes of each
   * shell in their order */
  bool *arc = palloc(sizeof(bool) * total);
  uint32_t *aoff = palloc(sizeof(uint32_t) * (nrings + 1));
  uint32_t *hoff = palloc0(sizeof(uint32_t) * (nrings + 1));
  uint32_t *holes = palloc(sizeof(uint32_t) * Max(nrings, 1u));
  size_t size = 8 + 4 * sizeof(float);
  if (nshells > 1)
    size += 2 * sizeof(uint32_t);
  aoff[0] = 0;
  for (uint32_t i = 0; i < nrings; i++)
  {
    const ArrangePiece *e = (const ArrangePiece *) rings[i]->elems;
    for (uint32_t k = 0; k < rings[i]->count; k++)
      arc[aoff[i] + k] = buffer_piece_writes_arc(&e[k]);
    aoff[i + 1] = aoff[i] + rings[i]->count;
    size += buffer_ring_serialized_size(rings[i], &arc[aoff[i]]);
    if (owner[i] < 0)
      size += 2 * sizeof(uint32_t);
    else
      hoff[owner[i] + 1]++;
  }
  for (uint32_t i = 0; i < nrings; i++)
    hoff[i + 1] += hoff[i];
  uint32_t *fill = palloc(sizeof(uint32_t) * Max(nrings, 1u));
  memcpy(fill, hoff, sizeof(uint32_t) * nrings);
  for (uint32_t i = 0; i < nrings; i++)
    if (owner[i] >= 0)
      holes[fill[owner[i]]++] = i;
  pfree(fill);
  GBOX box;
  box.xmin = box.ymin = INFINITY;
  box.xmax = box.ymax = -INFINITY;
  for (uint32_t i = 0; i < nrings; i++)
    buffer_ring_box(rings[i], &box);

  GSERIALIZED *g = lwalloc(size);
  lwflags_t flags = lwflags(0, 0, 0);
  FLAGS_SET_BBOX(flags, 1);
  LWSIZE_SET(g->size, size);
  gserialized2_set_srid(g, srid);
  g->gflags = lwflags_get_g2flags(flags);
  uint8_t *loc = (uint8_t *) g + 8;
  float f[4] = {next_float_down(box.xmin), next_float_up(box.xmax),
    next_float_down(box.ymin), next_float_up(box.ymax)};
  memcpy(loc, f, sizeof(f));
  loc += sizeof(f);
  if (nshells > 1)
  {
    loc = buffer_write_word(loc, MULTISURFACETYPE);
    loc = buffer_write_word(loc, nshells);
  }
  for (uint32_t i = 0; i < nrings; i++)
  {
    if (owner[i] >= 0)
      continue;
    loc = buffer_write_word(loc, CURVEPOLYTYPE);
    loc = buffer_write_word(loc, 1 + hoff[i + 1] - hoff[i]);
    loc = buffer_ring_serialize(rings[i], &arc[aoff[i]], loc);
    for (uint32_t h = hoff[i]; h < hoff[i + 1]; h++)
      loc = buffer_ring_serialize(rings[holes[h]], &arc[aoff[holes[h]]],
        loc);
  }
  assert((size_t) (loc - (uint8_t *) g) == size);
  SET_VARSIZE(g, size);
  pfree(arc); pfree(aoff); pfree(hoff); pfree(holes);
  arrange_rings_free(rings, nrings);
  pfree(owner);
  return g;
}

/*****************************************************************************
 * Buffer - the exact offset curves of polygons with round and bevel joins
 *****************************************************************************/

/* Whether a vertex of a closed walk is an end of the line the walk runs out
 * to its vertex @p end and back to its vertex 0, where a cap joins the
 * offsets: none where @p end is 0, the walk being that of a ring */
static inline bool
buffer_walk_cap(uint32_t l, uint32_t end)
{
  return end > 0 && (l == 0 || l == end);
}

/* The points where the offset of each edge of a closed walk touches the
 * circles of the distance about its start, @p ts, and its end, @p te, and
 * where @p tv is given the vertex starting each edge, the point of the
 * circle of radius zero about it, as #buffer_join_walk_offsets and
 * #buffer_mitre_walk_offsets read them. Under a square cap the two offsets
 * at each end of a line (#buffer_walk_cap) run past it by the distance
 * (#TangentPoint, member along) */
static void
buffer_walk_tangents(const POINT2D *v, uint32_t m, double radius,
  uint32_t end, EndCapStyle cap, TangentPoint *ts, TangentPoint *te,
  TangentPoint *tv)
{
  for (uint32_t k = 0; k < m; k++)
  {
    const POINT2D *a = &v[k], *b = &v[(k + 1) % m];
    ts[k] = (TangentPoint) {a->x, a->y, radius, b->x, b->y, radius, -1, 0, 0,
      NULL, NULL};
    te[k] = (TangentPoint) {a->x, a->y, radius, b->x, b->y, radius, -1, 1, 0,
      NULL, NULL};
    if (tv)
      tv[k] = (TangentPoint) {a->x, a->y, 0.0, b->x, b->y, 0.0, -1, 0, 0,
        NULL, NULL};
  }
  if (end > 0 && cap == ENDCAP_SQUARE)
  {
    te[end - 1].along = te[m - 1].along = 1;
    ts[end].along = ts[0].along = -1;
  }
  return;
}

/**
 * @brief Add to an edge array the offset curve of a closed walk with round
 * or bevel joins, every piece of it exact, as #buffer_join_ring_offsets
 * offsets a ring
 * @details A bevel join is made of common tangents of circles about the
 * vertices (#edges_add_tangent_segment), as the chords bounding the strip of
 * a segment are (#buffer_strip_offsets), the vertex being the point of the
 * circle of radius zero about it
 * @param[in] v,m Points of the walk, closed from the last to the first, no
 * point repeating the one before it
 * @param[in] radius Distance, positive
 * @param[in] join Join style, round or bevel
 * @param[in] end Vertex where the walk of a line turns back, its other end
 * being the vertex 0, or 0 for the walk of a ring (#buffer_walk_cap)
 * @param[in] cap Cap at the ends of a line, read with bevel joins
 * @param[in,out] tps The tangent points appended at @p ntp: two per edge,
 * and with bevel joins the vertex of each
 * @param[out] exts Records of the edges, in the places of @p tps
 * @param[in,out] ntp Number of tangent points
 * @param[in,out] edges Edges, appended to
 */
static void
buffer_join_walk_offsets(const POINT2D *v, uint32_t m, double radius,
  JoinStyle join, uint32_t end, EndCapStyle cap, TangentPoint *tps,
  EdgeExt *exts, uint32_t *ntp, MeosArray *edges)
{
  /* The segment and the join of each edge take two records, and three with
   * bevel joins */
  const uint32_t per = (join == JOIN_BEVEL) ? 3 : 2;
  EdgeExt *xs = &exts[*ntp];
  /* The points where the offset of each edge touches the circles about its
   * start and its end, and with bevel joins each vertex, the point of the
   * circle of radius zero about it */
  TangentPoint *ts = &tps[*ntp], *te = &tps[*ntp + m],
    *tv = &tps[*ntp + 2 * m];
  buffer_walk_tangents(v, m, radius, end, cap, ts, te,
    (join == JOIN_BEVEL) ? tv : NULL);
  *ntp += per * m;
  /* With bevel joins each point is placed once (#tangent_ends_place,
   * #tangent_point_place): the two ends of the offset of each edge are
   * also those of the chord or of the two segments through the vertex
   * before and after it, and the vertex is placed where the walk turns
   * right, the only joins passing through it */
  double (*ps)[6] = NULL, (*pe)[6] = NULL;
  if (join == JOIN_BEVEL)
  {
    ps = palloc(sizeof(double[6]) * m);
    pe = palloc(sizeof(double[6]) * m);
    for (uint32_t k = 0; k < m; k++)
    {
      if (! tangent_ends_place(&ts[k], &te[k], ps[k], pe[k]))
      {
        tangent_point_place(&ts[k], ps[k]);
        tangent_point_place(&te[k], pe[k]);
      }
    }
  }
  for (uint32_t k = 0; k < m; k++)
  {
    if (join == JOIN_BEVEL)
      edges_add_placed_segment(edges, &ts[k], &te[k], ps[k], pe[k],
        &xs[per * k]);
    else
      edges_add_tangent_segment(edges, &ts[k], &te[k], &xs[per * k]);
    uint32_t l = (k + 1) % m;
    /* Two edges along one line run on where their directions agree, the dot
     * product of the turn positive */
    int dot, turn = buffer_walk_turn(&v[k], &v[l], &v[(l + 1) % m], &dot);
    if (turn == 0 && dot > 0)
      continue;
    /* A bevel join is the chord between the two points of the vertex's
     * circle where the walk turns left, and where it turns right or back the
     * two segments from the first to the vertex and from the vertex to the
     * second: as a sum of loops the curve is then the walk, the boundary of
     * the rectangle each edge sweeps to its right and that of the triangle
     * of each left turn and its two offset ends. At an end of a line a round
     * cap is the half turn about it, and a flat or a square one the chord
     * between the two offsets */
    bool capped = buffer_walk_cap(l, end);
    if (join == JOIN_ROUND || (capped && cap == ENDCAP_ROUND))
      edges_add_tangent_arc(edges, v[l].x, v[l].y, radius, turn >= 0, &te[k],
        &ts[l], &xs[per * k + 1]);
    else if (turn > 0 || capped)
      edges_add_placed_segment(edges, &te[k], &ts[l], pe[k], ps[l],
        &xs[per * k + 1]);
    else
    {
      double pv[6];
      tangent_point_place(&tv[l], pv);
      edges_add_placed_segment(edges, &te[k], &tv[l], pe[k], pv,
        &xs[per * k + 1]);
      edges_add_placed_segment(edges, &tv[l], &ts[l], pv, ps[l],
        &xs[per * k + 2]);
    }
  }
  if (join == JOIN_BEVEL)
  {
    pfree(ps); pfree(pe);
  }
  return;
}

/* The points of a ring as the offsets walk it: turning in the sense asked
 * (#ring_area_sign, exact), a point repeating the one before it dropped,
 * closed from the last to the first, their number set in @p m */
static POINT2D *
buffer_ring_walk(const POINTARRAY *pa, bool ccw, uint32_t *m)
{
  bool reverse = (ring_area_sign(pa) > 0) != ccw;
  uint32_t n = pa->npoints;
  POINT2D *v = palloc(sizeof(POINT2D) * n);
  uint32_t k = 0;
  for (uint32_t i = 0; i + 1 < n; i++)
  {
    const POINT2D *p = getPoint2d_cp(pa, reverse ? n - 1 - i : i);
    if (k == 0 || p->x != v[k - 1].x || p->y != v[k - 1].y)
      v[k++] = *p;
  }
  while (k > 1 && v[k - 1].x == v[0].x && v[k - 1].y == v[0].y)
    k--;
  *m = k;
  return v;
}

/**
 * @brief Add to an edge array the offset curve of a ring with round or bevel
 * joins, every piece of it exact
 * @details The ring is read turning in the sense asked (#ring_area_sign,
 * exact), a point repeating the one before it dropped, and offset by the
 * distance to its right. The offset of an edge is the segment between the
 * points where the common tangent on its right touches the circles of the
 * distance about its two ends (#edges_add_tangent_segment), and the join at
 * a vertex runs from where the offset of the edge arriving touches the
 * circle about it to where that of the edge leaving does, the turn decided
 * exactly. A round join is the arc of that circle (#edges_add_tangent_arc):
 * counterclockwise where the ring turns left, clockwise where it turns
 * right, and a half turn counterclockwise where it turns back; this is the
 * convolution of the ring with the circle of the distance
 * (#buffer_join_offsets). A bevel join is the chord between those two
 * points where the ring turns left, and where it turns right or back the two
 * segments from the first to the vertex and from the vertex to the second,
 * the vertex being the point of a circle of radius zero about it, which its
 * doubles hold (#TangentPoint); as a sum of loops this curve is the ring,
 * the boundary of the rectangle each edge sweeps to its right and that of
 * the triangle of each left turn and its two offset ends, so it winds around
 * a point as many times as those pieces hold it (#buffer_polygon_offsets).
 * Where the ring runs straight on the two offsets meet at one point and
 * nothing joins them
 * @param[in] pa Points of the ring, closed, enclosing some area
 * @param[in] ccw True for a ring turning counterclockwise
 * @param[in] radius Distance, positive
 * @param[in] join Join style, round or bevel
 * @param[in,out] tps The tangent points appended at @p ntp: two per edge,
 * and with bevel joins the vertex of each
 * @param[out] exts Records of the edges, in the places of @p tps
 * @param[in,out] ntp Number of tangent points
 * @param[in,out] edges Edges, appended to
 */
static void
buffer_join_ring_offsets(const POINTARRAY *pa, bool ccw, double radius,
  JoinStyle join, TangentPoint *tps, EdgeExt *exts, uint32_t *ntp,
  MeosArray *edges)
{
  uint32_t m;
  POINT2D *v = buffer_ring_walk(pa, ccw, &m);
  buffer_join_walk_offsets(v, m, radius, join, 0, ENDCAP_ROUND, tps, exts,
    ntp, edges);
  pfree(v);
  return;
}

/* The corners of a mitre join at a vertex, as #buffer_mitre_walk_offsets
 * joins the offsets there */
typedef enum
{
  MITRE_JOIN_NONE,    /**< The walk runs straight on: nothing */
  MITRE_JOIN_CHORD,   /**< The chord between the two offsets (#MITRE_BEVEL) */
  MITRE_JOIN_ARC,     /**< The half turn about the end of a line, its round
                           cap */
  MITRE_JOIN_SPOKES,  /**< The two segments through the vertex where the
                           walk turns right */
  MITRE_JOIN_CORNER   /**< The two offsets end at a corner (#ExactMitre),
                           the cut between them where it is cut */
} MitreJoin;

/**
 * @brief Add to an edge array the offset curve of a closed walk with mitre
 * joins, every piece of it exact, as #buffer_join_walk_offsets offsets it
 * with bevel joins
 * @details Where the walk turns left or back the corner piece reaches the
 * crossing M of the two offsets while it lies within the limit times the
 * distance of the vertex, the two offsets then ending at M, and else the
 * line square to the bisector at that distance cuts it, the two offsets
 * then ending where it cuts them and the cut joining them; where the cut
 * falls behind the chord between the two offsets the join is that chord, as
 * GEOS writes it (#mitre_corner_kind). Each such end is a corner, a tangent
 * point holding the fields of the point of its offset it replaces, which fix
 * its line, and the join it ends (#ExactMitre), placed exactly in the
 * tower of the two offsets (#tower_point_mitre). Where the walk turns right
 * the join runs through the vertex as with bevel joins. As a sum of loops
 * the curve is then the walk, the boundary of the rectangle each edge sweeps
 * to its right and that of each corner piece, so it winds around a point as
 * many times as those pieces hold it
 * @param[in] v,m Points of the walk, closed from the last to the first, no
 * point repeating the one before it
 * @param[in] radius Distance, positive
 * @param[in] limit The mitre limit, positive
 * @param[in] end,cap The ends of a line and their cap, as
 * #buffer_join_walk_offsets reads them
 * @param[in,out] tps The tangent points appended at @p ntp: five per edge,
 * the two ends of its offset, its vertex and the two corners there
 * @param[out] exts Records of the edges, three in the place of each corner
 * @param[in,out] ntp Number of tangent points
 * @param[in,out] mts The corners appended at @p nmt, one per vertex
 * @param[in,out] nmt Number of corners
 * @param[in,out] edges Edges, appended to
 * @return False where the cut of a corner is not told, nothing then
 * appended
 */
static bool
buffer_mitre_walk_offsets(const POINT2D *v, uint32_t m, double radius,
  double limit, uint32_t end, EndCapStyle cap, TangentPoint *tps,
  EdgeExt *exts, uint32_t *ntp, ExactMitre *mts, uint32_t *nmt,
  MeosArray *edges)
{
  TangentPoint *ts = &tps[*ntp], *te = &tps[*ntp + m],
    *tv = &tps[*ntp + 2 * m], *cin = &tps[*ntp + 3 * m],
    *cout = &tps[*ntp + 4 * m];
  ExactMitre *mt = &mts[*nmt];
  /* The offset of each edge and its join take at most three records */
  EdgeExt *xs = &exts[3 * *nmt];
  buffer_walk_tangents(v, m, radius, end, cap, ts, te, tv);
  /* The join at each vertex l, between edge k arriving and edge l leaving,
   * decided before the offsets, whose ends it fixes */
  MitreJoin *join = palloc(sizeof(MitreJoin) * m);
  for (uint32_t l = 0; l < m; l++)
  {
    uint32_t k = (l + m - 1) % m;
    if (buffer_walk_cap(l, end))
    {
      join[l] = (cap == ENDCAP_ROUND) ? MITRE_JOIN_ARC : MITRE_JOIN_CHORD;
      continue;
    }
    int dot, turn = buffer_walk_turn(&v[k], &v[l], &v[(l + 1) % m], &dot);
    if (turn < 0)
    {
      join[l] = MITRE_JOIN_SPOKES;
      continue;
    }
    if (turn == 0)
    {
      /* A ring turning back is joined by the chord, as GEOS joins it */
      join[l] = (dot < 0) ? MITRE_JOIN_CHORD : MITRE_JOIN_NONE;
      continue;
    }
    int kind = mitre_corner_kind(&te[k], &ts[l], limit);
    if (kind < 0)
    {
      pfree(join);
      return false;
    }
    if (kind == MITRE_BEVEL)
    {
      join[l] = MITRE_JOIN_CHORD;
      continue;
    }
    join[l] = MITRE_JOIN_CORNER;
    mt[l] = (ExactMitre) {&te[k], &ts[l], limit, (MitreKind) kind};
    cin[l] = te[k];
    cin[l].mitre = &mt[l];
    cout[l] = ts[l];
    cout[l].mitre = &mt[l];
  }
  *ntp += 5 * m;
  *nmt += m;
  /* Each point is placed once, as #buffer_join_walk_offsets places those of
   * a bevel join: the two ends of the offset of each edge, a corner where
   * one replaces an end, the two corners of an uncut join being one point */
  double (*ps)[6] = palloc(sizeof(double[6]) * m);
  double (*pe)[6] = palloc(sizeof(double[6]) * m);
  for (uint32_t k = 0; k < m; k++)
  {
    uint32_t l = (k + 1) % m;
    if ((join[k] != MITRE_JOIN_CORNER || join[l] != MITRE_JOIN_CORNER) &&
        ! tangent_ends_place(&ts[k], &te[k], ps[k], pe[k]))
    {
      tangent_point_place(&ts[k], ps[k]);
      tangent_point_place(&te[k], pe[k]);
    }
  }
  for (uint32_t l = 0; l < m; l++)
  {
    if (join[l] != MITRE_JOIN_CORNER)
      continue;
    uint32_t k = (l + m - 1) % m;
    tangent_point_place(&cin[l], pe[k]);
    if (mt[l].kind == MITRE_POINT)
      memcpy(ps[l], pe[k], sizeof(double[6]));
    else
      tangent_point_place(&cout[l], ps[l]);
  }
  for (uint32_t k = 0; k < m; k++)
  {
    uint32_t l = (k + 1) % m;
    const TangentPoint *from = (join[k] == MITRE_JOIN_CORNER) ? &cout[k] :
      &ts[k];
    const TangentPoint *to = (join[l] == MITRE_JOIN_CORNER) ? &cin[l] :
      &te[k];
    edges_add_placed_segment(edges, from, to, ps[k], pe[k], &xs[3 * k]);
    double pv[6];
    switch (join[l])
    {
      case MITRE_JOIN_CHORD:
        edges_add_placed_segment(edges, &te[k], &ts[l], pe[k], ps[l],
          &xs[3 * k + 1]);
        break;
      case MITRE_JOIN_ARC:
        edges_add_tangent_arc(edges, v[l].x, v[l].y, radius, true, &te[k],
          &ts[l], &xs[3 * k + 1]);
        break;
      case MITRE_JOIN_SPOKES:
        tangent_point_place(&tv[l], pv);
        edges_add_placed_segment(edges, &te[k], &tv[l], pe[k], pv,
          &xs[3 * k + 1]);
        edges_add_placed_segment(edges, &tv[l], &ts[l], pv, ps[l],
          &xs[3 * k + 2]);
        break;
      case MITRE_JOIN_CORNER:
        /* The cut between the two corners; the crossing joins nothing */
        if (mt[l].kind != MITRE_POINT)
          edges_add_placed_segment(edges, &cin[l], &cout[l], pe[k], ps[l],
            &xs[3 * k + 1]);
        break;
      default:
        break;
    }
  }
  pfree(join); pfree(ps); pfree(pe);
  return true;
}

/**
 * @brief Add to an edge array the offset curve of a ring with mitre joins,
 * every piece of it exact, the ring read as #buffer_join_ring_offsets reads
 * it (#buffer_mitre_walk_offsets)
 * @return False where the cut of a corner is not told
 */
static bool
buffer_mitre_ring_offsets(const POINTARRAY *pa, bool ccw, double radius,
  double limit, TangentPoint *tps, EdgeExt *exts, uint32_t *ntp,
  ExactMitre *mts, uint32_t *nmt, MeosArray *edges)
{
  uint32_t m;
  POINT2D *v = buffer_ring_walk(pa, ccw, &m);
  bool ok = buffer_mitre_walk_offsets(v, m, radius, limit, 0, ENDCAP_ROUND,
    tps, exts, ntp, mts, nmt, edges);
  pfree(v);
  return ok;
}

/**
 * @brief Add to an edge array the boundary of the strip of a segment, the
 * points within a distance of its line whose projection falls on it, every
 * piece of it exact
 * @details The strip is bounded counterclockwise by the offset of the
 * segment to its right from its start to its end, the chord of the circle
 * about the end between the points where the two offsets touch it, the
 * offset to its left back to the start and the chord of the circle about
 * the start: two common tangents of the circles of the distance about its
 * ends and two chords (#edges_add_tangent_segment), its four corners the
 * points where those tangents touch the circles, which the input doubles
 * and the distance fix. Stretched by the distance past an end, the square
 * cap there, the two corners at that end lie past those points by the
 * distance along the segment (#TangentPoint, member along), and the chord
 * between them is the tangent of the circle about the end across the
 * segment
 * @param[in] a,b Ends of the segment, distinct
 * @param[in] radius Distance, positive
 * @param[in] sa,sb Whether the strip is stretched past @p a, past @p b
 * @param[in,out] tps The tangent points, four appended at @p ntp
 * @param[in,out] ntp Number of tangent points
 * @param[in,out] edges Edges, appended to
 */
static void
buffer_strip_offsets(const POINT2D *a, const POINT2D *b, double radius,
  bool sa, bool sb, TangentPoint *tps, uint32_t *ntp, MeosArray *edges)
{
  TangentPoint *t = &tps[*ntp];
  t[0] = (TangentPoint) {a->x, a->y, radius, b->x, b->y, radius, -1, 0,
    sa ? -1 : 0, NULL, NULL};
  t[1] = (TangentPoint) {a->x, a->y, radius, b->x, b->y, radius, -1, 1,
    sb ? 1 : 0, NULL, NULL};
  t[2] = (TangentPoint) {a->x, a->y, radius, b->x, b->y, radius, 1, 1,
    sb ? 1 : 0, NULL, NULL};
  t[3] = (TangentPoint) {a->x, a->y, radius, b->x, b->y, radius, 1, 0,
    sa ? -1 : 0, NULL, NULL};
  *ntp += 4;
  for (int k = 0; k < 4; k++)
    edges_add_tangent_segment(edges, &t[k], &t[(k + 1) % 4], NULL);
  return;
}

/**
 * @brief Return the walk of a line out to its end and back to its start, a
 * point repeating the one before it dropped, as #buffer_ring_walk returns
 * that of a ring
 * @param[in] pa Points of the line
 * @param[out] m Number of points left, which come first: the way back,
 * from the point before the end to the one after the start, follows them, so
 * the walk holds 2 m - 2 where m is at least 2
 * @param[out] closed Whether the line ends where it starts
 */
static POINT2D *
buffer_line_walk(const POINTARRAY *pa, uint32_t *m, bool *closed)
{
  uint32_t n = pa->npoints, c = 0;
  POINT2D *v = palloc(sizeof(POINT2D) * Max(2 * n, 1u));
  for (uint32_t i = 0; i < n; i++)
  {
    const POINT2D *p = getPoint2d_cp(pa, i);
    if (c == 0 || p->x != v[c - 1].x || p->y != v[c - 1].y)
      v[c++] = *p;
  }
  for (uint32_t k = 1; k + 1 < c; k++)
    v[2 * c - 2 - k] = v[k];
  *m = c;
  *closed = c > 2 && v[0].x == v[c - 1].x && v[0].y == v[c - 1].y;
  return v;
}

/**
 * @brief Add to an edge array the offset curve of a line with round joins
 * and round, flat or square caps, every piece of it exact, as
 * #buffer_join_ring_offsets offsets a ring
 * @details The line is walked out to its end and back to its start, a point
 * repeating the one before it dropped: a closed walk turning back about each
 * end, offset by the distance to its right (#buffer_join_walk_offsets). Its
 * offsets run along both sides of the line, and its half turn about each end
 * is the round cap. The curve winds around a point once for every stretch of
 * the line within the distance of it, so the points it winds around at least
 * once are the buffer, however the line crosses itself.
 *
 * A flat cap leaves out the half disc about an end, which a curve turning
 * back by a chord there would take from the stretch holding that end even
 * where the disc about the vertex before it covers the point. The buffer
 * with flat caps is the union of the strips of the two end segments
 * (#buffer_strip_offsets) and the buffer with round caps of the line
 * between them, from its second point to the one before its last, whose
 * caps are the discs of the joins at those points: each a curve winding
 * around a point it covers a positive number of times, so the points they
 * wind around at least once are the buffer. A line of three points has the
 * circle about its middle point for that buffer, the two half turns between
 * the points where the offsets of the first strip touch it, and a line of
 * two the one strip. A square cap stretches each end strip by the distance
 * past the end of the line. A closed line has no end, so its walk stands
 * whatever the cap
 * @param[in] pa Points of the line
 * @param[in] radius Distance, positive
 * @param[in] cap Cap at the two ends
 * @param[in,out] tps The tangent points, at most four per point of the line
 * appended at @p ntp
 * @param[out] exts Records of the edges, in the places of @p tps
 * @param[in,out] ntp Number of tangent points
 * @param[in,out] edges Edges, appended to
 * @return False where the line has fewer than two distinct points, nothing
 * then appended
 */
static bool
buffer_round_line_offsets(const POINTARRAY *pa, double radius,
  EndCapStyle cap, TangentPoint *tps, EdgeExt *exts, uint32_t *ntp,
  MeosArray *edges)
{
  uint32_t m;
  bool closed;
  POINT2D *v = buffer_line_walk(pa, &m, &closed);
  if (m < 2)
  {
    pfree(v);
    return false;
  }
  if (cap != ENDCAP_ROUND && ! closed)
  {
    bool sq = (cap == ENDCAP_SQUARE);
    const TangentPoint *t = &tps[*ntp];
    buffer_strip_offsets(&v[0], &v[1], radius, sq, sq && m == 2, tps, ntp,
      edges);
    if (m > 2)
      buffer_strip_offsets(&v[m - 2], &v[m - 1], radius, false, sq, tps, ntp,
        edges);
    if (m == 3)
    {
      /* The circle about the middle point, two half turns between the points
       * where the offsets of the first strip touch it, as every edge of the
       * arrangement ends at such points */
      edges_add_tangent_arc(edges, v[1].x, v[1].y, radius, true, &t[1], &t[2],
        NULL);
      edges_add_tangent_arc(edges, v[1].x, v[1].y, radius, true, &t[2], &t[1],
        NULL);
    }
    else if (m > 3)
    {
      /* The line from its second point to the one before its last, out and
       * back */
      POINT2D *u = &v[1];
      uint32_t n2 = m - 2;
      for (uint32_t k = 1; k + 1 < n2; k++)
        u[2 * n2 - 2 - k] = u[k];
      buffer_join_walk_offsets(u, 2 * n2 - 2, radius, JOIN_ROUND, 0,
        ENDCAP_ROUND, tps, exts, ntp, edges);
    }
    pfree(v);
    return true;
  }
  buffer_join_walk_offsets(v, 2 * m - 2, radius, JOIN_ROUND, 0, ENDCAP_ROUND,
    tps, exts, ntp, edges);
  pfree(v);
  return true;
}

/**
 * @brief Return whether the written ends of every segment between tangent
 * points lie strictly on the side of the edge offset at each that its
 * tangent point takes, which #cross_product_sign decides exactly on the
 * doubles, as #buffer_piece_writes_arc reads the written points of a piece:
 * both ends of an offset on the side of the one edge it offsets, each end of
 * a chord across an end of a strip (#buffer_strip_offsets) on its own side,
 * a corner of a square cap lying to the side of its point on the circle
 * @details An end is the tangent point rounded to doubles. Where the distance
 * falls below the rounding of the coordinates of an edge, its end rounds onto
 * the edge or across it, and no ring written in doubles holds the edge
 * strictly inside
 * @param[in] edges Edges of the offset curves
 */
static bool
buffer_offsets_keep_their_side(const MeosArray *edges)
{
  const Edge *e = (const Edge *) edges->elems;
  for (uint32_t k = 0; k < edges->count; k++)
  {
    if (e[k].etype != EDGE_POLYSEG || ! e[k].ext->from)
      continue;
    const TangentPoint *f = e[k].ext->from, *t = e[k].ext->to;
    if (cross_product_sign(f->c1x, f->c1y, f->c2x, f->c2y, f->c1x, f->c1y,
          e[k].x1, e[k].y1) != f->side ||
        cross_product_sign(t->c1x, t->c1y, t->c2x, t->c2y, t->c1x, t->c1y,
          e[k].x2, e[k].y2) != t->side)
      return false;
  }
  return true;
}

/**
 * @brief Return the rings bounding the buffer of a line or a multiline with
 * round joins and round, flat or square caps, the region the exact offset
 * curves of its lines wind around, as #buffer_join_member_rings answers a
 * polygon
 * @details Every line is offset out and back (#buffer_round_line_offsets),
 * and the buffers of the lines of a multiline are united in one arrangement
 * (#arrange_wound_tangent_surfaces). Where an offset segment is written on
 * or across the edge it offsets (#buffer_offsets_keep_their_side) the region
 * is left unanswered
 * @param[in] geom Line or multiline
 * @param[in] radius Distance, positive
 * @param[in] cap Cap at the ends of every line
 * @param[out] rings,nrings,owner The rings bounding the buffer and the shell
 * owning each, as #arrange_wound_tangent_surfaces answers them
 * @param[out] answered Whether the arrangement answers the region
 * @return False for another type or a line of fewer than two distinct
 * points, which the caller answers otherwise; true with @p answered false
 * where the arrangement leaves the region unanswered
 */
static bool
buffer_round_line_rings(const LWGEOM *geom, double radius, EndCapStyle cap,
  MeosArray ***rings, uint32_t *nrings, int32_t **owner, bool *answered)
{
  assert(geom); assert(radius > 0.0); assert(answered);
  *answered = false;
  if (lwgeom_is_empty(geom) ||
      (geom->type != LINETYPE && geom->type != MULTILINETYPE))
    return false;
  const LWGEOM *const *parts = &geom;
  uint32_t nparts = 1;
  if (geom->type == MULTILINETYPE)
  {
    parts = (const LWGEOM *const *) ((const LWCOLLECTION *) geom)->geoms;
    nparts = ((const LWCOLLECTION *) geom)->ngeoms;
  }
  uint32_t total = 0;
  for (uint32_t i = 0; i < nparts; i++)
  {
    if (parts[i]->type != LINETYPE || lwgeom_is_empty(parts[i]))
      return false;
    total += ((const LWLINE *) parts[i])->points->npoints;
  }
  /* Two tangent points for every edge of the walk out and back */
  TangentPoint *tps = palloc(sizeof(TangentPoint) * 4 * Max(total, 1u));
  EdgeExt *exts = palloc(sizeof(EdgeExt) * 4 * Max(total, 1u));
  /* An offset segment and at most one arc for every edge of the walk */
  MeosArray *edges = meos_array_create(sizeof(Edge));
  edge_array_reserve(edges, 4 * (size_t) total);
  uint32_t ntp = 0;
  bool found = true;
  for (uint32_t i = 0; i < nparts && found; i++)
    found = buffer_round_line_offsets(((const LWLINE *) parts[i])->points,
      radius, cap, tps, exts, &ntp, edges);
  /* The rounding certificate of the rings as written, its margin read off
   * the largest coordinate they can be written at, the line's plus the
   * distance */
  GBOX gb;
  if (geom->bbox)
    gb = *geom->bbox;
  else
    lwgeom_calculate_gbox(geom, &gb);
  ArrangeCert cert;
  memset(&cert, 0, sizeof(ArrangeCert));
  cert.scale = Max(Max(fabs(gb.xmin), fabs(gb.xmax)),
    Max(fabs(gb.ymin), fabs(gb.ymax))) + radius;
  cert.radius = radius;
  bool arranged = found && buffer_offsets_keep_their_side(edges) &&
    arrange_wound_tangent_surfaces(edges, rings, nrings, owner,
      &cert) == ARR_ANSWERED;
  if (arranged)
  {
    *answered = *nrings > 0 &&
      buffer_line_rings_certified(*rings, *nrings, *owner, &cert);
    if (! *answered)
    {
      arrange_rings_free(*rings, *nrings);
      if (*owner)
        pfree(*owner);
    }
  }
  if (cert.places)
    pfree(cert.places);
  edge_array_destroy(edges);
  pfree(tps); pfree(exts);
  return found;
}

/*
 * Order two points by x then y, for #buffer_point_circles to drop a point
 * repeating another
 */
static int
buffer_point2d_cmp(const void *a, const void *b)
{
  const POINT2D *p = (const POINT2D *) a, *q = (const POINT2D *) b;
  if (p->x != q->x)
    return (p->x < q->x) ? -1 : 1;
  if (p->y != q->y)
    return (p->y < q->y) ? -1 : 1;
  return 0;
}

/* An element of the walk of a curve: a segment from p[0] to p[2], an arc
 * from p[0] through p[1] to p[2], or the half circle on the diameter from
 * p[0] to p[2] turning counterclockwise (half 1) or clockwise (half -1), in
 * the order the walk runs it */
typedef struct
{
  bool arc;
  int half;
  double p[3][2];
} BufferWalkElem;

/* The sense an arc element of a walk turns in, decided exactly: 1
 * counterclockwise, -1 clockwise; a half circle turns the way it is
 * given, and an arc of three points the way its middle stands from its
 * chord (#cross_product_sign), as #arc_turns_ccw reads an arc edge */
static inline int
buffer_walk_arc_sense(const BufferWalkElem *e)
{
  if (e->half)
    return e->half;
  return cross_product_sign(e->p[0][0], e->p[0][1], e->p[1][0], e->p[1][1],
    e->p[0][0], e->p[0][1], e->p[2][0], e->p[2][1]);
}

/*
 * Append the elements of a line, a circular string or a compound curve to
 * the walk of a curve, a point repeating the one before it dropped: a whole
 * circle, an arc whose ends are one point, is its two halves on the diameter
 * from that point to its middle, both counterclockwise; false for another
 * type
 */
static bool
buffer_curve_elems(const LWGEOM *geom, BufferWalkElem *elems, uint32_t *n)
{
  if (lwgeom_is_empty(geom))
    return true;
  if (geom->type == COMPOUNDTYPE)
  {
    const LWCOMPOUND *c = (const LWCOMPOUND *) geom;
    for (uint32_t i = 0; i < c->ngeoms; i++)
      if (! buffer_curve_elems(c->geoms[i], elems, n))
        return false;
    return true;
  }
  if (geom->type != LINETYPE && geom->type != CIRCSTRINGTYPE)
    return false;
  const POINTARRAY *pa = (geom->type == LINETYPE) ?
    ((const LWLINE *) geom)->points : ((const LWCIRCSTRING *) geom)->points;
  if (geom->type == LINETYPE)
  {
    for (uint32_t i = 0; i + 1 < pa->npoints; i++)
    {
      const POINT2D *a = getPoint2d_cp(pa, i), *b = getPoint2d_cp(pa, i + 1);
      if (a->x == b->x && a->y == b->y)
        continue;
      BufferWalkElem *e = &elems[(*n)++];
      e->arc = false;
      e->half = 0;
      e->p[0][0] = a->x; e->p[0][1] = a->y;
      e->p[1][0] = e->p[1][1] = 0.0;
      e->p[2][0] = b->x; e->p[2][1] = b->y;
    }
    return true;
  }
  for (uint32_t i = 0; i + 2 < pa->npoints; i += 2)
  {
    const POINT2D *a = getPoint2d_cp(pa, i), *m = getPoint2d_cp(pa, i + 1),
      *b = getPoint2d_cp(pa, i + 2);
    if (a->x == b->x && a->y == b->y)
    {
      if (a->x == m->x && a->y == m->y)
        continue;
      const POINT2D *h[3] = {a, m, a};
      for (int k = 0; k < 2; k++)
      {
        BufferWalkElem *e = &elems[(*n)++];
        e->arc = true;
        e->half = 1;
        e->p[0][0] = h[k]->x; e->p[0][1] = h[k]->y;
        e->p[1][0] = e->p[1][1] = 0.0;
        e->p[2][0] = h[k + 1]->x; e->p[2][1] = h[k + 1]->y;
      }
      continue;
    }
    /* Three points on one line are the segments through them */
    if (cross_product_sign(a->x, a->y, m->x, m->y, a->x, a->y, b->x,
          b->y) == 0)
    {
      const POINT2D *q[3] = {a, m, b};
      for (int k = 0; k < 2; k++)
      {
        if (q[k]->x == q[k + 1]->x && q[k]->y == q[k + 1]->y)
          continue;
        BufferWalkElem *e = &elems[(*n)++];
        e->arc = false;
        e->half = 0;
        e->p[0][0] = q[k]->x; e->p[0][1] = q[k]->y;
        e->p[1][0] = e->p[1][1] = 0.0;
        e->p[2][0] = q[k + 1]->x; e->p[2][1] = q[k + 1]->y;
      }
      continue;
    }
    BufferWalkElem *e = &elems[(*n)++];
    e->arc = true;
    e->half = 0;
    e->p[0][0] = a->x; e->p[0][1] = a->y;
    e->p[1][0] = m->x; e->p[1][1] = m->y;
    e->p[2][0] = b->x; e->p[2][1] = b->y;
  }
  return true;
}

/*
 * Return the number of points of a curve, which bounds the number of the
 * elements of its walk
 */
static uint32_t
buffer_curve_npoints(const LWGEOM *geom)
{
  if (lwgeom_is_empty(geom))
    return 0;
  if (geom->type == LINETYPE)
    return ((const LWLINE *) geom)->points->npoints;
  if (geom->type == CIRCSTRINGTYPE)
    return ((const LWCIRCSTRING *) geom)->points->npoints;
  uint32_t n = 0;
  if (geom->type == COMPOUNDTYPE || geom->type == MULTICURVETYPE)
  {
    const LWCOLLECTION *c = (const LWCOLLECTION *) geom;
    for (uint32_t i = 0; i < c->ngeoms; i++)
      n += buffer_curve_npoints(c->geoms[i]);
  }
  return n;
}

/*
 * Set the input arc of an element of a walk, its circle in doubles read
 * (#exact_arc_bound), which the ends of its offset read: the start of the
 * element is the start of the arc, a half the walk reverses included, so the
 * sweep of the arc is the element's only where its half turns
 * counterclockwise
 */
static void
buffer_walk_arc(const BufferWalkElem *w, ExactArc *ea)
{
  double box[4];
  exact_arc_set(ea, w->p[0], w->half ? NULL : w->p[1], w->p[2], box);
  return;
}

/**
 * @brief Add to an edge array the offset curve of the walk of a curve with
 * round joins and round caps, every piece of it exact, as
 * #buffer_join_walk_offsets offsets the walk of a line
 * @details The curve is walked out to its end and back to its start, a
 * closed walk turning back about each end, and offset by the distance to its
 * right. A segment is offset by the segment between the points where the
 * common tangent on its right touches the circles of the distance about its
 * ends (#edges_add_tangent_segment); an arc by the arc about its centre of
 * radius R plus the distance where it runs counterclockwise, its right then
 * lying outside it, and R minus the distance where it runs clockwise, between
 * the points of the circles of the distance about its ends on the lines
 * through its centre (#edges_add_offset_arc). The join at a point is the arc
 * of the circle about it from where the offset arriving touches it to where
 * the one leaving does (#edges_add_tangent_arc), counterclockwise where the
 * walk turns left or back, clockwise where it turns right, and none where it
 * runs on, the turn decided exactly (#walk_turn_sign): the convolution of
 * the walk with the circle of the distance
 * @return False where a turn is not told, nothing then usable
 */
static bool
buffer_round_curve_offsets(const BufferWalkElem *w, uint32_t m,
  double radius, TangentPoint *tps, ExactArc *arcs, uint32_t *ntp,
  MeosArray *edges)
{
  TangentPoint *ts = &tps[*ntp], *te = &tps[*ntp + m];
  ExactArc *ea = &arcs[*ntp / 2];
  *ntp += 2 * m;
  for (uint32_t k = 0; k < m; k++)
  {
    const double *a = w[k].p[0], *mid = w[k].p[1], *b = w[k].p[2];
    if (! w[k].arc)
    {
      ts[k] = (TangentPoint) {a[0], a[1], radius, b[0], b[1], radius, -1, 0,
        0, NULL, NULL};
      te[k] = (TangentPoint) {a[0], a[1], radius, b[0], b[1], radius, -1, 1,
        0, NULL, NULL};
      edges_add_tangent_segment(edges, &ts[k], &te[k], NULL);
      continue;
    }
    /* The right of an arc running counterclockwise lies outside it */
    bool ccw = buffer_walk_arc_sense(&w[k]) > 0;
    int side = ccw ? 1 : -1;
    /* The input arc and its circle in doubles (#exact_arc_bound), which
     * the ends of its offset read */
    buffer_walk_arc(&w[k], &ea[k]);
    ts[k] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, side, 0,
      0, &ea[k], NULL};
    te[k] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, side, 1,
      0, &ea[k], NULL};
    edges_add_offset_arc(edges, ccw, &ts[k], &te[k]);
  }
  for (uint32_t k = 0; k < m; k++)
  {
    uint32_t l = (k + 1) % m;
    const double *in[3] = {w[k].p[0], w[k].p[1], w[k].p[2]};
    const double *out[3] = {w[l].p[0], w[l].p[1], w[l].p[2]};
    int dot;
    /* The kind of each element, as #walk_turn_sign reads it */
    int kin = w[k].arc ? (w[k].half ? 2 * w[k].half : 1) : 0;
    int kout = w[l].arc ? (w[l].half ? 2 * w[l].half : 1) : 0;
    int turn = walk_turn_sign(in, kin, out, kout, &dot);
    if (turn == 2)
      return false;
    /* Running on, the two offsets meet at one point and no arc joins them */
    if (turn == 0 && dot > 0)
      continue;
    edges_add_tangent_arc(edges, w[k].p[2][0], w[k].p[2][1], radius,
      turn >= 0, &te[k], &ts[l], NULL);
  }
  return true;
}

/* Append to the @p n elements of the walk of a curve the way back, each
 * element reversed, from the last to the first */
static void
buffer_curve_walk_back(BufferWalkElem *w, uint32_t n)
{
  for (uint32_t k = 0; k < n; k++)
  {
    BufferWalkElem *f = &w[2 * n - 1 - k];
    *f = w[k];
    memcpy(f->p[0], w[k].p[2], sizeof(double[2]));
    memcpy(f->p[2], w[k].p[0], sizeof(double[2]));
    f->half = - w[k].half;
  }
  return;
}

/**
 * @brief Add to an edge array the boundary of the strip of an arc whose
 * radius R the distance r exceeds, every piece of it exact
 * @details The segment normal to the arc of half length r runs through the
 * centre C of the arc, so the strip is two sectors with their apex at C: of
 * radius R + r over the sweep of the arc, and of radius r - R over the
 * opposite sweep. Each is bounded counterclockwise by its two radii and its
 * arc about C, the offset of the arc away from C for the first and the one
 * toward C, which runs on the far side of C, for the second
 * (#edges_add_offset_arc), C a point of the root of the circle
 * (#TangentPoint, member k 2); an arc of a half turn has its two radii on one
 * line and the union of its two half discs is bounded by one curve along it.
 * Stretched by r past an end, the square cap
 * there, the rectangle between the ends of the two offsets there and those
 * ends pushed by r along the tangent of the circle is added, turning
 * counterclockwise too. Each of these curves winds once around the points
 * it bounds and around no other point
 * @param[in] ea The input arc, its circle read (#exact_arc_bound)
 * @param[in] ccw Whether the arc runs counterclockwise
 * @param[in] radius Distance, positive
 * @param[in] at Whether the distance is the radius R of the arc: the offset
 * toward C is then C itself, so the strip is the sector of the sweep alone
 * and C the corner of a square cap there
 * @param[in] sa,sb Whether the strip is stretched past the start, past the
 * end
 * @param[in,out] tps The tangent points, at most thirteen appended at @p ntp
 * @param[in,out] ntp Number of tangent points
 * @param[in,out] edges Edges, appended to
 */
static void
buffer_arc_strip_past_centre(const ExactArc *ea, bool ccw, double radius,
  bool at, bool sa, bool sb, TangentPoint *tps, uint32_t *ntp,
  MeosArray *edges)
{
  const double *a = ea->s, *mid = ea->m;
  TangentPoint *t = &tps[*ntp];
  uint32_t n = 0;
  /* C, then the ends of the two offsets at the end of the arc, the second
   * and third points as #buffer_elem_strip_offsets states them, then those
   * at its start */
  TangentPoint *c = &t[n++], *eo = &t[n++], *ei = &t[n++], *so = &t[n++],
    *si = &t[n++];
  *c = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0,
    0, 2, 0, ea, NULL};
  *eo = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0,
    1, 1, 0, ea, NULL};
  *ei = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -1, 1, 0,
    ea, NULL};
  *so = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0,
    1, 0, 0, ea, NULL};
  *si = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -1, 0, 0,
    ea, NULL};
  /* The ends in the counterclockwise order of the arc */
  const TangentPoint *po = ccw ? so : eo, *qo = ccw ? eo : so;
  const TangentPoint *pi = ccw ? si : ei, *qi = ccw ? ei : si;
  /* An arc of a half turn, the half circle on its diameter or an arc whose
   * middle sees its chord at a right angle, (s - m).(e - m) = 0 as
   * #cert_arc_minor reads it, has its two radii on one line through C, and
   * the union of its two half discs is bounded by one curve along that line:
   * the outer offset, the line to the inner one, which runs on the far side
   * of C, and the line back */
  const double *e = ea->e;
  bool diameter = ! at && (ea->half ||
    certa_sum2_sign(a[0], mid[0], e[0], mid[0], a[1], mid[1], e[1],
      mid[1]) == 0);
  if (diameter)
  {
    edges_add_offset_arc(edges, true, po, qo);
    edges_add_tangent_segment(edges, qo, pi, NULL);
    edges_add_offset_arc(edges, true, pi, qi);
    edges_add_tangent_segment(edges, qi, po, NULL);
  }
  else
  {
    /* The sector of the sweep, and the one of the opposite sweep */
    edges_add_tangent_segment(edges, c, po, NULL);
    edges_add_offset_arc(edges, true, po, qo);
    edges_add_tangent_segment(edges, qo, c, NULL);
    if (! at)
    {
      edges_add_tangent_segment(edges, c, pi, NULL);
      edges_add_offset_arc(edges, true, pi, qi);
      edges_add_tangent_segment(edges, qi, c, NULL);
    }
  }
  for (int8_t k = 0; k < 2; k++)
  {
    if (! (k ? sb : sa))
      continue;
    /* Out of the curve along the tangent: counterclockwise past the end of
     * an arc running so, clockwise past its start */
    int8_t along = (int8_t) ((k ? 1 : -1) * (ccw ? 1 : -1));
    TangentPoint *u = &t[n++], *up = &t[n++], *vp = &t[n++], *v = &t[n++];
    *u = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, 1, k, 0,
      ea, NULL};
    *up = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, 1, k,
      along, ea, NULL};
    *vp = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -1, k,
      along, ea, NULL};
    *v = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -1, k, 0,
      ea, NULL};
    /* From the end away from C past the cap and back: counterclockwise where
     * the cap lies counterclockwise of the line through the end and C */
    TangentPoint *r[4] = {u, up, vp, at ? c : v};
    for (int i = 0; i < 4; i++)
    {
      if (along > 0)
        edges_add_tangent_segment(edges, r[i], r[(i + 1) % 4], NULL);
      else
        edges_add_tangent_segment(edges, r[(i + 1) % 4], r[i], NULL);
    }
  }
  *ntp += n;
  return;
}

static int buffer_arc_radius_cmp(const BufferWalkElem *w, double radius);

/**
 * @brief Add to an edge array the boundary of the strip of an arc, the
 * points the segment normal to it of half length the distance sweeps, every
 * piece of it exact: the sibling of #buffer_strip_offsets for an arc
 * @details The strip is bounded counterclockwise by the offset of the arc
 * to its right from its start to its end (#edges_add_offset_arc), the
 * segment from there to the offset to its left on the line through the end
 * and the centre C of the arc, that offset back to the start and the segment
 * on the line through the start and C: every point of them of the one root
 * of the circle of the arc (#TangentPoint, member arc). Stretched by the
 * distance past an end, the square cap there, the segment across moves past
 * the end by the distance along the tangent of the circle there and two
 * segments along that tangent join it to the offsets (#TangentPoint, member
 * along). Where the distance exceeds the radius R of the arc, the normal
 * segment sweeps through C into the points beyond it, which no one curve
 * winds around once with the rest of the strip: the strip is then two
 * sectors about C (#buffer_arc_strip_past_centre), and where it equals R the
 * one sector of the sweep. R and the distance are compared exactly
 * (#buffer_arc_radius_cmp) where the bound on the circle in doubles does not
 * tell them apart
 * @param[in] w The arc
 * @param[in] radius Distance, positive
 * @param[in] sa,sb Whether the strip is stretched past the start, past the
 * end
 * @param[in,out] tps The tangent points, at most thirteen appended at
 * @p ntp
 * @param[in,out] arcs The input arcs, one stored where @p ntp halved points
 * @param[in,out] ntp Number of tangent points
 * @param[in,out] edges Edges, appended to
 * @return False where R and the distance do not compare, or where no double
 * holds the centre the strip runs through, nothing then appended
 */
static bool
buffer_arc_strip_offsets(const BufferWalkElem *w, double radius, bool sa,
  bool sb, TangentPoint *tps, ExactArc *arcs, uint32_t *ntp,
  MeosArray *edges)
{
  const double *a = w->p[0], *mid = w->p[1];
  ExactArc *ea = &arcs[*ntp / 2];
  buffer_walk_arc(w, ea);
  /* The right of an arc running counterclockwise lies outside it, and
   * running on past its end is running counterclockwise */
  bool ccw = buffer_walk_arc_sense(w) > 0;
  /* R and the distance told apart by more than the bound on the circle, and
   * exactly where it does not tell them or no circle is read in doubles, as
   * for an arc nearly straight */
  double margin = ea->err + 0x1p-50 * (ea->r + radius);
  int cmp;
  if (ea->err >= 0.0 && fabs(ea->r - radius) > margin)
    cmp = (ea->r > radius) ? 1 : -1;
  else
    cmp = buffer_arc_radius_cmp(w, radius);
  if (cmp == 2 || (cmp <= 0 && ea->err < 0.0))
    return false;
  if (cmp <= 0)
  {
    buffer_arc_strip_past_centre(ea, ccw, radius, cmp == 0, sa, sb, tps, ntp,
      edges);
    return true;
  }
  int8_t sr = ccw ? 1 : -1;
  TangentPoint *t = &tps[*ntp];
  uint32_t n = 0;
  /* The corners in the order the boundary runs: the offsets to the right
   * at the start and the end, past the end where stretched, the offset to
   * the left at the end and the start, past the start where stretched */
  t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, sr, 0, 0,
    ea, NULL};
  t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, sr, 1, 0,
    ea, NULL};
  if (sb)
  {
    t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, sr, 1,
      sr, ea, NULL};
    t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -sr, 1,
      sr, ea, NULL};
  }
  uint32_t left = n;
  t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -sr, 1,
    0, ea, NULL};
  t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -sr, 0,
    0, ea, NULL};
  if (sa)
  {
    t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, -sr, 0,
      -sr, ea, NULL};
    t[n++] = (TangentPoint) {a[0], a[1], radius, mid[0], mid[1], 0.0, sr, 0,
      -sr, ea, NULL};
  }
  *ntp += n;
  edges_add_offset_arc(edges, ccw, &t[0], &t[1]);
  for (uint32_t k = 1; k < left; k++)
    edges_add_tangent_segment(edges, &t[k], &t[k + 1], NULL);
  edges_add_offset_arc(edges, ! ccw, &t[left], &t[left + 1]);
  for (uint32_t k = left + 1; k < n; k++)
    edges_add_tangent_segment(edges, &t[k], &t[(k + 1) % n], NULL);
  return true;
}

/* Add to an edge array the boundary of the strip of an element of the walk
 * of a curve: #buffer_strip_offsets for a segment, #buffer_arc_strip_offsets
 * for an arc; the corners at its end, when not stretched, the second and
 * third tangent points appended */
static bool
buffer_elem_strip_offsets(const BufferWalkElem *w, double radius, bool sa,
  bool sb, TangentPoint *tps, ExactArc *arcs, uint32_t *ntp,
  MeosArray *edges)
{
  if (w->arc)
    return buffer_arc_strip_offsets(w, radius, sa, sb, tps, arcs, ntp,
      edges);
  POINT2D a = {w->p[0][0], w->p[0][1]}, b = {w->p[2][0], w->p[2][1]};
  buffer_strip_offsets(&a, &b, radius, sa, sb, tps, ntp, edges);
  return true;
}

/**
 * @brief Add to an edge array the offset curves of a curve with round joins
 * and flat or square caps, every piece of it exact, as
 * #buffer_round_line_offsets offsets a line
 * @details The buffer with flat caps is the union of the strips of the two
 * end elements (#buffer_elem_strip_offsets) and the buffer with round caps of
 * the curve between them (#buffer_round_curve_offsets), whose caps are the
 * discs of the joins at its ends; a curve of two elements has the circle
 * about their common point for that buffer, the two half turns between the
 * corners of the first strip there, and a curve of one element the one
 * strip. A square cap stretches each end strip by the distance past the end
 * of the curve
 * @param[in] w The @p n elements of the walk of the curve, out only
 * @param[in] n Number of elements, positive
 * @param[in] radius Distance, positive
 * @param[in] cap Cap at the two ends, flat or square
 * @param[out] u Room for the walk of the curve between its end elements, out
 * and back
 * @param[in,out] tps,arcs,ntp,edges As #buffer_round_curve_offsets
 * @return False where an end strip or a turn is not told
 */
static bool
buffer_capped_curve_offsets(const BufferWalkElem *w, uint32_t n,
  double radius, EndCapStyle cap, BufferWalkElem *u, TangentPoint *tps,
  ExactArc *arcs, uint32_t *ntp, MeosArray *edges)
{
  bool sq = (cap == ENDCAP_SQUARE);
  const TangentPoint *t = &tps[*ntp];
  if (! buffer_elem_strip_offsets(&w[0], radius, sq, sq && n == 1, tps, arcs,
      ntp, edges))
    return false;
  if (n > 1 && ! buffer_elem_strip_offsets(&w[n - 1], radius, false, sq, tps,
      arcs, ntp, edges))
    return false;
  if (n == 2)
  {
    /* The circle about the common point, two half turns between the corners
     * of the first strip there, as every edge of the arrangement ends at
     * such points */
    edges_add_tangent_arc(edges, w[0].p[2][0], w[0].p[2][1], radius, true,
      &t[1], &t[2], NULL);
    edges_add_tangent_arc(edges, w[0].p[2][0], w[0].p[2][1], radius, true,
      &t[2], &t[1], NULL);
  }
  else if (n > 2)
  {
    memcpy(u, &w[1], sizeof(BufferWalkElem) * (n - 2));
    buffer_curve_walk_back(u, n - 2);
    return buffer_round_curve_offsets(u, 2 * (n - 2), radius, tps, arcs, ntp,
      edges);
  }
  return true;
}

/* The edge of an element of the walk of a curve */
static void
buffer_walk_elem_edge(const BufferWalkElem *w, Edge *e, EdgeExt *ext)
{
  memset(e, 0, sizeof(Edge));
  edge_ext_attach(e, ext);
  e->etype = w->arc ? EDGE_POLYARC : EDGE_POLYSEG;
  e->x1 = w->p[0][0]; e->y1 = w->p[0][1];
  e->x2 = w->p[2][0]; e->y2 = w->p[2][1];
  if (! w->arc)
    return;
  e->ext->sx = w->p[0][0]; e->ext->sy = w->p[0][1];
  e->ext->mx = w->p[1][0]; e->ext->my = w->p[1][1];
  e->ext->ex = w->p[2][0]; e->ext->ey = w->p[2][1];
  e->ext->diameter = w->half != 0;
  return;
}

/* The circle of an input arc of the walk of a curve (#arc_edge_input_circle) */
static void
buffer_arc_circle_edge(const BufferWalkElem *w, Edge *e, EdgeExt *ext)
{
  buffer_walk_elem_edge(w, e, ext);
  arc_edge_input_circle(e);
  return;
}

/* How the radius of the circle of an input arc compares with a distance,
 * decided exactly as the radii of two circles are (#tower_circles_cmp), the
 * other the circle of the distance about its start (#edge_disk_circle): -1, 0
 * or 1, 2 where it is not told */
static int
buffer_arc_radius_cmp(const BufferWalkElem *w, double radius)
{
  Edge arc, disc;
  EdgeExt arcext, discext;
  buffer_arc_circle_edge(w, &arc, &arcext);
  edge_disk_circle(w->p[0], radius, &disc, &discext);
  int c = tower_circles_cmp(&disc, &arc, true);
  return (c == 2) ? 2 : - c;
}

/* Whether the point E of its circle furthest along x lies within an arc from
 * a to b, 1 or 0, or 2 where it is not told, decided exactly. The angle of
 * an end about the centre, from E on counterclockwise, is ordered by the
 * side of the horizontal line through the centre the end lies on, and on one
 * side by its x (#meet_point_circle_side): counterclockwise an arc passes E
 * where it ends at a smaller angle than it starts at. An end at E is a
 * vertex of the ring, and E is not within the arc */
static int
buffer_arc_passes_right(const Edge *circ, const double *a, const double *b,
  bool ccw)
{
  const double *v[2] = {ccw ? a : b, ccw ? b : a};
  int quad[2];    /* E, the upper half, the point opposite E, the lower half */
  for (int i = 0; i < 2; i++)
  {
    MeetPoint m = {MEET_VERTEX, NULL, NULL, 0, v[i][0], v[i][1], NULL};
    int side = meet_point_circle_side(&m, circ, false, 0);
    if (side == 0)
    {
      side = meet_point_circle_side(&m, circ, true, 0);
      quad[i] = side > 0 ? 0 : 2;
    }
    else
      quad[i] = side > 0 ? 1 : 3;
    if (side == 2)
      return 2;
  }
  if (quad[0] == 0 || quad[1] == 0)
    return 0;
  if (quad[0] != quad[1])
    return quad[0] > quad[1] ? 1 : 0;
  return (quad[0] == 1 ? v[0][0] < v[1][0] : v[0][0] > v[1][0]) ? 1 : 0;
}

/**
 * @brief Return the sense a simple ring of segments and arcs turns in, read
 * at its point furthest along x, the one furthest along y among those, 1
 * counterclockwise and -1 clockwise, 0 where it is not told
 * @details A simple closed curve turns at that point as its interior lies:
 * to its left where it runs counterclockwise. The point is a vertex of the
 * ring or the point E = (cx + R, cy) of the circle of an arc holding E
 * within it. Vertices are compared in their doubles, a vertex and E by the
 * side of the vertical line through E the vertex lies on and the
 * horizontal one through the centre (#meet_point_circle_side), two such
 * points by #tower_circles_right_cmp, every comparison exact. Whether E lies
 * within its arc is whether it lies on the side of the chord the middle
 * point does, read on the circle in doubles and its bound
 * (#exact_arc_bound), and by the order of the ends of the arc about the
 * centre within that bound (#buffer_arc_passes_right). At E the ring turns
 * as its arc; at a vertex, as the walk turns there (#walk_turn_sign), and
 * where it turns back on one tangent, by how the two elements bend from it
 * (#edges_turn_cmp_exact): the interior lies between them, to the left of the
 * one leaving where the one arriving comes after it counterclockwise. Where it
 * runs on along one tangent, that tangent is vertical and the ring turns as an
 * arc ending there. Two arcs that hold their points E at one x and two
 * heights (#tower_circles_cmp) turn alike, as the ring turns one way at each
 * of its points furthest along x. A vertex the ring passes twice and one
 * point E of two arcs are not told
 */
static int
buffer_curve_ring_right_sense(const BufferWalkElem *w, uint32_t n)
{
  Edge *circ = palloc(sizeof(Edge) * n);
  EdgeExt *circext = palloc(sizeof(EdgeExt) * n);
  int best = -1;            /* Element whose start vertex or E is best */
  bool barc = false;        /* The best is the E of an arc */
  bool tied = false;
  int result = 0;
  for (uint32_t k = 0; k < n; k++)
  {
    /* The start vertex of element k */
    const double *v = w[k].p[0];
    int c;
    if (best < 0)
      c = 1;
    else if (! barc)
    {
      const double *b = w[best].p[0];
      c = (v[0] != b[0]) ? (v[0] > b[0] ? 1 : -1) :
        (v[1] != b[1]) ? (v[1] > b[1] ? 1 : -1) : 0;
    }
    else
    {
      MeetPoint m = {MEET_VERTEX, NULL, NULL, 0, v[0], v[1], NULL};
      c = meet_point_circle_side(&m, &circ[best], true, 1);
      if (c == 0)
        c = meet_point_circle_side(&m, &circ[best], false, 0);
      if (c == 2)
        goto done;
    }
    if (c > 0)
    {
      best = (int) k; barc = false; tied = false;
    }
    else if (c == 0)
      tied = true;
    if (! w[k].arc)
      continue;
    /* The point E of the circle of arc k, where the arc holds it */
    buffer_arc_circle_edge(&w[k], &circ[k], &circext[k]);
    ExactArc ea;
    buffer_walk_arc(&w[k], &ea);
    if (ea.err < 0.0)
      goto done;
    /* The centre in doubles, the origin the exact tests measure from */
    circ[k].ext->cx = ea.cx;
    circ[k].ext->cy = ea.cy;
    double ex = ea.cx + ea.r, ey = ea.cy;
    const double *a = w[k].p[0], *b = w[k].p[2];
    /* An arc turning counterclockwise holds the points to the right of
     * a -> b (#buffer_walk_arc_sense) */
    int within = - buffer_walk_arc_sense(&w[k]);
    double dx = b[0] - a[0], dy = b[1] - a[1];
    double crs = dx * (ey - a[1]) - dy * (ex - a[0]);
    double bound = 2.0 * ea.err * (fabs(dx) + fabs(dy)) +
      8.0 * DBL_EPSILON * (fabs(dx) + fabs(dy)) *
      (fabs(ex - a[0]) + fabs(ey - a[1]) + ea.r);
    int passes = (fabs(crs) > bound) ?
      ((crs > 0.0 ? 1 : -1) == within ? 1 : 0) :
      buffer_arc_passes_right(&circ[k], a, b, within < 0);
    if (passes == 2)
      goto done;
    if (passes == 0)
      continue;
    if (best < 0)
      c = 1;
    else if (barc)
    {
      c = tower_circles_right_cmp(&circ[k], &circ[best]);
      if (c == 0)
      {
        /* At two heights, the ring turns alike at both */
        c = tower_circles_cmp(&circ[k], &circ[best], false);
        if (c == 1 || c == -1)
          continue;
        goto done;
      }
    }
    else
    {
      const double *bv = w[best].p[0];
      MeetPoint m = {MEET_VERTEX, NULL, NULL, 0, bv[0], bv[1], NULL};
      int s = meet_point_circle_side(&m, &circ[k], true, 1);
      if (s == 0)
        s = meet_point_circle_side(&m, &circ[k], false, 0);
      c = (s == 2) ? 2 : - s;
    }
    if (c == 2)
      goto done;
    if (c > 0)
    {
      best = (int) k; barc = true; tied = false;
    }
    else if (c == 0)
      tied = true;
  }
  if (best < 0 || tied)
    goto done;
  if (barc)
  {
    /* An arc turns counterclockwise where it runs so */
    const BufferWalkElem *e = &w[best];
    result = buffer_walk_arc_sense(e);
  }
  else
  {
    uint32_t in = ((uint32_t) best + n - 1) % n, out = (uint32_t) best;
    const double *pin[3] = {w[in].p[0], w[in].p[1], w[in].p[2]};
    const double *pout[3] = {w[out].p[0], w[out].p[1], w[out].p[2]};
    int kin = w[in].arc ? (w[in].half ? 2 * w[in].half : 1) : 0;
    int kout = w[out].arc ? (w[out].half ? 2 * w[out].half : 1) : 0;
    int dot;
    int turn = walk_turn_sign(pin, kin, pout, kout, &dot);
    if (turn == 0 && dot < 0)
    {
      Edge ein, eout;
      EdgeExt extin, extout;
      buffer_walk_elem_edge(&w[in], &ein, &extin);
      buffer_walk_elem_edge(&w[out], &eout, &extout);
      turn = edges_turn_cmp_exact(&ein,
        w[in].arc && buffer_walk_arc_sense(&w[in]) > 0, false, &eout,
        w[out].arc && buffer_walk_arc_sense(&w[out]) > 0, true,
        w[out].p[0][0], w[out].p[0][1]);
    }
    else if (turn == 0 && dot > 0)
      /* The ring runs through the vertex along the vertical line there, up or
       * down as an arc turns whose circle has it furthest along x */
      turn = w[in].arc ? buffer_walk_arc_sense(&w[in]) :
        (w[out].arc ? buffer_walk_arc_sense(&w[out]) : 0);
    result = (turn == 1 || turn == -1) ? turn : 0;
  }
done:
  pfree(circ);
  pfree(circext);
  return result;
}

/**
 * @brief Return the sense a ring of segments and arcs turns in, decided
 * exactly, 1 counterclockwise and -1 clockwise, or 0 where it is not told
 * @details The area the ring encloses is the shoelace sum of the ring
 * through every point fixing it, the start and middle of each arc among its
 * vertices, plus for each arc the two circular segments between it and the
 * chords from its start to its middle and from its middle to its end, each
 * of positive measure times the sense the arc turns. The sign of the sum is
 * exact (#ring_area_sign) and so is the sense of each arc
 * (#cross_product_sign): where the sum and every arc agree, or the sum is 0
 * and the arcs agree, the area has that sign; elsewhere the segments, whose
 * measures are no rationals of the coordinates, could outweigh the sum, and
 * the sense is the one the ring turns in at its point furthest right
 * (#buffer_curve_ring_right_sense)
 */
static int
buffer_curve_ring_sense(const BufferWalkElem *w, uint32_t n)
{
  POINTARRAY *pa = ptarray_construct_empty(0, 0, 2 * n + 1);
  int arcs = 0;
  for (uint32_t k = 0; k < n; k++)
  {
    POINT4D p = {w[k].p[0][0], w[k].p[0][1], 0.0, 0.0};
    ptarray_append_point(pa, &p, LW_TRUE);
    if (! w[k].arc)
      continue;
    /* A half circle turns the way it is given, its middle no double */
    if (! w[k].half)
    {
      POINT4D q = {w[k].p[1][0], w[k].p[1][1], 0.0, 0.0};
      ptarray_append_point(pa, &q, LW_TRUE);
    }
    int s = buffer_walk_arc_sense(&w[k]);
    if (arcs == 0)
      arcs = s;
    else if (s != arcs)
      arcs = 2;
  }
  POINT4D p = {w[0].p[0][0], w[0].p[0][1], 0.0, 0.0};
  ptarray_append_point(pa, &p, LW_TRUE);
  int sp = ring_area_sign(pa);
  ptarray_free(pa);
  if (arcs != 2 && sp == 0)
    return arcs;
  if (arcs != 2 && (arcs == 0 || arcs == sp))
    return sp;
  /* The sum and the arcs disagree: the sense at the point furthest right */
  return buffer_curve_ring_right_sense(w, n);
}

/* Add the rings of an areal geometry, reading the known arcs from the one at
 * next on (#areal_add_weighted_edges) */
static bool
areal_add_weighted_edges_from(const LWGEOM *geom, int32_t unit, bool flat,
  const MeosArray *known, uint32_t *next, MeosArray *edges,
  MeosArray *weights, int32_t *members)
{
  if (lwgeom_is_empty(geom))
    return true;
  uint32_t nrings;
  switch (geom->type)
  {
    case MULTIPOLYGONTYPE:
    case MULTISURFACETYPE:
    case TINTYPE:
    case POLYHEDRALSURFACETYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
      for (uint32_t i = 0; i < coll->ngeoms; i++)
        if (! areal_add_weighted_edges_from(coll->geoms[i], unit, flat, known,
            next, edges, weights, members))
          return false;
      return true;
    }
    case TRIANGLETYPE:
      nrings = 1;
      break;
    case POLYGONTYPE:
      nrings = ((const LWPOLY *) geom)->nrings;
      break;
    case CURVEPOLYTYPE:
      nrings = ((const LWCURVEPOLY *) geom)->nrings;
      break;
    default:
      return false;
  }
  (*members)++;
  for (uint32_t r = 0; r < nrings; r++)
  {
    int sense;
    if (geom->type != CURVEPOLYTYPE)
    {
      const POINTARRAY *pa = (geom->type == TRIANGLETYPE) ?
        ((const LWTRIANGLE *) geom)->points :
        ((const LWPOLY *) geom)->rings[r];
      uint32_t before = edges->count;
      buffer_ring_add_edges(pa, r == 0, edges);
      sense = (edges->count == before) ? 0 : (r == 0) ? 1 : -1;
      /* A hole enclosing nothing takes nothing from the surface */
      if (sense == 0 && r > 0 && flat)
        continue;
    }
    else
    {
      const LWGEOM *ring = ((const LWCURVEPOLY *) geom)->rings[r];
      BufferWalkElem *w = palloc(sizeof(BufferWalkElem) * 2 *
        Max(lwgeom_count_vertices(ring), 1u));
      uint32_t n = 0;
      bool closed = buffer_curve_elems(ring, w, &n) && n >= 2 &&
        w[0].p[0][0] == w[n - 1].p[2][0] && w[0].p[0][1] == w[n - 1].p[2][1];
      sense = closed ? buffer_curve_ring_sense(w, n) : 0;
      for (uint32_t k = 0; sense != 0 && k < n; k++)
      {
        const POINT2D a = {w[k].p[0][0], w[k].p[0][1]};
        const POINT2D m = {w[k].p[1][0], w[k].p[1][1]};
        const POINT2D b = {w[k].p[2][0], w[k].p[2][1]};
        /* The two halves of a whole circle follow each other */
        if (w[k].half)
        {
          edges_add_half_circles(edges, &a, &b);
          k++;
        }
        else if (w[k].arc)
          edges_add_known_arc(edges, &a, &m, &b, known, next);
        else
          edges_add_segment(edges, &a, &b);
      }
      pfree(w);
      if (sense == 0 && r > 0 && flat && closed && ! lwgeom_has_arc(ring))
        continue;
    }
    if (sense == 0)
      return false;
    int32_t weight = ((sense > 0) == (r == 0)) ? unit : - unit;
    while (weights->count < edges->count)
      meos_array_add_intl(weights, &weight);
  }
  return true;
}

/**
 * @brief Add to an edge array the rings of an areal geometry, each edge
 * weighted by how much the winding number rises to its left
 * @details Every surface raises the winding number by @p unit where it lies
 * and by 0 elsewhere. The rings of segments are turned to do so
 * (#buffer_ring_add_edges). Those holding arcs keep the way they are given,
 * and one turning the other way weighs the opposite of @p unit
 * (#buffer_curve_ring_sense)
 * @param[in] geom Areal geometry
 * @param[in] unit Weight of a surface
 * @param[in] flat Whether a hole of segments enclosing nothing is passed
 * over, as where the points of a region are asked for, rather than refused,
 * as where those of its boundary are
 * @param[in] known Edges of the geometry extracted already, whose arcs are
 * read rather than their circles sought again (#edges_add_known_arc), NULL
 * where there are none @nullable
 * @param[in,out] edges Edges, appended to
 * @param[in,out] weights Weight of each edge, appended to
 * @param[in,out] members Number of surfaces, added to
 * @return False where a member is no surface or the sense of a ring is not
 * told, as of one that encloses nothing
 */
bool
areal_add_weighted_edges(const LWGEOM *geom, int32_t unit, bool flat,
  const MeosArray *known, MeosArray *edges, MeosArray *weights,
  int32_t *members)
{
  assert(geom); assert(edges); assert(weights); assert(members);
  uint32_t next = 0;
  return areal_add_weighted_edges_from(geom, unit, flat, known, &next,
    edges, weights, members);
}

/**
 * @brief Add to an edge array the offset curve of a ring of segments and arcs
 * with round joins, every piece of it exact, as #buffer_join_ring_offsets
 * offsets a ring of segments
 * @details The ring is walked turning in the sense asked
 * (#buffer_curve_ring_sense), each element reversed where it turns the other
 * way, and offset by the distance to its right (#buffer_round_curve_offsets)
 * @return False where the ring's sense or a turn is not told, or a hole lies
 * within a circle of the distance that the buffer is not told to cover:
 * nothing then usable
 */
static bool
buffer_round_curve_ring_offsets(const LWGEOM *ring, bool shell,
  double radius, BufferWalkElem *w, TangentPoint *tps, ExactArc *arcs,
  uint32_t *ntp,
  MeosArray *edges)
{
  uint32_t n = 0;
  if (! buffer_curve_elems(ring, w, &n) || n < 2 ||
      w[0].p[0][0] != w[n - 1].p[2][0] || w[0].p[0][1] != w[n - 1].p[2][1])
    return false;
  int sense = buffer_curve_ring_sense(w, n);
  if (sense == 0)
    return false;
  if (! shell)
  {
    /* A hole within a circle no larger than the distance is covered by the
     * buffer whole (#buffer_polygon_offsets); the circle enclosing the points
     * that fix the hole bounds the one enclosing the hole from below, so a
     * hole whose points the distance cannot enclose is kept */
    POINT2D *pts = palloc(sizeof(POINT2D) * 2 * n);
    int np = 0;
    for (uint32_t k = 0; k < n; k++)
    {
      pts[np++] = (POINT2D) {w[k].p[0][0], w[k].p[0][1]};
      if (w[k].arc && ! w[k].half)
        pts[np++] = (POINT2D) {w[k].p[1][0], w[k].p[1][1]};
    }
    POINT2D support[3];
    int nsupport;
    int c = mec_radius_cmp_support(pts, np, radius, support, &nsupport);
    pfree(pts);
    if (c <= 0)
    {
      /* The disc of the distance about the centre of that circle holds every
       * point fixing the hole, so every segment, and the hole where it holds
       * every arc too (#tower_arc_within_disc): the hole is then covered and
       * left out, and else left unanswered. Not yet reversed, every half of
       * the hole turns counterclockwise from its start */
      for (uint32_t k = 0; k < n; k++)
      {
        if (! w[k].arc)
          continue;
        ExactArc ea;
        buffer_walk_arc(&w[k], &ea);
        if (tower_arc_within_disc(&ea, support, nsupport, radius) != 1)
          return false;
      }
      return true;
    }
  }
  /* Shells turn counterclockwise, holes clockwise */
  if ((sense > 0) != shell)
  {
    for (uint32_t k = 0; k < n / 2; k++)
    {
      BufferWalkElem t = w[k]; w[k] = w[n - 1 - k]; w[n - 1 - k] = t;
    }
    for (uint32_t k = 0; k < n; k++)
    {
      double t[2];
      memcpy(t, w[k].p[0], sizeof(t));
      memcpy(w[k].p[0], w[k].p[2], sizeof(t));
      memcpy(w[k].p[2], t, sizeof(t));
      w[k].half = - w[k].half;
    }
  }
  return buffer_round_curve_offsets(w, n, radius, tps, arcs, ntp, edges);
}

/* The blocks a member's edges point into, tangent points and input arcs,
 * kept until the arrangement of every member is read */
typedef struct
{
  void **blocks;
  uint32_t n, cap;
} BufferKeep;

static void *
buffer_keep(BufferKeep *k, size_t size)
{
  if (k->n == k->cap)
  {
    k->cap = k->cap ? 2 * k->cap : 8;
    k->blocks = k->blocks ? repalloc(k->blocks, sizeof(void *) * k->cap) :
      palloc(sizeof(void *) * k->cap);
  }
  return k->blocks[k->n++] = palloc(size);
}

static void
buffer_keep_free(BufferKeep *k)
{
  for (uint32_t i = 0; i < k->n; i++)
    pfree(k->blocks[i]);
  if (k->blocks)
    pfree(k->blocks);
  return;
}

/**
 * @brief Add to an edge array the circles of the distance about points, a
 * point repeating another dropped
 * @details The arrangement takes edges ending where tangents touch circles,
 * so the circle about a point is the two half turns, counterclockwise,
 * between the points where the two common tangents of that circle and the
 * one of the distance about another point touch it (#TangentPoint): the
 * point above it, or the next double above where the coordinate does not
 * move. Each circle winds once around every point of its disc and is fixed
 * by the input doubles and the distance
 * @param[in,out] pts The points, sorted and left without repeats
 * @param[in] n Number of points, positive
 * @param[in] radius Distance, positive
 * @param[in,out] keep The blocks kept for the arrangement
 * @param[in,out] edges Edges, appended to
 */
static void
buffer_point_circles(POINT2D *pts, uint32_t n, double radius,
  BufferKeep *keep, MeosArray *edges)
{
  qsort(pts, n, sizeof(POINT2D), buffer_point2d_cmp);
  uint32_t m = 1;
  for (uint32_t i = 1; i < n; i++)
    if (buffer_point2d_cmp(&pts[i], &pts[m - 1]) != 0)
      pts[m++] = pts[i];
  TangentPoint *tps = buffer_keep(keep, sizeof(TangentPoint) * 2 * m);
  for (uint32_t i = 0; i < m; i++)
  {
    const POINT2D *p = &pts[i];
    double qy = p->y + 1.0;
    if (qy == p->y)
      qy = nextafter(p->y, INFINITY);
    TangentPoint *t = &tps[2 * i];
    t[0] = (TangentPoint) {p->x, p->y, radius, p->x, qy, radius, 1, 0, 0,
      NULL, NULL};
    t[1] = (TangentPoint) {p->x, p->y, radius, p->x, qy, radius, -1, 0, 0,
      NULL, NULL};
    edges_add_tangent_arc(edges, p->x, p->y, radius, true, &t[0], &t[1], NULL);
    edges_add_tangent_arc(edges, p->x, p->y, radius, true, &t[1], &t[0], NULL);
  }
  return;
}

/**
 * @brief Return whether a circle no larger than the distance holds a ring,
 * its smallest enclosing circle compared with it exactly (#mec_radius_cmp)
 * @param[in] pa Ring of segments
 * @param[in] radius Distance, positive
 */
static bool
buffer_ring_covered(const POINTARRAY *pa, double radius)
{
  POINT2D *pts = palloc(sizeof(POINT2D) * Max(pa->npoints, 1u));
  for (uint32_t k = 0; k < pa->npoints; k++)
    pts[k] = *getPoint2d_cp(pa, k);
  bool result = mec_radius_cmp(pts, (int) pa->npoints, radius) <= 0;
  pfree(pts);
  return result;
}

/**
 * @brief Add to an edge array the offset curves of the rings of a polygon
 * with round or bevel joins, every piece of them exact
 * @details Every ring is offset with the joins (#buffer_join_ring_offsets),
 * the shell turning counterclockwise and the holes clockwise. With round
 * joins the curves wind around a point as many times as the polygon has
 * parts within the distance of it, less the holes lying within that
 * distance of it whole: the Euler characteristic of the polygon within the
 * disc about the point. A hole that a circle no larger than the distance
 * encloses is covered by the buffer whole and is left out, and no other hole
 * lies within such a disc but at a set of points bounding no area. With
 * bevel joins the buffer is the polygon, the rectangle each edge sweeps away
 * from it by the distance and the triangle each vertex turning away from it
 * makes with the ends of its two offsets, and the curves wind around a point
 * as many times as those pieces hold it, holes included, so no hole is left
 * out. Either way the curves wind around every point of the buffer at least
 * once and around no other point at all
 * @return False where the shell encloses no area, nothing then appended
 */
static bool
buffer_polygon_offsets(const LWPOLY *poly, double radius, JoinStyle join,
  double limit, BufferKeep *keep, MeosArray *edges)
{
  if (poly->nrings > 0 && ring_area_sign(poly->rings[0]) == 0)
    return false;
  uint32_t total = 0;
  for (uint32_t r = 0; r < poly->nrings; r++)
    total += poly->rings[r]->npoints;
  TangentPoint *tps = buffer_keep(keep, sizeof(TangentPoint) *
    (join == JOIN_MITRE ? 5 : (join == JOIN_BEVEL ? 3 : 2)) *
    Max(total, 1u));
  EdgeExt *exts = buffer_keep(keep, sizeof(EdgeExt) *
    (join == JOIN_ROUND ? 2 : 3) * Max(total, 1u));
  uint32_t ntp = 0;
  /* With mitre joins, the corner at every vertex (#ExactMitre) */
  ExactMitre *mts = (join == JOIN_MITRE) ?
    buffer_keep(keep, sizeof(ExactMitre) * Max(total, 1u)) : NULL;
  uint32_t nmt = 0;
  for (uint32_t r = 0; r < poly->nrings; r++)
  {
    const POINTARRAY *pa = poly->rings[r];
    /* A hole enclosing no area takes nothing from its polygon */
    if (r > 0 && ring_area_sign(pa) == 0)
      continue;
    /* With round joins, a hole within a circle no larger than the distance
     * lies within that distance of its own ring, the buffer covering it
     * whole: kept, it would lie within the disc of the distance about the
     * points it holds and take from the winding number there
     * (#buffer_join_ring_offsets), so it is left out, the smallest enclosing
     * circle compared with the distance exactly (#mec_radius_cmp) */
    if (r > 0 && join == JOIN_ROUND)
    {
      if (buffer_ring_covered(pa, radius))
        continue;
    }
    if (join == JOIN_MITRE)
    {
      if (! buffer_mitre_ring_offsets(pa, r == 0, radius, limit, tps, exts,
          &ntp, mts, &nmt, edges))
        return false;
    }
    else
      buffer_join_ring_offsets(pa, r == 0, radius, join, tps, exts, &ntp,
        edges);
  }
  return true;
}

/**
 * @brief Add to an edge array the offset curves of the rings of a curve
 * polygon with round joins, every piece of them exact, as
 * #buffer_polygon_offsets offsets a polygon
 * @details Every ring of segments and arcs is offset with round joins
 * (#buffer_round_curve_ring_offsets), the shell turning counterclockwise and
 * the holes clockwise. Inward, both turn the other way, as those of the
 * complement of the polygon, whose hole the shell is: a shell the distance
 * covers holds no point of the erosion and the polygon adds no curve
 * (#buffer_round_curve_erosion); it is the cover of the shell, and of no hole,
 * that has then to be told
 * @return False where a ring's sense or a turn is not told or a hole of arcs
 * lies within a circle of the distance
 */
static bool
buffer_curvepoly_offsets(const LWCURVEPOLY *cp, double radius, bool inward,
  BufferKeep *keep, MeosArray *edges)
{
  uint32_t total = 0;
  for (uint32_t r = 0; r < cp->nrings; r++)
    total += buffer_curve_npoints(cp->rings[r]) + 1;
  BufferWalkElem *w = palloc(sizeof(BufferWalkElem) * 2 * Max(total, 1u));
  TangentPoint *tps = buffer_keep(keep, sizeof(TangentPoint) * 4 *
    Max(total, 1u));
  ExactArc *arcs = buffer_keep(keep, sizeof(ExactArc) * 2 * Max(total, 1u));
  uint32_t ntp = 0;
  bool ok = true;
  if (inward)
  {
    uint32_t before = edges->count;
    for (uint32_t r = 0; r < cp->nrings && ok; r++)
    {
      ok = buffer_round_curve_ring_offsets(cp->rings[r], r != 0, radius, w,
        tps, arcs, &ntp, edges);
      if (r == 0 && edges->count == before)
        break;
    }
    pfree(w);
    return ok;
  }
  for (uint32_t r = 0; r < cp->nrings && ok; r++)
    ok = buffer_round_curve_ring_offsets(cp->rings[r], r == 0, radius, w,
      tps, arcs, &ntp, edges);
  pfree(w);
  return ok;
}

/**
 * @brief Add to an edge array the offset curves of a circular string or a
 * compound curve with round joins and any cap, every piece of them exact
 * @details The curve is walked out and back (#buffer_round_curve_offsets);
 * under a flat or a square cap a curve that does not close is the strips of
 * its end elements and the walk of the curve between them
 * (#buffer_capped_curve_offsets)
 * @return False where an end strip or a turn is not told
 */
static bool
buffer_curve_member_offsets(const LWGEOM *curve, double radius,
  EndCapStyle cap, BufferKeep *keep, MeosArray *edges)
{
  uint32_t total = Max(buffer_curve_npoints(curve), 1u);
  /* Out and back, at most two elements per point each way */
  BufferWalkElem *w = palloc(sizeof(BufferWalkElem) * 4 * total);
  TangentPoint *tps = buffer_keep(keep, sizeof(TangentPoint) * 8 * total);
  ExactArc *arcs = buffer_keep(keep, sizeof(ExactArc) * 4 * total);
  uint32_t ntp = 0, n = 0;
  bool ok = buffer_curve_elems(curve, w, &n);
  if (ok && n > 0)
  {
    /* A curve that closes has no end, so its walk stands whatever the cap */
    if (cap != ENDCAP_ROUND && (w[0].p[0][0] != w[n - 1].p[2][0] ||
        w[0].p[0][1] != w[n - 1].p[2][1]))
    {
      BufferWalkElem *u = palloc(sizeof(BufferWalkElem) * 4 * total);
      ok = buffer_capped_curve_offsets(w, n, radius, cap, u, tps, arcs, &ntp,
        edges);
      pfree(u);
    }
    else
    {
      buffer_curve_walk_back(w, n);
      ok = buffer_round_curve_offsets(w, 2 * n, radius, tps, arcs, &ntp,
        edges);
    }
  }
  pfree(w);
  return ok;
}

/**
 * @brief Add to an edge array the offset curves of a line with bevel or mitre
 * joins and any cap, every piece of them exact
 * @details The line is walked out to its end and back to its start, as
 * #buffer_round_line_offsets walks it, and the walk offset by the distance to
 * its right (#buffer_join_walk_offsets, #buffer_mitre_walk_offsets), a cap
 * joining the offsets at the two ends: the half turn about the end, the
 * chord between the two offsets, or that chord past the end by the distance.
 * As a sum of loops the curve is the walk, which encloses nothing, the strip
 * of every segment, the corner piece on the outer side of every turn and the
 * piece of each cap, so it winds around a point as many times as those
 * pieces hold it. A line that closes has no end: it is walked once each way,
 * each a ring, its first point joined as every other. A line of one point
 * repeated is that point, its buffer the disc about it, as with round joins
 * @param[in] pa Points of the line
 * @param[in] radius Distance, positive
 * @param[in] join Join style, bevel or mitre
 * @param[in] limit The mitre limit, positive
 * @param[in] cap Cap at the two ends
 * @param[in,out] keep The blocks kept for the arrangement
 * @param[in,out] pts The points gathered, of POINT2D
 * @param[in,out] edges Edges, appended to
 * @return False where the cut of a corner is not told
 */
static bool
buffer_join_line_offsets(const POINTARRAY *pa, double radius, JoinStyle join,
  double limit, EndCapStyle cap, BufferKeep *keep, MeosArray *pts,
  MeosArray *edges)
{
  uint32_t m;
  bool closed;
  POINT2D *v = buffer_line_walk(pa, &m, &closed);
  if (m < 2)
  {
    if (m == 1)
      meos_array_add(pts, &v[0]);
    pfree(v);
    return true;
  }
  /* The edges out and as many back, in one walk or, closed, in two */
  const uint32_t per = m - 1, total = 2 * per;
  const uint32_t nwalks = closed ? 2 : 1;
  TangentPoint *tps = buffer_keep(keep, sizeof(TangentPoint) *
    (join == JOIN_MITRE ? 5 : 3) * total);
  EdgeExt *exts = buffer_keep(keep, sizeof(EdgeExt) * 3 * total);
  ExactMitre *mts = (join == JOIN_MITRE) ?
    buffer_keep(keep, sizeof(ExactMitre) * total) : NULL;
  uint32_t ntp = 0, nmt = 0;
  bool ok = true;
  for (uint32_t i = 0; i < nwalks && ok; i++)
  {
    const POINT2D *w = &v[i * per];
    uint32_t nw = closed ? per : total, end = closed ? 0 : per;
    if (join == JOIN_MITRE)
      ok = buffer_mitre_walk_offsets(w, nw, radius, limit, end, cap, tps,
        exts, &ntp, mts, &nmt, edges);
    else
      buffer_join_walk_offsets(w, nw, radius, join, end, cap, tps, exts,
        &ntp, edges);
  }
  pfree(v);
  return ok;
}

/* A point a walk leaves or reaches along a segment, or an arc of it: the
 * point, the other end, the middle of an arc or NULL, and 1 where the walk
 * runs from the point and -1 where it runs to it */
typedef struct
{
  const double *v;
  const double *q;
  const double *m;
  int sign;
} BufferWalkEnd;

/* Order two points given by their coordinates as #buffer_point2d_cmp does */
static inline int
buffer_coords_cmp(const double *a, const double *b)
{
  const POINT2D p = {a[0], a[1]}, q = {b[0], b[1]};
  return buffer_point2d_cmp(&p, &q);
}

/*
 * Order two ends by their points, the segments before the arcs, the segments
 * of a point by the line they lie on and the arcs by their other points: 0 for
 * two segments of one line, whichever side of the point each lies on, and for
 * one arc. The directions of the lines are taken in the half plane past the
 * point in the order of the points, where the sign of a cross product orders
 * them (#cross_product_sign, exact)
 */
static int
buffer_walk_end_cmp(const void *a, const void *b)
{
  const BufferWalkEnd *e = (const BufferWalkEnd *) a;
  const BufferWalkEnd *f = (const BufferWalkEnd *) b;
  int c = buffer_coords_cmp(e->v, f->v);
  if (c != 0)
    return c;
  if (! e->m != ! f->m)
    return e->m ? 1 : -1;
  if (e->m)
  {
    c = buffer_coords_cmp(e->q, f->q);
    return (c != 0) ? c : buffer_coords_cmp(e->m, f->m);
  }
  return - cross_product_sign(e->v[0], e->v[1], e->q[0], e->q[1],
      e->v[0], e->v[1], f->q[0], f->q[1]) *
    buffer_coords_cmp(e->v, e->q) * buffer_coords_cmp(f->v, f->q);
}

/**
 * @brief Return true where a closed walk winds around no point, decided
 * exactly
 * @details A walk winds around no point where it runs along every stretch of
 * it as often one way as the other. Along a line, the number of times it runs
 * one way less the other changes at a point by the segments of the line leaving
 * it less those reaching it, and is 0 far away, so it is 0 everywhere where the
 * two are as many at every point and for every line through it. An area of 0 is
 * not enough: the two lobes of a figure of eight cancel in the area and
 * not here. An arc cancels with the arc of the same three points run back; a
 * walk holding one circle written with other points, or a whole circle, is not
 * told to wind around nothing
 * @param[in] w,n The elements of the walk (#buffer_curve_elems)
 */
static bool
buffer_walk_winds_around_nothing(const BufferWalkElem *w, uint32_t n)
{
  BufferWalkEnd *ends = palloc(sizeof(BufferWalkEnd) * 2 * Max(n, 1u));
  uint32_t k = 0;
  bool result = true;
  for (uint32_t i = 0; i < n && result; i++)
  {
    const double *a = w[i].p[0], *b = w[i].p[2];
    if (w[i].half)
      result = false;
    else if (w[i].arc)
      ends[k++] = (buffer_coords_cmp(a, b) < 0) ?
        (BufferWalkEnd) {a, b, w[i].p[1], 1} :
        (BufferWalkEnd) {b, a, w[i].p[1], -1};
    else
    {
      ends[k++] = (BufferWalkEnd) {a, b, NULL, 1};
      ends[k++] = (BufferWalkEnd) {b, a, NULL, -1};
    }
  }
  if (result && k > 0)
    qsort(ends, k, sizeof(BufferWalkEnd), buffer_walk_end_cmp);
  for (uint32_t i = 0; i < k && result; )
  {
    int sum = 0;
    uint32_t j = i;
    while (j < k && buffer_walk_end_cmp(&ends[i], &ends[j]) == 0)
      sum += ends[j++].sign;
    result = sum == 0;
    i = j;
  }
  pfree(ends);
  return result;
}

/**
 * @brief Add to an edge array the offset curves of a surface whose shell winds
 * around no point, or to an array of points its one point
 * @details Such a shell runs out and back along itself, or repeats one point,
 * and bounds no region (#buffer_walk_winds_around_nothing): the points of the
 * surface are those of its linework, so its buffer is that of the closed curve
 * of the shell (#buffer_curve_member_offsets with round joins,
 * #buffer_join_line_offsets with the others), which its holes add nothing to
 * @param[in] geom Geometry, not empty
 * @param[in] radius Distance, positive
 * @param[in] join Join style
 * @param[in] limit The mitre limit, positive
 * @param[in,out] keep The blocks kept for the arrangement
 * @param[in,out] pts The points gathered, of POINT2D
 * @param[in,out] edges Edges, appended to
 * @param[out] ok False where the curves of such a shell are not told
 * @return False for a geometry that is no polygon or curve polygon or whose
 * shell is not told to be one, nothing then appended
 */
static bool
buffer_flat_shell_offsets(const LWGEOM *geom, double radius, JoinStyle join,
  double limit, BufferKeep *keep, MeosArray *pts, MeosArray *edges, bool *ok)
{
  /* The line borrows the points of the shell, which the polygon owns */
  LWLINE line = {.type = LINETYPE, .srid = SRID_UNKNOWN};
  const LWGEOM *shell;
  if (geom->type == POLYGONTYPE)
  {
    line.points = ((const LWPOLY *) geom)->rings[0];
    line.flags = line.points->flags;
    shell = (const LWGEOM *) &line;
  }
  else if (geom->type == CURVEPOLYTYPE)
    shell = ((const LWCURVEPOLY *) geom)->rings[0];
  else
    return false;
  /* The area of a shell that winds around nothing is 0, and so is that of the
   * ring through the points writing its arcs, a question of one pass asked
   * before the walk is ordered */
  if (lwgeom_is_empty(shell) ||
      (shell->type == LINETYPE &&
        ! ring_encloses_no_area(((const LWLINE *) shell)->points)) ||
      (shell->type == CIRCSTRINGTYPE &&
        ! ring_encloses_no_area(((const LWCIRCSTRING *) shell)->points)))
    return false;
  BufferWalkElem *w = palloc(sizeof(BufferWalkElem) * 2 *
    Max(buffer_curve_npoints(shell), 1u));
  uint32_t n = 0;
  bool flat = buffer_curve_elems(shell, w, &n), arcs = false;
  /* The points of the walk, the middles of its arcs among them */
  POINTARRAY *pa = ptarray_construct_empty(0, 0, 2 * n + 1);
  for (uint32_t i = 0; i < n && flat; i++)
    for (int k = 0; k < (w[i].arc ? 2 : 1); k++)
    {
      const POINT4D p = {w[i].p[k][0], w[i].p[k][1], 0.0, 0.0};
      ptarray_append_point(pa, &p, LW_TRUE);
      arcs |= w[i].arc;
    }
  if (flat && n > 0)
  {
    const POINT4D p = {w[n - 1].p[2][0], w[n - 1].p[2][1], 0.0, 0.0};
    ptarray_append_point(pa, &p, LW_TRUE);
  }
  flat = flat && ring_encloses_no_area(pa) &&
    buffer_walk_winds_around_nothing(w, n);
  if (flat && n == 0)
  {
    POINT4D p;
    *ok = lwgeom_startpoint(shell, &p) == LW_SUCCESS;
    if (*ok)
    {
      const POINT2D q = {p.x, p.y};
      meos_array_add(pts, (void *) &q);
    }
  }
  else if (flat && join == JOIN_ROUND)
    *ok = buffer_curve_member_offsets(shell, radius, ENDCAP_ROUND, keep,
      edges);
  /* Bevel and mitre joins are offset on segments */
  else if (flat)
    *ok = ! arcs && buffer_join_line_offsets(pa, radius, join, limit,
      ENDCAP_ROUND, keep, pts, edges);
  ptarray_free(pa);
  pfree(w);
  return flat;
}

/**
 * @brief Add to an edge array the offset curves of a geometry and gather its
 * points, every member of a collection in turn, nested collections included
 * @details A point is gathered, its circle drawn once every point is known
 * (#buffer_point_circles); a polygon, a curve polygon and a curve are offset
 * by #buffer_polygon_offsets, #buffer_curvepoly_offsets and
 * #buffer_curve_member_offsets, a line among them walked as a curve of
 * segments, as a multicurve walks its lines, and with bevel or mitre joins by
 * #buffer_join_line_offsets. Each member's curves wind around
 * every point of its buffer at least once and around no other point at all,
 * so the sum over the members winds around exactly the points of the buffer
 * of the whole. A line or a multiline alone with round joins is answered with
 * the rounding certificate of its rings (#buffer_round_line_rings) and never
 * reaches here. Bevel and mitre joins are offset on points, lines and
 * polygons, a curve polygon or a curve answered by no edge array here with
 * them, but where the surface is flat and of segments. A surface whose shell
 * winds around no point is offset as its linework (#buffer_flat_shell_offsets)
 * @param[in] geom Geometry
 * @param[in] radius Distance, positive
 * @param[in] join Join style
 * @param[in] limit The mitre limit, positive
 * @param[in] cap Cap at the ends of the curves
 * @param[in,out] keep The blocks kept for the arrangement
 * @param[in,out] pts The points gathered, of POINT2D
 * @param[in,out] edges Edges, appended to
 * @return False for a type or a member no edge array here answers
 */
static bool
buffer_member_offsets(const LWGEOM *geom, double radius, JoinStyle join,
  double limit, EndCapStyle cap, BufferKeep *keep, MeosArray *pts,
  MeosArray *edges)
{
  if (lwgeom_is_empty(geom))
    return true;
  bool ok;
  if (buffer_flat_shell_offsets(geom, radius, join, limit, keep, pts, edges,
        &ok))
    return ok;
  switch (geom->type)
  {
    case POINTTYPE:
    {
      const POINT2D *p = getPoint2d_cp(((const LWPOINT *) geom)->point, 0);
      meos_array_add(pts, (void *) p);
      return true;
    }
    case POLYGONTYPE:
      return buffer_polygon_offsets((const LWPOLY *) geom, radius, join,
        limit, keep, edges);
    case CURVEPOLYTYPE:
      return join == JOIN_ROUND &&
        buffer_curvepoly_offsets((const LWCURVEPOLY *) geom, radius, false,
          keep, edges);
    case LINETYPE:
      if (join != JOIN_ROUND)
        return buffer_join_line_offsets(((const LWLINE *) geom)->points,
          radius, join, limit, cap, keep, pts, edges);
      return buffer_curve_member_offsets(geom, radius, cap, keep, edges);
    case CIRCSTRINGTYPE:
    case COMPOUNDTYPE:
      return join == JOIN_ROUND &&
        buffer_curve_member_offsets(geom, radius, cap, keep, edges);
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case MULTISURFACETYPE:
    case MULTICURVETYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *c = (const LWCOLLECTION *) geom;
      for (uint32_t i = 0; i < c->ngeoms; i++)
        if (! buffer_member_offsets(c->geoms[i], radius, join, limit, cap,
            keep, pts, edges))
          return false;
      return true;
    }
    default:
      return false;
  }
}

/**
 * @brief Return the rings bounding the buffer with round joins of a point, a
 * line, a polygon, a curve polygon, a curve, or any collection of them, or
 * with bevel or mitre joins of a line, a polygon or any collection of points,
 * lines and polygons, the region the exact offset curves of its members wind
 * around
 * @details Every member is offset (#buffer_member_offsets) into one edge
 * array and the region the curves wind around at least once is read off
 * their arrangement (#arrange_wound_tangent_surfaces), the buffers of the
 * members united in it. Each offset and each join is fixed by the input
 * doubles and the distance alone, so no point of the curves is constructed
 * and then asked about, and only the vertices of the answer are rounded,
 * each once
 * @param[in] geom Geometry
 * @param[in] radius Distance, positive
 * @param[in] join Join style
 * @param[in] limit The mitre limit, positive
 * @param[in] cap Cap at the ends of the curves
 * @param[out] rings,nrings,owner The rings bounding the buffer and the shell
 * owning each, as #arrange_wound_tangent_surfaces answers them
 * @param[out] offset Whether every member was offset, so that an answer left
 * out is a question the arrangement leaves open
 * @return False for a type or a member no edge array here answers, where
 * the arrangement leaves the region unanswered or it answers no ring -- a
 * caller that has another way to answer may take it
 */
static bool
buffer_join_member_rings(const LWGEOM *geom, double radius, JoinStyle join,
  double limit, EndCapStyle cap, MeosArray ***rings, uint32_t *nrings,
  int32_t **owner, bool *offset)
{
  assert(geom); assert(radius > 0.0);
  *offset = false;
  if (lwgeom_is_empty(geom))
    return false;
  BufferKeep keep = {NULL, 0, 0};
  MeosArray *pts = meos_array_create(sizeof(POINT2D));
  /* An offset and at most one arc for every vertex, or two segments with
   * bevel joins, as a polygon's rings need, reserved once rather than grown
   * while the members are offset */
  MeosArray *edges = meos_array_create(sizeof(Edge));
  edge_array_reserve(edges, (join == JOIN_ROUND ? 2 : 3) *
    (size_t) Max(lwgeom_count_vertices(geom), 1u));
  bool ok = buffer_member_offsets(geom, radius, join, limit, cap, &keep, pts,
    edges);
  if (ok && pts->count > 0)
    buffer_point_circles((POINT2D *) pts->elems, pts->count, radius, &keep,
      edges);
  *offset = ok;
  bool found = false;
  if (ok && edges->count > 0 && arrange_wound_tangent_surfaces(edges, rings,
      nrings, owner, NULL) == ARR_ANSWERED)
  {
    found = *nrings > 0;
    if (! found)
    {
      arrange_rings_free(*rings, *nrings);
      if (*owner)
        pfree(*owner);
    }
  }
  edge_array_destroy(edges);
  meos_array_destroy(pts);
  buffer_keep_free(&keep);
  return found;
}


/**
 * @brief Return the buffer of a polygon or a multipolygon with round or bevel
 * joins, the surfaces the rings of #buffer_join_member_rings bound
 * @return @p NULL where #buffer_join_member_rings answers no ring
 */
static LWGEOM *
buffer_join_offsets(const LWGEOM *geom, double radius, JoinStyle join,
  double limit, int32_t srid)
{
  MeosArray **rings;
  uint32_t nrings;
  int32_t *owner;
  bool offset;
  if (! buffer_join_member_rings(geom, radius, join, limit, ENDCAP_ROUND,
      &rings, &nrings, &owner, &offset))
    return NULL;
  return buffer_surfaces_from_rings(rings, nrings, owner, srid);
}

/**
 * @brief Return the region offset curves wind around, read off their
 * arrangement (#arrange_wound_surfaces), as a curve polygon where it is one
 * surface and a multisurface otherwise
 * @return NULL where the arrangement leaves the region unanswered
 */
static LWGEOM *
buffer_surfaces_from_edges(const MeosArray *edges, int32_t srid)
{
  MeosArray **rings;
  uint32_t nrings;
  int32_t *owner;
  ArrangeStatus st = arrange_wound_surfaces(edges, &rings, &nrings, &owner);
  if (st != ARR_ANSWERED)
    return NULL;
  return buffer_surfaces_from_rings(rings, nrings, owner, srid);
}

/**
 * @brief Return the buffer of a polygon with round joins as the region its
 * offset curves wind around, read off their arrangement in one step
 * @return NULL where a ring cannot be offset or the arrangement leaves the
 * region unanswered
 */
static LWGEOM *
buffer_poly_arranged(const LWPOLY *poly, double radius, int32_t srid)
{
  MeosArray *edges = meos_array_create(sizeof(Edge));
  LWGEOM *result = buffer_poly_offset_edges(poly, radius, edges) ?
    buffer_surfaces_from_edges(edges, srid) : NULL;
  edge_array_destroy(edges);
  return result;
}

/**
 * @brief Return the buffer of a multipolygon with round joins as the region
 * the offset curves of all its polygons wind around, read off their
 * arrangement in one step: where the buffers of two polygons overlap the
 * winding numbers add, so the region is their union
 * @return NULL where a ring cannot be offset or the arrangement leaves the
 * region unanswered
 */
static LWGEOM *
buffer_mpoly_arranged(const LWMPOLY *mpoly, double radius, int32_t srid)
{
  MeosArray *edges = meos_array_create(sizeof(Edge));
  bool ok = true;
  for (uint32_t i = 0; i < mpoly->ngeoms && ok; i++)
  {
    const LWPOLY *poly = mpoly->geoms[i];
    if (! poly || lwgeom_is_empty((const LWGEOM *) poly))
      continue;
    ok = buffer_poly_offset_edges(poly, radius, edges);
  }
  LWGEOM *result = (ok && edges->count > 0) ?
    buffer_surfaces_from_edges(edges, srid) : NULL;
  edge_array_destroy(edges);
  return result;
}

/**
 * @brief Return the erosion of a polygon or a multipolygon with round joins,
 * the region the exact offset curves of its rings wind around clockwise
 * @details The erosion is what the buffer of the complement of the polygons
 * leaves, so it is read off the curves #buffer_polygon_offsets reads a buffer
 * off, with the parts of the complement: the exterior of every polygon is a
 * hole of the complement, offset turning clockwise into the polygon, and
 * every hole a shell of it, offset turning counterclockwise out of the hole
 * (#buffer_join_ring_offsets). The unbounded part of the complement adds
 * one to the winding number everywhere, so the buffer of the complement is
 * where the curves wind around at least zero times and the erosion is where
 * they wind around clockwise at least once
 * (#arrange_wound_tangent_surfaces_signed), however the grown holes and the
 * contracted exteriors cross. A polygon within a circle no larger than the
 * distance holds no point of the erosion and adds no curve, as
 * #buffer_polygon_offsets leaves out such a hole, the smallest enclosing circle
 * compared with the distance exactly (#mec_radius_cmp). A region with no such
 * point is the empty polygon
 * @param[in] geom Polygon or multipolygon
 * @param[in] radius Distance, positive
 * @param[in] srid Spatial reference identifier
 * @return NULL for another type, a ring enclosing no area, or where the
 * arrangement leaves the region unanswered -- a caller that has another way
 * to answer may take it
 */
static LWGEOM *
buffer_round_erosion(const LWGEOM *geom, double radius, int32_t srid)
{
  assert(geom); assert(radius > 0.0);
  if (geom->type != POLYGONTYPE && geom->type != MULTIPOLYGONTYPE)
    return NULL;
  const LWGEOM *const *parts = &geom;
  uint32_t nparts = 1;
  if (geom->type == MULTIPOLYGONTYPE)
  {
    parts = (const LWGEOM *const *) ((const LWCOLLECTION *) geom)->geoms;
    nparts = ((const LWCOLLECTION *) geom)->ngeoms;
  }
  uint32_t total = 0;
  for (uint32_t i = 0; i < nparts; i++)
  {
    const LWPOLY *poly = (const LWPOLY *) parts[i];
    if (parts[i]->type != POLYGONTYPE)
      return NULL;
    /* A ring enclosing no area, a slit, takes a band about itself from the
     * erosion, which these curves do not state */
    for (uint32_t r = 0; r < poly->nrings; r++)
    {
      if (ring_area_sign(poly->rings[r]) == 0)
        return NULL;
      total += poly->rings[r]->npoints;
    }
  }
  TangentPoint *tps = palloc(sizeof(TangentPoint) * 2 * Max(total, 1u));
  EdgeExt *exts = palloc(sizeof(EdgeExt) * 2 * Max(total, 1u));
  /* An offset segment and at most one arc for every point */
  MeosArray *edges = meos_array_create(sizeof(Edge));
  edge_array_reserve(edges, 2 * (size_t) total);
  uint32_t ntp = 0;
  for (uint32_t i = 0; i < nparts; i++)
  {
    const LWPOLY *poly = (const LWPOLY *) parts[i];
    if (poly->nrings == 0)
      continue;
    if (buffer_ring_covered(poly->rings[0], radius))
      continue;
    for (uint32_t r = 0; r < poly->nrings; r++)
      buffer_join_ring_offsets(poly->rings[r], r != 0, radius, JOIN_ROUND,
        tps, exts, &ntp, edges);
  }
  LWGEOM *result = NULL;
  if (edges->count == 0)
    result = lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  else
  {
    MeosArray **rings;
    uint32_t nrings;
    int32_t *owner;
    if (arrange_wound_tangent_surfaces_signed(edges, -1, &rings, &nrings,
          &owner) == ARR_ANSWERED)
    {
      if (nrings == 0)
      {
        arrange_rings_free(rings, nrings);
        if (owner)
          pfree(owner);
        result = lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
      }
      else
        result = buffer_surfaces_from_rings(rings, nrings, owner, srid);
    }
  }
  edge_array_destroy(edges);
  pfree(tps); pfree(exts);
  return result;
}

/**
 * @brief Return the erosion of a curve polygon or a multisurface with round
 * joins, the region the exact offset curves of its rings wind around
 * clockwise, as #buffer_round_erosion reads that of a polygon
 * @details Every ring is offset into its surface (#buffer_curvepoly_offsets),
 * a polygon of a multisurface as the curve polygon of its rings
 * @param[in] geom Curve polygon or multisurface
 * @param[in] radius Distance, positive
 * @param[in] srid Spatial reference identifier
 * @return NULL where a part is of another type, where the sense of a ring, a
 * turn or the cover of an exterior by the distance is not told, or where the
 * curves are not arranged exactly
 */
static LWGEOM *
buffer_round_curve_erosion(const LWGEOM *geom, double radius, int32_t srid)
{
  assert(geom); assert(radius > 0.0);
  const LWGEOM *const *parts = &geom;
  uint32_t nparts = 1;
  if (geom->type == MULTISURFACETYPE)
  {
    parts = (const LWGEOM *const *) ((const LWCOLLECTION *) geom)->geoms;
    nparts = ((const LWCOLLECTION *) geom)->ngeoms;
  }
  MeosArray *edges = meos_array_create(sizeof(Edge));
  BufferKeep keep = {0};
  bool told = true;
  for (uint32_t i = 0; i < nparts && told; i++)
  {
    if (parts[i]->type == CURVEPOLYTYPE)
      told = buffer_curvepoly_offsets((const LWCURVEPOLY *) parts[i], radius,
        true, &keep, edges);
    else if (parts[i]->type == POLYGONTYPE)
    {
      LWCURVEPOLY *cp = lwcurvepoly_construct_from_lwpoly(
        (LWPOLY *) parts[i]);
      told = buffer_curvepoly_offsets(cp, radius, true, &keep, edges);
      lwgeom_free(lwcurvepoly_as_lwgeom(cp));
    }
    else
      told = false;
  }
  LWGEOM *result = NULL;
  MeosArray **rings = NULL;
  uint32_t nrings = 0;
  int32_t *owner = NULL;
  if (told && edges->count > 0)
    told = arrange_wound_tangent_surfaces_signed(edges, -1, &rings, &nrings,
      &owner) == ARR_ANSWERED;
  if (told && nrings > 0)
    result = buffer_surfaces_from_rings(rings, nrings, owner, srid);
  else if (told)
  {
    if (edges->count > 0)
    {
      arrange_rings_free(rings, nrings);
      if (owner)
        pfree(owner);
    }
    result = lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  }
  edge_array_destroy(edges);
  buffer_keep_free(&keep);
  return result;
}

/**
 * @brief Return whether the erosion of a polygon is empty because the distance
 * is far beyond the size of the polygon
 * @details Let P be a point of the polygon and D the diagonal of its box. Where
 * the boundary point nearest to P is within an edge, the strip of the edge
 * holds P, and where it is a vertex V turning into the polygon by the angle t,
 * P stands between the normals of its two edges, and the triangle of a bevel
 * join, which a mitre and a round join hold too, reaches r cos(t/2) from V
 * there. Either is thus taken out where r cos(t/2) is greater than D at every
 * vertex. The cosine is read in doubles, cos(t/2)^2 = (1 + cos(t)) / 2 less
 * far more than its error, and the distance has to be twice D, so the answer
 * is only told where it holds; where it is not, the curves are arranged
 * @param[in] poly Polygon
 * @param[in] radius Distance, positive
 */
static bool
buffer_join_erosion_far(const LWPOLY *poly, double radius)
{
  GBOX gb;
  lwgeom_calculate_gbox((const LWGEOM *) poly, &gb);
  double diagonal = hypot(gb.xmax - gb.xmin, gb.ymax - gb.ymin);
  if (! (radius > 2.0 * diagonal))
    return false;
  for (uint32_t r = 0; r < poly->nrings; r++)
  {
    const POINTARRAY *pa = poly->rings[r];
    /* The edge arriving at the first vertex is the last one of the ring */
    double ux = 0.0, uy = 0.0;
    for (uint32_t i = 1; i < 2 * pa->npoints; i++)
    {
      const POINT2D *a = getPoint2d_cp(pa, (i - 1) % pa->npoints);
      const POINT2D *b = getPoint2d_cp(pa, i % pa->npoints);
      double dx = b->x - a->x, dy = b->y - a->y, d = hypot(dx, dy);
      if (d == 0.0)
        continue;
      dx /= d; dy /= d;
      double h2 = 0.5 * (1.0 + ux * dx + uy * dy) - 1e-12;
      if (! (h2 > 0.0 && radius * sqrt(h2) > 2.0 * diagonal))
        return false;
      ux = dx; uy = dy;
    }
  }
  return true;
}

/**
 * @brief Return the erosion of a polygon or a multipolygon, each polygon
 * arranged alone, the region the exact offset curves of its rings wind around
 * clockwise, as #buffer_round_curve_erosion reads that of a curve polygon
 * @details The erosion is what the buffer of the complement leaves. Every ring
 * is walked as a ring of the complement, its shell as a hole of it, so that
 * the offsets and the corner pieces stand on the side of the polygon
 * (#buffer_join_ring_offsets, #buffer_mitre_ring_offsets). As a sum of loops
 * the curves are then the polygon walked clockwise, the rectangle each edge
 * sweeps into it and the corner piece of each vertex turning into it, so they
 * wind around a point clockwise where the polygon holds it and none of these
 * pieces does, with round joins where no disc of the distance holds the whole
 * shell. A hole winding around no point is walked out and back as a closed
 * line is (#buffer_flat_shell_offsets), and one of area 0 that winds around
 * some, a figure of eight, is not answered. A piece swept across a thin
 * polygon may reach the next one, which it does not erode, so each polygon is
 * arranged alone. With round joins it is asked for the polygons
 * #buffer_round_erosion leaves
 * @param[in] geom Polygon or multipolygon
 * @param[in] radius Distance, positive
 * @param[in] join Join style
 * @param[in] limit The mitre limit, positive
 * @param[in] srid Spatial reference identifier
 * @return NULL where the cut of a corner is not told, where a hole of area 0
 * winds around points, or where the curves are not arranged exactly
 */
static LWGEOM *
buffer_join_erosion(const LWGEOM *geom, double radius, JoinStyle join,
  double limit, int32_t srid)
{
  assert(geom); assert(radius > 0.0);
  if (geom->type == MULTIPOLYGONTYPE)
  {
    const LWMPOLY *mpoly = (const LWMPOLY *) geom;
    LWCOLLECTION *parts = lwcollection_construct_empty(MULTISURFACETYPE, srid,
      0, 0);
    for (uint32_t i = 0; i < mpoly->ngeoms; i++)
    {
      LWGEOM *part = buffer_join_erosion((const LWGEOM *) mpoly->geoms[i],
        radius, join, limit, srid);
      if (! part)
      {
        lwcollection_free(parts);
        return NULL;
      }
      if (lwgeom_is_empty(part))
        lwgeom_free(part);
      else if (part->type == MULTISURFACETYPE)
      {
        /* The surfaces of the part move to the answer */
        LWCOLLECTION *c = (LWCOLLECTION *) part;
        lwcollection_concat_in_place(parts, c);
        c->ngeoms = 0;
        lwcollection_free(c);
      }
      else
        lwcollection_add_lwgeom(parts, part);
    }
    if (parts->ngeoms > 1)
      return lwcollection_as_lwgeom(parts);
    LWGEOM *result = parts->ngeoms == 1 ? parts->geoms[0] :
      lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
    parts->ngeoms = 0;
    lwcollection_free(parts);
    return result;
  }

  const LWPOLY *poly = (const LWPOLY *) geom;
  /* A shell enclosing no area holds no point to keep */
  if (poly->nrings == 0 || ring_area_sign(poly->rings[0]) == 0 ||
      buffer_join_erosion_far(poly, radius))
    return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  /* The pieces of a shell whose smallest enclosing circle is no larger than
   * the distance leave none of its points, though with round joins their
   * curves wind around some of them clockwise (#buffer_round_erosion) */
  if (join == JOIN_ROUND && buffer_ring_covered(poly->rings[0], radius))
    return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  BufferKeep keep = {0};
  MeosArray *edges = meos_array_create(sizeof(Edge));
  MeosArray *pts = meos_array_create(sizeof(POINT2D));
  bool told = true;
  for (uint32_t r = 0; r < poly->nrings && told; r++)
  {
    const POINTARRAY *pa = poly->rings[r];
    if (r > 0 && ring_area_sign(pa) == 0)
    {
      /* The hole borrows its ring, which the polygon owns */
      const LWPOLY hole = {.type = POLYGONTYPE, .srid = SRID_UNKNOWN,
        .nrings = 1, .maxrings = 1, .rings = (POINTARRAY **) &poly->rings[r]};
      bool ok = false;
      told = buffer_flat_shell_offsets((const LWGEOM *) &hole, radius, join,
        limit, &keep, pts, edges, &ok) && ok;
      continue;
    }
    TangentPoint *tps = buffer_keep(&keep, sizeof(TangentPoint) *
      (join == JOIN_MITRE ? 5 : 3) * pa->npoints);
    EdgeExt *exts = buffer_keep(&keep, sizeof(EdgeExt) * 3 * pa->npoints);
    uint32_t ntp = 0, nmt = 0;
    if (join == JOIN_MITRE)
      told = buffer_mitre_ring_offsets(pa, r > 0, radius, limit, tps, exts,
        &ntp, buffer_keep(&keep, sizeof(ExactMitre) * pa->npoints), &nmt,
        edges);
    else
      buffer_join_ring_offsets(pa, r > 0, radius, join, tps, exts, &ntp,
        edges);
  }
  /* A hole that is one point repeated is buffered by its circle */
  if (told && pts->count > 0)
    buffer_point_circles((POINT2D *) pts->elems, pts->count, radius, &keep,
      edges);
  LWGEOM *result = NULL;
  MeosArray **rings = NULL;
  uint32_t nrings = 0;
  int32_t *owner = NULL;
  if (told && arrange_wound_tangent_surfaces_signed(edges, -1, &rings, &nrings,
        &owner) == ARR_ANSWERED)
  {
    if (nrings > 0)
      result = buffer_surfaces_from_rings(rings, nrings, owner, srid);
    else
    {
      arrange_rings_free(rings, nrings);
      if (owner)
        pfree(owner);
      result = lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
    }
  }
  edge_array_destroy(edges);
  meos_array_destroy(pts);
  buffer_keep_free(&keep);
  return result;
}

/**
 * @brief Return the erosion of a polygon from its contracted exterior and its
 * grown holes, which no boundary crosses
 * @details Where no two of the curves cross, a grown hole stands inside the
 * contracted exterior, around it, or outside it, as #buffer_areal_contains
 * answers for each pair of the surfaces they bound. Inside, it is a hole of
 * the erosion; around, every point the exterior holds is nearer a hole than
 * the radius and the erosion is empty; outside, it removes nothing the
 * exterior holds and is dropped.
 * @param[in] poly Contracted exterior followed by the grown holes, owned by
 * this function
 * @param[in] srid Spatial reference identifier
 */
static LWGEOM *
buffer_erosion_place_holes(LWCURVEPOLY *poly, int32_t srid)
{
  LWCURVEPOLY *shell = lwcurvepoly_construct_empty(srid, 0, 0);
  lwcurvepoly_add_ring(shell, lwgeom_clone_deep(poly->rings[0]));
  LWGEOM *shellg = lwcurvepoly_as_lwgeom(shell);
  LWCURVEPOLY *result = lwcurvepoly_construct_empty(srid, 0, 0);
  lwcurvepoly_add_ring(result, lwgeom_clone_deep(poly->rings[0]));
  bool empty = false;
  for (uint32_t i = 1; i < poly->nrings && ! empty; i++)
  {
    LWCURVEPOLY *hole = lwcurvepoly_construct_empty(srid, 0, 0);
    lwcurvepoly_add_ring(hole, lwgeom_clone_deep(poly->rings[i]));
    LWGEOM *holeg = lwcurvepoly_as_lwgeom(hole);
    if (buffer_areal_contains(shellg, holeg))
      lwcurvepoly_add_ring(result, lwgeom_clone_deep(poly->rings[i]));
    else if (buffer_areal_contains(holeg, shellg))
      empty = true;
    lwgeom_free(holeg);
  }
  lwgeom_free(shellg);
  lwgeom_free(lwcurvepoly_as_lwgeom(poly));
  if (empty)
  {
    lwgeom_free(lwcurvepoly_as_lwgeom(result));
    return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  }
  return lwcurvepoly_as_lwgeom(result);
}

/**
 * @brief Buffer a POLYGON
 * @details The exterior ring is expanded and interior rings are contracted.
 * Round joins are represented using exact circular arcs.
 *
 * This implementation deliberately does not perform polygon overlay.
 * Consequently, cases where an offset ring collapses or self-intersects
 * are rejected and return NULL.
 */
static LWGEOM *
meos_buffer_poly(const LWPOLY *poly, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit, bool inward)
{
  assert(poly); assert(radius > 0.0);
  (void) cap_style;
  int32_t srid = lwgeom_get_srid((const LWGEOM *) poly);
  if (poly->nrings == 0)
  {
    LWCOLLECTION *result = lwcollection_construct_empty(MULTISURFACETYPE,
      srid, 0, 0);
    return lwcollection_as_lwgeom(result);
  }

  /* With round joins the buffer is the region the offset curves wind
   * around, read off their arrangement in one step */
  if (! inward && join_style == JOIN_ROUND)
  {
    LWGEOM *arranged = buffer_poly_arranged(poly, radius, srid);
    if (arranged)
      return arranged;
  }

  /* An erosion by more than half the width of the box holds no disc of the
   * radius and is empty */
  if (inward && buffer_poly_narrower_than_disc(poly, radius))
    return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));

  /* The first ring is the exterior ring, which a buffer expands and an
   * erosion contracts */
  bool exterior_left = buffer_ring_outward_left(poly->rings[0]);
  if (inward)
    exterior_left = ! exterior_left;
  LWCOMPOUND *exterior = buffer_ring(poly->rings[0], radius, exterior_left,
    join_style, mitre_limit, srid);
  if (! exterior)
    /* A convex ring contracted past its own width leaves nothing */
    return (inward && geom_ring_is_convex(poly->rings[0])) ?
      lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0)) : NULL;

  /* An erosion contracts the exterior ring as a positive buffer contracts a
   * hole: contracted by more than the polygon is wide, it passes through
   * itself and comes back out inverted at the distance it overshot by, which
   * bounds nothing, so the erosion is empty. Whether it did is a question
   * about the exterior ring alone, so the point it holds is measured against
   * that ring's edges: a hole grows by the radius on its own below, and a
   * point near a hole says nothing about the exterior */
  if (inward)
  {
    MeosArray *ext_edges = NULL;
    LWLINE *ext = lwline_construct(srid, NULL, poly->rings[0]);
    bool inverted = buffer_contracted_ring_inverted(exterior,
      lwline_as_lwgeom(ext), &ext_edges, radius, srid);
    /* The line borrows the points of the ring, which the polygon owns */
    lwfree(ext);
    if (ext_edges)
      edge_array_destroy(ext_edges);
    if (inverted)
    {
      lwgeom_free(lwcompound_as_lwgeom(exterior));
      return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
    }
  }
  MeosArray *edges = NULL;

  /* Construct the curved polygon */
  LWCURVEPOLY *result = lwcurvepoly_construct_empty(srid, 0, 0);
  buffer_curvepoly_add_ring(result, exterior);

  /* Holes.
   * A positive polygon buffer contracts the holes. Therefore the
   * buffering side is the opposite of the exterior side.
   */
  for (uint32_t i = 1; i < poly->nrings; i++)
  {
    /* A positive buffer erodes a hole, and what is left of one is non-empty
     * only where the hole holds a disc of the buffer distance, so a hole
     * enclosing less area than that disc holds none of it and closes
     * completely. What this reaches on real data is a ring enclosing NO area
     * at all, a slit that runs out to a point and back: offsetting one sweeps
     * a band of the buffer distance about the slit and punches that band out
     * of the answer, which is a hole the geometry never had. An erosion
     * widens a hole rather than closing it, so this reads the outward case */
    if (! inward &&
        fabs(buffer_ring_area(poly->rings[i])) < M_PI * radius * radius)
      continue;
    bool hole_left = ! buffer_ring_outward_left(poly->rings[i]);
    if (inward)
      hole_left = ! hole_left;
    LWCOMPOUND *hole = buffer_ring(poly->rings[i], radius, hole_left,
      join_style, mitre_limit, srid);
    if (! hole)
    {
      if (edges)
        edge_array_destroy(edges);
      lwgeom_free(lwcurvepoly_as_lwgeom(result));
      return NULL;
    }
    /* The area test above is necessary but not sufficient: a hole enclosing
     * more than the disc can still be narrower than it everywhere. Contracted
     * by more than it is wide, it passes through itself and comes back out
     * inverted at the distance it overshot by, which bounds nothing, so the
     * hole closes rather than punching that ring out of the answer
     * (#buffer_contracted_ring_inverted); where it crosses itself, the
     * resolution below keeps the parts that are a hole */
    if (! inward && buffer_contracted_ring_inverted(hole,
          (const LWGEOM *) poly, &edges, radius, srid))
    {
      lwgeom_free(lwcompound_as_lwgeom(hole));
      continue;
    }
    buffer_curvepoly_add_ring(result, hole);
  }
  if (edges)
    edge_array_destroy(edges);

  /* A ring contracted past the width of the polygon crosses itself, and it
   * takes the boundary overlay to say which surfaces the crossing leaves */
  LWGEOM *geom = lwcurvepoly_as_lwgeom(result);
  if (inward && buffer_boundary_self_intersects(geom))
  {
    lwgeom_free(geom);
    return NULL;
  }
  /* A ring contracted to exactly the width of the polygon encloses no area,
   * and a surface of no area is nothing */
  if (inward && buffer_ring_encloses_no_area(exterior, srid))
  {
    lwgeom_free(geom);
    return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  }
  /* A grown hole that no curve crosses stands inside the contracted exterior,
   * around it or outside it */
  if (inward && result->nrings > 1)
    return buffer_erosion_place_holes(result, srid);
  /* A ring turning tighter than the buffer distance carries offsets that run
   * into one another, and what a crossing encloses lies inside the buffer
   * rather than on its boundary */
  return inward ? geom :
    buffer_ring_resolve(geom, (const LWGEOM *) poly, radius, srid);
}

/*****************************************************************************
 * Buffer - MULTIPOLYGON
 *****************************************************************************/

/**
 * @brief Buffer a MULTIPOLYGON
 * @details Each polygon component is buffered independently.
 * If the resulting components are disjoint, the result is returned as a
 * MULTISURFACE. If two component buffers overlap, they must be unioned
 * before returning the result. The polygon overlay/union layer is
 * responsible for that operation and is not performed here.
 * @param[in] mpoly MULTIPOLYGON
 * @param[in] radius Buffer radius
 * @param[in] join_style Join style
 * @param[in] cap_style Cap style
 * @param[in] mitre_limit Mitre limit
 * @return Buffered geometry, or @p NULL if a polygon union is required
 */
static LWGEOM *
meos_buffer_mpoly(const LWMPOLY *mpoly, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit)
{
  assert(mpoly); assert(radius > 0.0);
  uint32_t ngeoms = mpoly->ngeoms;
  int32_t srid = lwgeom_get_srid((const LWGEOM *) mpoly);
  if (ngeoms == 0)
  {
    LWCOLLECTION *result = lwcollection_construct_empty(MULTISURFACETYPE,
      srid, 0, 0);
    return lwcollection_as_lwgeom(result);
  }

  /* With round joins the buffer is the region the offset curves of all the
   * polygons wind around, read off their arrangement in one step */
  if (join_style == JOIN_ROUND)
  {
    LWGEOM *arranged = buffer_mpoly_arranged(mpoly, radius, srid);
    if (arranged)
      return arranged;
  }

  LWGEOM **buffers = palloc(sizeof(LWGEOM *) * ngeoms);
  uint32_t count = 0;
  /* Buffer every polygon independently */
  for (uint32_t i = 0; i < ngeoms; i++)
  {
    const LWGEOM *component = (const LWGEOM *) mpoly->geoms[i];
    if (! component || lwgeom_is_empty(component))
      continue;
    if (component->type != POLYGONTYPE)
      continue;
    LWGEOM *buffer = meos_buffer_poly((const LWPOLY *) component, radius,
      join_style, cap_style, mitre_limit, false);
    if (! buffer)
    {
      /* A component the buffer does not cover cannot be left out of the
       * answer: what is left is a geometry smaller than the buffer asked
       * for, valid and of the right shape and reported by nothing */
      for (uint32_t j = 0; j < count; j++)
        lwgeom_free(buffers[j]);
      pfree(buffers);
      return NULL;
    }
    buffers[count++] = buffer;
  }

  /* All components were empty */
  if (count == 0)
  {
    pfree(buffers);
    LWCOLLECTION *result = lwcollection_construct_empty(MULTISURFACETYPE,
      srid, 0, 0);
    return lwcollection_as_lwgeom(result);
  }

  /* Dissolve the component buffers that overlap */
  LWGEOM *result = buffer_union_components(buffers, count, srid);
  pfree(buffers);
  return result;
}

/*****************************************************************************
 * Buffer - GEOMETRYCOLLECTION
 *****************************************************************************/

/**
 * @brief Buffer a GEOMETRYCOLLECTION
 * @details Each component is buffered recursively. Nested geometry
 * collections are therefore handled transparently.
 *
 * The component buffers are not unioned at this stage. If two component
 * buffers overlap, the function returns NULL because returning the
 * overlapping surfaces would not be equivalent to ST_Buffer.
 *
 * If all component buffers are disjoint, they are returned as a
 * MULTISURFACE.
 */
static LWGEOM *
meos_buffer_collection(const LWCOLLECTION *collection, double radius,
  JoinStyle join_style, EndCapStyle cap_style, double mitre_limit)
{
  assert(collection); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid((const LWGEOM *) collection);

  /* First count the maximum number of output components.
   * A nested GEOMETRYCOLLECTION may produce more than one component,
   * therefore we allocate dynamically below rather than relying on
   * collection->ngeoms as the final count. */
  uint32_t capacity = collection->ngeoms > 0 ? collection->ngeoms : 1;
  uint32_t count = 0;
  LWGEOM **buffers = palloc(sizeof(LWGEOM *) * capacity);

  /* Buffer every component */
  for (uint32_t i = 0; i < collection->ngeoms; i++)
  {
    const LWGEOM *component = collection->geoms[i];
    if (! component || lwgeom_is_empty(component))
      continue;
    LWGEOM *buffer = NULL;
    /* A nested GEOMETRYCOLLECTION may itself produce a MULTISURFACE.
     * We keep this as one component for now. The polygon-union layer
     * will later be responsible for dissolving all overlapping pieces. */
    if (component->type == COLLECTIONTYPE)
      buffer = meos_buffer_collection((const LWCOLLECTION *) component, radius,
        join_style, cap_style, mitre_limit);
    else
      buffer = meos_buffer(component, radius, join_style, cap_style,
        mitre_limit);
    if (! buffer)
    {
      /* A component the buffer does not cover cannot be left out of the
       * answer: what is left is a geometry smaller than the buffer asked
       * for, valid and of the right shape and reported by nothing */
      for (uint32_t j = 0; j < count; j++)
        lwgeom_free(buffers[j]);
      pfree(buffers);
      return NULL;
    }
    /* Grow the output array if necessary */
    if (count == capacity)
    {
      capacity *= 2;
      buffers = repalloc(buffers, sizeof(LWGEOM *) * capacity);
    }
    buffers[count++] = buffer;
  }

  /* No non-empty component produced a buffer */
  if (count == 0)
  {
    pfree(buffers);
    LWCOLLECTION *result = lwcollection_construct_empty(MULTISURFACETYPE,
      srid, 0, 0);
    return lwcollection_as_lwgeom(result);
  }

  /* A single component needs no collection wrapper */
  if (count == 1)
  {
    LWGEOM *result = buffers[0];
    pfree(buffers);
    return result;
  }

  /* Dissolve the component buffers that overlap */
  LWGEOM *result = buffer_union_components(buffers, count, srid);
  pfree(buffers);
  return result;
}

/*****************************************************************************
 * Buffer - Dispatcher
 *****************************************************************************/

/**
 * @brief Buffer a TRIANGLE
 * @details A triangle is a polygon of a single ring.
 */
static LWGEOM *
meos_buffer_triangle(const LWTRIANGLE *triangle, double radius,
  JoinStyle join_style, EndCapStyle cap_style, double mitre_limit)
{
  assert(triangle); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid((const LWGEOM *) triangle);
  POINTARRAY **rings = lwalloc(sizeof(POINTARRAY *));
  rings[0] = ptarray_clone_deep(triangle->points);
  LWPOLY *poly = lwpoly_construct(srid, NULL, 1, rings);
  LWGEOM *result = meos_buffer(lwpoly_as_lwgeom(poly), radius, join_style,
    cap_style, mitre_limit);
  lwpoly_free(poly);
  return result;
}

/**
 * @brief Return true if an areal geometry encloses no area
 * @details A ring whose vertices are collinear, or that repeats one point,
 * bounds nothing, and the geometry it belongs to has no interior to keep.
 */
static bool
buffer_areal_is_degenerate(const LWGEOM *geom)
{
  assert(geom);
  if (geom->type == POLYGONTYPE)
  {
    const LWPOLY *poly = (const LWPOLY *) geom;
    return poly->nrings == 0 || ring_encloses_no_area(poly->rings[0]);
  }
  if (geom->type == MULTIPOLYGONTYPE)
  {
    const LWMPOLY *mpoly = (const LWMPOLY *) geom;
    for (uint32_t i = 0; i < mpoly->ngeoms; i++)
      if (! buffer_areal_is_degenerate((const LWGEOM *) mpoly->geoms[i]))
        return false;
    return true;
  }
  return true;
}

/**
 * @brief Erode a MULTIPOLYGON
 * @details Erosion only ever shrinks a component, so the eroded components
 * stay as disjoint as the ones they come from and need no union. A component
 * eroded away contributes nothing.
 */
static LWGEOM *
meos_erode_mpoly(const LWMPOLY *mpoly, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit)
{
  assert(mpoly); assert(radius > 0.0);
  int32_t srid = lwgeom_get_srid((const LWGEOM *) mpoly);
  LWGEOM **eroded = palloc(sizeof(LWGEOM *) * (mpoly->ngeoms + 1));
  uint32_t count = 0;
  for (uint32_t i = 0; i < mpoly->ngeoms; i++)
  {
    const LWGEOM *component = (const LWGEOM *) mpoly->geoms[i];
    if (! component || lwgeom_is_empty(component) ||
        component->type != POLYGONTYPE)
      continue;
    LWGEOM *part = meos_buffer_poly((const LWPOLY *) component, radius,
      join_style, cap_style, mitre_limit, true);
    /* A component the erosion does not cover leaves the whole result
     * uncovered, since dropping it would answer a smaller geometry */
    if (! part)
    {
      for (uint32_t j = 0; j < count; j++)
        lwgeom_free(eroded[j]);
      pfree(eroded);
      return NULL;
    }
    eroded[count++] = part;
  }
  if (count == 0)
  {
    pfree(eroded);
    return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
  }
  if (count == 1)
  {
    LWGEOM *result = eroded[0];
    pfree(eroded);
    return result;
  }
  /* lwcollection_construct() takes ownership of the geometry array */
  return lwcollection_as_lwgeom(lwcollection_construct(MULTISURFACETYPE, srid,
    NULL, count, eroded));
}

/**
 * @brief Return the power of two whose inverse brings the largest coordinate
 * of a geometry and a distance into the range a buffer reads, where scaling by
 * it is exact and needed, 0 otherwise
 * @details As #segment_distance_scale_exponent reads it for two segments, but
 * for the range left as it is, from 1 to 2^100: below it the joins that read an
 * absolute tolerance take a shape for a point, and beyond it products of the
 * sixth degree of the coordinates near the largest double. Scaling is not
 * exact where it rounds the smallest nonzero coordinate below the normal range
 */
static int
buffer_scale_exponent(const LWGEOM *geom, double radius)
{
  double big = fabs(radius), least = (radius != 0.0) ? big : INFINITY;
  LWPOINTITERATOR *it = lwpointiterator_create(geom);
  POINT4D p;
  while (lwpointiterator_next(it, &p))
  {
    double x = fabs(p.x), y = fabs(p.y);
    big = Max(big, Max(x, y));
    if (x > 0.0)
      least = Min(least, x);
    if (y > 0.0)
      least = Min(least, y);
  }
  lwpointiterator_destroy(it);
  if (big == 0.0 || (big >= 1.0 && big <= 0x1p100) || ! isfinite(big))
    return 0;
  /* The largest value is brought to 2^40 or 2^100 rather than to 1, where a
   * shape small beside its distance to the origin would fall under the
   * absolute tolerance some joins read; products of the sixth degree keep
   * their range there. The inverse of a power below the normal range is no
   * double */
  int e = Max(ilogb(big) - (big < 1.0 ? 40 : 100), DBL_MIN_EXP - 1);
  return (ilogb(least) - e < DBL_MIN_EXP - 1) ? 0 : e;
}

/**
 * @brief Native MEOS implementation of ST_Buffer
 * @details Currently supported:
 * - POINT
 * - MULTIPOINT
 * - LINESTRING
 * - MULTILINESTRING
 * - POLYGONTYPE
 * - MULTIPOLYGONTYPE
 * - TRIANGLE
 * - CIRCULARSTRING, COMPOUNDCURVE and MULTICURVE
 * - CURVEPOLYGON and MULTISURFACE
 * - GEOMETRYCOLLECTION
 * Polygon buffering is handled by the polygon buffering layer.
 * Component buffers are not unioned yet. If buffering a collection
 * produces overlapping components, NULL is returned.
 */
LWGEOM *
meos_buffer(const LWGEOM *geom, double radius, JoinStyle join_style,
  EndCapStyle cap_style, double mitre_limit)
{
  assert(geom);
  int32_t srid = lwgeom_get_srid(geom);
  if (mitre_limit <= 0.0)
    mitre_limit = BUFFER_MITRE_LIMIT;

  /* A buffer of a non-positive distance keeps the points of the geometry that
   * are at least that far from its exterior, which is nothing unless the
   * geometry has an interior of its own */
  if (radius <= 0.0)
  {
    bool areal = geom->type == POLYGONTYPE || geom->type == MULTIPOLYGONTYPE;
    /* Another surface is kept at a zero distance where every ring of it is
     * told to enclose an area (#areal_add_weighted_edges), a curve polygon
     * and a multisurface are eroded with round joins, and no other distance or
     * surface has an answer */
    if (! areal && relate_is_areal(geom))
    {
      if (radius < 0.0)
        return (join_style == JOIN_ROUND) ?
          buffer_round_curve_erosion(geom, -radius, srid) : NULL;
      MeosArray *edges = meos_array_create(sizeof(Edge));
      MeosArray *weights = meos_array_create(sizeof(int32_t));
      int32_t members = 0;
      bool told = areal_add_weighted_edges(geom, 1, false, NULL, edges, weights,
        &members);
      edge_array_destroy(edges);
      meos_array_destroy(weights);
      return told ? lwgeom_clone_deep(geom) : NULL;
    }
    if (! areal)
      return lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0));
    /* A zero distance keeps the geometry itself, unless it encloses no area */
    if (radius == 0.0)
      return buffer_areal_is_degenerate(geom) ?
        lwpoly_as_lwgeom(lwpoly_construct_empty(srid, 0, 0)) :
        lwgeom_clone_deep(geom);
    /* Round joins about the vertices of polygons are arcs of the circles the
     * vertices and the distance fix exactly, and the erosion the region the
     * exact offset curves wind around clockwise */
    if (join_style == JOIN_ROUND)
    {
      LWGEOM *exact = buffer_round_erosion(geom, -radius, srid);
      if (exact)
        return exact;
      /* A hole enclosing no area is offset there as the line it draws */
      exact = buffer_join_erosion(geom, -radius, join_style, mitre_limit,
        srid);
      if (exact)
        return exact;
    }
    else
      /* No other path places the corners of these joins exactly */
      return buffer_join_erosion(geom, -radius, join_style, mitre_limit, srid);
    if (geom->type == POLYGONTYPE)
      return meos_buffer_poly((const LWPOLY *) geom, -radius, join_style,
        cap_style, mitre_limit, true);
    return meos_erode_mpoly((const LWMPOLY *) geom, -radius, join_style,
      cap_style, mitre_limit);
  }
  /* Round, bevel and mitre joins about the vertices of polygons are arcs,
   * chords and corners the vertices, the distance and the limit fix exactly,
   * and the buffer the region the exact offset curves wind around */
  if (geom->type == POLYGONTYPE || geom->type == MULTIPOLYGONTYPE)
  {
    LWGEOM *exact = buffer_join_offsets(geom, radius, join_style,
      mitre_limit, srid);
    if (exact)
      return exact;
  }
  switch (geom->type)
  {
    case POINTTYPE:
      return meos_buffer_point((const LWPOINT *) geom, radius);
    case MULTIPOINTTYPE:
      return meos_buffer_mpoint((const LWMPOINT *) geom, radius);
    case LINETYPE:
      return meos_buffer_line((const LWLINE *) geom, radius, join_style,
        cap_style, mitre_limit);
    case MULTILINETYPE:
      return meos_buffer_mline((const LWMLINE *) geom, radius, join_style,
        cap_style, mitre_limit);
    case POLYGONTYPE:
      return meos_buffer_poly((const LWPOLY *) geom, radius, join_style,
        cap_style, mitre_limit, false);
    case MULTIPOLYGONTYPE:
      return meos_buffer_mpoly((const LWMPOLY *) geom, radius, join_style,
        cap_style, mitre_limit);
    case TRIANGLETYPE:
      return meos_buffer_triangle((const LWTRIANGLE *) geom, radius,
        join_style, cap_style, mitre_limit);
    case CIRCSTRINGTYPE:
    case COMPOUNDTYPE:
      return meos_buffer_curve(geom, radius, join_style, cap_style,
        mitre_limit);
    case CURVEPOLYTYPE:
      return meos_buffer_curvepoly((const LWCURVEPOLY *) geom, radius,
        join_style, mitre_limit, false);
    /* A TIN (collection of triangles) and a polyhedral surface (collection of
     * polygonal faces) share the collection memory layout, and the collection
     * branch buffers each component through this same dispatch, so a triangle
     * and a face are each buffered by the entry that owns them */
    case MULTICURVETYPE:
    case MULTISURFACETYPE:
    case TINTYPE:
    case POLYHEDRALSURFACETYPE:
    case COLLECTIONTYPE:
      return meos_buffer_collection((const LWCOLLECTION *) geom, radius,
        join_style, cap_style, mitre_limit);
    default:
      return NULL;
  }
}

/* Whether a geometry is a line, a curve or a curve polygon or holds one among
 * its members, nested collections included, as #buffer_member_offsets reaches
 * them */
static bool
buffer_has_curve(const LWGEOM *geom)
{
  if (geom->type == LINETYPE || geom->type == CIRCSTRINGTYPE ||
      geom->type == COMPOUNDTYPE || geom->type == CURVEPOLYTYPE)
    return true;
  if (geom->type != MULTILINETYPE && geom->type != MULTICURVETYPE &&
      geom->type != MULTISURFACETYPE && geom->type != COLLECTIONTYPE)
    return false;
  const LWCOLLECTION *c = (const LWCOLLECTION *) geom;
  for (uint32_t i = 0; i < c->ngeoms; i++)
    if (buffer_has_curve(c->geoms[i]))
      return true;
  return false;
}

/**
 * @brief Return whether the doubles tell a distance from the rounding of the
 * coordinates of a geometry
 * @details An arc of a buffer whose written points bulge from their chord by
 * no more than 8 eps of the sum of the magnitudes of the coordinates of its
 * ends is written as that chord (#arr_piece_write), at most 32 eps of the
 * largest coordinate written, M. Each of its points lies within 0.71 eps M of
 * the exact one, so the exact arc bulges by less than 34 eps M, and its chord
 * lies within 35 eps M of it. The round join at a tip bulges by up to the
 * distance itself: past 40 eps M its chord keeps clear of the vertex it goes
 * around. The chord of a bevel join has no such bound: it passes a tip as
 * near as the tip is narrow. A geometry holding an arc reaches past its
 * points, to its box
 * @param[in] gs,geom Geometry, serialized and not
 * @param[in] radius Distance, positive
 */
static bool
buffer_distance_is_told(const GSERIALIZED *gs, const LWGEOM *geom,
  double radius)
{
  double mag = geo_walk_magnitude(gs, false);
  GBOX box;
  if (lwgeom_has_arc(geom) &&
      lwgeom_calculate_gbox_cartesian(geom, &box) == LW_SUCCESS)
    mag = Max(mag, Max(Max(fabs(box.xmin), fabs(box.xmax)),
      Max(fabs(box.ymin), fabs(box.ymax))));
  return radius > 40.0 * DBL_EPSILON * (mag + radius);
}

/**
 * @brief Return the buffer of a geometry at a given distance, serialized, or
 * NULL where no route answers it (#geom_buffer)
 * @param[in] gs,lwg Geometry, serialized and not, the latter freed
 * @param[in] size Distance
 * @param[in] join_style,cap_style Styles of the joins and of the caps
 * @param[in] mitre_limit Limit of the mitre joins
 */
static GSERIALIZED *
buffer_lwgeom_serialize(const GSERIALIZED *gs, LWGEOM *lwg, double size,
  int join_style, int cap_style, double mitre_limit)
{
  /* The buffer of a geometry holding a surface by a distance the rounding of
   * its coordinates hides is declined, no ring written in doubles being known
   * to hold the surface */
  if (size > 0.0 && relate_is_areal(lwg) &&
      ! buffer_distance_is_told(gs, lwg, size))
  {
    lwgeom_free(lwg);
    return NULL;
  }
  /* A multipoint, a polygon, a curve polygon, a curve or any collection of
   * them and of lines, with round joins, and points, lines, polygons and any
   * collection of them with bevel or mitre joins: the region the exact offset
   * curves of its members wind around (#buffer_join_member_rings), serialized
   * from the rings of their arrangement at once (#buffer_rings_serialize);
   * where it leaves a question open, the older path, which writes the disc of
   * a lone point as its whole circle. No other path answers lines with bevel
   * or mitre joins exactly, so their buffer is then declined, as with round
   * joins below */
  if (size > 0.0 &&
      (lwg->type == MULTIPOINTTYPE ||
       ((lwg->type == LINETYPE || lwg->type == MULTILINETYPE) &&
        join_style != JOIN_ROUND) ||
       lwg->type == POLYGONTYPE || lwg->type == MULTIPOLYGONTYPE ||
       lwg->type == CURVEPOLYTYPE || lwg->type == MULTISURFACETYPE ||
       lwg->type == CIRCSTRINGTYPE || lwg->type == COMPOUNDTYPE ||
       lwg->type == MULTICURVETYPE || lwg->type == COLLECTIONTYPE))
  {
    MeosArray **rings;
    uint32_t nrings;
    int32_t *owner;
    bool offset;
    if (buffer_join_member_rings(lwg, size, join_style,
        mitre_limit > 0.0 ? mitre_limit : BUFFER_MITRE_LIMIT, cap_style,
        &rings, &nrings, &owner, &offset))
    {
      GSERIALIZED *result = buffer_rings_serialize(rings, nrings, owner,
        lwgeom_get_srid(lwg));
      if (result)
      {
        lwgeom_free(lwg);
        return result;
      }
      arrange_rings_free(rings, nrings);
      pfree(owner);
    }
    if ((offset || lwg->type == LINETYPE || lwg->type == MULTILINETYPE) &&
        buffer_has_curve(lwg))
    {
      lwgeom_free(lwg);
      return NULL;
    }
  }
  /* Round joins about the vertices of lines, with any cap: the region their
   * exact offset curves wind around (#buffer_round_line_rings). Where the
   * arrangement leaves it unanswered no other path answers it exactly, so
   * the buffer is declined */
  if (size > 0.0 && join_style == JOIN_ROUND &&
      (lwg->type == LINETYPE || lwg->type == MULTILINETYPE))
  {
    MeosArray **rings;
    uint32_t nrings;
    int32_t *owner;
    bool answered;
    if (buffer_round_line_rings(lwg, size, cap_style, &rings, &nrings,
        &owner, &answered))
    {
      GSERIALIZED *result = answered ? buffer_rings_serialize(rings, nrings,
        owner, lwgeom_get_srid(lwg)) : NULL;
      if (! result && answered)
      {
        arrange_rings_free(rings, nrings);
        pfree(owner);
      }
      lwgeom_free(lwg);
      return result;
    }
  }
  LWGEOM *res = meos_buffer(lwg, size, join_style, cap_style, mitre_limit);
  /* A geometry the arc-exact buffer does not cover, such as one whose offset
   * ring collapses or self-intersects, which the boundary overlay resolves
   * only for the configurations it reaches */
  if (! res)
  {
    lwgeom_free(lwg);
    return NULL;
  }
  GSERIALIZED *result = geo_serialize(res);
  lwgeom_free(lwg); lwgeom_free(res);
  return result;
}

/**
 * @ingroup meos_geo_base_spatial
 * @brief Return the buffer of a geometry/geography at a given distance
 * @details The result is a @p POLYGON or a @p MULTIPOLYGON that represents all
 * points whose distance from the geometry/geography is less than or equal to
 * the given distance.
 * @param[in] gs Geometry
 * @param[in] size Distance
 * @param[in] options Buffer style parameters
 * @note PostGIS function: @p ST_Buffer(PG_FUNCTION_ARGS)
 * @csqlfn #Geom_buffer()
 */
GSERIALIZED *
geom_buffer(const GSERIALIZED *gs, double size, const char *options)
{
  size_t size_out;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL); VALIDATE_NOT_NULL(options, NULL);
  if (! ensure_finite(size))
    return NULL;
  if (! ensure_not_geodetic_geo(gs))
    return NULL;

  const int DEFAULT_ENDCAP_STYLE = ENDCAP_ROUND;
  const int DEFAULT_JOIN_STYLE = JOIN_ROUND;
  double mitre_limit = BUFFER_MITRE_LIMIT;
  int cap_style = DEFAULT_ENDCAP_STYLE;
  int join_style  = DEFAULT_JOIN_STYLE;

  /* In the for loop below the params parameter is modified.
   * Therefore we need to take a copy of it */
  size_t params_size = strlen(options) + 1;
  char *params1 = palloc(params_size);
  memcpy(params1, options, params_size);
  char *param;
  for (param = params1; ; param = NULL)
  {
    char *key, *val;
    param = strtok(param, " ");
    if (! param)
      break;

    key = param;
    val = strchr(key, '=');
    if (! val || *(val + 1) == '\0')
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Missing value for buffer parameter %s", key);
      pfree(params1);
      return NULL;
    }
    *val = '\0';
    ++val;

    if (! strcmp(key, "endcap"))
    {
      /* Supported end cap styles: "round", "flat", "square" */
      if (! strcmp(val, "round"))
        cap_style = ENDCAP_ROUND;
      else if (! strcmp(val, "flat") || ! strcmp(val, "butt"))
        cap_style = ENDCAP_FLAT;
      else if (! strcmp(val, "square"))
        cap_style = ENDCAP_SQUARE;
      else
      {
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "Invalid buffer end cap style: %s (accept: 'round', 'flat', "
          "'butt' or 'square')", val);
        pfree(params1);
        return NULL;
      }
    }
    else if (! strcmp(key, "join"))
    {
      if (! strcmp(val, "round"))
        join_style = JOIN_ROUND;
      else if (! strcmp(val, "mitre") || ! strcmp(val, "miter"))
        join_style = JOIN_MITRE;
      else if (! strcmp(val, "bevel"))
        join_style = JOIN_BEVEL;
      else
      {
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "Invalid buffer join style: %s (accept: 'round', 'mitre', "
          "'miter' or 'bevel')", val);
        pfree(params1);
        return NULL;
      }
    }
    else if (! strcmp(key, "mitre_limit") || ! strcmp(key, "miter_limit"))
      /* mitre_limit is a float */
      mitre_limit = atof(val);
    else if (! strcmp(key, "quad_segs"))
    {
      /* The number of segments approximating a quarter circle. This
       * implementation represents a round join and a round end cap with the
       * exact circular arc, so there is no approximation to control and the
       * value is accepted without effect. */
      if (atoi(val) < 1)
      {
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "Invalid number of quadrant segments: %s (accept: a positive "
          "integer)", val);
        pfree(params1);
        return NULL;
      }
    }
    else if (! strcmp(key, "side"))
    {
      if (! strcmp(val, "left") || ! strcmp(val, "right"))
      {
        meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
          "Single-sided buffer is not supported: side=%s", val);
        pfree(params1);
        return NULL;
      }
      else if (strcmp(val, "both"))
      {
        meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
          "Invalid side parameter: %s (accept: 'right', 'left', 'both')",
          val);
        pfree(params1);
        return NULL;
      }
    }
    else
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Invalid buffer parameter: %s (accept: 'endcap', 'join', "
        "'mitre_limit', 'miter_limit', 'quad_segs' and 'side')", key);
      pfree(params1);
      return NULL;
    }
  }
  pfree(params1);

  LWGEOM *lwg;

  /* Empty.Buffer() == Empty[polygon] */
  if (gserialized_is_empty(gs))
  {
    lwg = lwpoly_as_lwgeom(lwpoly_construct_empty(gserialized_get_srid(gs),
      0, 0)); // buffer wouldn't give back z or m anyway
    GSERIALIZED *result = geo_serialize(lwg);
    lwgeom_free(lwg);
    return result;
  }

  lwg = lwgeom_from_gserialized(gs);
  if (! lwg)
    return NULL;
  if (! lwgeom_isfinite(lwg))
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Geometry contains invalid coordinates");
    lwgeom_free(lwg);
    return NULL;
  }

  /* The bounds on the circles the offsets lie on read products of up to the
   * sixth degree of the coordinates, which overflow or underflow far from 1,
   * and some joins an absolute tolerance. A buffer scales with a power of two,
   * which rounds no coordinate in the normal range, so it is read off the
   * geometry brought to a range that holds both and scaled back
   * (#buffer_scale_exponent) */
  int e = buffer_scale_exponent(lwg, size);
  GSERIALIZED *result;
  if (e == 0)
    result = buffer_lwgeom_serialize(gs, lwg, size, join_style, cap_style,
      mitre_limit);
  else
  {
    lwgeom_free(lwg);
    double factor = ldexp(1.0, - e);
    GSERIALIZED *scaled = geo_scale(gs, factor, factor, 1.0);
    GSERIALIZED *unit = buffer_lwgeom_serialize(scaled,
      lwgeom_from_gserialized(scaled), ldexp(size, - e), join_style, cap_style,
      mitre_limit);
    pfree(scaled);
    result = NULL;
    if (unit)
    {
      factor = ldexp(1.0, e);
      result = geo_scale(unit, factor, factor, 1.0);
      pfree(unit);
      /* A buffer reaching beyond the largest double has no coordinates */
      lwg = lwgeom_from_gserialized(result);
      bool finite = lwgeom_isfinite(lwg);
      lwgeom_free(lwg);
      if (! finite)
      {
        pfree(result);
        result = NULL;
      }
    }
  }
  if (! result)
  {
    char *text = geo_out(gs, &size_out);
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The buffer of the geometry is not supported: %s", text);
    pfree(text);
  }
  return result;
}


/*****************************************************************************/