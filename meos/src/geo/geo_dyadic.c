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
 * @brief The exact arithmetic of the geometry engine: the representations,
 * the tiers, the expression ladder, the searches and the exact signs
 * @details The algorithms of geo_funcs.c read it through geo_dyadic.h. Every
 * value it holds is a dyadic rational, a double, a pair or an expansion of
 * doubles, or a #DyadicWide
 */

#include <limits.h>
#include <math.h>
#include "postgres.h"
#include <utils/float.h>
#include <pgtypes.h>
#include <port/pg_bitutils.h>
#include "liblwgeom.h"
#include "liblwgeom_internal.h"
#include "meos.h"
#include "meos_internal_geo.h"
#include "meos_tls.h"
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"
#include "geo/meos_transform.h"
#include "temporal/type_util.h"
#include "geo/geo_dyadic.h"

static int cross_product_sign_wide(double ax, double ay, double bx,
  double by, double cx, double cy, double dx, double dy);

/*****************************************************************************
 * The sign of a cross product where the filter cannot tell
 *****************************************************************************/

/**
 * @brief Add the cross product of the vectors B - A and D - C, exactly, into
 * an expansion held in one of two buffers, and return its length
 * @details Each difference is its rounded value plus the error of the
 * rounding, and each product of two terms is its rounded value plus its
 * error, so the sixteen terms add up to the cross product exactly; a term
 * with a zero factor adds nothing and is skipped. The last component carries
 * the sign of the whole
 * @param[in] buf1,buf2 Room for 32 components each
 * @param[out] result The buffer holding the expansion
 * @return Number of components, 0 exactly where the vectors are parallel
 */
int
cross_product_expansion(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy, double *buf1, double *buf2,
  const double **result)
{
  double d[4], t[4];
  two_diff(bx, ax, &d[0], &t[0]);
  two_diff(dy, cy, &d[1], &t[1]);
  two_diff(by, ay, &d[2], &t[2]);
  two_diff(dx, cx, &d[3], &t[3]);
  /* (d0 + t0) (d1 + t1) - (d2 + t2) (d3 + t3), term by term */
  const double lf[2] = {d[0], t[0]}, lg[2] = {d[1], t[1]};
  const double rf[2] = {d[2], t[2]}, rg[2] = {d[3], t[3]};
  double *e = buf1, *h = buf2, *swap;
  int elen = 0;
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++)
    {
      double x, y;
      if (lf[i] != 0.0 && lg[j] != 0.0)
      {
        two_product(lf[i], lg[j], &x, &y);
        elen = grow_expansion(elen, e, x, h);
        swap = e; e = h; h = swap;
        elen = grow_expansion(elen, e, y, h);
        swap = e; e = h; h = swap;
      }
      if (rf[i] != 0.0 && rg[j] != 0.0)
      {
        two_product(rf[i], rg[j], &x, &y);
        elen = grow_expansion(elen, e, - x, h);
        swap = e; e = h; h = swap;
        elen = grow_expansion(elen, e, - y, h);
        swap = e; e = h; h = swap;
      }
    }
  *result = e;
  return elen;
}

/**
 * @brief Return the sign of the cross product of the vectors B - A and D - C,
 * decided exactly
 * @details Each difference is its rounded value plus the error of the
 * rounding. Where the four differences are exact, which the calls the filter
 * of #cross_product_sign cannot sign mostly are, the cross product is a
 * difference of two products of doubles: rounding is monotone, so two rounded
 * products that differ order as the exact ones do, and two that are equal
 * leave the sign to the difference of their rounding errors, which are exact.
 * Otherwise each product of two terms is its rounded value plus its error,
 * and the sixteen terms are added into an expansion whose last component
 * carries the sign; a term with a zero factor adds nothing and is skipped.
 * #cross_product_sign calls it where its filter cannot tell, which keeps this
 * out of every call the filter decides, and a product overflowing the
 * doubles is one it cannot tell. The sign does not change when every
 * coordinate is multiplied by one power of two, which is exact, so
 * coordinates beyond 2^510 are first brought below it, where no product of
 * two differences overflows. Where that scaling would round a coordinate
 * below the normal range, or a product of the differences could underflow,
 * the sign is read on #DyadicWide (#cross_product_sign_wide), exact for any
 * finite coordinates.
 * @return 1 or -1 for the two turns, 0 exactly where the vectors are parallel
 */
int
cross_product_sign_exact(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy)
{
  double v[8] = {ax, ay, bx, by, cx, cy, dx, dy};
  double big = 0.0;
  for (int i = 0; i < 8; i++)
    big = Max(big, fabs(v[i]));
  if (big > 0x1p510)
  {
    int k = ilogb(big) - 509;
    for (int i = 0; i < 8; i++)
    {
      double s = ldexp(v[i], -k);
      if (ldexp(s, k) != v[i])
        return cross_product_sign_wide(ax, ay, bx, by, cx, cy, dx, dy);
      v[i] = s;
    }
  }
  double d[4], t[4];
  two_diff(v[2], v[0], &d[0], &t[0]);
  two_diff(v[7], v[5], &d[1], &t[1]);
  two_diff(v[3], v[1], &d[2], &t[2]);
  two_diff(v[6], v[4], &d[3], &t[3]);
  /* A product of two terms is exact where the sum of the exponents of their
   * lowest bits reaches that of the least subnormal */
  int low[4];
  for (int i = 0; i < 4; i++)
  {
    low[i] = INT_MAX;
    if (d[i] != 0.0)
      low[i] = double_lowest_set_bit(d[i]);
    if (t[i] != 0.0)
      low[i] = Min(low[i], double_lowest_set_bit(t[i]));
  }
  if ((low[0] != INT_MAX && low[1] != INT_MAX && low[0] + low[1] < -1074) ||
      (low[2] != INT_MAX && low[3] != INT_MAX && low[2] + low[3] < -1074))
    return cross_product_sign_wide(ax, ay, bx, by, cx, cy, dx, dy);
  ax = v[0]; ay = v[1]; bx = v[2]; by = v[3];
  cx = v[4]; cy = v[5]; dx = v[6]; dy = v[7];
  if (t[0] == 0.0 && t[1] == 0.0 && t[2] == 0.0 && t[3] == 0.0)
  {
    double l = d[0] * d[1], r = d[2] * d[3];
    if (l != r)
      return (l > r) ? 1 : -1;
    double err = fma(d[0], d[1], - l) - fma(d[2], d[3], - r);
    return (err > 0.0) ? 1 : ((err < 0.0) ? -1 : 0);
  }
  double buf1[32], buf2[32];
  const double *e;
  int elen = cross_product_expansion(ax, ay, bx, by, cx, cy, dx, dy, buf1,
    buf2, &e);
  /* Every term with a zero factor: the cross product is zero */
  if (elen == 0)
    return 0;
  double top = e[elen - 1];
  return (top > 0.0) ? 1 : ((top < 0.0) ? -1 : 0);
}

/**
 * @brief Return the sign of the cross product of the vectors B - A and D - C
 * where each x difference carries an exact offset
 * @details The sign of `(bx - ax + oab) * (dy - cy) - (by - ay) *
 * (dx - cx + ocd)`. A cell of a grid read across the antimeridian holds
 * vertices whose longitude is shifted by a multiple of 360 degrees, and that
 * shift is not exact in doubles: 21.599649137590685 + 360 rounds, and two
 * cells then no longer state a vertex they share with the same number. Each
 * shifted difference is an exact sum of doubles instead, read through
 * #polynomial_sign_exact, whose filter in doubles decides first. Without an
 * offset the sign is #cross_product_sign's
 * @param[in] ax,ay,bx,by,cx,cy,dx,dy Coordinates
 * @param[in] oab,ocd Offsets of `bx - ax` and of `dx - cx`, exact doubles such
 * as a multiple of 360
 * @return 1 or -1 for the two turns, 0 exactly where the vectors are parallel
 * @note Exact where no product of the components of the sums overflows or
 * underflows, as #polynomial_sign_exact states it
 */
int
cross_product_sign_offset(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy, double oab, double ocd)
{
  if (oab == 0.0 && ocd == 0.0)
    return cross_product_sign(ax, ay, bx, by, cx, cy, dx, dy);
  ExactSum sums[4];
  const double t0[3] = {bx, - ax, oab}, t1[2] = {dy, - cy};
  const double t2[2] = {by, - ay}, t3[3] = {dx, - cx, ocd};
  exact_sum_set(&sums[0], t0, 3);
  exact_sum_set(&sums[1], t1, 2);
  exact_sum_set(&sums[2], t2, 2);
  exact_sum_set(&sums[3], t3, 3);
  PolyTerm terms[2] = {
    {.coef = 1.0, .deg = 2, .sum = {0, 1}},
    {.coef = -1.0, .deg = 2, .sum = {2, 3}}};
  return polynomial_sign_exact(sums, terms, 2);
}

/*****************************************************************************
 * The circle of an arc, decided exactly on its input points
 *****************************************************************************/

/**
 * @brief Return the sign of a bounded value where its bound decides it, 0 for
 * an exact zero, and 2 where the bound cannot tell
 */
static pg_attribute_always_inline int
ddb_sign_known(DDBound x)
{
  if (ddb_is_zero(x))
    return 0;
  int sign = ddb_sign(x);
  return (sign != 0) ? sign : 2;
}

/**
 * @brief Multiply an expansion by a double exactly, and return the length of
 * the product
 * @details Each component times the double is its rounded value plus its
 * error (#two_product), and the terms are carried through in increasing order
 * of magnitude, so the product is again an expansion, its zero components
 * dropped and its last component carrying its sign
 * @param[out] h Room for 2 * elen components
 */
static int
scale_expansion(int elen, const double *e, double b, double *h)
{
  int hlen = 0;
  double q, hh;
  two_product(e[0], b, &q, &hh);
  if (hh != 0.0)
    h[hlen++] = hh;
  for (int i = 1; i < elen; i++)
  {
    double p1, p0, sum;
    two_product(e[i], b, &p1, &p0);
    two_sum(q, p0, &sum, &hh);
    if (hh != 0.0)
      h[hlen++] = hh;
    two_sum(p1, sum, &q, &hh);
    if (hh != 0.0)
      h[hlen++] = hh;
  }
  if (q != 0.0 || hlen == 0)
    h[hlen++] = q;
  return hlen;
}

/**
 * @brief Add two expansions exactly, and return the length of the sum
 * @details Each component of the second is added into the first
 * (#grow_expansion); the sum is left in @p h, which may be @p e itself
 * @param[out] h Room for elen + flen components
 * @param tmp Scratch of the same room
 */
static int
expansion_sum(int elen, const double *e, int flen, const double *f,
  double *h, double *tmp)
{
  double *cur = h, *nxt = tmp;
  if (cur != e)
    memcpy(cur, e, (size_t) elen * sizeof(double));
  int len = elen;
  for (int i = 0; i < flen; i++)
  {
    len = grow_expansion(len, cur, f[i], nxt);
    double *swap = cur; cur = nxt; nxt = swap;
  }
  if (cur != h)
    memcpy(h, cur, (size_t) len * sizeof(double));
  return len;
}

/**
 * @brief Multiply two expansions exactly, and return the length of the
 * product
 * @param[out] h Room for 2 * elen * flen components
 * @param tmp,part Scratch of that room and of 2 * elen components
 */
static int
expansion_product(int elen, const double *e, int flen, const double *f,
  double *h, double *tmp, double *part)
{
  int hlen = 0;
  for (int j = 0; j < flen; j++)
  {
    int plen = scale_expansion(elen, e, f[j], part);
    if (hlen == 0)
    {
      memcpy(h, part, (size_t) plen * sizeof(double));
      hlen = plen;
    }
    else
      hlen = expansion_sum(hlen, h, plen, part, h, tmp);
  }
  return hlen;
}

/*****************************************************************************
 * The sign of a polynomial in exact sums of doubles
 *****************************************************************************/

/**
 * @brief Compress an expansion into one of the same value with fewer
 * components, and return its length
 * @details The components are summed from the largest down and then from the
 * smallest up, each rounding error kept (Shewchuk's Compress), so the result
 * is again an expansion whose last component carries the sign of the whole
 * @param[out] h Room for elen components, distinct from @p e
 */
static int
compress_expansion(int elen, const double *e, double *h)
{
  int bottom = elen - 1;
  double q = e[bottom];
  for (int i = elen - 2; i >= 0; i--)
  {
    double qnew, err;
    two_sum(q, e[i], &qnew, &err);
    if (err != 0.0)
    {
      h[bottom--] = qnew;
      q = err;
    }
    else
      q = qnew;
  }
  h[bottom] = q;
  int top = 0;
  for (int i = bottom + 1; i < elen; i++)
  {
    double qnew, err;
    two_sum(h[i], q, &qnew, &err);
    if (err != 0.0)
      h[top++] = err;
    q = qnew;
  }
  h[top++] = q;
  return top;
}

/**
 * @brief Set an exact sum to the sum of doubles
 * @details The sum is held exactly as an expansion (#grow_expansion), with the
 * double nearest to it and a bound on the error of that double, which the
 * filter of #polynomial_sign_exact reads
 * @param[out] sum Exact sum
 * @param[in] terms Doubles to add, a subtraction given as a negated term
 * @param[in] nterms Number of terms, at most EXACT_SUM_MAXTERMS
 */
void
exact_sum_set(ExactSum *sum, const double *terms, int nterms)
{
  assert(nterms > 0 && nterms <= EXACT_SUM_MAXTERMS);
  int len = 0;
  if (nterms == 2)
  {
    /* The second step of #grow_expansion on the first term, with no copy:
     * the error of the sum where it is not zero, then the sum */
    double q = terms[1], e0 = terms[0];
    double s = q + e0, bv = s - q, av = s - bv;
    double err = (q - av) + (e0 - bv);
    if (err != 0.0)
      sum->e[len++] = err;
    if (s != 0.0 || len == 0)
      sum->e[len++] = s;
  }
  else
  {
    double buf[EXACT_SUM_MAXTERMS + 1];
    for (int i = 0; i < nterms; i++)
    {
      len = grow_expansion(len, sum->e, terms[i], buf);
      memcpy(sum->e, buf, (size_t) len * sizeof(double));
    }
  }
  sum->n = len;
  double approx = 0.0, mag = 0.0;
  for (int i = 0; i < len; i++)
  {
    approx += sum->e[i];
    mag += fabs(sum->e[i]);
  }
  sum->approx = approx;
  sum->err = len * DBL_EPSILON * mag;
  return;
}

/**
 * @brief Return the sign of a polynomial in exact sums where its evaluation
 * in pairs of doubles carries it, and 2 where it cannot tell
 * @details The second filter of #polynomial_sign_exact. Each exact sum is read
 * as a pair, its largest component and the rounded sum of the others, within
 * 2 u of those others, u being DBL_EPSILON / 2. Each term is a pair, its
 * coefficient times its sums: the product of two pairs is the exact product of
 * their larger parts (#two_product) plus the rounded cross terms, within
 * 8.1 u^2 of the product of the larger parts, besides the errors the factors
 * carry, which the bound carries through the product. The terms are added
 * into a pair (#two_sum), each rounding of the smaller part adding u of it.
 * Where the pair stands clear of twice the bound, every bound inflated for its
 * own rounding, its sign is the polynomial's. A product of the larger parts
 * outside 2^-900 to 2^900, which could lose its error to underflow, declines,
 * and so does one of two factors that are not zero rounding to zero, which is
 * an underflow and not a zero. Mirrors #incircle_sign_filter
 * @param[in] sums Exact sums the terms refer to
 * @param[in] terms,nterms Terms of the polynomial and their number
 */
int
polynomial_sign_pairs(const ExactSum *sums, const PolyTerm *terms,
  int nterms)
{
  const double u = DBL_EPSILON / 2.0, inflate = 1.0 + 16.0 * DBL_EPSILON;
  double H = 0.0, L = 0.0, E = 0.0;
  for (int i = 0; i < nterms; i++)
  {
    /* The term, starting from its coefficient, which is exact */
    double h = terms[i].coef, l = 0.0, e = 0.0;
    for (int k = 0; k < terms[i].deg; k++)
    {
      const ExactSum *s = &sums[terms[i].sum[k]];
      /* The sum as a pair */
      double rest = 0.0, restmag = 0.0;
      for (int j = 0; j < s->n - 1; j++)
      {
        rest += s->e[j];
        restmag += fabs(s->e[j]);
      }
      double sh, sl;
      two_sum(s->e[s->n - 1], rest, &sh, &sl);
      double se = 2.0 * u * restmag * inflate;
      /* The product of the two pairs */
      double p, pe;
      two_product(h, sh, &p, &pe);
      double ap = fabs(p);
      if (! isfinite(p) || (ap != 0.0 && (ap < 0x1p-900 || ap > 0x1p900)) ||
          (ap == 0.0 && h != 0.0 && sh != 0.0))
        return 2;
      double c = (pe + h * sl) + l * sh;
      double ne = (e * (fabs(sh) + fabs(sl)) + (fabs(h) + fabs(l)) * se +
        e * se + 8.1 * u * u * fabs(h) * fabs(sh)) * inflate;
      two_sum(p, c, &h, &l);
      e = ne;
    }
    /* The term added to the total */
    double x;
    two_sum(H, h, &H, &x);
    double l1 = L + x;
    L = l1 + l;
    E = (E + e + u * (fabs(l1) + fabs(L))) * inflate;
  }
  double v = H + L;
  double bound = 2.0 * (E + 8.0 * DBL_MIN * nterms * POLY_TERM_MAXDEG) *
    inflate;
  if (! isfinite(v) || ! isfinite(bound))
    return 2;
  if (v > bound)
    return 1;
  if (v < - bound)
    return -1;
  return 2;
}

/**
 * @brief Return the exponent of a power of two, the multiplier of a product
 */
static inline int
double_pow2_exponent(double f)
{
  uint64_t bits;
  memcpy(&bits, &f, sizeof(bits));
  return (int) ((bits >> 52) & 0x7FF) - 1023;
}

/**
 * @brief Return true if #square_products_expansion holds every product
 * exactly, as its rounded value and the error of that rounding, each times its
 * multiplier, and adds them without overflow
 * @details The error is a double exactly where the lowest bit the product
 * times its multiplier can carry, the sum of the lowest bits of its factors
 * and of the exponent of the multiplier, is not below 2^-1074, the lowest bit
 * of a double, and a product below 2^1016 leaves the sum of fifteen of them
 * finite; a sum of doubles is otherwise exact (#two_sum)
 */
static bool
square_products_exact(const double *left, const double *right,
  const double *factor, int n)
{
  for (int j = 0; j < n; j++)
  {
    if (left[j] == 0.0 || right[j] == 0.0)
      continue;
    int ef = double_pow2_exponent(factor[j]);
    if (double_lowest_set_bit(left[j]) + double_lowest_set_bit(right[j]) +
        ef < -1074)
      return false;
    /* A double is below 2^53 times its unit in the last place */
    int la = double_lowest_bit(left[j]), lb = double_lowest_bit(right[j]);
    if (la + lb + ef + 106 > 1016)
      return false;
  }
  return true;
}

/**
 * @brief Set the product of two 64-bit integers as two 64-bit halves, from
 * the four products of their 32-bit halves, each held in 64 bits
 */
static inline void
wide_mul64(uint64 a, uint64 b, uint64 *hi, uint64 *lo)
{
  uint64 a0 = a & 0xFFFFFFFFULL, a1 = a >> 32;
  uint64 b0 = b & 0xFFFFFFFFULL, b1 = b >> 32;
  uint64 p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
  uint64 mid = (p00 >> 32) + (p01 & 0xFFFFFFFFULL) + (p10 & 0xFFFFFFFFULL);
  *lo = (p00 & 0xFFFFFFFFULL) | (mid << 32);
  *hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
  return;
}

/**
 * @brief Set in @p out, of @p nx + @p ny limbs, the product of two
 * magnitudes of @p nx and @p ny limbs, the lowest first
 */
static void
wide_limbs_mul(const uint64 *x, int nx, const uint64 *y, int ny,
  uint64 *out)
{
  memset(out, 0, (size_t) (nx + ny) * sizeof(uint64));
  for (int i = 0; i < nx; i++)
  {
    uint64 carry = 0;
    for (int j = 0; j < ny; j++)
    {
      uint64 hi, lo;
      wide_mul64(x[i], y[j], &hi, &lo);
      uint64 s = out[i + j] + lo;
      hi += (s < lo);
      uint64 s2 = s + carry;
      hi += (s2 < s);
      out[i + j] = s2;
      carry = hi;
    }
    /* No earlier row reaches past limb i + ny - 1 */
    out[i + ny] = carry;
  }
  return;
}

/*****************************************************************************
 * The wide number
 *****************************************************************************/

/**
 * @brief Set an empty #DyadicWideArena
 */
void
dyadic_wide_arena_init(DyadicWideArena *ar)
{
  ar->used = 0;
  ar->cap = DYADIC_WIDE_ARENA_WORDS;
  ar->blocks = NULL;
  ar->caps = NULL;
  ar->nblocks = ar->nkept = ar->capblocks = 0;
  return;
}

/**
 * @brief Free the blocks of a #DyadicWideArena, which is then empty
 */
void
dyadic_wide_arena_free(DyadicWideArena *ar)
{
  for (int i = 0; i < ar->nkept; i++)
    pfree(ar->blocks[i]);
  if (ar->blocks)
  {
    pfree(ar->blocks);
    pfree(ar->caps);
  }
  dyadic_wide_arena_init(ar);
  return;
}

/**
 * @brief Return the point a #DyadicWideArena has reached, which
 * #dyadic_wide_arena_release returns it to
 */
DyadicWideMark
dyadic_wide_arena_mark(const DyadicWideArena *ar)
{
  DyadicWideMark m;
  m.nblocks = ar->nblocks;
  m.used = ar->used;
  return m;
}

/**
 * @brief Return a #DyadicWideArena to a point it reached, every value taken
 * after it being released; the blocks are kept for the values taken next
 */
void
dyadic_wide_arena_release(DyadicWideArena *ar, DyadicWideMark m)
{
  ar->nblocks = m.nblocks;
  ar->cap = m.nblocks ? ar->caps[m.nblocks - 1] : DYADIC_WIDE_ARENA_WORDS;
  ar->used = m.used;
  return;
}

/* Make the current block of an arena a block of at least @p words free:
 * the next block held where it is large enough, and otherwise a new one of
 * twice the words of the current block, the held ones past it freed */
pg_noinline void
dyadic_wide_arena_grow(DyadicWideArena *ar, size_t words)
{
  if (ar->nblocks == ar->nkept || ar->caps[ar->nblocks] < words)
  {
    for (int i = ar->nblocks; i < ar->nkept; i++)
      pfree(ar->blocks[i]);
    ar->nkept = ar->nblocks;
    if (ar->nkept == ar->capblocks)
    {
      ar->capblocks = ar->capblocks ? 2 * ar->capblocks : 8;
      ar->blocks = ar->blocks ?
        repalloc(ar->blocks, sizeof(uint64 *) * ar->capblocks) :
        palloc(sizeof(uint64 *) * ar->capblocks);
      ar->caps = ar->caps ?
        repalloc(ar->caps, sizeof(size_t) * ar->capblocks) :
        palloc(sizeof(size_t) * ar->capblocks);
    }
    size_t cap = Max(2 * ar->cap, 2 * words);
    ar->blocks[ar->nkept] = palloc(sizeof(uint64) * cap);
    ar->caps[ar->nkept] = cap;
    ar->nkept++;
  }
  ar->cap = ar->caps[ar->nblocks];
  ar->nblocks++;
  ar->used = 0;
  return;
}

/* Drop the zero limbs at both ends of a value, those at the bottom raising
 * its exponent */
static void
dyadic_wide_normalize(DyadicWide *a)
{
  while (a->len > 0 && a->limb[a->len - 1] == 0)
    a->len--;
  if (a->len == 0)
  {
    a->sign = 0;
    a->exp = 0;
    return;
  }
  int z = 0;
  while (a->limb[z] == 0)
    z++;
  if (z > 0)
  {
    memmove(a->limb, a->limb + z, (size_t) (a->len - z) * sizeof(uint64));
    a->len -= z;
    a->exp += 64 * z;
  }
  return;
}

/**
 * @brief Return a finite double, exactly: its integer mantissa times the
 * weight of its lowest bit
 */
DyadicWide *
dyadic_wide_of_double(DyadicWideArena *ar, double x)
{
  DyadicWide *r = dyadic_wide_alloc(ar, 1);
  if (x == 0.0)
    return r;
  uint64 bits;
  memcpy(&bits, &x, sizeof(bits));
  int e = (int) ((bits >> 52) & 0x7FF);
  uint64 m = bits & 0xFFFFFFFFFFFFFULL;
  if (e)
  {
    m |= 1ULL << 52;
    r->exp = e - 1075;
  }
  else
    r->exp = -1074;
  r->sign = (bits >> 63) ? -1 : 1;
  r->limb[0] = m;
  r->len = 1;
  return r;
}

/**
 * @brief Return a copy of a value, @p sign times it
 */
DyadicWide *
dyadic_wide_signed(DyadicWideArena *ar, const DyadicWide *a, int sign)
{
  DyadicWide *r = dyadic_wide_alloc(ar, a->len);
  memcpy(r->limb, a->limb, sizeof(uint64) * (size_t) a->len);
  r->len = a->len;
  r->exp = a->exp;
  r->sign = a->sign * sign;
  return r;
}

/* Limb @p i of the magnitude of a value moved up by @p ls limbs and @p bs
 * bits, bs below 64 */
static inline uint64
dyadic_wide_read(const DyadicWide *a, int ls, int bs, int i)
{
  int j = i - ls;
  uint64 v = 0;
  if ((unsigned) j < (unsigned) a->len)
    v = a->limb[j] << bs;
  if (bs && (unsigned) (j - 1) < (unsigned) a->len)
    v |= a->limb[j - 1] >> (64 - bs);
  return v;
}

/* Limb @p i of the magnitude of a value read at the weight 2^e of its
 * lowest bit, e not above its exponent */
static inline uint64
dyadic_wide_limb_at(const DyadicWide *a, int e, int i)
{
  int s = a->exp - e;
  return dyadic_wide_read(a, s >> 6, s & 63, i);
}

/* -1, 0 or 1 as the magnitude of @p a is below, equal to or above that of
 * @p b: their highest bits, then their limbs read at the lower of their
 * lowest bits */
static int
dyadic_wide_cmp_mag(const DyadicWide *a, const DyadicWide *b)
{
  if (a->sign == 0 || b->sign == 0)
    return (a->sign != 0) - (b->sign != 0);
  int ta = dyadic_wide_top(a), tb = dyadic_wide_top(b);
  if (ta != tb)
    return (ta > tb) ? 1 : -1;
  int e = Min(a->exp, b->exp);
  for (int i = (ta - e + 63) / 64; i >= 0; i--)
  {
    uint64 x = dyadic_wide_limb_at(a, e, i), y = dyadic_wide_limb_at(b, e, i);
    if (x != y)
      return (x > y) ? 1 : -1;
  }
  return 0;
}

/**
 * @brief Return -1, 0 or 1 as @p a is below, equal to or above @p b
 */
int
dyadic_wide_cmp(const DyadicWide *a, const DyadicWide *b)
{
  if (a->sign != b->sign)
    return (a->sign > b->sign) ? 1 : -1;
  if (a->sign == 0)
    return 0;
  return a->sign * dyadic_wide_cmp_mag(a, b);
}

/**
 * @brief Return `sa a + sb b`, @p sa and @p sb each -1 or 1, exactly
 * @details The magnitudes are read at the lower of their lowest bits as they
 * are added, or the second subtracted from the first, a borrow out of the
 * highest limb telling that the second is the larger, the difference then
 * negated
 */
