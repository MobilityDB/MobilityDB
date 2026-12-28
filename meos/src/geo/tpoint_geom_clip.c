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
 * @brief Fast 2D/3D temporal point clipping against 2D geometries
 * @details Support (multi)point, (multi)line, triangle, (multi)polygons with
 * holes and islands inside holes (recursively), and collection of the above
 * @note Processing is done natively to improve performance
 */

/* C */
#include <limits.h>
#include <math.h>
/* PostgreSQL */
#include "postgres.h"
#include <utils/float.h>
#include <utils/timestamp.h>
/* PostGIS */
#include "liblwgeom.h"
#include "liblwgeom_internal.h"
/* MEOS */
#include "meos.h"
#include "meos_internal_geo.h"
#include "temporal/span.h"
#include "temporal/tbool_ops.h"
#include "temporal/temporal.h"
#include "temporal/temporal_restrict.h"
#include "temporal/temporal_rtree.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/tgeo_spatialrels.h"
#include "geo/tgeo.h"
#include "geo/tgeo_distance.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/postgis_funcs.h"

/* Minimum number of edges to use an R-tree index in order to compensate the
 * overhead of the tree construction and destruction */
#define RTREE_MIN_NUMBER_ELEMS 100
/** Number of segments of a temporal point from which the always within
 * distance indexes the edges of the geometry
 * (#tpoint_linear_always_dwithin_geom) */
#define ALWAYS_DWITHIN_INDEX_SEGS 1024

/*****************************************************************************
 * Data structures
 *****************************************************************************/

/* Per-thread arrays for accumulating the results of the clipping process.
 * MEOS_TLS is required: concurrent callers from different threads would
 * otherwise race on these file-scope pointers, causing heap corruption. */
static MEOS_TLS MeosArray *events = NULL;
static MEOS_TLS MeosArray *intervals = NULL;
static MEOS_TLS MeosArray *periods = NULL;
static MEOS_TLS MeosArray *rtree_results = NULL;

/**
 * @brief Structure keeping a point a kernel met a segment at, with its
 * parameter along the segment
 */
typedef struct
{
  double t;  /**< Parameter along the segment */
  double x;  /**< Point the parameter stands for */
  double y;
} ClipMeet;

/* The points the kernels meet the segment of a LINE at, which only
 * #geo_clip_linear_geom asks for: a temporal clip answers parameters, which
 * are its timestamps, and leaves the array absent */
static MEOS_TLS MeosArray *meets = NULL;

/**
 * @brief Keep the point a parameter of the segment stands for, where the line
 * clip asks for it
 */
static inline void
clip_meet_add(double t, double x, double y)
{
  /* The per-thread arrays this function reads, read once: each reading
   * of a per-thread variable is a lookup of the thread */
  MeosArray *mts = meets;
  if (! mts)
    return;
  ClipMeet m = { t, x, y };
  meos_array_add_intl(mts, &m);
  return;
}

/**
 * @brief Return the SRID an index answers for, which is the one its own
 * entries carry
 * @details A query box is admitted by #rtree_search only where its SRID
 * matches the tree's, so reading the SRID off the TREE is what keeps a query
 * from disagreeing with the index it reads. A caller that is handed a tree it
 * did not build cannot always know the value, and one that guesses wrong gets
 * INT_MAX back rather than a count.
 * An empty tree admits any query, so its SRID is immaterial
 */
static inline int32_t
rtree_query_srid(const RTree *rtree)
{
  if (! rtree || ! rtree->root || rtree->bboxtype != T_STBOX)
    return 0;
  return ((const STBox *) rtree->box)->srid;
}

/**
 * @brief Set back to zero the parity of the faces of the region edges a cast
 * of #point_in_polygon_impl has read
 * @param[in] edges Edges
 * @param[in] ids Ids of the edges an index answered, or @p NULL where the
 * edges are read in order @nullable
 * @param[in] nread Number of edges read
 * @param[in] face Face of each edge
 * @param[in,out] par Parity of each face
 */
static inline void
edges_parity_clear(Edge **edges, const MeosArray *ids, int nread,
  const int *face, uint8 *par)
{
  for (int i = 0; i < nread; i++)
  {
    const int id = ids ? INDEX_RESULT_ID_N(ids, i) : i;
    const EdgeType et = edges[id]->etype;
    if (et == EDGE_POLYARC || et == EDGE_POLYSEG)
      par[face[id]] = 0;
  }
  return;
}

/**
 * @brief Return true if a point is located in a polygon
 * @param[in] x,y Point
 * @param[in] edges,nedges Edges of the polygon
 * @param[in] rtree Index over the boxes of those edges, or @p NULL to scan @nullable
 * @param[in] xmax Greatest x the edges reach, which bounds the ray
 * @param[in] reach Widest distance at which the point is read as lying on an
 * edge, by which the index query is grown so that it answers every edge the
 * scan would read the point on, 0 for a caller that reads the index along
 * the ray alone
 * @param[in] results Array the index search collects its ids into, made by
 * #index_result_create, or @p NULL when @p rtree is @p NULL @nullable
 * @param[in] vertex True if the point is an input vertex, which lies on an
 * edge exactly where its coordinates say so
 * @param[in] index Index over the boxes of the edges read in place of
 * @p rtree, which is then @p NULL, or @p NULL
 * @param[in] face Face each edge of @p edges bounds, in their order, or
 * @p NULL where the region edges bound one face. Faces may overlap, so a
 * point is inside where the crossings of the edges of some face are odd, not
 * where those of all the edges are
 * @param[in,out] par Parity of each face, zero on entry and left zero on
 * return, @p NULL when @p face is
 */
static pg_attribute_always_inline int
point_in_polygon_impl(double x, double y, Edge **edges, int nedges,
  const RTree *rtree, double xmax, double reach, MeosArray *results,
  bool vertex, const EdgeIndex *index, const int *face, uint8 *par)
{
  /* Every caller passes @p vertex as a constant, and the function is inlined
   * into each, so a caller asking about a constructed point runs a loop that
   * holds no test of an input vertex at all.
   * The ray is cast towards +x at the height of the point, and the parity of
   * its crossings with each edge is decided exactly on the doubles of the
   * point and of the input points of the edge, the point standing for itself
   * moved right by an infinitesimal and up by a far smaller one
   * (#point_segm_ray_parity, #point_arc_ray_parity). A crossing at an end two
   * edges share, a segment or an arc, is then given to one of them and only
   * one, and the point, off the boundary once the boundary test has passed
   * over it, is located as it lies */
  int result = 0;
  int inside = 0;
  /* The number of faces whose parity is odd, where there are several */
  int odd = 0;
  /* The edges read, whose faces get their parity back to zero */
  int nread = 0;
  const double p[2] = {x, y};
  int n = nedges;
  /* An index is read into the array the caller gives for its ids, and a
   * caller giving none has every edge scanned */
  bool indexed = (rtree != NULL || index != NULL) && results != NULL;
  if (indexed)
  {
    /* Only edges whose bounding box meets the +x ray from the point can cross
     * it or contain the point; querying the R-tree for those instead of
     * scanning every edge turns the O(nedges) test into
     * O(log nedges + candidates). The even-odd parity is order-independent
     * and every excluded edge lies left of x or off the ray's height, so it
     * can neither cross the +x ray nor contain the point -- the result is
     * identical to the full scan. A caller giving the reach has the index
     * also answer every edge the point lies within its rounding of, as the
     * scan reads every edge: the box of the ray grown by the reach */
    STBox query;
    double xhi = (x > xmax) ? x : xmax;
    double xlo = x, ylo = y, yhi = y;
    if (reach > 0.0)
    {
      xlo = x - reach;
      ylo = y - reach;
      yhi = y + reach;
    }
    if (index)
      n = edge_index_query(index, edges, xlo, xhi, ylo, yhi, results);
    else
    {
      stbox_set(true, false, false, rtree_query_srid(rtree), xlo, xhi, ylo,
        yhi, 0, 0, NULL, &query);
      n = rtree_search_intl(rtree, INDEX_OVERLAPS, &query, results);
    }
    /* A search that cannot answer reports INT_MAX rather than a count, and
     * reading that as one walks the result array two billion entries past
     * its end. Scanning every edge answers the same question */
    if (n == INT_MAX)
    {
      n = nedges;
      indexed = false;
    }
  }
  /* The ids an index answered, or none where every edge is read */
  const MeosArray *ids = indexed ? results : NULL;
  for (int i = 0; i < n; i++)
  {
    const int id = ids ? INDEX_RESULT_ID_N(ids, i) : i;
    nread = i + 1;
    const Edge *restrict e = edges[id];

    /* Only polygon boundary edges bound a region. Point, line, and
     * standalone (1D) arc edges are ignored by the even-odd containment
     * test */
    if (e->etype != EDGE_POLYARC && e->etype != EDGE_POLYSEG)
      continue;

    /* Whether the ray crosses this edge an odd number of times */
    bool cross;
    if (e->etype == EDGE_POLYARC)
    {
      /* Boundary check, which reads the point itself rather than the ray.
       * An input vertex lies on the arc exactly where its coordinates say so
       * (#point_on_arc_vertex) */
      if (vertex ? point_on_arc_vertex(x, y, e) : point_on_arc(x, y, e))
      {
        result = 1;
        goto done;
      }
      /* A whole circle is a ring of its own, which the ray crosses once
       * where the point lies inside it, the exact side of its circle
       * (#arc_circle_side); an arc is read as the input points that define
       * it, and the ray crosses it an odd number of times where it crosses
       * its chord and the part of the disk the two bound holds the point
       * one way and not the other (#point_arc_ray_parity) */
      if (e->ext->centred)
        cross = (arc_circle_side(e, x, y) > 0);
      else
      {
        ExactArc arc;
        exact_arc_from_edge(e, &arc);
        cross = point_arc_ray_parity(p, &arc);
      }
    }
    else
    {
      /* Boundary check, which reads the point itself rather than the ray.
       * The test is the one #point_on_segment_within makes, taking the
       * tolerance the edge carries: a cross product is an AREA, so bounding
       * it by a distance reads a point as lying on a segment far from it
       * once the coordinates are large, and reads a point as lying off a
       * short segment it does lie on. A repeated vertex draws an edge of no
       * length, whose cross and dot products are BOTH zero wherever the
       * point is, and the bounding-box rejection the shared test opens with
       * is what keeps such an edge from claiming every point of the plane as
       * its own */
      if (vertex ? point_on_segment_exact(x, y, e->x1, e->y1, e->x2, e->y2) :
          point_on_segment_within(x, y, e->x1, e->y1, e->x2, e->y2, e->tol))
      {
        result = 1;
        goto done;
      }
      /* Ray casting, by the half-open rule read exactly
       * (#point_segm_ray_parity) */
      const double a[2] = {e->x1, e->y1}, b[2] = {e->x2, e->y2};
      cross = point_segm_ray_parity(p, a, b);
    }
    if (! cross)
      continue;
    /* A crossing turns over the parity of the face the edge bounds, and the
     * point is inside where some face is odd */
    if (par)
    {
      uint8 *flip = &par[face[id]];
      *flip ^= 1;
      odd += *flip ? 1 : -1;
    }
    else
      inside ^= 1;
  }
  result = par ? (odd > 0) : inside;
done:
  if (par)
    edges_parity_clear(edges, ids, nread, face, par);
  return result;
}

/**
 * @brief Return true if a point is located in a polygon, scanning every edge
 */
int
point_in_polygon(double x, double y, Edge **edges, int nedges)
{
  return point_in_polygon_impl(x, y, edges, nedges, NULL, 0.0, 0.0, NULL,
    false, NULL, NULL, NULL);
}

/**
 * @brief Return true if an input vertex is located in a polygon, scanning
 * every edge
 * @details The vertex lies on an edge, and on either side of a crossing of the
 * ray cast from it, exactly where its coordinates say so
 */
int
point_in_polygon_vertex(double x, double y, Edge **edges, int nedges)
{
  return point_in_polygon_impl(x, y, edges, nedges, NULL, 0.0, 0.0, NULL,
    true, NULL, NULL, NULL);
}

/**
 * @brief Return true if a point is located in a polygon, reading the edges the
 * ray from it can meet out of an index into an array the caller owns
 * @details The answer is the one #point_in_polygon gives, or
 * #point_in_polygon_vertex for an input vertex. A caller asking many points of
 * one index holds one array for all of them, made and released with the index
 * @param[in] x,y Point
 * @param[in] edges,nedges Edges the index is built over, in its own order
 * @param[in] rtree Index over the boxes of those edges, or @p NULL to scan @nullable
 * @param[in] xmax Greatest x the edges reach, which bounds the ray
 * @param[in] reach Widest distance at which the point is read as lying on an
 * edge, which makes the answer the one the scan gives: the widest rounding of
 * an edge, or of the radius of an arc, the edges carry
 * @param[in] results Array the search collects its ids into, made by
 * #index_result_create, or @p NULL when @p rtree is @p NULL @nullable
 * @param[in] vertex True if the point is an input vertex
 * @param[in] face,par Face each edge bounds and the parity of each face, or
 * @p NULL where the edges bound one face (#point_in_polygon_impl) @nullable
 */
int
point_in_polygon_index_into(double x, double y, Edge **edges, int nedges,
  const EdgeIndex *index, double xmax, double reach, MeosArray *results,
  bool vertex, const int *face, uint8 *par)
{
  if (! index)
    return point_in_polygon_impl(x, y, edges, nedges, NULL, 0.0, 0.0, NULL,
      vertex, NULL, face, par);
  return point_in_polygon_impl(x, y, edges, nedges, NULL, xmax, reach,
    results, vertex, index, face, par);
}

/**
 * @brief Compute the intersection intervals of a trajectory segment with an
 * array of point edges
 * @details A point edge and the ends of the segment are input vertices, so
 * whether the segment holds the point is decided exactly on their doubles
 * (#point_on_segment_exact), as #linesegm_intersect_at decides the meeting of
 * the segment and a linear edge. A segment that does not move holds the point
 * for the whole of its extent where it stands exactly at it. A moving segment
 * holds it at the position #point_segment_param_exact reads, the double
 * nearest it, exactly 0 or 1 where the point is one of its ends, at any
 * magnitude of the coordinates. The caller passes the per-thread array
 * #intervals in @p ivs, read once for all its segments
 */
static void
intervals_from_points(const POINT2D *a, const POINT2D *b, Edge **edges,
  int nedges, MeosArray *ivs)
{
  assert(a); assert(b); assert(edges); assert(nedges >= 0);

  const double ax = a->x, ay = a->y;
  const double bx = b->x, by = b->y;
  bool still = (ax == bx && ay == by);
  const double ac[2] = {ax, ay}, bc[2] = {bx, by};

  /* Iterate through the points */
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    /* Iterate only for the points */
    if (e->etype != EDGE_POINT)
      continue;
    /* A point edge holds its point at both ends, as #extract_point builds it */
    assert(e->x1 == e->x2 && e->y1 == e->y2);
    const double px = e->x1, py = e->y1;

    Span in;
    /* The segment stands still */
    if (still)
    {
      if (px == ax && py == ay)
      {
        span_set(Float8GetDatum(0.0), Float8GetDatum(1.0), true, true,
          T_FLOAT8, T_FLOATSPAN, &in);
        meos_array_add_intl(ivs, &in);
      }
      continue;
    }

    if (! point_on_segment_exact(px, py, ax, ay, bx, by))
      continue;
    /* The position of a point the segment holds, exactly 0 or 1 at its ends,
     * at any magnitude of the coordinates */
    const double pc[2] = {px, py};
    double t = point_segment_param_exact(pc, ac, bc, 2, NULL);
    span_set(Float8GetDatum(t), Float8GetDatum(t), true, true,
      T_FLOAT8, T_FLOATSPAN, &in);
    meos_array_add_intl(ivs, &in);
    /* The segment meets the point of the clip, which is its own vertex */
    clip_meet_add(t, px, py);
  }
  return;
}

/**
 * @brief Compute the intersection intervals of a trajectory segment with an
 * array of linear or point edges
 * @details The caller passes the per-thread arrays #intervals and #meets in
 * @p ivs and @p mts, read once for all its segments
 */
static void
intervals_from_lines(const POINT2D *a, const POINT2D *b, Edge **edges,
  int nedges, MeosArray *ivs, MeosArray *mts)
{
  assert(a); assert(b); assert(edges); assert(nedges >= 0);

  const double ax = a->x, ay = a->y;
  const double bx = b->x, by = b->y;

  /* Segment bounding box */
  const double seg_xmin = Min(ax, bx);
  const double seg_xmax = Max(ax, bx);
  const double seg_ymin = Min(ay, by);
  const double seg_ymax = Max(ay, by);

  bool has_intersection = false;
  Span in;

  /* Iterate through the lines */
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    /* Iterate only for the line edges */
    if (e->etype != EDGE_LINESEG)
      continue;

    /* Bounding box filter */
    if (e->xmax < seg_xmin || e->xmin > seg_xmax ||
        e->ymax < seg_ymin || e->ymin > seg_ymax)
      continue;

    /* Compute the intersection, with the points it stands for where the
     * line clip asks for them */
    double pt[4];
    IntersectResult r = linesegm_intersect_at(ax, ay, bx, by,
      e->x1, e->y1, e->x2, e->y2, mts ? pt : NULL);
    /* If there is no intersection  */
    if (r.type == INTERSECT_NONE)
      continue;
    if (mts)
    {
      clip_meet_add(r.t0, pt[0], pt[1]);
      if (r.type == INTERSECT_OVERLAP)
        clip_meet_add(r.t1, pt[2], pt[3]);
    }

    /* Intersection found: compute the interval */
    has_intersection = true;
    if (r.type == INTERSECT_POINT)
      span_set(Float8GetDatum(r.t0), Float8GetDatum(r.t0), true, true,
        T_FLOAT8, T_FLOATSPAN, &in);
    else
      span_set(Float8GetDatum(r.t0), Float8GetDatum(r.t1), true, true,
        T_FLOAT8, T_FLOATSPAN, &in);
    meos_array_add_intl(ivs, &in);
  }

  /* Full collinear segment */
  if (! has_intersection)
  {
    /* Test midpoint */
    double mx = (ax + bx) * 0.5;
    double my = (ay + by) * 0.5;
    for (int i = 0; i < nedges; i++)
    {
      const Edge *e = edges[i];
      /* Iterate only for the lines edges */
      if (e->etype != EDGE_LINESEG)
        continue;

      /* Fast bbox check first */
      if (mx < e->xmin - MEOS_GEOM_TOLERANCE || mx > e->xmax + MEOS_GEOM_TOLERANCE ||
          my < e->ymin - MEOS_GEOM_TOLERANCE || my > e->ymax + MEOS_GEOM_TOLERANCE)
        continue;

      if (point_on_segment(mx, my, e->x1, e->y1, e->x2, e->y2))
      {
        span_set(Float8GetDatum(0.0), Float8GetDatum(1.0), true, true,
          T_FLOAT8, T_FLOATSPAN, &in);
        meos_array_add_intl(ivs, &in);
        return;
      }
    }
  }
  return;
}

