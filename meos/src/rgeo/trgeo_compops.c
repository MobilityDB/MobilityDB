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
 * @brief Ever/always and temporal comparisons for temporal rigid geometries
 */

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_rgeo.h>
#include <pgtypes.h>
#include "geo/geo_dyadic.h"
#include "geo/geo_funcs.h"
#include "temporal/lifting.h"
#include "temporal/temporal.h"
#include "temporal/temporal_compops.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "rgeo/trgeo.h"
#include "rgeo/trgeo_spatialfuncs.h"
#include "rgeo/trgeo_utils.h"

/*****************************************************************************
 * The placed bodies of two temporal rigid geometries
 *
 * The value of a temporal rigid geometry at an instant is its body placed by
 * its pose, and two values are one where the placed bodies hold the same
 * vertices in the same order (#geo_eq). One body placed by two poses is one
 * exactly where the poses are, which the meeting of two pose segments decides
 * (#posesegms_meet); two bodies that no rigid motion maps onto each other are
 * never one (#trgeo_bodies_motion). Two distinct bodies that the rigid motion
 * `b = R(phi) a + c` maps onto each other are one where
 * `theta1 - theta2 = phi` modulo 2 pi and `x1 - x2 = R(theta2) c`.
 *
 * The turn of a 2D pose is the double `T = 2 M_PI` (#posesegm_interpolate),
 * and its rotation is the rotation by its angle taken in (-T/2, T/2]: on a
 * segment the angle is `s + f D` with rational `s` and `D` on at most two
 * pieces of the fraction `f`, cut where it passes T/2. `cos(phi)` and
 * `sin(phi)` are rational, so phi is 0 or transcendental, and `e^(i r)` is
 * transcendental for every algebraic `r` other than 0 (Hermite-Lindemann).
 * Hence at a rational fraction the bodies are one only where phi is 0, both
 * angles are 0 and `x1 - x2 = c`; where the relative position moves, a
 * meeting lies at an algebraic fraction, so it is that one; where it stands
 * still, each angle reaches its own target angle, at a rational fraction
 * where the target is 0 and at a transcendental one otherwise, which
 * certified enclosures date (#atan2_linear_form_sign). Two transcendental
 * fractions are one only where a linear form in logarithms vanishes, which
 * its rational term forbids where it is not 0 (Baker); a form whose rational
 * term is 0 and that the enclosures do not separate raises an error.
 *
 * In 3D the motion is `b = R(k) a + c` with a rational quaternion `k`
 * (#trgeo_bodies_motion), and the bodies are one where `q1` and `q2 k` are one
 * rotation and `x1 - x2 = R(q2) c`. The second turn of `q2 k` is the one of
 * `q2`, so the rotations meet where the meeting of two pose segments places
 * them (#pose3d_rotations_meet_place). Where the relative position stands
 * still, the turn of the second rotation takes `R(q2(0)) c` onto it at one
 * place on its turn (#bodies3d_offset_place); where it moves, `|x1 - x2|` is
 * `|c|` at the roots of a quadratic, and the turned offset meets it at a
 * rational root alone (Gelfond-Schneider), which an exact square root finds
 * (#dyadic_wide_sqrt_exact). The places of the two conditions are combined
 * and dated as the pose kernel combines and dates its own
 * (#pose_meet_place_and, #pose_meet_place_date).
 *****************************************************************************/

/* The two pose segments on a piece of their period: the angles `s[i] + f D[i]`
 * taken in (-T/2, T/2], and the relative position `x1 - x2 = H0 + f H1` */
typedef struct
{
  const DyadicWide *s[2], *D[2];
  DyadicWide *H0[2], *H1[2];
} BodiesPiece;

/* Raise the error of a place of two placed bodies that is not decided */
static void
bodies_undecided(void)
{
  meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
    "Cannot decide where two congruent bodies of temporal rigid geometries "
    "are placed as one");
  return;
}

/* The sign of `t - f` for the fraction `f` of @p r, 2 where it is not
 * decided: `t - form / G` has the sign of `G` times that of `G p - q form` */
static int
bodies_root_side(DyadicWideArena *ar, const PoseAngleRoot *r,
  const WideFrac *t)
{
  const DyadicWide *coef = t->q;
  const DyadicWide *coefpi = dyadic_wide_mul(ar, t->q, r->coefpi);
  const DyadicWide *coef0 = dyadic_wide_sub(ar,
    dyadic_wide_mul(ar, t->q, r->coef0), dyadic_wide_mul(ar, r->G, t->p));
  int sg = atan2_linear_form_sign(1, &r->s, &r->c, &coef, coefpi, coef0,
    ANGLE_LAST_BITS);
  return (sg == 2) ? 2 : - wide_sign(r->G) * sg;
}

/* True where the fraction `(atan2(s, c) + 2 pi k - s0) / D` lies strictly
 * inside (lo, hi) for one k in {-1, 0, 1}, setting it in @p r; the fractions
 * of two values of k lie at least `2 pi / |D| > 1` apart, so one at most
 * does. False with @p err set where it is not decided */
static bool
bodies_angle_root(DyadicWideArena *ar, const DyadicWide *s,
  const DyadicWide *c, const DyadicWide *s0, const DyadicWide *D,
  const WideFrac *lo, const WideFrac *hi, PoseAngleRoot *r, bool *err)
{
  for (int k = -1; k <= 1; k++)
  {
    PoseAngleRoot x = {s, c, dyadic_wide_of_int64(ar, 2 * k),
      dyadic_wide_neg(ar, s0), D};
    int sl = bodies_root_side(ar, &x, lo), sh = bodies_root_side(ar, &x, hi);
    if (sl == 2 || sh == 2)
    {
      *err = true;
      return false;
    }
    if (sl < 0 && sh > 0)
    {
      *r = x;
      return true;
    }
  }
  return false;
}

/* Set in @p res where two congruent bodies that the motion @p m maps onto
 * each other are placed as one strictly inside the piece (lo, hi) of two
 * pose segments, decided exactly; false where it is not decided, an error
 * being raised */
