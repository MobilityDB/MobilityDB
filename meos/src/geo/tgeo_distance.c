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
 * @brief Temporal distance functions for temporal geos
 */

#include "geo/geo_funcs.h"
#include "geo/tgeo_distance.h"

/* C */
#include <assert.h>
#include <postgres.h>
#include <utils/timestamp.h>
/* PostGIS */
#include <lwgeodetic_tree.h>

#include <measures.h>
#include <measures3d.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/lifting.h"
#include "temporal/tinstant.h"
#include "temporal/temporal_restrict.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/stbox.h"
#include "temporal/temporal_rtree.h"
#if RGEO
  #include <meos_rgeo.h>
  #include "pose/pose.h"
  #include "rgeo/trgeo.h"
#endif

/* Function not exported by PostGIS */
extern double circ_tree_distance_tree_internal(const CIRC_NODE* n1,
  const CIRC_NODE* n2, double threshold, double* min_dist, double* max_dist,
  GEOGRAPHIC_POINT* closest1, GEOGRAPHIC_POINT* closest2);

/*****************************************************************************
 * Analytic distance engine (shared with the tcbuffer family)
 *
 * A moving disc (centre c1->c2, radius r1->r2; r may be 0 for a moving
 * point) is tested against a geometry decomposed into boundary edges. The
 * nearest-approach kernels (nad/shortestLine/nai) walk a Morton bucket
 * hierarchy with branch-and-bound; the interior test and relationship
 * kernels use the generic R-tree. Radii are parameters, so temporal points
 * (r=0) and temporal circular buffers share one engine.
 *****************************************************************************/

/**
 * @brief Set the real roots of the quadratic a t^2 + b t + c and return their
 * number
 * @details By the quadratic formula, the root with the plus sign first, a
 * coefficient of magnitude at most 1e-18 being taken as zero: where a is, the
 * root of the linear equation b t + c = 0, and none where b is too
 * @param[in] a,b,c Coefficients of the quadratic
 * @param[out] roots Instants, at most two
 */
static int
dist_quadratic_roots(double a, double b, double c, double roots[2])
{
  int n = 0;
  if (fabs(a) > 1e-18)
  {
    double disc = b * b - 4.0 * a * c;
    if (disc >= 0.0)
    {
      double sd = sqrt(disc);
      roots[n++] = (-b + sd) / (2.0 * a);
      roots[n++] = (-b - sd) / (2.0 * a);
    }
  }
  else if (fabs(b) > 1e-18)
    roots[n++] = -c / b;
  return n;
}

/**
 * @brief Set the vertex -B/(2A) of the quadratic A t^2 + B t + C where
 * |A| > 1e-18 and return the number of instants set, 1 or 0
 * @param[in] A,B Coefficients of the quadratic
 * @param[out] roots Instant
 */
static int
dist_stationary_vertex(double A, double B, double roots[1])
{
  if (fabs(A) <= 1e-18)
    return 0;
  roots[0] = -B / (2.0 * A);
  return 1;
}

/**
 * @brief Set the instants at which sqrt(A t^2 + B t + C) - (R0 + DR t) may be
 * stationary and return their number
 * @details They are the real roots of the stationarity equation squared,
 * (A^2 - A DR^2) t^2 + (A B - B DR^2) t + (B^2/4 - C DR^2) = 0
 * (#dist_quadratic_roots), and the vertex -B/(2A) of the quadratic under the
 * root (#dist_stationary_vertex), set only where |A| > 1e-18. A constant
 * radius (DR zero) makes that equation (A t + B/2)^2 = 0, whose double root is
 * the vertex, and the vertex alone is set: the quadratic formula loses half
 * the digits of a double root. Otherwise the vertex is set after the roots
 * where @p vertex is true. #tcbuffer_add_dist_turnpts passes false for a
 * distance clamped at zero, whose stationary breakpoints are only the instants
 * at which the length grows with DR, and #dist_segm_arc_dt passes false since
 * it sets the vertex itself before the roots.
 * @param[in] A,B,C Coefficients of the squared length
 * @param[in] DR Rate of the subtracted value
 * @param[in] vertex True to set the vertex where DR is not zero
 * @param[out] roots Instants, at most three, the roots of the equation first
 */
int
dist_stationary_roots(double A, double B, double C, double DR, bool vertex,
  double roots[3])
{
  int n = 0;
  if (DR != 0.0)
  {
    double DR_2 = DR * DR;
    double a2 = A * (A - DR_2);
    double a1 = B * (A - DR_2);
    double a0 = 0.25 * B * B - C * DR_2;
    n = dist_quadratic_roots(a2, a1, a0, roots);
  }
  if (vertex || DR == 0.0)
    n += dist_stationary_vertex(A, B, &roots[n]);
  return n;
}

/**
 * @brief Minimise f(t) = sqrt(A t^2 + B t + C) - (R0 + DR t) over [lo,hi],
 * setting @p argt, when given, to the argument of the minimum
 * @details Candidates are the interval endpoints and the instants of
 * #dist_stationary_roots. Spurious roots introduced by squaring only add
 * larger values, so the minimum over the candidates is exact.
 */
static double
dist_minfun(double A, double B, double C, double R0, double DR, double lo,
  double hi, double *argt)
{
  double cand[6];
  int nc = 0;
  cand[nc++] = lo;
  cand[nc++] = hi;
  nc += dist_stationary_roots(A, B, C, DR, true, &cand[nc]);
  double best = DBL_MAX, bt = lo;
  for (int i = 0; i < nc; i++)
  {
    double t = cand[i];
    if (t < lo) t = lo;
    if (t > hi) t = hi;
    double q = A * t * t + B * t + C;
    if (q < 0.0) q = 0.0;
    double f = sqrt(q) - (R0 + DR * t);
    if (f < best) { best = f; bt = t; }
  }
  if (argt)
    *argt = bt;
  return best;
}

/**
 * @brief Add to the arrays in the last arguments the edges of a geometry and
 * the face each one bounds
 * @details A member of a collection, a multipolygon or a multisurface, a
 * triangle of a TIN and a face of a polyhedral surface is a face of its own
 * (#relate_reads_union), since two of them may overlap in the plane. An edge
 * bounding no region is of no face, -1
 */
void
dist_geom_collect(const LWGEOM *lw, MeosArray *edges, MeosArray *faces,
  int *nfaces)
{
  if (relate_reads_union(lw))
  {
    const LWCOLLECTION *c = (const LWCOLLECTION *) lw;
    /* The room for the edges of every member is taken once */
    uint32_t npoints = lwgeom_count_vertices(lw);
    edge_array_reserve(edges, npoints);
    edge_array_reserve(faces, npoints);
    for (uint32_t i = 0; i < c->ngeoms; i++)
      dist_geom_collect(c->geoms[i], edges, faces, nfaces);
    return;
  }
  switch (lw->type)
  {
    case POINTTYPE:
    case MULTIPOINTTYPE:
    case LINETYPE:
    case MULTILINETYPE:
    case POLYGONTYPE:
    case TRIANGLETYPE:
    case CIRCSTRINGTYPE:
    case COMPOUNDTYPE:
    case CURVEPOLYTYPE:
    case MULTICURVETYPE:
    {
      size_t k = edges->count;
      geom_add_edges(lw, edges);
      int face = -1;
      for (; k < edges->count; k++)
      {
        const Edge *e = (const Edge *) edges->elems + k;
        int f = -1;
        if (e->etype == EDGE_POLYSEG || e->etype == EDGE_POLYARC)
        {
          if (face < 0)
            face = (*nfaces)++;
          f = face;
        }
        meos_array_add_intl(faces, &f);
      }
      return;
    }
    /* Every type liblwgeom numbers is answered above, so this one is reached
     * only by a type added after this code, which is reported as
     * #geom_meos_coverage reports it */
    default:
      meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
        "Unsupported geometry type");
      return;
  }
}

/**
 * @brief Decompose a geometry into the edges the distance engine reads, with
 * their overall bounding box and whether any bounds a region
 * @details The edges are those #geom_extract_edges gives every native kernel:
 * straight segments, circular arcs and points. The caller builds the index it
 * reads them through, the Morton buckets of the nearest-approach kernels
 * (#dist_geom_build) or the R-tree of the relationship kernels. A geometry
 * whose surfaces may overlap in the plane (#relate_reads_union) also gets
 * the face each region edge bounds (#dist_geom_collect), so that
 * #dist_geom_point_inside reads a point covered by two faces as inside
 * @return False when the engine does not decompose the geometry or the
 * geometry has no edge, so the caller falls back to the exact path
 */
bool
dist_geom_decompose(const GSERIALIZED *gs, DistGeom *g)
{
  LWGEOM *lw = lwgeom_from_gserialized(gs);
  if (! lw)
    return false;
  if (geom_meos_coverage(lw) != 1)
  {
    lwgeom_free(lw);
    return false;
  }
  MeosArray *edges, *faces = NULL;
  int nfaces = 0;
  if (relate_reads_union(lw))
  {
    edges = meos_array_create(sizeof(Edge));
    faces = meos_array_create(sizeof(int));
    dist_geom_collect(lw, edges, faces, &nfaces);
  }
  else
    edges = geom_extract_edges(lw);
  lwgeom_free(lw);
  int n = (int) edges->count;
  if (n == 0)
  {
    edge_array_destroy(edges);
    if (faces)
      meos_array_destroy(faces);
    return false;
  }
  const Edge *segs = (const Edge *) edges->elems;
  bool has_poly = false;
  double gxmin = DBL_MAX, gymin = DBL_MAX, gxmax = -DBL_MAX, gymax = -DBL_MAX;
  for (int k = 0; k < n; k++)
  {
    const Edge *s = &segs[k];
    has_poly |= (s->etype == EDGE_POLYSEG || s->etype == EDGE_POLYARC);
    if (s->xmin < gxmin) gxmin = s->xmin;
    if (s->ymin < gymin) gymin = s->ymin;
    if (s->xmax > gxmax) gxmax = s->xmax;
    if (s->ymax > gymax) gymax = s->ymax;
  }
  /* The faces are read only where two of them may cover one point */
  int *face = NULL;
  uint8 *state = NULL;
  int *touched = NULL;
  if (nfaces > 1)
  {
    face = palloc(sizeof(int) * n);
    memcpy(face, faces->elems, sizeof(int) * n);
    state = palloc0(sizeof(uint8) * nfaces);
    touched = palloc(sizeof(int) * nfaces);
  }
  if (faces)
    meos_array_destroy(faces);
  *g = (DistGeom) { .one = EDGE_SEGMENT_INIT, .segs = segs, .n = n,
    .has_poly = has_poly,
    .xmin = gxmin, .ymin = gymin, .xmax = gxmax, .ymax = gymax,
    .edges = edges, .face = face, .nfaces = nfaces, .state = state,
    .touched = touched };
  return true;
}


/**
 * @brief Apply the rightward-ray crossings of one polygon-boundary edge to the
 * even-odd accumulator @p inside
 * @details The parity of the crossings of a segment (#point_segm_ray_parity)
 * or an arc (#point_arc_ray_parity) is read exactly on the input doubles, the
 * point standing as #point_line_side_moved moves it, so that the crossings
 * along a ring tell whether it lies inside at every scale. A point on the ring
 * reads either way, which a caller does not ask: the nearest approach of a
 * point on the boundary is 0 from its edge, and a disk centred on it crosses
 * it. Point, line, and standalone (1D) arc edges, which bound no region,
 * contribute nothing.
 */
static void
dist_poly_seg_raycross(const Edge *s, double x, double y,
  bool *inside)
{
  const double p[2] = {x, y};
  if (s->etype == EDGE_POLYARC)
  {
    ExactArc arc;
    exact_arc_from_edge(s, &arc);
    if (point_arc_ray_parity(p, &arc))
      *inside = ! *inside;
    return;
  }
  if (s->etype != EDGE_POLYSEG)
    return;
  const double a[2] = {s->x1, s->y1}, b[2] = {s->x2, s->y2};
  if (point_segm_ray_parity(p, a, b))
    *inside = ! *inside;
  return;
}

/**
 * @brief Minimum of [ dist(c, p) - r(t) ] for t in [0,1], where the centre c
 * rests and p is a point, writing in the last argument the t that attains it
 * @details The radius is largest at the end it grows to, where the minimum
 * lies. Where the disc stands clear of the point, the value is the distance
 * less that radius as #point_distance_offset_exact answers it, the double
 * nearest the exact one. Where it reaches the point, the value is the distance
 * as #point_distance_exact answers it less the radius, which is not positive:
 * the radius is a double, so a distance no greater than it rounds to no more
 * than it, and the callers read how far below zero it is to rank overlaps.
 * The squared distance that the quadratic of #dist_minfun reads leaves the
 * range of a double long before the distance does: it is infinite for two
 * points 1e200 apart and zero for two points 1e-200 apart.
 */
static double
dist_rest_point(double cx, double cy, double r1, double r2, double px,
  double py, double *argt)
{
  bool grows = r2 > r1;
  if (argt)
    *argt = grows ? 1.0 : 0.0;
  double r = grows ? r2 : r1;
  const double c[2] = {cx, cy}, p[2] = {px, py};
  double clear = point_distance_offset_exact(c, p, 2, r);
  return (clear > 0.0) ? clear : point_distance_exact(c, p, 2) - r;
}

/**
 * @brief Minimum of [ dist(c, edge) - r(t) ] for t in [0,1], where the centre
 * c rests and the edge is a segment, writing in the last argument the t that
 * attains it
 * @details The twin of #dist_rest_point for a segment; the callers answer a
 * degenerate edge, a point, by #dist_rest_point. The radius is largest at the
 * end it grows to, where the minimum lies. Where the disc stands clear of the
 * edge, the value is the distance less that radius as
 * #point_segment_distance_offset_exact answers it, the double nearest the
 * exact one. Where the disc reaches the edge, the value is the rounded
 * distance to the nearest point of the edge, that of
 * #point_segment_param_exact, less the radius, not positive, which the
 * callers read to rank overlaps.
 */
static double
dist_rest_segment(double cx, double cy, double r1, double r2, const Edge *e,
  double *argt)
{
  bool grows = r2 > r1;
  if (argt)
    *argt = grows ? 1.0 : 0.0;
  double r = grows ? r2 : r1;
  const double c[2] = {cx, cy}, a[2] = {e->x1, e->y1}, b[2] = {e->x2, e->y2};
  double clear = point_segment_distance_offset_exact(c, a, b, 2, r);
  if (clear > 0.0)
    return clear;
  /* The rounded distance to the nearest point of the edge
   * (#point_segment_param_exact), less the radius */
  double q[2];
  (void) point_segment_param_exact(c, a, b, 2, q);
  double d = hypot(cx - q[0], cy - q[1]) - r;
  return (d < 0.0) ? d : 0.0;
}

/**
 * @brief Bound in doubles the distance of a 2D point to a segment less a
 * radius, given by their coordinates (#point_segment_bounds)
 */
static pg_attribute_always_inline bool
point_segment_bounds_xy(double px, double py, double ax, double ay, double bx,
  double by, double r, double *lo, double *hi)
{
  const double p[2] = {px, py}, a[2] = {ax, ay}, b[2] = {bx, by};
  return point_segment_bounds(p, a, b, 2, r, lo, hi);
}

/**
 * @brief Bound in doubles what #dist_segm_edge_mindist answers for a centre
 * at rest against a straight edge
 * @details The bounds of #point_segment_bounds for the centre and the edge,
 * less the larger radius, which is what #dist_rest_point and
 * #dist_rest_segment answer: the disc is largest at the end it grows to. A
 * search ranks the edges by them without the exact distance of each
 * @param[in] cx,cy The centre
 * @param[in] r1,r2 The radius at the two ends of the unit
 * @param[in] e The edge, straight
 * @param[out] lo,hi The bounds
 * @return false where #point_segment_bounds declines, which leaves the edge to
 * the exact kernels
 */
bool
dist_rest_bounds(double cx, double cy, double r1, double r2, const Edge *e,
  double *lo, double *hi)
{
  return point_segment_bounds_xy(cx, cy, e->x1, e->y1, e->x2, e->y2,
    (r2 > r1) ? r2 : r1, lo, hi);
}

/**
 * @brief Minimum of dist(c(t), edge) for t in [0,1], where the point c moves
 * from (cx1,cy1) to (cx2,cy2) and the edge is straight, writing in the last
 * argument the t that attains it
 * @details The twin of #dist_rest_segment for a moving point, whose path is a
 * segment. Two segments meet or not by exact orientations
 * (#linesegm_intersect), and where they meet the distance is 0, at the
 * instant of their first common point. Two segments that do not meet are
 * nearest at an end of one of them, so the distance is the least of the
 * distances of the two ends of the path to the edge and of the two ends of the
 * edge to the path: which ones reach it, by their squares
 * (#segment_distance_square), and the distance rounded once to the double
 * nearest it (#point_segment_distance_offset_exact). The instant is the
 * earliest at which the least is reached: an end of the path, or the
 * position of an edge end along it (#point_segment_param_exact), read for
 * the end that reaches it. Where the squares are not
 * compared, each of the four is rounded, and rounding is monotone, so the
 * least of them is the double nearest the least distance. The event of the
 * distance whose exact fraction the instant rounds is set in @p argev
 * (#point_motion_edge_event): the crossing of the line of the edge, or the
 * closest approach to an end of the edge where the path runs along it from
 * that end or the least is reached at it, and -1 at an end of the path
 */
static double
dist_moving_segment(double cx1, double cy1, double cx2, double cy2,
  const Edge *e, double *argt, int *argev)
{
  double lo[4];
  IntersectResult meet = linesegm_intersect_at(cx1, cy1, cx2, cy2, e->x1,
    e->y1, e->x2, e->y2, lo);
  if (meet.type != INTERSECT_NONE)
  {
    if (argt)
      *argt = meet.t0;
    if (argev)
    {
      /* Where an end of the edge lies off the line of the path the meeting
       * is the crossing of the line of the edge, as #linesegm_intersect_at
       * tells; along it the first shared point is the start of the path or
       * an end of the edge */
      if (cross_product_sign(cx1, cy1, cx2, cy2, cx1, cy1, e->x1, e->y1) != 0 ||
          cross_product_sign(cx1, cy1, cx2, cy2, cx1, cy1, e->x2, e->y2) != 0)
        *argev = EDGE_EVENT_LINE;
      else if (lo[0] == cx1 && lo[1] == cy1)
        *argev = -1;
      else
        *argev = (lo[0] == e->x1 && lo[1] == e->y1) ?
          EDGE_EVENT_NEAR_START : EDGE_EVENT_NEAR_END;
    }
    return 0.0;
  }
  const double c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
  const double a[2] = {e->x1, e->y1}, b[2] = {e->x2, e->y2};
  const double *pt[4][3] = {{c1, a, b}, {c2, a, b}, {a, c1, c2}, {b, c1, c2}};
  /* The path moves where its ends differ, and an edge end then stands at its
   * position along it, read once the end that reaches the least is known;
   * on a path of no length the edge ends stand at its start */
  const bool moves = (cx1 != cx2 || cy1 != cy2);
  double cand[4], t[4] = {0.0, 1.0, 0.0, 0.0};
  int mask = segment_distance_square(c1, c2, a, b, 2);
  if (mask > 0)
  {
    /* The earliest of the distances that reach the least, rounded once. The
     * instant of each is the position along the path of c1, c2, a and b, so
     * two compare exactly (#linesegm_param_cmp) rather than by their rounded
     * quotients; a path of no length has the instants 0 and 1 of its ends */
    const double *at[4] = {c1, c2, a, b};
    int w = -1;
    for (int i = 0; i < 4; i++)
    {
      if (! (mask & (1 << i)))
        continue;
      if (w < 0 || (moves ? linesegm_param_cmp(c1, c2, at[i], at[w]) < 0 :
          t[i] < t[w]))
        w = i;
    }
    if (argt)
      *argt = (moves && w >= 2) ?
        point_segment_param_exact(at[w], c1, c2, 2, NULL) : t[w];
    if (argev)
      *argev = (moves && w >= 2) ? EDGE_EVENT_NEAR_START + (w - 2) : -1;
    return point_segment_distance_offset_exact(pt[w][0], pt[w][1], pt[w][2],
      2, 0.0);
  }
  for (int i = 0; i < 4; i++)
    cand[i] = point_segment_distance_offset_exact(pt[i][0], pt[i][1],
      pt[i][2], 2, 0.0);
  const double *at[4] = {c1, c2, a, b};
  int w = 0;
  for (int i = 1; i < 4; i++)
  {
    if (cand[i] < cand[w] || (cand[i] == cand[w] &&
        (moves ? linesegm_param_cmp(c1, c2, at[i], at[w]) < 0 :
          t[i] < t[w])))
      w = i;
  }
  if (argt)
    *argt = (moves && w >= 2) ?
      point_segment_param_exact(at[w], c1, c2, 2, NULL) : t[w];
  if (argev)
    *argev = (moves && w >= 2) ? EDGE_EVENT_NEAR_START + (w - 2) : -1;
  return cand[w];
}

/**
 * @brief Minimum of [ dist(c(t), edge) - r ] for t in [0,1], where the centre
 * moves from (cx1,cy1) to (cx2,cy2) and the radius r does not change
 * @details The twin of #dist_moving_segment for a circular buffer: the path
 * and the edge are two segments, and the disc stands clear of the edge exactly
 * where their distance exceeds the radius. They meet or not by exact
 * orientations (#linesegm_intersect); two that do not meet are nearest at an
 * end of one of them, so the distance less the radius is the least of the
 * four distances of an end to the other segment less the radius. The radius
 * is the same for the four, so the least is that of the least distance, found
 * by their squares (#segment_distance_square), and it is rounded once to the
 * double nearest it (#point_segment_distance_offset_exact); where the squares
 * are not compared, each of the four is rounded, and rounding is monotone, so
 * the least of them is the double nearest the least. Where the disc reaches
 * the edge, the value is the distance of the two segments as
 * #dist_moving_segment answers it less the radius, not positive, which the
 * callers read to rank overlaps
 */
static double
dist_moving_offset(double cx1, double cy1, double cx2, double cy2,
  const Edge *e, double r)
{
  IntersectResult meet = linesegm_intersect(cx1, cy1, cx2, cy2, e->x1, e->y1,
    e->x2, e->y2);
  if (meet.type == INTERSECT_NONE)
  {
    const double c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
    const double a[2] = {e->x1, e->y1}, b[2] = {e->x2, e->y2};
    int mask = segment_distance_square(c1, c2, a, b, 2);
    if (mask > 0)
    {
      const double *pt[4][3] = {{c1, a, b}, {c2, a, b}, {a, c1, c2},
        {b, c1, c2}};
      int w = 0;
      while (! (mask & (1 << w)))
        w++;
      double clear = point_segment_distance_offset_exact(pt[w][0], pt[w][1],
        pt[w][2], 2, r);
      if (clear > 0.0)
        return clear;
      return dist_moving_segment(cx1, cy1, cx2, cy2, e, NULL, NULL) - r;
    }
    double clear = fmin(
      fmin(point_segment_distance_offset_exact(c1, a, b, 2, r),
        point_segment_distance_offset_exact(c2, a, b, 2, r)),
      fmin(point_segment_distance_offset_exact(a, c1, c2, 2, r),
        point_segment_distance_offset_exact(b, c1, c2, 2, r)));
    if (clear > 0.0)
      return clear;
  }
  return dist_moving_segment(cx1, cy1, cx2, cy2, e, NULL, NULL) - r;
}

/**
 * @brief Minimum of [ dist(c(t), edge) - r(t) ] for t in [0,1], where the
 * centre moves from (cx1,cy1) to (cx2,cy2) and the radius changes from r1 to
 * r2, the double nearest it, or 0 where the disc reaches the edge
 * @details The twin of #dist_moving_offset for a radius that changes. Over the
 * instants of the segment and the points of the edge the distance less the
 * radius is convex, a norm of an affine map less an affine map. Where the
 * path does not meet the edge (#linesegm_intersect) it is smooth, and where
 * it is stationary inside, the centre lies over the edge and the distance to
 * its line less the radius is affine in time with slope zero, so its least is
 * also reached on the boundary of the domain: at the start or the end of the
 * segment against the edge, each the double nearest the exact one
 * (#point_segment_distance_offset_exact), or against an end of the edge, the
 * disc moving against a point (#point_motion_point_offset_exact). Rounding is
 * monotone, so the least of the four is the double nearest the least. A
 * caller reading only a value below @p below passes it: an end of the edge
 * the disc is certainly never within @p below of
 * (#point_motion_dwithin_never) is not searched, and the value then answered
 * is below @p below exactly where the least is, and the double nearest it
 * there
 */
static double
dist_moving_varying(double cx1, double cy1, double cx2, double cy2,
  const Edge *e, double r1, double r2, double below)
{
  const double c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
  const double a[2] = {e->x1, e->y1}, b[2] = {e->x2, e->y2};
  bool point = point_eq(a, b, 2);
  if (! point)
  {
    IntersectResult meet = linesegm_intersect(cx1, cy1, cx2, cy2, e->x1,
      e->y1, e->x2, e->y2);
    if (meet.type != INTERSECT_NONE)
      return 0.0;
  }
  double result = point ? DBL_MAX : fmin(
    point_segment_distance_offset_exact(c1, a, b, 2, r1),
    point_segment_distance_offset_exact(c2, a, b, 2, r2));
  const double *ends[2] = {a, b};
  for (int i = 0; i < (point ? 1 : 2); i++)
  {
    double bound = fmin(result, below);
    if (bound < DBL_MAX && point_motion_dwithin_never(c1, c2, ends[i], 2, r1,
        r2, bound))
      continue;
    result = fmin(result, point_motion_point_offset_exact(c1, c2, ends[i], 2,
      r1, r2));
  }
  return result;
}

/**
 * @brief Bound in doubles what #dist_moving_segment answers for a moving
 * point, and #dist_moving_offset for a circular buffer of constant radius
 * @details Where the path and the edge do not meet, both kernels answer from
 * the four distances of an end of one segment to the other, each the double
 * nearest the exact one, less the radius: their least where the disc stands
 * clear and the least distance less the radius, rounded, where it does not.
 * Each of the four lies within the bounds #point_segment_bounds gives for it,
 * and rounding is monotone, so the answer lies between the least of the lower
 * bounds and the least of the upper ones. Where the path and the edge meet
 * the answer is the radius below zero, which no end distance bounds, so a
 * meeting, decided by the exact orientations the kernels read
 * (#linesegm_intersect), leaves the edge to them
 * @param[in] cx1,cy1,cx2,cy2 The path of the centre
 * @param[in] r The radius, the same at both ends of the unit
 * @param[in] e The edge, straight
 * @param[out] lo,hi The bounds
 * @return false where the path meets the edge, or where #point_segment_bounds
 * declines one of the four distances, which leaves the edge to the exact
 * kernels
 */
static bool
dist_moving_bounds(double cx1, double cy1, double cx2, double cy2, double r,
  const Edge *e, double *lo, double *hi)
{
  IntersectResult meet = linesegm_intersect(cx1, cy1, cx2, cy2, e->x1, e->y1,
    e->x2, e->y2);
  if (meet.type != INTERSECT_NONE)
    return false;
  double l[4], h[4];
  if (! point_segment_bounds_xy(cx1, cy1, e->x1, e->y1, e->x2, e->y2, r, &l[0],
        &h[0]) ||
      ! point_segment_bounds_xy(cx2, cy2, e->x1, e->y1, e->x2, e->y2, r, &l[1],
        &h[1]) ||
      ! point_segment_bounds_xy(e->x1, e->y1, cx1, cy1, cx2, cy2, r, &l[2],
        &h[2]) ||
      ! point_segment_bounds_xy(e->x2, e->y2, cx1, cy1, cx2, cy2, r, &l[3],
        &h[3]))
    return false;
  *lo = fmin(fmin(l[0], l[1]), fmin(l[2], l[3]));
  *hi = fmin(fmin(h[0], h[1]), fmin(h[2], h[3]));
  return true;
}

/**
 * @brief Bound in doubles what #dist_moving_varying answers for a circular
 * buffer whose radius changes
 * @details The twin of #dist_moving_varying: the least of the distances of
 * the two ends of the path to the edge, less the radius at each end
 * (#point_segment_bounds), and of the disc moving against each end of the
 * edge (#point_motion_point_offset_bounds), each held between its bounds, so
 * the answer lies between the least of the lower bounds and the least of the
 * upper ones. An end of the edge the disc is certainly never within @p below
 * or the least upper bound of (#point_motion_dwithin_never) is not searched,
 * and that distance, which it exceeds, stands as its lower bound
 * @param[in] cx1,cy1,cx2,cy2 The path of the centre
 * @param[in] r1,r2 The radius at the two ends of the unit
 * @param[in] e The edge, straight
 * @param[in] below The value above which the caller reads nothing
 * @param[out] lo,hi The bounds, lo positive
 * @return false where the path meets the edge, where a bound declines, or
 * where the disc may reach the edge, which leaves the edge to the exact
 * kernels
 */
static bool
dist_varying_bounds(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e, double below, double *lo, double *hi)
{
  const double c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
  const double a[2] = {e->x1, e->y1}, b[2] = {e->x2, e->y2};
  bool point = point_eq(a, b, 2);
  double l = DBL_MAX, h = DBL_MAX;
  if (! point)
  {
    IntersectResult meet = linesegm_intersect(cx1, cy1, cx2, cy2, e->x1,
      e->y1, e->x2, e->y2);
    if (meet.type != INTERSECT_NONE)
      return false;
    double l1, h1, l2, h2;
    if (! point_segment_bounds_xy(cx1, cy1, a[0], a[1], b[0], b[1], r1, &l1,
          &h1) ||
        ! point_segment_bounds_xy(cx2, cy2, a[0], a[1], b[0], b[1], r2, &l2,
          &h2))
      return false;
    l = fmin(l1, l2);
    h = fmin(h1, h2);
  }
  const double *ends[2] = {a, b};
  for (int i = 0; i < (point ? 1 : 2); i++)
  {
    double bound = fmin(h, below);
    if (bound < DBL_MAX && point_motion_dwithin_never(c1, c2, ends[i], 2, r1,
        r2, bound))
    {
      l = fmin(l, bound);
      continue;
    }
    double le, he;
    if (! point_motion_point_offset_bounds(c1, c2, ends[i], 2, r1, r2, &le,
        &he))
      return false;
    l = fmin(l, le);
    h = fmin(h, he);
  }
  if (! (l > 0.0))
    return false;
  *lo = l;
  *hi = h;
  return true;
}

/**
 * @brief Minimum of [ dist(c(t), edge) - r(t) ] for t in [0,1], where the
 * centre moves from (cx1,cy1) to (cx2,cy2) and the radius from r1 to r2, for
 * a caller reading only a value below @p below (#dist_moving_varying)
 */
static double
dist_segm_edge_mindist_below(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e, double below);

/**
 * @brief Minimum of [ dist(c(t), edge) - r(t) ] for t in [0,1], where the
 * centre moves from (cx1,cy1) to (cx2,cy2) and the radius from r1 to r2
 */
double
dist_segm_edge_mindist(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e)
{
  return dist_segm_edge_mindist_below(cx1, cy1, cx2, cy2, r1, r2, e, DBL_MAX);
}

/**
 * @brief Split the unit time [0,1] of a centre moving from (cx1,cy1) to
 * (cx2,cy2) where the foot of the centre on an edge passes its start or its
 * end, setting in @p pc, of at most three pieces, the quadratic of the
 * squared distance over each: to the start, to the end, or to the supporting
 * line of the edge
 * @details A degenerate edge, a point, is one piece, [0,1], at the distance
 * to that point, and sets @p point when given. A piece shorter than 1e-15 is
 * left out.
 * @return The number of pieces
 */
