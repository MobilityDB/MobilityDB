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
 * @brief Intervals of doubles that hold the exact value of a computed
 * quantity
 * @details The arrangement of curves (geo_arrange.c) and the walk of the
 * distance of rigid bodies (trgeo_distance.c) read them.
 */

#ifndef __GEO_IVAL_H__
#define __GEO_IVAL_H__

/* C */
#include <math.h>
/* PostgreSQL */
#include "postgres.h"

/*
 * A value known to lie in [lo, hi]. Each operation rounds its bounds outward
 * by one step, which covers the rounding to nearest of the operation itself,
 * so the interval of a computed quantity holds its exact value: a comparison
 * the intervals decide is the exact comparison.
 */
typedef struct
{
  double lo;
  double hi;
} Ival;

/* fmin and fmax inline, as #float8_min and #float8_max are, but keeping their
 * rule for NaN, the operand that is not NaN where one is, rather than the
 * order putting NaN after every number; either of two zeros, which no
 * comparison tells apart */
static inline double
ival_fmin(double a, double b)
{
  return (a < b || isnan(b)) ? a : b;
}

static inline double
ival_fmax(double a, double b)
{
  return (a > b || isnan(b)) ? a : b;
}

static inline Ival
ival(double x)
{
  Ival r = {x, x};
  return r;
}

/* Each bound moved outward by at least one step: |x| 2^-52 is no less than
 * the unit of the last place of x and is exact, 2^-1074 covers the zeros and
 * the subnormals, and the sum or difference rounds to nearest, which never
 * brings a value back past the double next to x. An infinity stays one */
static inline Ival
ival_out(double lo, double hi)
{
  Ival r = {lo - (fabs(lo) * 0x1p-52 + 0x1p-1074),
    hi + (fabs(hi) * 0x1p-52 + 0x1p-1074)};
  return r;
}

static inline Ival
ival_add(Ival a, Ival b)
{
  return ival_out(a.lo + b.lo, a.hi + b.hi);
}

static inline Ival
ival_sub(Ival a, Ival b)
{
  return ival_out(a.lo - b.hi, a.hi - b.lo);
}

/* The interval of four products: their extremes as they are rounded to
 * nearest, and the whole line where one is undefined, an infinity times
 * zero */
static inline Ival
ival_extremes(const double p[4])
{
  if (isnan(p[0]) || isnan(p[1]) || isnan(p[2]) || isnan(p[3]))
  {
    Ival r = {-INFINITY, INFINITY};
    return r;
  }
  Ival r = {p[0], p[0]};
  for (int i = 1; i < 4; i++)
  {
    r.lo = (p[i] < r.lo) ? p[i] : r.lo;
    r.hi = (p[i] > r.hi) ? p[i] : r.hi;
  }
  return r;
}

/* The bounds of the product of two intervals, each the product of two of
 * their bounds rounded to nearest: where the sign of either interval is
 * known, the signs name the two; where both hold zero within them, all four
 * are read (#ival_extremes). The whole line where one is undefined */
static pg_attribute_always_inline Ival
ival_mul_near(Ival a, Ival b)
{
  double lo, hi;
  if (a.lo >= 0.0 && b.lo >= 0.0)
  {
    lo = a.lo * b.lo; hi = a.hi * b.hi;
  }
  else if (a.lo >= 0.0 && b.hi <= 0.0)
  {
    lo = a.hi * b.lo; hi = a.lo * b.hi;
  }
  else if (a.lo >= 0.0)
  {
    lo = a.hi * b.lo; hi = a.hi * b.hi;
  }
  else if (a.hi <= 0.0 && b.lo >= 0.0)
  {
    lo = a.lo * b.hi; hi = a.hi * b.lo;
  }
  else if (a.hi <= 0.0 && b.hi <= 0.0)
  {
    lo = a.hi * b.hi; hi = a.lo * b.lo;
  }
  else if (a.hi <= 0.0)
  {
    lo = a.lo * b.hi; hi = a.lo * b.lo;
  }
  else if (b.lo >= 0.0)
  {
    lo = a.lo * b.hi; hi = a.hi * b.hi;
  }
  else if (b.hi <= 0.0)
  {
    lo = a.hi * b.lo; hi = a.lo * b.lo;
  }
  else
  {
    double p[4] = {a.lo * b.lo, a.lo * b.hi, a.hi * b.lo, a.hi * b.hi};
    return ival_extremes(p);
  }
  if (isnan(lo) || isnan(hi))
  {
    Ival r = {-INFINITY, INFINITY};
    return r;
  }
  Ival r = {lo, hi};
  return r;
}