/**
 * @brief Compute the intersection intervals of a trajectory segment with an
 * array of arc edges
 */
static void
intervals_from_arcs(const POINT2D *a, const POINT2D *b, Edge **edges,
  int nedges)
{
  assert(a); assert(b); assert(edges); assert(nedges >= 0);

  const double ax = a->x, ay = a->y;
  const double bx = b->x, by = b->y;
  /* Segment bounding box */
  const double seg_xmin = Min(ax, bx);
  const double seg_xmax = Max(ax, bx);
  const double seg_ymin = Min(ay, by);
  const double seg_ymax = Max(ay, by);
  /* Segment vector */
  const double rx = bx - ax;
  const double ry = by - ay;

  Span in;
  /* Iterate through the arc edges */
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    if (e->etype != EDGE_LINEARC)
      continue;

    /* Bounding box filter */
    if (e->xmax < seg_xmin || e->xmin > seg_xmax ||
        e->ymax < seg_ymin || e->ymin > seg_ymax)
      continue;

    /* Compute the intersection: at most two point crossings */
    double t[2];
    int n = arcsegm_intersect(ax, ay, rx, ry, e, t);
    for (int k = 0; k < n; k++)
    {
      span_set(Float8GetDatum(t[k]), Float8GetDatum(t[k]), true, true,
        T_FLOAT8, T_FLOATSPAN, &in);
      meos_array_add_intl(intervals, &in);
    }
  }
  return;
}

/**
 * @brief Return true if a point lies on the boundary of a polygonal component
 * @details Only the polygon boundary edges are considered, straight
 * (#EDGE_POLYSEG) and circular (#EDGE_POLYARC). The candidate array filtered by
 * the box of a segment suffices for a point lying on that segment: a boundary
 * edge through such a point has a box meeting the segment box, so it is in the
 * candidates
 */
static bool
point_on_poly_boundary(double px, double py, Edge **edges, int nedges)
{
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    if (e->etype == EDGE_POLYSEG)
    {
      if (point_on_segment(px, py, e->x1, e->y1, e->x2, e->y2))
        return true;
    }
    else if (e->etype == EDGE_POLYARC)
    {
      if (point_on_arc(px, py, e))
        return true;
    }
  }
  return false;
}

/**
 * @brief Compute the intersection intervals of a trajectory segment with an
 * array of polygon edges
 * @details The ray-casting cannot use the edges filtered by the segment box,
 * since an edge outside it still crosses the ray and the even-odd containment
 * test would break. It is given the full array and its own R-tree query
 * instead, the +x ray of #point_in_polygon_impl, which excludes only the edges
 * that lie left of the point or off the ray's height and so is identical to
 * the full scan
 * @param[in] rtree R-tree over @p all_edges, or NULL to scan them all @nullable
 * @param[in] xmax Geometry bounding-box maximum abscissa, which bounds the ray
 * @param[in] face,par Face each edge of @p all_edges bounds and the parity
 * of each face, or @p NULL for one face (#point_in_polygon_impl)
 * @param[in] evs,ivs,mts,rrs The per-thread arrays #events, #intervals,
 * #meets and #rtree_results, which the caller reads once for all its
 * segments
 */
static void
intervals_from_polygons(const POINT2D *a, const POINT2D *b, Edge **edges,
  int nedges, Edge **all_edges, int all_nedges, const RTree *rtree,
  double xmax, const int *face, uint8 *par, MeosArray *evs, MeosArray *ivs,
  MeosArray *mts, MeosArray *rrs)
{
  assert(a); assert(b); assert(edges); assert(nedges >= 0);

  /* Reset event array */
  evs->count = 0;

  const double ax = a->x, ay = a->y;
  const double bx = b->x, by = b->y;

  /* Segment bounding box */
  const double seg_xmin = Min(ax, bx);
  const double seg_xmax = Max(ax, bx);
  const double seg_ymin = Min(ay, by);
  const double seg_ymax = Max(ay, by);
  /* Segment vector */
  const double rx = bx - ax;
  const double ry = by - ay;

  /* Check whether any polygon boundary edges exist using the full edge array.
   * A curve polygon contributes straight (EDGE_POLYSEG) and arc (EDGE_POLYARC)
   * boundary edges */
  bool has_polys = false;
  for (int i = 0; i < all_nedges; i++)
  {
    EdgeType et = all_edges[i]->etype;
    if (et == EDGE_POLYSEG || et == EDGE_POLYARC)
    {
      has_polys = true;
      break;
    }
  }
  /* If no polygon edges have been found, we do not continue */
  if (! has_polys)
    return;

  /* Collect all intersection parameters from the (possibly filtered) edges */
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    /* Iterate only for the polygon boundary edges (straight or arc) */
    if (e->etype != EDGE_POLYSEG && e->etype != EDGE_POLYARC)
      continue;

    /* Bounding box filter */
    if (e->xmax < seg_xmin || e->xmin > seg_xmax ||
        e->ymax < seg_ymin || e->ymin > seg_ymax)
      continue;

    if (e->etype == EDGE_POLYSEG)
    {
      /* Compute the crossing with the straight boundary segment, with the
       * point it stands for where the line clip asks for it */
      double pt[4];
      IntersectResult r = linesegm_intersect_at(ax, ay, bx, by,
        e->x1, e->y1, e->x2, e->y2, mts ? pt : NULL);
      if (r.type == INTERSECT_POINT)
      {
        double t = r.t0;
        if (t >= -MEOS_GEOM_TOLERANCE && t <= 1.0 + MEOS_GEOM_TOLERANCE)
        {
          meos_array_add_intl(evs, &t);
          if (mts)
            clip_meet_add(t, pt[0], pt[1]);
        }
      }
    }
    else
    {
      /* Compute the crossings with the arc boundary edge (at most two) */
      double t[2];
      int n = arcsegm_intersect(ax, ay, rx, ry, e, t);
      for (int k = 0; k < n; k++)
        if (t[k] >= -MEOS_GEOM_TOLERANCE && t[k] <= 1.0 + MEOS_GEOM_TOLERANCE)
          meos_array_add_intl(evs, &t[k]);
    }
  }

  /* Add endpoints */
  double t0 = 0.0, t1 = 1.0;
  meos_array_add_intl(evs, &t0);
  meos_array_add_intl(evs, &t1);

  /* Sort */
  qsort(evs->elems, evs->count, sizeof(double), float8_qsort_cmp);

  /* Deduplicate */
  int newcount = 0;
  double *evtarr = (double *) evs->elems;
  for (int i = 0; i < (int) evs->count; i++)
  {
    if (i == 0 ||
        fabs(evtarr[i] - evtarr[newcount - 1]) > MEOS_GEOM_TOLERANCE)
    {
      evtarr[newcount++] = evtarr[i];
    }
  }
  evs->count = newcount;

  /* Build intervals using midpoint test, recording for each event whether it
   * bounds an interval the point spends in the polygon interior */
  int nevents = (int) evs->count;
  bool *bounded = palloc0(sizeof(bool) * (nevents > 0 ? nevents : 1));
  for (int i = 0; i < nevents - 1; i++)
  {
    double ta = evtarr[i];
    double tb = evtarr[i + 1];
    if (tb - ta <= MEOS_GEOM_TOLERANCE)
      continue;

    /* Midpoint test */
    double tm = (ta + tb) * 0.5;
    double x = ax + tm * rx;
    double y = ay + tm * ry;
    if (point_in_polygon_impl(x, y, all_edges, all_nedges, rtree, xmax, 0.0,
          rrs, false, NULL, face, par))
    {
      Span in;
      span_set(Float8GetDatum(ta), Float8GetDatum(tb), true, true,
        T_FLOAT8, T_FLOATSPAN, &in);
      meos_array_add_intl(ivs, &in);
      bounded[i] = bounded[i + 1] = true;
    }
  }

  /* A segment that meets the boundary without entering the interior is in the
   * closure of the polygon at that instant alone. Such a contact bounds no
   * interval, so it is emitted as the instantaneous interval that it is */
  for (int i = 0; i < nevents; i++)
  {
    if (bounded[i])
      continue;
    double t = evtarr[i];
    if (t < 0.0)
      t = 0.0;
    else if (t > 1.0)
      t = 1.0;
    double x = ax + t * rx;
    double y = ay + t * ry;
    if (! point_on_poly_boundary(x, y, edges, nedges))
      continue;
    Span in;
    span_set(Float8GetDatum(t), Float8GetDatum(t), true, true,
      T_FLOAT8, T_FLOATSPAN, &in);
    meos_array_add_intl(ivs, &in);
  }
  pfree(bounded);
  return;
}

/*****************************************************************************/

/**
 * @brief Return true if a trajectory point intersects with an array of point
 * and linear edges
 */
static bool
point_inter_points_lines(const POINT2D *a, Edge **edges, int nedges)
{
  assert(a); assert(edges); assert(nedges >= 0);

  const double ax = a->x, ay = a->y;

  /* Iterate only through the point and linear edges */
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    if (e->etype == EDGE_POINT)
    {
      /* A point meets a point edge only where the two are one point */
      if (e->x1 == ax && e->y1 == ay)
        return true;
    }
    else if (e->etype == EDGE_LINESEG)
    {
      if (point_on_segment(ax, ay, e->x1, e->y1, e->x2, e->y2))
        return true;
    }
    else if (e->etype == EDGE_LINEARC)
    {
      if (point_on_arc(ax, ay, e))
        return true;
    }
  }
  return false;
}

/*****************************************************************************
 * Clip a temporal geometry point
 *****************************************************************************/

/**
 * @brief Clip a 2D/3D trajectory with linear interpolation with respect to a
 * geometry
 * @param[in] inst Temporal sequence
 * @param[in] edges Array of geometry edges
 * @param[in] nedges Number of edges in the array
 * @param[in] rtree R-tree for the edges, `NULL` if no index is used @nullable
 * @param[in] cand_edges Edge array buffer of size `nedges` for storing the
 * result of an R-tree look up, `NULL` if no index is used @nullable
 * @param[in] xmax Geometry bounding-box maximum abscissa
 * @param[in] face,par Face each edge bounds and the parity of each face, or
 * @p NULL for one face (#point_in_polygon_impl)
 */
static void
tpointinst_clip_edges(const TInstant *inst, Edge **edges, int nedges,
  const RTree *rtree, Edge **cand_edges, double xmax, const int *face,
  uint8 *par)
{
  /* The per-thread arrays this function reads, read once: each reading
   * of a per-thread variable is a lookup of the thread */
  MeosArray *ivs = intervals;
  MeosArray *rrs = rtree_results;
  assert(inst); assert(edges); assert(nedges > 0);
  assert(inst->temptype == T_TGEOMPOINT);

  const POINT2D *a = tpointinst_point2d(inst);

  /* Edges to process: all of them (default) or those filtered by an R-tree */
  Edge **sel_edges = edges;
  int sel_nedges = nedges;
  bool use_index = (rtree != NULL && cand_edges != NULL);
  if (use_index)
  {
    /* Build the segment bounding box */
    STBox query;
    int32 srid = tspatial_srid((Temporal *) inst);
    stbox_set(true, false, false, srid, a->x, a->x, a->y, a->y, 0, 0, NULL,
      &query);
    /* Query the R-tree */
    int cand_nedges = rtree_search_intl(rtree, INDEX_OVERLAPS, &query, rrs);

    /* Convert the result of an R-tree look up into an edge pointer array */
    for (int j = 0; j < cand_nedges; j++)
      cand_edges[j] = edges[INDEX_RESULT_ID_N(rrs, j)];
    sel_edges = cand_edges;
    sel_nedges = cand_nedges;
  }

  /* Reset the interval array */
  ivs->count = 0;
  /* Compute the intervals for the points, lines, and polygon edges */
  bool found = point_inter_points_lines(a, sel_edges, sel_nedges);
  if (! found)
  {
    MeosArray *evs = events, *mts = meets;
    intervals_from_polygons(a, a, sel_edges, sel_nedges, edges, nedges, rtree,
      xmax, face, par, evs, ivs, mts, rrs);
    if (ivs->count == 0)
      return;
  }
  
  /* Generate the instantantaneous span */
  Span s;
  span_set(TimestampTzGetDatum(inst->t), TimestampTzGetDatum(inst->t),
    true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &s);
  meos_array_add_intl(periods, &s);
  return;
}

/**
 * @brief Clip a 2D/3D trajectory with linear interpolation with respect to a
 * geometry
 * @param[in] seq Temporal sequence
 * @param[in] edges Array of geometry edges
 * @param[in] nedges Number of edges in the array
 * @param[in] rtree R-tree for the edges, `NULL` if no index is used @nullable
 * @param[in] cand_edges Edge array buffer of size `nedges` for storing the
 * result of an R-tree look up, `NULL` if no index is used @nullable
 * @param[in] xmax Geometry bounding-box maximum abscissa
 * @param[in] face,par Face each edge bounds and the parity of each face, or
 * @p NULL for one face (#point_in_polygon_impl)
 */
static void
tpointseq_clip_edges(const TSequence *seq, Edge **edges, int nedges,
  const RTree *rtree, Edge **cand_edges, double xmax, const int *face,
  uint8 *par)
{
  /* The per-thread arrays this function reads, read once: each reading
   * of a per-thread variable is a lookup of the thread */
  MeosArray *evs = events;
  MeosArray *ivs = intervals;
  MeosArray *mts = meets;
  MeosArray *pds = periods;
  MeosArray *rrs = rtree_results;
  assert(seq); assert(edges); assert(nedges > 0);
  assert(seq->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Singleton sequence */
  if (seq->count == 1)
    return tpointinst_clip_edges(TSEQUENCE_INST_N(seq, 0), edges, nedges,
      rtree, cand_edges, xmax, face, par);

  bool use_index = (rtree != NULL && cand_edges != NULL);
  int32_t srid = tspatial_srid((Temporal *) seq);

  /* Initialize variables for the loop */
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  const POINT2D *a = tpointinst_point2d(inst1);
  bool lower_inc = seq->period.lower_inc;
  /* Edges to process: either all of them or those filtered by an R-tree */
  Edge **sel_edges = edges;
  int sel_nedges = nedges;
  /* Loop for each segment */
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    const POINT2D *b = tpointinst_point2d(inst2);
    bool upper_inc = (i < seq->count - 1) ? true : seq->period.upper_inc;

    /* Filter the edges to process by a R-tree, if any */
    if (use_index)
    {
      /* Build the segment bounding box */
      STBox query;
      stbox_set(true, false, false, srid, Min(a->x, b->x),
        Max(a->x, b->x), Min(a->y, b->y), Max(a->y, b->y),
        0, 0, NULL, &query);
      /* Query the R-tree */
      int cand_nedges = rtree_search_intl(rtree, INDEX_OVERLAPS, &query, rrs);

      /* Convert the result of an R-tree look up into an edge pointer array */
      for (int j = 0; j < cand_nedges; j++)
        cand_edges[j] = edges[INDEX_RESULT_ID_N(rrs, j)];
      sel_edges = cand_edges;
      sel_nedges = cand_nedges;
    }

    /* Reset the interval array */
    ivs->count = 0;
    /* Compute the intervals for the points, lines, and polygon edges */
    intervals_from_points(a, b, sel_edges, sel_nedges, ivs);
    intervals_from_lines(a, b, sel_edges, sel_nedges, ivs, mts);
    intervals_from_arcs(a, b, sel_edges, sel_nedges);
    intervals_from_polygons(a, b, sel_edges, sel_nedges, edges, nedges, rtree,
      xmax, face, par, evs, ivs, mts, rrs);
    /* The array is declared before the jump below, which would otherwise skip
     * its initializer while `next_segment` reads it */
    Span *intervarr = NULL;
    if (ivs->count == 0)
      goto next_segment;

    /* Normalize the intervals */
    int count;
    if (ivs->count > 1)
      intervarr = spanarr_normalize(ivs->elems, ivs->count,
        ORDER_NO, &count);
    else
    {
      intervarr = ivs->elems;
      count = 1;
    }

    /* Generate the periods from the float spans taking into account exclusive
     * temporal bounds */
    double duration = (double) (inst2->t - inst1->t);
    for (int j = 0; j < count; j++)
    {
      Span s;
      double lower = DatumGetFloat8(intervarr[j].lower);
      double upper = DatumGetFloat8(intervarr[j].upper);
      if (fabs(upper - lower) < MEOS_GEOM_TOLERANCE)
      {
        /* Remove intersection points on exclusive lower and upper bounds */
        if (! lower_inc && fabs(lower) < MEOS_GEOM_TOLERANCE &&
            fabs(upper) < MEOS_GEOM_TOLERANCE)
          continue;
        if (! upper_inc && fabs(lower - 1.0) < MEOS_GEOM_TOLERANCE &&
            fabs(upper - 1.0) < MEOS_GEOM_TOLERANCE)
          continue;

        /* Interpolate only if 0 < lower/upper < 1 */
        TimestampTz t = (lower == 0.0) ?
          inst1->t : inst1->t + (TimestampTz) (duration * lower);
        span_set(TimestampTzGetDatum(t), TimestampTzGetDatum(t), true, true,
          T_TIMESTAMPTZ, T_TSTZSPAN, &s);
        meos_array_add_intl(pds, &s);
      }
      else
      {
        TimestampTz t1 = (lower == 0.0) ?
          inst1->t : inst1->t + (TimestampTz) (duration * lower);
        TimestampTz t2 = (upper == 1.0) ?
          inst2->t : inst1->t + (TimestampTz) (duration * upper);
        span_set(TimestampTzGetDatum(t1), TimestampTzGetDatum(t2), true, true,
          T_TIMESTAMPTZ, T_TSTZSPAN, &s);
        meos_array_add_intl(pds, &s);
      }
    }
    
next_segment:
    /* Prepare the next iteration */
    if (intervarr && ivs->count > 1)
      pfree(intervarr);
    inst1 = inst2;
    a = b;
    lower_inc = true;
  }
  return;
}