int
dist_segm_edge_pieces(double cx1, double cy1, double cx2, double cy2,
  const Edge *e, DistEdgePiece *pc, bool *point)
{
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double ax = e->x1, ay = e->y1, bx = e->x2, by = e->y2;
  const double ux = bx - ax, uy = by - ay;
  const double l2 = ux * ux + uy * uy;
  /* Degenerate edge (a point): distance to that point over the whole t */
  if (point)
    *point = l2 <= 1e-24;
  if (l2 <= 1e-24)
  {
    pc[0].lo = 0.0; pc[0].hi = 1.0;
    pc[0].A = dcx * dcx + dcy * dcy;
    dist_point_quad_coefs(cx1, cy1, dcx, dcy, ax, ay, &pc[0].B, &pc[0].C);
    return 1;
  }

  /* Projection parameter s(t) = (s0 + s1 t) / l2, split [0,1] at s=0, s=1 */
  const double s0 = (cx1 - ax) * ux + (cy1 - ay) * uy;
  const double s1 = dcx * ux + dcy * uy;
  double bp[4];
  int nb = 0;
  bp[nb++] = 0.0;
  bp[nb++] = 1.0;
  if (fabs(s1) > 1e-18)
  {
    double ta = -s0 / s1, tb = (l2 - s0) / s1;
    if (ta > 0.0 && ta < 1.0) bp[nb++] = ta;
    if (tb > 0.0 && tb < 1.0) bp[nb++] = tb;
  }
  /* Sort the (at most 4) breakpoints */
  for (int i = 0; i < nb; i++)
    for (int j = i + 1; j < nb; j++)
      if (bp[j] < bp[i]) { double tmp = bp[i]; bp[i] = bp[j]; bp[j] = tmp; }
  int np = 0;
  for (int k = 0; k + 1 < nb; k++)
  {
    double lo = bp[k], hi = bp[k + 1];
    if (hi - lo < 1e-15) continue;
    double mt = 0.5 * (lo + hi);
    double s = (s0 + s1 * mt) / l2;
    DistEdgePiece *q = &pc[np++];
    q->lo = lo; q->hi = hi;
    if (s <= 0.0)
    {
      /* Closest to the edge start A */
      q->A = dcx * dcx + dcy * dcy;
      dist_point_quad_coefs(cx1, cy1, dcx, dcy, ax, ay, &q->B, &q->C);
    }
    else if (s >= 1.0)
    {
      /* Closest to the edge end B */
      q->A = dcx * dcx + dcy * dcy;
      dist_point_quad_coefs(cx1, cy1, dcx, dcy, bx, by, &q->B, &q->C);
    }
    else
    {
      /* Perpendicular distance: cross(c(t)-A, u) / |u| */
      double k0 = (cx1 - ax) * uy - (cy1 - ay) * ux;
      double k1 = dcx * uy - dcy * ux;
      q->A = k1 * k1 / l2;
      q->B = 2.0 * k0 * k1 / l2;
      q->C = k0 * k0 / l2;
    }
  }
  return np;
}

/**
 * @brief Minimum of [ dist(c(t), edge) - r(t) ] for t in [0,1] over the
 * pieces of #dist_segm_edge_pieces, setting @p out_t, when given, to the
 * argument of the minimum
 * @details The kernel under #dist_segm_edge_mindist and #dist_segm_edge_dt,
 * which read the cases it does not before it
 */
static double
dist_segm_edge_walk(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e, double *out_t)
{
  const double dr = r2 - r1;
  DistEdgePiece pc[3];
  bool point;
  int np = dist_segm_edge_pieces(cx1, cy1, cx2, cy2, e, pc, &point);
  if (point)
    return dist_minfun(pc[0].A, pc[0].B, pc[0].C, r1, dr, 0.0, 1.0, out_t);
  double best = DBL_MAX, bt = 0.0;
  for (int k = 0; k < np; k++)
  {
    double rt;
    double m = dist_minfun(pc[k].A, pc[k].B, pc[k].C, r1, dr, pc[k].lo,
      pc[k].hi, &rt);
    if (m < best) { best = m; bt = rt; }
  }
  if (out_t)
    *out_t = bt;
  return best;
}

static double
dist_segm_edge_mindist_below(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e, double below)
{
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double ax = e->x1, ay = e->y1, bx = e->x2, by = e->y2;

  /* A centre at rest and a point, a degenerate edge, are a pair of points */
  if (dcx == 0.0 && dcy == 0.0 && ax == bx && ay == by)
    return dist_rest_point(cx1, cy1, r1, r2, ax, ay, NULL);
  /* A centre at rest against a segment */
  if (dcx == 0.0 && dcy == 0.0)
    return dist_rest_segment(cx1, cy1, r1, r2, e, NULL);
  /* A centre moving against a point, a degenerate edge, with a constant
   * radius: the point against the path of the centre, where the disc stands
   * clear of it */
  if (ax == bx && ay == by && r1 == r2)
  {
    const double p[2] = {ax, ay}, c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
    double clear = point_segment_distance_offset_exact(p, c1, c2, 2, r1);
    if (clear > 0.0 || r1 == 0.0)
      return clear;
  }
  /* A point moving against the edge */
  if (r1 == 0.0 && r2 == 0.0)
    return dist_moving_segment(cx1, cy1, cx2, cy2, e, NULL, NULL);
  /* A circular buffer of constant radius moving against the edge */
  if (r1 == r2)
    return dist_moving_offset(cx1, cy1, cx2, cy2, e, r1);
  /* A circular buffer whose radius changes, clear of the edge */
  double clear = dist_moving_varying(cx1, cy1, cx2, cy2, e, r1, r2, below);
  if (clear > 0.0)
    return clear;

  /* The disc reaches the edge: the least below is not positive, which the
   * callers read to rank overlaps */
  return fmin(dist_segm_edge_walk(cx1, cy1, cx2, cy2, r1, r2, e, NULL), 0.0);
}

/**
 * @brief Frame the distance kernels read an arc edge in
 * @details The arc is read off its chord and the inscribed angle at its middle
 * vertex (#lw_arc_frame), as the distance of a point to an arc reads it,
 * rather than off its circumcentre: the chord is made of input vertices, and
 * the circumcentre of a nearly straight arc lies far from them
 */
typedef struct
{
  double wx, wy;  /**< Offset from the centre to the start of the arc, S - O */
  double nx, ny;  /**< Unit normal of the chord, toward the arc */
  double cosa;    /**< Cosine of the inscribed angle at the middle vertex */
  double radius;  /**< Radius, |W|, which the frame reads as half the chord
                       over the sine of the inscribed angle */
  bool chord;     /**< True when the arc is read off its chord */
} DistArc;

/**
 * @brief Set the frame of an arc edge
 * @details A half of a circle given by its diameter, and an arc the frame
 * cannot read, keep the centre of the edge and the angular test of its span
 */
static void
dist_arc_init(const Edge *e, DistArc *a)
{
  a->chord = false;
  if (e->ext->diameter)
  {
    /* The centre of the circle on a diameter is the middle of the diameter */
    a->wx = (e->ext->sx - e->ext->ex) / 2.0;
    a->wy = (e->ext->sy - e->ext->ey) / 2.0;
    a->radius = hypot(a->wx, a->wy);
    return;
  }
  POINT2D a1 = {e->ext->sx, e->ext->sy}, a2 = {e->ext->mx, e->ext->my}, a3 = {e->ext->ex, e->ext->ey};
  LW_ARC_FRAME f;
  if (lw_arc_frame(&a1, &a2, &a3, &f) && f.sina != 0.0)
  {
    /* C - A1 is half the chord plus hc along the normal toward the arc */
    double hc = f.half * f.cosa / f.sina;
    a->wx = - ((a3.x - a1.x) / 2.0 + f.nx * hc);
    a->wy = - ((a3.y - a1.y) / 2.0 + f.ny * hc);
    a->nx = f.nx;
    a->ny = f.ny;
    a->cosa = f.cosa;
    a->radius = f.half / f.sina;
    a->chord = true;
    return;
  }
  a->wx = e->ext->sx - e->ext->cx;
  a->wy = e->ext->sy - e->ext->cy;
  a->radius = e->ext->radius;
  return;
}

/**
 * @brief Return the power of a point with respect to the circle of an arc
 * edge, |P - O|^2 - R^2
 * @details The power is read from the start S of the arc, an input vertex on
 * the circle: with X = P - S and W = S - O it is |X|^2 + 2 X.W, whose terms
 * keep the scale of the distance of the point to the arc where the circle is
 * far larger than the arc
 */
static inline double
dist_arc_power(double px, double py, const Edge *e, const DistArc *a)
{
  double xx = px - e->ext->sx, xy = py - e->ext->sy;
  return xx * xx + xy * xy + 2.0 * (xx * a->wx + xy * a->wy);
}

/**
 * @brief Return the signed distance of a point to the circle of an arc edge,
 * |P - O| - R
 * @details It is the power over |P - O| + R, which subtracts no two quantities
 * on the scale of the radius
 */
static inline double
dist_arc_delta(double px, double py, const Edge *e, const DistArc *a)
{
  double pw = dist_arc_power(px, py, e, a);
  double q = pw + a->radius * a->radius;
  if (q < 0.0)
    q = 0.0;
  return pw / (sqrt(q) + a->radius);
}

/**
 * @brief Return true if the point of the circle of an arc edge nearest to a
 * point lies on the arc
 * @details Read in the frame of the arc, the nearest point lies on the arc
 * when the height of the point above the chord, toward the arc, is at least
 * minus its signed distance to the circle times the cosine of the inscribed
 * angle, the test #lw_dist2d_pt_arc makes. Its angle from a centre far from
 * the arc is not read: an angular tolerance there is a length the arc may not
 * reach
 */
static inline bool
dist_arc_on_span(double px, double py, const Edge *e, const DistArc *a)
{
  if (! a->chord)
    return arc_contains_angle(e, atan2(py - e->ext->cy, px - e->ext->cx));
  double qn = (px - e->ext->sx) * a->nx + (py - e->ext->sy) * a->ny;
  return qn >= - dist_arc_delta(px, py, e, a) * a->cosa;
}

/**
 * @brief Return in the last arguments the linear and constant coefficients of
 * the power of a moving point with respect to the circle of an arc edge
 * @details The point moves from (cx1, cy1) by (dcx, dcy) as t goes from 0 to
 * 1, and its power is a t^2 + b t + c with a = dcx^2 + dcy^2, the power at
 * t = 0 being c (#dist_arc_power)
 */
void
dist_arc_power_coefs(double cx1, double cy1, double dcx, double dcy,
  const Edge *e, double *b, double *c)
{
  DistArc a;
  dist_arc_init(e, &a);
  double xx = cx1 - e->ext->sx, xy = cy1 - e->ext->sy;
  *c = xx * xx + xy * xy + 2.0 * (xx * a.wx + xy * a.wy);
  *b = 2.0 * (dcx * (xx + a.wx) + dcy * (xy + a.wy));
  return;
}

/**
 * @brief Set the instants at which a moving point crosses the circle of an
 * arc edge and return their number
 * @details They are the roots of its power with respect to the circle
 * (#dist_arc_power_coefs), a t^2 + b t + c with a = dcx^2 + dcy^2
 * (#dist_quadratic_roots)
 * @param[in] cx1,cy1 Point at t = 0
 * @param[in] dcx,dcy Displacement of the point from t = 0 to t = 1
 * @param[in] e Edge
 * @param[out] roots Instants, at most two
 */
int
dist_arc_crossings(double cx1, double cy1, double dcx, double dcy,
  const Edge *e, double roots[2])
{
  const double a = dcx * dcx + dcy * dcy;
  double b, c;
  dist_arc_power_coefs(cx1, cy1, dcx, dcy, e, &b, &c);
  return dist_quadratic_roots(a, b, c, roots);
}

/**
 * @brief Minimum of [ dist(c(t), arc) - r(t) ] for t in [0,1], setting
 * @p out_t, when given, to the argument of the minimum (#dist_segm_arc_mindist
 * states how it is found)
 */
static double
dist_segm_arc_dt(double cx1, double cy1, double cx2, double cy2, double r1,
  double r2, const Edge *e, double *out_t)
{
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double dr = r2 - r1;
  const double px = e->ext->cx, py = e->ext->cy;
  const double A = dcx * dcx + dcy * dcy;
  double B, C;
  dist_point_quad_coefs(cx1, cy1, dcx, dcy, px, py, &B, &C);

  double cand[8];
  int nc = 0;
  cand[nc++] = 0.0;
  cand[nc++] = 1.0;
  /* Circle crossings: the roots of the power of the moving centre */
  DistArc arc;
  dist_arc_init(e, &arc);
  nc += dist_arc_crossings(cx1, cy1, dcx, dcy, e, &cand[nc]);
  /* Vertex of Q, the closest approach to the centre, and the stationary
   * points of | sqrt(Q) - R | - r(t), whose squared equation
   * (Q')^2 = 4 dr^2 Q does not depend on R; at a constant radius the vertex
   * is their only instant */
  if (dr != 0.0)
    nc += dist_stationary_vertex(A, B, &cand[nc]);
  nc += dist_stationary_roots(A, B, C, dr, false, &cand[nc]);

  double best = DBL_MAX, bt = 0.0;
  /* On-span candidates: exact distance to the arc's circle, angle-gated */
  for (int i = 0; i < nc; i++)
  {
    double t = cand[i];
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    double cpx = cx1 + dcx * t, cpy = cy1 + dcy * t;
    if (! dist_arc_on_span(cpx, cpy, e, &arc))
      continue;
    double f = fabs(dist_arc_delta(cpx, cpy, e, &arc)) - (r1 + dr * t);
    if (f < best) { best = f; bt = t; }
  }
  /* Off-span regions are nearest to an arc endpoint */
  for (int ep = 0; ep < 2; ep++)
  {
    double ex = ep == 0 ? e->x1 : e->x2;
    double ey = ep == 0 ? e->y1 : e->y2;
    double Be, Ce;
    dist_point_quad_coefs(cx1, cy1, dcx, dcy, ex, ey, &Be, &Ce);
    double rt;
    double m = dist_minfun(A, Be, Ce, r1, dr, 0.0, 1.0, &rt);
    if (m < best) { best = m; bt = rt; }
  }
  /* A radius that does not change: the least is the distance of the path of
   * the centre to the arc less the radius, the double nearest it where the
   * disc stands clear of the arc and not positive where it reaches it, both
   * decided exactly (#arc_distance_offset_exact); the candidates above date
   * it and rank an overlap */
  if (r1 == r2)
  {
    const double c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
    double exact = arc_distance_offset_exact(c1, c2, e, r1, best);
    best = (exact > 0.0) ? exact : fmin(best, 0.0);
  }
  if (out_t)
    *out_t = bt;
  return best;
}

/**
 * @brief Return the minimum distance between a moving disc and a circular-arc
 * edge
 * @details The minimum is that of [ dist(c(t), arc) - r(t) ] for t in [0,1],
 * where the centre moves from (cx1,cy1) to (cx2,cy2) and the radius from r1 to
 * r2, and @p e is a circular-arc edge.
 * Let Q(t) = |c(t) - centre|^2 = A t^2 + B t + C. Where the foot
 * angle phi(t) lies within the arc's angular span the distance to the arc is
 * | sqrt(Q(t)) - R |, so the distance to the moving disc is
 * | sqrt(Q(t)) - R | - r(t); its minimisers over t are the interval endpoints,
 * the circle crossings sqrt(Q)=R (kinks of the absolute value), and the
 * stationary points, whose squared equation (Q')^2 = 4 dr^2 Q is independent
 * of the sign branch and of R (identical to #dist_minfun). Where phi(t) is
 * outside the span the nearest arc point is an endpoint, covered by the two
 * endpoint point-distance minimisations. The minimum over the angle-gated
 * on-span candidates and the two endpoint candidates is read in doubles. For
 * a radius that does not change, the least is the distance of the path of the
 * centre to the arc less the radius, and the value is the double nearest it,
 * decided exactly (#arc_distance_offset_exact), or not positive where the disc
 * reaches the arc.
 */
double
dist_segm_arc_mindist(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e)
{
  return dist_segm_arc_dt(cx1, cy1, cx2, cy2, r1, r2, e, NULL);
}

/**
 * @brief Minimum of [ dist(c(t), edge) - r(t) ] for t in [0,1] together
 * with the argument t that attains it (mirrors #dist_segm_edge_mindist), and
 * in @p out_ev the event of #dist_moving_segment for a moving point, -1
 * otherwise
 */
static double
dist_segm_edge_dt(double cx1, double cy1, double cx2, double cy2, double r1,
  double r2, const Edge *e, double *out_t, int *out_ev)
{
  *out_ev = -1;
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double ax = e->x1, ay = e->y1, bx = e->x2, by = e->y2;
  /* A centre at rest and a point, a degenerate edge, are a pair of points */
  if (dcx == 0.0 && dcy == 0.0 && ax == bx && ay == by)
    return dist_rest_point(cx1, cy1, r1, r2, ax, ay, out_t);
  /* A centre at rest against a segment */
  if (dcx == 0.0 && dcy == 0.0)
    return dist_rest_segment(cx1, cy1, r1, r2, e, out_t);
  /* A point moving against the edge */
  if (r1 == 0.0 && r2 == 0.0)
    return dist_moving_segment(cx1, cy1, cx2, cy2, e, out_t, out_ev);
  return dist_segm_edge_walk(cx1, cy1, cx2, cy2, r1, r2, e, out_t);
}

/**
 * @brief Compute the closest point on arc edge @p e to (px,py)
 * @details The closest point is the projection onto the supporting circle when
 * its angle lies in the arc span, otherwise the nearer arc endpoint.
 */
static void
dist_geom_closest_on_arc(double px, double py, const Edge *e,
  double *qx, double *qy)
{
  double vx = px - e->ext->cx, vy = py - e->ext->cy;
  double vl = hypot(vx, vy);
  DistArc arc;
  dist_arc_init(e, &arc);
  if (vl > MEOS_GEOM_TOLERANCE && dist_arc_on_span(px, py, e, &arc))
  {
    /* The point moved toward the centre by its signed distance to the
     * circle */
    double s = dist_arc_delta(px, py, e, &arc);
    *qx = px - vx * (s / vl);
    *qy = py - vy * (s / vl);
    return;
  }
  double d1 = (px - e->x1) * (px - e->x1) + (py - e->y1) * (py - e->y1);
  double d2 = (px - e->x2) * (px - e->x2) + (py - e->y2) * (py - e->y2);
  if (d1 <= d2) { *qx = e->x1; *qy = e->y1; }
  else { *qx = e->x2; *qy = e->y2; }
}

/*****************************************************************************/

/** 
 * @brief A segment's Morton (Z-order) key paired with its index, for sorting.
 * @details Sorting these lightweight handles rather than the ~128-byte edge
 * payloads keeps qsort from swapping whole edges.
 */
typedef struct
{
  uint32_t key;
  int idx;
} DistSortItem;

/**
 * @brief Spread the low 16 bits of @p v with one zero bit between each
 */
static uint32_t
dist_geom_morton_part(uint32_t v)
{
  v &= 0x0000ffff;
  v = (v | (v << 8)) & 0x00ff00ff;
  v = (v | (v << 4)) & 0x0f0f0f0f;
  v = (v | (v << 2)) & 0x33333333;
  v = (v | (v << 1)) & 0x55555555;
  return v;
}

/**
 * @brief Order DistSortItem by Morton key
 */
static int
dist_geom_morton_cmp(const void *a, const void *b)
{
  uint32_t ka = ((const DistSortItem *) a)->key;
  uint32_t kb = ((const DistSortItem *) b)->key;
  return (ka > kb) - (ka < kb);
}

/**
 * @brief Copy the edges in their order along a Morton (Z-order) curve and
 * group them into ~sqrt(n) spatially-local buckets, each with its bounding box
 * @details The buckets let a swept-capsule unit skip whole groups of edges that
 * are farther than the running minimum, turning the per-unit edge scan from
 * O(edges) into roughly O(sqrt(edges) + matches) — the geometry's overall
 * bounding box is too coarse for large coastal polygons, but the bucket boxes
 * are tight.
 * @param[in] segs Edges
 * @param[in] face Face of each edge @nullable
 * @param[in] n Number of edges
 * @param[in] gxmin,gymin,gxmax,gymax Bounding box of the edges
 * @param[out] sorted Array of @p n edges receiving them in their Morton order
 * @param[out] sorted_face Array of @p n faces receiving them in the same
 * order, when @p face is not NULL
 * @param[out] nbk_out Number of buckets
 */
static DistBucket *
dist_geom_build_buckets(const Edge *segs, const int *face, int n,
  double gxmin, double gymin, double gxmax, double gymax, Edge *sorted,
  int *sorted_face, int *nbk_out)
{
  double sx = (gxmax > gxmin) ? 65535.0 / (gxmax - gxmin) : 0.0;
  double sy = (gymax > gymin) ? 65535.0 / (gymax - gymin) : 0.0;
  DistSortItem *items = palloc(sizeof(DistSortItem) * n);
  for (int i = 0; i < n; i++)
  {
    double cx = 0.5 * (segs[i].xmin + segs[i].xmax);
    double cy = 0.5 * (segs[i].ymin + segs[i].ymax);
    uint32_t ix = (uint32_t) ((cx - gxmin) * sx);
    uint32_t iy = (uint32_t) ((cy - gymin) * sy);
    items[i].key = dist_geom_morton_part(ix) | (dist_geom_morton_part(iy) << 1);
    items[i].idx = i;
  }
  qsort(items, n, sizeof(DistSortItem), dist_geom_morton_cmp);
  /* Copy the edges in the resulting order. Sorting the lightweight key/index
   * handles above rather than the edges themselves keeps qsort from copying
   * an edge on every swap, which dominated the bucket build for large
   * polygons, and each edge is then copied once */
  for (int i = 0; i < n; i++)
    sorted[i] = segs[items[i].idx];
  if (face)
    for (int i = 0; i < n; i++)
      sorted_face[i] = face[items[i].idx];
  pfree(items);

  int bsize = (int) ceil(sqrt((double) n));
  if (bsize < 1) bsize = 1;
  int nbk = (n + bsize - 1) / bsize;
  DistBucket *bks = palloc(sizeof(DistBucket) * nbk);
  for (int b = 0; b < nbk; b++)
  {
    int s = b * bsize, e = s + bsize;
    if (e > n) e = n;
    double xmn = DBL_MAX, ymn = DBL_MAX, xmx = -DBL_MAX, ymx = -DBL_MAX;
    for (int k = s; k < e; k++)
    {
      if (sorted[k].xmin < xmn) xmn = sorted[k].xmin;
      if (sorted[k].ymin < ymn) ymn = sorted[k].ymin;
      if (sorted[k].xmax > xmx) xmx = sorted[k].xmax;
      if (sorted[k].ymax > ymx) ymx = sorted[k].ymax;
    }
    bks[b].start = s; bks[b].n = e - s;
    bks[b].xmin = xmn; bks[b].ymin = ymn; bks[b].xmax = xmx; bks[b].ymax = ymx;
  }
  *nbk_out = nbk;
  return bks;
}

/**
 * @brief Per-operation scratch buffer for the R-tree candidate ids in the
 * relationship kernels
 * @details It is created together with the R-tree in #tcbuffer_geo_ctx_make and
 * destroyed together with it in #tcbuffer_geo_ctx_free, so it lives exactly as
 * long as the geometry context (the same create-with-rtree / destroy-with-rtree
 * lifetime as rtree_results in tpoint_geom_clip.c). MEOS_TLS keeps concurrent
 * threads from sharing it.
 */
MEOS_TLS MeosArray *dist_pip_results = NULL;

/**
 * @brief Apply the rightward-ray crossings of one edge to the parity of the
 * point-inside test
 * @details Without faces the parity is the one of the whole geometry; with
 * them it is the one of the face the edge bounds, and a face is recorded the
 * first time it is crossed so that the test reads and resets only those
 */
static inline void
dist_geom_crossing(const DistGeom *g, int i, double x, double y, bool *inside,
  int *ntouched)
{
  if (! g->face)
  {
    dist_poly_seg_raycross(&g->segs[i], x, y, inside);
    return;
  }
  bool flip = false;
  dist_poly_seg_raycross(&g->segs[i], x, y, &flip);
  if (! flip)
    return;
  int f = g->face[i];
  if (! (g->state[f] & 2))
  {
    g->state[f] = 2;
    g->touched[(*ntouched)++] = f;
  }
  g->state[f] ^= 1;
  return;
}

/**
 * @brief Ray-casting interior test
 * @details Over the R-tree (relationship path) the candidates are the edges
 * overlapping the rightward ray box [x, xmax] x [y, y]; over the bucket
 * hierarchy (nad path) a bucket holds a crossing edge only when y is inside
 * its y-range and its xmax reaches x, so distant buckets are skipped
 * wholesale. Both yield the same crossing edges, and the even-odd parity is
 * order-independent, so the result matches.
 */
bool
dist_geom_point_inside(double x, double y, const DistGeom *g)
{
  bool inside = false;
  int ntouched = 0;
  if (g->rtree)
  {
    STBox query;
    stbox_set(true, false, false, 0, x, g->xmax, y, y, 0, 0, NULL, &query);
    int nc = rtree_search_intl(g->rtree, INDEX_OVERLAPS, &query, dist_pip_results);
    for (int j = 0; j < nc; j++)
      dist_geom_crossing(g, (int) INDEX_RESULT_ID_N(dist_pip_results, j), x,
        y, &inside, &ntouched);
  }
  else
  {
    for (int b = 0; b < g->nbk; b++)
    {
      const DistBucket *bk = &g->bks[b];
      if (y < bk->ymin || y > bk->ymax || bk->xmax < x)
        continue;
      int e = bk->start + bk->n;
      for (int i = bk->start; i < e; i++)
        dist_geom_crossing(g, i, x, y, &inside, &ntouched);
    }
  }
  if (! g->face)
    return inside;
  /* A point is inside when it lies inside some face; the faces crossed are
   * reset for the next point */
  for (int t = 0; t < ntouched; t++)
  {
    int f = g->touched[t];
    inside |= (g->state[f] & 1) != 0;
    g->state[f] = 0;
  }
  return inside;
}

/**
 * @brief Return the squared minimum distance between two 2D segments
 * @details The distance is 0 when the segments cross. This is a scalar-only
 * alternative to lw_dist2d_seg_seg for the hot nearest-approach prune (no
 * closest-point bookkeeping).
 */
static inline double
dist_seg_seg_dist2(double ax, double ay, double bx, double by, double cx,
  double cy, double dx, double dy)
{
  /* Conservative crossing test (orientation signs, no division): a touch or
   * collinear overlap is treated as a crossing, so the returned squared
   * distance is never above the true one -- a valid lower bound for the prune,
   * robust near parallel where a t/u division would be ill-conditioned. */
  double d1 = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
  double d2 = (bx - ax) * (dy - ay) - (by - ay) * (dx - ax);
  double d3 = (dx - cx) * (ay - cy) - (dy - cy) * (ax - cx);
  double d4 = (dx - cx) * (by - cy) - (dy - cy) * (bx - cx);
  if (((d1 <= 0.0 && d2 >= 0.0) || (d1 >= 0.0 && d2 <= 0.0)) &&
      ((d3 <= 0.0 && d4 >= 0.0) || (d3 >= 0.0 && d4 <= 0.0)))
    return 0.0;
  const double a[2] = {ax, ay}, b[2] = {bx, by}, c[2] = {cx, cy},
    d[2] = {dx, dy};
  double m = point_segment_distance_sqr_approx(a, c, d, 2);
  double v;
  v = point_segment_distance_sqr_approx(b, c, d, 2); if (v < m) m = v;
  v = point_segment_distance_sqr_approx(c, a, b, 2); if (v < m) m = v;
  v = point_segment_distance_sqr_approx(d, a, b, 2); if (v < m) m = v;
  return m;
}

/**
 * @brief Return the squared distance at which a swept-capsule unit of largest
 * radius @p rmax can no longer improve the running minimum @p best
 * @details This is the distance a centre segment must reach from a geometry,
 * one of its edge buckets or one of its edges. Every point of the unit lies
 * within @p rmax of the unit's centre segment, so the unit's distance to a set
 * is at least that set's distance to the centre segment minus @p rmax, and a
 * centre distance of at least best + rmax leaves the exact solve nothing to
 * find. The three prune levels below test the centre this way, which is
 * strictly tighter than growing the centre box by @p rmax on each axis and
 * comparing against @p best: the axis-wise growth subtracts the radius once
 * per axis and so gives away up to a factor of sqrt(2) radially, because a
 * disc is round and a box is square. With @p rmax zero -- a temporal point --
 * the two forms coincide exactly.
 *
 * The threshold is squared because every distance it is compared against is a
 * squared one, and it is computed here rather than at each test because it
 * changes only when the running minimum does.
 *
 * A squared threshold decides a prune only when it is a normal double. One
 * that underflows reads zero, and a squared distance that underflows reads
 * zero too, so a point at a tiny distance would prune a nearer one; one that
 * overflows reads infinity, as does every squared distance beyond it. Such a
 * threshold is NaN, against which every comparison is false, so nothing is
 * pruned and the exact solve answers, as #dist_rest_point does for a pair of
 * points.
 */
static inline double
dist_unit_thr2(double best, double rmax)
{
  double thr = best + rmax;
  double thr2 = thr * thr;
  return (thr2 >= DBL_MIN && thr2 <= DBL_MAX) ? thr2 : NAN;
}

/**
 * @brief Upper bound of the least of a running minimum (#dist_cands_bound),
 * which only #dist_segm_nad changes, and the squared threshold of the prunes
 * of a unit read for it and a largest radius (#dist_unit_thr2)
 */
typedef struct
{
  double best;   /**< The upper bound of the least, DBL_MAX before the first */
  double rmax;   /**< The largest radius the threshold is read for */
  double thr2;   /**< The squared threshold, read where best is not DBL_MAX */
} DistThr;

/** The bound of a running minimum holding no least (#dist_nad_init) */
#define DIST_THR_UNSET ((DistThr) {DBL_MAX, 0.0, 0.0})

/**
 * @brief Read the squared threshold of the prunes for a least and a largest
 * radius
 */
static inline void
dist_thr_set(DistThr *c, double best, double rmax)
{
  c->best = best;
  c->rmax = rmax;
  c->thr2 = dist_unit_thr2(best, rmax);
}

/**
 * @brief State of the walk of the nearest approach (#dist_nad_visit): the
 * threshold held apart from the running minimum, whose address its growth
 * takes, so that the walk keeps the threshold in registers
 */
typedef struct
{
  DistCands *n;  /**< The running minimum */
  DistThr c;     /**< The squared threshold of its prunes */
} DistNadWalk;

/**
 * @brief Return true when the exact swept-disc solve against a straight edge
 * cannot improve the running minimum behind the squared threshold @p thr2
 * @details This reads the same signed-gap lower bound as #dist_unit_thr2 on the
 * exact centre segment rather than on its bounding box, so it rejects the
 * survivors the box levels leave. A scalar squared segment distance serves here
 * rather than lw_dist2d_seg_seg, which also computes the closest points and is
 * far heavier in this loop.
 */
static bool
dist_edge_radius_prune(double cx1, double cy1, double cx2, double cy2,
  const Edge *e, double thr2)
{
  /* A product of two differences of coordinates beyond 2^500 can overflow,
   * which leaves no bound to prune by, as #cross_product_sign_exact scales
   * such coordinates before it multiplies them */
  double big = fmax(fmax(fmax(fabs(cx1), fabs(cy1)), fmax(fabs(cx2),
    fabs(cy2))), fmax(fmax(fabs(e->x1), fabs(e->y1)), fmax(fabs(e->x2),
    fabs(e->y2))));
  if (big > 0x1p500)
    return false;
  return dist_seg_seg_dist2(cx1, cy1, cx2, cy2, e->x1, e->y1, e->x2,
    e->y2) >= thr2;
}

/**
 * @brief Answer exactly a unit and an edge that a running minimum holds by
 * the bounds of their distance (#dist_cands_settle)
 */
static bool
dist_nad_held(DistCands *n, const void *payload)
{
  const DistNadCand *c = payload;
  double m = (c->e->etype == EDGE_LINEARC || c->e->etype == EDGE_POLYARC) ?
    dist_segm_arc_mindist(c->cx1, c->cy1, c->cx2, c->cy2, c->r1, c->r2,
      c->e) :
    dist_segm_edge_mindist(c->cx1, c->cy1, c->cx2, c->cy2, c->r1, c->r2,
      c->e);
  if (m < n->best)
    n->best = m;
  return false;
}

/**
 * @brief Set up the running minimum of the nearest approach distance over the
 * units read, each unit and edge held by the bounds of their distance
 * (#DistNadCand)
 */
void
dist_nad_init(DistCands *n)
{
  dist_cands_init(n, sizeof(DistNadCand), DIST_MIN, 0.0, DBL_MAX);
  return;
}