static bool
bodies_piece_meet(DyadicWideArena *ar, const TrgeoMotion *m,
  const BodiesPiece *pc, const WideFrac *lo, const WideFrac *hi,
  PoseMeetPlace *res)
{
  res->kind = POSE_MEET_NONE;
  bool phi0 = wide_sign(m->sin) == 0 && wide_sign(m->cos) > 0;
  bool err = false;
  if (! wide_vec_is_zero(pc->H1, 2))
  {
    /* The relative position moves: a meeting lies at an algebraic fraction,
     * where phi is 0 and both angles are 0, the second one reaching 0 at a
     * rational fraction or being 0 throughout */
    if (! phi0)
      return true;
    WideFrac f;
    if (wide_sign(pc->D[1]) != 0)
      f = wide_frac_make(ar, dyadic_wide_neg(ar, pc->s[1]), pc->D[1]);
    else if (wide_sign(pc->s[1]) != 0)
      return true;
    else if (wide_sign(pc->D[0]) != 0)
      f = wide_frac_make(ar, dyadic_wide_neg(ar, pc->s[0]), pc->D[0]);
    else if (wide_sign(pc->s[0]) != 0)
      return true;
    else
    {
      /* Both angles are 0 throughout: x1 - x2 = c at one fraction */
      int k = (wide_sign(pc->H1[0]) != 0) ? 0 : 1;
      f = wide_frac_make(ar, dyadic_wide_sub(ar, m->c[k],
        dyadic_wide_mul(ar, m->den, pc->H0[k])),
        dyadic_wide_mul(ar, m->den, pc->H1[k]));
    }
    /* Both angles s + D f are 0 at f: s q = -D p */
    if (! wide_frac_inside(ar, &f, lo, hi) ||
        dyadic_wide_product_cmp(ar, pc->s[0], f.q,
          dyadic_wide_neg(ar, pc->D[0]), f.p) != 0 ||
        dyadic_wide_product_cmp(ar, pc->s[1], f.q,
          dyadic_wide_neg(ar, pc->D[1]), f.p) != 0)
      return true;
    for (int k = 0; k < 2; k++)
    {
      /* den (H0 q + H1 p) = c q */
      const DyadicWide *h = dyadic_wide_add(ar,
        dyadic_wide_mul(ar, pc->H0[k], f.q),
        dyadic_wide_mul(ar, pc->H1[k], f.p));
      if (dyadic_wide_cmp(dyadic_wide_mul(ar, m->den, h),
          dyadic_wide_mul(ar, m->c[k], f.q)) != 0)
        return true;
    }
    res->kind = POSE_MEET_FRAC;
    res->f = f;
    return true;
  }
  /* The relative position stands still, at the length of c or never */
  DyadicWide *c[2] = {(DyadicWide *) m->c[0], (DyadicWide *) m->c[1]};
  if (dyadic_wide_cmp(dyadic_wide_mul(ar, dyadic_wide_mul(ar, m->den,
      m->den), wide_dot(ar, pc->H0, pc->H0, 2)), wide_dot(ar, c, c, 2)) != 0)
    return true;
  if (wide_vec_is_zero(c, 2))
  {
    /* The positions are one throughout and phi is not 0: the angles alone,
     * `s1 - s2 + f (D1 - D2) = phi + 2 pi k`, at a transcendental fraction */
    const DyadicWide *G = dyadic_wide_sub(ar, pc->D[0], pc->D[1]);
    if (wide_sign(G) == 0)
      return true;
    if (bodies_angle_root(ar, m->sin, m->cos,
        dyadic_wide_sub(ar, pc->s[0], pc->s[1]), G, lo, hi, &res->a, &err))
      res->kind = POSE_MEET_ANGLE;
    if (err)
      bodies_undecided();
    return ! err;
  }
  /* The second angle reaches arg v2, v2 = (x1 - x2) / c, and the first
   * arg v1, v1 = v2 e^(i phi), each up to a positive factor */
  const DyadicWide *re[2], *im[2];
  re[1] = wide_dot(ar, pc->H0, c, 2);
  im[1] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, pc->H0[1], c[0]),
    dyadic_wide_mul(ar, pc->H0[0], c[1]));
  re[0] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, re[1], m->cos),
    dyadic_wide_mul(ar, im[1], m->sin));
  im[0] = dyadic_wide_add(ar, dyadic_wide_mul(ar, re[1], m->sin),
    dyadic_wide_mul(ar, im[1], m->cos));
  PoseMeetPlace t[2];
  for (int i = 0; i < 2; i++)
  {
    bool one = wide_sign(im[i]) == 0 && wide_sign(re[i]) > 0;
    t[i].kind = POSE_MEET_NONE;
    if (wide_sign(pc->D[i]) == 0)
    {
      /* A still angle is its target throughout or never */
      if (one && wide_sign(pc->s[i]) == 0)
        t[i].kind = POSE_MEET_ALL;
    }
    else if (one)
    {
      /* The target 0 is reached at a rational fraction */
      WideFrac f = wide_frac_make(ar, dyadic_wide_neg(ar, pc->s[i]),
        pc->D[i]);
      if (wide_frac_inside(ar, &f, lo, hi))
      {
        t[i].kind = POSE_MEET_FRAC;
        t[i].f = f;
      }
    }
    /* The target pi lies outside (-T/2, T/2]; another one is reached at a
     * transcendental fraction */
    else if (wide_sign(im[i]) != 0)
    {
      if (bodies_angle_root(ar, im[i], re[i], pc->s[i], pc->D[i], lo, hi,
          &t[i].a, &err))
        t[i].kind = POSE_MEET_ANGLE;
      if (err)
      {
        bodies_undecided();
        return false;
      }
    }
    if (t[i].kind == POSE_MEET_NONE)
      return true;
  }
  if (t[0].kind == POSE_MEET_ALL || t[1].kind == POSE_MEET_ALL)
  {
    *res = (t[0].kind == POSE_MEET_ALL) ? t[1] : t[0];
    return true;
  }
  if (t[0].kind == POSE_MEET_FRAC && t[1].kind == POSE_MEET_FRAC)
  {
    if (wide_frac_cmp(ar, &t[0].f, &t[1].f) == 0)
      *res = t[0];
    return true;
  }
  /* A rational fraction is no transcendental one */
  if (t[0].kind != t[1].kind)
    return true;
  /* Two angles turning as one reach one fraction where their targets are
   * one, that is, where phi is 0 */
  if (dyadic_wide_cmp(pc->D[0], pc->D[1]) == 0 &&
      dyadic_wide_cmp(pc->s[0], pc->s[1]) == 0)
  {
    if (phi0)
      *res = t[1];
    return true;
  }
  /* f1 = f2 where `D2 form1 - D1 form2` is 0, a linear form in logarithms */
  const DyadicWide *s[2] = {t[0].a.s, t[1].a.s};
  const DyadicWide *cs[2] = {t[0].a.c, t[1].a.c};
  const DyadicWide *coef[2] = {pc->D[1], dyadic_wide_neg(ar, pc->D[0])};
  const DyadicWide *coefpi = dyadic_wide_sub(ar,
    dyadic_wide_mul(ar, pc->D[1], t[0].a.coefpi),
    dyadic_wide_mul(ar, pc->D[0], t[1].a.coefpi));
  const DyadicWide *coef0 = dyadic_wide_sub(ar,
    dyadic_wide_mul(ar, pc->D[1], t[0].a.coef0),
    dyadic_wide_mul(ar, pc->D[0], t[1].a.coef0));
  if (atan2_linear_form_sign(2, s, cs, coef, coefpi, coef0,
      ANGLE_LAST_BITS) != 2 || wide_sign(coef0) != 0)
    return true;
  bodies_undecided();
  return false;
}

/* The operands of #bodies_root_offset_sign */
typedef struct
{
  DyadicWideArena *ar;          /**< The arena of the exact numbers */
  const PoseAngleRoot *r;     /**< The fraction */
  int64 d;                      /**< The duration of the period */
} BodiesRootDating;

/* The sign at the offset `m + half` of the period less the fraction of an
 * angle, as #linear_crossing_nearest reads it; where it is not decided, an
 * error is raised */
static int
bodies_root_offset_sign(const void *arg, int64 m, double half)
{
  const BodiesRootDating *c = (const BodiesRootDating *) arg;
  DyadicWideMark mark = dyadic_wide_arena_mark(c->ar);
  WideFrac t = wide_frac_offset(c->ar, m, half, c->d);
  int result = bodies_root_side(c->ar, c->r, &t);
  dyadic_wide_arena_release(c->ar, mark);
  if (result == 2)
  {
    bodies_undecided();
    return 0;
  }
  return result;
}

/* The microsecond nearest to the fraction of an angle, a tie going to the
 * even timestamp, false where it is a bound (#linear_crossing_nearest) */