/*****************************************************************************
 * Geometry edge context
 *
 * Everything the engine derives from a geometry -- its bounding box, its edge
 * decomposition, and the R-tree indexing those edges -- depends on that
 * geometry alone. A context keeps that work so that the many operations
 * resolved against one geometry share it, instead of each rebuilding the
 * decomposition and the index. The `_ctx` functions below take a context and
 * the operations named without the suffix build one, use it, and free it, so
 * a single operation costs exactly what it did before.
 *****************************************************************************/

/**
 * @brief Structure keeping the reusable decomposition of a geometry
 */
typedef struct
{
  STBox box;           /**< Bounding box of the geometry */
  int32_t srid;        /**< SRID of the geometry */
  MeosArray *edges;    /**< Edges of the geometry */
  Edge **edge_ptrs;    /**< Pointers to the edges, as the kernels expect them */
  int nedges;          /**< Number of edges */
  RTree *rtree;        /**< Index over the edges, NULL when there are too few
                            of them to amortize its construction */
  Edge **cand_edges;   /**< Buffer receiving the edges selected by the index,
                            NULL when there is no index */
  int *face;           /**< Face each edge bounds, in the order of the edges,
                            -1 for an edge bounding no area; NULL where the
                            region edges bound one face */
  int nfaces;          /**< Number of faces */
  uint8 *par;          /**< Parity of each face, zero between two calls of
                            #point_in_polygon_impl; NULL with @p face */
  bool area;           /**< Whether every edge bounds an area */
} GeoEdgeCtx;

/* Return the edge context of a geometry, or NULL if the geometry is empty,
 * with the R-tree of #geo_edge_ctx_make only where @p index is true */
static GeoEdgeCtx *
geo_edge_ctx_build(const GSERIALIZED *gs, bool index)
{
  assert(gs);
  if (gserialized_is_empty(gs))
    return NULL;

  GeoEdgeCtx *ctx = palloc0(sizeof(GeoEdgeCtx));
  if (! geo_set_stbox(gs, &ctx->box))
  {
    pfree(ctx);
    return NULL;
  }
  ctx->srid = gserialized_get_srid(gs);
  /* Extract the edges */
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
  {
    pfree(ctx);
    return NULL;
  }
  /* A member of a collection, a triangle of a TIN and a face of a polyhedral
   * surface may overlap another, so the face each edge bounds is kept, and a
   * point is located against each face apart (#dist_geom_collect) */
  if (geom->type == COLLECTIONTYPE || geom->type == TINTYPE ||
      geom->type == POLYHEDRALSURFACETYPE)
  {
    ctx->edges = meos_array_create(sizeof(Edge));
    MeosArray *faces = meos_array_create(sizeof(int));
    dist_geom_collect(geom, ctx->edges, faces, &ctx->nfaces);
    if (ctx->nfaces > 1)
    {
      ctx->face = palloc(sizeof(int) * Max(faces->count, 1));
      memcpy(ctx->face, faces->elems, sizeof(int) * faces->count);
      ctx->par = palloc0(ctx->nfaces);
    }
    else
      ctx->nfaces = 0;
    meos_array_destroy(faces);
  }
  else
    ctx->edges = geom_extract_edges(geom);
  lwgeom_free(geom);
  ctx->nedges = (int) ctx->edges->count;
  /* Transform the edge array into an edge pointer array */
  ctx->edge_ptrs = palloc(sizeof(Edge *) * ctx->nedges);
  ctx->area = true;
  for (int i = 0; i < ctx->nedges; i++)
  {
    ctx->edge_ptrs[i] = (Edge *) meos_array_get_intl(ctx->edges, i);
    int etype = ctx->edge_ptrs[i]->etype;
    if (etype != EDGE_POLYSEG && etype != EDGE_POLYARC)
      ctx->area = false;
  }

  /* Index the edges only when there are enough of them to compensate the
   * overhead of the tree construction and destruction */
  if (index && ctx->nedges > RTREE_MIN_NUMBER_ELEMS)
  {
    ctx->rtree = build_edge_rtree(ctx->edges->elems, ctx->nedges, ctx->srid);
    if (! ctx->rtree)
    {
      /* Release what the context holds before reporting the error, which may
       * not return control here */
      edge_array_destroy(ctx->edges);
      if (ctx->face)
      {
        pfree(ctx->face); pfree(ctx->par);
      }
      pfree(ctx->edge_ptrs); pfree(ctx);
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "Error when creating R-tree");
      return NULL;
    }
    ctx->cand_edges = palloc(sizeof(Edge *) * ctx->nedges);
    /* Array for collecting the ids resulting from an R-tree search */
    rtree_results = index_result_create();
  }
  return ctx;
}

/**
 * @brief Return the edge context of a geometry, or NULL if the geometry is
 * empty
 * @details The context owns the edges of the geometry and, when they are
 * numerous enough to amortize its construction, an R-tree indexing them
 * @note At most one context may be alive per thread, since the buffer
 * collecting the results of an index search is the thread-local
 * `rtree_results` shared with the clip kernels, created and destroyed with the
 * index (the same lifetime the operations gave it when each built its own)
 */
void *
geo_edge_ctx_make(const GSERIALIZED *gs)
{
  return geo_edge_ctx_build(gs, true);
}

/**
 * @brief Return how far the segment kernels cover a geometry, read from its
 * serialized form
 * @details #geom_meos_coverage reads the deserialized geometry, which a
 * caller holding only the serialized one would otherwise deserialize twice
 * @return As #geom_meos_coverage reports it: 1 covered, 0 a known type left
 * uncovered, -1 a type this build does not enumerate
 * @errval INT_MAX
 */
int
geo_meos_coverage(const GSERIALIZED *gs)
{
  assert(gs);
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return INT_MAX;
  int result = geom_meos_coverage(geom);
  lwgeom_free(geom);
  return result;
}

/**
 * @brief Return true if the clip walks a geometry as its subject
 * @details The walk solves each edge of the subject against the other
 * geometry, and it has a kernel for a straight edge and one for an arc, so
 * every planar geometry whose edges are curves of those two kinds is one it
 * takes. An areal subject is left to the overlay, which answers a surface
 * rather than the curves bounding it
 */
bool
geo_clip_subject(const GSERIALIZED *gs)
{
  assert(gs);
  if (FLAGS_GET_Z(gs->gflags) || FLAGS_GET_GEODETIC(gs->gflags))
    return false;
  uint32_t t = gserialized_get_type(gs);
  return (t == LINETYPE || t == MULTILINETYPE || t == CIRCSTRINGTYPE ||
    t == COMPOUNDTYPE || t == MULTICURVETYPE);
}

/**
 * @brief Return true if a geometry draws AREA and nothing else
 * @details A type whose every part bounds a region, so the geometry holds no
 * point and no curve of its own. A collection is excluded whatever it holds:
 * its members may be of any dimension, and one of them being a line is what
 * makes a difference against a line remove something
 */
bool
geo_is_planar_areal(const GSERIALIZED *gs)
{
  assert(gs);
  if (FLAGS_GET_Z(gs->gflags) || FLAGS_GET_GEODETIC(gs->gflags))
    return false;
  uint32_t t = gserialized_get_type(gs);
  return (t == POLYGONTYPE || t == MULTIPOLYGONTYPE || t == TRIANGLETYPE ||
    t == CURVEPOLYTYPE || t == MULTISURFACETYPE || t == TINTYPE ||
    t == POLYHEDRALSURFACETYPE);
}

/**
 * @brief Return true if every part of a geometry bounds a region
 * @details See #geom_every_part_bounds_area
 */
bool
geo_every_part_bounds_area(const GSERIALIZED *gs)
{
  assert(gs);
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return false;
  bool result = geom_every_part_bounds_area(geom);
  lwgeom_free(geom);
  return result;
}

/**
 * @brief Return true if a geometry draws points and nothing else
 */
bool
geo_is_point_set(const GSERIALIZED *gs)
{
  assert(gs);
  if (FLAGS_GET_GEODETIC(gs->gflags))
    return false;
  uint32_t t = gserialized_get_type(gs);
  return (t == POINTTYPE || t == MULTIPOINTTYPE);
}

/**
 * @brief Return the points of a point set that a geometry covers, or those it
 * does not
 * @details A point set meets another geometry exactly where that geometry
 * covers a point of it, so the answer needs no overlay: it is a selection.
 * The complement answers the difference, which takes its first operand apart
 * @param[in] pts A POINT or MULTIPOINT
 * @param[in] gs The geometry deciding each point
 * @param[in] covered True to keep the points @p gs covers, false for the rest
 */
GSERIALIZED *
geo_points_covered(const GSERIALIZED *pts, const GSERIALIZED *gs, bool covered)
{
  assert(pts); assert(gs);
  int32_t srid = gserialized_get_srid(pts);
  bool hasz = (bool) FLAGS_GET_Z(pts->gflags);
  int count;
  GSERIALIZED **elems = geo_extract_elements(pts, &count);
  if (! elems)
    return NULL;
  LWGEOM **kept = palloc(sizeof(LWGEOM *) * Max(count, 1));
  int nkept = 0;
  for (int i = 0; i < count; i++)
  {
    if (geo_covers2d(gs, elems[i]) == covered)
    {
      /* A deserialized geometry reads its coordinates from the serialized
       * element rather than copying them, so the element stays alive as long
       * as it does. Gathering the kept elements at the front of the array
       * they already occupy keeps each one reachable, to be released once the
       * result carries its own copy of the bytes. */
      elems[nkept] = elems[i];
      kept[nkept++] = lwgeom_from_gserialized(elems[i]);
    }
    else
      pfree(elems[i]);
  }

  GSERIALIZED *result;
  if (nkept == 0)
  {
    /* Serializing copies, so the empty point built to be serialized is this
     * function's to release, as the kept ones are on the two answers below */
    LWGEOM *empty = lwpoint_as_lwgeom(lwpoint_construct_empty(srid, hasz,
      false));
    result = geo_serialize(empty);
    lwgeom_free(empty);
    pfree(kept);
  }
  else if (nkept == 1)
  {
    result = geo_serialize(kept[0]);
    lwgeom_free(kept[0]);
    pfree(kept);
  }
  else
  {
    /* The collection takes the array of kept geometries, which #lwgeom_free
     * releases together with the geometries themselves */
    LWGEOM *out = lwcollection_as_lwgeom(lwcollection_construct(MULTIPOINTTYPE,
      srid, NULL, (uint32_t) nkept, kept));
    result = geo_serialize(out);
    lwgeom_free(out);
  }
  for (int i = 0; i < nkept; i++)
    pfree(elems[i]);
  pfree(elems);
  return result;
}

/**
 * @brief Return true if a geometry is a planar linear one, whose parts the
 * segment kernels answer for
 * @details A curve carries arcs, which a segment does not draw, so it is not
 * one of these however linear its dimension
 */
bool
geo_is_planar_linear(const GSERIALIZED *gs)
{
  assert(gs);
  if (FLAGS_GET_Z(gs->gflags) || FLAGS_GET_GEODETIC(gs->gflags))
    return false;
  uint32_t t = gserialized_get_type(gs);
  return (t == LINETYPE || t == MULTILINETYPE);
}

/**
 * @brief Add to @p out the part of one arc the intervals describe, each piece
 * carrying the three points a circular string is read from
 * @details An arc keeps its own circle, so a piece of it is the arc through
 * its two ends and the point halfway along the stretch, never the chord
 * between them
 */
static void
arc_pieces(const Edge *arc, const Span *intervarr, int count, bool inside,
  MeosArray *out, MeosArray *touches)
{
  double prev = 0.0;
  for (int j = 0; j <= count; j++)
  {
    double lo = (j < count) ? DatumGetFloat8(intervarr[j].lower) : 1.0;
    double hi = (j < count) ? DatumGetFloat8(intervarr[j].upper) : 1.0;
    double s0, s1;
    if (inside)
    {
      if (j == count)
        break;
      s0 = lo; s1 = hi;
    }
    else
    {
      s0 = prev; s1 = lo;
      prev = hi;
    }
    if (s1 - s0 <= MEOS_GEOM_TOLERANCE)
    {
      if (inside)
      {
        POINT2D touch;
        arc_parameter_point(arc, s0, &touch.x, &touch.y);
        meos_array_add_intl(touches, &touch);
      }
      continue;
    }
    POINT2D piece[3];
    arc_parameter_point(arc, s0, &piece[0].x, &piece[0].y);
    arc_parameter_point(arc, (s0 + s1) * 0.5, &piece[1].x, &piece[1].y);
    arc_parameter_point(arc, s1, &piece[2].x, &piece[2].y);
    /* An end of the arc is the point the arc is READ from, not the one its
     * angle recomputes, which lands a rounding step away */
    if (s0 <= MEOS_GEOM_TOLERANCE)
    {
      piece[0].x = arc->x1; piece[0].y = arc->y1;
    }
    if (s1 >= 1.0 - MEOS_GEOM_TOLERANCE)
    {
      piece[2].x = arc->x2; piece[2].y = arc->y2;
    }
    meos_array_add_intl(out, &piece[0]);
    meos_array_add_intl(out, &piece[1]);
    meos_array_add_intl(out, &piece[2]);
  }
  return;
}

/**
 * @brief Return true if a stretch of an arc runs along a line of a geometry
 * @details Two distinct circles share no stretch, and an arc shares none with
 * a straight segment or a point, so the stretch runs along a line exactly
 * where an arc of the line lies on its circle (#arc_same_circle) and holds
 * the middle of the stretch, as #point_inter_points_lines asks of a point
 * @param[in] arc The arc a stretch of which is asked about
 * @param[in] mx,my The middle of the stretch
 * @param[in] edges,nedges The edges of the geometry
 */
static bool
arc_stretch_on_lines(const Edge *arc, double mx, double my, Edge **edges,
  int nedges)
{
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    if (e->etype == EDGE_LINEARC && arc_same_circle(arc, e) &&
        arc_contains_angle(e, atan2(my - e->ext->cy, mx - e->ext->cx)))
      return true;
  }
  return false;
}

/**
 * @brief Compute the parameter intervals of one ARC lying inside a geometry
 * @details The straight kernels solve a segment against each edge and answer
 * in the SEGMENT's parameter. An arc is walked by its angle instead, so its
 * crossings are collected as points and read back through
 * #arc_point_parameter, and the stretches between consecutive crossings are
 * decided by where their midpoint stands. Two arcs of ONE circle share a
 * stretch rather than a pair of points, which is the case a crossing count
 * cannot see and #arc_same_circle answers before #relate_arc_arc_points
 * places the points two arcs of distinct circles meet at
 * @param[in] arc The arc being clipped
 * @param[in] edges,nedges The edges of the geometry to clip against
 * @param[in] all_edges,nall,rtree,xmax,face,par What locating a point
 * against the geometry needs (#point_in_polygon_impl)
 */
static void
intervals_from_arc_subject(const Edge *arc, Edge **edges, int nedges,
  Edge **all_edges, int nall, const RTree *rtree, double xmax,
  const int *face, uint8 *par)
{
  assert(arc); assert(edges);
  /* The parameters at which the arc meets anything, its two ends included */
  double *cuts = palloc(sizeof(double) * (2 * nedges + 2));
  double *meets = palloc(sizeof(double) * (2 * nedges + 2));
  int ncuts = 0, nmeets = 0;
  cuts[ncuts++] = 0.0;
  cuts[ncuts++] = 1.0;

  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    double ix[2], iy[2];
    int n = 0;
    if (e->etype == EDGE_POLYARC || e->etype == EDGE_LINEARC)
    {
      if (arc_same_circle(arc, e))
      {
        /* The two run along one another, so the other's ends standing in
         * THIS arc's span are what bound the stretch they share */
        double ax, ay;
        for (int k = 0; k < 2; k++)
        {
          arc_parameter_point(e, k ? 1.0 : 0.0, &ax, &ay);
          if (arc_contains_angle(arc, atan2(ay - arc->ext->cy, ax - arc->ext->cx)))
            cuts[ncuts++] = arc_point_parameter(arc, ax, ay);
        }
        continue;
      }
      bool overlap;
      n = relate_arc_arc_points(arc, e, ix, iy, &overlap);
    }
    else if (e->etype == EDGE_POINT)
    {
      if (point_on_arc(e->x1, e->y1, arc))
      {
        ix[0] = e->x1; iy[0] = e->y1; n = 1;
      }
    }
    else
    {
      /* A straight edge meets the arc where the segment does, and the point
       * it meets at is what carries over to the arc's own parameter */
      double t[2];
      int m = arcsegm_intersect(e->x1, e->y1, e->x2 - e->x1, e->y2 - e->y1,
        arc, t);
      for (int k = 0; k < m; k++)
      {
        if (t[k] < -MEOS_GEOM_TOLERANCE || t[k] > 1.0 + MEOS_GEOM_TOLERANCE)
          continue;
        ix[n] = e->x1 + t[k] * (e->x2 - e->x1);
        iy[n] = e->y1 + t[k] * (e->y2 - e->y1);
        n++;
      }
    }
    for (int k = 0; k < n; k++)
    {
      double t = arc_point_parameter(arc, ix[k], iy[k]);
      cuts[ncuts++] = t;
      /* An edge that bounds no area is met at a POINT rather than along a
       * stretch, and no midpoint between crossings reports it */
      if (e->etype == EDGE_POINT || e->etype == EDGE_LINESEG ||
          e->etype == EDGE_LINEARC)
        meets[nmeets++] = t;
    }
  }
  qsort(cuts, ncuts, sizeof(double), float8_qsort_cmp);

  /* A stretch between two consecutive crossings lies wholly inside or wholly
   * outside, so its midpoint answers for all of it */
  for (int k = 0; k < ncuts - 1; k++)
  {
    double lo = cuts[k], hi = cuts[k + 1];
    if (hi - lo <= MEOS_GEOM_TOLERANCE)
      continue;
    double mx, my;
    arc_parameter_point(arc, (lo + hi) * 0.5, &mx, &my);
    MeosArray *results = rtree ? index_result_create() : NULL;
    bool inside = point_in_polygon_impl(mx, my, all_edges, nall, rtree, xmax,
      0.0, results, false, NULL, face, par) != 0;
    if (results)
      meos_array_destroy(results);
    if (! inside)
      /* A stretch a surface does not hold may still run along a line of it */
      inside = arc_stretch_on_lines(arc, mx, my, edges, nedges);
    if (inside)
    {
      Span sp;
      span_set(Float8GetDatum(lo), Float8GetDatum(hi), true, true, T_FLOAT8,
        T_FLOATSPAN, &sp);
      meos_array_add_intl(intervals, &sp);
    }
  }
  /* The points the arc merely meets, kept where no stretch already holds one */
  for (int k = 0; k < nmeets; k++)
  {
    bool held = false;
    for (uint32_t q = 0; q < intervals->count && ! held; q++)
    {
      const Span *sp = (const Span *) meos_array_get_intl(intervals, q);
      double lo = DatumGetFloat8(sp->lower), hi = DatumGetFloat8(sp->upper);
      held = (meets[k] >= lo - MEOS_GEOM_TOLERANCE &&
        meets[k] <= hi + MEOS_GEOM_TOLERANCE);
    }
    if (! held)
    {
      Span sp;
      span_set(Float8GetDatum(meets[k]), Float8GetDatum(meets[k]), true, true,
        T_FLOAT8, T_FLOATSPAN, &sp);
      meos_array_add_intl(intervals, &sp);
    }
  }
  pfree(cuts); pfree(meets);
  return;
}