/**
 * @brief Return the least of a running minimum, reading exactly the units and
 * edges it holds by their bounds, and release it
 * @details The answer of the search: the double nearest the least of the
 * exact distances of the units read, each the value #dist_segm_edge_mindist
 * answers, DBL_MAX where no unit is read. A running minimum holds the least
 * exact distance it has read and the units and edges whose bounds reach below
 * an upper bound of it, which are read exactly here (#dist_cands_settle), as
 * #dist_shortline_exact constructs exactly the line of the witness a
 * shortest-line search ends on
 */
double
dist_nad_exact(DistCands *n)
{
  return dist_cands_exact(n, &dist_nad_held);
}

/**
 * @brief Bound in doubles what #dist_segm_edge_mindist answers for a unit
 * against a straight edge that the disc stands clear of
 * @details A centre at rest is bounded by #dist_rest_bounds, a centre that
 * moves with a constant radius, zero for a point, by #dist_moving_bounds, and
 * one whose radius changes by #dist_varying_bounds, which reads only the ends
 * of the edge the disc may come within @p below of
 * @param[in] cx1,cy1,cx2,cy2 The path of the centre
 * @param[in] r1,r2 The radius at the two ends of the unit
 * @param[in] e The edge
 * @param[in] below The value above which the caller reads nothing
 * @param[out] lo,hi The bounds, lo positive
 * @return false for an arc of a radius that changes, where a bound declines,
 * or where the disc may
 * reach the edge, which leaves the edge to the exact kernels
 */
static bool
dist_unit_nad_bounds(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e, double below, double *lo, double *hi)
{
  bool bounded;
  if (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC)
  {
    /* An arc of a disc of constant radius, a point included: what
     * #dist_segm_arc_mindist answers where the disc stands clear is
     * #arc_distance_offset_exact, not below the bound of the circle
     * (#arc_distance_offset_lower) and not above the distance of either end
     * of the arc, a point of it, to the path of the centre
     * (#point_segment_bounds); a radius that changes, or a disc that may
     * reach the circle, is left to the exact kernel */
    const double c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
    double l[2], h[2];
    if (r1 != r2 || ! arc_distance_offset_lower(c1, c2, e, r1, lo) ||
        ! point_segment_bounds_xy(e->x1, e->y1, cx1, cy1, cx2, cy2, r1, &l[0],
          &h[0]) ||
        ! point_segment_bounds_xy(e->x2, e->y2, cx1, cy1, cx2, cy2, r1, &l[1],
          &h[1]))
      return false;
    *hi = fmin(h[0], h[1]);
    return true;
  }
  if (cx1 == cx2 && cy1 == cy2)
    bounded = dist_rest_bounds(cx1, cy1, r1, r2, e, lo, hi);
  else if (r1 == r2 && e->x1 == e->x2 && e->y1 == e->y2)
    /* A point, a degenerate edge, against the path of the centre */
    bounded = point_segment_bounds_xy(e->x1, e->y1, cx1, cy1, cx2, cy2, r1, lo,
      hi);
  else if (r1 == r2)
    bounded = dist_moving_bounds(cx1, cy1, cx2, cy2, r1, e, lo, hi);
  else
    bounded = dist_varying_bounds(cx1, cy1, cx2, cy2, r1, r2, e, below, lo,
      hi);
  return bounded && *lo > 0.0;
}

/**
 * @brief Read the entry of a unit of a swept capsule, whose centre moves from
 * (cx1,cy1) to (cx2,cy2), against a geometry and the squared threshold
 * @p thr2 of the prunes (#dist_unit_thr2), read where @p set
 * @details Sets @p box to the bounding box of the centre, xmin, ymin, xmax,
 * ymax. The distance of
 * the box of the centre to the box of the geometry, minus the largest radius,
 * is a lower bound on the unit's nearest approach (a box contains its
 * geometry, and every point of the unit lies within that radius of the
 * centre segment); once it reaches the running minimum no edge can improve
 * it, so the point-in-polygon test and the walk of the edges are skipped. A
 * unit whose centre is inside a polygon overlaps the box of the geometry,
 * giving a zero box distance, so it is never wrongly pruned.
 * @return -1 where the unit is pruned, 1 or 2 where the centre at the start
 * or at the end of the unit lies inside a polygon of the geometry, so that
 * the swept region overlaps it, and 0 where its edges are to be walked
 */
static pg_attribute_always_inline int
dist_unit_enter(double cx1, double cy1, double cx2, double cy2,
  const DistGeom *g, bool set, double thr2, double *box)
{
  if (set)
  {
    /* The box of the geometry against the path of the centre, whose box is
     * read only for a unit that passes */
    const double glo[2] = {g->xmin, g->ymin}, ghi[2] = {g->xmax, g->ymax},
      c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
    bool overlap;
    if (geom_distance_box_beyond(glo, ghi, c1, c2, 2, thr2, &overlap))
      return -1;
  }
  box[0] = fmin(cx1, cx2);
  box[1] = fmin(cy1, cy2);
  box[2] = fmax(cx1, cx2);
  box[3] = fmax(cy1, cy2);
  if (g->has_poly)
  {
    bool in1 = dist_geom_point_inside(cx1, cy1, g);
    bool in2 = (cx2 == cx1 && cy2 == cy1) ? in1 :
      dist_geom_point_inside(cx2, cy2, g);
    if (in1 || in2)
      return in1 ? 1 : 2;
  }
  return 0;
}

/**
 * @brief Update the running minimum with one swept-capsule unit, read as
 * #dist_segm_witness_walk reads it
 * @param[in] u The unit
 * @param[in] g The geometry
 * @param[in,out] n The running minimum
 * @param[in,out] c The squared threshold of the prunes, read again only where
 * the least or the largest radius changes
 * @return The upper bound of the least after the unit (#dist_cands_bound)
 */
static pg_attribute_always_inline double
dist_segm_nad(const DistUnit *u, const DistGeom *g, DistCands *n, DistThr *c)
{
  const double cx1 = u->cx1, cy1 = u->cy1, r1 = u->r1, cx2 = u->cx2,
    cy2 = u->cy2, r2 = u->r2;
  double rmax = fmax(r1, r2);
  double box[4], best = c->best;
  bool set = (best != DBL_MAX);
  if (set && rmax != c->rmax)
    dist_thr_set(c, best, rmax);
  double thr2 = set ? c->thr2 : 0.0;
  int enter = dist_unit_enter(cx1, cy1, cx2, cy2, g, set, thr2, box);
  if (enter < 0)
    return best;
  if (enter > 0)
  {
    n->best = 0.0;
    dist_thr_set(c, dist_cands_bound(n), rmax);
    return c->best;
  }
  const double cxmin = box[0], cymin = box[1], cxmax = box[2],
    cymax = box[3];
  /* Bucket bounding-volume hierarchy: skip whole buckets of edges that are
   * farther than the running minimum, then the per-edge prune within a bucket */
  /* A level whose box is that of the level above, one bucket in the
   * geometry or one edge in a bucket, is read with the threshold that level
   * was read with, so it prunes nothing more: the box of the geometry was
   * read against the path of the centre, tighter than its box */
  for (int b = 0; b < g->nbk && best > 0.0; b++)
  {
    const DistBucket *bk = &g->bks[b];
    if (best != DBL_MAX && g->nbk > 1)
    {
      if (box2d_distance_sqr(bk->xmin, bk->ymin, bk->xmax, bk->ymax,
          cxmin, cymin, cxmax, cymax) >= thr2)
        continue;
    }
    int e = bk->start + bk->n;
    for (int k = bk->start; k < e && best > 0.0; k++)
    {
      const Edge *ed = &g->segs[k];
      if (best != DBL_MAX)
      {
        if (bk->n > 1 &&
            box2d_distance_sqr(ed->xmin, ed->ymin, ed->xmax, ed->ymax,
              cxmin, cymin, cxmax, cymax) >= thr2)
          continue;
        /* The same lower bound read on the exact centre segment instead of its
         * box, which rejects the survivors the box levels leave. A box bounds a
         * diagonal segment loosely, so the two levels differ at every radius,
         * the zero radius included: there the centre segment is the unit itself
         * and the bound it gives is the unit's exact distance to the edge. A
         * point is bounded on the centre segment by #dist_unit_nad_bounds,
         * which reads it at once. */
        if (! (ed->etype == EDGE_LINEARC || ed->etype == EDGE_POLYARC ||
              ed->etype == EDGE_POINT) &&
            dist_edge_radius_prune(cx1, cy1, cx2, cy2, ed, thr2))
          continue;
      }
      /* An edge the disc stands clear of is held by its bounds where its
       * lower bound reaches below the least, and read exactly only where
       * those of the least reach it (#dist_cands_settle); the others are read
       * exactly at once */
      double lo, hi;
      if (dist_unit_nad_bounds(cx1, cy1, cx2, cy2, r1, r2, ed, best, &lo,
          &hi))
      {
        if (lo < best)
          *(DistNadCand *) dist_cands_push(n, lo, hi) =
            (DistNadCand) {cx1, cy1, r1, cx2, cy2, r2, ed};
      }
      else
      {
        double m = (ed->etype == EDGE_LINEARC || ed->etype == EDGE_POLYARC) ?
          dist_segm_arc_mindist(cx1, cy1, cx2, cy2, r1, r2, ed) :
          dist_segm_edge_mindist_below(cx1, cy1, cx2, cy2, r1, r2, ed, best);
        /* A value not below the upper bound of the least, which the bounded
         * kernel may leave inexact, cannot lower it */
        if (m < best)
          n->best = m;
      }
      double old = best;
      best = dist_cands_bound(n);
      if (best < old)
      {
        dist_thr_set(c, best, rmax);
        thr2 = c->thr2;
      }
    }
  }
  return best;
}

/**
 * @brief Return the exact distance of a disc at rest to a geometry, clamped
 * at zero as #cbuffer_distance clamps it: the unit at rest of #dist_segm_nad
 */
double
dist_disc_nad(double cx, double cy, double r, const DistGeom *g)
{
  DistUnit u = {cx, cy, r, cx, cy, r, 0, 0};
  DistCands n;
  DistThr c = DIST_THR_UNSET;
  dist_nad_init(&n);
  dist_segm_nad(&u, g, &n, &c);
  return fmax(dist_nad_exact(&n), 0.0);
}

/**
 * @brief Record in a witness the edge @p e that a unit reaches at the
 * distance @p m at the fraction @p t of the unit, the exact fraction that of
 * the event @p ev of a moving point (#dist_moving_segment), -1 where none
 */
typedef void (*DistUnitImprove)(void *w, const DistUnit *u, const Edge *e,
  double m, double t, int ev);

/**
 * @brief Walk the edges of a geometry that a unit may come nearer to than the
 * running witness distance @p *wd, recording each strict improvement through
 * @p improve
 * @details The unit enters through #dist_unit_enter, and its edges are
 * pruned by the bucket bounding-volume hierarchy on the same lower bound, the
 * distance of the bounding box of the centre to the box of a bucket or of an
 * edge, minus the largest radius of the unit. Strict improvement keeps the earliest edge, and the
 * earliest instant, among equal minima, the units being visited in time
 * order; a witness at a distance not above zero, an overlap, is final.
 * @return 1 or 2 when the centre at the start or at the end of the unit lies
 * inside a polygon of the geometry, so that the swept region overlaps it,
 * which the caller records, and 0 otherwise
 */
static int
dist_segm_witness_walk(const DistUnit *u, const DistGeom *g, const double *wd,
  const bool *wset, DistUnitImprove improve, void *w)
{
  const double cx1 = u->cx1, cy1 = u->cy1, cx2 = u->cx2, cy2 = u->cy2;
  if (*wset && *wd <= 0.0)
    return 0;
  double rmax = fmax(u->r1, u->r2);
  double box[4], thr2 = *wset ? dist_unit_thr2(*wd, rmax) : 0.0;
  int enter = dist_unit_enter(cx1, cy1, cx2, cy2, g, *wset, thr2, box);
  if (enter != 0)
    return enter < 0 ? 0 : enter;
  const double cxmin = box[0], cymin = box[1], cxmax = box[2],
    cymax = box[3];
  for (int b = 0; b < g->nbk && ! (*wset && *wd <= 0.0); b++)
  {
    const DistBucket *bk = &g->bks[b];
    if (*wset)
    {
      if (box2d_distance_sqr(bk->xmin, bk->ymin, bk->xmax, bk->ymax,
          cxmin, cymin, cxmax, cymax) >= thr2)
        continue;
    }
    int elast = bk->start + bk->n;
    for (int k = bk->start; k < elast && ! (*wset && *wd <= 0.0); k++)
    {
      const Edge *e = &g->segs[k];
      if (*wset)
      {
        if (box2d_distance_sqr(e->xmin, e->ymin, e->xmax, e->ymax,
          cxmin, cymin, cxmax, cymax) >= thr2)
          continue;
        /* The same lower bound read on the exact centre segment instead of its
         * box, which rejects the survivors the box levels leave, at every radius
         * including zero. */
        if (! (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC) &&
            dist_edge_radius_prune(cx1, cy1, cx2, cy2, e, thr2))
          continue;
      }
      double t;
      int ev = -1;
      double m = (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC) ?
        dist_segm_arc_dt(cx1, cy1, cx2, cy2, u->r1, u->r2, e, &t) :
        dist_segm_edge_dt(cx1, cy1, cx2, cy2, u->r1, u->r2, e, &t, &ev);
      if (! *wset || m < *wd)
      {
        improve(w, u, e, m, t, ev);
        thr2 = dist_unit_thr2(m, rmax);
      }
    }
  }
  return 0;
}

/**
 * @brief Record in a shortest-line witness the line from the unit, at the
 * fraction @p t, to its closest point on the edge @p e
 */
static void
dist_shortline_improve(void *wv, const DistUnit *u, const Edge *e, double m,
  double t, int ev UNUSED)
{
  DistShortLine *w = (DistShortLine *) wv;
  const double cx1 = u->cx1, cy1 = u->cy1, cx2 = u->cx2, cy2 = u->cy2,
    r1 = u->r1, r2 = u->r2;
  double ccx = cx1 + (cx2 - cx1) * t;
  double ccy = cy1 + (cy2 - cy1) * t;
  double qx, qy;
  if ((e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC))
    dist_geom_closest_on_arc(ccx, ccy, e, &qx, &qy);
  else
  {
    /* The nearest point of the edge, each coordinate the double nearest its
     * exact value (#point_segment_param_exact) */
    const double cc[2] = {ccx, ccy}, ea[2] = {e->x1, e->y1},
      eb[2] = {e->x2, e->y2};
    double q[2];
    (void) point_segment_param_exact(cc, ea, eb, 2, q);
    qx = q[0];
    qy = q[1];
  }
  double vx = qx - ccx, vy = qy - ccy;
  /* The distance of the centre to its closest point, as
   * #dist_geom_closest_on_arc reads it, defined wherever the coordinates
   * are */
  double vl = hypot(vx, vy);
  double pxp, pyp;
  if (vl == 0.0 || m <= 0.0)
  {
    /* Overlap or centre on the edge: degenerate line at the contact. A
     * unit at a positive distance starts its line on its boundary, at
     * the centre itself for a point, however near the edge it lies */
    pxp = qx; pyp = qy;
  }
  else
  {
    double rr = r1 + (r2 - r1) * t;
    pxp = ccx + vx * (rr / vl);
    pyp = ccy + vy * (rr / vl);
  }
  w->d = m; w->px = pxp; w->py = pyp; w->qx = qx; w->qy = qy;
  w->set = true;
  /* A unit at rest against an edge whose ends are its own doubles:
   * #dist_shortline_exact constructs its line once the search ends */
  w->rest = cx1 == cx2 && cy1 == cy2 && r1 == r2 &&
    (e->etype == EDGE_POINT || e->etype == EDGE_LINESEG ||
     e->etype == EDGE_POLYSEG) && ! e->ext->from && ! e->ext->to;
  if (w->rest)
  {
    w->cx = cx1; w->cy = cy1; w->r = r1;
    w->ax = e->x1; w->ay = e->y1; w->bx = e->x2; w->by = e->y2;
  }
}

/**
 * @brief Update the witness with one swept-capsule unit against the geometry
 * (#dist_segm_witness_walk)
 */
void
dist_segm_shortestline(const DistUnit *u, const DistGeom *g,
  DistShortLine *w)
{
  int in = dist_segm_witness_walk(u, g, &w->d, &w->set,
    &dist_shortline_improve, w);
  if (in)
  {
    /* The swept region overlaps the geometry: the shortest line is a
     * zero-length line at the interior point */
    double ix = in == 1 ? u->cx1 : u->cx2, iy = in == 1 ? u->cy1 : u->cy2;
    w->d = 0.0; w->px = ix; w->py = iy; w->qx = ix; w->qy = iy;
    w->set = true;
    w->rest = false;
  }
}

/**
 * @brief Construct the line of a witness at rest exactly
 * @details The search of #dist_segm_shortestline finds the witness in
 * doubles; where it is a unit at rest against an edge whose ends are its own
 * doubles, each end of its line is set to the double nearest its exact value
 * (#point_segment_shortestline_exact), once per search, and a line whose
 * unit meets the geometry (a distance of at most 0, which the exact kernel
 * decides) collapses to its end
 */
void
dist_shortline_exact(DistShortLine *w)
{
  if (! w->set || ! w->rest)
    return;
  const double c[2] = {w->cx, w->cy}, a[2] = {w->ax, w->ay},
    b[2] = {w->bx, w->by};
  double sx = w->px, sy = w->py;
  point_segment_shortestline_exact(c, w->r, a, b, &sx, &sy, &w->qx, &w->qy);
  if (w->d <= 0.0)
  {
    sx = w->qx; sy = w->qy;
  }
  w->px = sx; w->py = sy;
  return;
}

/**
 * @brief Return the line from (px py) to (qx qy) in the SRID @p srid
 */
GSERIALIZED *
dist_shortline_serialize(int32_t srid, double px, double py, double qx,
  double qy)
{
  POINTARRAY *pa = ptarray_construct(0, 0, 2);
  POINT4D p4;
  p4.z = 0.0; p4.m = 0.0;
  p4.x = px; p4.y = py;
  ptarray_set_point4d(pa, 0, &p4);
  p4.x = qx; p4.y = qy;
  ptarray_set_point4d(pa, 1, &p4);
  LWLINE *ln = lwline_construct(srid, NULL, pa);
  GSERIALIZED *line = geo_serialize(lwline_as_lwgeom(ln));
  lwline_free(ln);
  return line;
}

/**
 * @brief Return the shortest line from a point (@p r = 0) or a disc at rest
 * to a geometry of straight edges or of faces, not empty, or NULL for a
 * geometry of another type
 * @details A unit at rest asks one question of the geometry, so it reads the
 * coordinates in place (#geom_distance2d_disc_witness) instead of paying for
 * the edges and the bucket hierarchy of #dist_geom_build, which a moving
 * value reads over its many units. The segment that answers the distance
 * gives the line, each end the double nearest its exact value
 * (#point_segment_shortestline_exact); a centre inside a polygon or a
 * triangle gives the line of no length at the centre, and a disc meeting the
 * geometry the line of no length at its nearest point, as
 * #dist_segm_shortestline gives them
 */
GSERIALIZED *
dist_shortline_rest(const double *c, double r, const GSERIALIZED *gs)
{
  double seg[4];
  bool inside;
  double d = geom_distance2d_disc_witness(c, r, gs, seg, &inside);
  if (d < 0.0)
    return NULL;
  int32_t srid = gserialized_get_srid(gs);
  if (inside)
    return dist_shortline_serialize(srid, c[0], c[1], c[0], c[1]);
  double sx = c[0], sy = c[1], ex, ey;
  point_segment_shortestline_exact(c, r, seg, seg + 2, &sx, &sy, &ex, &ey);
  if (d <= 0.0)
  {
    sx = ex; sy = ey;
  }
  return dist_shortline_serialize(srid, sx, sy, ex, ey);
}

/**
 * @brief Record in a nearest-approach witness the instant at the fraction
 * @p t of the unit
 * @details The instant of an event of a moving point is the microsecond
 * nearest to its exact fraction, a tie going to the even timestamp, the bound
 * where that microsecond is one (#point_motion_edge_event), so a crossing
 * carries the instant the temporal distance dates it at; an end of the unit
 * is its own instant
 */
static void
dist_nai_improve(void *wv, const DistUnit *u, const Edge *e, double m,
  double t, int ev)
{
  DistNai *w = (DistNai *) wv;
  if (t < 0.0) t = 0.0; else if (t > 1.0) t = 1.0;
  w->d = m;
  w->t = u->t1 + (TimestampTz) ((double) (u->t2 - u->t1) * t);
  if (ev >= 0 && u->t1 < u->t2)
  {
    const double p0[2] = {u->cx1, u->cy1}, p1[2] = {u->cx2, u->cy2};
    double f;
    /* The instant is set where the event lies strictly inside the unit,
     * whether its nearest microsecond is interior or a bound */
    (void) point_motion_edge_event(p0, p1, u->t1, u->t2, e, (EdgeEvent) ev,
      &w->t, &f);
  }
  w->set = true;
}

/**
 * @brief Update the witness with one swept-capsule unit against the geometry
 * (#dist_segm_witness_walk)
 */
void
dist_segm_nai(const DistUnit *u, const DistGeom *g, DistNai *w)
{
  int in = dist_segm_witness_walk(u, g, &w->d, &w->set, &dist_nai_improve,
    w);
  if (in)
  {
    /* The swept region overlaps the geometry: the distance is zero, recorded
     * at the earliest inside endpoint */
    w->d = 0.0; w->t = in == 1 ? u->t1 : u->t2; w->set = true;
  }
}

/**
 * @brief Build a generic R-tree over the edge bounding boxes for the
 * fixed-reach relationship kernels
 * @details The index boxes use SRID 0 so a query needs no geometry SRID.
 */
RTree *
dist_geom_build_rtree(const Edge *segs, int n)
{
  RTree *rt = rtree_create_stbox();
  for (int k = 0; k < n; k++)
  {
    STBox box;
    stbox_set(true, false, false, 0, segs[k].xmin, segs[k].xmax, segs[k].ymin,
      segs[k].ymax, 0, 0, NULL, &box);
    rtree_insert(rt, &box, k);
  }
  return rt;
}

/*****************************************************************************
 * The distance of two geographies of points and lines that both state a height
 *
 * The distance of two positions is sqrt(s^2 + (z2 - z1)^2), s their distance
 * on the model of the earth, and the one of two geographies the least over
 * their positions, the height of an edge running linearly with the angle
 * between its ends. As #lwgeom_distance_spheroid does, the closest positions
 * are located on the sphere and measured on the model of the earth.
 *
 * With the heights the closest positions of two edges may be inside both. They
 * are sought by cells of the two fractions, a cell being halved until its
 * lower bound shows that it holds no position closer than the closest found.
 * The bound is proved: half the square of the distance is
 *   G = (R^2 F(P.Q) + (h1 - h2)^2) / 2, F(x) = acos(x)^2
 * and along a straight path of a cell from its center, of angular length at
 * most s, the derivatives of x = P.Q = cos(theta) satisfy
 *   |x'| <= s sin(theta), |x''| <= s^2, |x'''| <= s^3 sin(theta)
 * so that G differs from its quadratic model at the center by at most
 * R^2 T s^3 / 6, where, for f = F / 2,
 *   T = |f'''| sin^3(theta) + 3 f'' sin(theta) + |f'| sin(theta)
 * increases with theta and is read at the greatest angle of the cell.
 * Two edges whose distance is that of rounding are decided to meet or not on
 * their degrees and heights (#geodetic_edges_meet).
 *****************************************************************************/

/** @brief Distance in metres by which the closest positions found may exceed
 * the least distance */
#define GEOGZ_EPS 1e-7
/** @brief Distance in metres, above the rounding of a distance, below which
 * the meeting of two edges is decided exactly */
#define GEOGZ_MEET 1e-6
/** @brief Chord of a position to the one opposite another, on the unit sphere,
 * below which the two are taken as opposite: a hundredth of a millimetre */
#define GEOGZ_OPPOSITE 0x1p-40
/** @brief Cells kept while two edges are searched: a cell is halved at most
 * 52 times along each edge, each time leaving one other cell */
#define GEOGZ_CELLS 128

/** @brief An edge of a geography with a height, or a point when both its angle
 * and its rise are zero */
typedef struct
{
  POINT4D a, b;        /**< Ends */
  double p[3], q[3];   /**< Unit vectors of the ends */
  double d[3];         /**< Unit vector of the direction at the start */
  double len;          /**< Angle between the ends */
  double rise;         /**< Difference between the heights of the ends */
} GeogZEdge;

/** @brief The closest positions found so far, as fractions of two edges */
typedef struct
{
  double dist;         /**< Distance with the sphere */
  double measured;     /**< Distance with the model asked for */
  GeogZEdge e1, e2;    /**< Edges */
  double t1, t2;       /**< Fractions of the angles of the edges */
  bool undecided;      /**< Whether two edges meet is undecided */
} GeogZNear;

/** @brief A cell of the fractions of two edges */
typedef struct
{
  double t, w;         /**< Center */
  double ht, hw;       /**< Half sizes */
  double bound;        /**< Lower bound of the distance with the sphere */
} GeogZCell;

