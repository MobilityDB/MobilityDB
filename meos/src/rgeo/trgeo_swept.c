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
 * @brief Relationships of temporal rigid geometries in linear motion:
 * `contains`, `covers`, `touches` and `intersects`, in the plane
 * @details Between two instants a point u of a body is at
 *
 *   v(t) = C(t) + R(th(t)) u,  C(t) = C0 + (C1 - C0) t,  th(t) = th0 + om t
 *
 * for t in [0, 1], as #posesegm_interpolate places it. The arrangement of the
 * boundaries of two such bodies, or of one and a geometry at rest, changes
 * only where a vertex of one comes onto an edge of the other, so the
 * relationship of the two is constant between two consecutive such times, the
 * events. The analysis finds the events of a segment, decides the
 * relationship at each of them and once between every two, and reads the
 * ever, always and temporal relationships from these answers.
 *
 * Every test is the sign of a function of one family, see #SweptFun, whose
 * coefficients are exact values of the input doubles. A sign is read in
 * intervals of doubles, then in intervals of exact values of growing
 * precision, and a zero is stated only where it is proven:
 * - at an exact time t = n / d the angles are algebraic, and the numbers 1,
 *   cos a, sin a, cos b, sin b of algebraic angles a and b that are neither 0
 *   nor equal nor opposite are linearly independent over the algebraic
 *   numbers (the theorem of Lindemann and Weierstrass), so the function is
 *   zero if and only if its coefficients are (#swept_zero_at);
 * - at the root of a function F, every function proportional to F is zero,
 *   and where neither body turns every function G with F0 G1 = F1 G0, which
 *   the same theorem decides (#swept_same_root).
 * A test that none of these decides raises an error: the answer is exact or
 * refused. This happens where two different events of turning bodies fall on
 * one time that is not exact, or where a contact grazes during a motion that
 * both moves and turns.
 */

#include "rgeo/trgeo_swept.h"

/* C */
#include <assert.h>
#include <float.h>
#include <math.h>
/* PostgreSQL */
#include "postgres.h"
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/temporal.h"
#include "temporal/tinstant.h"
#include "temporal/tsequence.h"
#include "temporal/tsequenceset.h"
#include "temporal/type_util.h"
#include "geo/geo_dyadic.h"
#include "geo/geo_funcs.h"
#include "geo/geo_ival.h"
#include "geo/postgis_funcs.h"
#include "pose/pose.h"
#include "rgeo/trgeo.h"

/*****************************************************************************
 * Bodies
 *****************************************************************************/

/**
 * @brief A part of a body: a point, a line or a polygon
 */
typedef struct
{
  int dim;          /**< Dimension: 0, 1 or 2 */
  int e0, e1;       /**< Its edges, from @p e0 to @p e1 excluded */
  int v;            /**< The vertex of a point, or a point strictly inside a
                         polygon, which is no vertex of it */
} SweptPart;

/**
 * @brief A body in its own frame, or a geometry at rest
 * @details The last vertex of a ring is its first one, and a vertex that
 * repeats the one before it is left out.
 */
typedef struct
{
  int nvert;        /**< Number of vertices, without the points strictly
                         inside the polygons, which follow them */
  int npoint;       /**< Number of points, those included */
  double *xy;       /**< The points, x, y pairs */
  int nedge;        /**< Number of edges */
  int *ea, *eb;     /**< Ends of each edge */
  int npart;        /**< Number of parts */
  SweptPart *part;  /**< The parts, all of one dimension but those of a
                         collection */
  int dim;          /**< Dimension of the parts */
} SweptGeom;

/**
 * @brief Set (@p x, @p y) to a point strictly inside a polygon
 * @details It is the middle of the widest stretch the polygon leaves on a
 * horizontal line between two heights of its vertices, kept where it is
 * strictly inside (#point_in_rings_exact)
 * @return False where no line of the polygon gives one
 */
static bool
swept_inner_point(const LWPOLY *poly, double *x, double *y)
{
  int n = 0;
  for (uint32_t r = 0; r < poly->nrings; r++)
    n += (int) poly->rings[r]->npoints;
  double *h = palloc(sizeof(double) * Max(n, 1));
  double *c = palloc(sizeof(double) * Max(n, 1));
  int k = 0;
  for (uint32_t r = 0; r < poly->nrings; r++)
    for (uint32_t i = 0; i < poly->rings[r]->npoints; i++)
      h[k++] = getPoint2d_cp(poly->rings[r], i)->y;
  qsort(h, (size_t) n, sizeof(double), &float8_qsort_cmp);
  bool found = false;
  /* The widest gap first, then every other one */
  int best = -1;
  for (int i = 0; i + 1 < n; i++)
    if (best < 0 || h[i + 1] - h[i] > h[best + 1] - h[best])
      best = i;
  for (int j = -1; j + 1 < n && ! found; j++)
  {
    int i = (j < 0) ? best : j;
    if (i < 0)
      break;
    double ym = h[i] + 0.5 * (h[i + 1] - h[i]);
    if (! (ym > h[i] && ym < h[i + 1]))
      continue;
    int nc = 0;
    for (uint32_t r = 0; r < poly->nrings; r++)
    {
      const POINTARRAY *pa = poly->rings[r];
      for (uint32_t e = 0; e + 1 < pa->npoints; e++)
      {
        const POINT2D *p = getPoint2d_cp(pa, e);
        const POINT2D *q = getPoint2d_cp(pa, e + 1);
        if ((p->y > ym) != (q->y > ym))
          c[nc++] = p->x + (ym - p->y) * ((q->x - p->x) / (q->y - p->y));
      }
    }
    qsort(c, (size_t) nc, sizeof(double), &float8_qsort_cmp);
    int w = -1;
    for (int m = 0; m + 1 < nc; m += 2)
      if (w < 0 || c[m + 1] - c[m] > c[w + 1] - c[w])
        w = m;
    if (w < 0)
      continue;
    POINT2D pt = { c[w] + 0.5 * (c[w + 1] - c[w]), ym };
    if (point_in_rings_exact(&pt, poly->rings, poly->nrings) == 1)
    {
      *x = pt.x;
      *y = pt.y;
      found = true;
    }
  }
  pfree(h); pfree(c);
  return found;
}

/**
 * @brief Free a body
 */
static void
swept_geom_free(SweptGeom *g)
{
  if (g->xy)
    pfree(g->xy);
  if (g->ea)
    pfree(g->ea);
  if (g->eb)
    pfree(g->eb);
  if (g->part)
    pfree(g->part);
  return;
}

/**
 * @brief Return the first member of a geometry that `intersects` does not
 * read, or NULL if it reads them all: points, lines and polygons, and their
 * collections
 */
const LWGEOM *
swept_unread(const LWGEOM *geom)
{
  if (geom_distance_straight_type(geom->type))
    return NULL;
  if (geom->type != COLLECTIONTYPE)
    return geom;
  const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
  const LWGEOM *result = NULL;
  for (uint32_t i = 0; i < coll->ngeoms && ! result; i++)
    result = swept_unread(coll->geoms[i]);
  return result;
}

/**
 * @brief Set a body from a geometry that is not empty
 * @param[in] inside True where a point strictly inside each polygon is read
 * @param[in] mixed True where a collection is read, whose parts may have
 * different dimensions and overlap
 * @return False, with an error, where its type is not a point, a line, a
 * polygon, a multi-geometry of one of them or such a collection
 */
static bool
swept_geom_set(SweptGeom *g, const GSERIALIZED *gs, bool inside, bool mixed)
{
  memset(g, 0, sizeof(SweptGeom));
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return false;
  const LWGEOM *unread = (geom->type == COLLECTIONTYPE && ! mixed) ? geom :
    swept_unread(geom);
  if (unread)
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Unsupported geometry type: %s", lwtype_name(unread->type));
    lwgeom_free(geom);
    return false;
  }
  int ngeoms = geom_members(geom, 0, NULL);
  const LWGEOM **members = palloc(sizeof(LWGEOM *) * Max(ngeoms, 1));
  geom_members(geom, 0, members);
  int n = (int) lwgeom_count_vertices(geom);
  g->xy = palloc(sizeof(double) * 2 * (n + ngeoms));
  g->ea = palloc(sizeof(int) * Max(n, 1));
  g->eb = palloc(sizeof(int) * Max(n, 1));
  g->part = palloc0(sizeof(SweptPart) * ngeoms);
  double *inner = palloc(sizeof(double) * 2 * ngeoms);
  bool result = true;
  for (int k = 0; k < ngeoms && result; k++)
  {
    const LWGEOM *sub = members[k];
    SweptPart *p = &g->part[g->npart];
    p->e0 = g->nedge;
    p->v = g->nvert;
    POINTARRAY *single[1];
    POINTARRAY * const *pas = single;
    int npas = 1;
    if (sub->type == POINTTYPE)
      single[0] = ((const LWPOINT *) sub)->point;
    else if (sub->type == LINETYPE)
    {
      single[0] = ((const LWLINE *) sub)->points;
      p->dim = 1;
    }
    else
    {
      const LWPOLY *poly = (const LWPOLY *) sub;
      pas = poly->rings;
      npas = (int) poly->nrings;
      p->dim = 2;
      result = ! inside || swept_inner_point(poly, &inner[2 * g->npart],
        &inner[2 * g->npart + 1]);
    }
    for (int r = 0; r < npas; r++)
    {
      int first = g->nvert, n1 = (int) pas[r]->npoints;
      for (int i = 0; i < n1; i++)
      {
        const POINT2D *pt = getPoint2d_cp(pas[r], (uint32_t) i);
        bool close = false;
        if (i > 0)
        {
          const double *last = &g->xy[2 * (g->nvert - 1)];
          if (pt->x == last[0] && pt->y == last[1])
            continue;
          close = (i == n1 - 1 && pt->x == g->xy[2 * first] &&
            pt->y == g->xy[2 * first + 1]);
          g->ea[g->nedge] = g->nvert - 1;
          g->eb[g->nedge++] = close ? first : g->nvert;
        }
        if (close)
          continue;
        /* A zero has no sign */
        g->xy[2 * g->nvert] = pt->x + 0.0;
        g->xy[2 * g->nvert + 1] = pt->y + 0.0;
        g->nvert++;
      }
    }
    p->e1 = g->nedge;
    g->dim = p->dim;
    g->npart++;
  }
  pfree(members);
  lwgeom_free(geom);
  if (! result)
  {
    pfree(inner);
    swept_geom_free(g);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The relationships of a temporal rigid geometry need polygons whose "
      "rings bound an area");
    return false;
  }
  g->npoint = g->nvert;
  for (int k = 0; k < g->npart; k++)
  {
    if (g->dim != 2 || ! inside)
      continue;
    g->part[k].v = g->npoint;
    g->xy[2 * g->npoint] = inner[2 * k];
    g->xy[2 * g->npoint + 1] = inner[2 * k + 1];
    g->npoint++;
  }
  pfree(inner);
  return true;
}

/*****************************************************************************
 * The family of functions
 *****************************************************************************/

/*
 * With A the body of an edge from a to b, B the other body, v a vertex of B
 * and o one of a and b, the tests of the analysis are the signs of
 *
 *   cross = (b - a) x (v - o)    the side of the edge v lies on
 *   dot   = (b - a) . (v - o)    the side of its end o v lies on
 *
 * all at the time t. With e = b - a, v and o in the frames of their bodies,
 * W(t) = CB(t) - CA(t) and ph = thB - thA,
 *
 *   cross = cos ph (e x v) + sin ph (e . v)
 *         + cos thA (e x W) - sin thA (e . W) - e x o
 *   dot   = cos ph (e . v) - sin ph (e x v)
 *         + cos thA (e . W) + sin thA (e x W) - e . o
 *
 * so every function is a sum of 1, t, and, for th0, th1 and th1 - th0, of the
 * cosine, the sine and their products with t, the last without products
 */
#define SWEPT_ONE    0     /* 1 */
#define SWEPT_T      1     /* t */
#define SWEPT_ANG(k) (2 + 4 * (k)) /* cos, t cos, sin, t sin of th_k */
#define SWEPT_PC     10    /* cos (th1 - th0) */
#define SWEPT_PS     11    /* sin (th1 - th0) */
#define SWEPT_NCOEF  12

/** Precisions in bits at which a sign is read */
#define SWEPT_NLEVEL 3
#define SWEPT_BITS(l) (ANGLE_FIRST_BITS << (l))
#define SWEPT_LIMBS(l) WIDE_INTERVAL_LIMBS(SWEPT_BITS(l))

/** Greatest number of halvings of a cell of time */
#define SWEPT_DEPTH 200
/** Number of halvings after which a contact is tested for a graze */
#define SWEPT_DEPTH_GRAZE 20
/* Number of halvings of a cell that take the next precision */
#define SWEPT_DEPTH_LEVEL 60
/** Width of a cell of time below which it is read in exact values */
#define SWEPT_CELL_WIDE 0x1p-36

/**
 * @brief A function of the family
 */
typedef struct
{
  Ival c[SWEPT_NCOEF];         /**< Coefficients, enclosed */
  DyadicWide *w[SWEPT_NCOEF];  /**< Coefficients, exact, once read */
  bool wide;                   /**< True where @p w is set */
  bool dot;                    /**< True for the dot product */
  int x;                       /**< Body of the edge, 0 or 1 */
  int a, b;                    /**< Ends of the edge */
  int o;                       /**< Origin, @p a or @p b */
  int v;                       /**< Vertex of the other body */
} SweptFun;

/**
 * @brief A time of a segment: an exact one, n / d, or the only root of a
 * function in an interval of time
 */
typedef struct
{
  Ival t;                      /**< Enclosure */
  DyadicWide *n, *d;           /**< Exact time, or NULL @nullable */
  SweptFun *f;                 /**< Function that is zero there @nullable */
  SweptFun *g;                 /**< Function that changes sign there, @p f or,
                                    at a graze, its derivative @nullable */
  bool cs;                     /**< True where @p c and @p s are set */
  Ival c[3], s[3];             /**< Cosine and sine of th0, th1, th1 - th0 */
  int level;                   /**< Number of precisions read */
  WideInterval tw[SWEPT_NLEVEL]; /**< Enclosure at each precision */
  WideInterval cw[SWEPT_NLEVEL][3], sw[SWEPT_NLEVEL][3];
  void *twin;                  /**< Another time that no precision tells from
                                    it and that is read as it @nullable */
  Ival *pos[2];                /**< Positions of the points of each body, x, y
                                    pairs, or NULL @nullable */
} SweptTime;

/**
 * @brief The motion of two bodies in a segment
 */
typedef struct
{
  const SweptGeom *g[2];
  double c0[2][2], c1[2][2];   /**< Position at the start and at the end */
  double th0[2], th1[2];       /**< Angle at the start and at the end */
  int turn[2];                 /**< Whole turns of the step of the angle */
  bool still[2];               /**< True for a body at the origin at rest */
  bool rot[3];                 /**< True where an angle varies */
  bool linear;                 /**< True where no angle varies */
  int map[SWEPT_NCOEF];        /**< Coefficient each coefficient joins */
  int sgn[SWEPT_NCOEF];        /**< Its sign there, 0 where it vanishes */
  Ival w0[2], w1[2];           /**< W(t) = w0 + t w1, enclosed */
  Ival ith[3], iom[3];         /**< Angles at the start and steps, enclosed */
  DyadicWide *ww0[2], *ww1[2]; /**< W(t), exact */
  bool wwide;                  /**< True where @p ww0 and @p ww1 are set */
  bool omset[SWEPT_NLEVEL];
  WideInterval om[SWEPT_NLEVEL][3]; /**< Steps of the angles, enclosed */
  bool *active;                /**< Edges of a body at rest the other one may
                                    reach, or NULL for all @nullable */
  uint8 *vcode;                /**< Sides of the box of the other body each
                                    of its vertices is beyond, or NULL
                                    @nullable */
  int *vlist, nvlist;          /**< Its vertices beyond none @nullable */
  double *path[2];             /**< Box of the path of each vertex: xmin,
                                    ymin, xmax, ymax, NULL at rest
                                    @nullable */
  Ival *ends[2];               /**< Position of each vertex at the start and
                                    at the end, x and y at each, where no
                                    angle varies, NULL at rest @nullable */
  bool close;                  /**< True where two events no precision tells
                                    apart are read as one */
  bool first;                  /**< True where the first contact is the answer,
                                    for the ever form of `intersects` */
  bool met;                    /**< True where one is found */
  bool contact[2];             /**< True where a vertex may be on the line of
                                    an edge at the start and at the end */
  SweptTime **ev;              /**< Times found */
  int nev, sizeev;
  bool failed;                 /**< True where a test was not decided */
  /* The fields from here on are not set to 0 when the value is created */
  DyadicWideArena keep;        /**< Values kept while the segment is read */
  DyadicWideArena work;        /**< Values of one test */
} SweptSegm;

/**
 * @brief Set the motion of a segment from the poses of the two bodies at its
 * ends, the second one NULL for a geometry at rest
 */