DyadicWide *
dyadic_wide_add_signed(DyadicWideArena *ar, const DyadicWide *a, int sa,
  const DyadicWide *b, int sb)
{
  int xa = a->sign * sa, xb = b->sign * sb;
  if (xa == 0)
    return dyadic_wide_signed(ar, b, sb);
  if (xb == 0)
    return dyadic_wide_signed(ar, a, sa);
  int e = Min(a->exp, b->exp);
  int n = (Max(dyadic_wide_top(a), dyadic_wide_top(b)) - e + 63) / 64;
  DyadicWide *r = dyadic_wide_alloc(ar, n + 1);
  int da = a->exp - e, db = b->exp - e;
  int la = da >> 6, ba = da & 63, lb = db >> 6, bb = db & 63;
  r->exp = e;
  if (xa == xb)
  {
    uint64 carry = 0;
    for (int i = 0; i < n; i++)
    {
      uint64 x = dyadic_wide_read(a, la, ba, i),
        y = dyadic_wide_read(b, lb, bb, i);
      uint64 s = x + y;
      uint64 c1 = s < x;
      r->limb[i] = s + carry;
      carry = c1 + (r->limb[i] < s);
    }
    r->limb[n] = carry;
    r->len = n + 1;
    r->sign = xa;
  }
  else
  {
    uint64 borrow = 0;
    for (int i = 0; i < n; i++)
    {
      uint64 x = dyadic_wide_read(a, la, ba, i),
        y = dyadic_wide_read(b, lb, bb, i);
      uint64 d = x - y;
      uint64 b1 = x < y;
      r->limb[i] = d - borrow;
      borrow = b1 + (d < borrow);
    }
    r->len = n;
    r->sign = xa;
    if (borrow)
    {
      /* The difference was taken modulo 2^(64 n): its negation is the
       * magnitude, of the sign of the second */
      uint64 c = 1;
      for (int i = 0; i < n; i++)
      {
        r->limb[i] = ~r->limb[i] + c;
        c = c && r->limb[i] == 0;
      }
      r->sign = xb;
    }
  }
  dyadic_wide_normalize(r);
  return r;
}

/* The product of a value that is not 0 and one limb @p m that is not 0,
 * times @p sign and the weight 2^e: one product of 64 bits a limb */
static DyadicWide *
dyadic_wide_mul_limb(DyadicWideArena *ar, const DyadicWide *a, uint64 m,
  int sign, int e)
{
  DyadicWide *r = dyadic_wide_alloc(ar, a->len + 1);
  r->sign = a->sign * sign;
  r->exp = a->exp + e;
  if (a->len == 1)
  {
    /* One product of 128 bits, either half possibly 0 */
    uint64 hi, lo;
    wide_mul64(a->limb[0], m, &hi, &lo);
    if (lo == 0)
    {
      r->limb[0] = hi;
      r->len = 1;
      r->exp += 64;
    }
    else
    {
      r->limb[0] = lo;
      r->limb[1] = hi;
      r->len = hi ? 2 : 1;
    }
    return r;
  }
  uint64 carry = 0;
  for (int i = 0; i < a->len; i++)
  {
    uint64 hi, lo;
    wide_mul64(a->limb[i], m, &hi, &lo);
    lo += carry;
    carry = hi + (lo < carry);
    r->limb[i] = lo;
  }
  r->limb[a->len] = carry;
  r->len = a->len + 1;
  dyadic_wide_normalize(r);
  return r;
}

/**
 * @brief Return the product of two values, exactly, a factor of one limb
 * read as one
 */
DyadicWide *
dyadic_wide_mul(DyadicWideArena *ar, const DyadicWide *a, const DyadicWide *b)
{
  if (a->sign == 0 || b->sign == 0)
    return dyadic_wide_alloc(ar, 1);
  if (b->len == 1)
    return dyadic_wide_mul_limb(ar, a, b->limb[0], b->sign, b->exp);
  if (a->len == 1)
    return dyadic_wide_mul_limb(ar, b, a->limb[0], a->sign, a->exp);
  DyadicWide *r = dyadic_wide_alloc(ar, a->len + b->len);
  wide_limbs_mul(a->limb, a->len, b->limb, b->len, r->limb);
  r->len = a->len + b->len;
  r->sign = a->sign * b->sign;
  r->exp = a->exp + b->exp;
  dyadic_wide_normalize(r);
  return r;
}

/* The sign of `a b - c d`, exactly: the signs of the products, then their
 * magnitudes */
int
dyadic_wide_product_cmp(DyadicWideArena *ar, const DyadicWide *a,
  const DyadicWide *b, const DyadicWide *c, const DyadicWide *d)
{
  int s1 = a->sign * b->sign, s2 = c->sign * d->sign;
  if (s1 != s2)
    return (s1 > s2) ? 1 : -1;
  if (s1 == 0)
    return 0;
  DyadicWideMark m = dyadic_wide_arena_mark(ar);
  int result = s1 * dyadic_wide_cmp_mag(dyadic_wide_mul(ar, a, b),
    dyadic_wide_mul(ar, c, d));
  dyadic_wide_arena_release(ar, m);
  return result;
}

/**
 * @brief Return the quotient of the 128-bit number `hi 2^64 + lo` by @p d,
 * `hi < d`, and set its remainder, from 32-bit digits (Hacker's Delight,
 * divlu), so that no division wider than 64 bits is taken
 */
static uint64
wide_div128(uint64 hi, uint64 lo, uint64 d, uint64 *rem)
{
  const uint64 b = UINT64CONST(1) << 32;
  int s = 63 - pg_leftmost_one_pos64(d);
  d <<= s;
  uint64 un32 = s ? (hi << s) | (lo >> (64 - s)) : hi;
  uint64 un10 = lo << s;
  uint64 vn1 = d >> 32, vn0 = d & 0xFFFFFFFFULL;
  uint64 un1 = un10 >> 32, un0 = un10 & 0xFFFFFFFFULL;
  uint64 q1 = un32 / vn1, rhat = un32 - q1 * vn1;
  while (q1 >= b || q1 * vn0 > b * rhat + un1)
  {
    q1--;
    rhat += vn1;
    if (rhat >= b)
      break;
  }
  uint64 un21 = un32 * b + un1 - q1 * d;
  uint64 q0 = un21 / vn1;
  rhat = un21 - q0 * vn1;
  while (q0 >= b || q0 * vn0 > b * rhat + un0)
  {
    q0--;
    rhat += vn1;
    if (rhat >= b)
      break;
  }
  *rem = (un21 * b + un0 - q0 * d) >> s;
  return q1 * b + q0;
}

/* The number of limbs of a magnitude of at most @p n limbs, its highest not
 * 0 */
static inline int
wide_limbs_len(const uint64 *a, int n)
{
  while (n > 0 && a[n - 1] == 0)
    n--;
  return n;
}

/* -1, 0 or 1 as a magnitude of @p na limbs is below, equal to or above one
 * of @p nb, the highest limb of each not 0 */
static int
wide_limbs_cmp(const uint64 *a, int na, const uint64 *b, int nb)
{
  if (na != nb)
    return (na > nb) ? 1 : -1;
  for (int i = na - 1; i >= 0; i--)
    if (a[i] != b[i])
      return (a[i] > b[i]) ? 1 : -1;
  return 0;
}

/**
 * @brief Set the quotient and the remainder of two magnitudes, exactly, by
 * words: Knuth's algorithm D on 64-bit limbs, each digit of the quotient
 * estimated from the two highest limbs of the remainder (#wide_div128) and
 * corrected, every product formed by #wide_mul64
 * @param[in] u,nu Dividend, of @p nu limbs, the lowest first
 * @param[in] v,nv Divisor, of @p nv limbs, not 0
 * @param[out] q Quotient, room for `nu - nv + 1` limbs, and at least one
 * @param[out] r Remainder, room for @p nv limbs
 * @param[out] nr Number of limbs of the remainder, its highest not 0
 * @return Number of limbs of the quotient, its highest not 0
 */
int
wide_limbs_divmod(const uint64 *u, int nu, const uint64 *v, int nv,
  uint64 *q, uint64 *r, int *nr)
{
  nu = wide_limbs_len(u, nu);
  nv = wide_limbs_len(v, nv);
  assert(nv > 0);
  if (wide_limbs_cmp(u, nu, v, nv) < 0)
  {
    memcpy(r, u, sizeof(uint64) * (size_t) nu);
    *nr = nu;
    return 0;
  }
  if (nv == 1)
  {
    uint64 rem = 0;
    for (int i = nu - 1; i >= 0; i--)
      q[i] = wide_div128(rem, u[i], v[0], &rem);
    r[0] = rem;
    *nr = rem ? 1 : 0;
    return wide_limbs_len(q, nu);
  }
  /* The divisor shifted until its highest bit is set, and the dividend by
   * as many bits, in one more limb */
  uint64 sbuf[WIDE_LIMBS_STACK];
  size_t need = (size_t) (nu + 1 + nv);
  uint64 *un = (need <= WIDE_LIMBS_STACK) ? sbuf :
    palloc(sizeof(uint64) * need);
  uint64 *vn = un + nu + 1;
  int s = 63 - pg_leftmost_one_pos64(v[nv - 1]);
  for (int i = nv - 1; i > 0; i--)
    vn[i] = (v[i] << s) | (s ? v[i - 1] >> (64 - s) : 0);
  vn[0] = v[0] << s;
  un[nu] = s ? u[nu - 1] >> (64 - s) : 0;
  for (int i = nu - 1; i > 0; i--)
    un[i] = (u[i] << s) | (s ? u[i - 1] >> (64 - s) : 0);
  un[0] = u[0] << s;
  const uint64 vtop = vn[nv - 1], vnext = vn[nv - 2];
  for (int j = nu - nv; j >= 0; j--)
  {
    /* The digit from the two highest limbs, at most one above the base;
     * where the highest limb equals that of the divisor the estimate is the
     * largest digit, its remainder past 64 bits when the sum carries */
    uint64 qhat, rhat;
    bool rbig;
    if (un[j + nv] >= vtop)
    {
      qhat = ~UINT64CONST(0);
      rhat = un[j + nv - 1] + vtop;
      rbig = rhat < vtop;
    }
    else
    {
      qhat = wide_div128(un[j + nv], un[j + nv - 1], vtop, &rhat);
      rbig = false;
    }
    /* At most two corrections, read on the next limb of the divisor */
    while (! rbig)
    {
      uint64 ph, pl;
      wide_mul64(qhat, vnext, &ph, &pl);
      if (ph < rhat || (ph == rhat && pl <= un[j + nv - 2]))
        break;
      qhat--;
      rhat += vtop;
      rbig = rhat < vtop;
    }
    /* The remainder less the digit times the divisor */
    uint64 borrow = 0, carry = 0;
    for (int i = 0; i < nv; i++)
    {
      uint64 ph, pl;
      wide_mul64(qhat, vn[i], &ph, &pl);
      pl += carry;
      carry = ph + (pl < carry);
      uint64 t = un[i + j] - pl;
      uint64 b1 = un[i + j] < pl;
      un[i + j] = t - borrow;
      borrow = b1 + (t < borrow);
    }
    uint64 t = un[j + nv] - carry;
    uint64 b1 = un[j + nv] < carry;
    un[j + nv] = t - borrow;
    bool neg = b1 || t < borrow;
    q[j] = qhat;
    if (neg)
    {
      /* The digit was one too large: add the divisor back */
      q[j]--;
      uint64 c = 0;
      for (int i = 0; i < nv; i++)
      {
        uint64 sum = un[i + j] + c;
        uint64 c1 = sum < c;
        un[i + j] = sum + vn[i];
        c = c1 + (un[i + j] < vn[i]);
      }
      un[j + nv] += c;
    }
  }
  for (int i = 0; i < nv; i++)
    r[i] = (un[i] >> s) | (s ? un[i + 1] << (64 - s) : 0);
  *nr = wide_limbs_len(r, nv);
  if (un != sbuf)
    pfree(un);
  return wide_limbs_len(q, nu - nv + 1);
}

/**
 * @brief Set the floor of the square root of a magnitude, exactly, by
 * Newton's iteration from above
 * @details The iteration `x <- (x + n / x) / 2` (#wide_limbs_divmod) decreases
 * from any start at or above the root to its floor, and then stops
 * decreasing. It starts from the square root in doubles of the highest 62
 * or 63 bits of @p n, an even number t of bits below them dropped, plus 2,
 * times 2^(t/2): the root of those bits is at most one off in doubles, and
 * `sqrt(n) < (floor(sqrt(m)) + 1) 2^(t/2)` for those bits m
 * @param[in] n,nn The magnitude, of @p nn limbs
 * @param[out] x The root, room for `nn / 2 + 2` limbs
 * @param[out] exact Whether the root is exact, unless NULL
 * @return Number of limbs of the root, its highest not 0
 */
int
wide_limbs_isqrt(const uint64 *n, int nn, uint64 *x, bool *exact)
{
  nn = wide_limbs_len(n, nn);
  if (nn == 0)
  {
    if (exact)
      *exact = true;
    return 0;
  }
  int bits = 64 * (nn - 1) + pg_leftmost_one_pos64(n[nn - 1]) + 1;
  int t = (bits > 62) ? ((bits - 62) & ~1) : 0;
  int ls = t / 64, bs = t % 64;
  uint64 m = n[ls] >> bs;
  if (bs && ls + 1 < nn)
    m |= n[ls + 1] << (64 - bs);
  uint64 x0 = (uint64) sqrt((double) m) + 2;
  /* The scratch: the next iterate, the quotient and the remainder, and the
   * square of the root */
  int nx_cap = nn / 2 + 2;
  uint64 sbuf[WIDE_LIMBS_STACK];
  size_t need = (size_t) (nx_cap + 1) + (size_t) (nn + 1) +
    (size_t) nx_cap + 2 * (size_t) nx_cap;
  uint64 *y = (need <= WIDE_LIMBS_STACK) ? sbuf :
    palloc(sizeof(uint64) * need);
  uint64 *qt = y + nx_cap + 1, *rm = qt + nn + 1, *sq = rm + nx_cap;
  int hs = t / 2, hls = hs / 64, hbs = hs % 64;
  memset(x, 0, sizeof(uint64) * (size_t) (hls + 2));
  x[hls] = x0 << hbs;
  if (hbs)
    x[hls + 1] = x0 >> (64 - hbs);
  int nx = wide_limbs_len(x, hls + 2);
  while (true)
  {
    int nr;
    int nq = wide_limbs_divmod(n, nn, x, nx, qt, rm, &nr);
    /* y = (x + q) / 2 */
    int ny = Max(nx, nq);
    uint64 c = 0;
    for (int i = 0; i < ny; i++)
    {
      uint64 xi = (i < nx) ? x[i] : 0, qi = (i < nq) ? qt[i] : 0;
      uint64 s = xi + qi, c1 = s < xi;
      y[i] = s + c;
      c = c1 + (y[i] < s);
    }
    y[ny] = c;
    for (int i = 0; i <= ny; i++)
      y[i] = (y[i] >> 1) | ((i < ny) ? y[i + 1] << 63 : 0);
    ny = wide_limbs_len(y, ny + 1);
    if (wide_limbs_cmp(y, ny, x, nx) >= 0)
      break;
    memcpy(x, y, sizeof(uint64) * (size_t) ny);
    nx = ny;
  }
  if (exact)
  {
    wide_limbs_mul(x, nx, x, nx, sq);
    *exact = wide_limbs_cmp(sq, wide_limbs_len(sq, 2 * nx), n, nn) == 0;
  }
  if (y != sbuf)
    pfree(y);
  return nx;
}

/**
 * @brief Return a value as a double @p m and a power of two
 * 2^exp whose product is within a relative 2^-63 of its magnitude, from its
 * two highest limbs, so that a caller divides two such values, or scales a
 * quotient, without leaving the doubles
 */
double
dyadic_wide_frexp(const DyadicWide *a, int *exp)
{
  if (a->sign == 0)
  {
    *exp = 0;
    return 0.0;
  }
  int i = a->len - 1;
  double m = (double) a->limb[i];
  if (i > 0)
    m += ldexp((double) a->limb[i - 1], -64);
  *exp = a->exp + 64 * i;
  return m;
}

/**
 * @brief Return the value of a #DyadicWide as a double, setting in @p err a
 * bound on its error
 * @details The two limbs at the top of the value hold it to 2^-60 of it, each
 * converted with one rounding and their sum with another (#dyadic_wide_approx),
 * and ldexp rounds once, by up to the least double where it leaves the normal
 * range, down to 0 for a value no double reaches: the bounded reading of a
 * wide value as one double, which #dx_filter takes; #ddb_of_wide reads it
 * as a bounded pair of doubles
 */
double
dyadic_wide_approx_bound(const DyadicWide *a, double *err)
{
  double v = dyadic_wide_approx(a);
  *err = fabs(v) * 0x1p-50 + ((a->sign != 0) ? 0x1p-1074 : 0.0);
  return v;
}

/**
 * @brief Return the value of a #DyadicWide, rounded, or an infinity or zero
 * outside the doubles
 */
double
dyadic_wide_approx(const DyadicWide *a)
{
  int e;
  double m = dyadic_wide_frexp(a, &e);
  return a->sign * ldexp(m, e);
}

/**
 * @brief Return a 64-bit integer, exactly
 */
DyadicWide *
dyadic_wide_of_int64(DyadicWideArena *ar, int64 v)
{
  DyadicWide *r = dyadic_wide_alloc(ar, 1);
  if (v == 0)
    return r;
  r->sign = (v < 0) ? -1 : 1;
  r->limb[0] = (v < 0) ? (uint64) 0 - (uint64) v : (uint64) v;
  r->len = 1;
  return r;
}

/**
 * @brief Return a copy of a value allocated on its own, freed by pfree, for
 * a value kept past its arena
 */
DyadicWide *
dyadic_wide_dup(const DyadicWide *a)
{
  DyadicWide *r = palloc(offsetof(DyadicWide, limb) +
    sizeof(uint64) * (size_t) Max(a->len, 1));
  memcpy(r, a, offsetof(DyadicWide, limb) +
    sizeof(uint64) * (size_t) a->len);
  return r;
}

/**
 * @brief Write the magnitude of a value as a fixed-point integer and return
 * its sign
 * @details `mag` receives floor(|a| 2^scale), or its ceiling where @p up,
 * in @p nlimbs 64-bit limbs, the lowest first, as #dyadic_wide_cmp_fixed
 * reads one
 * @param[in] a The value
 * @param[in] scale The power of 2 the magnitude is scaled by
 * @param[in] up True for the ceiling, false for the floor
 * @param[out] mag The fixed-point magnitude
 * @param[in] nlimbs Number of limbs of @p mag
 * @return -1, 0 or 1, the sign of @p a; 2 where the magnitude needs more
 * than @p nlimbs limbs, @p mag then undefined: the caller tests it, as
 * nothing is truncated
 */
int
dyadic_wide_to_fixed(const DyadicWide *a, int scale, bool up, uint64 *mag,
  int nlimbs)
{
  memset(mag, 0, nlimbs * sizeof(uint64));
  if (a->sign == 0)
    return 0;
  /* The weight of the lowest bit of the magnitude in the output */
  int shift = a->exp + scale;
  bool lost = false;
  /* Each limb moves whole: its bits below the weight 1 are lost, the others
   * fill one word of the output and the next */
  for (int i = 0; i < a->len; i++)
  {
    uint64 l = a->limb[i];
    if (! l)
      continue;
    int pos = 64 * i + shift;
    if (pos < 0)
    {
      int drop = -pos;
      if (drop >= 64)
      {
        lost = true;
        continue;
      }
      if (l & (((uint64) 1 << drop) - 1))
        lost = true;
      l >>= drop;
      pos = 0;
      if (! l)
        continue;
    }
    int w = pos / 64, r = pos % 64;
    if (w >= nlimbs)
      return 2;
    mag[w] |= l << r;
    if (r && (l >> (64 - r)))
    {
      if (w + 1 >= nlimbs)
        return 2;
      mag[w + 1] |= l >> (64 - r);
    }
  }
  if (up && lost)
  {
    for (int i = 0; i < nlimbs; i++)
      if (++mag[i] != 0)
        return a->sign;
    return 2;
  }
  return a->sign;
}

/**
 * @brief Return the sign of a value less a fixed-point value
 * `sign * mag * 2^exp`, exactly, -1, 0 or 1
 * @details It lets a side function of #nearest_double_exact compare the
 * midpoint the search reads with the bounds of an enclosure it holds as
 * integers, the fixed-point value read in @p ar
 * @param[in] ar Arena of the fixed-point value
 * @param[in] mid The value
 * @param[in] sign Sign of the fixed-point value, -1 or 1; a zero @p mag is
 * the value 0 whatever @p sign says
 * @param[in] mag Its magnitude, @p nlimbs 64-bit limbs, the lowest first, as
 * a #DyadicWide holds its magnitude
 * @param[in] nlimbs Number of limbs of @p mag
 * @param[in] exp Weight of the lowest bit of @p mag
 */
int
dyadic_wide_cmp_fixed(DyadicWideArena *ar, const DyadicWide *mid, int sign,
  const uint64 *mag, int nlimbs, int exp)
{
  return dyadic_wide_cmp(mid, dyadic_wide_of_fixed(ar, sign, mag, nlimbs,
    exp));
}

/**
 * @brief Return in @p ar the value `sign * mag * 2^exp` of a fixed-point
 * magnitude held in @p nlimbs 64-bit limbs, the lowest first, as a
 * #DyadicWide, the one view of a fixed-point bound that
 * #dyadic_wide_cmp_fixed compares and #atan2_degrees_bound_exact reads
 */
DyadicWide *
dyadic_wide_of_fixed(DyadicWideArena *ar, int sign, const uint64 *mag,
  int nlimbs, int exp)
{
  assert(nlimbs >= 0);
  assert(sign == -1 || sign == 1);
  DyadicWide *v = dyadic_wide_alloc(ar, nlimbs);
  memcpy(v->limb, mag, sizeof(uint64) * (size_t) nlimbs);
  v->len = nlimbs;
  v->exp = exp;
  v->sign = sign;
  dyadic_wide_normalize(v);
  return v;
}

/**
 * @brief Return true where a wide dyadic number is the square of a rational
 * one, setting its square root, at least 0, in @p r
 * @details A dyadic `m 2^e` is the square of a rational exactly where it is
 * not negative and `m 2^(e mod 2)` is the square of an integer
 * (#wide_limbs_isqrt), the root being that integer times `2^(e div 2)`
 * @param[in] ar Arena of the root
 * @param[in] a The number
 * @param[out] r The root
 */
bool
dyadic_wide_sqrt_exact(DyadicWideArena *ar, const DyadicWide *a,
  DyadicWide **r)
{
  if (a->sign < 0)
    return false;
  if (a->sign == 0)
  {
    *r = dyadic_wide_of_int64(ar, 0);
    return true;
  }
  /* An odd exponent moves one bit to the magnitude */
  int odd = a->exp & 1, n = a->len + 1;
  uint64 *m = palloc(sizeof(uint64) * (size_t) (2 * n + 2));
  uint64 *x = m + n;
  for (int i = 0; i < a->len; i++)
    m[i] = odd ? (a->limb[i] << 1) | (i ? a->limb[i - 1] >> 63 : 0) :
      a->limb[i];
  m[a->len] = odd ? a->limb[a->len - 1] >> 63 : 0;
  bool exact;
  int nx = wide_limbs_isqrt(m, n, x, &exact);
  if (exact)
    *r = dyadic_wide_of_fixed(ar, 1, x, nx, (a->exp - odd) / 2);
  pfree(m);
  return exact;
}

/**
 * @brief Return in @p ar a sum of products of doubles, each times a power of
 * two from 1/4 to 2 or its negation, computed exactly
 * @details A finite double is an integer mantissa of at most 53 bits times a
 * power of two, so a product of two is the product of their mantissas times
 * the product of their lowest bits and of the multiplier, which #DyadicWide
 * holds exactly whatever the magnitudes of the products, where an expansion
 * loses the low bits of a product below 2^-1074 and overflows past the
 * largest double. #square_products_sign calls it where
 * #square_products_exact says it must
 * @param[in] ar Arena of the sum
 * @param[in] left,right,factor Products, as two factors and a multiplier
 * @param[in] n Number of products
 */
DyadicWide *
square_products_wide(DyadicWideArena *ar, const double *left,
  const double *right, const double *factor, int n)
{
  DyadicWide *acc = dyadic_wide_alloc(ar, 1);
  for (int j = 0; j < n; j++)
  {
    if (left[j] == 0.0 || right[j] == 0.0)
      continue;
    DyadicWide *p = dyadic_wide_mul(ar, dyadic_wide_of_double(ar, left[j]),
      dyadic_wide_of_double(ar, right[j]));
    /* The multiplier moves the lowest bit and may negate */
    dyadic_wide_ldexp(p, double_pow2_exponent(factor[j]));
    acc = (factor[j] < 0.0) ? dyadic_wide_sub(ar, acc, p) :
      dyadic_wide_add(ar, acc, p);
  }
  return acc;
}

/**
 * @brief Return the sign of a sum of products of doubles, each times a power
 * of two from 1/4 to 2 or its negation, computed exactly for any finite
 * doubles
 * @details #square_products_sign_given, where #square_products_exact reads
 * whether the expansion holds the products
 */
int
square_products_sign(const double *left, const double *right,
  const double *factor, int n)
{
  return square_products_sign_given(left, right, factor, n,
    square_products_exact(left, right, factor, n));
}

/**
 * @brief Return the sign of the squared distance between two points less the
 * square of `r + rlo + c + g/2`, computed exactly for any finite doubles
 * @details This is the side of a midpoint #point_distance_offset_exact
 * decides, `r + rlo` the radius, `c` a candidate and `g` the signed gap to its
 * neighbour, so that the midpoint is no double where `c` is subnormal. The
 * squared distance is the sum over the coordinates of `q*q - 2*q*p + p*p` and
 * the square the sum of the squares of the terms and of twice the product of
 * each pair, as #point_distance_square_terms sets them, each a product of the
 * input doubles times a power of two, so #square_products_sign decides it
 * where a coordinate difference overflows and where the products of a
 * candidate far below the radius underflow
 * @param[in] p,q Coordinates of the two points
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[in] r,rlo Radius as the sum of two doubles, @p rlo 0 for one double
 * @param[in] c Candidate
 * @param[in] g Gap from the candidate to its upper neighbour, or the negated
 * gap to its lower one
 */
int
point_distance_offset_pair_side_sign(const double *p, const double *q,
  int ndims, double r, double rlo, double c, double g)
{
  /* On two doubles with a bound first (#DDBound), as #segment_interior_mid_sign
   * reads its own: the differences of the coordinates exact as two doubles
   * (#two_diff), the radius `r + rlo` and the candidate exact, half the gap
   * exact where it is; each product and sum adds its bound (#ddb_mul,
   * #ddb_add), and the sign is told where the value lies beyond it */
  double hg = g / 2.0;
  if (hg * 2.0 == g)
  {
    DDBound sq = ddb_of_double(0.0);
    for (int i = 0; i < ndims; i++)
    {
      DDBound d;
      two_diff(q[i], p[i], &d.hi, &d.lo);
      d.e = 0.0;
      sq = ddb_add(sq, ddb_mul(d, d));
    }
    DDBound rad = {r, rlo, 0.0}, cand = ddb_of_double(c),
      half = ddb_of_double(hg);
    DDBound t = ddb_add(ddb_add(rad, cand), half);
    int sign = ddb_sign(ddb_sub(sq, ddb_mul(t, t)));
    if (sign != 0)
      return sign;
  }
  /* |q - p|^2 - (r + rlo + c + g/2)^2 */
  double left[19], right[19], factor[19];
  int n = square_products_distance(left, right, factor, 0, q, p, ndims);
  static const double k[4] = {1.0, 1.0, 0.5, 1.0};
  const double t[4] = {r, c, g, rlo};
  n = (rlo != 0.0) ?
    square_products_sum_square(left, right, factor, n, t, k, 4, -1.0) :
    square_products_sum_square(left, right, factor, n, t, k, 3, -1.0);
  return square_products_sign(left, right, factor, n);
}

/**
 * @brief Return the sign of the cross product of the vectors B - A and D - C,
 * read on #DyadicWide for any finite coordinates
 * @details The four differences are exact, and the sign is that of
 * `(bx - ax)(dy - cy) - (by - ay)(dx - cx)`, a comparison of two products
 * (#dyadic_wide_product_cmp), as #segment_interior_offset_sign reads its
 * signs. #cross_product_sign_exact calls it where its doubles cannot hold the
 * products exactly
 */