/**
 * @brief Return true if a point lies on the segment two points draw
 * @details The point is a constructed one, so it lies on the segment where
 * it is within the tolerance of the nearest point of the segment
 * (#point_segment_param_exact) in each coordinate; a segment of equal ends
 * is its first end
 */
static bool
point_on_segment_pts(const POINT2D *p, const POINT2D *a, const POINT2D *b)
{
  const double cp[2] = {p->x, p->y}, ca[2] = {a->x, a->y},
    cb[2] = {b->x, b->y};
  double q[2];
  (void) point_segment_param_exact(cp, ca, cb, 2, q);
  return fabs(p->x - q[0]) <= MEOS_GEOM_TOLERANCE &&
    fabs(p->y - q[1]) <= MEOS_GEOM_TOLERANCE;
}

/**
 * @brief Assemble the pieces one clip produced into a geometry
 * @details Consecutive pieces meeting end to end are one line rather than two,
 * so they are welded as they are appended; what remains is a LINESTRING for a
 * single run and a MULTILINESTRING for several. No piece at all is the empty
 * geometry of the input's own kind rather than a null answer
 */
static GSERIALIZED *
linear_pieces_geo(const MeosArray *pieces, const MeosArray *touches,
  const MeosArray *arcs, int32_t srid, bool hasz)
{
  int npieces = (int) pieces->count / 2;
  int ntouch = touches ? (int) touches->count : 0;
  int narcs = arcs ? (int) arcs->count / 3 : 0;
  if (npieces == 0 && ntouch == 0 && narcs == 0)
  {
    /* Serializing copies, so the geometry built to be serialized is this
     * function's to release -- as it is on every other answer below */
    LWGEOM *empty = lwline_as_lwgeom(lwline_construct_empty(srid, hasz,
      false));
    GSERIALIZED *result = geo_serialize(empty);
    lwgeom_free(empty);
    return result;
  }

  LWGEOM **lines = npieces ? palloc(sizeof(LWGEOM *) * npieces) : NULL;
  int nlines = 0;
  POINTARRAY *pa = NULL;
  POINT2D prev = { 0, 0 };
  for (int i = 0; i < npieces; i++)
  {
    POINT2D *p0 = (POINT2D *) meos_array_get_intl((MeosArray *) pieces, 2 * i);
    POINT2D *p1 =
      (POINT2D *) meos_array_get_intl((MeosArray *) pieces, 2 * i + 1);
    bool weld = pa && fabs(p0->x - prev.x) <= MEOS_GEOM_TOLERANCE &&
      fabs(p0->y - prev.y) <= MEOS_GEOM_TOLERANCE;
    if (! weld)
    {
      if (pa)
        lines[nlines++] = lwline_as_lwgeom(lwline_construct(srid, NULL, pa));
      pa = ptarray_construct_empty(0, 0, 2);
      POINT4D q = { p0->x, p0->y, 0.0, 0.0 };
      ptarray_append_point(pa, &q, LW_TRUE);
    }
    POINT4D q1 = { p1->x, p1->y, 0.0, 0.0 };
    /* A vertex the two pieces meeting at it do not turn at draws nothing, so
     * the weld leaves the line the shape it already had. A piece running BACK
     * along the one before it turns at that vertex by half a turn, which
     * leaves the cross product zero like a straight continuation and the DOT
     * product negative: dropping the vertex there would draw the walk to the
     * turn and back as the single point it starts from */
    if (pa->npoints >= 2)
    {
      const POINT2D *u = getPoint2d_cp(pa, pa->npoints - 2);
      const POINT2D *v = getPoint2d_cp(pa, pa->npoints - 1);
      double cross = (v->x - u->x) * (q1.y - v->y) -
        (v->y - u->y) * (q1.x - v->x);
      double dot = (v->x - u->x) * (q1.x - v->x) +
        (v->y - u->y) * (q1.y - v->y);
      double scale = fmax(fabs(v->x - u->x) + fabs(v->y - u->y),
        fabs(q1.x - v->x) + fabs(q1.y - v->y));
      if (dot > 0.0 && fabs(cross) <= MEOS_GEOM_TOLERANCE * fmax(scale, 1.0))
      {
        ptarray_remove_point(pa, pa->npoints - 1);
      }
    }
    ptarray_append_point(pa, &q1, LW_TRUE);
    prev = *p1;
  }
  if (pa)
    lines[nlines++] = lwline_as_lwgeom(lwline_construct(srid, NULL, pa));

  /* The points a segment merely meets, kept only where no piece covers them */
  LWGEOM **pts = ntouch ? palloc(sizeof(LWGEOM *) * ntouch) : NULL;
  int npts = 0;
  for (int i = 0; i < ntouch; i++)
  {
    POINT2D *t = (POINT2D *) meos_array_get_intl((MeosArray *) touches, i);
    bool covered = false;
    for (int j = 0; j < npieces && ! covered; j++)
    {
      const POINT2D *q0 = (const POINT2D *) meos_array_get_intl(
        (MeosArray *) pieces, 2 * j);
      const POINT2D *q1 = (const POINT2D *) meos_array_get_intl(
        (MeosArray *) pieces, 2 * j + 1);
      covered = point_on_segment_pts(t, q0, q1);
    }
    for (int j = 0; j < npts && ! covered; j++)
    {
      const POINT2D *q = getPoint2d_cp(((LWPOINT *) pts[j])->point, 0);
      covered = (fabs(q->x - t->x) <= MEOS_GEOM_TOLERANCE &&
        fabs(q->y - t->y) <= MEOS_GEOM_TOLERANCE);
    }
    if (! covered)
      pts[npts++] = lwpoint_as_lwgeom(lwpoint_make2d(srid, t->x, t->y));
  }

  /* Each arc piece keeps the circle it came from, so it is written as the
   * circular string through its two ends and the point between them */
  LWGEOM **acs = narcs ? palloc(sizeof(LWGEOM *) * narcs) : NULL;
  for (int i = 0; i < narcs; i++)
  {
    POINTARRAY *apa = ptarray_construct_empty(0, 0, 3);
    for (int k = 0; k < 3; k++)
    {
      const POINT2D *q =
        (const POINT2D *) meos_array_get_intl((MeosArray *) arcs,
        3 * i + k);
      POINT4D p4 = { q->x, q->y, 0.0, 0.0 };
      ptarray_append_point(apa, &p4, LW_TRUE);
    }
    acs[i] = lwcircstring_as_lwgeom(lwcircstring_construct(srid, NULL, apa));
  }

  GSERIALIZED *result;
  int ntotal = nlines + npts + narcs;
  if (lines && ntotal == 1 && nlines == 1)
  {
    result = geo_serialize(lines[0]);
    lwgeom_free(lines[0]);
    pfree(lines);
    if (pts)
      pfree(pts);
    if (acs)
      pfree(acs);
  }
  else if (acs && ntotal == 1 && narcs == 1)
  {
    result = geo_serialize(acs[0]);
    lwgeom_free(acs[0]);
    pfree(acs);
    if (lines)
      pfree(lines);
    if (pts)
      pfree(pts);
  }
  else if (pts && ntotal == 1)
  {
    result = geo_serialize(pts[0]);
    lwgeom_free(pts[0]);
    pfree(pts);
    if (lines)
      pfree(lines);
    if (acs)
      pfree(acs);
  }
  else
  {
    /* One kind draws a multi-geometry of it, several draw a collection. A
     * curve among them is a multi-curve, which admits a straight member */
    uint32_t type;
    if (npts == 0 && narcs == 0)
      type = MULTILINETYPE;
    else if (nlines == 0 && narcs == 0)
      type = MULTIPOINTTYPE;
    else if (npts == 0)
      type = MULTICURVETYPE;
    else
      type = COLLECTIONTYPE;
    LWGEOM **all = palloc(sizeof(LWGEOM *) * ntotal);
    int at = 0;
    if (lines)
    {
      for (int i = 0; i < nlines; i++)
        all[at++] = lines[i];
      pfree(lines);
    }
    if (acs)
    {
      for (int i = 0; i < narcs; i++)
        all[at++] = acs[i];
      pfree(acs);
    }
    if (pts)
    {
      for (int i = 0; i < npts; i++)
        all[at++] = pts[i];
      pfree(pts);
    }
    LWGEOM *out = lwcollection_as_lwgeom(lwcollection_construct(type, srid,
      NULL, (uint32_t) ntotal, all));
    result = geo_serialize(out);
    lwgeom_free(out);
  }
  return result;
}

/**
 * @brief Return the point of a segment a parameter of the kernels stands for
 * @details The ends of the segment are its own vertices, which the segment read
 * back at 0 or 1 is not always: a + 1 (b - a) rounds. A parameter where a
 * kernel met the segment stands for the point it met it at (#meets): a vertex
 * of either geometry, or a crossing as the double nearest its exact value. Only
 * a parameter no kernel kept a point for, which an arc of the clip gives, is
 * the segment read back at it
 * @param[in] a,b Ends of the segment
 * @param[in] s Parameter along the segment
 * @param[out] p Point
 */
static void
segment_point_at(const POINT2D *a, const POINT2D *b, double s, POINT2D *p)
{
  /* The per-thread arrays this function reads, read once: each reading
   * of a per-thread variable is a lookup of the thread */
  const MeosArray *mts = meets;
  if (s == 0.0)
  {
    *p = *a;
    return;
  }
  if (s == 1.0)
  {
    *p = *b;
    return;
  }
  if (mts)
  {
    const ClipMeet *m = (const ClipMeet *) mts->elems;
    for (int i = 0; i < (int) mts->count; i++)
    {
      if (m[i].t == s)
      {
        p->x = m[i].x; p->y = m[i].y;
        return;
      }
    }
  }
  p->x = a->x + s * (b->x - a->x);
  p->y = a->y + s * (b->y - a->y);
  return;
}

/**
 * @brief Add to @p out the part of one straight segment that the intervals
 * describe, as a point array per piece
 * @details The kernels answer the parameter intervals of the segment lying
 * INSIDE the geometry. The part outside is their complement in [0,1], which
 * is what a difference asks for, so one walk answers both. Each end of a
 * piece is the point its parameter stands for (#segment_point_at)
 */
static void
segment_pieces(const POINT2D *a, const POINT2D *b, const Span *intervarr,
  int count, bool inside, MeosArray *out, MeosArray *touches)
{
  double prev = 0.0;
  for (int j = 0; j <= count; j++)
  {
    double lo = (j < count) ? DatumGetFloat8(intervarr[j].lower) : 1.0;
    double hi = (j < count) ? DatumGetFloat8(intervarr[j].upper) : 1.0;
    double s0, s1;
    if (inside)
    {
      if (j == count)
        break;
      s0 = lo; s1 = hi;
    }
    else
    {
      /* the gap the previous interval left behind */
      s0 = prev; s1 = lo;
      prev = hi;
    }
    if (s1 - s0 <= MEOS_GEOM_TOLERANCE)
    {
      /* An interval of no length is a point the segment meets rather than a
       * stretch it runs along, and two lines crossing meet exactly so */
      if (inside)
      {
        POINT2D touch;
        segment_point_at(a, b, s0, &touch);
        meos_array_add_intl(touches, &touch);
      }
      continue;
    }
    POINT2D piece[2];
    segment_point_at(a, b, s0, &piece[0]);
    segment_point_at(a, b, s1, &piece[1]);
    meos_array_add_intl(out, &piece[0]);
    meos_array_add_intl(out, &piece[1]);
  }
  return;
}

/**
 * @brief Return the part of a linear geometry lying inside, or outside, a
 * geometry
 * @details Every segment of @p line is asked of the same kernels the temporal
 * clip asks, which answer the parameter intervals of a segment lying inside a
 * geometry exactly, arcs of the CLIP geometry included. The pieces are then
 * read back as coordinates rather than as timestamps
 * @param[in] line A LINESTRING or MULTILINESTRING
 * @param[in] gs The geometry to clip against
 * @param[in] inside True for the part inside @p gs, false for the part outside
 */