static void
swept_segm_set(SweptSegm *sg, const SweptGeom *g0, const Pose *p0,
  const Pose *p1, const SweptGeom *g1, const Pose *q0, const Pose *q1)
{
  const Pose *start[2] = { p0, q0 }, *end[2] = { p1, q1 };
  const Ival twopi = { 2.0 * ival_pi().lo, 2.0 * ival_pi().hi };
  sg->g[0] = g0;
  sg->g[1] = g1;
  for (int k = 0; k < 2; k++)
  {
    sg->still[k] = (start[k] == NULL);
    for (int i = 0; i < 2; i++)
    {
      sg->c0[k][i] = sg->still[k] ? 0.0 : start[k]->data[i] + 0.0;
      sg->c1[k][i] = sg->still[k] ? 0.0 : end[k]->data[i] + 0.0;
    }
    sg->th0[k] = sg->still[k] ? 0.0 : start[k]->data[2] + 0.0;
    sg->th1[k] = sg->still[k] ? 0.0 : end[k]->data[2] + 0.0;
    sg->turn[k] = angle_step_turns(sg->th0[k], sg->th1[k]);
    sg->rot[k] = (sg->th0[k] != sg->th1[k]);
    sg->ith[k] = ival(sg->th0[k]);
    sg->iom[k] = sg->rot[k] ?
      ival_sub(ival(sg->th1[k]), ival(sg->th0[k])) : ival(0.0);
    if (sg->turn[k] > 0)
      sg->iom[k] = ival_add(sg->iom[k], twopi);
    else if (sg->turn[k] < 0)
      sg->iom[k] = ival_sub(sg->iom[k], twopi);
  }
  bool same = (sg->th0[0] == sg->th0[1] && sg->th1[0] == sg->th1[1]);
  sg->rot[2] = ! same && (sg->rot[0] || sg->rot[1]);
  sg->ith[2] = ival_sub(sg->ith[1], sg->ith[0]);
  sg->iom[2] = sg->rot[2] ? ival_sub(sg->iom[1], sg->iom[0]) : ival(0.0);
  sg->linear = ! sg->rot[0] && ! sg->rot[1];
  for (int i = 0; i < 2; i++)
  {
    sg->w0[i] = ival_sub(ival(sg->c0[1][i]), ival(sg->c0[0][i]));
    sg->w1[i] = ival_sub(ival_sub(ival(sg->c1[1][i]), ival(sg->c0[1][i])),
      ival_sub(ival(sg->c1[0][i]), ival(sg->c0[0][i])));
    /* The differences of equal doubles are 0 */
    if (sg->c0[0][i] == sg->c0[1][i])
      sg->w0[i] = ival(0.0);
    if ((sg->c0[0][i] == sg->c1[0][i] && sg->c0[1][i] == sg->c1[1][i]) ||
        (sg->c0[0][i] == sg->c0[1][i] && sg->c1[0][i] == sg->c1[1][i]))
      sg->w1[i] = ival(0.0);
  }
  sg->wwide = false;
  /* The angles that are 0, equal or opposite throughout the segment */
  bool zero[2];
  for (int k = 0; k < 2; k++)
    zero[k] = (sg->th0[k] == 0.0 && sg->th1[k] == 0.0);
  for (int i = 0; i < SWEPT_NCOEF; i++)
  {
    sg->map[i] = i;
    sg->sgn[i] = 1;
  }
  for (int k = 0; k < 2; k++)
    if (zero[k])
    {
      sg->map[SWEPT_ANG(k)] = SWEPT_ONE;
      sg->map[SWEPT_ANG(k) + 1] = SWEPT_T;
      sg->sgn[SWEPT_ANG(k) + 2] = sg->sgn[SWEPT_ANG(k) + 3] = 0;
    }
  if (same)
  {
    sg->map[SWEPT_PC] = SWEPT_ONE;
    sg->sgn[SWEPT_PS] = 0;
    if (! zero[0])
      for (int i = 0; i < 4; i++)
        sg->map[SWEPT_ANG(1) + i] = SWEPT_ANG(0) + i;
  }
  else if (zero[0])
  {
    sg->map[SWEPT_PC] = SWEPT_ANG(1);
    sg->map[SWEPT_PS] = SWEPT_ANG(1) + 2;
  }
  else if (zero[1])
  {
    sg->map[SWEPT_PC] = SWEPT_ANG(0);
    sg->map[SWEPT_PS] = SWEPT_ANG(0) + 2;
    sg->sgn[SWEPT_PS] = -1;
  }
  for (int l = 0; l < SWEPT_NLEVEL; l++)
    sg->omset[l] = false;
  sg->nev = 0;
  sg->contact[0] = sg->contact[1] = false;
  sg->met = false;
  sg->failed = false;
  return;
}

/**
 * @brief Return the raw coefficient @p i of a function from its products
 * @details The products are those of the comment of the family: @p p for
 * e x v, @p q for e . v, @p u for e x W and @p r for e . W, each of the last
 * two with its parts in 1 and t, and @p k for the product with the origin. The
 * result is the place of the coefficient among them, 0 to 6, with its sign
 */
static int
swept_raw(const SweptFun *f, int i, int *sign)
{
  /* 0: P, 1: Q, 2, 3: U, 4, 5: V, 6: K */
  int wsign = (f->x == 0) ? 1 : -1;
  int base = SWEPT_ANG(f->x);
  *sign = 1;
  if (i == SWEPT_ONE)
  {
    *sign = -1;
    return 6;
  }
  if (i == SWEPT_PC)
    return f->dot ? 1 : 0;
  if (i == SWEPT_PS)
  {
    *sign = f->dot ? - wsign : wsign;
    return f->dot ? 0 : 1;
  }
  if (i == base || i == base + 1)
  {
    *sign = wsign;
    return (f->dot ? 4 : 2) + (i - base);
  }
  if (i == base + 2 || i == base + 3)
  {
    *sign = f->dot ? wsign : - wsign;
    return (f->dot ? 2 : 4) + (i - base - 2);
  }
  return -1;
}

/**
 * @brief Set a function: the cross or the dot product of the edge @p a, @p b
 * of the body @p x and the vector from its vertex @p o to the vertex @p v of
 * the other body
 */
static void
swept_fun_set(const SweptSegm *sg, SweptFun *f, int x, int a, int b, int o,
  int v, bool dot)
{
  f->x = x; f->a = a; f->b = b; f->o = o; f->v = v; f->dot = dot;
  f->wide = false;
  const double *A = &sg->g[x]->xy[2 * a], *B = &sg->g[x]->xy[2 * b];
  const double *O = &sg->g[x]->xy[2 * o], *V = &sg->g[1 - x]->xy[2 * v];
  Ival ex = (A[0] == B[0]) ? ival(0.0) : ival_sub(ival(B[0]), ival(A[0]));
  Ival ey = (A[1] == B[1]) ? ival(0.0) : ival_sub(ival(B[1]), ival(A[1]));
  Ival raw[7];
  raw[0] = ival_cross(ex, ey, ival(V[0]), ival(V[1]));
  raw[1] = ival_dot(ex, ey, ival(V[0]), ival(V[1]));
  raw[2] = ival_cross(ex, ey, sg->w0[0], sg->w0[1]);
  raw[3] = ival_cross(ex, ey, sg->w1[0], sg->w1[1]);
  raw[4] = ival_dot(ex, ey, sg->w0[0], sg->w0[1]);
  raw[5] = ival_dot(ex, ey, sg->w1[0], sg->w1[1]);
  raw[6] = dot ? ival_dot(ex, ey, ival(O[0]), ival(O[1])) :
    ival_cross(ex, ey, ival(O[0]), ival(O[1]));
  for (int i = 0; i < SWEPT_NCOEF; i++)
    f->c[i] = ival(0.0);
  for (int i = 0; i < SWEPT_NCOEF; i++)
  {
    int sign, k = swept_raw(f, i, &sign);
    if (k < 0 || sg->sgn[i] == 0)
      continue;
    Ival r = (sign * sg->sgn[i] > 0) ? raw[k] : ival_neg(raw[k]);
    Ival *c = &f->c[sg->map[i]];
    *c = ival_sign(*c) == 0 ? r : ival_add(*c, r);
  }
  return;
}

/**
 * @brief Set the exact coefficients of a function
 */
static void
swept_fun_wide(SweptSegm *sg, SweptFun *f)
{
  if (f->wide)
    return;
  DyadicWideArena *ar = &sg->keep;
  if (! sg->wwide)
  {
    for (int i = 0; i < 2; i++)
    {
      const DyadicWide *b0 = dyadic_wide_of_double(ar, sg->c0[1][i]);
      const DyadicWide *a0 = dyadic_wide_of_double(ar, sg->c0[0][i]);
      sg->ww0[i] = dyadic_wide_sub(ar, b0, a0);
      sg->ww1[i] = dyadic_wide_sub(ar,
        dyadic_wide_sub(ar, dyadic_wide_of_double(ar, sg->c1[1][i]), b0),
        dyadic_wide_sub(ar, dyadic_wide_of_double(ar, sg->c1[0][i]), a0));
    }
    sg->wwide = true;
  }
  const double *xy = sg->g[f->x]->xy;
  DyadicWide *e[2], *o[2], *v[2], *raw[7];
  wide_diff(ar, &xy[2 * f->b], &xy[2 * f->a], e, 2);
  wide_vec_of_double(ar, &xy[2 * f->o], o, 2);
  wide_vec_of_double(ar, &sg->g[1 - f->x]->xy[2 * f->v], v, 2);
  DyadicWide * const *other[4] = { v, sg->ww0, sg->ww1, o };
  /* The cross product and the dot product of e with each */
  DyadicWide *cr[4], *dt[4];
  for (int i = 0; i < 4; i++)
  {
    cr[i] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, e[0], other[i][1]),
      dyadic_wide_mul(ar, e[1], other[i][0]));
    dt[i] = dyadic_wide_add(ar, dyadic_wide_mul(ar, e[0], other[i][0]),
      dyadic_wide_mul(ar, e[1], other[i][1]));
  }
  raw[0] = cr[0]; raw[1] = dt[0];
  raw[2] = cr[1]; raw[3] = cr[2];
  raw[4] = dt[1]; raw[5] = dt[2];
  raw[6] = f->dot ? dt[3] : cr[3];
  for (int i = 0; i < SWEPT_NCOEF; i++)
    f->w[i] = dyadic_wide_zero(ar);
  for (int i = 0; i < SWEPT_NCOEF; i++)
  {
    int sign, k = swept_raw(f, i, &sign);
    if (k < 0 || sg->sgn[i] == 0)
      continue;
    int j = sg->map[i];
    f->w[j] = dyadic_wide_add_signed(ar, f->w[j], 1, raw[k],
      sign * sg->sgn[i]);
  }
  f->wide = true;
  return;
}

/**
 * @brief Return true where a function is zero at every time, which is where
 * every exact coefficient is
 */
static bool
swept_fun_null(SweptSegm *sg, SweptFun *f)
{
  for (int i = 0; i < SWEPT_NCOEF; i++)
    if (f->c[i].lo > 0.0 || f->c[i].hi < 0.0)
      return false;
  swept_fun_wide(sg, f);
  for (int i = 0; i < SWEPT_NCOEF; i++)
    if (wide_sign(f->w[i]) != 0)
      return false;
  return true;
}

/**
 * @brief Enclose a function of coefficients @p c over the times @p t, whose
 * cosines and sines are @p cs and @p sn
 */
static Ival
swept_eval(const Ival *c, Ival t, const Ival *cs, const Ival *sn)
{
  Ival r = c[SWEPT_ONE];
  if (ival_sign(c[SWEPT_T]) != 0)
    r = ival_add(r, ival_mul(c[SWEPT_T], t));
  for (int i = SWEPT_ANG(0); i < SWEPT_NCOEF; i += 2)
  {
    bool rel = (i == SWEPT_PC);
    int k = rel ? 2 : (i - SWEPT_ANG(0)) / 4;
    if (rel)
    {
      if (ival_sign(c[SWEPT_PC]) != 0)
        r = ival_add(r, ival_mul(c[SWEPT_PC], cs[2]));
      if (ival_sign(c[SWEPT_PS]) != 0)
        r = ival_add(r, ival_mul(c[SWEPT_PS], sn[2]));
      continue;
    }
    if (ival_sign(c[i]) == 0 && ival_sign(c[i + 1]) == 0)
      continue;
    Ival a = ival_sign(c[i + 1]) == 0 ? c[i] :
      ival_add(c[i], ival_mul(c[i + 1], t));
    bool sine = ((i - SWEPT_ANG(0)) % 4) == 2;
    r = ival_add(r, ival_mul(a, sine ? sn[k] : cs[k]));
  }
  return r;
}

/**
 * @brief Set @p d to the coefficients of the derivative of a function in t
 */
static void
swept_deriv(const SweptSegm *sg, const Ival *c, Ival *d)
{
  d[SWEPT_ONE] = c[SWEPT_T];
  d[SWEPT_T] = ival(0.0);
  for (int k = 0; k < 2; k++)
  {
    const Ival *a = &c[SWEPT_ANG(k)];
    Ival *r = &d[SWEPT_ANG(k)];
    Ival w = sg->iom[k];
    /* (a0 + a1 t) cos + (a2 + a3 t) sin */
    if (! sg->rot[k])
    {
      r[0] = a[1];
      r[2] = a[3];
      r[1] = r[3] = ival(0.0);
      continue;
    }
    r[0] = ival_add(a[1], ival_mul(w, a[2]));
    r[1] = ival_mul(w, a[3]);
    r[2] = ival_sub(a[3], ival_mul(w, a[0]));
    r[3] = ival_neg(ival_mul(w, a[1]));
  }
  d[SWEPT_PC] = sg->rot[2] ? ival_mul(sg->iom[2], c[SWEPT_PS]) : ival(0.0);
  d[SWEPT_PS] = sg->rot[2] ? ival_neg(ival_mul(sg->iom[2], c[SWEPT_PC])) :
    ival(0.0);
  return;
}

/**
 * @brief Enclose the cosine and the sine of the angles over the times @p t
 */
static void
swept_cs(const SweptSegm *sg, Ival t, Ival *c, Ival *s)
{
  for (int k = 0; k < 3; k++)
  {
    Ival th = sg->ith[k];
    if (k < 2 && t.lo == 1.0 && t.hi == 1.0)
      th = ival(sg->th1[k]);
    else if (sg->rot[k] && ival_sign(t) != 0)
      th = ival_add(th, ival_mul(sg->iom[k], t));
    ival_cos_sin(th, &c[k], &s[k]);
  }
  return;
}

/*****************************************************************************
 * The same in intervals of exact values
 *****************************************************************************/

/**
 * @brief Set the steps of the angles at a precision
 */
static void
swept_om(SweptSegm *sg, int l)
{
  if (sg->omset[l])
    return;
  DyadicWideArena *ar = &sg->keep;
  int K = SWEPT_BITS(l), L = SWEPT_LIMBS(l);
  for (int k = 0; k < 2; k++)
    sg->om[l][k] = wide_interval_angle_step(ar, sg->th0[k], sg->th1[k], L, K);
  /* Two bodies that turn as one do not turn relative to each other */
  sg->om[l][2] = sg->rot[2] ?
    wide_interval_sub(ar, sg->om[l][1], sg->om[l][0]) :
    wide_interval_point(dyadic_wide_zero(ar));
  sg->omset[l] = true;
  return;
}

/**
 * @brief Enclose the cosine and the sine of the angles over the times @p t at
 * a precision
 * @param[in] end True where @p t is the end of the segment, whose angles are
 * those of the poses
 * @return False where an angle is not enclosed
 */
static bool
swept_cs_wide(SweptSegm *sg, DyadicWideArena *ar, WideInterval t, bool end,
  int l, WideInterval *c, WideInterval *s)
{
  swept_om(sg, l);
  WideInterval th[3];
  for (int k = 0; k < 2; k++)
  {
    th[k] = wide_interval_of_double(ar, end ? sg->th1[k] : sg->th0[k]);
    if (! end && sg->rot[k])
      th[k] = wide_interval_add(ar, th[k], wide_interval_mul(ar,
        sg->om[l][k], t));
  }
  th[2] = wide_interval_sub(ar, th[1], th[0]);
  for (int k = 0; k < 3; k++)
  {
    if (wide_sign(th[k].lo) == 0 && wide_sign(th[k].hi) == 0)
    {
      c[k] = wide_interval_of_double(ar, 1.0);
      s[k] = wide_interval_of_double(ar, 0.0);
    }
    else if (! wide_interval_sincos_rad(ar, th[k], SWEPT_LIMBS(l),
        SWEPT_BITS(l), &s[k], &c[k]))
      return false;
  }
  return true;
}

/**
 * @brief Enclose a function of coefficients @p c over the times @p t
 */
static WideInterval
swept_eval_wide(DyadicWideArena *ar, const WideInterval *c, WideInterval t,
  const WideInterval *cs, const WideInterval *sn)
{
  WideInterval r = wide_interval_add(ar, c[SWEPT_ONE],
    wide_interval_mul(ar, c[SWEPT_T], t));
  for (int k = 0; k < 2; k++)
  {
    const WideInterval *a = &c[SWEPT_ANG(k)];
    r = wide_interval_add(ar, r, wide_interval_mul(ar, cs[k],
      wide_interval_add(ar, a[0], wide_interval_mul(ar, a[1], t))));
    r = wide_interval_add(ar, r, wide_interval_mul(ar, sn[k],
      wide_interval_add(ar, a[2], wide_interval_mul(ar, a[3], t))));
  }
  r = wide_interval_add(ar, r, wide_interval_mul(ar, c[SWEPT_PC], cs[2]));
  return wide_interval_add(ar, r, wide_interval_mul(ar, c[SWEPT_PS], sn[2]));
}

/**
 * @brief Set @p d to the coefficients of the derivative of a function in t
 */
static void
swept_deriv_wide(SweptSegm *sg, DyadicWideArena *ar, const WideInterval *c,
  int l, WideInterval *d)
{
  swept_om(sg, l);
  d[SWEPT_ONE] = c[SWEPT_T];
  d[SWEPT_T] = wide_interval_point(dyadic_wide_zero(ar));
  for (int k = 0; k < 2; k++)
  {
    const WideInterval *a = &c[SWEPT_ANG(k)];
    WideInterval *r = &d[SWEPT_ANG(k)];
    WideInterval w = sg->om[l][k];
    r[0] = wide_interval_add(ar, a[1], wide_interval_mul(ar, w, a[2]));
    r[1] = wide_interval_mul(ar, w, a[3]);
    r[2] = wide_interval_sub(ar, a[3], wide_interval_mul(ar, w, a[0]));
    r[3] = wide_interval_neg(ar, wide_interval_mul(ar, w, a[1]));
  }
  d[SWEPT_PC] = wide_interval_mul(ar, sg->om[l][2], c[SWEPT_PS]);
  d[SWEPT_PS] = wide_interval_neg(ar, wide_interval_mul(ar, sg->om[l][2],
    c[SWEPT_PC]));
  return;
}

/**
 * @brief Set @p c to the exact coefficients of a function
 */
static void
swept_coefs_wide(SweptSegm *sg, SweptFun *f, WideInterval *c)
{
  swept_fun_wide(sg, f);
  for (int i = 0; i < SWEPT_NCOEF; i++)
    c[i] = wide_interval_point(f->w[i]);
  return;
}

/*****************************************************************************
 * Times
 *****************************************************************************/

/**
 * @brief Return a new time, which the segment frees (#swept_segm_clear)
 */
static SweptTime *
swept_time_new(void)
{
  return palloc0(sizeof(SweptTime));
}

/**
 * @brief Free a time
 */
static void
swept_time_free(SweptTime *m)
{
  if (m->twin)
    swept_time_free((SweptTime *) m->twin);
  for (int k = 0; k < 2; k++)
    if (m->pos[k])
      pfree(m->pos[k]);
  if (m->g && m->g != m->f)
    pfree(m->g);
  if (m->f)
    pfree(m->f);
  pfree(m);
  return;
}

/**
 * @brief Return the exact time @p t
 */
static SweptTime *
swept_time_double(SweptSegm *sg, double t)
{
  SweptTime *m = swept_time_new();
  m->t = ival(t);
  m->n = dyadic_wide_of_double(&sg->keep, t);
  m->d = dyadic_wide_of_int64(&sg->keep, 1);
  return m;
}

/**
 * @brief Return the exact time @p t, a value of the arena of the segment
 */
static SweptTime *
swept_time_wide(SweptSegm *sg, DyadicWide *t)
{
  SweptTime *m = swept_time_new();
  m->t = ival_of_wide_interval(wide_interval_point(t));
  m->n = t;
  m->d = dyadic_wide_of_int64(&sg->keep, 1);
  return m;
}

/**
 * @brief Return the exact time @p n / @p d, two values of the arena of the
 * segment, the second one positive, or NULL where it is not enclosed
 */
