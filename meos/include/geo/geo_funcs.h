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
 * @brief The geometry a native implementation works on, decomposed into its
 * edges
 * @details An implementation that answers a question about a geometry without
 * calling GEOS works on the edges of that geometry: the segments and the
 * circular arcs its boundary is made of. The decomposition that produces them
 * lived inside the clipping engine, reachable only from there, so anything
 * else needing it had to build its own. It lives here instead, where every
 * implementation reaches it.
 */

#ifndef __GEO_FUNCS_H__
#define __GEO_FUNCS_H__

/* C */
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* PostgreSQL */
#include <postgres.h>
#include <meos_error.h>
/* PostGIS */
#include <liblwgeom.h>
#include <measures.h> /* DIST_MIN and DIST_MAX */
#include <gserialized2.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "base/meos_alloc_internal.h"
#include "temporal/temporal.h"
#include "geo/geo_dyadic.h"
#include "geo/geo_ival.h"

/*****************************************************************************/

/**
 * @brief Enumeration defining the edge types 
 */
typedef enum
{
  EDGE_POINT = 0,
  EDGE_LINESEG,
  EDGE_LINEARC,
  EDGE_POLYSEG,
  EDGE_POLYARC
} EdgeType;

/**
 * @brief Tolerance under which planar geometry reads two quantities as the same
 * @details Coordinates, the parameter along a segment, a determinant and a
 * duration are all compared against this value. MEOS owns it rather than
 * reading the tolerance of a PostGIS internal header, which two headers of
 * that library define differently, so what a kernel compares against does not
 * depend on the order a caller includes them in. It carries the value
 * `liblwgeom_internal.h` states for planar work.
 * @note Distinct from `MEOS_EPSILON`, which reads two modelled quantities as
 * equal at 1e-06 and is what the `MEOS_FP_*` comparisons are built on. That one
 * is a fraction of a duration, bounded below by the microsecond a `TimestampTz`
 * resolves, while this one is the rounding of coordinate arithmetic.
 * @note `FP_TOLERANCE` survives where MEOS hands a tolerance to PostGIS or runs
 * a copy of its code, so that those calls keep tracking the value PostGIS means
 * -- including the smaller one `lwgeodetic.h` states for spherical work.
 */
#define MEOS_GEOM_TOLERANCE 1e-12

/**
 * @brief The points that define an arc of a geometry, the doubles it holds
 */
typedef struct
{
  double s[2];       /**< Start */
  double m[2];       /**< Middle, not read for a half circle */
  double e[2];       /**< End */
  bool half;         /**< The half of the circle on the diameter from the start
                          to the end that runs counterclockwise between them */
  double cx, cy, r;  /**< Its circle in doubles (#exact_arc_bound) */
  double err;        /**< How far that circle may lie from the exact one, or
                          negative where it is not read */
} ExactArc;

/**
 * @brief A point where a common tangent of two circles touches one of them,
 * which no double holds in general: what defines it, exactly
 * @details With @p along nonzero, which two circles of one radius r alone
 * carry, the point lies past that one by r along the line of the centres:
 * Ck + r (along d + side rot(d)) / |d|, d = C2 - C1, a corner of the square
 * cap of a buffer, where its offset meets the tangent across the end
 *
 * With @p arc given, it is instead the point where the offset of that input
 * arc ends: the arc's points fix its circle, of centre C, and the point lies
 * on the circle of radius r1 about its start (@p k 0) or its end (@p k 1), on
 * the line through C, away from C for @p side 1 and toward it for -1: the end
 * of the arc of radius R + side r1 about C. With @p k 2 it is C itself, the
 * apex of the strip of an arc no larger than the distance. No double holds it
 * in general.
 * The arc is held out of line, as an edge holds its tangent points, so that
 * a point where a tangent touches a circle keeps its size
 */
typedef struct
{
  double c1x, c1y, r1;           /**< The first circle */
  double c2x, c2y, r2;           /**< The second circle */
  int8_t side;                   /**< 1 for the tangent on the left of the
                                      first centre to the second, -1 for the
                                      one on its right */
  int8_t k;                      /**< 0 for the point on the first circle, 1
                                      for the one on the second; for the end
                                      of the offset of an arc, 0 its start, 1
                                      its end and 2 the centre of the arc */
  int8_t along;                  /**< 0 for the point on the circle, 1 or -1
                                      for the one past it by the radius along
                                      C2 - C1 or C1 - C2; for the end of the
                                      offset of an arc, along the tangent of
                                      its circle there, counterclockwise or
                                      clockwise */
  const ExactArc *arc;           /**< The input arc whose offset ends at the
                                      point, NULL for a point where a tangent
                                      touches a circle @nullable */
  const struct ExactMitre *mitre; /**< The mitre join whose corner the point
                                      is, NULL for a point where a tangent
                                      touches a circle: the other members
                                      are then those of the point where the
                                      offset the corner ends or starts
                                      touches the circle about the vertex,
                                      which fix its line (#ExactMitre)
                                      @nullable */
} TangentPoint;

/* The x of the centre of the circle a point where a tangent touches a
 * circle lies on: the first circle's for @p k 0, the second's for 1, as
 * #arr_circle_xival reads the centre of an arc */
static inline double
tangent_point_xcentre(const TangentPoint *tp)
{
  return tp->k ? tp->c2x : tp->c1x;
}

/* The y of the centre of the circle a tangent point lies on
 * (#tangent_point_xcentre) */
static inline double
tangent_point_ycentre(const TangentPoint *tp)
{
  return tp->k ? tp->c2y : tp->c1y;
}

/* Whether two tangents of pairs of circles of one radius, not zero, touch one
 * circle, neither past it nor at the corner of a mitre join nor at the end of
 * the offset of an arc */
static inline bool
tangents_one_circle(const TangentPoint *a, const TangentPoint *b)
{
  return ! a->mitre && ! b->mitre && ! a->arc && ! b->arc && ! a->along &&
    ! b->along && a->r1 == a->r2 && b->r1 == b->r2 && a->r1 == b->r1 &&
    a->r1 != 0.0 && tangent_point_xcentre(a) == tangent_point_xcentre(b) &&
    tangent_point_ycentre(a) == tangent_point_ycentre(b);
}

/* How the corner of a mitre join is cut (#ExactMitre). The predicate of
 * #mitre_corner_kind keeps 2 for a sign it does not tell (#dyadic_pred_run),
 * which no kind takes */
typedef enum
{
  MITRE_POINT = 0,   /**< The crossing of the two offsets */
  MITRE_CUT = 1,     /**< The two points where the line square to the
                          bisector at the limit times the distance from the
                          vertex cuts the two offsets */
  MITRE_BEVEL = 3    /**< The chord between the two offsets, where the cut
                          falls behind it, as GEOS writes it */
} MitreKind;

/**
 * @brief The corner of a mitre join where a ring turns away from its
 * offsets at a vertex V, the corner piece reaching the crossing of the two
 * offsets while it lies within the limit times the distance r of V, and
 * else cut by the line square to the bisector at that distance from V, as
 * GEOS cuts it
 * @details With d1 = V - A and d2 = C - V the edges arriving from A and
 * leaving to C, of lengths rho1 and rho2, and their offsets on the right
 * through V + r n1 and V + r n2, n = (dy, -dx) / rho, the crossing is
 * V + r (n1 + n2) / (1 + n1 . n2), and the cut meets the first offset past
 * V + r n1 by s = r (L R - rho1 rho2 - d1 . d2) / (d1 x d2) along it and the
 * second before V + r n2 by as much, R = sqrt(2 rho1 rho2 (rho1 rho2 +
 * d1 . d2)), L the limit: R / (rho1 rho2) is |n1 + n2| (#mitre_corner_kind)
 */
typedef struct ExactMitre
{
  const TangentPoint *in;   /**< The point where the offset of the edge
                                 arriving touches the circle about V */
  const TangentPoint *out;  /**< The point where the offset of the edge
                                 leaving touches it */
  double limit;             /**< The limit */
  MitreKind kind;           /**< How the corner is cut */
} ExactMitre;

/* The numbers of a tower of square roots Q(sqrt h_1)(sqrt h_2) ... (the
 * section of geo_funcs.c that computes in it): a number of k roots is
 * a + b sqrt(h_k), held as the 2^k coefficients of the products of the
 * roots, each a value of a #DyadicCtx. Two points of the cuts of two mitre
 * joins hold six, three each (#tower_point_mitre) */
#define TOWER_MAXDEPTH 6
#define TOWER_SIZE (1 << TOWER_MAXDEPTH)

/* A number of a tower, its coefficients by the products of the roots */
typedef struct
{
  DyadicX c[TOWER_SIZE];
} TowerNum;

/* A tower: the numbers whose square roots it adds, h[i] a number of the i
 * roots below it */
typedef struct
{
  int depth;
  TowerNum h[TOWER_MAXDEPTH];
  const TangentPoint *key[TOWER_MAXDEPTH]; /**< For a root of the tangent of
                            two circles, a point of it, which tells the root
                            of another tangent of the same two circles without
                            arithmetic; NULL for any other root */
} Tower;

extern bool tower_zero_k(const DyadicCtx *ctx, const DyadicX *x, int k);
extern void tower_support_circle(DyadicCtx *ctx, const POINT2D *p, int n,
  DyadicX *cx, DyadicX *cy, DyadicX *w, DyadicX *r2);
extern void tower_set(DyadicCtx *ctx, DyadicX v, int k, DyadicX *out);
extern void tower_add_k(DyadicCtx *ctx, const DyadicX *x, const DyadicX *y,
  int k, DyadicX *out);
extern void tower_sub_k(DyadicCtx *ctx, const DyadicX *x, const DyadicX *y,
  int k, DyadicX *out);
extern void tower_mul_k(DyadicCtx *ctx, const Tower *t, const DyadicX *x,
  const DyadicX *y, int k, DyadicX *out);
extern void tower_pow_k(DyadicCtx *ctx, const Tower *t, const DyadicX *x,
  int64 n, int k, DyadicX *out);

/* What fixes an end of a piece of an edge of a union, that no double holds
 * where another edge cuts the edge there (#MeetPoint) */
typedef enum
{
  EDGE_CUT_ROUNDED,     /**< The coordinates of the piece alone */
  EDGE_CUT_VERTEX,      /**< An input vertex, in p[0] and p[1] */
  EDGE_CUT_SEGARC,      /**< The meeting of a segment and an arc
                             (#MEET_SEGARC) */
  EDGE_CUT_ARCARC       /**< The meeting of two arcs (#MEET_ARCARC) */
} EdgeCutKind;

typedef struct
{
  EdgeCutKind kind;
  int sigma;            /**< The root the meeting is */
  bool smaller;         /**< Whether it is the first of the two along the
                             segment */
  bool diameter;        /**< The arc cutting the edge is one of the circle on
                             the diameter of its ends */
  double p[6];          /**< The edge cutting the other one: the ends of a
                             segment, or the start, the middle and the end
                             of an arc */
} EdgeCut;

/**
 * @brief Structure keeping the fields of an edge that a segment does not hold
 */
typedef struct
{
  double cx, cy, radius;         /**< Arc center and radius (an arc only) */
  double theta0, theta1;         /**< Arc start/end angles (an arc only) */
  bool ccw;                      /**< Arc traversed counterclockwise */
  bool kept;                     /**< The record lies in a block its caller
                                      keeps until the edges are released
                                      (#edge_ext_new), so an edge does not
                                      release it */
  double sx, sy, mx, my, ex, ey; /**< Input points fixing the circle of an arc
                                      (an arc only): its start, middle and end,
                                      or the ends of its diameter in (sx,sy)
                                      and (ex,ey). For a segment @p cut from
                                      an input one, the ends of that segment
                                      in (sx,sy) and (ex,ey), which fix its
                                      line */
  bool diameter;                 /**< The circle of an arc is the one on the
                                      diameter from (sx,sy) to (ex,ey) */
  bool centred;                  /**< The arc is the whole circle of centre
                                      (cx,cy) and radius @p radius, these
                                      doubles exactly, which no input point
                                      fixes: its ends are the point of the
                                      circle furthest along -x, rounded once,
                                      and it holds no (sx,sy), (mx,my) or
                                      (ex,ey) (#edges_add_circle) */
  bool offset;                   /**< The arc is the offset by @p radius of
                                      an input arc, between its ends @p from
                                      and @p to (#TangentPoint, member
                                      radial), which carry the three input
                                      points fixing the circle of that arc:
                                      the arc about its centre of radius
                                      R + side radius, side that of its ends,
                                      in the sense @p ccw. It is a centred
                                      arc whose doubles do not hold its
                                      circle: @p centred is set, (cx,cy)
                                      hold its centre rounded once and
                                      @p radius the distance, the input arc
                                      is (sx,sy), (mx,my), (ex,ey) and its
                                      side @p side, so every exact question
                                      reads its circle in a tower from them
                                      (#edges_add_offset_arc) */
  int side;                      /**< For an offset, 1 where its radius is
                                      that of the input arc plus the
                                      distance, -1 where minus it */
  double err;                    /**< For an offset, a bound on how far each
                                      of (cx,cy) lies from the centre of the
                                      input arc, an infinity where there is
                                      none (#edges_add_offset_arc) */
  const TangentPoint *from, *to; /**< For a segment whose ends are points
                                      where tangents touch circles, which no
                                      double holds, those points, (x1,y1) and
                                      (x2,y2) holding them rounded once; NULL
                                      for an edge whose ends are its doubles
                                      (#edges_add_tangent_segment). For a
                                      centred arc, the points of its circle
                                      it runs between, the arc then being
                                      the part of the circle from @p from to
                                      @p to in the sense it turns, or NULL
                                      for the whole circle
                                      (#edges_add_tangent_arc) @nullable */
  bool cut;                      /**< A segment is a piece of the input
                                      segment from (sx,sy) to (ex,ey), an end
                                      of it constructed on that segment and
                                      rounded once, so off its line
                                      (#relate_union_edges); false for one
                                      whose ends are input vertices */
  bool crossed[2];               /**< For a segment @p cut, its start [0] or
                                      its end [1] is where the input segment
                                      @p crosser crosses the one from (sx,sy)
                                      to (ex,ey), a point no double holds;
                                      false where that end is the point its
                                      coordinates hold */
  bool second;                   /**< The piece of an arc of a whole circle is
                                      one of its second half, from (ex,ey) to
                                      (sx,sy) */
  bool hulled;                   /**< @p hull holds every point of the arc
                                      (#arc_hull_box), set where the arc is
                                      built from its input points
                                      (#emit_arc_edge) */
  /* The members from here on hold what another one states they hold, and an
   * edge is given a record without them set (#edge_ext_attach) */
  double crosser[2][4];          /**< The input segment crossing a segment
                                      @p cut at an end @p crossed, as x1, y1,
                                      x2, y2 */
  EdgeCut met[2];                /**< What fixes the start and the end of a
                                      piece of an edge of a union that an arc
                                      cuts, or that is one of an arc
                                      (#relate_union_end_cut) */
  double hull[4];                /**< Where @p hulled, a box holding every
                                      point of the arc, its bounds rounded
                                      outwards: xmin, ymin, xmax, ymax */
} EdgeExt;

/**
 * @brief Structure keeping a geometry edge
 */
typedef struct
{
  double x1, y1, x2, y2;         /**< Coordinates of the start/end 2D points */
  double xmin, ymin, xmax, ymax; /**< Precomputed bounding box of the edge */
  double dx, dy, length;         /**< Precomputed dx, dy, and length */
  double tol;                    /**< Precomputed #coordinate_rounding of the
                                      edge, which its own coordinates fix */
  EdgeExt *ext;                  /**< #EDGE_NO_EXT for a segment whose
                                      fields are all above */
  EdgeType etype;                /**< Edge type */
} Edge;

/* The record of a plain segment: one shared, read-only record whose fields
 * are all zero, which a segment points to rather than holding its own */
extern const EdgeExt EDGE_EXT_NONE;
#define EDGE_NO_EXT ((EdgeExt *) &EDGE_EXT_NONE)
/* The initializer of an edge that is a plain segment until a record is
 * attached to it, every field zero but its record, the shared one */
#define EDGE_SEGMENT_INIT {.ext = EDGE_NO_EXT}

/**
 * @brief The events of the distance of a point moving along a segment to an
 * edge, the fractions of the segment at which that distance may turn
 * (#point_motion_edge_event)
 */
typedef enum
{
  EDGE_EVENT_NEAR_START,  /**< Closest approach to the first end */
  EDGE_EVENT_NEAR_END,    /**< Closest approach to the second end */
  EDGE_EVENT_LINE,        /**< Crossing of the line of the edge */
  EDGE_EVENT_FOOT_START,  /**< Foot of the point over the first end */
  EDGE_EVENT_FOOT_END,    /**< Foot of the point over the second end */
} EdgeEvent;

/**
 * @brief Where an exact reading of a point moving along a segment is taken:
 * at the integer timestamp @p t, or, where @p e is not NULL, at the event
 * @p which of its distance to the edge @p e (#point_motion_edge_event)
 */
typedef struct
{
  const Edge *e;        /**< Edge of the event, NULL for a timestamp @nullable */
  EdgeEvent which;      /**< Event */
  TimestampTz s0, s1;   /**< Timestamps of the ends of the segment */
  TimestampTz t;        /**< Timestamp read where @p e is NULL */
} MotionAt;

/** Most periods one edge gives #motion_edges_dwithin_periods: an arc gives
 * one for each of its ends and three on each of the two parts its wedge
 * may take of a segment, where its quartic is not positive */