static int
cross_product_sign_wide(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy)
{
  const double to[4] = {bx, dy, by, dx}, from[4] = {ax, cy, ay, cx};
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  DyadicWide *diff[4];
  wide_diff(ar, to, from, diff, 4);
  int sign = dyadic_wide_product_cmp(ar, diff[0], diff[1], diff[2], diff[3]);
  dyadic_wide_arena_free(ar);
  return sign;
}

/*****************************************************************************
 * The nearest double of a value read exactly
 *****************************************************************************/

/* The side of the value, negated where it is negative, against the upper
 * midpoint of the double of bit pattern @p bits, 2^1024 standing for the
 * double after the largest one */
static int
nearest_exact_side(uint64 bits, void *arg)
{
  NearestExactSide *e = (NearestExactSide *) arg;
  DyadicWideArena *ar = e->ar;
  double gap;
  double lo = double_bits_upper_gap(bits, &gap);
  DyadicWideMark m = dyadic_wide_arena_mark(ar);
  const DyadicWide *low = dyadic_wide_of_double(ar, lo);
  const DyadicWide *up = dyadic_wide_add(ar, low,
    dyadic_wide_of_double(ar, gap));
  DyadicWide *mid = dyadic_wide_mid(ar, low, up);
  /* -v beyond mid is v below -mid */
  if (e->neg)
    mid->sign = - mid->sign;
  int s = e->side(ar, mid, e->arg);
  dyadic_wide_arena_release(ar, m);
  return e->neg ? - s : s;
}

/* The double nearest a value that @p side reads exactly, its values taken
 * from @p ar, which is returned to where it was */
static double
nearest_double_in(DyadicWideArena *ar, double c, NearestSide side,
  const void *arg)
{
  DyadicWideMark m = dyadic_wide_arena_mark(ar);
  int s0 = side(ar, dyadic_wide_zero(ar), arg);
  dyadic_wide_arena_release(ar, m);
  NearestExactSide e = {ar, side, arg, s0 < 0};
  return nearest_double_signed_exact(s0, c, &nearest_exact_side, &e);
}

double
nearest_double_exact(double c, NearestSide side, const void *arg)
{
  DyadicWideArena arena;
  dyadic_wide_arena_init(&arena);
  double result = nearest_double_in(&arena, c, side, arg);
  dyadic_wide_arena_free(&arena);
  return result;
}

/* The sign of `sqrt(n / d) - mid`, that of `n - mid^2 d` for `mid >= 0` */
static int
nearest_root_side(DyadicWideArena *ar, const DyadicWide *mid, const void *arg)
{
  const NearestRoot *q = (const NearestRoot *) arg;
  return dyadic_wide_cmp(q->n, dyadic_wide_mul(ar, dyadic_wide_mul(ar, mid,
    mid), q->d));
}

double
dyadic_wide_nearest_root(DyadicWideArena *ar, const DyadicWide *n,
  const DyadicWide *d)
{
  if (n->sign <= 0)
    return 0.0;
  int en, ed;
  double mn = dyadic_wide_frexp(n, &en), md = dyadic_wide_frexp(d, &ed);
  double ratio = mn / md;
  int ex = en - ed;
  if (ex % 2 != 0)
  {
    ratio *= 2.0;
    ex -= 1;
  }
  double c = ldexp(sqrt(ratio), ex / 2);
  if (! (c > 0.0))
    c = 0.0;
  NearestRoot q = {n, d};
  return nearest_double_in(ar, c, &nearest_root_side, &q);
}

/* The sign of `n / d - mid`, that of `n - mid d` */
static int
nearest_quotient_side(DyadicWideArena *ar, const DyadicWide *mid,
  const void *arg)
{
  const NearestQuotient *q = (const NearestQuotient *) arg;
  return dyadic_wide_sub(ar, q->n, dyadic_wide_mul(ar, mid, q->d))->sign;
}

/* The sign of `c + b / sqrt(s) - mid`, that of `b - a sqrt(s)` with
 * `a = mid - c`, read on squares where both sides have one sign */
static int
nearest_offset_root_side(DyadicWideArena *ar, const DyadicWide *mid,
  const void *arg)
{
  const NearestOffsetRoot *v = (const NearestOffsetRoot *) arg;
  const DyadicWide *a = dyadic_wide_sub(ar, mid, v->c);
  int sa = a->sign, sb = v->b->sign;
  if (sa <= 0 && sb >= 0)
    return (sa == 0 && sb == 0) ? 0 : 1;
  if (sa >= 0 && sb <= 0)
    return -1;
  /* Both of one sign: compare b^2 with a^2 s */
  DyadicWide *diff = dyadic_wide_sub(ar, dyadic_wide_mul(ar, v->b, v->b),
    dyadic_wide_mul(ar, dyadic_wide_mul(ar, a, a), v->s));
  return (sb > 0) ? diff->sign : - diff->sign;
}

/**
 * @brief Return x0 D + (d[0] + d[1] + d[2]) n, exactly: the numerator over
 * @p D of the value at the microsecond @p n of a segment of @p D microseconds
 * that starts at @p x0 and varies by the sum of @p d
 */
DyadicWide *
wide_linear_value(DyadicWideArena *ar, double x0, const double *d, int64 n,
  int64 D)
{
  const DyadicWide *delta = dyadic_wide_add(ar, dyadic_wide_add(ar,
    dyadic_wide_of_double(ar, d[0]), dyadic_wide_of_double(ar, d[1])),
    dyadic_wide_of_double(ar, d[2]));
  return dyadic_wide_add(ar, dyadic_wide_mul(ar, dyadic_wide_of_double(ar, x0),
    dyadic_wide_of_int64(ar, D)), dyadic_wide_mul(ar, delta,
    dyadic_wide_of_int64(ar, n)));
}

/* The double nearest `n / d`, d > 0, searched from the estimate of
 * #wide_frac_approx */
double
dyadic_wide_nearest_quotient(const DyadicWide *n, const DyadicWide *d)
{
  WideFrac f = {n, d};
  double c = wide_frac_approx(&f);
  NearestQuotient q = {n, d};
  return nearest_double_exact(c, &nearest_quotient_side, &q);
}

/* The double nearest `c + b / sqrt(s)`, s > 0 */
double
dyadic_wide_nearest_offset_root(DyadicWideArena *ar, double c,
  const DyadicWide *b, const DyadicWide *s)
{
  int eb, es;
  double mb = dyadic_wide_frexp(b, &eb), ms = dyadic_wide_frexp(s, &es);
  if (es % 2 != 0)
  {
    ms *= 2.0;
    es -= 1;
  }
  double guess = c + b->sign * ldexp(mb / sqrt(ms), eb - es / 2);
  NearestOffsetRoot v = {dyadic_wide_of_double(ar, c), b, s};
  return nearest_double_exact(guess, &nearest_offset_root_side, &v);
}

/**
 * @brief Return the sign of the squared distance of a point to the line of a
 * segment, times the squared length of the segment, less the square of
 * `r + c + g/2` times that squared length, computed exactly for any finite
 * doubles
 * @details This is the side of a midpoint #point_segment_distance_offset_exact
 * decides, `|w x u|^2 - m^2 (u . u)` with `w = p - a`, `u = b - a` and
 * `m = r + c + g/2`, read on the input coordinates where scaling them would
 * round a value or leave a product of four outside the doubles. By Lagrange's
 * identity `|w x u|^2 = (w . w)(u . u) - (w . u)^2`, in two coordinates as in
 * three, so the value is `(u . u)(w . w - m^2) - (w . u)^2`. The squared
 * length `u . u` and the dot product `w . u` are those of
 * #point_segment_wide_dot, the difference `w . w - m^2` a sum of products of
 * two input doubles, which #square_products_wide forms as
 * #point_distance_offset_side_sign sets its terms, and the two products are
 * compared on their exact values (#dyadic_wide_product_cmp)
 * @param[in] p,a,b The point and the two ends of the segment
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[in] r Radius
 * @param[in] c Candidate
 * @param[in] g Gap from the candidate to its upper neighbour
 */
int
point_segment_side_sign_inputs(const double *p, const double *a,
  const double *b, int ndims, double r, double c, double g)
{
  /* At most 15 products, each of a weight from 1/4 to 2 */
  double left[15], right[15], factor[15];
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  /* w . w - m^2, with m = r + c + g/2 */
  int n = square_products_distance(left, right, factor, 0, p, a, ndims);
  static const double k[3] = {1.0, 1.0, 0.5};
  const double t[3] = {r, c, g};
  n = square_products_sum_square(left, right, factor, n, t, k, 3, -1.0);
  const DyadicWide *wm = square_products_wide(&ar, left, right, factor, n);
  /* w . u and u . u */
  const DyadicWide *dot, *len;
  point_segment_wide_dot(&ar, p, a, b, ndims, NULL, NULL, NULL, &dot, &len);
  /* The square of the dot product is not negative; the other product carries
   * the signs of its factors (#dyadic_wide_product_cmp) */
  int sign = dyadic_wide_product_cmp(&ar, len, wm, dot, dot);
  dyadic_wide_arena_free(&ar);
  return sign;
}

/**
 * @brief Set @p r to the bounded pair of doubles of a nonoverlapping
 * expansion of @p clen components of increasing magnitude
 * (#compress_expansion), within @p under of it besides
 * @details The two largest components are summed exactly and the others
 * added in doubles, which lies within #DDB_EPS of the value, and within
 * #DDB_TINY where it underflows
 */
static void
ddb_of_expansion(const double *comp, int clen, double under, DDBound *r)
{
  while (clen > 0 && comp[clen - 1] == 0.0)
    clen--;
  if (clen == 0)
  {
    r->hi = r->lo = 0.0;
    r->e = under;
    return;
  }
  if (clen == 1)
  {
    r->hi = comp[0];
    r->lo = 0.0;
    r->e = under;
    return;
  }
  double rest = 0.0;
  for (int i = 0; i < clen - 2; i++)
    rest += comp[i];
  two_sum(comp[clen - 1], comp[clen - 2], &r->hi, &r->lo);
  r->lo += rest;
  r->e = ((clen == 2) ? 0.0 : DDB_EPS * fabs(r->hi) + DDB_TINY) + under;
  return;
}

/**
 * @brief Return the sign of `(p - s) . (b - a)`, computed exactly for any
 * finite doubles
 * @details A sum of products of two input doubles (#square_products_sign):
 * with `s = a` it is the sign of `w . u`, with `s = b` that of
 * `w . u - u . u`, which decide whether the nearest point of the segment is an
 * end. As #ring_area_sign, the product taken in floating point, on the rounded
 * differences, answers wherever it stands clear of the bound its rounding
 * reaches: each difference is within a half unit in its last place, and the
 * products and their sum add as many of the running magnitude, which twice
 * DBL_EPSILON of it bounds generously, and DBL_MIN covers an underflow, the
 * first two coordinates read with their bound by #dbl_dot2. A
 * difference rounds to 0 only where it is 0, so a product of one is exactly 0.
 * Within the bound, the sign is that of the exact sum
 */
int
point_segment_dot_sign_inputs(const double *p, const double *s,
  const double *a, const double *b, int ndims)
{
  assert(ndims == 2 || ndims == 3);
  bool zero = true;
  double w[3], v[3];
  for (int i = 0; i < ndims; i++)
  {
    w[i] = p[i] - s[i];
    v[i] = b[i] - a[i];
    if (w[i] != 0.0 && v[i] != 0.0)
      zero = false;
  }
  if (zero)
    return 0;
  double mag;
  double dot = dbl_dot2(w[0], w[1], v[0], v[1], &mag);
  if (ndims == 3)
  {
    double t = w[2] * v[2];
    dot += t;
    mag += fabs(t);
  }
  double bound = 4.0 * DBL_EPSILON * mag + DBL_MIN;
  if (isfinite(bound))
  {
    if (dot > bound)
      return 1;
    if (dot < - bound)
      return -1;
  }
  double left[12], right[12], factor[12];
  int n = square_products_dot(left, right, factor, 0, p, s, a, b, ndims);
  return square_products_sign(left, right, factor, n);
}

/**
 * @brief Set the triple product `(c - a) . ((b - a) x (d - c))` computed
 * exactly from the coordinates and rounded to two doubles
 * @details Each component of the cross product is the cross product of the two
 * vectors in a plane of two coordinates, whose exact expansion
 * #cross_product_exact sums; scaled by the two doubles of each difference
 * (#scale_expansion), added (#expansion_sum) and compressed
 * (#compress_expansion), the triple product keeps its precision relative to
 * itself where the segments nearly meet and the products of the rounded
 * differences of #ddb_cross3 cancel. The two largest components of the
 * compressed expansion, summed exactly, hold it to about twice the precision
 * of a double; an exact zero is held as one
 */
void
ddb_triple3_points(const double *a, const double *b, const double *c,
  const double *d, DDBound *r)
{
  static const int plane[3][2] = {{1, 2}, {2, 0}, {0, 1}};
  double total[512], tmp[512], part[128], comp[512];
  int tlen = 0;
  for (int k = 0; k < 3; k++)
  {
    int i = plane[k][0], j = plane[k][1];
    double buf1[32], buf2[32];
    const double *n;
    int nlen = cross_product_expansion(a[i], a[j], b[i], b[j], c[i], c[j],
      d[i], d[j], buf1, buf2, &n);
    if (nlen == 0)
      continue;
    double eh, el;
    two_diff(c[k], a[k], &eh, &el);
    const double ev[2] = {eh, el};
    for (int h = 0; h < 2; h++)
    {
      if (ev[h] == 0.0)
        continue;
      int plen = scale_expansion(nlen, n, ev[h], part);
      if (tlen == 0)
      {
        memcpy(total, part, (size_t) plen * sizeof(double));
        tlen = plen;
      }
      else
        tlen = expansion_sum(tlen, total, plen, part, total, tmp);
    }
  }
  int clen = (tlen == 0) ? 0 : compress_expansion(tlen, total, comp);
  /* The expansions are exact where no product of three differences
   * underflows, which a difference below 2^-320 may make it do: there the
   * value holds the bound of an underflow, and no exact zero */
  double least = INFINITY;
  const double *from[3] = {a, c, a}, *to[3] = {b, d, c};
  for (int w = 0; w < 3; w++)
    for (int k = 0; k < 3; k++)
    {
      double dh, dl;
      two_diff(to[w][k], from[w][k], &dh, &dl);
      if (dh != 0.0)
        least = fmin(least, fabs(dh));
      if (dl != 0.0)
        least = fmin(least, fabs(dl));
    }
  ddb_of_expansion(comp, clen, (least < 0x1p-320) ? DDB_TINY : 0.0, r);
  return;
}

/**
 * @brief The side of the root of `n / d` against the upper midpoint of the
 * double of bit pattern @p bits, or 2 where the bounds cannot tell
 * @details With `c` that double and `gu` the gap to its upper neighbour, the
 * root passes the midpoint `c + gu / 2` exactly where the residual
 * `n - c^2 d`, formed on two doubles with a bound on its error (#ddb_mul,
 * #ddb_sub), exceeds `d gu (c + gu / 4)`. The upper midpoint of the lower
 * neighbour of the candidate read last is that candidate's lower midpoint,
 * passed where its residual exceeds `- d gd (c - gd / 4)`, `gd` the gap below
 * it, so its residual serves again
 */
static pg_attribute_always_inline int
ddb_nearest_root_side(uint64 bits, void *arg)
{
  DDBRootSide *f = (DDBRootSide *) arg;
  double gap;
  if (bits + 1 == f->cbits)
  {
    gap = - f->gd * (f->c - 0.25 * f->gd) * f->dv;
  }
  else
  {
    double gu, cd;
    uint64 dbits = bits - 1;
    double c = double_bits_upper_gap(bits, &gu);
    if (! (c > 0.0 && c < DBL_MAX))
      return 2;
    memcpy(&cd, &dbits, sizeof(cd));
    if (! (cd > 0.0))
      return 2;
    /* The residual n - c^2 d and a bound on its error */
    DDBound cc;
    two_product(c, c, &cc.hi, &cc.lo);
    cc.e = (fabs(cc.hi) < DDB_EXACT_PRODUCT) ? DDB_TINY : 0.0;
    DDBound r = ddb_sub(f->n, ddb_mul(cc, f->d));
    if (! isfinite(r.hi) || ! isfinite(r.lo) || ! isfinite(r.e))
      return 2;
    f->cbits = bits;
    f->c = c;
    f->gd = c - cd;
    f->rv = r.hi + r.lo;
    f->rerr = r.e + DBL_EPSILON * fabs(f->rv);
    gap = gu * (c + 0.25 * gu) * f->dv;
  }
  /* The sign of the residual less the gap, its bound the error of the
   * residual and 32 units of rounding of both magnitudes, for the rounding of
   * the gap, of `d` and of the difference, as
   * #point_distance_offset_filter_sign bounds its value */
  double value = f->rv - gap;
  double bound = f->rerr + 32.0 * DBL_EPSILON * (fabs(f->rv) + fabs(gap));
  if (value > bound)
    return 1;
  if (value < - bound)
    return -1;
  return 2;
}

/**
 * @brief Return true and write in the last argument the double nearest the
 * root of `n / d`, `d` positive, where the bounds place the root strictly
 * inside the rounding cell of one double
 * @details The residual search of #point_distance_nearest, with `d` scaling
 * the gaps: #nearest_double_search reads the sides #ddb_nearest_root_side
 * forms on residuals bounded in two doubles from the candidate
 * `sqrt(n / d)` in doubles, which rounds twice and so may be a neighbour of
 * the answer, asking at most #NEAREST_FILTER_BUDGET of them. A tie, or a
 * root the bounds cannot place, decides nothing
 */
bool
ddb_nearest_root(DDBound n, DDBound d, double *result)
{
  if (ddb_sign(d) <= 0)
    return false;
  /* An exact zero is the root of zero, which is zero */
  if (ddb_is_zero(n))
  {
    *result = 0.0;
    return true;
  }
  if (ddb_sign(n) <= 0)
    return false;
  double dv = d.hi + d.lo;
  /* The bound of d must leave the gaps their meaning */
  if (! (d.e <= 0x1p-60 * dv))
    return false;
  double c = sqrt((n.hi + n.lo) / dv);
  if (! (c > 0.0 && c < DBL_MAX))
    return false;
  DDBRootSide f = {n, d, dv, NEAREST_INF_BITS, 0.0, 0.0, 0.0, 0.0};
  return nearest_double_search_from(c, &ddb_nearest_root_side, &f,
    NEAREST_FILTER_BUDGET, result);
}

/*****************************************************************************
 * The degrees of the longitude and the latitude of a vector of integers, in
 *****************************************************************************/

/* An upper bound in doubles of the magnitude of a bounded value */
double
ddb_mag_up(DDBound a)
{
  return (fabs(a.hi) + fabs(a.lo) + a.e) * DDB_UP;
}

/* A lower bound in doubles of a bounded value lying above its bound, or a
 * value that is not positive */
double
ddb_low(DDBound a)
{
  return (a.hi - fabs(a.lo) - a.e) / DDB_UP;
}

/* Set @p r to the int64 @p x exactly, its rounding to a double and the
 * remainder, which takes at most 10 bits; false where |x| >= 2^62 */
bool
ddb_set_int64(int64 x, DDBound *r)
{
  if (x >= (INT64CONST(1) << 62) || x <= - (INT64CONST(1) << 62))
    return false;
  r->hi = (double) x;
  r->lo = (double) (x - llrint(r->hi));
  r->e = 0.0;
  return true;
}

/**
 * @brief Return the quotient of two pairs of doubles, the value of #ddb_div
 * without its bound
 * @details The residual method of #ddb_nearest_root: the quotient in doubles
 * corrected by the residual `a - q b` is a pair of doubles
 */
static pg_attribute_always_inline DDBound
dd_div(DDBound a, DDBound b)
{
  double bv = b.hi + b.lo;
  DDBound q1 = ddb_of_double((a.hi + a.lo) / bv), q;
  DDBound res = dd_sub(a, dd_mul(q1, b));
  two_sum(q1.hi, (res.hi + res.lo) / bv, &q.hi, &q.lo);
  q.e = 0.0;
  return q;
}

/**
 * @brief Set @p r to the quotient of two bounded values with its bound, or
 * return false where the divisor does not lie above its bound
 * @details The quotient is #dd_div's; its bound is the residual of the
 * values held, read again, over `b`, plus what the bounds of the operands
 * move the quotient, `|A / B - a / b| <= (e_a + |a / b| e_b) / (b - e_b)`
 */
bool
ddb_div(DDBound a, DDBound b, DDBound *r)
{
  double blow = ddb_low(b);
  if (! (blow > 0.0))
    return false;
  DDBound a0 = ddb_mid(a), b0 = ddb_mid(b);
  DDBound q = dd_div(a0, b0);
  DDBound res2 = ddb_sub(a0, ddb_mul(q, b0));
  double e1 = ddb_mag_up(res2) / blow;
  DDBound qe = { q.hi, q.lo, e1 };
  double e2 = (a.e + ddb_mag_up(qe) * b.e) * DDB_UP / blow;
  q.e = (e1 + e2) * DDB_UP;
  if (! isfinite(q.hi) || ! isfinite(q.lo) || ! isfinite(q.e))
    return false;
  *r = q;
  return true;
}

/**
 * @brief Return the square root of a pair of doubles, the value of
 * #ddb_sqrt without its bound
 * @details The residual method of #dd_div: the root in doubles corrected by
 * the residual `a - s^2` is a pair of doubles
 */
static pg_attribute_always_inline DDBound
dd_sqrt(DDBound a)
{
  DDBound s1 = ddb_of_double(sqrt(a.hi + a.lo)), s;
  DDBound res = dd_sub(a, dd_mul(s1, s1));
  two_sum(s1.hi, (res.hi + res.lo) / (2.0 * s1.hi), &s.hi, &s.lo);
  s.e = 0.0;
  return s;
}

/**
 * @brief Set @p r to the square root of a bounded value with its bound, or
 * return false where the value does not lie above its bound
 * @details The root is #dd_sqrt's, and
 * `|sqrt(a) - s| = |a - s^2| / (sqrt(a) + s) <= |a - s^2| / sqrt(a)`, plus
 * `|sqrt(A) - sqrt(a)| <= e_a / sqrt(a)`, sqrt(a) bounded below by the root
 * of the lower bound of the value
 */
bool
ddb_sqrt(DDBound a, DDBound *r)
{
  double alow = ddb_low(a);
  if (! (alow > 0.0))
    return false;
  DDBound a0 = ddb_mid(a);
  DDBound s = dd_sqrt(a0);
  DDBound res2 = ddb_sub(a0, ddb_mul(s, s));
  double slow = sqrt(alow) / DDB_UP;
  s.e = (ddb_mag_up(res2) + a.e * DDB_UP) * DDB_UP / slow;
  if (! isfinite(s.hi) || ! isfinite(s.lo) || ! isfinite(s.e))
    return false;
  *r = s;
  return true;
}

/**
 * @brief Return the quotient of a bounded value by a positive integer @p k
 * below 2^53, with its bound, the twin of #ddb_div for an exact divisor
 * @details The remainder of the quotient in doubles, `a.hi - q k`, is exact
 * by a fused multiply-add, so the second double `(rem + a.lo) / k` is the
 * rest of the quotient within twice its own rounding, below 2^-104 of `q`;
 * the residuals #ddb_div forms for any divisor are not needed
 */
DDBound
ddb_div_int(DDBound a, int k)
{
  double dk = (double) k;
  double q = a.hi / dk;
  double rem = fma(- q, dk, a.hi);
  DDBound r;
  two_sum(q, (rem + a.lo) / dk, &r.hi, &r.lo);
  r.e = (a.e / dk + DDB_EPS * fabs(q)) * DDB_UP + DDB_TINY;
  return r;
}

/**
 * @brief Set @p r to the degrees of atan(t), the true t in [0, 1], with
 * their bound, or return false where a bound cannot be kept, by halvings of
 * the angle: the definition of the entries of #atan_ratio_degrees_core
 * @details The twin of #fix_atan_bound in bounded pairs of doubles: three
 * halvings t / (1 + sqrt(1 + t^2)), each halving the angle exactly, bring
 * t below tan(pi / 32) < 0.1, where the series of the arctangent alternates
 * with decreasing terms; it stops at a power of t below 2^-112, which
 * bounds the rest; the result is eight times the sum, times 180 / pi. Every
 * operation carries the bound of its operands (#ddb_mul, #ddb_div,
 * #ddb_div_int, #ddb_sqrt), so the bound is on the degrees of the true t
 */
static bool
ddb_atan_degrees_halving(DDBound t, DDBound *r)
{
  DDBound one = ddb_of_double(1.0);
  for (int h = 0; h < 3; h++)
  {
    DDBound s, q;
    if (! ddb_sqrt(ddb_add(one, ddb_mul(t, t)), &s) ||
        ! ddb_div(t, ddb_add(one, s), &q))
      return false;
    t = q;
  }
  DDBound t2 = ddb_mul(t, t), p = t, sum = t;
  bool done = false;
  for (int k = 1; k < 40 && ! done; k++)
  {
    p = ddb_mul(p, t2);
    DDBound term = ddb_div_int(p, 2 * k + 1);
    sum = (k % 2) ? ddb_sub(sum, term) : ddb_add(sum, term);
    double pmag = ddb_mag_up(p);
    if (pmag < 0x1p-112)
    {
      /* The rest alternates and decreases, so it lies within its first
       * term, below p t^2 < p */
      sum.e = (sum.e + pmag) * DDB_UP;
      done = true;
    }
  }
  if (! done)
    return false;
  *r = ddb_mul(ddb_scale(sum, 8.0), ddb_deg());
  return isfinite(r->hi) && isfinite(r->lo) && isfinite(r->e);
}

/** @brief Number of steps of the table of #atan_ratio_degrees_core in [0, 1] */
#define DDB_ATAN_STEPS 128

/** @brief Number of terms the series of #atan_ratio_degrees_core may read */
#define DDB_ATAN_TERMS 30

/** @brief The tables of the arctangent of a thread, in one structure so
 * that a call reads the address of all of them once */
typedef struct
{
  DDBound atan[DDB_ATAN_STEPS + 1];  /**< The degrees of atan(k / #DDB_ATAN_STEPS)
                                         with their bound, stated once each by
                                         #ddb_atan_degrees_halving */
  bool atan_set[DDB_ATAN_STEPS + 1]; /**< Whether each is stated */
  DDBound inv[DDB_ATAN_TERMS];       /**< The reciprocals 1 / (2n + 1) of the
                                         coefficients of the series with their
                                         bound, stated once each by
                                         #ddb_div_int */
  int ninv;                          /**< The number of reciprocals stated, the
                                         first ones */
} DdbAtanTables;

/** @brief The tables of the arctangent of each thread (#DdbAtanTables) */
static MEOS_TLS DdbAtanTables MEOS_DDB_ATAN;

/** @brief Address of #MEOS_DDB_ATAN, read once by each caller */
MEOS_TLS_ADDRESS(DdbAtanTables, atan_tables, MEOS_DDB_ATAN)

/**
 * @brief Set @p r to the degrees of atan(n / d), the true ratio in [0, 1]
 * and d positive, every operation bounded where @p bounded holds, or return
 * false where a bound cannot be kept: the one evaluation of
 * #ddb_atan_ratio_nearest and #dd_gnomonic_point_nearest, which the compiler
 * states once for each value of @p bounded
 * @details With c = k / 128 the step nearest n / d, atan(n / d) = atan(c) +
 * atan(u) for u = (n - c d) / (d + c n), |u| below 1/256 and a little more,
 * one division for the ratio and its reduction together: the first term is
 * the entry of the table (#DdbAtanTables), the second the series of the
 * arctangent, which alternates with decreasing terms and stops at a power of
 * u below @p stop, bounding the rest, times 180 / pi. Every operation carries
 * the bound of its operands, so the bound is on the degrees of the true
 * ratio; an entry is stated by the halvings of #ddb_atan_degrees_halving
 */