/** @brief Return the dot product of two vectors */
static inline double
geogz_dot(const double *a, const double *b)
{
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

/**
 * @brief Set the unit vector of a longitude and a latitude in degrees
 */
static void
geogz_unit(const POINT4D *a, double *v)
{
  GEOGRAPHIC_POINT g;
  POINT3D q;
  geographic_point_init(a->x, a->y, &g);
  geog2cart(&g, &q);
  v[0] = q.x; v[1] = q.y; v[2] = q.z;
  return;
}

/**
 * @brief Set an edge of a geography with a height, a point when its two ends
 * are the same
 */
static void
geogz_edge_set(const POINT4D *a, const POINT4D *b, GeogZEdge *e)
{
  double n[3], m[3];
  e->a = *a; e->b = *b;
  e->rise = b->z - a->z;
  e->len = 0.0;
  e->d[0] = e->d[1] = e->d[2] = 0.0;
  geogz_unit(a, e->p);
  geogz_unit(b, e->q);
  if (a->x == b->x && a->y == b->y)
    return;
  dbl_cross3_of(e->p, e->q, n, m);
  double norm = sqrt(geogz_dot(n, n));
  if (norm == 0.0)
    return;
  e->len = atan2(norm, geogz_dot(e->p, e->q));
  for (int i = 0; i < 3; i++)
    n[i] /= norm;
  dbl_cross3_of(n, e->p, e->d, m);
  return;
}

/**
 * @brief Return the height of an edge at a fraction of its angle, the one the
 * end states at an end
 */
static inline double
geogz_height(const GeogZEdge *e, double t)
{
  return (t >= 1.0) ? e->b.z : e->a.z + t * e->rise;
}

/**
 * @brief Set the unit vectors of the position of an edge at a fraction of its
 * angle and of its direction there
 */
static inline void
geogz_at(const GeogZEdge *e, double t, double *p, double *d)
{
  double c = cos(t * e->len), s = sin(t * e->len);
  for (int i = 0; i < 3; i++)
  {
    p[i] = c * e->p[i] + s * e->d[i];
    d[i] = c * e->d[i] - s * e->p[i];
  }
  /* An end is its own position, so that two edges sharing one meet there */
  if (t >= 1.0)
    memcpy(p, e->q, sizeof(e->q));
  return;
}

/**
 * @brief Return the angle between two unit vectors, from their chord and that
 * of the antipode, which keep the digits of a small angle and of a wide one
 */
static inline double
geogz_angle(const double *p, const double *q)
{
  double c = 0.0, s = 0.0;
  for (int i = 0; i < 3; i++)
  {
    c += (p[i] - q[i]) * (p[i] - q[i]);
    s += (p[i] + q[i]) * (p[i] + q[i]);
  }
  return 2.0 * atan2(sqrt(c), sqrt(s));
}

/**
 * @brief Keep the positions of two edges at two fractions when they are the
 * closest ones so far
 */
static void
geogz_keep(const GeogZEdge *e, const GeogZEdge *f, double radius, double t,
  double w, double *best, double *bt, double *bw)
{
  double p[3], q[3], d[3];
  geogz_at(e, t, p, d);
  geogz_at(f, w, q, d);
  double dist = hypot(radius * geogz_angle(p, q),
    geogz_height(e, t) - geogz_height(f, w));
  if (dist < *best)
  {
    *best = dist;
    *bt = t;
    *bw = w;
  }
  return;
}

/**
 * @brief Set f', f'' and T of the bound of a cell for f(x) = acos(x)^2 / 2 at
 * the angle @p a between two positions, up to 3 radians
 */
static void
geogz_derivatives(double a, double *f1, double *f2, double *bound)
{
  if (a < 1e-2)
  {
    double a2 = a * a;
    *f1 = - (1.0 + a2 / 6.0 + 7.0 * a2 * a2 / 360.0);
    *f2 = 1.0 / 3.0 + 2.0 * a2 / 15.0;
    *bound = a * (2.0 + a2);
    return;
  }
  double s = sin(a), c = cos(a);
  *f1 = - a / s;
  *f2 = (1.0 - a * c / s) / (s * s);
  double g = a / (s * s) + 3.0 * a * c * c / (s * s * s * s) -
    3.0 * c / (s * s * s);
  *bound = fabs(g) * s * s + 3.0 * *f2 * s + a;
  return;
}

/**
 * @brief Return the least value of the quadratic g.x + x'Hx / 2 on a box
 * around the origin, and where
 * @param[in] g Gradient
 * @param[in] h Second derivatives, by the first variable, by both and by the
 * second one
 * @param[in] m Half sizes of the box
 * @details The value returned is a lower bound under rounding. The steep
 * edges make the matrix nearly singular, so that a position c inside the box
 * is refined, and its residual r = g + H c lowers the value by the most it can
 * hide, r.(H^-1 r) / 2 <= |r|^2 trace(H) / (2 det(H)). Where the determinant is
 * lost in the rounding, the least value is on a border up to what the least
 * eigenvalue, at most 2 det(H) / trace(H), adds across the box
 * @param[out] x Position
 */
static double
geogz_quadratic_least(const double *g, const double *h, const double *m,
  double *x)
{
  double best = 0.0, c[9][2];
  int n = 0;
  for (int i = -1; i <= 1; i += 2)
  {
    for (int j = -1; j <= 1; j += 2)
    {
      c[n][0] = i * m[0];
      c[n++][1] = j * m[1];
    }
    if (h[2] > 0.0)
    {
      c[n][0] = i * m[0];
      c[n][1] = Max(- m[1], Min(m[1], - (g[1] + h[1] * c[n][0]) / h[2]));
      n++;
    }
    if (h[0] > 0.0)
    {
      c[n][1] = i * m[1];
      c[n][0] = Max(- m[0], Min(m[0], - (g[0] + h[1] * c[n][1]) / h[0]));
      n++;
    }
  }
  double hidden = 0.0;
  if (h[0] > 0.0 && h[2] > 0.0)
  {
    double det = h[0] * h[2] - h[1] * h[1];
    double lost = 0x1p-42 * h[0] * h[2], trace = h[0] + h[2];
    if (det > lost)
    {
      double y[2] = { 0.0, 0.0 }, r[2] = { g[0], g[1] };
      for (int i = 0; i < 3; i++)
      {
        y[0] += (r[1] * h[1] - r[0] * h[2]) / det;
        y[1] += (r[0] * h[1] - r[1] * h[0]) / det;
        r[0] = g[0] + h[0] * y[0] + h[1] * y[1];
        r[1] = g[1] + h[1] * y[0] + h[2] * y[1];
      }
      if (fabs(y[0]) <= m[0] && fabs(y[1]) <= m[1])
      {
        c[n][0] = y[0];
        c[n++][1] = y[1];
        hidden = (r[0] * r[0] + r[1] * r[1]) * trace / det;
      }
    }
    else if (det > - lost)
      hidden = 8.0 * lost / trace * (m[0] * m[0] + m[1] * m[1]);
  }
  x[0] = x[1] = 0.0;
  for (int i = 0; i < n; i++)
  {
    double v = (g[0] + 0.5 * h[0] * c[i][0] + h[1] * c[i][1]) * c[i][0] +
      (g[1] + 0.5 * h[2] * c[i][1]) * c[i][1];
    if (v < best)
    {
      best = v;
      x[0] = c[i][0];
      x[1] = c[i][1];
    }
  }
  return best - hidden;
}

/**
 * @brief Set the gradient and the second derivatives of half the square of the
 * distance between two edges
 * @param[in] e,f Edges
 * @param[in] radius Radius of the sphere
 * @param[in] p,q,dp,dq Positions of the two and their directions
 * @param[in] a Angle between the positions, below 3 radians
 * @param[in] h Difference of their heights
 * @param[out] g Gradient
 * @param[out] d2 Second derivatives, as #geogz_quadratic_least reads them
 */
static void
geogz_model(const GeogZEdge *e, const GeogZEdge *f, double radius,
  const double *p, const double *q, const double *dp, const double *dq,
  double a, double h, double *g, double *d2)
{
  double f1, f2, unused, r2 = radius * radius;
  geogz_derivatives(a, &f1, &f2, &unused);
  double x = cos(a), xt = e->len * geogz_dot(dp, q),
    xw = f->len * geogz_dot(p, dq),
    xtw = e->len * f->len * geogz_dot(dp, dq);
  g[0] = r2 * f1 * xt + h * e->rise;
  g[1] = r2 * f1 * xw - h * f->rise;
  d2[0] = r2 * (f2 * xt * xt - f1 * x * e->len * e->len) + e->rise * e->rise;
  d2[1] = r2 * (f2 * xt * xw + f1 * xtw) - e->rise * f->rise;
  d2[2] = r2 * (f2 * xw * xw - f1 * x * f->len * f->len) + f->rise * f->rise;
  return;
}

/**
 * @brief Move the closest positions found to where the gradient is zero
 * @details The search compares distances, which hardly change next to the
 * least one, so that it leaves the positions at the square root of its
 * precision. Newton's method on the gradient takes them to the precision of
 * the vectors, a fraction at an end from which the distance increases staying
 * there
 */
static void
geogz_refine(const GeogZEdge *e, const GeogZEdge *f, double radius,
  double best, double *bt, double *bw)
{
  double t = *bt, w = *bw;
  for (int i = 0; i < 4; i++)
  {
    double g[2], h[3], p[3], q[3], dp[3], dq[3];
    geogz_at(e, t, p, dp);
    geogz_at(f, w, q, dq);
    double a = geogz_angle(p, q);
    if (a >= 3.0)
      return;
    geogz_model(e, f, radius, p, q, dp, dq, a,
      geogz_height(e, t) - geogz_height(f, w), g, h);
    bool mt = h[0] > 0.0 && ! (t <= 0.0 && g[0] >= 0.0) &&
      ! (t >= 1.0 && g[0] <= 0.0);
    bool mw = h[2] > 0.0 && ! (w <= 0.0 && g[1] >= 0.0) &&
      ! (w >= 1.0 && g[1] <= 0.0);
    double dt = 0.0, dw = 0.0;
    if (mt && mw)
    {
      double det = h[0] * h[2] - h[1] * h[1];
      if (! (det > 0x1p-42 * h[0] * h[2]))
        return;
      dt = (g[1] * h[1] - g[0] * h[2]) / det;
      dw = (g[0] * h[1] - g[1] * h[0]) / det;
    }
    else if (mt)
      dt = - g[0] / h[0];
    else if (mw)
      dw = - g[1] / h[2];
    else
      break;
    t = Max(0.0, Min(1.0, t + dt));
    w = Max(0.0, Min(1.0, w + dw));
  }
  double dist = DBL_MAX, nt = t, nw = w;
  geogz_keep(e, f, radius, t, w, &dist, &nt, &nw);
  if (dist <= best + GEOGZ_EPS)
  {
    *bt = t;
    *bw = w;
  }
  return;
}

/**
 * @brief Set the lower bound of a cell and keep the positions its quadratic
 * model finds the closest
 */
static void
geogz_cell_bound(const GeogZEdge *e, const GeogZEdge *f, double radius,
  GeogZCell *cell, double *best, double *bt, double *bw)
{
  double p[3], q[3], dp[3], dq[3];
  geogz_at(e, cell->t, p, dp);
  geogz_at(f, cell->w, q, dq);
  double a = geogz_angle(p, q);
  double h = geogz_height(e, cell->t) - geogz_height(f, cell->w);
  double r2 = radius * radius;
  double value = 0.5 * (r2 * a * a + h * h), dist = sqrt(2.0 * value);
  if (dist < *best)
  {
    *best = dist;
    *bt = cell->t;
    *bw = cell->w;
  }
  /* No position moves farther than the half sizes */
  double s = cell->ht * e->len + cell->hw * f->len;
  double climb = cell->ht * fabs(e->rise) + cell->hw * fabs(f->rise);
  cell->bound = Max(0.0, dist - radius * s - climb);
  if (a + s >= 3.0)
  {
    /* The angle from a position to one opposite the other is convex along each
     * edge below a right angle, so that the tangent at the center of half the
     * square of the distance is concave along each: it is least at a corner */
    if (M_PI - a + s >= 1.5)
      return;
    double least = DBL_MAX;
    for (int i = 0; i < 4; i++)
    {
      double t = cell->t + ((i / 2) ? cell->ht : - cell->ht);
      double w = cell->w + ((i % 2) ? cell->hw : - cell->hw);
      geogz_at(e, t, p, dp);
      geogz_at(f, w, q, dq);
      least = Min(least, r2 * a * (geogz_angle(p, q) - a) +
        h * (geogz_height(e, t) - geogz_height(f, w) - h));
    }
    least += value - 0x1p-48 * (value + (fabs(h) + climb) * climb);
    if (least > 0.0)
      cell->bound = Max(cell->bound, sqrt(2.0 * least));
    return;
  }
  double f1, f2, bound;
  geogz_derivatives(a + s, &f1, &f2, &bound);
  const double half[2] = { cell->ht, cell->hw };
  double g[2], d2[3], at[2];
  geogz_model(e, f, radius, p, q, dp, dq, a, h, g, d2);
  double least = value + geogz_quadratic_least(g, d2, half, at);
  /* The remainder, and the rounding of the vectors and of the values */
  double error = r2 * bound * s * s * s / 6.0 +
    0x1p-50 * (r2 * s + value + (fabs(h) + climb) * climb);
  if (least > error)
    cell->bound = Max(cell->bound, sqrt(2.0 * (least - error)));
  geogz_keep(e, f, radius, Max(0.0, Min(1.0, cell->t + at[0])),
    Max(0.0, Min(1.0, cell->w + at[1])), best, bt, bw);
  return;
}

/**
 * @brief Keep the closest positions of two edges
 */
static void
geogz_edge_edge(const GeogZEdge *e, const GeogZEdge *f, double radius,
  GeogZNear *nearest)
{
  /* The heights alone may keep the two edges farther than the closest ones */
  double gap = Max(Min(e->a.z, e->b.z) - Max(f->a.z, f->b.z),
    Min(f->a.z, f->b.z) - Max(e->a.z, e->b.z));
  if (gap >= nearest->dist)
    return;
  double best = DBL_MAX, t = 0.0, w = 0.0;
  for (int i = 0; i < 4; i++)
    geogz_keep(e, f, radius, (double) (i / 2), (double) (i % 2), &best, &t,
      &w);

  GeogZCell cells[GEOGZ_CELLS];
  double se = radius * e->len + fabs(e->rise),
    sf = radius * f->len + fabs(f->rise);
  int n = 1;
  cells[0].t = cells[0].w = 0.5;
  cells[0].ht = (se > 0.0) ? 0.5 : 0.0;
  cells[0].hw = (sf > 0.0) ? 0.5 : 0.0;
  geogz_cell_bound(e, f, radius, &cells[0], &best, &t, &w);
  while (n > 0)
  {
    GeogZCell c = cells[--n];
    /* The positions of the other edges are kept when they are the closest */
    double least = Min(best, nearest->dist);
    if (c.bound >= least - GEOGZ_EPS - 1e-12 * least)
      continue;
    bool first = c.ht * se >= c.hw * sf;
    if ((first ? c.ht : c.hw) < 0x1p-52)
      continue;
    GeogZCell half[2] = { c, c };
    for (int i = 0; i < 2; i++)
    {
      if (first)
      {
        half[i].ht = c.ht / 2.0;
        half[i].t = c.t + (i ? half[i].ht : - half[i].ht);
      }
      else
      {
        half[i].hw = c.hw / 2.0;
        half[i].w = c.w + (i ? half[i].hw : - half[i].hw);
      }
      geogz_cell_bound(e, f, radius, &half[i], &best, &t, &w);
      /* The bound of a cell holds for its halves */
      half[i].bound = Max(half[i].bound, c.bound);
    }
    /* The half of the least bound is read first */
    int k = (half[0].bound < half[1].bound) ? 1 : 0;
    assert(n + 2 <= GEOGZ_CELLS);
    cells[n++] = half[k];
    cells[n++] = half[1 - k];
  }
  if (best <= GEOGZ_MEET)
  {
    int meet = geodetic_edges_meet(&e->a, &e->b, &f->a, &f->b);
    if (meet == 2)
      nearest->undecided = true;
    /* Two edges are at distance 0 where they meet and only there */
    best = (meet == 1) ? 0.0 : Max(best, DBL_MIN);
  }
  if (best < nearest->dist)
  {
    geogz_refine(e, f, radius, best, &t, &w);
    nearest->dist = best;
    nearest->e1 = *e;
    nearest->e2 = *f;
    nearest->t1 = t;
    nearest->t2 = w;
  }
  return;
}

/** @brief The difference D of the unit vectors of two segments at one
 * fraction, or their sum when they are more than a right angle apart, its
 * derivatives E and A and its length, the angle between the two, the
 * derivative of half its square by half the square of D, and the difference
 * of their heights */
typedef struct
{
  double D[3], E[3], A[3];
  double d, a, slope, h;
} GeogZSync;

/**
 * @brief Set the difference of two segments at a fraction of their time
 */
static void
geogz_sync_at(const GeogZEdge *e, const GeogZEdge *f, double t, GeogZSync *g)
{
  double p[3], q[3], dp[3], dq[3];
  geogz_at(e, t, p, dp);
  geogz_at(f, t, q, dq);
  g->a = geogz_angle(p, q);
  double sign = (g->a > M_PI_2) ? -1.0 : 1.0;
  for (int i = 0; i < 3; i++)
  {
    g->D[i] = p[i] - sign * q[i];
    g->E[i] = e->len * dp[i] - sign * f->len * dq[i];
    g->A[i] = sign * f->len * f->len * q[i] - e->len * e->len * p[i];
  }
  g->d = sqrt(geogz_dot(g->D, g->D));
  /* The sine of the angle is the one of the chord d */
  g->slope = (g->a < 1e-4) ? 1.0 + g->a * g->a / 6.0 :
    sign * g->a / (g->d * sqrt(1.0 - g->d * g->d / 4.0));
  g->h = geogz_height(e, t) - geogz_height(f, t);
  return;
}

/**
 * @brief Return the fraction at which two segments of one time are closest
 * @details The search of #geogz_edge_edge along one fraction. Two points that
 * move side by side are far closer than each moves, so that the bound of a
 * cell reads their difference D = P - Q rather than each of them: the square
 * of the angle between them is a convex function of the square c of the chord,
 * at least its tangent at the center, whose slope is theta / sin(theta), and,
 * for n1 and n2 the angles of the two and k = |n2^2 - n1^2|,
 *   |D''| <= n1^2 |D| + k, |D'''| <= n1^2 |D'| + k n2
 * so that c differs from its quadratic model at the center by at most
 * (3 |D'| |D''| + |D| |D'''|) m^3 / 3 over a cell of half size m. Beyond a
 * right angle D = P + Q is the short one: the square of its chord is 4 - c, so
 * that the tangent is the same and the same bounds hold
 */
static double
geogz_sync_closest(const GeogZEdge *e, const GeogZEdge *f, double radius)
{
  double best = DBL_MAX, t = 0.0, w, r2 = radius * radius,
    n1 = e->len, n2 = f->len, n = n1 + n2, k = fabs(n2 * n2 - n1 * n1),
    rise = e->rise - f->rise;
  GeogZSync g;
  geogz_keep(e, f, radius, 0.0, 0.0, &best, &t, &w);
  geogz_keep(e, f, radius, 1.0, 1.0, &best, &t, &w);
  /* A cell is its center, its half size and a lower bound of the distance */
  double cells[GEOGZ_CELLS][3] = { { 0.5, 0.5, 0.0 } };
  int count = 1;
  while (count > 0)
  {
    count--;
    double c = cells[count][0], m = cells[count][1], bound = cells[count][2];
    if (bound >= best - GEOGZ_EPS - 1e-12 * best)
      continue;
    geogz_sync_at(e, f, c, &g);
    geogz_keep(e, f, radius, c, c, &best, &t, &w);
    double d = g.d, v = sqrt(geogz_dot(g.E, g.E)), dm = d + n * m;
    if (g.a > M_PI_2)
    {
      /* The two are at most the chord of D from opposite positions */
      double most = Min(1.0, Min(dm, d + (v + (n1 * n1 * dm + k) * m) * m) /
        2.0 + 0x1p-50);
      bound = Max(bound, hypot(radius * (M_PI - 2.0 * asin(most)),
        Max(0.0, fabs(g.h) - fabs(rise) * m)) * (1.0 - 0x1p-48));
    }
    /* The tangent has no slope at opposite positions */
    if (g.a <= M_PI_2 || d > GEOGZ_OPPOSITE)
    {
      double slope = fabs(g.slope),
        g1 = r2 * g.slope * geogz_dot(g.D, g.E) + g.h * rise,
        g2 = r2 * g.slope * (v * v + geogz_dot(g.D, g.A)) + rise * rise;
      /* The least of the quadratic on the cell */
      double x = (g2 > 0.0) ? Max(- m, Min(m, - g1 / g2)) :
        ((g1 > 0.0) ? - m : m);
      double least = 0.5 * (r2 * g.a * g.a + g.h * g.h) +
        (g1 + 0.5 * g2 * x) * x;
      geogz_keep(e, f, radius, c + x, c + x, &best, &t, &w);
      /* The greatest chord, speed and derivatives over the cell */
      double vm = v + (n1 * n1 * dm + k) * m;
      dm = Min(dm, d + vm * m);
      double am = n1 * n1 * dm + k, bm = n1 * n1 * vm + k * n2,
        climb = fabs(g.h) + fabs(rise) * m;
      /* The remainder, and the rounding of the vectors and of the values */
      double error = r2 * slope * (3.0 * vm * am + dm * bm) * m * m * m / 6.0 +
        0x1p-48 * (r2 * (g.a + slope * ((v + n * d) * m * (1.0 + n * m) +
          k * m * m) + 0x1p-52) + climb * climb);
      if (least > error)
        bound = Max(bound, sqrt(2.0 * (least - error)));
    }
    if (bound >= best - GEOGZ_EPS - 1e-12 * best || m < 0x1p-50)
      continue;
    assert(count + 2 <= GEOGZ_CELLS);
    for (int i = -1; i <= 1; i += 2)
    {
      cells[count][0] = c + i * m / 2.0;
      cells[count][1] = m / 2.0;
      cells[count++][2] = bound;
    }
  }
  /* The gradient tells the fraction closer than the distances do */
  for (int i = 0; i < 4 && t > 0.0 && t < 1.0; i++)
  {
    geogz_sync_at(e, f, t, &g);
    double a = g.a;
    if (a > M_PI_2 && g.d <= GEOGZ_OPPOSITE)
      break;
    double x = geogz_dot(g.D, g.E),
      bend = (a < 1e-2) ? 1.0 / 3.0 + 2.0 * a * a / 15.0 :
        (1.0 - fabs(g.slope) * cos(a)) * g.slope * g.slope / (a * a),
      g1 = r2 * g.slope * x + g.h * rise,
      g2 = r2 * (g.slope * (geogz_dot(g.E, g.E) + geogz_dot(g.D, g.A)) +
        bend * x * x) + rise * rise;
    if (! (g2 > 0.0))
      break;
    double next = Max(0.0, Min(1.0, t - g1 / g2)), dist = DBL_MAX, at;
    geogz_keep(e, f, radius, next, next, &dist, &at, &w);
    if (dist > best + GEOGZ_EPS)
      break;
    t = next;
  }
  return t;
}

/**
 * @brief Return the edges of a point array, a single point being one edge of
 * two equal ends
 */
static GeogZEdge *
geogz_edges(const POINTARRAY *pa, int *count)
{
  int n = Max((int) pa->npoints - 1, 1);
  GeogZEdge *result = palloc(sizeof(GeogZEdge) * n);
  POINT4D a, b;
  getPoint4d_p(pa, 0, &a);
  b = a;
  for (int i = 0; i < n; i++)
  {
    if (i + 1 < (int) pa->npoints)
      getPoint4d_p(pa, i + 1, &b);
    geogz_edge_set(&a, &b, &result[i]);
    a = b;
  }
  *count = n;
  return result;
}

/**
 * @brief Set the position of an edge at a fraction of its angle, that of the
 * end itself at an end
 * @details It is projected from the end farther from a pole, since a position
 * next to one states no longitude to leave it along
 */
static void
geogz_position(const GeogZEdge *e, double t, POINT4D *p)
{
  *p = (t >= 1.0) ? e->b : e->a;
  if (t > 0.0 && t < 1.0)
  {
    if (e->len > 0.0 && fabs(e->a.y) <= fabs(e->b.y))
      interpolate_point4d_spheroid(&e->a, &e->b, p, NULL, t);
    else if (e->len > 0.0)
      interpolate_point4d_spheroid(&e->b, &e->a, p, NULL, 1.0 - t);
    p->z = geogz_height(e, t);
  }
  return;
}

/**
 * @brief Return the distance on the model of the earth between the closest
 * positions kept
 */
static double
geogz_near_distance(const GeogZNear *nearest, const SPHEROID *s)
{
  if (nearest->dist == 0.0)
    return 0.0;
  POINT4D p1, p2;
  geogz_position(&nearest->e1, nearest->t1, &p1);
  geogz_position(&nearest->e2, nearest->t2, &p2);
  /* Two geographies that do not meet are at a positive distance */
  return Max(geog_position_height_dist(&p1, &p2, s), DBL_MIN);
}

/**
 * @brief Keep the closest positions of two geographies of points and lines
 * @details The closest positions of two parts are located on the sphere and
 * measured with the model, and the least of these measures is the distance of
 * two collections, as #lwgeom_distance_spheroid measures them
 * @param[in] geo1,geo2 Geographies
 * @param[in] sph Spheroid or sphere
 * @param[in] enough Distance with the sphere below which the search ends
 * @param[in,out] nearest Closest positions
 */
static void
geogz_geo_geo(const LWGEOM *geo1, const LWGEOM *geo2, const SPHEROID *sph,
  double enough, GeogZNear *nearest)
{
  if (lwgeom_is_empty(geo1) || lwgeom_is_empty(geo2) ||
      nearest->dist <= enough)
    return;
  const LWCOLLECTION *coll = lwgeom_as_lwcollection(geo1);
  if (coll)
  {
    for (uint32_t i = 0; i < coll->ngeoms; i++)
      geogz_geo_geo(coll->geoms[i], geo2, sph, enough, nearest);
    return;
  }
  if ((coll = lwgeom_as_lwcollection(geo2)) != NULL)
  {
    for (uint32_t i = 0; i < coll->ngeoms; i++)
      geogz_geo_geo(geo1, coll->geoms[i], sph, enough, nearest);
    return;
  }
  int n1, n2;
  GeogZEdge *edges1 = geogz_edges(geo1->type == POINTTYPE ?
    ((const LWPOINT *) geo1)->point : ((const LWLINE *) geo1)->points, &n1);
  GeogZEdge *edges2 = geogz_edges(geo2->type == POINTTYPE ?
    ((const LWPOINT *) geo2)->point : ((const LWLINE *) geo2)->points, &n2);
  /* The distances with the sphere and with the spheroid differ by less than
   * a hundredth */
  GeogZNear part;
  memset(&part, 0, sizeof(GeogZNear));
  double seed = (nearest->measured < DBL_MAX / 2.0) ?
    1.01 * nearest->measured :
    DBL_MAX;
  part.dist = seed;
  for (int i = 0; i < n1 && part.dist > enough; i++)
    for (int j = 0; j < n2 && part.dist > enough; j++)
      geogz_edge_edge(&edges1[i], &edges2[j], sph->radius, &part);
  pfree(edges1); pfree(edges2);
  part.undecided |= nearest->undecided;
  nearest->undecided = part.undecided;
  if (part.dist < seed)
  {
    part.measured = geogz_near_distance(&part, sph);
    if (part.measured < nearest->measured)
      *nearest = part;
  }
  return;
}

/**
 * @brief Return true if the heights of two geographies enter their distance:
 * both state one, and neither holds a polygon, whose inside states none
 */
static bool
geogz_applies(const LWGEOM *geo1, const LWGEOM *geo2)
{
  return FLAGS_GET_Z(geo1->flags) && FLAGS_GET_Z(geo2->flags) &&
    lwgeom_dimension(geo1) <= 1 && lwgeom_dimension(geo2) <= 1;
}

/**
 * @brief Return the distance between two geographies on the model of the
 * earth, with their heights where both state one
 * @details The heights enter the distance of geographies of points and lines.
 * The inside of a polygon states no height, so the distance of a geography
 * holding one is that of the surface (#lwgeom_distance_spheroid).
 * @param[in] geo1,geo2 Geographies
 * @param[in] s Model of the earth
 * @param[in] tolerance Distance below which any distance may be returned
 * @param[out] undecided True where the answer rests on two edges whose
 * meeting is undecided (#geodetic_edges_meet), NULL where not asked
 * @note PostGIS reads no height in the distance of two geographies
 */
double
geog_distance_model(const LWGEOM *geo1, const LWGEOM *geo2, const SPHEROID *s,
  double tolerance, bool *undecided)
{
  if (undecided)
    *undecided = false;
  if (! geogz_applies(geo1, geo2))
    return lwgeom_distance_spheroid(geo1, geo2, s, tolerance);

  GeogZNear nearest;
  memset(&nearest, 0, sizeof(GeogZNear));
  nearest.dist = nearest.measured = DBL_MAX;
  geogz_geo_geo(geo1, geo2, s, 0.95 * tolerance, &nearest);
  if (nearest.dist == DBL_MAX)
    return -1.0;
  if (undecided && nearest.dist > 0.0)
    *undecided = nearest.undecided;
  return nearest.measured;
}

/**
 * @brief Return the line connecting the closest positions of two geographies
 * whose heights enter their distance (#geogz_applies)
 */
static LWGEOM *
geogz_shortestline(const LWGEOM *geo1, const LWGEOM *geo2, const SPHEROID *s)
{
  GeogZNear nearest;
  memset(&nearest, 0, sizeof(GeogZNear));
  nearest.dist = nearest.measured = DBL_MAX;
  geogz_geo_geo(geo1, geo2, s, 0.0, &nearest);
  if (nearest.dist == DBL_MAX)
    return NULL;
  LWGEOM *points[2];
  for (int i = 0; i < 2; i++)
  {
    /* Two geographies that meet do so at one position */
    bool first = (i == 0 || nearest.dist == 0.0);
    POINT4D p;
    geogz_position(first ? &nearest.e1 : &nearest.e2,
      first ? nearest.t1 : nearest.t2, &p);
    points[i] = (LWGEOM *) lwpoint_make3dz(geo1->srid, p.x, p.y, p.z);
  }
  LWGEOM *result = (LWGEOM *) lwline_from_lwgeom_array(geo1->srid, 2, points);
  lwgeom_free(points[0]); lwgeom_free(points[1]);
  return result;
}

/*****************************************************************************
 * Compute the distance between two geometries
 *****************************************************************************/

/**
 * @brief Model of the earth and circle tree of the static geography a
 * temporal geography measures its nearest approach to
 */
typedef struct
{
  SPHEROID s;          /**< Spheroid, or sphere when its axes are equal */
  CIRC_NODE *tree;     /**< Circle tree of the static geography */
  bool hasz;           /**< Whether the heights enter the distance */
} DistEarth;

/**
 * @brief Set the circle tree leaf of a geography edge, or of a point when the
 * edge has no length, without allocating it
 * @details The fields are those #circ_node_leaf_new and
 * #circ_node_leaf_point_new set
 */
static void
circ_leaf_set(const POINT2D *p1, const POINT2D *p2, CIRC_NODE *node)
{
  GEOGRAPHIC_POINT g1, g2;
  geographic_point_init(p1->x, p1->y, &g1);
  geographic_point_init(p2->x, p2->y, &g2);
  node->p1 = (POINT2D *) p1;
  node->p2 = (POINT2D *) p2;
  node->num_nodes = 0;
  node->nodes = NULL;
  node->edge_num = 0;
  node->d = 0.0;
  node->pt_outside.x = node->pt_outside.y = 0.0;
  double diameter = sphere_distance(&g1, &g2);
  if (FP_EQUALS(diameter, 0.0))
  {
    node->p2 = node->p1;
    node->center = g1;
    node->radius = 0.0;
    node->geom_type = POINTTYPE;
    return;
  }
  POINT3D q1, q2, c;
  geog2cart(&g1, &q1);
  geog2cart(&g2, &q2);
  vector_sum(&q1, &q2, &c);
  normalize(&c);
  cart2geog(&c, &node->center);
  node->radius = diameter / 2.0;
  node->geom_type = LINETYPE;
}

/**
 * @brief Return the distance between an edge of a temporal geography point
 * and a geography, and the location in the edge of its closest point as a
 * fraction of the length of the edge
 * @details The closest points are located on the sphere and their distance is
 * measured on the model of the earth, as #lw_distance_fraction does for a
 * geography, over a leaf set by #circ_leaf_set
 * A distance on the spheroid is at least b^2/a times the angle on the sphere
 * between the same points, since the length element of the spheroid is at
 * least its smallest radius of curvature b^2/a times the one of the unit
 * sphere, so an edge whose bound reaches @p bound returns that bound without
 * measuring on the spheroid.
 * @param[in] p1,p2 Ends of the edge, equal for a point
 * @param[in] earth Model of the earth and circle tree of the geography
 * @param[in] bound Running minimum of the distance
 * @param[out] fraction Location of the closest point, may be NULL, set when
 * the result is below @p bound @nullable
 */
static double
geog_edge_distance_fraction(const POINT2D *p1, const POINT2D *p2,
  const DistEarth *earth, double bound, double *fraction)
{
  CIRC_NODE leaf;
  circ_leaf_set(p1, p2, &leaf);
  /* The angle on the sphere below which the edge can be nearer than @p bound
   * seeds the traversal, which prunes every node farther than it */
  const SPHEROID *s = &earth->s;
  double scale = (s->a == s->b) ? s->radius : s->b * s->b / s->a;
  double seed = Min(bound / scale, FLT_MAX);
  double min_dist = seed, max_dist = seed;
  GEOGRAPHIC_POINT closest1, closest2;
  circ_tree_distance_tree_internal(&leaf, earth->tree, FP_TOLERANCE,
    &min_dist, &max_dist, &closest1, &closest2);
  if (min_dist >= seed && seed < FLT_MAX)
  {
    if (fraction)
      *fraction = 0.0;
    return bound;
  }
  /* A sphere has a == b, as #ptarray_distance_spheroid reads it */
  double angle = sphere_distance(&closest1, &closest2);
  double result;
  if (s->a == s->b)
    result = s->radius * angle;
  else
  {
    result = s->b * s->b / s->a * angle;
    if (result < bound)
      result = spheroid_distance(&closest1, &closest2, s);
  }
  if (fraction)
  {
    if (leaf.geom_type == POINTTYPE || result >= bound)
      *fraction = 0.0;
    else
    {
      GEOGRAPHIC_EDGE e;
      GEOGRAPHIC_POINT proj;
      geographic_point_init(p1->x, p1->y, &(e.start));
      geographic_point_init(p2->x, p2->y, &(e.end));
      edge_distance_to_point(&e, &closest1, &proj);
      *fraction = sphere_distance(&(e.start), &proj) /
        sphere_distance(&(e.start), &(e.end));
    }
  }
  return result;
}

/**
 * @brief Return the distance between a value or a segment of a temporal
 * geography and a geography, with their heights, and the location in the
 * segment of its closest position
 * @details The closest positions are those of the sphere, measured on the
 * model of the earth, as #geog_edge_distance_fraction does without heights. A
 * segment that is not closer with the sphere than @p bound by a hundredth is
 * not closer on the spheroid
 */
static double
geogz_distance_fraction(const LWGEOM *geo1, const LWGEOM *geo2,
  const DistEarth *earth, double bound, double *fraction)
{
  GeogZNear nearest;
  memset(&nearest, 0, sizeof(GeogZNear));
  nearest.dist = DBL_MAX;
  nearest.measured = bound;
  geogz_geo_geo(geo1, geo2, &earth->s, 0.0, &nearest);
  if (fraction)
    *fraction = nearest.t1;
  return nearest.measured;
}

/**
 * @brief Return the distance between two geometries
 * @details When the first geometry is a segment it also computes a value
 * between 0 and 1 that represents the location in the segment of the closest
 * point to the second geometry, as a fraction of total segment length.
 * For geographies the closest points are located on the sphere and their
 * distance is measured on the model of the earth @p earth, as
 * #lwgeom_distance_spheroid measures it
 * @note Function inspired by PostGIS function lw_dist2d_distancepoint
 * from measures.c
 */
static double
lw_distance_fraction(const LWGEOM *geom1, const LWGEOM *geom2, int mode,
  const DistEarth *earth, double *fraction)
{
  double result;
  if (FLAGS_GET_GEODETIC(geom1->flags))
  {
    double min_dist = FLT_MAX;
    double max_dist = FLT_MAX;
    GEOGRAPHIC_POINT closest1, closest2;
    GEOGRAPHIC_EDGE e;
    assert(earth); assert(earth->tree);
    if (earth->hasz && geogz_applies(geom1, geom2))
      return geogz_distance_fraction(geom1, geom2, earth, DBL_MAX, fraction);
    CIRC_NODE *circ_tree1 = lwgeom_calculate_circ_tree(geom1);
    circ_tree_distance_tree_internal(circ_tree1, earth->tree, FP_TOLERANCE,
      &min_dist, &max_dist, &closest1, &closest2);
    circ_tree_free(circ_tree1);
    /* A sphere has a == b, as #ptarray_distance_spheroid reads it */
    const SPHEROID *s = &earth->s;
    result = (s->a == s->b) ? s->radius * sphere_distance(&closest1, &closest2) :
      spheroid_distance(&closest1, &closest2, s);
    if (fraction)
    {
      assert(geom1->type == LINETYPE);
      LWLINE *lwline = lwgeom_as_lwline(geom1);
      /* Initialize edge */
      GEOGRAPHIC_POINT proj;
      const POINT2D *a = getPoint2d_cp(lwline->points, 0);
      const POINT2D *b = getPoint2d_cp(lwline->points, 1);
      geographic_point_init(a->x, a->y, &(e.start));
      geographic_point_init(b->x, b->y, &(e.end));
      /* Get the spherical distance between point and edge */
      edge_distance_to_point(&e, &closest1, &proj);
      /* Compute distance from beginning of the segment to closest point */
      double seglength = sphere_distance(&(e.start), &(e.end));
      double length = sphere_distance(&(e.start), &proj);
      *fraction = length / seglength;
    }
  }
  else
  {
    if (FLAGS_GET_Z(geom1->flags))
    {
      DISTPTS3D dl;
      dl.mode = mode;
      dl.distance= FLT_MAX;
      dl.tolerance = 0;
      lw_dist3d_recursive(geom1, geom2, &dl);
      result = dl.distance;
      if (fraction)
      {
        assert(geom1->type == LINETYPE);
        LWLINE *lwline = lwgeom_as_lwline(geom1);
        POINT3DZ a, b;
        getPoint3dz_p(lwline->points, 0, &a);
        getPoint3dz_p(lwline->points, 1, &b);
        const double p[3] = { dl.p1.x, dl.p1.y, dl.p1.z },
          ca[3] = { a.x, a.y, a.z }, cb[3] = { b.x, b.y, b.z };
        *fraction = point_segment_param_exact(p, ca, cb, 3, NULL);
      }
    }
    else
    {
      DISTPTS dl;
      dl.mode = mode;
      dl.distance= FLT_MAX;
      dl.tolerance = 0;
      lw_dist2d_recursive(geom1, geom2, &dl);
      result = dl.distance;
      if (fraction)
      {
        assert(geom1->type == LINETYPE);
        LWLINE *lwline = lwgeom_as_lwline(geom1);
        const POINT2D *a = getPoint2d_cp(lwline->points, 0);
        const POINT2D *b = getPoint2d_cp(lwline->points, 1);
        const double p[2] = { dl.p1.x, dl.p1.y }, ca[2] = { a->x, a->y },
          cb[2] = { b->x, b->y };
        *fraction = point_segment_param_exact(p, ca, cb, 2, NULL);
      }
    }
  }
  return result;
}

/*****************************************************************************
 * Temporal distance
 *****************************************************************************/

/**
 * @brief Return true if the heights of two geography points enter their
 * distance, as #tgeompointsegm_distance_turnpt reads the dimensions
 */
static inline bool
geogz_points(Datum point1, Datum point2)
{
  return FLAGS_GET_Z(DatumGetGserializedP(point1)->gflags) &&
    FLAGS_GET_Z(DatumGetGserializedP(point2)->gflags);
}

/**
 * @brief Set the edge between two geography points with a height
 */
static void
geogz_datum_edge(Datum start, Datum end, GeogZEdge *e)
{
  POINT4D a, b;
  datum_point4d(start, &a);
  datum_point4d(end, &b);
  geogz_edge_set(&a, &b, e);
  return;
}

/**
 * @brief Return whether a temporal geography point segment and a point are at
 * a minimum distance
 * @details Return 1 if they are at a minimum distance at the output timestamp,
 * return 0 otherwise. This is the turning point when computing the temporal
 * distance, located on the sphere in doubles (#geogpointsegm_closest).
 * @param[in] start,end Values defining the first segment
 * @param[in] point Point to locate
 * @param[in] lower,upper Timestamps defining the segment
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, which this
 * function does not write, NULL
 * @param[in] cap Number of instants @p tps holds
 * @pre The segment is not constant
 */
static int
tgeogpoint_geo_distance_turnpt(Datum start, Datum end, Datum point,
  TimestampTz lower, TimestampTz upper, TimestampTz *tps, Datum *values UNUSED,
  int cap UNUSED)
{
  assert(! values);
  assert(lower < upper); assert(tps); assert(cap >= 2);
  long double duration = (long double) (upper - lower);
  double fraction;
  if (geogz_points(start, point))
  {
    GeogZEdge e1, e2;
    GeogZNear nearest;
    geogz_datum_edge(start, end, &e1);
    geogz_datum_edge(point, point, &e2);
    memset(&nearest, 0, sizeof(GeogZNear));
    nearest.dist = DBL_MAX;
    geogz_edge_edge(&e1, &e2, WGS84_RADIUS, &nearest);
    fraction = nearest.t1;
  }
  else
    fraction = (double) geogpointsegm_closest(start, end, point);
  if (fraction < 0.0)
    return 0;
  tps[0] = lower + (TimestampTz) (duration * fraction);
  /* A turning point dated on a bound belongs to the bound, which has an instant
   * already */
  return (tps[0] > lower && tps[0] < upper) ? 1 : 0;
}

/**
 * @brief Return the temporal distance of a temporal geometry point sequence
 * with linear interpolation and a point at rest
 * @details At an instant of the sequence the value is the distance of the two
 * points (#point_distance_exact). A segment turns where it passes nearest the
 * point, dated by #point_segment_nearest_microsecond, and the value there is
 * the distance to the segment over continuous time
 * (#point_segment_distance_offset_exact), the least value of the segment, which
 * the rounded position at the microsecond could only approach. The lifted form
 * is #tfunc_tlinearseq_base_turnpt, which reads the position at the microsecond.
 * @param[in] seq Temporal point sequence
 * @param[in] q Coordinates of the point
 * @param[in] ndims Number of coordinates, 2 or 3
 */
static TSequence *
tgeompointseq_distance_point(const TSequence *seq, const double *q, int ndims)
{
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count * 2);
  int n = 0;
  double a[3], b[3];
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  point_coords_get(tinstant_value_p(inst1), ndims, a);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    point_coords_get(tinstant_value_p(inst2), ndims, b);
    instants[n++] = tinstant_make(Float8GetDatum(
      point_distance_exact(a, q, ndims)), T_TFLOAT, inst1->t);
    TimestampTz t;
    if (point_segment_nearest_microsecond(q, a, b, ndims, inst1->t, inst2->t,
        &t))
      instants[n++] = tinstant_make(Float8GetDatum(
        point_segment_distance_offset_exact(q, a, b, ndims, 0.0)), T_TFLOAT,
        t);
    inst1 = inst2;
    memcpy(a, b, sizeof(a));
  }
  instants[n++] = tinstant_make(Float8GetDatum(
    point_distance_exact(a, q, ndims)), T_TFLOAT, inst1->t);
  return tsequence_make_free(instants, n, seq->period.lower_inc,
    seq->period.upper_inc, LINEAR, NORMALIZE);
}