#define MOTION_EDGE_PERIODS 8

/**
 * @brief The edges of a geometry as #motion_edges_dwithin_periods reads them,
 * described once for every segment of a motion (#motion_edges_init)
 */
typedef struct
{
  const Edge *const *edges;     /**< Edges of the geometry */
  int nedges;                   /**< Number of edges */
  const int *face;              /**< Face each edge bounds, in the order of
                                     @p edges, or -1 for an edge bounding no
                                     area; NULL when the region edges bound
                                     one face @nullable */
  int nfaces;                   /**< Number of faces */
  bool region;                  /**< An edge bounds an area */
  double rx0, rx1, ry0, ry1;    /**< Box of the region edges */
} MotionEdges;

/**
 * @brief Enumeration defining the intersection types 
 */
typedef enum
{
  INTERSECT_NONE = 0,
  INTERSECT_POINT,
  INTERSECT_OVERLAP
} IntersectType;

/**
 * @brief Structure keeping an intersection result
 */
typedef struct
{
  IntersectType type;  /**< Intersection type */
  double t0;           /**< Always valid if type != NONE */
  double t1;           /**< Only valid for OVERLAP */
} IntersectResult;

/**
 * @brief Index over the boxes of an edge array, answering which edges a box
 * meets
 * @details The edges stand in order of the bottom of their box and of its
 * left, and a box meets an edge where the edge's box overlaps it, closed on
 * both axes, as an R-tree of the same boxes answers. A query wider than it is
 * tall reads the edges in order of their bottom from the bottom of the query
 * less the height of the tallest of them; a taller one reads them in order of
 * their left. An edge far taller, or far wider, than the rest is kept apart
 * and read by every query along that axis, so that one long edge does not
 * widen the reading of all the others
 */
typedef struct
{
  int nedges;       /**< Number of edges the index holds */
  uint32_t *byy;    /**< Edges in order of the bottom of their box */
  double *ylo;      /**< That bottom, in the same order */
  int nbyy;         /**< Number of edges in @p byy */
  double tallest;   /**< Greatest height of an edge in @p byy */
  uint32_t *tall;   /**< Edges too tall for @p byy, read by every query */
  int ntall;        /**< Number of edges in @p tall */
  uint32_t *byx;    /**< Edges in order of the left of their box */
  double *xlo;      /**< That left, in the same order */
  int nbyx;         /**< Number of edges in @p byx */
  double widest;    /**< Greatest width of an edge in @p byx */
  uint32_t *wide;   /**< Edges too wide for @p byx, read by every query */
  int nwide;        /**< Number of edges in @p wide */
} EdgeIndex;

extern EdgeIndex *edge_index_make(Edge **edges, int nedges);
extern size_t edge_index_size(const EdgeIndex *index);
extern void edge_index_free(EdgeIndex *index);
extern int edge_index_query(const EdgeIndex *index, Edge **edges,
  double xmin, double xmax, double ymin, double ymax, MeosArray *result);

/*****************************************************************************/

/**
 * @brief Return an angle brought into the interval [0, 2*pi)
 */
static inline double
angle_normalize(double a)
{
  double r = fmod(a, 2 * M_PI);
  if (r < 0)
    r += 2 * M_PI;
  return r;
}

/**
 * @brief Return a hash of the coordinates of a point, read as the bits they
 * are, so that equal points have one hash
 * @details The two zeroes are one coordinate whose bits differ by the sign,
 * so the negative one is hashed as the positive. The bits are what is
 * corrected: the two doubles compare equal already, so a comparison between
 * them can express nothing
 */
static inline uint32_t
point_coords_hash(double x, double y)
{
  uint64 hx, hy;
  memcpy(&hx, &x, sizeof(uint64));
  memcpy(&hy, &y, sizeof(uint64));
  if (hx == UINT64CONST(0x8000000000000000)) hx = 0;
  if (hy == UINT64CONST(0x8000000000000000)) hy = 0;
  uint64 h = hx * UINT64CONST(0x9E3779B97F4A7C15) ^
    hy * UINT64CONST(0xC2B2AE3D27D4EB4F);
  h ^= h >> 29;
  h *= UINT64CONST(0xBF58476D1CE4E5B9);
  h ^= h >> 32;
  return (uint32_t) h;
}

/**
 * @brief Return the side of its chord from (sx,sy) to (ex,ey) an arc bulges
 * to, decided exactly: 1 on the left, -1 on the right
 * @details An arc given by three points bulges to the side its middle stands
 * on (#cross_product_sign); half of a whole circle, to the right of its
 * diameter turning counterclockwise and to the left turning clockwise. The
 * second half of a whole circle is read from its own start
 * (#arcseg_answered_arc). A point of the circle other than an end lies on
 * the arc exactly where it stands on this side of the chord
 * @param[in] e Arc edge, not centred
 */
static inline int
arc_chord_side(const Edge *e)
{
  if (e->ext->diameter)
    return e->ext->ccw ? -1 : 1;
  return cross_product_sign(e->ext->sx, e->ext->sy, e->ext->ex, e->ext->ey, e->ext->sx, e->ext->sy, e->ext->mx,
    e->ext->my);
}

/**
 * @brief Return true where an arc turns counterclockwise, decided exactly
 * @details An arc turns counterclockwise exactly where it bulges to the
 * right of its chord (#arc_chord_side); a centred arc, the whole circle,
 * carries its sense
 * @param[in] e Arc edge
 */
static inline bool
arc_turns_ccw(const Edge *e)
{
  return e->ext->centred ? e->ext->ccw : arc_chord_side(e) < 0;
}

/**
 * @brief Return the side of its chord from its start to its end an arc of
 * doubles bulges to, decided exactly: 1 on the left, -1 on the right
 * @details As #arc_chord_side reads it for an arc edge: an arc given by three
 * points bulges to the side its middle stands on (#cross_product_sign), and
 * a half circle, which runs counterclockwise, to the right of its chord
 * @param[in] arc Arc: a half circle, or three points; 0 where these lie on
 * one line
 */
static inline int
exact_arc_chord_side(const ExactArc *arc)
{
  if (arc->half)
    return -1;
  return cross_product_sign(arc->s[0], arc->s[1], arc->e[0], arc->e[1],
    arc->s[0], arc->s[1], arc->m[0], arc->m[1]);
}

/*****************************************************************************/

extern LWGEOM *meos_oriented_envelope(const LWGEOM *geom);
extern LWGEOM *meos_areal_union(const LWGEOM *geom);
extern bool areal_add_weighted_edges(const LWGEOM *geom, int32_t unit,
  bool flat, const MeosArray *known, MeosArray *edges, MeosArray *weights,
  int32_t *members);
extern void edges_add_half_circles(MeosArray *edges, const POINT2D *a,
  const POINT2D *m);
extern LWGEOM *meos_disc_sweep_union(const POINT2D *centres,
  const double *radii, const bool *link, int count, int32_t srid);
extern LWGEOM *meos_areal_intersection(const LWGEOM *geom1,
  const LWGEOM *geom2);
extern LWGEOM *meos_areal_difference(const LWGEOM *geom1,
  const LWGEOM *geom2);
extern LWGEOM *meos_linear_union(const LWGEOM *geom);
extern LWGEOM *meos_centroid(const LWGEOM *geom);
extern LWGEOM *meos_unary_union(const LWGEOM *geom);
extern double meos_area(const LWGEOM *geom);
/**
 * @brief Function called on each point array of a geometry by
 * #geom_ptarrays_walk
 */
typedef void (*LwPtarrayFn)(POINTARRAY *pa, void *arg);

extern void geom_ptarrays_walk(const LWGEOM *geom, LwPtarrayFn fn, void *arg);
extern int geom_members(const LWGEOM *geom, int n, const LWGEOM **members);
extern LWGEOM *meos_lift_ordinates(const LWGEOM *geom, const LWGEOM **geoms,
  int count);
extern bool meos_is_simple(const LWGEOM *geom, bool *result);
extern bool meos_relate(const LWGEOM *g1, const LWGEOM *g2, char result[10]);
extern bool meos_relate_pattern(const LWGEOM *g1, const LWGEOM *g2,
  const char *pattern, bool *result);
extern bool meos_spatialrel(const LWGEOM *g1, const LWGEOM *g2, spatialRel rel,
  bool *result);
extern bool relate_is_areal(const LWGEOM *geom);
extern bool relate_is_one_point(const LWGEOM *geom);
extern bool relate_reads_union(const LWGEOM *geom);
extern bool relate_members_apart(const LWGEOM *geom);
extern bool geom_boundary_own(const LWGEOM *geom);
extern bool geom_area_line_strata(const GSERIALIZED *gs, GSERIALIZED **area,
  GSERIALIZED **line);
extern MeosArray *geom_union_boundary_edges(const LWGEOM *geom,
  const LWGEOM *flat);
extern void union_pieces_motion_periods(const double *c0, const double *c1,
  Edge *const *pieces, int count, int64 D, TimestampTz lower,
  MeosArray *periods);
extern void arc_edge_input_circle(Edge *e);
extern void edge_disk_circle(const double *p, double r, Edge *c,
  EdgeExt *ext);
extern bool relate_members_apart_within(const LWGEOM *geom,
  int64 budget);
extern int offset_x_cmp(double x, double o, double p);
extern double segment_construction_bound(double a, double b);
extern bool segment_meets_point_box(double ax, double ay, double bx,
  double by, double px, double py, double ex, double ey);
extern int64 segment_edge_cross_offset(double x0, double y0, double x1,
  double y1, int64 D, double ax, double ay, double oa, double bx, double by,
  double ob, bool *whole);
extern int64 segment_grid_line_cross_offset(double x0, double y0, double x1,
  double y1, int64 D, const double *gt, int axis, double k, bool *whole);
extern int grid_line_side(double x, double y, const double *gt, int axis,
  double k);
extern int segment_edge_cross_cmp(double x0, double y0, double x1, double y1,
  double ax, double ay, double oa, double bx, double by, double ob,
  double cx, double cy, double oc, double dx, double dy, double od);
extern int point_in_ring_offset_exact(const double *x, const double *y,
  const double *xoff, int n, double px, double py);
extern double cross_product_exact(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy);
extern int point_within_distance_sign_exact(double px, double py, double qx,
  double qy, double d);
extern int point_distance_square_sum_sign(const double *p, const double *q,
  const double *t, int nt);
extern double point_distance_exact(const double *p, const double *q,
  int ndims);
extern double point_distance_offset_exact(const double *p, const double *q,
  int ndims, double r);
extern double point_distance_offset_sum_exact(const double *p,
  const double *q, int ndims, double r1, double r2);
extern bool point_segment_nearest_microsecond(const double *p, const double *a,
  const double *b, int ndims, TimestampTz lower, TimestampTz upper,
  TimestampTz *t);
extern void point_segment_shortestline_exact(const double *c, double r,
  const double *a, const double *b, double *sx, double *sy, double *ex,
  double *ey);
extern void linesegm_crossing_exact(const double *a, const double *b,
  const double *c, const double *d, double *x, double *y);
extern double point_segment_distance_offset_exact(const double *p,
  const double *a, const double *b, int ndims, double r);

extern void exact_arc_bound(ExactArc *arc, double box[4]);
extern void exact_arc_from_edge(const Edge *e, ExactArc *arc);
extern void exact_arc_set(ExactArc *arc, const double *s, const double *m,
  const double *e, double box[4]);
extern bool exact_arc_chord_box(const double *s, const double *m,
  const double *e, double box[4]);

extern bool arc_within_exact(const double *a, const double *b,
  const ExactArc *arc, double dist);
extern double arc_distance_offset_exact(const double *a, const double *b,
  const Edge *e, double r, double est);
extern bool arc_distance_offset_lower(const double *a, const double *b,
  const Edge *e, double r, double *lo);
extern bool arcarc_within_exact(const ExactArc *p, const ExactArc *q,
  double dist);
extern double arc_distance_exact(const double *a, const double *b,
  const ExactArc *arc);
extern bool arc_distance_lower(const double *a, const double *b,
  const ExactArc *arc, double *lo);
extern bool arcarc_distance_lower(const ExactArc *p, const ExactArc *q,
  double *lo);
extern double arcarc_distance_exact(const ExactArc *p, const ExactArc *q);
extern bool point_segm_ray_parity(const double *p, const double *a,
  const double *b);
extern bool point_arc_ray_parity(const double *p, const ExactArc *arc);
extern int axis_offset_sign(double p, double a, double d);
extern bool plane_normal_exact(const double *a, const double *b,
  const double *c, double *n);
extern int plane_normal_offset_sign(const double *n, const double *a,
  const double *v);
extern void vector_cross_signs(const double *b0, const double *b1,
  const double *c0, const double *c1, int *sn);
extern int point_arc_offset_sign(const double *p, const Edge *e, double r);
extern bool sums_nonpositive_exact(const double *t, int n, int k);
extern bool linear_sums_nonpositive_meet_exact(const double *start,
  const double *end, int n, int k);
extern double point_arc_dist2(double px, double py, const Edge *e);
extern double point_edge_dist2(double px, double py, const Edge *e);
extern int segment_distance_square(const double *a, const double *b,
  const double *c, const double *d, int ndims);
extern double linesegm_cross_param_wide(const double *a, const double *b,
  const double *c, const double *d);
extern double point_segment_param_exact(const double *p, const double *a,
  const double *b, int ndims, double *foot);
extern void point_segment_wide_dot(DyadicWideArena *ar, const double *p,
  const double *a, const double *b, int ndims, DyadicWide **wa,
  DyadicWide **u, DyadicWide **w, const DyadicWide **N,
  const DyadicWide **D);
extern void point_rational_nearest(DyadicWideArena *ar, DyadicWide *const *a,
  DyadicWide *const *u, const DyadicWide *N, const DyadicWide *D,
  int ndims, double *out);
extern int linesegm_param_cmp(const double *a, const double *b,
  const double *p, const double *q);
extern int linesegm_param_side(const double *a, const double *b,
  const double *p, int ndims);
/**
 * @brief Return true where two points of @p ndims coordinates are the same
 * point, their coordinates compared exactly, as #point_pair_eq compares the
 * points of two pairs
 */
static inline bool
point_eq(const double *p, const double *q, int ndims)
{
  return p[0] == q[0] && p[1] == q[1] && (ndims == 2 || p[2] == q[2]);
}

/**
 * @brief Return the square of the distance of a point to a segment computed
 * in doubles, at the position of its nearest point rounded and clamped to the
 * segment, a segment of no length being its first end
 * @details It reads the differences of the coordinates first, so its root is
 * within a few units in the last place of the largest difference of the
 * exact distance. The distance searches order and pass over candidates by it
 * and answer them exactly (#point_segment_distance_offset_exact); the
 * distance of a point to an edge (#point_edge_dist2) is read from it
 * @param[in] p The point
 * @param[in] a,b The two ends of the segment
 * @param[in] ndims Number of coordinates, 2 or 3
 */
static inline double
point_segment_distance_sqr_approx(const double *p, const double *a,
  const double *b, int ndims)
{
  double u[3], w[3], l2 = 0.0, wu = 0.0;
  for (int i = 0; i < ndims; i++)
  {
    u[i] = b[i] - a[i];
    w[i] = p[i] - a[i];
    l2 += u[i] * u[i];
    wu += w[i] * u[i];
  }
  double t = (l2 > 0.0) ? wu / l2 : 0.0;
  t = (t < 0.0) ? 0.0 : ((t > 1.0) ? 1.0 : t);
  double result = 0.0;
  for (int i = 0; i < ndims; i++)
  {
    double dd = w[i] - t * u[i];
    result += dd * dd;
  }
  return result;
}

/**
 * @brief Bound in doubles the distance of a point to a segment less a radius
 * @details In two or three coordinates. With `w` the point less the start of the segment and `u` the
 * segment, the distance `D` of the point to the segment is that to the point
 * at the
 * clamped parameter `(w . u) / (u . u)`. In doubles, with `e` the unit
 * roundoff 2^-53, the differences `w` and `u` are within `e` of their values
 * in each coordinate, and `D` moves by no more than they do; the dot product
 * is within `2e |w| |u|` of its value, `3e |w| |u|` in three coordinates, so the parameter is within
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
 * @param[in] p The point
 * @param[in] a,b The two ends of the segment
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[in] r The radius, not negative
 * @param[out] lo,hi The bounds
 * @return false where a magnitude leaves the range in which every product
 * above is a normal double, which leaves the distance to the exact kernels
 */
static pg_attribute_always_inline bool
point_segment_bounds(const double *p, const double *a, const double *b,
  int ndims, double r, double *lo, double *hi)
{
  double w1 = 0.0, u1 = 0.0;
  for (int i = 0; i < ndims; i++)
  {
    w1 += fabs(p[i] - a[i]);
    u1 += fabs(b[i] - a[i]);
  }
  double m = fmax(w1, fmax(u1, r));
  if (! (m <= 0x1p480) || (m > 0.0 && m < 0x1p-480))
    return false;
  double d = sqrt(point_segment_distance_sqr_approx(p, a, b, ndims));
  double v = d - r;
  double delta = 32.0 * DBL_EPSILON * (w1 + u1 + d + r);
  *lo = v - delta;
  *hi = v + delta;
  return true;
}

/**
 * @brief Return true where the box of a segment, given by its least and
 * greatest coordinates, and the box of another segment lie farther apart than
 * the root of a bound on the squared distance, and otherwise set @p overlap
 * to whether they overlap along every coordinate
 * @details The squared gaps are summed coordinate by coordinate, each partial
 * sum a lower bound, moved down past its rounding, and a sum below 2^-900
 * passes over nothing
 * @pre No coordinate is NaN, and a box infinite along a coordinate is so on
 * both of its sides, as #exact_arc_bound sets the box of an arc whose circle
 * doubles do not read: such a box passes over nothing along it
 * (#geom_distance_seg_box)
 */
