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
 * @brief Swept-edge-polygon clip primitive (M1 + M2)
 * @details Computes time intervals during which a moving polygon edge
 * intersects a static polygon. The swept envelope of the edge between
 * two timestamps is:
 * - M1 (pure translation): a parallelogram; P(u, t) is affine in
 * both u and t. Boundary residuals are linear → closed form.
 * - M2 (rotation, 2D only): a curved quadrilateral whose two
 * "lateral" sides are arcs; P(u, t) is non-linear in t. Boundary
 * residuals are `a + b*t + c*cos(theta(t)) + d*sin(theta(t))`.
 * They are the cross products of the distance walk, whose roots
 * #distfun_roots isolates, none missed.
 *
 * Note: "trapezoid" in this codebase refers to the shape swept by a
 * tcbuffer segment (two circle arcs + two tangent lines), implemented
 * in trapezoid_make(). The trgeo swept quadrilateral is a distinct
 * shape — do not conflate the two.
 *
 * 3D pose input is rejected: trgeometry surfaces operate in 2D
 * (PostGIS curve arithmetic bottoms out in 2D).
 *
 * Geographic input is approximated as Euclidean — same status as
 * tpoint_geom_clip.c. Fixing geographic correctly (great-circle
 * trajectories, spherical point-in-polygon) is a separate work item.
 */

#include "geo/geo_funcs.h"
#include "rgeo/trgeo_geom_clip.h"
#include "rgeo/trgeo_distwalk.h"

/* C */
#include <math.h>
#include <stdlib.h>
/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include "temporal/span.h"
#include "temporal/meos_catalog.h"
#include "pose/pose.h"
#include "geo/tgeo_spatialfuncs.h"

/*****************************************************************************
 * Tunables
 *****************************************************************************/

/* Floating-point tolerance — matches the convention in tpoint_geom_clip.c */


/*****************************************************************************
 * Common helpers
 *****************************************************************************/

static int
double_cmp(const void *a, const void *b)
{
  double da = *(const double *)a, db = *(const double *)b;
  if (da < db) return -1;
  if (da > db) return 1;
  return 0;
}

/**
 * @brief Append a critical t to an events buffer if it lies in [0, 1]
 * @details Tolerance-aware: out-of-range values within MEOS_GEOM_TOLERANCE are
 * clamped.
 */
static inline void
push_event(double t, double *events, int *nevents, int cap)
{
  if (t < -MEOS_GEOM_TOLERANCE || t > 1.0 + MEOS_GEOM_TOLERANCE)
    return;
  if (t < 0.0) t = 0.0;
  if (t > 1.0) t = 1.0;
  if (*nevents < cap)
    events[(*nevents)++] = t;
}

/**
 * @brief Test whether segments (sa, sb) and (pa, pb) intersect
 * @details Returns true on any non-empty intersection (point or overlap).
 */
static bool
segments_intersect(double sax, double say, double sbx, double sby,
  double pax, double pay, double pbx, double pby)
{
  double rx = sbx - sax, ry = sby - say;
  double sx = pbx - pax, sy = pby - pay;
  double rxs = rx * sy - ry * sx;
  double qpx = pax - sax, qpy = pay - say;
  if (fabs(rxs) < MEOS_GEOM_TOLERANCE)
  {
    double qpxr = qpx * ry - qpy * rx;
    if (fabs(qpxr) > MEOS_GEOM_TOLERANCE) return false;
    double r2 = rx * rx + ry * ry;
    if (r2 < MEOS_GEOM_TOLERANCE) return false;
    double t0 = (qpx * rx + qpy * ry) / r2;
    double t1 = t0 + (sx * rx + sy * ry) / r2;
    if (t0 > t1) { double tmp = t0; t0 = t1; t1 = tmp; }
    return (t1 >= -MEOS_GEOM_TOLERANCE && t0 <= 1.0 + MEOS_GEOM_TOLERANCE);
  }
  double t = (qpx * sy - qpy * sx) / rxs;
  double u = (qpx * ry - qpy * rx) / rxs;
  return (t >= -MEOS_GEOM_TOLERANCE && t <= 1.0 + MEOS_GEOM_TOLERANCE &&
          u >= -MEOS_GEOM_TOLERANCE && u <= 1.0 + MEOS_GEOM_TOLERANCE);
}

