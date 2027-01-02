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
 * @details The curves are noded where they meet, and every piece between two
 * nodes is labelled with the winding number of the curves on each side of it,
 * by walking around the nodes as GEOS labels the depth of a buffer curve
 * (`BufferSubgraph::computeDepths`). The pieces across which the winding
 * number passes between zero and one bound the region the curves wind around.
 *
 * Every question is decided exactly, or read in intervals that hold the exact
 * value: where two segments meet and where a segment meets an arc are exact
 * (#linesegm_intersect, #arcsegm_meet_exact), and so is the order of the
 * edges around a node where two of them cross; the order of two meetings
 * along an edge, where two arcs meet, and the order of the edges around a
 * vertex several of them pass through are read in intervals. An interval that
 * does not decide its question leaves the arrangement unanswered -- the
 * caller then answers by another route -- so no tolerance decides anything.
 * A point the arrangement constructs, a crossing interior to two edges, is
 * rounded once and is a node by its identity, never located again.
 *
 * Segments running along each other are read as the stretches they share,
 * each weighted by the rise of the winding number all of them give across it
 * (#arr_merge_overlaps): every end of such a stretch is an input vertex, so
 * the stretches are decided exactly, and the curves may share any part of
 * their boundaries.
 *
 * The union of many surfaces bounded by segments is merged pairwise
 * (#arrange_union_surfaces): the boundary of each union reaches the next
 * arrangement as stretches of input segments between two ends, each an input
 * vertex or the crossing of two input segments (#ArrStretch). Every node of
 * every merge is therefore placed by the input doubles alone, every question
 * keeps the degree it has in one arrangement of all the rings, and only the
 * last merge rounds the crossings it writes.
 */

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>
/* PostgreSQL */
#include "postgres.h"
/* MEOS */
#include <meos.h>
#include "base/meos_error_internal.h"
#include "geo/geo_arrange.h"
#include "geo/geo_funcs.h"
#include "geo/geo_ival.h"
#include "temporal/temporal.h"

/*****************************************************************************
 * The circle of an arc, read in intervals
 *****************************************************************************/

/* The interval a value in doubles with a bound on its error lies in, each
 * end moved outward past the rounding of v - e and v + e (#ival_out) */
static inline Ival
arr_filter_ival(ArcsegFilter f)
{
  /* A value that left the doubles bounds nothing, as #tower_f_sqrt reads
   * it: the whole line, never the bounds inf - inf leaves */
  if (! isfinite(f.v) || ! isfinite(f.e))
  {
    Ival r = {-INFINITY, INFINITY};
    return r;
  }
  return ival_out(f.v - f.e, f.v + f.e);
}

/* The interval holding what two intervals both hold, a value they share */
static inline Ival
arr_ival_both(Ival a, Ival b)
{
  Ival r = {ival_fmax(a.lo, b.lo), ival_fmin(a.hi, b.hi)};
  return r;
}

/**
 * @brief Set the centre and the square of the radius of the circle of an
 * arc, as intervals holding them
 * @details A centred arc that is no offset carries its circle as its centre
 * and radius. The circle of any other arc is the one its input points fix,
 * through its start, middle and end or on the diameter from its start to
 * its end, in the doubles carrying a bound on their error that
 * #arc_circle_filter forms, its centre taken from the origin it gives, so
 * that every square is the size of the arc; an offset has that circle's
 * centre and the radius |R + side r| (#edges_add_offset_arc). An offset also
 * carries that centre in doubles with a bound (#EdgeExt, member err), far
 * tighter than the filter's where the ends of the input arc nearly meet: the
 * centre lies in both intervals, and R, its distance to the start of the
 * input arc, in both as well
 */
void
arr_circle(const Edge *arc, Ival *cx, Ival *cy, Ival *r2)
{
  if (arc->ext->centred && ! arc->ext->offset)
  {
    *cx = ival(arc->ext->cx);
    *cy = ival(arc->ext->cy);
    *r2 = ival_mul(ival(arc->ext->radius), ival(arc->ext->radius));
    return;
  }
  double ox, oy;
  ArcsegFilter fx, fy, fw, fr2;
  arc_circle_filter(arc, &ox, &oy, &fx, &fy, &fw, &fr2);
  Ival w = arr_filter_ival(fw);
  *cx = ival_add(ival(ox), ival_div(arr_filter_ival(fx), w));
  *cy = ival_add(ival(oy), ival_div(arr_filter_ival(fy), w));
  *r2 = ival_div(arr_filter_ival(fr2), ival_mul(w, w));
  if (arc->ext->offset && isfinite(arc->ext->err))
  {
    const EdgeExt *x = arc->ext;
    *cx = arr_ival_both(*cx, ival_out(x->cx - x->err, x->cx + x->err));
    *cy = arr_ival_both(*cy, ival_out(x->cy - x->err, x->cy + x->err));
    Ival ux = ival_sub(ival(x->sx), *cx), uy = ival_sub(ival(x->sy), *cy);
    *r2 = arr_ival_both(*r2, ival_dot(ux, uy, ux, uy));
  }
  if (arc->ext->offset)
  {
    /* The offset of the input arc by the distance, of radius
     * |R + side r| (#edges_add_offset_arc) */
    Ival rho = ival_add(ival_sqrt(*r2), ival_mul(ival((double) arc->ext->side),
      ival(arc->ext->radius)));
    if (rho.hi < 0.0)
      rho = ival_neg(rho);
    else if (rho.lo < 0.0)
      rho = ival_out(0.0, Max(- rho.lo, rho.hi));
    *r2 = ival_mul(rho, rho);
  }
  return;
}

/* The centre and the radius of the circle of a centred arc as intervals:
 * its doubles, or for an offset its intervals (#arr_circle) */
static inline void
arr_circle_ivals(const Edge *e, Ival *cx, Ival *cy, Ival *r)
{
  if (! e->ext->offset)
  {
    *cx = ival(e->ext->cx); *cy = ival(e->ext->cy); *r = ival(e->ext->radius);
    return;
  }
  Ival r2;
  arr_circle(e, cx, cy, &r2);
  *r = ival_sqrt(r2);
  return;
}

/* The radius of the circle of a centred arc in doubles: its own, or for an
 * offset |R + side r| read off the input arc and the centre rounded once
 * (#edges_add_offset_arc), a rounding as the written points of a piece are
 * (#arr_piece_write) */
static inline double
arr_circle_radius(const Edge *e)
{
  if (! e->ext->offset)
    return e->ext->radius;
  return fabs(hypot(e->ext->sx - e->ext->cx, e->ext->sy - e->ext->cy) + e->ext->side * e->ext->radius);
}

/* The x of the point of the circle of an offset furthest along -x, rounded:
 * cx - rho for its radius rho (#arr_circle_radius), read off the nearest end
 * of the input arc where that end lies left of the centre, at the height v
 * from it. The end stands v^2 / (R + sqrt(R^2 - v^2)) right of the leftmost
 * point of the input circle, which keeps its digits where the centre lies as
 * far as the arc is straight and cx - rho does not */
static inline double
arr_offset_origin_x(const Edge *e, double rho)
{
  const EdgeExt *x = e->ext;
  bool first = fabs(x->sy - x->cy) <= fabs(x->ey - x->cy);
  double px = first ? x->sx : x->ex, py = first ? x->sy : x->ey;
  double u = x->cx - px, v = py - x->cy, r = hypot(u, v);
  if (! (u > 0.0 && fabs(v) < u && r + x->side * x->radius > 0.0))
    return x->cx - rho;
  return (px - v * (v / (r + u))) - x->side * x->radius;
}

/* The x of the centre of the circle of a centred arc as an interval
 * (#arr_circle_ivals) */
static inline Ival
arr_circle_xival(const Edge *e)
{
  Ival cx, cy, r;
  arr_circle_ivals(e, &cx, &cy, &r);
  return cx;
}

/* The side of a line through the circle of a centred arc a vertex lies on,
 * decided exactly (#meet_point_circle_side) */
static inline int
arr_vertex_circle_side(const Edge *e, double x, double y, bool alongx, int sr)
{
  MeetPoint m;
  memset(&m, 0, sizeof(MeetPoint));
  m.kind = MEET_VERTEX;
  m.x = x; m.y = y;
  return meet_point_circle_side(&m, e, alongx, sr);
}

/* How the heights of the centres of the circles of two centred arcs
 * compare, or with @p radius their radii, decided exactly: their doubles,
 * or a tower for an offset (#tower_circles_cmp); 2 where it is not told */
static inline int
arr_circles_cmp(const Edge *p, const Edge *q, bool radius)
{
  if (p->ext->offset || q->ext->offset)
    return tower_circles_cmp(p, q, radius);
  double u = radius ? p->ext->radius : p->ext->cy, v = radius ? q->ext->radius : q->ext->cy;
  return (u > v) - (u < v);
}

/* A pseudo-angle of quadrant k, k + n / d with n / d in [0, 1], kept there
 * where the quotient of intervals holding zero leaves it unbounded */
static inline Ival
arr_quadrant_clamp(Ival p, double k)
{
  Ival r;
  r.lo = (p.lo >= k) ? p.lo : k;
  r.hi = (p.hi <= k + 1.0) ? p.hi : k + 1.0;
  return r;
}

/**
 * @brief Return how far along an arc a point of its circle stands, as an
 * interval of a pseudo-angle that grows with the angle turned from its start
 * in the sense the arc turns
 * @details The pseudo-angle of a direction (u, v) is the diamond angle, which
 * grows monotonically with the angle over [0, 4); u and v are the dot and the
 * cross product of the radius to the start with the radius to the point. A
 * point the arithmetic cannot place on either side of the start is read just
 * after it, since every point asked about stands within the arc, unless an
 * arc that is not centred turns past three quarters of its circle, where the
 * point may stand just before its end as well. A centred arc starts at the
 * point of its circle furthest along -x, the radius (-r, 0)
 */
static Ival
arr_arc_position(const Edge *arc, Ival cx, Ival cy, Ival px, Ival py)
{
  Ival qx = ival_sub(px, cx), qy = ival_sub(py, cy);
  Ival u, v;
  /* Whether the arc may turn past three quarters of its circle, asked only
   * where the point is not told from its start */
  bool past = false;
  if (arc->ext->centred)
  {
    /* The radius to the start is (-r, 0): u = -r qx and v = -r qy, the
     * pseudo-angle that of (-qx, -qy), a direction alone */
    u = ival_neg(qx);
    v = ival_neg(qy);
  }
  else
  {
    Ival sx = ival_sub(ival(arc->ext->sx), cx), sy = ival_sub(ival(arc->ext->sy), cy);
    u = ival_dot(sx, sy, qx, qy);
    v = ival_cross(sx, sy, qx, qy);
    if (v.lo < 0.0 && v.hi >= 0.0 && u.hi >= 0.0 && ! arc->ext->diameter)
    {
      Ival ex = ival_sub(ival(arc->ext->ex), cx);
      Ival ey = ival_sub(ival(arc->ext->ey), cy);
      Ival ve = ival_cross(sx, sy, ex, ey);
      past = ival_dot(sx, sy, ex, ey).hi >= 0.0 &&
        (arc_turns_ccw(arc) ? ve.lo < 0.0 : ve.hi > 0.0);
    }
  }
  if (! arc_turns_ccw(arc))
    v = ival_neg(v);
  /* Where the signs of u and v place the direction in one quadrant, its
   * pseudo-angle k + n / d grows with n and falls with the other term of
   * d, so its bounds are two quotients of the bounds, rounded outward */
  double nlo = 0.0, nhi = 0.0, olo = 0.0, ohi = 0.0, k = -1.0;
  if (u.lo >= 0.0 && v.lo >= 0.0)
  {
    k = 0.0; nlo = v.lo; nhi = v.hi; olo = u.lo; ohi = u.hi;
  }
  else if (u.hi <= 0.0 && v.lo >= 0.0)
  {
    k = 1.0; nlo = - u.hi; nhi = - u.lo; olo = v.lo; ohi = v.hi;
  }
  else if (u.hi <= 0.0 && v.hi < 0.0)
  {
    k = 2.0; nlo = - v.hi; nhi = - v.lo; olo = - u.hi; ohi = - u.lo;
  }
  else if (u.lo >= 0.0 && v.hi < 0.0)
  {
    k = 3.0; nlo = u.lo; nhi = u.hi; olo = - v.hi; ohi = - v.lo;
  }
  if (k >= 0.0)
  {
    Ival dlo = ival_add(ival(nlo), ival(ohi)), dhi = ival_add(ival(nhi),
      ival(olo));
    if (dlo.lo > 0.0 && dhi.lo > 0.0)
      return ival_add(ival(k), ival_out(nlo / dlo.hi, nhi / dhi.lo));
  }
  Ival res = {INFINITY, -INFINITY};
  bool any = false;
  /* v >= 0, u >= 0: v / (u + v) in [0, 1] */
  if (v.hi >= 0.0 && u.hi >= 0.0)
  {
    Ival vv = {ival_fmax(v.lo, 0.0), v.hi}, uu = {ival_fmax(u.lo, 0.0), u.hi};
    Ival p = ival_div(vv, ival_add(uu, vv));
    res = ival_hull(res, arr_quadrant_clamp(p, 0.0)); any = true;
  }
  /* v >= 0, u <= 0: 1 + (-u) / (v - u) in [1, 2] */
  if (v.hi >= 0.0 && u.lo <= 0.0)
  {
    Ival vv = {ival_fmax(v.lo, 0.0), v.hi}, uu = {u.lo, ival_fmin(u.hi, 0.0)};
    Ival p = ival_add(ival(1.0), ival_div(ival_neg(uu), ival_sub(vv, uu)));
    res = ival_hull(res, arr_quadrant_clamp(p, 1.0)); any = true;
  }
  /* v <= 0, u <= 0: 2 + (-v) / (-u - v) in [2, 3] */
  if (v.lo <= 0.0 && u.lo <= 0.0 && v.lo < 0.0)
  {
    Ival vv = {v.lo, ival_fmin(v.hi, 0.0)}, uu = {u.lo, ival_fmin(u.hi, 0.0)};
    Ival p = ival_add(ival(2.0), ival_div(ival_neg(vv),
      ival_sub(ival_neg(uu), vv)));
    res = ival_hull(res, arr_quadrant_clamp(p, 2.0)); any = true;
  }
  /* v <= 0, u >= 0: 3 + u / (u - v) in [3, 4), unless it is the start */
  if (v.lo < 0.0 && u.hi >= 0.0 && (v.hi < 0.0 || past))
  {
    Ival vv = {v.lo, ival_fmin(v.hi, 0.0)}, uu = {ival_fmax(u.lo, 0.0), u.hi};
    Ival p = ival_add(ival(3.0), ival_div(uu, ival_sub(uu, vv)));
    res = ival_hull(res, arr_quadrant_clamp(p, 3.0)); any = true;
  }
  if (! any)
  {
    Ival r = {-INFINITY, INFINITY};
    return r;
  }
  return res;
}

/*****************************************************************************
 * The arrangement
 *****************************************************************************/

/* How the point of a cut arises, as #MeetPoint states it with the indices
 * of the edges */
typedef struct
{
  MeetKind kind;
  const Edge *p, *q;
  int sigma;
  double x, y;
  const TangentPoint *tp;
} ArrMeet;

/* A node: an input vertex, exact, or a crossing or a touch of two edges
 * interior to both, rounded once */
typedef struct
{
  double x, y;
  Ival bx, by;       /**< Intervals holding the point exactly: the point
                          itself for a vertex */
  bool vertex;
  int32_t cross;     /**< The crossing it is, or -1 */
  const Edge *xp, *xq; /**< For a crossing, the two edges whose crossing it
                          is, which place it exactly: input segments where
                          the edges are stretches (#ArrStretch) */
  int xsign;         /**< The sign of the cross product of their
                          directions */
  bool merged;       /**< Several edges cross at it, its cuts merged
                          (#arr_node_merge): ordered around by their
                          directions rather than as a crossing of two */
  bool tower;        /**< A point no double holds, placed in a tower of
                          square roots: every question about it reads
                          @p meet (#towerseg_meet). Two edges touching meet
                          at such a point, which holds no root of its own */
  ArrMeet meet;      /**< For such a node, and for a crossing with an arc,
                          the meeting it is */
  const Edge *origin; /**< The whole circle starting and ending at it, the
                          point of the circle furthest along -x, or NULL */
} ArrNode;

/* A cut of an edge at a node interior to it, with its position along the
 * edge as an interval and the point it is, exactly */
typedef struct
{
  uint32_t edge;
  uint32_t node;
  Ival pos;
  ArrMeet meet;
} ArrCut;

/* A crossing of two edges interior to both, with the sign of the cross
 * product of their directions there, which orders the four pieces around it
 * exactly */
typedef struct
{
  uint32_t node;
  uint32_t a, b;
  int sign;
} ArrCross;

/* A piece of an edge between two consecutive nodes along it */
typedef struct
{
  uint32_t edge;
  uint32_t from, to;
  Ival pfrom, pto;   /**< Positions of its ends along the edge, those of
                          the cuts that end it */
  int left, right;   /**< Winding numbers on each side, INT_MIN where not
                          known yet */
  bool result, flip, used;
  uint32_t chain;    /**< The chain it stands for (#arr_chain), UINT32_MAX
                          for a piece of its edge */
  int32_t over;      /**< The weight, its way, of the pieces of other arcs
                          running along it (#arr_pieces_coincide) */
  bool line;         /**< Whether linework of the first operand of a matrix
                          runs along it (#arrange_relate_line_area) */
} ArrPiece;

/* A stretch of the boundary of a region: the part of an input edge between
 * two ends, walked from the one to the other with the region on its left.
 * The edge is a segment, whose line holds the stretch, a whole circle
 * (#edges_add_circle) or a segment between tangent points
 * (#edges_add_tangent_segment). Each end is the meeting that places it
 * exactly: an input vertex, the crossing of two input segments, a tangent
 * point, a crossing of the circles and segments between tangent points, or
 * where a circle starts and ends (#MEET_ORIGIN), its coordinates rounded once
 * where it was found. The boundary of the union of surfaces is carried from
 * one arrangement to the next as its stretches (#arrange_union_surfaces), so
 * that every node of every arrangement is one of these meetings of input
 * edges, decided as exactly as those of the first */
typedef struct
{
  const Edge *s;       /**< The input edge it lies on */
  bool rev;            /**< Walked from the end of the segment towards its
                            start */
  ArrMeet from, to;
  Ival fbox[2], tbox[2]; /**< The intervals holding each end, as the
                            arrangement that wrote it placed it, empty where
                            none did */
} ArrStretch;

/* The curves stretches lie on, where they are given as closed curves of
 * edges (#arrange_wound_tangent_surfaces) */
typedef struct
{
  const uint32_t *src;    /**< The edge each stretch lies on, UINT32_MAX for
                               one written of several (#arr_merge_stretches) */
  const uint32_t *next;   /**< For every edge, the next one along its curve
                               that a stretch lies on */
} ArrCurves;

/* A piece seen from a node: leaving it along the piece's direction, or
 * arriving at it */
typedef struct
{
  uint32_t piece;
  bool out;
  uint32_t edge;     /**< The edge it is read along: its piece's, or for a
                          chain that of the member at this end */
  bool eout;         /**< Whether it leaves the node in the sense of that
                          edge */
} ArrHalf;

typedef struct
{
  const Edge *e;
  uint32_t n;
  int32_t *w;             /**< The weight of each edge, the curves running
                               along it counted by their sense
                               (#arr_merge_overlaps), or NULL where every
                               edge is one curve */
  Ival *ccx, *ccy, *cr2;  /**< The circle of each arc edge */
  bool *ccw;              /**< The sense each arc edge turns */
  ArrNode *nodes;
  uint32_t nnodes, capnodes;
  uint32_t *start;        /**< The node each edge starts at */
  uint32_t *end;          /**< The node each edge ends at */
  ArrCut *cuts;           /**< The cuts of all the edges, as they are made,
                               then grouped by edge (#arr_pieces) */
  uint32_t ncuts, capcuts;
  uint32_t *coff;         /**< First cut of each edge, one past the last */
  ArrCross *cross;
  uint32_t ncross, capcross;
  /* The vertex nodes by their coordinates */
  int32_t *vtab;
  uint32_t vmask;
  ArrPiece *pieces;
  uint32_t npieces;
  uint32_t *nrep;         /**< The node standing for each node, where cuts
                               of an edge at one point merged them
                               (#arr_pieces) */
  ArrHalf *halves;        /**< The halves of every node, node by node */
  uint32_t *hoff;         /**< First half of each node, one past the last */
  double (*box)[4];       /**< The box of every edge (#arr_box) */
  /* Where the edges are stretches (#ArrStretch), each the line of its input
   * segment, walked in its sense, between the nodes of its two ends */
  const Edge **sup;       /**< The input segment of each edge @nullable */
  bool *erev;             /**< Whether the edge runs against it */
  Ival *tfrom, *tto;      /**< The positions of its ends along it */
  Ival *tspan;            /**< What the second adds to the first, while the
                               pairs are noded (#arr_node_all) @nullable */
  ArrMeet *mfrom, *mto;   /**< The meetings its ends are */
  int32_t *xtab;          /**< The crossing nodes by their segments */
  uint32_t xmask;
  uint32_t (*same)[2];    /**< Pairs of nodes found at one point, merged
                               once the cuts are grouped (#arr_pieces) */
  uint32_t nsame, capsame;
  /* The nodes of the tangent points ending segments between them, by the
   * point (#arr_tangent_node) */
  const TangentPoint **tptab;
  uint32_t *tpnode;
  uint32_t tpmask;
  uint32_t split;         /**< Where the edges are the stretches of two
                               boundaries, the first edge of the second, 0
                               otherwise: the stretches of one boundary meet
                               at their ends alone (#arr_meet_curved) */
  uint8_t *half;          /**< Where stretches of the two boundaries running
                               along each other are merged, the boundary each
                               edge is a stretch of, 2 for a stretch of both;
                               NULL where @p split tells it */
  /* Linework and points the union states beside its surfaces
   * (#arrange_union_surfaces_lines), as #ArrLinework gives them: NULL where
   * there are none */
  const Edge *lines;      /**< The segments of the linework */
  uint32_t nlines;
  MeosArray **lout;       /**< Where the pieces of the linework no surface
                               covers are written */
  const POINT2D *pts;     /**< The points */
  uint32_t npts;
  bool *pkeep;            /**< Whether each point lies outside the surfaces
                               and off the linework */
  /* The chains of pieces of whole stretches walked as one (#arr_chain) */
  bool chains;            /**< Whether pieces are chained */
  uint32_t nchains;
  uint32_t *choff;        /**< First member of each chain, one past the
                               last */
  uint32_t *chmem;        /**< The stretch of each member, in the order the
                               chain walks them */
  bool *chagree;          /**< Whether each runs the way of its chain */
  uint32_t (*chnode)[2];  /**< The nodes each runs between, in its sense */
  int32_t *chw;           /**< The weight of each chain, its way */
  double (*chbox)[4];     /**< The box of each chain */
  const ArrCurves *cv;    /**< The curves the stretches lie on, or NULL */
  bool *alone;            /**< Whether each stretch meets no stretch but its
                               neighbours along its curve */
  ArrangeCert *cert;      /**< The rounding certificate, NULL where it is
                               not asked for */
  double certd;           /**< The margin D, 0 where the certificate is off */
  uint32_t *pfirst;       /**< First piece of each edge, one past the last */
  bool *ekept;            /**< Whether each edge keeps a piece */
  int outside;            /**< The winding number beyond every curve */
  bool coincide;          /**< Whether the pieces of arcs of one circle running
                               along each other are read as one
                               (#arr_pieces_coincide) */
  int sense;              /**< The sign of the winding number of the region,
                               1 or -1 where the caller fixes it, 0 where the
                               side of the outermost piece away from the
                               outside reads it */
  int8_t (*cells)[3];     /**< Where the edges bound two operands, the cells
                               of their matrix (#arrange_relate_areas), NULL
                               otherwise */
  int32_t members[2];     /**< The number of surfaces of each operand */
  bool *line;             /**< Where the first operand is linework, whether
                               it runs along each edge, NULL otherwise
                               (#arrange_relate_line_area) */
  bool *odd;              /**< Beside @p line, whether each of the first
                               @p nodd nodes ends an odd number of edges of
                               the linework, which bounds it */
  uint32_t nodd;
  ArrStretchFn fn;        /**< What is handed the stretches of the boundary
                               of the first operand (#arr_region_stretches),
                               or NULL */
  void *state;            /**< Its first argument */
} Arr;

/* Whether stretches i and j share an end */
static inline bool
arr_stretches_join(const Arr *a, uint32_t i, uint32_t j)
{
  return a->start[i] == a->start[j] || a->start[i] == a->end[j] ||
    a->end[i] == a->start[j] || a->end[i] == a->end[j];
}

/* Whether stretches i and j lie on one edge or on edges following each
 * other along a curve and share an end, where they meet alone: a segment
 * between tangent points meets the circle it is tangent to at its tangent
 * point only, two offsets ending where they cross meet there only, and two
 * stretches of one arc either side of where its circle starts meet there
 * only */
static inline bool
arr_curve_neighbours(const Arr *a, const ArrCurves *cv, uint32_t i,
  uint32_t j)
{
  uint32_t si = cv->src[i], sj = cv->src[j];
  if (si != sj && cv->next[si] != sj && cv->next[sj] != si)
    return false;
  return arr_stretches_join(a, i, j);
}


/* The edge a meeting or a crossing refers to: the input segment of a
 * stretch, which outlives the arrangement, or the edge itself */
static inline const Edge *
arr_edge_ref(const Arr *a, uint32_t i)
{
  return a->sup ? a->sup[i] : &a->e[i];
}

/* A meeting as #meets_order_exact reads it */
static MeetPoint
arr_meet_point(const ArrMeet *m)
{
  MeetPoint r;
  r.kind = m->kind;
  r.p = (m->kind == MEET_VERTEX) ? NULL : m->p;
  r.q = (m->kind == MEET_VERTEX) ? NULL : m->q;
  r.sigma = m->sigma;
  r.x = m->x; r.y = m->y;
  r.tp = m->tp;
  return r;
}

/* The node of #arr_node_new, the intervals holding it and its meeting left to
 * the caller */
static pg_attribute_always_inline ArrNode *
arr_node_add(Arr *a, double x, double y, bool vertex, int32_t cross)
{
  if (a->nnodes == a->capnodes)
  {
    a->capnodes *= 2;
    a->nodes = repalloc(a->nodes, sizeof(ArrNode) * a->capnodes);
  }
  ArrNode *nd = &a->nodes[a->nnodes];
  nd->x = x; nd->y = y; nd->vertex = vertex; nd->cross = cross;
  nd->merged = false;
  nd->tower = false;
  nd->xp = nd->xq = NULL;
  nd->xsign = 0;
  nd->origin = NULL;
  a->nnodes++;
  return nd;
}

static uint32_t
arr_node_new(Arr *a, double x, double y, bool vertex, int32_t cross)
{
  ArrNode *nd = arr_node_add(a, x, y, vertex, cross);
  nd->bx = ival(x); nd->by = ival(y);
  /* Set where the meeting that places the node is recorded */
  nd->meet = (ArrMeet) {MEET_VERTEX, NULL, NULL, 0, x, y, NULL};
  return a->nnodes - 1;
}

/* The node of an input vertex, the one node of its coordinates */
static uint32_t
arr_vertex(Arr *a, double x, double y)
{
  /* Made at the first vertex, where the edges are curves of tangent
   * points that end at none (#arr_arrange_stretches) */
  if (! a->vtab)
  {
    a->vtab = palloc(sizeof(int32_t) * (a->vmask + 1));
    for (uint32_t k = 0; k <= a->vmask; k++)
      a->vtab[k] = -1;
  }
  uint32_t h = point_coords_hash(x, y) & a->vmask;
  while (a->vtab[h] >= 0)
  {
    const ArrNode *nd = &a->nodes[a->vtab[h]];
    if (nd->x == x && nd->y == y)
      return (uint32_t) a->vtab[h];
    h = (h + 1) & a->vmask;
  }
  uint32_t id = arr_node_new(a, x, y, true, -1);
  a->vtab[h] = (int32_t) id;
  return id;
}

/* The position along a whole circle of a meeting on it that the intervals
 * read where the circle starts: #arr_arc_position reads a point it cannot
 * place on either side of the start just after it, while one across the
 * radius (-r, 0) from the points after the start, decided exactly
 * (#meet_point_y_side), stands just before the end. Its interval there is
 * wide, the cuts it overlaps ordered exactly (#arr_cut_order) */
static Ival
arr_circle_start_side_exact(const Edge *e, Ival t, const ArrMeet *m)
{
  MeetPoint mp = arr_meet_point(m);
  mp.p = m->p; mp.q = m->q;
  int sy = meet_point_circle_side(&mp, e, false, 0);
  /* After the start a counterclockwise circle turns below its centre */
  if (sy == 2 || sy == 0 || (sy > 0) != arc_turns_ccw(e))
    return t;
  return ival_out(4.0 - 4.0 * Max(t.hi, DBL_MIN), 4.0);
}

static inline Ival
arr_circle_start_side(const Edge *e, Ival t, const ArrMeet *m)
{
  if (! e->ext->centred || ! (t.lo <= 0.0) || isinf(t.hi) ||
      m->kind == MEET_ORIGIN)
    return t;
  return arr_circle_start_side_exact(e, t, m);
}

static void
arr_cut(Arr *a, uint32_t edge, uint32_t node, Ival pos, ArrMeet meet)
{
  pos = arr_circle_start_side(&a->e[edge], pos, &meet);
  if (a->ncuts == a->capcuts)
  {
    a->capcuts = a->capcuts ? 2 * a->capcuts : 64;
    a->cuts = a->cuts ? repalloc(a->cuts, sizeof(ArrCut) * a->capcuts) :
      palloc(sizeof(ArrCut) * a->capcuts);
  }
  ArrCut *c = &a->cuts[a->ncuts++];
  c->edge = edge;
  c->node = node;
  c->pos = pos;
  c->meet = meet;
  return;
}

static inline bool arr_is_arc(const Edge *e);

static int32_t
arr_cross_new(Arr *a, uint32_t node, uint32_t ea, uint32_t eb, int sign)
{
  if (a->ncross == a->capcross)
  {
    a->capcross = a->capcross ? 2 * a->capcross : 64;
    a->cross = a->cross ? repalloc(a->cross, sizeof(ArrCross) * a->capcross) :
      palloc(sizeof(ArrCross) * a->capcross);
  }
  ArrCross *c = &a->cross[a->ncross];
  c->node = node; c->a = ea; c->b = eb; c->sign = sign;
  ArrNode *nd = &a->nodes[node];
  nd->xp = arr_edge_ref(a, ea);
  nd->xq = arr_edge_ref(a, eb);
  /* The edge of a stretch may run against its segment, which the sign of
   * the crossing read off the segments follows; a stretch of a circle or of
   * a segment between tangent points runs along its edge */
  bool lines = a->sup && ! arr_is_arc(nd->xp) && ! arr_is_arc(nd->xq) &&
    ! nd->xp->ext->from && ! nd->xq->ext->from;
  nd->xsign = lines ? cross_product_sign(nd->xp->x1, nd->xp->y1,
    nd->xp->x2, nd->xp->y2, nd->xq->x1, nd->xq->y1, nd->xq->x2, nd->xq->y2) :
    sign;
  return (int32_t) a->ncross++;
}

/* Whether an edge is an arc, the kind test #arr_weight sits beside */
static inline bool
arr_is_arc(const Edge *e)
{
  return e->etype == EDGE_POLYARC || e->etype == EDGE_LINEARC;
}

/* The weight of an edge: by how much the winding number rises from its right
 * to its left. An accessor of the arrangement's per-edge data, as
 * #arr_is_arc reads the kind of an edge */
static inline int32_t
arr_weight(const Arr *a, uint32_t edge)
{
  return a->w ? a->w[edge] : 1;
}

/* Whether two edges are stretches of one of the two boundaries an
 * arrangement of stretches merges, which meet at their ends alone: an
 * accessor of its per-edge data, as #arr_weight */
static inline bool
arr_same_half(const Arr *a, uint32_t i, uint32_t j)
{
  if (a->half)
    return a->half[i] < 2 && a->half[i] == a->half[j];
  return a->split && (i < a->split) == (j < a->split);
}

/* The position of a point lying exactly on a segment, as an interval of its
 * parameter along it */
Ival
arr_segment_position(const Edge *s, Ival px, Ival py)
{
  /* First in doubles with a bound on their error, as #tangent_point_bounds
   * reads a point, from the middle of the box: (q . r) / (r . r) is off by
   * the half widths of the box times |r| / |r|^2 along each axis, and by a
   * few units of the machine epsilon of its terms for their rounding, taken
   * here eight times over and more, the magnitude of q . r carrying DBL_MIN
   * for a product that underflows (#dbl_dot2); the intervals where it does
   * not hold */
  double rxd = s->x2 - s->x1, ryd = s->y2 - s->y1;
  double rr = rxd * rxd + ryd * ryd;
  if (rr > 0x1p-600 && rr < 0x1p600 && isfinite(px.lo) && isfinite(px.hi) &&
      isfinite(py.lo) && isfinite(py.hi))
  {
    double mx = 0.5 * (px.lo + px.hi), my = 0.5 * (py.lo + py.hi);
    double qx = mx - s->x1, qy = my - s->y1;
    double hx = ival_fmax(px.hi - mx, mx - px.lo) + DBL_EPSILON *
      (fabs(mx) + fabs(qx));
    double hy = ival_fmax(py.hi - my, my - py.lo) + DBL_EPSILON *
      (fabs(my) + fabs(qy));
    double qrmag;
    double t = dbl_dot2(qx, qy, rxd, ryd, &qrmag) / rr;
    double e = ((fabs(rxd) * hx + fabs(ryd) * hy) * (1.0 + 16.0 * DBL_EPSILON) +
      16.0 * DBL_EPSILON * qrmag) / rr *
      (1.0 + 16.0 * DBL_EPSILON) + 16.0 * DBL_EPSILON * fabs(t) +
      0x1p-1000;
    if (isfinite(t) && isfinite(e))
      return ival_out(t - e, t + e);
  }
  Ival rx = ival_sub(ival(s->x2), ival(s->x1));
  Ival ry = ival_sub(ival(s->y2), ival(s->y1));
  Ival qx = ival_sub(px, ival(s->x1)), qy = ival_sub(py, ival(s->y1));
  return ival_div(ival_dot(qx, qy, rx, ry), ival_dot(rx, ry, rx, ry));
}

static inline bool
arr_same(double x1, double y1, double x2, double y2)
{
  return x1 == x2 && y1 == y2;
}

/* Cut an edge at an input vertex lying within it, unless the vertex is one
 * of its ends, which a centred arc does not have on its circle */
static void
arr_cut_vertex(Arr *a, uint32_t i, double x, double y)
{
  const Edge *e = &a->e[i];
  if (! e->ext->centred &&
      (arr_same(x, y, e->x1, e->y1) || arr_same(x, y, e->x2, e->y2)))
    return;
  Ival pos = arr_is_arc(e) ?
    arr_arc_position(e, a->ccx[i], a->ccy[i], ival(x), ival(y)) :
    arr_segment_position(e, ival(x), ival(y));
  ArrMeet m = {MEET_VERTEX, NULL, NULL, 0, x, y, NULL};
  arr_cut(a, i, arr_vertex(a, x, y), pos, m);
  return;
}

/* A node placed in a tower of square roots: rounded once, its intervals
 * the box holding it exactly (#meet_point_bounds); UINT32_MAX where it
 * cannot be placed */
static pg_attribute_always_inline uint32_t arr_tower_node_at(Arr *a,
  const ArrMeet *m, double x, double y, const double box[4]);

static uint32_t
arr_tower_node(Arr *a, const ArrMeet *m)
{
  MeetPoint mp = arr_meet_point(m);
  mp.p = m->p; mp.q = m->q;
  double x, y, box[4];
  if (! meet_point_bounds(&mp, &x, &y, box))
    return UINT32_MAX;
  return arr_tower_node_at(a, m, x, y, box);
}

/* The node of #arr_tower_node, its point already placed by
 * #meet_point_bounds */
static pg_attribute_always_inline uint32_t
arr_tower_node_at(Arr *a, const ArrMeet *m, double x, double y,
  const double box[4])
{
  ArrNode *nd = arr_node_add(a, x, y, false, -1);
  nd->bx = ival_out(box[0], box[1]);
  nd->by = ival_out(box[2], box[3]);
  nd->tower = true;
  nd->meet = *m;
  nd->meet.x = x; nd->meet.y = y;
  return a->nnodes - 1;
}

/* The node of a meeting no double holds, placed by the intervals @p box
 * holding it where an arrangement before placed it, its coordinates then
 * those it wrote, or else anew (#arr_tower_node) */
static uint32_t
arr_end_tower_node(Arr *a, const ArrMeet *m, const Ival *box)
{
  if (! box || box[0].lo > box[0].hi)
    return arr_tower_node(a, m);
  double b[4] = {box[0].lo, box[0].hi, box[1].lo, box[1].hi};
  return arr_tower_node_at(a, m, m->x, m->y, b);
}

/* The hash of a pointer, the high half of its product by the golden ratio,
 * the slot of a tangent point in the table of their nodes */
static inline uint32_t
arr_hash_ptr(const void *p)
{
  uint64_t h = (uint64_t) (uintptr_t) p * UINT64CONST(0x9E3779B97F4A7C15);
  return (uint32_t) (h >> 32);
}

/* The tangent point an end is found by: itself, and for the two ends of the
 * offsets meeting at the uncut corner of a mitre join, which each offset
 * holds with its own line (#ExactMitre), the one point they are */
static inline const TangentPoint *
arr_tangent_key(const TangentPoint *tp)
{
  if (unlikely(tp->mitre != NULL) && tp->mitre->kind == MITRE_POINT)
    return tp->mitre->in;
  return tp;
}

/* Whether two ends held apart are one point (#arr_tangent_same) */
static pg_noinline bool
arr_tangent_same_key(const TangentPoint *tp1, const TangentPoint *tp2)
{
  return arr_tangent_key(tp1) == arr_tangent_key(tp2);
}

/* Whether two ends are one point (#arr_tangent_key), the one object two
 * segments following each other share told without reading it */
static inline bool
arr_tangent_same(const TangentPoint *tp1, const TangentPoint *tp2)
{
  return likely(tp1 == tp2) || arr_tangent_same_key(tp1, tp2);
}

/* Whether the offset ending at tangent point @p a and the one starting at
 * @p b are those of two segments of the input one running straight on from
 * the other, which touch the circle about their common vertex at one point,
 * no join between them: decided exactly (#tangent_sense) */
static inline bool
arr_tangent_runs_on(const TangentPoint *a, const TangentPoint *b)
{
  return a->k == 1 && b->k == 0 && a->side == b->side &&
    tangents_one_circle(a, b) && tangent_sense(a, b) == 1;
}

/* The node of a point where a tangent touches a circle, one per point,
 * found by the point that defines it (#arr_tangent_key); UINT32_MAX where it
 * cannot be placed. Two points of one value are made one node
 * (#arr_arrange) */
static uint32_t
arr_tangent_node_at(Arr *a, const TangentPoint *tp, const ArrMeet *end,
  const Ival *box);

static uint32_t
arr_tangent_node(Arr *a, const TangentPoint *tp)
{
  return arr_tangent_node_at(a, tp, NULL, NULL);
}

/* The node of #arr_tangent_node, placed where the intervals @p box are
 * given at the coordinates of @p end, as an arrangement before placed it */
static uint32_t
arr_tangent_node_at(Arr *a, const TangentPoint *tp, const ArrMeet *end,
  const Ival *box)
{
  const TangentPoint *key = arr_tangent_key(tp);
  uint32_t h = arr_hash_ptr(key) & a->tpmask;
  while (a->tptab[h])
  {
    if (a->tptab[h] == key)
      return a->tpnode[h];
    h = (h + 1) & a->tpmask;
  }
  ArrMeet m = {MEET_TANGENT, NULL, NULL, 0, end ? end->x : 0.0,
    end ? end->y : 0.0, tp};
  uint32_t node = arr_end_tower_node(a, &m, end ? box : NULL);
  if (node != UINT32_MAX)
  {
    a->tptab[h] = key;
    a->tpnode[h] = node;
  }
  return node;
}

/* The node of a tangent point at the coordinates a segment between tangent
 * points carries it at, where #tangent_point_box bounds it there, UINT32_MAX
 * where it does not, which leaves it to #arr_tangent_node */
static inline uint32_t
arr_tangent_node_xy(Arr *a, const TangentPoint *tp, double x, double y)
{
  const TangentPoint *key = arr_tangent_key(tp);
  uint32_t h = arr_hash_ptr(key) & a->tpmask;
  while (a->tptab[h])
  {
    if (a->tptab[h] == key)
      return a->tpnode[h];
    h = (h + 1) & a->tpmask;
  }
  double box[4];
  if (! tangent_point_box(tp, x, y, box))
    return UINT32_MAX;
  ArrMeet m = {MEET_TANGENT, NULL, NULL, 0, x, y, tp};
  a->tptab[h] = key;
  a->tpnode[h] = arr_tower_node_at(a, &m, x, y, box);
  return a->tpnode[h];
}

/* The position of a node of the tower along an edge, from the box holding
 * it: along a segment between tangent points by its rounded ends, which
 * orders the points of its line as the exact segment does */
static Ival
arr_tower_position(const Arr *a, uint32_t i, uint32_t node)
{
  const Edge *e = &a->e[i];
  const ArrNode *nd = &a->nodes[node];
  return arr_is_arc(e) ?
    arr_arc_position(e, a->ccx[i], a->ccy[i], nd->bx, nd->by) :
    arr_segment_position(e, nd->bx, nd->by);
}

/*
 * The cross product (B - A) x (D - C) of differences of four doubles, as an
 * interval: its value and magnitude in doubles (#dbl_cross2), whose DBL_MIN
 * covers the products that underflow, and the bound #dbl_cross2_sign reads,
 * (3 + 16 eps) eps of that magnitude with eps the machine epsilon, widened for
 * the rounding of the bound and of the ends of the interval
 */
static inline Ival
arr_cross_ival(double ax, double ay, double bx, double by, double cx,
  double cy, double dx, double dy)
{
  double mag;
  double det = dbl_cross2(bx - ax, by - ay, dx - cx, dy - cy, &mag);
  double bound = (3.0 + 16.0 * DBL_EPSILON) * DBL_EPSILON * mag *
    (1.0 + 4.0 * DBL_EPSILON);
  return ival_out(det - bound, det + bound);
}

/* The crossing of the lines of two segments P and Q, as the positions along
 * each, t = (C - A) x S / (R x S), every cross product of differences of the
 * four ends held by its value and the bound of #arr_cross_ival, and as the
 * intervals of its coordinates */
void
arr_cross_ivals(const Edge *p, const Edge *q, Ival *tp, Ival *tq, Ival *bx,
  Ival *by)
{
  Ival den = arr_cross_ival(p->x1, p->y1, p->x2, p->y2, q->x1, q->y1, q->x2,
    q->y2);
  *tp = ival_div(arr_cross_ival(p->x1, p->y1, q->x1, q->y1, q->x1, q->y1,
    q->x2, q->y2), den);
  *tq = ival_div(arr_cross_ival(p->x1, p->y1, q->x1, q->y1, p->x1, p->y1,
    p->x2, p->y2), den);
  double rx = p->x2 - p->x1, ry = p->y2 - p->y1;
  *bx = ival_add(ival(p->x1), ival_mul(*tp, ival_out(rx, rx)));
  *by = ival_add(ival(p->y1), ival_mul(*tp, ival_out(ry, ry)));
  return;
}

/* Narrow the box of a node where the lines of two segments cross to the part
 * it shares with the two doubles on either side of each coordinate. Each
 * coordinate is the double nearest the exact one (#linesegm_crossing_exact),
 * which lies between these two, so the box holds the crossing, also where the
 * segments are nearly parallel and the quotients of #arr_cross_ivals have no
 * bound. A box sharing no point with them stays as it is, never inverted */
static inline void
arr_node_cross_box(ArrNode *nd)
{
  Ival bx = arr_ival_both(nd->bx, ival_out(nd->x, nd->x));
  Ival by = arr_ival_both(nd->by, ival_out(nd->y, nd->y));
  if (bx.lo <= bx.hi)
    nd->bx = bx;
  if (by.lo <= by.hi)
    nd->by = by;
  return;
}

/**
 * @brief Node two segments where they meet
 */
static ArrangeStatus
arr_meet_segments(Arr *a, uint32_t i, uint32_t j)
{
  const Edge *p = &a->e[i], *q = &a->e[j];
  /* Two segments sharing an end and not on one line meet at that end only,
   * where both end already: their lines cross once */
  if ((arr_same(p->x1, p->y1, q->x1, q->y1) ||
       arr_same(p->x1, p->y1, q->x2, q->y2) ||
       arr_same(p->x2, p->y2, q->x1, q->y1) ||
       arr_same(p->x2, p->y2, q->x2, q->y2)) &&
      cross_product_sign(p->x1, p->y1, p->x2, p->y2, q->x1, q->y1, q->x2,
        q->y2) != 0)
    return ARR_ANSWERED;
  IntersectResult r = linesegm_intersect(p->x1, p->y1, p->x2, p->y2, q->x1,
    q->y1, q->x2, q->y2);
  if (r.type == INTERSECT_NONE)
    return ARR_ANSWERED;
  if (r.type == INTERSECT_OVERLAP)
    return ARR_OVERLAP;
  /* An end of either lying on the other is the meeting, collected as the
   * vertex it is */
  const Edge *edges[2] = {p, q};
  const uint32_t ids[2] = {i, j};
  bool vertex = false;
  for (int k = 0; k < 4; k++)
  {
    const Edge *own = edges[k / 2], *other = edges[1 - k / 2];
    double x = (k % 2 == 0) ? own->x1 : own->x2;
    double y = (k % 2 == 0) ? own->y1 : own->y2;
    if (! point_on_segment_exact(x, y, other->x1, other->y1, other->x2,
          other->y2))
      continue;
    vertex = true;
    arr_cut_vertex(a, ids[1 - k / 2], x, y);
  }
  if (vertex)
    return ARR_ANSWERED;
  /* Interior to both: one node, the double nearest the exact crossing */
  const double pa[2] = {p->x1, p->y1}, pb[2] = {p->x2, p->y2},
    qa[2] = {q->x1, q->y1}, qb[2] = {q->x2, q->y2};
  double x, y;
  linesegm_crossing_exact(pa, pb, qa, qb, &x, &y);
  int sign = cross_product_sign(p->x1, p->y1, p->x2, p->y2, q->x1, q->y1,
    q->x2, q->y2);
  uint32_t node = arr_node_new(a, x, y, false, -1);
  a->nodes[node].cross = arr_cross_new(a, node, i, j, sign);
  Ival tp, tq;
  arr_cross_ivals(p, q, &tp, &tq, &a->nodes[node].bx, &a->nodes[node].by);
  arr_node_cross_box(&a->nodes[node]);
  ArrMeet m = {MEET_SEGSEG, arr_edge_ref(a, i), arr_edge_ref(a, j), 0,
    0.0, 0.0, NULL};
  arr_cut(a, i, node, tp, m);
  arr_cut(a, j, node, tq, m);
  return ARR_ANSWERED;
}

/*****************************************************************************
 * Stretches: the arrangement of the boundaries of two regions
 *****************************************************************************/

/* Record that two nodes are one point, merged once the cuts are grouped
 * (#arr_pieces) */
static void
arr_same_add(Arr *a, uint32_t v, uint32_t w)
{
  if (a->nsame == a->capsame)
  {
    a->capsame = a->capsame ? 2 * a->capsame : 16;
    a->same = a->same ? repalloc(a->same, sizeof(uint32_t[2]) * a->capsame) :
      palloc(sizeof(uint32_t[2]) * a->capsame);
  }
  a->same[a->nsame][0] = v;
  a->same[a->nsame++][1] = w;
  return;
}

/* Whether two meetings of input edges are one point by what defines them:
 * one description, the crossing sigma of circles p and q being the crossing
 * -sigma of q and p, as #arcarc_meet_exact places them on either side of
 * the line of the centres. Points of other descriptions are left to the
 * arithmetic (#meets_order_exact) */
static bool
arr_meets_same(const ArrMeet *m1, const ArrMeet *m2)
{
  if (m1->kind != m2->kind)
    return false;
  switch (m1->kind)
  {
    case MEET_TANGENT:
      return m1->tp == m2->tp;
    case MEET_LINES:
    case MEET_SEGSEG:
      return (m1->p == m2->p && m1->q == m2->q) ||
        (m1->p == m2->q && m1->q == m2->p);
    case MEET_ARCARC:
      if (! m1->p->ext->centred || ! m1->q->ext->centred)
        return false;
      return (m1->p == m2->p && m1->q == m2->q && m1->sigma == m2->sigma) ||
        (m1->p == m2->q && m1->q == m2->p && m1->sigma == - m2->sigma);
    case MEET_LINECIRCLE:
      return m1->p == m2->p && m1->q == m2->q && m1->sigma == m2->sigma;
    default:
      return false;
  }
}

static int arr_offsets_cross(const Edge *p, const Edge *q, int *sign);

/* Return how the crossing @p x of the offsets of two consecutive segments
 * of the input, one of them the edge of stretch i, is ordered along that edge
 * against @p t, an end of it: after its start and before its end, where it
 * crosses the other strictly within both (#arr_offsets_cross); 2 where
 * that is not told */
static int
arr_offsets_cross_order(const Arr *a, uint32_t i, const ArrMeet *x,
  const ArrMeet *t)
{
  const Edge *e = &a->e[i];
  if (x->kind != MEET_LINES || t->kind != MEET_TANGENT || e->ext->centred ||
      ! e->ext->from || (a->erev && a->erev[i]))
    return 2;
  const Edge *sup = a->sup ? a->sup[i] : e;
  if (x->p != sup && x->q != sup)
    return 2;
  if (t->tp != e->ext->from && t->tp != e->ext->to)
    return 2;
  int sign;
  if (arr_offsets_cross(x->p, x->q, &sign) != 1)
    return 2;
  return (t->tp == e->ext->from) ? 1 : -1;
}

static int arr_meet_circle_start(const Edge *e, const ArrMeet *m);

/**
 * @brief Return an interval holding the parameter along a segment of a point
 * where it meets a circle held by intervals (#arr_circle): the smaller or
 * the larger root t of |S1 + t (S2 - S1) - C|^2 = r^2
 * @param[in] s Segment
 * @param[in] ccx,ccy,cr2 Centre and square of the radius of the circle
 * @param[in] smaller True for the smaller root
 */
Ival
arr_segarc_position(const Edge *s, Ival ccx, Ival ccy, Ival cr2,
  bool smaller)
{
  Ival ax = ival(s->x1), ay = ival(s->y1);
  Ival rx = ival_sub(ival(s->x2), ax), ry = ival_sub(ival(s->y2), ay);
  Ival wx = ival_sub(ax, ccx), wy = ival_sub(ay, ccy);
  Ival qa = ival_dot(rx, ry, rx, ry);
  Ival qb = ival_mul(ival(2.0), ival_dot(wx, wy, rx, ry));
  Ival qc = ival_sub(ival_dot(wx, wy, wx, wy), cr2);
  Ival disc = ival_sub(ival_mul(qb, qb), ival_mul(ival(4.0),
    ival_mul(qa, qc)));
  Ival sq = ival_sqrt(disc);
  return ival_div(smaller ? ival_sub(ival_neg(qb), sq) :
    ival_add(ival_neg(qb), sq), ival_mul(ival(2.0), qa));
}

/* Return how two points of the line of an edge are ordered along it, by
 * their positions and, where the intervals overlap, by
 * #arr_offsets_cross_order or #meets_order_exact: -1, 1, 0 for one point, 2
 * where it cannot be told */
static int
arr_line_order(const Arr *a, uint32_t i, Ival t1, const ArrMeet *m1, Ival t2,
  const ArrMeet *m2)
{
  /* Where a circle starts, before every other point of it, and where it
   * ends, after every other: no other edge meets it there, as no edge
   * meets the start of a whole circle (#arr_arrange) */
  if (m1->kind == MEET_ORIGIN || m2->kind == MEET_ORIGIN)
  {
    if (m1->kind == m2->kind && m1->sigma == m2->sigma)
      return 0;
    /* Another meeting at that point, read where the circle starts or, as
     * the end of a stretch reaching it (#arr_end_position), where it ends,
     * is that end, asked exactly (#arr_meet_circle_start) */
    if (m1->kind != m2->kind && a->e[i].ext->centred)
    {
      const ArrMeet *o = (m1->kind == MEET_ORIGIN) ? m1 : m2;
      const ArrMeet *x = (o == m1) ? m2 : m1;
      Ival tx = (o == m1) ? t2 : t1;
      if (o->sigma ? isinf(tx.lo) : (tx.lo <= 0.0 && ! isinf(tx.hi)))
      {
        int at = arr_meet_circle_start(&a->e[i], x);
        if (at == 2)
          return 2;
        if (at == 1)
          return 0;
      }
    }
    if (m1->kind == MEET_ORIGIN)
      return m1->sigma ? 1 : -1;
    return m2->sigma ? -1 : 1;
  }
  if (arr_meets_same(m1, m2))
    return 0;
  if (t1.hi < t2.lo)
    return -1;
  if (t2.hi < t1.lo)
    return 1;
  int c = arr_offsets_cross_order(a, i, m1, m2);
  if (c != 2)
    return c;
  c = arr_offsets_cross_order(a, i, m2, m1);
  if (c != 2)
    return - c;
  MeetPoint p1 = arr_meet_point(m1), p2 = arr_meet_point(m2);
  return meets_order_exact(&a->e[i], a->ccw && a->ccw[i], &p1, &p2);
}

/* Where a point of the line of a stretch lies against it */
typedef enum
{
  ARR_OFF,        /**< Before its start or after its end */
  ARR_AT_FROM,    /**< At its start */
  ARR_AT_TO,      /**< At its end */
  ARR_WITHIN,     /**< Strictly between its ends */
  ARR_UNTOLD      /**< The order cannot be told */
} ArrWhere;

/* Whether a vertex is the point of a whole circle furthest along -x, where
 * it starts and ends, as #arr_node_circle_right tells a node at the point
 * furthest along x: y = cy and x + r = cx, the sum decided exactly by its
 * rounding error (two-sum) */
static inline bool
arr_vertex_at_origin(const Edge *e, double x, double y)
{
  if (e->ext->offset)
    return arr_vertex_circle_side(e, x, y, false, 0) == 0 &&
      arr_vertex_circle_side(e, x, y, true, -1) == 0;
  if (y != e->ext->cy)
    return false;
  double s = x + e->ext->radius;
  double bv = s - x;
  double err = (x - (s - bv)) + (e->ext->radius - bv);
  return s == e->ext->cx && err == 0.0;
}

/* The signs of the direction from its centre to a point where a tangent
 * touches one of two circles of one radius, side rot(C2 - C1), which the
 * differences of the doubles of the centres tell exactly: false for two
 * radii */
static inline bool
arr_tangent_signs(const TangentPoint *tp, int *sx, int *sy)
{
  if (tp->r1 != tp->r2 || tp->along || tp->mitre)
    return false;
  double_vec_signs(tangent_axis_vec(tp, true, tp->side), sx, sy);
  return true;
}

/* Return how two points where tangents touch the circle of a centred arc
 * are ordered around it from the point furthest along -x
 * (#meets_order_tower) */
static int
arr_tangent_order(const Edge *c, const TangentPoint *a, const TangentPoint *b)
{
  MeetPoint ma = {0}, mb = {0};
  ma.kind = mb.kind = MEET_TANGENT;
  ma.tp = a; mb.tp = b;
  return meets_order_tower(c, c->ext->ccw, &ma, &mb);
}

/* Whether a meeting on the circle of a centred arc is the point of that
 * circle furthest along -x, where its positions start, decided exactly in
 * the tower of the meeting (#meet_point_y_side, #meet_point_x_side) whether
 * or not a double holds (cx - r, cy), and for a point where a tangent
 * touches one of two circles of one radius by the signs of its direction
 * from the centre (#arr_tangent_signs): 1, 0, or 2 where it is not told */
static int
arr_meet_circle_start(const Edge *e, const ArrMeet *m)
{
  int tx, ty;
  if (m->kind == MEET_TANGENT && arr_tangent_signs(m->tp, &tx, &ty))
    return ty == 0 && tx < 0;
  MeetPoint mp = arr_meet_point(m);
  mp.p = m->p; mp.q = m->q;
  int sy = meet_point_circle_side(&mp, e, false, 0);
  if (sy != 0)
    return (sy == 2) ? 2 : 0;
  int sx = meet_point_circle_side(&mp, e, true, -1);
  return (sx == 2) ? 2 : (sx == 0);
}

/* The doubles a meeting is where they hold it exactly: a vertex, or the
 * point where a tangent touches a circle of radius zero, its centre */
static inline bool
arr_meet_exact_xy(const ArrMeet *m, double *x, double *y)
{
  if (m->kind == MEET_VERTEX)
  {
    *x = m->x; *y = m->y;
    return true;
  }
  if (m->kind == MEET_TANGENT && m->tp && ! m->tp->arc &&
      (m->tp->k ? m->tp->r2 : m->tp->r1) == 0.0)
  {
    *x = tangent_point_xcentre(m->tp);
    *y = tangent_point_ycentre(m->tp);
    return true;
  }
  return false;
}

static ArrWhere
arr_stretch_where(const Arr *a, uint32_t i, Ival t, const ArrMeet *m)
{
  /* The point where a whole circle starts and ends is the end of the
   * stretch starting or ending there, never a point within it, which the
   * order along the circle (#arr_line_order) would make of it, putting its
   * start before and its end after every point. A meeting doubles hold is
   * there where they are the start; any other, as the tangent point of a
   * line x = cx - r, where #meets_same_point tells it is, asked only of a
   * meeting whose position may be the start, the start being held by
   * doubles where the difference cx - r is exact */
  const Edge *e = &a->e[i];
  double mx, my;
  int at = 0;
  if (e->ext->centred && m->kind != MEET_ORIGIN)
  {
    if (arr_meet_exact_xy(m, &mx, &my))
      at = arr_vertex_at_origin(e, mx, my);
    else if ((t.lo <= 0.0 || t.hi >= 4.0) &&
        arr_vertex_at_origin(e, e->x1, e->y1))
    {
      MeetPoint mp = arr_meet_point(m);
      MeetPoint op = {0};
      op.kind = MEET_VERTEX;
      op.x = e->x1; op.y = e->y1;
      at = meets_same_point(&mp, &op);
      if (at == 2)
        return ARR_UNTOLD;
    }
    else if (t.lo <= 0.0 || t.hi >= 4.0)
    {
      at = arr_meet_circle_start(e, m);
      if (at == 2)
        return ARR_UNTOLD;
    }
  }
  if (at)
  {
    if (a->mfrom[i].kind == MEET_ORIGIN && a->mfrom[i].sigma == 0)
      return ARR_AT_FROM;
    if (a->mto[i].kind == MEET_ORIGIN && a->mto[i].sigma == 1)
      return ARR_AT_TO;
  }
  /* A stretch of a circle ending at the point furthest along -x without
   * ending where the circle does stands after every other point there
   * (#arr_end_position), while a meeting at that point reads the position
   * of the start: one that is that end, asked exactly, is at it */
  if (e->ext->centred && m->kind != MEET_ORIGIN && t.lo <= 0.0 &&
      a->mto[i].kind != MEET_ORIGIN && isinf(a->tto[i].lo))
  {
    if (arr_meets_same(m, &a->mto[i]))
      return ARR_AT_TO;
    MeetPoint mp = arr_meet_point(m), mt = arr_meet_point(&a->mto[i]);
    int same = meets_same_point(&mp, &mt);
    if (same == 2)
      return ARR_UNTOLD;
    if (same == 1)
      return ARR_AT_TO;
  }
  t = arr_circle_start_side(e, t, m);
  int c = arr_line_order(a, i, t, m, a->tfrom[i], &a->mfrom[i]);
  if (c == 2)
    return ARR_UNTOLD;
  if (c <= 0)
    return (c < 0) ? ARR_OFF : ARR_AT_FROM;
  c = arr_line_order(a, i, t, m, a->tto[i], &a->mto[i]);
  if (c == 2)
    return ARR_UNTOLD;
  if (c >= 0)
    return (c > 0) ? ARR_OFF : ARR_AT_TO;
  return ARR_WITHIN;
}

/* The node of an end of a stretch where a point lies at it */
static inline uint32_t
arr_stretch_end_node(const Arr *a, uint32_t i, ArrWhere w)
{
  return (w == ARR_AT_FROM) ? a->start[i] : a->end[i];
}

static inline const ArrMeet *
arr_stretch_end_meet(const Arr *a, uint32_t i, ArrWhere w)
{
  return (w == ARR_AT_FROM) ? &a->mfrom[i] : &a->mto[i];
}

/* The position of a node along the line of an edge holding it: 0 or 1 at
 * an end of the edge's segment, else read off the intervals holding it */
static Ival
arr_node_position(const Edge *e, const ArrNode *nd)
{
  if (nd->vertex)
  {
    if (arr_same(nd->x, nd->y, e->x1, e->y1))
      return ival(0.0);
    if (arr_same(nd->x, nd->y, e->x2, e->y2))
      return ival(1.0);
  }
  return arr_segment_position(e, nd->bx, nd->by);
}

/* The positions of the ends of stretch j along the line of stretch i, which
 * holds them */
static void
arr_stretch_on(const Arr *a, uint32_t i, uint32_t j, Ival *tf, Ival *tt)
{
  const ArrNode *nf = &a->nodes[a->start[j]], *nt = &a->nodes[a->end[j]];
  *tf = arr_node_position(&a->e[i], nf);
  *tt = arr_node_position(&a->e[i], nt);
  return;
}

/**
 * @brief Return whether two stretches on one line share a stretch of it: 1
 * where they do, 0 where they do not, 2 where it cannot be told; where they
 * only touch at an end, the nodes of the two ends are made one
 */
static int
arr_stretches_share(Arr *a, uint32_t i, uint32_t j)
{
  Ival tf, tt;
  arr_stretch_on(a, i, j, &tf, &tt);
  int dir = arr_line_order(a, i, tf, &a->mfrom[j], tt, &a->mto[j]);
  if (dir != -1 && dir != 1)
    return 2;
  /* The ends of j in the order of i */
  Ival tlo = (dir < 0) ? tf : tt, thi = (dir < 0) ? tt : tf;
  const ArrMeet *mlo = (dir < 0) ? &a->mfrom[j] : &a->mto[j];
  const ArrMeet *mhi = (dir < 0) ? &a->mto[j] : &a->mfrom[j];
  uint32_t nlo = (dir < 0) ? a->start[j] : a->end[j];
  uint32_t nhi = (dir < 0) ? a->end[j] : a->start[j];
  int c1 = arr_line_order(a, i, tlo, mlo, a->tto[i], &a->mto[i]);
  int c2 = arr_line_order(a, i, thi, mhi, a->tfrom[i], &a->mfrom[i]);
  if (c1 == 2 || c2 == 2)
    return 2;
  if (c1 > 0 || c2 < 0)
    return 0;
  if (c1 == 0)
  {
    if (nlo != a->end[i])
      arr_same_add(a, nlo, a->end[i]);
    return 0;
  }
  if (c2 == 0)
  {
    if (nhi != a->start[i])
      arr_same_add(a, nhi, a->start[i]);
    return 0;
  }
  return 1;
}

/* Whether the lines of two segments are one line */
static inline bool
arr_one_line(const Edge *p, const Edge *q)
{
  return cross_product_sign(p->x1, p->y1, p->x2, p->y2, q->x1, q->y1, q->x2,
      q->y2) == 0 &&
    cross_product_sign(p->x1, p->y1, p->x2, p->y2, p->x1, p->y1, q->x1,
      q->y1) == 0;
}

/**
 * @brief Node two stretches where they meet
 * @details Where the lines of their segments cross, the point is an input
 * vertex, where an end of either segment lies on the other, or else the
 * crossing of the two, and it is placed against the ends of each stretch
 * exactly (#arr_stretch_where). A point strictly within both is a node of
 * both; within one and at an end of the other, it is the node of that end,
 * which cuts the first; at an end of both, the two ends are one node. Two
 * stretches on one line that share a stretch of it leave it to the merge
 * that runs before (#arr_merge_stretches)
 */
static ArrangeStatus
arr_meet_stretches(Arr *a, uint32_t i, uint32_t j)
{
  const Edge *p = &a->e[i], *q = &a->e[j];
  int sign = cross_product_sign(p->x1, p->y1, p->x2, p->y2, q->x1, q->y1,
    q->x2, q->y2);
  if (sign == 0)
  {
    if (! arr_one_line(p, q))
      return ARR_ANSWERED;
    int sh = arr_stretches_share(a, i, j);
    return (sh == 0) ? ARR_ANSWERED : (sh == 1 ? ARR_OVERLAP : ARR_ORDER);
  }
  /* Two stretches sharing an end meet at that end only */
  if (arr_stretches_join(a, i, j))
    return ARR_ANSWERED;
  IntersectResult r = linesegm_intersect(p->x1, p->y1, p->x2, p->y2, q->x1,
    q->y1, q->x2, q->y2);
  if (r.type == INTERSECT_NONE)
    return ARR_ANSWERED;
  /* The point, as a meeting, and its position along each */
  const Edge *edges[2] = {p, q};
  bool vertex = false;
  double x = 0.0, y = 0.0;
  for (int k = 0; k < 4 && ! vertex; k++)
  {
    const Edge *own = edges[k / 2], *other = edges[1 - k / 2];
    x = (k % 2 == 0) ? own->x1 : own->x2;
    y = (k % 2 == 0) ? own->y1 : own->y2;
    vertex = point_on_segment_exact(x, y, other->x1, other->y1, other->x2,
      other->y2);
  }
  ArrMeet m;
  Ival ti, tj, bx, by;
  if (vertex)
  {
    m = (ArrMeet) {MEET_VERTEX, NULL, NULL, 0, x, y, NULL};
    ti = arr_segment_position(p, ival(x), ival(y));
    tj = arr_segment_position(q, ival(x), ival(y));
  }
  else
  {
    m = (ArrMeet) {MEET_SEGSEG, a->sup[i], a->sup[j], 0, 0.0, 0.0, NULL};
    arr_cross_ivals(p, q, &ti, &tj, &bx, &by);
  }
  ArrWhere wi = arr_stretch_where(a, i, ti, &m);
  ArrWhere wj = arr_stretch_where(a, j, tj, &m);
  if (wi == ARR_UNTOLD || wj == ARR_UNTOLD)
    return ARR_ORDER;
  if (wi == ARR_OFF || wj == ARR_OFF)
    return ARR_ANSWERED;
  if (wi == ARR_WITHIN && wj == ARR_WITHIN)
  {
    uint32_t node;
    if (vertex)
      node = arr_vertex(a, x, y);
    else
    {
      /* The double nearest the exact crossing of the two segments */
      const Edge *s1 = a->sup[i], *s2 = a->sup[j];
      const double a1[2] = {s1->x1, s1->y1}, b1[2] = {s1->x2, s1->y2},
        a2[2] = {s2->x1, s2->y1}, b2[2] = {s2->x2, s2->y2};
      double cx, cy;
      linesegm_crossing_exact(a1, b1, a2, b2, &cx, &cy);
      node = arr_node_new(a, cx, cy, false, -1);
      a->nodes[node].cross = arr_cross_new(a, node, i, j, sign);
      a->nodes[node].bx = bx;
      a->nodes[node].by = by;
      arr_node_cross_box(&a->nodes[node]);
    }
    arr_cut(a, i, node, ti, m);
    arr_cut(a, j, node, tj, m);
    return ARR_ANSWERED;
  }
  if (wi == ARR_WITHIN)
  {
    arr_cut(a, i, arr_stretch_end_node(a, j, wj), ti,
      *arr_stretch_end_meet(a, j, wj));
    return ARR_ANSWERED;
  }
  if (wj == ARR_WITHIN)
  {
    arr_cut(a, j, arr_stretch_end_node(a, i, wi), tj,
      *arr_stretch_end_meet(a, i, wi));
    return ARR_ANSWERED;
  }
  uint32_t ni = arr_stretch_end_node(a, i, wi);
  uint32_t nj = arr_stretch_end_node(a, j, wj);
  if (ni != nj)
    arr_same_add(a, ni, nj);
  return ARR_ANSWERED;
}

/**
 * @brief Node a segment and an arc where they meet
 */
static ArrangeStatus
arr_meet_segment_arc(Arr *a, uint32_t i, uint32_t j)
{
  const Edge *s = &a->e[i], *arc = &a->e[j];
  /* A segment whose nearest point to the centre lies beyond the circle, or
   * whose two ends lie within it, meets none of its points: the disc is
   * convex. Decided in intervals, and asked exactly otherwise. A segment
   * sharing an end with the arc has that end on the circle, and goes to the
   * exact meeting directly. A centred arc has no end on its circle */
  bool s1 = ! arc->ext->centred && (arr_same(s->x1, s->y1, arc->x1, arc->y1) ||
    arr_same(s->x1, s->y1, arc->x2, arc->y2));
  bool s2 = ! arc->ext->centred && (arr_same(s->x2, s->y2, arc->x1, arc->y1) ||
    arr_same(s->x2, s->y2, arc->x2, arc->y2));
  bool shared = s1 || s2;
  if (shared && s1 != s2)
  {
    /* The arc is the part of its circle on one side of the line of its
     * chord, its ends on that line (#arc_chord_side). A segment sharing one
     * end with it has that end on the line and every other point strictly
     * on the side of its other end: where that end lies strictly on the
     * other side, the segment meets the arc at the shared end alone, which
     * both already end at, decided exactly. Offset segments leave the round
     * joins of a buffer this way, along their tangents */
    int want = arc_chord_side(arc);
    double qx = s1 ? s->x2 : s->x1, qy = s1 ? s->y2 : s->y1;
    if (cross_product_sign(arc->ext->sx, arc->ext->sy, arc->ext->ex, arc->ext->ey,
          arc->ext->sx, arc->ext->sy, qx, qy) == - want)
      return ARR_ANSWERED;
  }
  if (! shared)
  {
    Ival ax = ival_sub(ival(s->x1), a->ccx[j]);
    Ival ay = ival_sub(ival(s->y1), a->ccy[j]);
    Ival bx = ival_sub(ival(s->x2), a->ccx[j]);
    Ival by = ival_sub(ival(s->y2), a->ccy[j]);
    Ival da = ival_sub(ival_dot(ax, ay, ax, ay), a->cr2[j]);
    Ival db = ival_sub(ival_dot(bx, by, bx, by), a->cr2[j]);
    if (da.hi < 0.0 && db.hi < 0.0)
      return ARR_ANSWERED;
    if (da.lo > 0.0 && db.lo > 0.0)
    {
      /* Both ends outside: the segment keeps outside where the centre
       * projects beyond an end, or lies farther from its line than r */
      Ival rx = ival_sub(bx, ax), ry = ival_sub(by, ay);
      Ival ta = ival_dot(ax, ay, rx, ry), tb = ival_dot(bx, by, rx, ry);
      if (ta.lo > 0.0 || tb.hi < 0.0)
        return ARR_ANSWERED;
      Ival cr = ival_cross(ax, ay, rx, ry);
      Ival beyond = ival_sub(ival_mul(cr, cr), ival_mul(a->cr2[j],
        ival_dot(rx, ry, rx, ry)));
      if (beyond.lo > 0.0)
        return ARR_ANSWERED;
    }
    /* The arc is the part of its circle on one side of the line of its
     * chord, its ends on that line: a segment with both ends strictly on
     * the other side meets none of it, decided exactly; a centred arc, the
     * whole circle, has no chord (#arc_chord_side) */
    int want = arc->ext->centred ? 0 : arc_chord_side(arc);
    if (want != 0 && cross_product_sign(arc->ext->sx, arc->ext->sy, arc->ext->ex, arc->ext->ey,
          arc->ext->sx, arc->ext->sy, s->x1, s->y1) == - want &&
        cross_product_sign(arc->ext->sx, arc->ext->sy, arc->ext->ex, arc->ext->ey, arc->ext->sx,
          arc->ext->sy, s->x2, s->y2) == - want)
      return ARR_ANSWERED;
    /* The roots of |A + t R - C|^2 = r^2, t = (-b -+ sqrt(b^2 - qa qc)) / qa
     * with b = (A - C).R, held by intervals that hold the circle: where
     * each lies off the segment, or at a point on the side of the chord
     * the arc does not stand on, none meets the arc */
    Ival rx = ival_sub(bx, ax), ry = ival_sub(by, ay);
    Ival qa = ival_dot(rx, ry, rx, ry), qb = ival_dot(ax, ay, rx, ry);
    Ival disc = ival_sub(ival_mul(qb, qb), ival_mul(qa, da));
    if (disc.hi < 0.0)
      return ARR_ANSWERED;
    if (want != 0 && disc.lo > 0.0 && qa.lo > 0.0)
    {
      Ival sq = ival_sqrt(disc);
      Ival cx = ival_sub(ival(arc->ext->ex), ival(arc->ext->sx));
      Ival cy = ival_sub(ival(arc->ext->ey), ival(arc->ext->sy));
      int k;
      for (k = 0; k < 2; k++)
      {
        Ival t = ival_div(k == 0 ? ival_sub(ival_neg(qb), sq) :
          ival_add(ival_neg(qb), sq), qa);
        if (t.hi < 0.0 || t.lo > 1.0)
          continue;
        Ival px = ival_add(ival(s->x1), ival_mul(t, rx));
        Ival py = ival_add(ival(s->y1), ival_mul(t, ry));
        if (ival_sign(ival_cross(cx, cy, ival_sub(px, ival(arc->ext->sx)),
              ival_sub(py, ival(arc->ext->sy)))) != - want)
          break;
      }
      if (k == 2)
        return ARR_ANSWERED;
    }
  }
  ArcsegMeet m[2];
  int n = arcsegm_meet_exact(s->x1, s->y1, s->x2, s->y2, arc, m);
  if (n < 0)
    return ARR_MEETING;
  for (int k = 0; k < n; k++)
  {
    switch (m[k].kind)
    {
      case ARCSEG_AT_SEGMENT_START:
      case ARCSEG_AT_SEGMENT_END:
      case ARCSEG_AT_ARC_START:
      case ARCSEG_AT_ARC_END:
      {
        /* An end of either, cut on the other edge (#arcsegm_meet_point) */
        double vx, vy;
        arcsegm_meet_point(s->x1, s->y1, s->x2, s->y2, arc, &m[k], &vx,
          &vy);
        arr_cut_vertex(a, (m[k].kind == ARCSEG_AT_SEGMENT_START ||
          m[k].kind == ARCSEG_AT_SEGMENT_END) ? j : i, vx, vy);
        break;
      }
      default:
      {
        /* The position along the segment: the root of |A + t R - C|^2 = r^2
         * the meeting is, the smaller or the larger; the double root, where
         * the centre projects, where the segment touches the circle */
        Ival ax = ival(s->x1), ay = ival(s->y1);
        Ival rx = ival_sub(ival(s->x2), ax), ry = ival_sub(ival(s->y2), ay);
        Ival t = (m[k].sigma == 0) ? ival_div(ival_dot(
            ival_sub(a->ccx[j], ax), ival_sub(a->ccy[j], ay), rx, ry),
            ival_dot(rx, ry, rx, ry)) :
          arr_segarc_position(s, a->ccx[j], a->ccy[j], a->cr2[j],
            m[k].smaller);
        /* The doubles nearest the crossing (#arcsegm_meet_point) */
        double x, y;
        arcsegm_meet_point(s->x1, s->y1, s->x2, s->y2, arc, &m[k], &x, &y);
        /* The tangent of the arc crossed with the direction of the segment
         * has the sign of the root (see #arcsegm_meet_exact): the side the
         * segment enters the circle from. A half circle on a diameter and a
         * centred arc read the quadratic |P - C|^2 - r^2, the other way round
         * when they turn counterclockwise */
        int st = ((arc->ext->diameter || arc->ext->centred) && a->ccw[j]) ?
          - m[k].sigma : m[k].sigma;
        uint32_t node = arr_node_new(a, x, y, false, -1);
        Ival px = ival_add(ax, ival_mul(t, rx)), py = ival_add(ay,
          ival_mul(t, ry));
        ArrMeet am = {MEET_SEGARC, &a->e[i], &a->e[j], m[k].sigma, x, y,
          NULL};
        a->nodes[node].meet = am;
        if (m[k].sigma == 0)
          a->nodes[node].tower = true;
        else
          a->nodes[node].cross = arr_cross_new(a, node, i, j, - st);
        a->nodes[node].bx = px;
        a->nodes[node].by = py;
        arr_cut(a, i, node, t, am);
        arr_cut(a, j, node, arr_arc_position(arc, a->ccx[j], a->ccy[j], px,
          py), am);
        break;
      }
    }
  }
  return ARR_ANSWERED;
}

/* The tangent of an arc at a point of it, in the sense it turns, as
 * intervals */
static void
arr_arc_tangent(const Arr *a, uint32_t j, Ival px, Ival py, Ival *tx,
  Ival *ty)
{
  Ival rx = ival_sub(px, a->ccx[j]), ry = ival_sub(py, a->ccy[j]);
  if (a->ccw[j])
  {
    *tx = ival_neg(ry); *ty = rx;
  }
  else
  {
    *tx = ry; *ty = ival_neg(rx);
  }
  return;
}

/* Return 1 where a point of the circle of an arc lies within the arc, 0
 * where it lies beyond it, 2 where the intervals cannot tell: the side of the
 * chord from its start to its end, against the side the arc stands on. Every
 * point of its circle lies within a centred arc */
static int
arr_on_arc(const Arr *a, uint32_t j, Ival px, Ival py)
{
  const Edge *arc = &a->e[j];
  if (arc->ext->centred)
    return 1;
  Ival cx = ival_sub(ival(arc->ext->ex), ival(arc->ext->sx));
  Ival cy = ival_sub(ival(arc->ext->ey), ival(arc->ext->sy));
  int side = ival_sign(ival_cross(cx, cy, ival_sub(px, ival(arc->ext->sx)),
    ival_sub(py, ival(arc->ext->sy))));
  if (side == 2)
    return 2;
  return side == arc_chord_side(arc) ? 1 : 0;
}

/* Place a node at the exact value of the meeting it records rather than at
 * the middle of the intervals (@p px, @p py), which two circles of nearly one
 * centre leave wide or without a bound (#meet_point_bounds), and narrow the
 * intervals to it; false where neither holds the point */
static bool
arr_node_place(ArrNode *nd, Ival *px, Ival *py)
{
  MeetPoint mp = arr_meet_point(&nd->meet);
  double x, y, box[4];
  if (! meet_point_bounds(&mp, &x, &y, box))
    return isfinite(px->lo) && isfinite(px->hi) && isfinite(py->lo) &&
      isfinite(py->hi);
  nd->x = nd->meet.x = x;
  nd->y = nd->meet.y = y;
  nd->bx = *px = ival_out(box[0], box[1]);
  nd->by = *py = ival_out(box[2], box[3]);
  return true;
}

/* A crossing of two arcs interior to both, or, where @p sigma is 0, a touch,
 * at a point the intervals hold */
static ArrangeStatus
arr_arc_crossing(Arr *a, uint32_t i, uint32_t j, Ival px, Ival py, int sign,
  int sigma)
{
  uint32_t node = arr_node_new(a, 0.5 * (px.lo + px.hi),
    0.5 * (py.lo + py.hi), false, -1);
  if (sigma != 0)
    a->nodes[node].cross = arr_cross_new(a, node, i, j, sign);
  a->nodes[node].bx = px;
  a->nodes[node].by = py;
  ArrMeet m = {MEET_ARCARC, &a->e[i], &a->e[j], sigma, 0.0, 0.0, NULL};
  a->nodes[node].meet = m;
  /* Two centred circles cross at a point of one root, which the questions
   * about the points of segments between tangent points read too; so do any
   * two circles touching, at a point of no root */
  ArrNode *nd = &a->nodes[node];
  nd->tower = sigma == 0 ||
    (a->e[i].ext->centred && a->e[j].ext->centred);
  if (! arr_node_place(nd, &px, &py))
    return ARR_MEETING;
  arr_cut(a, i, node, arr_arc_position(&a->e[i], a->ccx[i], a->ccy[i], px,
    py), m);
  arr_cut(a, j, node, arr_arc_position(&a->e[j], a->ccx[j], a->ccy[j], px,
    py), m);
  return ARR_ANSWERED;
}

/**
 * @brief Node two arcs of distinct circles where the intervals cannot decide
 * how they meet, deciding it exactly (#arcarc_meet_exact)
 * @details The meetings are P = B + sigma f rot(d) on the line of the
 * centres d = C2 - C1; the ends of either arc are noded already, and the
 * exact test reads only points strictly within both. The tangents at P cross
 * with the sign sigma times the senses the arcs turn. The coordinates of a
 * crossing are placed from its exact value, and from the intervals only where
 * #meet_point_bounds does not bound it (#arr_arc_crossing)
 */
static ArrangeStatus
arr_meet_arcs_exact(Arr *a, uint32_t i, uint32_t j)
{
  int meet, within[2][2];
  if (! arcarc_meet_exact(&a->e[i], &a->e[j], &meet, within))
    return ARR_MEETING;
  if (meet < 0)
    return ARR_ANSWERED;
  Ival dx = ival_sub(a->ccx[j], a->ccx[i]), dy = ival_sub(a->ccy[j],
    a->ccy[i]);
  Ival d2 = ival_dot(dx, dy, dx, dy);
  Ival u = ival_div(ival_add(d2, ival_sub(a->cr2[i], a->cr2[j])),
    ival_mul(ival(2.0), d2));
  Ival h2 = ival_sub(a->cr2[i], ival_mul(ival_mul(u, u), d2));
  Ival bx = ival_add(a->ccx[i], ival_mul(u, dx));
  Ival by = ival_add(a->ccy[i], ival_mul(u, dy));
  Ival f = ival_sqrt(ival_div(h2, d2));
  /* Centres the intervals cannot tell apart, as of two join arcs about one
   * vertex: the crossings are placed from the exact terms instead
   * (#arcarc_crossings_ival), and where those leave the range of doubles from
   * their exact value alone (#arr_arc_crossing) */
  bool concentric = ival_sign(d2) != 1;
  const Ival all = {-INFINITY, INFINITY};
  Ival cpx[2] = {all, all}, cpy[2] = {all, all};
  if (concentric && meet != 0 &&
      ! arcarc_crossings_ival(&a->e[i], &a->e[j], cpx, cpy))
    cpx[0] = cpx[1] = cpy[0] = cpy[1] = all;
  int c12 = (a->ccw[i] ? 1 : -1) * (a->ccw[j] ? 1 : -1);
  for (int r = 0; r < 2; r++)
  {
    if (! within[r][0] || ! within[r][1])
      continue;
    /* Circles touching within both arcs touch on the line of the centres,
     * at the one point of both roots */
    if (meet == 0)
      return arr_arc_crossing(a, i, j, bx, by, 0, 0);
    int sigma = (r == 0) ? -1 : 1;
    Ival px, py;
    if (concentric)
    {
      px = cpx[r];
      py = cpy[r];
    }
    else
    {
      px = ival_add(bx, ival_mul(ival(-sigma), ival_mul(f, dy)));
      py = ival_add(by, ival_mul(ival(sigma), ival_mul(f, dx)));
    }
    ArrangeStatus st = arr_arc_crossing(a, i, j, px, py, sigma * c12,
      sigma);
    if (st != ARR_ANSWERED)
      return st;
  }
  return ARR_ANSWERED;
}

/**
 * @brief Node two arcs where they meet
 * @details The meetings of the two circles are read in intervals: the
 * radical line of the two crosses the line of the centres at a point at a
 * known fraction of their distance, and the meetings stand either side of it.
 * A meeting at an end of either arc that lies exactly on the other is that
 * end; any other is a crossing where the intervals place it within both arcs
 * and their order around it, and the arrangement is left unanswered where
 * they cannot.
 */
static ArrangeStatus
arr_meet_arcs(Arr *a, uint32_t i, uint32_t j)
{
  const Edge *p = &a->e[i], *q = &a->e[j];
  /* The ends of either lying on the other: exact, as input vertices on the
   * circle and the side of the chord */
  double ends[4][2] = {{p->x1, p->y1}, {p->x2, p->y2}, {q->x1, q->y1},
    {q->x2, q->y2}};
  int nverts = 0;
  bool inner = false;
  double verts[4][2];
  for (int k = 0; k < 4; k++)
  {
    const Edge *other = (k < 2) ? q : p;
    uint32_t oid = (k < 2) ? j : i;
    double x = ends[k][0], y = ends[k][1];
    /* A centred arc has no end on its circle */
    if (((k < 2) ? p : q)->ext->centred || ! point_on_arc_circle(other, x, y))
      continue;
    bool on = arr_same(x, y, other->x1, other->y1) ||
      arr_same(x, y, other->x2, other->y2);
    if (! on)
    {
      /* Every point of its circle lies within a centred arc */
      on = other->ext->centred || point_on_arc_vertex(x, y, other);
      inner = inner || on;
    }
    if (! on)
      continue;
    bool seen = false;
    for (int v = 0; v < nverts; v++)
      seen = seen || arr_same(verts[v][0], verts[v][1], x, y);
    if (seen)
      continue;
    verts[nverts][0] = x; verts[nverts][1] = y; nverts++;
    arr_cut_vertex(a, oid, x, y);
  }
  /* Two arcs of one circle, decided exactly from their input points, meet
   * only at the ends they share, unless an end of either lies within the
   * other and they run along each other, as a centred arc, its whole
   * circle, runs along every other arc of it */
  if (arc_same_circle(p, q))
    /* The boundaries of two operands are cut at the ends of either, and the
     * pieces running along each other read as one (#arr_pieces_coincide) */
    return (! a->coincide && (inner || p->ext->centred || q->ext->centred)) ?
      ARR_OVERLAP : ARR_ANSWERED;
  /* The meetings of the two circles */
  Ival dx = ival_sub(a->ccx[j], a->ccx[i]), dy = ival_sub(a->ccy[j],
    a->ccy[i]);
  Ival d2 = ival_dot(dx, dy, dx, dy);
  if (ival_sign(d2) != 1)
  {
    /* Centres the intervals cannot tell apart: two circles whose radii
     * differ by more than the distance of their centres do not meet */
    Ival dr = ival_sub(ival_sqrt(a->cr2[i]), ival_sqrt(a->cr2[j]));
    Ival dr2 = ival_mul(dr, dr);
    if (nverts == 0 && dr2.lo > d2.hi)
      return ARR_ANSWERED;
    return arr_meet_arcs_exact(a, i, j);
  }
  Ival u = ival_div(ival_add(d2, ival_sub(a->cr2[i], a->cr2[j])),
    ival_mul(ival(2.0), d2));
  Ival h2 = ival_sub(a->cr2[i], ival_mul(ival_mul(u, u), d2));
  int sh = ival_sign(h2);
  if (sh == -1)
    return nverts == 0 ? ARR_ANSWERED : ARR_MEETING;
  if (sh != 1)
  {
    /* Two circles through an end the two arcs share, built to touch there:
     * they meet again at its reflection across the line of their centres,
     * placed exactly (#arcarc_shared_point_signs) */
    if (nverts != 1)
      return arr_meet_arcs_exact(a, i, j);
    double jx = verts[0][0], jy = verts[0][1];
    bool endp = arr_same(jx, jy, p->x1, p->y1) || arr_same(jx, jy, p->x2,
      p->y2);
    bool endq = arr_same(jx, jy, q->x1, q->y1) || arr_same(jx, jy, q->x2,
      q->y2);
    /* The signs below read the chords of both, and a centred arc has none */
    if (! endp || ! endq || p->ext->centred || q->ext->centred)
      return arr_meet_arcs_exact(a, i, j);
    int s1, sp, sq;
    if (! arcarc_shared_point_signs(p, q, jx, jy, &s1, &sp, &sq))
      return ARR_MEETING;
    if (s1 == 0)
      return ARR_ANSWERED;
    int wantp = arc_chord_side(p), wantq = arc_chord_side(q);
    if (- s1 * sp != wantp || - s1 * sq != wantq)
      return ARR_ANSWERED;
    /* Q = J - 2 (d x (J - C1)) / |d|^2 rot(d), rot(d) = (-dy, dx) */
    Ival k = ival_div(ival_mul(ival(2.0), ival_cross(dx, dy,
      ival_sub(ival(jx), a->ccx[i]), ival_sub(ival(jy), a->ccy[i]))), d2);
    Ival qx = ival_add(ival(jx), ival_mul(k, dy));
    Ival qy = ival_sub(ival(jy), ival_mul(k, dx));
    int c1 = a->ccw[i] ? 1 : -1, c2 = a->ccw[j] ? 1 : -1;
    uint32_t node = arr_node_new(a, 0.5 * (qx.lo + qx.hi),
      0.5 * (qy.lo + qy.hi), false, -1);
    a->nodes[node].cross = arr_cross_new(a, node, i, j, - s1 * c1 * c2);
    a->nodes[node].bx = qx;
    a->nodes[node].by = qy;
    /* Merged with another crossing it is placed in the tower of the two
     * circles (#arr_node_merge), of which it is the root across from J: d x
     * (J - C1) has the sign s1, that of the reflection the other one */
    a->nodes[node].meet = (ArrMeet) {MEET_ARCARC, &a->e[i], &a->e[j], - s1,
      0.0, 0.0, NULL};
    if (! arr_node_place(&a->nodes[node], &qx, &qy))
      return ARR_MEETING;
    ArrMeet m = {MEET_ARCARC_REFLECT, &a->e[i], &a->e[j], 0, jx, jy, NULL};
    arr_cut(a, i, node, arr_arc_position(p, a->ccx[i], a->ccy[i], qx, qy), m);
    arr_cut(a, j, node, arr_arc_position(q, a->ccx[j], a->ccy[j], qx, qy), m);
    return ARR_ANSWERED;
  }
  Ival bx = ival_add(a->ccx[i], ival_mul(u, dx));
  Ival by = ival_add(a->ccy[i], ival_mul(u, dy));
  Ival f = ival_sqrt(ival_div(h2, d2));
  /* The crossings, gathered first: one the intervals cannot decide hands the
   * pair to the exact test, which decides both */
  Ival cpx[2], cpy[2];
  int csign[2], csigma[2], nc = 0;
  int nheld = 0;
  for (int side = -1; side <= 1; side += 2)
  {
    /* B + side f (-dy, dx) */
    Ival px = ival_add(bx, ival_mul(ival(-side), ival_mul(f, dy)));
    Ival py = ival_add(by, ival_mul(ival(side), ival_mul(f, dx)));
    /* A meeting holding an end that lies on both is that end */
    int holds = 0;
    for (int v = 0; v < nverts; v++)
      if (px.lo <= verts[v][0] && verts[v][0] <= px.hi &&
          py.lo <= verts[v][1] && verts[v][1] <= py.hi)
        holds++;
    if (holds > 1)
      return arr_meet_arcs_exact(a, i, j);
    /* One end is one of the two meetings, so where the intervals of both hold
     * it, which of the two it is and where the other lies are told exactly */
    if (holds == 1 && nverts == 1 && nheld++ == 1)
      return arr_meet_arcs_exact(a, i, j);
    if (holds == 1)
      continue;
    int on1 = arr_on_arc(a, i, px, py), on2 = arr_on_arc(a, j, px, py);
    if (on1 == 2 || on2 == 2)
      return arr_meet_arcs_exact(a, i, j);
    if (! on1 || ! on2)
      continue;
    Ival t1x, t1y, t2x, t2y;
    arr_arc_tangent(a, i, px, py, &t1x, &t1y);
    arr_arc_tangent(a, j, px, py, &t2x, &t2y);
    int sign = ival_sign(ival_cross(t1x, t1y, t2x, t2y));
    if (sign == 2 || sign == 0)
      return arr_meet_arcs_exact(a, i, j);
    cpx[nc] = px; cpy[nc] = py; csign[nc] = sign; csigma[nc] = side; nc++;
  }
  for (int c = 0; c < nc; c++)
  {
    ArrangeStatus st = arr_arc_crossing(a, i, j, cpx[c], cpy[c], csign[c],
      csigma[c]);
    if (st != ARR_ANSWERED)
      return st;
  }
  return ARR_ANSWERED;
}

/**
 * @brief Node a segment between tangent points and another such segment or
 * a centred arc where they meet, decided exactly (#towerseg_meet)
 * @details A meeting at an end of a segment is the node of its tangent
 * point; any other is a node of its own, a crossing ordered around by the
 * sign of the cross product of the two directions there. Any other edge
 * meeting such a segment is not answered
 */
static ArrangeStatus
arr_meet_tower(Arr *a, uint32_t i, uint32_t j)
{
  uint32_t s = a->e[i].ext->from ? i : j, o = a->e[i].ext->from ? j : i;
  const Edge *p = &a->e[s], *q = &a->e[o];
  if (! q->ext->from && ! q->ext->centred)
    return ARR_MEETING;
  TowerMeet m[2];
  int n = towerseg_meet(p, q, m);
  if (n == -1)
    return ARR_OVERLAP;
  if (n < 0)
    return ARR_MEETING;
  for (int k = 0; k < n; k++)
  {
    /* A touching interior to the segment is not answered here */
    if (m[k].m.kind == MEET_LINECIRCLE && m[k].sign == 0)
      return ARR_MEETING;
    ArrMeet am = {m[k].m.kind, m[k].m.p, m[k].m.q, m[k].m.sigma, 0.0, 0.0,
      m[k].m.tp};
    uint32_t node;
    if (am.kind == MEET_TANGENT)
      node = arr_tangent_node(a, am.tp);
    else
    {
      node = arr_tower_node(a, &am);
      if (node != UINT32_MAX)
        a->nodes[node].cross = arr_cross_new(a, node, s, o, m[k].sign);
    }
    if (node == UINT32_MAX)
      return ARR_MEETING;
    am = a->nodes[node].meet;
    /* Each edge is cut where the meeting is interior to it, which it is
     * everywhere on a whole circle */
    if (m[k].end_p < 0)
      arr_cut(a, s, node, arr_tower_position(a, s, node), am);
    if (q->ext->centred || m[k].end_q < 0)
      arr_cut(a, o, node, arr_tower_position(a, o, node), am);
  }
  return ARR_ANSWERED;
}

/* The input edge a meeting found between edges i and j of an arrangement of
 * stretches refers to: the edge of the stretch, which outlives the
 * arrangement, for either of the two */
static inline const Edge *
arr_meet_ref(const Arr *a, const Edge *e, uint32_t i, uint32_t j)
{
  return (e == &a->e[i]) ? a->sup[i] : ((e == &a->e[j]) ? a->sup[j] : e);
}

/* The root of the meeting of the edge of stretch s with a circle, sigma = 1
 * the farther along the edge, as a meeting referring to its input segment
 * reads it, along that segment (#arr_meet_ref, #towerseg_meet): the edge of a
 * stretch walking its segment backwards runs from its end (#arr_stretch_edge),
 * so the root farther along the edge is the nearer along the segment */
static inline int
arr_support_sigma(const Arr *a, uint32_t s, int sigma)
{
  return (a->erev && a->erev[s]) ? - sigma : sigma;
}

/* Whether a tangent point lies on the circle of a centred arc as the point
 * where its tangent touches that circle, the circle it was built on. The
 * offset of an input arc is not told here: its radius holds the distance,
 * not the radius of its circle (#EdgeExt, member offset) */
static inline bool
arr_tangent_on(const TangentPoint *tp, const Edge *c)
{
  /* A corner of a mitre join lies on no circle of the distance */
  if (tp->along || tp->mitre || c->ext->offset)
    return false;
  /* The end of the offset of an input arc lies on the circle of the
   * distance about that end of the arc (#TangentPoint, member arc) */
  if (tp->arc)
  {
    /* The centre of an arc lies on no circle of the distance */
    if (tp->k == 2)
      return false;
    const double *a = tp->k ? tp->arc->e : tp->arc->s;
    return tp->r1 == c->ext->radius && a[0] == c->ext->cx && a[1] == c->ext->cy;
  }
  return tp->k ? (tp->c2x == c->ext->cx && tp->c2y == c->ext->cy && tp->r2 == c->ext->radius) :
    (tp->c1x == c->ext->cx && tp->c1y == c->ext->cy && tp->r1 == c->ext->radius);
}

/**
 * @brief Return the meetings of segment s between tangent points with edge
 * o where the tangent points that build them tell them without arithmetic,
 * false where they do not
 * @details As #towerseg_meet answers them: a segment ending at a point where
 * its tangent touches the circle of @p o meets that circle there alone, a
 * touching, and a chord of the circle at both ends; two segments sharing an
 * end, not along one line, meet there alone
 */
static bool
arr_support_meets_known(const Arr *a, uint32_t s, uint32_t o, ArrMeet m[2],
  int sign[2], int *n)
{
  const Edge *p = &a->e[s], *q = &a->e[o];
  const TangentPoint *ends[2] = {p->ext->from, p->ext->to};
  *n = 0;
  if (q->ext->centred)
  {
    const bool on[2] = {arr_tangent_on(ends[0], q),
      arr_tangent_on(ends[1], q)};
    if (! on[0] && ! on[1])
      return false;
    for (int k = 0; k < 2; k++)
      if (on[k])
      {
        m[*n] = (ArrMeet) {MEET_TANGENT, NULL, NULL, 0, 0.0, 0.0, ends[k]};
        sign[(*n)++] = 0;
      }
    return true;
  }
  /* The segments of one hull are told apart by their ends: a tangent and
   * a chord meet at one end, two tangents of a hull at none */
  for (int k = 0; k < 2; k++)
    if (ends[k] == q->ext->from || ends[k] == q->ext->to)
    {
      if (ends[1 - k] == q->ext->from || ends[1 - k] == q->ext->to)
        return false;
      m[0] = (ArrMeet) {MEET_TANGENT, NULL, NULL, 0, 0.0, 0.0, ends[k]};
      sign[0] = 0;
      *n = 1;
      return true;
    }
  return false;
}

/* Whether a segment between tangent points is the offset of one segment of
 * the input by a distance to one side, the segment from @p u to @p v */
static bool
arr_offset_of(const Edge *e, POINT2D *u, POINT2D *v, int *side, double *r)
{
  const TangentPoint *f = e->ext->from, *t = e->ext->to;
  if (! f || e->ext->centred || f->along || t->along || f->k != 0 || t->k != 1 ||
      f->r1 != f->r2 ||
      t->r1 != f->r1 || t->r2 != f->r1 || t->side != f->side ||
      t->c1x != f->c1x || t->c1y != f->c1y || t->c2x != f->c2x ||
      t->c2y != f->c2y)
    return false;
  *u = (POINT2D) {f->c1x, f->c1y};
  *v = (POINT2D) {f->c2x, f->c2y};
  *side = f->side;
  *r = f->r1;
  return true;
}

/**
 * @brief Return how the offsets of two consecutive segments of the input
 * meet, where the turn at their common vertex and intervals tell it
 * @details The offsets to one side by one distance r of a segment arriving
 * at a vertex along d1 and of one leaving it along d2, turning by the angle
 * t, lie on lines meeting at the vertex plus r (n1 + n2) / (1 + n1 . n2),
 * which stands r tan(t/2) back along each from the points where they touch
 * the circle about the vertex. Where the turn is towards the side of the
 * offsets, that point lies within both exactly where r |d1 x d2| is less than
 * |d| (|d1| |d2| + d1 . d2) for each of them, and the two cross there; where
 * it is away from that side it lies past the end of the first and before the
 * start of the second, and the two do not meet. The turn is decided exactly
 * (#cross_product_sign), the two comparisons in intervals. An offset that
 * reaches the corner of a mitre join is longer than its segment, so a point
 * past that end of it is not told here: past the other end of either segment,
 * and past the common vertex where both reach a corner there, each of its own
 * turn, as where two rings share the vertex
 * @param[in] p,q Two segments between tangent points
 * @param[out] sign Where they cross, the sign of the cross product of the
 * direction of @p p with that of @p q
 * @return 1 where they cross strictly within both, 0 where they do not
 * meet, -2 where the two are no such offsets or the intervals do not tell
 */
static int
arr_offsets_cross(const Edge *p, const Edge *q, int *sign)
{
  POINT2D sa, sb, oa, ob;
  int sside, oside;
  double sr, orad;
  if (! arr_offset_of(p, &sa, &sb, &sside, &sr) ||
      ! arr_offset_of(q, &oa, &ob, &oside, &orad) || sside != oside ||
      sr != orad)
    return -2;
  bool sfirst = (sb.x == oa.x && sb.y == oa.y);
  bool ofirst = (ob.x == sa.x && ob.y == sa.y);
  if (sfirst == ofirst)
    return -2;
  /* The segment from u arriving at v, then the one leaving v for w */
  const POINT2D *u = sfirst ? &sa : &oa, *v = sfirst ? &sb : &ob,
    *w = sfirst ? &ob : &sb;
  int turn = cross_product_sign(u->x, u->y, v->x, v->y, v->x, v->y, w->x,
    w->y);
  if (turn == 0)
    return -2;
  /* Past the vertex, the point may be on two offsets that each reach the
   * corner of a mitre join there, of two turns of the input */
  const ExactMitre *m1 = (sfirst ? p : q)->ext->to->mitre;
  const ExactMitre *m2 = (sfirst ? q : p)->ext->from->mitre;
  if (turn != sside && m1 && m2 && m1 != m2)
    return -2;
  if (turn != sside)
    return 0;
  IvalTurn t;
  ival_turn(u->x, u->y, v->x, v->y, w->x, w->y, turn, &t);
  Ival rc = ival_mul(ival(sr), t.c);
  int in1 = ival_sign(ival_sub(ival_mul(t.l1, t.den), rc));
  int in2 = ival_sign(ival_sub(ival_mul(t.l2, t.den), rc));
  /* Past the far end of a segment, the point may be on an offset that reaches
   * the corner of a mitre join there (#ExactMitre), which #towerseg_meet tells
   * by the ends of the two */
  if ((in1 == -1 && (sfirst ? p : q)->ext->from->mitre) ||
      (in2 == -1 && (sfirst ? q : p)->ext->to->mitre))
    return -2;
  if (in1 == -1 || in2 == -1)
    return 0;
  if (in1 != 1 || in2 != 1)
    return -2;
  /* d1 x d2 where p arrives */
  *sign = sfirst ? turn : - turn;
  return 1;
}

/* The meetings of the edges of stretches s and o where they are the offsets
 * of two consecutive segments of the input (#arr_offsets_cross), as
 * #towerseg_meet returns them, -2 where they are not told so */
static int
arr_offsets_meet(const Arr *a, uint32_t s, uint32_t o, TowerMeet tm[2])
{
  int sign;
  int c = arr_offsets_cross(&a->e[s], &a->e[o], &sign);
  if (c != 1)
    return c;
  towerseg_crossing_meet(&tm[0], &a->e[s], &a->e[o], sign);
  return 1;
}

/* Whether two edges are the offsets to the right, at one distance @p r, of a
 * segment from U to V and of one from V to W where the boundary turns right
 * at V, the turn decided exactly (#cross_product_sign), each offset read as
 * #arr_offset_of reads it */
static bool
arr_right_turn_of(const Edge *p, const Edge *q, POINT2D *u, POINT2D *v,
  POINT2D *w, double *r)
{
  POINT2D v2;
  int ps, qs;
  double qr;
  if (! arr_offset_of(p, u, v, &ps, r) ||
      ! arr_offset_of(q, &v2, w, &qs, &qr) || ps != -1 || qs != -1 ||
      *r != qr || v->x != v2.x || v->y != v2.y)
    return false;
  return cross_product_sign(u->x, u->y, v->x, v->y, v->x, v->y, w->x,
    w->y) == -1;
}

/**
 * @brief Whether the offsets to the right of a segment arriving at a vertex
 * and of the one leaving it, where the boundary turns right, may end where
 * they cross, the clockwise arc about the vertex between them dropped
 * @details The two cross at X, r tan(t/2) back along each from the points
 * where they touch the circle about the vertex (#arr_offsets_cross), and
 * with that arc they close a loop X, end of the first, arc, start of the
 * second, winding once counterclockwise. Dropping it lowers the winding
 * number by one within the loop and nowhere else. A point y of the loop lies
 * within the distance of both segments at points strictly between their ends
 * and farther than it from the vertex, and every point of the loop stands
 * at most 2 r tan(t/2) back along each segment from the vertex. Where each
 * segment is longer than 2 r (1 + 2 tan(t/2)), the other end of each lies
 * farther than the distance from y, so the disc about y holds a chord of
 * each segment ending on its circle; the polygon reaches from one chord to
 * the other within the disc only across one of them, which it cannot, so
 * its part within the disc has two components at least, each hole wholly
 * within the disc having been dropped (#buffer_join_offsets): the winding
 * number there is two at least, as #arrange_wound_tangent_surfaces reads
 * it, and stays one at least. The factor 2 keeps the loops of the two ends
 * of a segment apart. The turn is decided exactly, the lengths in intervals
 */
static bool
arr_offsets_trim(const Edge *p, const Edge *q)
{
  /* The two offsets of a right turn (#arr_right_turn_of), as
   * #arr_bevel_trim reads them */
  POINT2D u, v, w;
  double pr;
  if (! arr_right_turn_of(p, q, &u, &v, &w, &pr))
    return false;
  /* First in doubles. Each difference is off by half a unit of the machine
   * epsilon d of its size, each length by 1.5 d, d1 . d2 and the cross
   * product by 2 d l1 l2, so L den - need is off by less than
   * 12 d L^2 l + 31 d r l1 l2 for L either length and l the other; twice
   * that and more tells the sign, and the intervals decide what it leaves */
  {
    double e1x = v.x - u.x, e1y = v.y - u.y, e2x = w.x - v.x, e2y = w.y - v.y;
    double m1 = sqrt(e1x * e1x + e1y * e1y), m2 = sqrt(e2x * e2x + e2y * e2y);
    if (m1 > 0x1p-300 && m1 < 0x1p300 && m2 > 0x1p-300 && m2 < 0x1p300 &&
        pr > 0x1p-300 && pr < 0x1p300)
    {
      double dn = m1 * m2 + (e1x * e2x + e1y * e2y);
      double b1 = 64.0 * DBL_EPSILON * m1 * m2 * (m1 + pr);
      double b2 = 64.0 * DBL_EPSILON * m1 * m2 * (m2 + pr);
      if (dn > 16.0 * DBL_EPSILON * m1 * m2)
      {
        double cr = - (e1x * e2y - e1y * e2x);
        double nd = 2.0 * pr * (dn + 2.0 * cr);
        double t1 = m1 * dn - nd, t2 = m2 * dn - nd;
        if (t1 > b1 && t2 > b2)
          return true;
        if (t1 < - b1 || t2 < - b2)
          return false;
      }
    }
  }
  IvalTurn t;
  ival_turn(u.x, u.y, v.x, v.y, w.x, w.y, -1, &t);
  if (ival_sign(t.den) != 1)
    return false;
  /* L den > 2 r (den + 2 |d1 x d2|) for each */
  Ival need = ival_mul(ival(2.0 * pr), ival_add(t.den, ival_add(t.c, t.c)));
  return ival_sign(ival_sub(ival_mul(t.l1, t.den), need)) == 1 &&
    ival_sign(ival_sub(ival_mul(t.l2, t.den), need)) == 1;
}

/**
 * @brief Whether the offsets to the right of a segment arriving at a vertex
 * and of the one leaving it, where the boundary turns right by at most a
 * quarter turn, may end where they cross, the bevel join between them,
 * from the end of the first to the vertex and on to the start of the
 * second, dropped
 * @details With that join they close a loop X, end of the first, vertex,
 * start of the second, winding once counterclockwise, and dropping it lowers
 * the winding number by one within the loop and nowhere else. The loop is
 * the convex quadrilateral of those four points. Where the turn t is at most
 * a quarter turn, the start of the second offset stands r cos(t) to the
 * right of the first segment and r sin(t) back from its end, and the end of
 * the first likewise of the second; where each segment is longer than
 * r sin(t), which is at least r tan(t/2), X lies on both offsets and the
 * start of the second within the extent of the first, and likewise. All four
 * points then lie in the rectangle each segment sweeps to its right by the
 * distance, and so does the loop, which those two rectangles hold twice: the
 * winding number there is two at least (#buffer_join_ring_offsets) and stays
 * one at least. The factor 2 keeps the crossings of the two ends of a segment
 * apart, each standing at most half its length back from its end. Both
 * conditions are read on the input doubles in intervals, as
 * L^2 |d| > 2 r |d1 x d2| for L the length of each segment and |d| that of
 * the other, an undecided one keeping the join
 */
static bool
arr_bevel_trim(const Edge *p, const Edge *q)
{
  /* The two offsets of a right turn and their intervals
   * (#arr_right_turn_of, #ival_turn), as #arr_offsets_trim reads them */
  POINT2D u, v, w;
  double pr;
  if (! arr_right_turn_of(p, q, &u, &v, &w, &pr))
    return false;
  /* First in doubles. Each difference is off by half a unit of the machine
   * epsilon d of its size, each squared length by 2.5 d, each length by
   * 1.5 d, d1 . d2 and the cross product by 2 d l1 l2, so L^2 |d| - need is
   * off by less than 5 d L^2 l + 6 d r l1 l2 for L either length and l the
   * other; far more than that tells the sign, and the intervals decide what
   * it leaves */
  {
    double e1x = v.x - u.x, e1y = v.y - u.y, e2x = w.x - v.x, e2y = w.y - v.y;
    double s1 = e1x * e1x + e1y * e1y, s2 = e2x * e2x + e2y * e2y;
    double m1 = sqrt(s1), m2 = sqrt(s2);
    if (m1 > 0x1p-300 && m1 < 0x1p300 && m2 > 0x1p-300 && m2 < 0x1p300 &&
        pr > 0x1p-300 && pr < 0x1p300)
    {
      double mm = m1 * m2;
      double dt = e1x * e2x + e1y * e2y;
      if (dt < - 16.0 * DBL_EPSILON * mm)
        return false;
      double rc = - 2.0 * pr * (e1x * e2y - e1y * e2x);
      double t1 = s1 * m2 - rc, t2 = s2 * m1 - rc;
      double b1 = 32.0 * DBL_EPSILON * (s1 * m2 + pr * mm);
      double b2 = 32.0 * DBL_EPSILON * (s2 * m1 + pr * mm);
      if (t1 < - b1 || t2 < - b2)
        return false;
      if (dt > 16.0 * DBL_EPSILON * mm && t1 > b1 && t2 > b2)
        return true;
    }
  }
  IvalTurn t;
  ival_turn(u.x, u.y, v.x, v.y, w.x, w.y, -1, &t);
  /* A turn of exactly a quarter, as the steps of a track recorded on a grid
   * make, is told by the sign of d1 . d2 read exactly */
  if (ival_sign(t.dot) != 1)
  {
    const double pu[2] = {u.x, u.y}, pv[2] = {v.x, v.y}, pw[2] = {w.x, w.y};
    if (point_segment_dot_sign_inputs(pv, pu, pv, pw, 2) < 0)
      return false;
  }
  /* L^2 |d| > 2 r |d1 x d2| for each */
  Ival rc = ival_mul(ival(2.0 * pr), t.c);
  return ival_sign(ival_sub(ival_mul(t.q1, t.l2), rc)) == 1 &&
    ival_sign(ival_sub(ival_mul(t.q2, t.l1), rc)) == 1;
}

/**
 * @brief Return the meetings of the whole circles and segments between
 * tangent points two stretches lie on, decided exactly, with the sign of the
 * cross product of the directions of the two at each, 0 for a touching
 * @details As #arr_meet_tower and #arr_meet_arcs_exact find them for the
 * edges themselves; the meetings refer to the input edges
 * @return #ARR_OVERLAP where the two run along each other, #ARR_MEETING
 * where a meeting is not told
 */
static ArrangeStatus
arr_support_meets(const Arr *a, uint32_t i, uint32_t j, ArrMeet m[2],
  int sign[2], int *n)
{
  const Edge *p = &a->e[i], *q = &a->e[j];
  *n = 0;
  if (p->ext->centred && q->ext->centred)
  {
    bool off = p->ext->offset || q->ext->offset;
    if (! off && arc_same_circle(p, q))
      return ARR_OVERLAP;
    /* Circles the intervals keep apart, or one within the other; the
     * radius of an offset is held by its interval (#arr_circle) */
    Ival dx = ival_sub(a->ccx[j], a->ccx[i]);
    Ival dy = ival_sub(a->ccy[j], a->ccy[i]);
    Ival d2 = ival_dot(dx, dy, dx, dy);
    Ival rp = p->ext->offset ? ival_sqrt(a->cr2[i]) : ival(p->ext->radius);
    Ival rq = q->ext->offset ? ival_sqrt(a->cr2[j]) : ival(q->ext->radius);
    Ival rs = ival_add(rp, rq);
    Ival rd = ival_sub(rp, rq);
    if (ival_sign(ival_sub(d2, ival_mul(rs, rs))) == 1 ||
        ival_sign(ival_sub(ival_mul(rd, rd), d2)) == 1)
      return ARR_ANSWERED;
    /* An offset is met in its tower (#tower_circles_meet) */
    int meet, within[2][2];
    if (off)
    {
      meet = tower_circles_meet(p, q);
      if (meet == 3)
        return ARR_OVERLAP;
      if (meet == 2)
        return ARR_MEETING;
    }
    else if (! arcarc_meet_exact(p, q, &meet, within))
      return ARR_MEETING;
    if (meet < 0)
      return ARR_ANSWERED;
    if (meet == 0)
    {
      /* Two circles touch at one point, which is the end the two stretches
       * share where they share one */
      if (arr_stretches_join(a, i, j))
        return ARR_ANSWERED;
      m[0] = (ArrMeet) {MEET_ARCARC, a->sup[i], a->sup[j], 0, 0.0, 0.0,
        NULL};
      sign[0] = 0;
      *n = 1;
      return ARR_ANSWERED;
    }
    int c12 = (a->ccw[i] ? 1 : -1) * (a->ccw[j] ? 1 : -1);
    for (int r = 0; r < 2; r++)
    {
      int sigma = (r == 0) ? -1 : 1;
      m[r] = (ArrMeet) {MEET_ARCARC, a->sup[i], a->sup[j], sigma, 0.0, 0.0,
        NULL};
      sign[r] = sigma * c12;
    }
    *n = 2;
    return ARR_ANSWERED;
  }
  /* A segment first, one between tangent points before one of the input */
  bool swap = p->ext->centred || (! p->ext->from && q->ext->from);
  uint32_t s = swap ? j : i, o = swap ? i : j;
  if (a->e[s].ext->from && arr_support_meets_known(a, s, o, m, sign, n))
    return ARR_ANSWERED;
  TowerMeet tm[2];
  int c = arr_offsets_meet(a, s, o, tm);
  if (c == -2)
    c = towerseg_meet(&a->e[s], &a->e[o], tm);
  if (c == -1)
    return ARR_OVERLAP;
  if (c < 0)
    return ARR_MEETING;
  for (int k = 0; k < c; k++)
  {
    /* A vertex, the end of a segment of the input, is its coordinates; the
     * root of a meeting with a circle is read along the input segment */
    int sigma = (tm[k].m.kind == MEET_LINECIRCLE) ?
      arr_support_sigma(a, s, tm[k].m.sigma) : tm[k].m.sigma;
    m[k] = (ArrMeet) {tm[k].m.kind, arr_meet_ref(a, tm[k].m.p, i, j),
      arr_meet_ref(a, tm[k].m.q, i, j), sigma, tm[k].m.x,
      tm[k].m.y, tm[k].m.tp};
    sign[k] = swap ? - tm[k].sign : tm[k].sign;
  }
  *n = c;
  return ARR_ANSWERED;
}

static inline Ival arr_box_position(const Arr *a, uint32_t i, Ival bx,
  Ival by);

/* The cross product (B - A) x (P - A) of points the intervals hold
 * (#ival_orient) */
static inline Ival
arr_orient_ival_val(const ArrNode *na, const ArrNode *nb, const ArrNode *np)
{
  return ival_orient(na->bx, na->by, nb->bx, nb->by, np->bx, np->by);
}

/* The sign of the cross product (B - A) x (P - A) of points the intervals
 * hold, 2 where they cannot tell (#arr_orient_ival_val) */
static inline int
arr_orient_ival(const ArrNode *na, const ArrNode *nb, const ArrNode *np)
{
  return ival_sign(arr_orient_ival_val(na, nb, np));
}

/* Whether two signs of #arr_orient_ival put both points strictly on one side
 * of the line */
static inline bool
arr_orient_one_side(int s1, int s2)
{
  return s1 != 2 && s1 != 0 && s1 == s2;
}

/* The point a node is, as the middles of the intervals holding it and how far
 * off them it may lie (#sum_point_orient_filter) */
static inline void
arr_node_sum_point(const ArrNode *nd, SumPoint *p)
{
  p->x = 0.5 * (nd->bx.lo + nd->bx.hi); p->y = 0.5 * (nd->by.lo + nd->by.hi);
  p->ex = ival_fmax(nd->bx.hi - p->x, p->x - nd->bx.lo);
  p->ey = ival_fmax(nd->by.hi - p->y, p->y - nd->by.lo);
  return;
}

/* Whether the circle of the stretch of a circle c misses the stretch of a
 * segment s, the intervals holding its ends showing it within the disc or
 * clear of it */
static bool
arr_segment_misses_circle(const Arr *a, uint32_t s, uint32_t c)
{
  const ArrNode *na = &a->nodes[a->start[s]], *nb = &a->nodes[a->end[s]];
  Ival cx = a->ccx[c], cy = a->ccy[c], r2 = a->cr2[c];
  Ival ax = ival_sub(na->bx, cx), ay = ival_sub(na->by, cy);
  Ival bx = ival_sub(nb->bx, cx), by = ival_sub(nb->by, cy);
  int sa = ival_sign(ival_sub(ival_dot(ax, ay, ax, ay), r2));
  int sb = ival_sign(ival_sub(ival_dot(bx, by, bx, by), r2));
  /* Both ends within the disc: the segment lies within it */
  if (sa == -1 && sb == -1)
    return true;
  if (sa != 1 || sb != 1)
    return false;
  /* Both ends outside: clear of the disc where its line is, or where the
   * point of the segment nearest the centre is an end */
  Ival ux = ival_sub(bx, ax), uy = ival_sub(by, ay);
  Ival cr = ival_cross(ux, uy, ival_neg(ax), ival_neg(ay));
  if (ival_sign(ival_sub(ival_mul(cr, cr),
      ival_mul(r2, ival_dot(ux, uy, ux, uy)))) == 1)
    return true;
  return ival_sign(ival_dot(ival_neg(ax), ival_neg(ay), ux, uy)) == -1 ||
    ival_sign(ival_dot(ival_neg(bx), ival_neg(by), ux, uy)) == 1;
}

/* Whether every point where the line of the stretch of a segment s meets
 * the circle of the stretch of a circle c lies, as the intervals place it,
 * off the one stretch or the other: the roots of |A + t (B - A) - C|^2 = r^2
 * for the ends A and B of s, off s outside [0, 1], off c outside the
 * positions of its ends (#arr_crossing_off) */
static bool
arr_segment_circle_off(const Arr *a, uint32_t s, uint32_t c)
{
  const ArrNode *na = &a->nodes[a->start[s]], *nb = &a->nodes[a->end[s]];
  Ival ux = ival_sub(na->bx, a->ccx[c]), uy = ival_sub(na->by, a->ccy[c]);
  Ival vx = ival_sub(nb->bx, na->bx), vy = ival_sub(nb->by, na->by);
  Ival qa = ival_dot(vx, vy, vx, vy);
  Ival qb = ival_dot(vx, vy, ux, uy);
  Ival qc = ival_sub(ival_dot(ux, uy, ux, uy), a->cr2[c]);
  /* t = (-qb +- sqrt(qb^2 - qa qc)) / qa */
  Ival disc = ival_sub(ival_mul(qb, qb), ival_mul(qa, qc));
  if (ival_sign(qa) != 1 || ival_sign(disc) != 1)
    return false;
  Ival sq = ival_sqrt(disc);
  for (int r = -1; r <= 1; r += 2)
  {
    Ival t = ival_div(ival_add(ival_neg(qb), r < 0 ? ival_neg(sq) : sq), qa);
    if (! isfinite(t.lo) || ! isfinite(t.hi))
      return false;
    if (t.hi < 0.0 || t.lo > 1.0)
      continue;
    Ival px = ival_add(na->bx, ival_mul(t, vx));
    Ival py = ival_add(na->by, ival_mul(t, vy));
    Ival pc = arr_box_position(a, c, px, py);
    /* A point read where the circle starts may stand just before its end
     * (#arr_circle_start_side) */
    if (! (pc.lo <= 0.0) &&
        (pc.hi < a->tfrom[c].lo || pc.lo > a->tto[c].hi))
      continue;
    return false;
  }
  return true;
}

/**
 * @brief Return whether two stretches on whole circles or segments between
 * tangent points cannot meet, as the intervals holding the ends of their
 * stretches show it, before the exact meetings of their edges are sought
 * (#arr_support_meets)
 * @details A meeting outside a stretch is passed over (#arr_meet_curved),
 * so the stretches decide: two segments each wholly on one side of the line
 * of the other, a segment within the disc of a circle or clear of it. Two
 * circles are kept apart by #arr_support_meets itself. For two segments
 * #arr_pairs_apart does not keep apart, @p rev receives the
 * orientations of the ends of the first against the line of the second,
 * which #arr_meet_ival reads
 */
static bool
arr_stretches_apart(const Arr *a, uint32_t i, uint32_t j, uint8_t told,
  Ival rev[2])
{
  const Edge *p = &a->e[i], *q = &a->e[j];
  if (! p->ext->centred && ! q->ext->centred)
  {
    const ArrNode *pa = &a->nodes[a->start[i]], *pb = &a->nodes[a->end[i]];
    const ArrNode *qa = &a->nodes[a->start[j]], *qb = &a->nodes[a->end[j]];
    /* The ends of q against the line of p, read where #arr_pairs_apart did
     * not read them (#ARR_TOLD_NONE) */
    if (told == ARR_TOLD_APART)
      return true;
    if (told == ARR_TOLD_NONE && arr_orient_one_side(
        arr_orient_ival(pa, pb, qa), arr_orient_ival(pa, pb, qb)))
      return true;
    rev[0] = arr_orient_ival_val(qa, qb, pa);
    rev[1] = arr_orient_ival_val(qa, qb, pb);
    return arr_orient_one_side(ival_sign(rev[0]), ival_sign(rev[1]));
  }
  if (! p->ext->centred && q->ext->centred)
    return arr_segment_misses_circle(a, i, j) ||
      arr_segment_circle_off(a, i, j);
  if (! q->ext->centred && p->ext->centred)
    return arr_segment_misses_circle(a, j, i) ||
      arr_segment_circle_off(a, j, i);
  return false;
}

/* The position along edge i of a point the intervals hold */
static inline Ival
arr_box_position(const Arr *a, uint32_t i, Ival bx, Ival by)
{
  const Edge *e = &a->e[i];
  return arr_is_arc(e) ? arr_arc_position(e, a->ccx[i], a->ccy[i], bx, by) :
    arr_segment_position(e, bx, by);
}

/* The position along segment i of an arrangement of stretches of its
 * crossing at t of the way between the nodes A and B it starts and ends at,
 * the point held by the intervals @p px, @p py: A + t (B - A) lies at
 * p(A) + t (p(B) - p(A)) along it, p(A) and p(B) the positions of its ends
 * the arrangement holds (#arr_end_position), read off the intervals
 * (#arr_box_position) where those are not finite */
static inline Ival
arr_crossing_position(const Arr *a, uint32_t i, Ival t, Ival px, Ival py)
{
  /* Finite where the positions of both ends are */
  Ival span = a->tspan[i];
  if (isfinite(span.lo) && isfinite(span.hi))
    return ival_add(a->tfrom[i], ival_mul(t, span));
  return arr_box_position(a, i, px, py);
}

/* Whether the intervals place the crossing sigma of the circles of
 * stretches i and j, P = B + sigma f rot(d) as #arr_meet_arcs_exact reads it,
 * strictly before the start or after the end of either stretch */
static bool
arr_crossing_off(const Arr *a, uint32_t i, uint32_t j, int sigma)
{
  Ival dx = ival_sub(a->ccx[j], a->ccx[i]), dy = ival_sub(a->ccy[j],
    a->ccy[i]);
  Ival d2 = ival_dot(dx, dy, dx, dy);
  if (ival_sign(d2) != 1)
    return false;
  Ival u = ival_div(ival_add(d2, ival_sub(a->cr2[i], a->cr2[j])),
    ival_mul(ival(2.0), d2));
  Ival h2 = ival_sub(a->cr2[i], ival_mul(ival_mul(u, u), d2));
  if (ival_sign(h2) != 1)
    return false;
  Ival f = ival_sqrt(ival_div(h2, d2));
  Ival px = ival_add(ival_add(a->ccx[i], ival_mul(u, dx)),
    ival_mul(ival(-sigma), ival_mul(f, dy)));
  Ival py = ival_add(ival_add(a->ccy[i], ival_mul(u, dy)),
    ival_mul(ival(sigma), ival_mul(f, dx)));
  if (! isfinite(px.lo) || ! isfinite(px.hi) || ! isfinite(py.lo) ||
      ! isfinite(py.hi))
    return false;
  const uint32_t e[2] = {i, j};
  for (int k = 0; k < 2; k++)
  {
    Ival t = arr_box_position(a, e[k], px, py);
    /* A point read where a circle starts may stand just before its end
     * (#arr_circle_start_side) */
    if (a->e[e[k]].ext->centred && t.lo <= 0.0)
      continue;
    if (t.hi < a->tfrom[e[k]].lo || t.lo > a->tto[e[k]].hi)
      return true;
  }
  return false;
}

/* Where the intervals place a point against a stretch: strictly off it (0),
 * strictly within it (1), or neither (2), its position @p t along the edge
 * against those of the ends */
static inline int
arr_ival_where(const Arr *a, uint32_t i, Ival t)
{
  /* A point of a whole circle read where it starts may stand just before
   * its end (#arr_circle_start_side), which the intervals cannot tell */
  if (a->e[i].ext->centred && t.lo <= 0.0)
    return 2;
  if (t.hi < a->tfrom[i].lo || t.lo > a->tto[i].hi)
    return 0;
  if (t.lo > a->tfrom[i].hi && t.hi < a->tto[i].lo)
    return 1;
  return 2;
}

/* Node stretches i and j at a meeting strictly within both, placed by the
 * intervals @p px, @p py holding it, its coordinates their middles until the
 * answer is written: only a node the answer holds is narrowed exactly
 * (#arr_nodes_narrow), and one whose box a ray cannot clear is narrowed
 * where the ray reads it (#arr_component_ray_point). @p pos holds its
 * positions along the two edges where the caller has them, NULL for those
 * the intervals give (#arr_box_position) */
static ArrangeStatus
arr_ival_crossing(Arr *a, uint32_t i, uint32_t j, ArrMeet m, Ival px,
  Ival py, int sign, const Ival *pos)
{
  double box[4] = {px.lo, px.hi, py.lo, py.hi};
  double x = 0.5 * (px.lo + px.hi), y = 0.5 * (py.lo + py.hi);
  uint32_t node = arr_tower_node_at(a, &m, x, y, box);
  a->nodes[node].cross = arr_cross_new(a, node, i, j, sign);
  ArrMeet am = a->nodes[node].meet;
  arr_cut(a, i, node, pos ? pos[0] : arr_box_position(a, i, px, py), am);
  arr_cut(a, j, node, pos ? pos[1] : arr_box_position(a, j, px, py), am);
  return ARR_ANSWERED;
}

/**
 * @brief Node two stretches on whole circles or segments between tangent
 * points where the intervals tell every meeting of their edges strictly off
 * either stretch or strictly within both, as #arr_meet_stretches tells the
 * crossing of two segments; false where they do not, which leaves the
 * meetings to the arithmetic of their towers (#arr_meet_curved)
 * @details Each point within both is the meeting that defines it, the
 * crossing of the two segments, the root sigma of a segment on a circle
 * (#towerseg_meet) or the crossing sigma of two circles
 * (#arcarc_meet_exact), placed by the intervals that told it
 */
static bool
arr_meet_ival(Arr *a, uint32_t i, uint32_t j, const Ival rev[2])
{
  const Edge *p = &a->e[i], *q = &a->e[j];
  if (! p->ext->centred && ! q->ext->centred)
  {
    const ArrNode *na = &a->nodes[a->start[i]], *nb = &a->nodes[a->end[i]];
    const ArrNode *nc = &a->nodes[a->start[j]];
    Ival rx = ival_sub(nb->bx, na->bx), ry = ival_sub(nb->by, na->by);
    Ival cx = ival_sub(nc->bx, na->bx), cy = ival_sub(nc->by, na->by);
    /* With the orientations o0, o1 of the ends of the first against the
     * line of the second (#arr_stretches_apart), (C - A) x (D - C) is o0
     * and (B - A) x (D - C) is o0 - o1 */
    Ival den = ival_sub(rev[0], rev[1]);
    int sd = ival_sign(den);
    if (sd != 1 && sd != -1)
      return false;
    Ival t = ival_div(rev[0], den);
    Ival u = ival_div(ival_cross(cx, cy, rx, ry), den);
    if (! isfinite(t.lo) || ! isfinite(t.hi) || ! isfinite(u.lo) ||
        ! isfinite(u.hi))
      return false;
    if (t.hi < 0.0 || t.lo > 1.0 || u.hi < 0.0 || u.lo > 1.0)
      return true;
    if (! (t.lo > 0.0 && t.hi < 1.0 && u.lo > 0.0 && u.hi < 1.0))
      return false;
    ArrMeet m = {MEET_LINES, a->sup[i], a->sup[j], 0, 0.0, 0.0, NULL};
    /* Its positions along the two segments, t and u of the way between the
     * nodes of their ends (#arr_crossing_position) */
    Ival px = ival_add(na->bx, ival_mul(t, rx));
    Ival py = ival_add(na->by, ival_mul(t, ry));
    Ival pos[2] = {arr_crossing_position(a, i, t, px, py),
      arr_crossing_position(a, j, u, px, py)};
    arr_ival_crossing(a, i, j, m, px, py, sd, pos);
    return true;
  }
  if (p->ext->centred && q->ext->centred)
  {
    Ival dx = ival_sub(a->ccx[j], a->ccx[i]);
    Ival dy = ival_sub(a->ccy[j], a->ccy[i]);
    Ival d2 = ival_dot(dx, dy, dx, dy);
    if (ival_sign(d2) != 1)
      return false;
    Ival u = ival_div(ival_add(d2, ival_sub(a->cr2[i], a->cr2[j])),
      ival_mul(ival(2.0), d2));
    Ival h2 = ival_sub(a->cr2[i], ival_mul(ival_mul(u, u), d2));
    int sh = ival_sign(h2);
    if (sh == -1)
      return true;
    if (sh != 1)
      return false;
    Ival f = ival_sqrt(ival_div(h2, d2));
    Ival bx = ival_add(a->ccx[i], ival_mul(u, dx));
    Ival by = ival_add(a->ccy[i], ival_mul(u, dy));
    int c12 = (a->ccw[i] ? 1 : -1) * (a->ccw[j] ? 1 : -1);
    Ival px[2], py[2];
    int w[2];
    for (int r = 0; r < 2; r++)
    {
      int sigma = r ? 1 : -1;
      px[r] = ival_add(bx, ival_mul(ival(-sigma), ival_mul(f, dy)));
      py[r] = ival_add(by, ival_mul(ival(sigma), ival_mul(f, dx)));
      if (! isfinite(px[r].lo) || ! isfinite(px[r].hi) ||
          ! isfinite(py[r].lo) || ! isfinite(py[r].hi))
        return false;
      int wi = arr_ival_where(a, i, arr_box_position(a, i, px[r], py[r]));
      int wj = arr_ival_where(a, j, arr_box_position(a, j, px[r], py[r]));
      w[r] = (wi == 0 || wj == 0) ? 0 : ((wi == 1 && wj == 1) ? 1 : 2);
      if (w[r] == 2)
        return false;
    }
    for (int r = 0; r < 2; r++)
      if (w[r] == 1)
      {
        int sigma = r ? 1 : -1;
        ArrMeet m = {MEET_ARCARC, a->sup[i], a->sup[j], sigma, 0.0, 0.0,
          NULL};
        arr_ival_crossing(a, i, j, m, px[r], py[r], sigma * c12, NULL);
      }
    return true;
  }
  /* A segment s and a circle c */
  uint32_t s = p->ext->centred ? j : i, c = p->ext->centred ? i : j;
  const ArrNode *na = &a->nodes[a->start[s]], *nb = &a->nodes[a->end[s]];
  Ival ux = ival_sub(na->bx, a->ccx[c]), uy = ival_sub(na->by, a->ccy[c]);
  Ival vx = ival_sub(nb->bx, na->bx), vy = ival_sub(nb->by, na->by);
  Ival qa = ival_dot(vx, vy, vx, vy);
  Ival qb = ival_dot(vx, vy, ux, uy);
  Ival qc = ival_sub(ival_dot(ux, uy, ux, uy), a->cr2[c]);
  Ival disc = ival_sub(ival_mul(qb, qb), ival_mul(qa, qc));
  if (ival_sign(qa) != 1)
    return false;
  int sdisc = ival_sign(disc);
  if (sdisc == -1)
    return true;
  if (sdisc != 1)
    return false;
  Ival sq = ival_sqrt(disc);
  Ival px[2], py[2];
  int w[2];
  for (int r = 0; r < 2; r++)
  {
    /* The root sigma = 1 the farther along the segment, which the stretch
     * walks in its sense */
    Ival t = ival_div(ival_add(ival_neg(qb), r ? sq : ival_neg(sq)), qa);
    if (! isfinite(t.lo) || ! isfinite(t.hi))
      return false;
    px[r] = ival_add(na->bx, ival_mul(t, vx));
    py[r] = ival_add(na->by, ival_mul(t, vy));
    int ws = (t.hi < 0.0 || t.lo > 1.0) ? 0 :
      ((t.lo > 0.0 && t.hi < 1.0) ? 1 : 2);
    int wc = arr_ival_where(a, c, arr_box_position(a, c, px[r], py[r]));
    w[r] = (ws == 0 || wc == 0) ? 0 : ((ws == 1 && wc == 1) ? 1 : 2);
    if (w[r] == 2)
      return false;
  }
  for (int r = 0; r < 2; r++)
    if (w[r] == 1)
    {
      int sigma = r ? 1 : -1;
      ArrMeet m = {MEET_LINECIRCLE, a->sup[s], a->sup[c],
        arr_support_sigma(a, s, sigma), 0.0, 0.0, NULL};
      /* The segment leaves the disc at its farther root (#towerseg_meet) */
      int sign = sigma * (a->ccw[c] ? 1 : -1);
      arr_ival_crossing(a, i, j, m, px[r], py[r], (s == i) ? sign : - sign,
        NULL);
    }
  return true;
}

/**
 * @brief Return whether two stretches of one circle share no more than their
 * ends, as the round joins of a buffer about one vertex the rings of a
 * polygon share
 * @details Each end of either is placed against the other exactly
 * (#arr_stretch_where), as #arr_stretches_share places the ends of
 * stretches of one line: an end strictly within the other, or two stretches
 * starting and ending together, run along each other, which is not answered
 * here. Two that share no more than ends meet at those ends alone, whose
 * nodes are one where they are one meeting (#arr_end_node)
 * @return #ARR_ANSWERED, #ARR_OVERLAP where the two run along each other,
 * #ARR_ORDER where it is not told
 */
static ArrangeStatus
arr_circle_stretches_meet(const Arr *a, uint32_t i, uint32_t j)
{
  ArrWhere wf = ARR_OFF, wt = ARR_OFF;
  for (int k = 0; k < 2; k++)
  {
    uint32_t s = k ? j : i, o = k ? i : j;
    ArrWhere f = arr_stretch_where(a, s, a->tfrom[o], &a->mfrom[o]);
    ArrWhere t = arr_stretch_where(a, s, a->tto[o], &a->mto[o]);
    if (f == ARR_UNTOLD || t == ARR_UNTOLD)
      return ARR_ORDER;
    if (f == ARR_WITHIN || t == ARR_WITHIN)
      return ARR_OVERLAP;
    if (k == 0)
    {
      wf = f; wt = t;
    }
  }
  return (wf == ARR_AT_FROM && wt == ARR_AT_TO) ? ARR_OVERLAP : ARR_ANSWERED;
}

/**
 * @brief Node two stretches lying on whole circles or on segments between
 * tangent points where they meet
 * @details As #arr_meet_stretches nodes two stretches of segments: each
 * meeting of the two edges (#arr_support_meets) is placed against the ends
 * of either stretch exactly (#arr_stretch_where). A point strictly within
 * both is a node of both, the crossing of the two; within one and at an end
 * of the other, it is the node of that end, which cuts the first; at an end
 * of both, the two ends are one node. Two stretches of one edge, which the
 * arrangement that wrote them left apart, meet at their ends only, whose
 * nodes are one where they are one meeting (#arr_end_node). A stretch of a
 * segment meeting such a stretch is not answered
 */
static ArrangeStatus
arr_meet_curved(Arr *a, uint32_t i, uint32_t j, uint8_t told)
{
  /* Two stretches of one boundary, which the arrangement that wrote it left
   * apart but at their ends, whose nodes are one where the ends are one
   * meeting (#arr_end_node) */
  if (a->sup[i] == a->sup[j] && a->e[i].ext->centred)
    return arr_circle_stretches_meet(a, i, j);
  if (a->sup[i] == a->sup[j] || arr_same_half(a, i, j))
    return ARR_ANSWERED;
  /* Whole circles and segments, between tangent points or of the input; an
   * arc of three points is not answered here */
  const Edge *p = &a->e[i], *q = &a->e[j];
  /* A segment between tangent points ending where its tangent touches the
   * circle of the other, at the end of the stretch of that circle, meets the
   * circle there alone (#arr_support_meets_known), at the node both end at:
   * the offset of an edge and the round join it leaves or reaches */
  if (p->ext->centred != q->ext->centred)
  {
    uint32_t s = p->ext->centred ? j : i, c = p->ext->centred ? i : j;
    const Edge *se = &a->e[s], *ce = &a->e[c];
    if (se->ext->from && arr_tangent_on(se->ext->from, ce) !=
        arr_tangent_on(se->ext->to, ce))
    {
      const TangentPoint *tp = arr_tangent_on(se->ext->from, ce) ? se->ext->from :
        se->ext->to;
      bool cend = (a->mfrom[c].kind == MEET_TANGENT && a->mfrom[c].tp == tp) ||
        (a->mto[c].kind == MEET_TANGENT && a->mto[c].tp == tp);
      bool send = (a->mfrom[s].kind == MEET_TANGENT && a->mfrom[s].tp == tp) ||
        (a->mto[s].kind == MEET_TANGENT && a->mto[s].tp == tp);
      if (cend && send)
        return ARR_ANSWERED;
    }
  }
  /* Two segments between tangent points ending where they cross, the
   * offsets of two consecutive segments of the input trimmed at a vertex
   * (#arr_offsets_trim): their lines meet there alone, at the node both end
   * at */
  if (! p->ext->centred && ! q->ext->centred && p->ext->from && q->ext->from)
  {
    const ArrMeet *ends[2][2] = {{&a->mfrom[i], &a->mto[i]},
      {&a->mfrom[j], &a->mto[j]}};
    for (int k = 0; k < 2; k++)
      for (int l = 0; l < 2; l++)
        if (ends[0][k]->kind == MEET_LINES &&
            arr_meets_same(ends[0][k], ends[1][l]) &&
            ((ends[0][k]->p == a->sup[i] && ends[0][k]->q == a->sup[j]) ||
             (ends[0][k]->p == a->sup[j] && ends[0][k]->q == a->sup[i])))
          return ARR_ANSWERED;
  }
  if ((arr_is_arc(p) && ! p->ext->centred) || (arr_is_arc(q) && ! q->ext->centred))
    return ARR_MEETING;
  /* Stretches the intervals keep apart, as #arr_meet_stretches passes over
   * segments that do not cross, or whose meetings they tell */
  Ival rev[2] = {{0.0, 0.0}, {0.0, 0.0}};
  if (arr_stretches_apart(a, i, j, told, rev) || arr_meet_ival(a, i, j, rev))
    return ARR_ANSWERED;
  ArrMeet m[2];
  int sign[2], n;
  ArrangeStatus st = arr_support_meets(a, i, j, m, sign, &n);
  /* Two segments between tangent points on one line: the stretches sharing
   * a stretch of it were merged before (#arr_merge_stretches), so these
   * meet at an end at most, as #arr_meet_stretches tells it of segments */
  if (st == ARR_OVERLAP && ! p->ext->centred && ! q->ext->centred)
  {
    int sh = arr_stretches_share(a, i, j);
    return (sh == 0) ? ARR_ANSWERED : (sh == 1 ? ARR_OVERLAP : ARR_ORDER);
  }
  if (st != ARR_ANSWERED)
    return st;
  for (int k = 0; k < n; k++)
  {
    /* A segment touching a circle, or a circle another */
    const bool touch = sign[k] == 0 && (m[k].kind == MEET_LINECIRCLE ||
      m[k].kind == MEET_ARCARC);
    /* A crossing of two circles the intervals place off either stretch,
     * as #arr_meet_arcs_exact places it, is passed over before it is
     * placed exactly */
    if (m[k].kind == MEET_ARCARC && ! touch &&
        arr_crossing_off(a, i, j, m[k].sigma))
      continue;
    /* A tangent point is placed once, its node (#arr_tangent_node) */
    double x, y, box[4];
    if (m[k].kind == MEET_TANGENT)
    {
      uint32_t tn = arr_tangent_node(a, m[k].tp);
      if (tn == UINT32_MAX)
        return ARR_MEETING;
      const ArrNode *nd = &a->nodes[tn];
      x = nd->x; y = nd->y;
      box[0] = nd->bx.lo; box[1] = nd->bx.hi;
      box[2] = nd->by.lo; box[3] = nd->by.hi;
    }
    else
    {
      MeetPoint mp = arr_meet_point(&m[k]);
      if (! meet_point_bounds(&mp, &x, &y, box))
        return ARR_MEETING;
    }
    Ival bx = ival_out(box[0], box[1]), by = ival_out(box[2], box[3]);
    Ival ti = arr_box_position(a, i, bx, by);
    Ival tj = arr_box_position(a, j, bx, by);
    ArrWhere wi = arr_stretch_where(a, i, ti, &m[k]);
    ArrWhere wj = arr_stretch_where(a, j, tj, &m[k]);
    if (wi == ARR_UNTOLD || wj == ARR_UNTOLD)
      return ARR_ORDER;
    if (wi == ARR_OFF || wj == ARR_OFF)
      continue;
    if (wi == ARR_WITHIN && wj == ARR_WITHIN)
    {
      /* Two curves touching within both stretches cross nothing: on either
       * side of each, the winding number the other gives is the same all
       * along it, so the touching is no node of the arrangement. Where one of
       * them ends there the curve going on from that end may pass to the
       * other side, so the end cuts the other below */
      if (touch)
        continue;
      if (sign[k] == 0)
        return ARR_MEETING;
      uint32_t node = (m[k].kind == MEET_TANGENT) ?
        arr_tangent_node(a, m[k].tp) : arr_tower_node_at(a, &m[k], x, y, box);
      if (node == UINT32_MAX)
        return ARR_MEETING;
      if (m[k].kind != MEET_TANGENT)
        a->nodes[node].cross = arr_cross_new(a, node, i, j, sign[k]);
      ArrMeet am = a->nodes[node].meet;
      arr_cut(a, i, node, ti, am);
      arr_cut(a, j, node, tj, am);
      continue;
    }
    if (wi == ARR_WITHIN || wj == ARR_WITHIN)
    {
      /* An edge meeting the end of the other stretch within its own is cut
       * at that end; where a whole circle starts, which only the circle
       * reads (#arr_stretches_write), at the node of the meeting itself,
       * made one node with that start */
      uint32_t c = (wi == ARR_WITHIN) ? i : j, o = (c == i) ? j : i;
      ArrWhere wo = (c == i) ? wj : wi;
      uint32_t node = arr_stretch_end_node(a, o, wo);
      ArrMeet am = *arr_stretch_end_meet(a, o, wo);
      if (am.kind == MEET_ORIGIN)
      {
        uint32_t end = node;
        if (m[k].kind == MEET_VERTEX)
          node = arr_vertex(a, m[k].x, m[k].y);
        else if (m[k].kind == MEET_TANGENT)
          node = arr_tangent_node(a, m[k].tp);
        else
          node = arr_tower_node_at(a, &m[k], x, y, box);
        if (node == UINT32_MAX)
          return ARR_MEETING;
        am = (m[k].kind == MEET_VERTEX) ? m[k] : a->nodes[node].meet;
        arr_same_add(a, node, end);
      }
      arr_cut(a, c, node, (c == i) ? ti : tj, am);
      continue;
    }
    uint32_t ni = arr_stretch_end_node(a, i, wi);
    uint32_t nj = arr_stretch_end_node(a, j, wj);
    if (ni != nj)
      arr_same_add(a, ni, nj);
  }
  return ARR_ANSWERED;
}

/* The box of an edge, widened for an arc by the rounding of the box its
 * extremes are read from: a box that only admits candidates */
void
arr_box(const Edge *e, double box[4])
{
  if (! arr_is_arc(e))
  {
    /* A segment between tangent points carries the box holding it */
    box[0] = e->ext->from ? e->xmin : Min(e->x1, e->x2);
    box[1] = e->ext->from ? e->xmax : Max(e->x1, e->x2);
    box[2] = e->ext->from ? e->ymin : Min(e->y1, e->y2);
    box[3] = e->ext->from ? e->ymax : Max(e->y1, e->y2);
    return;
  }
  double pad = 16.0 * DBL_EPSILON * (fabs(e->ext->cx) + fabs(e->ext->cy) + e->ext->radius);
  Ival x = ival_out(e->xmin - pad, e->xmax + pad);
  Ival y = ival_out(e->ymin - pad, e->ymax + pad);
  box[0] = x.lo; box[1] = x.hi;
  box[2] = y.lo; box[3] = y.hi;
  return;
}

typedef struct
{
  double xmin;
  uint32_t id;
} ArrSweep;

static inline int
arr_sweep_cmp(const ArrSweep *p, const ArrSweep *q)
{
  if (p->xmin < q->xmin)
    return -1;
  if (p->xmin > q->xmin)
    return 1;
  return (p->id < q->id) ? -1 : (p->id > q->id) ? 1 : 0;
}

/* Sort the sweep with its order written into the sort, as
 * #buffer_sweep_edge_sort does */
#define ST_SORT arr_sweep_sort
#define ST_ELEMENT_TYPE ArrSweep
#define ST_COMPARE(a, b) arr_sweep_cmp(a, b)
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/**
 * @brief Return the pairs of edges whose boxes meet, in the order a sweep
 * over the left ends of the boxes meets them
 * @details The boxes an edge's box meets follow it in the sweep until the
 * left end of one passes its right end, and none after that can. The pairs
 * are read once for the whole arrangement: #arr_merge_overlaps reads the
 * segments among them that run along each other, and #arr_node_all the
 * meetings of all of them (#arr_mapped_pairs)
 * @param[in] box The box of every edge (#arr_box)
 * @param[in] n Number of edges
 * @param[out] npairs Number of pairs
 */
ArrPair *
arr_box_pairs(const double (*box)[4], uint32_t n, uint32_t *npairs)
{
  ArrSweep *sw = palloc(sizeof(ArrSweep) * Max(n, 1u));
  for (uint32_t i = 0; i < n; i++)
  {
    sw[i].xmin = box[i][0];
    sw[i].id = i;
  }
  arr_sweep_sort(sw, n);
  /* The boxes in the order of the sweep, which its inner loop reads one
   * after the other */
  double (*sb)[4] = palloc(sizeof(double[4]) * Max(n, 1u));
  for (uint32_t k = 0; k < n; k++)
    memcpy(sb[k], box[sw[k].id], sizeof(double[4]));
  uint32_t cap = Max(2 * n, 16u), count = 0;
  ArrPair *pairs = palloc(sizeof(ArrPair) * cap);
  for (uint32_t k = 0; k < n; k++)
  {
    const double *bi = sb[k];
    for (uint32_t l = k + 1; l < n; l++)
    {
      const double *bj = sb[l];
      if (bj[0] > bi[1])
        break;
      if (bj[2] > bi[3] || bi[2] > bj[3])
        continue;
      if (count == cap)
      {
        cap *= 2;
        pairs = repalloc(pairs, sizeof(ArrPair) * cap);
      }
      pairs[count].i = sw[k].id;
      pairs[count].told = ARR_TOLD_NONE;
      pairs[count++].j = sw[l].id;
    }
  }
  pfree(sb);
  pfree(sw);

  *npairs = count;
  return pairs;
}

/**
 * @brief Node every pair of edges whose boxes meet (#arr_box_pairs)
 */
static ArrangeStatus
arr_node_all(Arr *a, const ArrPair *pairs, uint32_t npairs)
{
  ArrangeStatus st = ARR_ANSWERED;
  /* A stretch meets many others, and each crossing on it reads how far
   * apart the positions of its ends are (#arr_crossing_position) */
  a->tspan = a->sup ? palloc(sizeof(Ival) * Max(a->n, 1u)) : NULL;
  for (uint32_t i = 0; a->sup && i < a->n; i++)
    a->tspan[i] = ival_sub(a->tto[i], a->tfrom[i]);
  for (uint32_t k = 0; k < npairs && st == ARR_ANSWERED; k++)
  {
    uint32_t i = pairs[k].i, j = pairs[k].j;
    bool ai = arr_is_arc(&a->e[i]), aj = arr_is_arc(&a->e[j]);
    if (a->sup && ! ai && ! aj && ! a->e[i].ext->from && ! a->e[j].ext->from)
      st = arr_meet_stretches(a, i, j);
    else if (a->sup)
      st = arr_meet_curved(a, i, j, pairs[k].told);
    else if (a->e[i].ext->from || a->e[j].ext->from)
      st = arr_meet_tower(a, i, j);
    else if (! ai && ! aj)
      st = arr_meet_segments(a, i, j);
    else if (! ai)
      st = arr_meet_segment_arc(a, i, j);
    else if (! aj)
      st = arr_meet_segment_arc(a, j, i);
    else
      st = arr_meet_arcs(a, i, j);
  }
  if (a->tspan)
    pfree(a->tspan);
  a->tspan = NULL;
  return st;
}

static inline int
arr_cut_cmp(const ArrCut *p, const ArrCut *q)
{
  if (p->pos.lo < q->pos.lo)
    return -1;
  if (p->pos.lo > q->pos.lo)
    return 1;
  return (p->node < q->node) ? -1 : (p->node > q->node) ? 1 : 0;
}

/* Sort the cuts of an edge with their order written into the sort, as
 * #buffer_sweep_edge_sort does */
#define ST_SORT arr_cut_sort
#define ST_ELEMENT_TYPE ArrCut
#define ST_COMPARE(a, b) arr_cut_cmp(a, b)
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/* Return how two cuts of an edge are ordered along it: by their intervals,
 * and where those overlap by #meets_order_exact; 0 for one node, 3 for two
 * nodes at one point, 2 for an order that cannot be told */
static int
arr_cut_order(const Arr *a, uint32_t edge, const ArrCut *c1,
  const ArrCut *c2)
{
  if (c1->node == c2->node)
    return 0;
  if (c1->pos.hi < c2->pos.lo)
    return -1;
  if (c2->pos.hi < c1->pos.lo)
    return 1;
  MeetPoint m1 = arr_meet_point(&c1->meet);
  MeetPoint m2 = arr_meet_point(&c2->meet);
  int c = meets_order_exact(&a->e[edge], a->ccw[edge], &m1, &m2);
  return (c == 0) ? 3 : c;
}

/* The node standing for a node, halving the path walked */
static uint32_t
arr_node_rep(Arr *a, uint32_t v)
{
  while (a->nrep[v] != v)
  {
    a->nrep[v] = a->nrep[a->nrep[v]];
    v = a->nrep[v];
  }
  return v;
}

/* The meeting a node is, as #meets_order_exact reads it: its coordinates for
 * a vertex, the two edges placing it for a crossing */
static ArrMeet
arr_node_meet(const Arr *a, uint32_t v)
{
  const ArrNode *nd = &a->nodes[v];
  if (nd->tower)
    return nd->meet;
  ArrMeet m = {nd->vertex ? MEET_VERTEX : MEET_SEGSEG,
    nd->vertex ? NULL : nd->xp, nd->vertex ? NULL : nd->xq, 0, nd->x, nd->y,
    NULL};
  return m;
}

/* Whether a node is the crossing of two edges one of which at least is an
 * arc */
static inline bool
arr_node_arc_crossing(const ArrNode *nd)
{
  return nd->xp && (arr_is_arc(nd->xp) || arr_is_arc(nd->xq));
}

/* Make one node of two at one point: an input vertex, whose coordinates are
 * exact, stands for both where one of them is, and the node is no crossing
 * of two edges any more but a node several edges pass through, ordered
 * around by their directions (#arr_order_nodes); a crossing standing for
 * both keeps the edges that place it exactly */
static void
arr_node_merge(Arr *a, uint32_t v, uint32_t w)
{
  v = arr_node_rep(a, v);
  w = arr_node_rep(a, w);
  if (v == w)
    return;
  /* Where a whole circle starts stands for the node only where nothing
   * else does: the end of a stretch of another edge is never that, which
   * only the circle reads (#arr_stretches_write) */
  if ((a->nodes[w].vertex && ! a->nodes[v].vertex) ||
      (! a->nodes[v].vertex && a->nodes[v].origin && ! a->nodes[w].origin))
  {
    uint32_t t = v; v = w; w = t;
  }
  a->nrep[w] = v;
  a->nodes[v].merged = true;
  ArrNode *nv = &a->nodes[v];
  const ArrNode *nw = &a->nodes[w];
  if (nv->tower || nv->vertex || nv->origin)
    return;
  /* The one point is placed where either is. Where an arc passes through a
   * crossing, the directions there are those at its exact place, which its
   * coordinates, rounded, are not: the node is placed in the tower of the
   * crossing, that of two segments, which holds no root, where either is
   * one */
  bool arcv = arr_node_arc_crossing(nv), arcw = arr_node_arc_crossing(nw);
  if (! nw->tower && ! arcv && ! arcw)
    return;
  if (nw->tower || ! arcw)
    nv->meet = arr_node_meet(a, w);
  else if (! arcv)
    nv->meet = arr_node_meet(a, v);
  nv->tower = true;
  return;
}

/* The weight of a piece, its way (#arr_weight) */
static inline int32_t
arr_piece_weight(const Arr *a, const ArrPiece *p)
{
  return (p->chain == UINT32_MAX) ? arr_weight(a, p->edge) + p->over :
    a->chw[p->chain];
}

/* The box of a piece's edge, or of a chain's members */
static inline const double *
arr_piece_box(const Arr *a, const ArrPiece *p)
{
  return (p->chain == UINT32_MAX) ? a->box[p->edge] : a->chbox[p->chain];
}

/* The number of members of a piece: one for a piece of its edge */
static inline uint32_t
arr_piece_nmembers(const Arr *a, const ArrPiece *p)
{
  return (p->chain == UINT32_MAX) ? 1 :
    a->choff[p->chain + 1] - a->choff[p->chain];
}

/* Member k of a piece, in the order the piece is walked: the piece itself,
 * or for a chain the piece of the k-th stretch it walks, between its nodes
 * in its sense and labelled as the chain runs along it */
static inline void
arr_piece_member(const Arr *a, const ArrPiece *p, uint32_t k, ArrPiece *q)
{
  if (p->chain == UINT32_MAX)
  {
    *q = *p;
    return;
  }
  uint32_t m = a->choff[p->chain] + k, i = a->chmem[m];
  bool agree = a->chagree[m];
  q->edge = i;
  q->from = a->chnode[m][0];
  q->to = a->chnode[m][1];
  q->pfrom = a->tfrom[i];
  q->pto = a->tto[i];
  q->left = agree ? p->left : p->right;
  q->right = agree ? p->right : p->left;
  q->flip = agree ? p->flip : ! p->flip;
  q->result = p->result;
  q->used = p->used;
  q->chain = UINT32_MAX;
  q->over = p->over;
  q->line = p->line;
  return;
}

/* The node member k of the chain a piece walks ends at as the chain runs,
 * where the next member starts */
static inline uint32_t
arr_chain_node(const Arr *a, const ArrPiece *p, uint32_t k)
{
  uint32_t m = a->choff[p->chain] + k;
  return a->chnode[m][a->chagree[m] ? 1 : 0];
}

/* Whether stretch l follows stretch k as the next member of a chain: both
 * meet no stretch but their neighbours (#arr_curve_neighbours), which they
 * are, sharing a node no other stretch reaches, where one arriving and one
 * leaving are of one weight, or two arriving or two leaving of opposite
 * weights */
static bool
arr_chain_links(const Arr *a, uint32_t k, uint32_t l)
{
  if (! a->alone[k] || ! a->alone[l] || ! arr_curve_neighbours(a, a->cv, k, l))
    return false;
  uint32_t v = (a->start[k] == a->start[l] || a->start[k] == a->end[l]) ?
    a->start[k] : a->end[k];
  int32_t wk = arr_weight(a, k), wl = arr_weight(a, l);
  bool oneway = (a->end[k] == v) != (a->end[l] == v);
  return wk != 0 && wk == (oneway ? wl : - wl);
}

/* Member k of a piece, as #arr_piece_member gives it, the piece itself
 * read in place where it is not a chain, else written into @p buf */
static inline const ArrPiece *
arr_piece_at(const Arr *a, const ArrPiece *p, uint32_t k, ArrPiece *buf)
{
  if (p->chain == UINT32_MAX)
    return p;
  arr_piece_member(a, p, k, buf);
  return buf;
}

/**
 * @brief Walk as one piece, a chain, the run of stretches from @p i on
 * that follow each other along a curve meeting no other stretch
 * (#arr_chain_links), and return the last stretch of the run, @p i where
 * it holds no other
 * @details The nodes within the run are reached by its members alone, so
 * no other piece starts or ends there and every walk of the arrangement
 * passes them by along the run: the labels and the rings read the chain
 * between the nodes it starts and ends at, and every question about its
 * points reads its members (#arr_piece_member). A run is ended before it
 * closes on the node it starts at, and a run that holds no stretch but @p i,
 * such as the first of the two half turns of a circle meeting nothing, is no
 * chain
 */
static uint32_t
arr_chain(Arr *a, uint32_t i)
{
  uint32_t n = a->n;
  if (i + 1 >= n || ! arr_chain_links(a, i, i + 1))
    return i;
  if (! a->choff)
  {
    a->choff = palloc(sizeof(uint32_t) * (n + 1));
    a->chmem = palloc(sizeof(uint32_t) * n);
    a->chagree = palloc(sizeof(bool) * n);
    a->chnode = palloc(sizeof(uint32_t[2]) * n);
    a->chw = palloc(sizeof(int32_t) * n);
    a->chbox = palloc(sizeof(double[4]) * n);
    a->choff[0] = 0;
  }
  /* It starts at the end of stretch i it does not share with the next */
  uint32_t start = (a->start[i] == a->start[i + 1] ||
    a->start[i] == a->end[i + 1]) ? a->end[i] : a->start[i];
  uint32_t c = a->nchains, m = a->choff[c], node = start, k = i;
  double *cb = a->chbox[c];
  cb[0] = cb[2] = INFINITY;
  cb[1] = cb[3] = -INFINITY;
  for (;;)
  {
    bool agree = (a->start[k] == node);
    a->chmem[m] = k;
    a->chagree[m] = agree;
    a->chnode[m][0] = arr_node_rep(a, a->start[k]);
    a->chnode[m][1] = arr_node_rep(a, a->end[k]);
    m++;
    const double *b = a->box[k];
    cb[0] = ival_fmin(cb[0], b[0]); cb[1] = ival_fmax(cb[1], b[1]);
    cb[2] = ival_fmin(cb[2], b[2]); cb[3] = ival_fmax(cb[3], b[3]);
    node = agree ? a->end[k] : a->start[k];
    if (k + 1 >= n || ! arr_chain_links(a, k, k + 1) ||
        (a->start[k + 1] != node && a->end[k + 1] != node))
      break;
    uint32_t other = (a->start[k + 1] == node) ? a->end[k + 1] :
      a->start[k + 1];
    if (other == start)
      break;
    k++;
  }
  /* A run of the one stretch, ended before its next closes on its start, is
   * no chain: the stretch is cut as every other is */
  if (k == i)
    return i;
  int32_t w0 = arr_weight(a, i);
  a->chw[c] = a->chagree[a->choff[c]] ? w0 : - w0;
  a->choff[c + 1] = m;
  a->nchains++;
  ArrPiece *p = &a->pieces[a->npieces++];
  p->edge = i;
  p->from = arr_node_rep(a, start);
  p->to = arr_node_rep(a, node);
  p->pfrom = a->tfrom[i];
  p->pto = a->tto[i];
  p->left = p->right = INT_MIN;
  p->result = p->flip = p->used = false;
  p->chain = c;
  p->over = 0;
  p->line = false;
  return k;
}

/**
 * @brief Cut every edge into pieces at its nodes, in their order along it
 * @details A node cut twice into one edge is one cut. Two cuts at distinct
 * nodes whose intervals overlap are ordered exactly (#meets_order_exact),
 * and two distinct nodes at one point, as where three edges cross at one
 * point, are made one node (#arr_node_merge); an order that cannot be told
 * leaves the arrangement unanswered. The cuts of every edge are put in order
 * first and the pieces cut after, so that a node merged while ordering a
 * later edge is one node in the pieces of the earlier ones too
 */
static ArrangeStatus
arr_pieces(Arr *a)
{
  /* The cuts grouped by edge, in the order they were made within each */
  uint32_t n = a->n;
  a->coff = palloc0(sizeof(uint32_t) * (n + 1));
  for (uint32_t k = 0; k < a->ncuts; k++)
    a->coff[a->cuts[k].edge + 1]++;
  for (uint32_t i = 0; i < n; i++)
    a->coff[i + 1] += a->coff[i];
  ArrCut *grouped = palloc(sizeof(ArrCut) * Max(a->ncuts, 1u));
  uint32_t *fill = palloc(sizeof(uint32_t) * Max(n, 1u));
  memcpy(fill, a->coff, sizeof(uint32_t) * n);
  for (uint32_t k = 0; k < a->ncuts; k++)
    grouped[fill[a->cuts[k].edge]++] = a->cuts[k];
  pfree(fill);
  if (a->cuts)
    pfree(a->cuts);
  a->cuts = grouped;
  a->nrep = palloc(sizeof(uint32_t) * Max(a->nnodes, 1u));
  for (uint32_t v = 0; v < a->nnodes; v++)
    a->nrep[v] = v;
  for (uint32_t k = 0; k < a->nsame; k++)
    arr_node_merge(a, a->same[k][0], a->same[k][1]);
  for (uint32_t i = 0; i < n; i++)
  {
    ArrCut *cuts = &a->cuts[a->coff[i]];
    uint32_t ncut = a->coff[i + 1] - a->coff[i];
    if (ncut > 1)
      arr_cut_sort(cuts, ncut);
    /* Cuts whose intervals overlap are put in their exact order: the sort
     * by the lower ends leaves each within its run of overlapping ones */
    for (uint32_t k = 1; k < ncut; k++)
      for (uint32_t m = k; m > 0; m--)
      {
        int o = arr_cut_order(a, i, &cuts[m - 1], &cuts[m]);
        if (o == 2)
          return ARR_ORDER;
        if (o == 3)
          arr_node_merge(a, cuts[m - 1].node, cuts[m].node);
        if (o <= 0 || o == 3)
          break;
        ArrCut t = cuts[m]; cuts[m] = cuts[m - 1];
        cuts[m - 1] = t;
      }
  }
  a->pieces = palloc(sizeof(ArrPiece) * Max(n + a->ncuts, 1u));
  a->npieces = 0;
  if (a->certd > 0.0)
    a->pfirst = palloc(sizeof(uint32_t) * (n + 1));
  for (uint32_t i = 0; i < n; i++)
  {
    if (a->pfirst)
      a->pfirst[i] = a->npieces;
    /* A run of stretches walked as one piece */
    if (a->chains && a->alone[i])
    {
      uint32_t j = arr_chain(a, i);
      if (j > i)
      {
        /* The edges the chain passes over start where the next one does */
        if (a->pfirst)
          for (uint32_t k = i + 1; k <= j; k++)
            a->pfirst[k] = a->npieces;
        i = j;
        continue;
      }
    }
    ArrCut *cuts = &a->cuts[a->coff[i]];
    uint32_t ncut = a->coff[i + 1] - a->coff[i];
    for (uint32_t k = 0; k < ncut; k++)
      cuts[k].node = arr_node_rep(a, cuts[k].node);
    uint32_t from = arr_node_rep(a, a->start[i]);
    uint32_t end = arr_node_rep(a, a->end[i]);
    /* A segment runs from 0 to 1 and an arc from 0 on, see
     * #arr_arc_position; a stretch between the positions of its ends */
    Ival pfrom = a->tfrom ? a->tfrom[i] : ival(0.0);
    Ival pend = a->tto ? a->tto[i] :
      ival(arr_is_arc(&a->e[i]) ? INFINITY : 1.0);
    /* A cut at the node a piece starts at, that of the previous cut or the
     * start of the edge made one node with a meeting there (#arr_node_merge),
     * cuts nothing; nor does a last cut at the node of the end */
    uint32_t first = a->npieces;
    for (uint32_t k = 0; k < ncut; k++)
    {
      const ArrCut *cut = &cuts[k];
      if (cut->node == from)
        continue;
      ArrPiece *p = &a->pieces[a->npieces++];
      p->edge = i; p->from = from; p->to = cut->node;
      p->pfrom = pfrom; p->pto = cut->pos;
      p->left = p->right = INT_MIN;
      p->result = p->flip = p->used = false;
      p->chain = UINT32_MAX;
      p->over = 0;
      p->line = a->line && a->line[i];
      from = cut->node;
      pfrom = cut->pos;
    }
    if (a->npieces > first && from == end)
    {
      a->pieces[a->npieces - 1].pto = pend;
      continue;
    }
    ArrPiece *p = &a->pieces[a->npieces++];
    p->edge = i; p->from = from; p->to = end;
    p->pfrom = pfrom; p->pto = pend;
    p->left = p->right = INT_MIN;
    p->result = p->flip = p->used = false;
    p->chain = UINT32_MAX;
    p->over = 0;
    p->line = a->line && a->line[i];
  }
  if (a->pfirst)
    a->pfirst[n] = a->npieces;
  return ARR_ANSWERED;
}

/* A piece of an arc in the counterclockwise sense, for the pieces running
 * along each other to follow one another */
typedef struct
{
  uint32_t from, to;   /**< Its nodes in that sense */
  uint32_t piece;
} ArrArcPiece;

static int
arr_arc_piece_cmp(const void *p, const void *q)
{
  const ArrArcPiece *a = p, *b = q;
  if (a->from != b->from)
    return (a->from < b->from) ? -1 : 1;
  if (a->to != b->to)
    return (a->to < b->to) ? -1 : 1;
  return (a->piece < b->piece) ? -1 : (a->piece > b->piece) ? 1 : 0;
}

/**
 * @brief Read the pieces of arcs of one circle running along each other as
 * one piece carrying the weight of all of them
 * @details Two arcs of one circle are each cut at the ends of the other that
 * lie on it (#arr_meet_arcs), and an edge crossing both cuts both at one
 * node, so the stretch they share is written as pieces between the same
 * nodes. Counterclockwise from one node to another a circle has one arc, so
 * two pieces of one circle (#arc_same_circle) from the same node to the same
 * node in that sense are one stretch
 */
static void
arr_pieces_coincide(Arr *a)
{
  ArrArcPiece *ap = palloc(sizeof(ArrArcPiece) * Max(a->npieces, 1u));
  uint32_t n = 0;
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    const ArrPiece *p = &a->pieces[k];
    if (! arr_is_arc(&a->e[p->edge]))
      continue;
    bool ccw = a->ccw[p->edge];
    ap[n++] = (ArrArcPiece) {ccw ? p->from : p->to, ccw ? p->to : p->from, k};
  }
  if (n > 1)
    qsort(ap, n, sizeof(ArrArcPiece), arr_arc_piece_cmp);
  bool *drop = NULL;
  for (uint32_t i = 0; i < n; i++)
  {
    ArrPiece *p = &a->pieces[ap[i].piece];
    if (drop && drop[ap[i].piece])
      continue;
    for (uint32_t j = i + 1; j < n && ap[j].from == ap[i].from &&
      ap[j].to == ap[i].to; j++)
    {
      const ArrPiece *q = &a->pieces[ap[j].piece];
      if ((drop && drop[ap[j].piece]) ||
          ! arc_same_circle(&a->e[p->edge], &a->e[q->edge]))
        continue;
      if (! drop)
        drop = palloc0(sizeof(bool) * a->npieces);
      drop[ap[j].piece] = true;
      p->over += (a->ccw[p->edge] == a->ccw[q->edge]) ?
        arr_weight(a, q->edge) : - arr_weight(a, q->edge);
      p->line = p->line || q->line;
    }
  }
  pfree(ap);
  if (! drop)
    return;
  uint32_t m = 0;
  for (uint32_t k = 0; k < a->npieces; k++)
    if (! drop[k])
      a->pieces[m++] = a->pieces[k];
  a->npieces = m;
  pfree(drop);
  return;
}

/* The half of piece k leaving its start where @p out, else arriving at its
 * end, read along the piece's edge or, for a chain, along the member at that
 * end */
static inline ArrHalf
arr_half_of(const Arr *a, uint32_t k, bool out)
{
  const ArrPiece *p = &a->pieces[k];
  ArrHalf h = {k, out, p->edge, out};
  if (p->chain != UINT32_MAX)
  {
    uint32_t m = out ? a->choff[p->chain] : a->choff[p->chain + 1] - 1;
    h.edge = a->chmem[m];
    h.eout = (a->chagree[m] == out);
  }
  return h;
}

/* Whether a segment between tangent points runs along a common tangent of two
 * circles of one radius, from the point where it touches one to where it
 * touches the other, as #towerseg_offset reads it: along C2 - C1 where
 * @p s is 1, along C1 - C2 where -1. The chord between the two points
 * where the tangents touch one circle does not */
static inline bool
arr_tangent_along(const Edge *e, int *s)
{
  const TangentPoint *a = e->ext->from, *b = e->ext->to;
  if (e->ext->centred || ! a || ! b || a->along || b->along || a->r1 != a->r2 ||
      b->r1 != a->r1 ||
      b->r2 != a->r1 || a->side != b->side || a->k == b->k ||
      a->c1x != b->c1x || a->c1y != b->c1y || a->c2x != b->c2x ||
      a->c2y != b->c2y)
    return false;
  *s = (a->k == 0) ? 1 : -1;
  return true;
}

/* The direction a half leaves its node in, as intervals */
static void
arr_half_direction(const Arr *a, const ArrHalf *h, uint32_t node, Ival *dx,
  Ival *dy)
{
  uint32_t j = h->edge;
  const Edge *e = &a->e[j];
  const ArrNode *nd = &a->nodes[node];
  int sl;
  if (arr_is_arc(e))
  {
    /* At a node no double holds, the box holding it */
    if (nd->tower)
      arr_arc_tangent(a, j, nd->bx, nd->by, dx, dy);
    else
      arr_arc_tangent(a, j, ival(nd->x), ival(nd->y), dx, dy);
  }
  else if (arr_tangent_along(e, &sl))
  {
    /* The common tangent of two circles of one radius runs along the line of
     * their centres */
    *dx = ival_sub(ival(e->ext->from->c2x), ival(e->ext->from->c1x));
    *dy = ival_sub(ival(e->ext->from->c2y), ival(e->ext->from->c1y));
    if (sl < 0)
    {
      *dx = ival_neg(*dx);
      *dy = ival_neg(*dy);
    }
  }
  else if (e->ext->from)
  {
    /* A segment between tangent points: the boxes of its two ends */
    const ArrNode *n0 = &a->nodes[a->start[j]];
    const ArrNode *n1 = &a->nodes[a->end[j]];
    *dx = ival_sub(n1->bx, n0->bx);
    *dy = ival_sub(n1->by, n0->by);
  }
  else
  {
    *dx = ival_sub(ival(e->x2), ival(e->x1));
    *dy = ival_sub(ival(e->y2), ival(e->y1));
  }
  if (! h->eout)
  {
    *dx = ival_neg(*dx);
    *dy = ival_neg(*dy);
  }
  return;
}

/* The half-plane of a direction: 0 for an angle in [0, pi), 1 for [pi, 2pi),
 * 2 where the intervals cannot tell */
static int
arr_half_plane(Ival dx, Ival dy)
{
  int sy = ival_sign(dy);
  if (sy == 1)
    return 0;
  if (sy == -1)
    return 1;
  if (sy == 0)
  {
    int sx = ival_sign(dx);
    return sx == 1 ? 0 : (sx == -1 ? 1 : 2);
  }
  return 2;
}

/* Return -1 where direction a comes before b counterclockwise from the
 * positive x axis, 1 where after, 2 where the intervals cannot tell */
static int
arr_turn_cmp(Ival ax, Ival ay, Ival bx, Ival by)
{
  int ha = arr_half_plane(ax, ay), hb = arr_half_plane(bx, by);
  if (ha == 2 || hb == 2)
    return 2;
  if (ha != hb)
    return ha < hb ? -1 : 1;
  int s = ival_sign(ival_cross(ax, ay, bx, by));
  if (s == 1)
    return -1;
  if (s == -1)
    return 1;
  return 2;
}

static MeetPoint arr_stretch_end(const Arr *a, uint32_t v, bool last);

/* Return how two halves of a vertex, or a half and the positive x axis
 * (NULL), are ordered counterclockwise from that axis: #arr_turn_cmp on the
 * intervals of their directions, and where those cannot tell, as for the
 * directions of an offset segment and the join arc tangent to it,
 * #edges_turn_cmp_axis and #edges_turn_cmp_exact, or at a node no double
 * holds and for the offset of an input arc, whose circle no double holds,
 * #edges_turn_cmp_meet, which asks the first itself */
static int
arr_half_cmp(const Arr *a, uint32_t v, const ArrHalf *h1, Ival d1x,
  Ival d1y, const ArrHalf *h2, Ival d2x, Ival d2y)
{
  int c = arr_turn_cmp(d1x, d1y, d2x, d2y);
  if (c != 2)
    return c;
  const ArrNode *nd = &a->nodes[v];
  const Edge *e1 = h1 ? &a->e[h1->edge] : NULL;
  const Edge *e2 = h2 ? &a->e[h2->edge] : NULL;
  bool ccw1 = h1 && a->ccw[h1->edge], ccw2 = h2 && a->ccw[h2->edge];
  bool out1 = h1 && h1->eout, out2 = h2 && h2->eout;
  /* A node no double holds is read in its tower */
  if (nd->tower)
  {
    MeetPoint at = arr_meet_point(&nd->meet);
    at.p = nd->meet.p; at.q = nd->meet.q;
    return edges_turn_cmp_meet(e1, ccw1, out1, e2, ccw2, out2, &at);
  }
  if ((e1 && arr_is_arc(e1) && e1->ext->offset) ||
      (e2 && arr_is_arc(e2) && e2->ext->offset))
  {
    MeetPoint end = arr_stretch_end(a, v, false);
    return edges_turn_cmp_meet(e1, ccw1, out1, e2, ccw2, out2, &end);
  }
  MeetPoint at = {0};
  at.kind = MEET_VERTEX;
  at.x = nd->x; at.y = nd->y;
  c = edges_turn_cmp_axis(e1, ccw1, out1, e2, ccw2, out2, &at);
  return (c != 2) ? c :
    edges_turn_cmp_exact(e1, ccw1, out1, e2, ccw2, out2, nd->x, nd->y);
}

/**
 * @brief Gather the halves of every node and order them counterclockwise
 */
static ArrangeStatus
arr_order_nodes(Arr *a)
{
  uint32_t nn = a->nnodes;
  a->hoff = palloc0(sizeof(uint32_t) * (nn + 1));
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    a->hoff[a->pieces[k].from + 1]++;
    a->hoff[a->pieces[k].to + 1]++;
  }
  for (uint32_t v = 0; v < nn; v++)
    a->hoff[v + 1] += a->hoff[v];
  a->halves = palloc(sizeof(ArrHalf) * Max(a->hoff[nn], 1u));
  uint32_t *fill = palloc(sizeof(uint32_t) * Max(nn, 1u));
  memcpy(fill, a->hoff, sizeof(uint32_t) * nn);
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    a->halves[fill[a->pieces[k].from]++] = arr_half_of(a, k, true);
    a->halves[fill[a->pieces[k].to]++] = arr_half_of(a, k, false);
  }
  pfree(fill);
  for (uint32_t v = 0; v < nn; v++)
  {
    ArrHalf *h = &a->halves[a->hoff[v]];
    uint32_t deg = a->hoff[v + 1] - a->hoff[v];
    if (deg <= 2)
      continue;
    const ArrNode *nd = &a->nodes[v];
    if (nd->cross >= 0 && ! nd->merged)
    {
      /* A crossing: the two pieces of each edge, ordered by the side the
       * second edge crosses the first from */
      const ArrCross *c = &a->cross[nd->cross];
      if (deg != 4)
        return ARR_TURN;
      ArrHalf ao = {0, true, 0, true}, ai = ao, bo = ao, bi = ao;
      int found = 0;
      for (uint32_t k = 0; k < 4; k++)
      {
        uint32_t edge = a->pieces[h[k].piece].edge;
        if (edge == c->a)
        {
          if (h[k].out) ao = h[k]; else ai = h[k];
          found |= h[k].out ? 1 : 2;
        }
        else if (edge == c->b)
        {
          if (h[k].out) bo = h[k]; else bi = h[k];
          found |= h[k].out ? 4 : 8;
        }
      }
      if (found != 15)
        return ARR_TURN;
      if (c->sign > 0)
      {
        h[0] = ao; h[1] = bo; h[2] = ai; h[3] = bi;
      }
      else
      {
        h[0] = ao; h[1] = bi; h[2] = ai; h[3] = bo;
      }
      continue;
    }
    /* A vertex several edges pass through: by their directions */
    Ival *dx = palloc(sizeof(Ival) * deg), *dy = palloc(sizeof(Ival) * deg);
    for (uint32_t k = 0; k < deg; k++)
      arr_half_direction(a, &h[k], v, &dx[k], &dy[k]);
    for (uint32_t k = 1; k < deg; k++)
      for (uint32_t m = k; m > 0; m--)
      {
        int c = arr_half_cmp(a, v, &h[m - 1], dx[m - 1], dy[m - 1], &h[m],
          dx[m], dy[m]);
        if (c == 2)
        {
          pfree(dx); pfree(dy);
          return ARR_TURN;
        }
        if (c < 0)
          break;
        ArrHalf th = h[m]; h[m] = h[m - 1]; h[m - 1] = th;
        Ival tx = dx[m]; dx[m] = dx[m - 1]; dx[m - 1] = tx;
        Ival ty = dy[m]; dy[m] = dy[m - 1]; dy[m - 1] = ty;
      }
    pfree(dx); pfree(dy);
  }
  return ARR_ANSWERED;
}

/*
 * The winding number of a piece rises by the weight of its edge from its
 * right to its left, the side the curves wind around -- by one where a single
 * curve runs along it (#arr_weight) -- so each piece is labelled by either
 * side, and a node passes its labels around it: turning counterclockwise past
 * a half leaving the node crosses its piece from right to left, past one
 * arriving from left to right.
 */

/* Label a piece by the winding number on its right; false where it carries
 * another */
static bool
arr_label(const Arr *a, ArrPiece *p, int right)
{
  if (p->right != INT_MIN)
    return p->right == right;
  p->right = right;
  p->left = right + arr_piece_weight(a, p);
  return true;
}

/* The winding number of the sector after the k-th half of a node */
static inline int
arr_sector_after(const ArrPiece *p, const ArrHalf *h)
{
  return h->out ? p->left : p->right;
}

/**
 * @brief Pass the labels around a node from a piece of it that carries one
 */
static bool
arr_label_node(Arr *a, uint32_t v, uint32_t *queue, uint32_t *qn,
  bool *queued)
{
  ArrHalf *h = &a->halves[a->hoff[v]];
  uint32_t deg = a->hoff[v + 1] - a->hoff[v];
  uint32_t k0 = UINT32_MAX;
  for (uint32_t k = 0; k < deg && k0 == UINT32_MAX; k++)
    if (a->pieces[h[k].piece].right != INT_MIN)
      k0 = k;
  if (k0 == UINT32_MAX)
    return true;
  int w = arr_sector_after(&a->pieces[h[k0].piece], &h[k0]);
  for (uint32_t s = 1; s <= deg; s++)
  {
    const ArrHalf *hk = &h[(k0 + s) % deg];
    ArrPiece *p = &a->pieces[hk->piece];
    /* The sector before this half is w: its right where it leaves, its left
     * where it arrives */
    if (! arr_label(a, p, hk->out ? w : w - arr_piece_weight(a, p)))
      return false;
    w = arr_sector_after(p, hk);
    uint32_t other = hk->out ? p->to : p->from;
    if (! queued[other])
    {
      queued[other] = true;
      queue[(*qn)++] = other;
    }
  }
  return true;
}

/*
 * The rightmost point of the pieces of a component, where the side facing
 * the positive x axis is the outside of the component: an input vertex, or
 * the point of an arc's circle furthest along x where the arc passes it.
 */
typedef struct
{
  bool on_arc;        /**< The rightmost point is interior to an arc */
  uint32_t node;      /**< Else the vertex */
  uint32_t piece;     /**< The arc piece holding it */
  Ival x;
  uint32_t edge;      /**< The edge of that arc, a member's for a chain */
  bool agree;         /**< Whether that member runs the way of its chain */
  uint32_t npiece;    /**< The chain the vertex lies within, and the member */
  uint32_t member;    /**< arriving there, UINT32_MAX for a node of pieces */
} ArrExtreme;

/* Return how the points of the circles of two centred arcs furthest along x
 * compare, cx + r against cx + r, decided exactly: -1, 0 or 1 */
static int
arr_centred_right_cmp(const Edge *p, const Edge *q)
{
  /* An offset holds its circle in a tower (#tower_circles_right_cmp) */
  if (p->ext->offset || q->ext->offset)
    return tower_circles_right_cmp(p, q);
  const double t[4] = {p->ext->cx, p->ext->radius, - q->ext->cx, - q->ext->radius};
  ExactSum sum;
  exact_sum_set(&sum, t, 4);
  PolyTerm term = {1.0, 1, {0}};
  return polynomial_sign_exact(&sum, &term, 1);
}

/* Return the side of the centre C of the circle of an arc a height y lies
 * on, sign(C.y - y), decided exactly: on the centre given for a centred
 * arc, by #arc_centre_y_side on the circle the points of any other fix, and
 * for an offset as the side of its circle's horizontal line a point at
 * height y lies on, negated; 2 where three collinear points fix no circle */
static int
arr_arc_centre_y_side(const Edge *e, double y)
{
  if (e->ext->offset)
  {
    /* The side of y = cy a point at height y lies on, negated */
    int s = arr_vertex_circle_side(e, e->ext->cx, y, false, 0);
    return (s == 2) ? 2 : - s;
  }
  if (e->ext->centred)
    return (e->ext->cy > y) - (e->ext->cy < y);
  return arc_centre_y_side(e, y);
}

/* Return 1 where the piece of an arc holds the point of its circle furthest
 * along x, 0 where it does not, 2 where the intervals cannot tell */
static int
arr_piece_holds_right(const Arr *a, const ArrPiece *p, Ival *x)
{
  uint32_t j = p->edge;
  const Edge *e = &a->e[j];
  Ival r = ival_sqrt(a->cr2[j]);
  Ival px = ival_add(a->ccx[j], r), py = a->ccy[j];
  *x = px;
  int on = arr_on_arc(a, j, px, py);
  if (on != 1)
    return on;
  /* Within the edge: between the positions of the piece's two ends */
  Ival pos = arr_arc_position(e, a->ccx[j], a->ccy[j], px, py);
  if (pos.lo > p->pfrom.hi && pos.hi < p->pto.lo)
    return 1;
  if (pos.hi < p->pfrom.lo || pos.lo > p->pto.hi)
    return 0;
  return 2;
}

/**
 * @brief Return the side of the horizontal line y = @p py a node lies on:
 * -1 below, 0 on it, 1 above, 2 where it is not told
 * @details A vertex is read off its coordinates. A crossing of segments P and
 * Q lies at P1 + t (P2 - P1) with t = ((Q1 - P1) x S) / (R x S), R = P2 - P1
 * and S = Q2 - Q1, so its height less @p py has the sign of R x S times
 * (P1y - py) (R x S) + Ry ((Q1 - P1) x S), a polynomial of degree three in
 * differences of the doubles of the two segments, whose sign is decided
 * exactly (#polynomial_sign_exact)
 */
static int
arr_node_side(const Arr *a, uint32_t v, double py)
{
  const ArrNode *nd = &a->nodes[v];
  if (nd->vertex)
    return (nd->y > py) - (nd->y < py);
  /* Clear of the line by the intervals holding it: a crossing with an arc,
   * whose height no polynomial below decides, as much as any other */
  if (nd->by.lo > py)
    return 1;
  if (nd->by.hi < py)
    return -1;
  if (nd->tower)
  {
    MeetPoint at = arr_meet_point(&nd->meet);
    at.p = nd->meet.p; at.q = nd->meet.q;
    return meet_point_y_side(&at, py);
  }
  const Edge *p = nd->xp, *q = nd->xq;
  if (! p || arr_is_arc(p) || arr_is_arc(q) || nd->xsign == 0)
    return 2;
  /* The exact sums: P1y - py, Rx, Ry, Sx, Sy, Q1x - P1x, Q1y - P1y */
  double t[7][2] = {
    {p->y1, -py}, {p->x2, -p->x1}, {p->y2, -p->y1}, {q->x2, -q->x1},
    {q->y2, -q->y1}, {q->x1, -p->x1}, {q->y1, -p->y1}};
  ExactSum sums[7];
  for (int k = 0; k < 7; k++)
    exact_sum_set(&sums[k], t[k], 2);
  /* (P1y - py) (Rx Sy - Ry Sx) + Ry ((Q1x - P1x) Sy - (Q1y - P1y) Sx) */
  PolyTerm terms[4] = {
    {1.0, 3, {0, 1, 4, 0}}, {-1.0, 3, {0, 2, 3, 0}},
    {1.0, 3, {2, 5, 4, 0}}, {-1.0, 3, {2, 6, 3, 0}}};
  return nd->xsign * polynomial_sign_exact(sums, terms, 4);
}

/* Whether node v, an end of a piece of the centred arc e, is the point of
 * its circle furthest along -x other than where the circle starts: on the
 * circle at the height of its centre, left of it, the side of the line
 * y = cy decided exactly as #arr_node_circle_right decides it; 2 where it
 * is not told */
static int
arr_node_circle_left(const Arr *a, uint32_t v, const Edge *e)
{
  const ArrNode *nd = &a->nodes[v];
  if (nd->origin || ! (nd->bx.hi < arr_circle_xival(e).lo))
    return 0;
  if (nd->vertex)
    return e->ext->offset ? arr_vertex_circle_side(e, nd->x, nd->y, false, 0) == 0 :
      nd->y == e->ext->cy;
  if (! nd->tower)
    return 0;
  MeetPoint at = arr_meet_point(&nd->meet);
  at.p = nd->meet.p; at.q = nd->meet.q;
  int s = meet_point_circle_side(&at, e, false, 0);
  return (s == 2) ? 2 : (s == 0);
}

static bool arr_node_circle_right(const Arr *a, uint32_t v,
  const Edge *e);

/**
 * @brief Count a crossing of a piece by the ray from a point along the
 * positive x axis
 * @details A crossing adds to @p w the weight of the piece's edge
 * (#arr_weight) where the piece runs upward in the sense of its edge, minus
 * it where it runs downward, and to @p c one. A segment piece is read by the
 * half-open rule: it is crossed where one of its ends lies above the ray and
 * the other does not (#arr_node_side), right of the point where the point
 * lies left of a rising edge or right of a falling one, all of it decided
 * exactly, so a ray through an end of a piece or along a piece is counted
 * like any other
 * @return false where a side is not told, or the point lies on the piece,
 * or the intervals cannot tell where the ray meets an arc
 */
static bool
arr_piece_ray(const Arr *a, const ArrPiece *p, Ival px, double py, int *w,
  int *c)
{
  /* A piece whose edge's box lies above or below the ray, or left of the
   * point, keeps clear of it: the box only admits the pieces asked. Nor
   * does linework, which winds around nothing (#arr_weight) */
  const double *b = a->box[p->edge];
  if (b[3] < py || b[2] > py || b[1] < px.lo || arr_piece_weight(a, p) == 0)
    return true;
  const Edge *e = &a->e[p->edge];
  if (! arr_is_arc(e))
  {
    if (px.lo != px.hi)
      return false;
    /* The piece runs from p->from to p->to in the sense of its edge */
    int sf = arr_node_side(a, p->from, py), st = arr_node_side(a, p->to, py);
    if (sf == 2 || st == 2)
      return false;
    bool below_from = sf <= 0, below_to = st <= 0;
    if (below_from == below_to)
      return true;
    bool up = below_from;
    int side = e->ext->from ? towerseg_side(e, px.lo, py) :
      cross_product_sign(e->x1, e->y1, e->x2, e->y2, e->x1, e->y1, px.lo,
        py);
    if (side == 2)
      return false;
    if (side == 0)
      return false;
    if (up ? side < 0 : side > 0)
      return true;
    *w += up ? arr_piece_weight(a, p) : -arr_piece_weight(a, p);
    (*c)++;
    return true;
  }
  /* An arc: the points of its circle at height py, right of the point and
   * within the piece */
  uint32_t j = p->edge;
  Ival dy = ival_sub(ival(py), a->ccy[j]);
  Ival h2 = ival_sub(a->cr2[j], ival_mul(dy, dy));
  int sh = ival_sign(h2);
  /* For a centred arc the sign of r^2 - (py - cy)^2 is that of the side of
   * its circle (cx, py) lies on, decided exactly: a ray touching the circle
   * at its top or bottom crosses nothing */
  /* An offset holds its circle in a tower: a ray the intervals cannot place
   * against it is not told, and another ray is asked */
  if (e->ext->offset && (sh == 2 || sh == 0))
    return false;
  if (sh == 2 && e->ext->centred)
    sh = arc_circle_side(e, e->ext->cx, py);
  if (sh == 0 && e->ext->centred)
  {
    /* The ray touches the circle at its top or bottom, (cx, py). The
     * half-open rule reads the ray as passing just above a point on it, as
     * for the ends of a segment: above the top it misses the circle, and
     * just above the bottom it crosses the circle on either side of it, so
     * a piece holding the bottom within it is crossed twice, up and down,
     * which leaves the count even and the winding number as it is, while a
     * piece starting at the bottom is crossed once, rising from it, and one
     * ending there once, falling into it */
    if (py > e->ext->cy)
      return true;
    /* The bottom stands a quarter of a turn from the start of a
     * counterclockwise circle and three quarters from that of a clockwise
     * one (#arr_stretch_box): an end whose position keeps clear of it is
     * not there */
    double bottom = a->ccw[p->edge] ? 1.0 : 3.0;
    if ((p->pfrom.hi < bottom || p->pfrom.lo > bottom) &&
        (p->pto.hi < bottom || p->pto.lo > bottom))
      return true;
    int sf = arr_node_side(a, p->from, py), st = arr_node_side(a, p->to, py);
    if (sf == 2 || st == 2)
      return false;
    if ((sf != 0) == (st != 0))
      return true;
    if (px.lo != px.hi)
      return false;
    if (e->ext->cx == px.lo)
      return false;
    if (e->ext->cx < px.lo)
      return true;
    bool up = (sf == 0);
    *w += up ? arr_piece_weight(a, p) : -arr_piece_weight(a, p);
    (*c)++;
    return true;
  }
  if (sh == -1)
    return true;
  if (sh != 1)
    return false;
  Ival hx = ival_sqrt(h2);
  /* Whether the ray runs along y = cy, through the two points of a centred
   * arc furthest along -x and along x */
  bool level = e->ext->centred && (e->ext->offset ?
    arr_vertex_circle_side(e, e->ext->cx, py, false, 0) == 0 :
    py == e->ext->cy);
  for (int side = -1; side <= 1; side += 2)
  {
    Ival qx = ival_add(a->ccx[j], side < 0 ? ival_neg(hx) : hx);
    /* Within the piece, asked first: a point of the circle off the arc or
     * off the piece is passed over wherever it stands against the point,
     * as where the point lies on another piece of the edge */
    int onarc = arr_on_arc(a, j, qx, ival(py));
    if (onarc == 0)
      continue;
    /* The start of a centred arc, (cx - r, cy) exactly, met by a ray along
     * y = cy: a point of the circle like any other, which no edge but this
     * one passes through, read on the piece leaving it */
    bool start = level && side < 0;
    if (start && a->nodes[p->from].origin != arr_edge_ref(a, j))
    {
      /* A piece ending there where the circle does not start, as the round
       * join of a buffer whose offset runs along x = cx - r, is read by the
       * half-open rule, as the end of a segment: crossed where it lies
       * above the ray, leaving the point upward, a clockwise circle from
       * its start, or reaching it from above, a counterclockwise one at
       * its end */
      int at = arr_node_circle_left(a, a->ccw[j] ? p->to : p->from, e);
      if (at == 2)
        return false;
      if (! at)
        continue;
    }
    /* The point of a centred arc furthest along x, (cx + r, cy), met by a ray
     * along y = cy at an end of the piece, is read by the half-open rule too:
     * crossed on the piece lying above the ray, which starts there on a
     * counterclockwise circle and ends there on a clockwise one, and on no
     * other */
    bool last = false;
    if (level && side > 0)
    {
      last = arr_node_circle_right(a, a->ccw[j] ? p->from : p->to, e);
      if (! last && arr_node_circle_right(a, a->ccw[j] ? p->to : p->from, e))
        continue;
    }
    bool end = start || last;
    Ival pos = arr_arc_position(e, a->ccx[j], a->ccy[j], qx, ival(py));
    if (! end && onarc == 1 &&
        (pos.hi < p->pfrom.lo || pos.lo > p->pto.hi))
      continue;
    int right = ival_sign(ival_sub(qx, px));
    if (right == 2 || right == 0)
      return false;
    if (right < 0)
      continue;
    if (onarc == 2)
      return false;
    if (! end && ! (pos.lo > p->pfrom.hi && pos.hi < p->pto.lo))
      return false;
    /* Upward on the right of a counterclockwise circle */
    bool up = (side > 0) == a->ccw[j];
    *w += up ? arr_piece_weight(a, p) : -arr_piece_weight(a, p);
    (*c)++;
  }
  return true;
}

/* Count the crossings of a piece by a ray as #arr_piece_ray counts them,
 * member by member for a chain */
static bool
arr_piece_ray_all(const Arr *a, const ArrPiece *p, Ival px, double py,
  int *w, int *c)
{
  if (p->chain == UINT32_MAX)
    return arr_piece_ray(a, p, px, py, w, c);
  const double *b = a->chbox[p->chain];
  if (b[3] < py || b[2] > py || b[1] < px.lo)
    return true;
  uint32_t n = arr_piece_nmembers(a, p);
  for (uint32_t k = 0; k < n; k++)
  {
    ArrPiece q;
    arr_piece_member(a, p, k, &q);
    if (! arr_piece_ray(a, &q, px, py, w, c))
      return false;
  }
  return true;
}

/**
 * @brief Return the winding number of the region around a point, counted by
 * the labelled pieces a ray from it along the positive x axis crosses
 * (#arr_piece_ray)
 * @details A component is made of whole rings, each of which winds around
 * no point outside its box, so a component whose box keeps clear of the
 * point adds nothing to the winding number and none of its pieces is asked
 * @return false where the intervals cannot tell a crossing
 */
static bool
arr_winding_at(const Arr *a, const uint32_t *cpieces, const uint32_t *coff,
  const double (*cbox)[4], uint32_t ncomp, Ival px, double py, int *w)
{
  *w = 0;
  int c = 0;
  for (uint32_t m = 0; m < ncomp; m++)
  {
    /* A component whose box keeps clear of the point is passed over whole */
    const double *cb = cbox[m];
    if (cb[3] < py || cb[2] > py || cb[1] < px.lo || cb[0] > px.hi)
      continue;
    for (uint32_t k = coff[m]; k < coff[m + 1]; k++)
    {
      const ArrPiece *p = &a->pieces[cpieces[k]];
      /* The box test of #arr_piece_ray, read here before the call */
      const double *b = arr_piece_box(a, p);
      if (b[3] < py || b[2] > py || b[1] < px.lo)
        continue;
      if (! arr_piece_ray_all(a, p, px, py, w, &c))
        return false;
    }
  }
  return true;
}

/**
 * @brief Return the winding number around an input vertex of the edges of the
 * other components than its own, counted edge by edge and exactly
 * @details The ray from the vertex along the positive x axis crosses a
 * segment as #point_segm_ray_parity tells it, and an arc where it crosses its
 * chord or where the part of the disc the two bound holds the vertex, not
 * both (#point_arc_ray_parity): the first turns around the vertex as the
 * chord runs, up or down, the second as the arc turns. Every point is moved
 * alike there, so the crossings add up along each ring. The circle of an arc
 * is read off its input points, where the intervals of #arr_winding_at place
 * no point of a circle whose centre lies far beyond the arc
 * @param[in] a Arrangement
 * @param[in] comp,cn The nodes of the component of the vertex
 * @param[in] px,py The vertex
 * @param[out] w The winding number
 * @return false where the edges are stretches, an edge the ray may cross ends
 * at a tangent point or is an offset, or the vertex lies on the circle of a
 * centred arc
 */
static bool
arr_winding_edges(Arr *a, const uint32_t *comp, uint32_t cn, double px,
  double py, int *w)
{
  *w = 0;
  /* An end of a stretch may be a crossing, which no double holds */
  if (a->sup)
    return false;
  bool *own = palloc0(sizeof(bool) * a->nnodes);
  for (uint32_t c = 0; c < cn; c++)
    own[comp[c]] = true;
  const double p[2] = {px, py};
  bool result = true;
  for (uint32_t i = 0; i < a->n && result; i++)
  {
    const Edge *e = &a->e[i];
    const double *b = a->box[i];
    int32_t weight = arr_weight(a, i);
    if (b[3] < py || b[2] > py || b[1] < px || weight == 0 ||
        own[arr_node_rep(a, a->start[i])])
      continue;
    if (e->ext->from || e->ext->offset)
      result = false;
    else if (e->ext->centred)
    {
      int side = arc_circle_side(e, px, py);
      result = (side != 0);
      if (side > 0)
        *w += a->ccw[i] ? weight : - weight;
    }
    else
    {
      const double from[2] = {e->x1, e->y1}, to[2] = {e->x2, e->y2};
      bool chord = point_segm_ray_parity(p, from, to);
      if (chord)
        *w += (e->y2 > e->y1) ? weight : - weight;
      if (arr_is_arc(e))
      {
        ExactArc arc;
        exact_arc_from_edge(e, &arc);
        if (point_arc_ray_parity(p, &arc) != chord)
          *w += a->ccw[i] ? weight : - weight;
      }
    }
  }
  pfree(own);
  return result;
}

/* Set @p x to two doubles whose sum is the x of node v, exactly: a vertex, or
 * a point on a line along y of the offsets or at a place along x their centres
 * give (#meet_point_x_sum); false where no two doubles are known to hold it */
static bool
arr_node_x_sum(const Arr *a, uint32_t v, double x[2])
{
  const ArrNode *nd = &a->nodes[v];
  if (nd->vertex)
  {
    x[0] = nd->x;
    x[1] = 0.0;
    return true;
  }
  if (! nd->tower)
    return false;
  MeetPoint mp = arr_meet_point(&nd->meet);
  return meet_point_x_sum(&mp, x);
}

/* Return how the x coordinates of two nodes compare, exactly: their order
 * along a horizontal segment pointing along the positive x axis
 * (#meets_order_exact); 2 where it cannot be told */
static int
arr_node_x_cmp(const Arr *a, uint32_t v, uint32_t w)
{
  const ArrNode *nv = &a->nodes[v], *nw = &a->nodes[w];
  /* Points no double holds, read in their towers, as a vertex and the
   * crossing of two segments of the input are (#meet_tower_build) */
  bool tv = nv->tower || nv->vertex ||
    (nv->xp && ! arr_is_arc(nv->xp) && ! arr_is_arc(nv->xq));
  bool tw = nw->tower || nw->vertex ||
    (nw->xp && ! arr_is_arc(nw->xp) && ! arr_is_arc(nw->xq));
  if ((nv->tower || nw->tower) && tv && tw)
  {
    /* Two x a sum of two doubles holds, compared as one exact sum */
    double xv[2], xw[2];
    if (arr_node_x_sum(a, v, xv) && arr_node_x_sum(a, w, xw))
    {
      const double t[4] = {xv[0], xv[1], - xw[0], - xw[1]};
      ExactSum s;
      exact_sum_set(&s, t, 4);
      const PolyTerm terms[1] = {{1.0, 1, {0}}};
      return polynomial_sign_exact(&s, terms, 1);
    }
    ArrMeet mv = arr_node_meet(a, v), mw = arr_node_meet(a, w);
    MeetPoint pv = arr_meet_point(&mv), pw = arr_meet_point(&mw);
    pv.p = mv.p; pv.q = mv.q;
    pw.p = mw.p; pw.q = mw.q;
    return meets_x_cmp(&pv, &pw);
  }
  if (! nv->vertex && (nv->tower || ! nv->xp || arr_is_arc(nv->xp)))
    return 2;
  if (! nw->vertex && (nw->tower || ! nw->xp || arr_is_arc(nw->xp)))
    return 2;
  Edge h;
  memset(&h, 0, sizeof(Edge));
  h.ext = EDGE_NO_EXT;
  h.etype = EDGE_LINESEG;
  h.x1 = nv->x; h.y1 = h.y2 = nv->y;
  h.x2 = nv->x + ival_fmax(1.0, fabs(nv->x));
  ArrMeet mv = arr_node_meet(a, v), mw = arr_node_meet(a, w);
  MeetPoint pv = arr_meet_point(&mv), pw = arr_meet_point(&mw);
  return meets_order_exact(&h, false, &pv, &pw);
}

/**
 * @brief Return the rightmost point of the pieces of a component, false where
 * the intervals cannot tell which point lies furthest right
 * @details A vertex, or the point of an arc's circle furthest along x where
 * the arc passes it (#arr_piece_holds_right)
 * @param[in] a Arrangement
 * @param[in] comp,cn The nodes of the component
 * @param[out] out Its rightmost point
 */
/* Whether node v, an end of a piece of the centred arc e, is the point of
 * its circle furthest along x: on the circle at the height of its centre,
 * right of it, the side of the line y = cy decided exactly as
 * #arr_node_side decides it */
static bool
arr_node_circle_right(const Arr *a, uint32_t v, const Edge *e)
{
  const ArrNode *nd = &a->nodes[v];
  if (nd->origin || ! (nd->bx.lo > arr_circle_xival(e).hi))
    return false;
  if (nd->vertex)
    return e->ext->offset ? arr_vertex_circle_side(e, nd->x, nd->y, false, 0) == 0 :
      nd->y == e->ext->cy;
  if (! nd->tower)
    return false;
  MeetPoint at = arr_meet_point(&nd->meet);
  at.p = nd->meet.p; at.q = nd->meet.q;
  return meet_point_circle_side(&at, e, false, 0) == 0;
}

/* The sign of the x of node v less that of the point of the circle of the
 * centred arc or offset e furthest along x, cx + r: -1, 0 or 1, 2 where it
 * is not told; @p same tells whether the node is that point. A node no double
 * holds is read in its tower (#meet_point_x_side, #meet_point_y_side), a
 * vertex against the sum read with its rounding error (two-sum), as
 * #arr_node_circle_right reads the height */
static int
arr_node_right_x(const Arr *a, uint32_t v, const Edge *e, bool *same)
{
  const ArrNode *nd = &a->nodes[v];
  *same = false;
  if (nd->vertex && e->ext->offset)
  {
    int c = arr_vertex_circle_side(e, nd->x, nd->y, true, 1);
    if (c == 2)
      return 2;
    if (c == 0)
    {
      int y = arr_vertex_circle_side(e, nd->x, nd->y, false, 0);
      if (y == 2)
        return 2;
      *same = (y == 0);
    }
    return c;
  }
  if (nd->vertex)
  {
    double s = e->ext->cx + e->ext->radius;
    double bv = s - e->ext->cx;
    double err = (e->ext->cx - (s - bv)) + (e->ext->radius - bv);
    int c = (nd->x > s) ? 1 : (nd->x < s) ? -1 :
      ((err > 0.0) ? -1 : (err < 0.0) ? 1 : 0);
    *same = (c == 0 && nd->y == e->ext->cy);
    return c;
  }
  if (! nd->tower)
    return 2;
  MeetPoint at = arr_meet_point(&nd->meet);
  at.p = nd->meet.p; at.q = nd->meet.q;
  int c = meet_point_circle_side(&at, e, true, 1);
  if (c == 2)
    return 2;
  if (c == 0)
  {
    int y = meet_point_circle_side(&at, e, false, 0);
    if (y == 2)
      return 2;
    *same = (y == 0);
  }
  return c;
}

static int arr_node_circle_side(const ArrNode *nd, const Edge *circle,
  bool alongx, int sr);

/* Where node v of the circle of centred arc j stands against the point of
 * that circle furthest along x, (cx + r, cy), walked in the sense of the arc
 * from its start, the point furthest along -x: -1 before it, 1 after it, 0
 * at it, 2 where it is not told. Counterclockwise the walk runs below the
 * line y = cy before it and above after it, clockwise the other way, so the
 * side of that line decides, exactly as #arr_node_side decides it; the
 * start of the arc stands before every point and after it as its end */
static int
arr_node_right_order(const Arr *a, uint32_t j, uint32_t v, bool start,
  Ival pos)
{
  const ArrNode *nd = &a->nodes[v];
  const Edge *e = &a->e[j];
  if (nd->origin && nd->origin == arr_edge_ref(a, j))
    return start ? -1 : 1;
  int s;
  if (nd->vertex && e->ext->offset)
  {
    s = arr_vertex_circle_side(e, nd->x, nd->y, false, 0);
    if (s == 2)
      return 2;
  }
  else if (nd->vertex)
    s = (nd->y > e->ext->cy) - (nd->y < e->ext->cy);
  else if (nd->tower)
  {
    MeetPoint at = arr_meet_point(&nd->meet);
    at.p = nd->meet.p; at.q = nd->meet.q;
    s = meet_point_circle_side(&at, e, false, 0);
    if (s == 2)
      return 2;
  }
  else
    return 2;
  /* On the line, a point of the circle other than its start is the point
   * furthest along x, or else the point furthest along -x ending a stretch
   * there without the circle starting there, before that point at the
   * start of a piece and after it at the end, as its position along the
   * circle tells (#arr_end_position) */
  if (s == 0)
  {
    Ival cx = arr_circle_xival(e);
    if (nd->bx.lo > cx.hi)
      return 0;
    if (nd->bx.hi < cx.lo)
      return (pos.hi < 2.0) ? -1 : ((pos.lo > 2.0) ? 1 : 2);
    /* On a circle as small as the rounding of its centre, as the offset of an
     * arc whose radius is next to the distance, the intervals hold both sides
     * of the centre, and the side is decided exactly */
    int sx = arr_node_circle_side(nd, e, true, 0);
    if (sx == 1)
      return 0;
    if (sx == -1)
      return start ? -1 : 1;
    return 2;
  }
  return a->ccw[j] ? (s < 0 ? -1 : 1) : (s > 0 ? -1 : 1);
}

/* Whether the piece of a centred arc holds the point of its circle furthest
 * along x strictly within it, decided exactly by the order of its ends
 * against that point (#arr_node_right_order): 1, 0, or 2 where it is not
 * told */
static int
arr_piece_holds_right_exact(const Arr *a, const ArrPiece *p)
{
  int f = arr_node_right_order(a, p->edge, p->from, true, p->pfrom);
  int t = arr_node_right_order(a, p->edge, p->to, false, p->pto);
  if (f == 2 || t == 2)
    return 2;
  return (f < 0 && t > 0) ? 1 : 0;
}

/* Set the rightmost point of a component within the arc of piece @p p,
 * piece @p piece of the arrangement or a member of that chain */
static inline void
arr_extreme_on_arc(ArrExtreme *ex, uint32_t piece, const ArrPiece *p,
  bool agree, Ival x)
{
  ex->on_arc = true;
  ex->piece = piece;
  ex->edge = p->edge;
  ex->agree = agree;
  ex->x = x;
  return;
}

/* The circle of an input arc in an edge of its own (#arc_edge_input_circle) */
static void
arr_input_circle(const Edge *arc, Edge *circle, EdgeExt *ext)
{
  *circle = *arc;
  *ext = *arc->ext;
  circle->ext = ext;
  arc_edge_input_circle(circle);
  return;
}

/* The circle of the arc holding the rightmost point of a component: the arc
 * itself where it is centred, else the circle of its input points, written to
 * @p circle */
static const Edge *
arr_extreme_circle(const Arr *a, const ArrExtreme *ex, Edge *circle,
  EdgeExt *ext)
{
  const Edge *e = &a->e[ex->edge];
  if (e->ext->centred)
    return e;
  arr_input_circle(e, circle, ext);
  return circle;
}

/* Set intervals holding the point of the circle of arc @p j on the normal of
 * a chord (dx, dy) of it, C + r n, right of the chord or left of it; false
 * where the intervals do not hold it */
static bool
arr_arc_chord_normal_point(const Arr *a, uint32_t j, Ival dx, Ival dy,
  bool right, Ival *x, Ival *y)
{
  Ival d2 = ival_dot(dx, dy, dx, dy);
  if (ival_sign(d2) != 1)
    return false;
  Ival h = ival_sqrt(ival_div(a->cr2[j], d2));
  if (! right)
    h = ival_neg(h);
  *x = ival_add(a->ccx[j], ival_mul(h, dy));
  *y = ival_sub(a->ccy[j], ival_mul(h, dx));
  return true;
}

/* Set intervals holding point @p k of an edge that is no centred arc, one
 * within it: the middle of an arc, C + r n with n the normal of its chord on
 * the side it stands on, or the middle, the first or the third quarter of a
 * segment; false where the edge has no such point, as one that is a stretch
 * of its edge or runs between two tangent points, of which its coordinates
 * do not state the ends */
static bool
arr_edge_inner_point(const Arr *a, uint32_t j, int k, Ival *x, Ival *y)
{
  const Edge *e = &a->e[j];
  if (a->sup || e->ext->centred || e->ext->from)
    return false;
  if (arr_is_arc(e))
  {
    if (k > 0)
      return false;
    if (! arr_arc_chord_normal_point(a, j,
          ival_sub(ival(e->ext->ex), ival(e->ext->sx)),
          ival_sub(ival(e->ext->ey), ival(e->ext->sy)),
          arc_chord_side(e) < 0, x, y))
      return false;
  }
  else
  {
    static const double at[3] = {0.5, 0.25, 0.75};
    *x = ival_add(ival(e->x1), ival_mul(ival(at[k]), ival_sub(ival(e->x2),
      ival(e->x1))));
    *y = ival_add(ival(e->y1), ival_mul(ival(at[k]), ival_sub(ival(e->y2),
      ival(e->y1))));
  }
  return isfinite(x->lo) && isfinite(x->hi) && isfinite(y->lo) &&
    isfinite(y->hi);
}

/* Whether the meeting recorded at a node is that of a segment or an arc and an
 * arc */
static inline bool
arr_node_met(const ArrNode *nd)
{
  return nd->meet.kind == MEET_SEGARC || nd->meet.kind == MEET_ARCARC;
}

/* Whether two edges touch at a node without crossing: there, unlike at a
 * crossing, a component may have its rightmost point */
static inline bool
arr_node_touch(const ArrNode *nd)
{
  return nd->tower && nd->meet.sigma == 0 && arr_node_met(nd);
}

/* The side of a line through the circle @p circle a vertex or a node where two
 * edges touch lies on, as #arr_vertex_circle_side gives it for a vertex */
static int
arr_node_circle_side(const ArrNode *nd, const Edge *circle, bool alongx,
  int sr)
{
  if (nd->vertex)
    return arr_vertex_circle_side(circle, nd->x, nd->y, alongx, sr);
  MeetPoint at = arr_meet_point(&nd->meet);
  return meet_point_circle_side(&at, circle, alongx, sr);
}

/* The meeting that states the point of a node exactly, false where none does:
 * #arr_node_meet reads a crossing of an arc in its tower alone */
static bool
arr_node_exact(const Arr *a, uint32_t v, ArrMeet *m)
{
  const ArrNode *nd = &a->nodes[v];
  if (nd->vertex || nd->tower || (nd->xp && ! arr_node_arc_crossing(nd)))
    *m = arr_node_meet(a, v);
  else if (arr_node_met(nd))
    *m = nd->meet;
  else
    return false;
  return true;
}

/* The side of the centre of the circle of input arc j node v lies on along y,
 * or along x with @p alongx: 1 above or right of it, -1 below or left, 0 at it,
 * 2 where it is not told (#arr_arc_centre_y_side) */
static int
arr_node_centre_side(const Arr *a, uint32_t j, uint32_t v, bool alongx)
{
  if (a->nodes[v].vertex && ! alongx)
  {
    int side = arr_arc_centre_y_side(&a->e[j], a->nodes[v].y);
    return (side == 2) ? 2 : - side;
  }
  ArrMeet m;
  if (! arr_node_exact(a, v, &m))
    return 2;
  EdgeExt ext;
  Edge circle;
  arr_input_circle(&a->e[j], &circle, &ext);
  MeetPoint at = arr_meet_point(&m);
  return meet_point_circle_side(&at, &circle, alongx, 0);
}

/* Whether piece @p p of an input arc holds the point R of its circle furthest
 * along x, at @p x, told by the sides of the centre its two ends lie on: 1
 * where it does, 0 where not, 2 where it is not told
 * An arc turning counterclockwise runs toward +x below the centre and away
 * from it above, and one turning clockwise the other way. So a piece with an
 * end on either side holds R where it starts running toward +x, and one with
 * both on one side where its end lies against the way it starts from there:
 * it then goes around the rest of the circle. Where one end is not told, the
 * other tells where it lies within the intervals of R and right of the first.
 * At the height of the centre an end is R itself where it lies right of it,
 * which its node stands for, and left of it lies between the two sides: a
 * piece counts there with the side it runs into or comes from */
static int
arr_piece_sides_right(const Arr *a, const ArrPiece *p, Ival x)
{
  const ArrNode *na = &a->nodes[p->from], *nb = &a->nodes[p->to];
  bool ccw = a->ccw[p->edge];
  int sa = arr_node_centre_side(a, p->edge, p->from, false);
  int sb = arr_node_centre_side(a, p->edge, p->to, false);
  bool neara = na->bx.hi >= x.lo && na->bx.lo <= x.hi;
  bool nearb = nb->bx.hi >= x.lo && nb->bx.lo <= x.hi;
  if (sa == 0 || sb == 0)
  {
    int xa = sa ? 0 : arr_node_centre_side(a, p->edge, p->from, true);
    int xb = sb ? 0 : arr_node_centre_side(a, p->edge, p->to, true);
    if (xa == 1 || xb == 1)
      return 0;
    if (xa == -1)
      sa = ccw ? -1 : 1;
    if (xb == -1)
      sb = ccw ? 1 : -1;
  }
  bool tella = (sa == 1 || sa == -1), tellb = (sb == 1 || sb == -1);
  bool toward = (sa < 0) == ccw;
  if (tella && tellb)
  {
    if (sa != sb)
      return toward ? 1 : 0;
    ArrMeet ma, mb;
    int cmp = (nb->bx.lo > na->bx.hi) - (nb->bx.hi < na->bx.lo);
    if (cmp == 0 && arr_node_exact(a, p->from, &ma) &&
        arr_node_exact(a, p->to, &mb))
    {
      MeetPoint pa = arr_meet_point(&ma), pb = arr_meet_point(&mb);
      cmp = meets_x_cmp(&pb, &pa);
    }
    return (cmp == 0 || cmp == 2) ? 2 : ((cmp > 0) != toward);
  }
  if (tella && neara && na->bx.lo > nb->bx.hi)
    return toward ? 1 : 0;
  if (tellb && nearb && nb->bx.lo > na->bx.hi)
    return ((sb < 0) != ccw) ? 1 : 0;
  return 2;
}

/* Weigh node v for the rightmost point of a component, member k of chain
 * piece pc arriving there where v lies within a chain (#arr_chain), as
 * #arr_component_extreme weighs its nodes: false where it is not told */
static inline bool
arr_extreme_node(const Arr *a, uint32_t v, uint32_t pc, uint32_t k,
  ArrExtreme *ex)
{
  const ArrNode *nd = &a->nodes[v];
  /* Stretches end at crossings as well, which are told apart from the
   * others by their intervals and exactly where those overlap, as a touch
   * is; the start of a circle is its point furthest along -x, never the
   * rightmost */
  if ((! nd->vertex && ! a->sup && ! arr_node_touch(nd)) || nd->origin)
    return true;
  if (ex->node != UINT32_MAX && nd->bx.lo <= ex->x.hi)
  {
    if (nd->bx.hi < ex->x.lo || (nd->vertex &&
        a->nodes[ex->node].vertex && nd->x <= ex->x.lo))
      return true;
    int cmp = arr_node_x_cmp(a, v, ex->node);
    if (cmp == 2)
      return false;
    if (cmp <= 0)
      return true;
  }
  ex->node = v;
  ex->x = nd->bx;
  ex->npiece = pc;
  ex->member = k;
  return true;
}

/* Whether a node or an end of an input edge, a point at (x, y), may be the
 * point of a circle furthest along x, by the intervals of the two */
static inline bool
arr_near(Ival x, Ival y, Ival rx, Ival ry)
{
  return x.hi >= rx.lo && x.lo <= rx.hi && y.hi >= ry.lo && y.lo <= ry.hi;
}

/* Whether the point R of the circle of an input arc furthest along x, at @p x,
 * lies off a piece of the arc as it lies at the one end of the arc and the
 * piece reaches neither: the arc from that end to R, where it holds R, stays
 * within the intervals of R, which hold both, and so ends before the piece
 * starts */
static bool
arr_piece_past_right(const Arr *a, const ArrPiece *p, Ival x)
{
  const Edge *e = &a->e[p->edge];
  const ArrNode *na = &a->nodes[p->from], *nb = &a->nodes[p->to];
  Ival y = a->ccy[p->edge];
  bool start = arr_near(ival(e->ext->sx), ival(e->ext->sy), x, y);
  bool end = arr_near(ival(e->ext->ex), ival(e->ext->ey), x, y);
  return start != end && ! arr_near(na->bx, na->by, x, y) &&
    ! arr_near(nb->bx, nb->by, x, y);
}

/* Weigh the arc of piece @p p, piece @p piece of the arrangement or a member
 * of that chain running its way where @p agree, for the rightmost point of
 * a component, as #arr_component_extreme weighs its arcs */
static void
arr_extreme_arc(const Arr *a, const ArrPiece *p, uint32_t piece, bool agree,
  ArrExtreme *ex, Ival *tie, bool *tied)
{
  if (! arr_is_arc(&a->e[p->edge]))
    return;
  /* An arc whose box ends left of the rightmost point found holds no
   * point further right */
  if (a->box[p->edge][1] < ex->x.lo)
    return;
  Ival x;
  int holds = arr_piece_holds_right(a, p, &x);
  /* Where the intervals cannot tell, as at an end within a few units in
   * the last place of that point, the order of the ends tells; only
   * among stretches, whose ends compete with the arcs, as a piece ending
   * at that point leaves it to the node there */
  /* Where an end of an arc lies within the intervals of the point of its circle
   * furthest along x, as the round joins of a buffer start and end where
   * straight sides tangent to them leave them, the ends tell */
  if (holds == 2 && ! a->e[p->edge].ext->centred)
    holds = arr_piece_sides_right(a, p, x);
  if (holds == 2 && ! a->e[p->edge].ext->centred &&
      arr_piece_past_right(a, p, x))
    holds = 0;
  if (holds == 2 && a->sup && a->e[p->edge].ext->centred)
  {
    int h = arr_piece_holds_right_exact(a, p);
    if (h != 2)
      holds = h;
  }
  if (holds == 0)
    return;
  /* A vertex on the circle of the arc, an end of its edge, stands left
   * of the point of the circle furthest along x where the piece holds
   * that point strictly within it, however close the intervals put
   * them */
  const Edge *ae = &a->e[p->edge];
  const ArrNode *xn = (ex->node == UINT32_MAX) ? NULL :
    &a->nodes[ex->node];
  if (holds == 1 && ! ex->on_arc && xn && ! ae->ext->centred &&
      (arr_same(xn->x, xn->y, ae->x1, ae->y1) ||
       arr_same(xn->x, xn->y, ae->x2, ae->y2)))
  {
    arr_extreme_on_arc(ex, piece, p, agree, x);
    return;
  }
  if (holds == 1 && ex->on_arc && ae->ext->centred &&
      a->e[ex->edge].ext->centred &&
      x.hi >= ex->x.lo && x.lo <= ex->x.hi)
  {
    /* Two centred arcs holding the points of their circles furthest
     * along x, cx + r, compared exactly: either of two at one x has
     * nothing to its right, but at one point, the centres at one y,
     * the two circles touch, which no node records
     * (#arr_support_meets), and the larger lies outside the smaller,
     * so that its piece is the one the outside faces */
    const Edge *xe = &a->e[ex->edge];
    int order = arr_centred_right_cmp(ae, xe);
    int cy = (order == 0) ? arr_circles_cmp(ae, xe, false) : 1;
    int rc = (order == 0 && cy == 0) ? arr_circles_cmp(ae, xe, true) : 0;
    if (order == 2 || cy == 2 || rc == 2)
    {
      /* Not told, as for an offset whose tower cannot tell: a tie */
      *tie = *tied ? ival_hull(*tie, x) : x;
      *tied = true;
      return;
    }
    if (order > 0 || (order == 0 && cy == 0 && rc > 0))
      arr_extreme_on_arc(ex, piece, p, agree, x);
    return;
  }
  if (holds == 1 && ! ex->on_arc && ae->ext->centred && xn && xn->tower &&
      x.hi >= ex->x.lo && x.lo <= ex->x.hi)
  {
    /* The point of the circle furthest along x, cx + r, against a node
     * no double holds, compared exactly: the node keeps it where it
     * lies at least as far right */
    MeetPoint at = arr_meet_point(&xn->meet);
    at.p = xn->meet.p; at.q = xn->meet.q;
    int side = meet_point_circle_side(&at, ae, true, 1);
    if (side != 2)
    {
      if (side < 0)
      {
        arr_extreme_on_arc(ex, piece, p, agree, x);
      }
      return;
    }
  }
  if (holds == 1 && ! ex->on_arc && ae->ext->centred && xn && xn->vertex &&
      x.hi >= ex->x.lo && x.lo <= ex->x.hi)
  {
    /* The same against a vertex, as #arr_vertex_at_origin compares a
     * vertex with the point furthest along -x: cx + r against x, the
     * sum read with its rounding error (two-sum), so the sign of
     * (cx + r) - x is exact; the vertex keeps the point where it lies
     * at least as far right, nothing lying right of either */
    if (ae->ext->offset)
    {
      /* The side of the line x = cx + r the vertex lies on, in a tower */
      int side = arr_vertex_circle_side(ae, xn->x, xn->y, true, 1);
      if (side == 2)
      {
        *tie = *tied ? ival_hull(*tie, x) : x;
        *tied = true;
      }
      else if (side < 0)
        arr_extreme_on_arc(ex, piece, p, agree, x);
      return;
    }
    double s = ae->ext->cx + ae->ext->radius;
    double bv = s - ae->ext->cx;
    double err = (ae->ext->cx - (s - bv)) + (ae->ext->radius - bv);
    if (s > xn->x || (s == xn->x && err > 0.0))
      arr_extreme_on_arc(ex, piece, p, agree, x);
    return;
  }
  if (holds == 1 && ! ae->ext->centred && x.hi >= ex->x.lo &&
      x.lo <= ex->x.hi)
  {
    /* The point of an input arc furthest along x against a vertex, or
     * against that of another input arc, compared exactly on their
     * circles: of two at one x either has nothing to its right */
    int order = 2;
    EdgeExt ext, xext;
    Edge circle, xcircle;
    arr_input_circle(ae, &circle, &ext);
    if (ex->on_arc && ! a->e[ex->edge].ext->centred)
    {
      arr_input_circle(&a->e[ex->edge], &xcircle, &xext);
      order = arr_centred_right_cmp(&circle, &xcircle);
    }
    else if (! ex->on_arc && xn && (xn->vertex || arr_node_touch(xn)))
    {
      int side = arr_node_circle_side(xn, &circle, true, 1);
      order = (side == 2) ? 2 : - side;
    }
    if (order != 2)
    {
      if (order > 0)
        arr_extreme_on_arc(ex, piece, p, agree, x);
      return;
    }
  }
  if (holds == 2 || (x.hi >= ex->x.lo && x.lo <= ex->x.hi))
  {
    if (holds == 2 && x.hi < ex->x.lo)
      return;
    /* A centred arc ending at the point of its circle furthest along x
     * holds no point right of that node, which the nodes compete with
     * where they are stretches' ends; elsewhere a node no double holds
     * does not compete, so the arc stays */
    if (a->sup && ae->ext->centred && (arr_node_circle_right(a, p->from, ae) ||
        arr_node_circle_right(a, p->to, ae)))
      return;
    /* Not told from the point found so far, which a point further
     * right than both still settles */
    *tie = *tied ? ival_hull(*tie, x) : x;
    *tied = true;
    return;
  }
  if (x.lo > ex->x.hi)
    arr_extreme_on_arc(ex, piece, p, agree, x);
  return;
}

static bool
arr_component_extreme(const Arr *a, const uint32_t *comp, uint32_t cn,
  ArrExtreme *out)
{
  ArrExtreme ex = {false, UINT32_MAX, UINT32_MAX, {-INFINITY, -INFINITY},
    UINT32_MAX, true, UINT32_MAX, UINT32_MAX};
  bool told = true;
  for (uint32_t c = 0; c < cn && told; c++)
    told = arr_extreme_node(a, comp[c], UINT32_MAX, UINT32_MAX, &ex);
  /* The nodes within the chains leaving them, passed over whole where the
   * box of the chain ends left of the rightmost point found */
  for (uint32_t c = 0; c < cn && told && a->nchains > 0; c++)
    for (uint32_t k = a->hoff[comp[c]]; k < a->hoff[comp[c] + 1] && told;
         k++)
    {
      const ArrPiece *p = &a->pieces[a->halves[k].piece];
      if (! a->halves[k].out || p->chain == UINT32_MAX ||
          a->chbox[p->chain][1] < ex.x.lo)
        continue;
      uint32_t n = arr_piece_nmembers(a, p);
      for (uint32_t l = 0; l + 1 < n && told; l++)
      {
        uint32_t v = arr_chain_node(a, p, l);
        told = arr_extreme_node(a, v, a->halves[k].piece, l, &ex);
      }
    }
  if (! told)
  {
    *out = ex;
    return false;
  }
  Ival tie = {INFINITY, -INFINITY};
  bool tied = false;
  for (uint32_t c = 0; c < cn; c++)
  {
    uint32_t v = comp[c];
    for (uint32_t k = a->hoff[v]; k < a->hoff[v + 1]; k++)
    {
      if (! a->halves[k].out)
        continue;
      const ArrPiece *p = &a->pieces[a->halves[k].piece];
      /* An edge that is no arc, or whose box ends left of the rightmost
       * point found, holds no point further right */
      if (p->chain == UINT32_MAX ? (! arr_is_arc(&a->e[p->edge]) ||
            a->box[p->edge][1] < ex.x.lo) : a->chbox[p->chain][1] < ex.x.lo)
        continue;
      uint32_t n = arr_piece_nmembers(a, p);
      for (uint32_t l = 0; l < n; l++)
      {
        ArrPiece buf;
        const ArrPiece *q = arr_piece_at(a, p, l, &buf);
        bool agree = (p->chain == UINT32_MAX) ||
          a->chagree[a->choff[p->chain] + l];
        arr_extreme_arc(a, q, a->halves[k].piece, agree, &ex, &tie, &tied);
      }
    }
  }
  /* A point not told from the rightmost one */
  *out = ex;
  return ! (tied && tie.hi >= ex.x.lo);
}

static bool arr_piece_clear(const Arr *a, const ArrPiece *p, double lox,
  double hix, double loy, double hiy);
static bool arr_piece_clear_all(const Arr *a, const ArrPiece *p,
  double lox, double hix, double loy, double hiy);
static bool arr_point_clear(const Arr *a, double x, double y, Ival bx,
  Ival by, const uint32_t *lpieces, const uint32_t *loff,
  const double (*lbox)[4], uint32_t nl);

/**
 * @brief Return a point of a component the ray of #arr_winding_at may start
 * from, false where none can be given
 * @details The rightmost node where it is a vertex, else any vertex of the
 * component. A component of stretches may have none, every end of its
 * stretches a crossing, and neither may one of centred arcs, whose nodes are
 * crossings and the starts of the arcs: such a node is then read at its
 * coordinates, rounded once, which lie in the face of the pieces labelled
 * before the node lies in where none of them reaches the box holding both
 * (#arr_point_clear), as #arr_ring_within reads a ring
 * @param[in] a Arrangement
 * @param[in] comp,cn The nodes of the component
 * @param[in] node Its rightmost node
 * @param[in] lpieces,loff,lbox,nl The pieces of the components labelled
 * before, component by component, and the box of each
 * @param[out] px,py The point
 */
static bool
arr_component_ray_point(const Arr *a, const uint32_t *comp, uint32_t cn,
  uint32_t node, const uint32_t *lpieces, const uint32_t *loff,
  const double (*lbox)[4], uint32_t nl, double *px, double *py)
{
  /* A component of centred arcs alone holds no vertex, its rightmost point
   * interior to an arc */
  uint32_t v = (node == UINT32_MAX) ? comp[0] : node;
  for (uint32_t c = 0; c < cn && ! a->nodes[v].vertex; c++)
    if (a->nodes[comp[c]].vertex)
      v = comp[c];
  const ArrNode *nd = &a->nodes[v];
  *px = nd->x;
  *py = nd->y;
  if (nd->vertex)
    return true;
  if (arr_point_clear(a, nd->x, nd->y, nd->bx, nd->by, lpieces, loff, lbox,
      nl))
    return true;
  /* A node no double holds, whose box a piece before reaches: the box
   * narrowed exactly (#meet_point_bounds) may keep clear of it, which is
   * what tells a loop a few units in the last place across from the
   * components around it */
  if (! nd->tower)
    return false;
  MeetPoint at = arr_meet_point(&nd->meet);
  at.p = nd->meet.p; at.q = nd->meet.q;
  double x, y, box[4];
  if (! meet_point_bounds(&at, &x, &y, box))
    return false;
  if (! arr_point_clear(a, x, y, ival_out(box[0], box[1]),
      ival_out(box[2], box[3]), lpieces, loff, lbox, nl))
    return false;
  *px = x;
  *py = y;
  return true;
}

/**
 * @brief Return true where a point rounded once lies in the face of the
 * components labelled before that the exact point lies in: no piece of
 * theirs reaches the box holding both (#arr_piece_clear)
 * @param[in] a Arrangement
 * @param[in] x,y The point as rounded
 * @param[in] bx,by Intervals holding the exact point
 * @param[in] lpieces,loff,lbox,nl The pieces of the components labelled
 * before, component by component, and the box of each
 */
static bool
arr_point_clear(const Arr *a, double x, double y, Ival bx, Ival by,
  const uint32_t *lpieces, const uint32_t *loff, const double (*lbox)[4],
  uint32_t nl)
{
  double lox = ival_fmin(bx.lo, x), hix = ival_fmax(bx.hi, x);
  double loy = ival_fmin(by.lo, y), hiy = ival_fmax(by.hi, y);
  for (uint32_t m = 0; m < nl; m++)
  {
    /* A component whose box keeps clear of the box is passed over whole */
    const double *cb = lbox[m];
    if (cb[0] > hix || cb[1] < lox || cb[2] > hiy || cb[3] < loy)
      continue;
    for (uint32_t k = loff[m]; k < loff[m + 1]; k++)
    {
      const ArrPiece *p = &a->pieces[lpieces[k]];
      const double *b = arr_piece_box(a, p);
      if (b[0] > hix || b[1] < lox || b[2] > hiy || b[3] < loy)
        continue;
      if (! arr_piece_clear_all(a, p, lox, hix, loy, hiy))
        return false;
    }
  }
  return true;
}

/* Set @p w to the winding number of the components before at a point the
 * intervals @p bx and @p by hold, read from (@p x, @p y), the point rounded
 * once, where nothing of them passes between the two (#arr_point_clear);
 * false where it is not told (#arr_winding_at) */
static bool
arr_winding_clear(const Arr *a, double x, double y, Ival bx, Ival by,
  const uint32_t *cpieces, const uint32_t *coff, const double (*lbox)[4],
  uint32_t nlab, int *w)
{
  return arr_point_clear(a, x, y, bx, by, cpieces, coff, lbox, nlab) &&
    arr_winding_at(a, cpieces, coff, lbox, nlab, ival(x), y, w);
}

/* Set @p sufhi[m] to the greatest upper bound of the rightmost points of the
 * components from position m of @p order on, and -infinity past the last:
 * where it lies left of a point, no later point can reach it, as no later box
 * reaches one in the sweep of #arr_box_pairs */
static void
arr_suffix_hi(const ArrSweep *order, const ArrExtreme *cex, uint32_t ncomp,
  double *sufhi)
{
  sufhi[ncomp] = -INFINITY;
  for (uint32_t m = ncomp; m > 0; m--)
    sufhi[m - 1] = ival_fmax(sufhi[m], cex[order[m - 1].id].x.hi);
  return;
}

/* Swap the components at k and m of the order of #arr_label_all, the second
 * reaching further right. Returns k: the component now there is compared with
 * all after it anew */
static uint32_t
arr_order_swap(ArrSweep *order, uint32_t k, uint32_t m, const ArrExtreme *cex,
  uint32_t ncomp, double *sufhi)
{
  ArrSweep t = order[k];
  order[k] = order[m];
  order[m] = t;
  arr_suffix_hi(order, cex, ncomp, sufhi);
  return k;
}

/* Whether the component of nodes @p kn winds around that of nodes @p mn, which
 * it does not cross: 1 or 0, read at the first node of the second a ray from
 * which tells it, 2 where none does */
static int
arr_component_winds(const Arr *a, const uint32_t *kn, uint32_t nkn,
  const double kbox[4], const uint32_t *mn, uint32_t nmn)
{
  uint32_t cap = 0;
  for (uint32_t c = 0; c < nkn; c++)
    cap += a->hoff[kn[c] + 1] - a->hoff[kn[c]];
  uint32_t *pieces = palloc(sizeof(uint32_t) * Max(cap, 1u));
  uint32_t off[2] = {0, 0};
  for (uint32_t c = 0; c < nkn; c++)
    for (uint32_t h = a->hoff[kn[c]]; h < a->hoff[kn[c] + 1]; h++)
      if (a->halves[h].out)
        pieces[off[1]++] = a->halves[h].piece;
  double box[1][4];
  memcpy(box[0], kbox, sizeof(box[0]));
  int result = 2;
  for (uint32_t c = 0; c < nmn && result == 2; c++)
  {
    double px, py;
    int w;
    if (arr_component_ray_point(a, &mn[c], 1, mn[c], pieces, off,
          (const double (*)[4]) box, 1, &px, &py) &&
        arr_winding_at(a, pieces, off, (const double (*)[4]) box, 1,
          ival(px), py, &w))
      result = (w != 0);
  }
  pfree(pieces);
  return result;
}

/* Whether of two components whose rightmost points are two points of one x, or
 * are not told apart along it, the second encloses the first: 1 or 0, and 2
 * where it is not told. A point of the inner one may lie on a side of the outer
 * one along y, or on another arc of it ending there, where the two touch and no
 * node records it */
static int
arr_tie_encloses(const Arr *a, const uint32_t *cnodes, const uint32_t *cnoff,
  const double (*cbox)[4], uint32_t k, uint32_t m)
{
  const double *bk = cbox[k], *bm = cbox[m];
  if (bk[0] > bm[1] || bm[0] > bk[1] || bk[2] > bm[3] || bm[2] > bk[3])
    return 0;
  const uint32_t *kn = &cnodes[cnoff[k]], *mn = &cnodes[cnoff[m]];
  uint32_t nkn = cnoff[k + 1] - cnoff[k], nmn = cnoff[m + 1] - cnoff[m];
  int w = arr_component_winds(a, mn, nmn, bm, kn, nkn);
  /* Not told, the second may still lie within the first */
  return (w == 2 && arr_component_winds(a, kn, nkn, bk, mn, nmn) == 1) ?
    0 : w;
}

/**
 * @brief Label every piece with the winding numbers on each side, component
 * by component, each from its rightmost point
 * @details A component enclosing another lies further right than it: the ray
 * from the inner one's rightmost point along the positive x axis crosses the
 * outer one, whose rightmost point lies beyond that crossing. The components
 * are therefore labelled from the one whose rightmost point lies furthest
 * right, which lies within none of the others, and of two at one x the one
 * enclosing the other first (#arr_tie_encloses), so that the winding number
 * outside each is read off components already labelled, every one enclosing
 * it among them (#arr_winding_at). Two components whose rightmost points the
 * intervals do not order are labelled the enclosing one first too, and leave
 * the labels unanswered where neither is told to enclose the other or not
 */
static ArrangeStatus
arr_label_all(Arr *a, uint32_t *outer_piece)
{
  uint32_t nn = a->nnodes;
  bool *queued = palloc0(sizeof(bool) * Max(nn, 1u));
  uint32_t *queue = palloc(sizeof(uint32_t) * Max(nn, 1u));
  /* Every component: its nodes, walked once, its rightmost point and its
   * box */
  uint32_t *cnodes = palloc(sizeof(uint32_t) * Max(nn, 1u));
  bool *incomp = palloc0(sizeof(bool) * Max(nn, 1u));
  uint32_t ccap = 16, ncomp = 0, total = 0;
  uint32_t *cnoff = palloc(sizeof(uint32_t) * (ccap + 1));
  ArrExtreme *cex = palloc(sizeof(ArrExtreme) * ccap);
  double (*cbox)[4] = palloc(sizeof(double[4]) * ccap);
  cnoff[0] = 0;
  ArrangeStatus st = ARR_ANSWERED;
  *outer_piece = UINT32_MAX;
  for (uint32_t seed = 0; seed < a->npieces && st == ARR_ANSWERED; seed++)
  {
    uint32_t v0 = a->pieces[seed].from;
    if (incomp[v0])
      continue;
    uint32_t c0 = total;
    cnodes[total++] = v0;
    incomp[v0] = true;
    for (uint32_t c = c0; c < total; c++)
    {
      uint32_t v = cnodes[c];
      for (uint32_t k = a->hoff[v]; k < a->hoff[v + 1]; k++)
      {
        const ArrPiece *p = &a->pieces[a->halves[k].piece];
        uint32_t o = a->halves[k].out ? p->to : p->from;
        if (! incomp[o])
        {
          incomp[o] = true;
          cnodes[total++] = o;
        }
      }
    }
    if (ncomp == ccap)
    {
      ccap *= 2;
      cnoff = repalloc(cnoff, sizeof(uint32_t) * (ccap + 1));
      cex = repalloc(cex, sizeof(ArrExtreme) * ccap);
      cbox = repalloc(cbox, sizeof(double[4]) * ccap);
    }
    if (! arr_component_extreme(a, &cnodes[c0], total - c0, &cex[ncomp]))
      st = ARR_DEPTH;
    double *cb = cbox[ncomp];
    cb[0] = cb[2] = INFINITY;
    cb[1] = cb[3] = -INFINITY;
    /* Each piece leaves one of the nodes once */
    for (uint32_t c = c0; c < total; c++)
      for (uint32_t k = a->hoff[cnodes[c]]; k < a->hoff[cnodes[c] + 1]; k++)
      {
        if (! a->halves[k].out)
          continue;
        const double *b = arr_piece_box(a,
          &a->pieces[a->halves[k].piece]);
        cb[0] = ival_fmin(cb[0], b[0]); cb[1] = ival_fmax(cb[1], b[1]);
        cb[2] = ival_fmin(cb[2], b[2]); cb[3] = ival_fmax(cb[3], b[3]);
      }
    cnoff[++ncomp] = total;
  }
  pfree(incomp);

  /* The components from the one whose rightmost point lies furthest right,
   * the sweep's records holding minus the lower bound of each point */
  ArrSweep *order = palloc(sizeof(ArrSweep) * Max(ncomp, 1u));
  for (uint32_t c = 0; c < ncomp; c++)
  {
    order[c].xmin = - cex[c].x.lo;
    order[c].id = c;
  }
  if (st == ARR_ANSWERED)
    arr_sweep_sort(order, ncomp);
  /* The greatest upper bound of the points of the components from each
   * position on: where it lies left of the point at k, every later point is
   * told apart from it */
  double *sufhi = palloc(sizeof(double) * (ncomp + 1));
  arr_suffix_hi(order, cex, ncomp, sufhi);
  for (uint32_t k = 0; k < ncomp && st == ARR_ANSWERED; k++)
    for (uint32_t m = k + 1; m < ncomp && st == ARR_ANSWERED; m++)
    {
      if (sufhi[m] < cex[order[k].id].x.lo)
        break;
      const Ival *xk = &cex[order[k].id].x, *xm = &cex[order[m].id].x;
      const ArrExtreme *ek = &cex[order[k].id], *em = &cex[order[m].id];
      bool arcs = ek->on_arc && em->on_arc;
      /* A point told further right, which a swap leaves behind one it was
       * listed after */
      if (xk->hi < xm->lo)
      {
        m = arr_order_swap(order, k, m, cex, ncomp, sufhi);
        continue;
      }
      /* Rightmost points told apart, or equal vertices: a component
       * enclosing another lies strictly further right */
      if (xm->hi < xk->lo ||
          (! arcs && xk->lo == xk->hi && xm->lo == xm->hi))
        continue;
      /* Rightmost points on arcs, compared exactly on their circles: the
       * one further right is labelled first. At one x they are
       * one point where the centres are at one y, and there two centred
       * circles touch, which no node records (#arr_support_meets): the
       * larger holds the smaller, so neither encloses the component of the
       * larger, which is labelled first */
      if (arcs)
      {
        EdgeExt extk, extm;
        Edge ck, cm;
        const Edge *pk = arr_extreme_circle(a, ek, &ck, &extk);
        const Edge *pm = arr_extreme_circle(a, em, &cm, &extm);
        int c = arr_centred_right_cmp(pk, pm);
        int cy = (c == 0) ? arr_circles_cmp(pk, pm, false) : 1;
        int rc = (c == 0 && cy == 0) ? arr_circles_cmp(pk, pm, true) : 0;
        /* Not told, as for an offset whose tower cannot tell */
        if (c == 2 || cy == 2 || rc == 2)
        {
          st = ARR_DEPTH;
          continue;
        }
        bool point = (c == 0 && cy == 0);
        if (point && rc == 0)
          st = ARR_DEPTH;
        else if (c < 0 || (point && rc < 0))
          m = arr_order_swap(order, k, m, cex, ncomp, sufhi);
        else if (c == 0 && ! point)
        {
          int in = arr_tie_encloses(a, cnodes, cnoff,
            (const double (*)[4]) cbox, order[k].id, order[m].id);
          if (in == 2)
            st = ARR_DEPTH;
          else if (in == 1)
            m = arr_order_swap(order, k, m, cex, ncomp, sufhi);
        }
        continue;
      }
      /* The point of an arc furthest along x against a node, compared
       * exactly (#arr_node_right_x): the one further right is labelled
       * first, and at one x the one enclosing the other */
      bool karc = ek->on_arc;
      if (karc != em->on_arc)
      {
        const ArrExtreme *earc = karc ? ek : em, *enode = karc ? em : ek;
        EdgeExt ext;
        Edge circle;
        bool same;
        int s = arr_node_right_x(a, enode->node,
          arr_extreme_circle(a, earc, &circle, &ext), &same);
        /* The sign of the x of the component at m less that of the one
         * at k */
        int d = (s == 2) ? 2 : (karc ? s : - s);
        int in = (d != 0 || same) ? 0 : arr_tie_encloses(a, cnodes, cnoff,
          (const double (*)[4]) cbox, order[k].id, order[m].id);
        if (d == 0 && in == 2)
        {
          st = ARR_DEPTH;
          continue;
        }
        if (d < 0 || (d == 0 && ! same && in == 0))
          continue;
        if (d > 0 || in == 1)
        {
          m = arr_order_swap(order, k, m, cex, ncomp, sufhi);
          continue;
        }
      }
      /* Two points the intervals do not order along x, as two crossings of
       * the curves at one x are */
      int in = arr_tie_encloses(a, cnodes, cnoff,
        (const double (*)[4]) cbox, order[k].id, order[m].id);
      if (in == 2)
        st = ARR_DEPTH;
      else if (in == 1)
        m = arr_order_swap(order, k, m, cex, ncomp, sufhi);
    }
  pfree(sufhi);

  /* The pieces of every component labelled, component by component, and
   * the box of each, which the rays of the later ones read */
  uint32_t *cpieces = palloc(sizeof(uint32_t) * Max(a->npieces, 1u));
  uint32_t *coff = palloc(sizeof(uint32_t) * (ncomp + 1));
  double (*lbox)[4] = palloc(sizeof(double[4]) * Max(ncomp, 1u));
  coff[0] = 0;
  uint32_t nlab = 0;
  for (uint32_t ord = 0; ord < ncomp && st == ARR_ANSWERED; ord++)
  {
    uint32_t cid = order[ord].id;
    const uint32_t *comp = &cnodes[cnoff[cid]];
    uint32_t cn = cnoff[cid + 1] - cnoff[cid];
    ArrExtreme ex = cex[cid];
    bool first = (ord == 0);
    uint32_t qn = 0;
    /* The winding number outside the component: the one beyond every curve
     * for the first, raised for the others by what the components labelled
     * before give its rightmost point */
    int outside = a->outside;
    if (! first)
    {
      /* The ray counts crossings from a point it holds exactly: a vertex
       * of the component, the rightmost where it is one, whose face of the
       * components labelled before is the one the whole component lies in,
       * as it meets none of them */
      double px, py;
      bool told = arr_component_ray_point(a, comp, cn, ex.node, cpieces,
          coff, (const double (*)[4]) lbox, nlab, &px, &py) &&
        arr_winding_at(a, cpieces, coff, (const double (*)[4]) lbox, nlab,
          ival(px), py, &outside);
      /* Any point of the component gives the same winding number, as it
       * meets none of the components before: where the ray from the first
       * is not told, as through a node of theirs, from each node in turn */
      for (uint32_t c = 0; c < cn && ! told; c++)
        told = arr_component_ray_point(a, &comp[c], 1, comp[c], cpieces,
            coff, (const double (*)[4]) lbox, nlab, &px, &py) &&
          arr_winding_at(a, cpieces, coff, (const double (*)[4]) lbox, nlab,
            ival(px), py, &outside);
      /* And exactly from a vertex of it, over whole edges, where the edges
       * the ray may cross are ones of input points (#arr_winding_edges) */
      for (uint32_t c = 0; c < cn && ! told; c++)
        if (a->nodes[comp[c]].vertex)
        {
          told = arr_winding_edges(a, comp, cn, a->nodes[comp[c]].x,
            a->nodes[comp[c]].y, &outside);
          break;
        }
      /* And from points within the edges leaving a node of it, held by
       * intervals and rounded once (#arr_edge_inner_point) */
      for (uint32_t c = 0; c < cn && ! told; c++)
        for (uint32_t h = a->hoff[comp[c]]; h < a->hoff[comp[c] + 1] &&
             ! told; h++)
        {
          if (! a->halves[h].out)
            continue;
          uint32_t j = a->pieces[a->halves[h].piece].edge;
          Ival tx, ty;
          for (int k = 0; k < 3 && ! told &&
               arr_edge_inner_point(a, j, k, &tx, &ty); k++)
          {
            px = 0.5 * (tx.lo + tx.hi);
            py = 0.5 * (ty.lo + ty.hi);
            told = arr_winding_clear(a, px, py, tx, ty, cpieces, coff,
              (const double (*)[4]) lbox, nlab, &outside);
          }
        }
      /* And from the top and the bottom of the circle of each centred arc
       * leaving a node of it, (cx, cy + r) and (cx, cy - r) rounded once,
       * on rays of their own heights */
      for (uint32_t c = 0; c < cn && ! told; c++)
        for (uint32_t h = a->hoff[comp[c]]; h < a->hoff[comp[c] + 1] &&
             ! told; h++)
        {
          if (! a->halves[h].out)
            continue;
          const ArrPiece *hp = &a->pieces[a->halves[h].piece];
          uint32_t nmem = arr_piece_nmembers(a, hp);
          for (uint32_t l = 0; l < nmem && ! told; l++)
          {
            ArrPiece cq;
            const ArrPiece *cp = arr_piece_at(a, hp, l, &cq);
            const Edge *ce = &a->e[cp->edge];
            if (! ce->ext->centred)
              continue;
            for (int sgn = -1; sgn <= 1 && ! told; sgn += 2)
            {
              /* On a stretch of the circle, a point the piece holds: the
               * bottom and the top a quarter and three quarters of a turn
               * from its start (#arr_stretch_box) */
              double at = ((sgn > 0) == ce->ext->ccw) ? 3.0 : 1.0;
              if (a->sup && ! (cp->pfrom.hi < at && at < cp->pto.lo))
                continue;
              Ival icx, icy, ir;
              arr_circle_ivals(ce, &icx, &icy, &ir);
              Ival ty = sgn > 0 ? ival_add(icy, ir) : ival_sub(icy, ir);
              Ival tx = icx;
              px = ce->ext->offset ? 0.5 * (tx.lo + tx.hi) : ce->ext->cx;
              py = ce->ext->offset ? 0.5 * (ty.lo + ty.hi) :
                ce->ext->cy + sgn * ce->ext->radius;
              told = arr_winding_clear(a, px, py, tx, ty, cpieces, coff,
                (const double (*)[4]) lbox, nlab, &outside);
            }
          }
        }
      /* And from the points of those circles half way between, an eighth
       * of a turn either side of their top and bottom, which a circle
       * touching two lines at its top and bottom keeps clear of them:
       * (cx +- r sqrt(1/2), cy +- r sqrt(1/2)), held by intervals and
       * rounded once, t quarters of a turn from the start of the circle,
       * at the angle pi + t pi / 2 counterclockwise, pi - t pi / 2
       * clockwise */
      for (uint32_t c = 0; c < cn && ! told; c++)
        for (uint32_t h = a->hoff[comp[c]]; h < a->hoff[comp[c] + 1] &&
             ! told; h++)
        {
          if (! a->halves[h].out)
            continue;
          const ArrPiece *hp = &a->pieces[a->halves[h].piece];
          uint32_t nmem = arr_piece_nmembers(a, hp);
          for (uint32_t l = 0; l < nmem && ! told; l++)
          {
            ArrPiece cq;
            const ArrPiece *cp = arr_piece_at(a, hp, l, &cq);
            const Edge *ce = &a->e[cp->edge];
            if (! ce->ext->centred)
              continue;
            Ival icx, icy, ir;
            arr_circle_ivals(ce, &icx, &icy, &ir);
            Ival hr = ival_mul(ir, ival_sqrt(ival(0.5)));
            for (int q = 0; q < 4 && ! told; q++)
            {
              double at = q + 0.5;
              if (a->sup && ! (cp->pfrom.hi < at && at < cp->pto.lo))
                continue;
              /* The signs of the cosine and the sine at that angle */
              static const int ccwx[4] = {-1, 1, 1, -1};
              static const int ccwy[4] = {-1, -1, 1, 1};
              int sx = ccwx[q], sy = ce->ext->ccw ? ccwy[q] : - ccwy[q];
              Ival tx = ival_add(icx, sx > 0 ? hr : ival_neg(hr));
              Ival ty = ival_add(icy, sy > 0 ? hr : ival_neg(hr));
              px = 0.5 * (tx.lo + tx.hi);
              py = 0.5 * (ty.lo + ty.hi);
              told = arr_winding_clear(a, px, py, tx, ty, cpieces, coff,
                (const double (*)[4]) lbox, nlab, &outside);
            }
          }
        }
      if (! told)
      {
        st = ARR_DEPTH;
        break;
      }
      outside += a->outside;
    }
    /* Seed the labels at the rightmost point */
    if (ex.on_arc)
    {
      /* At the rightmost point of its circle an arc runs upward where it
       * turns counterclockwise, so the outside is on its right */
      ArrPiece *p = &a->pieces[ex.piece];
      bool ccw = a->ccw[ex.edge];
      int32_t we = arr_weight(a, ex.edge) + p->over;
      int right = ccw ? outside : outside - we;
      /* A member running against its chain has the chain's left on its
       * right */
      arr_label(a, p, ex.agree ? right : right + we);
      if (first)
        *outer_piece = ex.piece;
      const uint32_t ends[2] = {p->from, p->to};
      for (int k = 0; k < 2; k++)
        if (! queued[ends[k]])
        {
          queued[ends[k]] = true;
          queue[qn++] = ends[k];
        }
    }
    else
    {
      /* The sector of the rightmost vertex holding the positive x axis */
      uint32_t v = ex.node;
      ArrHalf *h = &a->halves[a->hoff[v]];
      uint32_t deg = a->hoff[v + 1] - a->hoff[v];
      /* A node within a chain: the member arriving there and the one
       * leaving it */
      ArrHalf within[2];
      if (ex.member != UINT32_MAX)
      {
        const ArrPiece *pc = &a->pieces[ex.npiece];
        uint32_t m = a->choff[pc->chain] + ex.member;
        within[0] = (ArrHalf) {ex.npiece, false, a->chmem[m],
          ! a->chagree[m]};
        within[1] = (ArrHalf) {ex.npiece, true, a->chmem[m + 1],
          a->chagree[m + 1]};
        h = within;
        deg = 2;
      }
      Ival ux = ival(1.0), uy = ival(0.0);
      uint32_t before = UINT32_MAX;
      for (uint32_t k = 0; k < deg; k++)
      {
        Ival dx, dy, ex2, ey2;
        arr_half_direction(a, &h[k], v, &dx, &dy);
        arr_half_direction(a, &h[(k + 1) % deg], v, &ex2, &ey2);
        const ArrHalf *hn = &h[(k + 1) % deg];
        int c1 = arr_half_cmp(a, v, &h[k], dx, dy, NULL, ux, uy);
        int c2 = arr_half_cmp(a, v, NULL, ux, uy, hn, ex2, ey2);
        int c3 = arr_half_cmp(a, v, &h[k], dx, dy, hn, ex2, ey2);
        if (c1 == 2 || c2 == 2 || (deg > 1 && c3 == 2))
        {
          before = UINT32_MAX;
          break;
        }
        /* The axis lies in the sector from half k to half k + 1 */
        bool in = (deg == 1) || (c3 < 0 ? (c1 < 0 && c2 < 0) :
          (c1 < 0 || c2 < 0));
        if (in)
        {
          before = k;
          break;
        }
      }
      if (before == UINT32_MAX)
      {
        st = ARR_DEPTH;
        break;
      }
      ArrPiece *p = &a->pieces[h[before].piece];
      /* The sector after half k is its left where it leaves, its right
       * where it arrives */
      arr_label(a, p, h[before].out ? outside - arr_piece_weight(a, p) :
        outside);
      if (first)
        *outer_piece = h[before].piece;
      /* Within a chain, the labels pass on from its two ends */
      const uint32_t ends[2] = {p->from, p->to};
      for (int k = 0; k < 2; k++)
      {
        uint32_t u = (ex.member == UINT32_MAX) ? v : ends[k];
        if (! queued[u])
        {
          queued[u] = true;
          queue[qn++] = u;
        }
      }
    }
    for (uint32_t q = 0; q < qn && st == ARR_ANSWERED; q++)
      if (! arr_label_node(a, queue[q], queue, &qn, queued))
        st = ARR_DEPTH;
    if (st != ARR_ANSWERED)
      break;
    /* The component's pieces, each leaving one of its nodes once, and its
     * box, read by the rays of the components after it */
    uint32_t np = coff[nlab];
    for (uint32_t c = 0; c < cn; c++)
    {
      uint32_t v = comp[c];
      for (uint32_t h = a->hoff[v]; h < a->hoff[v + 1]; h++)
        if (a->halves[h].out)
          cpieces[np++] = a->halves[h].piece;
    }
    memcpy(lbox[nlab], cbox[cid], sizeof(double[4]));
    coff[++nlab] = np;
  }
  pfree(queued); pfree(queue); pfree(cnodes); pfree(cnoff); pfree(cex);
  pfree(cbox); pfree(order); pfree(cpieces); pfree(coff); pfree(lbox);
  return st;
}

/* Write the middle of an arc of less than half a turn off its chord, where its
 * radius passes the magnitudes of the coordinates of its ends: the centre plus
 * the radius (#arr_piece_write) then rounds by more than they do, up to losing
 * the middle of an arc nearly straight, whose centre lies as far as 1e16 times
 * its chord. The middle lies off that of the chord by the sagitta, on its
 * right where the arc turns counterclockwise. False where the radius is no
 * larger, or the ends are one point */
static inline bool
arr_middle_off_chord(ArrangePiece *out, double er, bool ccw)
{
  if (er <= fabs(out->x1) + fabs(out->y1) + fabs(out->x2) + fabs(out->y2))
    return false;
  double cx = out->x2 - out->x1, cy = out->y2 - out->y1;
  double half = 0.5 * hypot(cx, cy);
  if (! (half > 0.0 && half < er))
    return false;
  /* The sagitta over the chord, each factor of the root within the doubles */
  double f = 0.5 * half / (er + sqrt(er - half) * sqrt(er + half));
  if (! ccw)
    f = - f;
  out->mx = 0.5 * (out->x1 + out->x2) + f * cy;
  out->my = 0.5 * (out->y1 + out->y2) - f * cx;
  return true;
}

/* The piece of an edge between two nodes, in the direction it is walked:
 * its ends and, for an arc, a middle (#ArrangePiece) */
static pg_attribute_always_inline void
arr_piece_write(const Arr *a, const ArrPiece *p, ArrangePiece *out)
{
  const Edge *e = &a->e[p->edge];
  /* The radius of its circle, that of an offset rounded once */
  double er = arr_is_arc(e) && e->ext->centred ? arr_circle_radius(e) :
    e->ext->radius;
  const ArrNode *n1 = &a->nodes[p->flip ? p->to : p->from];
  const ArrNode *n2 = &a->nodes[p->flip ? p->from : p->to];
  out->x1 = n1->x; out->y1 = n1->y;
  out->x2 = n2->x; out->y2 = n2->y;
  out->arc = arr_is_arc(e);
  out->mx = out->my = 0.0;
  out->past = false;
  if (! out->arc)
    return;
  /* The whole circle of a centred arc no node cuts: from the point furthest
   * along -x through the one opposite */
  if (e->ext->centred && p->from == p->to)
  {
    out->mx = e->ext->cx + er; out->my = e->ext->cy;
    return;
  }
  /* The edge's own middle where the piece is the whole of an arc of three
   * points, else the point of its circle on the bisector of its ends, on the
   * side the piece sweeps, written once */
  if (! e->ext->diameter && ! e->ext->centred && p->from == a->start[p->edge] &&
      p->to == a->end[p->edge])
  {
    out->mx = e->ext->mx; out->my = e->ext->my;
    return;
  }
  bool ccw = p->flip ? ! a->ccw[p->edge] : a->ccw[p->edge];
  /* The middle of the piece lies on the perpendicular to its chord
   * through the centre, right of the chord where the arc turns
   * counterclockwise, for any sweep: read off the chord wherever it is long.
   * A short chord holds an arc of next to no sweep, written as the chord
   * below, or of next to a whole turn, whose middle lies opposite the sum of
   * the radii to its ends; the positions of the piece's ends along the arc
   * tell which, its rounded ends where they do not */
  double cx = out->x2 - out->x1, cy = out->y2 - out->y1;
  double clen = hypot(cx, cy);
  double dx, dy;
  bool written = false;
  if (4.0 * clen >= er)
  {
    dx = (ccw ? cy : - cy) / clen;
    dy = (ccw ? - cx : cx) / clen;
  }
  else
  {
    double ax = out->x1 - e->ext->cx, ay = out->y1 - e->ext->cy;
    double bx = out->x2 - e->ext->cx, by = out->y2 - e->ext->cy;
    double sx = ax + bx, sy = ay + by;
    double len = hypot(sx, sy);
    /* A whole circle ends a turn on, an arc of three points at its end */
    Ival pto = ! isinf(p->pto.hi) ? p->pto : e->ext->centred ? ival(4.0) :
      arr_arc_position(e, a->ccx[p->edge], a->ccy[p->edge],
        ival(e->ext->ex), ival(e->ext->ey));
    Ival sweep = ival_sub(pto, p->pfrom);
    int whole = (sweep.lo > 2.0) ? 1 : ((sweep.hi < 2.0) ? -1 : 0);
    out->past = whole > 0;
    if (whole == 0)
    {
      double z = ax * by - ay * bx;
      whole = ((ccw && z < 0.0) || (! ccw && z > 0.0)) ? 1 : -1;
    }
    double k = (whole > 0) ? -1.0 : 1.0;
    dx = k * sx / len; dy = k * sy / len;
    /* The circle about an input vertex has its centre among the coordinates,
     * the one of an arc of three points or of the offset of one as far as the
     * arc is straight */
    written = whole < 0 && (! e->ext->centred || e->ext->offset) &&
      arr_middle_off_chord(out, er, ccw);
  }
  if (! written)
  {
    out->mx = e->ext->cx + er * dx;
    out->my = e->ext->cy + er * dy;
  }
  /* The products of an arc smaller than 2^-400 underflow: every factor is
   * read scaled, which takes nothing off its doubles */
  double scale = (clen < 0x1p-400) ? 0x1p500 : 1.0;
  cx *= scale; cy *= scale; clen *= scale;
  double sag = fabs(cx * ((out->my - out->y1) * scale) -
    cy * ((out->mx - out->x1) * scale));
  double unit = DBL_EPSILON * ((fabs(out->x1) + fabs(out->y1) +
    fabs(out->x2) + fabs(out->y2)) * scale);
  /* An arc whose middle the rounding of its written points puts on their
   * chord is written as the chord: three such points fix no circle, and the
   * region moves by less than their rounding */
  if (clen > 0.0 && sag <= 8.0 * unit * clen)
  {
    out->arc = false;
    out->mx = out->my = 0.0;
  }
  return;
}

/* Return true where two segments written one after the other retrace each
 * other. The boundary of the region never runs back along itself, so such a
 * pair is a stretch narrower than the doubles resolve, which writing its
 * nodes, each rounded once (#arr_piece_write), folds onto itself: it bounds
 * no area the coordinates can state, as a piece whose ends are written at
 * one point bounds none */
static inline bool
arr_pieces_retrace(const ArrangePiece *p, const ArrangePiece *q)
{
  return ! p->arc && ! q->arc && p->x1 == q->x2 && p->y1 == q->y2 &&
    p->x2 == q->x1 && p->y2 == q->y1;
}

/* The node a piece of the boundary is walked from, and the one it is walked
 * to */
static inline uint32_t
arr_walk_from(const ArrPiece *p)
{
  return p->flip ? p->to : p->from;
}

static inline uint32_t
arr_walk_to(const ArrPiece *p)
{
  return p->flip ? p->from : p->to;
}

/**
 * @brief Return a ring written from the pieces of a closed walk, or NULL
 * where it bounds nothing the coordinates can state
 * @details A piece whose ends are written at one point is left out, but the
 * whole circle of a centred arc and the piece of any arc that is next to a
 * whole turn between two nodes (#ArrangePiece, member past), and two
 * segments that retrace each other are taken back together
 * (#arr_pieces_retrace), across the closing piece as well
 */
static MeosArray *
arr_ring_write(const Arr *a, const uint32_t *pieces, uint32_t m)
{
  MeosArray *ring = meos_array_create(sizeof(ArrangePiece));
  /* The room of every member at once (#edge_array_reserve) */
  size_t total = 0;
  for (uint32_t t = 0; t < m; t++)
    total += arr_piece_nmembers(a, &a->pieces[pieces[t]]);
  edge_array_reserve(ring, total);
  for (uint32_t t = 0; t < m; t++)
  {
    /* A chain's members in the order walked */
    const ArrPiece *pt = &a->pieces[pieces[t]];
    uint32_t n = arr_piece_nmembers(a, pt);
    for (uint32_t l = 0; l < n; l++)
    {
      ArrangePiece *pe = &((ArrangePiece *) ring->elems)[ring->count];
      ArrPiece q;
      const ArrPiece *p = arr_piece_at(a, pt, pt->flip ? n - 1 - l : l, &q);
      arr_piece_write(a, p, pe);
      /* The piece of an arc next to a whole turn may be written between two
       * nodes at one point, and no arc retraces (#arr_pieces_retrace) */
      if (pe->arc && pe->past)
      {
        ring->count++;
        continue;
      }
      /* A whole circle starts and ends at its one node */
      if (pe->x1 == pe->x2 && pe->y1 == pe->y2 && ! (pe->arc &&
          p->from == p->to))
        continue;
      if (ring->count > 0 && arr_pieces_retrace(pe - 1, pe))
        ring->count--;
      else
        ring->count++;
    }
  }
  ArrangePiece *pr = (ArrangePiece *) ring->elems;
  while (ring->count >= 2 &&
         arr_pieces_retrace(&pr[ring->count - 1], &pr[0]))
  {
    memmove(&pr[0], &pr[1], sizeof(ArrangePiece) * (ring->count - 2));
    ring->count -= 2;
  }
  if (ring->count == 0)
  {
    meos_array_destroy(ring);
    return NULL;
  }
  return ring;
}

/**
 * @brief Split a closed walk at the nodes it passes more than once into the
 * simple loops it is made of, the loop through its first piece first
 * @details The region's boundary is walked as the boundary of a face, which
 * passes a node twice where the region touches itself there: a hole
 * touching its shell at a point, two parts of the region meeting at one.
 * Each loop the walk closes at a node already on it is cut off where it
 * closes, so that every loop passes each of its nodes once, and the loops
 * are then rings that meet at most at nodes, which their containment
 * classifies (#arr_surfaces)
 * @param[in] a Arrangement
 * @param[in,out] walk Pieces of the walk, written back loop by loop
 * @param[in] m Number of pieces
 * @param[in,out] onstack For every node, -1, as it is left
 * @param[out] scratch Room for twice @p m pieces
 * @param[out] ends End of each loop in @p walk, room for @p m
 * @return Number of loops
 */
static uint32_t
arr_walk_loops(const Arr *a, uint32_t *walk, uint32_t m, int32_t *onstack,
  uint32_t *scratch, uint32_t *ends)
{
  uint32_t *stack = scratch, *loops = scratch + m;
  uint32_t top = 0, nl = 0, lp = 0;
  uint32_t v0 = arr_walk_from(&a->pieces[walk[0]]);
  onstack[v0] = 0;
  for (uint32_t t = 0; t < m; t++)
  {
    stack[top++] = walk[t];
    uint32_t v = arr_walk_to(&a->pieces[walk[t]]);
    if (onstack[v] < 0)
    {
      onstack[v] = (int32_t) top;
      continue;
    }
    /* The pieces from the one leaving v on are a loop through v, which
     * stays on the stack as the node the walk goes on from */
    uint32_t d = (uint32_t) onstack[v];
    for (uint32_t q = d; q < top; q++)
    {
      loops[lp++] = stack[q];
      if (q > d)
        onstack[arr_walk_from(&a->pieces[stack[q]])] = -1;
    }
    ends[nl++] = lp;
    top = d;
  }
  onstack[v0] = -1;
  /* The walk closes at its first node, so the last loop cut off holds its
   * first piece: it is written first, the others after it in the order they
   * were cut off, their ends read into the stack's room, free by now */
  uint32_t *newends = stack;
  uint32_t last = (nl > 1) ? ends[nl - 2] : 0, w = 0, prev = 0;
  for (uint32_t q = last; q < lp; q++)
    walk[w++] = loops[q];
  newends[0] = w;
  for (uint32_t k = 0; k + 1 < nl; k++)
  {
    for (uint32_t q = prev; q < ends[k]; q++)
      walk[w++] = loops[q];
    prev = ends[k];
    newends[k + 1] = w;
  }
  memcpy(ends, newends, sizeof(uint32_t) * nl);
  return nl;
}

/**
 * @brief Link the pieces that bound the region into rings
 * @details A piece bounds the region where the winding number is at least
 * one on one side of it and not on the other, and is walked with the region
 * on its left. At a node the walk takes the first piece leaving it clockwise
 * from the one it arrives along, which keeps the region on its left and
 * closes the smallest ring. Where the rings are classified into surfaces
 * (@p ring_pieces given), a walk passing a node twice is split there into
 * the simple loops it is made of (#arr_walk_loops)
 */
static ArrangeStatus
arr_rings(Arr *a, int sgn, uint32_t outer_piece, MeosArray ***rings,
  uint32_t *nrings, uint32_t **ring_pieces, uint32_t **ring_off)
{
  if (a->pfirst)
    a->ekept = palloc0(sizeof(bool) * Max(a->n, 1u));
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    ArrPiece *p = &a->pieces[k];
    bool inl = sgn * p->left >= 1, inr = sgn * p->right >= 1;
    p->result = inl != inr;
    p->flip = inr;
    if (a->ekept && p->result && p->chain == UINT32_MAX)
      a->ekept[p->edge] = true;
  }
  /* The outermost piece bounds the region, unless it is linework, which
   * bounds nothing (#arr_weight), or the caller fixes the sense of the
   * region, which then need not reach the outermost piece */
  if (outer_piece == UINT32_MAX || (a->sense == 0 &&
      ! a->pieces[outer_piece].result &&
      arr_piece_weight(a, &a->pieces[outer_piece]) != 0))
    return ARR_SHELLS;
  uint32_t cap = 4, n = 0;
  MeosArray **out = palloc(sizeof(MeosArray *) * cap);
  /* The pieces of every ring, in the order walked */
  uint32_t *rp = palloc(sizeof(uint32_t) * Max(a->npieces, 1u));
  uint32_t *roff = palloc(sizeof(uint32_t) * (cap + 1));
  uint32_t np = 0;
  roff[0] = 0;
  /* Where walks are split into loops, the stack of nodes the split reads */
  bool split = (ring_pieces != NULL);
  int32_t *onstack = NULL;
  uint32_t *scratch = NULL, *ends = NULL;
  if (split)
  {
    onstack = palloc(sizeof(int32_t) * Max(a->nnodes, 1u));
    for (uint32_t v = 0; v < a->nnodes; v++)
      onstack[v] = -1;
    scratch = palloc(sizeof(uint32_t) * 2 * Max(a->npieces, 1u));
    ends = palloc(sizeof(uint32_t) * Max(a->npieces, 1u));
  }
  /* The ring through the outermost piece first: it is the shell */
  uint32_t order0 = outer_piece;
  ArrangeStatus st = ARR_ANSWERED;
  for (uint32_t pass = 0; pass <= a->npieces && st == ARR_ANSWERED; pass++)
  {
    uint32_t k = (pass == 0) ? order0 : pass - 1;
    if (k >= a->npieces || ! a->pieces[k].result || a->pieces[k].used)
      continue;
    uint32_t cur = k, np0 = np;
    for (;;)
    {
      ArrPiece *p = &a->pieces[cur];
      p->used = true;
      rp[np++] = cur;
      uint32_t v = p->flip ? p->from : p->to;
      ArrHalf *h = &a->halves[a->hoff[v]];
      uint32_t deg = a->hoff[v + 1] - a->hoff[v];
      /* The half of the piece arriving here, then clockwise */
      uint32_t at = UINT32_MAX;
      for (uint32_t m = 0; m < deg && at == UINT32_MAX; m++)
        if (h[m].piece == cur && h[m].out == p->flip)
          at = m;
      uint32_t next = UINT32_MAX;
      for (uint32_t s = 1; s < deg && next == UINT32_MAX && at != UINT32_MAX;
           s++)
      {
        const ArrHalf *hm = &h[(at + deg - s) % deg];
        const ArrPiece *q = &a->pieces[hm->piece];
        if (q->result && hm->out != q->flip)
          next = hm->piece;
      }
      if (next == UINT32_MAX || (next != k && a->pieces[next].used))
      {
        st = ARR_DEPTH;
        break;
      }
      if (next == k)
        break;
      cur = next;
    }
    if (st != ARR_ANSWERED)
      break;
    /* The walk, split into its loops where they are classified */
    uint32_t m = np - np0, nl = 1;
    const uint32_t whole[1] = {m};
    const uint32_t *lend = whole;
    if (split)
    {
      nl = arr_walk_loops(a, &rp[np0], m, onstack, scratch, ends);
      lend = ends;
    }
    /* Each loop written as a ring; one bounding nothing the coordinates can
     * state is left out with its pieces */
    uint32_t from = np0, keep = np0;
    for (uint32_t l = 0; l < nl; l++)
    {
      uint32_t to = np0 + lend[l];
      MeosArray *ring = arr_ring_write(a, &rp[from], to - from);
      if (ring)
      {
        memmove(&rp[keep], &rp[from], sizeof(uint32_t) * (to - from));
        keep += to - from;
        if (n == cap)
        {
          cap *= 2;
          out = repalloc(out, sizeof(MeosArray *) * cap);
          roff = repalloc(roff, sizeof(uint32_t) * (cap + 1));
        }
        out[n++] = ring;
        roff[n] = keep;
      }
      from = to;
    }
    np = keep;
  }
  if (split)
  {
    pfree(onstack); pfree(scratch); pfree(ends);
  }
  if (st != ARR_ANSWERED)
  {
    arrange_rings_free(out, n);
    pfree(rp); pfree(roff);
    return st;
  }
  *rings = out;
  *nrings = n;
  if (ring_pieces)
  {
    *ring_pieces = rp;
    *ring_off = roff;
  }
  else
  {
    pfree(rp); pfree(roff);
  }
  return ARR_ANSWERED;
}

/*
 * The two boxes of a ring that tell which rings may lie within others (rule
 * 5 of the exact lane). The box of its pieces, that of a chain the one it
 * holds and that of an arc its circle's, holds the ring, so it holds every
 * ring lying within it. The box
 * of its nodes, along each axis from the smallest upper bound of their
 * intervals to the largest lower bound, lies within the box of every ring
 * holding it: each node of a ring lying within another lies within that
 * one's box and within its own intervals, which therefore reach into that
 * box. The box of the pieces cannot stand for the ring held, since the
 * circle of an arc may reach beyond the ring holding the arc
 */
static void
arr_ring_box(const Arr *a, const uint32_t *rp, uint32_t from, uint32_t to,
  double box[4], double nodes[4])
{
  box[0] = box[2] = nodes[0] = nodes[2] = INFINITY;
  box[1] = box[3] = nodes[1] = nodes[3] = -INFINITY;
  for (uint32_t k = from; k < to; k++)
  {
    /* The nodes within a chain are read once each, and its own box holds its
     * members (#arr_chain) */
    const ArrPiece *p = &a->pieces[rp[k]];
    bool chain = p->chain != UINT32_MAX;
    uint32_t n = arr_piece_nmembers(a, p);
    for (uint32_t l = 0; l <= n; l++)
    {
      const ArrNode *nd = &a->nodes[l == 0 ? p->from : (l == n ? p->to :
        arr_chain_node(a, p, l - 1))];
      nodes[0] = ival_fmin(nodes[0], nd->bx.hi);
      nodes[1] = ival_fmax(nodes[1], nd->bx.lo);
      nodes[2] = ival_fmin(nodes[2], nd->by.hi);
      nodes[3] = ival_fmax(nodes[3], nd->by.lo);
    }
    if (! chain && arr_is_arc(&a->e[p->edge]))
    {
      Ival r = ival_sqrt(a->cr2[p->edge]);
      box[0] = ival_fmin(box[0], ival_sub(a->ccx[p->edge], r).lo);
      box[1] = ival_fmax(box[1], ival_add(a->ccx[p->edge], r).hi);
      box[2] = ival_fmin(box[2], ival_sub(a->ccy[p->edge], r).lo);
      box[3] = ival_fmax(box[3], ival_add(a->ccy[p->edge], r).hi);
      continue;
    }
    /* The ends of a piece of a segment, the intervals holding a crossing: the
     * edge of a stretch is the whole of its segment */
    const ArrNode *f = &a->nodes[p->from], *t = &a->nodes[p->to];
    const double ends[4] = {ival_fmin(f->bx.lo, t->bx.lo),
      ival_fmax(f->bx.hi, t->bx.hi), ival_fmin(f->by.lo, t->by.lo),
      ival_fmax(f->by.hi, t->by.hi)};
    const double *b = chain ? a->chbox[p->chain] : ends;
    box[0] = ival_fmin(box[0], b[0]); box[1] = ival_fmax(box[1], b[1]);
    box[2] = ival_fmin(box[2], b[2]); box[3] = ival_fmax(box[3], b[3]);
  }
  return;
}

/*
 * Whether a piece keeps clear of a box: true where every corner of the box
 * stands strictly on one side of the piece's line or circle, the side of a
 * corner, a double, decided exactly by #cross_product_sign or by intervals;
 * or where the positions of the corners along the piece's edge all lie
 * before or all after the piece. False where neither can be told
 */
static bool
arr_piece_clear(const Arr *a, const ArrPiece *p, double lox, double hix,
  double loy, double hiy)
{
  const Edge *e = &a->e[p->edge];
  const double cx[4] = {lox, hix, lox, hix}, cy[4] = {loy, loy, hiy, hiy};
  /* A segment between tangent points lies within the box of the boxes of
   * its end nodes, and on the line of the two points they hold, whose side
   * the intervals tell before its tower is read */
  const ArrNode *n0 = &a->nodes[p->from], *n1 = &a->nodes[p->to];
  if (e->ext->from)
  {
    if (ival_fmin(n0->bx.lo, n1->bx.lo) > hix ||
        ival_fmax(n0->bx.hi, n1->bx.hi) < lox ||
        ival_fmin(n0->by.lo, n1->by.lo) > hiy ||
        ival_fmax(n0->by.hi, n1->by.hi) < loy)
      return true;
    Ival ux = ival_sub(n1->bx, n0->bx), uy = ival_sub(n1->by, n0->by);
    int s0 = 2;
    bool told = true;
    for (int k = 0; k < 4 && told; k++)
    {
      int s = ival_sign(ival_cross(ux, uy, ival_sub(ival(cx[k]), n0->bx),
        ival_sub(ival(cy[k]), n0->by)));
      told = (s == 1 || s == -1) && (k == 0 || s == s0);
      s0 = s;
    }
    if (told)
      return true;
  }
  int side[4];
  for (int k = 0; k < 4; k++)
  {
    if (arr_is_arc(e))
    {
      Ival dx = ival_sub(ival(cx[k]), a->ccx[p->edge]);
      Ival dy = ival_sub(ival(cy[k]), a->ccy[p->edge]);
      side[k] = ival_sign(ival_sub(ival_dot(dx, dy, dx, dy),
        a->cr2[p->edge]));
    }
    else if (e->ext->from)
      side[k] = towerseg_side(e, cx[k], cy[k]);
    else
      side[k] = cross_product_sign(e->x1, e->y1, e->x2, e->y2, e->x1,
        e->y1, cx[k], cy[k]);
  }
  if ((side[0] == 1 || side[0] == -1) && side[1] == side[0] &&
      side[2] == side[0] && side[3] == side[0])
    return true;
  /* The positions along a segment between tangent points are read off its
   * rounded ends, which do not bound it, and the box of its end nodes was
   * asked first */
  if (e->ext->from)
    return false;
  /* The positions, read only where the sides do not tell */
  Ival pos[4];
  for (int k = 0; k < 4; k++)
    pos[k] = arr_is_arc(e) ?
      arr_arc_position(e, a->ccx[p->edge], a->ccy[p->edge], ival(cx[k]),
        ival(cy[k])) :
      arr_segment_position(e, ival(cx[k]), ival(cy[k]));
  Ival h = ival_hull(ival_hull(pos[0], pos[1]), ival_hull(pos[2], pos[3]));
  return h.hi < p->pfrom.lo || h.lo > p->pto.hi;
}

/* Whether a piece keeps clear of a box as #arr_piece_clear tells it, member
 * by member for a chain */
static bool
arr_piece_clear_all(const Arr *a, const ArrPiece *p, double lox, double hix,
  double loy, double hiy)
{
  if (p->chain == UINT32_MAX)
    return arr_piece_clear(a, p, lox, hix, loy, hiy);
  const double *b = a->chbox[p->chain];
  if (b[0] > hix || b[1] < lox || b[2] > hiy || b[3] < loy)
    return true;
  uint32_t n = arr_piece_nmembers(a, p);
  for (uint32_t k = 0; k < n; k++)
  {
    ArrPiece q;
    arr_piece_member(a, p, k, &q);
    const double *qb = a->box[q.edge];
    if (qb[0] > hix || qb[1] < lox || qb[2] > hiy || qb[3] < loy)
      continue;
    if (! arr_piece_clear(a, &q, lox, hix, loy, hiy))
      return false;
  }
  return true;
}

/* Whether a ring is walked along a piece */
static bool
arr_ring_holds(const uint32_t *rp, const uint32_t *roff, uint32_t x,
  uint32_t piece)
{
  for (uint32_t k = roff[x]; k < roff[x + 1]; k++)
    if (rp[k] == piece)
      return true;
  return false;
}

/*
 * Whether ring x lies within the ring y bounding the region from outside, read
 * where the two touch: 1, 0, or 2 where they share no node. Ring y turns
 * counterclockwise and passes each of its nodes once (#arr_walk_loops), so
 * its inside at a node lies counterclockwise of the piece leaving it and
 * before the one arriving, in the exact order of the pieces around the node
 * (#arr_order_nodes), and x, which never crosses y, lies where its own piece
 * leaving the node does
 */
static int
arr_ring_within_at_node(const Arr *a, const uint32_t *rp, const uint32_t *roff,
  uint32_t x, uint32_t y)
{
  for (uint32_t k = roff[x]; k < roff[x + 1]; k++)
  {
    uint32_t v = arr_walk_from(&a->pieces[rp[k]]);
    uint32_t in = UINT32_MAX, out = UINT32_MAX;
    for (uint32_t m = roff[y]; m < roff[y + 1]; m++)
    {
      if (arr_walk_from(&a->pieces[rp[m]]) == v)
        out = rp[m];
      if (arr_walk_to(&a->pieces[rp[m]]) == v)
        in = rp[m];
    }
    if (in == UINT32_MAX || out == UINT32_MAX)
      continue;
    const ArrHalf *h = &a->halves[a->hoff[v]];
    uint32_t deg = a->hoff[v + 1] - a->hoff[v];
    uint32_t hx = deg, hi = deg, ho = deg;
    for (uint32_t m = 0; m < deg; m++)
    {
      bool flip = a->pieces[h[m].piece].flip;
      if (h[m].piece == rp[k] && h[m].out != flip)
        hx = m;
      if (h[m].piece == out && h[m].out != flip)
        ho = m;
      if (h[m].piece == in && h[m].out == flip)
        hi = m;
    }
    if (hx == deg || hi == deg || ho == deg)
      return 2;
    return (hx + deg - ho) % deg < (hi + deg - ho) % deg;
  }
  return 2;
}

/* Whether a point of the edge of a piece lies within the piece: 1, 0, or 2
 * at one of its ends or where the order along the edge is not told, decided
 * exactly (#meets_order_exact) */
static int
arr_piece_holds_point(const Arr *a, const ArrPiece *p, const MeetPoint *m)
{
  const uint32_t ends[2] = {p->from, p->to};
  bool within = true;
  for (int k = 0; k < 2; k++)
  {
    ArrMeet am;
    if (! arr_node_exact(a, ends[k], &am))
      return 2;
    MeetPoint end = arr_meet_point(&am);
    int c = meets_order_exact(&a->e[p->edge], a->ccw && a->ccw[p->edge], m,
      &end);
    if (c != -1 && c != 1)
      return 2;
    within = within && c == (k == 0 ? 1 : -1);
  }
  return within;
}

/* Count in @p c the points where a segment crosses a piece, every one decided
 * exactly; false where the segment touches the piece or passes an end of it */
static bool
arr_piece_segment_crossings(const Arr *a, const ArrPiece *p, const Edge *s,
  int *c)
{
  const Edge *e = &a->e[p->edge];
  if (e->ext->centred || e->ext->from)
    return false;
  if (! arr_is_arc(e))
  {
    IntersectResult r = linesegm_intersect(s->x1, s->y1, s->x2, s->y2, e->x1,
      e->y1, e->x2, e->y2);
    if (r.type == INTERSECT_NONE)
      return true;
    if (cross_product_sign(s->x1, s->y1, s->x2, s->y2, e->x1, e->y1, e->x2,
        e->y2) == 0)
      return false;
    MeetPoint m = {0};
    m.kind = MEET_SEGSEG;
    m.p = s; m.q = e;
    int in = arr_piece_holds_point(a, p, &m);
    *c += (in == 1);
    return in != 2;
  }
  ArcsegMeet m[2];
  int n = arcsegm_meet_exact(s->x1, s->y1, s->x2, s->y2, e, m);
  if (n < 0)
    return false;
  for (int k = 0; k < n; k++)
  {
    MeetPoint at = {0};
    bool inner = false;
    switch (m[k].kind)
    {
      case ARCSEG_AT_SEGMENT_START:
      case ARCSEG_AT_SEGMENT_END:
      case ARCSEG_AT_ARC_START:
      case ARCSEG_AT_ARC_END:
        at.kind = MEET_VERTEX;
        arcsegm_meet_point(s->x1, s->y1, s->x2, s->y2, e, &m[k], &at.x,
          &at.y);
        break;
      default:
        at.kind = MEET_SEGARC;
        at.p = s; at.q = e;
        at.sigma = m[k].sigma;
        inner = (m[k].sigma != 0);
    }
    int in = arr_piece_holds_point(a, p, &at);
    if (in == 2 || (in == 1 && ! inner))
      return false;
    *c += in;
  }
  return true;
}

/*
 * Whether a point no piece of ring y passes through lies within the ring: 1,
 * 0, or 2 where it is not told. A segment from it to a point beyond the box
 * of y crosses y an odd number of times where it does, every crossing decided
 * exactly, so it tells a point a rounding step from the ring, which the
 * intervals of #arr_piece_ray do not. A segment touching y or passing one of
 * its nodes is left for one in another direction
 */
static int
arr_point_in_ring_exact(const Arr *a, const uint32_t *rp, const uint32_t *roff,
  uint32_t y, double vx, double vy)
{
  double box[4] = {vx, vx, vy, vy};
  for (uint32_t m = roff[y]; m < roff[y + 1]; m++)
  {
    const double *b = arr_piece_box(a, &a->pieces[rp[m]]);
    box[0] = Min(box[0], b[0]); box[1] = Max(box[1], b[1]);
    box[2] = Min(box[2], b[2]); box[3] = Max(box[3], b[3]);
  }
  double width = Max(box[1] - box[0], box[3] - box[2]);
  static const double slopes[] = {0.34375, -0.59375, 0.796875, -0.140625};
  for (size_t k = 0; k < lengthof(slopes); k++)
  {
    Edge s;
    memset(&s, 0, sizeof(Edge));
    s.ext = EDGE_NO_EXT;
    s.etype = EDGE_LINESEG;
    s.x1 = vx; s.y1 = vy;
    s.x2 = box[1] + width; s.y2 = vy + slopes[k] * width;
    if (! isfinite(s.x2) || ! isfinite(s.y2) || ! (s.x2 > box[1]))
      return 2;
    int c = 0;
    bool told = true;
    for (uint32_t m = roff[y]; m < roff[y + 1] && told; m++)
    {
      const ArrPiece *p = &a->pieces[rp[m]];
      uint32_t n = arr_piece_nmembers(a, p);
      for (uint32_t l = 0; l < n && told; l++)
      {
        ArrPiece buf;
        told = arr_piece_segment_crossings(a, arr_piece_at(a, p, l, &buf),
          &s, &c);
      }
    }
    if (told)
      return c % 2;
  }
  return 2;
}

/*
 * Whether a point lies within ring y: 1, 0, or 2 where it is not told. The
 * point is held by the intervals @p bx and @p by and read from (@p vx,
 * @p vy), its coordinates rounded once, which lie on the side of y the point
 * does where no piece of y reaches the box holding both (#arr_piece_clear).
 * The ray from it crosses y an odd number of times where it lies within
 * (#arr_piece_ray), and a crossing the intervals do not tell is asked exactly
 * (#arr_point_in_ring_exact)
 */
static int
arr_point_in_ring(const Arr *a, const uint32_t *rp, const uint32_t *roff,
  uint32_t y, double vx, double vy, Ival bx, Ival by, bool exact)
{
  if (! exact)
  {
    double lox = ival_fmin(bx.lo, vx), hix = ival_fmax(bx.hi, vx);
    double loy = ival_fmin(by.lo, vy), hiy = ival_fmax(by.hi, vy);
    for (uint32_t m = roff[y]; m < roff[y + 1]; m++)
      if (! arr_piece_clear_all(a, &a->pieces[rp[m]], lox, hix, loy, hiy))
        return 2;
  }
  int w = 0, c = 0;
  for (uint32_t m = roff[y]; m < roff[y + 1]; m++)
  {
    /* The box test of #arr_piece_ray, read here before the call */
    const double *b = arr_piece_box(a, &a->pieces[rp[m]]);
    if (b[3] < vy || b[2] > vy || b[1] < vx)
      continue;
    if (! arr_piece_ray_all(a, &a->pieces[rp[m]], ival(vx), vy, &w, &c))
      return arr_point_in_ring_exact(a, rp, roff, y, vx, vy);
  }
  return c % 2;
}

/* Set intervals holding a point within a piece: its middle (@p k 0), half way
 * between the ends of a segment, and on the circle of an arc the point
 * C + r n with n the normal of the chord of the piece, right of it where the
 * piece turns counterclockwise, for any sweep, or likewise the middle of the
 * half before it (1) or after it (2); false where the intervals do not hold
 * it */
static bool
arr_piece_middle(const Arr *a, const ArrPiece *p, int k, Ival *x, Ival *y)
{
  if (p->chain != UINT32_MAX || p->from == p->to)
    return false;
  const ArrNode *f = &a->nodes[p->from], *t = &a->nodes[p->to];
  uint32_t j = p->edge;
  /* The ends of the piece, then those of the half of it */
  Ival fx = f->bx, fy = f->by, tx = t->bx, ty = t->by;
  for (int half = 0; half < (k ? 2 : 1); half++)
  {
    if (half && k == 1)
    {
      tx = *x; ty = *y;
    }
    else if (half)
    {
      fx = *x; fy = *y;
    }
    if (arr_is_arc(&a->e[j]))
    {
      if (! arr_arc_chord_normal_point(a, j, ival_sub(tx, fx),
            ival_sub(ty, fy), a->ccw[j], x, y))
        return false;
    }
    else
    {
      *x = ival_mul(ival(0.5), ival_add(fx, tx));
      *y = ival_mul(ival(0.5), ival_add(fy, ty));
    }
  }
  return isfinite(x->lo) && isfinite(x->hi) && isfinite(y->lo) &&
    isfinite(y->hi);
}

/*
 * Whether ring x lies within ring y: 1, 0, or 2 where it cannot be told.
 * The rings bound one region, so they never cross, and x lies within y
 * where any of its points not on y does: a vertex node of x that y does not
 * pass through, whose coordinates are exact, and a vertex lying on a piece
 * of y would be a node of it. The ray from it crosses y an odd number of
 * times (#arr_piece_ray)
 */
static int
arr_ring_within(const Arr *a, const uint32_t *rp, const uint32_t *roff,
  uint32_t x, uint32_t y, bool *mark)
{
  for (uint32_t k = roff[y]; k < roff[y + 1]; k++)
  {
    const ArrPiece *p = &a->pieces[rp[k]];
    mark[p->from] = mark[p->to] = true;
  }
  /* Every such node in turn, until the ray from one is told. A crossing is
   * read at its coordinates, rounded once: they lie on the side of y the
   * crossing does where no piece of y reaches the box holding both
   * (#arr_piece_clear) */
  int result = 2;
  for (uint32_t k = roff[x]; k < roff[x + 1] && result == 2; k++)
  {
    uint32_t v = a->pieces[rp[k]].from;
    if (mark[v])
      continue;
    const ArrNode *nd = &a->nodes[v];
    result = arr_point_in_ring(a, rp, roff, y, nd->x, nd->y, nd->bx, nd->by,
      nd->vertex);
  }
  /* And from the middle of every piece, whose ray meets y away from the
   * nodes of both, as where the arcs of concentric circles end at one
   * height, and from its quarters, where the middles stand at the height of
   * the top of a circle or of a node too, as in a figure of two symmetries */
  for (int h = 0; h < 3 && result == 2; h++)
    for (uint32_t k = roff[x]; k < roff[x + 1] && result == 2; k++)
    {
      Ival tx, ty;
      if (arr_piece_middle(a, &a->pieces[rp[k]], h, &tx, &ty))
        result = arr_point_in_ring(a, rp, roff, y, 0.5 * (tx.lo + tx.hi),
          0.5 * (ty.lo + ty.hi), tx, ty, false);
    }
  for (uint32_t k = roff[y]; k < roff[y + 1]; k++)
  {
    const ArrPiece *p = &a->pieces[rp[k]];
    mark[p->from] = mark[p->to] = false;
  }
  return result;
}

/*
 * The surfaces the rings bound: a ring lying within an odd number of the
 * others is a hole of the innermost of them, which lies within one ring
 * fewer; every other ring is a shell. A ring lies within another only where
 * the box of its nodes lies within the box of the other's pieces
 * (#arr_ring_box), so the rings asked of each other are the pairs whose
 * boxes of pieces meet (#arr_box_pairs), each asked both ways. Where the
 * nodes of a ring are too close to another to be told from it, the outermost
 * ring, the one holding the piece @p outer, lies within no other, and a ring
 * touching it is told where it does (#arr_ring_within_at_node)
 */
static ArrangeStatus
arr_surfaces(const Arr *a, uint32_t nrings, const uint32_t *rp,
  const uint32_t *roff, uint32_t outer, int32_t *owner)
{
  double (*box)[4] = palloc(sizeof(double[4]) * Max(nrings, 1u));
  double (*nbox)[4] = palloc(sizeof(double[4]) * Max(nrings, 1u));
  for (uint32_t i = 0; i < nrings; i++)
    arr_ring_box(a, rp, roff[i], roff[i + 1], box[i], nbox[i]);
  uint32_t npairs;
  ArrPair *pairs = arr_box_pairs((const double (*)[4]) box, nrings, &npairs);
  bool *mark = palloc0(sizeof(bool) * Max(a->nnodes, 1u));
  uint32_t *depth = palloc0(sizeof(uint32_t) * Max(nrings, 1u));
  /* The rings each lies within, as a list per ring */
  uint32_t cap = Max(nrings, 4u), nin = 0;
  uint32_t *in_x = palloc(sizeof(uint32_t) * cap);
  uint32_t *in_y = palloc(sizeof(uint32_t) * cap);
  ArrangeStatus st = ARR_ANSWERED;
  for (uint32_t k = 0; k < npairs && st == ARR_ANSWERED; k++)
    for (int way = 0; way < 2 && st == ARR_ANSWERED; way++)
    {
      uint32_t x = way ? pairs[k].j : pairs[k].i;
      uint32_t y = way ? pairs[k].i : pairs[k].j;
      const double *bx = nbox[x], *by = box[y];
      if (bx[0] < by[0] || bx[1] > by[1] || bx[2] < by[2] || bx[3] > by[3])
        continue;
      int r = arr_ring_within(a, rp, roff, x, y, mark);
      if (r == 2 && arr_ring_holds(rp, roff, x, outer))
        r = 0;
      else if (r == 2 && arr_ring_holds(rp, roff, y, outer))
        r = arr_ring_within_at_node(a, rp, roff, x, y);
      if (r == 2)
        st = ARR_SHELLS;
      else if (r == 1)
      {
        depth[x]++;
        if (nin == cap)
        {
          cap *= 2;
          in_x = repalloc(in_x, sizeof(uint32_t) * cap);
          in_y = repalloc(in_y, sizeof(uint32_t) * cap);
        }
        in_x[nin] = x; in_y[nin] = y; nin++;
      }
    }
  for (uint32_t i = 0; i < nrings; i++)
    owner[i] = -1;
  for (uint32_t k = 0; k < nin && st == ARR_ANSWERED; k++)
  {
    uint32_t x = in_x[k], y = in_y[k];
    if (depth[x] % 2 == 1 && depth[y] + 1 == depth[x])
      owner[x] = (int32_t) y;
  }
  for (uint32_t i = 0; i < nrings && st == ARR_ANSWERED; i++)
    if (depth[i] % 2 == 1 && owner[i] < 0)
      st = ARR_SHELLS;
  pfree(box); pfree(nbox); pfree(pairs); pfree(mark); pfree(depth);
  pfree(in_x);
  pfree(in_y);
  return st;
}

/**
 * @brief Release the rings an arrangement answers
 */
void
arrange_rings_free(MeosArray **rings, uint32_t nrings)
{
  if (! rings)
    return;
  for (uint32 i = 0; i < nrings; i++)
    meos_array_destroy(rings[i]);
  pfree(rings);
  return;
}

/* The root of an edge's class of segments running along each other, halving
 * the path walked */
static uint32_t
arr_class_root(uint32_t *parent, uint32_t i)
{
  while (parent[i] != i)
  {
    parent[i] = parent[parent[i]];
    i = parent[i];
  }
  return i;
}

/* Points of one line in their order along it: by x, then by y, which on a
 * line that is not vertical is the order of x alone, and on a vertical one
 * that of y */
static inline int
arr_line_cmp(const POINT2D *p, const POINT2D *q)
{
  if (p->x != q->x)
    return (p->x < q->x) ? -1 : 1;
  if (p->y != q->y)
    return (p->y < q->y) ? -1 : 1;
  return 0;
}

/* Sort the points of a line with their order written into the sort, as
 * #arr_sweep_sort does */
#define ST_SORT arr_line_sort
#define ST_ELEMENT_TYPE POINT2D
#define ST_COMPARE(a, b) arr_line_cmp(a, b)
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/* The place of a point among the distinct sorted points of a line it is one
 * of */
static uint32_t
arr_line_find(const POINT2D *pts, uint32_t npts, const POINT2D *p)
{
  uint32_t lo = 0, hi = npts;
  while (hi - lo > 1)
  {
    uint32_t mid = lo + (hi - lo) / 2;
    if (arr_line_cmp(&pts[mid], p) <= 0)
      lo = mid;
    else
      hi = mid;
  }
  return lo;
}

/* Where the edges of an arrangement went when the segments running along
 * each other were merged (#arr_merge_overlaps): an edge in a class of one is
 * the edge at newof, and the edges of a larger class, whose root is root,
 * are the scount stretches from sfirst on of that root. Where some edges are
 * linework, line tells whether it runs along each merged edge */
typedef struct
{
  uint32_t *root;
  uint32_t *newof;
  uint32_t *sfirst;
  uint32_t *scount;
  bool *line;
} ArrMerge;

static ArrMeet arr_node_end(const Arr *a, uint32_t v, bool last);

/* An end of a stretch, as #meets_order_exact reads it, at the coordinates its
 * node is written at: the crossing of an edge with an arc carries the root it
 * is */
static MeetPoint
arr_stretch_end(const Arr *a, uint32_t v, bool last)
{
  const ArrNode *nd = &a->nodes[v];
  ArrMeet m = (! nd->vertex && ! nd->origin && arr_node_arc_crossing(nd)) ?
    nd->meet : arr_node_end(a, v, last);
  MeetPoint result = arr_meet_point(&m);
  result.x = a->nodes[v].x;
  result.y = a->nodes[v].y;
  return result;
}

/* The last of the pieces from k on that are one stretch: those of one edge
 * that follow each other along it, each bounding the region (result) and with
 * it on the same side (flip) */
static uint32_t
arr_stretch_last(const Arr *a, uint32_t k)
{
  const ArrPiece *p = &a->pieces[k];
  for (; k + 1 < a->npieces; k++)
  {
    const ArrPiece *q = &a->pieces[k + 1];
    if (q->edge != p->edge || ! q->result || q->flip != p->flip ||
        q->from != a->pieces[k].to)
      break;
  }
  return k;
}

/* Hand over the stretches of the boundary of the first operand, on one side
 * alone of each of their pieces */
static void
arr_region_stretches(Arr *a)
{
  for (uint32_t k = 0, last; k < a->npieces; k = last + 1)
  {
    last = k;
    const ArrPiece *p = &a->pieces[k];
    if (! p->result)
      continue;
    last = arr_stretch_last(a, k);
    MeetPoint from = arr_stretch_end(a, p->from, false);
    MeetPoint to = arr_stretch_end(a, a->pieces[last].to, true);
    a->fn(a->state, &a->e[p->edge], &from, &to);
  }
  return;
}

/**
 * @brief Fill the cells of the matrix of two operands from the pieces of
 * their boundaries
 * @details The winding number on a side of a piece holds that of the first
 * operand and #ARR_SECOND times that of the second, and the union of the
 * surfaces of an operand covers a side where its own is positive. The
 * boundary of an operand is where that changes, so a piece across which it
 * changes for one of them runs in the interior or the exterior of the other,
 * and in its boundary where it changes for both. Two boundaries that share no
 * piece at a node both reach meet there in a point. The sides of the pieces
 * are all the faces of the plane
 * @return #ARR_DEPTH where a winding number is negative or exceeds the number
 * of surfaces of its operand, which rings crossing themselves give
 */
static ArrangeStatus
arr_relate_cells(Arr *a)
{
  enum { CELL_IN, CELL_BD, CELL_EX };
  int8_t (*m)[3] = a->cells;
  uint8_t *ends = palloc0(sizeof(uint8_t) * Max(a->nnodes, 1u));
  ArrangeStatus st = ARR_ANSWERED;
  m[CELL_EX][CELL_EX] = 2;
  for (uint32_t k = 0; k < a->npieces && st == ARR_ANSWERED; k++)
  {
    ArrPiece *p = &a->pieces[k];
    const int side[2] = {p->left, p->right};
    bool in[2][2];   /* By operand and side */
    for (int s = 0; s < 2; s++)
    {
      int first = (int16_t) (side[s] & (ARR_SECOND - 1));
      int second = (side[s] - first) / ARR_SECOND;
      if (first < 0 || second < 0 || first > a->members[0] ||
          second > a->members[1])
        st = ARR_DEPTH;
      in[0][s] = first > 0;
      in[1][s] = second > 0;
      m[in[0][s] ? CELL_IN : CELL_EX][in[1][s] ? CELL_IN : CELL_EX] = 2;
    }
    bool bd1 = in[0][0] != in[0][1], bd2 = in[1][0] != in[1][1];
    /* Read by #arr_region_stretches */
    p->result = bd1;
    p->flip = in[0][1];
    if (! bd1 && ! bd2)
      continue;
    m[bd1 ? CELL_BD : in[0][0] ? CELL_IN : CELL_EX]
      [bd2 ? CELL_BD : in[1][0] ? CELL_IN : CELL_EX] = 1;
    uint8_t reach = (bd1 ? 1 : 0) | (bd2 ? 2 : 0);
    ends[p->from] |= reach;
    ends[p->to] |= reach;
  }
  for (uint32_t v = 0; v < a->nnodes && m[CELL_BD][CELL_BD] < 0; v++)
    if (ends[v] == 3)
      m[CELL_BD][CELL_BD] = 0;
  pfree(ends);
  if (st == ARR_ANSWERED && a->fn)
    arr_region_stretches(a);
  return st;
}

/**
 * @brief Fill the cells of the matrix of linework and an area from the pieces
 * of the linework and of the boundary of the area
 * @details Linework winds around nothing, so a piece of it lies inside or
 * outside the area on both its sides, or along its boundary where the winding
 * number of the area is zero on one side of it alone. A piece of the boundary
 * the linework does not run along lies outside the linework. Every end of a
 * piece of the linework is a point of it, of its boundary where an odd number
 * of its edges end there and of its interior otherwise, and lies on the
 * boundary of the area where a piece of that ends there too, or as the piece
 * lies
 * @return #ARR_DEPTH where a winding number is negative or exceeds the number
 * of surfaces of the area, which rings crossing themselves give
 */
static ArrangeStatus
arr_relate_line_cells(Arr *a)
{
  enum { CELL_IN, CELL_BD, CELL_EX };
  int8_t (*m)[3] = a->cells;
  /* Where each node lies in the area, as a cell more one, where a piece of
   * the linework ends at it, whether the boundary of the area reaches it,
   * and whether it bounds the linework */
  uint8_t *at = palloc0(sizeof(uint8_t) * Max(a->nnodes, 1u));
  bool *bound = palloc0(sizeof(bool) * Max(a->nnodes, 1u));
  bool *odd = palloc0(sizeof(bool) * Max(a->nnodes, 1u));
  ArrangeStatus st = ARR_ANSWERED;
  m[CELL_EX][CELL_IN] = m[CELL_EX][CELL_EX] = 2;
  for (uint32_t k = 0; k < a->npieces && st == ARR_ANSWERED; k++)
  {
    const ArrPiece *p = &a->pieces[k];
    int left = p->left / ARR_SECOND, right = p->right / ARR_SECOND;
    if (left < 0 || right < 0 || left > a->members[1] ||
        right > a->members[1])
      st = ARR_DEPTH;
    bool bd = (left > 0) != (right > 0);
    if (bd)
      bound[p->from] = bound[p->to] = true;
    if (! p->line)
    {
      if (bd)
        m[CELL_EX][CELL_BD] = 1;
      continue;
    }
    int cell = bd ? CELL_BD : (left > 0) ? CELL_IN : CELL_EX;
    m[CELL_IN][cell] = 1;
    at[p->from] = at[p->to] = (uint8_t) (cell + 1);
  }
  for (uint32_t v = 0; v < a->nodd; v++)
    if (a->odd[v])
    {
      uint32_t r = arr_node_rep(a, v);
      odd[r] = ! odd[r];
    }
  for (uint32_t v = 0; v < a->nnodes; v++)
  {
    if (! at[v])
      continue;
    int8_t *c = &m[odd[v] ? CELL_BD : CELL_IN][bound[v] ? CELL_BD : at[v] - 1];
    *c = Max(*c, 0);
  }
  pfree(at); pfree(bound); pfree(odd);
  return st;
}

/**
 * @brief Replace the segments running along each other by the stretches
 * they share, each weighted by the segments running along it
 * @details Two segments run along each other where they lie on one line and
 * share a stretch of it (#linesegm_intersect, exact), and the segments
 * related that way, directly or through others, lie on one line. Every end
 * of the stretch two of them share is an end of one of them, an input
 * vertex, so the line is cut at the ends of the segments of the class alone,
 * ordered along it by their coordinates (#arr_line_cmp) and decided exactly.
 * Each stretch between two consecutive ends is written once, in the order
 * of the line, weighted by the segments covering it, each counted by its
 * sense: plus one where it runs in the order of the line, minus one where it
 * runs against it. That is the rise of the winding number across the stretch
 * all of them together give, so the stretch stands for them; a stretch
 * whose weight is zero bounds nothing and is left out, unless linework runs
 * along it. The pairs asked are those whose boxes meet (#arr_box_pairs).
 * @param[in] edges The edges of the curves
 * @param[in] base The weight of each edge, NULL where each is one curve
 * @param[in] nline Number of leading edges that are linework
 * @param[in] pairs,npairs The pairs of edges whose boxes meet
 * @param[out] merged The edges, every class written as its stretches
 * @param[out] weights The weight of each of them
 * @param[out] mg Where every edge went, released by the caller
 * @return false where no two segments run along each other, which leaves
 * the edges as they are
 */
static bool
arr_merge_overlaps(const MeosArray *edges, const int32_t *base,
  uint32_t nline, const ArrPair *pairs, uint32_t npairs, MeosArray **merged,
  int32_t **weights, ArrMerge *mg)
{
  uint32_t n = edges->count;
  const Edge *e = (const Edge *) edges->elems;
  uint32_t *parent = NULL;
  for (uint32_t k = 0; k < npairs; k++)
  {
    uint32_t i = pairs[k].i, j = pairs[k].j;
    if (arr_is_arc(&e[i]) || arr_is_arc(&e[j]) || e[i].ext->from || e[j].ext->from)
      continue;
    /* Segments whose directions are not parallel do not run along each
     * other, which the bound of the cross product of their directions shows
     * for most pairs without the meeting test (#arr_cross_ival) */
    Ival par = arr_cross_ival(e[i].x1, e[i].y1, e[i].x2, e[i].y2, e[j].x1,
      e[j].y1, e[j].x2, e[j].y2);
    if (par.lo > 0.0 || par.hi < 0.0)
      continue;
    IntersectResult r = linesegm_intersect(e[i].x1, e[i].y1, e[i].x2,
      e[i].y2, e[j].x1, e[j].y1, e[j].x2, e[j].y2);
    if (r.type != INTERSECT_OVERLAP)
      continue;
    if (! parent)
    {
      parent = palloc(sizeof(uint32_t) * n);
      for (uint32_t m = 0; m < n; m++)
        parent[m] = m;
    }
    uint32_t ri = arr_class_root(parent, i), rj = arr_class_root(parent, j);
    if (ri != rj)
      parent[Max(ri, rj)] = Min(ri, rj);
  }
  if (! parent)
    return false;

  /* The members of each class, class by class, in the order of the edges */
  uint32_t *root = palloc(sizeof(uint32_t) * n);
  uint32_t *moff = palloc0(sizeof(uint32_t) * (n + 1));
  for (uint32_t i = 0; i < n; i++)
  {
    root[i] = arr_class_root(parent, i);
    moff[root[i] + 1]++;
  }
  for (uint32_t i = 0; i < n; i++)
    moff[i + 1] += moff[i];
  uint32_t *members = palloc(sizeof(uint32_t) * n);
  uint32_t *fill = palloc(sizeof(uint32_t) * n);
  memcpy(fill, moff, sizeof(uint32_t) * n);
  for (uint32_t i = 0; i < n; i++)
    members[fill[root[i]]++] = i;
  pfree(fill);

  /* A class of m segments writes at most 2m - 1 stretches */
  MeosArray *out = meos_array_create(sizeof(Edge));
  int32_t *w = palloc(sizeof(int32_t) * 2 * n);
  POINT2D *pts = palloc(sizeof(POINT2D) * 2 * n);
  int32_t *rise = palloc(sizeof(int32_t) * 2 * n);
  mg->root = root;
  mg->newof = palloc(sizeof(uint32_t) * n);
  mg->sfirst = palloc0(sizeof(uint32_t) * n);
  mg->scount = palloc0(sizeof(uint32_t) * n);
  /* The linework running along each stretch, counted as the weight is */
  int32_t *cover = nline ? palloc(sizeof(int32_t) * 2 * n) : NULL;
  mg->line = nline ? palloc(sizeof(bool) * 2 * n) : NULL;
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t r = root[i], m = moff[r + 1] - moff[r];
    if (m == 1)
    {
      mg->newof[i] = out->count;
      w[out->count] = base ? base[i] : 1;
      if (nline)
        mg->line[out->count] = (i < nline);
      /* The copy reads the record of the input edge, which outlives the
       * merged edges, released without their records */
      meos_array_add_intl(out, (void *) &e[i]);
      continue;
    }
    mg->newof[i] = UINT32_MAX;
    /* A class is written where its first member stands */
    if (r != i)
      continue;
    mg->sfirst[r] = out->count;
    const uint32_t *mem = &members[moff[r]];
    uint32_t npts = 0;
    for (uint32_t k = 0; k < m; k++)
    {
      pts[npts].x = e[mem[k]].x1; pts[npts++].y = e[mem[k]].y1;
      pts[npts].x = e[mem[k]].x2; pts[npts++].y = e[mem[k]].y2;
    }
    arr_line_sort(pts, npts);
    uint32_t nd = 1;
    for (uint32_t k = 1; k < npts; k++)
      if (arr_line_cmp(&pts[k], &pts[nd - 1]) != 0)
        pts[nd++] = pts[k];
    memset(rise, 0, sizeof(int32_t) * nd);
    if (nline)
      memset(cover, 0, sizeof(int32_t) * nd);
    for (uint32_t k = 0; k < m; k++)
    {
      const Edge *s = &e[mem[k]];
      POINT2D p1 = {s->x1, s->y1}, p2 = {s->x2, s->y2};
      bool forward = arr_line_cmp(&p1, &p2) < 0;
      uint32_t lo = arr_line_find(pts, nd, forward ? &p1 : &p2);
      uint32_t hi = arr_line_find(pts, nd, forward ? &p2 : &p1);
      int32_t up = base ? base[mem[k]] : 1;
      rise[lo] += forward ? up : - up;
      rise[hi] -= forward ? up : - up;
      if (mem[k] < nline)
      {
        cover[lo]++; cover[hi]--;
      }
    }
    int32_t weight = 0, along = 0;
    for (uint32_t k = 0; k + 1 < nd; k++)
    {
      weight += rise[k];
      if (nline)
        along += cover[k];
      if (weight == 0 && along == 0)
        continue;
      w[out->count] = weight;
      if (nline)
        mg->line[out->count] = (along > 0);
      edges_add_segment(out, &pts[k], &pts[k + 1]);
    }
    mg->scount[r] = out->count - mg->sfirst[r];
  }
  pfree(pts); pfree(rise); pfree(members); pfree(moff);
  pfree(parent);
  if (cover)
    pfree(cover);
  *merged = out;
  *weights = w;
  return true;
}

/* Append a pair to an array of pairs, growing it as needed */
static inline void
arr_pair_add(ArrPair **pairs, uint32_t *count, uint32_t *cap, uint32_t i,
  uint32_t j)
{
  if (*count == *cap)
  {
    *cap *= 2;
    *pairs = repalloc(*pairs, sizeof(ArrPair) * (*cap));
  }
  (*pairs)[*count].i = i;
  (*pairs)[*count].told = ARR_TOLD_NONE;
  (*pairs)[(*count)++].j = j;
}

/* Whether the boxes of two edges meet, as #arr_box_pairs reads them */
static inline bool
arr_boxes_meet(const double (*box)[4], uint32_t s, uint32_t t)
{
  return ! (box[t][0] > box[s][1] || box[s][0] > box[t][1] ||
    box[t][2] > box[s][3] || box[s][2] > box[t][3]);
}

/**
 * @brief Return the pairs of merged edges whose boxes meet, read off the
 * pairs of the edges they come from
 * @details An edge kept whole keeps its pairs. A stretch of a class lies on
 * a segment of the class that covers it, so its box lies within that
 * segment's, and a box it meets is met by the segment's: the pairs of the
 * stretches of a class are read off the edges its segments pair with, each
 * of them once, which a stamp of the class marks, as the meeting test asked
 * twice of one pair would add its crossing twice. Two classes are paired
 * once, from the one of the smaller root. Two stretches of one class lie on
 * one line and meet only at the ends they share, which are nodes already
 * @param[in] box The box of every merged edge
 * @param[in] pairs,npairs The pairs of the edges they come from
 * @param[in] n Number of the edges they come from
 * @param[in] mg Where every edge went (#arr_merge_overlaps)
 * @param[out] nout Number of pairs returned
 */
static ArrPair *
arr_mapped_pairs(const double (*box)[4], const ArrPair *pairs,
  uint32_t npairs, uint32_t n, const ArrMerge *mg, uint32_t *nout)
{
  uint32_t cap = Max(npairs, 16u), count = 0;
  ArrPair *out = palloc(sizeof(ArrPair) * cap);
  /* The edges each class's segments pair with, class by class */
  uint32_t *poff = palloc0(sizeof(uint32_t) * (n + 1));
  for (uint32_t k = 0; k < npairs; k++)
  {
    uint32_t i = pairs[k].i, j = pairs[k].j;
    uint32_t ni = mg->newof[i], nj = mg->newof[j];
    if (ni != UINT32_MAX && nj != UINT32_MAX)
    {
      arr_pair_add(&out, &count, &cap, ni, nj);
      out[count - 1].told = pairs[k].told;
      continue;
    }
    if (ni == UINT32_MAX)
      poff[mg->root[i] + 1]++;
    if (nj == UINT32_MAX)
      poff[mg->root[j] + 1]++;
  }
  for (uint32_t r = 0; r < n; r++)
    poff[r + 1] += poff[r];
  uint32_t *partner = palloc(sizeof(uint32_t) * Max(poff[n], 1u));
  uint32_t *fill = palloc(sizeof(uint32_t) * Max(n, 1u));
  memcpy(fill, poff, sizeof(uint32_t) * n);
  for (uint32_t k = 0; k < npairs; k++)
  {
    uint32_t i = pairs[k].i, j = pairs[k].j;
    if (mg->newof[i] == UINT32_MAX)
      partner[fill[mg->root[i]]++] = j;
    if (mg->newof[j] == UINT32_MAX)
      partner[fill[mg->root[j]]++] = i;
  }
  pfree(fill);
  /* The edge kept whole, or the root of the class, already read for the
   * class being read */
  uint32_t *stamp = palloc0(sizeof(uint32_t) * Max(n, 1u));
  for (uint32_t r = 0; r < n; r++)
  {
    if (poff[r + 1] == poff[r])
      continue;
    uint32_t s0 = mg->sfirst[r], s1 = s0 + mg->scount[r];
    for (uint32_t k = poff[r]; k < poff[r + 1]; k++)
    {
      uint32_t x = partner[k];
      uint32_t key = (mg->newof[x] != UINT32_MAX) ? x : mg->root[x];
      if (stamp[key] == r + 1)
        continue;
      stamp[key] = r + 1;
      if (mg->newof[x] != UINT32_MAX)
      {
        for (uint32_t s = s0; s < s1; s++)
          if (arr_boxes_meet(box, s, mg->newof[x]))
            arr_pair_add(&out, &count, &cap, s, mg->newof[x]);
        continue;
      }
      uint32_t q = mg->root[x];
      if (q <= r)
        continue;
      uint32_t t0 = mg->sfirst[q], t1 = t0 + mg->scount[q];
      for (uint32_t s = s0; s < s1; s++)
        for (uint32_t t = t0; t < t1; t++)
          if (arr_boxes_meet(box, s, t))
            arr_pair_add(&out, &count, &cap, s, t);
    }
  }
  pfree(stamp); pfree(partner); pfree(poff);
  *nout = count;
  return out;
}

static ArrangeStatus arr_stretches_write(Arr *a, int sgn, uint32_t outer,
  ArrStretch **out, uint32_t *nout);

/* Write every node of a piece the answer holds, one bounding the region of
 * sense @p sgn (#arr_rings) or a piece of linework outside it where the
 * linework is answered (#arr_lines_points), that no double holds and that
 * the intervals placed, wider than a few units in the last place
 * (#arr_meet_ival), at its coordinates rounded from the exact point
 * (#meet_point_bounds), so that only the vertices written are rounded and
 * each once; one the bounds do not place keeps the middle of its intervals.
 * A node of no such piece is never written and is left as the intervals
 * placed it */
static void
arr_nodes_narrow(Arr *a, int sgn)
{
  bool *written = palloc0(sizeof(bool) * Max(a->nnodes, 1u));
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    const ArrPiece *p = &a->pieces[k];
    bool inl = sgn * p->left >= 1;
    if (inl != (sgn * p->right >= 1) ||
        (a->lout && ! inl && arr_weight(a, p->edge) == 0))
      written[p->from] = written[p->to] = true;
  }
  for (uint32_t v = 0; v < a->nnodes; v++)
  {
    ArrNode *nd = &a->nodes[v];
    if (! nd->tower || ! written[v])
      continue;
    if (coord_few_ulps(nd->x, (nd->bx.hi - nd->bx.lo) / 2) &&
        coord_few_ulps(nd->y, (nd->by.hi - nd->by.lo) / 2))
      continue;
    (void) arr_node_place(nd, &nd->bx, &nd->by);
  }
  pfree(written);
  return;
}

/**
 * @brief Answer the linework and the points a labelled arrangement holds
 * beside its region: the pieces of the linework where no surface winds,
 * and whether each point lies outside the surfaces and off the linework
 * @details A piece of linework winds as much on either side, as it adds
 * nothing to the winding number (#arr_weight), and lies outside the region
 * where that number is not one at least in the sense @p sgn. A point lies
 * on the linework where it lies on one of its segments, decided exactly
 * (#point_on_segment_exact), and within the region where the ray from it
 * crosses the surfaces' pieces to a winding number of one at least
 * (#arr_piece_ray); a point on a piece of the surfaces is not told
 * @param[in,out] a Arrangement, labelled, its nodes written
 * @param[in] sgn Sense of the region
 */
static ArrangeStatus
arr_lines_points(Arr *a, int sgn)
{
  if (a->lout)
  {
    *a->lout = meos_array_create(sizeof(ArrangePiece));
    for (uint32_t k = 0; k < a->npieces; k++)
    {
      const ArrPiece *p = &a->pieces[k];
      if (arr_weight(a, p->edge) != 0 || sgn * p->left >= 1)
        continue;
      const ArrNode *n1 = &a->nodes[p->from], *n2 = &a->nodes[p->to];
      ArrangePiece piece = {n1->x, n1->y, n2->x, n2->y, 0.0, 0.0, false,
        false};
      meos_array_add_intl(*a->lout, &piece);
    }
  }
  for (uint32_t i = 0; i < a->npts; i++)
  {
    double x = a->pts[i].x, y = a->pts[i].y;
    bool covered = false;
    for (uint32_t k = 0; k < a->nlines && ! covered; k++)
    {
      const Edge *l = &a->lines[k];
      covered = point_on_segment_exact(x, y, l->x1, l->y1, l->x2, l->y2);
    }
    int w = 0, c = 0;
    for (uint32_t k = 0; k < a->npieces && ! covered; k++)
      if (! arr_piece_ray(a, &a->pieces[k], ival(x), y, &w, &c))
        return ARR_MEETING;
    a->pkeep[i] = ! covered && sgn * w < 1;
  }
  return ARR_ANSWERED;
}

/* A place the bounds of the certificate leave to the exact checks of the
 * written rings: a written vertex and the written ends of a piece it may lie
 * too near, kept in the certificate of the arrangement, its array doubling as
 * #arr_cut doubles the cuts */
static void
arr_cert_place(const Arr *a, double vx, double vy, double ax, double ay,
  double bx, double by)
{
  ArrangeCert *c = a->cert;
  if (c->nplaces == c->capplaces)
  {
    c->capplaces = c->capplaces ? 2 * c->capplaces : 16;
    c->places = c->places ?
      repalloc(c->places, sizeof(double[6]) * c->capplaces) :
      palloc(sizeof(double[6]) * c->capplaces);
  }
  double *f = c->places[c->nplaces++];
  f[0] = vx; f[1] = vy; f[2] = ax; f[3] = ay; f[4] = bx; f[5] = by;
}

/* Whether the point P lies farther than D from the segment AB, D not
 * negative: the sign of the distance of the point to the segment less D,
 * which #point_segment_offset_sign reads exactly for every finite double */
static inline bool
cert_point_seg_far_exact(double px, double py, double ax, double ay,
  double bx, double by, double d)
{
  const double p[2] = {px, py}, a[2] = {ax, ay}, b[2] = {bx, by};
  return point_segment_offset_sign(p, a, b, 2, d) > 0;
}

static pg_attribute_always_inline void arr_piece_write(const Arr *a,
  const ArrPiece *p, ArrangePiece *out);

/* The displacement of a written vertex, half the sum of the spacing
 * of the doubles on the larger side of each coordinate */
static inline double
cert_ulp_up(double x)
{
  /* The spacing above |x|, as #double_bits_upper_gap gives it */
  double ax = fabs(x), gap;
  uint64 bits;
  if (! isfinite(ax))
    return INFINITY;
  memcpy(&bits, &ax, sizeof(bits));
  (void) double_bits_upper_gap(bits, &gap);
  return gap;
}

static inline double
cert_delta(double x, double y)
{
  return 0.5 * (cert_ulp_up(x) + cert_ulp_up(y));
}

/* Whether the written arc through a, m and b is minor, its angle at m
 * obtuse, (a - m).(b - m) < 0: the cross product of (a - m) and the
 * quarter turn of (b - m), which #cross_product_sign reads exactly for
 * every finite double */
static bool
cert_arc_minor(const ArrangePiece *w)
{
  return cross_product_sign(w->mx, w->my, w->x1, w->y1, w->y2, w->mx,
    w->my, w->x2) < 0;
}

/* The bound H of the written form of an arc piece against its exact
 * arc (H2): with (c', r') the circle through the three
 * written points, in intervals, and (c, r) the exact circle of the edge,
 * H = |c - c'| + |r - r'| + r' (pi/2)(|c - c'| / r' + delta / (r - delta)),
 * INFINITY where a bound does not hold (a flat arc, a whole circle). Its
 * delta @p dl is the larger of its ends', which #cert_unit_fill reads once
 * for the piece */
static double
cert_arc_h(const Arr *a, const ArrPiece *p, double dl)
{
  const Edge *e = &a->e[p->edge];
  if (! e->ext->centred)
  {
    return INFINITY;
  }
  if (p->from == p->to)
  {
    return INFINITY;
  }
  ArrangePiece w;
  arr_piece_write(a, p, &w);
  /* An arc of next to no sweep is written as its chord (#arr_piece_write):
   * its bound is delta and the exact arc's sagitta over the chord grown by
   * 2 delta, rounded up */
  if (! w.arc)
  {
    double c = hypot(w.x2 - w.x1, w.y2 - w.y1) * (1.0 + 4.0 * DBL_EPSILON);
    double cg = (c + 2.0 * dl) * (1.0 + 4.0 * DBL_EPSILON);
    double q = cg * cg / 4.0, r = e->ext->radius;
    if (! (q < r * r * (1.0 - 1e-9)))
      return INFINITY;
    double sex = q / (r + sqrt(r * r - q) * (1.0 - 4.0 * DBL_EPSILON));
    return (dl + sex) * (1.0 + 1e-10) + 4.0 * DBL_MIN;
  }
  /* The circle through the three written points, its centre taken from
   * the middle one (#arc_circle_filter) */
  EdgeExt weext;
  Edge we = EDGE_SEGMENT_INIT;
  edge_ext_attach(&we, &weext);
  we.ext->sx = w.x1; we.ext->sy = w.y1; we.ext->mx = w.mx; we.ext->my = w.my;
  we.ext->ex = w.x2; we.ext->ey = w.y2;
  double wox, woy;
  ArcsegFilter fx, fy, fw, fr2;
  arc_circle_filter(&we, &wox, &woy, &fx, &fy, &fw, &fr2);
  Ival iw = arr_filter_ival(fw);
  Ival ux = ival_div(arr_filter_ival(fx), iw);
  Ival uy = ival_div(arr_filter_ival(fy), iw);
  bool circle_ok = isfinite(ux.lo) && isfinite(ux.hi) && isfinite(uy.lo) &&
    isfinite(uy.hi);
  Ival dcx = ival_sub(ival_add(ival(wox), ux), ival(e->ext->cx));
  Ival dcy = ival_sub(ival_add(ival(woy), uy), ival(e->ext->cy));
  Ival dc2 = ival_dot(dcx, dcy, dcx, dcy),
    r2 = ival_div(arr_filter_ival(fr2), ival_mul(iw, iw));
  /* Each square root, correctly rounded, moved outward a step (#ival_out) */
  double dc = ival_out(0.0, sqrt(ival_fmax(dc2.hi, 0.0))).hi;
  Ival rs = ival_out(sqrt(ival_fmax(r2.lo, 0.0)), sqrt(ival_fmax(r2.hi, 0.0)));
  double rlo = ival_fmax(rs.lo, 0.0), rhi = rs.hi;
  double r = e->ext->radius;
  double dr = Max(rhi - r, r - rlo);
  double h2 = INFINITY;
  if (circle_ok && rlo > 0.0 && r > dl)
  {
    double s1 = dc / rlo, s2 = dl / (r - dl);
    if (s1 <= 1.0 && s2 <= 1.0)
      h2 = (dc + dr + rhi * (M_PI / 2.0) * (s1 + s2)) * (1.0 + 1e-12) +
        4.0 * DBL_MIN;
  }
  /* H3, of a minor written arc turning as its exact piece
   * turns. Along the written circle (c', r') the signed distance to the
   * exact one, |P - c| - r, is (r' - r) + (c' - c).u, a sum of 1, cos and
   * sin, within rho = 3.5 |c' - c|^2 / r' where |c' - c| <= r' / 2. At the
   * three written points it is their distance to the exact circle, at most
   * e, so on the written arc it is at most L (e + rho) + rho, with
   * L = C / la + C / lb + C^2 / (la lb) bounding the three interpolating
   * functions by the chords: on a minor arc |sin| of half an angle within
   * it is at most C / 2r'. Matching the two arcs by the angle about c,
   * linear between the ends, adds (pi / 2) delta, as in H2; a chord past
   * 6 delta keeps the two sweeps from differing by a turn. Each term is
   * rounded up */
  double h3 = INFINITY;
  if (circle_ok && rlo > 0.0 && dc <= 0.5 * rlo && r > 2.0 * dl)
  {
    /* The chords by the square root of their squares, within 1.5 epsilon
     * where no square overflows and their sum is normal, so moved 4
     * epsilon; elsewhere H3 is not read */
    double ax = w.x2 - w.x1, ay = w.y2 - w.y1;
    double ux1 = w.mx - w.x1, uy1 = w.my - w.y1;
    double ux2 = w.mx - w.x2, uy2 = w.my - w.y2;
    double cn2 = ax * ax + ay * ay, la2 = ux1 * ux1 + uy1 * uy1,
      lb2 = ux2 * ux2 + uy2 * uy2;
    bool ok = cn2 >= 0x1p-968 && la2 >= 0x1p-968 && lb2 >= 0x1p-968 &&
      cn2 <= DBL_MAX && la2 <= DBL_MAX && lb2 <= DBL_MAX;
    double cn = ok ? sqrt(cn2) : 0.0;
    double cl = cn * (1.0 + 4.0 * DBL_EPSILON);
    double clo = cn * (1.0 - 4.0 * DBL_EPSILON);
    double la = ok ? sqrt(la2) * (1.0 - 4.0 * DBL_EPSILON) : 0.0;
    double lb = ok ? sqrt(lb2) * (1.0 - 4.0 * DBL_EPSILON) : 0.0;
    bool ccw = p->flip ? ! a->ccw[p->edge] : a->ccw[p->edge];
    if (ok && la > 0.0 && lb > 0.0 &&
        clo > 6.0 * dl * (1.0 + 1e-10) && cert_arc_minor(&w) &&
        (cross_product_sign(w.x1, w.y1, w.mx, w.my, w.x1, w.y1, w.x2,
          w.y2) > 0) == ccw)
    {
      /* Each written end lies within delta of its exact end, on the exact
       * circle, so within delta of that circle: only the middle is read */
      Ival qx = ival_sub(ival(w.mx), ival(e->ext->cx));
      Ival qy = ival_sub(ival(w.my), ival(e->ext->cy));
      Ival q2 = ival_dot(qx, qy, qx, qy);
      Ival qs = ival_out(sqrt(ival_fmax(q2.lo, 0.0)),
        sqrt(ival_fmax(q2.hi, 0.0)));
      double em = ival_fmax(dl, Max(qs.hi - r, r - qs.lo));
      double rho = 3.5 * dc * dc / rlo;
      double lam = cl / la + cl / lb + cl * cl / (la * lb);
      h3 = (lam * (em + rho) + rho + (M_PI / 2.0) * dl) * (1.0 + 1e-10) +
        4.0 * DBL_MIN;
    }
  }
  double h23 = Min(h2, h3);
  /* H1, the chord bound of a minor arc: delta, the exact
   * arc's sagitta for the chord grown by 2 delta and the radius r, and the
   * written one, s <= c |(b - a) x (m - a)| / (2 |m - a| |m - b|), each
   * rounded up; minor where (a - m).(b - m) < 0, exactly. Its first two
   * terms, read first, bound it from below, the written sagitta never
   * negative and every operation after monotone: where they reach the
   * smaller of H2 and H3 the rest is not read */
  double h1 = INFINITY;
  double c = hypot(w.x2 - w.x1, w.y2 - w.y1) * (1.0 + 4.0 * DBL_EPSILON);
  double cg = (c + 2.0 * dl) * (1.0 + 4.0 * DBL_EPSILON);
  double q = cg * cg / 4.0;
  if (q < r * r * (1.0 - 1e-9))
  {
    double sex = q / (r + sqrt(r * r - q) * (1.0 - 4.0 * DBL_EPSILON));
    double h1lo = (dl + sex) * (1.0 + 1e-10) + 4.0 * DBL_MIN;
    if (h1lo < h23)
    {
      /* A middle rounded onto an end: the written piece is the chord */
      bool onend = (w.mx == w.x1 && w.my == w.y1) ||
        (w.mx == w.x2 && w.my == w.y2);
      if (onend)
        h1 = h1lo;
      else if (cert_arc_minor(&w))
      {
        double cr = fabs((w.x2 - w.x1) * (w.my - w.y1) -
          (w.y2 - w.y1) * (w.mx - w.x1));
        double la = hypot(w.mx - w.x1, w.my - w.y1);
        double lb = hypot(w.mx - w.x2, w.my - w.y2);
        if (la > 0.0 && lb > 0.0)
        {
          double swr = c * cr / (2.0 * la * lb);
          h1 = (dl + sex + swr) * (1.0 + 1e-10) + 4.0 * DBL_MIN;
        }
      }
    }
  }
  double h = Min(h1, h23);
  return isfinite(h) ? h : INFINITY;
}

/* Whether a point lies farther than D from the written arc piece of
 * the centred edge e from node s to node t: from the exact
 * circle (c, r), whose distance never exceeds the arc's, by the exact signs
 * of |P - C|^2 - (r +- D)^2; near the circle, only where the point's
 * direction lies outside the span (exact orientations against the rounded
 * ends) and both ends lie farther than D + 4 delta */
static bool
cert_arc_far_exact(double px, double py, const Edge *e, bool ccw,
  const ArrNode *ns, const ArrNode *nt, double d)
{
  double t[4][2] = {{px, -e->ext->cx}, {py, -e->ext->cy}, {e->ext->radius, d},
    {e->ext->radius, -d}};
  ExactSum sm[4];
  for (int k = 0; k < 4; k++)
    exact_sum_set(&sm[k], t[k], 2);
  PolyTerm out[3] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}}, {-1.0, 2, {2, 2}}};
  if (polynomial_sign_exact(sm, out, 3) > 0)
    return true;
  if (e->ext->radius > d)
  {
    PolyTerm in[3] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}}, {-1.0, 2, {3, 3}}};
    if (polynomial_sign_exact(sm, in, 3) < 0)
      return true;
  }
  /* Near the circle: the span from s to t in the sense the piece turns */
  double sx = ns->x, sy = ns->y, tx = nt->x, ty = nt->y;
  if (! ccw)
  {
    double u = sx; sx = tx; tx = u;
    u = sy; sy = ty; ty = u;
  }
  int st = cross_product_sign(e->ext->cx, e->ext->cy, sx, sy, e->ext->cx, e->ext->cy, tx, ty);
  int sp = cross_product_sign(e->ext->cx, e->ext->cy, sx, sy, e->ext->cx, e->ext->cy, px, py);
  int pt = cross_product_sign(e->ext->cx, e->ext->cy, px, py, e->ext->cx, e->ext->cy, tx, ty);
  bool inside = (st >= 0) ? (sp >= 0 && pt >= 0) : ! (sp < 0 && pt < 0);
  if (inside)
    return false;
  double de = nextafter(d + 4.0 * Max(cert_delta(ns->x, ns->y),
    cert_delta(nt->x, nt->y)), INFINITY);
  for (int l = 0; l < 2; l++)
  {
    double ex = l ? nt->x : ns->x, ey = l ? nt->y : ns->y;
    double u[3][2] = {{px, -ex}, {py, -ey}, {de, 0.0}};
    ExactSum su[3];
    for (int k = 0; k < 3; k++)
      exact_sum_set(&su[k], u[k], (k == 2) ? 1 : 2);
    PolyTerm f[3] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}}, {-1.0, 2, {2, 2}}};
    if (polynomial_sign_exact(su, f, 3) <= 0)
      return false;
  }
  return true;
}

/* Whether the direction (ux, uy) from the centre of a centred edge
 * lies within the span from node s to node t in the sense @p ccw, its
 * boundary included, by exact orientations */
static bool
cert_dir_in_span(const Edge *e, bool ccw, const ArrNode *ns, const ArrNode *nt,
  double ux, double uy)
{
  double sx = ns->x - e->ext->cx, sy = ns->y - e->ext->cy;
  double tx = nt->x - e->ext->cx, ty = nt->y - e->ext->cy;
  if (! ccw)
  {
    double w = sx; sx = tx; tx = w;
    w = sy; sy = ty; ty = w;
  }
  int st = cross_product_sign(0.0, 0.0, sx, sy, 0.0, 0.0, tx, ty);
  int su = cross_product_sign(0.0, 0.0, sx, sy, 0.0, 0.0, ux, uy);
  int ut = cross_product_sign(0.0, 0.0, ux, uy, 0.0, 0.0, tx, ty);
  return (st >= 0) ? (su >= 0 && ut >= 0) : ! (su < 0 && ut < 0);
}

/* Whether the point (X, Y), held in intervals, lies outside the span
 * of the centred edge e from node s to node t in the sense @p ccw, as the
 * intervals decide it; false where they cannot tell */
static bool
cert_ipoint_outside_span(const Edge *e, bool ccw, const ArrNode *ns,
  const ArrNode *nt, Ival x, Ival y)
{
  double sx = ns->x, sy = ns->y, tx = nt->x, ty = nt->y;
  if (! ccw)
  {
    double w = sx; sx = tx; tx = w;
    w = sy; sy = ty; ty = w;
  }
  int st = cross_product_sign(e->ext->cx, e->ext->cy, sx, sy, e->ext->cx, e->ext->cy, tx, ty);
  Ival ux = ival_sub(x, ival(e->ext->cx)), uy = ival_sub(y, ival(e->ext->cy));
  Ival vsx = ival_sub(ival(sx), ival(e->ext->cx)),
    vsy = ival_sub(ival(sy), ival(e->ext->cy));
  Ival vtx = ival_sub(ival(tx), ival(e->ext->cx)),
    vty = ival_sub(ival(ty), ival(e->ext->cy));
  int su = ival_sign(ival_cross(vsx, vsy, ux, uy));
  int ut = ival_sign(ival_cross(ux, uy, vtx, vty));
  if (st >= 0)
    return su == -1 || ut == -1;
  return su == -1 && ut == -1;
}

/* Whether every point where the segment A B meets the circle of the
 * centred edge e is decided, in intervals, to lie off the arc piece s t
 * (outside its span) or off the segment */
static bool
cert_seg_circle_off_arc(double ax, double ay, double bx, double by,
  const Edge *e, bool ccw, const ArrNode *ns, const ArrNode *nt)
{
  Ival dx = ival_sub(ival(bx), ival(ax)), dy = ival_sub(ival(by), ival(ay));
  Ival fx = ival_sub(ival(ax), ival(e->ext->cx)),
    fy = ival_sub(ival(ay), ival(e->ext->cy));
  Ival qa = ival_dot(dx, dy, dx, dy);
  Ival qb = ival_mul(ival(2.0), ival_dot(fx, fy, dx, dy));
  Ival qc = ival_sub(ival_dot(fx, fy, fx, fy),
    ival_mul(ival(e->ext->radius), ival(e->ext->radius)));
  Ival disc = ival_sub(ival_mul(qb, qb), ival_mul(ival(4.0), ival_mul(qa, qc)));
  if (disc.hi < 0.0)
    return true;
  Ival sq = ival_sqrt(disc), two_a = ival_mul(ival(2.0), qa);
  for (int sg = -1; sg <= 1; sg += 2)
  {
    Ival num = (sg < 0) ? ival_sub(ival_neg(qb), sq) :
      ival_add(ival_neg(qb), sq);
    Ival t = ival_div(num, two_a);
    if (! isfinite(t.lo) || ! isfinite(t.hi))
      return false;
    if (t.hi < 0.0 || t.lo > 1.0)
      continue;
    Ival x = ival_add(ival(ax), ival_mul(t, dx));
    Ival y = ival_add(ival(ay), ival_mul(t, dy));
    if (! cert_ipoint_outside_span(e, ccw, ns, nt, x, y))
      return false;
  }
  return true;
}

/* Whether the points where the circles of two centred edges meet are
 * each decided, in intervals, to lie outside the span of one of the arcs */
static bool
cert_circles_off_arcs(const Edge *e1, bool ccw1, const ArrNode *s1,
  const ArrNode *t1, const Edge *e2, bool ccw2, const ArrNode *s2,
  const ArrNode *t2)
{
  Ival c1x, c1y, r1, c2x, c2y, r2;
  arr_circle(e1, &c1x, &c1y, &r1);
  arr_circle(e2, &c2x, &c2y, &r2);
  Ival dx = ival_sub(c2x, c1x), dy = ival_sub(c2y, c1y);
  Ival d2 = ival_dot(dx, dy, dx, dy);
  Ival al = ival_div(ival_add(ival_sub(r1, r2), d2), ival_mul(ival(2.0), d2));
  Ival h2 = ival_sub(ival_div(r1, d2), ival_mul(al, al));
  if (! isfinite(al.lo) || ! isfinite(h2.hi))
    return false;
  Ival h = ival_sqrt(h2);
  for (int sg = -1; sg <= 1; sg += 2)
  {
    Ival hh = (sg < 0) ? ival_neg(h) : h;
    Ival x = ival_add(ival_add(c1x, ival_mul(al, dx)),
      ival_mul(hh, ival_neg(dy)));
    Ival y = ival_add(ival_add(c1y, ival_mul(al, dy)),
      ival_mul(hh, dx));
    if (! cert_ipoint_outside_span(e1, ccw1, s1, t1, x, y) &&
        ! cert_ipoint_outside_span(e2, ccw2, s2, t2, x, y))
      return false;
  }
  return true;
}

/* The sign of X - K sqrt(Q), X and K given by one-term polynomials of
 * @p sm (indices x and k), Q by @p q (non-negative): by their signs, then of
 * X^2 - K^2 Q */
static int
cert_x_minus_ksqrt(const ExactSum *sm, int x, int k, const PolyTerm *q, int nq)
{
  PolyTerm px[1] = {{1.0, 1, {x}}}, pk[1] = {{1.0, 1, {k}}};
  int xs = polynomial_sign_exact(sm, px, 1);
  int ks = polynomial_sign_exact(sm, pk, 1);
  int qs = polynomial_sign_exact(sm, q, nq);
  int kq = (qs == 0) ? 0 : ks;
  if (xs != kq)
    return (xs > kq) ? 1 : -1;
  if (xs == 0)
    return 0;
  PolyTerm f[8];
  int n = 0;
  f[n++] = (PolyTerm) {1.0, 2, {x, x}};
  for (int j = 0; j < nq; j++)
  {
    PolyTerm t = q[j];
    t.coef = -t.coef;
    t.sum[t.deg++] = k;
    t.sum[t.deg++] = k;
    f[n++] = t;
  }
  return xs * polynomial_sign_exact(sm, f, n);
}

/* A segment A B against an arc piece of the circle (c, r): apart by
 * more than D where it keeps out of the circle grown by D or within it
 * shrunk by D; otherwise, where it meets the circle at all (its ends on
 * either side, or both outside with the foot of c within it and the line
 * within r of c) it is left to the exact fallback; where it does not, the
 * points of the arc nearest it are its ends (tested apart) or the points of
 * the circle on the segment's normal through c within the span, at the
 * signed distance h + sg r from its line, h = C / L,
 * C = (B - A) x (c - A), L = |B - A|, each tested against D exactly */
static bool
cert_seg_arc_interior_far(double ax, double ay, double bx, double by,
  const Edge *e, bool ccw, const ArrNode *ns, const ArrNode *nt, double d)
{
  double rd = nextafter(e->ext->radius + d, INFINITY);
  if (cert_point_seg_far_exact(e->ext->cx, e->ext->cy, ax, ay, bx, by, rd))
    return true;
  /* Sums: 0 A' = bx - ax, 1 B' = by - ay, 2 cx - ax, 3 cy - ay,
   * 4 cx - bx, 5 cy - by, 6 r, 7 scratch */
  double t[8][2] = {{bx, -ax}, {by, -ay}, {e->ext->cx, -ax}, {e->ext->cy, -ay},
    {e->ext->cx, -bx}, {e->ext->cy, -by}, {e->ext->radius, 0.0}, {0.0, 0.0}};
  ExactSum sm[8];
  for (int k = 0; k < 7; k++)
    exact_sum_set(&sm[k], t[k], (k == 6) ? 1 : 2);
  PolyTerm fa[3] = {{1.0, 2, {2, 2}}, {1.0, 2, {3, 3}}, {-1.0, 2, {6, 6}}};
  PolyTerm fb[3] = {{1.0, 2, {4, 4}}, {1.0, 2, {5, 5}}, {-1.0, 2, {6, 6}}};
  int sa = polynomial_sign_exact(sm, fa, 3),
    sb = polynomial_sign_exact(sm, fb, 3);
  if (sa <= 0 || sb <= 0)
  {
    if (sa < 0 && sb < 0 && e->ext->radius > d)
    {
      /* Both ends within: inside the circle shrunk by D where both ends are */
      const double r2[2] = {e->ext->radius, -d};
      exact_sum_set(&sm[7], r2, 2);
      PolyTerm ga[3] = {{1.0, 2, {2, 2}}, {1.0, 2, {3, 3}}, {-1.0, 2, {7, 7}}};
      PolyTerm gb[3] = {{1.0, 2, {4, 4}}, {1.0, 2, {5, 5}}, {-1.0, 2, {7, 7}}};
      if (polynomial_sign_exact(sm, ga, 3) < 0 &&
          polynomial_sign_exact(sm, gb, 3) < 0)
        return true;
    }
    /* An end on or within the circle: it crosses the circle, which the
     * intervals may place off the arc */
    if (! cert_seg_circle_off_arc(ax, ay, bx, by, e, ccw, ns, nt))
      return false;
  }
  /* Both ends outside: the segment dips within where the foot of c lies
   * within it and C^2 < r^2 L^2 */
  PolyTerm dot1[2] = {{-1.0, 2, {2, 0}}, {-1.0, 2, {3, 1}}};
  PolyTerm dot2[2] = {{1.0, 2, {4, 0}}, {1.0, 2, {5, 1}}};
  bool footin = polynomial_sign_exact(sm, dot1, 2) < 0 &&
    polynomial_sign_exact(sm, dot2, 2) < 0;
  if (! footin)
    return true;      /* the nearest points are ends, tested apart */
  PolyTerm dip[5] = {{1.0, 4, {0, 0, 3, 3}}, {-2.0, 4, {0, 1, 2, 3}},
    {1.0, 4, {1, 1, 2, 2}}, {-1.0, 4, {6, 6, 0, 0}}, {-1.0, 4, {6, 6, 1, 1}}};
  if (polynomial_sign_exact(sm, dip, 5) <= 0 &&
      ! cert_seg_circle_off_arc(ax, ay, bx, by, e, ccw, ns, nt))
    return false;     /* the line may meet the arc within the segment */
  /* No crossing: the normal points within the span, against D */
  double nx = -(by - ay), ny = bx - ax;
  PolyTerm ll[2] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}}};
  for (int sg = -1; sg <= 1; sg += 2)
  {
    if (! cert_dir_in_span(e, ccw, ns, nt, sg * nx, sg * ny))
      continue;
    /* |h + sg r| > D: C - (D - sg r) L > 0 or C - (-D - sg r) L < 0, the
     * sign of C - K L read from C^2 - K^2 L^2 and the signs */
    PolyTerm cterm[2] = {{1.0, 2, {0, 3}}, {-1.0, 2, {1, 2}}};
    int cs = polynomial_sign_exact(sm, cterm, 2);
    bool apart = false;
    for (int side = 0; side < 2 && ! apart; side++)
    {
      const double kk[2] = {side ? -d : d, -sg * e->ext->radius};
      exact_sum_set(&sm[7], kk, 2);
      PolyTerm pk[1] = {{1.0, 1, {7}}};
      int ks = polynomial_sign_exact(sm, pk, 1);
      int diff;
      if (cs != ks)
        diff = (cs > ks) ? 1 : -1;
      else if (cs == 0)
        diff = 0;
      else
      {
        PolyTerm f[5] = {{1.0, 4, {0, 0, 3, 3}}, {-2.0, 4, {0, 1, 2, 3}},
          {1.0, 4, {1, 1, 2, 2}}, {-1.0, 4, {7, 7, 0, 0}},
          {-1.0, 4, {7, 7, 1, 1}}};
        diff = cs * polynomial_sign_exact(sm, f, 5);
      }
      apart = side ? diff < 0 : diff > 0;
    }
    (void) ll;
    if (! apart)
      return false;
  }
  return true;
}

/* Two arc pieces of distinct circles: apart by more than D where the
 * circles grown and shrunk by D stay apart; where the circles meet, left to
 * the exact fallback; otherwise the nearest points are ends (tested apart)
 * or the points on the line of centres within both spans, at
 * |sqrt(U) + a2 r2 - a1 r1|, U = |c2 - c1|^2, tested against D exactly */
static bool
cert_arc_arc_interior_far(const Edge *e1, bool ccw1, const ArrNode *s1n,
  const ArrNode *t1n, const Edge *e2, bool ccw2, const ArrNode *s2n,
  const ArrNode *t2n, double d)
{
  if (e1->ext->cx == e2->ext->cx && e1->ext->cy == e2->ext->cy)
    return true;    /* concentric: the ends decide */
  double t[3][2] = {{e2->ext->cx, -e1->ext->cx}, {e2->ext->cy, -e1->ext->cy}, {0.0, 0.0}};
  ExactSum sm[4];
  for (int k = 0; k < 2; k++)
    exact_sum_set(&sm[k], t[k], 2);
  PolyTerm qu[2] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}}};
  /* The circles meet where (r1 - r2)^2 <= U <= (r1 + r2)^2 */
  const double ka[3] = {e1->ext->radius, e2->ext->radius, 0.0},
    kb[3] = {e1->ext->radius, -e2->ext->radius, 0.0};
  exact_sum_set(&sm[2], ka, 2);
  exact_sum_set(&sm[3], kb, 2);
  PolyTerm fo[3] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}}, {-1.0, 2, {2, 2}}};
  PolyTerm fi[3] = {{1.0, 2, {0, 0}}, {1.0, 2, {1, 1}}, {-1.0, 2, {3, 3}}};
  if (polynomial_sign_exact(sm, fo, 3) <= 0 &&
      polynomial_sign_exact(sm, fi, 3) >= 0 &&
      ! cert_circles_off_arcs(e1, ccw1, s1n, t1n, e2, ccw2, s2n, t2n))
    return false;   /* the circles may meet on both arcs: the fallback */
  double ux = e2->ext->cx - e1->ext->cx, uy = e2->ext->cy - e1->ext->cy;
  for (int a1 = -1; a1 <= 1; a1 += 2)
  {
    if (! cert_dir_in_span(e1, ccw1, s1n, t1n, a1 * ux, a1 * uy))
      continue;
    for (int a2 = -1; a2 <= 1; a2 += 2)
    {
      if (! cert_dir_in_span(e2, ccw2, s2n, t2n, a2 * ux, a2 * uy))
        continue;
      /* |sqrt(U) - K| > D, K = a1 r1 - a2 r2: sqrt(U) > K + D or
       * sqrt(U) < K - D, i.e.
       * (K + D) - 1 sqrt(U) < 0 or (K - D) - sqrt(U) > 0 */
      const double k1[3] = {a1 * e1->ext->radius, -a2 * e2->ext->radius, d};
      const double one[1] = {1.0};
      exact_sum_set(&sm[2], k1, 3);
      exact_sum_set(&sm[3], one, 1);
      bool apart = cert_x_minus_ksqrt(sm, 2, 3, qu, 2) < 0;
      if (! apart)
      {
        const double k2[3] = {a1 * e1->ext->radius, -a2 * e2->ext->radius, -d};
        exact_sum_set(&sm[2], k2, 3);
        apart = cert_x_minus_ksqrt(sm, 2, 3, qu, 2) > 0;
      }
      if (! apart)
        return false;
    }
  }
  return true;
}

/**
 * @brief Return whether the point P lies farther than @p d from the segment
 * A B, decided exactly (#cert_point_seg_far_exact)
 */
bool
point_segment_far_exact(double px, double py, double ax, double ay,
  double bx, double by, double d)
{
  return cert_point_seg_far_exact(px, py, ax, ay, bx, by, d);
}

/* Whether two segments cross or touch other than at an end both
 * share, by exact orientations (#cross_product_sign) */
static bool
cert_segs_cross_exact(double ax, double ay, double bx, double by, double cx,
  double cy, double dx, double dy)
{
  bool shared = (ax == cx && ay == cy) || (ax == dx && ay == dy) ||
    (bx == cx && by == cy) || (bx == dx && by == dy);
  int o1 = cross_product_sign(ax, ay, bx, by, ax, ay, cx, cy);
  int o2 = cross_product_sign(ax, ay, bx, by, ax, ay, dx, dy);
  int o3 = cross_product_sign(cx, cy, dx, dy, cx, cy, ax, ay);
  int o4 = cross_product_sign(cx, cy, dx, dy, cx, cy, bx, by);
  if (o1 == 0 && o2 == 0)
    return true;   /* collinear: left to the fallback, which decides it */
  if (shared)
    return false;
  return o1 * o2 <= 0 && o3 * o4 <= 0;
}

/* Whether a point lies more than @p d from the piece of edge i between nodes
 * s and t, by squared distances in doubles */
static inline bool
cert_far(const Arr *a, uint32_t i, uint32_t s, uint32_t t, double px,
  double py, double d)
{
  const ArrNode *ns = &a->nodes[s], *nt = &a->nodes[t];
  const Edge *e = &a->e[i];
  double d2 = d * d;
  if (! arr_is_arc(e))
  {
    return cert_point_seg_far_exact(px, py, ns->x, ns->y, nt->x, nt->y, d);
  }
  double vx = px - e->ext->cx, vy = py - e->ext->cy;
  bool in = true;
  if (s != t)
  {
    double sx = ns->x - e->ext->cx, sy = ns->y - e->ext->cy;
    double tx = nt->x - e->ext->cx, ty = nt->y - e->ext->cy;
    if (! a->ccw[i])
    {
      double ux = sx, uy = sy;
      sx = tx; sy = ty; tx = ux; ty = uy;
    }
    double st = sx * ty - sy * tx, sv = sx * vy - sy * vx,
      vt = vx * ty - vy * tx;
    in = (st >= 0.0) ? (sv >= 0.0 && vt >= 0.0) : ! (sv < 0.0 && vt < 0.0);
  }
  if (in)
  {
    double r2 = vx * vx + vy * vy, lo = e->ext->radius - d, hi = e->ext->radius + d;
    return r2 > hi * hi || (lo > 0.0 && r2 < lo * lo);
  }
  double ax = px - ns->x, ay = py - ns->y, bx = px - nt->x, by = py - nt->y;
  return Min(ax * ax + ay * ay, bx * bx + by * by) > d2;
}

/* A written piece the certificate reads, a kept piece or a member
 * of a kept chain (#arr_piece_member): its box, its edge's (grown by the
 * margin, #arr_cert_pad) for an arc, its bound H (#cert_arc_h for an arc,
 * the larger delta of its ends for a segment) and the larger delta of its
 * ends */
typedef struct
{
  ArrPiece p;
  double box[4];
  double h, dl;
} CertUnit;

static void
cert_unit_fill(const Arr *a, const ArrPiece *p, CertUnit *u)
{
  const ArrNode *f = &a->nodes[p->from], *t = &a->nodes[p->to];
  u->p = *p;
  u->dl = Max(cert_delta(f->x, f->y), cert_delta(t->x, t->y));
  if (arr_is_arc(&a->e[p->edge]))
  {
    memcpy(u->box, a->box[p->edge], sizeof(double[4]));
    u->h = cert_arc_h(a, p, u->dl);
    return;
  }
  u->box[0] = Min(f->x, t->x); u->box[1] = Max(f->x, t->x);
  u->box[2] = Min(f->y, t->y); u->box[3] = Max(f->y, t->y);
  u->h = u->dl;
}

/* The ends of the written piece @p up against the written piece @p uq:
 * each end but one they share lies apart from it, by D from a segment
 * (#cert_far) and by 5 delta + 2 H of the arc from an arc
 * (#cert_arc_far_exact), where it lies in the box of @p uq grown by that
 * margin */
static void
cert_unit_ends(const Arr *a, const CertUnit *up, const CertUnit *uq,
  double gap, double d)
{
  const ArrPiece *p = &up->p, *q = &uq->p;
  uint32_t j = q->edge;
  const Edge *ej = &a->e[j];
  bool jarc = arr_is_arc(ej);
  const double *qb = uq->box;
  double hq = uq->h, dp = up->dl;
  double pend = jarc ? (isfinite(hq) ?
    (5.0 * dp + 2.0 * hq) * (1.0 + 4.0 * DBL_EPSILON) + 4.0 * DBL_MIN :
    INFINITY) : d;
  if (! (gap <= pend))
    return;
  const ArrNode *qf = &a->nodes[q->from], *qt = &a->nodes[q->to];
  for (int l = 0; l < 2; l++)
  {
    uint32_t v = l ? p->to : p->from;
    if (v == q->from || v == q->to)
      continue;
    double px = a->nodes[v].x, py = a->nodes[v].y;
    if (px < qb[0] - pend || px > qb[1] + pend || py < qb[2] - pend ||
        py > qb[3] + pend)
      continue;
    bool apart;
    if (jarc)
    {
      if (! isfinite(hq) || ! ej->ext->centred)
      {
        apart = false;
      }
      else
      {
        double dq = (5.0 * cert_delta(px, py) + 2.0 * hq) *
          (1.0 + 4.0 * DBL_EPSILON) + 4.0 * DBL_MIN;
        apart = cert_arc_far_exact(px, py, ej, a->ccw[j], qf, qt, dq);
      }
    }
    else
      apart = cert_far(a, j, q->from, q->to, px, py, d);
    if (! apart)
    {
      arr_cert_place(a, px, py, qf->x, qf->y, qt->x, qt->y);
    }
  }
}

/* Two written pieces whose boxes, each grown by its margin, meet: where
 * they share no end, two segments cross nowhere and a pair with an arc
 * keeps apart in its interior, by 2 (H_p + H_q); and the ends of each lie
 * apart from the other (#cert_unit_ends). Each test reads its own margin
 * against the gap of the two boxes */
static void
cert_unit_pair(const Arr *a, const CertUnit *up, const CertUnit *uq,
  double d)
{
  const ArrPiece *p = &up->p, *q = &uq->p;
  uint32_t i = p->edge, j = q->edge;
  const Edge *ei = &a->e[i], *ej = &a->e[j];
  bool iarc = arr_is_arc(ei), jarc = arr_is_arc(ej);
  const double *pb = up->box, *qb = uq->box;
  double hp = up->h, hq = uq->h;
  double gap = Max(Max(pb[0] - qb[1], qb[0] - pb[1]),
    Max(pb[2] - qb[3], qb[2] - pb[3]));
  double pint = (isfinite(hp) && isfinite(hq)) ?
    2.0 * (hp + hq) * (1.0 + 4.0 * DBL_EPSILON) + 4.0 * DBL_MIN : INFINITY;
  bool shared = p->from == q->from || p->from == q->to ||
    p->to == q->from || p->to == q->to;
  if (! shared && gap <= pint)
  {
    const ArrNode *pf = &a->nodes[p->from], *pt = &a->nodes[p->to];
    const ArrNode *qf = &a->nodes[q->from], *qt = &a->nodes[q->to];
    if (! iarc && ! jarc)
    {
      if (cert_segs_cross_exact(pf->x, pf->y, pt->x, pt->y, qf->x, qf->y,
          qt->x, qt->y))
      {
        arr_cert_place(a, pf->x, pf->y, qf->x, qf->y, qt->x, qt->y);
      }
    }
    else if ((! iarc || ei->ext->centred) && (! jarc || ej->ext->centred))
    {
      bool ok = isfinite(hp) && isfinite(hq);
      if (ok)
      {
        if (iarc && jarc)
          ok = (ei->ext->cx == ej->ext->cx && ei->ext->cy == ej->ext->cy &&
              ei->ext->radius == ej->ext->radius) ||
            cert_arc_arc_interior_far(ei, a->ccw[i], pf, pt, ej,
              a->ccw[j], qf, qt, pint);
        else if (jarc)
          ok = cert_seg_arc_interior_far(pf->x, pf->y, pt->x, pt->y, ej,
            a->ccw[j], qf, qt, pint);
        else
          ok = cert_seg_arc_interior_far(qf->x, qf->y, qt->x, qt->y, ei,
            a->ccw[i], pf, pt, pint);
      }
      if (! ok)
      {
        arr_cert_place(a, pf->x, pf->y, qf->x, qf->y, qt->x, qt->y);
      }
    }
    else
    {
      /* An arc of an edge not centred has no exact circle to read */
      arr_cert_place(a, pf->x, pf->y, qf->x, qf->y, qt->x, qt->y);
    }
  }
  cert_unit_ends(a, up, uq, gap, d);
  cert_unit_ends(a, uq, up, gap, d);
}

/* The bounds of the rounding certificate over every written piece, kept
 * pieces and the members of kept chains alike: each written piece lies
 * within its bound H of its exact piece, and two written pieces apart by
 * more than their bounds' sum never meet as the exact ones move to them.
 * The written pieces themselves are paired, by one sweep of their boxes
 * each grown by the largest margin a test of it reads, D, 5 delta or 2 H
 * (#cert_unit_pair), so every pair a test could reach is read, the pieces
 * of one edge read against one another where it holds three or more; a
 * pair no bound keeps apart is a place left to the exact checks of the
 * written rings (#arr_cert_place). And the input lies inside: every kept
 * exact piece lies at the distance r of the input and its written form
 * within H of it, so where every H < r no point of the input changes its
 * winding number about a ring */
static pg_noinline void
cert_pairs_run(const Arr *a)
{
  /* The written pieces, in the order of the pieces, and their number on
   * each edge */
  uint32_t nu = 0;
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    const ArrPiece *p = &a->pieces[k];
    if (p->result)
      nu += arr_piece_nmembers(a, p);
  }
  CertUnit *u = palloc(sizeof(CertUnit) * Max(nu, 1u));
  uint32_t *ecount = palloc0(sizeof(uint32_t) * Max(a->n, 1u));
  nu = 0;
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    const ArrPiece *p = &a->pieces[k];
    if (! p->result)
      continue;
    uint32_t nm = arr_piece_nmembers(a, p);
    for (uint32_t l = 0; l < nm; l++)
    {
      ArrPiece q;
      arr_piece_member(a, p, l, &q);
      cert_unit_fill(a, &q, &u[nu]);
      ecount[q.edge]++;
      nu++;
    }
  }
  /* The input inside, and the box of each written piece grown by the
   * largest margin a test of it reads, D, 5 delta of its ends or 2 H,
   * rounded outward by 4 eps of the largest coordinate: two pieces whose
   * grown boxes do not meet lie farther apart than every margin a test of
   * the two reads (#cert_unit_pair) */
  double (*ubox)[4] = palloc(sizeof(double[4]) * Max(nu, 1u));
  const double up = 1.0 + 8.0 * DBL_EPSILON;
  for (uint32_t k = 0; k < nu; k++)
  {
    if (! (u[k].h < a->cert->radius))
      a->cert->failed = true;
    double m = Max(5.0 * u[k].dl, 2.0 * u[k].h) * up + 4.0 * DBL_MIN;
    double g = isfinite(m) ? ival_fmax(a->certd, m) : INFINITY;
    g = (g + 4.0 * DBL_EPSILON * a->cert->scale) * up;
    ubox[k][0] = u[k].box[0] - g; ubox[k][1] = u[k].box[1] + g;
    ubox[k][2] = u[k].box[2] - g; ubox[k][3] = u[k].box[3] + g;
  }
  uint32_t np;
  ArrPair *pr = arr_box_pairs((const double (*)[4]) ubox, nu, &np);
  /* Two pieces of one edge are read where it holds three or more */
  for (uint32_t k = 0; k < np; k++)
  {
    const CertUnit *ui = &u[pr[k].i], *uj = &u[pr[k].j];
    if (ui->p.edge == uj->p.edge)
    {
      if (ecount[ui->p.edge] < 3)
        continue;
    }
    cert_unit_pair(a, ui, uj, a->certd);
  }
  pfree(pr);
  pfree(ubox);
  pfree(ecount);
  pfree(u);
}

/* The most pairs of edges the crossings of an arrangement of stretches are
 * given room for before they are found (#arr_finish) */
#define ARR_ROOM_PAIRS 65536

/**
 * @brief Node, cut and label the edges of an arrangement set up by its
 * caller, and answer the region they wind around
 * @details As rings (#arr_rings), classified into surfaces where @p owner is
 * given, or as the stretches of its boundary where @p sout is given
 * (#arr_stretches_write). Every array the setup and the steps allocate is
 * released, but the edges, their weights and the arrays of stretches, which
 * the caller owns
 * @param[in,out] a Arrangement, its edges, nodes, ends and boxes set
 * @param[in] pairs,npairs The pairs of edges whose boxes meet, released
 */
static ArrangeStatus
arr_finish(Arr *a, ArrPair *pairs, uint32_t npairs, MeosArray ***rings,
  uint32_t *nrings, int32_t **owner, ArrStretch **sout, uint32_t *nsout)
{
  /* Room for a few cuts an edge, the doubling of #arr_cut taking over where
   * the edges cross more */
  uint32_t n = a->n;
  a->capcuts = 4 * n + 64;
  /* Two stretches whose boxes meet mostly cross once, those known to meet
   * nowhere left out before, so the pairs tell the room of the crossings, of
   * their nodes and of their two cuts, up to a bound on what is held for
   * pairs that do not cross */
  if (a->sup && npairs > n)
  {
    uint32_t room = Min(npairs, ARR_ROOM_PAIRS);
    a->capcuts = Max(a->capcuts, 2 * room + 64);
    if (a->capnodes < a->nnodes + room)
    {
      a->capnodes = a->nnodes + room;
      a->nodes = repalloc(a->nodes, sizeof(ArrNode) * a->capnodes);
    }
    a->capcross = room;
    a->cross = palloc(sizeof(ArrCross) * a->capcross);
  }
  a->cuts = palloc(sizeof(ArrCut) * a->capcuts);
  a->ncuts = 0;
  a->coff = NULL;
  /* Closed curves: as many curves start at every vertex as end there, an
   * edge counting for the curves its weight stands for */
  ArrangeStatus st = ARR_ANSWERED;
  int32_t *balance = palloc0(sizeof(int32_t) * a->nnodes);
  /* Ends found at one point are one node (#arr_same_add) */
  uint32_t *root = NULL;
  if (a->nsame > 0)
  {
    root = palloc(sizeof(uint32_t) * a->nnodes);
    for (uint32_t v = 0; v < a->nnodes; v++)
      root[v] = v;
    for (uint32_t k = 0; k < a->nsame; k++)
    {
      uint32_t r1 = arr_class_root(root, a->same[k][0]);
      uint32_t r2 = arr_class_root(root, a->same[k][1]);
      if (r1 != r2)
        root[Max(r1, r2)] = Min(r1, r2);
    }
  }
  for (uint32_t i = 0; i < n; i++)
  {
    uint32_t s = root ? arr_class_root(root, a->start[i]) : a->start[i];
    uint32_t e = root ? arr_class_root(root, a->end[i]) : a->end[i];
    balance[s] += arr_weight(a, i);
    balance[e] -= arr_weight(a, i);
  }
  if (root)
    pfree(root);
  for (uint32_t v = 0; v < a->nnodes && st == ARR_ANSWERED; v++)
    if (balance[v] != 0)
      st = ARR_NOT_CLOSED;
  pfree(balance);

  if (st == ARR_ANSWERED)
    st = arr_node_all(a, pairs, npairs);
  bool cert = a->certd > 0.0;
  if (! cert)
    pfree(pairs);
  if (st == ARR_ANSWERED)
    st = arr_pieces(a);
  if (st == ARR_ANSWERED && a->coincide)
    arr_pieces_coincide(a);
  if (st == ARR_ANSWERED)
    st = arr_order_nodes(a);
  uint32_t outer = UINT32_MAX;
  if (st == ARR_ANSWERED)
    st = arr_label_all(a, &outer);
  if (st == ARR_ANSWERED && a->cells)
    st = a->line ? arr_relate_line_cells(a) : arr_relate_cells(a);
  else if (st == ARR_ANSWERED)
  {
    /* The sense of the region: the side of the outermost piece away from the
     * outside */
    const ArrPiece *p = &a->pieces[outer];
    int inner = (p->left == 0) ? p->right : p->left;
    int sgn = (inner > 0) ? 1 : -1;
    /* Linework outermost tells no sense: the surfaces of a union with
     * linework turn counterclockwise (#arrange_union_surfaces_lines) */
    if (arr_piece_weight(a, p) == 0)
      sgn = 1;
    /* A sense the caller fixes is read as given */
    if (a->sense != 0)
      sgn = a->sense;
    uint32_t *rp = NULL, *roff = NULL;
    arr_nodes_narrow(a, sgn);
    if (sout)
      st = arr_stretches_write(a, sgn, outer, sout, nsout);
    else
    {
      st = arr_rings(a, sgn, outer, rings, nrings, owner ? &rp : NULL,
        owner ? &roff : NULL);
      if (st == ARR_ANSWERED && cert && a->ekept)
        cert_pairs_run(a);
    }
    if (st == ARR_ANSWERED && ! sout && (a->lout || a->npts > 0))
      st = arr_lines_points(a, sgn);
    if (st == ARR_ANSWERED && owner)
    {
      *owner = palloc(sizeof(int32_t) * Max(*nrings, 1u));
      st = arr_surfaces(a, *nrings, rp, roff, outer, *owner);
      if (st != ARR_ANSWERED)
      {
        pfree(*owner);
        *owner = NULL;
        arrange_rings_free(*rings, *nrings);
        *rings = NULL;
        *nrings = 0;
      }
    }
    if (rp)
    {
      pfree(rp); pfree(roff);
    }
  }
  /* Release */
  if (a->cuts)
    pfree(a->cuts);
  if (a->coff)
    pfree(a->coff);
  pfree(a->start); pfree(a->end);
  if (a->vtab)
    pfree(a->vtab);
  pfree(a->nodes);
  pfree(a->ccx); pfree(a->ccy); pfree(a->cr2); pfree(a->ccw);
  if (a->cross)
    pfree(a->cross);
  if (a->pieces)
    pfree(a->pieces);
  if (a->halves)
    pfree(a->halves);
  if (a->nrep)
    pfree(a->nrep);
  if (a->hoff)
    pfree(a->hoff);
  if (a->box)
    pfree(a->box);
  if (a->xtab)
    pfree(a->xtab);
  if (a->same)
    pfree(a->same);
  if (a->tptab)
  {
    pfree(a->tptab); pfree(a->tpnode);
  }
  if (a->choff)
  {
    pfree(a->choff); pfree(a->chmem); pfree(a->chagree); pfree(a->chnode);
    pfree(a->chw); pfree(a->chbox);
  }
  if (a->alone)
    pfree(a->alone);
  if (cert)
    pfree(pairs);
  if (a->pfirst)
    pfree(a->pfirst);
  if (a->ekept)
    pfree(a->ekept);
  return st;
}

/* The nodes of tangent points in the order of the left of their boxes */
typedef struct
{
  double lo;
  uint32_t node;
} ArrTangentBox;

static int
arr_tangent_box_cmp(const void *p, const void *q)
{
  const ArrTangentBox *a = p, *b = q;
  return (a->lo < b->lo) ? -1 : ((a->lo > b->lo) ? 1 :
    ((a->node < b->node) ? -1 : (a->node > b->node)));
}

/* Sort the nodes of tangent points with their order written into the sort,
 * as #arr_cut_sort sorts the cuts */
#define ST_SORT arr_tangent_box_sort
#define ST_ELEMENT_TYPE ArrTangentBox
#define ST_COMPARE(a, b) arr_tangent_box_cmp(a, b)
#define ST_SCOPE static
#define ST_DECLARE
#define ST_DEFINE
#include "port/sort_template.h"

/**
 * @brief Make one node of the nodes of tangent points of one value, decided
 * exactly where their boxes meet (#meets_same_point), of the @p nlist
 * nodes @p list holds where it is given
 * @return #ARR_MEETING where it is not told
 */
static ArrangeStatus
arr_same_tangents(Arr *a, const uint32_t *list, uint32_t nlist)
{
  uint32_t n = 0;
  ArrTangentBox *tb = palloc(sizeof(ArrTangentBox) *
    (list ? Max(nlist, 1u) : a->tpmask + 1));
  if (list)
  {
    for (uint32_t k = 0; k < nlist; k++)
    {
      const ArrNode *nd = &a->nodes[list[k]];
      if (! nd->tower || nd->meet.kind != MEET_TANGENT)
        continue;
      tb[n].lo = nd->bx.lo;
      tb[n++].node = list[k];
    }
  }
  else
    for (uint32_t h = 0; h <= a->tpmask; h++)
      if (a->tptab[h])
      {
        tb[n].lo = a->nodes[a->tpnode[h]].bx.lo;
        tb[n++].node = a->tpnode[h];
      }
  arr_tangent_box_sort(tb, n);
  ArrangeStatus st = ARR_ANSWERED;
  for (uint32_t k = 0; k < n && st == ARR_ANSWERED; k++)
  {
    const ArrNode *v = &a->nodes[tb[k].node];
    for (uint32_t m = k + 1; m < n && st == ARR_ANSWERED; m++)
    {
      const ArrNode *w = &a->nodes[tb[m].node];
      if (w->bx.lo > v->bx.hi)
        break;
      if (w->by.lo > v->by.hi || v->by.lo > w->by.hi)
        continue;
      MeetPoint mv = arr_meet_point(&v->meet), mw = arr_meet_point(&w->meet);
      int same = meets_same_point(&mv, &mw);
      if (same == 2)
        st = ARR_MEETING;
      else if (same == 1)
        arr_same_add(a, tb[k].node, tb[m].node);
    }
  }
  pfree(tb);
  return st;
}

/* A node of an end of a stretch at a point doubles hold exactly */
typedef struct
{
  double x, y;
  uint32_t node;
} ArrExactEnd;

static int
arr_exact_end_cmp(const void *p, const void *q)
{
  const ArrExactEnd *a = p, *b = q;
  if (a->x != b->x)
    return (a->x < b->x) ? -1 : 1;
  if (a->y != b->y)
    return (a->y < b->y) ? -1 : 1;
  return (a->node < b->node) ? -1 : (a->node > b->node);
}

/**
 * @brief Make one node of the nodes of the ends of stretches at one point
 * doubles hold exactly: where a whole circle starts, an input vertex, or a
 * tangent point of a circle of radius zero, its centre
 * @details A stretch of a whole circle keeps where it starts as such
 * (#arr_stretches_write) whatever else meets there, so the node of that end
 * is not the node of the other ends at its point (#arr_end_node), unlike
 * two tangent points of one value (#arr_same_tangents). Of the @p nlist
 * nodes @p list holds where it is given
 * @return #ARR_MEETING where it is not told
 */
static ArrangeStatus
arr_same_exact_ends(Arr *a, const uint32_t *list, uint32_t nlist)
{
  uint32_t nv = list ? nlist : a->nnodes;
  ArrExactEnd *xe = palloc(sizeof(ArrExactEnd) * Max(nv, 1u));
  uint32_t n = 0;
  for (uint32_t k = 0; k < nv; k++)
  {
    uint32_t v = list ? list[k] : k;
    const ArrNode *nd = &a->nodes[v];
    double x, y;
    /* Where a whole circle starts is (cx - r, cy) rounded once, a point the
     * doubles hold only where the difference is exact */
    if (nd->vertex ||
        (nd->origin && arr_vertex_at_origin(nd->origin, nd->x, nd->y)))
    {
      x = nd->x; y = nd->y;
    }
    else if (nd->origin || ! nd->tower ||
        ! arr_meet_exact_xy(&nd->meet, &x, &y))
      continue;
    xe[n].x = x; xe[n].y = y; xe[n++].node = v;
  }
  qsort(xe, n, sizeof(ArrExactEnd), arr_exact_end_cmp);
  for (uint32_t k = 1; k < n; k++)
    if (xe[k].x == xe[k - 1].x && xe[k].y == xe[k - 1].y)
      arr_same_add(a, xe[k - 1].node, xe[k].node);
  pfree(xe);

  /* A meeting no double holds, as the tangent point of a line x = cx - r,
   * is where a whole circle starts where #meets_same_point tells it is,
   * asked of the nodes whose boxes hold the start, in the order of the
   * left of their boxes (#arr_same_tangents) */
  ArrangeStatus st = ARR_ANSWERED;
  bool starts = false;
  for (uint32_t k = 0; k < nv && ! starts; k++)
  {
    const ArrNode *nd = &a->nodes[list ? list[k] : k];
    starts = nd->origin && arr_vertex_at_origin(nd->origin, nd->x, nd->y);
  }
  if (! starts)
    return st;
  ArrTangentBox *tb = palloc(sizeof(ArrTangentBox) * Max(nv, 1u));
  uint32_t nt = 0;
  double wmax = 0.0;
  for (uint32_t k = 0; k < nv; k++)
  {
    uint32_t v = list ? list[k] : k;
    const ArrNode *nd = &a->nodes[v];
    double x, y;
    if (! nd->tower || arr_meet_exact_xy(&nd->meet, &x, &y))
      continue;
    tb[nt].lo = nd->bx.lo;
    tb[nt++].node = v;
    wmax = Max(wmax, nd->bx.hi - nd->bx.lo);
  }
  arr_tangent_box_sort(tb, nt);
  for (uint32_t t = 0; t < nv && nt > 0 && st == ARR_ANSWERED; t++)
  {
    uint32_t v = list ? list[t] : t;
    const ArrNode *o = &a->nodes[v];
    if (! o->origin || ! arr_vertex_at_origin(o->origin, o->x, o->y))
      continue;
    MeetPoint op = {0};
    op.kind = MEET_VERTEX;
    op.x = o->x; op.y = o->y;
    /* The first box whose left may hold the start, the bound rounded down
     * so that it admits every box holding it */
    double from = nextafter(o->x - wmax, -INFINITY);
    uint32_t lo = 0, hi = nt;
    while (lo < hi)
    {
      uint32_t mid = lo + (hi - lo) / 2;
      if (tb[mid].lo < from)
        lo = mid + 1;
      else
        hi = mid;
    }
    for (uint32_t k = lo; k < nt && tb[k].lo <= o->x; k++)
    {
      const ArrNode *w = &a->nodes[tb[k].node];
      if (w->bx.hi < o->x || w->by.lo > o->y || w->by.hi < o->y)
        continue;
      MeetPoint mw = arr_meet_point(&w->meet);
      int same = meets_same_point(&mw, &op);
      if (same == 2)
      {
        st = ARR_MEETING;
        break;
      }
      if (same == 1)
        arr_same_add(a, v, tb[k].node);
    }
  }
  pfree(tb);
  return st;
}

/*
 * The arrangement of the curves and the rings bounding the region they wind
 * around: as #arrange_wound_boundary answers them where @p owner is NULL,
 * as #arrange_wound_surfaces answers them otherwise, the segments running
 * along each other read as the stretches they share where @p merge is true
 * (#arr_merge_overlaps). Where @p rel is given, the edges carry the weights
 * it holds and the cells of its matrix are filled in place of the rings
 * (#arrange_relate_areas)
 */
typedef struct
{
  const int32_t *base;    /**< The weight of each edge */
  int32_t members[2];     /**< The number of surfaces of each operand */
  int8_t (*cells)[3];     /**< The matrix */
  ArrStretchFn fn;        /**< What is handed the stretches of the boundary
                               of the first operand, or NULL */
  void *state;            /**< Its first argument */
  int outside;            /**< The winding number beyond every curve */
  uint32_t nline;         /**< Number of leading edges that are linework, the
                               first operand (#arrange_relate_line_area) */
} ArrRelate;

static ArrangeStatus
arr_arrange_merge(const MeosArray *edges, MeosArray ***rings,
  uint32_t *nrings, int32_t **owner, bool merge, const ArrRelate *rel)
{
  assert(edges); assert(rel || (rings && nrings));
  if (rings)
  {
    *rings = NULL;
    *nrings = 0;
  }
  uint32_t n = edges->count;
  if (n == 0)
    return ARR_NOT_CLOSED;
  Arr a;
  memset(&a, 0, sizeof(Arr));
  a.e = (const Edge *) edges->elems;
  a.n = n;
  if (rel)
  {
    a.w = (int32_t *) rel->base;
    a.cells = rel->cells;
    memcpy(a.members, rel->members, sizeof(a.members));
    a.fn = rel->fn;
    a.state = rel->state;
    a.outside = rel->outside;
    a.coincide = true;
    if (rings)
      a.sense = 1;
  }
  uint32_t nline = rel ? rel->nline : 0;
  /* Every edge a segment of some length, an arc whose ends are its
   * defining points or a centred arc, its whole circle, and every ring
   * closed on itself */
  for (uint32_t i = 0; i < n; i++)
  {
    const Edge *e = &a.e[i];
    if (arr_is_arc(e) && e->ext->centred)
    {
      /* A whole circle, closed on itself */
      if (! (e->ext->radius > 0.0) || ! isfinite(e->ext->cx) || ! isfinite(e->ext->cy) ||
          ! isfinite(e->ext->radius))
        return ARR_NOT_CLOSED;
      continue;
    }
    /* A segment between tangent points, its ends told apart exactly where
     * their rounding meets */
    if (e->ext->from)
    {
      if (! e->ext->to || e->ext->from == e->ext->to)
        return ARR_NOT_CLOSED;
      continue;
    }
    if (arr_is_arc(e))
    {
      if (e->x1 != e->ext->sx || e->y1 != e->ext->sy || e->x2 != e->ext->ex ||
          e->y2 != e->ext->ey)
        return ARR_NOT_CLOSED;
    }
    else if (e->etype != EDGE_POLYSEG && e->etype != EDGE_LINESEG)
      return ARR_NOT_CLOSED;
    if (arr_same(e->x1, e->y1, e->x2, e->y2))
      return ARR_NOT_CLOSED;
  }
  /* The pairs of edges whose boxes meet, read once */
  a.box = palloc(sizeof(double[4]) * n);
  for (uint32_t i = 0; i < n; i++)
    arr_box(&a.e[i], a.box[i]);
  uint32_t npairs;
  ArrPair *pairs = arr_box_pairs((const double (*)[4]) a.box, n, &npairs);
  /* Segments running along each other are one stretch of the curves, read
   * once with the rise of the winding number they give across it */
  MeosArray *merged = NULL;
  ArrMerge mg;
  if (merge && arr_merge_overlaps(edges, rel ? rel->base : NULL, nline,
        pairs, npairs, &merged, &a.w, &mg))
  {
    a.line = mg.line;
    pfree(a.box);
    a.box = NULL;
    if (merged->count == 0)
    {
      meos_array_destroy(merged);
      pfree(a.w); pfree(pairs);
      pfree(mg.root); pfree(mg.newof); pfree(mg.sfirst); pfree(mg.scount);
      if (! rel || ! rings || a.outside >= 1)
        return ARR_NOT_CLOSED;
      /* Weights that cancel along every edge, as of a surface less itself,
       * leave the winding number beyond them everywhere: a region of no
       * ring */
      *rings = palloc(sizeof(MeosArray *));
      *owner = palloc(sizeof(int32_t));
      return ARR_ANSWERED;
    }
    a.e = (const Edge *) merged->elems;
    a.n = n = merged->count;
    a.box = palloc(sizeof(double[4]) * n);
    for (uint32_t i = 0; i < n; i++)
      arr_box(&a.e[i], a.box[i]);
    uint32_t nmapped;
    ArrPair *mapped = arr_mapped_pairs((const double (*)[4]) a.box, pairs,
      npairs, edges->count, &mg, &nmapped);
    pfree(pairs);
    pairs = mapped;
    npairs = nmapped;
    pfree(mg.root); pfree(mg.newof); pfree(mg.sfirst); pfree(mg.scount);
  }
  else if (nline)
  {
    a.line = palloc(sizeof(bool) * n);
    for (uint32_t i = 0; i < n; i++)
      a.line[i] = (i < nline);
  }
  /* The circles of the arcs */
  a.ccx = palloc(sizeof(Ival) * n); a.ccy = palloc(sizeof(Ival) * n);
  /* A segment turns neither way: its sense reads false where the order of
   * the edges around a node reads it (#arr_half_cmp) */
  a.cr2 = palloc(sizeof(Ival) * n); a.ccw = palloc0(sizeof(bool) * n);
  for (uint32_t i = 0; i < n; i++)
    if (arr_is_arc(&a.e[i]))
    {
      arr_circle(&a.e[i], &a.ccx[i], &a.ccy[i], &a.cr2[i]);
      a.ccw[i] = arc_turns_ccw(&a.e[i]);
    }
  /* The vertices */
  a.capnodes = 2 * n + 16;
  a.nodes = palloc(sizeof(ArrNode) * a.capnodes);
  a.vmask = 1;
  while (a.vmask < 4 * n)
    a.vmask <<= 1;
  a.vtab = palloc(sizeof(int32_t) * a.vmask);
  for (uint32_t h = 0; h < a.vmask; h++)
    a.vtab[h] = -1;
  a.vmask -= 1;
  a.start = palloc(sizeof(uint32_t) * n);
  a.end = palloc(sizeof(uint32_t) * n);
  /* The tangent points ending segments between them, one node each */
  a.tpmask = 1;
  while (a.tpmask < 4 * n)
    a.tpmask <<= 1;
  a.tptab = palloc0(sizeof(TangentPoint *) * a.tpmask);
  a.tpnode = palloc(sizeof(uint32_t) * a.tpmask);
  a.tpmask -= 1;
  uint32_t ntangent = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    const Edge *e = &a.e[i];
    if (e->ext->from)
    {
      a.start[i] = arr_tangent_node(&a, e->ext->from);
      a.end[i] = arr_tangent_node(&a, e->ext->to);
      if (a.start[i] == UINT32_MAX || a.end[i] == UINT32_MAX)
      {
        pfree(a.start); pfree(a.end); pfree(a.vtab); pfree(a.nodes);
        pfree(a.ccx); pfree(a.ccy); pfree(a.cr2); pfree(a.ccw);
        pfree(a.box); pfree(pairs); pfree(a.tptab); pfree(a.tpnode);
        if (merged)
        {
          meos_array_destroy(merged);
          pfree(a.w);
        }
        return ARR_MEETING;
      }
      ntangent++;
      continue;
    }
    if (arr_is_arc(e) && e->ext->centred)
    {
      /* A whole circle starts and ends at its point furthest along -x, a
       * node of its own and no input vertex: (cx - r, cy) exactly, written
       * rounded once */
      uint32_t v = arr_node_new(&a, e->x1, e->y1, false, -1);
      a.nodes[v].bx = e->ext->offset ? ival_sub(a.ccx[i], ival_sqrt(a.cr2[i])) :
        ival_sub(ival(e->ext->cx), ival(e->ext->radius));
      if (e->ext->offset)
        a.nodes[v].by = a.ccy[i];
      a.nodes[v].origin = e;
      a.start[i] = a.end[i] = v;
      continue;
    }
    a.start[i] = arr_vertex(&a, e->x1, e->y1);
    a.end[i] = arr_vertex(&a, e->x2, e->y2);
  }
  /* Two tangent points of one value are one node: read where their boxes
   * meet, as where consecutive placements share a tangent */
  if (ntangent > 0 && arr_same_tangents(&a, NULL, 0) != ARR_ANSWERED)
  {
    pfree(a.start); pfree(a.end); pfree(a.vtab); pfree(a.nodes);
    pfree(a.ccx); pfree(a.ccy); pfree(a.cr2); pfree(a.ccw);
    pfree(a.box); pfree(pairs); pfree(a.tptab); pfree(a.tpnode);
    if (a.same)
      pfree(a.same);
    if (merged)
    {
      meos_array_destroy(merged);
      pfree(a.w);
    }
    return ARR_MEETING;
  }
  /* The ends of the linework, an end an odd number of its edges end at being
   * its boundary: its input vertices, each the one node of its coordinates */
  if (nline)
  {
    a.odd = palloc0(sizeof(bool) * a.capnodes);
    const Edge *in = (const Edge *) edges->elems;
    for (uint32_t i = 0; i < nline; i++)
    {
      if (arr_is_arc(&in[i]) && in[i].ext->centred)
        continue;
      uint32_t v = arr_vertex(&a, in[i].x1, in[i].y1);
      a.odd[v] = ! a.odd[v];
      v = arr_vertex(&a, in[i].x2, in[i].y2);
      a.odd[v] = ! a.odd[v];
    }
    a.nodd = a.nnodes;
  }
  ArrangeStatus st = arr_finish(&a, pairs, npairs, rings, nrings, owner,
    NULL, NULL);
  if (nline)
  {
    pfree(a.line); pfree(a.odd);
  }
  if (merged)
  {
    meos_array_destroy(merged);
    pfree(a.w);
  }
  return st;
}

/*
 * The arrangement of the curves (#arr_arrange_merge), the segments running
 * along each other merged only where it is not answered without: most
 * curves have no two such segments, which leaves them the scan of every
 * pair of boxes the merge asks first, and a pair of them is met as
 * #ARR_OVERLAP (#arr_meet_segments). Any question left unanswered is asked
 * again of the merged curves, as where the arrangement stops at another
 * question before it meets the pair
 */
static ArrangeStatus
arr_arrange(const MeosArray *edges, MeosArray ***rings, uint32_t *nrings,
  int32_t **owner)
{
  ArrangeStatus st = arr_arrange_merge(edges, rings, nrings, owner, false,
    NULL);
  if (st != ARR_ANSWERED)
    st = arr_arrange_merge(edges, rings, nrings, owner, true, NULL);
  return st;
}

/*****************************************************************************
 * The matrix of two areal operands
 *****************************************************************************/

/**
 * @brief Return the matrix of the relationship of two areal operands, read
 * off the arrangement of their boundaries
 * @details Every ring of an operand winds around its surface, a shell
 * counterclockwise and a hole clockwise, or carries the opposite weight where
 * it is given the other way, and a ring of the second operand weighs
 * #ARR_SECOND times one of the first, so that one arrangement places every
 * piece of both boundaries against both operands (#arr_relate_cells). No point
 * it constructs is located again: the cells are read off the labels
 * @param[in] edges Edges of the rings of the two operands
 * @param[in] weights Weight of each edge
 * @param[in] members Number of surfaces of each operand
 * @param[out] cells Dimension of the intersection of the interior, boundary
 * and exterior of the first operand with those of the second, -1 where empty
 */
ArrangeStatus
arrange_relate_areas(const MeosArray *edges, const int32_t *weights,
  const int32_t members[2], int8_t cells[3][3])
{
  assert(edges); assert(weights); assert(cells);
  ArrRelate rel = {weights, {members[0], members[1]}, cells, NULL, NULL, 0, 0};
  memset(cells, -1, sizeof(int8_t) * 9);
  /* Two operands mostly share edges where they meet at all, as two parcels
   * do, so the segments running along each other are merged at once */
  return arr_arrange_merge(edges, NULL, NULL, NULL, true, &rel);
}

/**
 * @brief Return the matrix of the relationship of linework and an areal
 * operand, read off the arrangement of the linework and of the boundary of
 * the area
 * @details The rings of the area are weighted as those of the second operand
 * of #arrange_relate_areas, and the linework, which winds around nothing, by
 * zero, so that every piece of either is placed against the other by the
 * labels (#arr_relate_line_cells)
 * @param[in] edges Edges of the linework, then those of the rings of the area
 * @param[in] nline Number of edges of the linework, at least one
 * @param[in] weights Weight of each edge
 * @param[in] members Number of surfaces of the area, at least one
 * @param[out] cells Dimension of the intersection of the interior, boundary
 * and exterior of the linework with those of the area, -1 where empty
 */
ArrangeStatus
arrange_relate_line_area(const MeosArray *edges, uint32_t nline,
  const int32_t *weights, int32_t members, int8_t cells[3][3])
{
  assert(edges); assert(weights); assert(cells);
  assert(nline > 0 && members > 0);
  ArrRelate rel = {weights, {0, members}, cells, NULL, NULL, 0, nline};
  memset(cells, -1, sizeof(int8_t) * 9);
  return arr_arrange_merge(edges, NULL, NULL, NULL, true, &rel);
}

/**
 * @brief Hand the boundary of the union of surfaces over as the stretches of
 * their edges it is made of, each with the two meetings that end it
 * @details The rings of the surfaces are weighted as those of the first
 * operand of a matrix are (#arrange_relate_areas), and a stretch bounds the
 * union where one of its sides lies in a surface and the other in none. Every
 * end is an input vertex or the meeting of two edges, exact. Segments running
 * along each other are read as the stretches they share, each an edge between
 * two input vertices
 * @param[in] edges Edges of the rings of the surfaces
 * @param[in] weights Weight of each edge
 * @param[in] members Number of surfaces
 * @param[in] fn,state What is handed each stretch, and its first argument; the
 * edge and those its ends name last until it returns
 * @return #ARR_ANSWERED, or the question left unanswered, no stretch then
 * handed over
 */
ArrangeStatus
arrange_region_stretches(const MeosArray *edges, const int32_t *weights,
  int32_t members, ArrStretchFn fn, void *state)
{
  assert(edges); assert(weights); assert(fn);
  int8_t cells[3][3];
  memset(cells, -1, sizeof(cells));
  ArrRelate rel = {weights, {members, 0}, cells, fn, state, 0, 0};
  return arr_arrange_merge(edges, NULL, NULL, NULL, true, &rel);
}

/*****************************************************************************
 * The union of surfaces, merged pairwise as the stretches of their boundaries
 *****************************************************************************/

/* The edge of a stretch: its input segment, walked in its sense, or its
 * whole circle or segment between tangent points, which a stretch walks in
 * the sense of the edge, the edge #arr_arrange reads unchanged */
static void
arr_stretch_edge(const ArrStretch *st, Edge *e)
{
  const Edge *s = st->s;
  if (s->ext->centred || s->ext->from)
  {
    *e = *s;
    return;
  }
  memset(e, 0, sizeof(Edge));
  e->ext = EDGE_NO_EXT;
  e->etype = EDGE_POLYSEG;
  e->x1 = st->rev ? s->x2 : s->x1; e->y1 = st->rev ? s->y2 : s->y1;
  e->x2 = st->rev ? s->x1 : s->x2; e->y2 = st->rev ? s->y1 : s->y2;
  e->xmin = Min(e->x1, e->x2); e->xmax = Max(e->x1, e->x2);
  e->ymin = Min(e->y1, e->y2); e->ymax = Max(e->y1, e->y2);
  return;
}

static void arr_stretch_box_turns(Arr *a, uint32_t i);

/* The box of a stretch: that of its ends, the intervals holding a crossing,
 * and for a stretch of a circle the points of the circle furthest along each
 * axis it passes, a quarter turn apart from its start at the positions 1, 2
 * and 3 (#arr_arc_position) */
static inline void
arr_stretch_box(Arr *a, uint32_t i)
{
  const ArrNode *f = &a->nodes[a->start[i]], *t = &a->nodes[a->end[i]];
  a->box[i][0] = ival_fmin(f->bx.lo, t->bx.lo);
  a->box[i][1] = ival_fmax(f->bx.hi, t->bx.hi);
  a->box[i][2] = ival_fmin(f->by.lo, t->by.lo);
  a->box[i][3] = ival_fmax(f->by.hi, t->by.hi);
  if (! a->e[i].ext->centred)
    return;
  double lo = a->tfrom[i].lo, hi = a->tto[i].hi;
  if (! (lo > 1 || hi < 1) || ! (lo > 2 || hi < 2) || ! (lo > 3 || hi < 3))
    arr_stretch_box_turns(a, i);
}

/* Grow the box of #arr_stretch_box by the points of the circle a quarter turn
 * apart that the stretch passes */
static void
arr_stretch_box_turns(Arr *a, uint32_t i)
{
  const Edge *e = &a->e[i];
  /* The circle of an offset is held by its intervals (#arr_circle) */
  Ival r = e->ext->offset ? ival_sqrt(a->cr2[i]) : ival(e->ext->radius);
  /* Counterclockwise from (-r, 0): the bottom, the right, the top */
  const int ax[3] = {1, 0, 1}, sg[3] = {-1, 1, 1};
  for (int k = 0; k < 3; k++)
  {
    if (a->tfrom[i].lo > k + 1 || a->tto[i].hi < k + 1)
      continue;
    int s = (ax[k] == 1 && ! e->ext->ccw) ? - sg[k] : sg[k];
    Ival c = e->ext->offset ? (ax[k] ? a->ccy[i] : a->ccx[i]) :
      (ax[k] ? ival(e->ext->cy) : ival(e->ext->cx));
    Ival v = (s > 0) ? ival_add(c, r) : ival_sub(c, r);
    int lo = ax[k] ? 2 : 0;
    a->box[i][lo] = ival_fmin(a->box[i][lo], v.lo);
    a->box[i][lo + 1] = ival_fmax(a->box[i][lo + 1], v.hi);
  }
  return;
}

/* The box of stretch i grown by the margin D */
static inline void
arr_cert_pad(Arr *a, uint32_t i)
{
  if (a->certd > 0.0)
  {
    a->box[i][0] -= a->certd; a->box[i][1] += a->certd;
    a->box[i][2] -= a->certd; a->box[i][3] += a->certd;
  }
}

static uint32_t
arr_hash_pair(const Edge *p, const Edge *q)
{
  uint64_t hp = (uint64_t) (uintptr_t) p, hq = (uint64_t) (uintptr_t) q;
  uint64_t h = hp * UINT64CONST(0x9E3779B97F4A7C15) ^
    hq * UINT64CONST(0xC2B2AE3D27D4EB4F);
  h ^= h >> 29;
  h *= UINT64CONST(0xBF58476D1CE4E5B9);
  h ^= h >> 32;
  return (uint32_t) h;
}

/* Whether node v of an arrangement of stretches is the end a meeting
 * describes, as #arr_end_node finds it */
static bool
arr_node_is_end(const Arr *a, uint32_t v, const ArrMeet *end, const Edge *p,
  const Edge *q)
{
  const ArrNode *nd = &a->nodes[v];
  if (end->kind == MEET_ORIGIN)
    return nd->origin == p;
  if (end->kind == MEET_SEGSEG)
    return ! nd->tower && ! nd->origin && nd->xp == p && nd->xq == q;
  return nd->tower && nd->meet.kind == end->kind && nd->meet.p == p &&
    nd->meet.q == q && nd->meet.sigma == end->sigma;
}

static uint32_t arr_end_node_meet(Arr *a, const ArrMeet *end,
  const Ival *box);

/* The node of an end of a stretch: the one node of a vertex's coordinates
 * (#arr_vertex), of a tangent point (#arr_tangent_node), of the start of a
 * circle, or of the crossing of two input edges, whatever the order of two
 * segments, a point no double holds placed by the intervals @p box where
 * the arrangement that wrote the stretch gave them; UINT32_MAX where the
 * point cannot be placed */
static inline uint32_t
arr_end_node(Arr *a, const ArrMeet *end, const Ival *box)
{
  if (end->kind == MEET_VERTEX)
    return arr_vertex(a, end->x, end->y);
  if (end->kind == MEET_TANGENT)
    return arr_tangent_node_at(a, end->tp, end, box);
  return arr_end_node_meet(a, end, box);
}

/* The node of #arr_end_node where a circle starts or two edges cross */
static uint32_t
arr_end_node_meet(Arr *a, const ArrMeet *end, const Ival *box)
{
  const Edge *p = end->p, *q = end->q;
  if (end->kind == MEET_SEGSEG && (uintptr_t) p > (uintptr_t) q)
  {
    const Edge *t = p; p = q; q = t;
  }
  uint32_t h = arr_hash_pair(p, q) & a->xmask;
  while (a->xtab[h] >= 0)
  {
    if (arr_node_is_end(a, (uint32_t) a->xtab[h], end, p, q))
      return (uint32_t) a->xtab[h];
    h = (h + 1) & a->xmask;
  }
  uint32_t id;
  if (end->kind == MEET_ORIGIN)
  {
    /* (cx - r, cy) exactly, rounded once, as #arr_arrange places it */
    id = arr_node_new(a, p->x1, p->y1, false, -1);
    if (p->ext->offset)
    {
      /* The circle of an offset is held by its intervals (#arr_circle) */
      Ival cx, cy, r2;
      arr_circle(p, &cx, &cy, &r2);
      a->nodes[id].bx = ival_sub(cx, ival_sqrt(r2));
      a->nodes[id].by = cy;
    }
    else
      a->nodes[id].bx = ival_sub(ival(p->ext->cx), ival(p->ext->radius));
    a->nodes[id].origin = p;
  }
  else if (end->kind == MEET_SEGSEG)
  {
    id = arr_node_new(a, end->x, end->y, false, -1);
    ArrNode *nd = &a->nodes[id];
    nd->xp = p;
    nd->xq = q;
    nd->xsign = cross_product_sign(p->x1, p->y1, p->x2, p->y2, q->x1, q->y1,
      q->x2, q->y2);
    Ival tp, tq;
    arr_cross_ivals(p, q, &tp, &tq, &nd->bx, &nd->by);
    arr_node_cross_box(nd);
  }
  else
  {
    id = arr_end_tower_node(a, end, box);
    if (id == UINT32_MAX)
      return id;
  }
  a->xtab[h] = (int32_t) id;
  return id;
}

/* The end a node is, as a stretch carries it: where a circle starts and
 * ends, the one or the other as the end @p last of the stretch says */
static ArrMeet
arr_node_end(const Arr *a, uint32_t v, bool last)
{
  const ArrNode *nd = &a->nodes[v];
  if (nd->origin)
  {
    ArrMeet m = {MEET_ORIGIN, nd->origin, NULL, last ? 1 : 0, nd->x, nd->y,
      NULL};
    return m;
  }
  if (nd->tower)
    return nd->meet;
  ArrMeet m = {nd->vertex ? MEET_VERTEX : MEET_SEGSEG,
    nd->vertex ? NULL : nd->xp, nd->vertex ? NULL : nd->xq, 0, nd->x, nd->y,
    NULL};
  return m;
}

/* A point of the line of a class of stretches running along each other: an
 * end of one of them, at its position along the line */
typedef struct
{
  Ival t;
  ArrMeet m;
  uint32_t node;
  uint32_t member;
  bool to;
} ArrLinePoint;

/* The per-edge arrays of an arrangement of stretches, written anew where the
 * stretches running along each other are merged */
typedef struct
{
  Edge *e;
  const Edge **sup;
  bool *erev;
  uint32_t *start, *end;
  Ival *tfrom, *tto;
  ArrMeet *mfrom, *mto;
  int32_t *w;
  uint8_t *half;
} ArrStretchEdges;

static void
arr_stretch_edges_alloc(ArrStretchEdges *se, uint32_t n)
{
  n = Max(n, 1u);
  se->e = palloc(sizeof(Edge) * n);
  se->sup = palloc(sizeof(const Edge *) * n);
  se->erev = palloc(sizeof(bool) * n);
  se->start = palloc(sizeof(uint32_t) * n);
  se->end = palloc(sizeof(uint32_t) * n);
  se->tfrom = palloc(sizeof(Ival) * n);
  se->tto = palloc(sizeof(Ival) * n);
  se->mfrom = palloc(sizeof(ArrMeet) * n);
  se->mto = palloc(sizeof(ArrMeet) * n);
  se->w = palloc(sizeof(int32_t) * n);
  se->half = palloc(sizeof(uint8_t) * n);
  return;
}

/* Release the per-edge arrays an arrangement of stretches holds */
static void
arr_stretch_edges_free(Arr *a, Edge *e)
{
  pfree(e); pfree(a->sup); pfree(a->erev);
  pfree(a->tfrom); pfree(a->tto); pfree(a->mfrom); pfree(a->mto);
  if (a->w)
    pfree(a->w);
  if (a->half)
    pfree(a->half);
  return;
}

/**
 * @brief Mark each pair of stretches of segments, one of them between tangent
 * points, with what the ends of the one against the line of the other tell
 * (#ARR_TOLD_APART, #ARR_TOLD_SIDES, #ARR_TOLD_LINE), and leave out those
 * kept apart, which meet nowhere
 * @details Two stretches with both ends of the one strictly on one side of
 * the line of the other share no point: none of their ends is one point, no
 * stretch of the one runs along the other, and a stretch written of several
 * (#arr_merge_stretches) meeting another lies on each it is written of, so
 * none of their pairs with it is left out. The questions asked of a pair are
 * asked of those that remain alone, in their order; the certificate reads
 * every pair, and none is left out for it
 * @param[in] a Arrangement of stretches
 * @param[in,out] pairs,npairs The pairs of edges whose boxes meet
 * @return Number of pairs kept
 */
static uint32_t
arr_pairs_apart(const Arr *a, ArrPair *pairs, uint32_t npairs)
{
  /* The nodes in doubles, held where they are read again, with one bound for
   * them all */
  SumPoint *sums = NULL;
  double bound = INFINITY;
  if (npairs > a->n)
  {
    sums = palloc(sizeof(SumPoint) * a->nnodes);
    for (uint32_t v = 0; v < a->nnodes; v++)
      arr_node_sum_point(&a->nodes[v], &sums[v]);
    bound = sum_points_orient_bound(sums, a->nnodes);
  }
  uint32_t kept = 0;
  for (uint32_t k = 0; k < npairs; k++)
  {
    uint32_t i = pairs[k].i, j = pairs[k].j;
    const Edge *p = &a->e[i], *q = &a->e[j];
    /* Two stretches of one boundary never run along each other, nor does a
     * segment between tangent points along a segment of the input bounding a
     * surface */
    if (arr_is_arc(p) || arr_is_arc(q) || (! p->ext->from && ! q->ext->from) ||
        ((p->ext->from != NULL) != (q->ext->from != NULL) &&
         arr_weight(a, i) != 0 && arr_weight(a, j) != 0) ||
        a->sup[i] == a->sup[j] || arr_same_half(a, i, j))
    {
      pairs[kept++] = pairs[k];
      continue;
    }
    /* In doubles first, against the line of either, and by the intervals
     * where those tell nothing of the line of p */
    const uint32_t v[4] = {a->start[i], a->end[i], a->start[j], a->end[j]};
    SumPoint own[4];
    const SumPoint *pa, *pb, *qa, *qb;
    if (sums)
    {
      pa = &sums[v[0]]; pb = &sums[v[1]];
      qa = &sums[v[2]]; qb = &sums[v[3]];
    }
    else
    {
      for (int m = 0; m < 4; m++)
        arr_node_sum_point(&a->nodes[v[m]], &own[m]);
      pa = &own[0]; pb = &own[1]; qa = &own[2]; qb = &own[3];
    }
    int s1 = sum_point_orient_bounded(pa, pb, qa, bound);
    int s2 = sum_point_orient_bounded(pa, pb, qb, bound);
    if (s1 == 0 && s2 == 0)
    {
      s1 = arr_orient_ival(&a->nodes[v[0]], &a->nodes[v[1]],
        &a->nodes[v[2]]);
      s2 = arr_orient_ival(&a->nodes[v[0]], &a->nodes[v[1]],
        &a->nodes[v[3]]);
    }
    bool side = arr_orient_one_side(s1, s2);
    if (! side)
    {
      int r1 = sum_point_orient_bounded(qa, qb, pa, bound);
      side = r1 != 0 && r1 == sum_point_orient_bounded(qa, qb, pb, bound);
    }
    if (side && a->certd == 0.0)
      continue;
    pairs[kept] = pairs[k];
    pairs[kept++].told = side ? ARR_TOLD_APART :
      (((s1 == 0 || s1 == 2) && (s2 == 0 || s2 == 2)) ? ARR_TOLD_LINE :
        ARR_TOLD_SIDES);
  }
  if (sums)
    pfree(sums);
  return kept;
}

/**
 * @brief Replace the stretches running along each other by the stretches
 * they share, each weighted by the stretches running along it
 * @details As #arr_merge_overlaps merges segments, but the ends of a stretch
 * are input vertices or crossings, so the ends of a class are ordered along
 * its line exactly (#arr_line_order) rather than by their coordinates, and
 * ends at one point are one node. Each stretch written lies on the segment of
 * one of the stretches covering it, walked in the order of the line, so that
 * the segment of every edge holds the edge
 * @param[in,out] a Arrangement of stretches, its per-edge arrays replaced
 * where any two run along each other
 * @param[in] pairs,npairs The pairs of edges whose boxes meet, as
 * #arr_pairs_apart marks them
 * @param[in,out] ecopy The edges the arrangement owns
 * @param[out] done Whether any two ran along each other
 * @param[out] mg Where every edge went, set where @p done
 */
static ArrangeStatus
arr_merge_stretches(Arr *a, const ArrPair *pairs, uint32_t npairs,
  Edge **ecopy, bool *done, ArrMerge *mg)
{
  *done = false;
  uint32_t n = a->n;
  uint32_t *parent = NULL;
  for (uint32_t k = 0; k < npairs; k++)
  {
    uint32_t i = pairs[k].i, j = pairs[k].j;
    const Edge *p = &a->e[i], *q = &a->e[j];
    int sh;
    /* Two stretches of one class lie on one line or circle, their ends
     * ordered together below */
    if (parent && arr_class_root(parent, i) == arr_class_root(parent, j))
      continue;
    /* Two stretches of one circle run along each other where an end of
     * either lies within the other or they start and end together
     * (#arr_circle_stretches_meet), merged as the stretches of one line are;
     * stretches of two circles are not answered running along each other
     * (#arr_meet_curved), nor a segment between tangent points along a
     * segment of the input bounding a surface; along linework it is */
    if (p->ext->centred && q->ext->centred && a->sup[i] == a->sup[j])
    {
      ArrangeStatus cs = arr_circle_stretches_meet(a, i, j);
      sh = (cs == ARR_ORDER) ? 2 : (cs == ARR_OVERLAP);
    }
    else if (arr_is_arc(p) || arr_is_arc(q))
      continue;
    else if (p->ext->from || q->ext->from)
    {
      /* Two segments between tangent points are on one line, sharing more
       * than an end, where #towerseg_meet tells it, the ends of either not
       * kept off the line of the other (#arr_pairs_apart) */
      if (pairs[k].told != ARR_TOLD_LINE)
        continue;
      /* On one line or not as the input doubles tell it, and else in the
       * tower of the two */
      TowerMeet tm[2];
      int line = towerseg_same_line(p, q);
      if (line == 0 || (line == 2 && towerseg_meet(p, q, tm) != -1))
        continue;
      sh = arr_stretches_share(a, i, j);
    }
    else
    {
      Ival par = arr_cross_ival(p->x1, p->y1, p->x2, p->y2, q->x1, q->y1,
        q->x2, q->y2);
      if (par.lo > 0.0 || par.hi < 0.0 || ! arr_one_line(p, q))
        continue;
      sh = arr_stretches_share(a, i, j);
    }
    if (sh == 2)
    {
      if (parent)
        pfree(parent);
      return ARR_ORDER;
    }
    if (sh == 0)
      continue;
    if (! parent)
    {
      parent = palloc(sizeof(uint32_t) * n);
      for (uint32_t m = 0; m < n; m++)
        parent[m] = m;
    }
    uint32_t ri = arr_class_root(parent, i), rj = arr_class_root(parent, j);
    if (ri != rj)
      parent[Max(ri, rj)] = Min(ri, rj);
  }
  if (! parent)
    return ARR_ANSWERED;
  *done = true;

  /* The members of each class, class by class, in the order of the edges */
  uint32_t *root = palloc(sizeof(uint32_t) * n);
  uint32_t *moff = palloc0(sizeof(uint32_t) * (n + 1));
  for (uint32_t i = 0; i < n; i++)
  {
    root[i] = arr_class_root(parent, i);
    moff[root[i] + 1]++;
  }
  for (uint32_t i = 0; i < n; i++)
    moff[i + 1] += moff[i];
  uint32_t *members = palloc(sizeof(uint32_t) * n);
  uint32_t *fill = palloc(sizeof(uint32_t) * n);
  memcpy(fill, moff, sizeof(uint32_t) * n);
  for (uint32_t i = 0; i < n; i++)
    members[fill[root[i]]++] = i;
  pfree(fill);

  /* A class of m stretches writes at most 2m - 1 stretches */
  ArrStretchEdges se;
  arr_stretch_edges_alloc(&se, 2 * n);
  ArrLinePoint *pts = palloc(sizeof(ArrLinePoint) * 2 * n);
  uint32_t *rep = palloc(sizeof(uint32_t) * 2 * n);
  int32_t *rise = palloc(sizeof(int32_t) * 2 * n);
  int32_t *lrise = palloc(sizeof(int32_t) * 2 * n);
  uint32_t *lo = palloc(sizeof(uint32_t) * n), *hi = palloc(sizeof(uint32_t) * n);
  bool *fwd = palloc(sizeof(bool) * n);
  mg->root = root;
  mg->newof = palloc(sizeof(uint32_t) * n);
  mg->sfirst = palloc0(sizeof(uint32_t) * n);
  mg->scount = palloc0(sizeof(uint32_t) * n);
  ArrangeStatus st = ARR_ANSWERED;
  uint32_t c = 0;
  for (uint32_t i = 0; i < n && st == ARR_ANSWERED; i++)
  {
    uint32_t r = root[i], m = moff[r + 1] - moff[r];
    if (m == 1)
    {
      mg->newof[i] = c;
      se.e[c] = a->e[i]; se.sup[c] = a->sup[i]; se.erev[c] = a->erev[i];
      se.start[c] = a->start[i]; se.end[c] = a->end[i];
      se.tfrom[c] = a->tfrom[i]; se.tto[c] = a->tto[i];
      se.mfrom[c] = a->mfrom[i]; se.mto[c] = a->mto[i];
      se.half[c] = a->half ? a->half[i] :
        (a->split ? (uint8_t) (i >= a->split) : 2);
      se.w[c++] = arr_weight(a, i);
      continue;
    }
    mg->newof[i] = UINT32_MAX;
    /* A class is written where its first member stands */
    if (r != i)
      continue;
    mg->sfirst[r] = c;
    const uint32_t *mem = &members[moff[r]];
    /* The ends of the class in the order of the line of its root */
    uint32_t npts = 0;
    for (uint32_t k = 0; k < m; k++)
      for (int to = 0; to < 2; to++)
      {
        uint32_t node = to ? a->end[mem[k]] : a->start[mem[k]];
        const ArrNode *nd = &a->nodes[node];
        ArrLinePoint *lp = &pts[npts++];
        /* Along a circle the ends' own positions, which every stretch of
         * it reads from where it starts */
        lp->t = a->e[r].ext->centred ? (to ? a->tto[mem[k]] : a->tfrom[mem[k]]) :
          arr_node_position(&a->e[r], nd);
        lp->m = to ? a->mto[mem[k]] : a->mfrom[mem[k]];
        lp->node = node;
        lp->member = k;
        lp->to = (to != 0);
      }
    for (uint32_t k = 1; k < npts && st == ARR_ANSWERED; k++)
      for (uint32_t q = k; q > 0; q--)
      {
        int o = arr_line_order(a, r, pts[q - 1].t, &pts[q - 1].m, pts[q].t,
          &pts[q].m);
        if (o == 2)
        {
          st = ARR_ORDER;
          break;
        }
        if (o <= 0)
          break;
        ArrLinePoint t = pts[q]; pts[q] = pts[q - 1]; pts[q - 1] = t;
      }
    if (st != ARR_ANSWERED)
      break;
    /* The distinct points, each standing for the ends at it, a vertex
     * where one of them is */
    uint32_t nd = 0;
    for (uint32_t q = 0; q < npts && st == ARR_ANSWERED; q++)
    {
      int o = (nd == 0) ? -1 : arr_line_order(a, r, pts[rep[nd - 1]].t,
        &pts[rep[nd - 1]].m, pts[q].t, &pts[q].m);
      if (o == 2)
        st = ARR_ORDER;
      else if (o != 0)
        rep[nd++] = q;
      else if (pts[q].node != pts[rep[nd - 1]].node)
      {
        arr_same_add(a, pts[rep[nd - 1]].node, pts[q].node);
        if (a->nodes[pts[q].node].vertex &&
            ! a->nodes[pts[rep[nd - 1]].node].vertex)
          rep[nd - 1] = q;
      }
      uint32_t d = nd - 1;
      if (pts[q].to)
        hi[pts[q].member] = d;
      else
        lo[pts[q].member] = d;
    }
    if (st != ARR_ANSWERED)
      break;
    /* The rise of the winding number across each stretch, and the members
     * of linework running along it, which wind around nothing */
    memset(rise, 0, sizeof(int32_t) * nd);
    memset(lrise, 0, sizeof(int32_t) * nd);
    for (uint32_t k = 0; k < m; k++)
    {
      fwd[k] = lo[k] < hi[k];
      if (! fwd[k])
      {
        uint32_t t = lo[k]; lo[k] = hi[k]; hi[k] = t;
      }
      int32_t wk = arr_weight(a, mem[k]);
      rise[lo[k]] += fwd[k] ? wk : -wk;
      rise[hi[k]] -= fwd[k] ? wk : -wk;
      if (wk == 0)
      {
        lrise[lo[k]]++;
        lrise[hi[k]]--;
      }
    }
    int32_t weight = 0, nline = 0;
    for (uint32_t d = 0; d + 1 < nd; d++)
    {
      weight += rise[d];
      nline += lrise[d];
      /* A stretch no surface bounds is written where linework runs along
       * it, as linework */
      if (weight == 0 && nline == 0)
        continue;
      bool line = (weight == 0);
      /* The segment of a member covering it, walked along the line; a
       * segment between tangent points runs in the sense of its edge
       * (#arr_stretches_write), so it is that of a member running the way
       * the winding number rises, which carries the rise as it is */
      uint32_t k = 0;
      while (k < m && ! (lo[k] <= d && hi[k] > d &&
          (line ? arr_weight(a, mem[k]) == 0 :
            (arr_weight(a, mem[k]) != 0 && (! a->e[mem[k]].ext->from ||
              fwd[k] == (weight > 0))))))
        k++;
      if (k == m)
      {
        st = ARR_ORDER;
        break;
      }
      uint32_t x = mem[k];
      bool tower = (a->e[x].ext->from != NULL);
      se.e[c] = a->e[x];
      se.sup[c] = a->sup[x];
      se.erev[c] = a->erev[x];
      const ArrLinePoint *p0 = &pts[rep[d]], *p1 = &pts[rep[d + 1]];
      if (! fwd[k])
      {
        if (tower)
        {
          const ArrLinePoint *t = p0; p0 = p1; p1 = t;
        }
        else
        {
          Edge *ex = &se.e[c];
          double t;
          t = ex->x1; ex->x1 = ex->x2; ex->x2 = t;
          t = ex->y1; ex->y1 = ex->y2; ex->y2 = t;
          se.erev[c] = ! se.erev[c];
        }
      }
      const ArrNode *n0 = &a->nodes[p0->node], *n1 = &a->nodes[p1->node];
      se.start[c] = p0->node; se.end[c] = p1->node;
      se.tfrom[c] = se.e[c].ext->centred ? p0->t : arr_node_position(&se.e[c], n0);
      se.tto[c] = se.e[c].ext->centred ? p1->t : arr_node_position(&se.e[c], n1);
      se.mfrom[c] = p0->m; se.mto[c] = p1->m;
      se.half[c] = 2;
      se.w[c++] = (tower && ! fwd[k]) ? - weight : weight;
    }
    mg->scount[r] = c - mg->sfirst[r];
  }
  pfree(pts); pfree(rep); pfree(rise); pfree(lrise); pfree(lo);
  pfree(hi); pfree(fwd);
  pfree(members); pfree(moff); pfree(parent);
  /* The arrangement takes the merged edges */
  pfree(a->start); pfree(a->end);
  arr_stretch_edges_free(a, *ecopy);
  *ecopy = se.e;
  a->e = se.e; a->n = c;
  a->sup = se.sup; a->erev = se.erev;
  a->start = se.start; a->end = se.end;
  a->tfrom = se.tfrom; a->tto = se.tto;
  a->mfrom = se.mfrom; a->mto = se.mto;
  a->w = se.w;
  a->half = se.half;
  if (st != ARR_ANSWERED)
  {
    pfree(mg->root); pfree(mg->newof); pfree(mg->sfirst); pfree(mg->scount);
    *done = false;
  }
  return st;
}

/**
 * @brief Write the boundary of the region as its stretches
 * @details A piece bounds the region where the winding number is at least
 * one on one side of it and not on the other, as #arr_rings reads it; it is
 * written with the region on its left, and the pieces of one edge that follow
 * each other along it, walked the same way, as one stretch
 */
static ArrangeStatus
arr_stretches_write(Arr *a, int sgn, uint32_t outer, ArrStretch **out,
  uint32_t *nout)
{
  for (uint32_t k = 0; k < a->npieces; k++)
  {
    ArrPiece *p = &a->pieces[k];
    bool inl = sgn * p->left >= 1, inr = sgn * p->right >= 1;
    p->result = inl != inr;
    p->flip = inr;
  }
  if (outer == UINT32_MAX || ! a->pieces[outer].result)
    return ARR_SHELLS;
  ArrStretch *res = palloc(sizeof(ArrStretch) * Max(a->npieces, 1u));
  uint32_t c = 0;
  for (uint32_t k = 0; k < a->npieces; )
  {
    const ArrPiece *p = &a->pieces[k];
    if (! p->result)
    {
      k++;
      continue;
    }
    uint32_t last = arr_stretch_last(a, k);
    /* A stretch of a circle or of a segment between tangent points is
     * walked in the sense of its edge, the region on the left of every
     * surface bounded by them; one walked against it is not answered */
    const Edge *se = a->sup[p->edge];
    if (p->flip && (se->ext->centred || se->ext->from))
    {
      pfree(res);
      return ARR_OVERLAP;
    }
    ArrStretch *s = &res[c++];
    s->s = se;
    s->rev = (a->erev[p->edge] != p->flip);
    uint32_t nf = p->flip ? a->pieces[last].to : p->from;
    uint32_t nt = p->flip ? p->from : a->pieces[last].to;
    /* A stretch of a whole circle from where it starts, or to where it
     * ends, keeps that end as such (#arr_line_order reads it before and
     * after every point of the circle), the node of the edge before the
     * nodes at one point were made one (#arr_node_merge): the node standing
     * for them may be another meeting there, and a circle read from it to
     * itself runs nowhere */
    if (se->ext->centred && ! p->flip)
    {
      if ((k == 0 || a->pieces[k - 1].edge != p->edge) &&
          a->nodes[a->start[p->edge]].origin)
        nf = a->start[p->edge];
      if ((last + 1 == a->npieces || a->pieces[last + 1].edge != p->edge) &&
          a->nodes[a->end[p->edge]].origin)
        nt = a->end[p->edge];
    }
    s->from = arr_node_end(a, nf, false);
    s->to = arr_node_end(a, nt, true);
    s->fbox[0] = a->nodes[nf].bx; s->fbox[1] = a->nodes[nf].by;
    s->tbox[0] = a->nodes[nt].bx; s->tbox[1] = a->nodes[nt].by;
    k = last + 1;
  }
  *out = res;
  *nout = c;
  return ARR_ANSWERED;
}

/* The circles of the arcs of an arrangement of stretches and the senses they
 * turn, as #arr_arrange reads them; a segment turns neither way */
static void
arr_stretch_circles(Arr *a)
{
  uint32_t n = Max(a->n, 1u);
  a->ccx = palloc(sizeof(Ival) * n); a->ccy = palloc(sizeof(Ival) * n);
  a->cr2 = palloc(sizeof(Ival) * n); a->ccw = palloc0(sizeof(bool) * n);
  for (uint32_t i = 0; i < a->n; i++)
    if (arr_is_arc(&a->e[i]))
    {
      arr_circle(&a->e[i], &a->ccx[i], &a->ccy[i], &a->cr2[i]);
      a->ccw[i] = arc_turns_ccw(&a->e[i]);
    }
  return;
}

/* The position of an end of stretch i along its edge: 0 where a circle
 * starts and after every other point where it ends, else read off the node,
 * as #arr_node_position reads it along a segment and #arr_tower_position
 * along a circle or a segment between tangent points */
static Ival
arr_end_position(const Arr *a, uint32_t i, uint32_t node, const ArrMeet *m)
{
  if (m->kind == MEET_ORIGIN)
    return ival(m->sigma ? INFINITY : 0.0);
  const Edge *e = &a->e[i];
  if (e->ext->centred || e->ext->from)
    return arr_circle_start_side(e, arr_tower_position(a, i, node), m);
  return arr_node_position(e, &a->nodes[node]);
}

/* Linework and points arranged beside the surfaces of a union
 * (#arrange_union_surfaces_lines) */
typedef struct
{
  const Edge *lines;      /**< The segments of the linework, the last
                               @p nlines stretches arranged */
  uint32_t nlines;
  MeosArray **lout;       /**< Where its pieces no surface covers go */
  const POINT2D *pts;     /**< Points */
  uint32_t npts;
  bool *pkeep;            /**< Whether each lies off the surfaces and the
                               linework */
} ArrLinework;

/**
 * @brief The arrangement of stretches and the region they wind around: as
 * #arr_arrange answers it, as rings or, where @p sout is given, as the
 * stretches of its boundary, and where @p lw is given the linework and the
 * points beside it (#arr_lines_points); where @p weight is given, the rise
 * of the winding number across each stretch from its right to its left
 * (#arr_weight), one otherwise; where @p cv is given, the curves the
 * stretches lie on, whose neighbours meet at their common end alone
 * (#arr_curve_neighbours); the region of winding number of sign @p sense
 * where it is 1 or -1, of the sign the outermost stretch reads where it is
 * 0 (#arr_finish)
 */
static ArrangeStatus
arr_arrange_stretches(const ArrStretch *st, uint32_t n, uint32_t split,
  const ArrLinework *lw, const int32_t *weight, const ArrCurves *cv,
  MeosArray ***rings,
  uint32_t *nrings, int32_t **owner, ArrStretch **sout, uint32_t *nsout,
  ArrangeCert *cert, int sense)
{
  if (n == 0)
    return ARR_NOT_CLOSED;
  /* A stretch of a circle or of a segment between tangent points runs in
   * the sense of its edge (#arr_stretches_write) */
  for (uint32_t i = 0; i < n; i++)
    if (st[i].rev && (st[i].s->ext->centred || st[i].s->ext->from))
      return ARR_OVERLAP;
  Arr a;
  memset(&a, 0, sizeof(Arr));
  a.sense = sense;
  /* The margin D of the certificate, 16 eps of the largest coordinate the
   * rings can be written at */
  if (cert)
  {
    a.cert = cert;
    a.certd = 16.0 * DBL_EPSILON * cert->scale + 16.0 * DBL_MIN;
  }
  Edge *ecopy = palloc(sizeof(Edge) * n);
  a.sup = palloc(sizeof(const Edge *) * n);
  a.erev = palloc(sizeof(bool) * n);
  for (uint32_t i = 0; i < n; i++)
  {
    arr_stretch_edge(&st[i], &ecopy[i]);
    a.sup[i] = st[i].s;
    a.erev[i] = st[i].rev;
  }
  a.e = ecopy;
  a.n = n;
  a.split = split;
  /* Curves alone are chained (#arr_chain) */
  a.chains = cv && ! lw && ! sout;
  a.cv = cv;
  /* Linework winds around nothing, and meets every other edge */
  if (lw && (lw->nlines > 0 || lw->npts > 0))
  {
    a.lines = lw->lines; a.nlines = lw->nlines; a.lout = lw->lout;
    a.pts = lw->pts; a.npts = lw->npts; a.pkeep = lw->pkeep;
    a.w = palloc(sizeof(int32_t) * n);
    a.half = palloc(sizeof(uint8_t) * n);
    for (uint32_t i = 0; i < n; i++)
    {
      bool line = i + lw->nlines >= n;
      a.w[i] = line ? 0 : 1;
      a.half[i] = (line || ! split) ? 2 : (uint8_t) (i >= split);
    }
  }
  else if (weight)
  {
    a.w = palloc(sizeof(int32_t) * n);
    memcpy(a.w, weight, sizeof(int32_t) * n);
  }
  /* The circles of the stretches of circles, read by the positions of
   * their ends */
  arr_stretch_circles(&a);
  /* The nodes of the ends, each found once */
  a.capnodes = 2 * n + 16;
  a.nodes = palloc(sizeof(ArrNode) * a.capnodes);
  /* Along curves of tangent points a table holds at most the two tangent
   * points of every segment, or the crossings and starts of circles ending
   * the stretches, 2n, and keeps an empty slot above them */
  a.vmask = 1;
  while (cv ? a.vmask <= 2 * n : a.vmask < 4 * n)
    a.vmask <<= 1;
  /* The vertex nodes are made at the first, which curves of tangent points
   * end at none of (#arr_vertex) */
  a.vtab = NULL;
  if (! cv)
  {
    a.vtab = palloc(sizeof(int32_t) * a.vmask);
    memset(a.vtab, 0xff, sizeof(int32_t) * a.vmask);
  }
  a.xtab = palloc(sizeof(int32_t) * a.vmask);
  memset(a.xtab, 0xff, sizeof(int32_t) * a.vmask);
  a.tptab = palloc0(sizeof(TangentPoint *) * a.vmask);
  a.tpnode = palloc(sizeof(uint32_t) * a.vmask);
  a.vmask -= 1;
  a.xmask = a.tpmask = a.vmask;
  a.start = palloc(sizeof(uint32_t) * n);
  a.end = palloc(sizeof(uint32_t) * n);
  a.mfrom = palloc(sizeof(ArrMeet) * n);
  a.mto = palloc(sizeof(ArrMeet) * n);
  a.tfrom = palloc(sizeof(Ival) * n);
  a.tto = palloc(sizeof(Ival) * n);
  a.box = palloc(sizeof(double[4]) * n);
  ArrangeStatus status = ARR_ANSWERED;
  bool tangent = false;
  /* Along curves, the tangent points ending segments first, at the
   * coordinates the segments carry them at (#tangent_point_box); the point a
   * segment ends at is the one the next along its curve starts at, also where
   * the curve runs straight on (#arr_tangent_runs_on) */
  const TangentPoint *prev = NULL;
  uint32_t prevnode = UINT32_MAX;
  for (uint32_t i = 0; i < n; i++)
  {
    a.start[i] = a.end[i] = UINT32_MAX;
    const Edge *s = st[i].s;
    if (! cv || s->ext->centred || ! s->ext->from)
      continue;
    if (st[i].from.kind == MEET_TANGENT && st[i].from.tp == s->ext->from)
      a.start[i] = (prevnode != UINT32_MAX && (s->ext->from == prev ||
          arr_tangent_runs_on(prev, s->ext->from))) ? prevnode :
        arr_tangent_node_xy(&a, s->ext->from, s->x1, s->y1);
    if (st[i].to.kind == MEET_TANGENT && st[i].to.tp == s->ext->to)
    {
      prev = s->ext->to;
      prevnode = a.end[i] = arr_tangent_node_xy(&a, prev, s->x2, s->y2);
    }
  }
  for (uint32_t i = 0; i < n && status == ARR_ANSWERED; i++)
  {
    if (a.start[i] == UINT32_MAX)
      a.start[i] = arr_end_node(&a, &st[i].from, st[i].fbox);
    if (a.end[i] == UINT32_MAX)
      a.end[i] = arr_end_node(&a, &st[i].to, st[i].tbox);
    if (a.start[i] == UINT32_MAX || a.end[i] == UINT32_MAX)
    {
      status = ARR_MEETING;
      break;
    }
    a.mfrom[i] = st[i].from;
    a.mto[i] = st[i].to;
    tangent |= st[i].from.kind == MEET_TANGENT ||
      st[i].to.kind == MEET_TANGENT;
    /* Along a segment of curves, read where the stretch meets another
     * (#arr_curve_neighbours) */
    if (cv && ! a.e[i].ext->centred)
    {
      a.tfrom[i] = ival(0.0);
      a.tto[i] = ival(1.0);
    }
    else
    {
      a.tfrom[i] = arr_end_position(&a, i, a.start[i], &a.mfrom[i]);
      a.tto[i] = arr_end_position(&a, i, a.end[i], &a.mto[i]);
    }
    /* A stretch of a circle ending at the point furthest along -x where the
     * circle does not end, as a round join reaching an offset along
     * x = cx - r, reads there the position of the start: it ends after
     * every other point, as one ending where the circle does, unless it
     * starts at that point too and runs nowhere */
    if (a.e[i].ext->centred && a.mto[i].kind != MEET_ORIGIN && a.tto[i].lo <= 0.0)
    {
      int at = arr_meet_circle_start(&a.e[i], &a.mto[i]);
      if (at == 1 && a.mfrom[i].kind == MEET_ORIGIN)
        at = 0;
      else if (at == 1 && ! (a.tfrom[i].lo > 0.0))
      {
        int f = arr_meet_circle_start(&a.e[i], &a.mfrom[i]);
        at = (f == 2) ? 2 : ! f;
      }
      if (at == 2)
      {
        status = ARR_MEETING;
        break;
      }
      if (at == 1)
        a.tto[i] = ival(INFINITY);
    }
    arr_stretch_box(&a, i);
    arr_cert_pad(&a, i);
  }
  /* Two tangent points of one value are one node (#arr_arrange); along
   * curves, the ends of two stretches whose boxes meet, which are not
   * neighbours (#arr_curve_neighbours), read once the boxes are paired */
  if (status == ARR_ANSWERED && tangent && ! cv)
    status = arr_same_tangents(&a, NULL, 0);
  if (status == ARR_ANSWERED && ! cv)
    status = arr_same_exact_ends(&a, NULL, 0);
  if (status != ARR_ANSWERED)
  {
    pfree(a.start); pfree(a.end); pfree(a.xtab);
    if (a.vtab)
      pfree(a.vtab);
    pfree(a.tptab); pfree(a.tpnode);
    pfree(a.nodes); pfree(a.box);
    pfree(a.ccx); pfree(a.ccy); pfree(a.cr2); pfree(a.ccw);
    if (a.same)
      pfree(a.same);
    arr_stretch_edges_free(&a, ecopy);
    return status;
  }
  uint32_t npairs;
  ArrPair *pairs = arr_box_pairs((const double (*)[4]) a.box, n, &npairs);
  /* Neighbours along a curve meet at their common end alone */
  if (cv)
  {
    uint32_t kept = 0;
    for (uint32_t k = 0; k < npairs; k++)
      if (! arr_curve_neighbours(&a, cv, pairs[k].i, pairs[k].j))
        pairs[kept++] = pairs[k];
    npairs = kept;
  }
  npairs = arr_pairs_apart(&a, pairs, npairs);
  if (cv)
  {
    /* The positions of the ends of the segments meeting another, and the
     * nodes of one point, of the ends of stretches whose boxes meet
     * (#arr_same_tangents, #arr_same_exact_ends), each listed once */
    bool *placed = palloc0(sizeof(bool) * n);
    bool *listed = palloc0(sizeof(bool) * Max(a.nnodes, 1u));
    uint32_t *list = palloc(sizeof(uint32_t) * Max(a.nnodes, 1u));
    uint32_t nlist = 0;
    for (uint32_t k = 0; k < npairs; k++)
      for (int l = 0; l < 2; l++)
      {
        uint32_t i = l ? pairs[k].j : pairs[k].i;
        if (placed[i])
          continue;
        placed[i] = true;
        for (int m = 0; m < 2; m++)
        {
          uint32_t node = m ? a.end[i] : a.start[i];
          if (! listed[node])
          {
            listed[node] = true;
            list[nlist++] = node;
          }
        }
        if (a.e[i].ext->centred)
          continue;
        a.tfrom[i] = arr_end_position(&a, i, a.start[i], &a.mfrom[i]);
        a.tto[i] = arr_end_position(&a, i, a.end[i], &a.mto[i]);
      }
    pfree(placed);
    pfree(listed);
    if (tangent)
      status = arr_same_tangents(&a, list, nlist);
    if (status == ARR_ANSWERED)
      status = arr_same_exact_ends(&a, list, nlist);
    pfree(list);
  }
  /* Stretches running along each other are one stretch of the boundaries,
   * read once with the rise of the winding number they give across it */
  bool done = false;
  ArrMerge mg;
  /* The edges the merged stretches lie on */
  ArrCurves mcv;
  uint32_t *msrc = NULL;
  if (status == ARR_ANSWERED)
    status = arr_merge_stretches(&a, pairs, npairs, &ecopy, &done, &mg);
  if (status == ARR_ANSWERED && done)
  {
    /* The merged stretches are numbered anew */
    a.split = 0;
    pfree(a.ccx); pfree(a.ccy); pfree(a.cr2); pfree(a.ccw);
    arr_stretch_circles(&a);
    pfree(a.box);
    a.box = palloc(sizeof(double[4]) * Max(a.n, 1u));
    for (uint32_t i = 0; i < a.n; i++)
    {
      arr_stretch_box(&a, i);
      arr_cert_pad(&a, i);
    }
    uint32_t nmapped;
    ArrPair *mapped = arr_mapped_pairs((const double (*)[4]) a.box, pairs,
      npairs, n, &mg, &nmapped);
    pfree(pairs);
    pairs = mapped;
    npairs = nmapped;
    /* A stretch kept whole lies on the edge it lay on, and is chained with
     * those it follows; one written of several lies on no one curve */
    if (a.chains)
    {
      msrc = palloc(sizeof(uint32_t) * Max(a.n, 1u));
      memset(msrc, 0xff, sizeof(uint32_t) * a.n);
      for (uint32_t i = 0; i < n; i++)
        if (mg.newof[i] != UINT32_MAX)
          msrc[mg.newof[i]] = cv->src[i];
      mcv = (ArrCurves) {msrc, cv->next};
      a.cv = &mcv;
    }
    pfree(mg.root); pfree(mg.newof); pfree(mg.sfirst); pfree(mg.scount);
    if (a.n == 0)
      status = ARR_NOT_CLOSED;
  }
  if (status != ARR_ANSWERED)
  {
    pfree(pairs);
    if (msrc)
      pfree(msrc);
    pfree(a.start); pfree(a.end); pfree(a.xtab);
    if (a.vtab)
      pfree(a.vtab);
    pfree(a.tptab); pfree(a.tpnode);
    pfree(a.nodes); pfree(a.box);
    pfree(a.ccx); pfree(a.ccy); pfree(a.cr2); pfree(a.ccw);
    if (a.same)
      pfree(a.same);
    arr_stretch_edges_free(&a, ecopy);
    return status;
  }
  if (a.chains)
  {
    a.alone = palloc(sizeof(bool) * a.n);
    for (uint32_t i = 0; i < a.n; i++)
      a.alone[i] = a.cv->src[i] != UINT32_MAX;
    for (uint32_t k = 0; k < npairs; k++)
      a.alone[pairs[k].i] = a.alone[pairs[k].j] = false;
  }
  status = arr_finish(&a, pairs, npairs, rings, nrings, owner, sout, nsout);
  if (msrc)
    pfree(msrc);
  arr_stretch_edges_free(&a, ecopy);
  return status;
}

/**
 * @brief Return the rings bounding the union of surfaces bounded by
 * segments, as surfaces: each shell and the holes it owns
 * @details A point lies in the union where it lies in one of the surfaces,
 * which is where the rings of the surfaces of either half of them wind around
 * it at least once, so the union is merged pairwise: each surface is the
 * stretches of its rings, and two unions are merged in the arrangement of the
 * stretches of their boundaries (#arr_arrange_stretches), which answers the
 * stretches of the boundary of their union. Every end of a stretch is an
 * input vertex or the crossing of two input segments, whatever the depth of
 * the merge, so every question is the one the arrangement of all the rings
 * asks, decided as exactly, and only the last arrangement rounds the
 * crossings it writes. The edges an arrangement reads are those of two
 * boundaries, not those of every surface beneath them, which is what the
 * merge saves where the surfaces overlap
 * @param[in] edges The segments of the rings of the surfaces, the shells
 * turning counterclockwise and the holes clockwise, each ring's segments
 * consecutive and closed
 * @param[in] soff First segment of each surface, one past the last
 * @param[in] nsurf Number of surfaces
 * @param[out] rings,nrings The rings, released by #arrange_rings_free
 * @param[out] owner For every ring, the index of the shell owning it where it
 * is a hole, -1 where it is a shell; released by the caller
 * @return #ARR_ANSWERED, or the question left unanswered
 */
ArrangeStatus
arrange_union_surfaces(const MeosArray *edges, const uint32_t *soff,
  uint32_t nsurf, MeosArray ***rings, uint32_t *nrings, int32_t **owner)
{
  return arrange_union_surfaces_lines(edges, soff, nsurf, NULL, 0, NULL, 0,
    rings, nrings, owner, NULL, NULL);
}

/**
 * @brief Return the rings bounding the union of surfaces bounded by
 * segments and arcs, as surfaces, and the linework and the points beside
 * them that no surface covers
 * @details As #arrange_union_surfaces, the linework arranged with the two
 * unions of the last merge: a segment of it winds around nothing, so it
 * bounds no ring, and its pieces where no surface winds are answered; a
 * point is answered where it lies outside every surface and off every
 * segment of the linework (#arr_lines_points)
 * @param[in] edges,soff,nsurf The surfaces, as #arrange_union_surfaces
 * reads them, turning counterclockwise
 * @param[in] lines,nlines The segments of the linework, of the input
 * @param[in] pts,npts The points
 * @param[out] rings,nrings,owner The surfaces, as #arrange_union_surfaces
 * answers them
 * @param[out] lout Where @p lines is given, its pieces no surface covers, as
 * segments (#ArrangePiece); released by the caller
 * @param[out] pkeep Where @p pts is given, whether each point lies off the
 * surfaces and the linework
 * @return #ARR_ANSWERED, or the question left unanswered
 */
ArrangeStatus
arrange_union_surfaces_lines(const MeosArray *edges, const uint32_t *soff,
  uint32_t nsurf, const Edge *lines, uint32_t nlines, const POINT2D *pts,
  uint32_t npts, MeosArray ***rings, uint32_t *nrings, int32_t **owner,
  MeosArray **lout, bool *pkeep)
{
  assert(edges); assert(soff); assert(rings); assert(nrings); assert(owner);
  assert(! nlines || (lines && lout)); assert(! npts || (pts && pkeep));
  *rings = NULL;
  *nrings = 0;
  *owner = NULL;
  if (lout)
    *lout = NULL;
  const Edge *e = (const Edge *) edges->elems;
  /* The boundary of each surface, as its stretches */
  ArrStretch **part = palloc(sizeof(ArrStretch *) * Max(nsurf, 1u));
  uint32_t *count = palloc(sizeof(uint32_t) * Max(nsurf, 1u));
  uint32_t m = 0;
  for (uint32_t k = 0; k < nsurf; k++)
  {
    uint32_t ne = soff[k + 1] - soff[k];
    if (ne == 0)
      continue;
    part[m] = palloc(sizeof(ArrStretch) * ne);
    for (uint32_t i = 0; i < ne; i++)
    {
      const Edge *s = &e[soff[k] + i];
      ArrStretch *sk = &part[m][i];
      sk->s = s;
      sk->rev = false;
      /* No arrangement placed its ends yet */
      sk->fbox[0] = sk->fbox[1] = sk->tbox[0] = sk->tbox[1] =
        (Ival) {INFINITY, -INFINITY};
      if (s->ext->centred)
      {
        /* A whole circle, from where it starts to where it ends */
        sk->from = (ArrMeet) {MEET_ORIGIN, s, NULL, 0, s->x1, s->y1, NULL};
        sk->to = (ArrMeet) {MEET_ORIGIN, s, NULL, 1, s->x2, s->y2, NULL};
      }
      else if (s->ext->from)
      {
        sk->from = (ArrMeet) {MEET_TANGENT, NULL, NULL, 0, s->x1, s->y1,
          s->ext->from};
        sk->to = (ArrMeet) {MEET_TANGENT, NULL, NULL, 0, s->x2, s->y2,
          s->ext->to};
      }
      else
      {
        sk->from = (ArrMeet) {MEET_VERTEX, NULL, NULL, 0, s->x1, s->y1,
          NULL};
        sk->to = (ArrMeet) {MEET_VERTEX, NULL, NULL, 0, s->x2, s->y2, NULL};
      }
    }
    count[m++] = ne;
  }
  ArrangeStatus st = (m > 0 || nlines > 0) ? ARR_ANSWERED : ARR_NOT_CLOSED;
  /* Two unions merged at a time, level by level, until the last two */
  while (m > 2 && st == ARR_ANSWERED)
  {
    uint32_t k = 0;
    for (uint32_t g = 0; g < m; g += 2)
    {
      if (g + 1 == m || st != ARR_ANSWERED)
      {
        part[k] = part[g];
        count[k++] = count[g];
        if (g + 1 < m)
        {
          part[k] = part[g + 1];
          count[k++] = count[g + 1];
        }
        continue;
      }
      /* The union of many surfaces is long, so it can be stopped between two
       * merges */
      meos_check_for_interrupts();
      uint32_t nboth = count[g] + count[g + 1];
      ArrStretch *both = palloc(sizeof(ArrStretch) * nboth);
      memcpy(both, part[g], sizeof(ArrStretch) * count[g]);
      memcpy(both + count[g], part[g + 1], sizeof(ArrStretch) * count[g + 1]);
      pfree(part[g]); pfree(part[g + 1]);
      ArrStretch *out = NULL;
      uint32_t nout = 0;
      st = arr_arrange_stretches(both, nboth, count[g], NULL, NULL, NULL,
        NULL, NULL, NULL, &out, &nout, NULL, 0);
      pfree(both);
      part[k] = out;
      count[k++] = (st == ARR_ANSWERED) ? nout : 0;
    }
    m = k;
  }
  if (st == ARR_ANSWERED)
  {
    uint32_t total = nlines;
    for (uint32_t g = 0; g < m; g++)
      total += count[g];
    ArrStretch *all = palloc(sizeof(ArrStretch) * Max(total, 1u));
    uint32_t at = 0;
    for (uint32_t g = 0; g < m; at += count[g], g++)
      memcpy(all + at, part[g], sizeof(ArrStretch) * count[g]);
    /* The linework last, each segment from its start to its end */
    for (uint32_t k = 0; k < nlines; k++)
    {
      const Edge *l = &lines[k];
      ArrStretch *sk = &all[at + k];
      sk->s = l;
      sk->rev = false;
      sk->fbox[0] = sk->fbox[1] = sk->tbox[0] = sk->tbox[1] =
        (Ival) {INFINITY, -INFINITY};
      sk->from = (ArrMeet) {MEET_VERTEX, NULL, NULL, 0, l->x1, l->y1, NULL};
      sk->to = (ArrMeet) {MEET_VERTEX, NULL, NULL, 0, l->x2, l->y2, NULL};
    }
    ArrLinework lw = {lines, nlines, lout, pts, npts, pkeep};
    st = arr_arrange_stretches(all, total, (m == 2) ? count[0] : 0,
      (nlines || npts) ? &lw : NULL, NULL, NULL, rings, nrings, owner, NULL,
      NULL, NULL, 0);
    pfree(all);
  }
  for (uint32_t g = 0; g < m; g++)
    if (part[g])
      pfree(part[g]);
  pfree(part); pfree(count);
  return st;
}

/**
 * @brief Return the rings bounding the region closed curves wind around,
 * the first its shell and the others its holes (#arr_arrange)
 * @details The curves are given as their edges, as #geom_extract_edges emits
 * those of the rings of a curve polygon: segments and arcs, each ring's edges
 * consecutive, each starting exactly where the one before ends, and the last
 * ending where the first starts. The region is the set of points the curves
 * wind around at least once, in the sense the outermost curve turns. The
 * first ring answered is the one bounding it from outside, turning
 * counterclockwise; the others are its holes, turning clockwise. Each ring is
 * an array of pieces (#ArrangePiece), segments and arcs, in the order walked.
 * @param[in] edges The edges of the curves
 * @param[out] rings,nrings The rings, released by #arrange_rings_free
 * @return #ARR_ANSWERED, or the question left unanswered
 */
ArrangeStatus
arrange_wound_boundary(const MeosArray *edges, MeosArray ***rings,
  uint32_t *nrings)
{
  return arr_arrange(edges, rings, nrings, NULL);
}

/**
 * @brief Return the rings bounding the region closed curves wind around, as
 * surfaces: each shell and the holes it owns
 * @details As #arrange_wound_boundary, the region possibly in several
 * surfaces. A ring is a hole where it lies within an odd number of the
 * others, owned by the innermost of them, and a shell otherwise, which
 * containment between rings that never cross decides exactly
 * @param[in] edges The edges of the curves
 * @param[out] rings,nrings The rings, released by #arrange_rings_free
 * @param[out] owner For every ring, the index of the shell owning it where it
 * is a hole, -1 where it is a shell; released by the caller
 * @return #ARR_ANSWERED, or the question left unanswered
 */
ArrangeStatus
arrange_wound_surfaces(const MeosArray *edges, MeosArray ***rings,
  uint32_t *nrings, int32_t **owner)
{
  assert(owner);
  *owner = NULL;
  return arr_arrange(edges, rings, nrings, owner);
}

/**
 * @brief Return the rings bounding the region where the winding number of
 * weighted closed curves is at least one, as surfaces: each shell and the
 * holes it owns
 * @details The winding number rises by the weight of an edge to its left and
 * is @p outside beyond every curve, so one arrangement answers each Boolean
 * operation on two areas whose surfaces each raise it by one: their union
 * where it starts from 0, their intersection where it starts from -1, and
 * their difference where it starts from 0 and the surfaces of the second
 * lower it instead. Segments running along each other are read as the
 * stretches they share, with the rise both give
 * @param[in] edges The edges of the curves, as #arrange_wound_boundary reads
 * them
 * @param[in] weights Weight of each edge
 * @param[in] outside The winding number beyond every curve
 * @param[out] rings,nrings The rings, released by #arrange_rings_free
 * @param[out] owner For every ring, the index of the shell owning it where it
 * is a hole, -1 where it is a shell; released by the caller
 * @return #ARR_ANSWERED, or the question left unanswered
 */
ArrangeStatus
arrange_weighted_surfaces(const MeosArray *edges, const int32_t *weights,
  int outside, MeosArray ***rings, uint32_t *nrings, int32_t **owner)
{
  assert(edges); assert(weights); assert(rings); assert(nrings); assert(owner);
  *owner = NULL;
  ArrRelate rel = {weights, {0, 0}, NULL, NULL, NULL, outside, 0};
  return arr_arrange_merge(edges, rings, nrings, owner, true, &rel);
}

/* A stretch of an input edge between two meetings no arrangement has placed
 * yet */
static inline void
arr_stretch_set(ArrStretch *st, const Edge *s, const ArrMeet *from,
  const ArrMeet *to)
{
  st->s = s;
  st->rev = false;
  st->from = *from;
  st->to = *to;
  st->fbox[0] = st->fbox[1] = st->tbox[0] = st->tbox[1] =
    (Ival) {INFINITY, -INFINITY};
  return;
}

static ArrangeStatus arr_wound_tangent_surfaces(const MeosArray *edges,
  int sense, MeosArray ***rings, uint32_t *nrings, int32_t **owner,
  ArrangeCert *cert);

/**
 * @brief Return the rings bounding the region closed curves of segments and
 * arcs between tangent points wind around, as surfaces: each shell and the
 * holes it owns
 * @details The curves are given as their edges, segments between points
 * where tangents touch circles (#edges_add_tangent_segment) and arcs of
 * circles of a centre and a radius between two such points of the circle
 * (#edges_add_tangent_arc), each curve's edges consecutive, each starting at
 * the tangent point the one before ends at, and the last ending at the one
 * the first starts at. Each edge is a stretch of the arrangement
 * (#arr_arrange_stretches): a segment between its two points, an arc as the
 * stretch of the whole circle between them, or the two stretches either
 * side of where the circle starts, the point furthest along -x, where it
 * passes that point, the order of its ends around the circle decided
 * exactly (#arr_tangent_order). The arc about a vertex is therefore that
 * vertex's circle, and arcs about one vertex lie on one circle exactly,
 * however their ends round. Every circle of one centre and radius is held
 * once, counterclockwise: a clockwise arc is the reversed stretch of it,
 * winding -1, and stretches of one circle running along each other are
 * merged into stretches whose windings add. The region is the set of points
 * the curves wind around at least once, as #arrange_wound_surfaces reads it
 * @param[in] edges The edges of the curves
 * @param[out] rings,nrings The rings, released by #arrange_rings_free
 * @param[out] owner For every ring, the index of the shell owning it where it
 * is a hole, -1 where it is a shell; released by the caller
 * @param[in,out] cert The rounding certificate of the rings as written, which
 * receives the places its bounds leave to the exact checks of the written
 * rings and whether a bound fails; NULL where it is not asked for
 * @return #ARR_ANSWERED, or the question left unanswered
 */
ArrangeStatus
arrange_wound_tangent_surfaces(const MeosArray *edges, MeosArray ***rings,
  uint32_t *nrings, int32_t **owner, ArrangeCert *cert)
{
  return arr_wound_tangent_surfaces(edges, 0, rings, nrings, owner, cert);
}

/* Whether two centred arcs lie on one circle, as their circle is held: a
 * centred arc by its centre and radius, an offset of an input arc by that
 * arc, its side and the distance (#edges_add_offset_arc) */
static inline bool
arr_same_circle(const Edge *c, const Edge *s)
{
  if (c->ext->offset != s->ext->offset || c->ext->radius != s->ext->radius)
    return false;
  if (! c->ext->offset)
    return c->ext->cx == s->ext->cx && c->ext->cy == s->ext->cy;
  if (c->ext->side != s->ext->side || c->ext->diameter != s->ext->diameter)
    return false;
  /* A diameter fixes one circle whichever way it is written, as the two
   * halves of a whole circle write it */
  if (c->ext->diameter)
    return (c->ext->sx == s->ext->sx && c->ext->sy == s->ext->sy && c->ext->ex == s->ext->ex &&
      c->ext->ey == s->ext->ey) || (c->ext->sx == s->ext->ex && c->ext->sy == s->ext->ey &&
      c->ext->ex == s->ext->sx && c->ext->ey == s->ext->sy);
  return c->ext->sx == s->ext->sx && c->ext->sy == s->ext->sy && c->ext->ex == s->ext->ex &&
    c->ext->ey == s->ext->ey && c->ext->mx == s->ext->mx && c->ext->my == s->ext->my;
}

/**
 * @brief Return the rings bounding the region where closed curves of
 * segments and arcs between tangent points wind around with a winding number
 * of a given sign, as surfaces: each shell and the holes it owns
 * @details As #arrange_wound_tangent_surfaces, the region being the points
 * whose winding number is at least one in the sense @p sense, whichever
 * curve is outermost: where a curve winding the other way reaches beyond the
 * others, its side away from the outside is not the region, and the region
 * may be empty, answered as no ring
 * @param[in] edges The edges of the curves
 * @param[in] sense 1 for the points the curves wind around counterclockwise,
 * -1 for those they wind around clockwise
 * @param[out] rings,nrings The rings, released by #arrange_rings_free
 * @param[out] owner For every ring, the index of the shell owning it where it
 * is a hole, -1 where it is a shell; released by the caller
 * @return #ARR_ANSWERED, or the question left unanswered
 */
ArrangeStatus
arrange_wound_tangent_surfaces_signed(const MeosArray *edges, int sense,
  MeosArray ***rings, uint32_t *nrings, int32_t **owner)
{
  assert(sense == 1 || sense == -1);
  return arr_wound_tangent_surfaces(edges, sense, rings, nrings, owner,
    NULL);
}

/*
 * Have the offsets of input arcs that lie on one circle, whichever points
 * write those arcs, and the circle about a point of the input equal to one
 * stand for one circle: @p of holds the circle of every arc, and UINT32_MAX
 * for an edge on none, each of the circles found equal exactly
 * (#tower_circles_meet) becoming the first of them. The circles compared are
 * those, one of them an offset, whose centres meet as intervals
 * (#arr_box_pairs), whose radii do, and whose centres are at one height,
 * which is cheaper to tell
 */
static void
arr_circles_unite(const Edge *circ, uint32_t ncirc, uint32_t *of, uint32_t n)
{
  double (*box)[4] = palloc(sizeof(double[4]) * ncirc);
  Ival *rad = palloc(sizeof(Ival) * ncirc);
  uint32_t *parent = palloc(sizeof(uint32_t) * ncirc);
  for (uint32_t i = 0; i < ncirc; i++)
  {
    Ival cx, cy;
    arr_circle_ivals(&circ[i], &cx, &cy, &rad[i]);
    box[i][0] = cx.lo; box[i][1] = cx.hi;
    box[i][2] = cy.lo; box[i][3] = cy.hi;
    parent[i] = i;
  }
  uint32_t npairs;
  ArrPair *pairs = arr_box_pairs((const double (*)[4]) box, ncirc, &npairs);
  for (uint32_t k = 0; k < npairs; k++)
  {
    uint32_t i = pairs[k].i, j = pairs[k].j;
    const Edge *p = &circ[i], *q = &circ[j];
    /* Two circles about points of the input are told apart by their doubles
     * (#arr_same_circle) */
    if ((! p->ext->offset && ! q->ext->offset) || rad[i].hi < rad[j].lo ||
        rad[j].hi < rad[i].lo)
      continue;
    i = arr_class_root(parent, i);
    j = arr_class_root(parent, j);
    if (i != j && arr_circles_cmp(p, q, false) == 0 &&
        tower_circles_meet(p, q) == 3)
      parent[Max(i, j)] = Min(i, j);
  }
  for (uint32_t i = 0; i < n; i++)
    if (of[i] != UINT32_MAX)
      of[i] = arr_class_root(parent, of[i]);
  pfree(box); pfree(rad); pfree(parent); pfree(pairs);
  return;
}

/*
 * The region closed curves of segments and arcs between tangent points wind
 * around, as #arrange_wound_tangent_surfaces answers it, read with the sense
 * @p sense as #arr_arrange_stretches reads it
 */
static ArrangeStatus
arr_wound_tangent_surfaces(const MeosArray *edges, int sense,
  MeosArray ***rings, uint32_t *nrings, int32_t **owner, ArrangeCert *cert)
{
  assert(edges); assert(rings); assert(nrings); assert(owner);
  *rings = NULL;
  *nrings = 0;
  *owner = NULL;
  uint32_t n = (uint32_t) edges->count;
  const Edge *e = (const Edge *) edges->elems;
  /* The circle of every centre and radius, which the arcs about that centre
   * are stretches of, turning counterclockwise and carrying no ends: the
   * ends are the stretches' own. An arc turning clockwise from A to B is the
   * stretch of its circle from B to A across which the winding number falls
   * by one */
  Edge *circ = palloc(sizeof(Edge) * Max(n, 1u));
  /* Each circle holds its own copy of the record of the fields of the arc
   * it is made from, which it changes */
  EdgeExt *circext = palloc(sizeof(EdgeExt) * Max(n, 1u));
  uint32_t ncirc = 0;
  uint32_t cmask = 1;
  while (cmask < 2 * n)
    cmask <<= 1;
  cmask -= 1;
  /* Made at the first circle, which the bevel joins hold none of */
  int32_t *ctab = NULL;
  ArrStretch *st = palloc(sizeof(ArrStretch) * Max(2 * n, 1u));
  int32_t *w = palloc(sizeof(int32_t) * Max(2 * n, 1u));
  uint32_t *src = palloc(sizeof(uint32_t) * Max(2 * n, 1u));
  /* The ends of every segment, where its tangents touch, or where it crosses
   * the segment before or after it about a vertex where the boundary turns
   * right and the clockwise arc between them is dropped (#arr_offsets_trim):
   * the arc about a vertex follows the segment arriving there, and the one
   * leaving it follows the arc, or starts the curve for its last arc. The
   * segment each starts and ends at the crossing with, or NULL */
  const Edge **xfrom = palloc0(sizeof(const Edge *) * Max(n, 1u));
  const Edge **xto = palloc0(sizeof(const Edge *) * Max(n, 1u));
  bool *drop = palloc0(sizeof(bool) * Max(n, 1u));
  /* The edges a curve starts at, after the first */
  bool *opens = palloc(sizeof(bool) * Max(n, 1u));
  uint32_t cstart = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    const EdgeExt *s = e[i].ext;
    opens[i] = i > 0 && ! arr_tangent_same(s->from, e[i - 1].ext->to) &&
      ! arr_tangent_runs_on(e[i - 1].ext->to, s->from);
    if (opens[i])
      cstart = i;
    /* A bevel join through the vertex where the boundary turns right: the
     * segment to the point of the circle of radius zero about the vertex and
     * the one from it, dropped where #arr_bevel_trim allows */
    int at;
    double vx, vy;
    if (! s->centred && towerseg_vertex_spoke(&e[i], 1, &at, &vx, &vy) &&
        i != cstart && i + 1 < n && e[i + 1].ext->from == s->to &&
        ! e[i + 1].ext->centred)
    {
      uint32_t k = i + 1;
      const TangentPoint *kto = e[k].ext->to;
      uint32_t j = (k + 1 < n && e[k + 1].ext->from == kto) ? k + 1 : cstart;
      const Edge *p = &e[i - 1], *q = &e[j];
      const EdgeExt *px = p->ext, *qx = q->ext;
      if (! px->centred && ! qx->centred && px->to == s->from &&
          qx->from == kto && px->to->c2x == vx && px->to->c2y == vy &&
          arr_bevel_trim(p, q))
      {
        drop[i] = drop[k] = true;
        xto[i - 1] = q;
        xfrom[j] = p;
      }
      continue;
    }
    if (! s->centred || s->ccw || i == cstart)
      continue;
    uint32_t j = (i + 1 < n && e[i + 1].ext->from == s->to) ? i + 1 : cstart;
    const Edge *p = &e[i - 1], *q = &e[j];
    const EdgeExt *px = p->ext, *qx = q->ext;
    if (px->centred || qx->centred || px->to != s->from ||
        qx->from != s->to || s->cx != px->to->c2x || s->cy != px->to->c2y ||
        s->radius != px->to->r2 || ! arr_offsets_trim(p, q))
      continue;
    drop[i] = true;
    xto[i - 1] = q;
    xfrom[j] = p;
  }
  /* The circle each arc lies on, UINT32_MAX for a segment or a dropped arc */
  uint32_t *of = palloc(sizeof(uint32_t) * Max(n, 1u));
  uint32_t noffset = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    const Edge *s = &e[i];
    const EdgeExt *sx = s->ext;
    of[i] = UINT32_MAX;
    if (drop[i] || ! sx->centred)
      continue;
    /* The circle of its centre and radius, made once */
    if (! ctab)
    {
      ctab = palloc(sizeof(int32_t) * (cmask + 1));
      memset(ctab, 0xff, sizeof(int32_t) * (cmask + 1));
    }
    uint32_t h = (point_coords_hash(sx->cx, sx->cy) ^
      point_coords_hash(sx->radius, 0.0)) & cmask;
    while (ctab[h] >= 0 && ! arr_same_circle(&circ[ctab[h]], s))
      h = (h + 1) & cmask;
    if (ctab[h] < 0)
    {
      EdgeExt *cx = &circext[ncirc];
      circ[ncirc] = *s;
      edge_ext_copy_into(&circ[ncirc], cx);
      cx->from = cx->to = NULL;
      cx->ccw = true;
      if (sx->offset)
      {
        /* A whole circle starts at its point furthest along -x, rounded
         * once, as #edges_add_circle places it */
        double rho = arr_circle_radius(s);
        circ[ncirc].x1 = circ[ncirc].x2 = arr_offset_origin_x(s, rho);
        circ[ncirc].y1 = circ[ncirc].y2 = sx->cy;
        cx->theta0 = cx->theta1 = M_PI;
      }
      noffset += sx->offset;
      ctab[h] = (int32_t) ncirc++;
    }
    of[i] = (uint32_t) ctab[h];
  }
  if (noffset > 0 && ncirc > 1)
    arr_circles_unite(circ, ncirc, of, n);
  uint32_t m = 0;
  ArrangeStatus status = ARR_ANSWERED;
  for (uint32_t i = 0; i < n && status == ARR_ANSWERED; i++)
  {
    const Edge *s = &e[i];
    const EdgeExt *sx = s->ext;
    assert(sx->from && sx->to);
    if (drop[i])
      continue;
    if (! sx->centred)
    {
      w[m] = 1;
      src[m] = i;
      ArrMeet from = xfrom[i] ?
        (ArrMeet) {MEET_LINES, xfrom[i], s, 0, 0.0, 0.0, NULL} :
        (ArrMeet) {MEET_TANGENT, NULL, NULL, 0, 0.0, 0.0, sx->from};
      ArrMeet to = xto[i] ?
        (ArrMeet) {MEET_LINES, s, xto[i], 0, 0.0, 0.0, NULL} :
        (ArrMeet) {MEET_TANGENT, NULL, NULL, 0, 0.0, 0.0, sx->to};
      arr_stretch_set(&st[m++], s, &from, &to);
      continue;
    }
    const Edge *c = &circ[of[i]];
    /* Its ends counterclockwise */
    int32_t wk = sx->ccw ? 1 : -1;
    const TangentPoint *ta = sx->ccw ? sx->from : sx->to;
    const TangentPoint *tb = sx->ccw ? sx->to : sx->from;
    ArrMeet from = {MEET_TANGENT, NULL, NULL, 0, 0.0, 0.0, ta};
    ArrMeet to = {MEET_TANGENT, NULL, NULL, 0, 0.0, 0.0, tb};
    int order = arr_tangent_order(c, ta, tb);
    /* Its end after its start around the circle: one stretch */
    if (order == -1)
    {
      w[m] = wk;
      src[m] = i;
      arr_stretch_set(&st[m++], c, &from, &to);
      continue;
    }
    /* An arc of no extent is no stretch */
    if (order == 0)
      continue;
    if (order == 2)
    {
      status = ARR_ORDER;
      break;
    }
    /* Its end before its start: it passes where the circle starts, or ends
     * there, which ends the stretch after every other point of the circle
     * (#arr_end_position) */
    int at = arr_meet_circle_start(c, &to);
    if (at == 2)
    {
      status = ARR_MEETING;
      break;
    }
    if (at == 1)
    {
      w[m] = wk;
      src[m] = i;
      arr_stretch_set(&st[m++], c, &from, &to);
      continue;
    }
    ArrMeet ostart = {MEET_ORIGIN, c, NULL, 0, c->x1, c->y1, NULL};
    ArrMeet oend = {MEET_ORIGIN, c, NULL, 1, c->x2, c->y2, NULL};
    w[m] = wk;
    src[m] = i;
    arr_stretch_set(&st[m++], c, &from, &oend);
    w[m] = wk;
    src[m] = i;
    arr_stretch_set(&st[m++], c, &ostart, &to);
  }
  /* The next edge along every curve that a stretch lies on, the curve
   * closing after its last */
  uint32_t *next = palloc(sizeof(uint32_t) * Max(n, 1u));
  bool *has = palloc0(sizeof(bool) * Max(n, 1u));
  for (uint32_t k = 0; k < m; k++)
    has[src[k]] = true;
  uint32_t first = UINT32_MAX, last = UINT32_MAX;
  for (uint32_t i = 0; i <= n; i++)
  {
    if ((i == n || opens[i]) && first != UINT32_MAX)
    {
      next[last] = first;
      first = UINT32_MAX;
    }
    if (i == n)
      break;
    next[i] = UINT32_MAX;
    if (! has[i])
      continue;
    if (first == UINT32_MAX)
      first = i;
    else
      next[last] = i;
    last = i;
  }
  pfree(has); pfree(opens);
  if (status == ARR_ANSWERED)
  {
    ArrCurves cv = {src, next};
    status = arr_arrange_stretches(st, m, 0, NULL, w, &cv, rings, nrings,
      owner, NULL, NULL, cert, sense);
  }
  pfree(next); pfree(src);
  pfree(w);
  if (ctab)
    pfree(ctab);
  pfree(st); pfree(circ); pfree(circext);
  pfree(xfrom); pfree(xto); pfree(drop); pfree(of);
  return status;
}