static pg_attribute_always_inline bool
geom_distance_box_beyond(const double *lo, const double *hi,
  const double *c, const double *d, int ndims, double bound, bool *overlap)
{
  double sum = 0.0;
  *overlap = true;
  for (int i = 0; i < ndims; i++)
  {
    bool less = c[i] < d[i];
    double clo = less ? c[i] : d[i], chi = less ? d[i] : c[i];
    double g;
    if (clo > hi[i])
      g = clo - hi[i];
    else if (lo[i] > chi)
      g = lo[i] - chi;
    else
      continue;
    *overlap = false;
    sum += g * g;
    double lb2 = sum * (1.0 - 0x1p-48);
    if (lb2 >= 0x1p-900 && lb2 > bound)
      return true;
  }
  return false;
}

/**
 * @brief Return a bound on the square of a distance from a bound on the
 * distance, moved up past its rounding, as #geom_distance_box_beyond reads it
 * @details An infinite bound stays infinite
 */
static inline double
geom_distance_bound_sqr(double up)
{
  return up * up * (1.0 + 0x1p-48) + 0x1p-1060;
}

/* The range of coordinates and radii where the squares and the products of a
 * double evaluation neither overflow nor underflow */
#define ARC_FILTER_MIN 0x1p-400
#define ARC_FILTER_MAX 0x1p400

/**
 * @brief Return true where the largest magnitude of the coordinates lies in
 * the range where a distance read in doubles neither overflows nor
 * underflows (#ARC_FILTER_MIN, #ARC_FILTER_MAX), setting in @p margin the
 * margin of its rounding
 */
static inline bool
geom_distance_filter(double big, double *margin)
{
  *margin = 0x1p-40 * big;
  return big >= ARC_FILTER_MIN && big <= ARC_FILTER_MAX;
}

/**
 * @brief Set the circle on the diameter from @p a to @p b in doubles: its
 * centre the middle of the two points and its radius half their distance
 * @details Each rounds by a few epsilon of the magnitude of the points where
 * they lie in the range of #geom_distance_filter (#exact_arc_chord_box)
 */
static inline void
diameter_circle(const double *a, const double *b, double *cx, double *cy,
  double *r)
{
  *cx = (a[0] + b[0]) / 2.0;
  *cy = (a[1] + b[1]) / 2.0;
  *r = hypot(b[0] - a[0], b[1] - a[1]) / 2.0;
  return;
}

/**
 * @brief Extend a box by a point, on its first @p ndims coordinates, a NaN
 * comparing false and leaving the box as it is
 * @details Every box of the distance kernel: that of an arc (#exact_arc_bound,
 * #exact_arc_chord_box), of a face, of the geometries of the distance walk
 * and of the curve model, its least coordinates at @p lo and its greatest at
 * @p hi
 */
static inline void
geom_box_extend(double *lo, double *hi, const double *v, int ndims)
{
  for (int k = 0; k < ndims; k++)
  {
    if (v[k] < lo[k])
      lo[k] = v[k];
    if (v[k] > hi[k])
      hi[k] = v[k];
  }
  return;
}

/* Return true if the boxes of a segment and of a part of a geometry lie
 * farther apart than a distance along an axis */
static inline bool
motion3d_boxes_beyond(const double *lo1, const double *hi1, const double *lo2,
  const double *hi2, double dist)
{
  for (int k = 0; k < 3; k++)
    if (lo2[k] - hi1[k] > dist || lo1[k] - hi2[k] > dist)
      return true;
  return false;
}

/**
 * @brief Read a point into the largest magnitude of a coordinate and the sum
 * of each coordinate less itself, on its first @p ndims coordinates
 * @details The largest magnitude sizes the margin of a double evaluation
 * (#geom_distance_filter), a NaN comparing false as `fmax` leaves it; a value
 * less itself is 0, or NaN where it is NaN or infinite, so a sum of 0 tells
 * that every coordinate is finite (#exact_arc_chord_box, and the distance
 * walks, whose boxes may then prune a pair)
 */
static inline void
geom_coord_scan(const double *p, int ndims, double *big, double *z)
{
  for (int k = 0; k < ndims; k++)
  {
    double m = fabs(p[k]);
    if (m > *big)
      *big = m;
    *z += p[k] - p[k];
  }
  return;
}

/**
 * @brief A candidate of a running minimum: the lower bound of its distance,
 * and the place of what the minimum reads it from among those held
 */
typedef struct
{
  double lo;                     /**< Lower bound of the distance */
  uint32_t slot;                 /**< Place of its payload */
} DistCand;

/** @brief Number of candidates a running minimum holds on the stack before
 * it holds them on the heap */
#define DIST_CANDS_STACK 32
/** @brief Largest payload of a candidate, in doubles */
#define DIST_CANDS_PAYLOAD 8

struct DistCands;
/**
 * @brief Answer exactly the candidate of payload @p payload, lowering the
 * least distance of @p s where it is less; return true where the answer of
 * the caller is then decided, which stops #dist_cands_settle
 */
typedef bool (*DistCandsAnswer)(struct DistCands *s, const void *payload);

/**
 * @brief Running minimum of a distance over candidates, each held by the
 * bounds of its distance computed in doubles and answered exactly only where
 * its lower bound reaches the least found, by the answer its caller passes
 * #dist_cands_settle
 * @details The bounds decide only which candidates are answered, never the
 * answer: the least is the least exact distance answered, and a candidate
 * whose lower bound exceeds an upper bound of the least cannot be less than
 * it. Every distance answered may be the distance of its candidate less the
 * radius @p r; the bounds are those of the distance itself. In the mode
 * #DIST_MAX it is the running maximum: every distance is held negated, its
 * bounds by #dist_cands_push and its answer by the caller's answer, so the
 * least held is the greatest distance, as liblwgeom's `DISTPTS` reads its mode
 */
typedef struct DistCands
{
  DistCand *cand;                /**< Candidates held */
  double *payload;               /**< Their payloads, @p size bytes each */
  DistCand stack[DIST_CANDS_STACK]; /**< Room for candidates on the stack */
  double pstack[DIST_CANDS_STACK * DIST_CANDS_PAYLOAD]; /**< And for their
                                      payloads */
  size_t size;                   /**< Size of a payload */
  int ncand;                     /**< Number of candidates held */
  int maxcand;                   /**< Room for candidates */
  int mode;                      /**< #DIST_MIN or #DIST_MAX */
  double r;                      /**< Radius taken off every distance */
  double minhi;                  /**< Least upper bound of the distance of a
                                      candidate */
  double best;                   /**< Least distance answered; INFINITY
                                      before the first */
} DistCands;

extern void dist_cands_free(DistCands *s);
extern void dist_cands_grow(DistCands *s);
extern void dist_cands_drop(DistCands *s);

/**
 * @brief Set up a running minimum, or maximum in the mode #DIST_MAX
 * @details Its candidates have payloads of @p size bytes, at most
 * #DIST_CANDS_PAYLOAD doubles; @p minhi seeds the least upper bound, the
 * greatest lower bound of a maximum
 * @pre The radius @p r is 0 in the mode #DIST_MAX
 */
static inline void
dist_cands_init(DistCands *s, size_t size, int mode, double r, double minhi)
{
  assert(size <= DIST_CANDS_PAYLOAD * sizeof(double));
  assert(mode == DIST_MIN || (mode == DIST_MAX && r == 0.0));
  s->cand = s->stack;
  s->payload = s->pstack;
  s->size = size;
  s->ncand = 0;
  s->maxcand = DIST_CANDS_STACK;
  s->mode = mode;
  s->r = r;
  s->minhi = mode * minhi;
  s->best = INFINITY;
  return;
}

/**
 * @brief Return a distance that the least cannot exceed: the least upper
 * bound held and the least distance answered, plus the radius rounded up
 */
static inline double
dist_cands_bound(const DistCands *s)
{
  double b = (s->r == 0.0) ? s->best : (s->best + s->r) * (1.0 + 0x1p-50);
  return ival_fmin(s->minhi, b);
}

/**
 * @brief Return the payload of the @p i-th candidate held
 */
static inline void *
dist_cands_payload(const DistCands *s, int i)
{
  return (char *) s->payload + (size_t) s->cand[i].slot * s->size;
}

/**
 * @brief Hold a candidate of lower bound @p lo and upper bound @p hi, and
 * return the room of its payload, which the caller fills
 * @details A running maximum holds the bounds negated, `-hi` below `-lo`
 */
static inline void *
dist_cands_push(DistCands *s, double lo, double hi)
{
  if (s->mode == DIST_MAX)
  {
    double t = lo;
    lo = - hi;
    hi = - t;
  }
  if (s->ncand == s->maxcand)
    dist_cands_grow(s);
  DistCand *c = &s->cand[s->ncand];
  c->lo = lo;
  c->slot = (uint32_t) s->ncand;
  s->ncand++;
  s->minhi = ival_fmin(hi, s->minhi);
  return dist_cands_payload(s, s->ncand - 1);
}

/**
 * @brief Sort the candidates of a running minimum by increasing lower bound,
 * an insertion sort keeping the order in which they were held among equal
 * bounds
 */
static inline void
dist_cands_sort(DistCands *s)
{
  DistCand *cand = s->cand;
  for (int i = 1; i < s->ncand; i++)
    for (int j = i; j > 0 && cand[j].lo < cand[j - 1].lo; j--)
    {
      DistCand t = cand[j];
      cand[j] = cand[j - 1];
      cand[j - 1] = t;
    }
  return;
}

/**
 * @brief Answer the candidates of a running minimum exactly, by increasing
 * lower bound, while their lower bound reaches an upper bound of the least,
 * the least is above @p floor and not below @p stop, and no answer decides
 * the caller's question (#DistCandsAnswer), then drop them
 * @details A candidate past the first whose lower bound exceeds that upper
 * bound is not less than the least, so the least is then the least exact
 * distance of every candidate held. A caller reading the least only above a
 * floor, zero for a distance, or only whether it is below a cut, stops
 * answering once it is decided
 */
static inline void
dist_cands_settle(DistCands *s, DistCandsAnswer answer, double stop,
  double floor)
{
  /* The bound only decreases as candidates are answered, so one whose lower
   * bound already exceeds it is never answered: it is dropped before the
   * sort, which orders only the candidates that may be read */
  dist_cands_drop(s);
  dist_cands_sort(s);
  for (int i = 0; i < s->ncand; i++)
  {
    if (! (s->best > floor) || s->best < stop ||
        s->cand[i].lo > dist_cands_bound(s) ||
        answer(s, dist_cands_payload(s, i)))
      break;
  }
  s->ncand = 0;
  return;
}

/**
 * @brief Answer exactly the distance of a point to a segment of @p ndims
 * coordinates, lowering the least distance of @p s where it is less
 * (#DistCandsAnswer)
 * @details The answer never decides its caller by itself: #dist_cands_settle
 * stops once the least reaches its floor
 */
static inline bool
dist_cands_point_segment(DistCands *s, const double *p, const double *a,
  const double *b, int ndims)
{
  double v = point_segment_distance_offset_exact(p, a, b, ndims, 0.0);
  if (v < s->best)
    s->best = v;
  return false;
}

/**
 * @brief Return the least of a settled running minimum, or the greatest of a
 * running maximum, and release it
 * @details DBL_MAX where no candidate is read, -DBL_MAX for a maximum
 */
static inline double
dist_cands_answer(DistCands *s)
{
  dist_cands_free(s);
  return s->mode * ((s->best == INFINITY) ? DBL_MAX : s->best);
}

/**
 * @brief Return the least of a running minimum, answering exactly by
 * @p answer the candidates it holds by their bounds down to a floor of 0, and
 * release it
 * @details DBL_MAX where no candidate is read
 */
static inline double
dist_cands_exact(DistCands *s, DistCandsAnswer answer)
{
  dist_cands_settle(s, answer, -INFINITY, 0.0);
  return dist_cands_answer(s);
}

/**
 * @brief A candidate of the farthest point from a segment
 */
typedef struct
{
  double p[3];                   /**< The point */
  int64 t;                       /**< Its timestamp */
  int idx;                       /**< Its place */
  double lo, hi;                 /**< Bounds of its distance */
} FarthestCand;

/**
 * @brief Candidates of the point farthest from a segment
 * @details The distance is that to the segment, or that to the point moving
 * linearly along it at the timestamp of each point; the candidates are held
 * by a running maximum (#DistCands) of their distances
 */
typedef struct
{
  DistCands t;                   /**< The running maximum, first */
  double a[3], b[3];             /**< Ends of the segment */
  int64 s0, s1;                  /**< Their timestamps, read by the
                                      synchronized distance */
  int ndims;                     /**< Number of values of a point, 1, 2 or 3 */
  bool sync;                     /**< True for the synchronized distance */
  bool found;                    /**< Whether a candidate answers the
                                      greatest */
  FarthestCand bestcand;         /**< The candidate answering it */
} FarthestCands;

extern void farthest_cands_init(FarthestCands *s, const double *a,
  const double *b, int64 s0, int64 s1, int ndims, bool sync);
extern void farthest_cands_push(FarthestCands *s, const double *p, int64 t,
  int idx);
extern int farthest_cands_settle(FarthestCands *s, double r, int *idx);

/**
 * @brief Set in @p lo and @p hi bounds of a distance read as
 * `|x| / sqrt(nn)`, from the values in doubles `est = {x, ex, nn, enn}`, each
 * within its error bound of the one it reads, and return false where it bounds
 * nothing
 * @details The distance of the lines of two segments, `|e . n| / sqrt(n . n)`
 * (#segment_interior_signs), and that of a point to the plane of three points
 * (#plane_point_distance_range). Each of the four operations forming a bound
 * errs by half a unit in the last place, which the factors `1 -+ 2^-50`
 * cover; the lower bound is below 0 where the error reaches the value
 */
static inline bool
segment_interior_bounds(const double *est, double *lo, double *hi)
{
  double x = fabs(est[0]), ex = est[1], nn = est[2], enn = est[3];
  if (! (nn - enn > 0.0) || ! isfinite(x + ex) || ! isfinite(nn + enn))
    return false;
  *lo = (x - ex) / sqrt(nn + enn) * (1.0 - 0x1p-50);
  *hi = (x + ex) / sqrt(nn - enn) * (1.0 + 0x1p-50);
  return isfinite(*hi);
}

extern bool segment_distance_range(const double *p0, const double *u,
  double a, const double *q0, const double *v, double c, int ndims,
  double big, double *lo, double *hi);
extern double segment_distance_exact(const double *a, const double *b,
  const double *c, const double *d, int ndims);
extern double segment_distance_exact_bounded(const double *a,
  const double *b, const double *c, const double *d, int ndims, double big);
extern double point_motion_nad_exact(const double *p0, const double *p1,
  int64 s0, int64 s1, const double *q0, const double *q1, int64 r0, int64 r1,
  int64 ta, int64 tb, int ndims);
extern double point_motion_edges_distance_at(const double *p0,
  const double *p1, const MotionAt *at, Edge **edges, int nedges);
extern bool point_motion_in_polygon_at(const double *p0, const double *p1,
  const MotionAt *at, Edge **edges, int nedges);
extern bool wide_frac_nearest(DyadicWideArena *ar, const WideFrac *x,
  TimestampTz lower, TimestampTz upper, TimestampTz *t);
extern bool point_motion_edge_event(const double *p0, const double *p1,
  TimestampTz s0, TimestampTz s1, const Edge *e, EdgeEvent which,
  TimestampTz *t, double *f);
extern bool translation_is_exact(const double *b, int nb, const double *p);
extern double convex_motion_nad_exact(const double *b, int nb,
  const double *p0, const double *p1, const double *g, int ng);
extern bool convex_motion_meet_exact(const double *b, int nb,
  const double *p0, const double *p1, const double *g, int ng);
extern int point_in_rings_exact(const POINT2D *pt, POINTARRAY * const *rings,
  uint32_t nrings);
extern int translated_point_in_rings_exact(double px, double py, double tx,
  double ty, POINTARRAY * const *rings, uint32_t nrings);
extern int point_motion_dwithin_exact(const double *p0, const double *p1,
  int64 s0, int64 s1, const double *q0, const double *q1, int64 r0, int64 r1,
  int64 ta, int64 tb, int ndims, double d, bool ever);
extern double point_motion_nad_approx(const double *p0, const double *p1,
  int64 s0, int64 s1, const double *q0, const double *q1, int64 r0, int64 r1,
  int64 ta, int64 tb, int ndims);
extern bool point_motion_nad_exceeds(const double *p0, const double *p1,
  int64 s0, int64 s1, const double *q0, const double *q1, int64 r0, int64 r1,
  int64 ta, int64 tb, int ndims, double d);
/**
 * @brief The sign of a quantity read at the whole microseconds of a segment,
 * -1, 0 or 1, or #GRID_SIGN_UNDECIDED where it is not decided
 */
typedef int (*GridSignFn)(const void *ctx, int64 n);
#define GRID_SIGN_UNDECIDED (-2)
extern bool grid_sign_within(const void *ctx, GridSignFn fn, int64 lo,
  int64 hi, double est, bool entering, int64 *n);