static bool
bodies_root_date(DyadicWideArena *ar, const PoseAngleRoot *r,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  BodiesRootDating c = {ar, r, upper - lower};
  double f = (atan2(dyadic_wide_approx(r->s), dyadic_wide_approx(r->c)) +
    dyadic_wide_approx(r->coefpi) * M_PI + dyadic_wide_approx(r->coef0)) /
    dyadic_wide_approx(r->G);
  return linear_crossing_nearest(&bodies_root_offset_sign, &c, -1, 1,
    f * (double) c.d, -1.0, lower, upper, t);
}

/* Set the relative position `x1 - x2 = H0 + f H1` of two pose segments over
 * one period, in @p nd coordinates, held exactly */
static void
bodies_relative_position(DyadicWideArena *ar, const Pose *p1s,
  const Pose *p1e, const Pose *p2s, const Pose *p2e, int nd, DyadicWide **H0,
  DyadicWide **H1)
{
  for (int k = 0; k < nd; k++)
  {
    H0[k] = dyadic_wide_add_double(ar,
      dyadic_wide_of_double(ar, p1s->data[k]), p2s->data[k], -1);
    H1[k] = dyadic_wide_sub(ar, dyadic_wide_add_double(ar,
      dyadic_wide_of_double(ar, p1e->data[k]), p1s->data[k], -1),
      dyadic_wide_add_double(ar, dyadic_wide_of_double(ar, p2e->data[k]),
        p2s->data[k], -1));
  }
  return;
}

/* The angle of a 2D pose segment, `alpha + f D` with `D` the step of
 * #posesegm_interpolate, held exactly, and the fraction where it passes
 * T/2 with the turn it takes there: the integer `n0` such that the angle
 * less `n0 T` lies in (-T/2, T/2] near the start, and `cut` true with the
 * fraction in @p fcut where it changes strictly inside the period */
static void
bodies_angle_path(DyadicWideArena *ar, double alpha, double end,
  const DyadicWide **D, int *n0, bool *cut, WideFrac *fcut)
{
  const DyadicWide *a = dyadic_wide_of_double(ar, alpha);
  *D = pose2d_step_wide(ar, alpha, end, angle_step_turns(alpha, end));
  int sd = wide_sign(*D);
  /* A stored angle of -T/2 is T/2 less a turn */
  *n0 = (alpha == -M_PI && sd <= 0) ? -1 : 0;
  *cut = false;
  if (sd == 0 || *n0 == -1)
    return;
  /* The angle passes T/2 at (T/2 - alpha) / D, or -T/2 at (-T/2 - alpha) / D */
  const DyadicWide *num = dyadic_wide_add_double(ar,
    dyadic_wide_neg(ar, a), M_PI, sd > 0 ? 1 : -1);
  *fcut = wide_frac_make(ar, num, *D);
  WideFrac one = wide_frac_of_int64(ar, 1, 1);
  *cut = wide_frac_cmp(ar, fcut, &one) < 0;
  return;
}

/* The largest number of instants where two placed bodies are one strictly
 * inside a segment, one per piece of it */
#define BODIES_MAX_MEETS 3

/* Set where two congruent 2D bodies placed by two pose segments over one
 * period are one strictly inside it, @p all where they are throughout and in
 * @p ts the microseconds nearest to the instants where they are, in order;
 * false where it is not decided, an error being raised */
static bool
bodies_segm_meet(DyadicCtx *ctx, const TrgeoMotion *m, const Pose *p1s,
  const Pose *p1e, const Pose *p2s, const Pose *p2e, TimestampTz lower,
  TimestampTz upper, bool *all, TimestampTz *ts, int *nts)
{
  DyadicWideArena *ar = &ctx->warena;
  *all = false;
  *nts = 0;
  const Pose *ps[2] = {p1s, p2s}, *pe[2] = {p1e, p2e};
  const DyadicWide *D[2];
  int n0[2];
  bool cut[2];
  WideFrac fcut[2];
  for (int i = 0; i < 2; i++)
    bodies_angle_path(ar, ps[i]->data[2], pe[i]->data[2], &D[i], &n0[i],
      &cut[i], &fcut[i]);
  BodiesPiece pc;
  bodies_relative_position(ar, p1s, p1e, p2s, p2e, 2, pc.H0, pc.H1);
  pc.D[0] = D[0];
  pc.D[1] = D[1];
  /* The pieces of the period between the fractions where an angle is cut */
  WideFrac b[4];
  int nb = 0;
  b[nb++] = wide_frac_of_int64(ar, 0, 1);
  for (int i = 0; i < 2; i++)
    if (cut[i])
      b[nb++] = fcut[i];
  if (nb == 3 && wide_frac_cmp(ar, &b[1], &b[2]) > 0)
  {
    WideFrac x = b[1];
    b[1] = b[2];
    b[2] = x;
  }
  b[nb++] = wide_frac_of_int64(ar, 1, 1);
  const DyadicWide *T = dyadic_wide_of_double(ar, 2.0 * M_PI);
  for (int j = 0; j + 1 < nb; j++)
  {
    if (wide_frac_cmp(ar, &b[j], &b[j + 1]) == 0)
      continue;
    for (int i = 0; i < 2; i++)
    {
      /* The turn taken past the cut: up where the angle increases */
      int n = n0[i];
      if (cut[i] && wide_frac_cmp(ar, &b[j], &fcut[i]) >= 0)
        n += wide_sign(D[i]);
      pc.s[i] = dyadic_wide_sub(ar, dyadic_wide_of_double(ar, ps[i]->data[2]),
        dyadic_wide_mul(ar, dyadic_wide_of_int64(ar, n), T));
    }
    PoseMeetPlace res;
    if (! bodies_piece_meet(ar, m, &pc, &b[j], &b[j + 1], &res))
      return false;
    TimestampTz t;
    bool dated = false;
    if (res.kind == POSE_MEET_ALL)
      *all = true;
    else if (res.kind == POSE_MEET_FRAC)
      dated = wide_frac_nearest(ar, &res.f, lower, upper, &t);
    else if (res.kind == POSE_MEET_ANGLE)
    {
      dated = bodies_root_date(ar, &res.a, lower, upper, &t);
      if (meos_errno())
        return false;
    }
    if (dated && (*nts == 0 || ts[*nts - 1] != t))
      ts[(*nts)++] = t;
  }
  return true;
}

/* Set @p r to `|q|^2 R(q) v`, the vector part of the conjugation `q (0, v) q*`
 * of an exact vector by an exact quaternion (#wide_quat_mul), the rotation of
 * #quaternion_rotate_vector scaled by `|q|^2` */
static void
wide_quat_conjugate_vector(DyadicWideArena *ar, DyadicWide *const *q,
  DyadicWide *const *v, DyadicWide **r)
{
  DyadicWide *pv[4] = {dyadic_wide_of_int64(ar, 0), v[0], v[1], v[2]};
  DyadicWide *t[4], *u[4];
  wide_quat_mul(ar, q, pv, false, t);
  wide_quat_mul(ar, t, q, true, u);
  for (int k = 0; k < 3; k++)
    r[k] = u[k + 1];
  return;
}

/* True where two exact quaternions are one rotation: the vector part of the
 * rotation of one relative to the other is zero (#pose3d_rotation_relative),
 * as #pose3d_rotations_meet_place tests it */