static SweptTime *
swept_time_ratio(SweptSegm *sg, DyadicWide *n, DyadicWide *d)
{
  WideInterval t;
  if (! wide_interval_div(&sg->keep, wide_interval_point(n),
      wide_interval_point(d), SWEPT_LIMBS(0), SWEPT_BITS(0), &t))
    return NULL;
  SweptTime *m = swept_time_new();
  m->n = n;
  m->d = d;
  m->t = ival_of_wide_interval(t);
  return m;
}

/**
 * @brief Return true where a time is the end of the segment
 */
static bool
swept_time_end(const SweptTime *m)
{
  return m->n && dyadic_wide_cmp(m->n, m->d) == 0;
}

/**
 * @brief Return true where a time is the start or the end of the segment
 */
static bool
swept_time_bound(const SweptTime *m)
{
  return m->n && (m->n->sign == 0 || swept_time_end(m));
}

/**
 * @brief Read a time and its angles at the precisions up to @p l
 * @details A root is enclosed by the interval Newton step
 * `m - G(m) / G'(T)`, where G, which has one root in T, is monotone over T
 * @return False where a precision does not enclose them
 */
static bool
swept_time_level(SweptSegm *sg, SweptTime *m, int l)
{
  DyadicWideArena *ar = &sg->keep;
  while (m->level <= l)
  {
    int k = m->level, K = SWEPT_BITS(k), L = SWEPT_LIMBS(k);
    WideInterval t;
    if (m->n)
    {
      if (dyadic_wide_cmp(m->d, dyadic_wide_of_int64(ar, 1)) == 0)
        t = wide_interval_point(m->n);
      else if (! wide_interval_div(ar, wide_interval_point(m->n),
          wide_interval_point(m->d), L, K, &t))
        return false;
    }
    else
    {
      if (k > 0)
        t = m->tw[k - 1];
      else
      {
        t.lo = dyadic_wide_of_double(ar, m->t.lo);
        t.hi = dyadic_wide_of_double(ar, m->t.hi);
      }
      WideInterval c[SWEPT_NCOEF], d[SWEPT_NCOEF];
      swept_coefs_wide(sg, m->g, c);
      swept_deriv_wide(sg, ar, c, k, d);
      for (int it = 0; it < 24; it++)
      {
        WideInterval mid = wide_interval_point(dyadic_wide_mid(ar, t.lo,
          t.hi));
        /* A point of T at the scale of the precision */
        if (! wide_interval_round(ar, &mid, L, K))
          return false;
        mid.lo = mid.hi;
        if (dyadic_wide_cmp(mid.hi, t.lo) < 0 ||
            dyadic_wide_cmp(mid.hi, t.hi) > 0)
          break;
        WideInterval cs[3], sn[3], csm[3], snm[3], q;
        if (! swept_cs_wide(sg, ar, t, false, k, cs, sn) ||
            ! swept_cs_wide(sg, ar, mid, false, k, csm, snm))
          return false;
        WideInterval dv = swept_eval_wide(ar, d, t, cs, sn);
        WideInterval v = swept_eval_wide(ar, c, mid, csm, snm);
        if (wide_interval_sign(dv) == 2)
        {
          /* The slope as #swept_cell proves it: the one at the middle, and
           * the second derivative over T times the way to the middle */
          WideInterval dd[SWEPT_NCOEF];
          swept_deriv_wide(sg, ar, d, k, dd);
          dv = wide_interval_add(ar, swept_eval_wide(ar, d, mid, csm, snm),
            wide_interval_mul(ar, swept_eval_wide(ar, dd, t, cs, sn),
              wide_interval_sub(ar, t, mid)));
        }
        if (! wide_interval_div(ar, v, dv, L, K, &q))
          return false;
        WideInterval nt = wide_interval_sub(ar, mid, q);
        if (dyadic_wide_cmp(nt.lo, t.lo) < 0)
          nt.lo = t.lo;
        if (dyadic_wide_cmp(nt.hi, t.hi) > 0)
          nt.hi = t.hi;
        if (dyadic_wide_cmp(nt.lo, nt.hi) > 0)
          return false;
        const DyadicWide *before = dyadic_wide_sub(ar, t.hi, t.lo);
        DyadicWide *after = dyadic_wide_sub(ar, nt.hi, nt.lo);
        t = nt;
        dyadic_wide_ldexp(after, 1);
        if (dyadic_wide_cmp(after, before) > 0)
          break;
      }
    }
    if (! swept_cs_wide(sg, ar, t, swept_time_end(m), k, m->cw[k], m->sw[k]))
      return false;
    m->tw[k] = t;
    m->level++;
  }
  return true;
}

/**
 * @brief Return the number of quarters of the segment an exact time n / d
 * is at, from 0 to 4, and -1 for any other time
 */
static int
swept_quarter(DyadicWideArena *ar, const DyadicWide *n, const DyadicWide *d)
{
  const DyadicWide *n4 = dyadic_wide_scaled(ar, n, 2);
  const DyadicWide *sum = dyadic_wide_zero(ar);
  for (int j = 0; j <= 4; j++)
  {
    if (dyadic_wide_cmp(n4, sum) == 0)
      return j;
    sum = dyadic_wide_add(ar, sum, d);
  }
  return -1;
}

/**
 * @brief Return true where a function is zero at an exact time
 * @details With the time n / d, the function times d is a sum of the exact
 * values of its coefficients at n / d times 1 and the cosines and the sines
 * of the three angles. The terms of an angle that is 0 join the constant, and
 * those of two angles that are equal or opposite join each other; the
 * remaining angles being distinct, not opposite, not 0 and algebraic, the sum
 * is zero if and only if each coefficient is. The step of an angle that passes
 * a half turn holds a whole turn, a part of which is added to the algebraic
 * number. At the quarters of the segment that part is a number of quarter
 * turns, which exchange the cosine and the sine; at any other time the terms
 * of the angle join no other, and the sum is zero where each coefficient is
 */
static bool
swept_zero_at(SweptSegm *sg, SweptFun *f, const SweptTime *m)
{
  assert(m->n);
  swept_fun_wide(sg, f);
  DyadicWideArena *ar = &sg->work;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  const DyadicWide *n = m->n, *d = m->d;
  int quarter = (sg->turn[0] != 0 || sg->turn[1] != 0) ?
    swept_quarter(ar, n, d) : 0;
  const DyadicWide *one = dyadic_wide_add(ar, dyadic_wide_mul(ar,
    f->w[SWEPT_ONE], d), dyadic_wide_mul(ar, f->w[SWEPT_T], n));
  DyadicWide *c[3], *s[3], *th[3];
  bool opaque[3];
  for (int k = 0; k < 2; k++)
  {
    DyadicWide * const *a = &f->w[SWEPT_ANG(k)];
    c[k] = dyadic_wide_add(ar, dyadic_wide_mul(ar, a[0], d),
      dyadic_wide_mul(ar, a[1], n));
    s[k] = dyadic_wide_add(ar, dyadic_wide_mul(ar, a[2], d),
      dyadic_wide_mul(ar, a[3], n));
    /* The angle times d */
    const DyadicWide *t0 = dyadic_wide_of_double(ar, sg->th0[k]);
    const DyadicWide *t1 = dyadic_wide_of_double(ar, sg->th1[k]);
    th[k] = dyadic_wide_add(ar, dyadic_wide_mul(ar, t0,
      dyadic_wide_sub(ar, d, n)), dyadic_wide_mul(ar, t1, n));
  }
  c[2] = dyadic_wide_mul(ar, f->w[SWEPT_PC], d);
  s[2] = dyadic_wide_mul(ar, f->w[SWEPT_PS], d);
  th[2] = dyadic_wide_sub(ar, th[1], th[0]);
  for (int k = 0; k < 3; k++)
  {
    int turn = (k < 2) ? sg->turn[k] : sg->turn[1] - sg->turn[0];
    opaque[k] = (turn != 0 && quarter < 0);
    for (int j = (turn * quarter) & 3; j > 0 && ! opaque[k]; j--)
    {
      DyadicWide *tmp = dyadic_wide_signed(ar, c[k], -1);
      c[k] = s[k];
      s[k] = tmp;
    }
  }
  bool gone[3] = { false, false, false };
  for (int k = 0; k < 3; k++)
  {
    if (opaque[k])
      continue;
    if (wide_sign(th[k]) == 0)
    {
      one = dyadic_wide_add(ar, one, c[k]);
      gone[k] = true;
      continue;
    }
    for (int j = 0; j < k; j++)
    {
      if (opaque[j] || gone[j])
        continue;
      bool eq = (dyadic_wide_cmp(th[k], th[j]) == 0);
      if (! eq && wide_sign(dyadic_wide_add(ar, th[k], th[j])) != 0)
        continue;
      c[j] = dyadic_wide_add(ar, c[j], c[k]);
      s[j] = dyadic_wide_add_signed(ar, s[j], 1, s[k], eq ? 1 : -1);
      gone[k] = true;
      break;
    }
  }
  bool result = (wide_sign(one) == 0);
  for (int k = 0; k < 3 && result; k++)
    result = gone[k] || (wide_sign(c[k]) == 0 && wide_sign(s[k]) == 0);
  dyadic_wide_arena_release(ar, mark);
  return result;
}

/**
 * @brief Return true where two functions are proportional
 */
static bool
swept_proportional(SweptSegm *sg, SweptFun *f, SweptFun *g)
{
  swept_fun_wide(sg, f);
  swept_fun_wide(sg, g);
  DyadicWideArena *ar = &sg->work;
  int p = 0;
  while (p < SWEPT_NCOEF && wide_sign(f->w[p]) == 0)
    p++;
  if (p == SWEPT_NCOEF || wide_sign(g->w[p]) == 0)
    return false;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  bool result = true;
  for (int i = 0; i < SWEPT_NCOEF && result; i++)
    result = dyadic_wide_cmp(dyadic_wide_mul(ar, f->w[i], g->w[p]),
      dyadic_wide_mul(ar, f->w[p], g->w[i])) == 0;
  dyadic_wide_arena_release(ar, mark);
  return result;
}

/**
 * @brief Add to @p r the product of the parts @p pf of @p f and @p pg of
 * @p g, 0 for the part in 1 and 1 for the part in t, with the sign @p sign, as
 * the coefficients of exp(i (m th0 + n th1)), m and n from -2 to 2
 * @details A term C cos a + S sin a is half of (C - i S) exp(i a) plus its
 * conjugate; the halves are left out of every term alike
 */
static void
swept_product_add(SweptSegm *sg, DyadicWideArena *ar, const SweptFun *f,
  int pf, const SweptFun *g, int pg, int sign, DyadicWide *r[5][5][2])
{
  (void) sg;
  const SweptFun *fn[2] = { f, g };
  const int part[2] = { pf, pg };
  /* Each factor: 2 in the constant, then the three angles, both ways */
  DyadicWide *re[2][7], *im[2][7];
  static const int mm[7] = { 0, 1, -1, 0, 0, -1, 1 };
  static const int nn[7] = { 0, 0, 0, 1, -1, 1, -1 };
  for (int q = 0; q < 2; q++)
  {
    DyadicWide * const *w = fn[q]->w;
    re[q][0] = dyadic_wide_scaled(ar, w[part[q]], 1);
    im[q][0] = dyadic_wide_zero(ar);
    for (int k = 0; k < 3; k++)
    {
      const DyadicWide *c, *s;
      if (k < 2)
      {
        c = w[SWEPT_ANG(k) + part[q]];
        s = w[SWEPT_ANG(k) + 2 + part[q]];
      }
      else
      {
        c = part[q] ? im[q][0] : w[SWEPT_PC];
        s = part[q] ? im[q][0] : w[SWEPT_PS];
      }
      re[q][1 + 2 * k] = dyadic_wide_signed(ar, c, 1);
      im[q][1 + 2 * k] = dyadic_wide_signed(ar, s, -1);
      re[q][2 + 2 * k] = re[q][1 + 2 * k];
      im[q][2 + 2 * k] = dyadic_wide_signed(ar, s, 1);
    }
  }
  for (int i = 0; i < 7; i++)
    for (int j = 0; j < 7; j++)
    {
      DyadicWide **z = r[mm[i] + mm[j] + 2][nn[i] + nn[j] + 2];
      z[0] = dyadic_wide_add_signed(ar, z[0], 1, dyadic_wide_sub(ar,
        dyadic_wide_mul(ar, re[0][i], re[1][j]),
        dyadic_wide_mul(ar, im[0][i], im[1][j])), sign);
      z[1] = dyadic_wide_add_signed(ar, z[1], 1, dyadic_wide_add(ar,
        dyadic_wide_mul(ar, re[0][i], im[1][j]),
        dyadic_wide_mul(ar, im[0][i], re[1][j])), sign);
    }
  return;
}

/**
 * @brief Return true where a function is proven to be zero at the root of
 * another, a root of both lying in the same interval of time
 * @details Two proportional functions have the same roots. Where no angle
 * varies, F = F0 + F1 t and G = G0 + G1 t have one root each, and the same
 * one if and only if F0 G1 - F1 G0 is zero, a sum of exponentials of distinct
 * algebraic angles that is zero if and only if its coefficients are
 */
static bool
swept_same_root(SweptSegm *sg, SweptFun *f, SweptFun *g)
{
  if (swept_proportional(sg, f, g))
    return true;
  if (! sg->linear)
    return false;
  DyadicWideArena *ar = &sg->work;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  DyadicWide *r[5][5][2];
  DyadicWide *zero = dyadic_wide_zero(ar);
  for (int i = 0; i < 5; i++)
    for (int j = 0; j < 5; j++)
      r[i][j][0] = r[i][j][1] = zero;
  swept_product_add(sg, ar, f, 0, g, 1, 1, r);
  swept_product_add(sg, ar, f, 1, g, 0, -1, r);
  bool result = true;
  for (int i = 0; i < 5 && result; i++)
    for (int j = 0; j < 5 && result; j++)
      result = wide_sign(r[i][j][0]) == 0 && wide_sign(r[i][j][1]) == 0;
  dyadic_wide_arena_release(ar, mark);
  return result;
}

/* Coefficients of the cosine and of the sine of th0, th1, th1 - th0 */
static const int SWEPT_COS[3] = { SWEPT_ANG(0), SWEPT_ANG(1), SWEPT_PC };
static const int SWEPT_SIN[3] = { SWEPT_ANG(0) + 2, SWEPT_ANG(1) + 2,
  SWEPT_PS };

/**
 * @brief Return the angle a of a function K + C cos a + S sin a, that of an
 * edge and a vertex whose centres are at rest to one another, and -1 for
 * any other function
 */
static int
swept_one_angle(SweptSegm *sg, SweptFun *f)
{
  swept_fun_wide(sg, f);
  int k = -1;
  for (int j = 0; j < 3; j++)
    if (wide_sign(f->w[SWEPT_COS[j]]) != 0 ||
        wide_sign(f->w[SWEPT_SIN[j]]) != 0)
    {
      if (k >= 0)
        return -1;
      k = j;
    }
  if (k < 0 || ! sg->rot[k] || wide_sign(f->w[SWEPT_T]) != 0)
    return -1;
  for (int j = 0; j < 2; j++)
    if (wide_sign(f->w[SWEPT_ANG(j) + 1]) != 0 ||
        wide_sign(f->w[SWEPT_ANG(j) + 3]) != 0)
      return -1;
  return k;
}

/**
 * @brief Return true where a function is proven to be zero at a root of
 * another, both functions of one angle
 * @details F = K + C cos a + S sin a and G = K' + C' cos a + S' sin a are
 * linear in the point (cos a, sin a). They are zero together at one point of
 * the plane, whose coordinates are rational, which an angle has if and only
 * if it is on the unit circle. F has at most another root, its mirror image
 * in the direction (C, S), and its derivative S cos a - C sin a has the
 * opposite sign there, which tells the two apart. An angle takes a direction
 * once in a segment, its step being less than a whole turn
 * @param[in] f Function that is zero at the time
 * @param[in] m Time
 * @param[in] g Other function
 */
static bool
swept_turn_root(SweptSegm *sg, SweptFun *f, SweptTime *m, SweptFun *g)
{
  int k = swept_one_angle(sg, f);
  if (k < 0 || swept_one_angle(sg, g) != k)
    return false;
  DyadicWideArena *ar = &sg->work;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  const DyadicWide *K0 = f->w[SWEPT_ONE], *C0 = f->w[SWEPT_COS[k]],
    *S0 = f->w[SWEPT_SIN[k]], *K1 = g->w[SWEPT_ONE],
    *C1 = g->w[SWEPT_COS[k]], *S1 = g->w[SWEPT_SIN[k]];
  /* The point is (x, y) / d */
  const DyadicWide *d = dyadic_wide_sub(ar, dyadic_wide_mul(ar, C0, S1),
    dyadic_wide_mul(ar, C1, S0));
  const DyadicWide *x = dyadic_wide_sub(ar, dyadic_wide_mul(ar, S0, K1),
    dyadic_wide_mul(ar, S1, K0));
  const DyadicWide *y = dyadic_wide_sub(ar, dyadic_wide_mul(ar, K0, C1),
    dyadic_wide_mul(ar, K1, C0));
  bool result = wide_sign(d) != 0 && dyadic_wide_cmp(
    dyadic_wide_add(ar, dyadic_wide_mul(ar, x, x), dyadic_wide_mul(ar, y, y)),
    dyadic_wide_mul(ar, d, d)) == 0;
  /* Sign of the derivative of F at the point, 0 where F has one root */
  int slope = ! result ? 0 : wide_sign(d) * wide_sign(dyadic_wide_sub(ar,
    dyadic_wide_mul(ar, S0, x), dyadic_wide_mul(ar, C0, y)));
  if (slope != 0)
  {
    int sign = 2;
    for (int l = 0; l < SWEPT_NLEVEL && sign == 2; l++)
    {
      if (! swept_time_level(sg, m, l))
        break;
      sign = wide_interval_sign(wide_interval_cross(ar, m->cw[l][k],
        m->sw[l][k], wide_interval_point((DyadicWide *) C0),
        wide_interval_point((DyadicWide *) S0)));
    }
    result = (sign == slope);
  }
  dyadic_wide_arena_release(ar, mark);
  return result;
}

/**
 * @brief Return the sign of a function at a time, -1, 0 or 1, and 2, the
 * segment failing, where it is not decided
 */
static int
swept_sign(SweptSegm *sg, SweptFun *f, SweptTime *m)
{
  if (! m->cs)
  {
    swept_cs(sg, m->t, m->c, m->s);
    m->cs = true;
  }
  int sign = ival_sign(swept_eval(f->c, m->t, m->c, m->s));
  if (sign == 1 || sign == -1)
    return sign;
  if (swept_fun_null(sg, f))
    return 0;
  if (m->n ? swept_zero_at(sg, f, m) : (swept_same_root(sg, m->f, f) ||
      swept_turn_root(sg, m->f, m, f)))
    return 0;
  WideInterval c[SWEPT_NCOEF];
  swept_coefs_wide(sg, f, c);
  for (int l = 0; l < SWEPT_NLEVEL; l++)
  {
    if (! swept_time_level(sg, m, l))
      break;
    DyadicWideMark mark = dyadic_wide_arena_mark(&sg->work);
    sign = wide_interval_sign(swept_eval_wide(&sg->work, c, m->tw[l],
      m->cw[l], m->sw[l]));
    dyadic_wide_arena_release(&sg->work, mark);
    if (sign != 2)
      return sign;
  }
  sg->failed = true;
  return 2;
}