/**
 * @brief Ray-cast point-in-polygon test against a closed POINTARRAY
 * @details Returns 1 if (x, y) is strictly inside, 0 if outside or on boundary.
 * Holes are not considered (exterior ring only).
 */
static int
point_in_ring(double x, double y, const POINTARRAY *pa)
{
  if (! pa || pa->npoints < 3)
    return 0;
  int inside = 0;
  for (uint32_t i = 0, j = pa->npoints - 1; i < pa->npoints; j = i++)
  {
    const POINT2D *pi = getPoint2d_cp(pa, i);
    const POINT2D *pj = getPoint2d_cp(pa, j);
    if (((pi->y > y) != (pj->y > y)) &&
        (x < (pj->x - pi->x) * (y - pi->y) /
                (pj->y - pi->y) + pi->x))
      inside = !inside;
  }
  return inside;
}

/**
 * @brief Test whether a fixed (already-computed-in-world-space) line segment
 * intersects the polygon described by `pa`
 * @details Caller passes the moving edge's world-space endpoints at the test
 * time. Both M1 (linear translation) and M2 (rotational pose) use this helper
 * after computing their respective endpoints; the difference between the two
 * regimes lives in the endpoint computation, not here.
 */
static bool
segment_intersects_polygon(double sax, double say, double sbx, double sby,
  const POINTARRAY *pa)
{
  if (point_in_ring(sax, say, pa) || point_in_ring(sbx, sby, pa))
    return true;
  for (uint32_t i = 0, j = pa->npoints - 1; i < pa->npoints; j = i++)
  {
    const POINT2D *pi = getPoint2d_cp(pa, i);
    const POINT2D *pj = getPoint2d_cp(pa, j);
    if (segments_intersect(sax, say, sbx, sby, pj->x, pj->y, pi->x, pi->y))
      return true;
  }
  return false;
}

/**
 * @brief Drop near-duplicate values within MEOS_GEOM_TOLERANCE
 * @details Operates in place on the sorted `events` array.
 */
static int
dedup_sorted(double *events, int n)
{
  int nuniq = 0;
  for (int k = 0; k < n; k++)
  {
    if (nuniq == 0 || fabs(events[k] - events[nuniq - 1]) > MEOS_GEOM_TOLERANCE)
      events[nuniq++] = events[k];
  }
  return nuniq;
}

/**
 * @brief Walk sorted events, midpoint-test each gap; emit merged intervals to
 * `out`
 * @details The midpoint-test predicate `intersects(t_m, ctx)` is provided by
 * the caller — it computes the moving edge's world-space endpoints at `t_m`
 * (M1: linear; M2: rotational) and forwards to `segment_intersects_polygon`.
 *
 * @return number of merged intervals emitted.
 */
static int
walk_events_and_emit(const double *events, int nuniq,
  bool (*intersects)(double t_m, const void *ctx), const void *ctx,
  Span *out)
{
  int nout = 0;
  for (int k = 0; k < nuniq - 1; k++)
  {
    double t_a = events[k];
    double t_b = events[k + 1];
    if (t_b - t_a <= MEOS_GEOM_TOLERANCE)
      continue;
    double t_m = 0.5 * (t_a + t_b);
    if (intersects(t_m, ctx))
    {
      if (nout > 0 &&
          fabs(DatumGetFloat8(out[nout - 1].upper) - t_a) <= MEOS_GEOM_TOLERANCE)
        out[nout - 1].upper = Float8GetDatum(t_b);
      else
      {
        span_set(Float8GetDatum(t_a), Float8GetDatum(t_b),
          true, true, T_FLOAT8, T_FLOATSPAN, &out[nout]);
        nout++;
      }
    }
  }
  return nout;
}