static pg_attribute_always_inline bool
atan_ratio_degrees_core(DdbAtanTables *tab, DDBound n, DDBound d,
  double stop, bool bounded, DDBound *r)
{
  DDBound *atan_tab = tab->atan, *inv = tab->inv;
  bool *atan_set = tab->atan_set;
  double dh = d.hi + d.lo;
  if (! (dh > 0.0))
    return false;
  double th = (n.hi + n.lo) / dh;
  if (! (th >= -0.5 && th <= 1.5))
    return false;
  int k = (int) lrint(Max(0.0, Min(1.0, th)) * DDB_ATAN_STEPS);
  if (! atan_set[k])
  {
    DDBound c = ddb_of_double((double) k / DDB_ATAN_STEPS);
    if (! ddb_atan_degrees_halving(c, &atan_tab[k]))
      return false;
    atan_set[k] = true;
  }
  DDBound c = ddb_of_double((double) k / DDB_ATAN_STEPS);
  DDBound u;
  if (bounded)
  {
    if (! ddb_div(ddb_sub(n, ddb_mul(c, d)), ddb_add(d, ddb_mul(c, n)), &u))
      return false;
  }
  else
    u = dd_div(dd_sub(n, dd_mul(c, d)), dd_add(d, dd_mul(c, n)));
  DDBound u2 = ddb_of_double(u.hi * u.hi);
  if (bounded)
    u2 = ddb_mul(u, u);
  /* The number of terms N: the first power u^(2N + 1) below the stop, read
   * on magnitudes rounded up; the rest of the series alternates and
   * decreases, so it lies within its first term, below that power */
  double pmag = ddb_mag_up(u), u2mag = ddb_mag_up(u2);
  int nterms = 0;
  while (pmag >= stop)
  {
    if (++nterms >= DDB_ATAN_TERMS)
      return false;
    pmag = pmag * u2mag * DDB_UP;
  }
  /* The reciprocals are stated in order, so one count says which are */
  while (tab->ninv <= nterms)
  {
    DDBound one = ddb_of_double(1.0);
    inv[tab->ninv] = ddb_div_int(one, 2 * tab->ninv + 1);
    tab->ninv++;
  }
  DDBound deg = ddb_deg();
  if (bounded)
  {
    /* u (1/1 - u^2 (1/3 - u^2 (1/5 - ...))) by Horner's scheme */
    DDBound s = inv[nterms];
    for (int i = nterms - 1; i >= 0; i--)
      s = ddb_sub(inv[i], ddb_mul(u2, s));
    DDBound sum = ddb_mul(u, s);
    sum.e = (sum.e + pmag) * DDB_UP;
    *r = ddb_add(atan_tab[k], ddb_mul(sum, deg));
  }
  else
  {
    /* atan(u) = u - corr for corr = u t (1/3 - t (1/5 - t (1/7 - ...))),
     * t = u^2: corr is at most |u| t / 3, below 2^-16 |u|, so it is read in
     * doubles, with
     * a relative error below 2^-49 (the roundings of t, of the Horner steps
     * of an alternating series whose terms decrease, and of the products,
     * and the low double of u left out), only u being a pair of doubles, as
     * #point_distance_offset_dd holds its leading value exactly and reads
     * its small correction in doubles with the bound of that reading */
    double t = u.hi * u.hi, corr = 0.0;
    if (nterms > 0)
    {
      double w = inv[nterms].hi;
      for (int i = nterms - 1; i >= 1; i--)
        w = inv[i].hi - t * w;
      corr = u.hi * (t * w);
    }
    DDBound cc = ddb_of_double(corr);
    *r = dd_add(atan_tab[k], dd_mul(dd_sub(u, cc), deg));
    /* What the arithmetic leaves out is the caller's to bound: here the rest
     * of the series, the error of the correction, both in degrees, and the
     * bound of the entry of the table */
    r->e = ((pmag + fabs(corr) * 0x1p-48) * 64.0 + atan_tab[k].e) * DDB_UP;
  }
  return isfinite(r->hi) && isfinite(r->lo) && isfinite(r->e);
}

/**
 * @brief Set @p result to the double nearest the bounded value @p a, not 0,
 * where its bound places it strictly inside the rounding cell of one double,
 * and return false otherwise
 * @details The value is a pair normalised by #two_sum, so `hi` is the double
 * nearest `hi + lo`; the true value lies within `|lo| + e` of `hi`, and
 * where that is below half the smaller gap from `hi` to its neighbours, `hi`
 * is the double nearest it, the test of #ddb_nearest_root. A value whose
 * `hi` is 0 is never decided: the caller states an exact 0 itself
 */
bool
ddb_nearest_double(DDBound a, double *result)
{
  double c = fabs(a.hi);
  if (! (c > 0.0) || ! isfinite(c) || ! isfinite(a.lo) || ! isfinite(a.e))
    return false;
  uint64_t bits, dbits;
  memcpy(&bits, &c, sizeof(bits));
  dbits = bits - 1;
  double gu, cd;
  double_bits_upper_gap(bits, &gu);
  memcpy(&cd, &dbits, sizeof(cd));
  double half = 0.5 * Min(gu, c - cd);
  if (! ((fabs(a.lo) + a.e) * DDB_UP < half))
    return false;
  *result = a.hi;
  return true;
}

/**
 * @brief Set @p result to the double nearest the bounded value @p a of
 * degrees in (0, 360), signed by @p sign, where #ddb_nearest_double decides
 * it, and return false otherwise
 */
static bool
ddb_degrees_nearest(DDBound a, double sign, double *result)
{
  double c;
  if (! (a.hi > 0.0 && a.hi < 360.0) || ! ddb_nearest_double(a, &c))
    return false;
  *result = sign * c;
  return true;
}

/**
 * @brief Set @p deg to the degrees offset + scale atan(n / d), the series
 * read to @p stop and every operation bounded where @p bounded holds, and
 * return false where the arc tangent cannot be kept: the placement
 * #atan_ratio_nearest_at rounds and #ddb_atan2_degrees_bound bounds
 */
static pg_attribute_always_inline bool
atan_ratio_degrees_placed(DdbAtanTables *tab, DDBound n, DDBound d,
  double scale, double offset, double stop, bool bounded, DDBound *deg)
{
  if (! atan_ratio_degrees_core(tab, n, d, stop, bounded, deg))
    return false;
  *deg = ddb_scale(*deg, scale);
  if (offset != 0.0)
  {
    DDBound k = ddb_of_double(offset);
    double e = deg->e;
    *deg = bounded ? ddb_add(k, *deg) : dd_add(k, *deg);
    if (! bounded)
      deg->e = e;
  }
  return true;
}

/**
 * @brief Set @p result to the double nearest @p sign times the degrees
 * offset + scale atan(n / d), the series read to @p stop and every
 * operation bounded where @p bounded holds, @p err added to the bound
 * otherwise, where that bound decides it, and return false where it cannot:
 * the step #ddb_atan_ratio_nearest and #dd_gnomonic_point_nearest share
 */
static pg_attribute_always_inline bool
atan_ratio_nearest_at(DdbAtanTables *tab, DDBound n, DDBound d,
  double scale, double offset, double sign, double stop, bool bounded,
  double err, double *result)
{
  DDBound deg;
  if (! atan_ratio_degrees_placed(tab, n, d, scale, offset, stop, bounded,
      &deg))
    return false;
  deg.e += err;
  return ddb_degrees_nearest(deg, sign, result);
}

/**
 * @brief Set @p result to the double nearest @p sign times the degrees
 * offset + scale atan(n / d), the true ratio in [0, 1], d positive, @p scale
 * 1, -1 or 2, where bounded pairs of doubles decide it, and return false
 * where they cannot
 * @details The series of the arctangent is read first to 2^-80 and, where
 * that bound leaves the degrees within it of a midpoint between two doubles,
 * again to 2^-112: the bound carried is rigorous at both, so the first
 * answers whenever it can and the second only where it must, as
 * #mercator_lat_nearest reads bounded pairs before its exact enclosure
 * (#atan_ratio_degrees_core, #ddb_degrees_nearest)
 */
static bool
ddb_atan_ratio_nearest(DDBound n, DDBound d, double scale, double offset,
  double sign, double *result)
{
  static const double stops[2] = { 0x1p-80, 0x1p-112 };
  DdbAtanTables *tab = atan_tables();
  for (int i = 0; i < 2; i++)
    if (atan_ratio_nearest_at(tab, n, d, scale, offset, sign, stops[i], true,
        0.0, result))
      return true;
  return false;
}

/**
 * @brief Set @p r to a bounded pair of an exact value and return true, or
 * false where its magnitude leaves the normal doubles
 * @details The three limbs at the top of the value, each read as two halves of
 * 32 bits, are doubles summed exactly into an expansion (#grow_expansion),
 * which #compress_expansion folds and #ddb_of_expansion reads as a pair: the
 * pair holds the value to `DDB_EPS` of it, plus the limbs below the three,
 * which lie below 2^-128 of it. It is kept inside the range where bounded
 * pairs of doubles hold their bounds, so that a wide value enters the first
 * tier (#DDBound)
 */
bool
ddb_of_wide(const DyadicWide *a, DDBound *r)
{
  if (a->sign == 0)
  {
    *r = ddb_of_double(0.0);
    return true;
  }
  double v = dyadic_wide_approx(a);
  if (! isfinite(v) || fabs(v) < 0x1p-900 || fabs(v) > 0x1p900)
    return false;
  int top = a->len - 1, low = Max(0, top - 2);
  double parts[6], tmp[6];
  /* The limbs below those read lie below 2^e of the least of them */
  double under = (low > 0) ? ldexp(1.0, a->exp + 64 * low) : 0.0;
  int plen = 0;
  for (int i = low; i <= top; i++)
  {
    int e = a->exp + 64 * i;
    for (int h = 0; h < 2; h++)
    {
      uint64 m = h ? (a->limb[i] >> 32) : (a->limb[i] & 0xffffffffu);
      if (m == 0)
        continue;
      /* A half whose least bit lies below the least double enters the bound
       * instead, below 2^32 of that bit */
      if (e + 32 * h < -1074)
        under += ldexp(1.0, e + 32 * h + 32) + 0x1p-1074;
      else
      {
        plen = grow_expansion(plen, parts,
          a->sign * ldexp((double) m, e + 32 * h), tmp);
        memcpy(parts, tmp, sizeof(double) * plen);
      }
    }
  }
  if (plen == 0)
    return false;
  ddb_of_expansion(tmp, compress_expansion(plen, parts, tmp), under, r);
  return true;
}

/**
 * @brief Return true where a convergent `h / k` of the continued fraction of
 * @p approx, `h > 0` and `0 < k <= qmax`, passes @p test, setting the first
 * one in @p p and @p q, in lowest terms
 * @details A rational `p / q` within 1 / (2 q^2) of a value is one of the
 * convergents of its continued fraction (Legendre), so a rational of a
 * denominator up to qmax that the value approximates closely enough is found
 * among them, each tested exactly by @p test
 * @param[in] approx The value, in [0, 1]
 * @param[in] qmax The largest denominator asked, below 2^31
 * @param[in] test The exact test of a convergent
 * @param[in] arg The operands of @p test
 * @param[out] p,q The convergent
 * @note The value lies in [0, 1] and qmax below 2^31, which keep every
 * convergent within int64
 */
bool
frac_convergent_find(long double approx, int64 qmax,
  bool (*test)(const void *arg, int64 h, int64 k), const void *arg,
  int64 *p, int64 *q)
{
  /* A value in [0, 1] keeps the numerator at most the denominator, so
   * neither overflows */
  if (! (approx >= 0.0L && approx <= 1.0L) || qmax < 1 || qmax > INT32_MAX)
    return false;
  long double x = approx;
  int64 h0 = 0, h1 = 1, k0 = 1, k1 = 0;
  for (int it = 0; it < 64; it++)
  {
    long double ai = floorl(x);
    /* A partial quotient past the bound makes the next denominator pass it,
     * so it is not formed */
    if (k1 > 0 && ai > (long double) (qmax - k0) / k1)
      break;
    if (ai > (long double) qmax)
      break;
    int64 a = llrintl(ai);
    int64 h = a * h1 + h0, k = a * k1 + k0;
    if (k > qmax)
      break;
    if (k > 0 && h > 0 && test(arg, h, k))
    {
      *p = h;
      *q = k;
      return true;
    }
    h0 = h1; h1 = h; k0 = k1; k1 = k;
    long double f = x - ai;
    if (f == 0.0L)
      break;
    x = 1.0L / f;
  }
  return false;
}

/* The operands of #wide_frac_is_convergent */
typedef struct
{
  DyadicWideArena *ar;  /**< The arena of the exact numbers */
  const WideFrac *t;    /**< The rational */
} WideFracConvergent;

/* True where the rational of @p arg is `h / k`, `t.p k = t.q h` exactly
 * (#dyadic_wide_product_cmp) */
static bool
wide_frac_is_convergent(const void *arg, int64 h, int64 k)
{
  const WideFracConvergent *c = (const WideFracConvergent *) arg;
  return dyadic_wide_product_cmp(c->ar, c->t->p, dyadic_wide_of_int64(c->ar,
    k), c->t->q, dyadic_wide_of_int64(c->ar, h)) == 0;
}

/**
 * @brief Return true where an exact rational is `p / q` with `0 < q <=
 * qmax`, setting @p p and @p q in lowest terms
 * @details Such a rational is one of the convergents of the continued
 * fraction of its value (#frac_convergent_find), read on @p approx, a value
 * close enough that the convergents up to qmax are those of the rational;
 * each is checked exactly (#wide_frac_is_convergent)
 * @param[in] ar The arena of the exact numbers
 * @param[in] t The rational, t.q > 0
 * @param[in] approx Its value, in [0, 1]
 * @param[in] qmax The largest denominator asked, below 2^31
 * @param[out] p,q The rational, where it is one
 */
bool
wide_frac_small_denominator(DyadicWideArena *ar, const WideFrac *t,
  long double approx, int64 qmax, int64 *p, int64 *q)
{
  WideFracConvergent c = {ar, t};
  return frac_convergent_find(approx, qmax, &wide_frac_is_convergent, &c, p,
    q);
}

/**
 * @brief Return the rational `p / q` of two integers, @p q positive
 * @param[in] ar The arena of the exact numbers
 * @param[in] p,q The two terms, @p q positive
 */
WideFrac
wide_frac_of_int64(DyadicWideArena *ar, int64 p, int64 q)
{
  assert(q > 0);
  return (WideFrac) {dyadic_wide_of_int64(ar, p), dyadic_wide_of_int64(ar, q)};
}

/**
 * @brief Return the rational `p / q` with its denominator made positive
 * @param[in] ar The arena of the exact numbers
 * @param[in] p,q The two terms, @p q not 0
 */
WideFrac
wide_frac_make(DyadicWideArena *ar, const DyadicWide *p, const DyadicWide *q)
{
  assert(q->sign != 0);
  WideFrac f = {p, q};
  if (q->sign < 0)
  {
    f.p = dyadic_wide_neg(ar, p);
    f.q = dyadic_wide_neg(ar, q);
  }
  return f;
}

/**
 * @brief Return the rational `(m + half) / d` of an offset in a segment of
 * duration @p d
 * @param[in] ar The arena of the exact numbers
 * @param[in] m,half The offset `m + half`, @p half 0 or 1/2
 * @param[in] d The duration, positive
 */
WideFrac
wide_frac_offset(DyadicWideArena *ar, int64 m, double half, int64 d)
{
  return (WideFrac) {dyadic_wide_add_double(ar, dyadic_wide_of_int64(ar, m),
    half, 1), dyadic_wide_of_int64(ar, d)};
}

/**
 * @brief Return a rational as a double, read from the fraction and the
 * exponent of each of its terms so that neither overflows where their
 * quotient does not
 * @param[in] x The rational, its denominator positive
 */
double
wide_frac_approx(const WideFrac *x)
{
  int ep, eq;
  double mp = dyadic_wide_frexp(x->p, &ep), mq = dyadic_wide_frexp(x->q, &eq);
  return x->p->sign * ldexp(mp / mq, ep - eq);
}

/**
 * @brief Reduce the degrees of atan2(y, x) of two bounded values to one arc
 * tangent of a ratio below 1, `sign (offset + scale atan(n / d))`, and return
 * false where bounded pairs of doubles cannot decide the reduction
 * @details atan2(|y|, x) is the degrees of atan(|y| / |x|), or 180 less them
 * for a negative x, where |y| < |x|, and 90 less or plus those of
 * atan(|x| / |y|) otherwise; the signs of x and y and the side of |y|
 * against |x| must be decided, an exact zero deciding them. It is the one
 * reduction #ddb_atan2_degrees_nearest rounds and #ddb_atan2_degrees_bound
 * bounds
 */
static bool
ddb_atan2_degrees_reduce(DDBound Y, DDBound X, DDBound *n, DDBound *d,
  double *scale, double *offset, double *sign)
{
  /* A sign of 0 is decided where the value is exactly 0: x = 0 places the
   * angle at 90 degrees and y = 0 at 0 or 180, a ratio of 0 below, and
   * |x| = |y| exactly is a ratio of 1; only a sign the bounds leave open
   * refuses */
  int sy = ddb_sign(Y), sx = ddb_sign(X);
  if ((sy == 0 && ! ddb_is_zero(Y)) || (sx == 0 && ! ddb_is_zero(X)) ||
      (sy == 0 && sx == 0))
    return false;
  X = ddb_abs(X);
  Y = ddb_abs(Y);
  DDBound gap = ddb_sub(X, Y);
  int side = ddb_sign(gap);
  if (side == 0 && ! ddb_is_zero(gap))
    return false;
  if (side == 0)
    side = 1;
  *sign = sy < 0 ? -1.0 : 1.0;
  if (side > 0)
  {
    *n = Y;
    *d = X;
    *scale = sx < 0 ? -1.0 : 1.0;
    *offset = sx < 0 ? 180.0 : 0.0;
  }
  else
  {
    *n = X;
    *d = Y;
    *scale = sx < 0 ? 1.0 : -1.0;
    *offset = 90.0;
  }
  return true;
}

/**
 * @brief Set @p result to the double nearest the degrees of atan2(y, x) of
 * two bounded values, the longitude of a vector, where bounded pairs of
 * doubles decide it, and return false where they cannot
 * @details The reduction of #ddb_atan2_degrees_reduce, rounded by
 * #ddb_atan_ratio_nearest
 */
static bool
ddb_atan2_degrees_nearest(DDBound Y, DDBound X, double *result)
{
  DDBound n, d;
  double scale, offset, sign;
  if (! ddb_atan2_degrees_reduce(Y, X, &n, &d, &scale, &offset, &sign))
    return false;
  return ddb_atan_ratio_nearest(n, d, scale, offset, sign, result);
}

/**
 * @brief Set @p deg to a bound on the degrees of atan2(y, x) of two bounded
 * values, and return false where bounded pairs of doubles cannot keep it
 * @details The reduction of #ddb_atan2_degrees_reduce, its arc tangent placed
 * by #atan_ratio_degrees_placed read to 2^-112: the bound that
 * #ddb_atan2_degrees_nearest rounds to a double
 */
bool
ddb_atan2_degrees_bound(DDBound Y, DDBound X, DDBound *deg)
{
  DDBound n, d, placed;
  double scale, offset, sign;
  if (! ddb_atan2_degrees_reduce(Y, X, &n, &d, &scale, &offset, &sign) ||
      ! atan_ratio_degrees_placed(atan_tables(), n, d, scale, offset,
        0x1p-112, true, &placed))
    return false;
  *deg = ddb_mul(ddb_of_double(sign), placed);
  return true;
}

/**
 * @brief Set @p result to the double nearest the degrees of
 * atan2(z, sqrt(x^2 + y^2)) of three bounded values, the latitude of a
 * vector, where bounded pairs of doubles decide it, and return false where
 * they cannot
 * @details With r = sqrt(x^2 + y^2), atan2(|z|, r) is the degrees of
 * atan(|z| / r) where |z| < r and 90 less those of atan(r / |z|) where |z|
 * > r, the side read from the sign of z^2 - r^2, which must be decided, as
 * must the sign of z (#ddb_atan_ratio_nearest)
 */
static bool
ddb_lat_degrees_nearest(DDBound X, DDBound Y, DDBound Z, double *result)
{
  int sz = ddb_sign(Z);
  if (sz == 0)
    return false;
  DDBound r;
  Z = ddb_abs(Z);
  DDBound rr = ddb_add(ddb_mul(X, X), ddb_mul(Y, Y));
  int side = ddb_sign(ddb_sub(ddb_mul(Z, Z), rr));
  if (side == 0 || ! ddb_sqrt(rr, &r))
    return false;
  double sign = sz > 0 ? 1.0 : -1.0;
  return side < 0 ? ddb_atan_ratio_nearest(Z, r, 1.0, 0.0, sign, result) :
    ddb_atan_ratio_nearest(r, Z, -1.0, 90.0, sign, result);
}

/**
 * @brief Set @p result to the double nearest the longitude in degrees of the
 * vector of integers @p v, atan2(y, x), x and y not 0, where bounded pairs
 * of doubles decide it, and return false where they cannot
 * (#ddb_atan2_degrees_nearest)
 */
bool
ddb_vector_lon_nearest(const int64 *v, double *result)
{
  DDBound X, Y;
  if (v[0] == 0 || v[1] == 0 || ! ddb_set_int64(v[0], &X) ||
      ! ddb_set_int64(v[1], &Y))
    return false;
  return ddb_atan2_degrees_nearest(Y, X, result);
}

/**
 * @brief Set @p result to the double nearest the longitude in degrees of the
 * point of doubles (@p x, @p y), atan2(y, x), x and y not 0, where bounded
 * pairs of doubles decide it, and return false where they cannot
 * @details The double sibling of #ddb_vector_lon_nearest: a double is a
 * bounded pair holding itself exactly, kept inside the range where bounded
 * pairs hold their bounds, as #ddb_of_wide keeps a wide value
 * (#ddb_atan2_degrees_nearest)
 */
bool
ddb_point_lon_nearest(double x, double y, double *result)
{
  double ax = fabs(x), ay = fabs(y);
  if (! (ax >= 0x1p-900 && ax <= 0x1p900 && ay >= 0x1p-900 &&
      ay <= 0x1p900))
    return false;
  DDBound X = ddb_of_double(x), Y = ddb_of_double(y);
  return ddb_atan2_degrees_nearest(Y, X, result);
}

/**
 * @brief Set @p result to the double nearest the latitude in degrees of the
 * vector of integers @p v, atan2(z, sqrt(x^2 + y^2)), z and x^2 + y^2 not 0,
 * where bounded pairs of doubles decide it, and return false where they
 * cannot (#ddb_lat_degrees_nearest)
 */
bool
ddb_vector_lat_nearest(const int64 *v, double *result)
{
  DDBound X, Y, Z;
  if (v[2] == 0 || ! ddb_set_int64(v[0], &X) || ! ddb_set_int64(v[1], &Y) ||
      ! ddb_set_int64(v[2], &Z))
    return false;
  return ddb_lat_degrees_nearest(X, Y, Z, result);
}

/**
 * @brief Set @p result to the double nearest the latitude in degrees of the
 * row @p r of the Web Mercator grid, atan(sinh(pi r)), 0 < |r| <= 1, where
 * bounded pairs of doubles decide it, and return false where they cannot
 * @details The latitude is 2 atan(tanh(t / 2)) for t = pi |r|, and
 * tanh(t / 2) = m / (m + 2) for m = e^t - 1, which keeps its relative
 * accuracy as t nears 0: m is the series of e^(t/8) - 1, every term positive
 * and the rest below the last term read, then three doublings of the angle,
 * m (2 + m) each (#ddb_atan_ratio_nearest)
 */
bool
ddb_mercator_lat_nearest(double r, double *result)
{
  double ar = fabs(r);
  if (! (ar > 0x1p-900 && ar <= 1.0))
    return false;
  DDBound pi, x, two, m, p;
  pi = ddb_pi();
  x = ddb_of_double(ar / 8.0);
  /* u = pi |r| / 8, below 1/2 */
  DDBound u = ddb_mul(pi, x);
  two = ddb_of_double(2.0);
  m = p = u;
  bool done = false;
  for (int k = 2; k < 60 && ! done; k++)
  {
    p = ddb_div_int(ddb_mul(p, u), k);
    m = ddb_add(m, p);
    double pmag = ddb_mag_up(p);
    if (pmag < 0x1p-112 * ddb_low(m))
    {
      /* The terms left are positive and each at most a quarter of the one
       * before, so they sum to less than this one */
      m.e = (m.e + pmag) * DDB_UP;
      done = true;
    }
  }
  if (! done)
    return false;
  for (int i = 0; i < 3; i++)
    m = ddb_mul(m, ddb_add(two, m));
  return ddb_atan_ratio_nearest(m, ddb_add(m, two), 2.0, 0.0,
    r > 0 ? 1.0 : -1.0, result);
}

/**
 * @brief Return the value Q^deg p(P / Q) of the polynomial @p p at
 * @p x = P / Q, Q > 0, read by Horner's rule on the homogeneous form, Q
 * being 1 where @p x holds no denominator
 * @details The value lies in @p ar, which the caller releases
 */
const DyadicWide *
wide_poly_value_at(DyadicWideArena *ar, const WidePoly *p, const WideFrac *x)
{
  if (p->deg < 0)
    return dyadic_wide_of_double(ar, 0.0);
  const DyadicWide *v = p->c[p->deg], *qk = x->q;
  for (int i = p->deg - 1; i >= 0; i--)
  {
    v = dyadic_wide_add(ar, dyadic_wide_mul(ar, v, x->p),
      qk ? dyadic_wide_mul(ar, p->c[i], qk) : p->c[i]);
    if (qk && i > 0)
      qk = dyadic_wide_mul(ar, qk, x->q);
  }
  return v;
}

/**
 * @brief Return the sign of the polynomial @p p at @p x = P / Q, Q > 0:
 * that of Q^deg p(P / Q) (#wide_poly_value_at)
 * @details The quadratic of #dwithin_grid_set read to the fourth degree is
 * read at a fraction of a segment, and the quartic of #EcefFoot at a dyadic
 */
int
wide_poly_sign_at(DyadicWideArena *ar, const WidePoly *p, const WideFrac *x)
{
  if (p->deg < 0)
    return 0;
  DyadicWideMark m = dyadic_wide_arena_mark(ar);
  int sign = wide_poly_value_at(ar, p, x)->sign;
  dyadic_wide_arena_release(ar, m);
  return sign;
}

/**
 * @brief Set @p f to the quartic of the foot of the normal from the point
 * (@p x, @p y, @p z) to the ellipsoid of semi-major axis @p a and squared
 * eccentricity @p e2, 0 <= e2 < 1/2, its bracket [|z|, |z| + a]
 * @details f(|z|) = -a^2 e^4 z^2 <= 0, and at w = |z| + a,
 * f(w) >= a^2 w^2 (1 - e^2 - e^4) > 0 for e^2 < 1/2; on a sphere the root is
 * |z| itself, the bracket [|z|, |z|]
 */
void
ecef_foot_init(DyadicWideArena *ar, double x, double y, double z, double a,
  double e2, EcefFoot *f)
{
  assert(e2 >= 0.0 && e2 < 0.5);
  f->ar = ar;
  const DyadicWide *X = dyadic_wide_of_double(ar, x);
  const DyadicWide *Y = dyadic_wide_of_double(ar, y);
  f->p2 = dyadic_wide_add_signed(ar, dyadic_wide_mul(ar, X, X), 1,
    dyadic_wide_mul(ar, Y, Y), 1);
  f->z = dyadic_wide_of_double(ar, fabs(z));
  const DyadicWide *E = dyadic_wide_of_double(ar, e2);
  f->k = dyadic_wide_add_signed(ar, dyadic_wide_of_double(ar, 1.0), 1, E, -1);
  const DyadicWide *ae = dyadic_wide_mul(ar, dyadic_wide_of_double(ar, a), E);
  f->a2e4 = dyadic_wide_mul(ar, ae, ae);
  /* (w - |z|)^2 (p^2 + k w^2) - a^2 e^4 w^2 = k w^4 - 2 |z| k w^3 +
   * (p^2 + k z^2 - a^2 e^4) w^2 - 2 |z| p^2 w + z^2 p^2 */
  const DyadicWide *z2 = dyadic_wide_mul(ar, f->z, f->z);
  const DyadicWide *two = dyadic_wide_of_double(ar, 2.0);
  f->quartic.deg = 4;
  f->quartic.c[0] = dyadic_wide_mul(ar, z2, f->p2);
  f->quartic.c[1] = dyadic_wide_signed(ar, dyadic_wide_mul(ar, two,
    dyadic_wide_mul(ar, f->z, f->p2)), -1);
  f->quartic.c[2] = dyadic_wide_add_signed(ar, dyadic_wide_add_signed(ar,
    f->p2, 1, dyadic_wide_mul(ar, f->k, z2), 1), 1, f->a2e4, -1);
  f->quartic.c[3] = dyadic_wide_signed(ar, dyadic_wide_mul(ar, two,
    dyadic_wide_mul(ar, f->z, f->k)), -1);
  f->quartic.c[4] = f->k;
  f->newton = true;
  f->lo = f->z;
  f->hi = e2 == 0.0 ? f->z :
    dyadic_wide_add_signed(ar, f->z, 1, dyadic_wide_of_double(ar, a), 1);
}