/*****************************************************************************
 * Events
 *****************************************************************************/

/**
 * @brief Add a time to those of a segment
 */
static void
swept_event_add(SweptSegm *sg, SweptTime *m)
{
  if (sg->nev == sg->sizeev)
  {
    sg->sizeev = Max(16, 2 * sg->sizeev);
    sg->ev = sg->ev ?
      repalloc(sg->ev, sizeof(SweptTime *) * sg->sizeev) :
      palloc(sizeof(SweptTime *) * sg->sizeev);
  }
  sg->ev[sg->nev++] = m;
  return;
}

/**
 * @brief An incidence of a vertex and an edge: the side of the line of the
 * edge the vertex lies on and its position past each end, the last two NULL
 * where they are not read
 */
typedef struct
{
  SweptFun f;            /**< Side of the line of the edge */
  SweptFun pa, pb;       /**< Position past each end of the edge */
  bool along;            /**< True where @p pa and @p pb are read */
  SweptFun *graze;       /**< Function of the contact @p f is the derivative
                              of, up to a factor, or NULL @nullable */
} SweptInc;

/**
 * @brief Set the functions of the position of the vertex of an incidence past
 * each end of the edge
 */
static void
swept_inc_along(const SweptSegm *sg, SweptInc *q)
{
  const SweptFun *f = &q->f;
  swept_fun_set(sg, &q->pa, f->x, f->a, f->b, f->a, f->v, true);
  swept_fun_set(sg, &q->pb, f->x, f->a, f->b, f->b, f->v, true);
  q->along = true;
  return;
}

/**
 * @brief Return true where the vertex is before the start or after the end of
 * the edge over the given times
 */
static bool
swept_inc_past(const SweptInc *q, Ival t, const Ival *c, const Ival *s)
{
  return q->along && (swept_eval(q->pa.c, t, c, s).hi < 0.0 ||
    swept_eval(q->pb.c, t, c, s).lo > 0.0);
}

/**
 * @brief Return true where the vertex is between the two ends of the edge, or
 * at one of them, over the given times
 */
static bool
swept_inc_within(const SweptInc *q, Ival t, const Ival *c, const Ival *s)
{
  return q->along && swept_eval(q->pa.c, t, c, s).lo >= 0.0 &&
    swept_eval(q->pb.c, t, c, s).hi <= 0.0;
}

/**
 * @brief Add the one root of the function of an incidence between two times,
 * where it has opposite signs, over which it is monotone
 */
static void
swept_root_add(SweptSegm *sg, const SweptInc *q, const SweptTime *A, int sA,
  const SweptTime *B)
{
  double lo = A->t.lo, hi = B->t.hi;
  Ival c[3], s[3], d[SWEPT_NCOEF];
  swept_deriv(sg, q->f.c, d);
  double t = 0.5 * (lo + hi);
  for (int it = 0; it < 80 && lo < hi; it++)
  {
    if (! (t > lo && t < hi))
      break;
    swept_cs(sg, ival(t), c, s);
    Ival v = swept_eval(q->f.c, ival(t), c, s);
    if (v.lo <= 0.0 && v.hi >= 0.0)
      break;
    if ((v.lo > 0.0) == (sA > 0))
      lo = t;
    else
      hi = t;
    Ival dv = swept_eval(d, ival(t), c, s);
    double slope = 0.5 * (dv.lo + dv.hi);
    double next = (slope != 0.0) ? t - 0.5 * (v.lo + v.hi) / slope : lo;
    /* Every fourth step halves, so that the bracket shrinks from both ends */
    t = (next > lo && next < hi && it % 4 != 3) ? next : 0.5 * (lo + hi);
  }
  /* A bracket about the last value, its ends on the two sides of the root */
  for (double h = 0x1p-52; h < hi - lo; h *= 16.0)
  {
    double a = t - h, b = t + h;
    bool both = true;
    for (int k = 0; k < 2 && both; k++)
    {
      double e = k ? b : a;
      if (k ? (e >= hi) : (e <= lo))
        continue;
      swept_cs(sg, ival(e), c, s);
      int sign = ival_sign(swept_eval(q->f.c, ival(e), c, s));
      both = (sign == (k ? - sA : sA));
    }
    if (both)
    {
      lo = ival_fmax(lo, a);
      hi = ival_fmin(hi, b);
      break;
    }
  }
  SweptTime *m = swept_time_new();
  m->t.lo = lo;
  m->t.hi = hi;
  swept_cs(sg, m->t, m->c, m->s);
  m->cs = true;
  /* At the root of the derivative of a contact that may graze, the contact is
   * 0 or twice its constant */
  if (swept_inc_past(q, m->t, m->c, m->s) || (q->graze &&
      ival_sign(swept_eval(q->graze->c, m->t, m->c, m->s)) != 2 &&
      ival_sign(swept_eval(q->graze->c, m->t, m->c, m->s)) != 0))
  {
    swept_time_free(m);
    return;
  }
  /* The vertex changes side of the line of the edge while it is between the
   * ends of the edge, so it is on the edge */
  if (sg->first && ! q->graze && swept_inc_within(q, m->t, m->c, m->s))
  {
    sg->met = true;
    swept_time_free(m);
    return;
  }
  m->g = palloc(sizeof(SweptFun));
  *m->g = q->f;
  m->f = m->g;
  if (q->graze)
  {
    m->f = palloc(sizeof(SweptFun));
    *m->f = *q->graze;
  }
  swept_event_add(sg, m);
  return;
}

/** Order of the last derivative #swept_flat_end reads */
#define SWEPT_NFLAT 3

/**
 * @brief Add to @p d the exact coefficients of a part of the derivative of a
 * function in t
 * @details The step of an angle is the difference of its two values and, where
 * it holds a whole turn, 2 pi more or less. The derivative is thus the one
 * for that difference, plus 2 pi times the one for the turn alone
 * @param[in] turn True for the part of the turns
 */
static void
swept_deriv_exact(SweptSegm *sg, DyadicWide * const *c, bool turn,
  DyadicWide **d)
{
  DyadicWideArena *ar = &sg->keep;
  DyadicWide *w[3];
  for (int k = 0; k < 2; k++)
    w[k] = turn ? dyadic_wide_of_int64(ar, sg->turn[k] > 0 ? 1 :
        (sg->turn[k] < 0 ? -1 : 0)) :
      dyadic_wide_sub(ar, dyadic_wide_of_double(ar, sg->th1[k]),
        dyadic_wide_of_double(ar, sg->th0[k]));
  w[2] = dyadic_wide_sub(ar, w[1], w[0]);
  if (! turn)
    d[SWEPT_ONE] = dyadic_wide_add(ar, d[SWEPT_ONE], c[SWEPT_T]);
  for (int k = 0; k < 2; k++)
  {
    /* (a0 + a1 t) cos + (a2 + a3 t) sin */
    DyadicWide * const *a = &c[SWEPT_ANG(k)];
    DyadicWide **r = &d[SWEPT_ANG(k)];
    r[0] = dyadic_wide_add(ar, r[0], dyadic_wide_mul(ar, w[k], a[2]));
    r[1] = dyadic_wide_add(ar, r[1], dyadic_wide_mul(ar, w[k], a[3]));
    r[2] = dyadic_wide_sub(ar, r[2], dyadic_wide_mul(ar, w[k], a[0]));
    r[3] = dyadic_wide_sub(ar, r[3], dyadic_wide_mul(ar, w[k], a[1]));
    if (turn)
      continue;
    r[0] = dyadic_wide_add(ar, r[0], a[1]);
    r[2] = dyadic_wide_add(ar, r[2], a[3]);
  }
  d[SWEPT_PC] = dyadic_wide_add(ar, d[SWEPT_PC],
    dyadic_wide_mul(ar, w[2], c[SWEPT_PS]));
  d[SWEPT_PS] = dyadic_wide_sub(ar, d[SWEPT_PS],
    dyadic_wide_mul(ar, w[2], c[SWEPT_PC]));
  return;
}

/**
 * @brief Return true where the derivatives of a function of an order below
 * @p order are zero at an exact time at which the function is, while the one
 * of that order is not zero over times that this one bounds: the function has
 * no other zero in them
 * @details Each derivative is a polynomial in 2 pi whose coefficients are
 * functions of exact coefficients, so it is zero where each of them is
 */
static bool
swept_flat_end(SweptSegm *sg, SweptFun *f, const SweptTime *m, int order)
{
  assert(order <= SWEPT_NFLAT);
  if (order == 0)
    return false;
  swept_fun_wide(sg, f);
  /* The coefficient of each power of 2 pi */
  SweptFun part[SWEPT_NFLAT];
  memset(part, 0, sizeof(part));
  part[0] = *f;
  bool turn = (sg->turn[0] != 0 || sg->turn[1] != 0);
  for (int i = 1; i < order; i++)
  {
    for (int j = turn ? i : 0; j >= 0; j--)
    {
      SweptFun d;
      memset(&d, 0, sizeof(SweptFun));
      d.wide = true;
      for (int k = 0; k < SWEPT_NCOEF; k++)
        d.w[k] = dyadic_wide_zero(&sg->keep);
      if (j < i)
        swept_deriv_exact(sg, part[j].w, false, d.w);
      if (j > 0)
        swept_deriv_exact(sg, part[j - 1].w, true, d.w);
      if (! swept_zero_at(sg, &d, m))
        return false;
      part[j] = d;
    }
  }
  return true;
}

/**
 * @brief Return true where the contact of a body that turns about a fixed
 * centre grazes: the function is K + C cos a + S sin a of one angle, with
 * K^2 = C^2 + S^2
 * @param[out] g Function -C sin a + S cos a, whose roots are the extremes of
 * the contact
 */
static bool
swept_grazes(SweptSegm *sg, SweptFun *f, SweptFun *g)
{
  int k = swept_one_angle(sg, f);
  if (k < 0)
    return false;
  DyadicWideArena *ar = &sg->keep;
  const DyadicWide *K = f->w[SWEPT_ONE], *C = f->w[SWEPT_COS[k]],
    *S = f->w[SWEPT_SIN[k]];
  if (dyadic_wide_cmp(dyadic_wide_mul(ar, K, K), dyadic_wide_add(ar,
      dyadic_wide_mul(ar, C, C), dyadic_wide_mul(ar, S, S))) != 0)
    return false;
  memset(g, 0, sizeof(SweptFun));
  for (int i = 0; i < SWEPT_NCOEF; i++)
  {
    g->w[i] = dyadic_wide_zero(ar);
    g->c[i] = ival(0.0);
  }
  g->w[SWEPT_COS[k]] = dyadic_wide_signed(ar, S, 1);
  g->w[SWEPT_SIN[k]] = dyadic_wide_signed(ar, C, -1);
  g->c[SWEPT_COS[k]] = ival_of_wide_interval(wide_interval_point(g->w[SWEPT_COS[k]]));
  g->c[SWEPT_SIN[k]] = ival_of_wide_interval(wide_interval_point(g->w[SWEPT_SIN[k]]));
  g->wide = true;
  return true;
}

/* Answers of #swept_cell */
#define SWEPT_CELL_NONE  0   /* No event */
#define SWEPT_CELL_MONO  1   /* The function is monotone */
#define SWEPT_CELL_OPEN  2   /* Neither is proven */

/**
 * @brief Read the function of an incidence over a cell of time
 * @details It is enclosed by its value and its derivative at the middle of
 * the cell and its second derivative over the cell
 * @param[in] depth Number of halvings that gave the cell
 * @param[out] order Order of the first derivative from the second on that is
 * proven not to be zero over the cell, 0 for none up to #SWEPT_NFLAT
 */
static int
swept_cell(SweptSegm *sg, SweptInc *q, const SweptTime *A, const SweptTime *B,
  int depth, int *order)
{
  Ival T = { A->t.lo, B->t.hi };
  double mid = 0.5 * (T.lo + T.hi);
  Ival h = ival_sub(T, ival(mid));
  Ival c[3], s[3], cm[3], sm[3], d[SWEPT_NCOEF], dd[SWEPT_NCOEF];
  swept_cs(sg, T, c, s);
  *order = 0;
  if (swept_inc_past(q, T, c, s))
    return SWEPT_CELL_NONE;
  swept_cs(sg, ival(mid), cm, sm);
  swept_deriv(sg, q->f.c, d);
  swept_deriv(sg, d, dd);
  Ival v = swept_eval(q->f.c, ival(mid), cm, sm);
  Ival v1 = swept_eval(d, ival(mid), cm, sm);
  Ival v2 = swept_eval(dd, T, c, s);
  if (v2.lo > 0.0 || v2.hi < 0.0)
    *order = 2;
  Ival slope = ival_add(v1, ival_mul(v2, h));
  Ival value = ival_add(v, ival_mul(ival_hull(v1, slope), h));
  if (value.lo > 0.0 || value.hi < 0.0)
    return SWEPT_CELL_NONE;
  if (slope.lo > 0.0 || slope.hi < 0.0)
    return SWEPT_CELL_MONO;
  if (T.hi - T.lo > SWEPT_CELL_WIDE)
    return SWEPT_CELL_OPEN;

  /* The same in exact values */
  int l = Min(depth / SWEPT_DEPTH_LEVEL, SWEPT_NLEVEL - 1);
  if (! swept_time_level(sg, (SweptTime *) A, l) ||
      ! swept_time_level(sg, (SweptTime *) B, l))
    return SWEPT_CELL_OPEN;
  DyadicWideArena *ar = &sg->work;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  WideInterval wt = { A->tw[l].lo, B->tw[l].hi };
  WideInterval wm = wide_interval_point(dyadic_wide_mid(ar, wt.lo, wt.hi));
  WideInterval wh = wide_interval_sub(ar, wt, wm);
  WideInterval wc[3], ws[3], wcm[3], wsm[3];
  int result = SWEPT_CELL_OPEN;
  if (swept_cs_wide(sg, ar, wt, false, l, wc, ws) &&
      swept_cs_wide(sg, ar, wm, false, l, wcm, wsm))
  {
    WideInterval f0[SWEPT_NCOEF], f1[SWEPT_NCOEF], f2[SWEPT_NCOEF];
    swept_coefs_wide(sg, &q->f, f0);
    swept_deriv_wide(sg, ar, f0, l, f1);
    swept_deriv_wide(sg, ar, f1, l, f2);
    WideInterval u = swept_eval_wide(ar, f0, wm, wcm, wsm);
    WideInterval u1 = swept_eval_wide(ar, f1, wm, wcm, wsm);
    WideInterval u2 = swept_eval_wide(ar, f2, wt, wc, ws);
    WideInterval us = wide_interval_add(ar, u1, wide_interval_mul(ar, u2,
      wh));
    /* The slope over the cell holds its value at the middle */
    WideInterval uv = wide_interval_add(ar, u, wide_interval_mul(ar, us, wh));
    if (wide_interval_sign(u2) != 2)
      *order = 2;
    else if (depth > SWEPT_DEPTH_GRAZE)
    {
      WideInterval f3[SWEPT_NCOEF];
      swept_deriv_wide(sg, ar, f2, l, f3);
      *order = (wide_interval_sign(swept_eval_wide(ar, f3, wt, wc, ws)) != 2) ?
        3 : 0;
    }
    if (wide_interval_sign(uv) != 2)
      result = SWEPT_CELL_NONE;
    else if (wide_interval_sign(us) != 2)
      result = SWEPT_CELL_MONO;
  }
  dyadic_wide_arena_release(ar, mark);
  return result;
}

/**
 * @brief Add the events of an incidence strictly between two exact times
 * @param[in] q Incidence
 * @param[in] A,B Times
 * @param[in] sA,sB Signs of the function at them
 * @param[in] depth Number of halvings that gave the cell
 * @param[out] graze Set where the contact grazes, the events then being those
 * of its derivative, which the caller finds
 * @return False where the events are not decided
 */
static bool
swept_isolate(SweptSegm *sg, SweptInc *q, SweptTime *A, int sA, SweptTime *B,
  int sB, int depth, bool *graze)
{
  int order;
  int cell = swept_cell(sg, q, A, B, depth, &order);
  if (cell == SWEPT_CELL_NONE)
    return true;
  if (cell == SWEPT_CELL_MONO)
  {
    if (sA * sB < 0)
      swept_root_add(sg, q, A, sA, B);
    return true;
  }
  if (depth == SWEPT_DEPTH_GRAZE && ! q->graze)
  {
    SweptFun g;
    if (swept_grazes(sg, &q->f, &g))
    {
      *graze = true;
      return true;
    }
  }
  /* An end at which the function and its first derivatives are zero */
  if (depth > SWEPT_DEPTH_GRAZE && order != 0 &&
      ((sA == 0 && swept_flat_end(sg, &q->f, A, order)) ||
       (sB == 0 && swept_flat_end(sg, &q->f, B, order))))
    return true;
  if (depth > SWEPT_DEPTH)
  {
    sg->failed = true;
    return false;
  }
  /* Halve the cell, at a double where one lies inside */
  double mid = 0.5 * (A->t.hi + B->t.lo);
  SweptTime *M;
  if (mid > A->t.hi && mid < B->t.lo && B->t.lo - A->t.hi > 0x1p-46)
    M = swept_time_double(sg, mid);
  else
  {
    int l = (depth < 100) ? 0 : SWEPT_NLEVEL - 1;
    if (! swept_time_level(sg, A, l) || ! swept_time_level(sg, B, l))
    {
      sg->failed = true;
      return false;
    }
    M = swept_time_wide(sg, dyadic_wide_mid(&sg->keep, A->tw[l].hi,
      B->tw[l].lo));
  }
  int sM = swept_sign(sg, &q->f, M);
  bool result = (sM != 2) &&
    swept_isolate(sg, q, A, sA, M, sM, depth + 1, graze);
  if (result && ! *graze)
    result = swept_isolate(sg, q, M, sM, B, sB, depth + 1, graze);
  /* A zero at the middle is an event */
  if (result && ! *graze && sM == 0 && (! q->graze ||
      swept_sign(sg, q->graze, M) == 0))
    swept_event_add(sg, M);
  else
    swept_time_free(M);
  return result && ! sg->failed;
}

/**
 * @brief Return -1, 0 or 1 as a time is before, at or after another, and 2,
 * the segment failing, where it is not decided
 */