/*****************************************************************************
 * M1 — pure-translation kernel
 *
 * The moving edge under pure translation traces a parallelogram. Each
 * polygon edge yields up to 4 critical t values via the boundary cases
 * (u in {0, 1}, s in {0, 1}). All boundary residuals are linear in t,
 * so each case has a closed-form root.
 *****************************************************************************/

/**
 * @brief Solve "moving endpoint a + t*delta lies on polygon edge p1 -> p2"
 * @details 2x2 linear system in (s, t). Returns the t-coordinate (modulo
 * tolerance) if a valid intersection exists with s in [0, 1].
 */
static bool
solve_m1_endpoint_on_edge(double ax, double ay, double dxd, double dyd,
  double px1, double py1, double px2, double py2,
  double *t_out)
{
  double ex = px2 - px1;
  double ey = py2 - py1;
  double det = -ex * dyd + dxd * ey;
  if (fabs(det) < MEOS_GEOM_TOLERANCE)
    return false;
  double rhs_x = px1 - ax;
  double rhs_y = py1 - ay;
  double s = (rhs_x * dyd - dxd * rhs_y) / det;
  double t = (-ex * rhs_y + rhs_x * ey) / det;
  if (s < -MEOS_GEOM_TOLERANCE || s > 1.0 + MEOS_GEOM_TOLERANCE)
    return false;
  *t_out = t;
  return true;
}

/**
 * @brief Solve "polygon edge endpoint p lies on the moving edge at time t, at
 * parameter u in [0, 1]"
 */
static bool
solve_m1_p_on_movingedge(double px, double py,
  double a1x, double a1y, double b1x, double b1y,
  double dxd, double dyd, double *t_out)
{
  double ux = b1x - a1x;
  double uy = b1y - a1y;
  double det = ux * dyd - dxd * uy;
  if (fabs(det) < MEOS_GEOM_TOLERANCE)
    return false;
  double rhs_x = px - a1x;
  double rhs_y = py - a1y;
  double u = (rhs_x * dyd - dxd * rhs_y) / det;
  double t = (ux * rhs_y - rhs_x * uy) / det;
  if (u < -MEOS_GEOM_TOLERANCE || u > 1.0 + MEOS_GEOM_TOLERANCE)
    return false;
  *t_out = t;
  return true;
}

/* M1 midpoint-test context: linear translation. */
typedef struct {
  double a1x, a1y, b1x, b1y, dxd, dyd;
  const POINTARRAY *pa;
} M1Ctx;

static bool
m1_intersects_at(double t_m, const void *ctx_)
{
  const M1Ctx *ctx = (const M1Ctx *) ctx_;
  double sax = ctx->a1x + t_m * ctx->dxd;
  double say = ctx->a1y + t_m * ctx->dyd;
  double sbx = ctx->b1x + t_m * ctx->dxd;
  double sby = ctx->b1y + t_m * ctx->dyd;
  return segment_intersects_polygon(sax, say, sbx, sby, ctx->pa);
}

