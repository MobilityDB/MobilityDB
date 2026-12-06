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
 * @brief Minimise f(t) = sqrt(A t^2 + B t + C) - (R0 + DR t) over [lo,hi]
 * @details Candidates are the interval endpoints and the real roots of the
 * stationarity equation squared, (A^2 - A DR^2) t^2 + (A B - B DR^2) t +
 * (B^2/4 - C DR^2) = 0. Spurious roots introduced by squaring only add
 * larger values, so the minimum over the candidates is exact.
 */
static double
dist_minfun(double A, double B, double C, double R0, double DR, double lo,
  double hi)
{
  double cand[6];
  int nc = 0;
  cand[nc++] = lo;
  cand[nc++] = hi;
  double DR_2 = DR * DR;
  double a2 = A * (A - DR_2);
  double a1 = B * (A - DR_2);
  double a0 = 0.25 * B * B - C * DR_2;
  if (fabs(a2) > 1e-18)
  {
    double disc = a1 * a1 - 4.0 * a2 * a0;
    if (disc >= 0.0)
    {
      double sd = sqrt(disc);
      double two_a2 = 2.0 * a2;
      cand[nc++] = (-a1 + sd) / two_a2;
      cand[nc++] = (-a1 - sd) / two_a2;
    }
  }
  else if (fabs(a1) > 1e-18)
    cand[nc++] = -a0 / a1;
  /* Vertex of the quadratic under the root. In the perpendicular regime that
   * quadratic is a perfect square, so the stationarity discriminant above is a
   * rounding-noise negative and its double root -B/(2A) is dropped; that root
   * is the instant the moving centre crosses the edge's supporting line (an
   * exact zero distance, i.e. an overlap), so add it explicitly to never miss
   * it. */
  if (fabs(A) > 1e-18)
    cand[nc++] = -B / (2.0 * A);
  double best = DBL_MAX;
  for (int i = 0; i < nc; i++)
  {
    double t = cand[i];
    if (t < lo) t = lo;
    if (t > hi) t = hi;
    double q = A * t * t + B * t + C;
    if (q < 0.0) q = 0.0;
    double f = sqrt(q) - (R0 + DR * t);
    if (f < best) best = f;
  }
  return best;
}

/**
 * @brief Add to the arrays in the last arguments the edges of a geometry and
 * the face each one bounds
 * @details A member of a collection, a triangle of a TIN and a face of a
 * polyhedral surface is a face of its own, since two of them may overlap in
 * the plane. The parts of a multipolygon or a multisurface do not overlap, so
 * together they are one face. An edge bounding no region is of no face, -1
 */