/* What the node of a within walk reads of its interval (#dwithin_walk) */
typedef enum
{
  DWITHIN_NODE_FAIL,    /**< Not decided */
  DWITHIN_NODE_NONE,    /**< No crossing in the interval */
  DWITHIN_NODE_ONE,     /**< At most one, dated from the estimate */
  DWITHIN_NODE_SPLIT,   /**< Split at the middle, of the side set */
} DWithinNode;
/* The node of a within walk over [a, b], read at its middle m: where
 * @p cross, the ends disagree and an estimate of the one crossing may be set
 * in @p est; for a split, the side of the middle, 1 within, in @p side */
typedef DWithinNode (*DWithinNodeFn)(const void *ctx, int64 a, int64 m,
  int64 b, bool cross, double *est, int *side);
/* A within walk: its operands, its node, its within sign (#grid_sign_within)
 * and the nodes it may still read, NULL for no budget */
typedef struct
{
  const void *ctx;
  DWithinNodeFn node;
  GridSignFn sign;
  int64 *budget;
} DWithinWalker;
extern bool dwithin_walk(const DWithinWalker *w, int64 a, int64 b, bool wa,
  bool wb, int64 *dated, bool *after, int *count, int maxcross);
extern int point_motion_dwithin_period_exact(const double *a0,
  const double *a1, const double *b0, const double *b1, int ndims,
  double ra0, double ra1, double rb0, double rb1, double d, int64 D,
  int64 *n1, int64 *n2);
extern void motion_edges_init(MotionEdges *me, const Edge *const *edges,
  int nedges, const int *face, int nfaces);
extern void motion_edges_reach_box(const double *c0, const double *c1,
  double r0, double r1, double d, double *box);
extern int motion_edges_reach_search(const RTree *rtree, MeosArray *result,
  int32 srid, const double *c0, const double *c1, double r0, double r1,
  double d);
extern int motion_edges_dwithin_periods(const double *c0, const double *c1,
  double r0, double r1, const MotionEdges *me, const Edge *const *cand,
  int ncand, double d, int64 D, int64 *lo, int64 *hi);
extern int period_cmp(const void *a, const void *b);
/* Whether the gap of whole microseconds [n0, n1] between two within periods
 * lies in the area of a geometry, 1 or 0, -1 where it is not decided */
typedef int (*PeriodGapFn)(const void *ctx, int64 n0, int64 n1);
extern int within_periods_merge(int64 *per, int np, int64 D,
  PeriodGapFn inside, const void *ctx, int64 *lo, int64 *hi);
extern int motion_edges_always_within(const double *c0, const double *c1,
  const MotionEdges *me, const Edge *const *cand, int ncand, double d);
extern int motion_edges_ever_within(const double *c0, const double *c1,
  double r0, double r1, const MotionEdges *me, const Edge *const *cand,
  int ncand, double d, bool lower_inc, bool upper_inc);
extern int motion_edges_contacts(const double *c0, const double *c1,
  double r0, double r1, const MotionEdges *me, const Edge *const *cand,
  int ncand, int64 D, TimestampTz lower, bool first, bool points,
  int64 *out);
extern int point_motion_segm_dwithin_period_exact(const double *c0,
  const double *c1, double r0, double r1, const double *a, const double *b,
  int ndims, double d, int64 D, int64 *n1, int64 *n2);
extern int point_motion_plane_dwithin_period_exact(const double *c0,
  const double *c1, const double *a, const double *b, const double *c,
  const double *nrm, double d, int64 D, int64 *n1, int64 *n2);
extern bool point_motion_segm_crossing_nearest(const double *c0,
  const double *c1, const double *a, const double *b, int64 D,
  TimestampTz lower, int64 *m);
extern bool point_motion_plane_crossing_nearest(const double *c0,
  const double *c1, const double *a, const double *b, const double *c,
  const double *nrm, int64 D, TimestampTz lower, int64 *m);
extern int64 *point_motion_foot_periods(const double *c0, const double *c1,
  int64 D, const double *a, const double *nrm, int axis,
  POINTARRAY *const *rings, uint32_t nrings, int *count);
extern bool point_motion_face_crossed(const double *c0, const double *c1,
  const double *a, const double *b, const double *c, const double *nrm,
  int axis, POINTARRAY *const *rings, uint32_t nrings);
extern bool point_motion_face_inside(const double *c0, const double *c1,
  int64 D, int64 m, const double *a, const double *b, const double *c,
  const double *nrm, int axis, POINTARRAY *const *rings, uint32_t nrings);

/** Number of the directions of #GEOM_SOLID_RAY */
#define GEOM_SOLID_RAYS 8
extern const double GEOM_SOLID_RAY[GEOM_SOLID_RAYS][3];

/**
 * @brief Segment, point or face of a geometry in 3D as a moving point reads it
 * (#motion3d_ea_within)
 * @details Where the vertices of a face lie exactly in one plane, three of
 * them span it. Otherwise the plane is a fitted one, given by a point and a
 * normal
 */
typedef struct
{
  const double *a, *b, *c;     /**< The ends @p a and @p b of the segment,
                                    equal for a point, or three points that span
                                    the plane of the face, @p a alone being read
                                    where the plane is fitted */
  const double *nrm;           /**< Normal of the fitted plane, or NULL */
  int axis;                    /**< An axis the normal is not parallel to, the
                                    one after the axis nearest to it where the
                                    plane is fitted */
  POINTARRAY *const *rings;    /**< Rings of the face, NULL for a segment */
  uint32_t nrings;             /**< Number of rings */
  int face;                    /**< For a segment, the part of the face it is an
                                    edge of, and for a face, its number among
                                    the faces, -1 for none */
  double lo[3], hi[3];         /**< Box */
} Motion3DPart;
extern bool point_motion_solid_inside(const double *c0, const double *c1,
  int64 D, int64 m, const Motion3DPart *parts, int nparts, const double *box);
extern bool motion3d_ea_within(const double *c0, const double *c1,
  const Motion3DPart *parts, int nparts, const double *box, double d, bool ever,
  bool lower_inc, bool upper_inc);
extern bool point_motion_dwithin_at_exact(const double *a0,
  const double *a1, const double *b0, const double *b1, int ndims,
  double ra0, double ra1, double rb0, double rb1, double d, int64 D,
  int64 n);
/* Their geodetic twins, two geography point segments on the sphere or on the
 * spheroid of semi-axes a and b (tpoint_spatialfuncs.c) */
extern bool geog_motion_dwithin_at_exact(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, const double *z, double dist,
  double a, double b, int64 D, int64 n, bool *result);
extern bool geog_segm_within_position(const POINT2D *p0,
  const POINT2D *p1, const POINT2D *q, double dist, double a, double b);
extern bool geog_segms_beyond(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double dist, double a, double b);
extern int geog_motion_dwithin_crossings_exact(const POINT2D *a0,
  const POINT2D *a1, const POINT2D *b0, const POINT2D *b1, const double *z,
  double dist, double a, double b, int64 D, bool *in0, int64 *dated,
  bool *after, int maxcross);
/* Their precise tier (geo_trig.c) */
extern int geog_motion_dwithin_at_wide(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double dist, double radius, int64 D,
  int64 n);
/* Their precise tiers on the spheroid of semi-axes a and b
 * (tpoint_spatialfuncs.c, geo_trig.c) */
extern int geog_spheroid_dwithin_at_wide(const POINT2D *a0,
  const POINT2D *a1, const POINT2D *b0, const POINT2D *b1, double dist,
  double a, double b, int64 D, int64 n, int64 D1, int64 n1, double slack,
  double start);
extern int geog_height_dwithin_at_exact(const POINT4D *a0, const POINT4D *a1,
  const POINT4D *b0, const POINT4D *b1, double dist, double slack2, double a,
  double b, int64 D, int64 n, int64 D1, int64 n1);
extern int geog_motion_edge_height_sign(const POINT4D *p0, const POINT4D *p1,
  const POINT4D *a, const POINT4D *b, int64 D, int64 n);
extern int geog_motion_segm_height_period(const POINT4D *p0,
  const POINT4D *p1, const double *v0, const double *v1, const POINT4D *a,
  const POINT4D *b, const double *va, const double *vb, int64 D,
  TimestampTz lower, bool on, int64 *lo, int64 *hi);
extern bool geog_arc_z_range(double zlo, double zhi, double t, double *lo,
  double *hi);
extern int64 spheroid_sqrt_coef(int j);
extern void spheroid_series_tails(double x, double w, int J, double *t1,
  double *t3);
extern double spheroid_search_start(double start, double sb1, double cb1,
  double sb2, double cb2, double lam);
extern bool geog_spheroid_distance_at(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double a, double b, int64 D, int64 n,
  int64 D1, int64 n1, bool wide, DDBound *s);
extern int geog_spheroid_dwithin_at_dd(const POINT2D *a0,
  const POINT2D *a1, const POINT2D *b0, const POINT2D *b1, double dist,
  double a, double b, int64 D, int64 n, int64 D1, int64 n1, double slack,
  double start);
extern int geog_sphere_dwithin_at_dd(const POINT2D *a0,
  const POINT2D *a1, const POINT2D *b0, const POINT2D *b1, double dist,
  double radius, int64 D, int64 n);
/* The signs of a geography point segment against an edge of a geography: within
 * the distance of the great circle of the edge, on the side of the edge of its
 * start and of its end, the lune over which the nearest point of the edge lies
 * inside it, and on the left of that great circle */
typedef enum
{
  GEOG_EDGE_STRIP,
  GEOG_EDGE_START,
  GEOG_EDGE_END,
  GEOG_EDGE_LEFT,
} GeogEdgeSign;
extern int geog_segm_edge_sign_at_dd(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, double dist, double radius, int64 D,
  int64 n, GeogEdgeSign which);
extern int geog_segm_edge_sign_at_wide(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, double dist, double radius, int64 D,
  int64 n, GeogEdgeSign which);
/* A geography point segment against an edge of a geography
 * (tpoint_spatialfuncs.c) */
extern bool geog_motion_segm_dwithin_at_exact(const POINT2D *p0,
  const POINT2D *p1, const POINT2D *a, const POINT2D *b, const double *z,
  double dist, double sa, double sb, int64 D, int64 n, bool *result);
extern int geog_motion_segm_dwithin_crossings_exact(const POINT2D *p0,
  const POINT2D *p1, const POINT2D *a, const POINT2D *b, const double *z,
  double dist, double sa, double sb, int64 D, bool *in0, int64 *dated,
  bool *after, int maxcross);
extern bool geog_motion_segm_circle_bracket(const POINT2D *p0,
  const POINT2D *p1, const POINT2D *a, const POINT2D *b, int64 D, int64 *lo,
  int64 *hi);
extern bool geog_motion_position(const POINT2D *p0, const POINT2D *p1,
  int64 D, int64 n, POINT2D *q, double *err);
extern int geog_motion_segm_side_at(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, int64 D, int64 n);
extern int geog_motion_segm_meet_period(const POINT2D *p0,
  const POINT2D *p1, const double *v0, const double *v1, const POINT2D *a,
  const POINT2D *b, const double *va, const double *vb, bool area, int64 D,
  TimestampTz lower, int64 *lo, int64 *hi);
/* The fractions of a geography segment at which a sinusoid of the fraction
 * takes a value (tspatial_tempspatialrels.c) */
extern void geogsegm_sinusoid_roots(double a, double b, double c, double om,
  double *frac, int *nfrac);
/* Two convex bodies in rigid motion, decided on their poses (geo_trig.c) */
extern int angle_step_turns(double a0, double a1);
extern int rigid_convex_apart(const double *axy, int na,
  const double *apose0, const double *apose1, const double *bxy, int nb,
  const double *bpose0, const double *bpose1, double t0, double t1,
  double *tmeet);
extern double rigid_convex_distance(const double *axy, int na,
  const double *apose0, const double *apose1, const double *bxy, int nb,
  const double *bpose0, const double *bpose1, double t);
extern int point_motion_contains_period_exact(const double *a0,
  const double *a1, const double *b0, const double *b1, int ndims,
  double ra0, double ra1, double rb0, double rb1, bool contains, int64 D,
  int64 *n1, int64 *n2);
extern bool point_motion_contains_inside_exact(const double *a0,
  const double *a1, const double *b0, const double *b1, int ndims,
  double ra0, double ra1, double rb0, double rb1, bool contains, bool ever);
extern bool point_motion_dwithin_never(const double *c1, const double *c2,
  const double *p, int ndims, double r1, double r2, double d);
extern double point_motion_point_offset_exact(const double *c1,
  const double *c2, const double *p, int ndims, double r1, double r2);
extern bool point_motion_point_offset_bounds(const double *c1,
  const double *c2, const double *p, int ndims, double r1, double r2,
  double *lo, double *hi);
extern bool point_motion_dwithin_only_at_end(const double *a0,
  const double *a1, const double *b0, const double *b1, int ndims,
  double ra0, double ra1, double rb0, double rb1, double d, bool start);
extern int point_motion_gap_zero_exact(const double *a0, const double *a1,
  const double *b0, const double *b1, int ndims, double ra0, double ra1,
  double rb0, double rb1, int *s0, int *s1);

extern bool point_on_arc_circle(const Edge *e, double qx, double qy);
extern bool point_on_arc_vertex(double x, double y, const Edge *e);
extern int arc_circle_side(const Edge *e, double qx, double qy);
extern bool arc_same_circle(const Edge *a, const Edge *b);
extern void arc_circle_filter(const Edge *e, double *ox, double *oy,
  ArcsegFilter *cx, ArcsegFilter *cy, ArcsegFilter *w, ArcsegFilter *r2);
extern int arc_centre_y_side(const Edge *e, double y);

/* Where a straight segment meets a circular arc: at the start or the end of
 * the segment, at the start or the end of the arc, or interior to both */
typedef enum
{
  ARCSEG_INTERIOR,
  ARCSEG_AT_SEGMENT_START,
  ARCSEG_AT_SEGMENT_END,
  ARCSEG_AT_ARC_START,
  ARCSEG_AT_ARC_END
} ArcsegMeetKind;

/* One meeting of a segment and an arc, and its position along the segment */
typedef struct
{
  ArcsegMeetKind kind;  /**< Where it stands */
  double t;             /**< Position along the segment, rounded once */
  int sigma;            /**< For a meeting interior to both, the root: -1 or
                             1, the sign of the derivative of the quadratic
                             there, or 0 where it is double; 0 at an end */
  bool smaller;         /**< For a meeting interior to both, the smaller of
                             the two roots along the segment */
} ArcsegMeet;

/* The meetings of a segment and an arc #arcsegm_meet_exact returns, held for a
 * second reader of the same pair */
typedef struct
{
  int n;                /**< Their number, as #arcsegm_meet_exact returns it */
  ArcsegMeet m[2];
} ArcsegMeets;

extern int arcsegm_meet_exact(double ax, double ay, double bx, double by,
  const Edge *arc, ArcsegMeet out[2]);
extern bool arcsegm_meet_point(double ax, double ay, double bx, double by,
  const Edge *arc, const ArcsegMeet *m, double *x, double *y);
extern bool arcarc_shared_point_signs(const Edge *p, const Edge *q,
  double jx, double jy, int *s1, int *sp, int *sq);
extern bool arcarc_meet_exact(const Edge *p, const Edge *q, int *meet,
  int within[2][2]);

/* The terms #arcarc_crossing_terms hands, in this order */
typedef enum
{
  ARCARC_M1X, ARCARC_M1Y, ARCARC_N1X, ARCARC_N1Y, ARCARC_D1, ARCARC_L,
  ARCARC_DX, ARCARC_DY, ARCARC_QQ, ARCARC_G, ARCARC_H, ARCARC_NTERMS
} ArcarcTerm;

extern bool arcarc_crossing_terms(const Edge *p, const Edge *q,
  double terms[ARCARC_NTERMS][2]);
/**
 * @brief Return the interval of doubles that holds one of exact values
 */
static inline Ival
ival_of_wide_interval(WideInterval a)
{
  double e0, e1;
  double lo = dyadic_wide_approx_bound(a.lo, &e0);
  double hi = dyadic_wide_approx_bound(a.hi, &e1);
  return ival_out(lo - e0, hi + e1);
}

extern bool arcarc_crossings_ival(const Edge *p, const Edge *q, Ival px[2],
  Ival py[2]);
extern int edges_turn_cmp_exact(const Edge *e1, bool ccw1, bool out1,
  const Edge *e2, bool ccw2, bool out2, double vx, double vy);
extern void edge_array_reserve(MeosArray *edges, size_t n);

/**
 * @brief Give an edge the record of the fields a plain segment does not hold
 * in @p store, every one of them zero but those that hold what another one
 * states: @p crosser where @p crossed is set, @p met beyond its kind, and
 * @p hull where @p hulled is set
 */
static inline void
edge_ext_attach(Edge *e, EdgeExt *store)
{
  memset(store, 0, offsetof(EdgeExt, crosser));
  store->met[0].kind = store->met[1].kind = EDGE_CUT_ROUNDED;
  e->ext = store;
}

/**
 * @brief Give an edge a record of the fields a plain segment does not hold,
 * set as #edge_ext_attach sets them, and return it
 * @param[in,out] e Edge
 * @param[out] store Record of a block the caller keeps until the edges are
 * released, or NULL for a record the edge owns @nullable
 */
static inline EdgeExt *
edge_ext_new(Edge *e, EdgeExt *store)
{
  if (store)
  {
    edge_ext_attach(e, store);
    store->kept = true;
  }
  else
    e->ext = palloc0(sizeof(EdgeExt));
  return e->ext;
}

extern void edge_ext_own(Edge *e);