int
trgeometry_geom_clip_polygon(const POINT2D *a1, const POINT2D *b1,
  const POINT2D *a2, const POINT2D *b2,
  const POINTARRAY *pa, Span **intervals_out)
{
  if (! a1 || ! b1 || ! a2 || ! b2 || ! pa || ! intervals_out)
    return -1;
  if (pa->npoints < 4)
    return -1;

  double dxd_a = a2->x - a1->x;
  double dyd_a = a2->y - a1->y;
  double dxd_b = b2->x - b1->x;
  double dyd_b = b2->y - b1->y;
  if (fabs(dxd_a - dxd_b) > MEOS_GEOM_TOLERANCE ||
      fabs(dyd_a - dyd_b) > MEOS_GEOM_TOLERANCE)
    return -1;
  double dxd = dxd_a, dyd = dyd_a;

  uint32_t nedges = pa->npoints - 1;
  int cap = (int) (4 * nedges + 2);
  double *events = palloc(sizeof(double) * (size_t) cap);
  int nevents = 0;
  push_event(0.0, events, &nevents, cap);
  push_event(1.0, events, &nevents, cap);

  for (uint32_t i = 0, j = pa->npoints - 1; i < pa->npoints; j = i++)
  {
    const POINT2D *pi = getPoint2d_cp(pa, i);
    const POINT2D *pj = getPoint2d_cp(pa, j);
    double t;
    if (solve_m1_endpoint_on_edge(a1->x, a1->y, dxd, dyd,
        pj->x, pj->y, pi->x, pi->y, &t))
      push_event(t, events, &nevents, cap);
    if (solve_m1_endpoint_on_edge(b1->x, b1->y, dxd, dyd,
        pj->x, pj->y, pi->x, pi->y, &t))
      push_event(t, events, &nevents, cap);
    if (solve_m1_p_on_movingedge(pj->x, pj->y, a1->x, a1->y, b1->x, b1->y,
        dxd, dyd, &t))
      push_event(t, events, &nevents, cap);
    if (solve_m1_p_on_movingedge(pi->x, pi->y, a1->x, a1->y, b1->x, b1->y,
        dxd, dyd, &t))
      push_event(t, events, &nevents, cap);
  }

  qsort(events, (size_t) nevents, sizeof(double), double_cmp);
  int nuniq = dedup_sorted(events, nevents);

  Span *out = palloc(sizeof(Span) * (size_t) (nuniq + 1));
  M1Ctx ctx = {a1->x, a1->y, b1->x, b1->y, dxd, dyd, pa};
  int nout = walk_events_and_emit(events, nuniq, m1_intersects_at, &ctx, out);

  pfree(events);
  if (nout == 0)
  {
    pfree(out);
    *intervals_out = NULL;
    return 0;
  }
  *intervals_out = out;
  return nout;
}

int
trgeometry_geom_clip_lwpoly(const POINT2D *a1, const POINT2D *b1,
  const POINT2D *a2, const POINT2D *b2,
  const LWPOLY *poly, Span **intervals_out)
{
  if (! poly || poly->nrings < 1)
    return -1;
  return trgeometry_geom_clip_polygon(a1, b1, a2, b2, poly->rings[0],
    intervals_out);
}

/*****************************************************************************
 * M2 — rotational kernel (2D only)
 *
 * P(u, t) = pos(t) + R(theta(t)) * ((1-u)*p_a + u*p_b),
 * where pos(t) = lerp(pos1, pos2; t) and theta(t) = lerp(theta1, theta2; t).
 *
 * Boundary residuals are sums of linear and trigonometric terms in t: the
 * cross products of the distance walk (#distwalk_cross), whose roots
 * #distfun_roots isolates.
 *
 * Pure-translation input (theta1 == theta2 within tolerance) delegates
 * to the M1 fast path.
 *****************************************************************************/

/**
 * @brief Read 2D pose components into local doubles
 * @details Returns false on 3D pose input (M2 is 2D only — same constraint as
 * cbuffer's 2D-only design).
 */
static bool
pose2d_read(const Pose *pose, double *x, double *y, double *theta)
{
  if (! pose || MEOS_FLAGS_GET_Z(pose->flags))
    return false;
  *x = pose->data[0];
  *y = pose->data[1];
  *theta = pose->data[2];
  return true;
}

/**
 * @brief World-space endpoint of a body-local point under the interpolated pose
 * at time t
 */
static inline void
posed_endpoint_at(double t, double x1, double y1, double th1,
  double x2, double y2, double th2,
  double px, double py,
  double *out_x, double *out_y)
{
  double cx = x1 + t * (x2 - x1);
  double cy = y1 + t * (y2 - y1);
  double theta = th1 + t * (th2 - th1);
  double c = cos(theta), s = sin(theta);
  *out_x = cx + px * c - py * s;
  *out_y = cy + px * s + py * c;
}

/* M2 midpoint-test context: full pose interpolation. */
typedef struct {
  double x1, y1, th1, x2, y2, th2;
  double pa_x, pa_y, pb_x, pb_y;
  const POINTARRAY *pa_ring;
} M2Ctx;