/**
 * @brief Return the sign of the quartic of the foot @p f at @p w, read
 * exactly (#wide_poly_sign_at)
 */
int
ecef_foot_sign(EcefFoot *f, const DyadicWide *w)
{
  WideFrac x = {w, NULL};
  return wide_poly_sign_at(f->ar, &f->quartic, &x);
}

/**
 * @brief Return the quartic of the foot (w - |z|)^2 (p^2 + k w^2) -
 * a^2 e^4 w^2 at @p W in bounded pairs of doubles, @p P2 being p^2, @p K
 * being k = 1 - e^2, @p C being a^2 e^4 and @p Z being |z|
 */
static DDBound
ecef_foot_ddb_value(DDBound P2, DDBound K, DDBound C, DDBound Z, DDBound W)
{
  DDBound D = ddb_sub(W, Z), W2 = ddb_mul(W, W);
  DDBound T = ddb_add(P2, ddb_mul(K, W2));
  return ddb_sub(ddb_mul(ddb_mul(D, D), T), ddb_mul(C, W2));
}

/**
 * @brief Return the derivative of the quartic of the foot,
 * 2 ((w - |z|) (p^2 + k w^2) + k w (w - |z|)^2 - a^2 e^4 w), at @p W in
 * bounded pairs of doubles, its arguments those of #ecef_foot_ddb_value
 */
static DDBound
ecef_foot_ddb_slope(DDBound P2, DDBound K, DDBound C, DDBound Z, DDBound W)
{
  DDBound D = ddb_sub(W, Z);
  DDBound T = ddb_add(P2, ddb_mul(K, ddb_mul(W, W)));
  return ddb_scale(ddb_sub(ddb_add(ddb_mul(D, T),
    ddb_mul(ddb_mul(ddb_mul(D, D), K), W)), ddb_mul(C, W)), 2.0);
}

/**
 * @brief Return the sign of the quartic of the foot at @p W, a pair of
 * doubles held exactly, where its evaluation in bounded pairs of doubles
 * decides it, 0 for an exact zero, and 2 where the bound cannot tell
 * @details The quartic is read in its factored form
 * (w - |z|)^2 (p^2 + k w^2) - a^2 e^4 w^2, whose two terms are equal at the
 * root, so a point of the bracket of #ddb_ecef_lat_nearest, 2^-90 |w| from
 * it, leaves the value far above the bound of the pairs; #ecef_foot_sign
 * reads it exactly where it cannot tell
 * (#ecef_foot_ddb_value), its arguments those of it
 */
static int
ecef_foot_sign_filter(DDBound P2, DDBound K, DDBound C, DDBound Z, DDBound W)
{
  return ddb_sign_known(ecef_foot_ddb_value(P2, K, C, Z, W));
}

/**
 * @brief Narrow the bracket of the root of the foot @p f: halve it, then
 * narrow it by a Newton step from its midpoint
 * @details The value of the quartic at the midpoint m is read exactly: its
 * sign halves the bracket, and the step s = f(m) / f'(m) is read in doubles
 * from it. The root lies within about s^2 f'' / (2 f') of m - s, so the
 * bracket about m - s of half-width twice that, and 2^-40 of the step for
 * the rounding of the doubles, holds it where the quartic is negative at
 * its lower end and positive at its upper end, read exactly, as the quartic
 * rises through its unique root past |z|. An end read on the wrong side of
 * the root still bounds it, and the next narrowing then only halves, so each
 * narrowing at least halves the bracket.
 */
void
ecef_foot_narrow(EcefFoot *f)
{
  DyadicWideArena *ar = f->ar;
  const DyadicWide *mid = dyadic_wide_mid(ar, f->lo, f->hi);
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  WideFrac x = {mid, NULL};
  const DyadicWide *v = wide_poly_value_at(ar, &f->quartic, &x);
  int vs = v->sign;
  double fv = dyadic_wide_approx(v);
  /* The midpoint as a pair of doubles, and |z|, a double, held exactly */
  double m = dyadic_wide_approx(mid);
  double ml = dyadic_wide_approx(dyadic_wide_add_signed(ar, mid, 1,
    dyadic_wide_of_double(ar, m), -1));
  double z = dyadic_wide_approx(f->z);
  double d = dyadic_wide_approx(dyadic_wide_add_signed(ar, mid, 1, f->z, -1));
  double p2 = dyadic_wide_approx(f->p2), k = dyadic_wide_approx(f->k);
  double c = dyadic_wide_approx(f->a2e4);
  dyadic_wide_arena_release(ar, mark);
  if (vs <= 0)
    f->lo = mid;
  if (vs >= 0)
    f->hi = mid;
  if (vs == 0)
    return;
  if (! f->newton)
  {
    f->newton = true;
    return;
  }
  DDBound P2 = ddb_of_double(p2), K = ddb_of_double(k), C = ddb_of_double(c);
  DDBound M = {m, ml, 0.0}, Z = ddb_of_double(z);
  double fp = ecef_foot_ddb_slope(P2, K, C, Z, M).hi;
  double fpp = 2.0 * (p2 + k * m * m) + 8.0 * k * m * d + 2.0 * k * d * d -
    2.0 * c;
  double step = fv / fp;
  double eps = fabs(step) * 0x1p-40 + step * step * fabs(fpp / fp);
  if (! (fp > 0.0) || ! isfinite(step) || ! (eps > 0.0))
    return;
  const DyadicWide *n = dyadic_wide_add_signed(ar, mid, 1,
    dyadic_wide_of_double(ar, step), -1);
  const DyadicWide *e = dyadic_wide_of_double(ar, eps);
  const DyadicWide *lo = dyadic_wide_add_signed(ar, n, 1, e, -1);
  const DyadicWide *hi = dyadic_wide_add_signed(ar, n, 1, e, 1);
  if (dyadic_wide_cmp(lo, f->lo) > 0 && dyadic_wide_cmp(lo, f->hi) < 0)
  {
    int s = ecef_foot_sign(f, lo);
    if (s <= 0)
      f->lo = lo;
    if (s >= 0)
    {
      f->hi = lo;
      f->newton = s == 0;
      return;
    }
  }
  if (dyadic_wide_cmp(hi, f->lo) > 0 && dyadic_wide_cmp(hi, f->hi) < 0)
  {
    int s = ecef_foot_sign(f, hi);
    if (s >= 0)
      f->hi = hi;
    if (s <= 0)
    {
      f->lo = hi;
      f->newton = s == 0;
    }
  }
}

/**
 * @brief Set @p result to the double nearest the geodetic latitude in degrees
 * of the point (@p x, @p y, @p z) on the ellipsoid of the foot @p f, where
 * bounded pairs of doubles decide it, and return false where they cannot
 * @details The root w of the quartic of @p f is found by Newton's method,
 * in long doubles from |z| / (1 - e^2), the root of a point on the
 * ellipsoid, then in pairs of doubles, and the bracket
 * [w - |w| 2^-90, w + |w| 2^-90], its ends rounded to pairs of doubles, is
 * proved to lie past |z| and to hold a rising root of the quartic by its
 * sign at both ends, read in bounded pairs (#ecef_foot_sign_filter) or
 * exactly where they cannot tell, so the one root of #EcefFoot, which the
 * bracket of @p f then holds; a Newton step that lands on another root of
 * the quartic fails that proof. The latitude is atan2(w, p), w signed as z,
 * rounded as the latitude of a vector
 * (#ddb_lat_degrees_nearest, the rounder of #ddb_vector_lat_nearest).
 * z is not 0, nor are both x and y.
 */
bool
ddb_ecef_lat_nearest(EcefFoot *f, double x, double y, double z, double a,
  double e2, double *result)
{
  double ax = fabs(x), ay = fabs(y), az = fabs(z);
  /* Each coordinate 0 or inside the range where pairs hold their bounds */
  if (! ((ax == 0.0 || (ax >= 0x1p-400 && ax <= 0x1p400)) &&
      (ay == 0.0 || (ay >= 0x1p-400 && ay <= 0x1p400)) &&
      az >= 0x1p-400 && az <= 0x1p400))
    return false;
  DDBound W;
  if (e2 == 0.0)
    W = ddb_of_double(az);
  else
  {
    long double p2 = (long double) x * x + (long double) y * y;
    long double k = 1.0L - (long double) e2;
    long double ae = (long double) a * e2, c = ae * ae;
    long double w = az / k;
    for (int i = 0; i < 8; i++)
    {
      long double d = w - az, t = p2 + k * w * w;
      long double fw = d * d * t - c * w * w;
      long double fp = 2.0L * d * t + 2.0L * d * d * k * w - 2.0L * c * w;
      if (fp == 0.0L)
        return false;
      w -= fw / fp;
    }
    DDBound X = ddb_of_double(x), Y = ddb_of_double(y), Z = ddb_of_double(az);
    DDBound one = ddb_of_double(1.0), E = ddb_of_double(e2),
      A = ddb_of_double(a);
    DDBound P2 = ddb_add(ddb_mul(X, X), ddb_mul(Y, Y));
    DDBound K = ddb_sub(one, E);
    DDBound AE = ddb_mul(A, E), C = ddb_mul(AE, AE);
    W.hi = (double) w;
    W.lo = (double) (w - (long double) W.hi);
    W.e = 0.0;
    for (int i = 0; i < 2; i++)
    {
      DDBound FW = ecef_foot_ddb_value(P2, K, C, Z, W);
      DDBound FP = ecef_foot_ddb_slope(P2, K, C, Z, W);
      DDBound step;
      if (! ddb_div(FW, FP, &step))
        return false;
      W = ddb_mid(ddb_sub(W, step));
    }
    /* The bracket, its ends each a pair of doubles held exactly, proved by
     * the sign of the quartic at both ends */
    double delta = ldexp(fabs(W.hi), -90);
    DDBound L, H;
    two_sum(W.hi, W.lo - delta, &L.hi, &L.lo);
    two_sum(W.hi, W.lo + delta, &H.hi, &H.lo);
    L.e = H.e = 0.0;
    DyadicWideArena *ar = f->ar;
    const DyadicWide *lo = dyadic_wide_add_signed(ar,
      dyadic_wide_of_double(ar, L.hi), 1, dyadic_wide_of_double(ar, L.lo), 1);
    const DyadicWide *hi = dyadic_wide_add_signed(ar,
      dyadic_wide_of_double(ar, H.hi), 1, dyadic_wide_of_double(ar, H.lo), 1);
    /* Past |z|, where the root is unique, and rising through it */
    if (dyadic_wide_cmp(lo, f->z) <= 0)
      return false;
    int slo = ecef_foot_sign_filter(P2, K, C, Z, L);
    if (slo == 2)
      slo = ecef_foot_sign(f, lo);
    if (slo >= 0)
      return false;
    int shi = ecef_foot_sign_filter(P2, K, C, Z, H);
    if (shi == 2)
      shi = ecef_foot_sign(f, hi);
    if (shi <= 0)
      return false;
    /* W.lo -+ delta is rounded once, so each end lies within
     * 2^-53 (|W.lo| + delta) of W -+ delta */
    delta = delta * (1.0 + 0x1p-50) + fabs(W.lo) * 0x1p-50;
    f->lo = lo;
    f->hi = hi;
    W.e = delta;
  }
  if (z < 0.0)
    W = ddb_neg(W);
  DDBound X = ddb_of_double(x), Y = ddb_of_double(y);
  return ddb_lat_degrees_nearest(X, Y, W, result);
}

/**
 * @brief Set @p r to a bounded value holding every value of the dyadic range
 * [@p lo, @p hi], its middle with half its width added to its bound, and
 * return true, or false outside the range of #ddb_of_wide
 */
bool
ddb_of_wide_range(const DyadicWide *lo, const DyadicWide *hi, DDBound *r)
{
  DDBound l, h;
  if (! ddb_of_wide(lo, &l) || ! ddb_of_wide(hi, &h))
    return false;
  DDBound m = ddb_scale(ddb_add(l, h), 0.5);
  m.e = (m.e + 0.5 * ddb_mag_up(ddb_sub(h, l))) * DDB_UP;
  *r = m;
  return true;
}

/**
 * @brief Set @p result to the double nearest the height in metres of the
 * point of height coordinate @p z above the ellipsoid of the foot @p f, of
 * semi-major axis @p a and squared eccentricity @p e2 > 0, and return true,
 * or false where the bounds left at the finest bracket cannot tell
 * @details With w the root of the quartic of @p f and k = 1 - e^2, the foot
 * lies at the latitude atan2(w, p), where the prime vertical radius is
 * N = (w - |z|) sqrt(p^2 + w^2) / (e^2 w) (w - |z| = e^2 N sin(lat)), so
 * h = sqrt(p^2 + w^2) - N = (|z| - k w) sqrt(p^2 + w^2) / (e^2 w). The
 * difference |z| - k w, where the cancellation lies, is read exactly at both
 * ends of the bracket, narrowed (#ecef_foot_narrow) until it lies clear of 0
 * and within 2^-64 of itself; the rest is bounded in pairs of doubles
 * (#ddb_nearest_double). The height is 0 exactly where the point lies on
 * the ellipsoid, p^2 k + z^2 = a^2 k, read exactly. z is not 0.
 */
bool
ddb_ecef_h_nearest(EcefFoot *f, double z, double a, double e2,
  double *result)
{
  assert(e2 > 0.0 && z != 0.0);
  DyadicWideArena *ar = f->ar;
  /* On the ellipsoid: p^2 k + z^2 = a^2 k */
  const DyadicWide *Z = dyadic_wide_of_double(ar, z);
  const DyadicWide *A = dyadic_wide_of_double(ar, a);
  const DyadicWide *lhs = dyadic_wide_add_signed(ar, dyadic_wide_mul(ar, f->p2,
    f->k), 1, dyadic_wide_mul(ar, Z, Z), 1);
  const DyadicWide *rhs = dyadic_wide_mul(ar, dyadic_wide_mul(ar, A, A), f->k);
  if (dyadic_wide_cmp(lhs, rhs) == 0)
  {
    *result = 0.0;
    return true;
  }
  /* The bracket halved until |z| - k w lies clear of 0 and within 2^-64 of
   * itself, which ends as the difference at the root is not 0 */
  const DyadicWide *dlo, *dhi;
  for (int i = 0; ; i++)
  {
    if (i > 4000)
      return false;
    dlo = dyadic_wide_add_signed(ar, f->z, 1, dyadic_wide_mul(ar, f->k,
      f->hi), -1);
    dhi = dyadic_wide_add_signed(ar, f->z, 1, dyadic_wide_mul(ar, f->k,
      f->lo), -1);
    if (dlo->sign != 0 && dlo->sign == dhi->sign)
    {
      DyadicWideMark mark = dyadic_wide_arena_mark(ar);
      const DyadicWide *width = dyadic_wide_add_signed(ar, dhi, 1, dlo, -1);
      DyadicWide *t = dyadic_wide_signed(ar, dlo->sign > 0 ? dlo : dhi,
        dlo->sign);
      dyadic_wide_ldexp(t, -64);
      bool narrow = dyadic_wide_cmp(width, t) <= 0;
      dyadic_wide_arena_release(ar, mark);
      if (narrow)
        break;
    }
    ecef_foot_narrow(f);
  }
  /* p^2 + w^2 read exactly at both ends of the bracket, w^2 holding it in
   * the range of bounded pairs however small p is */
  const DyadicWide *slo = dyadic_wide_add_signed(ar, f->p2, 1,
    dyadic_wide_mul(ar, f->lo, f->lo), 1);
  const DyadicWide *shi = dyadic_wide_add_signed(ar, f->p2, 1,
    dyadic_wide_mul(ar, f->hi, f->hi), 1);
  DDBound D, W, E = ddb_of_double(e2), S2, S, Q;
  if (! ddb_of_wide_range(dlo, dhi, &D) ||
      ! ddb_of_wide_range(f->lo, f->hi, &W) ||
      ! ddb_of_wide_range(slo, shi, &S2) || ! ddb_sqrt(S2, &S) ||
      ! ddb_div(S, ddb_mul(E, W), &Q))
    return false;
  return ddb_nearest_double(ddb_mul(D, Q), result);
}

/**
 * @brief Set @p result to the double nearest p - a, p = sqrt(@p p2), the
 * height of a point of the equatorial plane, or of any point over a sphere
 * of radius @p a with @p p2 its squared distance to the centre, and return
 * true, or false where bounded pairs cannot tell
 * @details p - a = (p^2 - a^2) / (p + a), the numerator exact
 */
bool
ddb_radial_h_nearest(DyadicWideArena *ar, const DyadicWide *p2, double a,
  double *result)
{
  const DyadicWide *A = dyadic_wide_of_double(ar, a);
  const DyadicWide *num = dyadic_wide_add_signed(ar, p2, 1,
    dyadic_wide_mul(ar, A, A), -1);
  if (num->sign == 0)
  {
    *result = 0.0;
    return true;
  }
  DDBound N, P2, P, Ad = ddb_of_double(a), H;
  if (! ddb_of_wide(num, &N) || ! ddb_of_wide(p2, &P2) ||
      ! ddb_sqrt(P2, &P) || ! ddb_div(N, ddb_add(P, Ad), &H))
    return false;
  return ddb_nearest_double(H, result);
}

/**
 * @brief Set @p r to the bounded value of a decimal literal and return true,
 * or false where the bounds do not allow it
 * @details Its digits are summed in pairs of doubles and divided by the power
 * of ten, both exact while below 2^106 and bounded beyond (#ddb_div)
 */
static bool
ddb_of_decimal(const char *s, DDBound *r)
{
  bool neg = (*s == '-');
  if (*s == '-' || *s == '+')
    s++;
  DDBound acc = ddb_of_double(0.0), ten = ddb_of_double(10.0);
  int q = -1;
  for (; *s; s++)
  {
    if (*s == '.')
    {
      q = 0;
      continue;
    }
    DDBound d = ddb_of_double(*s - '0');
    acc = ddb_add(ddb_mul(acc, ten), d);
    if (q >= 0)
      q++;
  }
  q = Max(q, 0);
  DDBound p = ddb_of_double(1.0);
  for (int i = 0; i < q; i++)
    p = ddb_mul(p, ten);
  if (! ddb_div(acc, p, r))
    return false;
  if (neg)
    *r = ddb_neg(*r);
  return true;
}

/**
 * @brief Set @p s and @p c to the sine and the cosine of the bounded angle
 * @p x in radians, |x| below 10^6, and return true, or false where the bound
 * does not allow it, the twin of #atan_ratio_degrees_core
 * @details The angle less the multiple k pi / 2 its double is nearest, pi
 * read as #DDB_PI_HI + #DDB_PI_LO within #DDB_PI_ERR, lies within pi / 4 and
 * a little more; there the series of the sine and the cosine alternate with
 * decreasing terms, so the rest of each lies within the last term read, and
 * the quadrant k mod 4 turns them back
 */
bool
ddb_sincos(DDBound x, DDBound *s, DDBound *c)
{
  if (! isfinite(x.hi) || fabs(x.hi) > 1.0e6)
    return false;
  int64 kq = llrint(x.hi / M_PI_2);
  DDBound half = ddb_scale(ddb_pi(), 0.5);
  DDBound K = ddb_of_double((double) kq);
  DDBound y = ddb_sub(x, ddb_mul(K, half));
  if (! (fabs(y.hi) < 0.8))
    return false;
  DDBound y2 = ddb_mul(y, y);
  DDBound ps = y, pc = ddb_of_double(1.0), ss = y, cc = pc;
  bool done = false;
  for (int n = 1; n < 30 && ! done; n++)
  {
    ps = ddb_div_int(ddb_mul(ps, y2), (2 * n) * (2 * n + 1));
    pc = ddb_div_int(ddb_mul(pc, y2), (2 * n - 1) * (2 * n));
    ss = (n % 2) ? ddb_sub(ss, ps) : ddb_add(ss, ps);
    cc = (n % 2) ? ddb_sub(cc, pc) : ddb_add(cc, pc);
    double ms = ddb_mag_up(ps), mc = ddb_mag_up(pc);
    if (ms < 0x1p-112 && mc < 0x1p-112)
    {
      ss.e = (ss.e + ms) * DDB_UP;
      cc.e = (cc.e + mc) * DDB_UP;
      done = true;
    }
  }
  if (! done)
    return false;
  DDBound nss = ddb_neg(ss), ncc = ddb_neg(cc);
  switch (((kq % 4) + 4) % 4)
  {
    case 0: *s = ss; *c = cc; break;
    case 1: *s = cc; *c = nss; break;
    case 2: *s = nss; *c = ncc; break;
    default: *s = ncc; *c = ss; break;
  }
  return true;
}

/**
 * @brief Set @p s and @p c to the sine and the cosine of the bounded angle
 * @p deg in degrees times @p num / @p den, and return true, or false where
 * the bound does not allow it (#ddb_sincos)
 * @param[in] deg The angle, in degrees
 * @param[in] num,den The fraction, den positive
 */
bool
ddb_sincos_degrees_fraction(DDBound deg, int num, int den, DDBound *s,
  DDBound *c)
{
  if (den <= 0 || den > INT_MAX / 180)
    return false;
  DDBound pi = ddb_pi();
  DDBound k = ddb_of_double((double) num);
  return ddb_sincos(ddb_div_int(ddb_mul(ddb_mul(deg, k), pi), 180 * den), s,
    c);
}

/** @brief Number of resolutions whose gnomonic scale a face keeps */
#define DDB_GNOMONIC_RES 16

/** @brief The constants of a face of an icosahedral gnomonic grid in
 * bounded pairs of doubles: the center c, the unnormalized north at it n,
 * n x c, |n|, |n| c, the sine and the cosine of the azimuth of the first axis
 * less the turn of the angle, the gnomonic length of the unit, sqrt 3 and
 * sqrt 7, and the scale k of each resolution, on the grid of the resolution
 * and on its substrate, stated where first read (#ddb_gnomonic_scale) */
typedef struct
{
  const char *center[3], *axis, *rotation, *gnomonic;  /**< Its literals */
  DDBound c[3], n[3], nc[3], nnc[3], nn, sa, ca, G, s3, s7;
  double fe;  /**< The largest bound of c, n, n x c, |n| c, |n|, sin, cos */
  DDBound k[DDB_GNOMONIC_RES][2];
  bool kset[DDB_GNOMONIC_RES][2];
} DdbGnomonicFace;

/** @brief Number of faces whose constants a thread keeps: the 20 faces of
 * the icosahedron, each with and without the turn of a Class III center */
#define DDB_GNOMONIC_FACES 48

/** @brief The constants of the faces read last, per thread, their number
 * and the next one to replace, as #MEOS_H3_BOX keeps the box of the cell
 * read last: every point of a face reads the same ones; in one structure, so
 * that a lookup reads its address once */
typedef struct
{
  DdbGnomonicFace face[DDB_GNOMONIC_FACES];
  int count, next;
} DdbFaceCache;
static MEOS_TLS DdbFaceCache MEOS_DDB_FACE;

/* Whether two literals are the same, by their address or their text, NULL
 * only for NULL */
static bool
ddb_same_literal(const char *a, const char *b)
{
  if (a == b)
    return true;
  return a != NULL && b != NULL && strcmp(a, b) == 0;
}

/**
 * @brief Return the constants of the face of the point @p p, read once per
 * thread (#DdbGnomonicFace), or NULL where the bounds do not allow them
 */
static DdbGnomonicFace *
ddb_gnomonic_face(const GnomonicFacePoint *p)
{
  /* A grid passes its literals from one table, so the face is found by
   * their addresses first, as #ddb_same_literal compares one literal, and
   * by their text only where no address matches */
  DdbFaceCache *fc = &MEOS_DDB_FACE;
  for (int i = 0; i < fc->count; i++)
  {
    DdbGnomonicFace *f = &fc->face[i];
    if (f->center[0] == p->center[0] && f->center[1] == p->center[1] &&
        f->center[2] == p->center[2] && f->axis == p->axis &&
        f->rotation == p->rotation && f->gnomonic == p->gnomonic)
      return f;
  }
  for (int i = 0; i < fc->count; i++)
  {
    DdbGnomonicFace *f = &fc->face[i];
    if (ddb_same_literal(f->center[0], p->center[0]) &&
        ddb_same_literal(f->center[1], p->center[1]) &&
        ddb_same_literal(f->center[2], p->center[2]) &&
        ddb_same_literal(f->axis, p->axis) &&
        ddb_same_literal(f->rotation, p->rotation) &&
        ddb_same_literal(f->gnomonic, p->gnomonic))
      return f;
  }
  DdbGnomonicFace f;
  DDBound ax, three = ddb_of_double(3.0), seven = ddb_of_double(7.0);
  for (int i = 0; i < 3; i++)
    if (! ddb_of_decimal(p->center[i], &f.c[i]))
      return NULL;
  if (! ddb_of_decimal(p->axis, &ax))
    return NULL;
  if (p->rotation)
  {
    /* The turn of the angle of the center of a Class III cell */
    DDBound rot;
    if (! ddb_of_decimal(p->rotation, &rot))
      return NULL;
    ax = ddb_sub(ax, rot);
  }
  if (! ddb_sincos(ax, &f.sa, &f.ca) ||
      ! ddb_of_decimal(p->gnomonic, &f.G) || ! ddb_sqrt(three, &f.s3) ||
      ! ddb_sqrt(seven, &f.s7))
    return NULL;
  /* n = pole - (pole . c) c, n x c and |n| */
  DDBound one = ddb_of_double(1.0);
  f.n[0] = ddb_neg(ddb_mul(f.c[2], f.c[0]));
  f.n[1] = ddb_neg(ddb_mul(f.c[2], f.c[1]));
  f.n[2] = ddb_sub(one, ddb_mul(f.c[2], f.c[2]));
  for (int i = 0; i < 3; i++)
  {
    int j = (i + 1) % 3, l = (i + 2) % 3;
    f.nc[i] = ddb_sub(ddb_mul(f.n[j], f.c[l]), ddb_mul(f.n[l], f.c[j]));
  }
  if (! ddb_sqrt(ddb_add(ddb_add(ddb_mul(f.n[0], f.n[0]),
        ddb_mul(f.n[1], f.n[1])), ddb_mul(f.n[2], f.n[2])), &f.nn))
    return NULL;
  for (int i = 0; i < 3; i++)
    f.nnc[i] = ddb_mul(f.nn, f.c[i]);
  memset(f.kset, 0, sizeof(f.kset));
  f.fe = Max(Max(f.nn.e, f.sa.e), f.ca.e);
  for (int i = 0; i < 3; i++)
    f.fe = Max(f.fe, Max(Max(f.c[i].e, f.n[i].e), Max(f.nc[i].e, f.nnc[i].e)));
  for (int i = 0; i < 3; i++)
    f.center[i] = p->center[i];
  f.axis = p->axis;
  f.rotation = p->rotation;
  f.gnomonic = p->gnomonic;
  int slot = fc->next;
  fc->face[slot] = f;
  fc->next = (slot + 1) % DDB_GNOMONIC_FACES;
  if (fc->count < DDB_GNOMONIC_FACES)
    fc->count++;
  return &fc->face[slot];
}

/**
 * @brief Set @p k to the gnomonic scale of the resolution @p res of the face
 * @p f, G 7^-(res / 2) [/ sqrt 7] [/ 3 on the substrate], kept by the face
 * where the resolution has a slot, and return true, or false where the
 * bounds do not allow it
 */