static int
swept_time_cmp(SweptSegm *sg, SweptTime *a, SweptTime *b)
{
  if (a->t.hi < b->t.lo)
    return -1;
  if (b->t.hi < a->t.lo)
    return 1;
  if (a->n && b->n)
  {
    DyadicWideMark mark = dyadic_wide_arena_mark(&sg->work);
    int r = dyadic_wide_product_cmp(&sg->work, a->n, b->d, b->n, a->d);
    dyadic_wide_arena_release(&sg->work, mark);
    return (r > 0) - (r < 0);
  }
  /* Each time is the one point where the functions of both are zero */
  if (! a->n && ! b->n && swept_turn_root(sg, a->g, a, b->g) &&
      swept_turn_root(sg, b->g, b, a->g))
    return 0;
  bool same;
  if (a->n || b->n)
    /* The function of the root is monotone about it, so that a zero of it in
     * the same interval is the root */
    same = swept_zero_at(sg, a->n ? b->g : a->g, a->n ? a : b);
  else
    same = swept_same_root(sg, a->g, b->g);
  if (same)
  {
    if (sg->linear)
      return 0;
    /* One root of the function lies in the two intervals together */
    const SweptTime *m = a->n ? b : a;
    Ival T = ival_hull(a->t, b->t), c[3], s[3], d[SWEPT_NCOEF];
    swept_cs(sg, T, c, s);
    swept_deriv(sg, m->g->c, d);
    int sign = ival_sign(swept_eval(d, T, c, s));
    if (sign == 1 || sign == -1)
      return 0;
  }
  for (int l = 0; l < SWEPT_NLEVEL; l++)
  {
    if (! swept_time_level(sg, a, l) || ! swept_time_level(sg, b, l))
      break;
    if (dyadic_wide_cmp(a->tw[l].hi, b->tw[l].lo) < 0)
      return -1;
    if (dyadic_wide_cmp(b->tw[l].hi, a->tw[l].lo) < 0)
      return 1;
  }
  sg->failed = true;
  return 2;
}

/**
 * @brief Return the exact time at which every part of a function that varies
 * with the time is zero, or NULL where it has none
 * @details Such a function is (t - t0) (K + C cos a + S sin a), that of a
 * vertex at the centre of its body, or of an edge on the line of the centre
 * of its body that the other vertex passes through. The pairs of its
 * coefficients in 1 and t are then in one ratio, which is tested on their
 * enclosures first
 */
static SweptTime *
swept_exact_root(SweptSegm *sg, SweptFun *f)
{
  static const int pair[5] = { SWEPT_ONE, SWEPT_ANG(0), SWEPT_ANG(0) + 2,
    SWEPT_ANG(1), SWEPT_ANG(1) + 2 };
  if (ival_sign(f->c[SWEPT_PC]) == 1 || ival_sign(f->c[SWEPT_PC]) == -1 ||
      ival_sign(f->c[SWEPT_PS]) == 1 || ival_sign(f->c[SWEPT_PS]) == -1)
    return NULL;
  for (int i = 0; i < 5; i++)
    for (int j = i + 1; j < 5; j++)
    {
      Ival r = ival_sub(ival_mul(f->c[pair[i]], f->c[pair[j] + 1]),
        ival_mul(f->c[pair[i] + 1], f->c[pair[j]]));
      if (r.lo > 0.0 || r.hi < 0.0)
        return NULL;
    }
  swept_fun_wide(sg, f);
  if (wide_sign(f->w[SWEPT_PC]) != 0 || wide_sign(f->w[SWEPT_PS]) != 0)
    return NULL;
  int p = 0;
  while (p < 5 && wide_sign(f->w[pair[p] + 1]) == 0)
    p++;
  if (p == 5)
    return NULL;
  /* t0 = n / d, with 0 < n < d */
  DyadicWideArena *ar = &sg->keep;
  int sign = wide_sign(f->w[pair[p] + 1]);
  DyadicWide *n = dyadic_wide_signed(ar, f->w[pair[p]], - sign);
  DyadicWide *d = dyadic_wide_signed(ar, f->w[pair[p] + 1], sign);
  if (wide_sign(n) <= 0 || dyadic_wide_cmp(n, d) >= 0)
    return NULL;
  for (int i = 0; i < 5; i++)
    if (wide_sign(dyadic_wide_add(ar, dyadic_wide_mul(ar, f->w[pair[i]], d),
        dyadic_wide_mul(ar, f->w[pair[i] + 1], n))) != 0)
      return NULL;
  return swept_time_ratio(sg, n, d);
}

/**
 * @brief Add the events of an incidence between two exact times
 * @param[out] zA,zB Set where the vertex is on the line of the edge at each
 * of them, where they are read @nullable
 */
static bool
swept_inc_events(SweptSegm *sg, SweptInc *q, SweptTime *A, SweptTime *B,
  bool *zA, bool *zB)
{
  int sA = swept_sign(sg, &q->f, A), sB = swept_sign(sg, &q->f, B);
  if (sA == 2 || sB == 2)
    return false;
  if (zA && sA == 0)
    *zA = true;
  if (zB && sB == 0)
    *zB = true;
  if (sg->linear)
  {
    /* The function is linear in t */
    if (sA * sB >= 0)
      return true;
    Ival v0 = swept_eval(q->f.c, A->t, A->c, A->s);
    Ival v1 = swept_eval(q->f.c, B->t, B->c, B->s);
    SweptTime *m = swept_time_new();
    m->t.lo = 0.0;
    m->t.hi = 1.0;
    Ival dv = ival_sub(v0, v1);
    if (dv.lo > 0.0 || dv.hi < 0.0)
    {
      Ival t = ival_div(v0, dv);
      m->t.lo = ival_fmax(t.lo, 0.0);
      m->t.hi = ival_fmin(t.hi, 1.0);
    }
    swept_cs(sg, m->t, m->c, m->s);
    m->cs = true;
    swept_inc_along(sg, q);
    if (swept_inc_past(q, m->t, m->c, m->s))
    {
      swept_time_free(m);
      return true;
    }
    /* See #swept_root_add */
    if (sg->first && swept_inc_within(q, m->t, m->c, m->s))
    {
      sg->met = true;
      swept_time_free(m);
      return true;
    }
    m->f = m->g = palloc(sizeof(SweptFun));
    *m->f = q->f;
    swept_event_add(sg, m);
    return true;
  }
  /* The zero of a factor in t is an event, and cuts the interval */
  SweptTime *m = swept_exact_root(sg, &q->f);
  if (m)
  {
    int ra = swept_time_cmp(sg, A, m), rb = swept_time_cmp(sg, m, B);
    if (ra == 2 || rb == 2)
    {
      swept_time_free(m);
      return false;
    }
    if (ra < 0 && rb < 0)
    {
      bool left = false, right = false;
      bool result = swept_isolate(sg, q, A, sA, m, 0, 0, &left) && ! left &&
        swept_isolate(sg, q, m, 0, B, sB, 0, &right) && ! right;
      swept_event_add(sg, m);
      if (! result)
        sg->failed = true;
      return result;
    }
    swept_time_free(m);
  }
  bool graze = false;
  int nev = sg->nev;
  if (! swept_isolate(sg, q, A, sA, B, sB, 0, &graze))
    return false;
  if (! graze)
    return true;
  /* The contact is zero at the roots of its derivative where it is not twice
   * its constant */
  while (sg->nev > nev)
    swept_time_free(sg->ev[--sg->nev]);
  SweptInc r = *q;
  SweptFun contact = q->f;
  (void) swept_grazes(sg, &contact, &r.f);
  r.graze = &contact;
  sA = swept_sign(sg, &r.f, A);
  sB = swept_sign(sg, &r.f, B);
  if (sA == 2 || sB == 2)
    return false;
  graze = false;
  return swept_isolate(sg, &r, A, sA, B, sB, 0, &graze);
}

/**
 * @brief Return a time strictly between two times of a segment, or NULL, the
 * segment failing, where none is found
 */
static SweptTime *
swept_time_between(SweptSegm *sg, SweptTime *a, SweptTime *b)
{
  double t = 0.5 * (a->t.hi + b->t.lo);
  if (t > a->t.hi && t < b->t.lo)
    return swept_time_double(sg, t);
  for (int l = 0; l < SWEPT_NLEVEL; l++)
  {
    if (! swept_time_level(sg, a, l) || ! swept_time_level(sg, b, l))
      break;
    if (dyadic_wide_cmp(a->tw[l].hi, b->tw[l].lo) < 0)
      return swept_time_wide(sg, dyadic_wide_mid(&sg->keep, a->tw[l].hi,
        b->tw[l].lo));
  }
  sg->failed = true;
  return NULL;
}

/**
 * @brief Set the boxes of the paths of the vertices of the two bodies in a
 * segment, and mark the edges and the vertices of a geometry at rest that the
 * other body may reach
 * @details A vertex of a body that does not turn is on the segment between
 * its two positions, and one of a body that turns is at its distance from the
 * centre, which moves on a segment
 */
static void
swept_segm_paths(SweptSegm *sg)
{
  double body[4] = { DBL_MAX, DBL_MAX, -DBL_MAX, -DBL_MAX };
  for (int k = 0; k < 2; k++)
  {
    /* The path of a vertex at rest is the vertex */
    const SweptGeom *g = sg->g[k];
    if (sg->still[k])
      continue;
    if (! sg->path[k])
    {
      sg->path[k] = palloc(sizeof(double) * 4 * Max(g->nvert, 1));
      sg->ends[k] = palloc(sizeof(Ival) * 4 * Max(g->nvert, 1));
    }
    double *path = sg->path[k];
    Ival *ends = sg->ends[k];
    bool zero = (sg->th0[k] == 0.0 && sg->th1[k] == 0.0);
    Ival c = ival(1.0), s = ival(0.0), C[2];
    if (! zero && ! sg->rot[k])
      ival_cos_sin(ival(sg->th0[k]), &c, &s);
    for (int i = 0; i < 2; i++)
    {
      C[i].lo = Min(sg->c0[k][i], sg->c1[k][i]);
      C[i].hi = Max(sg->c0[k][i], sg->c1[k][i]);
    }
    for (int v = 0; v < g->nvert; v++)
    {
      const double *u = &g->xy[2 * v];
      Ival r[2] = { ival(u[0]), ival(u[1]) };
      if (sg->rot[k])
      {
        double d = hypot(u[0], u[1]) * (1.0 + 0x1p-50);
        r[0].lo = r[1].lo = -d;
        r[0].hi = r[1].hi = d;
      }
      else if (! zero)
      {
        r[0] = ival_sub(ival_mul(c, ival(u[0])), ival_mul(s, ival(u[1])));
        r[1] = ival_dot(s, c, ival(u[0]), ival(u[1]));
      }
      for (int i = 0; i < 2; i++)
      {
        Ival q;
        if (sg->linear)
        {
          ends[4 * v + i] = ival_add(ival(sg->c0[k][i]), r[i]);
          ends[4 * v + 2 + i] = ival_add(ival(sg->c1[k][i]), r[i]);
          q = ival_hull(ends[4 * v + i], ends[4 * v + 2 + i]);
        }
        else
          q = ival_add(C[i], r[i]);
        path[4 * v + i] = q.lo;
        path[4 * v + 2 + i] = q.hi;
        if (k == 0)
        {
          body[i] = Min(body[i], q.lo);
          body[2 + i] = Max(body[2 + i], q.hi);
        }
      }
    }
  }
  if (! sg->active)
    return;
  const SweptGeom *g = sg->g[1];
  sg->nvlist = 0;
  for (int v = 0; v < g->nvert; v++)
  {
    const double *p = &g->xy[2 * v];
    uint8 code = (uint8) ((p[0] < body[0]) | (p[0] > body[2]) << 1 |
      (p[1] < body[1]) << 2 | (p[1] > body[3]) << 3);
    sg->vcode[v] = code;
    if (code == 0)
      sg->vlist[sg->nvlist++] = v;
  }
  /* An edge whose ends are beyond one side is beyond it */
  for (int e = 0; e < g->nedge; e++)
    sg->active[e] = (sg->vcode[g->ea[e]] & sg->vcode[g->eb[e]]) == 0;
  return;
}

/**
 * @brief Return the box of the path of a vertex, that of a geometry at rest
 * being the vertex
 */
static inline const double *
swept_path(const SweptSegm *sg, int k, int v, double *buf)
{
  if (! sg->still[k])
    return &sg->path[k][4 * v];
  buf[0] = buf[2] = sg->g[k]->xy[2 * v];
  buf[1] = buf[3] = sg->g[k]->xy[2 * v + 1];
  return buf;
}

/**
 * @brief Enclose the position of a vertex at the start, for @p i = 0, or at
 * the end of a segment in which no angle varies
 */
static inline void
swept_end(const SweptSegm *sg, int k, int v, int i, Ival *p)
{
  if (sg->still[k])
  {
    p[0] = ival(sg->g[k]->xy[2 * v]);
    p[1] = ival(sg->g[k]->xy[2 * v + 1]);
    return;
  }
  p[0] = sg->ends[k][4 * v + 2 * i];
  p[1] = sg->ends[k][4 * v + 2 * i + 1];
  return;
}

/**
 * @brief Return true where the enclosures of the positions at the two ends of
 * a segment in which no angle varies prove that a vertex does not meet an edge
 * @details To the edge the vertex moves on a segment. The two segments do not
 * meet where the ends of one are strictly on one side of the line of the other
 */
static inline bool
swept_paths_apart(const SweptSegm *sg, int x, int a, int b, int v)
{
  /* The edge, and the vertex at each end from the start of the edge */
  Ival p[2], q[2], e[2], r[2][2];
  swept_end(sg, x, a, 0, p);
  swept_end(sg, x, b, 0, q);
  e[0] = ival_sub(q[0], p[0]);
  e[1] = ival_sub(q[1], p[1]);
  for (int i = 0; i < 2; i++)
  {
    swept_end(sg, x, a, i, p);
    swept_end(sg, 1 - x, v, i, q);
    r[i][0] = ival_sub(q[0], p[0]);
    r[i][1] = ival_sub(q[1], p[1]);
  }
  Ival s0 = ival_cross(e[0], e[1], r[0][0], r[0][1]);
  Ival s1 = ival_cross(e[0], e[1], r[1][0], r[1][1]);
  if ((s0.lo > 0.0 && s1.lo > 0.0) || (s0.hi < 0.0 && s1.hi < 0.0))
    return true;
  Ival dx = ival_sub(r[1][0], r[0][0]), dy = ival_sub(r[1][1], r[0][1]);
  s0 = ival_cross(dx, dy, r[0][0], r[0][1]);
  s1 = ival_cross(dx, dy, ival_sub(r[0][0], e[0]), ival_sub(r[0][1], e[1]));
  return (s0.lo > 0.0 && s1.lo > 0.0) || (s0.hi < 0.0 && s1.hi < 0.0);
}

/**
 * @brief Set the events of a segment, in order, its two ends included
 * @return False where they are not decided
 */
static bool
swept_segm_events(SweptSegm *sg)
{
  /* The ends of the segment, and the times at which an angle that varies is 0
   * and two angles are equal: exact times at which different incidences may
   * meet */
  SweptTime *fix[5];
  int nfix = 0;
  fix[nfix++] = swept_time_double(sg, 0.0);
  for (int k = 0; k < 3 && ! sg->linear; k++)
  {
    if (! sg->rot[k])
      continue;
    DyadicWideArena *ar = &sg->keep;
    const DyadicWide *t0, *t1;
    if (k < 2)
    {
      t0 = dyadic_wide_of_double(ar, sg->th0[k]);
      t1 = dyadic_wide_of_double(ar, sg->th1[k]);
    }
    else
    {
      t0 = dyadic_wide_sub(ar, dyadic_wide_of_double(ar, sg->th0[1]),
        dyadic_wide_of_double(ar, sg->th0[0]));
      t1 = dyadic_wide_sub(ar, dyadic_wide_of_double(ar, sg->th1[1]),
        dyadic_wide_of_double(ar, sg->th1[0]));
    }
    if (wide_sign(t0) * wide_sign(t1) >= 0)
      continue;
    /* t = t0 / (t0 - t1), with a positive divisor */
    DyadicWide *d = dyadic_wide_sub(ar, t0, t1);
    int sign = wide_sign(d);
    DyadicWide *n = dyadic_wide_signed(ar, t0, sign);
    d = dyadic_wide_signed(ar, d, sign);
    /* A part of a whole turn is added to the angle elsewhere */
    if ((k < 2 ? sg->turn[k] : sg->turn[1] - sg->turn[0]) != 0 &&
        swept_quarter(ar, n, d) < 0)
      continue;
    SweptTime *m = swept_time_ratio(sg, n, d);
    if (! m)
      continue;
    /* In order, each once */
    int i = nfix, r = -1;
    while (i > 1 && (r = swept_time_cmp(sg, m, fix[i - 1])) < 0)
      i--;
    if (i > 1 && r == 0)
    {
      swept_time_free(m);
      continue;
    }
    for (int j = nfix; j > i; j--)
      fix[j] = fix[j - 1];
    fix[i] = m;
    nfix++;
  }
  fix[nfix++] = swept_time_double(sg, 1.0);

  bool result = true, undecided = false;
  for (int x = 0; x < 2 && result && ! sg->met; x++)
  {
    const SweptGeom *g = sg->g[x], *o = sg->g[1 - x];
    const bool *eact = (x == 1) ? sg->active : NULL;
    const int *vlist = (x == 0 && sg->active) ? sg->vlist : NULL;
    int nv = vlist ? sg->nvlist : o->nvert;
    for (int e = 0; e < g->nedge && result && ! sg->met; e++)
    {
      if (eact && ! eact[e])
        continue;
      /* An edge is in the box of the paths of its ends */
      double ba[4], bb[4], bv[4];
      const double *pa = swept_path(sg, x, g->ea[e], ba);
      const double *pb = swept_path(sg, x, g->eb[e], bb);
      double box[4] = { Min(pa[0], pb[0]), Min(pa[1], pb[1]),
        Max(pa[2], pb[2]), Max(pa[3], pb[3]) };
      for (int j = 0; j < nv && result && ! sg->met; j++)
      {
        int v = vlist ? vlist[j] : j;
        const double *pv = swept_path(sg, 1 - x, v, bv);
        if (pv[0] > box[2] || pv[2] < box[0] || pv[1] > box[3] ||
            pv[3] < box[1])
          continue;
        if (sg->linear && swept_paths_apart(sg, x, g->ea[e], g->eb[e], v))
          continue;
        SweptInc q;
        swept_fun_set(sg, &q.f, x, g->ea[e], g->eb[e], g->ea[e], v, false);
        if (swept_fun_null(sg, &q.f))
        {
          sg->contact[0] = sg->contact[1] = true;
          continue;
        }
        /* In a translation they are read at a change of side only */
        q.along = false;
        if (! sg->linear)
          swept_inc_along(sg, &q);
        q.graze = NULL;
        for (int i = 0; i + 1 < nfix && result; i++)
          result = swept_inc_events(sg, &q, fix[i], fix[i + 1],
            (i == 0) ? &sg->contact[0] : NULL,
            (i == nfix - 2) ? &sg->contact[1] : NULL);
        /* A contact found later answers the ever form all the same */
        if (! result && sg->first)
        {
          undecided = result = true;
          sg->failed = false;
        }
      }
    }
  }
  for (int i = 0; i < nfix; i++)
    swept_event_add(sg, fix[i]);
  if (sg->met)
    return true;
  if (! result || undecided)
  {
    sg->failed = true;
    return false;
  }
  /* In order, each once */
  int n = 0;
  for (int i = 0; i < sg->nev; i++)
  {
    SweptTime *m = sg->ev[i];
    int lo = 0, hi = n;
    bool found = false, twin = false;
    while (lo < hi && ! found && ! twin)
    {
      int mid = (lo + hi) / 2;
      int r = swept_time_cmp(sg, m, sg->ev[mid]);
      SweptTime *o = sg->ev[mid];
      if (r == 2 && sg->close && m->level == SWEPT_NLEVEL &&
          o->level == SWEPT_NLEVEL && ! swept_time_bound(m) &&
          ! swept_time_bound(o) && ! o->twin)
      {
        /* Two times in one interval of the last precision inside the segment
         * are one where the answer changes there (#swept_segm_read) */
        o->twin = m;
        sg->failed = false;
        twin = true;
        continue;
      }
      if (r == 2)
      {
        /* The times from i on are kept for #swept_segm_clear */
        for (int j = i; j < sg->nev; j++)
          sg->ev[n++] = sg->ev[j];
        sg->nev = n;
        return false;
      }
      if (r == 0)
        found = true;
      else if (r < 0)
        hi = mid;
      else
        lo = mid + 1;
    }
    if (twin)
      continue;
    if (found)
    {
      swept_time_free(m);
      continue;
    }
    for (int j = n; j > lo; j--)
      sg->ev[j] = sg->ev[j - 1];
    sg->ev[lo] = m;
    n++;
  }
  sg->nev = n;
  /* A time read as another one lies between the same two times as it */
  for (int i = 0; i < n; i++)
  {
    SweptTime *m = (SweptTime *) sg->ev[i]->twin;
    if (m && ((i > 0 && swept_time_cmp(sg, sg->ev[i - 1], m) != -1) ||
        (i + 1 < n && swept_time_cmp(sg, m, sg->ev[i + 1]) != -1)))
    {
      sg->failed = true;
      return false;
    }
  }
  return true;
}