/* The product, its bounds rounded outward (#ival_mul_near). The whole line
 * stays one */
static pg_attribute_always_inline Ival
ival_mul(Ival a, Ival b)
{
  Ival r = ival_mul_near(a, b);
  return ival_out(r.lo, r.hi);
}

/* The cross product (B - A) x (P - A) of points the intervals hold, rounded
 * outward once. Its differences, products and difference of products are
 * rounded to nearest, u = 2^-53 the unit of that rounding:
 * - a difference of doubles has the sign of the exact one, so the products
 *   take the bounds the exact differences would, and each is off by at most
 *   u of its exact value;
 * - each product is then off by at most 3.001 u of its exact value and
 *   2^-1075 when it falls below the normal doubles;
 * - their difference adds u of the sum of their sizes, and none when it is
 *   subnormal.
 * Each bound is thus off by at most 4.001 u S + 2^-1074, S the sum of the
 * largest sizes of the two products; it is moved out by 16 u S + 2^-1072,
 * the rounding of that move covered by #ival_out. An infinity or an
 * undefined bound gives the whole line */
static pg_attribute_always_inline Ival
ival_orient(Ival ax, Ival ay, Ival bx, Ival by, Ival px, Ival py)
{
  Ival ux = {bx.lo - ax.hi, bx.hi - ax.lo}, uy = {by.lo - ay.hi, by.hi - ay.lo};
  Ival vx = {px.lo - ax.hi, px.hi - ax.lo}, vy = {py.lo - ay.hi, py.hi - ay.lo};
  Ival p = ival_mul_near(ux, vy), q = ival_mul_near(uy, vx);
  double s = ival_fmax(fabs(p.lo), fabs(p.hi)) +
    ival_fmax(fabs(q.lo), fabs(q.hi));
  double e = s * 0x1p-49 + 0x1p-1072;
  double lo = p.lo - q.hi - e, hi = p.hi - q.lo + e;
  if (isnan(lo) || isnan(hi))
  {
    Ival r = {-INFINITY, INFINITY};
    return r;
  }
  return ival_out(lo, hi);
}

/* A divisor holding zero bounds nothing */
static pg_attribute_always_inline Ival
ival_div(Ival a, Ival b)
{
  if (b.lo <= 0.0 && b.hi >= 0.0)
  {
    Ival r = {-INFINITY, INFINITY};
    return r;
  }
  /* The two quotients bounding it, as the signs choose them (#ival_mul) */
  double lo, hi;
  if (b.lo > 0.0)
  {
    lo = a.lo / ((a.lo >= 0.0) ? b.hi : b.lo);
    hi = a.hi / ((a.hi <= 0.0) ? b.hi : b.lo);
  }
  else
  {
    lo = a.hi / ((a.hi <= 0.0) ? b.lo : b.hi);
    hi = a.lo / ((a.lo >= 0.0) ? b.lo : b.hi);
  }
  if (isnan(lo) || isnan(hi))
  {
    Ival r = {-INFINITY, INFINITY};
    return r;
  }
  return ival_out(lo, hi);
}

/* The square root of the non-negative part of an interval */
static inline Ival
ival_sqrt(Ival a)
{
  return ival_out(sqrt(ival_fmax(a.lo, 0.0)), sqrt(ival_fmax(a.hi, 0.0)));
}