static bool
ddb_gnomonic_scale(DdbGnomonicFace *f, int res, bool substrate, DDBound *k)
{
  int sub = substrate ? 1 : 0;
  bool keep = res >= 0 && res < DDB_GNOMONIC_RES;
  if (keep && f->kset[res][sub])
  {
    *k = f->k[res][sub];
    return true;
  }
  DDBound s = f->G;
  for (int i = 0; i < res / 2; i++)
    s = ddb_div_int(s, 7);
  if (res % 2 && ! ddb_div(s, f->s7, &s))
    return false;
  if (substrate)
    s = ddb_div_int(s, 3);
  if (keep)
  {
    f->k[res][sub] = s;
    f->kset[res][sub] = true;
  }
  *k = s;
  return true;
}

/**
 * @brief Set @p lon and @p lat to the doubles nearest the degrees of the
 * longitude and the latitude of the point (x, y) of the face @p f at the
 * scale @p k, where pairs of doubles and one bound stated for the whole
 * evaluation decide them, each flag of @p decided true for a coordinate set
 * @details The vector v of #ddb_gnomonic_face_point_nearest and the degrees
 * of its angles are evaluated without a bound per operation (#dd_mul,
 * #dd_add, #atan_ratio_nearest_at with @p bounded false), as
 * #point_distance_offset_dd reads its value, and one bound decides. With
 * A = |k| (|x| + |y|), every constant of the face of magnitude at most 1 and
 * within fe of its value, k within k.e and x, y within x.e, y.e, the
 * operands of a and b lie within (fe + k.e / |k|) A + |k| (x.e + y.e) of
 * theirs and the components of v within
 * fe (1 + 4A) + 2 (k.e / |k|) A + 2 |k| (x.e + y.e) of theirs; each of the
 * at most eight operations of a component on pairs of doubles errs by at
 * most 2^-104 of magnitudes below 1 + 2A, below 2^-98 (1 + 2A) together.
 * The bound of v is that sum taken four times (errv). An angle moves by at
 * most |dv| / |v_xy| (longitude) or 2 |dv| / |v| (latitude), in degrees by
 * 180 / pi < 64, and its evaluation errs by less than 2^-90 128 degrees
 * beyond the rest of the series and the entry of the table, which
 * #atan_ratio_degrees_core states. A component whose double lies within
 * 4 errv of 0 decides nothing here: its sign is the bounded path's to read
 */
static void
dd_gnomonic_point_nearest(const DdbGnomonicFace *f, DDBound x, DDBound y,
  DDBound k, double *lon, double *lat, bool *decided)
{
  DDBound a = dd_mul(k, dd_add(dd_mul(f->ca, x), dd_mul(f->sa, y)));
  DDBound b = dd_mul(k, dd_sub(dd_mul(f->sa, x), dd_mul(f->ca, y)));
  DDBound v[3];
  for (int i = 0; i < 3; i++)
    v[i] = dd_add(f->nnc[i], dd_add(dd_mul(a, f->n[i]), dd_mul(b, f->nc[i])));
  double ak = fabs(k.hi);
  if (! (ak > 0.0))
    return;
  double A = ak * (fabs(x.hi) + fabs(x.lo) + fabs(y.hi) + fabs(y.lo)) * DDB_UP;
  double errv = (f->fe * (1.0 + 4.0 * A) + 2.0 * (k.e / ak) * A +
    2.0 * ak * (x.e + y.e) + 0x1p-98 * (1.0 + 2.0 * A)) * 4.0 * DDB_UP;
  const double stop = 0x1p-90, arith = 0x1p-90 * 128.0;
  /* The per-thread tables of the arctangent, their address read once for
   * both coordinates */
  DdbAtanTables *tab = atan_tables();
  double vx = v[0].hi, vy = v[1].hi, vz = v[2].hi;
  DDBound X = v[0], Y = v[1], Z = v[2];
  if (vx < 0.0) X = ddb_neg(X);
  if (vy < 0.0) Y = ddb_neg(Y);
  if (vz < 0.0) Z = ddb_neg(Z);
  /* The longitude, atan2(vy, vx) */
  if (fabs(vx) > 4.0 * errv && fabs(vy) > 4.0 * errv)
  {
    double rxy = sqrt(vx * vx + vy * vy) / DDB_UP;
    double err = 64.0 * 2.0 * errv / rxy + arith;
    double sign = vy > 0.0 ? 1.0 : -1.0;
    if (X.hi >= Y.hi)
      decided[0] = vx > 0.0 ?
        atan_ratio_nearest_at(tab, Y, X, 1.0, 0.0, sign, stop, false, err, lon) :
        atan_ratio_nearest_at(tab, Y, X, -1.0, 180.0, sign, stop, false, err, lon);
    else
      decided[0] = vx > 0.0 ?
        atan_ratio_nearest_at(tab, X, Y, -1.0, 90.0, sign, stop, false, err, lon) :
        atan_ratio_nearest_at(tab, X, Y, 1.0, 90.0, sign, stop, false, err, lon);
  }
  /* The latitude, atan2(vz, sqrt(vx^2 + vy^2)) */
  DDBound r = dd_sqrt(dd_add(dd_mul(v[0], v[0]), dd_mul(v[1], v[1])));
  if (fabs(vz) > 4.0 * errv && r.hi > 4.0 * errv)
  {
    double vm = sqrt(vx * vx + vy * vy + vz * vz) / DDB_UP;
    double err = 64.0 * 4.0 * errv / vm + arith;
    double sign = vz > 0.0 ? 1.0 : -1.0;
    decided[1] = Z.hi < r.hi ?
      atan_ratio_nearest_at(tab, Z, r, 1.0, 0.0, sign, stop, false, err, lat) :
      atan_ratio_nearest_at(tab, r, Z, -1.0, 90.0, sign, stop, false, err, lat);
  }
}

/**
 * @brief Set @p lon and @p lat to the doubles nearest the degrees of the
 * longitude and the latitude of a point of a face of an icosahedral gnomonic
 * grid where bounded pairs of doubles decide them, each flag of @p decided
 * true for a coordinate set
 * @details The direction of the point is the vector
 * v = |n| c + k [(cos(axis) x + sin(axis) y) n + (sin(axis) x - cos(axis) y)
 * (n x c)] of #GnomonicExact, n the unnormalized north at the center c, here
 * on the real values of the literals and the point
 * (x, y) = (U, W sqrt 3) / (2D), each step carrying its bound, the constants
 * of the face read once (#ddb_gnomonic_face); its longitude and latitude are
 * rounded by #ddb_atan2_degrees_nearest and #ddb_lat_degrees_nearest, which
 * leave a coordinate their bounds cannot place inside the rounding cell of
 * one double to the exact enclosure
 */
void
ddb_gnomonic_face_point_nearest(const GnomonicFacePoint *p, double *lon,
  double *lat, bool *decided)
{
  decided[0] = decided[1] = false;
  DdbGnomonicFace *f = ddb_gnomonic_face(p);
  if (! f)
    return;
  /* The point (U, W sqrt 3) / (2D) on the lattice */
  DDBound U, W, D;
  if (! p->crossing)
  {
    if (! ddb_set_int64(p->p0[0], &U) || ! ddb_set_int64(p->p0[1], &W) ||
        ! ddb_set_int64(1, &D))
      return;
  }
  else
  {
    int64 s1x = p->p1[0] - p->p0[0], s1y = p->p1[1] - p->p0[1];
    int64 s2x = p->e1[0] - p->e0[0], s2y = p->e1[1] - p->e0[1];
    int64 num = s2x * (p->p0[1] - p->e0[1]) - s2y * (p->p0[0] - p->e0[0]);
    int64 den = - s2x * s1y + s1x * s2y;
    /* A positive denominator, as #gnomonic_exact_init states it: #ddb_div
     * divides by a value lying above its bound */
    if (den < 0)
    {
      den = - den;
      num = - num;
    }
    DDBound P0x, P0y, S1x, S1y, Num;
    if (! ddb_set_int64(den, &D) || ! ddb_set_int64(num, &Num) ||
        ! ddb_set_int64(p->p0[0], &P0x) || ! ddb_set_int64(p->p0[1], &P0y) ||
        ! ddb_set_int64(s1x, &S1x) || ! ddb_set_int64(s1y, &S1y))
      return;
    U = ddb_add(ddb_mul(P0x, D), ddb_mul(Num, S1x));
    W = ddb_add(ddb_mul(P0y, D), ddb_mul(Num, S1y));
  }
  DDBound x, y, k;
  if (! p->crossing)
  {
    /* D = 1: the halving is exact */
    x = ddb_scale(U, 0.5);
    y = ddb_scale(ddb_mul(W, f->s3), 0.5);
  }
  else
  {
    DDBound D2 = ddb_add(D, D);
    if (! ddb_div(U, D2, &x) || ! ddb_div(ddb_mul(W, f->s3), D2, &y))
      return;
  }
  if (! ddb_gnomonic_scale(f, p->res, p->substrate, &k))
    return;
  /* Pairs of doubles under one bound first, every operation bounded where
   * that bound leaves a coordinate undecided */
  dd_gnomonic_point_nearest(f, x, y, k, lon, lat, decided);
  if (decided[0] && decided[1])
    return;
  DDBound a = ddb_mul(k, ddb_add(ddb_mul(f->ca, x), ddb_mul(f->sa, y)));
  DDBound b = ddb_mul(k, ddb_sub(ddb_mul(f->sa, x), ddb_mul(f->ca, y)));
  DDBound v[3];
  for (int i = 0; i < 3; i++)
    v[i] = ddb_add(f->nnc[i], ddb_add(ddb_mul(a, f->n[i]),
      ddb_mul(b, f->nc[i])));
  if (! decided[0])
    decided[0] = ddb_atan2_degrees_nearest(v[1], v[0], lon);
  if (! decided[1])
    decided[1] = ddb_lat_degrees_nearest(v[0], v[1], v[2], lat);
}

/**
 * @brief Return the sign of `(u . u)(w . w - r^2) - (w . u)^2` where its
 * evaluation in pairs of doubles decides it, and 2 otherwise
 * @details The value #point_segment_side_sign_inputs decides exactly, with
 * `w = p - a` and `u = b - a`, evaluated on pairs of doubles carrying a bound
 * on their error (#DDBound), as #plane_point_offset_sign reads its value ahead
 * of #DyadicWide and as #point_segment_offset_filter_sign filters the rounding
 * of the same quantity. A value whose bound leaves it on one side of zero has
 * that sign, and a value with no error that is zero is an exact zero
 * @param[in] p,a,b The point and the two ends of the segment
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[in] r Radius, not negative
 * @return -1, 0 or 1, or 2 where the bound cannot tell
 */
static int
point_segment_side_sign_filter(const double *p, const double *a,
  const double *b, int ndims, double r)
{
  DDBound u[3], w[3], rr, wu, uu;
  point_segment_dd_dot(p, a, b, ndims, u, w, &wu, &uu);
  rr = ddb_of_double(r);
  DDBound ww = ddb_dot3(w, w);
  DDBound val = ddb_sub(ddb_mul(uu, ddb_sub(ww, ddb_mul(rr, rr))),
    ddb_mul(wu, wu));
  if (ddb_is_zero(val))
    return 0;
  int sign = ddb_sign(val);
  return (sign != 0) ? sign : 2;
}

/**
 * @brief Return the sign of the distance of a point to a segment less a
 * radius, computed exactly for any finite doubles
 * @details The sign #point_segment_distance_offset_exact rounds its answer
 * from, with no rounding: the nearest point of the segment is an end where
 * #point_segment_dot_sign_inputs says so, and the sign is then that of the
 * squared distance of the two points less the squared radius
 * (#point_distance_offset_side_sign); otherwise it is that of
 * `(w x u)^2 - r^2 (u . u)`, read first in pairs of doubles
 * (#point_segment_side_sign_filter) and exactly where they cannot tell
 * (#point_segment_side_sign_inputs). Each is a sum of products of the input
 * doubles decided exactly, so the answer is 0 exactly where the disc of the
 * radius is tangent to the segment
 * @param[in] p,a,b The point and the two ends of the segment
 * @param[in] ndims Number of coordinates, 2 or 3
 * @param[in] r Radius, not negative
 * @return -1, 0 or 1
 */
int
point_segment_offset_sign(const double *p, const double *a, const double *b,
  int ndims, double r)
{
  assert(ndims == 2 || ndims == 3);
  assert(r >= 0.0);
  int side = linesegm_param_side(a, b, p, ndims);
  if (side != 0)
    return point_distance_offset_side_sign(p, (side < 0) ? a : b, ndims, r,
      0.0, 0.0);
  int sign = point_segment_side_sign_filter(p, a, b, ndims, r);
  if (sign != 2)
    return sign;
  return point_segment_side_sign_inputs(p, a, b, ndims, r, 0.0, 0.0);
}

/**
 * @brief Return the sign of `x / y - u / v` for two squares of
 * #segment_distance_square, the sign of `x v - u y` since both denominators
 * are positive
 * @details Read on the exact sums @p sums (#polynomial_sign_exact)
 */
int
segment_square_cmp(const ExactSum *sums, const SegmentSquare *s1,
  const SegmentSquare *s2)
{
  PolyTerm terms[54];
  int n = 0;
  for (int side = 0; side < 2; side++)
  {
    const SegmentSquare *x = side ? s2 : s1, *y = side ? s1 : s2;
    for (int i = 0; i < x->nnum; i++)
      for (int j = 0; j < y->nden; j++)
      {
        PolyTerm *t = &terms[n++];
        t->coef = (side ? -1.0 : 1.0) * x->num[i].coef * y->den[j].coef;
        t->deg = x->num[i].deg + y->den[j].deg;
        memcpy(t->sum, x->num[i].sum, sizeof(int) * x->num[i].deg);
        memcpy(t->sum + x->num[i].deg, y->den[j].sum,
          sizeof(int) * y->den[j].deg);
      }
  }
  return polynomial_sign_exact(sums, terms, n);
}

/*****************************************************************************
 * The closest parameters of two segments, ported from Geometric Tools
 *****************************************************************************/

/**
 * @brief Set the cross product of two vectors of three #DyadicWide, exactly,
 * in @p ar
 */
void
wide_cross3(DyadicWideArena *ar, DyadicWide *const *u, DyadicWide *const *v,
  DyadicWide **r)
{
  for (int k = 0; k < 3; k++)
  {
    int i = (k + 1) % 3, j = (k + 2) % 3;
    r[k] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, u[i], v[j]),
      dyadic_wide_mul(ar, u[j], v[i]));
  }
  return;
}

/**
 * @brief Set the vector @p w of four #DyadicWide with `w . x` the
 * determinant of the rows a, b, c, x, exactly, in @p ar
 * @details Its components are the cofactors of the last row, so it is
 * orthogonal to the three and 0 exactly where they are dependent
 */
void
wide_cross4(DyadicWideArena *ar, DyadicWide *const *a, DyadicWide *const *b,
  DyadicWide *const *c, DyadicWide **w)
{
  for (int j = 0; j < 4; j++)
  {
    /* The minor of the three rows without column j */
    DyadicWide *u[3], *v[3], *x[3], *y[3];
    int k = 0;
    for (int i = 0; i < 4; i++)
    {
      if (i == j)
        continue;
      u[k] = a[i];
      v[k] = b[i];
      x[k] = c[i];
      k++;
    }
    wide_cross3(ar, v, x, y);
    DyadicWide *m = wide_dot(ar, u, y, 3);
    w[j] = (j % 2 == 0) ? dyadic_wide_neg(ar, m) : m;
  }
  return;
}

/**
 * @brief Set the quaternion product `a b`, or `a b*` where @p conj holds, of
 * two quaternions (W, X, Y, Z) of #DyadicWide, exactly, in @p ar
 * @details `(aw, av) (bw, s bv) = (aw bw - s av . bv, aw s bv + bw av +
 * s av x bv)`, s -1 for the conjugate of b and 1 otherwise
 */
void
wide_quat_mul(DyadicWideArena *ar, DyadicWide *const *a, DyadicWide *const *b,
  bool conj, DyadicWide **r)
{
  DyadicWide *c[3];
  wide_cross3(ar, a + 1, b + 1, c);
  const DyadicWide *dot = wide_dot(ar, a + 1, b + 1, 3);
  const DyadicWide *ww = dyadic_wide_mul(ar, a[0], b[0]);
  r[0] = conj ? dyadic_wide_add(ar, ww, dot) : dyadic_wide_sub(ar, ww, dot);
  for (int i = 0; i < 3; i++)
  {
    const DyadicWide *bav = dyadic_wide_mul(ar, b[0], a[i + 1]);
    const DyadicWide *sv = dyadic_wide_add(ar, dyadic_wide_mul(ar, a[0],
      b[i + 1]), c[i]);
    r[i + 1] = conj ? dyadic_wide_sub(ar, bav, sv) :
      dyadic_wide_add(ar, bav, sv);
  }
  return;
}

/**
 * @brief Return true where the nearest points of two segments in 3D lie
 * inside both, setting in @p en and @p nn the values `e . n` and `n . n`, read
 * on #DyadicWide in @p ar for any finite coordinates
 * @details With `u = b - a`, `v = d - c`, `e = c - a` and `n = u x v`, the
 * nearest points lie inside both where `n . n`, `(e x v) . n` and
 * `(e x u) . n` have the signs #SEGMENT_INSIDE reads
 */
bool
segment_interior_wide_values(DyadicWideArena *ar, const double *a,
  const double *b, const double *c, const double *d, DyadicWide **en,
  DyadicWide **nn)
{
  DyadicWide *wa[3], *wc[3], *u[3], *v[3], *e[3], *n[3], *ev[3], *eu[3];
  wide_vec_of_double(ar, a, wa, 3);
  wide_vec_of_double(ar, c, wc, 3);
  wide_diff_from(ar, b, wa, u, 3);
  wide_diff_from(ar, d, wc, v, 3);
  wide_sub(ar, wc, wa, e, 3);
  wide_cross3(ar, u, v, n);
  wide_cross3(ar, e, v, ev);
  wide_cross3(ar, e, u, eu);
  const DyadicWide *ds = wide_dot(ar, ev, n, 3), *dt = wide_dot(ar, eu, n, 3);
  DyadicWide *dnn = wide_dot(ar, n, n, 3);
  int ss1 = dyadic_wide_cmp(ds, dnn), st1 = dyadic_wide_cmp(dt, dnn);
  if (! SEGMENT_INSIDE(dnn->sign, ds->sign, ss1, dt->sign, st1))
    return false;
  *nn = dnn;
  *en = wide_dot(ar, n, e, 3);
  return true;
}

/**
 * @brief Return the sign #segment_interior_offset_sign answers where its
 * evaluation in doubles, then in pairs of doubles, decides it, and 2 otherwise
 * @details The signs placing the nearest points are read first in doubles
 * (#dbl_cross3), one known on the wrong side answering 1. The values
 * #segment_interior_wide_values forms on #DyadicWide, with `u = b - a`,
 * `v = d - c`, `e = c - a` and `n = u x v`, formed on pairs
 * of doubles carrying a bound on their error (#DDBound), as
 * #plane_point_offset_sign reads its value ahead of #DyadicWide. The nearest
 * points lie outside a segment, the answer 1, where one of the signs that
 * place them is known on the wrong side (#SEGMENT_INSIDE); they lie inside
 * both where all are known on the right side, and the answer is then the sign
 * of `(e . n)^2 - r^2 (n . n)` where its bound decides it. A value with no
 * error that is zero is an exact zero (#ddb_sign_known)
 * @param[in] a,b The two ends of the first segment, three coordinates each
 * @param[in] c,d The two ends of the second segment, three coordinates each
 * @param[in] r Radius, not negative
 * @return -1, 0 or 1, or 2 where the bounds cannot tell
 */
static int
segment_interior_offset_filter(const double *a, const double *b,
  const double *c, const double *d, double r)
{
  /* In doubles first: each component of the three cross products lies within
   * 2^-50 of its bound (#dbl_cross3), so each dot product of two of them lies
   * within 2^-48 of the sum of the products of those bounds, and a difference
   * of two within 2^-47 of the sum of theirs; a sign they place on the wrong
   * side is the answer 1, where every sum lies inside 2^-900 and 2^900 */
  {
    double xn[3], mn[3], xev[3], mev[3], xeu[3], meu[3];
    dbl_cross3(a, b, c, d, xn, mn);
    dbl_cross3(a, c, c, d, xev, mev);
    dbl_cross3(a, c, a, b, xeu, meu);
    double nnd = 0.0, sd = 0.0, td = 0.0, bnn = 0.0, bs = 0.0, bt = 0.0;
    for (int k = 0; k < 3; k++)
    {
      nnd += xn[k] * xn[k];
      sd += xev[k] * xn[k];
      td += xeu[k] * xn[k];
      bnn += mn[k] * mn[k];
      bs += mev[k] * mn[k];
      bt += meu[k] * mn[k];
    }
    if (bnn >= 0x1p-900 && bnn <= 0x1p900 && bs >= 0x1p-900 &&
        bs <= 0x1p900 && bt >= 0x1p-900 && bt <= 0x1p900)
    {
      const double vals[4] = {sd, sd - nnd, td, td - nnd};
      const double bnds[4] = {0x1p-48 * bs, 0x1p-47 * (bs + bnn), 0x1p-48 * bt,
        0x1p-47 * (bt + bnn)};
      /* The sign each must have for the nearest points to lie inside both */
      static const int inside[4] = {1, -1, 1, -1};
      for (int k = 0; k < 4; k++)
        if ((inside[k] > 0 && vals[k] < - bnds[k]) ||
            (inside[k] < 0 && vals[k] > bnds[k]))
          return 1;
    }
  }
  DDBound u[3], v[3], e[3], n[3], ev[3], eu[3], rr;
  ddb_diff3(b, a, u);
  ddb_diff3(d, c, v);
  ddb_diff3(c, a, e);
  ddb_cross3(u, v, n);
  ddb_cross3(e, v, ev);
  ddb_cross3(e, u, eu);
  DDBound nn = ddb_dot3(n, n), s = ddb_dot3(ev, n), t = ddb_dot3(eu, n);
  const int q[5] = {ddb_sign_known(nn), ddb_sign_known(s),
    ddb_sign_known(ddb_sub(s, nn)), ddb_sign_known(t),
    ddb_sign_known(ddb_sub(t, nn))};
  /* The sign each must have for the nearest points to lie inside both */
  static const int inside[5] = {1, 1, -1, 1, -1};
  bool known = true;
  for (int k = 0; k < 5; k++)
  {
    if (q[k] == 2)
      known = false;
    else if (q[k] != inside[k])
      return 1;
  }
  if (! known)
    return 2;
  rr = ddb_of_double(r);
  DDBound en = ddb_dot3(e, n);
  return ddb_sign_known(ddb_sub(ddb_mul(en, en),
    ddb_mul(ddb_mul(rr, rr), nn)));
}

/**
 * @brief Return the sign of the distance of two segments in 3D less a radius
 * where their nearest points lie inside both, computed exactly for any finite
 * doubles, and 1 otherwise
 * @details The sign of `(e . n)^2 - r^2 (n . n)`, as #nearest_lines_side reads
 * it for a midpoint, read first in pairs of doubles
 * (#segment_interior_offset_filter) and on #DyadicWide where they cannot tell
 * (#segment_interior_wide_values). Where the nearest points do not lie inside
 * both, an end of one of the segments is the nearest, which
 * #point_segment_offset_sign answers
 * @param[in] a,b The two ends of the first segment, three coordinates each
 * @param[in] c,d The two ends of the second segment, three coordinates each
 * @param[in] r Radius, not negative
 * @return -1, 0 or 1
 */
int
segment_interior_offset_sign(const double *a, const double *b, const double *c,
  const double *d, double r)
{
  assert(r >= 0.0);
  int sign = segment_interior_offset_filter(a, b, c, d, r);
  if (sign != 2)
    return sign;
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *en, *nn;
  if (! segment_interior_wide_values(&ar, a, b, c, d, &en, &nn))
    sign = 1;
  else
  {
    const DyadicWide *wr = dyadic_wide_of_double(&ar, r);
    sign = dyadic_wide_product_cmp(&ar, en, en, dyadic_wide_mul(&ar, wr, wr),
      nn);
  }
  dyadic_wide_arena_free(&ar);
  return sign;
}

/**
 * @brief Return the sign of the determinant of three vectors in 3D, each the
 * difference of two points, computed exactly for any finite doubles
 * @details The determinant `(a1 - a0) . ((b1 - b0) x (c1 - c0))`, of degree
 * three, is first evaluated in doubles with a bound on its error; where that
 * cannot tell its sign, in expansions where every difference is a double held
 * exactly (#triple_product_sign_exact), otherwise in pairs of doubles with a
 * bound on their error (#DDBound), and where that cannot tell, on
 * #DyadicWide. With
 * `a0 = b0 = c0` it is the orientation of four points: 0 exactly where they
 * are coplanar
 * @param[in] a0,a1,b0,b1,c0,c1 Points, three coordinates each
 * @return -1, 0 or 1
 */
int
vector_triple_sign(const double *a0, const double *a1, const double *b0,
  const double *b1, const double *c0, const double *c1)
{
  /* In doubles first, of differences each rounded once
   * (#triple_product_filter) */
  {
    const double u[3] = { a1[0] - a0[0], a1[1] - a0[1], a1[2] - a0[2] };
    const double v[3] = { b1[0] - b0[0], b1[1] - b0[1], b1[2] - b0[2] };
    const double w[3] = { c1[0] - c0[0], c1[1] - c0[1], c1[2] - c0[2] };
    int sign = triple_product_filter(u, v, w, 0.0);
    if (sign)
      return sign;
  }
  DDBound u[3], v[3], w[3], x[3];
  ddb_diff3(a1, a0, u);
  ddb_diff3(b1, b0, v);
  ddb_diff3(c1, c0, w);
  /* Where every difference is a double held exactly, each one zero or within
   * 2^-200 and 2^200, it is a multiple of 2^-252, so every product of three of
   * them and every part of its exact expansion is a multiple of 2^-756 below
   * 2^600: no step leaves the normal doubles, and the determinant of those
   * doubles is exact in expansions (#triple_product_sign_exact), as the
   * orientation of a vertex of a face lying in a plane needs where its
   * coordinates sit on a common grid */
  bool doubles = true;
  const DDBound *vec[3] = {u, v, w};
  for (int i = 0; i < 3 && doubles; i++)
    for (int k = 0; k < 3 && doubles; k++)
    {
      double m = fabs(vec[i][k].hi);
      doubles = vec[i][k].lo == 0.0 &&
        (m == 0.0 || (m >= 0x1p-200 && m <= 0x1p200));
    }
  if (doubles)
  {
    POINT3D pu = {u[0].hi, u[1].hi, u[2].hi},
      pv = {v[0].hi, v[1].hi, v[2].hi}, pw = {w[0].hi, w[1].hi, w[2].hi};
    return triple_product_sign_exact(&pu, &pv, &pw);
  }
  /* The determinant is also `w . (u x v)`. Where the first two differences
   * are doubles held exactly and their cross product is exact in doubles,
   * each product split exactly (#two_product_exact) and each rounding having
   * no error (#two_product, #two_diff), the determinant
   * is the sum of the products of each component of that cross product with
   * the two parts of the pair that is exactly the third difference, each
   * product exact as a pair. The sum of those parts is first compensated
   * (#two_sum), whose result lies within u of the sum plus gamma_23^2 times
   * the sum of the magnitudes of the parts (Ogita, Rump and Oishi, Sum2), so
   * a result above twice that bound has the sign of the sum; otherwise an
   * expansion adds them exactly (#grow_expansion). Parts inside 2^-450 to
   * 2^450 keep every product and its error in the normal doubles */
  bool exact = true;
  double n[3];
  for (int k = 0; k < 3 && exact; k++)
    exact = u[k].lo == 0.0 && v[k].lo == 0.0;
  for (int k = 0; k < 3 && exact; k++)
  {
    int i = (k + 1) % 3, j = (k + 2) % 3;
    double p, pe, q, qe, err;
    two_product(u[i].hi, v[j].hi, &p, &pe);
    two_product(u[j].hi, v[i].hi, &q, &qe);
    two_diff(p, q, &n[k], &err);
    exact = two_product_exact(u[i].hi, v[j].hi) &&
      two_product_exact(u[j].hi, v[i].hi) && pe == 0.0 && qe == 0.0 &&
      err == 0.0 &&
      (n[k] == 0.0 || (fabs(n[k]) >= 0x1p-450 && fabs(n[k]) <= 0x1p450));
  }
  for (int k = 0; k < 3 && exact; k++)
    exact = (w[k].hi == 0.0 || (fabs(w[k].hi) >= 0x1p-450 &&
      fabs(w[k].hi) <= 0x1p450)) &&
      (w[k].lo == 0.0 || fabs(w[k].lo) >= 0x1p-450);
  if (exact)
  {
    double parts[12];
    int np = 0;
    for (int k = 0; k < 3; k++)
    {
      if (n[k] == 0.0)
        continue;
      two_product(n[k], w[k].hi, &parts[np], &parts[np + 1]);
      np += 2;
      if (w[k].lo != 0.0)
      {
        two_product(n[k], w[k].lo, &parts[np], &parts[np + 1]);
        np += 2;
      }
    }
    double s = 0.0, c = 0.0, mag = 0.0;
    for (int i = 0; i < np; i++)
    {
      double se;
      two_sum(s, parts[i], &s, &se);
      c += se;
      mag += fabs(parts[i]);
    }
    double res = s + c, g = 23.0 * DBL_EPSILON;
    if (fabs(res) > 2.0 * g * g * mag * (1.0 + 4.0 * DBL_EPSILON))
      return (res > 0.0) ? 1 : -1;
    double e[12];
    int len = 0;
    for (int i = 0; i < np; i++)
      len = grow_expansion(len, e, parts[i], e);
    return (len == 0 || e[len - 1] == 0.0) ? 0 :
      ((e[len - 1] > 0.0) ? 1 : -1);
  }
  /* Otherwise in pairs of doubles with a bound on their error, where a value
   * with no error that is zero is an exact zero the bound does not tell */
  ddb_cross3(v, w, x);
  DDBound det = ddb_dot3(u, x);
  if (ddb_is_zero(det))
    return 0;
  int sign = ddb_sign(det);
  if (sign != 0)
    return sign;
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *wu[3], *wv[3], *ww[3], *wx[3];
  wide_diff(&ar, a1, a0, wu, 3);
  wide_diff(&ar, b1, b0, wv, 3);
  wide_diff(&ar, c1, c0, ww, 3);
  wide_cross3(&ar, wv, ww, wx);
  sign = wide_dot(&ar, wu, wx, 3)->sign;
  dyadic_wide_arena_free(&ar);
  return sign;
}