/**
 * @brief Free the values of a segment, which can then be set again
 */
static void
swept_segm_clear(SweptSegm *sg)
{
  for (int i = 0; i < sg->nev; i++)
    swept_time_free(sg->ev[i]);
  sg->nev = 0;
  dyadic_wide_arena_free(&sg->keep);
  dyadic_wide_arena_free(&sg->work);
  dyadic_wide_arena_init(&sg->keep);
  dyadic_wide_arena_init(&sg->work);
  return;
}

/*****************************************************************************
 * Positions at a time
 *****************************************************************************/

/**
 * @brief A point of a body, or the middle of two of its bodies' points
 */
typedef struct
{
  int k1, i1;      /**< Body and number of the first point */
  int k2, i2;      /**< Those of the second, the same for a point */
} SweptPt;

static inline SweptPt
swept_pt(int k, int i)
{
  SweptPt r = { k, i, k, i };
  return r;
}

/**
 * @brief Enclose the position of a point of a body at a time
 */
static inline void
swept_pos(SweptSegm *sg, SweptTime *m, int k, int i, Ival *x, Ival *y)
{
  const SweptGeom *g = sg->g[k];
  if (sg->still[k])
  {
    *x = ival(g->xy[2 * i]);
    *y = ival(g->xy[2 * i + 1]);
    return;
  }
  if (! m->pos[k])
  {
    if (! m->cs)
    {
      swept_cs(sg, m->t, m->c, m->s);
      m->cs = true;
    }
    Ival c[2];
    for (int j = 0; j < 2; j++)
    {
      c[j] = ival(sg->c0[k][j]);
      if (m->t.lo == 1.0 && m->t.hi == 1.0)
        c[j] = ival(sg->c1[k][j]);
      else if (sg->c0[k][j] != sg->c1[k][j])
        c[j] = ival_add(c[j], ival_mul(ival_sub(ival(sg->c1[k][j]), c[j]),
          m->t));
    }
    bool zero = (sg->th0[k] == 0.0 && sg->th1[k] == 0.0);
    m->pos[k] = palloc(sizeof(Ival) * 2 * g->npoint);
    for (int j = 0; j < g->npoint; j++)
    {
      Ival u = ival(g->xy[2 * j]), v = ival(g->xy[2 * j + 1]);
      Ival rx = zero ? u :
        ival_sub(ival_mul(m->c[k], u), ival_mul(m->s[k], v));
      Ival ry = zero ? v : ival_dot(m->s[k], m->c[k], u, v);
      m->pos[k][2 * j] = ival_add(c[0], rx);
      m->pos[k][2 * j + 1] = ival_add(c[1], ry);
    }
  }
  *x = m->pos[k][2 * i];
  *y = m->pos[k][2 * i + 1];
  return;
}

/**
 * @brief Enclose the position of a point of a body at a time, at a precision
 * the time is read at
 */
static void
swept_pos_wide(SweptSegm *sg, const SweptTime *m, int l, int k, int i,
  WideInterval *x, WideInterval *y)
{
  DyadicWideArena *ar = &sg->work;
  const double *p = &sg->g[k]->xy[2 * i];
  WideInterval u = wide_interval_of_double(ar, p[0]);
  WideInterval v = wide_interval_of_double(ar, p[1]);
  if (sg->still[k])
  {
    *x = u;
    *y = v;
    return;
  }
  WideInterval c[2];
  for (int j = 0; j < 2; j++)
  {
    DyadicWide *c0 = dyadic_wide_of_double(ar, sg->c0[k][j]);
    DyadicWide *dc = dyadic_wide_sub(ar,
      dyadic_wide_of_double(ar, sg->c1[k][j]), c0);
    c[j] = wide_interval_add(ar, wide_interval_point(c0),
      wide_interval_mul(ar, wide_interval_point(dc), m->tw[l]));
  }
  wide_interval_rotate(ar, m->cw[l][k], m->sw[l][k], u, v, x, y);
  *x = wide_interval_add(ar, c[0], *x);
  *y = wide_interval_add(ar, c[1], *y);
  return;
}

/* Tests of #swept_strict */
#define SWEPT_ORIENT  0   /* (q - p) x (r - p) */
#define SWEPT_DOT     1   /* (q - p) . (r - p) */
#define SWEPT_HEIGHT  2   /* h x (r - p), h the direction of a ray */

/* Directions of the ray that locates a point */
#define SWEPT_NRAY 5
static const double SWEPT_RAY[SWEPT_NRAY][2] =
  { { 1, 0 }, { 0, 1 }, { 3, 1 }, { -2, 5 }, { 7, -4 } };

/**
 * @brief Return the sign of a test on the positions of points at a time, 1 or
 * -1, and 0 where no precision up to @p nlevel separates it from zero
 */
static int
swept_strict(SweptSegm *sg, SweptTime *m, int test, int ray, SweptPt p,
  SweptPt q, SweptPt r, int nlevel)
{
  const SweptPt pt[3] = { p, q, r };
  int npt = (test == SWEPT_HEIGHT) ? 2 : 3;
  /* The height compares the points p and r */
  const SweptPt use[3] = { pt[0], (npt == 2) ? pt[2] : pt[1], pt[2] };
  Ival x[3], y[3];
  for (int i = 0; i < npt; i++)
  {
    swept_pos(sg, m, use[i].k1, use[i].i1, &x[i], &y[i]);
    if (use[i].k1 != use[i].k2 || use[i].i1 != use[i].i2)
    {
      Ival x2, y2;
      swept_pos(sg, m, use[i].k2, use[i].i2, &x2, &y2);
      x[i] = ival_mul(ival(0.5), ival_add(x[i], x2));
      y[i] = ival_mul(ival(0.5), ival_add(y[i], y2));
    }
  }
  Ival d1x = ival_sub(x[1], x[0]), d1y = ival_sub(y[1], y[0]), v;
  if (test == SWEPT_HEIGHT)
    v = ival_cross(ival(SWEPT_RAY[ray][0]), ival(SWEPT_RAY[ray][1]), d1x,
      d1y);
  else if (test == SWEPT_ORIENT)
    v = ival_cross(d1x, d1y, ival_sub(x[2], x[0]), ival_sub(y[2], y[0]));
  else
    v = ival_dot(d1x, d1y, ival_sub(x[2], x[0]), ival_sub(y[2], y[0]));
  if (v.lo > 0.0)
    return 1;
  if (v.hi < 0.0)
    return -1;
  DyadicWideArena *ar = &sg->work;
  for (int l = 0; l < nlevel; l++)
  {
    if (! swept_time_level(sg, m, l))
      return 0;
    DyadicWideMark mark = dyadic_wide_arena_mark(ar);
    WideInterval wx[3], wy[3], w;
    for (int i = 0; i < npt; i++)
    {
      /* Twice the position, so that the middle of two points is exact */
      WideInterval x2, y2;
      swept_pos_wide(sg, m, l, use[i].k1, use[i].i1, &wx[i], &wy[i]);
      swept_pos_wide(sg, m, l, use[i].k2, use[i].i2, &x2, &y2);
      wx[i] = wide_interval_add(ar, wx[i], x2);
      wy[i] = wide_interval_add(ar, wy[i], y2);
    }
    WideInterval ex = wide_interval_sub(ar, wx[1], wx[0]);
    WideInterval ey = wide_interval_sub(ar, wy[1], wy[0]);
    WideInterval fx, fy;
    if (test == SWEPT_HEIGHT)
    {
      fx = ex;
      fy = ey;
      ex = wide_interval_of_double(ar, SWEPT_RAY[ray][0]);
      ey = wide_interval_of_double(ar, SWEPT_RAY[ray][1]);
    }
    else
    {
      fx = wide_interval_sub(ar, wx[2], wx[0]);
      fy = wide_interval_sub(ar, wy[2], wy[0]);
    }
    w = (test == SWEPT_DOT) ? wide_interval_dot2(ar, ex, ey, fx, fy) :
      wide_interval_cross(ar, ex, ey, fx, fy);
    int sign = wide_interval_sign(w);
    dyadic_wide_arena_release(ar, mark);
    if (sign != 2)
      return sign;
  }
  return 0;
}

/**
 * @brief Return the sign of the cross or the dot product of an edge of the
 * body @p x and the vector from its vertex @p o to a vertex of the other body
 * at a time, see #swept_sign
 */
static int
swept_side(SweptSegm *sg, SweptTime *m, int x, int a, int b, int o, int v,
  bool dot)
{
  Ival px[4], py[4];
  swept_pos(sg, m, x, a, &px[0], &py[0]);
  swept_pos(sg, m, x, b, &px[1], &py[1]);
  swept_pos(sg, m, x, o, &px[2], &py[2]);
  swept_pos(sg, m, 1 - x, v, &px[3], &py[3]);
  Ival ex = ival_sub(px[1], px[0]), ey = ival_sub(py[1], py[0]);
  Ival wx = ival_sub(px[3], px[2]), wy = ival_sub(py[3], py[2]);
  Ival r = dot ? ival_dot(ex, ey, wx, wy) : ival_cross(ex, ey, wx, wy);
  if (r.lo > 0.0)
    return 1;
  if (r.hi < 0.0)
    return -1;
  SweptFun f;
  swept_fun_set(sg, &f, x, a, b, o, v, dot);
  return swept_sign(sg, &f, m);
}

/*****************************************************************************
 * The relationship at a time
 *****************************************************************************/

/* Parts of a region an edge meets */
#define SWEPT_INT  1   /* Interior */
#define SWEPT_BDY  2   /* Boundary */
#define SWEPT_EXT  4   /* Exterior */
#define SWEPT_FAIL 8   /* Not decided */

/**
 * @brief Return the side of a horizontal or vertical ray, of height @p h, a
 * vertex is on, 1 or -1, and 0 where its enclosure does not tell
 */
static inline int
swept_height(SweptSegm *sg, SweptTime *m, int y, int v, int ray, Ival h)
{
  if (sg->still[y])
  {
    double q = sg->g[y]->xy[2 * v + (ray == 0)];
    int side = (q > h.hi) - (q < h.lo);
    return (ray == 0) ? side : - side;
  }
  Ival qx, qy;
  swept_pos(sg, m, y, v, &qx, &qy);
  /* The product of (0, 1) and a vector is the opposite of its x */
  if (ray == 0)
    return (qy.lo > h.hi) ? 1 : ((qy.hi < h.lo) ? -1 : 0);
  return (qx.hi < h.lo) ? 1 : ((qx.lo > h.hi) ? -1 : 0);
}

/**
 * @brief Return #SWEPT_INT or #SWEPT_EXT as a point that is not on the edges
 * @p e0 to @p e1 of the body @p y is inside or outside the region they bound
 */
static int
swept_locate(SweptSegm *sg, SweptTime *m, int y, int e0, int e1, SweptPt p)
{
  const SweptGeom *g = sg->g[y];
  /* A ray whose line passes no vertex within the precision */
  for (int nlevel = 0; nlevel <= SWEPT_NLEVEL; nlevel += SWEPT_NLEVEL)
    for (int ray = 0; ray < SWEPT_NRAY; ray++)
    {
      /* The heights over a horizontal or a vertical ray are differences of
       * one coordinate, which their enclosures compare */
      Ival px[2], py[2], hp;
      bool quick = (nlevel == 0 && ray < 2);
      if (quick)
      {
        swept_pos(sg, m, p.k1, p.i1, &px[0], &py[0]);
        swept_pos(sg, m, p.k2, p.i2, &px[1], &py[1]);
        hp = (ray == 0) ? ival_mul(ival(0.5), ival_add(py[0], py[1])) :
          ival_mul(ival(0.5), ival_add(px[0], px[1]));
      }
      bool inside = false, known = true;
      int last = -1, lasth = 0;
      for (int e = e0; e < e1 && known; e++)
      {
        SweptPt a = swept_pt(y, g->ea[e]), b = swept_pt(y, g->eb[e]);
        int ha = lasth, hb;
        if (g->ea[e] != last)
          ha = quick ? swept_height(sg, m, y, g->ea[e], ray, hp) :
            swept_strict(sg, m, SWEPT_HEIGHT, ray, p, p, a, nlevel);
        hb = quick ? swept_height(sg, m, y, g->eb[e], ray, hp) :
          swept_strict(sg, m, SWEPT_HEIGHT, ray, p, p, b, nlevel);
        last = g->eb[e];
        lasth = hb;
        if (ha == 0 || hb == 0)
          known = false;
        else if (ha != hb)
        {
          int side = swept_strict(sg, m, SWEPT_ORIENT, 0, a, b, p, nlevel);
          if (side == 0)
            known = false;
          else if (side == hb)
            inside = ! inside;
        }
      }
      if (known)
        return inside ? SWEPT_INT : SWEPT_EXT;
    }
  sg->failed = true;
  return SWEPT_FAIL;
}

/**
 * @brief Return 1 if a vertex on the line of an edge is on the edge, 0 if it
 * is not, and 2 where it is not decided
 * @param[out] inner True where it is at neither end
 */
static int
swept_on_edge(SweptSegm *sg, SweptTime *m, int x, int a, int b, int v,
  bool *inner)
{
  int sa = swept_side(sg, m, x, a, b, a, v, true);
  int sb = swept_side(sg, m, x, a, b, b, v, true);
  *inner = (sa > 0 && sb < 0);
  if (sa == 2 || sb == 2)
    return 2;
  return (sa >= 0 && sb <= 0) ? 1 : 0;
}

/**
 * @brief Return true where the boxes of two edges are apart at a time
 */
static bool
swept_edges_apart(SweptSegm *sg, SweptTime *m, int x, int c, int d, int a,
  int b)
{
  Ival px[4], py[4];
  swept_pos(sg, m, x, c, &px[0], &py[0]);
  swept_pos(sg, m, x, d, &px[1], &py[1]);
  swept_pos(sg, m, 1 - x, a, &px[2], &py[2]);
  swept_pos(sg, m, 1 - x, b, &px[3], &py[3]);
  return ival_fmax(px[0].hi, px[1].hi) < ival_fmin(px[2].lo, px[3].lo) ||
    ival_fmax(px[2].hi, px[3].hi) < ival_fmin(px[0].lo, px[1].lo) ||
    ival_fmax(py[0].hi, py[1].hi) < ival_fmin(py[2].lo, py[3].lo) ||
    ival_fmax(py[2].hi, py[3].hi) < ival_fmin(py[0].lo, py[1].lo);
}

/** Vertices and edges of a region on an edge that are kept in place */
#define SWEPT_NSCAN 16

/**
 * @brief Return the parts an edge of the body @p x meets of the region the
 * edges @p f0 to @p f1 of the other body bound, at a time
 * @details Where the edge crosses one of them, each strictly on the two sides
 * of the other, it meets the three parts. Otherwise the vertices of the
 * region on the edge cut it into stretches, each of them inside the region,
 * outside it or along an edge of it, which its middle tells
 */