static bool
wide_quat_same_rotation(DyadicWideArena *ar, DyadicWide *const *a,
  DyadicWide *const *b)
{
  DyadicWide *r[4];
  pose3d_rotation_relative(ar, a, b, false, r);
  return wide_vec_is_zero(r + 1, 3);
}

/* Set in @p pl where the turn @p p of a 3D pose segment takes the vector @p A
 * onto @p B, both held exactly: the rotation `e(f)` of the turn at the
 * fraction f is the rotation about its axis v by twice the half-angle
 * `f alpha`, at most 180 degrees, so the components along v must be one and
 * the parts a and b orthogonal to it of one length, and the rotation is the
 * one of the quaternion `(a . a + a . b, a x b)` about v, placed on the turn
 * (#pose3d_turn_meet_place). Throughout where the turn keeps A, at the
 * fraction @p F only where it is not NULL */
static void
bodies3d_offset_place(DyadicCtx *ctx, DyadicWide *const *p,
  DyadicWide *const *A, DyadicWide *const *B, const WideFrac *F,
  PoseMeetPlace *pl)
{
  DyadicWideArena *ar = &ctx->warena;
  pl->kind = POSE_MEET_NONE;
  DyadicWide *const *v = p + 1;
  if (dyadic_wide_cmp(wide_dot(ar, A, A, 3), wide_dot(ar, B, B, 3)) != 0)
    return;
  bool turns = ! wide_vec_is_zero(v, 3);
  const DyadicWide *S = wide_dot(ar, v, v, 3), *Av = wide_dot(ar, A, v, 3),
    *Bv = wide_dot(ar, B, v, 3);
  if (turns && dyadic_wide_cmp(Av, Bv) != 0)
    return;
  /* The parts orthogonal to the axis, times S */
  DyadicWide *a[3], *b[3];
  for (int k = 0; k < 3; k++)
  {
    a[k] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, S, A[k]),
      dyadic_wide_mul(ar, Av, v[k]));
    b[k] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, S, B[k]),
      dyadic_wide_mul(ar, Bv, v[k]));
  }
  if (! turns || wide_vec_is_zero(a, 3))
  {
    /* The turn keeps A */
    bool eq = true;
    for (int k = 0; k < 3 && eq; k++)
      eq = dyadic_wide_cmp(A[k], B[k]) == 0;
    if (eq)
    {
      pl->kind = F ? POSE_MEET_FRAC : POSE_MEET_ALL;
      if (F)
        pl->f = *F;
    }
    return;
  }
  Pose3dTurnRatio r;
  memset(&r, 0, sizeof(r));
  DyadicWide *x[3];
  wide_cross3(ar, a, b, x);
  if (wide_vec_is_zero(x, 3))
  {
    /* No rotation, reached at the start alone, or a half turn */
    if (wide_sign(wide_dot(ar, a, b, 3)) > 0)
      return;
    r.pn[0] = dyadic_wide_of_int64(ar, 0);
    for (int k = 0; k < 3; k++)
      r.pn[k + 1] = v[k];
  }
  else
  {
    /* A rotation about the opposite of v is beyond 180 degrees about v */
    if (wide_sign(wide_dot(ar, x, v, 3)) < 0)
      return;
    r.pn[0] = dyadic_wide_add(ar, wide_dot(ar, a, a, 3),
      wide_dot(ar, a, b, 3));
    for (int k = 0; k < 3; k++)
      r.pn[k + 1] = x[k];
  }
  memcpy(r.pd, p, sizeof(r.pd));
  pose3d_turn_ratio_norms(ar, &r);
  pose3d_turn_meet_place(ctx, &r, F == NULL, F, pl);
  return;
}

/* The rational fractions strictly inside (0, 1) where
 * `s^2 |H0 + f H1|^2 = |A|^2`, H1 not 0, in increasing order, and their
 * number: the roots of a quadratic whose discriminant is the square of a
 * rational (#dyadic_wide_sqrt_exact) */
static int
bodies3d_offset_fracs(DyadicWideArena *ar, DyadicWide *const *H0,
  DyadicWide *const *H1, const DyadicWide *s, DyadicWide *const *A,
  WideFrac *f)
{
  const DyadicWide *s2 = dyadic_wide_mul(ar, s, s);
  const DyadicWide *a = dyadic_wide_mul(ar, s2, wide_dot(ar, H1, H1, 3));
  const DyadicWide *b = dyadic_wide_mul(ar, dyadic_wide_of_int64(ar, 2),
    dyadic_wide_mul(ar, s2, wide_dot(ar, H0, H1, 3)));
  const DyadicWide *c = dyadic_wide_sub(ar,
    dyadic_wide_mul(ar, s2, wide_dot(ar, H0, H0, 3)), wide_dot(ar, A, A, 3));
  const DyadicWide *disc = dyadic_wide_sub(ar, dyadic_wide_mul(ar, b, b),
    dyadic_wide_mul(ar, dyadic_wide_of_int64(ar, 4),
      dyadic_wide_mul(ar, a, c)));
  DyadicWide *r;
  if (! dyadic_wide_sqrt_exact(ar, disc, &r))
    return 0;
  WideFrac zero = wide_frac_of_int64(ar, 0, 1),
    one = wide_frac_of_int64(ar, 1, 1);
  const DyadicWide *a2 = dyadic_wide_mul(ar, dyadic_wide_of_int64(ar, 2), a);
  int n = 0;
  for (int sg = -1; sg <= 1; sg += 2)
  {
    WideFrac x = wide_frac_make(ar, dyadic_wide_sub(ar, (sg > 0) ? r :
      dyadic_wide_neg(ar, r), b), a2);
    if (wide_frac_inside(ar, &x, &zero, &one) &&
        (n == 0 || wide_frac_cmp(ar, &x, &f[0]) != 0))
      f[n++] = x;
  }
  return n;
}

/* Set where two congruent 3D bodies placed by two pose segments over one
 * period are one strictly inside it, @p all where they are throughout and in
 * @p ts the microseconds nearest to the instants where they are, in order;
 * false where it is not decided, an error being raised.
 * The bodies are one where `q1(f)` and `q2(f) k` are one rotation and
 * `x1(f) - x2(f) = R(q2(f)) c`. The second segment turns `q2(f) k` as it
 * turns `q2(f)`, so the rotations are one where two pose segments are
 * (#pose3d_rotations_meet_place). With `h(f) = H0 + f H1` and
 * `A = R(q2(0)) c`, the positions ask the turn of the second segment to take
 * A onto `h(f)` (#bodies3d_offset_place): where H1 is 0, at the place of that
 * rotation on the turn; where it is not, `|h(f)| = |c|` holds at most at two
 * algebraic fractions, and at one that is irrational the turn holds a
 * transcendental rotation (Gelfond-Schneider) while `h(f)` is algebraic, so
 * only the rational ones are kept (#bodies3d_offset_fracs). The two places
 * are one where the meeting of two pose segments says (#pose_meet_place_and) */