/**
 * @brief Return the sign of the dot product of the normal of a plane and of
 * the cross product of two vectors, computed exactly for any finite doubles
 * @details The sign of `((b - a) x (c - a)) . ((x1 - x0) x (y1 - y0))`, of
 * degree four, first in doubles with a bound on its error (#dbl_cross3), then
 * in pairs of doubles with a bound on their error (#DDBound), then on
 * #DyadicWide where the bound cannot tell it
 * @param[in] a,b,c Three points spanning the plane, three coordinates each
 * @param[in] x0,x1,y0,y1 Points, three coordinates each
 * @return -1, 0 or 1
 */
int
plane_cross_dot_sign(const double *a, const double *b, const double *c,
  const double *x0, const double *x1, const double *y0, const double *y1)
{
  /* In doubles first: each component of the two cross products lies within
   * 2^-50 of its bound (#dbl_cross3), so their dot product lies within 2^-48
   * of the sum of the products of those bounds, where that sum lies inside
   * 2^-900 and 2^900 */
  {
    double xn[3], mn[3], xm[3], mm[3];
    dbl_cross3(a, b, a, c, xn, mn);
    dbl_cross3(x0, x1, y0, y1, xm, mm);
    double dotd = xn[0] * xm[0] + xn[1] * xm[1] + xn[2] * xm[2];
    double perm = mn[0] * mm[0] + mn[1] * mm[1] + mn[2] * mm[2];
    if (perm >= 0x1p-900 && perm <= 0x1p900 && fabs(dotd) > 0x1p-48 * perm)
      return (dotd > 0.0) ? 1 : -1;
  }
  DDBound u[3], v[3], n[3], p[3], q[3], m[3];
  ddb_diff3(b, a, u);
  ddb_diff3(c, a, v);
  ddb_cross3(u, v, n);
  ddb_diff3(x1, x0, p);
  ddb_diff3(y1, y0, q);
  ddb_cross3(p, q, m);
  /* An exact zero, which the filter does not tell (#vector_triple_sign) */
  DDBound dot = ddb_dot3(n, m);
  if (ddb_is_zero(dot))
    return 0;
  int sign = ddb_sign(dot);
  if (sign != 0)
    return sign;
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *wa[3], *wu[3], *wv[3], *wn[3], *wp[3], *wq[3], *wm[3];
  wide_vec_of_double(&ar, a, wa, 3);
  wide_diff_from(&ar, b, wa, wu, 3);
  wide_diff_from(&ar, c, wa, wv, 3);
  wide_cross3(&ar, wu, wv, wn);
  wide_diff(&ar, x1, x0, wp, 3);
  wide_diff(&ar, y1, y0, wq, 3);
  wide_cross3(&ar, wp, wq, wm);
  sign = wide_dot(&ar, wn, wm, 3)->sign;
  dyadic_wide_arena_free(&ar);
  return sign;
}

/* The values `n . (p - a)` and `n . n` in doubles, with
 * `n = (b - a) x (c - a)`, each component of n within 2^-50 of its bound
 * (#dbl_cross3), and the sums E1 and S2 within 2^-48 of which the two values
 * lie where they lie inside 2^-900 and 2^900, a product that underflows
 * included: E1 the sum of those bounds times |p - a|, and S2 the sum of their
 * squares plus DBL_MIN, which covers the squares that underflow
 * (#plane_point_offset_sign, #plane_point_distance_range) */
static inline void
plane_point_dbl_values(const double *a, const double *b, const double *c,
  const double *p, double *en, double *nn, double *e1, double *s2)
{
  double xn[3], mn[3];
  dbl_cross3(a, b, a, c, xn, mn);
  double w0 = p[0] - a[0], w1 = p[1] - a[1], w2 = p[2] - a[2];
  *en = xn[0] * w0 + xn[1] * w1 + xn[2] * w2;
  *nn = xn[0] * xn[0] + xn[1] * xn[1] + xn[2] * xn[2];
  *e1 = mn[0] * fabs(w0) + mn[1] * fabs(w1) + mn[2] * fabs(w2);
  *s2 = mn[0] * mn[0] + mn[1] * mn[1] + mn[2] * mn[2] + DBL_MIN;
  return;
}

/**
 * @brief Return the sign of the distance of a point to a plane less a
 * distance, computed exactly for any finite doubles
 * @details With `n = (b - a) x (c - a)`, the sign of
 * `(n . (p - a))^2 - d^2 (n . n)`, of degree six, first in doubles with a
 * bound on its error (#dbl_cross3), then in pairs of doubles with a bound on
 * their error (#DDBound), then as a comparison of two products of
 * #DyadicWide of degree at most four (#dyadic_wide_product_cmp)
 * @param[in] a,b,c Three points spanning the plane, not collinear, three
 * coordinates each
 * @param[in] p Point, three coordinates
 * @param[in] d Distance, not negative
 * @return -1, 0 or 1
 */
int
plane_point_offset_sign(const double *a, const double *b, const double *c,
  const double *p, double d)
{
  assert(d >= 0.0);
  /* In doubles first: n . (p - a) lies within 2^-48 of E1 and n . n within
   * 2^-48 of S2 (#plane_point_dbl_values), S2 covering the squares that
   * underflow before d^2 scales them, so the value lies within 2^-46 of
   * E1^2 + d^2 S2 where that sum lies inside 2^-900 and 2^900 and d^2 is
   * normal or zero */
  if (d == 0.0 || d >= 0x1p-450)
  {
    double en, nn, e1, s2;
    plane_point_dbl_values(a, b, c, p, &en, &nn, &e1, &s2);
    double val = en * en - d * d * nn, mag = e1 * e1 + d * d * s2;
    if (mag >= 0x1p-900 && mag <= 0x1p900 && fabs(val) > 0x1p-46 * mag)
      return (val > 0.0) ? 1 : -1;
  }
  DDBound en, nn, dd;
  plane_point_ddb_values(a, b, c, p, &en, &nn);
  dd = ddb_of_double(d);
  /* An exact zero, which the filter does not tell (#vector_triple_sign) */
  DDBound val = ddb_sub(ddb_mul(en, en), ddb_mul(ddb_mul(dd, dd), nn));
  if (ddb_is_zero(val))
    return 0;
  int sign = ddb_sign(val);
  if (sign != 0)
    return sign;
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *wen, *wnn;
  plane_point_wide_values(&ar, a, b, c, p, &wen, &wnn);
  const DyadicWide *wd = dyadic_wide_of_double(&ar, d);
  sign = dyadic_wide_product_cmp(&ar, wen, wen, dyadic_wide_mul(&ar, wd, wd),
    wnn);
  dyadic_wide_arena_free(&ar);
  return sign;
}

/**
 * @brief Set in @p en and @p nn the values `n . (p - a)` and `n . n`, with
 * `n = (b - a) x (c - a)`, formed on pairs of doubles carrying a bound on
 * their error (#DDBound), the tier of #plane_point_offset_sign and
 * #plane_point_distance_exact ahead of #DyadicWide
 * @param[in] a,b,c Three points spanning the plane, three coordinates each
 * @param[in] p Point, three coordinates
 * @param[out] en,nn The two values
 */
void
plane_point_ddb_values(const double *a, const double *b, const double *c,
  const double *p, DDBound *en, DDBound *nn)
{
  DDBound u[3], v[3], w[3], n[3];
  ddb_diff3(b, a, u);
  ddb_diff3(c, a, v);
  ddb_diff3(p, a, w);
  ddb_cross3(u, v, n);
  *en = ddb_dot3(n, w);
  *nn = ddb_dot3(n, n);
}

/**
 * @brief Set in @p en and @p nn the values `n . (p - a)` and `n . n`, with
 * `n = (b - a) x (c - a)`, read on #DyadicWide in @p ar for any finite
 * coordinates, as #segment_interior_wide_values forms the values of two
 * segments
 * @param[in] ar Arena
 * @param[in] a,b,c Three points spanning the plane, three coordinates each
 * @param[in] p Point, three coordinates
 * @param[out] en,nn The two values
 */
void
plane_point_wide_values(DyadicWideArena *ar, const double *a, const double *b,
  const double *c, const double *p, DyadicWide **en, DyadicWide **nn)
{
  DyadicWide *u[3], *v[3], *w[3], *n[3];
  wide_diff(ar, b, a, u, 3);
  wide_diff(ar, c, a, v, 3);
  wide_diff(ar, p, a, w, 3);
  wide_cross3(ar, u, v, n);
  *en = wide_dot(ar, n, w, 3);
  *nn = wide_dot(ar, n, n, 3);
}

/**
 * @brief Return true if the doubles bound the distance of a point to a
 * plane, setting in the last two arguments a lower and an upper bound of it,
 * as #segment_distance_range bounds the distance of two segments
 * @details With `n = (b - a) x (c - a)`, the distance is
 * `|n . (p - a)| / sqrt(n . n)`. Its two values in doubles lie within 2^-48 of
 * E1 and of S2 (#plane_point_dbl_values), a product that underflows included,
 * where E1^2 and S2 lie inside 2^-900 and 2^900, so each is read within
 * 2^-44 of E1 and of S2, the margin past 2^-48 holding their own rounding,
 * and the distance is bounded as the distance of the lines of two segments is
 * (#segment_interior_bounds), a lower bound below 0 read as 0
 * @param[in] a,b,c Three points spanning the plane, three coordinates each
 * @param[in] p Point, three coordinates
 * @param[out] lo,hi Bounds of the distance
 */
bool
plane_point_distance_range(const double *a, const double *b, const double *c,
  const double *p, double *lo, double *hi)
{
  double en, nn, e1, s2;
  plane_point_dbl_values(a, b, c, p, &en, &nn, &e1, &s2);
  double e2 = e1 * e1;
  if (! (e2 >= 0x1p-900 && e2 <= 0x1p900 && s2 >= 0x1p-900 &&
      s2 <= 0x1p900))
    return false;
  const double est[4] = {en, 0x1p-44 * e1, nn, 0x1p-44 * s2};
  if (! segment_interior_bounds(est, lo, hi))
    return false;
  if (*lo < 0.0)
    *lo = 0.0;
  return true;
}

/**
 * @brief Return the double nearest the distance of a point to a plane, a tie
 * going to the even double
 * @details With `n = (b - a) x (c - a)`, the squared distance is the rational
 * `(n . (p - a))^2 / (n . n)`, its root rounded once from its values on pairs
 * of doubles where their bound decides the double (#plane_point_ddb_values,
 * #ddb_nearest_root), and otherwise from its values held exactly on
 * #DyadicWide (#plane_point_wide_values, #dyadic_wide_nearest_root), as
 * #segment_interior_distance rounds the distance of two lines, so no rounded
 * value decides the answer
 * @param[in] a,b,c Three points spanning the plane, not collinear, three
 * coordinates each
 * @param[in] p Point, three coordinates
 */
double
plane_point_distance_exact(const double *a, const double *b, const double *c,
  const double *p)
{
  DDBound en, nn;
  plane_point_ddb_values(a, b, c, p, &en, &nn);
  double result;
  if (ddb_nearest_root(ddb_mul(en, en), nn, &result))
    return result;
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *wen, *wnn;
  plane_point_wide_values(&ar, a, b, c, p, &wen, &wnn);
  result = dyadic_wide_nearest_root(&ar, dyadic_wide_mul(&ar, wen, wen), wnn);
  dyadic_wide_arena_free(&ar);
  return result;
}

/**
 * @brief Return the sign of the triple product `<p, q x r>` of three vectors,
 * computed exactly
 * @details The triple product is the determinant of the three vectors, a sum
 * of six products of three coordinates. Each product of two of them is its
 * rounded value plus its error (#two_product), that pair times the third is
 * again an expansion (#scale_expansion), and the six are added into one whose
 * last component carries the sign of the whole. #vector_triple_sign calls it
 * where every difference is a double held exactly within a range where no
 * step leaves the normal doubles
 * @note Exact where no product of coordinates overflows or underflows
 * @return 1 where `r` lies on the side of the plane of `p` and `q` that their
 * cross product points to, -1 on the other, 0 exactly where the three vectors
 * are coplanar
 */
int
triple_product_sign_exact(const POINT3D *p, const POINT3D *q,
  const POINT3D *r)
{
  /* The six terms, each a coordinate of `p` times a product of a coordinate
   * of `q` and one of `r`, with its sign */
  const double f[6] = {p->x, - p->x, p->y, - p->y, p->z, - p->z};
  const double g[6] = {q->y, q->z, q->z, q->x, q->x, q->y};
  const double h[6] = {r->z, r->y, r->x, r->z, r->y, r->x};
  double acc[24], tmp[24];
  int len = 0;
  for (int k = 0; k < 6; k++)
  {
    double x, y, e[2], term[4];
    two_product(g[k], h[k], &x, &y);
    int elen = 0;
    if (y != 0.0)
      e[elen++] = y;
    if (x != 0.0)
      e[elen++] = x;
    if (elen == 0 || f[k] == 0.0)
      continue;
    int tlen = scale_expansion(elen, e, f[k], term);
    if (len == 0)
    {
      memcpy(acc, term, (size_t) tlen * sizeof(double));
      len = tlen;
    }
    else
      len = expansion_sum(len, acc, tlen, term, acc, tmp);
  }
  if (len == 0)
    return 0;
  double top = acc[len - 1];
  return (top > 0.0) ? 1 : ((top < 0.0) ? -1 : 0);
}

/**
 * @brief Return the sign of the incircle determinant of four points, read on
 * #DyadicWide for any finite coordinates
 * @details The differences A - D, B - D and C - D are exact, and the
 * determinant is the sum of each lift `|P - D|^2` times the cross product of
 * the other two points taken from D, as #incircle_sign_exact forms it on
 * expansions. #incircle_sign_exact calls it where a product of four of its
 * components could overflow or underflow the doubles, as
 * #cross_product_sign_exact calls #cross_product_sign_wide
 */
static int
incircle_sign_wide(double ax, double ay, double bx, double by, double cx,
  double cy, double dx, double dy)
{
  const double from[6] = {ax, ay, bx, by, cx, cy}, to[2] = {dx, dy};
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  DyadicWide *wd[2], *v[6];
  wide_vec_of_double(ar, to, wd, 2);
  for (int k = 0; k < 3; k++)
    wide_diff_from(ar, &from[2 * k], wd, &v[2 * k], 2);
  static const int cu[3] = {2, 4, 0}, cv[3] = {4, 0, 2};
  const DyadicWide *det = dyadic_wide_of_double(ar, 0.0);
  for (int k = 0; k < 3; k++)
  {
    const DyadicWide *lift = wide_dot(ar, &v[2 * k], &v[2 * k], 2);
    int u = cu[k], w = cv[k];
    const DyadicWide *cross = dyadic_wide_sub(ar,
      dyadic_wide_mul(ar, v[u], v[w + 1]),
      dyadic_wide_mul(ar, v[w], v[u + 1]));
    det = dyadic_wide_add(ar, det, dyadic_wide_mul(ar, lift, cross));
  }
  int sign = det->sign;
  dyadic_wide_arena_free(ar);
  return sign;
}

/**
 * @brief Return the sign of the incircle determinant of four points, computed
 * exactly from their coordinates
 * @details Each coordinate difference is its rounded value plus the error of
 * the rounding (#two_diff), the three lifts and the three cross products are
 * formed from those as expansions, and the three terms are added, so the last
 * component of the sum carries the sign of the determinant. Every product of
 * the expansions is a product of four components of the differences, exact
 * where the lowest set bits of the four reach that of the least subnormal and
 * the product stays below the largest double: each component of at least
 * 2^-268 in its lowest bit and below 2^250 keeps every product, lift, cross
 * product and term in range. Otherwise the sign is read on #DyadicWide
 * (#incircle_sign_wide), exact for any finite coordinates.
 */
static int
incircle_sign_exact(double ax, double ay, double bx, double by, double cx,
  double cy, double dx, double dy)
{
  /* The differences A - D, B - D and C - D, x then y */
  const double from[6] = {ax, ay, bx, by, cx, cy};
  const double to[6] = {dx, dy, dx, dy, dx, dy};
  double v[6][2];
  int vl[6];
  for (int i = 0; i < 6; i++)
  {
    double x, y;
    two_diff(from[i], to[i], &x, &y);
    vl[i] = 0;
    if (y != 0.0)
      v[i][vl[i]++] = y;
    if (x != 0.0 || vl[i] == 0)
      v[i][vl[i]++] = x;
    for (int j = 0; j < vl[i]; j++)
    {
      double c = v[i][j];
      if (c != 0.0 && (! (fabs(c) < 0x1p250) ||
          double_lowest_set_bit(c) < -268))
        return incircle_sign_wide(ax, ay, bx, by, cx, cy, dx, dy);
    }
  }
  double pa[8], pb[8], scratch[16], part[4];
  /* The lifts |A - D|^2, |B - D|^2, |C - D|^2 */
  double lift[3][16];
  int liftl[3];
  for (int k = 0; k < 3; k++)
  {
    const double *x = v[2 * k], *y = v[2 * k + 1];
    int lx = vl[2 * k], ly = vl[2 * k + 1];
    int l1 = expansion_product(lx, x, lx, x, pa, scratch, part);
    int l2 = expansion_product(ly, y, ly, y, pb, scratch, part);
    liftl[k] = expansion_sum(l1, pa, l2, pb, lift[k], scratch);
  }
  /* The cross products of (B, C), (C, A) and (A, B), each point taken from D */
  static const int cu[3] = {2, 4, 0}, cv[3] = {4, 0, 2};
  double cross[3][16];
  int crossl[3];
  for (int k = 0; k < 3; k++)
  {
    int u = cu[k], w = cv[k];
    int l1 = expansion_product(vl[u], v[u], vl[w + 1], v[w + 1], pa, scratch,
      part);
    int l2 = expansion_product(vl[w], v[w], vl[u + 1], v[u + 1], pb, scratch,
      part);
    for (int i = 0; i < l2; i++)
      pb[i] = - pb[i];
    crossl[k] = expansion_sum(l1, pa, l2, pb, cross[k], scratch);
  }
  /* The determinant, the sum of each lift times the cross product of the
   * other two points */
  double term[512], tmp[512], part2[32], acc[1536], acc2[1536];
  int accl = 0;
  for (int k = 0; k < 3; k++)
  {
    int tl = expansion_product(liftl[k], lift[k], crossl[k], cross[k], term,
      tmp, part2);
    if (accl == 0)
    {
      memcpy(acc, term, (size_t) tl * sizeof(double));
      accl = tl;
    }
    else
      accl = expansion_sum(accl, acc, tl, term, acc, acc2);
  }
  double top = acc[accl - 1];
  return (top > 0.0) ? 1 : ((top < 0.0) ? -1 : 0);
}

/**
 * @brief Return the sign of the incircle determinant of four points where its
 * evaluation on two doubles with a bound carries it, 0 for an exact zero, and
 * 2 where it cannot tell
 * @details The second filter between the one of #incircle_sign and
 * #incircle_sign_exact, for four points whose coordinate differences from D
 * are exact doubles, as those of nearby points are (Sterbenz). Each lift, each
 * cross product, each term and their sum carry the bound of their evaluation
 * (#DDBound, #ddb_mul, #ddb_add, #ddb_sub), and the sign is told where the
 * determinant lies beyond it (#ddb_sign_known). Where a difference is not
 * exact, or lies outside 2^-200 to 2^200, it declines. Mirrors
 * #point_motion_dwithin_filter, the second filter of a distance
 */
static int
incircle_sign_filter(double ax, double ay, double bx, double by, double cx,
  double cy, double dx, double dy)
{
  /* The differences A - D, B - D and C - D, x then y, each a double held
   * exactly */
  const double from[6] = {ax, ay, bx, by, cx, cy};
  const double to[6] = {dx, dy, dx, dy, dx, dy};
  DDBound v[6];
  for (int i = 0; i < 6; i++)
  {
    double h, err;
    two_diff(from[i], to[i], &h, &err);
    double m = fabs(h);
    if (err != 0.0 || (m != 0.0 && (m < 0x1p-200 || m > 0x1p200)))
      return 2;
    v[i] = ddb_of_double(h);
  }
  /* Each lift times the cross product of the other two points */
  static const int cu[3] = {2, 4, 0}, cv[3] = {4, 0, 2};
  DDBound det = ddb_of_double(0.0);
  for (int k = 0; k < 3; k++)
  {
    DDBound lift = ddb_add(ddb_mul(v[2 * k], v[2 * k]),
      ddb_mul(v[2 * k + 1], v[2 * k + 1]));
    int u = cu[k], w = cv[k];
    DDBound cross = ddb_sub(ddb_mul(v[u], v[w + 1]), ddb_mul(v[w], v[u + 1]));
    det = ddb_add(det, ddb_mul(lift, cross));
  }
  return ddb_sign_known(det);
}

/**
 * @brief Return the sign of the incircle determinant of four points that the
 * evaluation in double leaves undecided
 * @details The evaluation in pairs of doubles of #incircle_sign_filter is read
 * against its own bound, and where it cannot tell either the exact sign is
 * computed (#incircle_sign_exact). Kept out of #incircle_sign so that its
 * decided path saves no register for these calls
 */
static pg_noinline int
incircle_sign_undecided(double ax, double ay, double bx, double by,
  double cx, double cy, double dx, double dy)
{
  int sign = incircle_sign_filter(ax, ay, bx, by, cx, cy, dx, dy);
  if (sign != 2)
    return sign;
  return incircle_sign_exact(ax, ay, bx, by, cx, cy, dx, dy);
}

/**
 * @brief Return the sign of the incircle determinant of four points, decided
 * exactly
 * @details Positive where D lies inside the circle through A, B and C taken
 * counterclockwise, negative where it lies outside, and 0 exactly where the
 * four points lie on one circle. The determinant is evaluated in double and
 * read against Shewchuk's bound for it, formed from its own terms, where
 * every nonzero coordinate difference lies from 2^-240 to 2^250, so that no
 * product of two underflows; where it
 * cannot tell, the evaluation in pairs of doubles of #incircle_sign_filter
 * is read against its own bound. Both are filters, never tolerances, since
 * where neither can tell the exact sign is computed (#incircle_sign_exact)
 */
int
incircle_sign(double ax, double ay, double bx, double by, double cx,
  double cy, double dx, double dy)
{
  double adx = ax - dx, ady = ay - dy, bdx = bx - dx, bdy = by - dy;
  double cdx = cx - dx, cdy = cy - dy;
  double bdxcdy = bdx * cdy, cdxbdy = cdx * bdy;
  double cdxady = cdx * ady, adxcdy = adx * cdy;
  double adxbdy = adx * bdy, bdxady = bdx * ady;
  double alift = adx * adx + ady * ady;
  double blift = bdx * bdx + bdy * bdy;
  double clift = cdx * cdx + cdy * cdy;
  double det = alift * (bdxcdy - cdxbdy) + blift * (cdxady - adxcdy) +
    clift * (adxbdy - bdxady);
  double permanent = (fabs(bdxcdy) + fabs(cdxbdy)) * alift +
    (fabs(cdxady) + fabs(adxcdy)) * blift +
    (fabs(adxbdy) + fabs(bdxady)) * clift;
  double bound = (10.0 + 96.0 * DBL_EPSILON) * DBL_EPSILON * permanent;
  /* The bound holds where no product underflows: each nonzero difference of
   * at least 2^-240 keeps every product of two normal, and a later product
   * that underflows errs by far less than the bound, of at least 2^-1012.
   * The magnitudes of doubles order as their bits without the sign, so the
   * smallest nonzero one, read as the bits less one so that a zero is the
   * largest, is compared once. No bound is needed above: rounding is
   * monotone, so each term of the determinant is at most the term of the
   * permanent it is read against, and where any of them overflows the
   * permanent is infinite or not a number, which decides no sign */
  const double diff[6] = {adx, ady, bdx, bdy, cdx, cdy};
  uint64_t least = UINT64_MAX;
  for (int i = 0; i < 6; i++)
  {
    uint64_t bits;
    memcpy(&bits, &diff[i], sizeof(bits));
    least = Min(least, (bits & ~(UINT64_C(1) << 63)) - 1);
  }
  bool in_range = least >= ((uint64_t) (1023 - 240) << 52) - 1;
  if (in_range && det > bound)
    return 1;
  if (in_range && det < - bound)
    return -1;
  return incircle_sign_undecided(ax, ay, bx, by, cx, cy, dx, dy);
}

/*****************************************************************************
 * Where a straight segment meets a circular arc, decided exactly
 *****************************************************************************/

static double *
arcseg_arena_alloc(ArcsegArena *arena, int ndoubles)
{
  ndoubles = Max(ndoubles, 1);
  if (arena->used + ndoubles <= ARCSEG_ARENA_SIZE)
  {
    double *block = arena->buf + arena->used;
    arena->used += ndoubles;
    return block;
  }
  if (arena->n == arena->cap)
  {
    arena->cap = arena->cap ? 2 * arena->cap : 64;
    arena->blocks = arena->blocks ?
      repalloc(arena->blocks, sizeof(double *) * arena->cap) :
      palloc(sizeof(double *) * arena->cap);
  }
  double *block = palloc(sizeof(double) * ndoubles);
  arena->blocks[arena->n++] = block;
  return block;
}

/**
 * @brief Return true where the buffer of an arena holds room for
 * @p ndoubles past the values it holds
 * @details A sum or a product is formed in that room, at
 * `arena->buf + arena->used`, with its scratch (#arcseg_x_add,
 * #arcseg_x_mul), and its compressed result, written at the start of the
 * room, is all the arena keeps (#arcseg_arena_keep): the scratch, and the
 * components compression merges, cost no room after it
 */
static inline bool
arcseg_arena_room(const ArcsegArena *arena, int ndoubles)
{
  return arena->used + ndoubles <= ARCSEG_ARENA_SIZE;
}

/**
 * @brief Keep the first @p ndoubles of the room #arcseg_arena_room found
 */
static inline void
arcseg_arena_keep(ArcsegArena *arena, int ndoubles)
{
  arena->used += Max(ndoubles, 1);
  return;
}