static inline Ival
ival_neg(Ival a)
{
  Ival r = {- a.hi, - a.lo};
  return r;
}

/* The sign an interval decides, or 2 where it holds zero and another sign */
static inline int
ival_sign(Ival a)
{
  if (a.lo > 0.0)
    return 1;
  if (a.hi < 0.0)
    return -1;
  if (a.lo == 0.0 && a.hi == 0.0)
    return 0;
  return 2;
}

static pg_attribute_always_inline Ival
ival_cross(Ival ax, Ival ay, Ival bx, Ival by)
{
  return ival_sub(ival_mul(ax, by), ival_mul(ay, bx));
}

static pg_attribute_always_inline Ival
ival_dot(Ival ax, Ival ay, Ival bx, Ival by)
{
  return ival_add(ival_mul(ax, bx), ival_mul(ay, by));
}

/* Pi, between a double and the next one */
static inline Ival
ival_pi(void)
{
  Ival r = {0x1.921fb54442d18p+1, 0x1.921fb54442d19p+1};
  return r;
}

/* The cosine and the sine of an angle in radians: the two change by at most
 * the change of the angle, and the library gives each within a few units of
 * the last place of 1 */
static inline void
ival_cos_sin(Ival th, Ival *c, Ival *s)
{
  double m = 0.5 * (th.lo + th.hi);
  double r = ival_fmax(th.hi - m, m - th.lo) * (1.0 + 0x1p-50) + 0x1p-50;
  double cm = cos(m), sm = sin(m);
  c->lo = ival_fmax(cm - r, -1.0);
  c->hi = ival_fmin(cm + r, 1.0);
  s->lo = ival_fmax(sm - r, -1.0);
  s->hi = ival_fmin(sm + r, 1.0);
}

/* The union of two intervals */
static inline Ival
ival_hull(Ival a, Ival b)
{
  Ival r = {ival_fmin(a.lo, b.lo), ival_fmax(a.hi, b.hi)};
  return r;
}

/* The two directions of a turn U, V, W in intervals, d1 = V - U and
 * d2 = W - V, with c = d1 x d2 times the sign of the turn, their squared
 * lengths, their lengths, d1 . d2 and den = |d1| |d2| + d1 . d2 (#ival_turn) */
typedef struct
{
  Ival d1x, d1y, d2x, d2y, c, q1, q2, l1, l2, dot, den;
} IvalTurn;

/* The intervals of the turn U, V, W of sign @p turn, den read as
 * (d1 x d2)^2 / (|d1| |d2| - d1 . d2) where d1 . d2 is negative,
 * (|d1| |d2|)^2 being (d1 . d2)^2 + (d1 x d2)^2, so that a sharp turn does
 * not cancel the two */
static inline void
ival_turn(double ux, double uy, double vx, double vy, double wx, double wy,
  int turn, IvalTurn *t)
{
  t->d1x = ival_sub(ival(vx), ival(ux));
  t->d1y = ival_sub(ival(vy), ival(uy));
  t->d2x = ival_sub(ival(wx), ival(vx));
  t->d2y = ival_sub(ival(wy), ival(vy));
  Ival c = ival_cross(t->d1x, t->d1y, t->d2x, t->d2y);
  t->c = (turn > 0) ? c : ival_neg(c);
  t->q1 = ival_dot(t->d1x, t->d1y, t->d1x, t->d1y);
  t->q2 = ival_dot(t->d2x, t->d2y, t->d2x, t->d2y);
  t->l1 = ival_sqrt(t->q1);
  t->l2 = ival_sqrt(t->q2);
  t->dot = ival_dot(t->d1x, t->d1y, t->d2x, t->d2y);
  Ival p = ival_mul(t->l1, t->l2);
  t->den = (t->dot.hi < 0.0) ? ival_div(ival_mul(c, c), ival_sub(p, t->dot)) :
    ival_add(p, t->dot);
  return;
}

#endif /* __GEO_IVAL_H__ */