static bool
bodies3d_segm_meet(DyadicCtx *ctx, const TrgeoMotion *m, const Pose *p1s,
  const Pose *p1e, const Pose *p2s, const Pose *p2e, TimestampTz lower,
  TimestampTz upper, bool *all, TimestampTz *ts, int *nts)
{
  DyadicWideArena *ar = &ctx->warena;
  *all = false;
  *nts = 0;
  /* Where the rotations are one */
  const Pose *ps[4] = {p1s, p1e, p2s, p2e};
  DyadicWide *q[4][4], *x[4];
  for (int i = 0; i < 4; i++)
  {
    wide_vec_of_double(ar, &ps[i]->data[3], (i < 2) ? q[i] : x, 4);
    if (i >= 2)
      wide_quat_mul(ar, x, m->k, false, q[i]);
  }
  WideFrac none = {NULL, NULL};
  PoseMeetPlace rot;
  if (! pose3d_rotations_meet_place(ctx, q[0], q[1], q[2], q[3], true, &none,
      &rot))
    return false;
  if (rot.kind == POSE_MEET_NONE)
    return true;
  /* The offset turned by the start of the second, A over s = |q2(0)|^2 den,
   * and the turn of the second */
  DyadicWide *A[3], *p[4], *H0[3], *H1[3], *a2[4], *b2[4];
  wide_vec_of_double(ar, &p2s->data[3], a2, 4);
  wide_vec_of_double(ar, &p2e->data[3], b2, 4);
  wide_quat_conjugate_vector(ar, a2, m->c, A);
  const DyadicWide *s = dyadic_wide_mul(ar, wide_dot(ar, a2, a2, 4), m->den);
  pose3d_rotation_relative(ar, a2, b2, true, p);
  bodies_relative_position(ar, p1s, p1e, p2s, p2e, 3, H0, H1);
  PoseMeetPlace pos[2];
  int npos = 0;
  if (wide_vec_is_zero(H1, 3))
  {
    /* The relative position stands still: the turn takes A onto s H0 */
    DyadicWide *B[3];
    for (int k = 0; k < 3; k++)
      B[k] = dyadic_wide_mul(ar, s, H0[k]);
    bodies3d_offset_place(ctx, p, A, B, NULL, &pos[npos]);
    if (pos[npos].kind != POSE_MEET_NONE)
      npos++;
  }
  else
  {
    /* At a rational fraction p / q the turn takes q A onto s (q H0 + p H1) */
    WideFrac f[2];
    int nf = bodies3d_offset_fracs(ar, H0, H1, s, A, f);
    for (int i = 0; i < nf; i++)
    {
      DyadicWide *qA[3], *B[3];
      for (int k = 0; k < 3; k++)
      {
        qA[k] = dyadic_wide_mul(ar, f[i].q, A[k]);
        B[k] = dyadic_wide_mul(ar, s, dyadic_wide_add(ar,
          dyadic_wide_mul(ar, H0[k], f[i].q),
          dyadic_wide_mul(ar, H1[k], f[i].p)));
      }
      bodies3d_offset_place(ctx, p, qA, B, &f[i], &pos[npos]);
      if (pos[npos].kind != POSE_MEET_NONE)
        npos++;
    }
  }
  for (int i = 0; i < npos; i++)
  {
    PoseMeetPlace pl = rot;
    if (! pose_meet_place_and(ctx, &pl, &pos[i]))
      return false;
    if (pl.kind == POSE_MEET_ALL)
      *all = true;
    else if (pl.kind != POSE_MEET_NONE)
    {
      TimestampTz t;
      bool dated = pose_meet_place_date(ctx, &pl, lower, upper, &t);
      if (meos_errno())
        return false;
      if (dated && (*nts == 0 || ts[*nts - 1] != t))
        ts[(*nts)++] = t;
    }
  }
  return true;
}

/* The dimension of the bodies of two temporal rigid geometries and the rigid
 * motion between them */
typedef struct
{
  int nd;                 /**< Dimension of the bodies */
  TrgeoMotion m;          /**< The motion */
} BodiesPair;

/* True where two congruent bodies are placed as one by two poses, decided
 * exactly: in 2D where phi is 0, both angles are 0 and `x1 - x2 = c`, a
 * rational angle other than 0 having a transcendental cosine (Lindemann); in
 * 3D where `q1` and `q2 k` are one rotation and `x1 - x2 = R(q2) c` */
static bool
bodies_inst_eq(DyadicWideArena *ar, const BodiesPair *bp, const Pose *p1,
  const Pose *p2)
{
  if (bp->nd == 2)
  {
    const TrgeoMotion *m = &bp->m;
    if (wide_sign(m->sin) != 0 || wide_sign(m->cos) <= 0 ||
        p1->data[2] != 0.0 || p2->data[2] != 0.0)
      return false;
    for (int k = 0; k < 2; k++)
      if (dyadic_wide_cmp(dyadic_wide_mul(ar, m->den, dyadic_wide_add_double(
          ar, dyadic_wide_of_double(ar, p1->data[k]), p2->data[k], -1)),
          m->c[k]) != 0)
        return false;
    return true;
  }
  /* q1 and q2 k one rotation and |q2|^2 den (x1 - x2) = Q(q2) (den c) */
  const TrgeoMotion *m = &bp->m;
  DyadicWide *q1[4], *q2[4], *q2k[4], *rc[3];
  wide_vec_of_double(ar, &p1->data[3], q1, 4);
  wide_vec_of_double(ar, &p2->data[3], q2, 4);
  wide_quat_mul(ar, q2, m->k, false, q2k);
  if (! wide_quat_same_rotation(ar, q1, q2k))
    return false;
  wide_quat_conjugate_vector(ar, q2, m->c, rc);
  const DyadicWide *n2 = wide_dot(ar, q2, q2, 4);
  for (int k = 0; k < 3; k++)
    if (dyadic_wide_cmp(dyadic_wide_mul(ar, n2, dyadic_wide_mul(ar, m->den,
        dyadic_wide_add_double(ar, dyadic_wide_of_double(ar, p1->data[k]),
          p2->data[k], -1))), rc[k]) != 0)
      return false;
  return true;
}

/* Append to @p seqs the temporal Boolean @p v on the period from @p lower to
 * @p upper, an instant where they are one (#tsequence_from_base_tstzspan) */
static void
tbool_seq_period(bool v, TimestampTz lower, TimestampTz upper, bool inc,
  TSequence **seqs, int *n)
{
  Span s;
  span_set(TimestampTzGetDatum(lower), TimestampTzGetDatum(upper), inc, inc,
    T_TIMESTAMPTZ, T_TSTZSPAN, &s);
  seqs[(*n)++] = tsequence_from_base_tstzspan(BoolGetDatum(v), T_TBOOL, &s,
    STEP);
  return;
}

/* Append to @p seqs the temporal Boolean of where two congruent bodies placed
 * by two synchronized continuous sequences of poses are one, or not one where
 * @p ne; false where it is not decided, an error being raised */