static bool
m2_intersects_at(double t_m, const void *ctx_)
{
  const M2Ctx *ctx = (const M2Ctx *) ctx_;
  double sax, say, sbx, sby;
  posed_endpoint_at(t_m, ctx->x1, ctx->y1, ctx->th1,
    ctx->x2, ctx->y2, ctx->th2, ctx->pa_x, ctx->pa_y, &sax, &say);
  posed_endpoint_at(t_m, ctx->x1, ctx->y1, ctx->th1,
    ctx->x2, ctx->y2, ctx->th2, ctx->pb_x, ctx->pb_y, &sbx, &sby);
  return segment_intersects_polygon(sax, say, sbx, sby, ctx->pa_ring);
}

int
trgeometry_geom_clip_polygon_posed(const POINT2D *p_a_local,
  const POINT2D *p_b_local,
  const struct Pose *pose1, const struct Pose *pose2,
  const POINTARRAY *pa, Span **intervals_out)
{
  if (! p_a_local || ! p_b_local || ! pose1 || ! pose2 || ! pa ||
      ! intervals_out || pa->npoints < 4)
    return -1;

  double x1, y1, th1, x2, y2, th2;
  if (! pose2d_read(pose1, &x1, &y1, &th1) ||
      ! pose2d_read(pose2, &x2, &y2, &th2))
    return -1;
  /* The body turns the shorter way, as #posesegm_interpolate turns it, with
   * a half turn counter-clockwise, so that th2 - th1 is in (-pi, pi] */
  if (th2 - th1 > M_PI)
    th2 -= 2.0 * M_PI;
  else if (th2 - th1 <= -M_PI)
    th2 += 2.0 * M_PI;

  /* Pure-translation fast path: delegate to M1. */
  if (fabs(th2 - th1) < MEOS_GEOM_TOLERANCE)
  {
    POINT2D a1, b1, a2, b2;
    double c1 = cos(th1), si1 = sin(th1);
    a1.x = x1 + p_a_local->x * c1 - p_a_local->y * si1;
    a1.y = y1 + p_a_local->x * si1 + p_a_local->y * c1;
    b1.x = x1 + p_b_local->x * c1 - p_b_local->y * si1;
    b1.y = y1 + p_b_local->x * si1 + p_b_local->y * c1;
    a2.x = x2 + p_a_local->x * c1 - p_a_local->y * si1;
    a2.y = y2 + p_a_local->x * si1 + p_a_local->y * c1;
    b2.x = x2 + p_b_local->x * c1 - p_b_local->y * si1;
    b2.y = y2 + p_b_local->x * si1 + p_b_local->y * c1;
    return trgeometry_geom_clip_polygon(&a1, &b1, &a2, &b2, pa, intervals_out);
  }

  /* The body moves as the distance walk moves it, about its position, and
   * the polygon rests about the origin; the events are the roots of the
   * walk's cross products: an end of the moving edge on the line of a polygon
   * edge, and a polygon vertex on the line of the moving edge */
  DistMotion mbody, mrest;
  distmotion_set(&mbody, x1, y1, th1, x2, y2, th2);
  distmotion_set_static(&mrest, 0.0, 0.0);
  DistSegm body_on_poly, poly_on_body;
  distsegm_set(&body_on_poly, &mrest, &mbody);
  distsegm_set(&poly_on_body, &mbody, &mrest);
  DistRefVert va, vb;
  distrefvert_set(&va, p_a_local->x, p_a_local->y);
  distrefvert_set(&vb, p_b_local->x, p_b_local->y);
  bool edge = (p_a_local->x != p_b_local->x || p_a_local->y != p_b_local->y);
  DistRefEdge eab;
  if (edge)
    distrefedge_set(&eab, p_a_local->x, p_a_local->y, p_b_local->x,
      p_b_local->y);
  /* The tolerance of #distwalk_ftol, from the sizes of the two bodies */
  DistRefPoly rbody = {0}, rpoly = {0};
  rbody.rmax = fmax(va.rho, vb.rho);
  for (uint32_t i = 0; i < pa->npoints; i++)
  {
    const POINT2D *pt = getPoint2d_cp(pa, i);
    rpoly.rmax = fmax(rpoly.rmax, hypot(pt->x, pt->y));
  }
  double ftol = distwalk_ftol(&body_on_poly, &rpoly, &rbody);

  uint32_t nedges = pa->npoints - 1;
  int cap = (int) (4 * DISTFUN_MAXROOTS * nedges + 2);
  double *events = palloc(sizeof(double) * (size_t) cap);
  int nevents = 0;
  push_event(0.0, events, &nevents, cap);
  push_event(1.0, events, &nevents, cap);

  for (uint32_t i = 0, j = pa->npoints - 1; i < pa->npoints; j = i++)
  {
    const POINT2D *pi = getPoint2d_cp(pa, i);
    const POINT2D *pj = getPoint2d_cp(pa, j);
    DistFun f[4];
    int nf = 0;
    if (pj->x != pi->x || pj->y != pi->y)
    {
      DistRefEdge e;
      distrefedge_set(&e, pj->x, pj->y, pi->x, pi->y);
      distwalk_cross(&body_on_poly, &e, &va, &f[nf++]);
      distwalk_cross(&body_on_poly, &e, &vb, &f[nf++]);
    }
    if (edge)
    {
      DistRefVert vj, vi;
      distrefvert_set(&vj, pj->x, pj->y);
      distrefvert_set(&vi, pi->x, pi->y);
      distwalk_cross(&poly_on_body, &eab, &vj, &f[nf++]);
      distwalk_cross(&poly_on_body, &eab, &vi, &f[nf++]);
    }
    for (int k = 0; k < nf; k++)
    {
      double roots[DISTFUN_MAXROOTS];
      int nr = distfun_roots(&f[k], 0.0, 0.0, 1.0, ftol, roots,
        DISTFUN_MAXROOTS);
      if (nr == DISTFUN_ZERO)
        continue;
      if (nr < 0)
      {
        pfree(events);
        return -1;
      }
      for (int r = 0; r < nr; r++)
        push_event(roots[r], events, &nevents, cap);
    }
  }

  qsort(events, (size_t) nevents, sizeof(double), double_cmp);
  int nuniq = dedup_sorted(events, nevents);

  Span *out = palloc(sizeof(Span) * (size_t) (nuniq + 1));
  M2Ctx ctx = {x1, y1, th1, x2, y2, th2,
    p_a_local->x, p_a_local->y, p_b_local->x, p_b_local->y, pa};
  int nout = walk_events_and_emit(events, nuniq, m2_intersects_at, &ctx, out);

  pfree(events);
  if (nout == 0)
  {
    pfree(out);
    *intervals_out = NULL;
    return 0;
  }
  *intervals_out = out;
  return nout;
}