GSERIALIZED *
geo_clip_linear_geom(const GSERIALIZED *line, const GSERIALIZED *gs,
  bool inside)
{
  assert(line); assert(gs);

  /* A clip enclosing no point shares nothing with the line and takes nothing
   * from it, which is what the line already answers for a clip it merely
   * keeps apart from: the part inside is empty and the part outside is the
   * whole line. The kernels read a clip through its edges and a geometry
   * drawing nothing has none, so the edge context declines it -- an absent
   * context is a clip nothing can be asked OF, not an absent answer */
  if (gserialized_is_empty(gs))
  {
    if (! inside)
      return geo_copy(line);
    /* Serializing copies, so the geometry built to be serialized is this
     * function's to release */
    LWGEOM *empty = lwline_as_lwgeom(lwline_construct_empty(
      gserialized_get_srid(line), FLAGS_GET_Z(line->gflags), false));
    GSERIALIZED *result = geo_serialize(empty);
    lwgeom_free(empty);
    return result;
  }

  GeoEdgeCtx *ctx = (GeoEdgeCtx *) geo_edge_ctx_make(gs);
  /* The array of the candidates the context makes, read once: each reading
   * of a per-thread variable is a lookup of the thread */
  MeosArray *rrs = rtree_results;
  if (! ctx)
    return NULL;

  LWGEOM *lw = lwgeom_from_gserialized(line);
  if (! lw)
  {
    geo_edge_ctx_free(ctx);
    return NULL;
  }
  int32_t srid = gserialized_get_srid(line);
  MeosArray *pieces = meos_array_create(sizeof(POINT2D));
  MeosArray *touches = meos_array_create(sizeof(POINT2D));
  /* Arc pieces are kept apart, each three points of its own circle */
  MeosArray *arcs = meos_array_create(sizeof(POINT2D));
  /* The kernels accumulate into the thread-local arrays the temporal walker
   * gives them: the polygon one sorts its crossings through `events` */
  events = meos_array_create(sizeof(double));
  intervals = meos_array_create(sizeof(Span));
  /* The points the kernels meet each segment at, which the pieces are
   * written from (#segment_point_at) */
  meets = meos_array_create(sizeof(ClipMeet));
  /* The per-thread arrays just made, read once for all the segments */
  MeosArray *evs = events, *ivs = intervals, *mts = meets;

  /* The components a linear geometry draws, one point array each */
  /* A subject carrying arcs is walked through its EDGES, each solved by the
   * kernel its own shape asks for */
  if (! geo_is_planar_linear(line))
  {
    MeosArray *sarr = geom_extract_edges(lw);
    int sn = (int) sarr->count;
    for (int i = 0; i < sn; i++)
    {
      Edge *se = (Edge *) meos_array_get_intl(sarr, i);
      intervals->count = 0;
      meets->count = 0;
      if (se->etype == EDGE_POLYARC || se->etype == EDGE_LINEARC)
      {
        intervals_from_arc_subject(se, ctx->edge_ptrs, ctx->nedges,
          ctx->edge_ptrs, ctx->nedges, ctx->rtree, ctx->box.xmax, ctx->face,
          ctx->par);
        /* The stretches arrive in order and the points the arc merely MEETS
         * after them, so the array is sorted only where no such point falls
         * before a stretch. #arc_pieces takes a difference by walking the
         * GAPS between consecutive intervals, and an unsorted array gives it
         * gaps that overlap */
        const Span *aiv = intervals->elems;
        int acnt = (int) intervals->count;
        Span *anm = NULL;
        if (acnt > 1)
        {
          anm = spanarr_normalize(intervals->elems, acnt, ORDER, &acnt);
          aiv = anm;
        }
        arc_pieces(se, aiv, acnt, inside, arcs, touches);
        if (anm)
          pfree(anm);
      }
      else
      {
        POINT2D pa = { se->x1, se->y1 }, pb = { se->x2, se->y2 };
        intervals_from_points(&pa, &pb, ctx->edge_ptrs, ctx->nedges, ivs);
        intervals_from_lines(&pa, &pb, ctx->edge_ptrs, ctx->nedges, ivs,
          mts);
        intervals_from_arcs(&pa, &pb, ctx->edge_ptrs, ctx->nedges);
        intervals_from_polygons(&pa, &pb, ctx->edge_ptrs, ctx->nedges,
          ctx->edge_ptrs, ctx->nedges, ctx->rtree, ctx->box.xmax, ctx->face,
          ctx->par, evs, ivs,
          mts, rrs);
        const Span *iv = intervals->elems;
        int cnt = (int) intervals->count;
        Span *nm = NULL;
        if (cnt > 1)
        {
          nm = spanarr_normalize(intervals->elems, cnt, ORDER, &cnt);
          iv = nm;
        }
        segment_pieces(&pa, &pb, iv, cnt, inside, pieces, touches);
        if (nm)
          pfree(nm);
      }
    }
    edge_array_destroy(sarr);
    goto assemble;
  }

  uint32_t ncomp = 1;
  const LWLINE **lines = NULL;
  LWLINE *single = NULL;
  if (lw->type == MULTILINETYPE)
  {
    const LWMLINE *ml = (const LWMLINE *) lw;
    ncomp = ml->ngeoms;
    lines = (const LWLINE **) ml->geoms;
  }
  else
  {
    single = (LWLINE *) lw;
    lines = (const LWLINE **) &single;
  }

  for (uint32_t c = 0; c < ncomp; c++)
  {
    const LWLINE *ln = lines[c];
    if (! ln || ! ln->points || ln->points->npoints < 2)
      continue;
    for (uint32_t i = 1; i < ln->points->npoints; i++)
    {
      const POINT2D *pa = getPoint2d_cp(ln->points, i - 1);
      const POINT2D *pb = getPoint2d_cp(ln->points, i);
      Edge **sel = ctx->edge_ptrs;
      int seln = ctx->nedges;
      if (ctx->rtree)
      {
        STBox query;
        stbox_set(true, false, false, ctx->srid, Min(pa->x, pb->x),
          Max(pa->x, pb->x), Min(pa->y, pb->y), Max(pa->y, pb->y), 0, 0, NULL,
          &query);
        int nc = rtree_search_intl(ctx->rtree, INDEX_OVERLAPS, &query,
          rrs);
        for (int k = 0; k < nc; k++)
          ctx->cand_edges[k] =
            ctx->edge_ptrs[INDEX_RESULT_ID_N(rrs, k)];
        sel = ctx->cand_edges; seln = nc;
      }
      intervals->count = 0;
      meets->count = 0;
      intervals_from_points(pa, pb, sel, seln, ivs);
      intervals_from_lines(pa, pb, sel, seln, ivs, mts);
      intervals_from_arcs(pa, pb, sel, seln);
      intervals_from_polygons(pa, pb, sel, seln, ctx->edge_ptrs,
        ctx->nedges, ctx->rtree, ctx->box.xmax, ctx->face, ctx->par, evs,
        ivs, mts, rrs);

      const Span *intervarr = intervals->elems;
      int count = (int) intervals->count;
      Span *norm = NULL;
      if (count > 1)
      {
        /* The kernels answer in the order the EDGES come, which is the order
         * the clip geometry stores them, not the order along the segment. The
         * complement a difference reads walks the intervals from one end to
         * the other, so they are ordered here rather than assumed to be */
        norm = spanarr_normalize(intervals->elems, count, ORDER, &count);
        intervarr = norm;
      }
      segment_pieces(pa, pb, intervarr, count, inside, pieces, touches);
      if (norm)
        pfree(norm);
    }
  }

assemble:
  ;
  GSERIALIZED *result = linear_pieces_geo(pieces, touches, arcs, srid,
    FLAGS_GET_Z(line->gflags));
  meos_array_destroy(pieces);
  meos_array_destroy(touches);
  meos_array_destroy(arcs);
  meos_array_destroy(intervals); intervals = NULL;
  meos_array_destroy(events); events = NULL;
  meos_array_destroy(meets); meets = NULL;
  lwgeom_free(lw);
  geo_edge_ctx_free(ctx);
  return result;
}

/**
 * @brief Free an edge context built by #geo_edge_ctx_make
 */
void
geo_edge_ctx_free(void *ctxv)
{
  if (! ctxv)
    return;
  GeoEdgeCtx *ctx = (GeoEdgeCtx *) ctxv;
  if (ctx->rtree)
  {
    rtree_free(ctx->rtree);
    pfree(ctx->cand_edges);
    meos_array_destroy(rtree_results);
    rtree_results = NULL;
  }
  edge_array_destroy(ctx->edges);
  if (ctx->face)
  {
    pfree(ctx->face); pfree(ctx->par);
  }
  pfree(ctx->edge_ptrs);
  pfree(ctx);
  return;
}

/*****************************************************************************/

/**
 * @brief Return true if the edge array contains a polygon (area) edge
 */
static bool
edges_have_area(Edge **edges, int nedges)
{
  for (int i = 0; i < nedges; i++)
    if (edges[i]->etype == EDGE_POLYSEG || edges[i]->etype == EDGE_POLYARC)
      return true;
  return false;
}

/*****************************************************************************
 * Native planar covers predicate
 *****************************************************************************/

/**
 * @brief Return true if a point lies in the closure (interior or boundary) of
 * the geometry whose edges are given
 * @details A point is in the closure when it lies on any extracted edge -- the
 * 1D extent of a point/line geometry or the boundary of a polygon -- or, when
 * the geometry has an areal component, inside its polygonal interior. The
 * #point_in_polygon test already reports points on a polygon boundary as
 * inside, so the explicit on-edge scan only adds the lower-dimensional
 * (point/line/standalone-arc) closure that the even-odd test ignores.
 */
static bool
edges_contain_point(double px, double py, Edge **edges, int nedges,
  bool has_area)
{
  for (int i = 0; i < nedges; i++)
  {
    const Edge *e = edges[i];
    if (e->etype == EDGE_POINT)
    {
      if (fabs(px - e->x1) < MEOS_GEOM_TOLERANCE && fabs(py - e->y1) < MEOS_GEOM_TOLERANCE)
        return true;
    }
    else if (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC)
    {
      if (point_on_arc(px, py, e))
        return true;
    }
    else /* EDGE_LINESEG, EDGE_POLYSEG */
    {
      if (point_on_segment(px, py, e->x1, e->y1, e->x2, e->y2))
        return true;
    }
  }
  if (has_area && point_in_polygon(px, py, edges, nedges))
    return true;
  return false;
}

/**
 * @brief Return true if a straight edge lies entirely within the closure of
 * the geometry whose edges are given
 * @details The edge is split at every crossing with an edge of the covering
 * geometry, and the midpoint of each resulting sub-segment is tested for
 * closure membership. An edge whose endpoints are both in the closure can
 * still leave it between two crossings (through a concavity or a hole), which
 * this per-sub-segment test detects.
 */
static bool
segment_within_closure(const Edge *e, Edge **aedges, int na, bool has_area)
{
  double *ts = palloc(sizeof(double) * (size_t) (2 * na + 2));
  int nt = 0;
  ts[nt++] = 0.0;
  ts[nt++] = 1.0;
  for (int i = 0; i < na; i++)
  {
    const Edge *ea = aedges[i];
    if (ea->etype == EDGE_LINEARC || ea->etype == EDGE_POLYARC)
    {
      double out[2];
      int m = arcsegm_intersect(e->x1, e->y1, e->dx, e->dy, ea, out);
      for (int k = 0; k < m; k++)
        ts[nt++] = out[k];
    }
    else
    {
      IntersectResult r = linesegm_intersect(e->x1, e->y1, e->x2, e->y2,
        ea->x1, ea->y1, ea->x2, ea->y2);
      if (r.type == INTERSECT_POINT)
        ts[nt++] = r.t0;
      else if (r.type == INTERSECT_OVERLAP)
      {
        ts[nt++] = r.t0;
        ts[nt++] = r.t1;
      }
    }
  }
  qsort(ts, (size_t) nt, sizeof(double), float8_qsort_cmp);
  bool result = true;
  for (int i = 0; i < nt - 1 && result; i++)
  {
    if (ts[i + 1] - ts[i] < MEOS_GEOM_TOLERANCE)
      continue;
    double tm = 0.5 * (ts[i] + ts[i + 1]);
    double mx = e->x1 + tm * e->dx, my = e->y1 + tm * e->dy;
    if (! edges_contain_point(mx, my, aedges, na, has_area))
      result = false;
  }
  pfree(ts);
  return result;
}

/**
 * @brief Return true if an arc edge lies entirely within the closure of the
 * geometry whose edges are given
 * @details The arc is sampled at interior angles across its span; each sample
 * must lie in the closure. Endpoints are tested by the caller.
 */
static bool
arc_within_closure(const Edge *e, Edge **aedges, int na, bool has_area)
{
  const int nsamp = 16;
  /* The turn, signed by the sense the arc is traversed (#arc_span_sweep) */
  double sweep = arc_span_sweep(e->ext->theta0, e->ext->theta1, e->ext->ccw);
  if (! e->ext->ccw)
    sweep = -sweep;
  for (int k = 1; k < nsamp; k++)
  {
    double phi = e->ext->theta0 + sweep * ((double) k / nsamp);
    double px = e->ext->cx + e->ext->radius * cos(phi);
    double py = e->ext->cy + e->ext->radius * sin(phi);
    if (! edges_contain_point(px, py, aedges, na, has_area))
      return false;
  }
  return true;
}

/**
 * @brief Return true if a geometry is a (multi)point
 */
static bool
geo_is_point(const GSERIALIZED *gs)
{
  int type = gserialized_get_type(gs);
  return type == POINTTYPE || type == MULTIPOINTTYPE;
}

/**
 * @brief Return true if a geometry is a (multi)polygon
 */
static bool
geo_is_poly(const GSERIALIZED *gs)
{
  int type = gserialized_get_type(gs);
  return type == POLYGONTYPE || type == MULTIPOLYGONTYPE;
}

/**
 * @brief Return true if the first 2D geometry covers the second, computed
 * natively
 * @details Geometry A covers geometry B when every point of B lies in the
 * closure of A, that is, B has no point in A's exterior (the DE-9IM
 * `T*****FF*` family). Every vertex of B, and the midpoint of every
 * sub-segment obtained by splitting each edge of B at its crossings with A,
 * must lie in A's closure. Supports the geometry types the clip engine
 * extracts into edges: points, (multi)lines, (multi)polygons with holes,
 * triangles, circular strings, curve polygons, and collections of these.
 * The dispatch mirrors #geom_spatialrel: an empty operand and a (multi)polygon
 * covering a (multi)point are handled by the same native
 * #meos_point_in_polygon short-circuit, so only the general case differs:
 * it reads the edges of the two geometries here, where #geom_spatialrel reads
 * them through #meos_spatialrel_ctx.
 * @pre The arguments have the same SRID
 */
bool
geo_covers2d(const GSERIALIZED *gs1, const GSERIALIZED *gs2)
{
  assert(gs1); assert(gs2);
  /* An empty geometry covers nothing and is covered by nothing, matching
   * PostGIS ST_Covers */
  if (gserialized_is_empty(gs1) || gserialized_is_empty(gs2))
    return false;
  /* Covers is reflexive: every non-empty geometry covers itself (it is a subset
   * of its own closure). Short-circuit byte-identical operands, mirroring
   * #geo_equals. This is exact and FP-free, hence environment-independent —
   * unlike the general edge test, whose point-on-boundary classification sits on
   * a floating-point knife edge for a degenerate self-covering geometry (e.g. an
   * antimeridian-wrapping H3 cell boundary), where -O2 coverage instrumentation
   * can flip the result */
  if (VARSIZE(gs1) == VARSIZE(gs2) && ! memcmp(gs1, gs2, VARSIZE(gs1)))
    return true;
  /* Bounding-box reject: covering requires the 2D boxes to overlap. Covers is a
   * planar (2D) predicate, so the reject must ignore Z; use the same canonical
   * 2D box overlap #geom_spatialrel applies before reading the edges, rather
   * than #overlaps_stbox_stbox which compares Z for a 3D/3D pair and would
   * wrongly reject geometries whose X/Y overlap but whose Z ranges are disjoint.
   * A box holding an arc is computed from it (#gserialized_hold_gbox) */
  GBOX box1, box2;
  memset(&box1, 0, sizeof(GBOX));
  memset(&box2, 0, sizeof(GBOX));
  if (gserialized_hold_gbox(gs1, &box1) && gserialized_hold_gbox(gs2, &box2) &&
      gbox_overlaps_2d(&box1, &box2) == LW_FALSE)
    return false;
  /* A (multi)polygon covering a (multi)point is resolved by the native
   * point-in-polygon test, exactly as #geom_spatialrel does before reading
   * the edges. That test answers in the direction of the polygon, so the reverse
   * pair, a (multi)point asked to cover a (multi)polygon, keeps the general
   * path below */
  if (geo_is_poly(gs1) && geo_is_point(gs2))
    return meos_point_in_polygon(gs1, gs2, COVERS);

  /* Extract the edges of both geometries */
  LWGEOM *lw1 = lwgeom_from_gserialized(gs1);
  if (! lw1)
    return false;
  LWGEOM *lw2 = lwgeom_from_gserialized(gs2);
  if (! lw2)
  {
    lwgeom_free(lw1);
    return false;
  }
  MeosArray *edges1 = geom_extract_edges(lw1);
  MeosArray *edges2 = geom_extract_edges(lw2);
  lwgeom_free(lw1); lwgeom_free(lw2);
  int na = (int) edges1->count, nb = (int) edges2->count;
  Edge **aedges = palloc(sizeof(Edge *) * na);
  Edge **bedges = palloc(sizeof(Edge *) * nb);
  for (int i = 0; i < na; i++)
    aedges[i] = (Edge *) meos_array_get_intl(edges1, i);
  for (int i = 0; i < nb; i++)
    bedges[i] = (Edge *) meos_array_get_intl(edges2, i);
  bool has_area = edges_have_area(aedges, na);

  bool result = true;
  /* Every vertex of B must lie in A's closure */
  for (int i = 0; i < nb && result; i++)
  {
    const Edge *e = bedges[i];
    if (! edges_contain_point(e->x1, e->y1, aedges, na, has_area))
      result = false;
    else if (e->etype != EDGE_POINT &&
      ! edges_contain_point(e->x2, e->y2, aedges, na, has_area))
      result = false;
  }
  /* Every edge of B must stay within A's closure */
  for (int i = 0; i < nb && result; i++)
  {
    const Edge *e = bedges[i];
    if (e->etype == EDGE_POINT)
      continue;
    if (e->etype == EDGE_LINEARC || e->etype == EDGE_POLYARC)
    {
      if (! arc_within_closure(e, aedges, na, has_area))
        result = false;
    }
    else if (! segment_within_closure(e, aedges, na, has_area))
      result = false;
  }

  edge_array_destroy(edges1);
  edge_array_destroy(edges2);
  pfree(aedges);
  pfree(bedges);
  return result;
}

static void tpointseq_dwithin_edges(const TSequence *seq, Edge **edges,
  int nedges, const RTree *rtree, Edge **cand_edges, double dist,
  const int *face, int nfaces);

/**
 * @brief Return the temporal intersection/intersects of a temporal geometric
 * point with linear interpolation and the geometry of a edge context
 * @details The temporal geometric point may be in 2D or 3D and the Z dimension
 * is also computed. Clipping several temporal points against one geometry
 * extracts and indexes its edges once, since the context outlives the call
 * @note For performance reasons the intersection is computed natively
 * instead of through ST_Intersection
 * @pre The arguments have the same SRID, the geometry is 2D and is not empty.
 * This is verified in #tgeo_restrict_geom
 */
Temporal *
tpoint_linear_inter_geom_ctx(const Temporal *temp, const void *ctxv, bool clip)
{
  assert(temp); assert(ctxv); assert(temp->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));
  assert(temp->subtype != TINSTANT);
  assert(! MEOS_FLAGS_GET_GEODETIC(temp->flags));
  const GeoEdgeCtx *ctx = (const GeoEdgeCtx *) ctxv;

  /* Bounding box test */
  STBox box1;
  tspatial_set_stbox(temp, &box1);
  if (! overlaps_stbox_stbox(&box1, &ctx->box))
  {
    if (clip)
      return NULL;
    SpanSet *ss = temporal_time(temp);
    Temporal *result = (Temporal *) tsequenceset_from_base_tstzspanset(
      BoolGetDatum(false), T_TBOOL, ss, STEP);
    pfree(ss);
    return result;
  }

  /* Initialize result to NULL to quickly clean up and return */
  Temporal *result = NULL;

  /* Initialize the static global arrays accumulating the clipping results */
  events = meos_array_create(sizeof(double));
  intervals = meos_array_create(sizeof(Span));
  periods = meos_array_create(sizeof(Span));

  /* Collect the clipping periods. Against an area they are the periods
   * within a distance of 0 of it, which the exact engine dates at the first
   * and last microseconds whose exact positions lie in the area */
  assert(temptype_subtype(temp->subtype));
  int nseqs = (temp->subtype == TSEQUENCE) ? 1 :
    ((const TSequenceSet *) temp)->count;
  for (int i = 0; i < nseqs; i++)
  {
    const TSequence *seq = (temp->subtype == TSEQUENCE) ?
      (const TSequence *) temp :
      TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, i);
    if (ctx->area)
      tpointseq_dwithin_edges(seq, ctx->edge_ptrs, ctx->nedges, ctx->rtree,
        ctx->cand_edges, 0.0, ctx->face, ctx->nfaces);
    else
      tpointseq_clip_edges(seq, ctx->edge_ptrs, ctx->nedges, ctx->rtree,
        ctx->cand_edges, ctx->box.xmax, ctx->face, ctx->par);
  }

  SpanSet *ss;
  if (periods->count == 0 && clip)
    goto cleanup_return;
  ss = periods->count ? spanset_make_exp(periods->elems, periods->count,
    periods->count, NORMALIZE, ORDER) : NULL;
  result = clip ? temporal_restrict_tstzspanset(temp, ss, REST_AT) :
    tbool_value_on_tstzspanset(temp, ss, true);
  if (ss)
    pfree(ss);

  /* Clean up and return */