static bool
bodies_tcomp_seq(DyadicCtx *ctx, const BodiesPair *bp, const TSequence *seq1,
  const TSequence *seq2, bool ne, TSequence **seqs, int *n)
{
  DyadicWideArena *ar = &ctx->warena;
  bool linear1 = MEOS_FLAGS_LINEAR_INTERP(seq1->flags),
    linear2 = MEOS_FLAGS_LINEAR_INTERP(seq2->flags);
  for (int i = 0; i < seq1->count; i++)
  {
    const TInstant *i1 = TSEQUENCE_INST_N(seq1, i);
    const TInstant *i2 = TSEQUENCE_INST_N(seq2, i);
    const Pose *p1 = DatumGetPoseP(tinstant_value_p(i1));
    const Pose *p2 = DatumGetPoseP(tinstant_value_p(i2));
    DyadicWideMark mark = dyadic_wide_arena_mark(ar);
    bool v = bodies_inst_eq(ar, bp, p1, p2);
    if ((i > 0 || seq1->period.lower_inc) &&
        (i < seq1->count - 1 || seq1->period.upper_inc))
      tbool_seq_period(v != ne, i1->t, i1->t, true, seqs, n);
    if (i == seq1->count - 1)
    {
      dyadic_wide_arena_release(ar, mark);
      break;
    }
    const TInstant *j1 = TSEQUENCE_INST_N(seq1, i + 1);
    const TInstant *j2 = TSEQUENCE_INST_N(seq2, i + 1);
    bool all = v;
    TimestampTz ts[BODIES_MAX_MEETS];
    int nts = 0;
    if (linear1 || linear2)
    {
      /* A step segment holds its start pose until its end */
      const Pose *e1 = DatumGetPoseP(tinstant_value_p(linear1 ? j1 : i1));
      const Pose *e2 = DatumGetPoseP(tinstant_value_p(linear2 ? j2 : i2));
      bool ok = (bp->nd == 2) ?
        bodies_segm_meet(ctx, &bp->m, p1, e1, p2, e2, i1->t, j1->t, &all,
          ts, &nts) :
        bodies3d_segm_meet(ctx, &bp->m, p1, e1, p2, e2, i1->t, j1->t, &all,
          ts, &nts);
      if (! ok)
        return false;
    }
    dyadic_wide_arena_release(ar, mark);
    TimestampTz lower = i1->t;
    for (int k = 0; k <= nts; k++)
    {
      TimestampTz upper = (k < nts) ? ts[k] : j1->t;
      tbool_seq_period(all != ne, lower, upper, false, seqs, n);
      if (k < nts)
        tbool_seq_period(! ne, ts[k], ts[k], true, seqs, n);
      lower = upper;
    }
  }
  return true;
}

/**
 * @brief Return the temporal equality, or inequality where @p ne, of two
 * temporal rigid geometries whose distinct bodies are congruent, decided
 * exactly, NULL where they share no time or with an error
 * @details The poses are synchronized (#intersection_temporal_temporal), each
 * instant compared exactly (#bodies_inst_eq) and each linear segment in 2D
 * read where its placed bodies are one (#bodies_segm_meet). Two sequences
 * whose answer is one sequence give that sequence, as
 * #tfunc_tcontseq_tcontseq returns it
 */
static Temporal *
tcomp_trgeometry_congruent(const Temporal *temp1, const Temporal *temp2,
  const BodiesPair *bp, DyadicCtx *ctx, bool ne)
{
  Temporal *tp1 = trgeometry_to_tpose(temp1);
  Temporal *tp2 = trgeometry_to_tpose(temp2);
  Temporal *sync1, *sync2, *result = NULL;
  if (! tp1 || ! tp2 ||
      ! intersection_temporal_temporal(tp1, tp2, SYNCHRONIZE_NOCROSS, &sync1,
        &sync2))
  {
    if (tp1)
      pfree(tp1);
    if (tp2)
      pfree(tp2);
    return NULL;
  }
  DyadicWideArena *ar = &ctx->warena;
  if (sync1->subtype == TINSTANT)
  {
    const TInstant *i1 = (TInstant *) sync1, *i2 = (TInstant *) sync2;
    bool v = bodies_inst_eq(ar, bp, DatumGetPoseP(tinstant_value_p(i1)),
      DatumGetPoseP(tinstant_value_p(i2)));
    result = (Temporal *) tinstant_make(BoolGetDatum(v != ne), T_TBOOL,
      i1->t);
  }
  else if (MEOS_FLAGS_DISCRETE_INTERP(sync1->flags))
  {
    const TSequence *seq1 = (TSequence *) sync1, *seq2 = (TSequence *) sync2;
    TInstant **insts = palloc(sizeof(TInstant *) * seq1->count);
    for (int i = 0; i < seq1->count; i++)
    {
      const TInstant *i1 = TSEQUENCE_INST_N(seq1, i);
      bool v = bodies_inst_eq(ar, bp, DatumGetPoseP(tinstant_value_p(i1)),
        DatumGetPoseP(tinstant_value_p(TSEQUENCE_INST_N(seq2, i))));
      insts[i] = tinstant_make(BoolGetDatum(v != ne), T_TBOOL, i1->t);
    }
    result = (Temporal *) tsequence_make_free(insts, seq1->count, true, true,
      DISCRETE, NORMALIZE_NO);
  }
  else
  {
    bool isseq = sync1->subtype == TSEQUENCE;
    int nseqs = isseq ? 1 : ((TSequenceSet *) sync1)->count;
    int maxseqs = 0;
    for (int i = 0; i < nseqs; i++)
    {
      const TSequence *seq = isseq ? (TSequence *) sync1 :
        TSEQUENCESET_SEQ_N((TSequenceSet *) sync1, i);
      maxseqs += seq->count * (2 + 2 * BODIES_MAX_MEETS);
    }
    TSequence **seqs = palloc(sizeof(TSequence *) * maxseqs);
    int n = 0;
    bool ok = true;
    for (int i = 0; i < nseqs && ok; i++)
    {
      const TSequence *seq1 = isseq ? (TSequence *) sync1 :
        TSEQUENCESET_SEQ_N((TSequenceSet *) sync1, i);
      const TSequence *seq2 = isseq ? (TSequence *) sync2 :
        TSEQUENCESET_SEQ_N((TSequenceSet *) sync2, i);
      ok = bodies_tcomp_seq(ctx, bp, seq1, seq2, ne, seqs, &n);
    }
    if (ok)
    {
      TSequenceSet *ss = tsequenceset_make_free(seqs, n, NORMALIZE);
      if (isseq && ss->count == 1)
      {
        result = (Temporal *) tsequenceset_as_tsequence(ss);
        pfree(ss);
      }
      else
        result = (Temporal *) ss;
    }
    else
    {
      for (int i = 0; i < n; i++)
        pfree(seqs[i]);
      pfree(seqs);
    }
  }
  pfree(tp1); pfree(tp2); pfree(sync1); pfree(sync2);
  return result;
}

/* How the bodies of two temporal rigid geometries are related, with the
 * motion #tcomp_trgeometry_congruent reads; an error is raised for bodies
 * whose vertices fix no rigid motion */
static TrgeoBodies
trgeometry_bodies_pair(const Temporal *temp1, const Temporal *temp2,
  DyadicCtx *ctx, BodiesPair *bp)
{
  memset(bp, 0, sizeof(BodiesPair));
  const GSERIALIZED *gs1 = trgeometry_geom_p(temp1),
    *gs2 = trgeometry_geom_p(temp2);
  TrgeoBodies result = trgeo_bodies_motion(gs1, gs2, &ctx->warena, &bp->m);
  bp->nd = FLAGS_GET_Z(gs1->gflags) ? 3 : 2;
  if (result == TRGEO_BODIES_DEGENERATE)
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The comparison of temporal rigid geometries needs bodies whose "
      "vertices fix a rigid motion: two distinct ones in 2D, three not on "
      "a line in 3D");
  return result;
}

/**
 * @brief Return the temporal equality, or inequality where @p func is
 * #datum2_ne, of two temporal rigid geometries, compared on their placed
 * bodies and decided exactly, NULL where they share no time or with an error
 * @details One body is placed alike where the poses are
 * (#tcomp_temporal_temporal), two bodies no rigid motion maps onto each
 * other never (#trgeo_bodies_motion), and two distinct congruent bodies
 * where their poses differ by the motion (#tcomp_trgeometry_congruent). A
 * body whose vertices fix no rigid motion raises an error
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @param[in] func #datum2_eq or #datum2_ne
 */