int
trgeometry_geom_clip_lwpoly_posed(const POINT2D *p_a_local,
  const POINT2D *p_b_local,
  const struct Pose *pose1, const struct Pose *pose2,
  const LWPOLY *poly, Span **intervals_out)
{
  if (! poly || poly->nrings < 1)
    return -1;
  return trgeometry_geom_clip_polygon_posed(p_a_local, p_b_local,
    pose1, pose2, poly->rings[0], intervals_out);
}

/*****************************************************************************
 * LWGEOM-level wrappers — accept any geometry type; polygon components
 * contribute clip intervals; POINT, LINESTRING, and other non-polygon types
 * contribute zero intervals (they have no ring for the edge kernel to test
 * against). This gives full geometry-subtype parity with tpoint_geom_clip.
 *****************************************************************************/

static int
clip_lwgeom_m1_accum(const POINT2D *a1, const POINT2D *b1,
  const POINT2D *a2, const POINT2D *b2,
  const LWGEOM *geom, Span **buf, int *cap, int n)
{
  if (!geom) return n;
  switch (geom->type)
  {
    case POLYGONTYPE:
    {
      Span *sub = NULL;
      int k = trgeometry_geom_clip_lwpoly(a1, b1, a2, b2,
        lwgeom_as_lwpoly((LWGEOM *) geom), &sub);
      if (k > 0)
      {
        if (n + k > *cap)
        {
          *cap = (n + k) * 2 + 8;
          *buf = repalloc(*buf, (size_t) *cap * sizeof(Span));
        }
        memcpy(*buf + n, sub, (size_t) k * sizeof(Span));
        pfree(sub);
        n += k;
      }
      break;
    }
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *coll = lwgeom_as_lwcollection((LWGEOM *) geom);
      if (coll)
        for (uint32_t i = 0; i < coll->ngeoms; i++)
          n = clip_lwgeom_m1_accum(a1, b1, a2, b2, coll->geoms[i],
            buf, cap, n);
      break;
    }
    default:
      break; /* POINT, LINESTRING, etc. — no ring, zero contribution */
  }
  return n;
}