cleanup_return:
  meos_array_destroy(events);
  meos_array_destroy(intervals);
  meos_array_destroy(periods);
  return result;
}

/**
 * @ingroup meos_internal_geo
 * @brief Return the temporal intersection/intersects of a temporal geometric
 * point with linear interpolation and a 2D geometry
 * @details Builds the edge context of the geometry and resolves the
 * relationship with #tpoint_linear_inter_geom_ctx
 * @pre The arguments have the same SRID, the geometry is 2D and is not empty.
 * This is verified in #tgeo_restrict_geom
 */
Temporal *
tpoint_linear_inter_geom(const Temporal *temp, const GSERIALIZED *gs,
  bool clip)
{
  assert(temp); assert(gs); assert(! gserialized_is_empty(gs));
  /* Bounding box test, made before building the context so that a rejected
   * pair does not pay for the decomposition of the geometry. An empty
   * geometry has no box to read, and the context declines to build on one,
   * so the test yields to it rather than reading a box that was never set */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (! geo_set_stbox(gs, &box2))
    return NULL;
  if (! overlaps_stbox_stbox(&box1, &box2))
  {
    if (clip)
      return NULL;
    SpanSet *ss = temporal_time(temp);
    Temporal *result = (Temporal *) tsequenceset_from_base_tstzspanset(
      BoolGetDatum(false), T_TBOOL, ss, STEP);
    pfree(ss);
    return result;
  }

  void *ctx = geo_edge_ctx_make(gs);
  if (! ctx)
    return NULL;
  Temporal *result = tpoint_linear_inter_geom_ctx(temp, ctx, clip);
  geo_edge_ctx_free(ctx);
  return result;
}

/*****************************************************************************
 * Within-distance (tDwithin / ever-always dwithin) native engine
 *
 * Distance-threshold sibling of the exact intersection engine above. The
 * within region of a geometry at distance @p dist is its Minkowski sum with a
 * closed disc of radius @p dist: a capsule around each segment, a disc around
 * each point, an annular sector around each arc, and the filled polygon
 * dilated by @p dist. For each moving-point segment the candidate boundary
 * crossing times are solved in closed form per edge (the roots of
 * dist(seg(t), edge) = dist), then each sub-interval is classified by the
 * exact interior-aware unit distance at its midpoint. This mirrors the
 * within-roots + midpoint-classification spanset assembler of the merged
 * temporal circular-buffer engine (tcbuffer_distance.c) specialized to a
 * moving point, i.e. a moving disc with radius r(t) = 0.
 *
 * A zero distance is exactly the temporal intersects relationship and is
 * delegated to #tpoint_linear_inter_geom so that tDwithin(., ., 0) is
 * bit-identical to tIntersects (including isolated contact instants, which are
 * measure-zero and therefore dropped by the positive-distance midpoint
 * classification, exactly as in the temporal circular-buffer engine).
 *****************************************************************************/

/**
 * @brief Append a candidate crossing time to the event array if it lies in
 * [0,1] (clamping tiny out-of-range values to the endpoints)
 */
static void
add_within_root(double t, MeosArray *ev)
{
  if (t > -MEOS_GEOM_TOLERANCE && t < 1.0 + MEOS_GEOM_TOLERANCE)
  {
    if (t < 0.0) t = 0.0; else if (t > 1.0) t = 1.0;
    meos_array_add_intl(ev, &t);
  }
}

/**
 * @brief Append the [0,1] roots of the quadratic @p A t^2 + @p B t + @p C to
 * the event array
 */
static void
add_within_quad_roots(double A, double B, double C, MeosArray *ev)
{
  if (fabs(A) < MEOS_GEOM_TOLERANCE)
  {
    if (fabs(B) > MEOS_GEOM_TOLERANCE)
      add_within_root(-C / B, ev);
    return;
  }
  const double disc = B * B - 4.0 * A * C;
  if (disc < 0.0)
    return;
  const double sq = sqrt(disc);
  add_within_root((-B - sq) / (2.0 * A), ev);
  add_within_root((-B + sq) / (2.0 * A), ev);
}

/* Return the candidate edges of a segment of a moving point from c0 to c1,
 * those #motion_edges_reach_search finds within @p dist into the per-thread
 * results @p rrs, which the caller reads once, written in @p cand_edges,
 * their number in @p ncand */
static Edge **
segm_cand_edges(const RTree *rtree, MeosArray *rrs, Edge **edges,
  Edge **cand_edges, int32_t srid, const double *c0, const double *c1,
  double dist, int *ncand)
{
  *ncand = motion_edges_reach_search(rtree, rrs, srid, c0, c1, 0.0, 0.0,
    dist);
  for (int j = 0; j < *ncand; j++)
    cand_edges[j] = edges[INDEX_RESULT_ID_N(rrs, j)];
  return cand_edges;
}

/**
 * @brief Add to the period array the sub-periods of a temporal sequence point
 * with linear interpolation during which it is within @p dist of a geometry
 * @param[in] face,nfaces Face each edge bounds and the number of faces, or
 * @p NULL and 0 for one face (#motion_edges_init)
 */
static void
tpointseq_dwithin_edges(const TSequence *seq, Edge **edges, int nedges,
  const RTree *rtree, Edge **cand_edges, double dist, const int *face,
  int nfaces)
{
  /* The per-thread arrays this function reads, read once: each reading
   * of a per-thread variable is a lookup of the thread */
  MeosArray *pds = periods;
  MeosArray *rrs = rtree_results;
  assert(seq); assert(edges); assert(nedges > 0);
  assert(seq->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  bool use_index = (rtree != NULL && cand_edges != NULL);
  int32_t srid = tspatial_srid((Temporal *) seq);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  const POINT2D *a = tpointinst_point2d(inst1);
  bool lower_inc = seq->period.lower_inc;
  Edge **sel_edges = edges;
  int sel_nedges = nedges;
  /* The bounds of the periods of the exact engine of one segment */
  int64 *exact_lo = palloc(sizeof(int64) * MOTION_EDGE_PERIODS * (nedges + 1));
  int64 *exact_hi = palloc(sizeof(int64) * MOTION_EDGE_PERIODS * (nedges + 1));
  MotionEdges me;
  motion_edges_init(&me, (const Edge *const *) edges, nedges, face, nfaces);
  /* Loop for each segment, a sequence of one instant being the point at
   * rest over one microsecond, within at the instant where a period starts
   * at it */
  for (int i = 1; i <= Max(seq->count - 1, 1); i++)
  {
    const TInstant *inst2 = (seq->count == 1) ? inst1 :
      TSEQUENCE_INST_N(seq, i);
    const POINT2D *b = tpointinst_point2d(inst2);
    bool upper_inc = (i < seq->count - 1) ? false : seq->period.upper_inc;

    /* Filter the edges by an R-tree, querying the box of the reach of the
     * exact engine, which holds the box of the segment grown by dist */
    const double c0[2] = {a->x, a->y}, c1[2] = {b->x, b->y};
    if (use_index)
      sel_edges = segm_cand_edges(rtree, rrs, edges, cand_edges, srid, c0,
        c1, dist, &sel_nedges);

    /* The exact engine dates the periods in whole microseconds */
    int64 D = (seq->count == 1) ? 1 : inst2->t - inst1->t;
    int np = motion_edges_dwithin_periods(c0, c1, 0.0, 0.0, &me,
      use_index ? (const Edge *const *) sel_edges : NULL, sel_nedges, dist, D,
      exact_lo, exact_hi);
    for (int j = 0; j < np; j++)
    {
      if (seq->count == 1)
      {
        if (exact_lo[j] != 0)
          continue;
        exact_hi[j] = 0;
      }
      /* A single instant on an exclusive bound is not in the sequence */
      if (exact_lo[j] == exact_hi[j] &&
          ((exact_lo[j] == 0 && ! lower_inc) ||
           (exact_hi[j] == D && ! upper_inc)))
        continue;
      Span s;
      span_set(TimestampTzGetDatum(inst1->t + exact_lo[j]),
        TimestampTzGetDatum(inst1->t + exact_hi[j]), true, true,
        T_TIMESTAMPTZ, T_TSTZSPAN, &s);
      meos_array_add_intl(pds, &s);
    }
    inst1 = inst2;
    a = b;
    lower_inc = true;
  }
  pfree(exact_lo);
  pfree(exact_hi);
  return;
}

/**
 * @ingroup meos_internal_geo
 * @brief Return a temporal Boolean that states whether a temporal geometric
 * point with linear interpolation is within a distance of a 2D geometry
 * @details Native counterpart of the polygonal-buffer approximation:
 * for a zero distance it is exactly #tpoint_linear_inter_geom_ctx
 * (tIntersects), otherwise it solves the per-segment within-distance
 * sub-intervals in closed form. The result is a temporal Boolean defined over
 * the whole time of the temporal point. Testing several temporal points
 * against one geometry extracts and indexes its edges once, since the context
 * outlives the call
 * @pre The arguments have the same SRID, are 2D and planar, and the geometry
 * is not empty and is supported by the clip engine. This is verified by the
 * caller
 */
Temporal *
tpoint_linear_dwithin_geom_ctx(const Temporal *temp, const void *ctxv,
  double dist)
{
  assert(temp); assert(ctxv); assert(temp->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));
  assert(temp->subtype != TINSTANT);
  assert(! MEOS_FLAGS_GET_GEODETIC(temp->flags));
  const GeoEdgeCtx *ctx = (const GeoEdgeCtx *) ctxv;

  /* A zero distance is exactly the temporal intersects relationship */
  if (dist <= 0.0)
    return tpoint_linear_inter_geom_ctx(temp, ctxv, false);

  /* Bounding box test: the geometry box expanded by dist must overlap the
   * temporal point box, otherwise the relationship is false throughout */
  STBox box1, box2e;
  tspatial_set_stbox(temp, &box1);
  stbox_expand_space_set(&ctx->box, dist, &box2e);
  bool overlap = overlaps_stbox_stbox(&box1, &box2e);
  if (! overlap)
  {
    SpanSet *ss = temporal_time(temp);
    Temporal *result = (Temporal *) tsequenceset_from_base_tstzspanset(
      BoolGetDatum(false), T_TBOOL, ss, STEP);
    pfree(ss);
    return result;
  }

  /* Initialize the static global arrays accumulating the results */
  events = meos_array_create(sizeof(double));
  intervals = meos_array_create(sizeof(Span));
  periods = meos_array_create(sizeof(Span));

  /* Collect the within-distance periods */
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TSEQUENCE:
      tpointseq_dwithin_edges((TSequence *) temp, ctx->edge_ptrs, ctx->nedges,
        ctx->rtree, ctx->cand_edges, dist, ctx->face, ctx->nfaces);
      break;
    default: /* TSEQUENCESET */
    {
      TSequenceSet *ss = (TSequenceSet *) temp;
      for (int i = 0; i < ss->count; i++)
        tpointseq_dwithin_edges(TSEQUENCESET_SEQ_N(ss, i), ctx->edge_ptrs,
          ctx->nedges, ctx->rtree, ctx->cand_edges, dist, ctx->face,
          ctx->nfaces);
    }
  }

  /* Assemble the temporal Boolean over the whole time of the temporal point */
  SpanSet *ss = periods->count ? spanset_make_exp(periods->elems,
    periods->count, periods->count, NORMALIZE, ORDER) : NULL;
  Temporal *result = tbool_value_on_tstzspanset(temp, ss, true);
  if (ss)
    pfree(ss);

  /* Clean up and return */
  meos_array_destroy(events);
  meos_array_destroy(intervals);
  meos_array_destroy(periods);
  return result;
}

/* Return 1 if the box of a temporal point lies apart from the box of a
 * geometry grown by a distance, so that the point is never within it, 0 if
 * the boxes meet, or -1 where the geometry has no box, an empty one; read
 * before the edge context is built, so that a rejected pair does not pay
 * for the decomposition of the geometry */
static int
tpoint_geom_box_apart(const Temporal *temp, const GSERIALIZED *gs,
  double dist)
{
  STBox box1, box2, box2e;
  tspatial_set_stbox(temp, &box1);
  if (! geo_set_stbox(gs, &box2))
    return -1;
  stbox_expand_space_set(&box2, dist, &box2e);
  return overlaps_stbox_stbox(&box1, &box2e) ? 0 : 1;
}

/**
 * @ingroup meos_internal_geo
 * @brief Return a temporal Boolean that states whether a temporal geometric
 * point with linear interpolation is within a distance of a 2D geometry
 * @details Builds the edge context of the geometry and resolves the
 * relationship with #tpoint_linear_dwithin_geom_ctx
 * @pre The arguments have the same SRID, are 2D and planar, and the geometry
 * is not empty and is supported by the clip engine. This is verified by the
 * caller
 */
Temporal *
tpoint_linear_dwithin_geom(const Temporal *temp, const GSERIALIZED *gs,
  double dist)
{
  assert(temp); assert(gs); assert(! gserialized_is_empty(gs));
  /* Bounding box test, made before building the context so that a rejected
   * pair does not pay for the decomposition of the geometry. The geometry box
   * is the one the within region reaches, so it is expanded by the distance.
   * An empty geometry has no box to read, and the context declines to build
   * on one, so the test yields to it rather than reading a box that was
   * never set */
  int apart = tpoint_geom_box_apart(temp, gs, (dist > 0.0) ? dist : 0.0);
  if (apart < 0)
    return NULL;
  if (apart)
  {
    SpanSet *ss = temporal_time(temp);
    Temporal *result = (Temporal *) tsequenceset_from_base_tstzspanset(
      BoolGetDatum(false), T_TBOOL, ss, STEP);
    pfree(ss);
    return result;
  }

  void *ctx = geo_edge_ctx_make(gs);
  if (! ctx)
    return NULL;
  Temporal *result = tpoint_linear_dwithin_geom_ctx(temp, ctx, dist);
  geo_edge_ctx_free(ctx);
  return result;
}

/* Add to an array of spans the periods during which a temporal point in 3D
 * with linear interpolation is within a distance of a geometry */
static void
tpointseq_dwithin_geom3d(const TSequence *seq, const void *ctx, double dist,
  MeosArray *spans)
{
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  bool lower_inc = seq->period.lower_inc;
  /* A sequence of one instant is the point at rest over one microsecond, whose
   * start is read */
  for (int i = 1; i <= Max(seq->count - 1, 1); i++)
  {
    const TInstant *inst2 = (seq->count == 1) ? inst1 :
      TSEQUENCE_INST_N(seq, i);
    bool upper_inc = (i < seq->count - 1) ? true : seq->period.upper_inc;
    const POINT3DZ *a = DATUM_POINT3DZ_P(tinstant_value_p(inst1));
    const POINT3DZ *b = DATUM_POINT3DZ_P(tinstant_value_p(inst2));
    int64 D = (seq->count == 1) ? 1 : inst2->t - inst1->t;
    int count;
    int64 *periods = geom_motion3d_dwithin_periods(ctx, (const double *) a,
      (const double *) b, dist, D, &count);
    for (int j = 0; j < count; j++)
    {
      int64 lo = periods[2 * j], hi = periods[2 * j + 1];
      if (seq->count == 1)
      {
        if (lo != 0)
          continue;
        hi = 0;
      }
      /* A single instant on an exclusive bound is not in the sequence */
      if (lo == hi && ((lo == 0 && ! lower_inc) || (hi == D && ! upper_inc)))
        continue;
      Span s;
      span_set(TimestampTzGetDatum(inst1->t + lo),
        TimestampTzGetDatum(inst1->t + hi), true, true, T_TIMESTAMPTZ,
        T_TSTZSPAN, &s);
      meos_array_add_intl(spans, &s);
    }
    if (periods)
      pfree(periods);
    inst1 = inst2;
    lower_inc = true;
  }
  return;
}

/**
 * @ingroup meos_internal_geo
 * @brief Return a temporal Boolean that states whether a temporal geometric
 * point with linear interpolation is within a distance of a geometry, both in
 * 3D
 * @details The periods during which each segment of the temporal point is
 * within the distance are those of #geom_motion3d_dwithin_periods. At a distance
 * of zero, this states where the temporal point intersects the geometry. A
 * geometry with an arc raises an error, as #geom_dwithin3d does
 * @pre The arguments have the same SRID and have Z, they are planar, the
 * geometry is not empty and the distance is not negative. This is verified by
 * the caller
 */
Temporal *
tpoint_linear_dwithin_geom3d(const Temporal *temp, const GSERIALIZED *gs,
  double dist)
{
  assert(temp); assert(gs); assert(! gserialized_is_empty(gs));
  assert(temp->temptype == T_TGEOMPOINT); assert(dist >= 0.0);
  assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));
  assert(MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags));
  MeosArray *spans = meos_array_create(sizeof(Span));
  /* Boxes farther apart than the distance answer false throughout */
  if (tpoint_geom_box_apart(temp, gs, dist) == 0)
  {
    void *ctx = geom_motion3d_make(gs);
    if (! ctx)
    {
      meos_array_destroy(spans);
      meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
        "The distance in 3D to a geometry of type %s is not supported",
        lwtype_name(gserialized_get_type(gs)));
      return NULL;
    }
    if (temp->subtype == TSEQUENCE)
      tpointseq_dwithin_geom3d((const TSequence *) temp, ctx, dist, spans);
    else /* TSEQUENCESET */
    {
      const TSequenceSet *ss = (const TSequenceSet *) temp;
      for (int i = 0; i < ss->count; i++)
        tpointseq_dwithin_geom3d(TSEQUENCESET_SEQ_N(ss, i), ctx, dist, spans);
    }
    geom_motion3d_free(ctx);
  }
  SpanSet *ss = spans->count ? spanset_make_exp(spans->elems, spans->count,
    spans->count, NORMALIZE, ORDER) : NULL;
  Temporal *result = tbool_value_on_tstzspanset(temp, ss, true);
  if (ss)
    pfree(ss);
  meos_array_destroy(spans);
  return result;
}