static void
dist_geom_collect(const LWGEOM *lw, MeosArray *edges, MeosArray *faces,
  int *nfaces)
{
  switch (lw->type)
  {
    case TINTYPE:
    case POLYHEDRALSURFACETYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *c = (const LWCOLLECTION *) lw;
      for (uint32_t i = 0; i < c->ngeoms; i++)
        dist_geom_collect(c->geoms[i], edges, faces, nfaces);
      return;
    }
    case POINTTYPE:
    case MULTIPOINTTYPE:
    case LINETYPE:
    case MULTILINETYPE:
    case POLYGONTYPE:
    case MULTIPOLYGONTYPE:
    case TRIANGLETYPE:
    case CIRCSTRINGTYPE:
    case COMPOUNDTYPE:
    case CURVEPOLYTYPE:
    case MULTICURVETYPE:
    case MULTISURFACETYPE:
    {
      MeosArray *part = geom_extract_edges(lw);
      int face = -1;
      for (int k = 0; k < (int) part->count; k++)
      {
        Edge *e = (Edge *) meos_array_get(part, k);
        int f = -1;
        if (e->etype == EDGE_POLYSEG || e->etype == EDGE_POLYARC)
        {
          if (face < 0)
            face = (*nfaces)++;
          f = face;
        }
        meos_array_add_intl(edges, e);
        meos_array_add_intl(faces, &f);
      }
      meos_array_destroy(part);
      return;
    }
    /* Every type liblwgeom numbers has an arm above, so this one is reached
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
 * whose surfaces may overlap in the plane, a collection, a TIN or a polyhedral
 * surface, also gets the face each region edge bounds (#dist_geom_collect), so
 * that #dist_geom_point_inside reads a point covered by two faces as inside
 * @return False when the engine does not decompose the geometry or the
 * geometry has no edge, so the caller falls back to the exact path
 */
bool
dist_geom_decompose(const GSERIALIZED *gs, DistGeom *g)
{
  LWGEOM *lw = lwgeom_from_gserialized(gs);
  if (geom_meos_coverage(lw) != 1)
  {
    lwgeom_free(lw);
    return false;
  }
  MeosArray *edges, *faces = NULL;
  int nfaces = 0;
  if (lw->type == TINTYPE || lw->type == POLYHEDRALSURFACETYPE ||
      lw->type == COLLECTIONTYPE)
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
    meos_array_destroy(edges);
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
  *g = (DistGeom) { segs, n, has_poly, gxmin, gymin, gxmax, gymax, NULL, 0,
    NULL, edges, face, nfaces, state, touched };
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
 * distance less the radius, not positive, which the callers read to rank
 * overlaps.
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
  /* The rounded distance to the nearest point of the edge, less the radius */
  double ux = e->x2 - e->x1, uy = e->y2 - e->y1, l2 = ux * ux + uy * uy;
  double t = (l2 > 0.0) ? ((cx - e->x1) * ux + (cy - e->y1) * uy) / l2 : 0.0;
  t = (t < 0.0) ? 0.0 : ((t > 1.0) ? 1.0 : t);
  double d = hypot(cx - (e->x1 + t * ux), cy - (e->y1 + t * uy)) - r;
  return (d < 0.0) ? d : 0.0;
}

/**
 * @brief Bound in doubles the distance of a point to a segment less a radius
 * @details With `w` the point less the start of the segment and `u` the
 * segment, the distance `D` of the point to the segment is that to the point
 * at the
 * clamped parameter `(w . u) / (u . u)`. In doubles, with `e` the unit
 * roundoff 2^-53, the differences `w` and `u` are within `e` of their values
 * in each coordinate, and `D` moves by no more than they do; the dot product
 * is within `2e |w| |u|` of its value, so the parameter is within
 * `(2e |w| + 3e |u|) / |u|` of it, and `D` is `|u|`-Lipschitz in the
 * parameter and least at the exact one, so the clamp of the rounded
 * parameter lands within `2e |w| + 3e |u|` above `D`; the foot is within
 * `2e (|w| + |u|)` of where it should be, and the root of the rounded sum of
 * squares within `2e` of it relatively. Less the radius, the computed value
 * is within `8e (|w|_1 + |u|_1) + 3e (D + r)` of `D - r`. What the exact
 * kernels answer, the double nearest `D - r` where the disc stands clear and
 * the rounded distance less the radius where it does not
 * (#dist_rest_point, #dist_rest_segment), lies within as much of `D - r`
 * again, so the bounds stand `32 DBL_EPSILON` times those magnitudes on
 * either side, four times what the two together need. The same holds for
 * #point_segment_distance_offset_exact, the double nearest `D - r` where the
 * point stands farther than the radius from the segment.
 * @param[in] px,py The point
 * @param[in] ax,ay,bx,by The segment
 * @param[in] r The radius, not negative
 * @param[out] lo,hi The bounds
 * @return false where a magnitude leaves the range in which every product
 * above is a normal double, which leaves the distance to the exact kernels
 */
static bool
point_segment_bounds(double px, double py, double ax, double ay, double bx,
  double by, double r, double *lo, double *hi)
{
  double wx = px - ax, wy = py - ay;
  double ux = bx - ax, uy = by - ay;
  double w1 = fabs(wx) + fabs(wy), u1 = fabs(ux) + fabs(uy);
  double m = fmax(w1, fmax(u1, r));
  if (! (m <= 0x1p480) || (m > 0.0 && m < 0x1p-480))
    return false;
  double qx = wx, qy = wy;
  if (u1 > 0.0)
  {
    double t = (wx * ux + wy * uy) / (ux * ux + uy * uy);
    t = (t < 0.0) ? 0.0 : ((t > 1.0) ? 1.0 : t);
    qx = wx - t * ux;
    qy = wy - t * uy;
  }
  double d = sqrt(qx * qx + qy * qy);
  double v = d - r;
  double delta = 32.0 * DBL_EPSILON * (w1 + u1 + d + r);
  *lo = v - delta;
  *hi = v + delta;
  return true;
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
  return point_segment_bounds(cx, cy, e->x1, e->y1, e->x2, e->y2,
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
 * parameter of the foot of an edge end on it. Where the squares are not
 * compared, each of the four is rounded, and rounding is monotone, so the
 * least of them is the double nearest the least distance
 */
static double
dist_moving_segment(double cx1, double cy1, double cx2, double cy2,
  const Edge *e, double *argt)
{
  IntersectResult meet = linesegm_intersect(cx1, cy1, cx2, cy2, e->x1, e->y1,
    e->x2, e->y2);
  if (meet.type != INTERSECT_NONE)
  {
    if (argt)
      *argt = meet.t0;
    return 0.0;
  }
  const double c1[2] = {cx1, cy1}, c2[2] = {cx2, cy2};
  const double a[2] = {e->x1, e->y1}, b[2] = {e->x2, e->y2};
  const double *pt[4][3] = {{c1, a, b}, {c2, a, b}, {a, c1, c2}, {b, c1, c2}};
  /* The path moves where its ends differ, whatever its squared length rounds
   * to, and the position of an edge end along it is read on that squared
   * length where it is a normal double, exactly otherwise */
  const bool moves = (cx1 != cx2 || cy1 != cy2);
  double dcx = cx2 - cx1, dcy = cy2 - cy1, l2 = dcx * dcx + dcy * dcy;
  const bool normal = l2 >= DBL_MIN && l2 <= DBL_MAX;
  double cand[4], t[4];
  t[0] = 0.0;
  t[1] = 1.0;
  t[2] = ! moves ? 0.0 : (normal ?
    linesegm_param(cx1, cy1, cx2, cy2, l2, a[0], a[1]) :
    linesegm_param_wide(c1, c2, a));
  t[3] = ! moves ? 0.0 : (normal ?
    linesegm_param(cx1, cy1, cx2, cy2, l2, b[0], b[1]) :
    linesegm_param_wide(c1, c2, b));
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
      *argt = t[w];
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
    *argt = t[w];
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
      return dist_moving_segment(cx1, cy1, cx2, cy2, e, NULL) - r;
    }
    double clear = fmin(
      fmin(point_segment_distance_offset_exact(c1, a, b, 2, r),
        point_segment_distance_offset_exact(c2, a, b, 2, r)),
      fmin(point_segment_distance_offset_exact(a, c1, c2, 2, r),
        point_segment_distance_offset_exact(b, c1, c2, 2, r)));
    if (clear > 0.0)
      return clear;
  }
  return dist_moving_segment(cx1, cy1, cx2, cy2, e, NULL) - r;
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
  bool point = (a[0] == b[0] && a[1] == b[1]);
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
  if (! point_segment_bounds(cx1, cy1, e->x1, e->y1, e->x2, e->y2, r, &l[0],
        &h[0]) ||
      ! point_segment_bounds(cx2, cy2, e->x1, e->y1, e->x2, e->y2, r, &l[1],
        &h[1]) ||
      ! point_segment_bounds(e->x1, e->y1, cx1, cy1, cx2, cy2, r, &l[2],
        &h[2]) ||
      ! point_segment_bounds(e->x2, e->y2, cx1, cy1, cx2, cy2, r, &l[3],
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
  bool point = (a[0] == b[0] && a[1] == b[1]);
  double l = DBL_MAX, h = DBL_MAX;
  if (! point)
  {
    IntersectResult meet = linesegm_intersect(cx1, cy1, cx2, cy2, e->x1,
      e->y1, e->x2, e->y2);
    if (meet.type != INTERSECT_NONE)
      return false;
    double l1, h1, l2, h2;
    if (! point_segment_bounds(cx1, cy1, a[0], a[1], b[0], b[1], r1, &l1,
          &h1) ||
        ! point_segment_bounds(cx2, cy2, a[0], a[1], b[0], b[1], r2, &l2,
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

static double
dist_segm_edge_mindist_below(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e, double below)
{
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double dr = r2 - r1;
  const double ax = e->x1, ay = e->y1, bx = e->x2, by = e->y2;
  const double ux = bx - ax, uy = by - ay;
  const double l2 = ux * ux + uy * uy;

  /* A centre at rest and a point, a degenerate edge, are a pair of points */
  if (dcx == 0.0 && dcy == 0.0 && ax == bx && ay == by)
    return dist_rest_point(cx1, cy1, r1, r2, ax, ay, NULL);
  /* A centre at rest against a segment */
  if (dcx == 0.0 && dcy == 0.0)
    return dist_rest_segment(cx1, cy1, r1, r2, e, NULL);
  /* A point moving against the edge */
  if (r1 == 0.0 && r2 == 0.0)
    return dist_moving_segment(cx1, cy1, cx2, cy2, e, NULL);
  /* A circular buffer of constant radius moving against the edge */
  if (r1 == r2)
    return dist_moving_offset(cx1, cy1, cx2, cy2, e, r1);
  /* A circular buffer whose radius changes, clear of the edge */
  double clear = dist_moving_varying(cx1, cy1, cx2, cy2, e, r1, r2, below);
  if (clear > 0.0)
    return clear;

  /* The disc reaches the edge: the least below is not positive, which the
   * callers read to rank overlaps */

  /* Degenerate edge (a point): distance to that point over the whole t */
  if (l2 <= 1e-24)
  {
    double A = dcx * dcx + dcy * dcy;
    double B = 2.0 * ((cx1 - ax) * dcx + (cy1 - ay) * dcy);
    double C = (cx1 - ax) * (cx1 - ax) + (cy1 - ay) * (cy1 - ay);
    return fmin(dist_minfun(A, B, C, r1, dr, 0.0, 1.0), 0.0);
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

  double best = DBL_MAX;
  for (int k = 0; k + 1 < nb; k++)
  {
    double lo = bp[k], hi = bp[k + 1];
    if (hi - lo < 1e-15) continue;
    double mt = 0.5 * (lo + hi);
    double s = (s0 + s1 * mt) / l2;
    double A, B, C;
    if (s <= 0.0)
    {
      /* Closest to the edge start A */
      A = dcx * dcx + dcy * dcy;
      B = 2.0 * ((cx1 - ax) * dcx + (cy1 - ay) * dcy);
      C = (cx1 - ax) * (cx1 - ax) + (cy1 - ay) * (cy1 - ay);
    }
    else if (s >= 1.0)
    {
      /* Closest to the edge end B */
      A = dcx * dcx + dcy * dcy;
      B = 2.0 * ((cx1 - bx) * dcx + (cy1 - by) * dcy);
      C = (cx1 - bx) * (cx1 - bx) + (cy1 - by) * (cy1 - by);
    }
    else
    {
      /* Perpendicular distance: cross(c(t)-A, u) / |u| */
      double k0 = (cx1 - ax) * uy - (cy1 - ay) * ux;
      double k1 = dcx * uy - dcy * ux;
      A = k1 * k1 / l2;
      B = 2.0 * k0 * k1 / l2;
      C = k0 * k0 / l2;
    }
    double m = dist_minfun(A, B, C, r1, dr, lo, hi);
    if (m < best) best = m;
  }
  return fmin(best, 0.0);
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
  if (e->diameter)
  {
    /* The centre of the circle on a diameter is the middle of the diameter */
    a->wx = (e->sx - e->ex) / 2.0;
    a->wy = (e->sy - e->ey) / 2.0;
    a->radius = hypot(a->wx, a->wy);
    return;
  }
  POINT2D a1 = {e->sx, e->sy}, a2 = {e->mx, e->my}, a3 = {e->ex, e->ey};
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
  a->wx = e->sx - e->cx;
  a->wy = e->sy - e->cy;
  a->radius = e->radius;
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
  double xx = px - e->sx, xy = py - e->sy;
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
    return arc_contains_angle(e, atan2(py - e->cy, px - e->cx));
  double qn = (px - e->sx) * a->nx + (py - e->sy) * a->ny;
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
  double xx = cx1 - e->sx, xy = cy1 - e->sy;
  *c = xx * xx + xy * xy + 2.0 * (xx * a.wx + xy * a.wy);
  *b = 2.0 * (dcx * (xx + a.wx) + dcy * (xy + a.wy));
  return;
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
 * endpoint point-distance minimisations. Taking the minimum over the
 * angle-gated on-span candidates and the two endpoint candidates is exact.
 */
double
dist_segm_arc_mindist(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e)
{
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double dr = r2 - r1;
  const double px = e->cx, py = e->cy;
  const double A = dcx * dcx + dcy * dcy;
  const double B = 2.0 * ((cx1 - px) * dcx + (cy1 - py) * dcy);
  const double C = (cx1 - px) * (cx1 - px) + (cy1 - py) * (cy1 - py);

  double cand[8];
  int nc = 0;
  cand[nc++] = 0.0;
  cand[nc++] = 1.0;
  /* Circle crossings: the roots of the power of the moving centre */
  DistArc arc;
  dist_arc_init(e, &arc);
  {
    double b0, c0;
    dist_arc_power_coefs(cx1, cy1, dcx, dcy, e, &b0, &c0);
    if (fabs(A) > 1e-18)
    {
      double disc = b0 * b0 - 4.0 * A * c0;
      if (disc >= 0.0)
      {
        double sd = sqrt(disc);
        cand[nc++] = (-b0 + sd) / (2.0 * A);
        cand[nc++] = (-b0 - sd) / (2.0 * A);
      }
    }
    else if (fabs(b0) > 1e-18)
      cand[nc++] = -c0 / b0;
  }
  /* Vertex of Q (closest approach to the centre) */
  if (fabs(A) > 1e-18)
    cand[nc++] = -B / (2.0 * A);
  /* Stationary points of | sqrt(Q) - R | - r(t): (Q')^2 = 4 dr^2 Q */
  {
    const double dr_2 = dr * dr;
    double a2 = A * (A - dr_2);
    double a1 = B * (A - dr_2);
    double a0 = 0.25 * B * B - C * dr_2;
    if (fabs(a2) > 1e-18)
    {
      double disc = a1 * a1 - 4.0 * a2 * a0;
      if (disc >= 0.0)
      {
        double sd = sqrt(disc);
        cand[nc++] = (-a1 + sd) / (2.0 * a2);
        cand[nc++] = (-a1 - sd) / (2.0 * a2);
      }
    }
    else if (fabs(a1) > 1e-18)
      cand[nc++] = -a0 / a1;
  }

  double best = DBL_MAX;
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
    if (f < best) best = f;
  }
  /* Off-span regions are nearest to an arc endpoint: two point-distance
   * minimisations over the whole [0,1] (never under-estimate the true arc
   * distance, and equal it where an endpoint is the nearest arc point) */
  for (int ep = 0; ep < 2; ep++)
  {
    double ex = ep == 0 ? e->x1 : e->x2;
    double ey = ep == 0 ? e->y1 : e->y2;
    double Ae = A;
    double Be = 2.0 * ((cx1 - ex) * dcx + (cy1 - ey) * dcy);
    double Ce = (cx1 - ex) * (cx1 - ex) + (cy1 - ey) * (cy1 - ey);
    double m = dist_minfun(Ae, Be, Ce, r1, dr, 0.0, 1.0);
    if (m < best) best = m;
  }
  return best;
}

/**
 * @brief Like #dist_minfun but also returns the argument that attains the
 * minimum (clamped into [lo,hi])
 */
static double
dist_minfun_w(double A, double B, double C, double R0, double DR, double lo,
  double hi, double *argt)
{
  double cand[6];
  int nc = 0;
  cand[nc++] = lo;
  cand[nc++] = hi;
  double DR_2 = DR * DR;
  double a2 = A * (A - DR_2);
  double a1 = B * (A - DR_2);
  double a0 = 0.25 * B * B - C * DR_2;
  if (fabs(a2) > 1e-18)
  {
    double disc = a1 * a1 - 4.0 * a2 * a0;
    if (disc >= 0.0)
    {
      double sd = sqrt(disc);
      cand[nc++] = (-a1 + sd) / (2.0 * a2);
      cand[nc++] = (-a1 - sd) / (2.0 * a2);
    }
  }
  else if (fabs(a1) > 1e-18)
    cand[nc++] = -a0 / a1;
  /* Vertex of the quadratic under the root; in the perpendicular regime it is a
   * perfect square whose stationarity double root -B/(2A) rounds out above, so
   * add it explicitly (the instant the centre crosses the edge line). */
  if (fabs(A) > 1e-18)
    cand[nc++] = -B / (2.0 * A);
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
  *argt = bt;
  return best;
}

/**
 * @brief Minimum of [ dist(c(t), edge) - r(t) ] for t in [0,1] together
 * with the argument t that attains it (mirrors #dist_segm_edge_mindist)
 */
static double
dist_segm_edge_dt(double cx1, double cy1, double cx2, double cy2, double r1,
  double r2, const Edge *e, double *out_t)
{
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double dr = r2 - r1;
  const double ax = e->x1, ay = e->y1, bx = e->x2, by = e->y2;
  const double ux = bx - ax, uy = by - ay;
  const double l2 = ux * ux + uy * uy;
  /* A centre at rest and a point, a degenerate edge, are a pair of points */
  if (dcx == 0.0 && dcy == 0.0 && ax == bx && ay == by)
    return dist_rest_point(cx1, cy1, r1, r2, ax, ay, out_t);
  /* A centre at rest against a segment */
  if (dcx == 0.0 && dcy == 0.0)
    return dist_rest_segment(cx1, cy1, r1, r2, e, out_t);
  /* A point moving against the edge */
  if (r1 == 0.0 && r2 == 0.0)
    return dist_moving_segment(cx1, cy1, cx2, cy2, e, out_t);
  if (l2 <= 1e-24)
  {
    double A = dcx * dcx + dcy * dcy;
    double B = 2.0 * ((cx1 - ax) * dcx + (cy1 - ay) * dcy);
    double C = (cx1 - ax) * (cx1 - ax) + (cy1 - ay) * (cy1 - ay);
    return dist_minfun_w(A, B, C, r1, dr, 0.0, 1.0, out_t);
  }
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
  for (int i = 0; i < nb; i++)
    for (int j = i + 1; j < nb; j++)
      if (bp[j] < bp[i]) { double tmp = bp[i]; bp[i] = bp[j]; bp[j] = tmp; }
  double best = DBL_MAX, bt = 0.0;
  for (int k = 0; k + 1 < nb; k++)
  {
    double lo = bp[k], hi = bp[k + 1];
    if (hi - lo < 1e-15) continue;
    double mt = 0.5 * (lo + hi);
    double s = (s0 + s1 * mt) / l2;
    double A, B, C;
    if (s <= 0.0)
    {
      A = dcx * dcx + dcy * dcy;
      B = 2.0 * ((cx1 - ax) * dcx + (cy1 - ay) * dcy);
      C = (cx1 - ax) * (cx1 - ax) + (cy1 - ay) * (cy1 - ay);
    }
    else if (s >= 1.0)
    {
      A = dcx * dcx + dcy * dcy;
      B = 2.0 * ((cx1 - bx) * dcx + (cy1 - by) * dcy);
      C = (cx1 - bx) * (cx1 - bx) + (cy1 - by) * (cy1 - by);
    }
    else
    {
      double k0 = (cx1 - ax) * uy - (cy1 - ay) * ux;
      double k1 = dcx * uy - dcy * ux;
      A = k1 * k1 / l2;
      B = 2.0 * k0 * k1 / l2;
      C = k0 * k0 / l2;
    }
    double rt;
    double m = dist_minfun_w(A, B, C, r1, dr, lo, hi, &rt);
    if (m < best) { best = m; bt = rt; }
  }
  *out_t = bt;
  return best;
}

/**
 * @brief Like #dist_segm_arc_mindist but also returns the argument t that
 * attains the minimum (mirrors #dist_segm_edge_dt for arc edges)
 */
static double
dist_segm_arc_dt(double cx1, double cy1, double cx2, double cy2, double r1,
  double r2, const Edge *e, double *out_t)
{
  const double dcx = cx2 - cx1, dcy = cy2 - cy1;
  const double dr = r2 - r1;
  const double px = e->cx, py = e->cy;
  const double A = dcx * dcx + dcy * dcy;
  const double B = 2.0 * ((cx1 - px) * dcx + (cy1 - py) * dcy);
  const double C = (cx1 - px) * (cx1 - px) + (cy1 - py) * (cy1 - py);

  double cand[8];
  int nc = 0;
  cand[nc++] = 0.0;
  cand[nc++] = 1.0;
  /* Circle crossings: the roots of the power of the moving centre */
  DistArc arc;
  dist_arc_init(e, &arc);
  {
    double b0, c0;
    dist_arc_power_coefs(cx1, cy1, dcx, dcy, e, &b0, &c0);
    if (fabs(A) > 1e-18)
    {
      double disc = b0 * b0 - 4.0 * A * c0;
      if (disc >= 0.0)
      {
        double sd = sqrt(disc);
        cand[nc++] = (-b0 + sd) / (2.0 * A);
        cand[nc++] = (-b0 - sd) / (2.0 * A);
      }
    }
    else if (fabs(b0) > 1e-18)
      cand[nc++] = -c0 / b0;
  }
  /* Vertex of Q (closest approach to the centre) */
  if (fabs(A) > 1e-18)
    cand[nc++] = -B / (2.0 * A);
  /* Stationary points of | sqrt(Q) - R | - r(t): (Q')^2 = 4 dr^2 Q */
  {
    const double dr_2 = dr * dr;
    double a2 = A * (A - dr_2);
    double a1 = B * (A - dr_2);
    double a0 = 0.25 * B * B - C * dr_2;
    if (fabs(a2) > 1e-18)
    {
      double disc = a1 * a1 - 4.0 * a2 * a0;
      if (disc >= 0.0)
      {
        double sd = sqrt(disc);
        cand[nc++] = (-a1 + sd) / (2.0 * a2);
        cand[nc++] = (-a1 - sd) / (2.0 * a2);
      }
    }
    else if (fabs(a1) > 1e-18)
      cand[nc++] = -a0 / a1;
  }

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
    double Be = 2.0 * ((cx1 - ex) * dcx + (cy1 - ey) * dcy);
    double Ce = (cx1 - ex) * (cx1 - ex) + (cy1 - ey) * (cy1 - ey);
    double rt;
    double m = dist_minfun_w(A, Be, Ce, r1, dr, 0.0, 1.0, &rt);
    if (m < best) { best = m; bt = rt; }
  }
  *out_t = bt;
  return best;
}

/**
 * @brief Closest point on edge @p e to (px,py)
 * @details The closest point is the foot of the perpendicular at the
 * parameter `((p - a) . u) / (u . u)` of the edge `u = b - a`, clamped to
 * [0, 1], a point the function constructs. A degenerate edge is a point,
 * exactly. The parameter is a ratio, so the differences are first scaled by a
 * quarter where one of them overflows, and then `u` and `w` each by the power
 * of two that brings its largest component near one, all exact, so neither
 * the dot product nor the squared length overflows or underflows however far
 * apart the magnitudes of `u` and `w` are; the quotient is scaled back by the
 * ratio of the two powers, which leaves it the same double wherever the
 * unscaled products are in range. The point is `(1 - s) a + s b` where the
 * edge itself overflows
 */
static void
dist_geom_closest_on_edge(double px, double py, const Edge *e,
  double *qx, double *qy)
{
  double ax = e->x1, ay = e->y1, bx = e->x2, by = e->y2;
  if (ax == bx && ay == by) { *qx = ax; *qy = ay; return; }
  double ux = bx - ax, uy = by - ay, wx = px - ax, wy = py - ay;
  bool overflow = ! isfinite(ux) || ! isfinite(uy) || ! isfinite(wx) ||
    ! isfinite(wy);
  if (overflow)
  {
    ux = bx / 4.0 - ax / 4.0; uy = by / 4.0 - ay / 4.0;
    wx = px / 4.0 - ax / 4.0; wy = py / 4.0 - ay / 4.0;
  }
  int ku, kw;
  (void) frexp(fmax(fabs(ux), fabs(uy)), &ku);
  (void) frexp(fmax(fabs(wx), fabs(wy)), &kw);
  ux = ldexp(ux, - ku); uy = ldexp(uy, - ku);
  wx = ldexp(wx, - kw); wy = ldexp(wy, - kw);
  double s = ldexp((wx * ux + wy * uy) / (ux * ux + uy * uy), kw - ku);
  if (s < 0.0) s = 0.0;
  if (s > 1.0) s = 1.0;
  if (overflow)
  {
    *qx = (1.0 - s) * ax + s * bx;
    *qy = (1.0 - s) * ay + s * by;
  }
  else
  {
    *qx = ax + s * (bx - ax);
    *qy = ay + s * (by - ay);
  }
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
  double vx = px - e->cx, vy = py - e->cy;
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
 * @brief Squared distance from a point to a 2D segment
 */
static inline double
dist_pt_seg_dist2(double px, double py, double ax, double ay, double bx,
  double by)
{
  double abx = bx - ax, aby = by - ay;
  double l2 = abx * abx + aby * aby;
  double t = (l2 > 0.0) ? ((px - ax) * abx + (py - ay) * aby) / l2 : 0.0;
  t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
  double ex = px - (ax + t * abx), ey = py - (ay + t * aby);
  return ex * ex + ey * ey;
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
  double m = dist_pt_seg_dist2(ax, ay, cx, cy, dx, dy);
  double v;
  v = dist_pt_seg_dist2(bx, by, cx, cy, dx, dy); if (v < m) m = v;
  v = dist_pt_seg_dist2(cx, cy, ax, ay, bx, by); if (v < m) m = v;
  v = dist_pt_seg_dist2(dx, dy, ax, ay, bx, by); if (v < m) m = v;
  return m;
}

/**
 * @brief Return the squared distance between two axis-aligned boxes, zero when
 * they overlap
 * @details A box contains what it bounds, so this is a lower bound on the
 * distance between the two bounded objects: the geometry, one of its edge
 * buckets or one of its edges on one side, and the box swept by a capsule unit
 * on the other. A lower bound that reaches the running minimum leaves nothing
 * inside the box able to improve it, which is what the three prune levels of
 * the two traversals below test.
 */
static double
box2d_distance_sqr(double axmin, double aymin, double axmax, double aymax,
  double bxmin, double bymin, double bxmax, double bymax)
{
  double dx = fmax(fmax(axmin - bxmax, bxmin - axmax), 0.0);
  double dy = fmax(fmax(aymin - bymax, bymin - aymax), 0.0);
  return dx * dx + dy * dy;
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
 * @brief Keep in a running minimum only the units and edges whose lower bound
 * lies below its upper bound
 * @details A unit and edge whose lower bound is at or above the upper bound
 * of the least cannot be less than it, and the double of the least is then at
 * most its distance, rounding being monotone
 */
static void
dist_nad_prune(DistNad *n)
{
  int k = 0;
  for (int i = 0; i < n->ncand; i++)
    if (n->cand[i].lo < n->best)
      n->cand[k++] = n->cand[i];
  n->ncand = k;
  return;
}

/**
 * @brief Return the least of a running minimum, reading exactly the units and
 * edges it holds by their bounds
 * @details The answer of the search: the double nearest the least of the
 * exact distances of the units read, each the value #dist_segm_edge_mindist
 * answers. A running minimum holds the least exact distance it has read and
 * the units and edges whose bounds reach below it, which are read exactly
 * here, as #dist_shortline_exact constructs exactly the line of the witness a
 * shortest-line search ends on
 */
double
dist_nad_exact(DistNad *n)
{
  for (int i = 0; i < n->ncand; i++)
  {
    const DistNadCand *c = &n->cand[i];
    double m = dist_segm_edge_mindist(c->cx1, c->cy1, c->cx2, c->cy2, c->r1,
      c->r2, c->e);
    if (m < n->exact)
      n->exact = m;
  }
  n->ncand = 0;
  n->best = n->exact;
  return n->best;
}

/**
 * @brief Update a running minimum with the exact distance of a unit to an edge
 * @details A distance not below the upper bound of the least cannot be less
 * than it; one below it is the least exact distance read and the upper bound,
 * and the units and edges held whose lower bound it does not exceed are
 * dropped (#dist_nad_prune)
 */
static void
dist_nad_offer(DistNad *n, double m)
{
  if (m >= n->best)
    return;
  n->best = n->exact = m;
  dist_nad_prune(n);
  return;
}

/**
 * @brief Update a running minimum with the bounds of the distance of a unit
 * to an edge
 * @details Bounds at or above the upper bound of the least cannot lower it.
 * Bounds below it are held with the unit and the edge, their upper bound
 * lowering that of the least, and read exactly only if they still reach below
 * it when the search ends (#dist_nad_exact): two units meeting at an instant
 * reach an edge at the same distance there, so their bounds overlap, and
 * holding both leaves the exact comparison to the end. A full running
 * minimum reads those it holds exactly first. Every exact distance read is
 * the one #dist_segm_edge_mindist answers, so the least is the least of
 * those, whichever order the units come in
 */
static void
dist_nad_offer_bounds(DistNad *n, double lo, double hi, double cx1,
  double cy1, double cx2, double cy2, double r1, double r2, const Edge *e)
{
  if (lo >= n->best)
    return;
  if (n->ncand == DIST_NAD_NCAND)
  {
    dist_nad_exact(n);
    if (lo >= n->best)
      return;
  }
  DistNadCand *c = &n->cand[n->ncand++];
  c->lo = lo; c->hi = hi;
  c->cx1 = cx1; c->cy1 = cy1; c->r1 = r1;
  c->cx2 = cx2; c->cy2 = cy2; c->r2 = r2;
  c->e = e;
  if (hi < n->best)
  {
    n->best = hi;
    dist_nad_prune(n);
  }
  return;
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
 * @return false for an arc, where a bound declines, or where the disc may
 * reach the edge, which leaves the edge to the exact kernels
 */
static bool
dist_unit_nad_bounds(double cx1, double cy1, double cx2, double cy2,
  double r1, double r2, const Edge *e, double below, double *lo, double *hi)
{
  if (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC)
    return false;
  bool bounded;
  if (cx1 == cx2 && cy1 == cy2)
    bounded = dist_rest_bounds(cx1, cy1, r1, r2, e, lo, hi);
  else if (r1 == r2)
    bounded = dist_moving_bounds(cx1, cy1, cx2, cy2, r1, e, lo, hi);
  else
    bounded = dist_varying_bounds(cx1, cy1, cx2, cy2, r1, r2, e, below, lo,
      hi);
  return bounded && *lo > 0.0;
}

/**
 * @brief Update the running minimum with a unit whose centre rests, against a
 * geometry of more than one edge (#dist_segm_nad)
 * @details The running minimum holds a least it has not read exactly by its
 * bounds and the unit and edge that reach it, as #dist_shortline_exact
 * constructs exactly only the line of the witness the search ends on
 */
static void
dist_rest_nad(double cx, double cy, double r1, double r2, const DistGeom *g,
  DistNad *n, double thr2, double rmax)
{
  /* A centre at rest ranks its straight edges by the bounds of
   * #dist_rest_bounds and offers only those whose lower bound reaches below
   * every upper bound and the running minimum: the least exact distance is
   * among them, so the minimum is the one the exact distance of every edge
   * gives. The least upper bound bounds the minimum, so it tightens the prune
   * as the running minimum does. Each caller clamps the minimum at zero, so
   * an edge the disc reaches is read exactly at once, as the scan stops
   * there. A geometry of one edge has nothing to rank, and an edge beyond the
   * room kept for them is read exactly at once too */
  int cand[DIST_REST_NCAND];
  double candlo[DIST_REST_NCAND], candhi[DIST_REST_NCAND];
  int ncand = 0;
  double hibest = DBL_MAX;
  /* Bucket bounding-volume hierarchy: skip whole buckets of edges that are
   * farther than the running minimum, then the per-edge prune within a bucket */
  for (int b = 0; b < g->nbk && n->best > 0.0; b++)
  {
    const DistBucket *bk = &g->bks[b];
    if (n->best != DBL_MAX || hibest != DBL_MAX)
    {
      if (box2d_distance_sqr(bk->xmin, bk->ymin, bk->xmax, bk->ymax,
          cx, cy, cx, cy) >= thr2)
        continue;
    }
    int e = bk->start + bk->n;
    for (int k = bk->start; k < e && n->best > 0.0; k++)
    {
      const Edge *ed = &g->segs[k];
      bool arc = (ed->etype == EDGE_LINEARC || ed->etype == EDGE_POLYARC);
      if (n->best != DBL_MAX || hibest != DBL_MAX)
      {
        if (box2d_distance_sqr(ed->xmin, ed->ymin, ed->xmax, ed->ymax,
          cx, cy, cx, cy) >= thr2)
          continue;
        /* The same lower bound read on the exact centre segment instead of its
         * box, which rejects the survivors the box levels leave. A box bounds a
         * diagonal segment loosely, so the two levels differ at every radius,
         * the zero radius included: there the centre segment is the unit itself
         * and the bound it gives is the unit's exact distance to the edge. */
        if (! arc && dist_edge_radius_prune(cx, cy, cx, cy, ed, thr2))
          continue;
      }
      double lo, hi;
      if (! arc && dist_rest_bounds(cx, cy, r1, r2, ed, &lo, &hi))
      {
        if (lo >= n->best || lo > hibest)
          continue;
        if (hi >= 0.0 && ncand < DIST_REST_NCAND)
        {
          cand[ncand] = k;
          candlo[ncand] = lo;
          candhi[ncand++] = hi;
          if (hi < hibest)
          {
            hibest = hi;
            thr2 = dist_unit_thr2(fmin(n->best, hibest), rmax);
          }
          continue;
        }
      }
      double old = n->best;
      dist_nad_offer(n, arc ?
        dist_segm_arc_mindist(cx, cy, cx, cy, r1, r2, ed) :
        dist_segm_edge_mindist(cx, cy, cx, cy, r1, r2, ed));
      if (n->best < old)
        thr2 = dist_unit_thr2(fmin(n->best, hibest), rmax);
    }
  }
  /* The edges that may still give the minimum, each by its bounds where the
   * disc stands clear of it and exactly where it may reach it */
  for (int i = 0; i < ncand && n->best > 0.0; i++)
  {
    if (candlo[i] >= n->best || candlo[i] > hibest)
      continue;
    const Edge *ed = &g->segs[cand[i]];
    if (candlo[i] > 0.0)
      dist_nad_offer_bounds(n, candlo[i], candhi[i], cx, cy, cx, cy, r1, r2,
        ed);
    else
      dist_nad_offer(n, dist_segm_edge_mindist(cx, cy, cx, cy, r1, r2, ed));
  }
}

/**
 * @brief Update the running minimum with one swept-capsule unit (the centre
 * moves from c1 to c2 with radius r1 to r2; a stationary disk has c1 == c2)
 */
void
dist_segm_nad(double cx1, double cy1, double r1, double cx2, double cy2,
  double r2, const DistGeom *g, DistNad *n)
{
  double cxmin = fmin(cx1, cx2);
  double cxmax = fmax(cx1, cx2);
  double cymin = fmin(cy1, cy2);
  double cymax = fmax(cy1, cy2);
  double rmax = fmax(r1, r2);
  double thr2 = (n->best == DBL_MAX) ? 0.0 : dist_unit_thr2(n->best, rmax);
  /* Coarse branch-and-bound prune: the distance between this unit's centre
   * bounding box and the geometry's overall bounding box, minus the unit's
   * largest radius, is a lower bound on the unit's nearest approach (a box
   * contains its geometry, and every point of the unit lies within that radius
   * of the centre segment). If that lower bound already reaches the running
   * minimum, no edge can improve it, so the point-in-polygon test and the whole
   * per-edge loop are skipped. A segment whose centre is inside a polygon
   * overlaps the geometry bounding box, giving a zero box distance, so it is
   * never wrongly pruned. */
  if (n->best != DBL_MAX)
  {
    if (box2d_distance_sqr(g->xmin, g->ymin, g->xmax, g->ymax,
        cxmin, cymin, cxmax, cymax) >= thr2)
      return;
  }
  if (g->has_poly)
  {
    bool in1 = dist_geom_point_inside(cx1, cy1, g);
    bool in2 = (cx2 == cx1 && cy2 == cy1) ? in1 :
      dist_geom_point_inside(cx2, cy2, g);
    if (in1 || in2)
    {
      dist_nad_offer(n, 0.0);
      return;
    }
  }
  /* A centre at rest against more than one edge ranks the edges first
   * (#dist_rest_nad) */
  if (cx1 == cx2 && cy1 == cy2 && g->n > 1)
  {
    dist_rest_nad(cx1, cy1, r1, r2, g, n, thr2, rmax);
    return;
  }
  /* Bucket bounding-volume hierarchy: skip whole buckets of edges that are
   * farther than the running minimum, then the per-edge prune within a bucket */
  for (int b = 0; b < g->nbk && n->best > 0.0; b++)
  {
    const DistBucket *bk = &g->bks[b];
    if (n->best != DBL_MAX)
    {
      if (box2d_distance_sqr(bk->xmin, bk->ymin, bk->xmax, bk->ymax,
          cxmin, cymin, cxmax, cymax) >= thr2)
        continue;
    }
    int e = bk->start + bk->n;
    for (int k = bk->start; k < e && n->best > 0.0; k++)
    {
      const Edge *ed = &g->segs[k];
      if (n->best != DBL_MAX)
      {
        if (box2d_distance_sqr(ed->xmin, ed->ymin, ed->xmax, ed->ymax,
          cxmin, cymin, cxmax, cymax) >= thr2)
          continue;
        /* The same lower bound read on the exact centre segment instead of its
         * box, which rejects the survivors the box levels leave. A box bounds a
         * diagonal segment loosely, so the two levels differ at every radius,
         * the zero radius included: there the centre segment is the unit itself
         * and the bound it gives is the unit's exact distance to the edge. */
        if (! (ed->etype == EDGE_LINEARC || ed->etype == EDGE_POLYARC) &&
            dist_edge_radius_prune(cx1, cy1, cx2, cy2, ed, thr2))
          continue;
      }
      /* An edge the disc stands clear of is offered by its bounds, and read
       * exactly only where they overlap those of the least
       * (#dist_nad_offer_bounds) */
      double old = n->best, lo, hi;
      if (dist_unit_nad_bounds(cx1, cy1, cx2, cy2, r1, r2, ed, n->best, &lo,
          &hi))
        dist_nad_offer_bounds(n, lo, hi, cx1, cy1, cx2, cy2, r1, r2, ed);
      else
        dist_nad_offer(n,
          (ed->etype == EDGE_LINEARC || ed->etype == EDGE_POLYARC) ?
          dist_segm_arc_mindist(cx1, cy1, cx2, cy2, r1, r2, ed) :
          dist_segm_edge_mindist_below(cx1, cy1, cx2, cy2, r1, r2, ed,
            n->best));
      if (n->best < old)
        thr2 = dist_unit_thr2(n->best, rmax);
    }
  }
}

/**
 * @brief Update the witness with one swept-capsule unit against the geometry
 * @details The unit is pruned by the bucket bounding-volume hierarchy. The
 * centre moves from c1 to c2 with radius r1 to r2; a stationary disk has
 * c1 == c2.
 */
void
dist_segm_shortestline(double cx1, double cy1, double r1, double cx2,
  double cy2, double r2, const DistGeom *g, DistShortLine *w)
{
  if (w->set && w->d <= 0.0)
    return;
  double cxmin = fmin(cx1, cx2);
  double cxmax = fmax(cx1, cx2);
  double cymin = fmin(cy1, cy2);
  double cymax = fmax(cy1, cy2);
  double rmax = fmax(r1, r2);
  double thr2 = w->set ? dist_unit_thr2(w->d, rmax) : 0.0;
  /* Coarse branch-and-bound prune: the centre bounding box to geometry bounding
   * box distance, minus the unit's largest radius, is a lower bound on this
   * unit's nearest approach, so once it reaches the running witness distance no
   * edge can improve the shortest line. A unit whose centre is inside a polygon
   * overlaps the geometry box (zero box distance), so it is never wrongly
   * pruned. */
  if (w->set)
  {
    if (box2d_distance_sqr(g->xmin, g->ymin, g->xmax, g->ymax,
        cxmin, cymin, cxmax, cymax) >= thr2)
      return;
  }
  /* A centre inside a polygon means the swept region overlaps it: the shortest
   * line is a zero-length line at that interior point (mirrors the
   * nearest-approach interior short-circuit) */
  if (g->has_poly)
  {
    bool in1 = dist_geom_point_inside(cx1, cy1, g);
    bool in2 = (cx2 == cx1 && cy2 == cy1) ? in1 :
      dist_geom_point_inside(cx2, cy2, g);
    if (in1 || in2)
    {
      double ix = in1 ? cx1 : cx2, iy = in1 ? cy1 : cy2;
      w->d = 0.0; w->px = ix; w->py = iy; w->qx = ix; w->qy = iy;
      w->set = true;
      w->rest = false;
      return;
    }
  }
  /* Bucket bounding-volume hierarchy: skip whole buckets of edges that are
   * farther than the running witness distance, then the per-edge prune within
   * a bucket */
  for (int b = 0; b < g->nbk && ! (w->set && w->d <= 0.0); b++)
  {
    const DistBucket *bk = &g->bks[b];
    if (w->set)
    {
      if (box2d_distance_sqr(bk->xmin, bk->ymin, bk->xmax, bk->ymax,
          cxmin, cymin, cxmax, cymax) >= thr2)
        continue;
    }
    int elast = bk->start + bk->n;
    for (int k = bk->start; k < elast && ! (w->set && w->d <= 0.0); k++)
    {
      const Edge *e = &g->segs[k];
      if (w->set)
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
      double m = (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC) ?
        dist_segm_arc_dt(cx1, cy1, cx2, cy2, r1, r2, e, &t) :
        dist_segm_edge_dt(cx1, cy1, cx2, cy2, r1, r2, e, &t);
      if (! w->set || m < w->d)
      {
        double ccx = cx1 + (cx2 - cx1) * t;
        double ccy = cy1 + (cy2 - cy1) * t;
        double qx, qy;
        if ((e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC))
          dist_geom_closest_on_arc(ccx, ccy, e, &qx, &qy);
        else
          dist_geom_closest_on_edge(ccx, ccy, e, &qx, &qy);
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
           e->etype == EDGE_POLYSEG) && ! e->from && ! e->to;
        if (w->rest)
        {
          w->cx = cx1; w->cy = cy1; w->r = r1;
          w->ax = e->x1; w->ay = e->y1; w->bx = e->x2; w->by = e->y2;
        }
        thr2 = dist_unit_thr2(m, rmax);
      }
    }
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
 * to a geometry of straight edges, not empty, or NULL for a geometry of
 * another type
 * @details A unit at rest asks one question of the geometry, so it reads the
 * coordinates in place (#geom_distance2d_disc_witness) instead of paying for
 * the edges and the bucket hierarchy of #dist_geom_build, which a moving
 * value reads over its many units. The segment that answers the distance
 * gives the line, each end the double nearest its exact value
 * (#point_segment_shortestline_exact); a centre inside a polygon gives the
 * line of no length at the centre, and a disc meeting the geometry the line
 * of no length at its nearest point, as #dist_segm_shortestline gives them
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
 * @brief Update the witness with one swept-capsule unit against the geometry
 * @details The unit is pruned by the bucket bounding-volume hierarchy. The
 * centre moves from c1 to c2 with radius r1 to r2 over the time span t1 to t2;
 * a stationary disc has c1 == c2 and t1 == t2. The function mirrors
 * #dist_segm_shortestline.
 */
void
dist_segm_nai(double cx1, double cy1, double r1, TimestampTz t1, double cx2,
  double cy2, double r2, TimestampTz t2, const DistGeom *g, DistNai *w)
{
  if (w->set && w->d <= 0.0)
    return;
  double cxmin = fmin(cx1, cx2);
  double cxmax = fmax(cx1, cx2);
  double cymin = fmin(cy1, cy2);
  double cymax = fmax(cy1, cy2);
  double rmax = fmax(r1, r2);
  double thr2 = w->set ? dist_unit_thr2(w->d, rmax) : 0.0;
  /* Coarse branch-and-bound prune: the centre bounding box to geometry bounding
   * box distance, minus the unit's largest radius, is a lower bound on this
   * unit's nearest approach, so once it reaches the running witness distance no
   * edge can improve it */
  if (w->set)
  {
    if (box2d_distance_sqr(g->xmin, g->ymin, g->xmax, g->ymax,
        cxmin, cymin, cxmax, cymax) >= thr2)
      return;
  }
  /* A centre inside a polygon means the swept region overlaps it: the nearest
   * approach distance is zero, recorded at the earliest inside endpoint */
  if (g->has_poly)
  {
    bool in1 = dist_geom_point_inside(cx1, cy1, g);
    bool in2 = (cx2 == cx1 && cy2 == cy1) ? in1 :
      dist_geom_point_inside(cx2, cy2, g);
    if (in1 || in2)
    {
      w->d = 0.0; w->t = in1 ? t1 : t2; w->set = true;
      return;
    }
  }
  /* Bucket bounding-volume hierarchy: skip whole buckets of edges that are
   * farther than the running witness distance, then the per-edge prune */
  for (int b = 0; b < g->nbk && ! (w->set && w->d <= 0.0); b++)
  {
    const DistBucket *bk = &g->bks[b];
    if (w->set)
    {
      if (box2d_distance_sqr(bk->xmin, bk->ymin, bk->xmax, bk->ymax,
          cxmin, cymin, cxmax, cymax) >= thr2)
        continue;
    }
    int elast = bk->start + bk->n;
    for (int k = bk->start; k < elast && ! (w->set && w->d <= 0.0); k++)
    {
      const Edge *e = &g->segs[k];
      if (w->set)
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
      double tf;
      double m = (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC) ?
        dist_segm_arc_dt(cx1, cy1, cx2, cy2, r1, r2, e, &tf) :
        dist_segm_edge_dt(cx1, cy1, cx2, cy2, r1, r2, e, &tf);
      /* Strict improvement keeps the earliest timestamp among equal minima
       * (the units are visited in time order) */
      if (! w->set || m < w->d)
      {
        if (tf < 0.0) tf = 0.0; else if (tf > 1.0) tf = 1.0;
        w->d = m;
        w->t = t1 + (TimestampTz) ((double) (t2 - t1) * tf);
        w->set = true;
        thr2 = dist_unit_thr2(m, rmax);
        /* Overlap: the distance cannot drop below zero, so stop refining */
        if (m <= 0.0)
          return;
      }
    }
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
        POINT3DZ a, b, closest;
        getPoint3dz_p(lwline->points, 0, &a);
        getPoint3dz_p(lwline->points, 1, &b);
        *fraction = closest_point3dz_on_segment_ratio(&dl.p1, &a, &b, &closest);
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
        POINT2D closest;
        *fraction = closest_point2d_on_segment_ratio(&dl.p1,
          getPoint2d_cp(lwline->points, 0), getPoint2d_cp(lwline->points, 1),
          &closest);
      }
    }
  }
  return result;
}

/*****************************************************************************
 * Temporal distance
 *****************************************************************************/

/**
 * @brief Set the coordinates of a point, as #datum_pt_distance2d and
 * #datum_pt_distance3d read them
 */
static void
point_coords_get(Datum point, int ndims, double *c)
{
  if (ndims == 3)
  {
    const POINT3DZ *p = DATUM_POINT3DZ_P(point);
    c[0] = p->x; c[1] = p->y; c[2] = p->z;
    return;
  }
  const POINT2D *p = DATUM_POINT2D_P(point);
  c[0] = p->x; c[1] = p->y;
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
  double fraction = (double) geogpointsegm_closest(start, end, point);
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
    int64 m;
    if (point_segment_nearest_microsecond(q, a, b, ndims,
        (int64) (inst2->t - inst1->t), &m))
      instants[n++] = tinstant_make(Float8GetDatum(
        point_segment_distance_offset_exact(q, a, b, ndims, 0.0)), T_TFLOAT,
        inst1->t + (TimestampTz) m);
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
 * @param[out] result Instant with the minimum distance
 * @return Minimum distance
 */
static double
nai_tgeoseq_discstep_geo_iter(const TSequence *seq, const LWGEOM *geo,
  const DistEarth *earth, double mindist, const TInstant **result)
{
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    double dist;
    if (earth && tpoint_type(seq->temptype))
    {
      const POINT2D *p = DATUM_POINT2D_P(tinstant_value_p(inst));
      dist = geog_edge_distance_fraction(p, p, earth, mindist, NULL);
    }
    else
    {
      const GSERIALIZED *gs = DatumGetGserializedP(tinstant_value_p(inst));
      LWGEOM *point = lwgeom_from_gserialized(gs);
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
    mindist = nai_tgeoseq_discstep_geo_iter(TSEQUENCESET_SEQ_N(ss, i), geo,
      earth, mindist, &inst);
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
  if (earth)
    dist = geog_edge_distance_fraction(DATUM_POINT2D_P(value1),
      DATUM_POINT2D_P(value2), earth, bound, &fraction);
  /* Constant segment */
  else if (datum_point_eq(value1, value2))
  {
    GSERIALIZED *gs = DatumGetGserializedP(value1);
    LWGEOM *point = lwgeom_from_gserialized(gs);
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
 * @param[out] t Timestamp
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
  /* The closest point may be at an exclusive bound */
  Datum value;
  tsequence_value_at_timestamptz(seq, t, false, &value);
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
  for (int i = 0; i < ss->count; i++)
  {
    TimestampTz t1;
    double dist = nai_tpointseq_linear_geo_iter(TSEQUENCESET_SEQ_N(ss, i), geo,
      earth, mindist, &t1);
    if (dist < mindist)
    {
      mindist = dist;
      t = t1;
    }
    if (mindist == 0.0)
      break;
  }
  /* The closest point may be at an exclusive bound. */
  Datum value;
  tsequenceset_value_at_timestamptz(ss, t, false, &value);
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
bool
dist_geom_build(const GSERIALIZED *gs, DistGeom *g)
{
  if (! dist_geom_decompose(gs, g))
    return false;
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
  /* The kernels read the edges in the order of the buckets */
  meos_array_destroy(g->edges);
  g->edges = NULL;
  g->segs = sorted;
  return true;
}

/**
 * @brief Free the segments and bucket hierarchy of a geometry decomposition
 */
void
dist_geom_free(DistGeom *g)
{
  if (g->bks) pfree((void *) g->bks);
  if (g->edges)
    meos_array_destroy(g->edges);
  else if (g->segs)
    pfree((void *) g->segs);
  if (g->face) pfree(g->face);
  if (g->state) pfree(g->state);
  if (g->touched) pfree(g->touched);
}

/**
 * @brief Point of a temporal point instant as a 2D point
 */
static const POINT2D *
tgeoinst_point2d(const TInstant *inst)
{
  return GSERIALIZED_POINT2D_P(DatumGetGserializedP(tinstant_value_p(inst)));
}

/*****************************************************************************/

/**
 * @brief Visit a unit of a temporal value read as discs: the centre moves
 * from (x1,y1) to (x2,y2) and the radius from r1 to r2 over the time span t1
 * to t2, a disc at rest having equal ends
 * @return Whether the walk goes on
 */
typedef bool (*DistUnitVisit)(void *w, double x1, double y1, double r1,
  TimestampTz t1, double x2, double y2, double r2, TimestampTz t2,
  const DistGeom *g);

/**
 * @brief Visit the units of a sequence read as discs: each instant at rest
 * where the sequence has one instant or is not linear, each segment otherwise
 * @return Whether the walk goes on
 */
static bool
dist_tseq_units(const TSequence *seq, DistInstDisc disc, const DistGeom *g,
  DistUnitVisit visit, void *w)
{
  double x1, y1, r1, x2, y2, r2;
  bool go = true;
  if (seq->count == 1 || ! MEOS_FLAGS_LINEAR_INTERP(seq->flags))
  {
    for (int i = 0; i < seq->count && go; i++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, i);
      disc(inst, &x1, &y1, &r1);
      go = visit(w, x1, y1, r1, inst->t, x1, y1, r1, inst->t, g);
    }
    return go;
  }
  const TInstant *i1 = TSEQUENCE_INST_N(seq, 0);
  disc(i1, &x1, &y1, &r1);
  for (int i = 1; i < seq->count && go; i++)
  {
    const TInstant *i2 = TSEQUENCE_INST_N(seq, i);
    disc(i2, &x2, &y2, &r2);
    go = visit(w, x1, y1, r1, i1->t, x2, y2, r2, i2->t, g);
    i1 = i2; x1 = x2; y1 = y2; r1 = r2;
  }
  return go;
}

/**
 * @brief Visit the units of a temporal value read as discs, in time order,
 * until the visit stops the walk (#dist_tseq_units)
 */
static void
dist_temporal_units(const Temporal *temp, DistInstDisc disc,
  const DistGeom *g, DistUnitVisit visit, void *w)
{
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
  {
    const TInstant *inst = (const TInstant *) temp;
    double x, y, r;
    disc(inst, &x, &y, &r);
    visit(w, x, y, r, inst->t, x, y, r, inst->t, g);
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
static bool
dist_nad_visit(void *w, double x1, double y1, double r1,
  TimestampTz t1 UNUSED, double x2, double y2, double r2,
  TimestampTz t2 UNUSED, const DistGeom *g)
{
  DistNad *n = (DistNad *) w;
  dist_segm_nad(x1, y1, r1, x2, y2, r2, g, n);
  return n->best > 0.0;
}

/* The visit of #dist_temporal_nai: the running witness, until it meets */
static bool
dist_nai_visit(void *w, double x1, double y1, double r1, TimestampTz t1,
  double x2, double y2, double r2, TimestampTz t2, const DistGeom *g)
{
  DistNai *n = (DistNai *) w;
  dist_segm_nai(x1, y1, r1, t1, x2, y2, r2, t2, g, n);
  return ! (n->set && n->d <= 0.0);
}

/* The visit of #dist_temporal_shortestline: the running line, until it
 * meets */
static bool
dist_shortline_visit(void *w, double x1, double y1, double r1,
  TimestampTz t1 UNUSED, double x2, double y2, double r2,
  TimestampTz t2 UNUSED, const DistGeom *g)
{
  DistShortLine *l = (DistShortLine *) w;
  dist_segm_shortestline(x1, y1, r1, x2, y2, r2, g, l);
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
bool
dist_temporal_nad(const Temporal *temp, const GSERIALIZED *gs,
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
    bool found = dist_temporal_nad(t2, g2, disc, scale, undecomposed, result);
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
  DistNad n = {.best = DBL_MAX, .exact = DBL_MAX};
  dist_temporal_units(temp, disc, &g, &dist_nad_visit, &n);
  double best = dist_nad_exact(&n);
  dist_geom_free(&g);
  *result = best < 0.0 ? 0.0 : best;
  return true;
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
 * (#tgeoinst_point2d)
 */
static void
tpointinst_disc(const TInstant *inst, double *x, double *y, double *r)
{
  const POINT2D *p = tgeoinst_point2d(inst);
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
  return dist_temporal_nad(temp, gs, &tpointinst_disc, &tgeo_scale_pow2,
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
 * @brief Return the instant of a temporal geo at the time of an instant found
 * in the dimensions both operands have, keeping the Z of the temporal geo, as
 * #nai_tgeo_geo reads a value at the time it finds
 * @param[in] temp Temporal geo
 * @param[in] inst Instant found, which the function frees
 */
static TInstant *
nai_value_of(const Temporal *temp, TInstant *inst)
{
  Datum value;
  TimestampTz t = inst->t;
  temporal_value_at_timestamptz(temp, t, false, &value);
  pfree(inst);
  return tinstant_make_free(value, temp->temptype, t);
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
  if (flat)
  {
    TInstant *result = nai_tgeo_geo(temp1, gs1, spheroid);
    if (result && temp1 != temp)
      result = nai_value_of(temp, result);
    pfree(flat);
    return result;
  }

  /* Planar 2D temporal point: the analytic engine at radius 0 */
  if (tpoint_type(temp->temptype) && ! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! MEOS_FLAGS_GET_Z(temp->flags))
  {
    TimestampTz t;
    if (nai_tpoint_geo_analytic(temp, gs, &t))
    {
      Datum value;
      temporal_value_at_timestamptz(temp, t, false, &value);
      return tinstant_make_free(value, temp->temptype, t);
    }
  }

  /* A temporal geography locates the closest points of each segment on the
   * sphere and compares their distances on the model of the earth, as
   * #lwgeom_distance_spheroid measures a geography distance, with the circle
   * tree of the geography built once for every segment */
  LWGEOM *geo = lwgeom_from_gserialized(gs);
  DistEarth earth;
  const DistEarth *sp = NULL;
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
  {
    spheroid_init_from_srid(gserialized_get_srid(gs), &earth.s);
    if (! spheroid)
      earth.s.a = earth.s.b = earth.s.radius;
    if (earth.s.a == earth.s.b)
      earth.s.f = earth.s.e_sq = 0.0;
    earth.tree = lwgeom_calculate_circ_tree(geo);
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
  if (flat)
  {
    TInstant *result = nai_tgeo_tgeo(t1, t2, spheroid);
    if (result && t1 != temp1)
      result = nai_value_of(temp1, result);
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
      /* The closest point may be at an exclusive bound => 3rd arg = false */
      Datum value;
      temporal_value_at_timestamptz(temp1, t, false, &value);
      return tinstant_make_free(value, temp1->temptype, t);
    }
    /* Infinity sentinel (empty or degenerate overlap): defer below */
  }

  /* Compute the temporal distance, it may be NULL if the points do not
   * intersect on time */
  Temporal *dist = tdistance_tgeo_tgeo(temp1, temp2, spheroid);
  if (dist == NULL)
    return NULL;

  const TInstant *min = temporal_min_inst_p(dist);
  TimestampTz t = min->t;
  pfree(dist);
  /* The closest point may be at an exclusive bound => 3rd argument = false */
  Datum value;
  temporal_value_at_timestamptz(temp1, t, false, &value);
  return tinstant_make_free(value, temp1->temptype, t);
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
  if (flat)
  {
    double result = nad_tgeo_geo(t, g, spheroid);
    pfree(flat);
    return result;
  }
  /* An empty geometry has no point to measure from, so the operands have no
   * distance, which is an answer */
  if (gserialized_is_empty(gs))
    return DBL_MAX;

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
    return DBL_MAX;
  /* Operands of different dimensions read the dimensions both have */
  if (MEOS_FLAGS_GET_Z(bbox->flags) != (bool) FLAGS_GET_Z(gs->gflags))
  {
    if (FLAGS_GET_Z(gs->gflags))
    {
      GSERIALIZED *flat = geo_force2d_intl(gs);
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
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none and the answer is
 * DBL_MAX
 * @note Operands of different dimensions read the dimensions both have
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
 * @note A nearest approach is measured over the time the operands share, so
 * operands whose time frames do not intersect have none and the answer is
 * DBL_MAX
 * @note Operands of different dimensions read the dimensions both have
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
      return DBL_MAX;
    temp1 = temporal_restrict_tstzspan(temp, &inter, REST_AT);
    /* The two spans meet while no value of the temporal geo lies inside the
     * intersection, which a discrete or a step value can do */
    if (! temp1)
      return DBL_MAX;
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
 * #point_motion_nad_exact and #point_motion_dwithin_exact: planar 2D temporal
 * geometry points with linear interpolation
 */
bool
tpoint_motion_exact_applies(const Temporal *temp1, const Temporal *temp2)
{
  return temp1->temptype == T_TGEOMPOINT && temp2->temptype == T_TGEOMPOINT &&
    MEOS_FLAGS_LINEAR_INTERP(temp1->flags) &&
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags) &&
    ! MEOS_FLAGS_GET_Z(temp1->flags) && ! MEOS_FLAGS_GET_Z(temp2->flags);
}

/**
 * @brief Set the segment of a temporal point sequence that starts at its
 * instant @p k: its two points and their timestamps, a sequence of one
 * instant read as a point at rest over one microsecond
 */
static void
tpoint_motion_segment(const TSequence *seq, int k, double *p0, double *p1,
  int64 *s0, int64 *s1)
{
  const TInstant *i0 = TSEQUENCE_INST_N(seq, k);
  const POINT2D *a = DATUM_POINT2D_P(tinstant_value_p(i0));
  p0[0] = a->x; p0[1] = a->y;
  *s0 = i0->t;
  if (k + 1 < seq->count)
  {
    const TInstant *i1 = TSEQUENCE_INST_N(seq, k + 1);
    const POINT2D *b = DATUM_POINT2D_P(tinstant_value_p(i1));
    p1[0] = b->x; p1[1] = b->y;
    *s1 = i1->t;
  }
  else
  {
    p1[0] = p0[0]; p1[1] = p0[1];
    *s1 = *s0 + 1;
  }
  return;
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
  double p0[2], p1[2], q0[2], q1[2];
  int64 s0, s1, r0, r1;
  tpoint_motion_segment(seq1, k1, p0, p1, &s0, &s1);
  tpoint_motion_segment(seq2, k2, q0, q1, &r0, &r1);
  if (ms->query == MOTION_NAD_APPROX)
  {
    double v = point_motion_nad_approx(p0, p1, s0, s1, q0, q1, r0, r1, lower,
      upper);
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
        r0, r1, lower, upper, bound))
    return false;
  double v = point_motion_nad_exact(p0, p1, s0, s1, q0, q1, r0, r1, lower,
    upper);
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
  double p0[2], p1[2], q0[2], q1[2];
  int64 s0, s1, r0, r1;
  tpoint_motion_segment(seq1, k1, p0, p1, &s0, &s1);
  tpoint_motion_segment(seq2, k2, q0, q1, &r0, &r1);
  /* Ever within here, or not always within here: decided */
  int within = point_motion_dwithin_exact(p0, p1, s0, s1, q0, q1, r0, r1,
    lower, upper, ms->d, ms->query == MOTION_EVER);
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
 * over continuous time, the double nearest its exact value, or DBL_MAX where
 * they share no time (#tpoint_motion_walk)
 */
double
nad_tpoint_tpoint_exact(const Temporal *temp1, const Temporal *temp2)
{
  bool shared;
  double result = tpoint_motion_walk(temp1, temp2, MOTION_NAD, 0.0, &shared);
  return shared ? result : DBL_MAX;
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
 * operands whose time frames do not intersect have none and the answer is
 * DBL_MAX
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
  if (flat)
  {
    double result = nad_tgeo_tgeo(t1, t2, spheroid);
    pfree(flat);
    return result;
  }

  /* Two planar linearly moving points: the nearest approach over continuous
   * time, the double nearest its exact value */
  if (tpoint_motion_exact_applies(temp1, temp2))
    return nad_tpoint_tpoint_exact(temp1, temp2);

  /* Fast path: linear temporal points via the time-synchronous running
   * minimum, avoiding the temporal distance materialization. A finite
   * result is exact; the infinity sentinel (empty or degenerate overlap)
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
  double result = DBL_MAX;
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
 * @brief Return the point in first input geography that is closest to the
 * second input geography in 2D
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
  spheroid_init_from_srid(gserialized_get_srid(gs1), &s);
  
  /* Set to sphere if requested */
  if ( ! use_spheroid )
    s.a = s.b = s.radius;
  if (s.a == s.b)
    s.f = s.e_sq = 0.0;

  LWGEOM *geo1 = lwgeom_from_gserialized(gs1);
  LWGEOM *geo2 = lwgeom_from_gserialized(gs2);
  LWGEOM *line = geography_tree_shortestline(geo1, geo2, FP_TOLERANCE, &s);
  GSERIALIZED *result = geo_serialize(line);
  lwgeom_free(line); lwgeom_free(geo1); lwgeom_free(geo2);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_dist
 * @brief Return the line connecting the closest points of two geographies
 * @details The closest points are located on the sphere, as PostGIS
 * @p ST_ShortestLine over geographies locates them, the earth model setting
 * the tolerance of the search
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
  if (flat)
  {
    GSERIALIZED * result = shortestline_tgeo_geo(t, g, spheroid);
    pfree(flat);
    return result;
  }
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(temp->flags);
  if (geodetic && ! ensure_has_not_Z_geo(gs))
    return NULL;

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
  if (flat)
  {
    GSERIALIZED * result = shortestline_tgeo_tgeo(t1, t2, spheroid);
    pfree(flat);
    return result;
  }

  /* Fast path: linear temporal points via the time-synchronous running
   * minimum, avoiding the temporal distance materialization. A finite
   * result is exact; the infinity sentinel (empty or degenerate overlap)
   * defers to the temporal distance path */
  TimestampTz tmin;
  bool fast = false;
  if (tpoint_type(temp1->temptype) &&
      nad_tcont_tcont_sync_applies(temp1, temp2))
  {
    seglb_func lb = MEOS_FLAGS_GET_GEODETIC(temp1->flags) ? NULL :
      &tpointseg_distance_lb;
    LiftedFunctionInfo lfinfo;
    memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
    pt_distance_lfinfo(temp1->flags, spheroid, &lfinfo);
    fast = nad_tcont_tcont_sync(temp1, temp2, &lfinfo,
      &tpointsegm_distance_turnpt, lb, &tmin) != DBL_MAX;
  }

  Temporal *dist = NULL;
  if (! fast)
  {
    dist = tdistance_tgeo_tgeo(temp1, temp2, spheroid);
    if (dist == NULL)
      return NULL;
    tmin = temporal_min_inst_p(dist)->t;
  }
  /* Timestamp t may be at an exclusive bound */
  Datum value1, value2;
  temporal_value_at_timestamptz(temp1, tmin, false, &value1);
  temporal_value_at_timestamptz(temp2, tmin, false, &value2);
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
  if (dist)
    pfree(dist);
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
    const POINT2D *p = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq1, 0)));
    const POINT2D *q = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, 0)));
    lw_dist2d_pt_pt(p, q, &dl);
    return dl.distance;
  }
  if (seq1->count == 1)
  {
    const POINT2D *p = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq1, 0)));
    for (int j = 0; j < seq2->count - 1; j++)
    {
      const POINT2D *q1 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, j)));
      const POINT2D *q2 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, j + 1)));
      lw_dist2d_pt_seg(p, q1, q2, &dl);
      if (dl.distance == 0.0) return 0.0;
    }
    return dl.distance;
  }
  if (seq2->count == 1)
  {
    const POINT2D *q = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, 0)));
    for (int i = 0; i < seq1->count - 1; i++)
    {
      const POINT2D *p1 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq1, i)));
      const POINT2D *p2 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq1, i + 1)));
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
    const POINT2D *q1 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, j)));
    const POINT2D *q2 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, j + 1)));
    boxes2[j].idx = j;
    boxes2[j].minx = (float) fmin(q1->x, q2->x);
    boxes2[j].maxx = (float) fmax(q1->x, q2->x);
    boxes2[j].miny = (float) fmin(q1->y, q2->y);
    boxes2[j].maxy = (float) fmax(q1->y, q2->y);
  }
  qsort(boxes2, n2, sizeof(SegBox), segbox_cmp_minx);

  for (int i = 0; i < seq1->count - 1; i++)
  {
    const POINT2D *p1 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq1, i)));
    const POINT2D *p2 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq1, i + 1)));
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
      const POINT2D *q1 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, j)));
      const POINT2D *q2 = DATUM_POINT2D_P(tinstant_value_p(TSEQUENCE_INST_N(seq2, j + 1)));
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
  double da = ((const TspatialarrPair *) a)->bd;
  double db = ((const TspatialarrPair *) b)->bd;
  if (da < db) return -1;
  if (da > db) return 1;
  return 0;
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
 * @return Minimum spatial distance, DBL_MAX for an empty array
 * @note Operands of different dimensions read the dimensions both have
 * @csqlfn #Mindistance_tgeoarr_tgeoarr()
 * @errval -1.0
 */
double
mindistance_tgeoarr_tgeoarr(const Temporal **arr1, int count1,
  const Temporal **arr2, int count2, bool spheroid)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(arr1, -1.0); VALIDATE_NOT_NULL(arr2, -1.0);
  if (count1 <= 0 || count2 <= 0)
    return DBL_MAX;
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