/**
 * @brief Return the temporal distance of a temporal geometry point with linear
 * interpolation and a point at rest
 * @param[in] temp Temporal point sequence or sequence set
 * @param[in] gs Point
 */
static Temporal *
tgeompoint_distance_point(const Temporal *temp, const GSERIALIZED *gs)
{
  int ndims = MEOS_FLAGS_GET_Z(temp->flags) ? 3 : 2;
  double q[3];
  point_coords_get(PointerGetDatum(gs), ndims, q);
  if (temp->subtype == TSEQUENCE)
    return (Temporal *) tgeompointseq_distance_point((const TSequence *) temp,
      q, ndims);
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
    sequences[i] = tgeompointseq_distance_point(TSEQUENCESET_SEQ_N(ss, i), q,
      ndims);
  return (Temporal *) tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @brief Compute d/dx (Euclidean distance) = 0 for two 2D segments
 */
static bool
point2d_min_dist(const POINT2D *p1, const POINT2D *p2, const POINT2D *p3,
  const POINT2D *p4, double *fraction)
{
  long double denum, dx1, dy1, dx2, dy2, f1, f2, f3, f4;

  dx1 = p2->x - p1->x;
  dy1 = p2->y - p1->y;
  dx2 = p4->x - p3->x;
  dy2 = p4->y - p3->y;

  f1 = p3->x * (dx1 - dx2);
  f2 = p1->x * (dx2 - dx1);
  f3 = p3->y * (dy1 - dy2);
  f4 = p1->y * (dy2 - dy1);

  denum = dx1 * (dx1 - 2 * dx2) + dy1 * (dy1 - 2 * dy2) + dy2 * dy2 +
    dx2 * dx2;
  if (denum == 0)
    return false;

  *fraction = (f1 + f2 + f3 + f4) / denum;
  if (*fraction <= MEOS_EPSILON || *fraction >= (1.0 - MEOS_EPSILON))
    return false;

  return true;
}

/**
 * @brief Compute d/dx (Euclidean distance) = 0 for two 3D segments
 */
bool
point3d_min_dist(const POINT3DZ *p1, const POINT3DZ *p2, const POINT3DZ *p3,
  const POINT3DZ *p4, double *fraction)
{
  long double denum, dx1, dy1, dz1, dx2, dy2, dz2, f1, f2, f3, f4, f5, f6;

  dx1 = p2->x - p1->x;
  dy1 = p2->y - p1->y;
  dz1 = p2->z - p1->z;
  dx2 = p4->x - p3->x;
  dy2 = p4->y - p3->y;
  dz2 = p4->z - p3->z;

  f1 = p3->x * (dx1 - dx2);
  f2 = p1->x * (dx2 - dx1);
  f3 = p3->y * (dy1 - dy2);
  f4 = p1->y * (dy2 - dy1);
  f5 = p3->z * (dz1 - dz2);
  f6 = p1->z * (dz2 - dz1);

  denum = dx1 * (dx1 - 2 * dx2) + dy1 * (dy1 - 2 * dy2) +
    dz1 * (dz1 - 2 * dz2) + dx2 * dx2 + dy2 * dy2 + dz2 * dz2;
  if (denum == 0)
    return false;

  *fraction = (f1 + f2 + f3 + f4 + f5 + f6) / denum;
  if (*fraction <= MEOS_EPSILON || *fraction >= (1.0 - MEOS_EPSILON))
    return false;

  return true;
}

/**
 * @brief Return 1 or 2 if two temporal geometry point segments are at a
 * minimum distance during the output period, return 0 otherwise
 * @details The period is defined by the output timestamps. These are the
 * turning points when computing the temporal distance.
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] param Additional parameter
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, which this
 * function does not write, NULL
 * @param[in] cap Number of instants @p tps holds
 * @note The PostGIS functions @p lw_dist2d_seg_seg and @p lw_dist3d_seg_seg
 * cannot be used since they do not take time into consideration and would
 * return, e.g., that the minimum distance between the two following segments
 * `[Point(2 2)@t1, Point(1 1)@t2]` and `[Point(3 1)@t1, Point(1 1)@t2]`
 * is at `Point(2 2)@t2` instead of `Point(1.5 1.5)@(t1 + (t2 - t1)/2)`.
 * @pre The segments are not both constants.
 */
int
tgeompointsegm_distance_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum param UNUSED, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values UNUSED, int cap UNUSED)
{
  assert(! values);
  assert(lower < upper); assert(tps); assert(cap >= 2);
  double fraction;
  bool hasz = FLAGS_GET_Z(DatumGetGserializedP(start1)->gflags);
  if (hasz) /* 3D */
  {
    const POINT3DZ *p1 = DATUM_POINT3DZ_P(start1);
    const POINT3DZ *p2 = DATUM_POINT3DZ_P(end1);
    const POINT3DZ *p3 = DATUM_POINT3DZ_P(start2);
    const POINT3DZ *p4 = DATUM_POINT3DZ_P(end2);
    bool found = point3d_min_dist(p1, p2, p3, p4, &fraction);
    if (!found)
      return 0;
  }
  else /* 2D */
  {
    const POINT2D *p1 = DATUM_POINT2D_P(start1);
    const POINT2D *p2 = DATUM_POINT2D_P(end1);
    const POINT2D *p3 = DATUM_POINT2D_P(start2);
    const POINT2D *p4 = DATUM_POINT2D_P(end2);
    bool found = point2d_min_dist(p1, p2, p3, p4, &fraction);
    if (! found)
      return 0;
  }

  double duration = upper - lower;
  tps[0] = lower + (TimestampTz) (duration * fraction);
  return 1;
}

/**
 * @brief Return 1 or 2 if two temporal geography point segments are at a
 * minimum distance during a period, 0 otherwise
 * @details The period is defined by the output timestamps. These are the
 * turning points when computing the temporal distance
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] param Additional parameter
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, which this
 * function does not write, NULL
 * @param[in] cap Number of instants @p tps holds
 * @pre The segments are not both constants
 */
int
tgeogpointsegm_distance_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum param UNUSED, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values UNUSED, int cap UNUSED)
{
  assert(! values);
  assert(lower < upper); assert(tps); assert(cap >= 2);
  if (geogz_points(start1, start2))
  {
    GeogZEdge e, f;
    geogz_datum_edge(start1, end1, &e);
    geogz_datum_edge(start2, end2, &f);
    double t = geogz_sync_closest(&e, &f, WGS84_RADIUS);
    /* An instant dated on a bound belongs to the bound */
    tps[0] = lower + (TimestampTz) ((double) (upper - lower) * t);
    return (tps[0] > lower && tps[0] < upper) ? 1 : 0;
  }
  const POINT2D *p1 = DATUM_POINT2D_P(start1);
  const POINT2D *p2 = DATUM_POINT2D_P(end1);
  const POINT2D *q1 = DATUM_POINT2D_P(start2);
  const POINT2D *q2 = DATUM_POINT2D_P(end2);
  GEOGRAPHIC_EDGE e1, e2;
  POINT3D A1, A2, B1, B2;
  geographic_point_init(p1->x, p1->y, &(e1.start));
  geographic_point_init(p2->x, p2->y, &(e1.end));
  geographic_point_init(q1->x, q1->y, &(e2.start));
  geographic_point_init(q2->x, q2->y, &(e2.end));
  geog2cart(&(e1.start), &A1);
  geog2cart(&(e1.end), &A2);
  geog2cart(&(e2.start), &B1);
  geog2cart(&(e2.end), &B2);
  // TODO: The next computation should be done on geodetic coordinates
  // The value found by the linear approximation below could be the starting
  // point for an iterative method such as gradient descent or Newton's method
  double fraction;
  if (! point3d_min_dist((const POINT3DZ *) &A1, (const POINT3DZ *) &A2,
      (const POINT3DZ *) &B1, (const POINT3DZ *) &B2, &fraction))
    return 0;

  /* Compute the timestamp of intersection */
  if (fraction <= MEOS_EPSILON || fraction >= (1.0 - MEOS_EPSILON))
    return 0;
  double duration = (double) (upper - lower);
  tps[0] = lower + (TimestampTz) (duration * fraction);
  return 1;
}

/**
 * @brief Return 1 or 2 if two temporal point segments are at a minimum
 * distance during the period defined by the output timestamps
 * @details The function returns 0 otherwise.
 * @param[in] start1,end1 Instants defining the first segment
 * @param[in] start2,end2 Instants defining the second segment
 * @param[in] param Additional parameter
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, passed on
 * @param[in] cap Number of instants @p tps holds
 * @pre The segments are not both constants.
 */
int
tpointsegm_distance_turnpt(Datum start1, Datum end1, Datum start2,
  Datum end2, Datum param, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values, int cap)
{
  assert(lower < upper); assert(tps); assert(cap >= 2);
  return FLAGS_GET_GEODETIC(DatumGetGserializedP(start1)->gflags) ?
    tgeogpointsegm_distance_turnpt(start1, end1, start2, end2, param,
      lower, upper, tps, values, cap) :
    tgeompointsegm_distance_turnpt(start1, end1, start2, end2, param,
      lower, upper, tps, values, cap);
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_dist
 * @brief Return the temporal distance between a temporal geo and a
 * geometry/geography
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry/geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #stbox_area reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #Tdistance_tgeo_geo() #Tdistance_geo_tgeo()
 */
Temporal *
tdistance_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)) ||
      ! ensure_same_geodetic_tspatial_geo(temp, gs) ||
      gserialized_is_empty(gs))
    return NULL;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t;
  const GSERIALIZED *g;
  void *flat = tgeo_geo_common_dims(temp, gs, &t, &g);
  if (! t || ! g)
    return NULL;
  if (flat)
  {
    Temporal * result = tdistance_tgeo_geo(t, g, spheroid);
    pfree(flat);
    return result;
  }

  /* The temporal distance between a temporal geometric point with linear
   * interpolation and a non-point clip-supported planar 2D geometry
   * (including curves) is computed exactly, lifting the point-operand-only
   * restriction below. Temporal geographies, step/discrete interpolation,
   * 3D and non-clip-supported geometries keep the generic lifting path */
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags) && ! MEOS_FLAGS_GET_Z(temp->flags))
  {
    LWGEOM *geom = lwgeom_from_gserialized(gs);
    if (! geom)
      return NULL;
    bool native = geom->type != POINTTYPE && geom_meos_coverage(geom) == 1;
    lwgeom_free(geom);
    if (native)
      return tpoint_linear_distance_geom(temp, gs);
  }

  /* A temporal geometry point with linear interpolation and a point */
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
      gserialized_get_type(gs) == POINTTYPE)
    return tgeompoint_distance_point(temp, gs);

  /* The turning point function of the generic lifting path takes a pair of
   * points, so a temporal point with linear interpolation accepts a point
   * geometry alone. Any other temporal point has a value at its instants
   * alone, and its distance is the distance to the geometry at each, as for a
   * temporal geometry */
  if (tpoint_type(temp->temptype) && temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags) && ! ensure_point_type(gs))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  /* A temporal point against a point geometry is a pair of points at every
   * instant, whose distance #point_distance_exact answers as the double
   * nearest the exact distance. The generic entry reaches the same coordinates
   * through a recursive walk that ends in a rounded formula. */
  if (tpoint_type(temp->temptype) && gserialized_get_type(gs) == POINTTYPE)
    pt_distance_lfinfo(temp->flags, spheroid, &lfinfo);
  else
    geo_distance_lfinfo(temp->flags, spheroid, &lfinfo);
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.argtype[1] = temptype_basetype(temp->temptype);
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  lfinfo.tpfn_base = lfinfo.reslinear ? &tgeogpoint_geo_distance_turnpt : NULL;
  return tfunc_temporal_base(temp, PointerGetDatum(gs), &lfinfo);
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the temporal distance between two temporal geos
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #tdistance_tgeo_geo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #Tdistance_tgeo_tgeo()
 */
Temporal *
tdistance_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp1, NULL); VALIDATE_TGEO(temp2, NULL);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
      ! ensure_same_geodetic(temp1->flags, temp2->flags))
    return NULL;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t1, *t2;
  Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
  if (! t1 || ! t2)
    return NULL;
  if (flat)
  {
    Temporal * result = tdistance_tgeo_tgeo(t1, t2, spheroid);
    pfree(flat);
    return result;
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  /* Two temporal points carry a point each at every instant, so the pair is a
   * pair of points, answered by #point_distance_exact through the point entry,
   * as #Tdwithin_tgeo_tgeo chooses the point entry for the same operands */
  if (tpoint_type(temp1->temptype) && tpoint_type(temp2->temptype))
    pt_distance_lfinfo(temp1->flags, spheroid, &lfinfo);
  else
    geo_distance_lfinfo(temp1->flags, spheroid, &lfinfo);
  lfinfo.argtype[0] = lfinfo.argtype[1] = temp1->temptype;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp1->flags) ||
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  lfinfo.tpfn_temp = lfinfo.reslinear ? &tpointsegm_distance_turnpt : NULL;
  return tfunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/*****************************************************************************
 * Time-synchronous nearest-approach running minimum
 *
 * For two linear temporal values whose per-segment distance has analytic
 * turning points, the minimum of the temporal distance
 * `min_t distance(temp1(t), temp2(t))` and the timestamp achieving it are
 * obtained by a single synchronization pass, WITHOUT materializing the
 * temporal distance and reducing it.  The minimum of the temporal distance is
 * the minimum over each synchronized segment of its endpoint values and its
 * turning point(s), i.e. exactly the candidate set that `tdistance` emits as
 * instants.  The pass mirrors the synchronization + turning-point logic of
 * `tfunc_tcontseq_tcontseq_single` (lifting.c) and the sequence-set walk of
 * `tfunc_tsequenceset_tsequenceset`, reducing to the minimum instead of
 * building a sequence.  The caller supplies the base distance function and the
 * per-segment turning-point function, so the pass is shared by the temporal
 * point and circular buffer families; the radius enters through the
 * turning-point function and is zero for points.  Equivalent to
 * `temporal_min_value(tdistance(...))`.
 *****************************************************************************/

/**
 * @brief Return a lower bound on the distance between two synchronized linear
 * temporal point segments
 * @details A moving point stays within the bounding box of its two endpoints,
 * so the box-to-box distance of the endpoint boxes bounds the synchronized
 * distance below. The radius is zero for a point
 */
double
tpointseg_distance_lb(Datum start1, Datum end1, Datum start2, Datum end2)
{
  const POINT2D *s1 = DATUM_POINT2D_P(start1);
  const POINT2D *e1 = DATUM_POINT2D_P(end1);
  const POINT2D *s2 = DATUM_POINT2D_P(start2);
  const POINT2D *e2 = DATUM_POINT2D_P(end2);
  return sqrt(box2d_distance_sqr(
    fmin(s1->x, e1->x), fmin(s1->y, e1->y),
    fmax(s1->x, e1->x), fmax(s1->y, e1->y),
    fmin(s2->x, e2->x), fmin(s2->y, e2->y),
    fmax(s2->x, e2->x), fmax(s2->y, e2->y)));
}

/**
 * @brief Walk of #nad_tcontseq_tcontseq_sync
 * @details The turning point function counts more than two instants in a
 * segment if @p many is true and writes their values if @p values is true;
 * each caller passes literal flags, for which the walk is compiled apart
 */
static pg_attribute_always_inline double
nad_tcontseq_tcontseq_sync_walk(const TSequence *seq1, const TSequence *seq2,
  const Span *inter, LiftedFunctionInfo *lfinfo, tpfunc_temp turnpt,
  seglb_func seglb, double curmin, TimestampTz *tmin,
  bool many, bool values)
{
  MeosType temptype = seq1->temptype;
  TInstant *inst1 = (TInstant *) TSEQUENCE_INST_N(seq1, 0);
  TInstant *inst2 = (TInstant *) TSEQUENCE_INST_N(seq2, 0);
  const TInstant *prev1 = NULL, *prev2 = NULL; /* make compiler quiet */
  TimestampTz lower = DatumGetTimestampTz(inter->lower);
  TimestampTz upper = DatumGetTimestampTz(inter->upper);
  int i = 0, j = 0, ninsts = 0, nfree = 0;
  if (inst1->t < lower)
  {
    i = tcontseq_find_timestamptz(seq1, inter->lower) + 1;
    inst1 = (TInstant *) TSEQUENCE_INST_N(seq1, i);
  }
  else if (inst2->t < lower)
  {
    j = tcontseq_find_timestamptz(seq2, inter->lower) + 1;
    inst2 = (TInstant *) TSEQUENCE_INST_N(seq2, j);
  }
  /* Synchronized instants that must be freed at the end (they may still be
   * referenced as the previous instant in the next iteration) */
  int count = seq1->count - i + seq2->count - j;
  TInstant **tofree = palloc(sizeof(TInstant *) * count);
  TimestampTz tpbuf[TPFN_STACK_CAP];
  /* Capacity of the array a turning point function writes */
  int cap = many ? TPFN_STACK_CAP : 2;
  Datum valbuf[TPFN_STACK_CAP];
  Datum *valstack = values ? valbuf : NULL;
  while (i < seq1->count && j < seq2->count &&
    (inst1->t <= upper || inst2->t <= upper))
  {
    /* Synchronize the two start instants */
    int cmp = timestamptz_cmp_internal(inst1->t, inst2->t);
    if (cmp == 0)
    {
      i++; j++;
    }
    else if (cmp < 0)
    {
      /* Interpolate seq2 at inst1->t on its current segment, known from the
       * merge position [j-1, j], avoiding a per-instant binary search */
      i++;
      inst2 = tsegment_at_timestamptz(TSEQUENCE_INST_N(seq2, j - 1), inst2,
        LINEAR, inst1->t);
      tofree[nfree++] = inst2;
    }
    else
    {
      /* Interpolate seq1 at inst2->t on its current segment [i-1, i] */
      j++;
      inst1 = tsegment_at_timestamptz(TSEQUENCE_INST_N(seq1, i - 1), inst1,
        LINEAR, inst2->t);
      tofree[nfree++] = inst1;
    }
    /* A cheap segment lower bound gates the whole segment: when it already
     * exceeds the running minimum, neither the interior turning point(s) nor
     * the segment endpoint can beat it, so both evaluations are skipped. Sound
     * because the bound never exceeds the true distance minimum over the
     * segment. A NULL bound (no cheap sound bound, e.g. a geodetic metric)
     * always evaluates */
    double lb = (ninsts > 0 && seglb) ?
      seglb(tinstant_value_p(prev1), tinstant_value_p(inst1),
        tinstant_value_p(prev2), tinstant_value_p(inst2)) : -DBL_MAX;
    /* If not the first instant, evaluate the distance at the potential
     * turning point(s) interior to the segment */
    if (ninsts > 0 && lb < curmin)
    {
      Datum start1 = tinstant_value_p(prev1);
      Datum end1 = tinstant_value_p(inst1);
      Datum start2 = tinstant_value_p(prev2);
      Datum end2 = tinstant_value_p(inst2);
      TimestampTz *tps = tpbuf;
      /* A distance the turning point function writes is taken in place of
       * the one at the instant, as #tfunc_tcontseq_tcontseq_single takes it */
      Datum *vals = valstack;
      int ntps = turnpt(start1, end1, start2, end2, (Datum) 0, prev1->t,
        inst1->t, tps, vals, cap);
      assert(many || ntps <= 2);
      if (many && unlikely(ntps > TPFN_STACK_CAP))
      {
        tps = palloc(sizeof(TimestampTz) * ntps);
        if (vals)
          vals = palloc(sizeof(Datum) * ntps);
        turnpt(start1, end1, start2, end2, (Datum) 0, prev1->t, inst1->t, tps,
          vals, ntps);
      }
      if (ntps == 1)
      {
        /* One turning point, the case of every function of this arity */
        double d;
        if (vals)
          d = DatumGetFloat8(valbuf[0]);
        else
        {
          Datum v1 = tsegment_value_at_timestamptz(start1, end1, temptype,
            prev1->t, inst1->t, tpbuf[0]);
          Datum v2 = tsegment_value_at_timestamptz(start2, end2, temptype,
            prev1->t, inst1->t, tpbuf[0]);
          d = DatumGetFloat8(tfunc_base_base(v1, v2, lfinfo));
          pfree(DatumGetPointer(v1)); pfree(DatumGetPointer(v2));
        }
        if (d < curmin) { curmin = d; *tmin = tpbuf[0]; }
      }
      else if (ntps > 1)
      {
        for (int k = 0; k < ntps; k++)
        {
          double d;
          if (vals)
            d = DatumGetFloat8(vals[k]);
          else
          {
            Datum v1 = tsegment_value_at_timestamptz(start1, end1, temptype,
              prev1->t, inst1->t, tps[k]);
            Datum v2 = tsegment_value_at_timestamptz(start2, end2, temptype,
              prev1->t, inst1->t, tps[k]);
            d = DatumGetFloat8(tfunc_base_base(v1, v2, lfinfo));
            pfree(DatumGetPointer(v1)); pfree(DatumGetPointer(v2));
          }
          if (d < curmin) { curmin = d; *tmin = tps[k]; }
        }
      }
      if (many && unlikely(ntps > TPFN_STACK_CAP))
      {
        pfree(tps);
        if (vals)
          pfree(vals);
      }
    }
    /* Evaluate the distance at the synchronized instant, unless the segment
     * leading to it cannot beat the running minimum */
    if (lb < curmin)
    {
      double d = DatumGetFloat8(tfunc_base_base(tinstant_value_p(inst1),
        tinstant_value_p(inst2), lfinfo));
      if (d < curmin) { curmin = d; *tmin = inst1->t; }
    }
    ninsts++;
    if (i == seq1->count || j == seq2->count)
      break;
    prev1 = inst1;
    prev2 = inst2;
    inst1 = (TInstant *) TSEQUENCE_INST_N(seq1, i);
    inst2 = (TInstant *) TSEQUENCE_INST_N(seq2, j);
  }
  pfree_array((void **) tofree, nfree);
  return curmin;
}

/**
 * @brief Return the minimum time-synchronous distance over the overlapping
 * period of two linear temporal point sequences, updating the running minimum
 * @param[in] seq1,seq2 Temporal sequences with linear interpolation
 * @param[in] inter Overlapping period of the two sequences
 * @param[in] lfinfo Base value distance function and its parameters, applied
 * through #tfunc_base_base
 * @param[in] turnpt Per-segment distance turning-point function
 * @param[in] seglb Per-segment distance lower-bound function
 * @param[in] curmin Current minimum distance, or infinity at the beginning
 * @param[in,out] tmin Timestamp achieving the running minimum
 * @pre Both sequences are linear and of equal type; @p inter is their overlap
 */
static double
nad_tcontseq_tcontseq_sync(const TSequence *seq1, const TSequence *seq2,
  const Span *inter, LiftedFunctionInfo *lfinfo, tpfunc_temp turnpt,
  seglb_func seglb, double curmin, TimestampTz *tmin)
{
  /* If the two sequences intersect at an instant, there is no segment to walk */
  if (inter->lower == inter->upper)
  {
    TimestampTz t = DatumGetTimestampTz(inter->lower);
    MeosType basetype = temptype_basetype(seq1->temptype);
    Datum value1, value2;
    tsequence_value_at_timestamptz(seq1, t, true, &value1);
    tsequence_value_at_timestamptz(seq2, t, true, &value2);
    double d = DatumGetFloat8(tfunc_base_base(value1, value2, lfinfo));
    DATUM_FREE(value1, basetype); DATUM_FREE(value2, basetype);
    if (d < curmin)
    {
      curmin = d;
      *tmin = t;
    }
    return curmin;
  }

  if (lfinfo->tpfn_many || lfinfo->tpfn_value)
    return nad_tcontseq_tcontseq_sync_walk(seq1, seq2, inter, lfinfo, turnpt,
      seglb, curmin, tmin, true, lfinfo->tpfn_value);
  return nad_tcontseq_tcontseq_sync_walk(seq1, seq2, inter, lfinfo, turnpt,
    seglb, curmin, tmin, false, false);
}

/**
 * @brief Return the minimum time-synchronous distance between two linear
 * temporal values and the timestamp achieving it
 * @param[in] temp1,temp2 Temporal values with linear interpolation and equal
 * subtype (both #TSEQUENCE or both #TSEQUENCESET)
 * @param[in] lfinfo Base value distance function and its parameters, as
 * #nad_tcontseq_tcontseq_sync applies them
 * @param[in] turnpt Per-segment distance turning-point function
 * @param[in] seglb Per-segment distance lower-bound function
 * @param[out] tmin Timestamp achieving the minimum (set only when the result
 * is not infinity)
 * @return The minimum distance, or infinity if the time frames do not
 * intersect
 * @pre The temporal values are validated, linear, and of the same subtype
 */
double
nad_tcont_tcont_sync(const Temporal *temp1, const Temporal *temp2,
  LiftedFunctionInfo *lfinfo, tpfunc_temp turnpt, seglb_func seglb,
  TimestampTz *tmin)
{
  /* Both TSEQUENCE */
  if (temp1->subtype == TSEQUENCE)
  {
    Span inter;
    if (! inter_span_span(&((TSequence *) temp1)->period,
        &((TSequence *) temp2)->period, &inter))
      return DBL_MAX;
    return nad_tcontseq_tcontseq_sync((TSequence *) temp1,
      (TSequence *) temp2, &inter, lfinfo, turnpt, seglb, DBL_MAX, tmin);
  }
  /* Both TSEQUENCESET: walk the overlapping component sequences */
  const TSequenceSet *ss1 = (const TSequenceSet *) temp1;
  const TSequenceSet *ss2 = (const TSequenceSet *) temp2;
  double result = DBL_MAX;
  int i = 0, j = 0;
  while (i < ss1->count && j < ss2->count)
  {
    const TSequence *seq1 = TSEQUENCESET_SEQ_N(ss1, i);
    const TSequence *seq2 = TSEQUENCESET_SEQ_N(ss2, j);
    Span inter;
    if (inter_span_span(&seq1->period, &seq2->period, &inter))
      result = nad_tcontseq_tcontseq_sync(seq1, seq2, &inter, lfinfo, turnpt,
        seglb, result, tmin);
    int cmp = timestamptz_cmp_internal(
      DatumGetTimestampTz(seq1->period.upper),
      DatumGetTimestampTz(seq2->period.upper));
    if (cmp == 0)
    {
      if (! seq1->period.upper_inc && seq2->period.upper_inc)
        cmp = -1;
      else if (seq1->period.upper_inc && ! seq2->period.upper_inc)
        cmp = 1;
    }
    if (cmp == 0)
    {
      i++; j++;
    }
    else if (cmp < 0)
      i++;
    else
      j++;
  }
  return result;
}

/**
 * @brief Return true if the time-synchronous nearest-approach running-minimum
 * fast path applies to two temporal values
 * @details Applies to linear temporal values of equal type and equal,
 * non-instant subtype; step interpolation, instants, mixed subtypes and mixed
 * types keep the #tdistance path. The caller additionally restricts the fast
 * path to the families whose per-segment distance has analytic turning points
 */
bool
nad_tcont_tcont_sync_applies(const Temporal *temp1, const Temporal *temp2)
{
  return
    temp1->temptype == temp2->temptype &&
    temp1->subtype != TINSTANT && temp1->subtype == temp2->subtype &&
    MEOS_FLAGS_LINEAR_INTERP(temp1->flags) &&
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
}

/*****************************************************************************
 * Nearest approach instant (NAI)
 *****************************************************************************/