/* Return 1 if every segment of a sequence is within the distance throughout,
 * 0 at the first that is not (#motion_edges_always_within) */
static int
tpointseq_always_dwithin_edges(const TSequence *seq, const GeoEdgeCtx *ctx,
  const MotionEdges *me, double dist)
{
  int32_t srid = tspatial_srid((Temporal *) seq);
  MeosArray *rrs = rtree_results;
  const POINT2D *a = tpointinst_point2d(TSEQUENCE_INST_N(seq, 0));
  for (int i = 0; i < Max(seq->count - 1, 1); i++)
  {
    const POINT2D *b = (seq->count == 1) ? a :
      tpointinst_point2d(TSEQUENCE_INST_N(seq, i + 1));
    const double c0[2] = {a->x, a->y}, c1[2] = {b->x, b->y};
    const Edge *const *cand = NULL;
    int ncand = 0;
    if (ctx->rtree && ctx->cand_edges)
      cand = (const Edge *const *) segm_cand_edges(ctx->rtree, rrs,
        ctx->edge_ptrs, ctx->cand_edges, srid, c0, c1, dist, &ncand);
    if (! motion_edges_always_within(c0, c1, me, cand, ncand, dist))
      return 0;
    a = b;
  }
  return 1;
}

/**
 * @brief Return true if a temporal geometric point with linear interpolation
 * is always within a distance of a 2D geometry, given the edge context of
 * the geometry (#geo_edge_ctx_make)
 * @details The always quantifier reads the value over continuous time: the
 * point is within the distance at every instant of a segment where it is at
 * every fraction of it, which #motion_edges_always_within decides exactly.
 * The walk stops at the first segment that is not, a running reduction that
 * builds no temporal Boolean. A gap of a single instant, which the periods of
 * #tpoint_linear_dwithin_geom_ctx date to no whole microsecond, makes the
 * answer false. An exclusive bound changes nothing: the set of the fractions
 * where the point is farther than the distance is open
 * @pre The arguments have the same SRID, are 2D and planar, the distance is
 * not negative, the geometry is not empty and is supported by the clip engine,
 * and the box of the point meets the box of the geometry grown by the
 * distance (#tpoint_geom_box_apart). This is verified by the caller
 */
static bool
tpoint_linear_always_dwithin_geom_ctx(const Temporal *temp,
  const GeoEdgeCtx *ctx, double dist)
{
  MotionEdges me;
  motion_edges_init(&me, (const Edge *const *) ctx->edge_ptrs, ctx->nedges,
    ctx->face, ctx->nfaces);
  if (temp->subtype == TSEQUENCE)
    return tpointseq_always_dwithin_edges((const TSequence *) temp, ctx, &me,
      dist);
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  for (int i = 0; i < ss->count; i++)
    if (! tpointseq_always_dwithin_edges(TSEQUENCESET_SEQ_N(ss, i), ctx, &me,
          dist))
      return false;
  return true;
}

/**
 * @brief Return 1 if a temporal geometric point with linear interpolation is
 * always within a distance of a 2D geometry, 0 if not, or -1 where the
 * geometry has no box or no edge
 * @details Builds the edge context of the geometry and answers with
 * #tpoint_linear_always_dwithin_geom_ctx. The R-tree of the edges is built
 * only for more segments than its build pays for: an edge costs about 10^4
 * instructions to insert and about 10 to test against the box of a segment,
 * so the index answers sooner than reading every edge of every segment from
 * about 10^3 segments (#ALWAYS_DWITHIN_INDEX_SEGS)
 * @pre The arguments have the same SRID, are 2D and planar, the distance is
 * not negative, and the geometry is not empty and is supported by the clip
 * engine. This is verified by the caller
 */
int
tpoint_linear_always_dwithin_geom(const Temporal *temp,
  const GSERIALIZED *gs, double dist)
{
  assert(temp); assert(gs); assert(temp->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));
  assert(temp->subtype != TINSTANT);
  assert(dist >= 0.0);
  int apart = tpoint_geom_box_apart(temp, gs, dist);
  if (apart)
    return apart > 0 ? 0 : -1;
  int nsegs = temporal_num_instants(temp) -
    ((temp->subtype == TSEQUENCE) ? 1 : ((const TSequenceSet *) temp)->count);
  GeoEdgeCtx *ctx = geo_edge_ctx_build(gs, nsegs > ALWAYS_DWITHIN_INDEX_SEGS);
  if (! ctx)
    return -1;
  bool result = tpoint_linear_always_dwithin_geom_ctx(temp, ctx, dist);
  geo_edge_ctx_free(ctx);
  return result ? 1 : 0;
}

/* Return 1 if some segment of a sequence meets the geometry, stopping at the
 * first that does, 0 if none does (#motion_edges_ever_meets) */
static int
tpointseq_ever_inter_edges(const TSequence *seq, const GeoEdgeCtx *ctx,
  const MotionEdges *me)
{
  int32_t srid = tspatial_srid((Temporal *) seq);
  MeosArray *rrs = rtree_results;
  const POINT2D *a = tpointinst_point2d(TSEQUENCE_INST_N(seq, 0));
  int nsegs = Max(seq->count - 1, 1);
  for (int i = 0; i < nsegs; i++)
  {
    const POINT2D *b = (seq->count == 1) ? a :
      tpointinst_point2d(TSEQUENCE_INST_N(seq, i + 1));
    const double c0[2] = {a->x, a->y}, c1[2] = {b->x, b->y};
    const Edge *const *cand = NULL;
    int ncand = 0;
    if (ctx->rtree && ctx->cand_edges)
      cand = (const Edge *const *) segm_cand_edges(ctx->rtree, rrs,
        ctx->edge_ptrs, ctx->cand_edges, srid, c0, c1, 0.0, &ncand);
    if (motion_edges_ever_meets(c0, c1, me, cand, ncand,
          i > 0 || seq->period.lower_inc,
          i < nsegs - 1 || seq->period.upper_inc))
      return 1;
    a = b;
  }
  return 0;
}

/**
 * @brief Return 1 if a temporal geometric point with linear interpolation
 * ever intersects a 2D geometry, 0 if not, or -1 where the geometry has no
 * box or no edge
 * @details The ever quantifier reads the value over continuous time: a point
 * that crosses a line, or a polygon, between two microseconds meets it. The
 * temporal Boolean of #tpoint_linear_inter_geom states whole microseconds,
 * and holds no such contact. The walk stops at the first segment that meets
 * the geometry
 * @pre The arguments have the same SRID and are planar, and the geometry is
 * 2D, not empty, and supported by the clip engine. This is verified by the
 * caller
 */
int
tpoint_linear_ever_inter_geom(const Temporal *temp, const GSERIALIZED *gs)
{
  assert(temp); assert(gs); assert(temp->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));
  assert(temp->subtype != TINSTANT);
  int apart = tpoint_geom_box_apart(temp, gs, 0.0);
  if (apart)
    return apart > 0 ? 0 : -1;
  int nsegs = temporal_num_instants(temp) -
    ((temp->subtype == TSEQUENCE) ? 1 : ((const TSequenceSet *) temp)->count);
  GeoEdgeCtx *ctx = geo_edge_ctx_build(gs, nsegs > ALWAYS_DWITHIN_INDEX_SEGS);
  if (! ctx)
    return -1;
  MotionEdges me;
  motion_edges_init(&me, (const Edge *const *) ctx->edge_ptrs, ctx->nedges,
    ctx->face, ctx->nfaces);
  int result = 0;
  if (temp->subtype == TSEQUENCE)
    result = tpointseq_ever_inter_edges((const TSequence *) temp, ctx, &me);
  else
  {
    const TSequenceSet *ss = (const TSequenceSet *) temp;
    for (int i = 0; i < ss->count && ! result; i++)
      result = tpointseq_ever_inter_edges(TSEQUENCESET_SEQ_N(ss, i), ctx,
        &me);
  }
  geo_edge_ctx_free(ctx);
  return result;
}

/*****************************************************************************
 * Temporal distance (tDistance) native engine
 *
 * Distance-value sibling of the within-distance engine above. It produces the
 * temporal float distance from a moving point to a whole (possibly curved) 2D
 * geometry, lifting the point-operand-only restriction of the generic lifting
 * path (whose per-segment turning-point function can only represent the
 * distance to a single static point, i.e. at most one interior extremum).
 *
 * For each trajectory segment the distance to the geometry is the pointwise
 * minimum, over all edges, of the exact point-to-edge distance. Its turning
 * points are the union of the per-edge critical times: the perpendicular-foot
 * and endpoint-closest-approach times of a straight edge, the radial extremum
 * and angular-sector crossing times of an arc edge, and the region-boundary
 * times where the nearest feature of an edge changes. At every such time the
 * exact distance to the whole geometry is emitted as a temporal float instant,
 * with linear interpolation in between, exactly as the point-to-point temporal
 * distance samples its analytic turning points. The global minimum of the
 * distance over a segment is min over edges of the per-edge minimum over the
 * segment (the two minimisations commute), so emitting every per-edge extremum
 * makes minValue exact.
 *****************************************************************************/

/** The edges of a geometry the temporal distance of a point reads */
typedef struct
{
  Edge **edges;     /**< Edges of the geometry */
  Edge **cedges;    /**< The same edges scaled by 2^@p k */
  Edge **cand;      /**< Room for @p nedges edges, the candidates of an instant */
  double *lower;    /**< Room for @p nedges lower bounds of their distances */
  int nedges;       /**< Number of edges */
  const int *face;  /**< Face each edge bounds (#GeoEdgeCtx) */
  uint8 *par;       /**< Parity of each face (#point_in_polygon_impl) */
  int *run;         /**< First edge of each run of edges bounding one face, one
                         past the last after them */
  int nruns;        /**< Number of runs */
  int k;            /**< Power of two of the scaling */
  bool straight;    /**< True for a geometry of points and segments */
  bool polygon;     /**< True where an edge bounds a polygon */
} DistGeomCtx;

/**
 * @brief Return the exact distance from a point to the whole geometry
 * @details The distance takes the polygon interior into account: a point
 * inside a filled polygon is at distance zero.
 */
static double
point_geom_dist(double px, double py, const DistGeomCtx *ctx)
{
  Edge **edges = ctx->edges;
  const int nedges = ctx->nedges;
  double best = point_edge_dist2(px, py, edges[0]);
  for (int i = 1; i < nedges; i++)
  {
    const double d2 = point_edge_dist2(px, py, edges[i]);
    if (d2 < best)
      best = d2;
  }
  /* On (or numerically on) the boundary: distance is zero */
  if (best <= MEOS_GEOM_TOLERANCE)
    return 0.0;
  /* Strictly inside a filled polygon: distance is zero. The horizontal-ray
   * even-odd test of #point_in_polygon miscounts when the query height aligns
   * exactly with a vertex or an arc junction, which the turning-point sampler
   * can hit deterministically. Take the majority vote of the test at the point
   * and at two tiny vertical nudges that move the ray off any aligned junction;
   * the nudge is far below any real feature size so a strictly interior or
   * strictly exterior point is unaffected */
  const double eps = 1e-9 * Max(1.0, fabs(py));
  int inside = 0;
  for (int i = -1; i <= 1; i++)
    inside += point_in_polygon_impl(px, py + i * eps, edges, nedges, NULL, 0.0,
      0.0, NULL, false, NULL, ctx->face, ctx->par);
  return (inside >= 2) ? 0.0 : sqrt(best);
}

/**
 * @brief Append to the event array the [0,1] trajectory-segment critical times
 * of the distance from the moving point to one edge
 * @details The candidates are the local extrema and nearest-feature switch
 * times of the exact point-to-edge distance: for a point the single closest
 * approach; for a straight edge the perpendicular-foot time, the two
 * endpoint-closest-approach times, and the two foot-parameter region
 * boundaries; for an arc edge the radial extremum, the supporting-circle
 * crossings (where the distance reaches its zero minimum), the two
 * endpoint-closest approaches, and the two angular-sector boundary crossings.
 * Spurious candidates are harmless because the distance value emitted at each
 * time is the exact distance to the whole geometry
 */
static void
distance_cands_from_edge(double ax, double ay, double rx, double ry,
  const Edge *e, MeosArray *ev)
{
  const double A = rx * rx + ry * ry;
  /* Constant (zero-length) trajectory segment: no interior turning point */
  if (A == 0.0)
    return;
  switch (e->etype)
  {
    case EDGE_POINT:
    {
      const double wx = ax - e->x1, wy = ay - e->y1;
      add_within_root(-(wx * rx + wy * ry) / A, ev);
      return;
    }
    case EDGE_LINESEG:
    case EDGE_POLYSEG:
    {
      const double w0x = ax - e->x1, w0y = ay - e->y1;
      const double w1x = ax - e->x2, w1y = ay - e->y2;
      /* Closest approach to each segment endpoint */
      add_within_root(-(w0x * rx + w0y * ry) / A, ev);
      add_within_root(-(w1x * rx + w1y * ry) / A, ev);
      const double ux = e->x2 - e->x1, uy = e->y2 - e->y1;
      const double l2 = ux * ux + uy * uy;
      if (l2 > 0.0)
      {
        /* Perpendicular-foot time (moving point on the supporting line) */
        const double k1 = rx * uy - ry * ux;
        if (k1 != 0.0)
          add_within_root(-(w0x * uy - w0y * ux) / k1, ev);
        /* Foot-parameter region boundaries (s = 0 and s = 1) */
        const double ru = rx * ux + ry * uy;
        if (ru != 0.0)
        {
          const double w0u = w0x * ux + w0y * uy;
          add_within_root(-w0u / ru, ev);
          add_within_root((l2 - w0u) / ru, ev);
        }
      }
      return;
    }
    case EDGE_LINEARC:
    case EDGE_POLYARC:
    {
      const double wx = ax - e->ext->cx, wy = ay - e->ext->cy;
      /* Radial extremum: the time at which || P(t) - center || is stationary
       * (the distance-to-arc minimum when the segment stays on one side of the
       * supporting circle) */
      add_within_root(-(wx * rx + wy * ry) / A, ev);
      /* Supporting-circle crossings, where the distance to the arc reaches its
       * zero minimum (a kink not seen by the radial extremum): the roots of
       * || P(t) - center ||^2 = radius^2 */
      add_within_quad_roots(A, 2.0 * (wx * rx + wy * ry),
        wx * wx + wy * wy - e->ext->radius * e->ext->radius, ev);
      /* Closest approach to each arc endpoint */
      const double w0x = ax - e->x1, w0y = ay - e->y1;
      const double w1x = ax - e->x2, w1y = ay - e->y2;
      add_within_root(-(w0x * rx + w0y * ry) / A, ev);
      add_within_root(-(w1x * rx + w1y * ry) / A, ev);
      /* Angular-sector boundary crossings (rays from the center through the
       * arc endpoints) */
      const double d0x = e->x1 - e->ext->cx, d0y = e->y1 - e->ext->cy;
      const double den0 = rx * d0y - ry * d0x;
      if (fabs(den0) > MEOS_GEOM_TOLERANCE)
        add_within_root(-(wx * d0y - wy * d0x) / den0, ev);
      const double d1x = e->x2 - e->ext->cx, d1y = e->y2 - e->ext->cy;
      const double den1 = rx * d1y - ry * d1x;
      if (fabs(den1) > MEOS_GEOM_TOLERANCE)
        add_within_root(-(wx * d1y - wy * d1x) / den1, ev);
      return;
    }
  }
}

/**
 * @brief Write in the candidates of @p ctx the edges whose distance to the
 * point at the fraction @p f of the segment from @p a to @p b may be the
 * least, and return their number
 * @details The point in doubles, on the coordinates scaled by 2^k, with a
 * bound on its error, set in @p px, @p py and @p ep: each coordinate within 8
 * units in the last place of the largest coordinate of the ends, so the point
 * within 12 of them, plus the error @p ef of the fraction times the length of
 * the segment, the floor bounding an underflow. The distance to each edge in
 * doubles is within 32 units in the last place of the largest coordinate it
 * reads of the distance of that point: the candidates are the edges whose
 * lower bound does not exceed the least upper bound
 */
static int
distance_geom_cands(const POINT2D *a, const POINT2D *b, double f, double ef,
  const DistGeomCtx *ctx, double *px, double *py, double *ep)
{
  const int k = ctx->k;
  const double ax = ldexp(a->x, k), ay = ldexp(a->y, k);
  const double bx = ldexp(b->x, k), by = ldexp(b->y, k);
  *px = ax + f * (bx - ax);
  *py = ay + f * (by - ay);
  const double mp = Max(Max(fabs(ax), fabs(bx)), Max(fabs(ay), fabs(by)));
  *ep = 12.0 * DBL_EPSILON * mp + 0x1p-1060 +
    ef * (fabs(bx - ax) + fabs(by - ay)) * (1.0 + 4.0 * DBL_EPSILON);
  double hi = DBL_MAX;
  for (int i = 0; i < ctx->nedges; i++)
  {
    const Edge *e = ctx->cedges[i];
    const double m = Max(Max(Max(fabs(*px), fabs(*py)),
      Max(fabs(e->x1), fabs(e->y1))), Max(fabs(e->x2), fabs(e->y2)));
    const double d = sqrt(point_edge_dist2(*px, *py, e));
    const double err = *ep + 32.0 * DBL_EPSILON * m + 0x1p-1060;
    ctx->lower[i] = d - err;
    if (d + err < hi)
      hi = d + err;
  }
  int ncand = 0;
  for (int i = 0; i < ctx->nedges; i++)
  {
    if (ctx->lower[i] <= hi)
      ctx->cand[ncand++] = ctx->edges[i];
  }
  return ncand;
}