/**
 * @brief Give an edge copied from another one its own copy, in @p store, of
 * the record of the fields a plain segment does not hold, so that it changes
 * the record without changing the other one's, the record of a plain segment
 * (#EDGE_EXT_NONE) being shared rather than copied
 */
static inline void
edge_ext_copy_into(Edge *e, EdgeExt *store)
{
  if (e->ext != EDGE_NO_EXT)
  {
    *store = *e->ext;
    store->kept = false;
    e->ext = store;
  }
}

extern void edge_ext_free(Edge *e);
extern void edges_ext_free(Edge *edges, size_t count);
extern void edge_array_add(MeosArray *edges, const Edge *e);
extern void edge_array_clear(MeosArray *edges);
extern void edge_array_destroy(MeosArray *edges);
extern size_t edge_array_ext_size(const MeosArray *edges);
extern void edges_add_segment(MeosArray *edges, const POINT2D *a,
  const POINT2D *b);
extern void edges_add_arc(MeosArray *edges, const POINT2D *a,
  const POINT2D *m, const POINT2D *b);
extern void edges_add_known_arc(MeosArray *edges, const POINT2D *a,
  const POINT2D *m, const POINT2D *b, const MeosArray *known, uint32_t *next);
extern void edges_add_circle(MeosArray *edges, double cx, double cy,
  double radius, bool ccw, EdgeExt *store);
extern int ring_area_sign(const POINTARRAY *pa);
extern bool ring_encloses_no_area(const POINTARRAY *pa);

/**
 * @brief Running sum of twice the area of the rings of a geometry, a double
 * and its compensation, with a bound on its error (#area_sum_ring)
 */
typedef struct
{
  double sum;    /**< Rounded running sum */
  double err;    /**< Compensation of the running sum */
  double bound;  /**< Bound on the error of `sum + err` */
  bool ok;       /**< False once a ring is not read in doubles */
  int unitx;     /**< Exponent of the integer unit of the X axis of every
                   ring, `INT_MIN` where each ring reads its own */
  int unity;     /**< Exponent of the integer unit of the Y axis of every
                   ring, `INT_MIN` where each ring reads its own */
  int128 isum;   /**< Exact sum on those units of the rings summed in one
                   128-bit integer (#area_sum_ring) */
} AreaSum;

extern void area_sum_init(AreaSum *acc, const GSERIALIZED *gs);
extern void area_sum_ring(AreaSum *acc, const double *c, uint32_t npoints,
  uint32_t ndims, bool hole);
extern bool area_sum_nearest(const AreaSum *acc, double *result);
extern bool geom_area_exact(const LWGEOM *geom, double *result);
extern int mec_radius_cmp(POINT2D *pts, int count, double radius);
extern int mec_radius_cmp_support(POINT2D *pts, int count, double radius,
  POINT2D *support, int *nsupport);
extern void mec_diameter(const POINT2D *a, const POINT2D *b, POINT2D *center,
  double *radius);

/* How a meeting of two edges arises, the data that place it exactly */
typedef enum
{
  MEET_VERTEX,          /**< An input vertex, at (x, y) */
  MEET_SEGSEG,          /**< Two segments p and q crossing */
  MEET_SEGARC,          /**< Segment p crossing arc q at the root sigma of
                             #arcsegm_meet_exact */
  MEET_ARCARC,          /**< Arcs p and q crossing at the meeting sigma of
                             #arcarc_meet_exact */
  MEET_ARCARC_REFLECT,  /**< Arcs p and q through the vertex (x, y),
                             crossing at its reflection across the line of
                             their centres */
  MEET_TANGENT,         /**< The point tp where a tangent touches a circle */
  MEET_LINES,           /**< Segments p and q between tangent points
                             crossing */
  MEET_LINECIRCLE,      /**< Segment p between tangent points meeting the
                             circle of the centred arc q at the root sigma
                             along it (#towerseg_meet) */
  MEET_ORIGIN           /**< The point of the circle of the centred arc p
                             furthest along -x, where the circle starts
                             (sigma 0) or ends (sigma 1), which the
                             arrangement reads before or after every other
                             point of the circle */
} MeetKind;

typedef struct
{
  MeetKind kind;
  const Edge *p, *q;
  int sigma;
  double x, y;
  const TangentPoint *tp;
} MeetPoint;

extern int meets_order_exact(const Edge *e, bool ccw, const MeetPoint *a,
  const MeetPoint *b);

/* One meeting of a segment between tangent points and another such segment
 * or a whole circle, exactly (#towerseg_meet) */
typedef struct
{
  MeetPoint m;          /**< The point */
  int end_p;            /**< 0 or 1 where it is the start or the end of the
                             segment, -1 interior to it */
  int end_q;            /**< Likewise for a second segment, -1 for a circle
                             or interior to the segment */
  int sign;             /**< For a crossing interior to both, the sign of
                             the cross product of their directions there,
                             an arc's direction being its tangent in the
                             sense it turns; 0 for a touching */
} TowerMeet;

/* The crossing interior to two segments, which @p sign, the orientation of
 * the second end of the second against the first, carries as the sign of
 * the cross product of their directions (#TowerMeet), as #towerseg_meet
 * and the arrangement's offsets of consecutive segments write it */
static inline void
towerseg_crossing_meet(TowerMeet *out, const Edge *p, const Edge *q,
  int sign)
{
  memset(out, 0, sizeof(TowerMeet));
  out->m.kind = MEET_LINES;
  out->m.p = p; out->m.q = q;
  out->end_p = out->end_q = -1;
  out->sign = sign;
  return;
}

/* Whether a segment between tangent points runs from a vertex V of the input,
 * the point of the circle of radius zero about V, which its doubles hold
 * (#TangentPoint), to where the offset of an edge from or to V touches the
 * circle of the distance about V, as a bevel join runs at a right turn
 * (#edges_add_tangent_segment): that end is V plus side r rot(d) / |d|, d the
 * edge of its pair (#tangent_point_bounds), so the segment lies on the line
 * d . (X - V) = 0. @p end asks for V at the first end (0), the second (1) or
 * either (-1); @p at receives the end at V and @p vx, @p vy its coordinates,
 * as #towerseg_crossing_meet is shared by #towerseg_meet and the
 * arrangement */
static inline bool
towerseg_vertex_spoke(const Edge *e, int end, int *at, double *vx,
  double *vy)
{
  const TangentPoint *a = e->ext->from, *b = e->ext->to;
  if (! a || ! b || (end >= 0 && (end ? b : a)->r1 != 0.0) ||
      (a->r1 == 0.0) == (b->r1 == 0.0) || a->r1 != a->r2 ||
      b->r1 != b->r2 || a->along || b->along)
    return false;
  *at = (b->r1 == 0.0) ? 1 : 0;
  const TangentPoint *v = *at ? b : a, *o = *at ? a : b;
  *vx = tangent_point_xcentre(v);
  *vy = tangent_point_ycentre(v);
  return o->r1 > 0.0 && o->side != 0 &&
    tangent_point_xcentre(o) == *vx && tangent_point_ycentre(o) == *vy;
}

extern bool tangent_ends_place(const TangentPoint *from,
  const TangentPoint *to, double pf[6], double pt[6]);
extern void tangent_point_place(const TangentPoint *tp, double p[6]);
extern int mitre_corner_kind(const TangentPoint *in, const TangentPoint *out,
  double limit);
extern void edges_add_placed_segment(MeosArray *edges,
  const TangentPoint *from, const TangentPoint *to, const double pf[6],
  const double pt[6], EdgeExt *store);
extern void edges_add_tangent_segment(MeosArray *edges,
  const TangentPoint *from, const TangentPoint *to, EdgeExt *store);
extern void edges_add_tangent_arc(MeosArray *edges, double cx, double cy,
  double radius, bool ccw, const TangentPoint *from, const TangentPoint *to,
  EdgeExt *store);
extern void edges_add_offset_arc(MeosArray *edges, bool ccw,
  const TangentPoint *from, const TangentPoint *to);
extern int towerseg_meet(const Edge *p, const Edge *q, TowerMeet out[2]);
extern int towerseg_same_line(const Edge *p, const Edge *q);
extern int tangent_sense(const TangentPoint *a, const TangentPoint *b);
extern int meets_order_tower(const Edge *e, bool ccw, const MeetPoint *a,
  const MeetPoint *b);
extern int towerseg_side(const Edge *s, double px, double py);
extern int meet_point_y_side(const MeetPoint *m, double py);
extern int meet_point_x_side(const MeetPoint *m, double ox, double d);
extern int meet_point_circle_side(const MeetPoint *m, const Edge *c,
  bool alongx, int sr);
extern int tower_circles_meet(const Edge *p, const Edge *q);
extern int tower_circles_cmp(const Edge *p, const Edge *q, bool radius);
extern int walk_turn_sign(const double *const in[3], int inarc,
  const double *const out[3], int outarc, int *dot);
extern int tower_circles_right_cmp(const Edge *p, const Edge *q);
extern int tower_arc_within_disc(const ExactArc *arc, const POINT2D *support,
  int nsupport, double radius);
extern int meets_x_cmp(const MeetPoint *a, const MeetPoint *b);
extern bool meet_point_x_sum(const MeetPoint *m, double x[2]);
extern bool tangent_point_box(const TangentPoint *tp, double x, double y,
  double box[4]);
extern bool meet_point_bounds(const MeetPoint *m, double *x, double *y,
  double box[4]);
extern int meets_same_point(const MeetPoint *a, const MeetPoint *b);
extern int edges_turn_cmp_meet(const Edge *e1, bool ccw1, bool out1,
  const Edge *e2, bool ccw2, bool out2, const MeetPoint *at);

extern int edges_turn_cmp_axis(const Edge *e1, bool ccw1, bool out1,
  const Edge *e2, bool ccw2, bool out2, const MeetPoint *at);

/* A vector given by two points the input doubles hold */
typedef struct
{
  double ax, ay, bx, by;
} DoubleVec;

/* The vector between the centres of the circles of a tangent point, or with
 * @p normal that vector turned a quarter counterclockwise, reversed where
 * @p sense is negative */
static inline DoubleVec
tangent_axis_vec(const TangentPoint *t, bool normal, int sense)
{
  DoubleVec v = normal ? (DoubleVec) {- t->c1y, t->c1x, - t->c2y, t->c2x} :
    (DoubleVec) {t->c1x, t->c1y, t->c2x, t->c2y};
  return (sense < 0) ? (DoubleVec) {v.bx, v.by, v.ax, v.ay} : v;
}

/* The signs of the components of a vector */
static inline void
double_vec_signs(DoubleVec v, int *sx, int *sy)
{
  *sx = (v.bx > v.ax) - (v.bx < v.ax);
  *sy = (v.by > v.ay) - (v.by < v.ay);
  return;
}

/* The edges of one geometry, kept so that several relationships asked about it
 * read them once. A relationship extracts the edges of both its operands, and
 * for a multi-surface — whose edges are those of the union of its members —
 * that is what the call mostly costs. A caller asking about the same geometry
 * many times, as an all-pairs walk does, holds its context and pays the
 * extraction once instead of once per pair. NULL where the geometry is one the
 * engine does not cover, which is what #meos_spatialrel answers false for */
extern MeosMemory *relate_ctx_memory(void);
extern void *relate_ctx_make(const LWGEOM *geom);
extern void relate_ctx_free(void *ctx);
extern void *relate_ctx_borrow(const GSERIALIZED *gs, void **entry,
  LWGEOM **made);
extern void relate_ctx_return(void *ctx, void *entry);
extern const LWGEOM *relate_ctx_borrow_geom(const GSERIALIZED *gs,
  void **entry, LWGEOM **made);
extern const LWGEOM *relate_ctx_borrow_kept(const GSERIALIZED *gs,
  void **entry);
extern void relate_ctx_return_geom(void *entry);
extern int sum_sign_exact(const double *t, int k);
extern void *relate_ctx_borrow_held(const GSERIALIZED *gs);
extern void *relate_ctx_cover(const void *entry);
extern void relate_ctx_keep_cover(void *entry, void *cover, size_t size,
  void (*cover_free)(void *));
extern bool meos_spatialrel_ctx(const void *ctx1, const void *ctx2,
  spatialRel rel, bool *result);
extern bool meos_relate_pattern_ctx(const void *ctx1, const void *ctx2,
  const char *pattern, bool *result);
extern bool meos_relate_ctx(const void *ctx1, const void *ctx2,
  char result[10]);
extern bool meos_relate_self_ctx(const void *ctx, char result[10]);
extern bool de9im_match(const char matrix[10], const char pattern[10]);
extern int point_in_polygon(double x, double y, Edge **edges, int nedges);
extern int point_in_polygon_vertex(double x, double y, Edge **edges,
  int nedges);
extern int point_in_polygon_index_into(double x, double y, Edge **edges,
  int nedges, const EdgeIndex *index, double xmax, double reach,
  MeosArray *results, bool vertex, const int *face, uint8 *par);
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
 * @brief Return true if a polygon ring turns the same way at every vertex,
 * which is what makes it convex
 * @details The cross product of two consecutive edges is signed by the turn
 * they make, so a ring whose turns all carry one sign is convex, and one
 * change of sign is a vertex the ring is concave at. A ring of fewer than
 * three distinct vertices bounds no area and is not convex.
 * @note Defined here so that every caller inlines it, the buffer engine
 * included, rather than reaching it through a call across files.
 */
static inline bool
geom_ring_is_convex(const POINTARRAY *pa)
{
  if (! pa || pa->npoints < 4)
    return false;
  uint32_t n = pa->npoints - 1;
  int sign = 0;
  for (uint32_t i = 0; i < n; i++)
  {
    POINT4D a, b, c;
    getPoint4d_p(pa, i, &a);
    getPoint4d_p(pa, (i + 1) % n, &b);
    getPoint4d_p(pa, (i + 2) % n, &c);
    double turn = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
    /* The tolerance liblwgeom uses for a coordinate comparison */
    if (fabs(turn) <= MEOS_GEOM_TOLERANCE)
      continue;
    int current = turn > 0.0 ? 1 : -1;
    if (sign == 0)
      sign = current;
    else if (sign != current)
      return false;
  }
  return sign != 0;
}

extern bool relate_point_on_boundary(double x, double y, Edge **edges,
  int nedges, bool vertex);
/* Reading a point question out of an index instead of the whole array, which
 * the buffer overlay asks as well: it locates a point per boundary piece
 * against each operand, so the edges are read once and the questions asked
 * through them. The threshold lives here so the two engines gate on ONE
 * number rather than on copies that can drift apart */
#define RELATE_INDEX_MIN_PAIRS 100000

/**
 * @brief An edge array together with what a question about one point needs in
 * order to read only the edges that can answer it
 * @details The index is absent below the threshold, and every function taking
 * this reads the whole array in that case, so the answer never depends on
 * whether the index was built
 */
typedef struct RelateEdges
{
  Edge **edges;   /**< Edges the array holds */
  int nedges;     /**< Number of edges */
  EdgeIndex *index; /**< Index over the edge boxes, NULL below the threshold @nullable */
  MeosArray *results; /**< Array a search of the index collects ids into,
                           made and released with the index, NULL without it @nullable */
  double xmin;    /**< Least x the edges reach */
  double xmax;    /**< Greatest x the edges reach */
  double ymin;    /**< Least y the edges reach */
  double ymax;    /**< Greatest y the edges reach */
  double tol;     /**< Widest tolerance any of the edges asks for */
  const struct RelateEdges *members; /**< For the edges of the union of the
                           members of a geometry, cut where the members meet,
                           those of the members themselves, which end at the
                           input vertices and which a point is located
                           against; NULL for any other array @nullable */
  int *face;      /**< For the edges of members, the member each one bounds,
                       NULL for any other array @nullable */
  uint8 *par;     /**< Parity of each member, zero between two locations of a
                       point; NULL with @p face @nullable */
} RelateEdges;

extern void relate_edges_init(RelateEdges *re, Edge **edges, int nedges,
  bool index);
extern void relate_edges_clear(RelateEdges *re);
extern int relate_point_in_area_index(double x, double y,
  const RelateEdges *re, bool vertex);
/* Where two arcs meet, which the buffer overlay asks as well: solving the two
 * circles and keeping the solutions both angular spans hold is one
 * computation, and an intersection the two engines place differently is a
 * defect neither of them can see from its own file */
extern int relate_arc_arc_points(const Edge *a, const Edge *b, double x[2],
  double y[2], bool *overlap);