/**
 * @brief Return the new current nearest approach instant between a temporal
 * point sequence with step interpolation and a geometry/geography
 * @details This is an iterator function.
 * @param[in] seq Temporal geo
 * @param[in] geo Geometry/geography
 * @param[in] earth Model of the earth and circle tree of a geography, NULL
 * for a geometry @nullable
 * @param[in] mindist Current minimum distance, it is set at DBL_MAX at the
 * begining but contains the minimum distance found in the previous
 * sequences of a temporal sequence set
 * @param[out] result Instant with the minimum distance, NULL when a geometry
 * cannot be read
 * @return Minimum distance
 * @errval -1.0
 */
static double
nai_tgeoseq_discstep_geo_iter(const TSequence *seq, const LWGEOM *geo,
  const DistEarth *earth, double mindist, const TInstant **result)
{
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    double dist;
    if (earth && ! earth->hasz && tpoint_type(seq->temptype))
    {
      const POINT2D *p = tpointinst_point2d(inst);
      dist = geog_edge_distance_fraction(p, p, earth, mindist, NULL);
    }
    else
    {
      const GSERIALIZED *gs = DatumGetGserializedP(tinstant_value_p(inst));
      LWGEOM *point = lwgeom_from_gserialized(gs);
      if (! point)
      {
        *result = NULL;
        return -1.0;
      }
      dist = lw_distance_fraction(point, geo, DIST_MIN, earth, NULL);
      lwgeom_free(point);
    }
    if (dist < mindist)
    {
      mindist = dist;
      *result = inst;
    }
  }
  return mindist;
}

/**
 * @brief Return the nearest approach instant between a temporal sequence
 * point with step interpolation and a geometry/geography
 * @param[in] seq Temporal geo
 * @param[in] geo Geometry/geography
 * @param[in] earth Model of the earth and circle tree of a geography, NULL
 * for a geometry @nullable
 */
static TInstant *
nai_tgeoseq_discstep_geo(const TSequence *seq, const LWGEOM *geo,
  const DistEarth *earth)
{
  const TInstant *inst = NULL; /* make compiler quiet */
  nai_tgeoseq_discstep_geo_iter(seq, geo, earth, DBL_MAX, &inst);
  if (! inst)
    return NULL;
  return tinstant_copy(inst);
}

/**
 * @brief Return the nearest approach instant between a temporal sequence set
 * point with step interpolation and a geometry/geography
 * @param[in] ss Temporal geo
 * @param[in] geo Geometry/geography
 * @param[in] earth Model of the earth and circle tree of a geography, NULL
 * for a geometry @nullable
 */
static TInstant *
nai_tgeoseqset_step_geo(const TSequenceSet *ss, const LWGEOM *geo,
  const DistEarth *earth)
{
  const TInstant *inst = NULL; /* make compiler quiet */
  double mindist = DBL_MAX;
  for (int i = 0; i < ss->count; i++)
  {
    mindist = nai_tgeoseq_discstep_geo_iter(TSEQUENCESET_SEQ_N(ss, i), geo,
      earth, mindist, &inst);
    if (mindist < 0.0)
      return NULL;
  }
  assert(inst);
  return tinstant_copy(inst);
}

/*****************************************************************************
 * Nearest approach instant between a temporal point with linear interpolation
 * and a geometry/geography
 *****************************************************************************/

/**
 * @brief Return the distance and the timestamp of the nearest approach instant
 * between a temporal point sequence and a geometry/geography
 * @details The temporal point sequence has linear interpolation.
 * @param[in] inst1,inst2 Temporal segment
 * @param[in] geo Geometry/geography
 * @param[in] earth Model of the earth and circle tree of a geography, NULL
 * for a geometry @nullable
 * @param[in] bound Running minimum of the distance, which a geography edge
 * that cannot be nearer returns without measuring on the spheroid
 * @param[out] t Timestamp
 */
static double
nai_tpointsegm_linear_geo1(const TInstant *inst1, const TInstant *inst2,
  const LWGEOM *geo, const DistEarth *earth, double bound, TimestampTz *t)
{
  Datum value1 = tinstant_value_p(inst1);
  Datum value2 = tinstant_value_p(inst2);
  double dist;
  double fraction;

  /* Geography: the edge as a leaf against the circle tree of the geography */
  if (earth && earth->hasz)
  {
    LWGEOM *line = (LWGEOM *) lwline_make(value1, value2);
    dist = geogz_distance_fraction(line, geo, earth, bound, &fraction);
    lwgeom_free(line);
  }
  else if (earth)
    dist = geog_edge_distance_fraction(DATUM_POINT2D_P(value1),
      DATUM_POINT2D_P(value2), earth, bound, &fraction);
  /* Constant segment */
  else if (datum_point_eq(value1, value2))
  {
    GSERIALIZED *gs = DatumGetGserializedP(value1);
    LWGEOM *point = lwgeom_from_gserialized(gs);
    if (! point)
      return -1.0;
    dist = lw_distance_fraction(point, geo, DIST_MIN, earth, NULL);
    lwgeom_free(point);
    *t = inst1->t;
    return dist;
  }
  /* The trajectory is a line */
  else
  {
    LWGEOM *line = (LWGEOM *) lwline_make(value1, value2);
    dist = lw_distance_fraction(line, geo, DIST_MIN, earth, &fraction);
    lwgeom_free(line);
  }

  if (fabsl(fraction) < MEOS_EPSILON)
    *t = inst1->t;
  else if (fabsl(fraction - 1.0) < MEOS_EPSILON)
    *t = inst2->t;
  else
  {
    double duration = (double) (inst2->t - inst1->t);
    *t = inst1->t + (TimestampTz) (duration * fraction);
  }
  return dist;
}

/**
 * @brief Return the distance and the timestamp of the nearest approach instant
 * between a temporal point sequence and a geometry/geography
 * @details The temporal point sequence has linear interpolation. This is an
 * iterator function.
 * @param[in] seq Temporal geo
 * @param[in] geo Geometry/geography
 * @param[in] earth Model of the earth and circle tree of a geography, NULL
 * for a geometry @nullable
 * @param[in] mindist Minimum distance found so far, or DBL_MAX at the beginning
 * @param[out] t Timestamp, DT_NOEND when a geometry cannot be read
 * @return Minimum distance
 * @errval -1.0
 */
static double
nai_tpointseq_linear_geo_iter(const TSequence *seq, const LWGEOM *geo,
  const DistEarth *earth, double mindist, TimestampTz *t)
{
  double dist;
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);

  if (seq->count == 1)
  {
    /* Instantaneous sequence */
    Datum value1 = tinstant_value_p(inst1);
    GSERIALIZED *gs = DatumGetGserializedP(value1);
    LWGEOM *point = lwgeom_from_gserialized(gs);
    if (! point)
    {
      *t = DT_NOEND;
      return -1.0;
    }
    dist = lw_distance_fraction(point, geo, DIST_MIN, earth, NULL);
    if (dist < mindist)
    {
      mindist = dist;
      *t = inst1->t;
    }
    lwgeom_free(point);
  }
  else
  {
    /* General case */
    TimestampTz t1;
    for (int i = 0; i < seq->count - 1; i++)
    {
      const TInstant *inst2 = TSEQUENCE_INST_N(seq, i + 1);
      dist = nai_tpointsegm_linear_geo1(inst1, inst2, geo, earth, mindist,
        &t1);
      if (dist < 0.0)
      {
        *t = DT_NOEND;
        return -1.0;
      }
      if (dist < mindist)
      {
        mindist = dist;
        *t = t1;
      }
      if (mindist == 0.0)
        break;
      inst1 = inst2;
    }
  }
  return mindist;
}

/**
 * @brief Return the nearest approach instant between a temporal sequence
 * point with linear interpolation and a geometry (iterator function)
 */
static TInstant *
nai_tpointseq_linear_geo(const TSequence *seq, const LWGEOM *geo,
  const DistEarth *earth)
{
  TimestampTz t;
  nai_tpointseq_linear_geo_iter(seq, geo, earth, DBL_MAX, &t);
  if (t == DT_NOEND)
    return NULL;
  /* The closest point may be at an exclusive bound */
  Datum value;
  if (! tsequence_value_at_timestamptz(seq, t, false, &value))
    return NULL;
  return tinstant_make_free(value, seq->temptype, t);
}

/**
 * @brief Return the nearest approach instant between a temporal sequence set
 * point with linear interpolation and a geometry
 */
static TInstant *
nai_tpointseqset_linear_geo(const TSequenceSet *ss, const LWGEOM *geo,
  const DistEarth *earth)
{
  TimestampTz t = 0; /* make compiler quiet */
  double mindist = DBL_MAX;
  const TSequence *minseq = NULL;
  for (int i = 0; i < ss->count; i++)
  {
    TimestampTz t1;
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    double dist = nai_tpointseq_linear_geo_iter(seq, geo, earth, mindist, &t1);
    if (dist < 0.0)
      return NULL;
    if (dist < mindist)
    {
      mindist = dist;
      t = t1;
      minseq = seq;
    }
    if (mindist == 0.0)
      break;
  }
  /* The closest point may be at an exclusive bound, where the next sequence
   * may start from another point */
  Datum value;
  if (! minseq || ! tsequence_value_at_timestamptz(minseq, t, false, &value))
    return NULL;
  return tinstant_make_free(value, ss->temptype, t);
}

/*****************************************************************************
 * Analytic distance between a temporal point and a geometry
 *
 * A planar 2D linear temporal point is a moving disc of radius 0, so its
 * nearest approach, shortest line and nearest approach instant against a
 * geometry are computed by the shared engine that backs the temporal circular
 * buffer distance, at radius 0. Geodetic, 3D, moving (multi)polygons and
 * geometries the engine cannot decompose fall back to the liblwgeom
 * trajectory path.
 *****************************************************************************/

/**
 * @brief Decompose a geometry into boundary edges and build the Morton bucket
 * hierarchy for the nearest-approach kernels
 * @return False when the geometry has no usable edges (curved beyond circular
 * arcs, or otherwise unsupported), so the caller falls back
 */
/** Most edges read in one bucket, in the order extracted (#dist_geom_build) */
#define DIST_BUCKET_FEW 8

bool
dist_geom_build(const GSERIALIZED *gs, DistGeom *g)
{
  /* A point is read in place (#geo_point_npoints): one degenerate edge in
   * one bucket, both held in the context */
  uint32_t npoints;
  if (geo_point_npoints(gs, &npoints) && npoints == 1)
  {
    const POINT2D *p = GSERIALIZED_POINT2D_P(gs);
    memset(g, 0, sizeof(DistGeom));
    edge_set_point(&g->one, p->x, p->y);
    g->onebk = (DistBucket) {0, 1, p->x, p->y, p->x, p->y};
    g->segs = &g->one;
    g->n = 1;
    g->xmin = g->xmax = p->x;
    g->ymin = g->ymax = p->y;
    g->bks = &g->onebk;
    g->nbk = 1;
    return true;
  }
  if (! dist_geom_decompose(gs, g))
    return false;
  /* A few edges are read in one bucket in the order extracted: the bucket
   * level prunes nothing there that the edge boxes do not (#dist_segm_nad),
   * and the sort would cost more than it saves */
  if (g->n <= DIST_BUCKET_FEW)
  {
    DistBucket *bk = palloc(sizeof(DistBucket));
    *bk = (DistBucket) {0, g->n, g->xmin, g->ymin, g->xmax, g->ymax};
    g->bks = bk;
    g->nbk = 1;
    return true;
  }
  int nbk = 0;
  Edge *sorted = palloc(sizeof(Edge) * g->n);
  int *sorted_face = g->face ? palloc(sizeof(int) * g->n) : NULL;
  g->bks = dist_geom_build_buckets(g->segs, g->face, g->n, g->xmin, g->ymin,
    g->xmax, g->ymax, sorted, sorted_face, &nbk);
  if (g->face)
  {
    pfree(g->face);
    g->face = sorted_face;
  }
  g->nbk = nbk;
  /* The kernels read the edges in the order of the buckets, which own the
   * records of the fields a plain segment does not hold from here */
  meos_array_destroy(g->edges);
  g->edges = NULL;
  g->segs = sorted;
  return true;
}

/**
 * @brief Read the region edges of a geometry decomposition as those of one
 * face, for surfaces no two of which share a point inside both: the parity of
 * the edges a ray crosses then tells the inside of all of them
 */
void
dist_geom_one_face(DistGeom *g)
{
  if (! g->face)
    return;
  pfree(g->face); pfree(g->state); pfree(g->touched);
  g->face = NULL;
  g->state = NULL;
  g->touched = NULL;
  g->nfaces = 0;
  return;
}

/**
 * @brief Free the segments and bucket hierarchy of a geometry decomposition
 */
void
dist_geom_free(DistGeom *g)
{
  /* A point holds its edge and its bucket in place */
  if (g->bks && g->bks != &g->onebk) pfree((void *) g->bks);
  if (g->edges)
    edge_array_destroy(g->edges);
  else if (g->segs && g->segs != &g->one)
  {
    edges_ext_free((Edge *) g->segs, (size_t) g->n);
    pfree((void *) g->segs);
  }
  if (g->face) pfree(g->face);
  if (g->state) pfree(g->state);
  if (g->touched) pfree(g->touched);
}

/*****************************************************************************/

/**
 * @brief Visit a unit of a temporal value read as discs (#DistUnit)
 * @return Whether the walk goes on
 */
typedef bool (*DistUnitVisit)(void *w, const DistUnit *u, const DistGeom *g);

/**
 * @brief Set in @p u the unit at rest of an instant read as a disc, its two
 * ends equal
 */
static pg_attribute_always_inline void
dist_unit_at_rest(const TInstant *inst, DistInstDisc disc, DistUnit *u)
{
  disc(inst, &u->cx1, &u->cy1, &u->r1);
  u->cx2 = u->cx1; u->cy2 = u->cy1; u->r2 = u->r1;
  u->t1 = u->t2 = inst->t;
}

/**
 * @brief Visit the units of a sequence read as discs: each instant at rest
 * where the sequence has one instant or is not linear, each segment otherwise
 * @return Whether the walk goes on
 */
static pg_attribute_always_inline bool
dist_tseq_units(const TSequence *seq, DistInstDisc disc, const DistGeom *g,
  DistUnitVisit visit, void *w)
{
  DistUnit u;
  bool go = true;
  /* The instants read in place, their offsets located once (#TPointSeqReader) */
  TPointSeqReader r;
  tpointseq_reader_init(&r, seq);
  if (seq->count == 1 || ! MEOS_FLAGS_LINEAR_INTERP(seq->flags))
  {
    for (int i = 0; i < seq->count && go; i++)
    {
      dist_unit_at_rest(tpointseq_reader_inst(&r, i), disc,
        &u);
      go = visit(w, &u, g);
    }
    return go;
  }
  dist_unit_at_rest(tpointseq_reader_inst(&r, 0), disc, &u);
  for (int i = 1; i < seq->count && go; i++)
  {
    const TInstant *inst = tpointseq_reader_inst(&r, i);
    disc(inst, &u.cx2, &u.cy2, &u.r2);
    u.t2 = inst->t;
    go = visit(w, &u, g);
    u.cx1 = u.cx2; u.cy1 = u.cy2; u.r1 = u.r2; u.t1 = u.t2;
  }
  return go;
}

/**
 * @brief Visit the units of a temporal value read as discs, in time order,
 * until the visit stops the walk (#dist_tseq_units)
 */
static pg_attribute_always_inline void
dist_temporal_units(const Temporal *temp, DistInstDisc disc,
  const DistGeom *g, DistUnitVisit visit, void *w)
{
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
  {
    DistUnit u;
    dist_unit_at_rest((const TInstant *) temp, disc, &u);
    visit(w, &u, g);
  }
  else if (temp->subtype == TSEQUENCE)
    dist_tseq_units((const TSequence *) temp, disc, g, visit, w);
  else
  {
    const TSequenceSet *ss = (const TSequenceSet *) temp;
    for (int i = 0; i < ss->count; i++)
      if (! dist_tseq_units(TSEQUENCESET_SEQ_N(ss, i), disc, g, visit, w))
        break;
  }
}

/**
 * @brief Return true where every instant of a temporal value read as discs
 * holds the same disc, its centre set in @p c and its radius in @p r
 * @details The tree has no test of a constant temporal value; this one walks
 * the instants and stops at the first that differs
 */
static bool
dist_temporal_at_rest(const Temporal *temp, DistInstDisc disc, double *c,
  double *r)
{
  if (temp->subtype == TINSTANT)
  {
    disc((const TInstant *) temp, &c[0], &c[1], r);
    return true;
  }
  const TSequenceSet *ss = (temp->subtype == TSEQUENCESET) ?
    (const TSequenceSet *) temp : NULL;
  int nseq = ss ? ss->count : 1;
  for (int i = 0; i < nseq; i++)
  {
    const TSequence *seq = ss ? TSEQUENCESET_SEQ_N(ss, i) :
      (const TSequence *) temp;
    for (int j = 0; j < seq->count; j++)
    {
      double x, y, rad;
      disc(TSEQUENCE_INST_N(seq, j), &x, &y, &rad);
      if (i == 0 && j == 0)
      {
        c[0] = x; c[1] = y; *r = rad;
      }
      else if (x != c[0] || y != c[1] || rad != *r)
        return false;
    }
  }
  return true;
}

/* The visit of #dist_temporal_nad: the running minimum, until it reaches 0 */
static pg_attribute_always_inline bool
dist_nad_visit(void *w, const DistUnit *u, const DistGeom *g)
{
  DistNadWalk *v = (DistNadWalk *) w;
  return dist_segm_nad(u, g, v->n, &v->c) > 0.0;
}

/**
 * @brief Read first, at rest, the instant of a temporal value nearest the
 * centre of the box of the geometry, which seeds the least of the walk of the
 * nearest approach so that its prunes hold from its first unit
 * @details An instant at rest is a point of the value, so its distance is
 * never below the nearest approach and the least of the walk stays its exact
 * value; the instant is chosen by its squared distance to the centre, which
 * reads no box, among one instant in the square root of their number, which
 * leaves a bound a few units from the least for the walk to settle
 */
static pg_attribute_always_inline void
dist_nad_seed(const Temporal *temp, DistInstDisc disc, const DistGeom *g,
  DistNadWalk *v)
{
  const double gx = 0.5 * (g->xmin + g->xmax), gy = 0.5 * (g->ymin + g->ymax);
  const TSequenceSet *ss = (temp->subtype == TSEQUENCESET) ?
    (const TSequenceSet *) temp : NULL;
  int nseq = ss ? ss->count : 1;
  const TSequence *nseqp = NULL;
  int nj = 0, nstep = 1;
  double nd2 = DBL_MAX;
  for (int i = 0; i < nseq; i++)
  {
    const TSequence *seq = ss ? TSEQUENCESET_SEQ_N(ss, i) :
      (const TSequence *) temp;
    TPointSeqReader r;
    tpointseq_reader_init(&r, seq);
    int step = (int) sqrt((double) seq->count);
    for (int j = 0; j < seq->count; j += step)
    {
      double x, y, rad;
      disc(tpointseq_reader_inst(&r, j), &x, &y, &rad);
      double d2 = (x - gx) * (x - gx) + (y - gy) * (y - gy);
      if (d2 < nd2)
      {
        nd2 = d2;
        nseqp = seq;
        nj = j;
        nstep = step;
      }
    }
  }
  if (! nseqp)
    return;
  /* The instants about the nearest sample, between its two neighbours */
  TPointSeqReader r;
  tpointseq_reader_init(&r, nseqp);
  const TInstant *nearest = tpointseq_reader_inst(&r, nj);
  int lo = nj - nstep + 1, hi = nj + nstep - 1;
  if (lo < 0) lo = 0;
  if (hi > nseqp->count - 1) hi = nseqp->count - 1;
  for (int j = lo; j <= hi; j++)
  {
    const TInstant *inst = tpointseq_reader_inst(&r, j);
    double x, y, rad;
    disc(inst, &x, &y, &rad);
    double d2 = (x - gx) * (x - gx) + (y - gy) * (y - gy);
    if (d2 < nd2)
    {
      nd2 = d2;
      nearest = inst;
    }
  }
  /* The instant seeds the walk with what it reads exactly, a distance the
   * value attains, and with the upper bound of what it holds as candidates,
   * which it does not pass on: the instant ends the units about it, which the
   * walk reads, and whose lower bounds stay below that upper bound */
  DistUnit u;
  dist_unit_at_rest(nearest, disc, &u);
  DistCands s;
  dist_nad_init(&s);
  DistNadWalk sv = {&s, DIST_THR_UNSET};
  dist_nad_visit(&sv, &u, g);
  if (s.best < v->n->best)
    v->n->best = s.best;
  v->n->minhi = ival_fmin(s.minhi, v->n->minhi);
  dist_cands_free(&s);
  dist_thr_set(&v->c, dist_cands_bound(v->n), u.r1);
  return;
}

/* The visit of #dist_temporal_nai: the running witness, until it meets */
static bool
dist_nai_visit(void *w, const DistUnit *u, const DistGeom *g)
{
  DistNai *n = (DistNai *) w;
  dist_segm_nai(u, g, n);
  return ! (n->set && n->d <= 0.0);
}

/* The visit of #dist_temporal_shortestline: the running line, until it
 * meets */
static bool
dist_shortline_visit(void *w, const DistUnit *u, const DistGeom *g)
{
  DistShortLine *l = (DistShortLine *) w;
  dist_segm_shortestline(u, g, l);
  return ! (l->set && l->d <= 0.0);
}

/**
 * @brief Scale a temporal value and a geometry by #GEO_FAR_SCALE where one of
 * them reaches #GEO_FAR_MAGNITUDE
 * @details A difference of two far coordinates can leave the doubles inside
 * the kernels (#geom_distance2d); such operands are read scaled by an exact
 * power of two, the temporal value by @p scale.
 * @return 0 where neither operand is far, 1 with the scaled operands in
 * @p t2 and @p g2, which the caller frees, and -1 where scaling raises an
 * error
 */
int
dist_temporal_far_scaled(const Temporal *temp, const GSERIALIZED *gs,
  DistTempScale scale, Temporal **t2, GSERIALIZED **g2)
{
  if (Max(tspatial_magnitude(temp), geo_magnitude(gs)) < GEO_FAR_MAGNITUDE)
    return 0;
  *t2 = scale(temp, GEO_FAR_SCALE);
  *g2 = *t2 ? geo_scale_pow2(gs, GEO_FAR_SCALE) : NULL;
  if (*g2)
    return 1;
  if (*t2)
    pfree(*t2);
  return -1;
}

/**
 * @brief Nearest approach distance between a temporal value read as discs and
 * a geometry; returns false when the geometry does not decompose and
 * @p undecomposed is NULL
 * @details Operands reaching #GEO_FAR_MAGNITUDE are read scaled by an exact
 * power of two, the temporal value by @p scale, since a difference of two of
 * their coordinates can leave the doubles inside the kernels
 * (#geom_distance2d). A geometry that does not decompose into edges is
 * answered by @p undecomposed where it is given, at the scale it is read at.
 * @note The distance is -1.0 where reading far coordinates raises an error
 */
static pg_attribute_always_inline bool
dist_temporal_nad_body(const Temporal *temp, const GSERIALIZED *gs,
  DistInstDisc disc, DistTempScale scale,
  double (*undecomposed)(const Temporal *, const GSERIALIZED *),
  double *result)
{
  Temporal *t2;
  GSERIALIZED *g2;
  int scaled = dist_temporal_far_scaled(temp, gs, scale, &t2, &g2);
  if (scaled < 0)
  {
    *result = -1.0;
    return true;
  }
  if (scaled > 0)
  {
    bool found = dist_temporal_nad(t2, g2, disc, scale, undecomposed,
      result);
    pfree(t2); pfree(g2);
    if (found && *result >= 0.0)
      *result /= GEO_FAR_SCALE;
    return found;
  }
  DistGeom g;
  if (! dist_geom_build(gs, &g))
  {
    if (! undecomposed)
      return false;
    *result = undecomposed(temp, gs);
    return true;
  }
  DistCands n;
  DistNadWalk v = {&n, DIST_THR_UNSET};
  dist_nad_init(&n);
  if (temp->subtype != TINSTANT)
    dist_nad_seed(temp, disc, &g, &v);
  dist_temporal_units(temp, disc, &g, &dist_nad_visit, &v);
  double best = dist_nad_exact(&n);
  dist_geom_free(&g);
  *result = best < 0.0 ? 0.0 : best;
  return true;
}

/**
 * @brief Nearest approach distance between a temporal value read as discs and
 * a geometry (#dist_temporal_nad_body)
 */
bool
dist_temporal_nad(const Temporal *temp, const GSERIALIZED *gs,
  DistInstDisc disc, DistTempScale scale,
  double (*undecomposed)(const Temporal *, const GSERIALIZED *),
  double *result)
{
  return dist_temporal_nad_body(temp, gs, disc, scale, undecomposed, result);
}

/**
 * @brief Nearest approach instant between a temporal value read as discs and
 * a geometry, read at the scale of #dist_temporal_nad; returns false when the
 * geometry does not decompose or no instant is found
 */
bool
dist_temporal_nai(const Temporal *temp, const GSERIALIZED *gs,
  DistInstDisc disc, DistTempScale scale, TimestampTz *result)
{
  Temporal *t2;
  GSERIALIZED *g2;
  int scaled = dist_temporal_far_scaled(temp, gs, scale, &t2, &g2);
  if (scaled < 0)
    return false;
  if (scaled > 0)
  {
    /* The instant does not depend on the scale */
    bool found = dist_temporal_nai(t2, g2, disc, scale, result);
    pfree(t2); pfree(g2);
    return found;
  }

  DistGeom g;
  if (! dist_geom_build(gs, &g))
    return false;
  DistNai w;
  w.d = DBL_MAX; w.t = 0; w.set = false;
  dist_temporal_units(temp, disc, &g, &dist_nai_visit, &w);
  dist_geom_free(&g);
  if (! w.set)
    return false;
  *result = w.t;
  return true;
}

/**
 * @brief Shortest line between a temporal value read as discs and a geometry,
 * read at the scale of #dist_temporal_nad; returns NULL when the geometry
 * does not decompose or no line is found
 * @details A value at rest reads the geometry in place (#dist_shortline_rest)
 */
GSERIALIZED *
dist_temporal_shortestline(const Temporal *temp, const GSERIALIZED *gs,
  DistInstDisc disc, DistTempScale scale)
{
  Temporal *t2;
  GSERIALIZED *g2;
  int scaled = dist_temporal_far_scaled(temp, gs, scale, &t2, &g2);
  if (scaled < 0)
    return NULL;
  if (scaled > 0)
  {
    GSERIALIZED *line = dist_temporal_shortestline(t2, g2, disc, scale);
    pfree(t2); pfree(g2);
    if (! line)
      return NULL;
    /* The ends of the line are points of the operands or of their discs,
     * constructed in doubles, so the scaling back is exact */
    GSERIALIZED *result = geo_scale_pow2(line, 1.0 / GEO_FAR_SCALE);
    pfree(line);
    return result;
  }

  double c[2] = {0.0, 0.0}, r = 0.0;
  if (dist_temporal_at_rest(temp, disc, c, &r))
  {
    GSERIALIZED *line = dist_shortline_rest(c, r, gs);
    if (line)
      return line;
  }

  DistGeom g;
  if (! dist_geom_build(gs, &g))
    return NULL;
  DistShortLine w;
  w.d = DBL_MAX; w.set = false; w.rest = false;
  w.px = w.py = w.qx = w.qy = 0.0;
  dist_temporal_units(temp, disc, &g, &dist_shortline_visit, &w);
  dist_shortline_exact(&w);
  dist_geom_free(&g);
  if (! w.set)
    return NULL;
  int32_t srid = gserialized_get_srid(gs);
  POINTARRAY *pa = ptarray_construct(0, 0, 2);
  POINT4D p4;
  p4.z = 0.0; p4.m = 0.0;
  p4.x = w.px; p4.y = w.py;
  ptarray_set_point4d(pa, 0, &p4);
  p4.x = w.qx; p4.y = w.qy;
  ptarray_set_point4d(pa, 1, &p4);
  LWLINE *ln = lwline_construct(srid, NULL, pa);
  GSERIALIZED *line = geo_serialize(lwline_as_lwgeom(ln));
  lwline_free(ln);
  return line;
}

/**
 * @brief Read an instant of a temporal point as a disc of radius 0
 * (#tpointinst_point2d)
 */
static void
tpointinst_disc(const TInstant *inst, double *x, double *y, double *r)
{
  const POINT2D *p = tpointinst_point2d(inst);
  *x = p->x; *y = p->y; *r = 0.0;
}

/**
 * @brief Nearest approach distance between a planar temporal point
 * and a geometry; returns false when the geometry does not decompose
 * (#dist_temporal_nad)
 * @note The distance is -1.0 where reading far coordinates raises an error
 */
static bool
nad_tpoint_geo_analytic(const Temporal *temp, const GSERIALIZED *gs,
  double *result)
{
  /* Ensure the validity of the arguments */
  assert(temp); assert(gs); assert(result);
  assert(tpoint_type(temp->temptype));
  return dist_temporal_nad_body(temp, gs, &tpointinst_disc, &tgeo_scale_pow2,
    NULL, result);
}

/*****************************************************************************/

/**
 * @brief Shortest line between a planar temporal point and a
 * geometry; returns NULL when the geometry does not decompose
 */
static GSERIALIZED *
shortestline_tpoint_geo_analytic(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  assert(temp); assert(gs); assert(tpoint_type(temp->temptype));
  return dist_temporal_shortestline(temp, gs, &tpointinst_disc,
    &tgeo_scale_pow2);
}

/*****************************************************************************/

/**
 * @brief Nearest approach instant between a planar temporal point
 * and a geometry; returns false when the geometry does not decompose
 */
static bool
nai_tpoint_geo_analytic(const Temporal *temp, const GSERIALIZED *gs,
  TimestampTz *result)
{
  /* Ensure the validity of the arguments */
  assert(temp); assert(gs); assert(result);
  assert(tpoint_type(temp->temptype));
  return dist_temporal_nai(temp, gs, &tpointinst_disc, &tgeo_scale_pow2,
    result);
}

/*****************************************************************************/

/**
 * @brief Return the value of a temporal value on a side of a timestamp
 * @details Two sequences of a sequence set may meet at a timestamp, the first
 * one ending there and the second one starting there. The value the first one
 * reaches is on the side before the timestamp and the one the second one
 * starts from is on the side after it, while the value at the timestamp is the
 * one of the sequence whose bound is inclusive, if any
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] side Side of the timestamp
 * @param[out] result Value, which the caller frees
 * @return False when the temporal value is not defined on the side
 */
bool
temporal_value_at_side(const Temporal *temp, TimestampTz t, TimeSide side,
  Datum *result)
{
  assert(temp); assert(result);
  if (side == SIDE_AT)
    return temporal_value_at_timestamptz(temp, t, true, result);
  if (temp->subtype == TINSTANT || MEOS_FLAGS_DISCRETE_INTERP(temp->flags))
    return false;

  int count = (temp->subtype == TSEQUENCE) ? 1 : ((TSequenceSet *) temp)->count;
  for (int i = 0; i < count; i++)
  {
    const TSequence *seq = (temp->subtype == TSEQUENCE) ? (TSequence *) temp :
      TSEQUENCESET_SEQ_N((TSequenceSet *) temp, i);
    TimestampTz lower = DatumGetTimestampTz(seq->period.lower);
    TimestampTz upper = DatumGetTimestampTz(seq->period.upper);
    if (side == SIDE_AFTER && lower <= t && t < upper)
      return tsequence_value_at_timestamptz(seq, t, false, result);
    if (side == SIDE_BEFORE && lower < t && t <= upper)
    {
      if (MEOS_FLAGS_LINEAR_INTERP(seq->flags))
        return tsequence_value_at_timestamptz(seq, t, false, result);
      /* A step value holds the one of the last instant before the timestamp */
      int n = seq->count - 1;
      while (TSEQUENCE_INST_N(seq, n)->t >= t)
        n--;
      *result = tinstant_value(TSEQUENCE_INST_N(seq, n));
      return true;
    }
  }
  return false;
}

/**
 * @brief Return the side of its timestamp on which an instant found in a
 * temporal value is read
 * @param[in] temp Temporal value
 * @param[in] inst Instant whose value the temporal value takes, or reaches at
 * an exclusive bound, at the timestamp of the instant
 */