int
trgeometry_geom_clip_lwgeom(const POINT2D *a1, const POINT2D *b1,
  const POINT2D *a2, const POINT2D *b2,
  const LWGEOM *geom, Span **intervals_out)
{
  if (!geom || !intervals_out) return -1;
  int cap = 16;
  Span *buf = palloc((size_t) cap * sizeof(Span));
  int n = clip_lwgeom_m1_accum(a1, b1, a2, b2, geom, &buf, &cap, 0);
  if (n == 0)
  {
    pfree(buf);
    *intervals_out = NULL;
    return 0;
  }
  *intervals_out = buf;
  return n;
}

/**
 * @brief Append a fraction of a translation to a growing events buffer if it
 * lies in [0, 1]
 * @details The ends 0 and 1 are events of every segment, so a fraction out of
 * [0, 1] adds none, where #push_event clamps one on a buffer of fixed size
 */
static void
push_event_grow(double t, double **events, int *nevents, int *cap)
{
  if (t < 0.0 || t > 1.0)
    return;
  if (*nevents + 1 > *cap)
  {
    *cap = (*nevents + 1) * 2 + 8;
    *events = repalloc(*events, (size_t) *cap * sizeof(double));
  }
  (*events)[(*nevents)++] = t;
}

/**
 * @brief Append the fraction of a translation at which a vertex moving from
 * @p v1 to @p v2 passes through the point @p p strictly inside it
 * @details The meeting of a moving point and a point at rest is decided
 * exactly (#pointsegm_meet_coord, as #pose2dsegm_meet_place reads it), and
 * dated on a coordinate of the vertex that changes sign about the point, as
 * #tgeompointsegm_crossing dates a meeting. A vertex travelling along the
 * line of its edge meets a point on that line at no crossing of the edge,
 * only where one of its vertices passes through it
 */
static void
push_vertex_through_point(const POINT2D *v1, const POINT2D *v2,
  const POINT2D *p, double **events, int *nevents, int *cap)
{
  const double s[2] = {v1->x, v1->y}, e[2] = {v2->x, v2->y},
    q[2] = {p->x, p->y};
  int k = pointsegm_meet_coord(s, e, q, q, 2);
  if (k >= 0)
    push_event_grow((q[k] - s[k]) / (e[k] - s[k]), events, nevents, cap);
  return;
}

/**
 * @brief Append the fractions of a translation at which a vertex of a moving
 * edge crosses a segment of a point array or passes through one of its
 * vertices, or a vertex of the point array crosses the moving edge
 * @details The events of #trgeometry_geom_clip_polygon, read on a point array
 * that need not close: a point has its vertex alone, a line the segments
 * between its consecutive vertices
 */