static int
swept_scan(SweptSegm *sg, SweptTime *m, int x, int e, int f0, int f1)
{
  const SweptGeom *g = sg->g[x], *o = sg->g[1 - x];
  int c = g->ea[e], d = g->eb[e], y = 1 - x, bits = 0;
  int buffer[2 * SWEPT_NSCAN], size = SWEPT_NSCAN, ntouch = 0, nalong = 0;
  int *touch = buffer, *along = &buffer[SWEPT_NSCAN];
  for (int f = f0; f < f1; f++)
  {
    int a = o->ea[f], b = o->eb[f];
    if (swept_edges_apart(sg, m, x, c, d, a, b))
      continue;
    int s1 = swept_side(sg, m, y, a, b, a, c, false);
    int s2 = swept_side(sg, m, y, a, b, a, d, false);
    if (s1 == 2 || s2 == 2)
      goto failed;
    if (s1 * s2 > 0)
      continue;
    int s3 = swept_side(sg, m, x, c, d, c, a, false);
    int s4 = swept_side(sg, m, x, c, d, c, b, false);
    if (s3 == 2 || s4 == 2)
      goto failed;
    if (s3 * s4 > 0)
      continue;
    if (s1 != 0 && s2 != 0 && s3 != 0 && s4 != 0)
    {
      bits = SWEPT_INT | SWEPT_BDY | SWEPT_EXT;
      goto done;
    }
    if (nalong + 1 >= size || ntouch + 2 >= size)
    {
      int *larger = palloc(sizeof(int) * 4 * size);
      memcpy(larger, touch, sizeof(int) * ntouch);
      memcpy(&larger[2 * size], along, sizeof(int) * nalong);
      if (touch != buffer)
        pfree(touch);
      size *= 2;
      touch = larger;
      along = &larger[size];
    }
    bool inner;
    const int st[4] = { s3, s4, s1, s2 }, vt[4] = { a, b, c, d };
    for (int i = 0; i < 4; i++)
    {
      if (st[i] != 0)
        continue;
      int on = (i < 2) ? swept_on_edge(sg, m, x, c, d, vt[i], &inner) :
        swept_on_edge(sg, m, y, a, b, vt[i], &inner);
      if (on == 2)
        goto failed;
      if (on == 0)
        continue;
      bits |= SWEPT_BDY;
      if (i >= 2 || ! inner)
        continue;
      /* Two rings may have a vertex at one position */
      const double *q = &o->xy[2 * vt[i]];
      bool found = false;
      for (int j = 0; j < ntouch && ! found; j++)
        found = (o->xy[2 * touch[j]] == q[0] && o->xy[2 * touch[j] + 1] == q[1]);
      if (! found)
        touch[ntouch++] = vt[i];
    }
    if (s1 == 0 && s2 == 0)
      along[nalong++] = f;
  }
  /* The vertices of the region on the edge, from its start to its end */
  for (int i = 1; i < ntouch; i++)
    for (int j = i; j > 0; j--)
    {
      /* (d - c) . (t_j - t_(j-1)), read as the difference of two positions of
       * the same body along the edge */
      Ival px[4], py[4];
      swept_pos(sg, m, x, c, &px[0], &py[0]);
      swept_pos(sg, m, x, d, &px[1], &py[1]);
      swept_pos(sg, m, y, touch[j - 1], &px[2], &py[2]);
      swept_pos(sg, m, y, touch[j], &px[3], &py[3]);
      Ival r = ival_dot(ival_sub(px[1], px[0]), ival_sub(py[1], py[0]),
        ival_sub(px[3], px[2]), ival_sub(py[3], py[2]));
      int sign = ival_sign(r);
      for (int l = 0; l < SWEPT_NLEVEL && sign != 1 && sign != -1; l++)
      {
        if (! swept_time_level(sg, m, l))
          goto failed;
        DyadicWideArena *ar = &sg->work;
        DyadicWideMark mark = dyadic_wide_arena_mark(ar);
        WideInterval wx[4], wy[4];
        swept_pos_wide(sg, m, l, x, c, &wx[0], &wy[0]);
        swept_pos_wide(sg, m, l, x, d, &wx[1], &wy[1]);
        swept_pos_wide(sg, m, l, y, touch[j - 1], &wx[2], &wy[2]);
        swept_pos_wide(sg, m, l, y, touch[j], &wx[3], &wy[3]);
        sign = wide_interval_sign(wide_interval_dot2(ar,
          wide_interval_sub(ar, wx[1], wx[0]),
          wide_interval_sub(ar, wy[1], wy[0]),
          wide_interval_sub(ar, wx[3], wx[2]),
          wide_interval_sub(ar, wy[3], wy[2])));
        dyadic_wide_arena_release(ar, mark);
      }
      if (sign != 1 && sign != -1)
        goto failed;
      if (sign > 0)
        break;
      int swap = touch[j];
      touch[j] = touch[j - 1];
      touch[j - 1] = swap;
    }
  for (int i = 0; i <= ntouch; i++)
  {
    SweptPt p;
    p.k1 = (i == 0) ? x : y;
    p.i1 = (i == 0) ? c : touch[i - 1];
    p.k2 = (i == ntouch) ? x : y;
    p.i2 = (i == ntouch) ? d : touch[i];
    /* Along an edge of the region on the same line, whose ends are not
     * strictly inside the stretch: its middle is strictly inside the edge or
     * strictly outside it */
    bool on = false;
    for (int j = 0; j < nalong && ! on; j++)
    {
      SweptPt a = swept_pt(y, o->ea[along[j]]);
      SweptPt b = swept_pt(y, o->eb[along[j]]);
      int sa = swept_strict(sg, m, SWEPT_DOT, 0, a, b, p, SWEPT_NLEVEL);
      int sb = swept_strict(sg, m, SWEPT_DOT, 0, b, a, p, SWEPT_NLEVEL);
      if (sa == 0 || sb == 0)
        goto failed;
      on = (sa > 0 && sb > 0);
    }
    bits |= on ? SWEPT_BDY : swept_locate(sg, m, y, f0, f1, p);
    if (bits & SWEPT_FAIL)
      goto failed;
  }
  goto done;

failed:
  sg->failed = true;
  bits = SWEPT_FAIL;
done:
  if (touch != buffer)
    pfree(touch);
  return bits;
}

/**
 * @brief Return the part of the region of the body @p y a vertex of the other
 * body lies in, at a time
 */
static int
swept_scan_vertex(SweptSegm *sg, SweptTime *m, int y, int e0, int e1, int v)
{
  const SweptGeom *g = sg->g[y];
  const bool *act = (y == 1) ? sg->active : NULL;
  for (int e = e0; e < e1; e++)
  {
    /* The vertex is on no edge that its body does not reach */
    if ((act && ! act[e]) ||
        swept_edges_apart(sg, m, 1 - y, v, v, g->ea[e], g->eb[e]))
      continue;
    int s = swept_side(sg, m, y, g->ea[e], g->eb[e], g->ea[e], v, false);
    if (s == 2)
      return SWEPT_FAIL;
    if (s != 0)
      continue;
    bool inner;
    int on = swept_on_edge(sg, m, y, g->ea[e], g->eb[e], v, &inner);
    if (on == 2)
      return SWEPT_FAIL;
    if (on == 1)
      return SWEPT_BDY;
  }
  return swept_locate(sg, m, y, e0, e1, swept_pt(1 - y, v));
}

/**
 * @brief Return the parts of the region of the body @p y the points and the
 * lines of the other body meet, at a time
 * @param[in] stop Parts at which the scan stops
 */
static int
swept_scan_lower(SweptSegm *sg, SweptTime *m, int y, int stop)
{
  int x = 1 - y, bits = 0;
  const SweptGeom *g = sg->g[x];
  const bool *act = (x == 1) ? sg->active : NULL;
  for (int k = 0; k < g->npart && ! (bits & (stop | SWEPT_FAIL)); k++)
  {
    const SweptPart *p = &g->part[k];
    if (p->dim == 0 || p->e0 == p->e1)
    {
      bits |= swept_scan_vertex(sg, m, y, 0, sg->g[y]->nedge, p->v);
      continue;
    }
    for (int e = p->e0; e < p->e1 && ! (bits & (stop | SWEPT_FAIL)); e++)
      bits |= (act && ! act[e]) ? SWEPT_EXT :
        swept_scan(sg, m, x, e, 0, sg->g[y]->nedge);
  }
  return bits;
}

/**
 * @brief Return 1 if the region of the body @p x covers that of the other at
 * a time, 0 if not, and 2 where it is not decided
 * @details The interior of a polygon is connected, so a region covers it if
 * and only if no edge of the region meets that interior and one of its points
 * is inside the region
 */
static int
swept_covers_area(SweptSegm *sg, SweptTime *m, int x)
{
  int y = 1 - x;
  const SweptGeom *g = sg->g[x], *o = sg->g[y];
  const bool *act = (x == 1) ? sg->active : NULL;
  for (int k = 0; k < o->npart; k++)
  {
    const SweptPart *p = &o->part[k];
    for (int e = 0; e < g->nedge; e++)
    {
      if (act && ! act[e])
        continue;
      int bits = swept_scan(sg, m, x, e, p->e0, p->e1);
      if (bits & SWEPT_FAIL)
        return 2;
      if (bits & SWEPT_INT)
        return 0;
    }
    int in = swept_locate(sg, m, x, 0, g->nedge, swept_pt(y, p->v));
    if (in == SWEPT_FAIL)
      return 2;
    if (in == SWEPT_EXT)
      return 0;
  }
  return 1;
}

/**
 * @brief Return 1 if two regions touch at a time, 0 if not, and 2 where it is
 * not decided
 */
static int
swept_touches_area(SweptSegm *sg, SweptTime *m)
{
  bool meet = false;
  for (int x = 0; x < 2; x++)
  {
    const SweptGeom *g = sg->g[x], *o = sg->g[1 - x];
    const bool *act = (x == 1) ? sg->active : NULL;
    for (int e = 0; e < g->nedge; e++)
    {
      if (act && ! act[e])
        continue;
      int bits = swept_scan(sg, m, x, e, 0, o->nedge);
      if (bits & SWEPT_FAIL)
        return 2;
      if (bits & SWEPT_INT)
        return 0;
      if (bits & SWEPT_BDY)
        meet = true;
    }
  }
  if (! meet)
    return 0;
  /* No edge of one is inside the other, so the interior of each polygon is
   * inside the other region or outside it */
  for (int x = 0; x < 2; x++)
  {
    const SweptGeom *g = sg->g[x], *o = sg->g[1 - x];
    for (int k = 0; k < g->npart; k++)
    {
      int in = swept_locate(sg, m, 1 - x, 0, o->nedge,
        swept_pt(x, g->part[k].v));
      if (in == SWEPT_FAIL)
        return 2;
      if (in == SWEPT_INT)
        return 0;
    }
  }
  return 1;
}

/**
 * @brief Return 1 if an edge of each of the two bodies meet at a time, 0 if
 * not, and 2 where it is not decided
 */
static int
swept_edges_meet(SweptSegm *sg, SweptTime *m, int e, int f)
{
  const SweptGeom *g = sg->g[0], *o = sg->g[1];
  int c = g->ea[e], d = g->eb[e], a = o->ea[f], b = o->eb[f];
  if (swept_edges_apart(sg, m, 0, c, d, a, b))
    return 0;
  int s[4];
  const int v[4] = { c, d, a, b };
  s[0] = swept_side(sg, m, 1, a, b, a, c, false);
  s[1] = swept_side(sg, m, 1, a, b, a, d, false);
  if (s[0] != 2 && s[0] == s[1] && s[0] != 0)
    return 0;
  s[2] = swept_side(sg, m, 0, c, d, c, a, false);
  s[3] = swept_side(sg, m, 0, c, d, c, b, false);
  if (s[2] != 2 && s[2] == s[3] && s[2] != 0)
    return 0;
  bool undecided = false;
  for (int i = 0; i < 4; i++)
  {
    if (s[i] == 2)
      undecided = true;
    if (s[i] != 0)
      continue;
    /* The vertex is on the line of the other edge */
    bool inner;
    int on = (i < 2) ? swept_on_edge(sg, m, 1, a, b, v[i], &inner) :
      swept_on_edge(sg, m, 0, c, d, v[i], &inner);
    if (on == 1)
      return 1;
    if (on == 2)
      undecided = true;
  }
  if (undecided)
    return 2;
  /* Each edge has its ends strictly on the two sides of the other, or a
   * vertex on the line of the other edge and not on it */
  return (s[0] * s[1] < 0 && s[2] * s[3] < 0) ? 1 : 0;
}

/**
 * @brief Return 1 if the two bodies meet at a time, 0 if not, and 2 where it
 * is not decided
 * @details They meet where two of their edges do, or else where a part of one
 * is inside a region of the other, which one of its vertices tells. One proven
 * contact answers it, whatever the others are.
 */
static int
swept_meets(SweptSegm *sg, SweptTime *m)
{
  const SweptGeom *g = sg->g[0], *o = sg->g[1];
  bool undecided = false;
  for (int f = 0; f < o->nedge; f++)
  {
    if (sg->active && ! sg->active[f])
      continue;
    for (int e = 0; e < g->nedge; e++)
    {
      int r = swept_edges_meet(sg, m, e, f);
      if (r == 1)
        return 1;
      if (r == 2)
        undecided = true;
    }
  }
  for (int x = 0; x < 2; x++)
  {
    /* The polygons of a collection may overlap, so each is read alone */
    const SweptGeom *r = sg->g[1 - x];
    for (int j = 0; j < r->npart; j++)
    {
      const SweptPart *p = &r->part[j];
      for (int k = 0; k < sg->g[x]->npart && p->dim == 2; k++)
      {
        int in = swept_scan_vertex(sg, m, 1 - x, p->e0, p->e1,
          sg->g[x]->part[k].v);
        if (in == SWEPT_INT || in == SWEPT_BDY)
          return 1;
        if (in == SWEPT_FAIL)
          undecided = true;
      }
    }
  }
  return undecided ? 2 : 0;
}

/**
 * @brief Return 1 if a relationship holds at a time, 0 if not, and 2 where it
 * is not decided
 * @param[in] x For `contains` and `covers`, the body that contains or covers
 * the other
 */
static int
swept_rel(SweptSegm *sg, SweptTime *m, tgeoRel rel, int x)
{
  if (rel == TGEOREL_INTERSECTS)
  {
    /* A test left undecided undoes neither the contact of another pair of
     * edges nor the tests that prove its own pair apart */
    int r = swept_meets(sg, m);
    sg->failed = (r == 2);
    return r;
  }
  if (rel == TGEOREL_TOUCHES)
  {
    bool area = (sg->g[0]->dim == 2);
    if (area && sg->g[1]->dim == 2)
      return swept_touches_area(sg, m);
    int bits = swept_scan_lower(sg, m, area ? 0 : 1, SWEPT_INT);
    if (bits & SWEPT_FAIL)
      return 2;
    return ((bits & SWEPT_BDY) && ! (bits & SWEPT_INT)) ? 1 : 0;
  }
  /* A point or a line covers no body, which is a region */
  if (sg->g[x]->dim < 2)
    return 0;
  if (sg->g[1 - x]->dim == 2)
    return swept_covers_area(sg, m, x);
  int bits = swept_scan_lower(sg, m, x, SWEPT_EXT);
  if (bits & SWEPT_FAIL)
    return 2;
  if (bits & SWEPT_EXT)
    return 0;
  return (rel == TGEOREL_COVERS || (bits & SWEPT_INT)) ? 1 : 0;
}

/*****************************************************************************
 * The relationship of two values
 *****************************************************************************/

/** How the answers of the times are read */
typedef enum
{
  SWEPT_EVER,
  SWEPT_ALWAYS,
  SWEPT_TEMPORAL,
} SweptMode;

/**
 * @brief The answers of a sequence: one at each of some times and one between
 * every two of them
 */
typedef struct
{
  TimestampTz *t;    /**< Times, in order */
  bool *at;          /**< Answer at each */
  bool *after;       /**< Answer between it and the next */
  int count, size;
} SweptRuns;

/**
 * @brief The relationship being read
 */
typedef struct
{
  SweptGeom g[2];
  tgeoRel rel;
  int x;             /**< Body that contains or covers the other */
  SweptMode mode;
  bool done;         /**< True where the answer is known */
  bool value;        /**< The answer, for the ever and always modes */
  SweptSegm *sg;
} SweptCtx;

/**
 * @brief Add a time and the answer at it
 */
static void
swept_runs_add(SweptRuns *r, TimestampTz t, bool at)
{
  if (r->count == r->size)
  {
    r->size = Max(16, 2 * r->size);
    r->t = r->t ? repalloc(r->t, sizeof(TimestampTz) * r->size) :
      palloc(sizeof(TimestampTz) * r->size);
    r->at = r->at ? repalloc(r->at, sizeof(bool) * r->size) :
      palloc(sizeof(bool) * r->size);
    r->after = r->after ? repalloc(r->after, sizeof(bool) * r->size) :
      palloc(sizeof(bool) * r->size);
  }
  r->t[r->count] = t;
  r->at[r->count] = at;
  r->after[r->count++] = at;
  return;
}

/**
 * @brief Raise the error of a relationship that is not decided
 */
static void
swept_error(void)
{
  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "The relationship of a temporal rigid geometry that turns is not decided "
    "where several contacts happen at the same time or a contact only grazes");
  return;
}

/**
 * @brief Read the relationship at a time
 * @return False, with an error, where it is not decided
 */
static bool
swept_read(SweptCtx *ctx, SweptTime *m, bool *value)
{
  int r = swept_rel(ctx->sg, m, ctx->rel, ctx->x);
  if (r == 2 || ctx->sg->failed)
  {
    swept_error();
    return false;
  }
  *value = (r == 1);
  if ((ctx->mode == SWEPT_EVER && *value) ||
      (ctx->mode == SWEPT_ALWAYS && ! *value))
  {
    ctx->done = true;
    ctx->value = *value;
  }
  return true;
}

/* The operands of #swept_time_side */
typedef struct
{
  SweptSegm *sg;   /**< Segment */
  SweptTime *m;    /**< Time */
  int64 dur;       /**< Duration of the segment in microseconds */
} SweptDate;

/**
 * @brief Return the sign of an offset in microseconds from the start of a
 * segment less the one of a time, the sign #linear_crossing_nearest reads
 * @details A time that stays at the offset at the precisions of the signs is
 * at it to 2^-512 of the segment. One that a precision does not enclose
 * fails the segment
 */
static int
swept_time_side(const void *ctx, int64 k, double half)
{
  const SweptDate *d = (const SweptDate *) ctx;
  DyadicWideArena *ar = &d->sg->work;
  /* The offsets below 2^52 and their halves are doubles exactly */
  int sign = (d->dur >= (INT64CONST(1) << 52)) ? 2 :
    ival_sign(ival_sub(ival((double) k + half),
      ival_mul(d->m->t, ival((double) d->dur))));
  if (sign == 1 || sign == -1)
    return sign;
  sign = 2;
  for (int l = 0; l < SWEPT_NLEVEL && sign == 2; l++)
  {
    if (! swept_time_level(d->sg, d->m, l))
    {
      d->sg->failed = true;
      break;
    }
    DyadicWideMark mark = dyadic_wide_arena_mark(ar);
    WideInterval off = wide_interval_point(dyadic_wide_add_double(ar,
      dyadic_wide_of_int64(ar, k), half, 1));
    sign = wide_interval_sign(wide_interval_sub(ar, off, wide_interval_mul(ar,
      d->m->tw[l], wide_interval_point(dyadic_wide_of_int64(ar, d->dur)))));
    dyadic_wide_arena_release(ar, mark);
  }
  return (sign == 2) ? 0 : sign;
}

/**
 * @brief Return the microsecond nearest to a time strictly inside a segment
 * (#linear_crossing_nearest)
 */
static TimestampTz
swept_date(SweptSegm *sg, SweptTime *m, TimestampTz lower, TimestampTz upper)
{
  SweptDate d = { sg, m, upper - lower };
  Ival x = ival_mul(m->t, ival((double) d.dur));
  double mid = 0.5 * (x.lo + x.hi);
  double err = ival_fmax(x.hi - mid, mid - x.lo) * (1.0 + 0x1p-50);
  TimestampTz result;
  (void) linear_crossing_nearest(&swept_time_side, &d, -1, 1, mid, err, lower,
    upper, &result);
  return result;
}

/**
 * @brief Add the answer at an event of a segment, at its nearest microsecond
 * @return False, with an error, where the event is not dated
 */
static bool
swept_runs_event(SweptRuns *runs, SweptSegm *sg, SweptTime *m,
  TimestampTz lower, TimestampTz upper, bool value)
{
  TimestampTz t = swept_date(sg, m, lower, upper);
  if (sg->failed)
  {
    swept_error();
    return false;
  }
  swept_runs_add(runs, t, value);
  return true;
}

/**
 * @brief Read the relationship over the interior of a segment
 * @details Where no vertex is on the line of an edge at an end, or is so far
 * apart from it that it reaches none, the relationship there is the one next
 * to it
 * @param[in] runs Answers, or NULL for the ever and always modes @nullable
 * @param[in] start Relationship at the start, if known @nullable
 * @param[out] last Relationship next to the end
 * @return False, with an error, where it is not decided
 */