TimeSide
temporal_inst_side(const Temporal *temp, const TInstant *inst)
{
  assert(temp); assert(inst); assert(temp->temptype == inst->temptype);
  MeosType basetype = temptype_basetype(temp->temptype);
  for (TimeSide side = SIDE_AT; side < SIDE_AFTER; side++)
  {
    Datum value;
    if (! temporal_value_at_side(temp, inst->t, side, &value))
      continue;
    bool same = datum_eq(value, tinstant_value_p(inst), basetype);
    DATUM_FREE(value, basetype);
    if (same)
      return side;
  }
  return SIDE_AFTER;
}

/**
 * @brief Return the values of two temporal values at the timestamp of their
 * nearest approach, read on the side of the timestamp where they are nearest
 * @param[in] temp1,temp2 Temporal values
 * @param[in] t Timestamp
 * @param[in] lfinfo Information about the distance function
 * @param[out] value1,value2 Values, which the caller frees
 * @return False when the two values share no side of the timestamp
 */
bool
nai_values(const Temporal *temp1, const Temporal *temp2, TimestampTz t,
  LiftedFunctionInfo *lfinfo, Datum *value1, Datum *value2)
{
  MeosType basetype1 = temptype_basetype(temp1->temptype);
  MeosType basetype2 = temptype_basetype(temp2->temptype);
  bool found = false;
  double mindist = DBL_MAX;
  for (TimeSide side = SIDE_AT; side <= SIDE_AFTER; side++)
  {
    Datum v1, v2;
    if (! temporal_value_at_side(temp1, t, side, &v1))
      continue;
    if (! temporal_value_at_side(temp2, t, side, &v2))
    {
      DATUM_FREE(v1, basetype1);
      continue;
    }
    double dist = DatumGetFloat8(tfunc_base_base(v1, v2, lfinfo));
    if (found && dist >= mindist)
    {
      DATUM_FREE(v1, basetype1); DATUM_FREE(v2, basetype2);
      continue;
    }
    if (found)
    {
      DATUM_FREE(*value1, basetype1); DATUM_FREE(*value2, basetype2);
    }
    *value1 = v1; *value2 = v2;
    mindist = dist;
    found = true;
  }
  return found;
}

/**
 * @brief Return the instant of a temporal geo with a value it takes; the
 * instant of a temporal rigid geometry carries its reference geometry
 * @param[in] temp Temporal geo or temporal rigid geometry
 * @param[in] value Value, which the function frees
 * @param[in] t Timestamp
 */
TInstant *
nai_inst_make(const Temporal *temp, Datum value, TimestampTz t)
{
#if RGEO
  if (temp->temptype == T_TRGEOMETRY)
  {
    TInstant *result = trgeometryinst_make(trgeometry_geom_p(temp),
      DatumGetPoseP(value), t);
    pfree(DatumGetPointer(value));
    return result;
  }
#endif /* RGEO */
  return tinstant_make_free(value, temp->temptype, t);
}

/**
 * @brief Return the instant of a temporal geo at the timestamp of its nearest
 * approach to a geometry, read on the side of the timestamp where it is nearest
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] t Timestamp
 * @param[in] func Distance between a value and the geometry
 * @return NULL where the value is not defined on any side of the timestamp
 */
TInstant *
nai_value_geo(const Temporal *temp, const GSERIALIZED *gs, TimestampTz t,
  datum_func2 func)
{
  MeosType basetype = temptype_basetype(temp->temptype);
  bool found = false;
  double mindist = DBL_MAX;
  Datum result = (Datum) 0;
  for (TimeSide side = SIDE_AT; side <= SIDE_AFTER; side++)
  {
    Datum value;
    if (! temporal_value_at_side(temp, t, side, &value))
      continue;
    /* The distance tells apart the values of two sequences that meet */
    if (found && datum_eq(value, result, basetype))
    {
      DATUM_FREE(value, basetype);
      continue;
    }
    if (found && mindist == DBL_MAX)
      mindist = DatumGetFloat8(func(result, PointerGetDatum(gs)));
    double dist = found ?
      DatumGetFloat8(func(value, PointerGetDatum(gs))) : DBL_MAX;
    if (found && dist >= mindist)
    {
      DATUM_FREE(value, basetype);
      continue;
    }
    if (found)
      DATUM_FREE(result, basetype);
    result = value;
    mindist = dist;
    found = true;
  }
  return found ? nai_inst_make(temp, result, t) : NULL;
}

/**
 * @brief Return the instant of a temporal geo where another temporal value of
 * the same time, as its position or its distance, takes the value of an instant
 * @param[in] temp Temporal geo or temporal rigid geometry
 * @param[in] other Temporal value the instant is found in
 * @param[in] inst Instant found
 * @return NULL where the value is not defined on the side of the instant
 */
TInstant *
nai_value_at(const Temporal *temp, const Temporal *other, const TInstant *inst)
{
  Datum value;
  if (! temporal_value_at_side(temp, inst->t, temporal_inst_side(other, inst),
      &value))
    return NULL;
  return nai_inst_make(temp, value, inst->t);
}

/**
 * @brief Return the instant of a temporal geo where another temporal value of
 * the same time takes the value of an instant, as #nai_value_at does, freeing
 * the instant
 * @param[in] temp Temporal geo or temporal rigid geometry
 * @param[in] other Temporal value the instant is found in
 * @param[in] inst Instant found, which the function frees, or NULL
 */
TInstant *
nai_value_of(const Temporal *temp, const Temporal *other, TInstant *inst)
{
  if (! inst)
    return NULL;
  TInstant *result = nai_value_at(temp, other, inst);
  pfree(inst);
  return result;
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the nearest approach instant between a temporal geo and
 * a geometry/geography
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry/geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #tdistance_tgeo_geo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #NAI_tgeo_geo() #NAI_geo_tgeo()
 */
TInstant *
nai_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)) ||
      ! ensure_same_geodetic_tspatial_geo(temp, gs) ||
      gserialized_is_empty(gs))
    return NULL;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *temp1;
  const GSERIALIZED *gs1;
  void *flat = tgeo_geo_common_dims(temp, gs, &temp1, &gs1);
  if (! temp1 || ! gs1)
    return NULL;
  if (flat)
  {
    TInstant *result = nai_tgeo_geo(temp1, gs1, spheroid);
    if (result && temp1 != temp)
      result = nai_value_of(temp, temp1, result);
    pfree(flat);
    return result;
  }

  /* Planar 2D temporal point: the analytic engine at radius 0 */
  if (tpoint_type(temp->temptype) && ! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! MEOS_FLAGS_GET_Z(temp->flags))
  {
    TimestampTz t;
    if (nai_tpoint_geo_analytic(temp, gs, &t))
      return nai_value_geo(temp, gs, t, &datum_geom_distance2d);
  }

  /* A temporal geography locates the closest points of each segment on the
   * sphere and compares their distances on the model of the earth, as
   * #lwgeom_distance_spheroid measures a geography distance, with the circle
   * tree of the geography built once for every segment */
  LWGEOM *geo = lwgeom_from_gserialized(gs);
  if (! geo)
    return NULL;
  DistEarth earth;
  const DistEarth *sp = NULL;
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
  {
    geog_measure_spheroid(gserialized_get_srid(gs), spheroid, &earth.s);
    earth.tree = lwgeom_calculate_circ_tree(geo);
    earth.hasz = MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(geo->flags) &&
      lwgeom_dimension(geo) <= 1;
    sp = &earth;
  }

  TInstant *result;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      result = tinstant_copy((TInstant *) temp);
      break;
    case TSEQUENCE:
      result = MEOS_FLAGS_LINEAR_INTERP(temp->flags) ?
        nai_tpointseq_linear_geo((TSequence *) temp, geo, sp) :
        nai_tgeoseq_discstep_geo((TSequence *) temp, geo, sp);
      break;
    default: /* TSEQUENCESET */
      result = MEOS_FLAGS_LINEAR_INTERP(temp->flags) ?
        nai_tpointseqset_linear_geo((TSequenceSet *) temp, geo, sp) :
        nai_tgeoseqset_step_geo((TSequenceSet *) temp, geo, sp);
  }
  if (sp)
    circ_tree_free(earth.tree);
  lwgeom_free(geo);
  return result;
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the nearest approach instant between two temporal geos
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #tdistance_tgeo_tgeo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #NAI_tgeo_tgeo()
 */
TInstant *
nai_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp1, NULL); VALIDATE_TGEO(temp2, NULL);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
      ! ensure_same_geodetic(temp1->flags, temp2->flags))
    return NULL;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t1, *t2;
  Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
  if (! t1 || ! t2)
    return NULL;
  if (flat)
  {
    TInstant *result = nai_tgeo_tgeo(t1, t2, spheroid);
    if (result && t1 != temp1)
      result = nai_value_of(temp1, t1, result);
    pfree(flat);
    return result;
  }

  /* Fast path: linear temporal points via the time-synchronous running
   * minimum, avoiding the temporal distance materialization */
  if (tpoint_type(temp1->temptype) &&
      nad_tcont_tcont_sync_applies(temp1, temp2))
  {
    TimestampTz t;
    seglb_func lb = MEOS_FLAGS_GET_GEODETIC(temp1->flags) ? NULL :
      &tpointseg_distance_lb;
    LiftedFunctionInfo lfinfo;
    memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
    pt_distance_lfinfo(temp1->flags, spheroid, &lfinfo);
    if (nad_tcont_tcont_sync(temp1, temp2, &lfinfo,
      &tpointsegm_distance_turnpt, lb, &t) != DBL_MAX)
    {
      /* The closest points may be at an exclusive bound */
      Datum value1, value2;
      if (! nai_values(temp1, temp2, t, &lfinfo, &value1, &value2))
        return NULL;
      pfree(DatumGetPointer(value2));
      return nai_inst_make(temp1, value1, t);
    }
    /* Infinity sentinel (empty overlap): defer below */
  }

  /* Compute the temporal distance, it may be NULL if the points do not
   * intersect on time */
  Temporal *dist = tdistance_tgeo_tgeo(temp1, temp2, spheroid);
  if (dist == NULL)
    return NULL;

  /* The closest point may be at an exclusive bound */
  TInstant *result = nai_value_at(temp1, dist, temporal_min_inst_p(dist));
  pfree(dist);
  return result;
}

/*****************************************************************************
 * Nearest approach distance (NAD)
 *****************************************************************************/

/**
 * @ingroup meos_geo_dist
 * @brief Return the nearest approach distance between a temporal geo
 * and a geometry/geography
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry/geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #tdistance_tgeo_geo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #NAD_tgeo_geo() #NAD_geo_tgeo()
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, -1.0); VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)) ||
      ! ensure_same_geodetic_tspatial_geo(temp, gs))
    return -1.0;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t;
  const GSERIALIZED *g;
  void *flat = tgeo_geo_common_dims(temp, gs, &t, &g);
  if (! t || ! g)
    return -1.0;
  if (flat)
  {
    double result = nad_tgeo_geo(t, g, spheroid);
    pfree(flat);
    return result;
  }
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs))
    return -1.0;

  /* Planar 2D temporal point: the analytic engine at radius 0,
   * avoiding the trajectory materialisation */
  if (tpoint_type(temp->temptype) && ! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! MEOS_FLAGS_GET_Z(temp->flags))
  {
    double result;
    if (nad_tpoint_geo_analytic(temp, gs, &result))
    {
      /* A distance of finite operands can exceed the largest double
       * (#ensure_finite_result) */
      if (! ensure_finite_result(result))
        return -1.0;
      return result;
    }
  }

  GSERIALIZED *traj = tpoint_type(temp->temptype) ?
    tpoint_trajectory(temp, UNARY_UNION_NO) :
    tgeo_traversed_area(temp, UNARY_UNION_NO);
  double result = DatumGetFloat8(datum_geo_distance(PointerGetDatum(traj),
    PointerGetDatum(gs), temp->flags, spheroid));
  pfree(traj);
  return result;
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the nearest approach distance between a spatiotemporal box
 * and a geometry/geography
 * @param[in] bbox Spatiotemporal box/geography
 * @param[in] gs Geometry
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geodetic boxes only, as #stbox_area reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #NAD_stbox_geo() #NAD_geo_stbox()
 * @note An empty geometry has no point to measure from, so the operands have
 * no distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_stbox_geo(const STBox *bbox, const GSERIALIZED *gs, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, -1.0); VALIDATE_NOT_NULL(gs, -1.0);
  if (! ensure_valid_stbox_geo(bbox, gs))
    return -1.0;
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs))
    return -1.0;
  /* Operands of different dimensions read the dimensions both have */
  if (MEOS_FLAGS_GET_Z(bbox->flags) != (bool) FLAGS_GET_Z(gs->gflags))
  {
    if (FLAGS_GET_Z(gs->gflags))
    {
      GSERIALIZED *flat = geo_force2d_intl(gs);
      if (! flat)
        return -1.0;
      double result = nad_stbox_geo(bbox, flat, spheroid);
      pfree(flat);
      return result;
    }
    STBox flat = *bbox;
    MEOS_FLAGS_SET_Z(flat.flags, false);
    return nad_stbox_geo(&flat, gs, spheroid);
  }

  Datum geo = PointerGetDatum(stbox_geo(bbox));
  double result = DatumGetFloat8(datum_geo_distance(geo, PointerGetDatum(gs),
    bbox->flags, spheroid));
  pfree(DatumGetPointer(geo));
  return result;
}

static double stbox_spatial_dist(const STBox *box1, const STBox *box2,
  bool spheroid);

/**
 * @ingroup meos_internal_geo_dist
 * @brief Return the nearest approach distance between two spatiotemporal
 * boxes
 * @param[in] box1,box2 Spatiotemporal boxes
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geodetic boxes only, as #stbox_area reads it
 * @return If the time frames do not intersect return infinity
 * @pre The boxes are comparable and both carry a spatial extent
 */
double
stbox_nad(const STBox *box1, const STBox *box2, bool spheroid)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));
  /* Operands of different dimensions read the dimensions both have */
  if (MEOS_FLAGS_GET_Z(box1->flags) != MEOS_FLAGS_GET_Z(box2->flags))
  {
    STBox flat1 = *box1, flat2 = *box2;
    MEOS_FLAGS_SET_Z(flat1.flags, false);
    MEOS_FLAGS_SET_Z(flat2.flags, false);
    return stbox_nad(&flat1, &flat2, spheroid);
  }

  /* If the boxes do not intersect in the time dimension return infinity */
  bool hast = MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags);
  if (hast && ! overlaps_span_span(&box1->period, &box2->period))
      return DBL_MAX;

  /* The nearest approach distance is the spatial-only distance between the
   * boxes (time already tested above) */
  return stbox_spatial_dist(box1, box2, spheroid);
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the nearest approach distance between two spatiotemporal
 * boxes
 * @param[in] box1,box2 Spatiotemporal boxes
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geodetic boxes only, as #stbox_nad reads it
 * @note Operands of different dimensions read the dimensions both have
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 * @csqlfn #NAD_stbox_stbox()
 */
double
nad_stbox_stbox(const STBox *box1, const STBox *box2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags))
    return -1.0;
  /* Boxes whose time frames do not intersect have no nearest approach, which
   * #stbox_nad answers with DBL_MAX, the key the index orders them last by */
  if (MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags) &&
      ! overlaps_span_span(&box1->period, &box2->period))
    return -1.0;
  return stbox_nad(box1, box2, spheroid);
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the nearest approach distance between a temporal geo
 * and a spatiotemporal box
 * @param[in] temp Temporal geo
 * @param[in] bbox Spatiotemporal box
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #nad_tgeo_geo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 * @csqlfn #NAD_tgeo_stbox() #NAD_stbox_tgeo()
 */
double
nad_tgeo_stbox(const Temporal *temp, const STBox *bbox, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, -1.0);  VALIDATE_NOT_NULL(bbox, -1.0);
  if (! ensure_valid_tgeo_stbox(temp, bbox))
    return -1.0;

  /* Operands of different dimensions read the dimensions both have */
  if (MEOS_FLAGS_GET_Z(temp->flags) != MEOS_FLAGS_GET_Z(bbox->flags))
  {
    if (MEOS_FLAGS_GET_Z(temp->flags))
    {
      Temporal *flat = tgeo_force2d_intl(temp);
      double result = nad_tgeo_stbox(flat, bbox, spheroid);
      pfree(flat);
      return result;
    }
    STBox flat = *bbox;
    MEOS_FLAGS_SET_Z(flat.flags, false);
    return nad_tgeo_stbox(temp, &flat, spheroid);
  }

  /* Project the temporal geo to the timespan of the box */
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);
  Span p, inter;
  Temporal *temp1 = (Temporal *) temp;
  if (hast)
  {
    temporal_set_tstzspan(temp, &p);
    if (! inter_span_span(&p, &bbox->period, &inter))
      return -1.0;
    temp1 = temporal_restrict_tstzspan(temp, &inter, REST_AT);
    /* The two spans meet while no value of the temporal geo lies inside the
     * intersection, which a discrete or a step value can do */
    if (! temp1)
      return -1.0;
  }

  /* Convert the stbox to a geometry */
  Datum geo = PointerGetDatum(stbox_geo(bbox));
  /* Compute the result */
  Datum traj = tpoint_type(temp1->temptype) ?
    PointerGetDatum(tpoint_trajectory(temp1, UNARY_UNION_NO)) :
    PointerGetDatum(tgeo_traversed_area(temp1, UNARY_UNION_NO));
  double result = DatumGetFloat8(datum_geo_distance(traj, geo, bbox->flags,
    spheroid));

  pfree(DatumGetPointer(traj));
  pfree(DatumGetPointer(geo));
  if (hast)
    pfree(temp1);
  return result;
}

/**
 * @brief Return true if the nearest approach and the ever and always dwithin
 * of two temporal values are answered over continuous time by
 * #point_motion_nad_exact and #point_motion_dwithin_exact: temporal geometry
 * points with linear interpolation, both in 2D or both in 3D
 */
bool
tpoint_motion_exact_applies(const Temporal *temp1, const Temporal *temp2)
{
  return temp1->temptype == T_TGEOMPOINT && temp2->temptype == T_TGEOMPOINT &&
    MEOS_FLAGS_LINEAR_INTERP(temp1->flags) &&
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags) &&
    MEOS_FLAGS_GET_Z(temp1->flags) == MEOS_FLAGS_GET_Z(temp2->flags);
}

/**
 * @brief Set the segment of a temporal point sequence that starts at its
 * instant @p k: its two points and their timestamps, a sequence of one
 * instant read as a point at rest over one microsecond, and return the number
 * of coordinates of its points
 */
static int
tpoint_motion_segment(const TSequence *seq, int k, double *p0, double *p1,
  int64 *s0, int64 *s1)
{
  const TInstant *i0 = TSEQUENCE_INST_N(seq, k);
  int ndims = MEOS_FLAGS_GET_Z(seq->flags) ? 3 : 2;
  point_coords_get(PointerGetDatum(&i0->value), ndims, p0);
  *s0 = i0->t;
  if (k + 1 < seq->count)
  {
    const TInstant *i1 = TSEQUENCE_INST_N(seq, k + 1);
    point_coords_get(PointerGetDatum(&i1->value), ndims, p1);
    *s1 = i1->t;
  }
  else
  {
    point_coords_get(PointerGetDatum(&i0->value), ndims, p1);
    *s1 = *s0 + 1;
  }
  return ndims;
}

/**
 * @brief Walk the time two temporal values share over the merged instants of
 * their sequences, applying a function to each interval between two
 * consecutive merged instants until the function stops the walk
 * @details Every pair of overlapping sequences is walked, and each interval
 * lies within one segment of each operand: the function receives the two
 * sequences, the instant starting the segment of each, and the bounds of the
 * interval, so it reads the two segments as they are and no position between
 * the instants of an operand is formed. Unlike #nad_tcont_tcont_sync, which
 * interpolates each operand at the instants of the other, the walk builds no
 * instant. A sequence of one instant is its instant 0
 * @param[in] temp1,temp2 Temporal values with continuous interpolation
 * @param[in] func Function applied to each interval
 * @param[in,out] state State of the function
 * @param[out] shared True where the operands share some time
 * @return True if the function stops the walk
 */
bool
tcont_tcont_merge_walk(const Temporal *temp1, const Temporal *temp2,
  mergewalk_func func, void *state, bool *shared)
{
  int n1, n2;
  const TSequence **seqs1 = temporal_sequences_p(temp1, &n1);
  const TSequence **seqs2 = temporal_sequences_p(temp2, &n2);
  *shared = false;
  for (int i = 0; i < n1; i++)
  {
    for (int j = 0; j < n2; j++)
    {
      const TSequence *sa = seqs1[i], *sb = seqs2[j];
      /* The time the two share, their bounds as they are: sequences touching
       * at an exclusive bound share none */
      Span inter;
      if (! inter_span_span(&sa->period, &sb->period, &inter))
        continue;
      TimestampTz lo = DatumGetTimestampTz(inter.lower);
      TimestampTz hi = DatumGetTimestampTz(inter.upper);
      *shared = true;
      /* The segments holding lo */
      int ka = 0, kb = 0;
      while (ka + 2 < sa->count && TSEQUENCE_INST_N(sa, ka + 1)->t <= lo)
        ka++;
      while (kb + 2 < sb->count && TSEQUENCE_INST_N(sb, kb + 1)->t <= lo)
        kb++;
      TimestampTz t = lo;
      while (true)
      {
        /* The next merged instant, not beyond hi */
        TimestampTz next = hi;
        if (sa->count > 1)
        {
          TimestampTz ta1 = TSEQUENCE_INST_N(sa, ka + 1)->t;
          if (ta1 > t && ta1 < next)
            next = ta1;
        }
        if (sb->count > 1)
        {
          TimestampTz tb1 = TSEQUENCE_INST_N(sb, kb + 1)->t;
          if (tb1 > t && tb1 < next)
            next = tb1;
        }
        if (func(sa, ka, sb, kb, t, next, state))
        {
          pfree(seqs1); pfree(seqs2);
          return true;
        }
        if (next >= hi)
          break;
        t = next;
        /* Move to the following segment where t ends the current one */
        if (ka + 2 < sa->count && TSEQUENCE_INST_N(sa, ka + 1)->t <= t)
          ka++;
        if (kb + 2 < sb->count && TSEQUENCE_INST_N(sb, kb + 1)->t <= t)
          kb++;
      }
    }
  }
  pfree(seqs1); pfree(seqs2);
  return false;
}

/**
 * @brief Set in @p start_out and @p end_out whether the start and the end of
 * an interval of #tcont_tcont_merge_walk are the first or the last instant of
 * one of the sequences, which the sequence excludes, and so no instant of the
 * time they share
 */
void
tcont_interval_ends_out(const TSequence *seq1, const TSequence *seq2,
  TimestampTz lower, TimestampTz upper, bool *start_out, bool *end_out)
{
  *start_out =
    (lower == TSEQUENCE_INST_N(seq1, 0)->t && ! seq1->period.lower_inc) ||
    (lower == TSEQUENCE_INST_N(seq2, 0)->t && ! seq2->period.lower_inc);
  *end_out =
    (upper == TSEQUENCE_INST_N(seq1, seq1->count - 1)->t &&
      ! seq1->period.upper_inc) ||
    (upper == TSEQUENCE_INST_N(seq2, seq2->count - 1)->t &&
      ! seq2->period.upper_inc);
  return;
}

/** Questions #tpoint_motion_walk answers */
typedef enum
{
  MOTION_NAD,      /**< Nearest approach distance */
  MOTION_NAD_APPROX, /**< Nearest approach distance estimated in doubles */
  MOTION_EVER,     /**< Ever within a distance */
  MOTION_ALWAYS,   /**< Always within a distance */
} MotionQuery;

/** State of the callbacks of #tpoint_motion_walk */
typedef struct
{
  MotionQuery query;   /**< Question asked */
  double d;            /**< Distance for the ever and always questions, and
                            for #MOTION_NAD the bound above which an interval
                            is skipped, DBL_MAX skipping none */
  double best;         /**< Least distance of the intervals walked */
} MotionState;

/**
 * @brief Return true if the start (@p start) or the end of an interval of
 * #tcont_tcont_merge_walk is an instant of the time the two sequences share,
 * the two points being within the distance at that end alone
 * (#tcont_interval_ends_out)
 */
static pg_noinline bool
tpoint_motion_end_held(const TSequence *seq1, const TSequence *seq2,
  TimestampTz lower, TimestampTz upper, bool start)
{
  bool start_out, end_out;
  tcont_interval_ends_out(seq1, seq2, lower, upper, &start_out, &end_out);
  return start ? ! start_out : ! end_out;
}

/**
 * @brief Answer the nearest approach question of a #MotionState on one
 * interval of #tcont_tcont_merge_walk, never stopping the walk
 */
static bool
tpoint_motion_nad_interval(const TSequence *seq1, int k1,
  const TSequence *seq2, int k2, TimestampTz lower, TimestampTz upper,
  void *state)
{
  MotionState *ms = (MotionState *) state;
  double p0[3], p1[3], q0[3], q1[3];
  int64 s0, s1, r0, r1;
  int ndims = tpoint_motion_segment(seq1, k1, p0, p1, &s0, &s1);
  tpoint_motion_segment(seq2, k2, q0, q1, &r0, &r1);
  if (ms->query == MOTION_NAD_APPROX)
  {
    double v = point_motion_nad_approx(p0, p1, s0, s1, q0, q1, r0, r1, lower,
      upper, ndims);
    if (v < ms->best)
      ms->best = v;
    return false;
  }
  /* Skip an interval whose least distance certainly exceeds the bound or the
   * least distance of the intervals already walked, both doubles: its
   * nearest double is then not below them, rounding to the nearest keeping
   * the order */
  double bound = (ms->best < ms->d) ? ms->best : ms->d;
  if (bound < DBL_MAX && point_motion_nad_exceeds(p0, p1, s0, s1, q0, q1,
        r0, r1, lower, upper, ndims, bound))
    return false;
  double v = point_motion_nad_exact(p0, p1, s0, s1, q0, q1, r0, r1, lower,
    upper, ndims);
  if (v < ms->best)
    ms->best = v;
  return false;
}

/**
 * @brief Answer the ever or always question of a #MotionState on one
 * interval of #tcont_tcont_merge_walk, returning true where the interval
 * decides it
 * @details Two points within the distance at one end of the interval alone
 * are within over it where that end is an instant of the time the sequences
 * share (#tpoint_motion_end_held)
 */
static bool
tpoint_motion_dwithin_interval(const TSequence *seq1, int k1,
  const TSequence *seq2, int k2, TimestampTz lower, TimestampTz upper,
  /* cppcheck-suppress constParameterCallback */
  void *state)
{
  const MotionState *ms = (const MotionState *) state;
  double p0[3], p1[3], q0[3], q1[3];
  int64 s0, s1, r0, r1;
  int ndims = tpoint_motion_segment(seq1, k1, p0, p1, &s0, &s1);
  tpoint_motion_segment(seq2, k2, q0, q1, &r0, &r1);
  /* Ever within here, or not always within here: decided */
  int within = point_motion_dwithin_exact(p0, p1, s0, s1, q0, q1, r0, r1,
    lower, upper, ndims, ms->d, ms->query == MOTION_EVER);
  if (within > 1)
    return tpoint_motion_end_held(seq1, seq2, lower, upper, within == 2);
  return within == (ms->query == MOTION_EVER);
}

/**
 * @brief Return the nearest approach of two temporal points, or whether they
 * are ever or always within a distance, over the time they share, read as
 * continuous
 * @details The intervals of #tcont_tcont_merge_walk lie within one segment of
 * each operand, so the kernels read the two segments as they are
 * (#point_motion_nad_exact, #point_motion_dwithin_exact). The least of the
 * nearest doubles of the intervals is the nearest double of the least
 * distance, rounding to the nearest keeping the order
 * @param[in] temp1,temp2 Temporal points (#tpoint_motion_exact_applies)
 * @param[in] query Question asked
 * @param[in] d Distance for the ever and always questions
 * @param[out] shared True where the operands share some time
 * @return The nearest approach for #MOTION_NAD, otherwise 1 or 0
 */
static double
tpoint_motion_walk(const Temporal *temp1, const Temporal *temp2,
  MotionQuery query, double d, bool *shared)
{
  if (query == MOTION_NAD)
  {
    /* The least distance estimated in doubles bounds the intervals the
     * exact kernel reads: an interval whose least distance certainly exceeds
     * the bound is skipped (#point_motion_nad_exceeds). Where the exact least
     * distance of the intervals read is not above the bound, every skipped
     * interval answers no less; otherwise the estimate missed and every
     * interval is read */
    MotionState est = {MOTION_NAD_APPROX, 0.0, DBL_MAX};
    tcont_tcont_merge_walk(temp1, temp2, &tpoint_motion_nad_interval, &est,
      shared);
    if (! *shared)
      return DBL_MAX;
    double bound = (est.best < DBL_MAX / 2.0) ?
      est.best + ldexp(est.best, -20) : DBL_MAX;
    MotionState ms = {MOTION_NAD, bound, DBL_MAX};
    tcont_tcont_merge_walk(temp1, temp2, &tpoint_motion_nad_interval, &ms,
      shared);
    if (ms.best > bound)
    {
      ms.d = DBL_MAX;
      ms.best = DBL_MAX;
      tcont_tcont_merge_walk(temp1, temp2, &tpoint_motion_nad_interval, &ms,
        shared);
    }
    return ms.best;
  }
  MotionState ms = {query, d, DBL_MAX};
  bool decided = tcont_tcont_merge_walk(temp1, temp2,
    /* cppcheck-suppress constParameterCallback */
    &tpoint_motion_dwithin_interval, &ms, shared);
  if (query == MOTION_EVER)
    return decided ? 1.0 : 0.0;
  return decided ? 0.0 : 1.0;
}

/**
 * @brief Return the nearest approach distance between two temporal points
 * over continuous time, the double nearest its exact value, or -1.0 where
 * they share no time (#tpoint_motion_walk)
 */
double
nad_tpoint_tpoint_exact(const Temporal *temp1, const Temporal *temp2)
{
  bool shared;
  double result = tpoint_motion_walk(temp1, temp2, MOTION_NAD, 0.0, &shared);
  return shared ? result : -1.0;
}

/**
 * @brief Return 1 if two temporal points are ever (@p ever) or always within
 * a distance over continuous time, 0 if not, -1 where they share no time,
 * decided exactly (#tpoint_motion_walk)
 */
int
ea_dwithin_tpoint_tpoint_exact(const Temporal *temp1, const Temporal *temp2,
  double dist, bool ever)
{
  bool shared;
  double result = tpoint_motion_walk(temp1, temp2,
    ever ? MOTION_EVER : MOTION_ALWAYS, dist, &shared);
  return shared ? (int) result : -1;
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the nearest approach distance between two temporal geos
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #tdistance_tgeo_tgeo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #NAD_tgeo_tgeo()
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
nad_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp1, -1.0); VALIDATE_TGEO(temp2, -1.0);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
      ! ensure_same_geodetic(temp1->flags, temp2->flags))
    return -1.0;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t1, *t2;
  Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
  if (! t1 || ! t2)
    return -1.0;
  if (flat)
  {
    double result = nad_tgeo_tgeo(t1, t2, spheroid);
    pfree(flat);
    return result;
  }

  /* Two linearly moving geometry points: the nearest approach over continuous
   * time, the double nearest its exact value */
  if (tpoint_motion_exact_applies(temp1, temp2))
    return nad_tpoint_tpoint_exact(temp1, temp2);

  /* Fast path: linear temporal points via the time-synchronous running
   * minimum, avoiding the temporal distance materialization. A finite
   * result is exact; the infinity sentinel (empty overlap)
   * defers to the temporal distance path */
  if (tpoint_type(temp1->temptype) &&
      nad_tcont_tcont_sync_applies(temp1, temp2))
  {
    TimestampTz t;
    seglb_func lb = MEOS_FLAGS_GET_GEODETIC(temp1->flags) ? NULL :
      &tpointseg_distance_lb;
    LiftedFunctionInfo lfinfo;
    memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
    pt_distance_lfinfo(temp1->flags, spheroid, &lfinfo);
    double d = nad_tcont_tcont_sync(temp1, temp2, &lfinfo,
      &tpointsegm_distance_turnpt, lb, &t);
    if (d != DBL_MAX)
      return d;
  }

  int last_errno = meos_errno_reset();
  Temporal *dist = tdistance_tgeo_tgeo(temp1, temp2, spheroid);
  /* The temporal distance is NULL where the operands share no time, which
   * is an answer, and where it raises an error */
  double result = -1.0;
  if (dist)
  {
    result = DatumGetFloat8(temporal_min_value(dist));
    pfree(dist);
  }
  return distance_result(result, last_errno);
}