/**
 * @brief Return the distance to a geometry of points and segments, given as
 * an edge array, of the point moving from @p a to @p b at the reading @p at,
 * its fraction within @p ef of @p f
 * @details The double nearest the exact distance of the point there, read in
 * two layers. First the point and its distance to each edge in doubles
 * (#distance_geom_cands), and the exact distance of the candidates alone
 * (#point_motion_edges_distance_at). The point is then inside a polygon as
 * the point of doubles is (#point_in_polygon_impl) where its exact distance
 * to the edges exceeds the error of that point, and otherwise as the exact
 * crossings of its rings say (#point_motion_in_polygon_at)
 */
static double
tpoint_distance_geom_exact(const POINT2D *a, const POINT2D *b, double f,
  double ef, const MotionAt *at, const DistGeomCtx *ctx)
{
  const double p0[2] = {a->x, a->y}, p1[2] = {b->x, b->y};
  double px, py, ep;
  int ncand = distance_geom_cands(a, b, f, ef, ctx, &px, &py, &ep);
  double best = point_motion_edges_distance_at(p0, p1, at, ctx->cand, ncand);
  if (best == 0.0 || ! ctx->polygon)
    return best;
  /* The exact point and the point of doubles lie on the same side of every
   * ring where the exact distance exceeds the error of the second */
  const int k = ctx->k;
  if (best * (1.0 - 2.0 * DBL_EPSILON) > ldexp(ep, -k))
    return point_in_polygon_impl(ldexp(px, -k), ldexp(py, -k), ctx->edges,
      ctx->nedges, NULL, 0.0, 0.0, NULL, true, NULL, ctx->face, ctx->par) ?
      0.0 : best;
  for (int i = 0; i < ctx->nruns; i++)
    if (point_motion_in_polygon_at(p0, p1, at, &ctx->edges[ctx->run[i]],
          ctx->run[i + 1] - ctx->run[i]))
      return 0.0;
  return best;
}

/**
 * @brief Return the distance at the timestamp @p t of the point moving from
 * @p a at @p s0 to @p b at @p s1 to a geometry given as an edge array
 * @details For a geometry of points and segments the double nearest the exact
 * distance of the point at that exact microsecond
 * (#tpoint_distance_geom_exact). For a geometry with an arc the distance of
 * the point at the parameter of @p t on the segment (#point_geom_dist)
 */
static double
tpoint_distance_geom_at(const POINT2D *a, const POINT2D *b, TimestampTz s0,
  TimestampTz s1, TimestampTz t, const DistGeomCtx *ctx)
{
  if (! ctx->straight)
  {
    if (t <= s0)
      return point_geom_dist(a->x, a->y, ctx);
    if (t >= s1)
      return point_geom_dist(b->x, b->y, ctx);
    const double p = (double) (t - s0) / (double) (s1 - s0);
    return point_geom_dist(a->x + p * (b->x - a->x),
      a->y + p * (b->y - a->y), ctx);
  }
  /* A point at rest at a single instant is read over one microsecond */
  if (s1 <= s0)
    s1 = s0 + 1;
  MotionAt at = {NULL, EDGE_EVENT_NEAR_START, s0, s1, t};
  return tpoint_distance_geom_exact(a, b,
    (double) (t - s0) / (double) (s1 - s0), 0.0, &at, ctx);
}

/* An instant of the temporal distance at an event and its value */
typedef struct
{
  TimestampTz t;
  double v;
} DistGeomEvent;

/* Comparator of the events by their instant */
static int
dist_geom_event_cmp(const void *x, const void *y)
{
  return timestamptz_cmp_internal(((const DistGeomEvent *) x)->t,
    ((const DistGeomEvent *) y)->t);
}

/**
 * @brief Append to @p instants the instants of the interior events of the
 * distance of the point moving from @p a at @p s0 to @p b at @p s1 to a
 * geometry of points and segments, and return their number
 * @details Each event is an exact fraction of the segment
 * (#point_motion_edge_event): the closest approach to a vertex, the crossing
 * of the line of an edge and the passes of the foot of the point over the
 * ends of an edge. It is dated at its nearest microsecond, a tie going to the
 * even timestamp, and states the value at the event over continuous time
 * (#tpoint_distance_geom_exact), so a meeting of the point and the geometry
 * states 0. An event whose nearest microsecond is a bound makes no instant,
 * the bound stating its own value, and the events dated on one microsecond
 * make one instant stating the least of their values
 */
static int
tpointseg_distance_geom_events(const POINT2D *a, const POINT2D *b,
  TimestampTz s0, TimestampTz s1, const DistGeomCtx *ctx, MeosArray *evs,
  TInstant **instants)
{
  const double p0[2] = {a->x, a->y}, p1[2] = {b->x, b->y};
  evs->count = 0;
  for (int j = 0; j < ctx->nedges; j++)
  {
    const Edge *e = ctx->edges[j];
    const int nevents = (e->etype == EDGE_POINT) ? 1 : 5;
    for (int w = 0; w < nevents; w++)
    {
      MotionAt at = {e, (EdgeEvent) w, s0, s1, 0};
      DistGeomEvent ev;
      double f;
      if (! point_motion_edge_event(p0, p1, s0, s1, e, at.which, &ev.t, &f))
        continue;
      ev.v = tpoint_distance_geom_exact(a, b, f, 4.0 * DBL_EPSILON * f, &at,
        ctx);
      meos_array_add_intl(evs, &ev);
    }
  }
  if (evs->count == 0)
    return 0;
  DistGeomEvent *ev = (DistGeomEvent *) evs->elems;
  qsort(ev, evs->count, sizeof(DistGeomEvent), dist_geom_event_cmp);
  int n = 0;
  for (int i = 0; i < (int) evs->count; i++)
  {
    TimestampTz t = ev[i].t;
    double v = ev[i].v;
    while (i + 1 < (int) evs->count && ev[i + 1].t == t)
    {
      i++;
      v = Min(v, ev[i].v);
    }
    instants[n++] = tinstant_make(Float8GetDatum(v), T_TFLOAT, t);
  }
  return n;
}

/**
 * @brief Return the temporal float distance of one temporal sequence point
 * with linear interpolation to a geometry given as an edge array
 * @details The value at each instant is the distance at that instant
 * (#tpoint_distance_geom_at). The instants are those of the sequence and its
 * interior turning points (#distance_cands_from_edge), each dated as the
 * crossings of the temporal types are. The turning points are parameters along
 * a segment, which a scaling by a power of two leaves as they are, so they are
 * read on the edges and the points scaled by 2^k of @p ctx, which keep the
 * squares of their coordinates within the doubles
 */
static TSequence *
tpointseq_distance_geom(const TSequence *seq, const DistGeomCtx *ctx)
{
  /* The per-thread arrays this function reads, read once: each reading
   * of a per-thread variable is a lookup of the thread */
  MeosArray *evs = events;
  assert(seq); assert(ctx); assert(ctx->nedges > 0);
  Edge **cedges = ctx->cedges;
  const int nedges = ctx->nedges, scale = ctx->k;
  assert(seq->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Singleton sequence */
  if (seq->count == 1)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
    const POINT2D *p = tpointinst_point2d(inst);
    double d = tpoint_distance_geom_at(p, p, inst->t, inst->t, inst->t, ctx);
    TInstant *resinst = tinstant_make(Float8GetDatum(d), T_TFLOAT, inst->t);
    TSequence *res = tsequence_make(&resinst, 1, true, true, LINEAR, NORMALIZE);
    pfree(resinst);
    return res;
  }

  /* One segment offers at most six interior turning parameters per edge, but
   * the loop below discards every candidate outside the open segment, every
   * duplicate within MEOS_GEOM_TOLERANCE and every one that does not advance
   * the timestamp, so that count bounds the CANDIDATES of one segment and never
   * the result. Sizing the result array by the product of the instant count and
   * that bound asks for memory neither the result nor the candidates ever need,
   * and the request grows with the geometry: one sequence of an 18971-instant
   * trip reaches 1.10 GB against an area of 1215 points, which palloc refuses,
   * while the same trip answers for an area of 789. The array therefore holds
   * what a result certainly carries and grows on demand, doubling as the
   * dynamic arrays of geo_funcs.c do. */
  int maxinsts = seq->count + 64;
  TInstant **instants = palloc(sizeof(TInstant *) * maxinsts);
  int ninsts = 0;
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  const POINT2D *a = tpointinst_point2d(inst1);
  {
    const TInstant *instb = TSEQUENCE_INST_N(seq, 1);
    instants[ninsts++] = tinstant_make(Float8GetDatum(tpoint_distance_geom_at(
      a, tpointinst_point2d(instb), inst1->t, instb->t,
      inst1->t, ctx)), T_TFLOAT, inst1->t);
  }
  /* Loop for each segment */
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    const POINT2D *b = tpointinst_point2d(inst2);
    if (ctx->straight)
    {
      /* At most one instant per event of each edge plus the end instant */
      if (ninsts + 5 * nedges + 1 > maxinsts)
      {
        maxinsts = Max(ninsts + 5 * nedges + 1, 2 * maxinsts);
        instants = repalloc(instants, sizeof(TInstant *) * maxinsts);
      }
      ninsts += tpointseg_distance_geom_events(a, b, inst1->t, inst2->t, ctx,
        evs, &instants[ninsts]);
      instants[ninsts++] = tinstant_make(Float8GetDatum(
        tpoint_distance_geom_at(a, b, inst1->t, inst2->t, inst2->t, ctx)),
        T_TFLOAT, inst2->t);
      inst1 = inst2;
      a = b;
      continue;
    }
    const double ax = ldexp(a->x, scale), ay = ldexp(a->y, scale),
      rx = ldexp(b->x, scale) - ax, ry = ldexp(b->y, scale) - ay;

    /* Gather the interior turning points of the distance to every edge */
    evs->count = 0;
    for (int j = 0; j < nedges; j++)
      distance_cands_from_edge(ax, ay, rx, ry, cedges[j], evs);

    /* Sort the candidate parameters and emit an instant for each interior one
     * with the exact distance to the whole geometry */
    qsort(evs->elems, evs->count, sizeof(double), float8_qsort_cmp);
    const double *ev = (double *) evs->elems;

    /* This segment appends at most one instant per surviving candidate plus its
     * end instant */
    if (ninsts + (int) evs->count + 1 > maxinsts)
    {
      maxinsts = Max(ninsts + (int) evs->count + 1, 2 * maxinsts);
      instants = repalloc(instants, sizeof(TInstant *) * maxinsts);
    }

    const double duration = (double) (inst2->t - inst1->t);
    TimestampTz prevt = inst1->t;
    for (int k = 0; k < (int) evs->count; k++)
    {
      const double p = ev[k];
      if (! (p > 0.0 && p < 1.0))
        continue;
      TimestampTz t = inst1->t + (TimestampTz) (duration * p);
      /* Keep the instants strictly increasing and off the segment endpoints */
      if (t <= prevt || t >= inst2->t)
        continue;
      instants[ninsts++] = tinstant_make(Float8GetDatum(
        tpoint_distance_geom_at(a, b, inst1->t, inst2->t, t, ctx)), T_TFLOAT,
        t);
      prevt = t;
    }
    /* End instant of the segment */
    instants[ninsts++] = tinstant_make(Float8GetDatum(
      tpoint_distance_geom_at(a, b, inst1->t, inst2->t, inst2->t, ctx)),
      T_TFLOAT, inst2->t);
    inst1 = inst2;
    a = b;
  }

  return tsequence_make_free(instants, ninsts, seq->period.lower_inc,
    seq->period.upper_inc, LINEAR, NORMALIZE);
}

/**
 * @ingroup meos_internal_geo
 * @brief Return the temporal float distance between a temporal geometric point
 * with linear interpolation and a 2D geometry
 * @details Native counterpart of the generic distance lifting for a
 * non-point geometry operand: the distance to a multi-edge or curved target
 * has an arbitrary number of turning points per segment which the point-only
 * base turning-point function cannot represent. The result is a temporal float
 * with linear interpolation whose values at the analytic turning points and at
 * the trajectory instants are the exact distance to the geometry
 * @pre The arguments have the same SRID, are 2D and planar, and the geometry
 * is not empty and is supported by the clip engine. This is verified by the
 * caller
 */
Temporal *
tpoint_linear_distance_geom(const Temporal *temp, const GSERIALIZED *gs)
{
  assert(temp); assert(gs); assert(temp->temptype == T_TGEOMPOINT);
  assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));
  assert(temp->subtype != TINSTANT);
  assert(! MEOS_FLAGS_GET_GEODETIC(temp->flags));
  assert(! gserialized_is_empty(gs));

  /* Extract the edges, each with the face it bounds */
  GeoEdgeCtx *gctx = geo_edge_ctx_build(gs, false);
  if (! gctx)
    return NULL;
  const MeosArray *edges = gctx->edges;
  Edge **edge_ptrs = gctx->edge_ptrs;

  /* A geometry of points and segments is read exactly at every instant */
  bool straight = true;
  for (int i = 0; i < (int) edges->count && straight; i++)
    straight = edge_ptrs[i]->etype == EDGE_POINT ||
      edge_ptrs[i]->etype == EDGE_LINESEG ||
      edge_ptrs[i]->etype == EDGE_POLYSEG;

  /* Static array accumulating the events of a segment: their instants and
   * values for a geometry of points and segments, their fractions otherwise */
  events = meos_array_create(straight ? sizeof(DistGeomEvent) : sizeof(double));

  /* The turning points are read in doubles, on coordinates scaled by a power
   * of two that brings the largest near 1 where its square would leave the
   * doubles. A geometry with an arc reads its distances in doubles too
   * (#point_edge_dist2), which leave the doubles from 2^510; the rings of an
   * areal geometry are told from its linework exactly at every magnitude
   * (#ring_area_sign) */
  const double mag = Max(tspatial_magnitude(temp), geo_magnitude(gs));
  if (! straight && mag >= 0x1p510)
  {
    meos_array_destroy(events);
    geo_edge_ctx_free(gctx);
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The temporal distance of a temporal point to a geometry with an arc "
      "and a coordinate of magnitude 2^510 or more is not supported");
    return NULL;
  }
  int k = 0;
  Edge **cedge_ptrs = edge_ptrs;
  Edge *cedges = NULL;
  if (straight && mag > 0.0 && (mag > 0x1p500 || mag < 0x1p-500))
  {
    k = - ilogb(mag);
    cedges = palloc(sizeof(Edge) * edges->count);
    cedge_ptrs = palloc(sizeof(Edge *) * edges->count);
    for (int i = 0; i < (int) edges->count; i++)
    {
      cedges[i] = *edge_ptrs[i];
      cedges[i].x1 = ldexp(cedges[i].x1, k);
      cedges[i].y1 = ldexp(cedges[i].y1, k);
      cedges[i].x2 = ldexp(cedges[i].x2, k);
      cedges[i].y2 = ldexp(cedges[i].y2, k);
      cedge_ptrs[i] = &cedges[i];
    }
  }

  DistGeomCtx ctx;
  ctx.edges = edge_ptrs;
  ctx.cedges = cedge_ptrs;
  ctx.cand = palloc(sizeof(Edge *) * edges->count);
  ctx.lower = palloc(sizeof(double) * edges->count);
  ctx.nedges = (int) edges->count;
  ctx.k = k;
  ctx.straight = straight;
  ctx.face = gctx->face;
  ctx.par = gctx->par;
  /* The rings of a surface follow one another (#dist_geom_collect), so a run
   * holds whole surfaces, those of a face the members of a multipolygon, which
   * share no interior */
  ctx.run = palloc(sizeof(int) * (edges->count + 1));
  ctx.nruns = 0;
  for (int i = 0; i < ctx.nedges; i++)
    if (i == 0 || (gctx->face && gctx->face[i] != gctx->face[i - 1]))
      ctx.run[ctx.nruns++] = i;
  ctx.run[ctx.nruns] = ctx.nedges;
  ctx.polygon = false;
  for (int i = 0; i < (int) edges->count; i++)
    ctx.polygon |= (edge_ptrs[i]->etype == EDGE_POLYSEG);

  Temporal *result;
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TSEQUENCE)
    result = (Temporal *) tpointseq_distance_geom((TSequence *) temp,
      &ctx);
  else /* TSEQUENCESET */
  {
    const TSequenceSet *ss = (TSequenceSet *) temp;
    TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
    for (int i = 0; i < ss->count; i++)
      sequences[i] = tpointseq_distance_geom(TSEQUENCESET_SEQ_N(ss, i),
        &ctx);
    result = (Temporal *) tsequenceset_make_free(sequences, ss->count,
      NORMALIZE);
  }

  /* Clean up and return */
  meos_array_destroy(events);
  pfree(ctx.cand); pfree(ctx.lower); pfree(ctx.run);
  if (cedges)
  {
    pfree(cedges); pfree(cedge_ptrs);
  }
  geo_edge_ctx_free(gctx);
  return result;
}

/**
 * @brief Return a temporal geometric point with linear interpolation
 * restricted to a 2D geometry
 * @details The temporal point may be 2D or 3D and the Z dimension is also
 * computed
 * @pre The arguments have the same SRID, the geometry is 2D and is not empty.
 * This is verified in #tgeo_restrict_geom
 */
Temporal *
tpoint_linear_restrict_geom(const Temporal *temp, const GSERIALIZED *gs,
  bool atfunc)
{
  assert(temp); assert(gs); assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));

  /* Compute atGeometry for the temporal point */
  Temporal *result_at = tpoint_linear_inter_geom(temp, gs, true);

  /* If "at" restriction, return */
  if (atfunc)
    return result_at;

  /* If "minus" restriction, compute the complement wrt time */
  if (! result_at)
    /* Nothing intersects the geometry, so the result is the whole value. Return
     * it in the same container the partial-minus path below produces (a
     * continuous sequence yields a sequence set) so that minusGeometry is
     * container-consistent with tgeo_restrict_geom whether or not the geometry
     * is met. */
    return (temp->subtype == TSEQUENCE) ?
      (Temporal *) tsequence_as_tsequenceset((const TSequence *) temp) :
      temporal_copy(temp);

  SpanSet *ss = temporal_time(result_at);
  Temporal *result = temporal_restrict_tstzspanset(temp, ss, atfunc);
  pfree(ss); pfree(result_at);
  return result;
}

/*****************************************************************************/