Temporal *
tcomp_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2,
  Datum (*func)(Datum, Datum, MeosType))
{
  assert(func == &datum2_eq || func == &datum2_ne);
  bool ne = (func == &datum2_ne);
  DyadicCtx ctx;
  dyadic_ctx_init(&ctx, true);
  BodiesPair bp;
  Temporal *result = NULL;
  switch (trgeometry_bodies_pair(temp1, temp2, &ctx, &bp))
  {
    case TRGEO_BODIES_SAME:
      result = tcomp_temporal_temporal(temp1, temp2, func);
      break;
    case TRGEO_BODIES_APART:
      result = tcomp_temporal_temporal(temp1, temp2,
        ne ? &datum2_true : &datum2_false);
      break;
    case TRGEO_BODIES_CONGRUENT:
    {
      /* The kernels read the error number of what they call */
      int last_errno = meos_errno_reset();
      result = lifting_result(tcomp_trgeometry_congruent(temp1, temp2, &bp,
        &ctx, ne), last_errno);
      break;
    }
    default: /* TRGEO_BODIES_DEGENERATE, the error raised */
      break;
  }
  dyadic_ctx_free(&ctx);
  return result;
}

/*****************************************************************************
 * Ever/always comparisons
 *****************************************************************************/

/**
 * @brief Return the comparison of the posed reference polygon of a temporal
 * rigid geometry at a timestamp with a geometry
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] gs Geometry
 * @param[in] func Comparison function
 */
static bool
eacomp_trgeometry_geo_inst(const Temporal *temp, TimestampTz t,
  const GSERIALIZED *gs, Datum (*func)(Datum, Datum, MeosType))
{
  Datum mat;
  if (! trgeometry_value_at_timestamptz_intl(temp, t, false, &mat))
    return false;
  bool result = DatumGetBool(func(mat, PointerGetDatum(gs), T_GEOMETRY));
  pfree(DatumGetPointer(mat));
  return result;
}

/**
 * @brief Return true if a temporal rigid geometry and a geometry satisfy the
 * ever/always comparison
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] func Comparison function
 * @note The generic lifting infrastructure cannot be used here because the
 * base type of a temporal rigid geometry is a pose, not a geometry. The posed
 * reference polygon is materialised at every instant and compared to the
 * static geometry.
 */
static int
eacomp_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs,
  Datum (*func)(Datum, Datum, MeosType), bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_trgeometry_geo(temp, gs))
    return -1;
  /* An empty geometry has no point, so it equals no value at any instant */
  if (gserialized_is_empty(gs))
    return (func == &datum2_ne) ? 1 : 0;
  assert(func);

  if (temp->subtype == TINSTANT)
    return (int) eacomp_trgeometry_geo_inst(temp, ((TInstant *) temp)->t, gs, func);
  if (temp->subtype == TSEQUENCE)
  {
    const TSequence *seq = (const TSequence *) temp;
    for (int i = 0; i < seq->count; i++)
    {
      bool val = eacomp_trgeometry_geo_inst(temp,
        TSEQUENCE_INST_N(seq, i)->t, gs, func);
      if (ever && val) return 1;
      if (! ever && ! val) return 0;
    }
    return ever ? 0 : 1;
  }
  /* TSEQUENCESET */
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    for (int j = 0; j < seq->count; j++)
    {
      bool val = eacomp_trgeometry_geo_inst(temp,
        TSEQUENCE_INST_N(seq, j)->t, gs, func);
      if (ever && val) return 1;
      if (! ever && ! val) return 0;
    }
  }
  return ever ? 0 : 1;
}

/**
 * @brief Return 1 if two temporal rigid geometries ever (or always) satisfy
 * the equality, or the inequality where @p func is #datum2_ne, of their
 * placed bodies, 0 if not, and -1 where they share no time or with an error
 * @details One body is placed alike where the poses are
 * (#eacomp_temporal_temporal), two bodies no rigid motion maps onto each
 * other never (#trgeo_bodies_motion), and two distinct congruent bodies
 * where their temporal equality states it (#tcomp_trgeometry_congruent)
 * @param[in] temp1,temp2 Temporal values
 * @param[in] func #datum2_eq or #datum2_ne
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
eacomp_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2,
  Datum (*func)(Datum, Datum, MeosType), bool ever)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_trgeometry_trgeometry(temp1, temp2))
    return -1;
  assert(func == &datum2_eq || func == &datum2_ne);
  bool ne = (func == &datum2_ne);
  DyadicCtx ctx;
  dyadic_ctx_init(&ctx, true);
  BodiesPair bp;
  int result = -1;
  switch (trgeometry_bodies_pair(temp1, temp2, &ctx, &bp))
  {
    case TRGEO_BODIES_SAME:
      result = eacomp_temporal_temporal(temp1, temp2, func, ever);
      break;
    case TRGEO_BODIES_APART:
      result = eacomp_temporal_temporal(temp1, temp2,
        ne ? &datum2_true : &datum2_false, ever);
      break;
    case TRGEO_BODIES_CONGRUENT:
    {
      int last_errno = meos_errno_reset();
      Temporal *res = tcomp_trgeometry_congruent(temp1, temp2, &bp, &ctx, ne);
      if (res)
      {
        result = ever ? ever_eq_tbool_bool(res, true) :
          always_eq_tbool_bool(res, true);
        pfree(res);
      }
      if (! meos_errno())
        meos_errno_restore(last_errno);
      break;
    }
    default: /* TRGEO_BODIES_DEGENERATE, the error raised */
      break;
  }
  dyadic_ctx_free(&ctx);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is ever equal to a temporal rigid geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Ever_eq_geo_trgeometry()
 */
int
ever_eq_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is ever equal to a rigid
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Ever_eq_trgeometry_geo()
 */
int
ever_eq_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is ever different from a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Ever_ne_geo_trgeometry()
 */
int
ever_ne_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is ever different from a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Ever_ne_trgeometry_geo()
 */
int
ever_ne_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is always equal to a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Always_eq_geo_trgeometry()
 */
int
always_eq_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is always equal to a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Always_eq_trgeometry_geo()
 */
int
always_eq_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_eq, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a geometry is always different from a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Always_ne_geo_trgeometry()
 */
int
always_ne_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if a temporal rigid geometry is always different from a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Always_ne_trgeometry_geo()
 */
int
always_ne_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return eacomp_trgeometry_geo(temp, gs, &datum2_ne, ALWAYS);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are ever equal
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Ever_eq_trgeometry_trgeometry()
 */
int
ever_eq_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_eq, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are ever different
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Ever_ne_trgeometry_trgeometry()
 */
int
ever_ne_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_ne, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are always equal
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Always_eq_trgeometry_trgeometry()
 */
int
always_eq_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_eq, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return true if two temporal rigid geometries are always different
 * @param[in] temp1,temp2 Temporal rigid geometries
 * @csqlfn #Always_ne_trgeometry_trgeometry()
 */
int
always_ne_trgeometry_trgeometry(const Temporal *temp1, const Temporal *temp2)
{
  return eacomp_trgeometry_trgeometry(temp1, temp2, &datum2_ne, ALWAYS);
}

/*****************************************************************************
 * Ever/always overlaps of a temporal rigid geometry and a spatiotemporal box
 *****************************************************************************/