/*****************************************************************************
 * ShortestLine
 *****************************************************************************/

/**
 * @brief Return the line connecting the closest points of two geographies
 * @details The search for the closest points on the sphere stops early only at
 * two points that meet. The line states the heights where they enter the
 * distance
 */
GSERIALIZED *
geography_shortestline_internal(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  bool use_spheroid)
{
  assert(gserialized_get_srid(gs1) == gserialized_get_srid(gs2));

  /* Return NULL on empty arguments. */
  if ( gserialized_is_empty(gs1) || gserialized_is_empty(gs2) )
    return NULL;

  /* Initialize spheroid */
  SPHEROID s;
  geog_measure_spheroid(gserialized_get_srid(gs1), use_spheroid, &s);

  LWGEOM *geo1 = lwgeom_from_gserialized(gs1);
  if (! geo1)
    return NULL;
  LWGEOM *geo2 = lwgeom_from_gserialized(gs2);
  if (! geo2)
  {
    lwgeom_free(geo1);
    return NULL;
  }
  LWGEOM *line = geogz_applies(geo1, geo2) ?
    geogz_shortestline(geo1, geo2, &s) :
    geography_tree_shortestline(geo1, geo2, 0.0, &s);
  GSERIALIZED *result = geog_serialize(line);
  lwgeom_free(line); lwgeom_free(geo1); lwgeom_free(geo2);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the line connecting the closest points of two geographies
 * @details The closest points are located on the sphere, as PostGIS
 * @p ST_ShortestLine over geographies locates them
 * @param[in] gs1,gs2 Geographies
 * @param[in] use_spheroid True when using the spheroid, false the sphere
 * @note PostGIS function: @p ST_ShortestLine(geography, geography, boolean)
 * @note An empty geography has no point to join, so the answer is NULL
 * @errval NULL
 */
GSERIALIZED *
geog_shortestline(const GSERIALIZED *gs1, const GSERIALIZED *gs2,
  bool use_spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_geo_geo(gs1, gs2) || ! ensure_geodetic_geo(gs1))
    return NULL;
  return geography_shortestline_internal(gs1, gs2, use_spheroid);
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_dist
 * @brief Return the line connecting the nearest approach point between a
 * temporal geo and a geometry/geography
 * @param[in] temp Temporal value
 * @param[in] gs Geometry/geography
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #nad_tgeo_geo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #Shortestline_tgeo_geo() #Shortestline_geo_tgeo()
 * @note The shortest line of two geographies is the one of
 * #geography_shortestline_internal on the model of the earth @p spheroid
 */
GSERIALIZED *
shortestline_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)) ||
      ! ensure_same_geodetic_tspatial_geo(temp, gs) ||
      gserialized_is_empty(gs))
    return NULL;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t;
  const GSERIALIZED *g;
  void *flat = tgeo_geo_common_dims(temp, gs, &t, &g);
  if (! t || ! g)
    return NULL;
  if (flat)
  {
    GSERIALIZED * result = shortestline_tgeo_geo(t, g, spheroid);
    pfree(flat);
    return result;
  }
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(temp->flags);

  /* Planar 2D temporal point: the analytic engine at radius 0 */
  if (tpoint_type(temp->temptype) && ! geodetic &&
      ! MEOS_FLAGS_GET_Z(temp->flags))
  {
    GSERIALIZED *line = shortestline_tpoint_geo_analytic(temp, gs);
    if (line)
      return line;
  }

  /* A temporal geography joins the geography from its value at the nearest
   * approach instant, as #shortestline_tgeo_tgeo does, so the line measures
   * the nearest approach distance on the same model of the earth */
  if (geodetic)
  {
    TInstant *inst = nai_tgeo_geo(temp, gs, spheroid);
    if (! inst)
      return NULL;
    GSERIALIZED *result = geography_shortestline_internal(
      DatumGetGserializedP(tinstant_value_p(inst)), gs, spheroid);
    pfree(inst);
    return result;
  }

  GSERIALIZED *traj = tpoint_type(temp->temptype) ?
    tpoint_trajectory(temp, UNARY_UNION_NO) :
    tgeo_traversed_area(temp, UNARY_UNION_NO);
  GSERIALIZED *result = MEOS_FLAGS_GET_Z(temp->flags) ?
    geom_shortestline3d(traj, gs) : geom_shortestline2d(traj, gs);
  pfree(traj);
  return result;
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the line connecting the nearest approach point between two
 * temporal geos
 * @param[in] temp1,temp2 Temporal values
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #nad_tgeo_tgeo reads it
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #Shortestline_tgeo_tgeo()
 */
GSERIALIZED *
shortestline_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp1, NULL); VALIDATE_TGEO(temp2, NULL);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)) ||
      ! ensure_same_geodetic(temp1->flags, temp2->flags))
    return NULL;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t1, *t2;
  Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
  if (! t1 || ! t2)
    return NULL;
  if (flat)
  {
    GSERIALIZED * result = shortestline_tgeo_tgeo(t1, t2, spheroid);
    pfree(flat);
    return result;
  }

  /* Fast path: linear temporal points via the time-synchronous running
   * minimum, avoiding the temporal distance materialization. A finite
   * result is exact; the infinity sentinel (empty overlap)
   * defers to the temporal distance path */
  Datum value1, value2;
  bool found = false;
  if (tpoint_type(temp1->temptype) &&
      nad_tcont_tcont_sync_applies(temp1, temp2))
  {
    TimestampTz t;
    seglb_func lb = MEOS_FLAGS_GET_GEODETIC(temp1->flags) ? NULL :
      &tpointseg_distance_lb;
    LiftedFunctionInfo lfinfo;
    memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
    pt_distance_lfinfo(temp1->flags, spheroid, &lfinfo);
    /* The closest points may be at an exclusive bound */
    found = nad_tcont_tcont_sync(temp1, temp2, &lfinfo,
      &tpointsegm_distance_turnpt, lb, &t) != DBL_MAX &&
      nai_values(temp1, temp2, t, &lfinfo, &value1, &value2);
  }
  if (! found)
  {
    Temporal *dist = tdistance_tgeo_tgeo(temp1, temp2, spheroid);
    if (dist == NULL)
      return NULL;
    const TInstant *min = temporal_min_inst_p(dist);
    TimeSide side = temporal_inst_side(dist, min);
    temporal_value_at_side(temp1, min->t, side, &value1);
    temporal_value_at_side(temp2, min->t, side, &value2);
    pfree(dist);
  }
  const GSERIALIZED *gs1 = DatumGetGserializedP(value1);
  const GSERIALIZED *gs2 = DatumGetGserializedP(value2);
  GSERIALIZED *result;
  if (gserialized_get_type(gs1) == POINTTYPE &&
      gserialized_get_type(gs2) == POINTTYPE)
  {
    /* The shortest line between two points is the line joining them, and
     * building it directly carries a Z that the geodetic shortest line, which
     * answers on the spheroid and so in two dimensions, would drop */
    LWGEOM *line = (LWGEOM *) lwline_make(value1, value2);
    result = geo_serialize(line);
    lwgeom_free(line);
  }
  /* The values of a temporal geometry carry extent, so what joins them is the
   * shortest line between the two of them, over the dispatch
   * #shortestline_tgeo_geo makes for the same pair of arguments */
  else if (MEOS_FLAGS_GET_GEODETIC(temp1->flags))
    result = geography_shortestline_internal(gs1, gs2, spheroid);
  else
    result = MEOS_FLAGS_GET_Z(temp1->flags) ?
      geom_shortestline3d(gs1, gs2) : geom_shortestline2d(gs1, gs2);
  pfree(DatumGetPointer(value1)); pfree(DatumGetPointer(value2));
  return result;
}

/*****************************************************************************
 * Set-set spatial minimum distance
 *****************************************************************************/

/**
 * @brief Return the latitude in [@p lo, @p hi], in radians, of the point
 * nearest on the sphere to the point of latitude @p phi on a meridian whose
 * longitude differs by an angle of cosine @p c
 * @details The cosine of the distance between the two points,
 * sin(phi) sin(x) + c cos(phi) cos(x), peaks at x = atan2(sin(phi),
 * c cos(phi)) and falls away from it, so the nearest latitude is that peak
 * when the interval holds it and otherwise an end of the interval. MEOS has
 * no routine for the nearest point of a meridian; the nearest one, the
 * latitude extreme of a great-circle arc, is #dggs_arc_lat_extreme
 */
static double
geodstbox_nearest_lat(double phi, double c, double lo, double hi)
{
  double a = sin(phi), b = c * cos(phi);
  double peak = fmin(fmax(atan2(a, b), lo), hi);
  double best = peak, bestval = a * sin(peak) + b * cos(peak);
  const double ends[2] = { lo, hi };
  for (int i = 0; i < 2; i++)
  {
    double val = a * sin(ends[i]) + b * cos(ends[i]);
    if (val > bestval)
    {
      bestval = val; best = ends[i];
    }
  }
  return best;
}

/**
 * @brief Return the distance between the extents of two disjoint geodetic
 * boxes, on the spheroid or on the sphere
 * @details A geodetic box is the region of its longitudes and latitudes,
 * never the polygon of its corners, whose great-circle edges leave that region
 * (Geodetic Operations, sections 4 and 5), as #tpointseq_linear_at_stbox_geodetic
 * and #dggs_cell_meets_box read it; this mirrors the closed form of the planar
 * branch of #stbox_spatial_dist on that region. The nearest points of two such
 * regions are found on the sphere, as PostGIS finds those of two geographies
 * before measuring them on the spheroid, and measured as PostGIS measures two
 * geography points. When the longitudes of the boxes meet, the nearest points
 * share a longitude and lie on the facing parallels. Otherwise they lie on the
 * facing meridians, the longitudes the least angle apart around the globe: the
 * cosine of the distance between two points of latitudes x1 and x2 grows with
 * the cosine of that angle, and over the two intervals of latitudes it peaks
 * on their border, an interior critical point being a saddle, so each end of
 * one interval is paired with its nearest latitude in the other
 * (#geodstbox_nearest_lat)
 * @param[in] box1,box2 Geodetic boxes
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere
 */
static double
geodstbox_bounds_dist(const STBox *box1, const STBox *box2, bool spheroid)
{
  double rad = M_PI / 180.0;
  double lon1, lon2, lat1, lat2;
  /* The angle around the globe from the east bound of a box to the west bound
   * of the other, in each direction */
  double e1 = box2->xmin - box1->xmax, e2 = box1->xmin - box2->xmax;
  if (e1 < 0.0)
    e1 += 360.0;
  if (e2 < 0.0)
    e2 += 360.0;
  bool lonmeet = (box1->xmin <= box2->xmax && box2->xmin <= box1->xmax) ||
    e1 == 0.0 || e2 == 0.0;
  if (lonmeet)
  {
    /* A longitude both boxes hold, and the facing parallels */
    lon1 = lon2 = (e1 == 0.0) ? box2->xmin : (e2 == 0.0) ? box1->xmin :
      fmax(box1->xmin, box2->xmin);
    if (box1->ymax < box2->ymin)
    {
      lat1 = box1->ymax; lat2 = box2->ymin;
    }
    else
    {
      lat1 = box1->ymin; lat2 = box2->ymax;
    }
  }
  else
  {
    double gap;
    if (e1 <= e2)
    {
      lon1 = box1->xmax; lon2 = box2->xmin; gap = e1;
    }
    else
    {
      lon1 = box1->xmin; lon2 = box2->xmax; gap = e2;
    }
    double c = cos(gap * rad);
    double lo1 = box1->ymin * rad, hi1 = box1->ymax * rad;
    double lo2 = box2->ymin * rad, hi2 = box2->ymax * rad;
    /* Each end of an interval with its nearest latitude in the other */
    const double cand[4][2] = {
      { lo1, geodstbox_nearest_lat(lo1, c, lo2, hi2) },
      { hi1, geodstbox_nearest_lat(hi1, c, lo2, hi2) },
      { geodstbox_nearest_lat(lo2, c, lo1, hi1), lo2 },
      { geodstbox_nearest_lat(hi2, c, lo1, hi1), hi2 } };
    int best = 0;
    double bestval = -2.0;
    for (int i = 0; i < 4; i++)
    {
      double val = sin(cand[i][0]) * sin(cand[i][1]) +
        c * cos(cand[i][0]) * cos(cand[i][1]);
      if (val > bestval)
      {
        bestval = val; best = i;
      }
    }
    lat1 = cand[best][0] / rad; lat2 = cand[best][1] / rad;
  }
  GSERIALIZED *p1 = geopoint_make(lon1, lat1, 0.0, false, true, box1->srid);
  GSERIALIZED *p2 = geopoint_make(lon2, lat2, 0.0, false, true, box1->srid);
  int16 flags = box1->flags;
  MEOS_FLAGS_SET_Z(flags, false);
  double result = DatumGetFloat8(datum_geo_distance(PointerGetDatum(p1),
    PointerGetDatum(p2), flags, spheroid));
  pfree(p1); pfree(p2);
  return result;
}

/**
 * @brief Return the spatial-only minimum distance between two spatiotemporal
 * boxes, ignoring the time dimension entirely
 * @param[in] box1,box2 Spatiotemporal boxes
 * @param[in] spheroid True when measuring two geodetic boxes on the
 * spheroid, false on the sphere, as #stbox_nad reads it
 * @pre The boxes are comparable and both carry a spatial extent
 */
static double
stbox_spatial_dist(const STBox *box1, const STBox *box2, bool spheroid)
{
  assert(box1); assert(box2);
  assert(ensure_valid_stbox_stbox(box1, box2));
  assert(ensure_has_X(T_STBOX, box1->flags));
  assert(ensure_has_X(T_STBOX, box2->flags));

  /* Spatial extents overlap → exact minimum is 0 (some pair of points
   * inside the joined extent has zero distance). Every spatial axis must be
   * tested: the distance computed below is three-dimensional whenever both
   * boxes carry Z, so stopping at X and Y would answer 0 for boxes that share
   * their footprint but are separated in Z. */
  bool hasz = MEOS_FLAGS_GET_Z(box1->flags) && MEOS_FLAGS_GET_Z(box2->flags);
  if (box1->xmin <= box2->xmax && box2->xmin <= box1->xmax &&
      box1->ymin <= box2->ymax && box2->ymin <= box1->ymax &&
      (! hasz || (box1->zmin <= box2->zmax && box2->zmin <= box1->zmax)))
    return 0.0;

  /* Spatial extents disjoint, planar input → exact bbox-to-bbox euclidean
   * distance in closed form on the box coordinates. Each axis contributes the
   * gap between the two extents, zero when they overlap on it, and the boxes
   * are axis-aligned, so a nearest pair of points differs by exactly that gap
   * on every axis. This is the form the geometry distance prune already uses
   * per edge, and it answers without building the two box geometries that the
   * general path below serialises for every pair it is given. */
  if (! MEOS_FLAGS_GET_GEODETIC(box1->flags))
  {
    double dx = fmax(fmax(box1->xmin - box2->xmax, box2->xmin - box1->xmax), 0.0);
    double dy = fmax(fmax(box1->ymin - box2->ymax, box2->ymin - box1->ymax), 0.0);
    double dz = hasz ?
      fmax(fmax(box1->zmin - box2->zmax, box2->zmin - box1->zmax), 0.0) : 0.0;
    return sqrt(dx * dx + dy * dy + dz * dz);
  }

  /* Spatial extents disjoint, geodetic input → distance on the spheroid or
   * on the sphere between the regions the boxes bound */
  return geodstbox_bounds_dist(box1, box2, spheroid);
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the spatial-only minimum distance between two spatiotemporal
 * boxes, ignoring the time dimension entirely
 * @param[in] box1,box2 Spatiotemporal boxes
 * @errval -1.0
 */
double
stbox_spatial_distance(const STBox *box1, const STBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_stbox_stbox(box1, box2) ||
      ! ensure_has_X(T_STBOX, box1->flags) ||
      ! ensure_has_X(T_STBOX, box2->flags))
    return -1.0;
  return stbox_spatial_dist(box1, box2, true);
}

/*****************************************************************************
 * Threshold-aware plane-sweep spatial-min kernel
 *
 * Walks two tgeompoint TSequence instant arrays directly via
 * `lw_dist2d_seg_seg`, no `tpoint_trajectory()` materialisation, no
 * `lw_dist2d_recursive` wrapper.  T2's segment bboxes are computed once
 * and sorted by minx; for each T1 segment we binary-search the candidate
 * window in T2 and walk it with the running threshold tightening as we
 * go.  Same answer as `geom_distance2d(trajectory(seq1), trajectory(seq2))`
 * for the 2D, planar, tgeompoint, linear-interpolation case.
 *****************************************************************************/

/**
 * @brief Bounding box of one segment of a temporal point sequence, carrying the
 * index of the segment it bounds
 */
typedef struct
{
  int idx;
  float minx;
  float maxx;
  float miny;
  float maxy;
} SegBox;

/**
 * @brief Compare two segment boxes by their minimum x, the order the sweep reads
 * them in
 */
static int
segbox_cmp_minx(const void *a, const void *b)
{
  float da = ((const SegBox *) a)->minx;
  float db = ((const SegBox *) b)->minx;
  return (da < db) ? -1 : (da > db ? 1 : 0);
}

/**
 * @brief Return the minimum distance between two temporal point sequences, giving
 * up once a threshold is reached
 */
static double
mindist_tpointseq_tpointseq_threshold(const TSequence *seq1,
  const TSequence *seq2, double threshold)
{
  DISTPTS dl;
  lw_dist2d_distpts_init(&dl, DIST_MIN);
  dl.distance = threshold;

  /* Both single-instant */
  if (seq1->count == 1 && seq2->count == 1)
  {
    const POINT2D *p = tpointinst_point2d(TSEQUENCE_INST_N(seq1, 0));
    const POINT2D *q = tpointinst_point2d(TSEQUENCE_INST_N(seq2, 0));
    lw_dist2d_pt_pt(p, q, &dl);
    return dl.distance;
  }
  if (seq1->count == 1)
  {
    const POINT2D *p = tpointinst_point2d(TSEQUENCE_INST_N(seq1, 0));
    for (int j = 0; j < seq2->count - 1; j++)
    {
      const POINT2D *q1 = tpointinst_point2d(TSEQUENCE_INST_N(seq2, j));
      const POINT2D *q2 = tpointinst_point2d(TSEQUENCE_INST_N(seq2, j + 1));
      lw_dist2d_pt_seg(p, q1, q2, &dl);
      if (dl.distance == 0.0) return 0.0;
    }
    return dl.distance;
  }
  if (seq2->count == 1)
  {
    const POINT2D *q = tpointinst_point2d(TSEQUENCE_INST_N(seq2, 0));
    for (int i = 0; i < seq1->count - 1; i++)
    {
      const POINT2D *p1 = tpointinst_point2d(TSEQUENCE_INST_N(seq1, i));
      const POINT2D *p2 = tpointinst_point2d(TSEQUENCE_INST_N(seq1, i + 1));
      lw_dist2d_pt_seg(q, p1, p2, &dl);
      if (dl.distance == 0.0) return 0.0;
    }
    return dl.distance;
  }
  /* Both segmented: plane-sweep. */
  int n2 = seq2->count - 1;
  SegBox *boxes2 = palloc(n2 * sizeof(SegBox));
  for (int j = 0; j < n2; j++)
  {
    const POINT2D *q1 = tpointinst_point2d(TSEQUENCE_INST_N(seq2, j));
    const POINT2D *q2 = tpointinst_point2d(TSEQUENCE_INST_N(seq2, j + 1));
    boxes2[j].idx = j;
    boxes2[j].minx = (float) fmin(q1->x, q2->x);
    boxes2[j].maxx = (float) fmax(q1->x, q2->x);
    boxes2[j].miny = (float) fmin(q1->y, q2->y);
    boxes2[j].maxy = (float) fmax(q1->y, q2->y);
  }
  qsort(boxes2, n2, sizeof(SegBox), segbox_cmp_minx);

  for (int i = 0; i < seq1->count - 1; i++)
  {
    const POINT2D *p1 = tpointinst_point2d(TSEQUENCE_INST_N(seq1, i));
    const POINT2D *p2 = tpointinst_point2d(TSEQUENCE_INST_N(seq1, i + 1));
    double s1_minx = fmin(p1->x, p2->x), s1_maxx = fmax(p1->x, p2->x);
    double s1_miny = fmin(p1->y, p2->y), s1_maxy = fmax(p1->y, p2->y);
    double thresh = dl.distance;
    double lo_x = s1_minx - thresh;
    /* Binary-search the first j with minx > hi_x (upper bound).  Walk
     * forward from j=0 to that bound; skip those whose maxx < lo_x. */
    int hi_idx;
    {
      double hi_x = s1_maxx + thresh;
      int lo = 0, hi = n2;
      while (lo < hi)
      {
        int mid = (lo + hi) / 2;
        if (boxes2[mid].minx > hi_x) hi = mid;
        else lo = mid + 1;
      }
      hi_idx = lo;
    }
    for (int k = 0; k < hi_idx; k++)
    {
      if (boxes2[k].maxx < lo_x) continue;
      /* Y-axis prefilter */
      if (boxes2[k].maxy < s1_miny - dl.distance) continue;
      if (boxes2[k].miny > s1_maxy + dl.distance) continue;
      double dx = fmax(0.0, fmax(s1_minx, (double) boxes2[k].minx)
                          - fmin(s1_maxx, (double) boxes2[k].maxx));
      double dy = fmax(0.0, fmax(s1_miny, (double) boxes2[k].miny)
                          - fmin(s1_maxy, (double) boxes2[k].maxy));
      if (dx >= dl.distance || dy >= dl.distance) continue;
      int j = boxes2[k].idx;
      const POINT2D *q1 = tpointinst_point2d(TSEQUENCE_INST_N(seq2, j));
      const POINT2D *q2 = tpointinst_point2d(TSEQUENCE_INST_N(seq2, j + 1));
      lw_dist2d_seg_seg(p1, p2, q1, q2, &dl);
      if (dl.distance == 0.0) { pfree(boxes2); return 0.0; }
    }
  }
  pfree(boxes2);
  return dl.distance;
}

/**
 * @brief Dispatch across subtypes, threading the running threshold
 */
static double
mindist_tpoint_tpoint_threshold(const Temporal *temp1, const Temporal *temp2,
  double threshold)
{
  if (temp1->subtype == TSEQUENCESET)
  {
    const TSequenceSet *ss1 = (const TSequenceSet *) temp1;
    for (int i = 0; i < ss1->count; i++)
    {
      double d = mindist_tpoint_tpoint_threshold(
        (const Temporal *) TSEQUENCESET_SEQ_N(ss1, i), temp2, threshold);
      if (d < threshold) threshold = d;
      if (threshold == 0.0) return 0.0;
    }
    return threshold;
  }
  if (temp2->subtype == TSEQUENCESET)
  {
    const TSequenceSet *ss2 = (const TSequenceSet *) temp2;
    for (int j = 0; j < ss2->count; j++)
    {
      double d = mindist_tpointseq_tpointseq_threshold(
        (const TSequence *) temp1, TSEQUENCESET_SEQ_N(ss2, j), threshold);
      if (d < threshold) threshold = d;
      if (threshold == 0.0) return 0.0;
    }
    return threshold;
  }
  if (temp1->subtype == TSEQUENCE && temp2->subtype == TSEQUENCE)
    return mindist_tpointseq_tpointseq_threshold(
      (const TSequence *) temp1, (const TSequence *) temp2, threshold);
  /* TInstant: caller falls back to lwgeom path. */
  return DBL_MAX;
}

/**
 * @brief Compare two candidate pairs by the distance between their bounding boxes
 */
static int
tspatialarr_pair_cmp(const void *a, const void *b)
{
  return float8_qsort_cmp(&((const TspatialarrPair *) a)->bd,
    &((const TspatialarrPair *) b)->bd);
}

/**
 * @brief Return every pair drawn from two arrays of spatial temporal values
 * with the distance between their boxes, nearest first
 * @details The box of a value holds every point the value covers, so the
 * distance between the boxes of a pair bounds from below the spatial distance
 * between its values, and a search taking the pairs in this order stops once
 * its running minimum is no greater than the bound of the next pair. The
 * planar distance between boxes bounds no geodetic distance, so a geodetic
 * pair is given the bound 0, which keeps every pair in the search
 * @param[in] arr1,arr2 Arrays of spatial temporal values, sharing their SRID,
 * dimensionality and geodetic flag
 * @param[in] count1,count2 Array lengths, both positive
 * @return Array of @p count1 times @p count2 pairs
 */
TspatialarrPair *
tspatialarr_pairs(const Temporal **arr1, int count1, const Temporal **arr2,
  int count2)
{
  assert(arr1); assert(arr2); assert(count1 > 0); assert(count2 > 0);
  /* The box of each value, read once for all the pairs it takes part in */
  STBox *bb1 = palloc(count1 * sizeof(STBox));
  STBox *bb2 = palloc(count2 * sizeof(STBox));
  for (int i = 0; i < count1; i++)
    tspatial_set_stbox(arr1[i], &bb1[i]);
  for (int j = 0; j < count2; j++)
    tspatial_set_stbox(arr2[j], &bb2[j]);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(arr1[0]->flags);
  /* The number of pairs is counted in size_t, since the product of the two
   * lengths can exceed an int */
  size_t npairs = count1;
  npairs *= count2;
  TspatialarrPair *pairs = palloc(npairs * sizeof(TspatialarrPair));
  size_t k = 0;
  for (int i = 0; i < count1; i++)
    for (int j = 0; j < count2; j++)
    {
      pairs[k].i = i;
      pairs[k].j = j;
      pairs[k].bd = geodetic ? 0.0 :
        stbox_spatial_dist(&bb1[i], &bb2[j], true);
      k++;
    }
  qsort(pairs, npairs, sizeof(TspatialarrPair), tspatialarr_pair_cmp);
  pfree(bb1); pfree(bb2);
  return pairs;
}

/**
 * @ingroup meos_geo_dist
 * @brief Return the minimum spatial distance between two arrays of temporal
 * geos
 * @details Computes the same value as
 * `ST_Distance(ST_Collect(trajectory(arr1[*])), ST_Collect(trajectory(arr2[*])))`
 * but uses each input's STBox as a sound lower-bound prefilter: trip pairs
 * are processed in ascending bbox-distance order, and the iteration short
 * circuits once the running minimum is provably smaller than every
 * remaining pair's lower bound.  The per-pair distance still goes through
 * `geom_distance2d` (liblwgeom segment-pair sweep), so the result is
 * bit-equivalent to the materialised aggregate form.
 * @param[in] arr1,arr2 Arrays of temporal geos (each element must be
 *   non-NULL and share SRID / dimensionality with the rest)
 * @param[in] count1,count2 Array lengths (must be > 0)
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere; read for geographies only, as in #stbox_area
 * @return Minimum spatial distance
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #Mindistance_tgeoarr_tgeoarr()
 * @note An empty array has no value to measure from, so the arrays have no
 * distance
 * @note Where the operands have no answer the function answers -1.0 and
 * leaves #meos_errno unset, while an error sets it
 * @errval -1.0
 */
double
mindistance_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(arr1, -1.0); VALIDATE_NOT_NULL(arr2, -1.0);
  if (count1 <= 0 || count2 <= 0)
    return -1.0;
  for (int i = 0; i < count1; i++)
    VALIDATE_TGEO(arr1[i], -1.0);
  for (int j = 0; j < count2; j++)
    VALIDATE_TGEO(arr2[j], -1.0);

  /* Soundness gate: all inputs share SRID, dimensionality, geodetic flag */
  int32_t srid = tspatial_srid(arr1[0]);
  int16 flags = arr1[0]->flags;
  for (int i = 1; i < count1; i++)
    if (! ensure_same_srid(tspatial_srid(arr1[i]), srid) ||
        ! ensure_same_dimensionality(arr1[i]->flags, flags) ||
        ! ensure_same_geodetic(arr1[i]->flags, flags))
      return -1.0;
  for (int j = 0; j < count2; j++)
    if (! ensure_same_srid(tspatial_srid(arr2[j]), srid) ||
        ! ensure_same_dimensionality(arr2[j]->flags, arr2[0]->flags) ||
        ! ensure_same_geodetic(arr2[j]->flags, flags))
      return -1.0;

  /* Operands of different dimensions read the dimensions both have */
  const Temporal **a1, **a2;
  Temporal **flat = tgeoarr_tgeoarr_common_dims(arr1, count1, arr2, count2, &a1,
    &a2);
  if (! a1 || ! a2)
    return -1.0;
  if (flat)
  {
    double result = mindistance_tgeoarr_tgeoarr(a1, count1, a2, count2, spheroid);
    int count = (a1 == (const Temporal **) flat) ? count1 : count2;
    for (int i = 0; i < count; i++)
      pfree(flat[i]);
    pfree(flat);
    return result;
  }

  /* Every pair with the distance between its boxes, nearest first */
  size_t npairs = count1;
  npairs *= count2;
  TspatialarrPair *pairs = tspatialarr_pairs(arr1, count1, arr2, count2);

  /* Trajectory cache: each input's trajectory is materialised at most
   * once and reused across every pair it participates in. */
  GSERIALIZED **traj1 = palloc0(count1 * sizeof(GSERIALIZED *));
  GSERIALIZED **traj2 = palloc0(count2 * sizeof(GSERIALIZED *));

  /* Eligibility for the inline tgeompoint kernel: 2D, planar, all inputs
   * are tgeompoint with linear interpolation, and at least one of seq /
   * seqset on each side.  TInstant inputs fall through to the lwgeom
   * path. */
  bool inline_eligible =
    ! MEOS_FLAGS_GET_Z(flags) &&
    ! MEOS_FLAGS_GET_GEODETIC(flags) &&
    MEOS_FLAGS_LINEAR_INTERP(flags);
  if (inline_eligible)
  {
    for (int i = 0; i < count1; i++)
      if (! tpoint_type(arr1[i]->temptype) ||
          arr1[i]->subtype == TINSTANT)
      { inline_eligible = false; break; }
  }
  if (inline_eligible)
  {
    for (int j = 0; j < count2; j++)
      if (! tpoint_type(arr2[j]->temptype) ||
          arr2[j]->subtype == TINSTANT)
      { inline_eligible = false; break; }
  }

  double running_min = DBL_MAX;
  for (size_t k = 0; k < npairs; k++)
  {
    /* All remaining pairs have bbox-distance >= pairs[k].bd, which is
     * a sound lower bound on the trajectory pair's actual distance.
     * Once it crosses running_min, no remaining pair can improve it. */
    if (pairs[k].bd >= running_min)
      break;
    int i = pairs[k].i, j = pairs[k].j;
    double d;
    if (inline_eligible)
    {
      d = mindist_tpoint_tpoint_threshold(arr1[i], arr2[j], running_min);
    }
    else
    {
      if (traj1[i] == NULL)
        traj1[i] = tpoint_type(arr1[i]->temptype) ?
          tpoint_trajectory(arr1[i], UNARY_UNION_NO) :
          tgeo_traversed_area(arr1[i], UNARY_UNION_NO);
      if (traj2[j] == NULL)
        traj2[j] = tpoint_type(arr2[j]->temptype) ?
          tpoint_trajectory(arr2[j], UNARY_UNION_NO) :
          tgeo_traversed_area(arr2[j], UNARY_UNION_NO);
      d = MEOS_FLAGS_GET_GEODETIC(flags) ?
        geog_distance(traj1[i], traj2[j], spheroid) :
        (MEOS_FLAGS_GET_Z(flags) ?
          geom_distance3d(traj1[i], traj2[j]) :
          geom_distance2d(traj1[i], traj2[j]));
    }
    /* A pair whose distance raises an error makes the answer an error */
    if (d < 0.0)
    {
      running_min = -1.0;
      break;
    }
    if (d < running_min)
      running_min = d;
    if (running_min == 0.0)
      break;
  }

  /* Cleanup */
  for (int i = 0; i < count1; i++)
  {
    if (traj1[i] != NULL) pfree(traj1[i]);
  }
  for (int j = 0; j < count2; j++)
  {
    if (traj2[j] != NULL) pfree(traj2[j]);
  }
  pfree(traj1); pfree(traj2); pfree(pairs);
  return running_min;
}

/*****************************************************************************/