static bool
swept_segm_read(SweptCtx *ctx, TimestampTz lower, TimestampTz upper,
  SweptRuns *runs, const bool *start, bool *last)
{
  SweptSegm *sg = ctx->sg;
  swept_segm_paths(sg);
  if (! swept_segm_events(sg))
  {
    swept_error();
    return false;
  }
  if (sg->met)
  {
    *last = ctx->value = ctx->done = true;
    return true;
  }
  /* The bodies are closed and move continuously, so the times at which they
   * meet are closed: they meet at an event where they do just before or just
   * after it */
  bool closed = (ctx->rel == TGEOREL_INTERSECTS), before = false, value;
  for (int i = 0; i + 1 < sg->nev && ! ctx->done; i++)
  {
    if (i > 0 && ! closed)
    {
      if (! swept_read(ctx, sg->ev[i], &value))
        return false;
      if (runs && ! swept_runs_event(runs, sg, sg->ev[i], lower, upper, value))
        return false;
      if (ctx->done)
        break;
    }
    if (i == 0 && start && ! sg->contact[0])
      value = *start;
    else
    {
      SweptTime *m = swept_time_between(sg, sg->ev[i], sg->ev[i + 1]);
      if (! m)
      {
        swept_error();
        return false;
      }
      bool ok = swept_read(ctx, m, &value);
      swept_time_free(m);
      if (! ok)
        return false;
    }
    if (i > 0 && closed && ! ctx->done)
    {
      bool at = before || value;
      if (! at && ! swept_read(ctx, sg->ev[i], &at))
        return false;
      /* Between two times read as one the bodies may be apart while they meet
       * before and after, or meet while they are apart before and after */
      if (sg->ev[i]->twin && before == value && at == value)
      {
        swept_error();
        return false;
      }
      if (runs && ! swept_runs_event(runs, sg, sg->ev[i], lower, upper, at))
        return false;
    }
    before = value;
    *last = value;
    if (runs)
      runs->after[runs->count - 1] = value;
  }
  return true;
}

/**
 * @brief Read the relationship at an instant
 */
static bool
swept_inst_read(SweptCtx *ctx, const Pose *p, const Pose *q, bool *value)
{
  SweptSegm *sg = ctx->sg;
  swept_segm_set(sg, &ctx->g[0], p, p, &ctx->g[1], q, q);
  swept_segm_paths(sg);
  SweptTime *m = swept_time_double(sg, 0.0);
  bool result = swept_read(ctx, m, value);
  swept_time_free(m);
  swept_segm_clear(sg);
  return result;
}

/**
 * @brief Join the times of some answers that are at one microsecond
 * @details The answer there is the one that differs from both sides where
 * there is one, else the answer of the first time: a relationship that holds
 * or fails for less than a microsecond holds or fails at that microsecond.
 * The first and the last time of a segment are its instants, whose answers
 * are kept (@p fixed)
 */
static void
swept_runs_join(SweptRuns *r, const bool *fixed)
{
  int n = 0;
  for (int i = 0; i < r->count; )
  {
    int j = i;
    while (j + 1 < r->count && r->t[j + 1] == r->t[i])
      j++;
    bool after = r->after[j], at = r->at[i];
    int keep = -1;
    for (int k = i; k <= j; k++)
      if (fixed[k])
        keep = k;
    if (keep >= 0)
      at = r->at[keep];
    else if (j > i)
    {
      bool before = (n > 0) ? r->after[n - 1] : at;
      for (int k = i; k <= j; k++)
      {
        if (r->at[k] != before && r->at[k] != after)
          at = r->at[k];
        if (k < j && r->after[k] != before && r->after[k] != after)
          at = r->after[k];
      }
    }
    r->t[n] = r->t[i];
    r->at[n] = at;
    r->after[n++] = after;
    i = j + 1;
  }
  r->count = n;
  return;
}

/**
 * @brief Add to an array the sequences of a temporal Boolean that takes the
 * answers of a sequence
 */
static void
swept_runs_seqs(const SweptRuns *r, bool lower_inc, bool upper_inc,
  TSequence ***seqs, int *count, int *size)
{
  /* A time and the open interval after it give two sequences at most */
  if (*count + 2 * r->count > *size)
  {
    *size = Max(2 * *size, *count + 2 * r->count);
    *seqs = *seqs ? repalloc(*seqs, sizeof(TSequence *) * *size) :
      palloc(sizeof(TSequence *) * *size);
  }
  TInstant *instants[2];
  for (int i = 0; i < 2; i++)
    instants[i] = tinstant_make(BoolGetDatum(true), T_TBOOL, r->t[0]);
  TDwithinRun run = { .result = *seqs + *count, .nseqs = 0,
    .instants = instants, .held = false };
  for (int i = 0; i < r->count; i++)
  {
    if ((i > 0 || lower_inc) && (i < r->count - 1 || upper_inc))
      tdwithin_run_add(&run, BoolGetDatum(r->at[i]), r->t[i], r->t[i], true,
        true);
    if (i < r->count - 1)
      tdwithin_run_add(&run, BoolGetDatum(r->after[i]), r->t[i], r->t[i + 1],
        false, false);
  }
  tdwithin_run_flush(&run);
  *count += run.nseqs;
  for (int i = 0; i < 2; i++)
    pfree(instants[i]);
  return;
}

/**
 * @brief Return the pose of an instant
 */
static inline const Pose *
swept_pose(const TSequence *seq, int i)
{
  return DatumGetPoseP(tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
}

/**
 * @brief Read the relationship over a sequence in linear interpolation
 * @param[in] seq1,seq2 Sequences with the same timestamps, the second one NULL
 * for a geometry at rest @nullable
 * @param[in,out] seqs,count,size Sequences of the answer, for the temporal
 * mode
 * @return False, with an error, where it is not decided
 */
static bool
swept_seq(SweptCtx *ctx, const TSequence *seq1, const TSequence *seq2,
  TSequence ***seqs, int *count, int *size)
{
  bool temporal = (ctx->mode == SWEPT_TEMPORAL), value;
  int n = seq1->count;
  SweptRuns runs;
  memset(&runs, 0, sizeof(SweptRuns));
  bool *fixed = NULL;
  int nfixed = 0;
  bool result = true;
  /* A body in step interpolation jumps to its next pose */
  bool smooth = MEOS_FLAGS_LINEAR_INTERP(seq1->flags) &&
    (! seq2 || MEOS_FLAGS_LINEAR_INTERP(seq2->flags));
  bool carried = false, last = false;
  for (int i = 0; i < n && result && ! ctx->done; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq1, i);
    /* An instant a bound excludes is not read */
    bool in = (i > 0 || seq1->period.lower_inc) &&
      (i < n - 1 || seq1->period.upper_inc);
    value = last;
    if (in && ! carried)
      result = swept_inst_read(ctx, swept_pose(seq1, i),
        seq2 ? swept_pose(seq2, i) : NULL, &value);
    if (! result || ctx->done)
      break;
    int from = runs.count;
    if (temporal)
      swept_runs_add(&runs, inst->t, value);
    if (i < n - 1)
    {
      /* A body in step interpolation keeps its pose over the segment */
      int j1 = MEOS_FLAGS_LINEAR_INTERP(seq1->flags) ? i + 1 : i;
      int j2 = (seq2 && MEOS_FLAGS_LINEAR_INTERP(seq2->flags)) ? i + 1 : i;
      swept_segm_set(ctx->sg, &ctx->g[0], swept_pose(seq1, i),
        swept_pose(seq1, j1), &ctx->g[1], seq2 ? swept_pose(seq2, i) : NULL,
        seq2 ? swept_pose(seq2, j2) : NULL);
      result = swept_segm_read(ctx, inst->t, TSEQUENCE_INST_N(seq1, i + 1)->t,
        temporal ? &runs : NULL, in ? &value : NULL, &last);
      carried = smooth && ! ctx->sg->contact[1];
      swept_segm_clear(ctx->sg);
    }
    if (temporal && runs.size > nfixed)
    {
      fixed = fixed ? repalloc(fixed, sizeof(bool) * runs.size) :
        palloc(sizeof(bool) * runs.size);
      nfixed = runs.size;
    }
    for (int k = from; temporal && k < runs.count; k++)
      fixed[k] = (k == from);
  }
  if (result && temporal)
  {
    swept_runs_join(&runs, fixed);
    swept_runs_seqs(&runs, seq1->period.lower_inc, seq1->period.upper_inc,
      seqs, count, size);
  }
  if (runs.t)
  {
    pfree(runs.t); pfree(runs.at); pfree(runs.after);
  }
  if (fixed)
    pfree(fixed);
  return result;
}

/**
 * @brief Read the relationship of two values
 * @param[in] temp1 Temporal rigid geometry
 * @param[in] temp2 Temporal rigid geometry with the same subtype and the same
 * timestamps, or NULL for a geometry at rest @nullable
 * @param[out] tresult Answer, for the temporal mode
 * @return The answer, for the ever and always modes, and -1 on error
 */
static int
swept_temporal(SweptCtx *ctx, const Temporal *temp1, const Temporal *temp2,
  Temporal **tresult)
{
  SweptSegm *sg = palloc(sizeof(SweptSegm));
  memset(sg, 0, offsetof(SweptSegm, keep));
  ctx->sg = sg;
  sg->close = (ctx->rel == TGEOREL_INTERSECTS);
  sg->first = (sg->close && ctx->mode == SWEPT_EVER);
  ctx->done = false;
  ctx->value = (ctx->mode == SWEPT_ALWAYS);
  dyadic_wide_arena_init(&sg->keep);
  dyadic_wide_arena_init(&sg->work);
  if (! temp2)
  {
    sg->active = palloc0(sizeof(bool) * Max(ctx->g[1].nedge, 1));
    sg->vcode = palloc0(sizeof(uint8) * Max(ctx->g[1].nvert, 1));
    sg->vlist = palloc(sizeof(int) * Max(ctx->g[1].nvert, 1));
  }
  bool ok = true;
  TSequence **seqs = NULL;
  int count = 0, size = 0;
  if (temp1->subtype == TINSTANT || MEOS_FLAGS_DISCRETE_INTERP(temp1->flags))
  {
    int n = (temp1->subtype == TINSTANT) ? 1 :
      ((const TSequence *) temp1)->count;
    TInstant **insts = palloc(sizeof(TInstant *) * n);
    int ninst = 0;
    for (int i = 0; i < n && ok && ! ctx->done; i++)
    {
      const TInstant *inst1 = (temp1->subtype == TINSTANT) ?
        (const TInstant *) temp1 :
        TSEQUENCE_INST_N((const TSequence *) temp1, i);
      const TInstant *inst2 = ! temp2 ? NULL :
        ((temp2->subtype == TINSTANT) ? (const TInstant *) temp2 :
        TSEQUENCE_INST_N((const TSequence *) temp2, i));
      bool value;
      ok = swept_inst_read(ctx, DatumGetPoseP(tinstant_value_p(inst1)),
        inst2 ? DatumGetPoseP(tinstant_value_p(inst2)) : NULL, &value);
      if (ok && ctx->mode == SWEPT_TEMPORAL)
        insts[ninst++] = tinstant_make(BoolGetDatum(value), T_TBOOL,
          inst1->t);
    }
    if (ok && ctx->mode == SWEPT_TEMPORAL && temp1->subtype == TINSTANT)
      *tresult = (Temporal *) tinstant_copy(insts[0]);
    else if (ok && ctx->mode == SWEPT_TEMPORAL)
      *tresult = (Temporal *) tsequence_make(insts, ninst, true, true,
        DISCRETE, NORMALIZE_NO);
    for (int i = 0; i < ninst; i++)
      pfree(insts[i]);
    pfree(insts);
  }
  else
  {
    bool set = (temp1->subtype == TSEQUENCESET);
    int n = set ? ((const TSequenceSet *) temp1)->count : 1;
    for (int i = 0; i < n && ok && ! ctx->done; i++)
      ok = swept_seq(ctx, set ?
        TSEQUENCESET_SEQ_N((const TSequenceSet *) temp1, i) :
        (const TSequence *) temp1, ! temp2 ? NULL : (set ?
        TSEQUENCESET_SEQ_N((const TSequenceSet *) temp2, i) :
        (const TSequence *) temp2), &seqs, &count, &size);
    if (ok && ctx->mode == SWEPT_TEMPORAL)
      *tresult = (Temporal *) tsequenceset_make(seqs, count, NORMALIZE);
    for (int i = 0; i < count; i++)
      pfree(seqs[i]);
    if (seqs)
      pfree(seqs);
  }
  swept_segm_clear(sg);
  dyadic_wide_arena_free(&sg->keep);
  dyadic_wide_arena_free(&sg->work);
  if (sg->ev)
    pfree(sg->ev);
  if (sg->active)
  {
    pfree(sg->active);
    pfree(sg->vcode);
    pfree(sg->vlist);
  }
  for (int k = 0; k < 2; k++)
    if (sg->path[k])
    {
      pfree(sg->path[k]);
      pfree(sg->ends[k]);
    }
  pfree(sg);
  return ok ? (ctx->value ? 1 : 0) : -1;
}

/**
 * @brief Read the relationship of a temporal rigid geometry and a geometry
 */
static int
swept_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs,
  tgeoRel rel, bool invert, SweptMode mode, Temporal **tresult)
{
  assert(temp); assert(gs); assert(! gserialized_is_empty(gs));
  assert(! MEOS_FLAGS_GET_Z(temp->flags));
  SweptCtx ctx;
  memset(&ctx, 0, sizeof(SweptCtx));
  ctx.rel = rel;
  ctx.x = invert ? 1 : 0;
  ctx.mode = mode;
  /* A region covers a polygon by a point inside it, and two regions that
   * touch are told from one inside the other by a point inside each */
  bool touches = (rel == TGEOREL_TOUCHES), meets = (rel == TGEOREL_INTERSECTS);
  if (! swept_geom_set(&ctx.g[0], trgeometry_geom_p(temp),
      touches || (invert && ! meets), false))
    return -1;
  if (! swept_geom_set(&ctx.g[1], gs, touches || (! invert && ! meets), meets))
  {
    swept_geom_free(&ctx.g[0]);
    return -1;
  }
  int result = swept_temporal(&ctx, temp, NULL, tresult);
  swept_geom_free(&ctx.g[0]);
  swept_geom_free(&ctx.g[1]);
  return result;
}

/**
 * @brief Read the relationship of two temporal rigid geometries
 */
static int
swept_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2,
  tgeoRel rel, SweptMode mode, Temporal **tresult)
{
  assert(temp1); assert(temp2);
  assert(! MEOS_FLAGS_GET_Z(temp1->flags));
  assert(! MEOS_FLAGS_GET_Z(temp2->flags));
  Temporal *sync1, *sync2;
  if (! intersection_temporal_temporal(temp1, temp2, SYNCHRONIZE_NOCROSS,
      &sync1, &sync2))
    return -1;
  SweptCtx ctx;
  memset(&ctx, 0, sizeof(SweptCtx));
  ctx.rel = rel;
  ctx.mode = mode;
  int result = -1;
  /* See #swept_trgeometry_geo */
  if (swept_geom_set(&ctx.g[0], trgeometry_geom_p(temp1),
      rel == TGEOREL_TOUCHES, false))
  {
    if (swept_geom_set(&ctx.g[1], trgeometry_geom_p(temp2),
        rel != TGEOREL_INTERSECTS, false))
    {
      result = swept_temporal(&ctx, sync1, sync2, tresult);
      swept_geom_free(&ctx.g[1]);
    }
    swept_geom_free(&ctx.g[0]);
  }
  pfree(sync1); pfree(sync2);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return true if `intersects` reads a geometry, without an error
 */
bool
swept_reads(const GSERIALIZED *gs)
{
  if (geom_distance_straight_type(gserialized_get_type(gs)))
    return true;
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  bool result = geom && ! swept_unread(geom);
  if (geom)
    lwgeom_free(geom);
  return result;
}

/**
 * @brief Return true if the times at which two operands are within a distance
 * are those at which they meet and the analysis reads them: the distance is
 * 0, and one of them moves linearly in the plane
 * @param[in] temp1 Temporal rigid geometry
 * @param[in] temp2 Temporal rigid geometry, or NULL for a geometry @nullable
 * @param[in] gs Geometry, or NULL for a temporal rigid geometry @nullable
 * @param[in] dist Distance
 */
bool
swept_dwithin_meets(const Temporal *temp1, const Temporal *temp2,
  const GSERIALIZED *gs, double dist)
{
  if (dist != 0.0 || MEOS_FLAGS_GET_Z(temp1->flags))
    return false;
  if (temp2)
    return MEOS_FLAGS_LINEAR_INTERP(temp1->flags) ||
      MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
  return MEOS_FLAGS_LINEAR_INTERP(temp1->flags) &&
    ! gserialized_is_empty(gs) && swept_reads(gs);
}

/**
 * @brief Return 1 if a temporal rigid geometry in linear motion and a geometry
 * ever/always satisfy a relationship, 0 if not, and -1 on error
 * @param[in] temp Temporal rigid geometry, in two dimensions
 * @param[in] gs Geometry that is not empty
 * @param[in] rel Relationship
 * @param[in] invert True where the geometry contains or covers the body
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_sweptrel_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs,
  tgeoRel rel, bool invert, bool ever)
{
  return swept_trgeometry_geo(temp, gs, rel, invert,
    ever ? SWEPT_EVER : SWEPT_ALWAYS, NULL);
}

/**
 * @brief Return 1 if two temporal rigid geometries, at least one of them in
 * linear motion, ever/always satisfy a relationship, 0 if not, and -1 on
 * error or if they share no instant
 * @param[in] temp1,temp2 Temporal rigid geometries, in two dimensions
 * @param[in] rel Relationship
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
ea_sweptrel_trgeometry_trgeometry(const Temporal *temp1,
  const Temporal *temp2, tgeoRel rel, bool ever)
{
  return swept_trgeometry_trgeometry(temp1, temp2, rel,
    ever ? SWEPT_EVER : SWEPT_ALWAYS, NULL);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal rigid
 * geometry in linear motion and a geometry satisfy a relationship, or NULL on
 * error
 * @param[in] temp Temporal rigid geometry, in two dimensions
 * @param[in] gs Geometry that is not empty
 * @param[in] rel Relationship
 * @param[in] invert True where the geometry contains or covers the body
 */
Temporal *
tsweptrel_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs,
  tgeoRel rel, bool invert)
{
  Temporal *result = NULL;
  if (swept_trgeometry_geo(temp, gs, rel, invert, SWEPT_TEMPORAL,
      &result) < 0)
    return NULL;
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether two temporal rigid
 * geometries, at least one of them in linear motion, satisfy a relationship
 * @param[in] temp1,temp2 Temporal rigid geometries, in two dimensions
 * @param[in] rel Relationship
 * @return NULL if they share no instant
 * @errval NULL
 */
Temporal *
tsweptrel_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2,
  tgeoRel rel)
{
  Temporal *result = NULL;
  if (swept_trgeometry_trgeometry(temp1, temp2, rel, SWEPT_TEMPORAL,
      &result) < 0)
    return NULL;
  return result;
}

/*****************************************************************************/