/**
 * @brief Return 1 if a temporal rigid geometry ever (or always) lies in a
 * spatiotemporal box, 0 if not, and -1 on error, as #eaoverlaps_tgeo_stbox
 * answers it for a temporal geo
 * @details The value ever lies in the box when its restriction to the box by
 * #trgeometry_restrict_stbox is not empty, and always lies in it when its
 * restriction to the complement of the box is empty; a box with only the T
 * dimension restricts the value to its period
 * @param[in] temp Temporal rigid geometry
 * @param[in] box Spatiotemporal box
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
static int
eaoverlaps_trgeometry_stbox(const Temporal *temp, const STBox *box, bool ever)
{
  /* Ensure the validity of the arguments: a box with the X dimension shares
   * the SRID of the value, as #trgeometry_restrict_stbox reads it */
  VALIDATE_TRGEOMETRY(temp, -1); VALIDATE_NOT_NULL(box, -1);
  bool hasx = MEOS_FLAGS_GET_X(box->flags);
  if (hasx && ! ensure_valid_trgeometry_stbox(temp, box))
    return -1;

  bool atfunc = ever ? REST_AT : REST_MINUS;
  Temporal *res = hasx ? trgeometry_restrict_stbox(temp, box, true, atfunc) :
    temporal_restrict_tstzspan(temp, &box->period, atfunc);
  int result = ever ? (res != NULL) : (res == NULL);
  if (res)
    pfree(res);
  return result;
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry ever lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] temp Temporal rigid geometry
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Ever_overlaps_trgeometry_stbox()
 */
int
ever_overlaps_trgeometry_stbox(const Temporal *temp, const STBox *bbox)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry ever lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Ever_overlaps_stbox_trgeometry()
 */
int
ever_overlaps_stbox_trgeometry(const STBox *bbox, const Temporal *temp)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, EVER);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry always lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] temp Temporal rigid geometry
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Always_overlaps_trgeometry_stbox()
 */
int
always_overlaps_trgeometry_stbox(const Temporal *temp, const STBox *bbox)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, ALWAYS);
}

/**
 * @ingroup meos_rgeo_comp_ever
 * @brief Return 1 if a temporal rigid geometry always lies in a spatiotemporal
 * box, 0 if not, and -1 on error
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Temporal rigid geometry
 * @csqlfn #Always_overlaps_stbox_trgeometry()
 */
int
always_overlaps_stbox_trgeometry(const STBox *bbox, const Temporal *temp)
{
  return eaoverlaps_trgeometry_stbox(temp, bbox, ALWAYS);
}

/*****************************************************************************
 * Temporal comparisons
 *****************************************************************************/

/**
 * @brief Return the temporal comparison of a temporal rigid geometry and a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @param[in] func Comparison function
 */
static Temporal *
tcomp_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs,
  Datum (*func)(Datum, Datum, MeosType))
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_trgeometry_geo(temp, gs))
    return NULL;
  /* An empty geometry has no point, so it equals no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(func == &datum2_ne),
      T_TBOOL, temp);
  assert(func);

  /* The generic lifting infrastructure cannot be used here because the base
   * type of a temporal rigid geometry is a pose, not a geometry. Materialise
   * the posed reference polygon at every instant and compare it to the static
   * geometry, building a step-interpolated temporal boolean. */
  Datum gsdat = PointerGetDatum(gs);

  if (temp->subtype == TINSTANT)
  {
    const TInstant *inst = (const TInstant *) temp;
    Datum mat;
    if (! trgeometry_value_at_timestamptz_intl(temp, inst->t, false, &mat))
      return NULL;
    bool val = DatumGetBool(func(mat, gsdat, T_GEOMETRY));
    pfree(DatumGetPointer(mat));
    return (Temporal *) tinstant_make(BoolGetDatum(val), T_TBOOL, inst->t);
  }

  if (temp->subtype == TSEQUENCE)
  {
    const TSequence *seq = (const TSequence *) temp;
    interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
    TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
    for (int i = 0; i < seq->count; i++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, i);
      Datum mat;
      if (! trgeometry_value_at_timestamptz_intl(temp, inst->t, false, &mat))
      {
        pfree_array((void **) instants, i);
        return NULL;
      }
      bool val = DatumGetBool(func(mat, gsdat, T_GEOMETRY));
      pfree(DatumGetPointer(mat));
      instants[i] = tinstant_make(BoolGetDatum(val), T_TBOOL, inst->t);
    }
    if (interp == DISCRETE)
      return (Temporal *) tsequence_make_free(instants, seq->count,
        seq->period.lower_inc, seq->period.upper_inc, DISCRETE, NORMALIZE);
    if (interp == STEP)
      return (Temporal *) tsequence_make_free(instants, seq->count,
        seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
    /* Linear: wrap in a sequence set to match the generic result shape */
    TSequence *seq_bool = tsequence_make_free(instants, seq->count,
      seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
    TSequence **seqs = palloc(sizeof(TSequence *));
    seqs[0] = seq_bool;
    return (Temporal *) tsequenceset_make_free(seqs, 1, NORMALIZE);
  }

  /* TSEQUENCESET: each inner sequence becomes a step temporal boolean */
  const TSequenceSet *ss = (const TSequenceSet *) temp;
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
    for (int j = 0; j < seq->count; j++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, j);
      Datum mat;
      if (! trgeometry_value_at_timestamptz_intl(temp, inst->t, false, &mat))
      {
        pfree_array((void **) instants, j);
        pfree_array((void **) sequences, i);
        return NULL;
      }
      bool val = DatumGetBool(func(mat, gsdat, T_GEOMETRY));
      pfree(DatumGetPointer(mat));
      instants[j] = tinstant_make(BoolGetDatum(val), T_TBOOL, inst->t);
    }
    sequences[i] = tsequence_make_free(instants, seq->count,
      seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
  }
  return (Temporal *) tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @brief Return the temporal comparison of a geometry and a temporal rigid
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @param[in] func Comparison function
 */
static Temporal *
tcomp_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp,
  Datum (*func)(Datum, Datum, MeosType))
{
  /* datum2_eq / datum2_ne are commutative, so the geometry-first comparison
   * reuses the trgeometry-first materialise-and-compare path. */
  return tcomp_trgeometry_geo(temp, gs, func);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal equality of a geometry and a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Teq_geo_trgeometry()
 */
Temporal *
teq_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return tcomp_geo_trgeometry(gs, temp, &datum2_eq);
}

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal inequality of a geometry and a temporal rigid
 * geometry
 * @param[in] gs Geometry
 * @param[in] temp Temporal value
 * @csqlfn #Tne_geo_trgeometry()
 */
Temporal *
tne_geo_trgeometry(const GSERIALIZED *gs, const Temporal *temp)
{
  return tcomp_geo_trgeometry(gs, temp, &datum2_ne);
}

/*****************************************************************************/

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal equality of a temporal rigid geometry and a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Teq_trgeometry_geo()
 */
Temporal *
teq_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tcomp_trgeometry_geo(temp, gs, &datum2_eq);
}

/**
 * @ingroup meos_rgeo_comp_temp
 * @brief Return the temporal inequality of a temporal rigid geometry and a
 * geometry
 * @param[in] temp Temporal value
 * @param[in] gs Geometry
 * @csqlfn #Tne_trgeometry_geo()
 */
Temporal *
tne_trgeometry_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tcomp_trgeometry_geo(temp, gs, &datum2_ne);
}

/*****************************************************************************/