static void
clip_pa_m1_events(const POINT2D *a1, const POINT2D *b1, const POINT2D *a2,
  const POINT2D *b2, const POINTARRAY *pa, double **events, int *nevents,
  int *cap)
{
  double dxd = a2->x - a1->x, dyd = a2->y - a1->y;
  double t;
  for (uint32_t i = 0; i < pa->npoints; i++)
  {
    const POINT2D *pi = getPoint2d_cp(pa, i);
    if (solve_m1_p_on_movingedge(pi->x, pi->y, a1->x, a1->y, b1->x, b1->y,
        dxd, dyd, &t))
      push_event_grow(t, events, nevents, cap);
    push_vertex_through_point(a1, a2, pi, events, nevents, cap);
    push_vertex_through_point(b1, b2, pi, events, nevents, cap);
    if (i == 0)
      continue;
    const POINT2D *pj = getPoint2d_cp(pa, i - 1);
    if (solve_m1_endpoint_on_edge(a1->x, a1->y, dxd, dyd, pj->x, pj->y,
        pi->x, pi->y, &t))
      push_event_grow(t, events, nevents, cap);
    if (solve_m1_endpoint_on_edge(b1->x, b1->y, dxd, dyd, pj->x, pj->y,
        pi->x, pi->y, &t))
      push_event_grow(t, events, nevents, cap);
  }
  return;
}

void
trgeometry_geom_clip_events(const POINT2D *a1, const POINT2D *b1,
  const POINT2D *a2, const POINT2D *b2, const LWGEOM *geom, double **events,
  int *nevents, int *cap)
{
  if (! geom || lwgeom_is_empty(geom))
    return;
  switch (geom->type)
  {
    case POINTTYPE:
      clip_pa_m1_events(a1, b1, a2, b2, ((const LWPOINT *) geom)->point,
        events, nevents, cap);
      break;
    case LINETYPE:
      clip_pa_m1_events(a1, b1, a2, b2, ((const LWLINE *) geom)->points,
        events, nevents, cap);
      break;
    case POLYGONTYPE:
    {
      const LWPOLY *poly = (const LWPOLY *) geom;
      for (uint32_t r = 0; r < poly->nrings; r++)
        clip_pa_m1_events(a1, b1, a2, b2, poly->rings[r], events, nevents,
          cap);
      break;
    }
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
      for (uint32_t i = 0; i < coll->ngeoms; i++)
        trgeometry_geom_clip_events(a1, b1, a2, b2, coll->geoms[i], events,
          nevents, cap);
      break;
    }
    default:
      break;
  }
  return;
}

static int
clip_lwgeom_m2_accum(const POINT2D *p_a_local, const POINT2D *p_b_local,
  const struct Pose *pose1, const struct Pose *pose2,
  const LWGEOM *geom, Span **buf, int *cap, int n)
{
  if (!geom) return n;
  switch (geom->type)
  {
    case POLYGONTYPE:
    {
      Span *sub = NULL;
      int k = trgeometry_geom_clip_lwpoly_posed(p_a_local, p_b_local,
        pose1, pose2, lwgeom_as_lwpoly((LWGEOM *) geom), &sub);
      if (k > 0)
      {
        if (n + k > *cap)
        {
          *cap = (n + k) * 2 + 8;
          *buf = repalloc(*buf, (size_t) *cap * sizeof(Span));
        }
        memcpy(*buf + n, sub, (size_t) k * sizeof(Span));
        pfree(sub);
        n += k;
      }
      break;
    }
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *coll = lwgeom_as_lwcollection((LWGEOM *) geom);
      if (coll)
        for (uint32_t i = 0; i < coll->ngeoms; i++)
          n = clip_lwgeom_m2_accum(p_a_local, p_b_local, pose1, pose2,
            coll->geoms[i], buf, cap, n);
      break;
    }
    default:
      break; /* POINT, LINESTRING, etc. — no ring, zero contribution */
  }
  return n;
}

int
trgeometry_geom_clip_lwgeom_posed(const POINT2D *p_a_local,
  const POINT2D *p_b_local,
  const struct Pose *pose1, const struct Pose *pose2,
  const LWGEOM *geom, Span **intervals_out)
{
  if (!geom || !intervals_out) return -1;
  int cap = 16;
  Span *buf = palloc((size_t) cap * sizeof(Span));
  int n = clip_lwgeom_m2_accum(p_a_local, p_b_local, pose1, pose2,
    geom, &buf, &cap, 0);
  if (n == 0)
  {
    pfree(buf);
    *intervals_out = NULL;
    return 0;
  }
  *intervals_out = buf;
  return n;
}

/*****************************************************************************/