extern int32_t srid_geodetic_default(int32_t srid, bool geodetic);
pg_nodiscard extern bool ensure_srid_is_latlong(int32_t srid);
pg_nodiscard extern bool ensure_geodetic_geo(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_not_geodetic_geo(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_geodetic(int16 flags);
pg_nodiscard extern bool ensure_not_geodetic(int16 flags);
/**
 * @brief Return true if two temporal values have the same geodetic flag
 * @details A value without X dimension states no geodetic flag
 */
static inline bool
geodetic_is_same(int16 flags1, int16 flags2)
{
  return ! MEOS_FLAGS_GET_X(flags1) || ! MEOS_FLAGS_GET_X(flags2) ||
    MEOS_FLAGS_GET_GEODETIC(flags1) == MEOS_FLAGS_GET_GEODETIC(flags2);
}

/**
 * @brief Ensure that two temporal values have the same geodetic flag
 */
pg_nodiscard static inline bool
ensure_same_geodetic(int16 flags1, int16 flags2)
{
  if (geodetic_is_same(flags1, flags2))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Operation on mixed planar and geodetic coordinates");
  return false;
}
pg_nodiscard extern bool ensure_same_geodetic_geo(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2);
pg_nodiscard extern bool ensure_srid_known(int32_t srid);
pg_nodiscard extern bool ensure_srid_valid(int32_t srid);
/**
 * @brief Return true if two values have the same SRID
 */
static inline bool
srid_is_same(int32_t srid1, int32_t srid2)
{
  return srid1 == srid2;
}

/**
 * @brief Ensure that two values have the same SRID
 */
pg_nodiscard static inline bool
ensure_same_srid(int32_t srid1, int32_t srid2)
{
  if (srid_is_same(srid1, srid2))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Operation on mixed SRID");
  return false;
}
pg_nodiscard extern bool ensure_same_srid_geoarr(const GSERIALIZED **geoms, int count);
pg_nodiscard extern bool ensure_srid_reconcile(int32_t srid1, int32_t srid2, int32_t *result);
pg_nodiscard extern bool ensure_same_dimensionality(int16 flags1, int16 flags2);
pg_nodiscard extern bool ensure_same_spatial_dimensionality(int16 flags1, int16 flags2);
pg_nodiscard extern bool ensure_has_Z_geo(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_has_not_Z_geo(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_has_M_geo(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_has_not_M_geo(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_point_type(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_line_type(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_mline_type(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_not_empty(const GSERIALIZED *gs);
pg_nodiscard extern bool ensure_finite_geo(const GSERIALIZED *gs);
extern void geo_zero_canon(GSERIALIZED *gs);
/** @brief Magnitude of a coordinate from which a difference of two can
 * leave the safe range of the distance kernels (#geom_distance2d) */
#define GEO_FAR_MAGNITUDE 0x1p1019
/** @brief Power of two by which a distance reads geometries reaching
 * #GEO_FAR_MAGNITUDE */
#define GEO_FAR_SCALE 0x1p-5
extern double geo_magnitude(const GSERIALIZED *gs);
extern double geo_walk_magnitude(const GSERIALIZED *gs, bool hasz);
extern GSERIALIZED *geo_scale_pow2(const GSERIALIZED *gs, double scale);
extern LWGEOM **lwpointarr_remove_duplicates(LWGEOM **points, int count,
  int *newcount);
extern LWGEOM *lwpointarr_make_trajectory(LWGEOM **points, int count,
  interpType interp);
pg_nodiscard extern bool ensure_valid_geo_geo(const GSERIALIZED *gs1,
  const GSERIALIZED *gs2);
extern int geopoint_cmp(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern size_t geo_sortkey_size(const GSERIALIZED *gs);
extern uint8_t *geo_sortkey_put(const GSERIALIZED *gs, uint8_t *out);
extern int geo_cmp(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern bool geo_eq(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern uint32 geo_hash(const GSERIALIZED *gs);
extern uint64 geo_hash_extended(const GSERIALIZED *gs, uint64 seed);
extern bool geopoint_eq(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern uint32 geopoint_hash(const GSERIALIZED *gs);
extern uint64 geopoint_hash_extended(const GSERIALIZED *gs, uint64 seed);
extern bool same_spatial_dimensionality(int16 flags1, int16 flags2);
extern bool mline_type(const GSERIALIZED *gs);
extern GSERIALIZED *geopoint_make(double x, double y, double z, bool hasz,
  bool geodetic, int32_t srid);
extern GSERIALIZED **geo_extract_elements(const GSERIALIZED *gs, int *count);
extern GSERIALIZED *geo_serialize(const LWGEOM *geom);
extern GSERIALIZED *geo_force2d_intl(const GSERIALIZED *gs);
extern GSERIALIZED *geo_force3d_intl(const GSERIALIZED *gs, double zvalue);
extern GSERIALIZED *geo_drop_measure_intl(const GSERIALIZED *gs);
extern GSERIALIZED *geo_force_measure_intl(const GSERIALIZED *gs,
  double mvalue);
extern bool circle_type(const GSERIALIZED *gs);
extern LWGEOM *lwcircle_make(double x, double y, double radius,
  int32_t srid);
extern GSERIALIZED *geocircle_make(double x, double y, double radius,
  int32_t srid);
extern void geom_add_edges(const LWGEOM *geom, MeosArray *edges);
extern MeosArray *geom_extract_edges(const LWGEOM *geom);
extern bool geom_every_part_bounds_area(const LWGEOM *geom);
extern RTree *build_edge_rtree(const Edge *edges, int nedges, int32_t srid);
extern bool *pointarr_find_splits(const POINT2D **points, int npoints,
  int *count);

/*****************************************************************************/

/*****************************************************************************
 * Kernels answering about the edges of a geometry
 *****************************************************************************/

/*****************************************************************************
 * Line segment intersection
 *****************************************************************************/

/**
 * @brief Return the sign of the squared distance between two points less the
 * square of a distance
 * @details The coordinates and the distance are exact rationals, so the sign
 * has one answer, and it answers whether the two points are within that
 * distance without constructing the distance between them: a square root is a
 * rounded construction, and a rounded value may not decide an answer
 * (`doc/contributing/distance_design_notes.md`). A filter gives the sign where
 * the double evaluation carries it, bounding the rounding of two squared
 * differences and a square summed together, each difference itself rounded.
 * A square that overflows makes the bound infinite, and one in the subnormal
 * range carries an absolute error the relative bound does not cover, which
 * the term `DBL_MIN` does, so both reach the exact sign. Where the filter
 * cannot tell, #point_within_distance_sign_exact decides the same quantity
 * exactly over the scaled coordinate differences
 * @note Exact for any finite coordinates and distance, as
 * #point_within_distance_sign_exact is. A negative @p d is the caller's to
 * refuse; every caller of this function validates it at its own entry
 * @return -1 where the points are nearer than the distance, 1 where they are
 * farther, 0 exactly where the distance is the one they are apart. A caller
 * reading a relationship that holds AT the distance takes 0 with -1
 */
static inline int
point_within_distance_sign(double px, double py, double qx, double qy,
  double d)
{
  double h = qx - px, v = qy - py;
  double hh = h * h, vv = v * v, dd = d * d;
  double value = (hh + vv) - dd;
  /* Three roundings reach each squared difference (the difference, its square,
   * and the sum) and two reach the square of the distance, so five bound the
   * whole; the second-order term follows the siblings above, and DBL_MIN
   * covers a square in the subnormal range */
  double bound = (5.0 + 32.0 * DBL_EPSILON) * DBL_EPSILON * (hh + vv + dd) +
    DBL_MIN;
  if (value > bound)
    return 1;
  if (value < - bound)
    return -1;
  return point_within_distance_sign_exact(px, py, qx, qy, d);
}

/**
 * @brief Return how two segments lying on one line meet, as
 * #linesegm_intersect answers it
 * @details The shared stretch runs between the positions of the ends along
 * the line, read off the coordinate the first segment advances most in and
 * oriented to grow from its start to its end, so the order of two positions
 * is the order of two input coordinates. A first segment of no length meets
 * nothing. Each end of the shared stretch is an end of one of the two
 * segments, which @p pt receives where it is given, at its position along
 * the first (#point_segment_param_exact)
 * @param[in] ax,ay,bx,by Coordinates of the points defining the first segment
 * @param[in] cx,cy,dx,dy Coordinates of the points defining the second segment
 * @param[out] pt NULL, or the point at @p t0 followed by the one at @p t1
 */
static inline IntersectResult
linesegm_intersect_collinear_at(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy, double *pt)
{
  IntersectResult res = {INTERSECT_NONE, 0, 0};
  if (ax == bx && ay == by)
    return res;
  double rx = bx - ax, ry = by - ay;
  bool alongx = fabs(rx) >= fabs(ry);
  double sgn = ((alongx ? rx : ry) > 0.0) ? 1.0 : -1.0;
  double pa = sgn * (alongx ? ax : ay), pb = sgn * (alongx ? bx : by);
  double pc = sgn * (alongx ? cx : cy), pd = sgn * (alongx ? dx : dy);
  bool cfirst = pc <= pd;
  double plo = cfirst ? pc : pd, phi = cfirst ? pd : pc;
  double lox = cfirst ? cx : dx, loy = cfirst ? cy : dy;
  double hix = cfirst ? dx : cx, hiy = cfirst ? dy : cy;
  if (plo < pa)
  {
    plo = pa; lox = ax; loy = ay;
  }
  if (phi > pb)
  {
    phi = pb; hix = bx; hiy = by;
  }
  if (plo > phi)
    return res;
  const double a[2] = { ax, ay }, b[2] = { bx, by };
  const double lo[2] = { lox, loy }, hi[2] = { hix, hiy };
  res.t0 = point_segment_param_exact(lo, a, b, 2, NULL);
  if (pt)
  {
    pt[0] = lox; pt[1] = loy;
  }
  if (plo == phi)
  {
    res.type = INTERSECT_POINT;
    return res;
  }
  res.type = INTERSECT_OVERLAP;
  res.t1 = point_segment_param_exact(hi, a, b, 2, NULL);
  if (pt)
  {
    pt[2] = hix; pt[3] = hiy;
  }
  return res;
}

/**
 * @brief Return how two segments lying on one line meet, as
 * #linesegm_intersect_collinear_at answers it without the points
 */
static inline IntersectResult
linesegm_intersect_collinear(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy)
{
  return linesegm_intersect_collinear_at(ax, ay, bx, by, cx, cy, dx, dy,
    NULL);
}

/**
 * @brief Return the intersection value obtained by computing the intersection
 * of a line segment defined by two 2D points intersects an edge
 * @details The verdict is decided on the four endpoints and is exact: whether
 * the two directions are parallel, whether the segments lie on one line and
 * whether each end lies on the line of the other segment are signs of cross
 * products of coordinate differences (#cross_product_sign), and along one
 * line the stretch the two share runs between positions compared exactly.
 * - No intersection: INTERSECT_NONE -> t0 and t1 undefined
 * - Single point: INTERSECT_POINT -> t0 in [0,1], t1 ignored
 * - Overlap segment: INTERSECT_OVERLAP -> t0 < t1 in [0,1]
 * The parameters are positions along the first segment, 0 at its start and 1
 * at its end, and read exactly 0 or 1 where the meeting is one of its ends.
 * A first segment of no length meets nothing.
 *
 * Where @p pt is given it receives the POINT each parameter stands for: an
 * end of either segment where the meeting is one, and otherwise the crossing
 * of the two, each coordinate the double nearest its exact value
 * (#linesegm_crossing_exact), so the point is the one the segments determine
 * rather than the first segment read back at a rounded parameter
 * @param[in] ax,ay,bx,by Coordinates of the points defining the first segment
 * @param[in] cx,cy,dx,dy Coordinates of the points defining the second segment
 * @param[out] pt NULL, or the point at @p t0 followed by the one at @p t1
 */
static inline IntersectResult
linesegm_intersect_at(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy, double *pt)
{
  IntersectResult res = {INTERSECT_NONE, 0, 0};
  if (ax == bx && ay == by)
    return res;
  /* The sides of the line of the first segment the ends of the second lie on.
   * On one side, the segments cannot meet. Both on it, the second segment lies
   * on the line of the first. Otherwise the two cross products these are the
   * signs of differ, and their difference is the cross product of the two
   * directions, so the directions cross */
  int oc = cross_product_sign(ax, ay, bx, by, ax, ay, cx, cy);
  int od = cross_product_sign(ax, ay, bx, by, ax, ay, dx, dy);
  if ((oc > 0 && od > 0) || (oc < 0 && od < 0))
    return res;

  if (oc == 0 && od == 0)
    return linesegm_intersect_collinear_at(ax, ay, bx, by, cx, cy, dx, dy,
      pt);

  /* Crossing directions: the segments meet where the first does not lie
   * wholly on one side of the line of the second either */
  int oa = cross_product_sign(cx, cy, dx, dy, cx, cy, ax, ay);
  int ob = cross_product_sign(cx, cy, dx, dy, cx, cy, bx, by);
  if ((oa > 0 && ob > 0) || (oa < 0 && ob < 0))
    return res;
  res.type = INTERSECT_POINT;
  double px, py;
  if (oa == 0)
  {
    res.t0 = 0.0; px = ax; py = ay;
  }
  else if (ob == 0)
  {
    res.t0 = 1.0; px = bx; py = by;
  }
  else if (oc == 0 || od == 0)
  {
    /* An end of the second segment on the first, at its position along it
     * (#point_segment_param_exact) */
    px = (oc == 0) ? cx : dx; py = (oc == 0) ? cy : dy;
    const double a[2] = { ax, ay }, b[2] = { bx, by }, p[2] = { px, py };
    res.t0 = point_segment_param_exact(p, a, b, 2, NULL);
  }
  else
  {
    const double a[2] = { ax, ay }, b[2] = { bx, by };
    const double c[2] = { cx, cy }, d[2] = { dx, dy };
    /* A crossing interior to both, whose position is a quotient of two cross
     * products, read in doubles where both are normal doubles and by
     * #linesegm_cross_param_wide otherwise */
    double rx = bx - ax, ry = by - ay, sx = dx - cx, sy = dy - cy;
    double num = (cx - ax) * sy - (cy - ay) * sx;
    double den = rx * sy - ry * sx;
    if (fabs(num) <= DBL_MAX && fabs(den) <= DBL_MAX &&
        fabs(den) >= DBL_MIN && (num == 0.0 || fabs(num) >= DBL_MIN))
    {
      double t = num / den;
      res.t0 = (t < 0.0) ? 0.0 : ((t > 1.0) ? 1.0 : t);
    }
    else
      res.t0 = linesegm_cross_param_wide(a, b, c, d);
    if (pt)
      linesegm_crossing_exact(a, b, c, d, &pt[0], &pt[1]);
    return res;
  }
  if (pt)
  {
    pt[0] = px; pt[1] = py;
  }
  return res;
}

/**
 * @brief Return the intersection value obtained by computing the intersection
 * of a line segment defined by two 2D points intersects an edge, as
 * #linesegm_intersect_at answers it without the points
 */
static inline IntersectResult
linesegm_intersect(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy)
{
  return linesegm_intersect_at(ax, ay, bx, by, cx, cy, dx, dy, NULL);
}

/*****************************************************************************
 * Circular arc intersection
 *****************************************************************************/

/**
 * @brief Return how far an angular span turns, in the sense it is traversed
 * @details The span runs from @p theta0 to @p theta1, counterclockwise when
 * @p ccw is true and clockwise otherwise
 */
static inline double
arc_span_sweep(double theta0, double theta1, bool ccw)
{
  return ccw ?
    angle_normalize(theta1 - theta0) :
    angle_normalize(theta0 - theta1);
}

/**
 * @brief Return how far an angle stands from the start of an angular span, in
 * the sense the span is traversed
 */
static inline double
arc_span_offset(double theta0, bool ccw, double phi)
{
  return ccw ?
    angle_normalize(phi - theta0) :
    angle_normalize(theta0 - phi);
}

/**
 * @brief Return true if an angle lies within an angular span
 * @details The span is traversed from @p theta0 to @p theta1, counterclockwise
 * when @p ccw is true and clockwise otherwise. Every arc question either
 * overlay asks reduces to this one, and an arc the two answer differently is a
 * defect neither of them can see from its own file
 */
static inline bool
arc_span_contains(double theta0, double theta1, bool ccw, double phi)
{
  double sweep = arc_span_sweep(theta0, theta1, ccw);
  double off = arc_span_offset(theta0, ccw, phi);
  return off <= sweep + MEOS_GEOM_TOLERANCE;
}

/**
 * @brief Return true if an angle lies within the angular span of an arc edge
 */
static inline bool
arc_contains_angle(const Edge *e, double phi)
{
  return arc_span_contains(e->ext->theta0, e->ext->theta1, e->ext->ccw, phi);
}

/**
 * @brief Return true if an arc edge reaches the direction of an axis from its
 * centre, that direction given as one of the four cardinal vectors
 * @details The extremes of an arc's box lie either at its two ends or at a
 * point of its circle whose radius points along an axis, and which of those
 * four points the arc reaches is a question about the arc's OWN ENDPOINTS:
 * whether the direction falls in the turn from the start to the end. The
 * angles #arc_span_contains reads are not those endpoints -- #emit_arc_edge
 * computes them from the endpoints with atan2, so they carry its rounding, and
 * reading them back needs a band to cover it.
 *
 * Asked of the endpoints themselves it is the sign of a cross product, which
 * every double the edge holds answers exactly and which needs no band at all.
 * A cardinal direction has one zero component, so each cross product with it
 * reduces to a single coordinate difference, and the SIGN of a difference is
 * the comparison of two doubles rather than their subtraction. The turn of the
 * arc itself is the one cross product left, which #cross_product_sign decides
 * on the same filtered-then-exact terms as every other side question here.
 * This is the shape lw_arc_calculate_gbox_cartesian_2d gives the box of a
 * circular string: an exact side, and no angle anywhere.
 *
 * The turn belongs to the arc and not to the direction, so it is read once per
 * arc into an #ArcTurn and the four directions are then answered from it.
 */
typedef struct
{
  int ux, uy;   /**< Where the start stands from the centre, along each axis */
  int vx, vy;   /**< Where the end stands from the centre, along each axis */
  int turn;     /**< The turn from the start to the end around the centre */
} ArcTurn;

/**
 * @brief Read the turn of an arc edge around its centre, in the sense the arc
 * is traversed
 * @param[in] e Arc edge
 * @param[out] t Turn the arc makes
 */
static inline void
arc_turn_read(const Edge *e, ArcTurn *t)
{
  /* Where each end stands from the centre along each axis, exactly */
  int ux = (e->x1 > e->ext->cx) - (e->x1 < e->ext->cx);
  int uy = (e->y1 > e->ext->cy) - (e->y1 < e->ext->cy);
  int vx = (e->x2 > e->ext->cx) - (e->x2 < e->ext->cx);
  int vy = (e->y2 > e->ext->cy) - (e->y2 < e->ext->cy);
  int turn = cross_product_sign(e->ext->cx, e->ext->cy, e->x1, e->y1, e->ext->cx, e->ext->cy,
    e->x2, e->y2);
  if (e->ext->ccw)
  {
    t->ux = ux; t->uy = uy; t->vx = vx; t->vy = vy; t->turn = turn;
  }
  else
  {
    /* An arc traversed clockwise from its start to its end covers what the
     * same arc traversed the other way covers from its end to its start */
    t->ux = vx; t->uy = vy; t->vx = ux; t->vy = uy; t->turn = - turn;
  }
  return;
}

/**
 * @brief Return true if an arc making a turn reaches a cardinal direction
 * @param[in] t Turn the arc makes, from #arc_turn_read
 * @param[in] wx,wy Cardinal direction, one of whose components is zero
 */
static inline bool
arc_turn_reaches(const ArcTurn *t, int wx, int wy)
{
  /* The direction seen from each end: the cross product of the start with it,
   * and of it with the end, each keeping the one component that survives */
  int su = wy ? wy * t->ux : - wx * t->uy;
  int sv = wx ? wx * t->vy : - wy * t->vx;
  int turn = t->turn;
  if (turn > 0)
    /* The arc turns through less than a half circle, so it reaches the
     * direction only by that lying after its start and before its end */
    return su >= 0 && sv >= 0;
  if (turn < 0)
    /* Through more than a half circle, where those two conditions hold
     * together outside the arc rather than inside it */
    return su >= 0 || sv >= 0;
  /* The ends stand on one line through the centre: a half circle where they
   * stand on opposite sides of it, and no extent where they stand together */
  if (t->ux == - t->vx && t->uy == - t->vy)
    return su >= 0;
  return su == 0 && sv == 0;
}

/**
 * @brief Set the bounding box of an arc edge
 * @details The box spans the two endpoints plus any of the four cardinal
 * extreme points of the circle that the arc reaches
 */
static inline void
arc_set_bbox(Edge *e)
{
  double xmin = Min(e->x1, e->x2), xmax = Max(e->x1, e->x2);
  double ymin = Min(e->y1, e->y2), ymax = Max(e->y1, e->y2);
  const int wx[4] = {1, 0, -1, 0};
  const int wy[4] = {0, 1, 0, -1};
  const double ex[4] = {e->ext->cx + e->ext->radius, e->ext->cx, e->ext->cx - e->ext->radius, e->ext->cx};
  const double ey[4] = {e->ext->cy, e->ext->cy + e->ext->radius, e->ext->cy, e->ext->cy - e->ext->radius};
  ArcTurn turn;
  arc_turn_read(e, &turn);
  for (int k = 0; k < 4; k++)
    if (arc_turn_reaches(&turn, wx[k], wy[k]))
    {
      if (ex[k] < xmin) xmin = ex[k];
      if (ex[k] > xmax) xmax = ex[k];
      if (ey[k] < ymin) ymin = ey[k];
      if (ey[k] > ymax) ymax = ey[k];
    }
  e->xmin = xmin; e->xmax = xmax; e->ymin = ymin; e->ymax = ymax;
  return;
}

/**
 * @brief Return true if a point is located on an arc edge
 */
static inline bool
point_on_arc(double px, double py, const Edge *e)
{
  /* The radial distance is read from the coordinates of the point and of the
   * centre, so what it misses by is a property of their arithmetic and not of
   * the arc: a few units in the last place of the largest of them. An absolute
   * band asks a point at a projected 6.4e6 to sit on its own circle to a
   * thousandth of what that coordinate can express, and the point the engine
   * itself places on the arc then reads as lying off it. The edge carries the
   * tolerance its own coordinates call for -- the same quantity
   * #point_on_segment reads for a straight edge */
  double d = hypot(px - e->ext->cx, py - e->ext->cy);
  if (fabs(d - e->ext->radius) > e->tol)
    return false;
  return arc_contains_angle(e, atan2(py - e->ext->cy, px - e->ext->cx));
}

/**
 * @brief Return whether a line crosses an arc at a point within the rounding
 * of an end of the arc
 * @details Such a crossing is a point the arithmetic constructs, and whether
 * its angle falls inside the span of the arc is then decided by the last bit
 * of an arctangent, which the mathematical libraries of two platforms round
 * differently. The end of the arc is an input vertex, so the side of the line
 * it stands on is a sign decided exactly (#cross_product_sign), and the arc
 * leaves that end along the tangent of its circle there: the line is crossed
 * next to the end exactly where the arc, leaving it, moves toward the line.
 * The tangent is read in the double the centre gives, and the side it turns
 * to is a sign that holds wherever the line crosses the circle rather than
 * touching it, read against the magnitudes of the two products it is the
 * difference of, which do not vanish
 * @param[in] ax,ay Coordinates of a point of the line
 * @param[in] rx,ry Direction of the line
 * @param[in] e Arc edge
 * @param[in] at_start True for the start of the arc, false for its end
 * @return 1 where the line crosses the arc next to that end, 0 where it does
 * not, -1 where the end lies on the line or the line runs along the arc there,
 * which this does not decide
 */
static inline int
arcsegm_end_crossing(double ax, double ay, double rx, double ry, const Edge *e,
  bool at_start)
{
  double sx = at_start ? e->x1 : e->x2, sy = at_start ? e->y1 : e->y2;
  int side = cross_product_sign(ax, ay, ax + rx, ay + ry, ax, ay, sx, sy);
  if (side == 0)
    return -1;
  /* The tangent in the sense the arc is traversed, turned around at its end,
   * where the arc is left by walking it backwards */
  double tx = - (sy - e->ext->cy), ty = sx - e->ext->cx;
  if (! e->ext->ccw)
  {
    tx = - tx; ty = - ty;
  }
  if (! at_start)
  {
    tx = - tx; ty = - ty;
  }
  double turn = rx * ty - ry * tx;
  if (fabs(turn) <= 4.0 * DBL_EPSILON * (fabs(rx * ty) + fabs(ry * tx)))
    return -1;
  return ((turn > 0.0) != (side > 0)) ? 1 : 0;
}

/**
 * @brief Return the trajectory parameters at which a trajectory segment
 * intersects an arc edge
 * @details Solves |A + t*R - C|^2 = r^2 for the trajectory parameter t in
 * [0,1], keeping only the roots whose point lies within the arc's angular
 * span. A straight segment meets a circle in at most two points, so the
 * result is never an overlap
 * @param[in] ax,ay Coordinates of the start of the trajectory segment
 * @param[in] rx,ry Vector of the trajectory segment
 * @param[in] e Arc edge
 * @param[out] out Accepted trajectory parameters, ordered as found
 * @return Number of accepted parameters (0, 1, or 2)
 */
static inline int
arcsegm_intersect(double ax, double ay, double rx, double ry, const Edge *e,
  double out[2])
{
  /* A segment of no length is one whose vector is zero. A bound on the square
   * of its length in length units drops every segment shorter than the square
   * root of that bound, and which segments those are depends on the scale of
   * the coordinates */
  if (rx == 0.0 && ry == 0.0)
    return 0;
  double aa = rx * rx + ry * ry;

  double wx = ax - e->ext->cx, wy = ay - e->ext->cy;
  double bb = 2 * (wx * rx + wy * ry);
  double cc = wx * wx + wy * wy - e->ext->radius * e->ext->radius;
  double disc = bb * bb - 4 * aa * cc;
  /* The discriminant is the difference of two quantities of like size, so a
   * segment touching the circle reaches zero only to their rounding. Reading
   * it against that rounding rather than against zero keeps a touch one root:
   * against zero it becomes two roots a square root of the rounding apart,
   * which is a node pair far enough apart to be taken for two, and the sliver
   * between them is not a piece of any boundary.
   * Both terms VANISH where the segment starts on the circle and runs
   * tangent to it there, which is what the offset of an edge leaving a vertex
   * does against the round cap about that vertex, so a rounding read from them
   * alone degenerates to zero and protects nothing. The quantities they are
   * differences OF do not vanish: cc subtracts two of size radius squared, and
   * bb is twice a product of size w by the segment direction */
  double eps = 1e-14 * (fabs(bb * bb) + fabs(4 * aa * cc) +
    aa * (wx * wx + wy * wy + e->ext->radius * e->ext->radius));
  if (disc < -eps)
    return 0;
  if (disc <= eps)
    disc = 0;

  double sq = sqrt(disc);
  double roots[2];
  int nroots = 0;
  roots[nroots++] = (-bb - sq) / (2 * aa);
  /* Distinct second root only when the line is not tangent, which the
   * discriminant read against its rounding above already decides */
  if (disc > 0.0)
    roots[nroots++] = (-bb + sq) / (2 * aa);

  int n = 0;
  for (int k = 0; k < nroots; k++)
  {
    double t = roots[k];
    if (t < -MEOS_GEOM_TOLERANCE || t > 1 + MEOS_GEOM_TOLERANCE)
      continue;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    double px = ax + t * rx, py = ay + t * ry;
    /* A crossing within the rounding of an end of the arc is decided by the
     * side that end stands on, where that decides it */
    int at_end = -1;
    if (fabs(px - e->x1) <= e->tol && fabs(py - e->y1) <= e->tol)
      at_end = arcsegm_end_crossing(ax, ay, rx, ry, e, true);
    else if (fabs(px - e->x2) <= e->tol && fabs(py - e->y2) <= e->tol)
      at_end = arcsegm_end_crossing(ax, ay, rx, ry, e, false);
    if (at_end >= 0 ? at_end == 1 :
        arc_contains_angle(e, atan2(py - e->ext->cy, px - e->ext->cx)))
      out[n++] = t;
  }
  return n;
}

/**
 * @brief Return where along an arc a point of it stands, as a fraction of the
 * arc's span
 * @details An arc is walked by its ANGLE, so the parameter of a point is how
 * far its direction from the centre has turned from the arc's start, over how
 * far the arc turns in all (#arc_span_sweep, #arc_span_offset). The turn is
 * read in the arc's own sense, so a clockwise arc grows its parameter
 * clockwise. It is the inverse of #arc_parameter_point. The ends of the arc
 * are input vertices: compared exactly, they answer 0 and 1 whatever angles
 * the arc holds, and a closed arc, whose ends are one point, reads its start
 * as 0
 */
static inline double
arc_point_parameter(const Edge *e, double x, double y)
{
  if (x == e->x1 && y == e->y1)
    return 0.0;
  if (x == e->x2 && y == e->y2)
    return 1.0;
  double phi = atan2(y - e->ext->cy, x - e->ext->cx);
  double sweep = arc_span_sweep(e->ext->theta0, e->ext->theta1, e->ext->ccw);
  if (sweep < MEOS_GEOM_TOLERANCE)
    return 0.0;
  double off = arc_span_offset(e->ext->theta0, e->ext->ccw, phi);
  double t = off / sweep;
  /* A point the arithmetic puts just OUTSIDE the span belongs to whichever end
   * it stands nearer, and one a rounding step BEFORE the start has turned
   * nearly the whole circle rather than none of it */
  if (t > 1.0 && (2 * M_PI - off) < (off - sweep))
    return 0.0;
  return (t < 0.0) ? 0.0 : ((t > 1.0) ? 1.0 : t);
}

/**
 * @brief Return true if a straight segment properly crosses a circular arc
 * @details Proper means the segment passes from one side of the arc to the
 * other at a point interior to both edges, which is for an arc what
 * #relate_edges_cross decides for two straight edges: a meeting
 * #arcsegm_meet_exact places interior to both, at a simple root of the
 * quadratic that meets the line with the circle. A double root is a tangency,
 * which touches without passing through, and a meeting at an end of either
 * edge is a touch, which the vertex routes answer. Each of these is decided
 * exactly on the input coordinates. That function answers every arc
 * #geom_extract_edges emits, the two halves of a whole circle included, and
 * relate reads this answer as complete: a crossing missed here makes two
 * overlapping interiors read as touching
 * @param[in] ax,ay,bx,by Start and end of the straight segment
 * @param[in] e Arc edge
 */
static inline bool
arcsegm_cross(double ax, double ay, double bx, double by, const Edge *e)
{
  /* A segment of no length meets the arc at a point at most, never across */
  if (ax == bx && ay == by)
    return false;
  ArcsegMeet m[2];
  int n = arcsegm_meet_exact(ax, ay, bx, by, e, m);
  for (int i = 0; i < n; i++)
  {
    if (m[i].kind == ARCSEG_INTERIOR && m[i].sigma != 0)
      return true;
  }
  return false;
}

/**
 * @brief Return the rounding the square of the half-chord of two circles
 * carries
 * @details The square is `r1^2 - aa^2`, with `aa = (d^2 + r1^2 - r2^2) / (2 d)`
 * read from the centres and radii the arcs carry: each square is rounded to a
 * few units in its last place, and `aa` carries the rounding of the three
 * squares it is built from, so the difference is resolved to that much and no
 * further. A square within it reads as a tangency and one below it as circles
 * that do not meet. The bound is made of the squares themselves, so it scales
 * with the circles and answers alike at every size, where a fixed length
 * reads distinct circles as one once they are small
 */
static inline double
arc_half_chord_rounding(double d, double r1, double r2, double aa)
{
  return 4.0 * DBL_EPSILON * (r1 * r1 + aa * aa +
    fabs(aa) * (d * d + r1 * r1 + r2 * r2) / d);
}

/**
 * @brief Return true if two circular arcs properly cross
 * @details Proper means the two curves pass through one another at a point
 * interior to both, which is for two arcs what #relate_edges_cross decides for
 * two straight edges and #arcsegm_cross for one of each: a meeting of two
 * secant circles that #arcarc_meet_exact places strictly within both arcs.
 * Tangent circles touch without passing through, and a meeting at an end of
 * either arc is a touch, which the vertex routes answer. Each of these is
 * decided exactly on the input coordinates.
 * COINCIDENT supporting circles are NOT a crossing: two arcs of one circle
 * either share a stretch or meet at an endpoint, and both are answered
 * elsewhere (#arc_same_circle). Where the exact arithmetic cannot hold its
 * signs, the pair reads as NOT crossing, the refusal the other two
 * predicates make
 * @param[in] a,b The two arc edges
 */
static inline bool
arcarc_cross(const Edge *a, const Edge *b)
{
  /* One circle: a shared stretch or a common endpoint, never a crossing */
  if (arc_same_circle(a, b))
    return false;
  int meet, within[2][2];
  if (! arcarc_meet_exact(a, b, &meet, within) || meet <= 0)
    return false;
  return (within[0][0] && within[0][1]) || (within[1][0] && within[1][1]);
}

/**
 * @brief Return the point standing at a fraction along an arc's span
 */
static inline void
arc_parameter_point(const Edge *e, double t, double *x, double *y)
{
  double sweep = arc_span_sweep(e->ext->theta0, e->ext->theta1, e->ext->ccw);
  double phi = e->ext->ccw ? e->ext->theta0 + t * sweep : e->ext->theta0 - t * sweep;
  *x = e->ext->cx + e->ext->radius * cos(phi);
  *y = e->ext->cy + e->ext->radius * sin(phi);
  return;
}

/**
 * @brief Return true if two circular arc edges intersect
 * @details The points they meet at answer it, as #relate_arc_arc_points
 * places them, together with the case of two arcs of ONE circle, which share
 * a stretch rather than a point
 */
static inline bool
arcarc_intersect(const Edge *e1, const Edge *e2)
{
  double ix[2], iy[2];
  bool overlap;
  int n = relate_arc_arc_points(e1, e2, ix, iy, &overlap);
  return (n > 0 || overlap);
}

/*****************************************************************************
 * Compute the intervals in [0,1] resulting from the intersection of a
 * trajectory segment and an array of edges obtained from a (collection of)
 * polygon/line/point geometries
 *****************************************************************************/

/**
 * @brief Return the distance a point constructed from coordinates of this size
 * misses by
 * @details The points a native implementation classifies are CONSTRUCTED: the
 * midpoint of an edge, the point at a parameter along it, the intersection of
 * two edges. None of them lands exactly where it should, and the distance it
 * misses by is not a property of the geometry but of the arithmetic -- a few
 * units in the last place of the largest coordinate involved -- so it scales
 * with the coordinates.
 */
static inline double
coordinate_rounding(double c1, double c2)
{
  return 4.0 * DBL_EPSILON * Max(fabs(c1), fabs(c2));
}

/**
 * @brief Return the distance within which two coordinates of this size are the
 * same point
 * @details The rounding of a point constructed from them (#coordinate_rounding),
 * plus the absolute distance below which the implementation calls two points
 * equal.
 */
static inline double
coordinate_tolerance(double c1, double c2)
{
  return MEOS_GEOM_TOLERANCE + coordinate_rounding(c1, c2);
}

/**
 * @brief Set the tolerance the coordinates of an edge call for
 * @details The rounding of a point constructed from the edge's own coordinates
 * and nothing more: an absolute distance added to it decides, for an edge whose
 * coordinates are small, which points lie on it by a length that does not scale
 * with the edge, so the same edge scaled by a power of two reads one point off it
 * at one size and on it at another.
 * @note Read from the bounding box, so an arc is covered by the extent it
 * occupies rather than by its two endpoints. Call once the box is set.
 */
static inline void
edge_set_tolerance(Edge *e)
{
  e->tol = fmax(coordinate_rounding(e->xmin, e->xmax),
    coordinate_rounding(e->ymin, e->ymax));
}

/**
 * @brief Set an edge to a point, a degenerate edge of no length, with no
 * tolerance (#edge_set_tolerance)
 */
static inline void
edge_set_point(Edge *e, double x, double y)
{
  memset(e, 0, sizeof(Edge));
  e->ext = EDGE_NO_EXT;
  e->x1 = e->x2 = e->xmin = e->xmax = x;
  e->y1 = e->y2 = e->ymin = e->ymax = y;
  e->etype = EDGE_POINT;
}

/**
 * @brief Return true if a point lies within a given distance of a segment
 * @details The tolerance is a DISTANCE. The cross and dot products below are
 * areas, so each is compared against that distance multiplied by the size of
 * the segment, which is what makes the test read as "the point lies within the
 * tolerance of the segment" at every scale.
 * @note Comparing an area against a distance is what this replaces, and it
 * fails in both directions: dividing through, the effective perpendicular
 * band was the tolerance divided by the length of the segment, so it closed
 * below the representable distance where coordinates are large and opened to
 * swallow the whole figure where the segment is short. A polygon then failed
 * to cover itself -- 360 of the 931 h3 cells of the tbl_th3index fixture, and
 * every one of them at a resolution finer than about 0.03 degrees.
 * @param[in] px,py Point
 * @param[in] x1,y1,x2,y2 Endpoints of the segment
 * @param[in] tol Distance within which the point counts as lying on it, which
 * an #Edge carries precomputed in its @p tol member
 */
static inline bool
point_on_segment_within(double px, double py, double x1, double y1, double x2,
  double y2, double tol)
{
  /* Fast bounding-box rejection, which is where all but a few calls end */
  if ((px < Min(x1, x2) - tol) || (px > Max(x1, x2) + tol) ||
      (py < Min(y1, y2) - tol) || (py > Max(y1, y2) + tol))
    return false;

  /* Vectors AP and AB */
  double apx = px - x1;
  double apy = py - y1;
  double abx = x2 - x1;
  double aby = y2 - y1;

  /* The tolerance as the area it bounds over a segment of this size */
  double areatol = tol * (fabs(abx) + fabs(aby));

  /* Collinearity check via cross product */
  double cross = apx * aby - apy * abx;
  if (fabs(cross) > areatol)
    return false;

  /* Projection check via dot product */
  double dot = apx * abx + apy * aby;
  if (dot < -areatol)
    return false;

  /* Check if P lies between A and B */
  double ab2 = abx * abx + aby * aby;
  if (dot > ab2 + areatol)
    return false;
  return true;
}

/**
 * @brief Return true if a point is located on a segment
 * @details For a caller holding an #Edge, #point_on_segment_within takes the
 * tolerance the edge already carries instead of deriving it again.
 */
static inline bool
point_on_segment(double px, double py, double x1, double y1, double x2,
  double y2)
{
  return point_on_segment_within(px, py, x1, y1, x2, y2,
    fmax(coordinate_tolerance(x1, x2), coordinate_tolerance(y1, y2)));
}

/**
 * @brief Return true if a point lies on a segment, decided exactly
 * @details For a point that is an input vertex, never a constructed one: the
 * point lies on the segment exactly where it lies on its line, a sign of a
 * cross product of coordinate differences (#cross_product_sign), and within
 * the box of its two ends, comparisons of input coordinates. A segment of no
 * length holds only its one point
 */
static inline bool
point_on_segment_exact(double px, double py, double x1, double y1, double x2,
  double y2)
{
  if (px < Min(x1, x2) || px > Max(x1, x2) ||
      py < Min(y1, y2) || py > Max(y1, y2))
    return false;
  return cross_product_sign(x1, y1, x2, y2, x1, y1, px, py) == 0;
}

/*****************************************************************************
 * The wide number
 *****************************************************************************/

/*****************************************************************************
 * The nearest double of a value read exactly
 *****************************************************************************/

/**
 * @brief Return the radius of curvature in the prime vertical of an ellipsoid
 * of semi-major axis @p a and squared eccentricity @p e2 at the latitude whose
 * sine is @p sinlat, a / sqrt(1 - e2 sin^2 lat): the radius a parallel and
 * the Earth-centred coordinates of a position read
 */
static inline double
prime_vertical_radius(double a, double e2, double sinlat)
{
  return a / sqrt(1.0 - e2 * sinlat * sinlat);
}

/* The double nearest the sine and cosine of degrees (geo_trig.c) */
extern double sind_nearest(double deg);
extern double cosd_nearest(double deg);
extern void lonlat_vector_nearest(double lon, double lat, double *v);
extern double vector_lon_nearest(const int64 *v);
extern double point_lon_nearest(double x, double y);
extern bool ecef_geodetic_nearest(double x, double y, double z, double a,
  double e2, double *lon, double *lat, double *h);
extern double vector_lat_nearest(const int64 *v);
extern double rational_nearest(int64 num, int64 den);
extern double mercator_lat_nearest(double r);

/**
 * @brief A point of a face of an icosahedral gnomonic grid, the vertex of an
 * H3 cell of decision D8 of the cell walks (geo_trig.c)
 * @details The constants are the decimal literals of the grid read exactly;
 * a point of the lattice is (2x, 2y / sqrt 3) of its planar point (x, y)
 */
typedef struct
{
  const char *center[3];  /**< Center of the face, a vector */
  const char *axis;       /**< Azimuth of its first axis, in radians */
  const char *rotation;   /**< Turn of the angle of the point, or NULL @nullable */
  const char *gnomonic;   /**< Gnomonic length of the unit at resolution 0 */
  int res;                /**< Resolution, each one a factor 1 / sqrt 7 */
  bool substrate;         /**< The grid is the substrate, a third of it */
  int64 p0[2], p1[2];     /**< Points of the lattice */
  int64 e0[2], e1[2];     /**< Ends of a face edge, on the lattice */
  bool crossing;          /**< The point is the crossing of p0 p1 with e0 e1 */
} GnomonicFacePoint;

extern void gnomonic_face_point_nearest(const GnomonicFacePoint *p,
  double *lon, double *lat);
extern void ddb_gnomonic_face_point_nearest(const GnomonicFacePoint *p,
  double *lon, double *lat, bool *decided);
extern void atan2_degrees_bound_exact(const DyadicWide *s,
  const DyadicWide *c, DDBound *deg);
extern void atan2_degrees_bound(const DyadicWide *s, const DyadicWide *c,
  DDBound *deg);
extern int atan2_ratio_cmp_ddb(DDBound y1, DDBound x1, DDBound y2,
  DDBound x2, DDBound p, DDBound q, DDBound *theta, DDBound *phi);
/* The precision, in bits of an angle, the comparison of a crossing fraction
 * starts from, a multiple of 32, as #fix_mul shifts by whole limbs; the one
 * beyond which it answers undecided is #ANGLE_LAST_BITS */
#define ANGLE_FIRST_BITS 128
/* The precision, in bits of an angle, beyond which #atan2_ratio_cmp answers
 * undecided, a multiple of 32 */
#define ANGLE_LAST_BITS (1 << 14)
extern int atan2_ratio_cmp(const DyadicWide *s1, const DyadicWide *c1,
  const DyadicWide *s2, const DyadicWide *c2, const WideFrac *r, int kmax);
extern int atan2_ratios_cmp(const DyadicWide *s1, const DyadicWide *c1,
  const DyadicWide *s2, const DyadicWide *c2, const DyadicWide *s3,
  const DyadicWide *c3, const DyadicWide *s4, const DyadicWide *c4, int kmax);
extern int atan2_linear_form_sign(int n, const DyadicWide *const *s,
  const DyadicWide *const *c, const DyadicWide *const *coef,
  const DyadicWide *coefpi, const DyadicWide *coef0, int kmax);
extern void tower_root_pow_product(DyadicCtx *ctx, const DyadicWide *d,
  const DyadicX *a, int64 p, const DyadicX *b, int64 q, DyadicX *out);
extern int atan2_niven_class(DyadicWideArena *ar, const DyadicWide *c2,
  const DyadicWide *s);
extern int atan2_niven_class_signed(DyadicWideArena *ar, const DyadicWide *c,
  const DyadicWide *s);
extern bool atan2_sqrt_eq(DyadicWideArena *ar, const DyadicWide *S1,
  const DyadicWide *w1, const DyadicWide *S2, const DyadicWide *w2);
extern bool atan2_ratio_eq_exact(DyadicCtx *ctx, const DyadicWide *sd,
  const DyadicWide *cd, const DyadicWide *sn, const DyadicWide *cn,
  const DyadicWide *m, const WideFrac *t, long double tval);
extern int geodetic_arc_fraction_cmp(const double *p0, const double *p1,
  const double *a, const double *b, int64 num, int64 den);

/* A direction in space read exactly, opaque outside geo_trig.c */
typedef struct SphereDir SphereDir;

extern SphereDir *sphere_dir_make(const double *v);
extern SphereDir *sphere_dir_cross(const SphereDir *a, const SphereDir *b);
extern SphereDir *sphere_dir_add(const SphereDir *a, const SphereDir *b);
extern SphereDir *sphere_dir_neg(const SphereDir *a);
extern void sphere_dir_free(SphereDir *a);
extern int sphere_dir_dot_sign(const SphereDir *a, const SphereDir *b);
extern int sphere_dir_triple_sign(const SphereDir *a, const SphereDir *b,
  const SphereDir *c);
extern int sphere_dir_dot_diff_sign(const SphereDir *a, const SphereDir *b,
  const SphereDir *c, const SphereDir *d);
extern bool sphere_dir_parallel(const SphereDir *a, const SphereDir *b);

/*****************************************************************************
 * Readers of the serialized form, in place
 *****************************************************************************/

/* The position of the geometry in its serialized form is #gs_geometry_ptr,
 * in meos_internal_geo.h, which #GS_POINT_PTR reads a point by */

/**
 * @brief The points of a temporal point sequence read in place: the start of
 * its instants and their offsets, which #TSEQUENCE_INST_N reads again for
 * every instant, read once for a walk over its points
 */
typedef struct
{
  const char *insts;      /**< Start of the instants */
  const size_t *offsets;  /**< Offset of each instant from their start */
} TPointSeqReader;

/**
 * @brief Initialize the reader of the points of a temporal point sequence
 * @param[out] r Reader
 * @param[in] seq Temporal point sequence
 */
static inline void
tpointseq_reader_init(TPointSeqReader *r, const TSequence *seq)
{
  r->offsets = TSEQUENCE_OFFSETS_PTR(seq);
  r->insts = (const char *) (r->offsets + seq->maxcount);
}

/**
 * @brief Return the n-th instant of a temporal point sequence, read in place
 * at its offset, as #TSEQUENCE_INST_N reads it
 * @param[in] r Reader
 * @param[in] i Instant
 * @pre The argument @p i is less than the number of instants in the sequence
 */
static inline const TInstant *
tpointseq_reader_inst(const TPointSeqReader *r, int i)
{
  return (const TInstant *) (r->insts + r->offsets[i]);
}

/**
 * @brief Return the coordinates of the point of the n-th instant of a temporal
 * point sequence, read in place (#GS_POINT_PTR)
 * @param[in] r Reader
 * @param[in] i Instant
 * @pre The argument @p i is less than the number of instants in the sequence
 */
static inline const uint8_t *
tpointseq_reader_point(const TPointSeqReader *r, int i)
{
  return GS_POINT_PTR((const GSERIALIZED *)
    &tpointseq_reader_inst(r, i)->value);
}

/**
 * @brief Return the number of points of a ring of the polygon serialized at a
 * position
 * @param[in] p Position of the polygon in the serialized form
 * @param[in] i Ring
 */
static inline uint32_t
gs_poly_ring_npoints(const uint8_t *p, uint32_t i)
{
  uint32_t npoints;
  memcpy(&npoints, p + 8 + 4 * (size_t) i, 4);
  return npoints;
}

/**
 * @brief Return the coordinates of the first ring of the polygon serialized
 * at a position, which the numbers of points of its rings precede, padded to
 * a multiple of 8 bytes, the rings following one another
 * @param[in] p Position of the polygon in the serialized form
 * @param[in] num Number of its rings
 */
static inline const uint8_t *
gs_poly_coords(const uint8_t *p, uint32_t num)
{
  return p + 8 + 4 * (size_t) num + ((num % 2) ? 4 : 0);
}

/**
 * @brief Set a point array referencing serialized coordinates, read only
 * @param[out] pa Point array
 * @param[in] pts Coordinates
 * @param[in] npoints Number of points
 * @param[in] flags Flags of the point array (#gs_walk_flags)
 */
static inline void
gs_ptarray_view(POINTARRAY *pa, const uint8_t *pts, uint32_t npoints,
  lwflags_t flags)
{
  pa->flags = flags;
  pa->npoints = pa->maxpoints = npoints;
  pa->serialized_pointlist = (uint8_t *) pts;
}

/**
 * @brief Return the flags of the point arrays of a serialized geometry: its
 * dimensions, no bounding box, and read only, since they reference the
 * serialized form
 */
static inline lwflags_t
gs_walk_flags(const GSERIALIZED *gs)
{
  lwflags_t flags = 0;
  FLAGS_SET_Z(flags, G2FLAGS_GET_Z(gs->gflags));
  FLAGS_SET_M(flags, G2FLAGS_GET_M(gs->gflags));
  FLAGS_SET_READONLY(flags, 1);
  return flags;
}

/** What a part of a serialized geometry holds (#gs_part_read) */
typedef enum
{
  GS_PART_POINTS,  /**< The points of a point, a line, a circular string, a
                        triangle or a ring */
  GS_PART_RINGS,   /**< The rings of a polygon */
  GS_PART_GEOMS,   /**< The geometries of a collection, or the one geometry of
                        a value */
} GsPartKind;

/**
 * @brief Read the type word and the count of the geometry serialized at a
 * position: its number of points, rings or geometries, as #gs_part_read
 * reads them before what they govern
 * @param[in] p Position of the geometry in the serialized form
 * @param[out] type Its type word
 * @param[out] num Its count
 */
static inline void
gs_part_head(const uint8_t *p, uint32_t *type, uint32_t *num)
{
  memcpy(type, p, 4);
  memcpy(num, p + 4, 4);
}

extern bool gs_part_read(const uint8_t *p, uint32_t *type, uint32_t *num,
  GsPartKind *kind);

/**
 * @brief Return true if a geometry is a point, setting its number of points,
 * 0 where it is empty, read where the geometry starts (#gs_part_head)
 * @details A point holds one point or none: a point stating more is read by
 * its sort key, which reads its count against the end of its value and
 * raises the error of a value that cannot be read
 */
static inline bool
geo_point_npoints(const GSERIALIZED *gs, uint32_t *npoints)
{
  uint32_t type;
  gs_part_head(gs_geometry_ptr(gs), &type, npoints);
  return type == POINTTYPE && *npoints <= 1;
}

/**
 * @brief Set a point to a view of the non-empty point serialized in a
 * geometry, reading its coordinates in place through a point array, as
 * deserializing it would set its type, flags and SRID
 * @param[out] point Point
 * @param[out] pa Point array of the point
 * @param[in] gs Geometry holding a non-empty point
 */
static inline void
gs_lwpoint_view(LWPOINT *point, POINTARRAY *pa, const GSERIALIZED *gs)
{
  gs_ptarray_view(pa, gs_geometry_ptr(gs) + 8, 1, gs_walk_flags(gs));
  lwflags_t flags = pa->flags;
  FLAGS_SET_GEODETIC(flags, G2FLAGS_GET_GEODETIC(gs->gflags));
  *point = (LWPOINT) { .bbox = NULL, .point = pa,
    .srid = gserialized_get_srid(gs), .flags = flags, .type = POINTTYPE };
}

/**
 * @brief Function a walk of a serialized geometry (#gs_walk_coords) calls on
 * each geometry it reads: its type, and the coordinates and the number of
 * the points it holds, or NULL and 0 for a collection, whose geometries
 * follow
 * @return 0 to go on, or a positive value that stops the walk and that the
 * walk returns
 */
typedef int (*GsWalkFn)(uint32_t type, const double *coords,
  uint32_t npoints, uint32_t ndims, void *arg);

extern int gs_walk_coords(const uint8_t *p, uint32_t ndims, GsWalkFn fn,
  void *arg, size_t *size);

/*****************************************************************************/
/* The side of a great circle and the order on it, on the degrees */
extern void lonlat_vector_bounded(double lon, double lat, double *v);
extern void lat_sincos_bounded(double lat, double *z);
extern void lonlat_vector_bounded_lat(double lon, const double *z,
  double *v);
extern int geodetic_side(const POINT2D *a, const POINT2D *b,
  const POINT2D *c, const double *va, const double *vb, const double *vc);
extern int geodetic_order_sign(const POINT2D *a, const POINT2D *b,
  const POINT2D *c);
extern int geodetic_edges_meet(const POINT4D *a0, const POINT4D *a1,
  const POINT4D *b0, const POINT4D *b1);
extern bool geodetic_middle_on_circle(const POINT2D *a, const POINT2D *b,
  const POINT2D *c, const POINT2D *d);
extern bool geodetic_motion_on_circle(const POINT2D *a, const POINT2D *b,
  const POINT2D *c, bool lat, const double *d, int64 n, int64 D);
extern bool geogpointsegm_height_mirrored(const POINT4D *p);
extern bool lonlat_same_position(const POINT2D *a, const POINT2D *b,
  bool antipode);

#endif /* __GEO_FUNCS_H__ */