void
arcseg_arena_free(ArcsegArena *arena)
{
  for (int i = 0; i < arena->n; i++)
    pfree(arena->blocks[i]);
  if (arena->blocks)
    pfree(arena->blocks);
  arena->blocks = NULL;
  arena->n = arena->cap = arena->used = 0;
  arena->unsafe = false;
  if (arena->warena)
  {
    dyadic_wide_arena_free(arena->warena);
    pfree(arena->warena);
    arena->warena = NULL;
  }
  return;
}

/* An empty arena, of expansions or, where @p wide is set, of #DyadicWide */
void
arcseg_arena_init(ArcsegArena *arena, bool wide)
{
  arena->used = arena->n = arena->cap = 0;
  arena->unsafe = false;
  arena->wide = wide;
  arena->filter = false;
  arena->keep = 0;
  arena->blocks = NULL;
  arena->warena = NULL;
  if (wide)
  {
    arena->warena = palloc(sizeof(DyadicWideArena));
    dyadic_wide_arena_init(arena->warena);
  }
  return;
}

/* An empty arena of doubles carrying a bound on their error, which answers
 * the signs it can tell before any expansion is formed (#ArcsegArena) */
void
arcseg_arena_init_filter(ArcsegArena *arena)
{
  arcseg_arena_init(arena, false);
  arena->filter = true;
  return;
}

/* An empty arena of expansions that keep their @p keep largest components,
 * the others folded into their bound, which holds each value within its
 * bound of the exact one as an expansion does at a fraction of its length
 * (#arcseg_x_kept) */
void
arcseg_arena_init_keep(ArcsegArena *arena, int keep)
{
  assert(keep > 0);
  arcseg_arena_init(arena, false);
  arena->keep = keep;
  return;
}

/* The sum of the magnitudes of the components of an expansion, read as
 * #arcseg_x_sign reads its last one */
static double
arcseg_x_mag(ArcsegExact a)
{
  double m = 0.0;
  for (int i = 0; i < a.n; i++)
    m += fabs(a.e[i]);
  return m * (1.0 + 0x1p-50);
}

/* An expansion of an arena that keeps some components (#ArcsegArena): the
 * components below the kept ones sum to at most the sum of their
 * magnitudes, which the bound carries, read in doubles as #arcseg_x_bounds
 * reads one: each of its additions loses at most an epsilon of it */
static ArcsegExact
arcseg_x_kept(const ArcsegArena *arena, ArcsegExact r)
{
  if (arena->keep <= 0 || r.n <= arena->keep)
    return r;
  int drop = r.n - arena->keep;
  ArcsegExact low = r;
  low.n = drop;
  r.err += arcseg_x_mag(low) * (1.0 + (double) drop * DBL_EPSILON) +
    0x1p-1074;
  r.e += drop;
  r.n = arena->keep;
  return r;
}

/* A value of a filter arena: one component and its bound */
static ArcsegExact
arcseg_x_filtered(ArcsegArena *arena, ArcsegFilter f)
{
  ArcsegExact r;
  r.w = NULL;
  r.e = arcseg_arena_alloc(arena, 1);
  r.e[0] = f.v;
  r.n = 1;
  r.err = f.e;
  /* A value or a bound that is not finite tells no sign */
  if (! isfinite(f.v) || ! isfinite(f.e))
    arena->unsafe = true;
  return r;
}

/* The value an arena that left its exact range hands for every sum and
 * product after: none of them is computed, as every answer of an unsafe
 * arena is discarded, and an expansion holding a component that overflowed
 * keeps every component of the values it is added to or multiplied by,
 * compression merging none of them, so that each later sum or product
 * would cost more than the last (#dx_spent) */
static ArcsegExact
arcseg_x_spent(ArcsegArena *arena)
{
  ArcsegExact r;
  r.e = arcseg_arena_alloc(arena, 1);
  r.e[0] = 0.0;
  r.n = 1;
  r.err = 0.0;
  r.w = NULL;
  return r;
}

/* A value of a wide arena */
static inline ArcsegExact
arcseg_w_value(DyadicWide *w)
{
  ArcsegExact r;
  r.e = NULL;
  r.n = 0;
  r.err = 0.0;
  r.w = w;
  return r;
}

ArcsegExact
arcseg_x_diff(ArcsegArena *arena, double a, double b)
{
  /* A filter arena reads the difference as #arcseg_f_diff bounds it */
  if (arena->filter)
    return arcseg_x_filtered(arena, arcseg_f_diff(a, b));
  if (arena->wide)
  {
    /* A double that is not finite has no exact value */
    if (arena->unsafe || ! isfinite(a) || ! isfinite(b))
    {
      arena->unsafe = true;
      return arcseg_x_spent(arena);
    }
    return arcseg_w_value(dyadic_wide_sub(arena->warena,
      dyadic_wide_of_double(arena->warena, a),
      dyadic_wide_of_double(arena->warena, b)));
  }
  ArcsegExact r;
  r.w = NULL;
  r.e = arcseg_arena_alloc(arena, 2);
  double x, y;
  two_sum(a, - b, &x, &y);
  /* A difference of two doubles past the largest double */
  if (! isfinite(x))
    arena->unsafe = true;
  r.err = 0.0;
  r.n = 0;
  if (y != 0.0)
    r.e[r.n++] = y;
  r.e[r.n++] = x;
  return r;
}

ArcsegExact
arcseg_x_add(ArcsegArena *arena, ArcsegExact a, ArcsegExact b)
{
  if (arena->unsafe)
    return arcseg_x_spent(arena);
  /* A filter arena reads the sum as #arcseg_f_add bounds it */
  if (arena->filter)
    return arcseg_x_filtered(arena, arcseg_f_add(arcseg_x_as_filter(a),
      arcseg_x_as_filter(b)));
  if (arena->wide)
    return arcseg_w_value(dyadic_wide_add(arena->warena, a.w, b.w));
  /* The last component of an expansion is its largest: past 2^1022 a sum
   * may pass the largest double, which no expansion holds */
  if ((a.n > 0 && ! (fabs(a.e[a.n - 1]) <= 0x1p+1022)) ||
      (b.n > 0 && ! (fabs(b.e[b.n - 1]) <= 0x1p+1022)))
  {
    arena->unsafe = true;
    return arcseg_x_spent(arena);
  }
  int cap = a.n + b.n;
  ArcsegExact r;
  r.w = NULL;
  double *room = arcseg_arena_room(arena, 2 * cap) ?
    arena->buf + arena->used : NULL;
  double *h;
  if (room)
  {
    r.e = room;
    h = room + cap;
  }
  else
  {
    h = arcseg_arena_alloc(arena, cap);
    r.e = arcseg_arena_alloc(arena, cap);
  }
  int hlen = expansion_sum(a.n, a.e, b.n, b.e, h, r.e);
  r.n = compress_expansion(hlen, h, r.e);
  if (room)
    arcseg_arena_keep(arena, r.n);
  r.err = (a.err + b.err) * (1.0 + 0x1p-50);
  return arcseg_x_kept(arena, r);
}

ArcsegExact
arcseg_x_scale(ArcsegArena *arena, ArcsegExact a, double k)
{
  if (arena->unsafe)
    return arcseg_x_spent(arena);
  /* A filter arena reads the product by a power of two as #arcseg_f_scale
   * bounds it */
  if (arena->filter)
    return arcseg_x_filtered(arena, arcseg_f_scale(arcseg_x_as_filter(a), k));
  if (arena->wide)
    return arcseg_w_value(dyadic_wide_mul(arena->warena, a.w,
      dyadic_wide_of_double(arena->warena, k)));
  /* A power of two scales every component exactly while each stays within
   * the normal range: for a power above one the last, the largest, at most
   * 2^1022, and for a power below one the first, the least, at least
   * 2^-1022. A negation is exact */
  if (a.n > 0 && ((fabs(k) > 1.0 && ! (fabs(a.e[a.n - 1] * k) <= 0x1p+1022)) ||
      (fabs(k) < 1.0 && a.e[0] != 0.0 && fabs(a.e[0] * k) < 0x1p-1022)))
  {
    arena->unsafe = true;
    return arcseg_x_spent(arena);
  }
  ArcsegExact r;
  r.w = NULL;
  r.e = arcseg_arena_alloc(arena, a.n);
  for (int i = 0; i < a.n; i++)
    r.e[i] = a.e[i] * k;
  r.n = a.n;
  /* The bound scaled by a power below one may round below the least
   * subnormal, which the bound then carries */
  r.err = a.err * fabs(k);
  if (fabs(k) < 1.0 && a.err > 0.0)
    r.err += 0x1p-1074;
  return r;
}

ArcsegExact
arcseg_x_sub(ArcsegArena *arena, ArcsegExact a, ArcsegExact b)
{
  return arcseg_x_add(arena, a, arcseg_x_scale(arena, b, -1.0));
}

ArcsegExact
arcseg_x_mul(ArcsegArena *arena, ArcsegExact a, ArcsegExact b)
{
  /* The product of two components is exact while its error term is a
   * double: the units of their last places multiply to at least the
   * smallest subnormal, 2^-1074, which holds where the product is at least
   * 2^-968. Below it each of the products of two components may lose up to
   * 2^-1074, which the bound of the result carries; above the largest double
   * nothing is kept. The components grow in magnitude */
  if (arena->unsafe)
    return arcseg_x_spent(arena);
  /* A filter arena reads the product as #arcseg_f_mul bounds it */
  if (arena->filter)
    return arcseg_x_filtered(arena, arcseg_f_mul(arcseg_x_as_filter(a),
      arcseg_x_as_filter(b)));
  if (arena->wide)
    return arcseg_w_value(dyadic_wide_mul(arena->warena, a.w, b.w));
  double under = 0.0;
  if (a.n > 0 && b.n > 0)
  {
    double lo = fabs(a.e[0]) * fabs(b.e[0]);
    double hi = fabs(a.e[a.n - 1]) * fabs(b.e[b.n - 1]);
    if (hi > 0x1p+1000)
    {
      arena->unsafe = true;
      return arcseg_x_spent(arena);
    }
    /* A product of two components that are not zero may itself round to
     * zero, which is underflow and not a zero component */
    if (a.e[0] != 0.0 && b.e[0] != 0.0 && lo < 0x1p-968)
      under = (double) a.n * (double) b.n * 0x1p-1072;
  }
  int cap = 2 * a.n * b.n;
  ArcsegExact r;
  r.w = NULL;
  double *room = arcseg_arena_room(arena, 2 * cap + 2 * a.n) ?
    arena->buf + arena->used : NULL;
  double *h, *part;
  if (room)
  {
    r.e = room;
    h = room + cap;
    part = h + cap;
  }
  else
  {
    h = arcseg_arena_alloc(arena, cap);
    part = arcseg_arena_alloc(arena, 2 * a.n);
    r.e = arcseg_arena_alloc(arena, cap);
  }
  int hlen = expansion_product(a.n, a.e, b.n, b.e, h, r.e, part);
  r.n = compress_expansion(hlen, h, r.e);
  if (room)
    arcseg_arena_keep(arena, r.n);
  r.err = 0.0;
  /* The bound is computed in doubles, which below the normal range round
   * to the nearest multiple of 2^-1074 and so may round it to zero: each of
   * its three products and two sums loses at most half of that */
  if (a.err > 0.0 || b.err > 0.0)
    r.err = (arcseg_x_mag(a) * b.err + arcseg_x_mag(b) * a.err +
      a.err * b.err) * (1.0 + 0x1p-50) + 0x1p-1071;
  r.err += under;
  return arcseg_x_kept(arena, r);
}

static inline int
arcseg_x_sign(ArcsegExact a)
{
  if (a.w)
    return a.w->sign;
  double last = a.n > 0 ? a.e[a.n - 1] : 0.0;
  return (last > 0.0) ? 1 : ((last < 0.0) ? -1 : 0);
}

/* The sign of #arcseg_x_sign, recording in the arena where the bound of the
 * expansion does not let the value's sign be told: the value is at least
 * its last component less the others, which together are smaller than it */
int
arcseg_x_sign_checked(ArcsegArena *arena, ArcsegExact a)
{
  /* A filter arena tells the sign #arcseg_f_sign tells, with its margin */
  if (arena->filter)
  {
    int s = arcseg_f_sign(arcseg_x_as_filter(a));
    if (s == 2)
    {
      arena->unsafe = true;
      return 0;
    }
    return s;
  }
  if (a.err > 0.0)
  {
    double low = (a.n > 0) ? fabs(a.e[a.n - 1]) : 0.0;
    for (int i = 0; i + 1 < a.n; i++)
      low -= fabs(a.e[i]);
    if (low * (1.0 - 0x1p-50) <= a.err)
      arena->unsafe = true;
  }
  return arcseg_x_sign(a);
}

/*****************************************************************************
 * Numbers of a tower of square roots, their signs decided exactly
 *****************************************************************************/

void
dyadic_ctx_init(DyadicCtx *ctx, bool wide)
{
  ctx->arena = &ctx->own;
  arcseg_arena_init(ctx->arena, false);
  ctx->wide = wide;
  ctx->filter = false;
  ctx->dd = false;
  dyadic_wide_arena_init(&ctx->warena);
  return;
}

void
dyadic_ctx_free(DyadicCtx *ctx)
{
  arcseg_arena_free(ctx->arena);
  dyadic_wide_arena_free(&ctx->warena);
  return;
}

/**
 * @brief Set an arithmetic whose expansions are taken from the arena of a
 * caller, in the arithmetic that arena holds: doubles carrying a bound on
 * their error, expansions or #DyadicWide (#arcseg_arena_init)
 * @details The context owns nothing: it is not freed, and its values live
 * as long as the arena does. Its own #DyadicWideArena is set empty, holding
 * no block, so that nothing reads it unset
 */
void
dyadic_ctx_of_arena(DyadicCtx *ctx, ArcsegArena *arena)
{
  ctx->arena = arena;
  ctx->wide = false;
  ctx->filter = false;
  ctx->dd = false;
  dyadic_wide_arena_init(&ctx->warena);
  return;
}

/* The sign of a value, the arena recording where an expansion may not
 * carry it (#arcseg_x_sign_checked) */
int
dx_sign(DyadicCtx *ctx, DyadicX a)
{
  if (ctx->filter)
  {
    /* An exact zero, as the coefficients a root does not reach, or a sign
     * the bound tells; any other leaves the question to the expansions */
    if (a.f.v == 0.0 && a.f.e == 0.0)
      return 0;
    int s = arcseg_f_sign(a.f);
    if (s == 2)
    {
      ctx->arena->unsafe = true;
      return 0;
    }
    return s;
  }
  if (ctx->dd)
  {
    if (ddb_is_zero(a.d))
      return 0;
    int s = ddb_sign(a.d);
    if (s == 0)
      ctx->arena->unsafe = true;
    return s;
  }
  if (ctx->wide)
    return a.w->sign;
  return arcseg_x_sign_checked(ctx->arena, a.x);
}

/* A value as a double and a bound on its error */
ArcsegFilter
dx_filter(const DyadicCtx *ctx, DyadicX a)
{
  ArcsegFilter r;
  if (ctx->filter)
    return a.f;
  if (ctx->dd)
  {
    /* The pair rounds once, its rounding error exactly (fast two-sum) */
    r.v = a.d.hi + a.d.lo;
    r.e = a.d.e + fabs(a.d.lo - (r.v - a.d.hi));
    return r;
  }
  if (ctx->wide)
  {
    r.v = dyadic_wide_approx_bound(a.w, &r.e);
    return r;
  }
  double s = 0.0, mag = 0.0;
  for (int i = 0; i < a.x.n; i++)
  {
    s += a.x.e[i];
    mag += fabs(a.x.e[i]);
  }
  r.v = s;
  r.e = (double) a.x.n * DBL_EPSILON * mag + a.x.err;
  return r;
}

/**
 * @brief Return a value of an exact arithmetic, expansions or #DyadicWide, as
 * a bounded pair of doubles, unbounded where it leaves their range
 * @details The expansion of a value is compressed by the operation that formed
 * it (#compress_expansion), as #ddb_of_expansion reads one
 */
DDBound
dx_pair(const DyadicCtx *ctx, DyadicX a)
{
  Assert(! ctx->filter && ! ctx->dd);
  DDBound r;
  if (ctx->wide)
    return ddb_of_wide(a.w, &r) ? r : ddb_unbounded();
  ddb_of_expansion(a.x.e, a.x.n, a.x.err, &r);
  return r;
}

/*****************************************************************************
 * Segments between tangent points, and the meetings they make
 *****************************************************************************/

/* Set the arithmetic of a tier of #dyadic_pred_run: 0 doubles with a bound
 * on their error, 1 pairs of doubles, 2 expansions, 3 #DyadicWide */
static void
dyadic_ctx_init_tier(DyadicCtx *ctx, int tier)
{
  dyadic_ctx_init(ctx, tier == DYADIC_TIERS - 1);
  ctx->filter = (tier == 0);
  ctx->dd = (tier == 1);
  return;
}

/* The answer of a question in the tiers from @p first on, each building its
 * points again, the first that tells it answering; the last tells every
 * question */
static int
dyadic_pred_run_from(DyadicPred fn, const void *arg, int first)
{
  int r = 2;
  for (int tier = first; tier < DYADIC_TIERS; tier++)
  {
    DyadicCtx ctx;
    dyadic_ctx_init_tier(&ctx, tier);
    r = fn(&ctx, arg);
    bool again = (r == 2) || dyadic_ctx_unsafe(&ctx);
    dyadic_ctx_free(&ctx);
    if (! again)
      return r;
  }
  return r;
}

/* The point the arenas of an arithmetic have reached, which
 * #dyadic_ctx_release returns them to */
static DyadicCtxMark
dyadic_ctx_mark(const DyadicCtx *ctx)
{
  DyadicCtxMark m;
  m.used = ctx->arena->used;
  m.nblocks = ctx->arena->n;
  m.wmark = dyadic_wide_arena_mark(&ctx->warena);
  return m;
}

/* Return the arenas of an arithmetic to a point they reached, every value
 * taken after it being released, and clear what its arithmetic recorded */
static void
dyadic_ctx_release(DyadicCtx *ctx, DyadicCtxMark m)
{
  for (int j = m.nblocks; j < ctx->arena->n; j++)
    pfree(ctx->arena->blocks[j]);
  ctx->arena->n = m.nblocks;
  ctx->arena->used = m.used;
  ctx->arena->unsafe = false;
  dyadic_wide_arena_release(&ctx->warena, m.wmark);
  return;
}

/* The answer of a question in expansions, and in #DyadicWide where those
 * leave their exact range, the question building its points again: the
 * tiers of #dyadic_pred_run past its filters, for a question whose own
 * filters read the first tiers */
static int
dyadic_pred_run_expansions(DyadicPred fn, const void *arg)
{
  return dyadic_pred_run_from(fn, arg, 2);
}

/* The answer of a question in doubles, then in pairs of doubles, each
 * carrying a bound on its error, then in expansions and in #DyadicWide where
 * those leave their exact range (#dyadic_pred_run_expansions) */
int
dyadic_pred_run(DyadicPred fn, const void *arg)
{
  return dyadic_pred_run_from(fn, arg, 0);
}

/**
 * @brief Set a question asked many times of one witness, whose shared parts
 * @p prep reads into @p states, an array of #DYADIC_TIERS values of
 * @p size bytes, and whose asks @p ask answers
 */
void
dyadic_prepared_init(DyadicPrepared *p, DyadicPrepFn prep, DyadicAskFn ask,
  void *states, size_t size)
{
  p->prep = prep;
  p->ask = ask;
  for (int i = 0; i < DYADIC_TIERS; i++)
  {
    p->ctx[i] = NULL;
    p->read[i] = 0;
  }
  p->states = (char *) states;
  p->size = size;
  return;
}

/**
 * @brief Return the answer of one ask of a question set by
 * #dyadic_prepared_init, through the tiers of #dyadic_pred_run
 * @details A tier first reads the shared part, once, and keeps it with the
 * point its arenas then reach; a tier that cannot read it is passed by every
 * ask. Each ask is answered in the first tier that tells it, and releases
 * what it took, so the next ask finds the arenas as the shared part left
 * them. The tier of #DyadicWide tells every ask
 */
int
dyadic_prepared_run(DyadicPrepared *p, const void *arg)
{
  int r = 2;
  for (int i = 0; i < DYADIC_TIERS; i++)
  {
    if (p->read[i] == 2)
      continue;
    void *state = p->states + (size_t) i * p->size;
    DyadicCtx *ctx = p->ctx[i];
    if (p->read[i] == 0)
    {
      ctx = p->ctx[i] = palloc(sizeof(DyadicCtx));
      dyadic_ctx_init_tier(ctx, i);
      r = p->prep(ctx, arg, state);
      if (r == 2 || dyadic_ctx_unsafe(ctx))
      {
        p->read[i] = 2;
        dyadic_ctx_free(ctx);
        pfree(ctx);
        p->ctx[i] = NULL;
        continue;
      }
      p->read[i] = 1;
      p->mark[i] = dyadic_ctx_mark(ctx);
    }
    r = p->ask(ctx, arg, state);
    bool unsafe = dyadic_ctx_unsafe(ctx);
    /* Release what the ask took */
    dyadic_ctx_release(ctx, p->mark[i]);
    if (r != 2 && ! unsafe)
      return r;
  }
  return r;
}

/**
 * @brief Free the arithmetic a question set by #dyadic_prepared_init kept
 */
void
dyadic_prepared_free(DyadicPrepared *p)
{
  for (int i = 0; i < DYADIC_TIERS; i++)
    if (p->ctx[i])
    {
      dyadic_ctx_free(p->ctx[i]);
      pfree(p->ctx[i]);
      p->ctx[i] = NULL;
    }
  return;
}

/* The sign of a polynomial in exact sums, written once in the arithmetic of
 * a #DyadicCtx, as #point_arc_within_pred writes its question: each sum a
 * term reads is the sum of its components, formed once, each term its
 * coefficient times its sums, and the sign that of the total, or 2 where the
 * tier of @p ctx cannot tell. A sum no term reads is never read, since a
 * caller sets only the sums of its question (#segment_square_least) */
static int
polynomial_sign_pred(DyadicCtx *ctx, const void *varg)
{
  const PolySignArg *a = (const PolySignArg *) varg;
  int nsums = 0;
  for (int i = 0; i < a->nterms; i++)
    for (int k = 0; k < a->terms[i].deg; k++)
      nsums = Max(nsums, a->terms[i].sum[k] + 1);
  DyadicX stack[POLY_SIGN_STACK_SUMS];
  bool formed_stack[POLY_SIGN_STACK_SUMS];
  DyadicX *sums = stack;
  bool *formed = formed_stack;
  if (nsums > POLY_SIGN_STACK_SUMS)
  {
    sums = palloc(sizeof(DyadicX) * nsums);
    formed = palloc(sizeof(bool) * nsums);
  }
  memset(formed, 0, sizeof(bool) * nsums);
  DyadicX total = dx_val(ctx, 0.0);
  for (int i = 0; i < a->nterms; i++)
  {
    DyadicX t = dx_val(ctx, a->terms[i].coef);
    for (int k = 0; k < a->terms[i].deg; k++)
    {
      int j = a->terms[i].sum[k];
      if (! formed[j])
      {
        const ExactSum *e = &a->sums[j];
        DyadicX v = dx_val(ctx, e->e[0]);
        for (int c = 1; c < e->n; c++)
          v = dx_add(ctx, v, dx_val(ctx, e->e[c]));
        sums[j] = v;
        formed[j] = true;
      }
      t = dx_mul(ctx, t, sums[j]);
    }
    total = dx_add(ctx, total, t);
  }
  int sign = dx_sign(ctx, total);
  if (sums != stack)
  {
    pfree(sums);
    pfree(formed);
  }
  return dyadic_ctx_unsafe(ctx) ? 2 : sign;
}

/**
 * @brief Return the sign of a polynomial in exact sums on the expression
 * ladder from its expansions on, exact for any finite sums
 * @details #polynomial_sign_exact reads it where its own filters cannot tell
 */
int
polynomial_sign_dyadic(const ExactSum *sums, const PolyTerm *terms,
  int nterms)
{
  PolySignArg arg = {sums, terms, nterms};
  return dyadic_pred_run_expansions(polynomial_sign_pred, &arg);
}

/* The components the total of #polynomial_sign_exact_pairs holds at most */
#define POLY_EXACT_PAIRS_TOTAL 32

/**
 * @brief Return the sign of a polynomial in exact sums where each of its
 * terms is exact in a pair of doubles, zero included, and 2 elsewhere
 * @details The certificate the all-exact branches of #cross_product_sign_exact
 * and #vector_triple_sign state for their own signs, written once for every
 * polynomial of the ladder: a sum of at most two components is a pair
 * exactly; the product of a pair and a sum is the sum of the products of
 * their components, each split exactly into two doubles where it does not
 * fall below DDB_EXACT_PRODUCT, as #ddb_mul reads a product of two doubles,
 * and the term stays a pair where those parts add up to at most two
 * components (#grow_expansion). The terms then add up exactly into an
 * expansion whose largest component carries the sign of the polynomial. A
 * term past a pair, the case of factors of many significant bits, answers 2,
 * and the expansions of the ladder decide it. A tie of inputs that span few
 * bits, where no bound can tell a zero, is thus decided in pairs
 * @param[in] sums Exact sums the terms refer to
 * @param[in] terms,nterms Terms of the polynomial and their number
 * @return -1, 0 or 1, or 2 where a term is not exact in a pair of doubles
 */
int
polynomial_sign_exact_pairs(const ExactSum *sums, const PolyTerm *terms,
  int nterms)
{
  double tot1[POLY_EXACT_PAIRS_TOTAL + 1], tot2[POLY_EXACT_PAIRS_TOTAL + 1];
  double *tot = tot1, *totbuf = tot2;
  int totlen = 0;
  for (int i = 0; i < nterms; i++)
  {
    if (terms[i].coef == 0.0)
      continue;
    /* The term as an expansion of at most two components */
    double t[2] = {terms[i].coef, 0.0};
    int tlen = 1;
    for (int k = 0; k < terms[i].deg && tlen > 0; k++)
    {
      const ExactSum *s = &sums[terms[i].sum[k]];
      if (s->n > 2)
        return 2;
      /* The products of the components, at most eight doubles; a product
       * splits exactly from DDB_EXACT_PRODUCT up, as #ddb_mul reads it */
      double h1[9], h2[9];
      double *h = h1, *hbuf = h2;
      int hlen = 0;
      for (int a = 0; a < tlen; a++)
        for (int b = 0; b < s->n; b++)
        {
          if (t[a] == 0.0 || s->e[b] == 0.0)
            continue;
          double pr[2];
          two_product(t[a], s->e[b], &pr[0], &pr[1]);
          if (! (fabs(pr[0]) >= DDB_EXACT_PRODUCT) || ! isfinite(pr[0]))
            return 2;
          for (int c = 0; c < 2; c++)
          {
            if (pr[c] == 0.0)
              continue;
            hlen = grow_expansion(hlen, h, pr[c], hbuf);
            double *sw = h;
            h = hbuf;
            hbuf = sw;
          }
        }
      if (hlen > 2)
        return 2;
      for (int c = 0; c < hlen; c++)
        t[c] = h[c];
      tlen = hlen;
    }
    for (int c = 0; c < tlen; c++)
    {
      if (t[c] == 0.0)
        continue;
      totlen = grow_expansion(totlen, tot, t[c], totbuf);
      double *sw = tot;
      tot = totbuf;
      totbuf = sw;
      if (totlen > POLY_EXACT_PAIRS_TOTAL)
        return 2;
    }
  }
  if (totlen == 0)
    return 0;
  double top = tot[totlen - 1];
  return (top > 0.0) - (top < 0.0);
}

/*****************************************************************************
 * Signs of sums of doubles and of functions linear over a segment
 *****************************************************************************/

/**
 * @brief Return in @p ar the sum of @p k doubles, exactly
 */
DyadicWide *
dyadic_wide_sum(DyadicWideArena *ar, const double *t, int k)
{
  DyadicWide *acc = dyadic_wide_alloc(ar, 1);
  for (int i = 0; i < k; i++)
    acc = dyadic_wide_add(ar, acc, dyadic_wide_of_double(ar, t[i]));
  return acc;
}
