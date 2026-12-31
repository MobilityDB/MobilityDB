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
 * @brief The double nearest the sine and cosine of input degrees
 * @details The cosine and sine of a double read as degrees are transcendental
 * except at the multiples of 30 (Niven), so no finite computation states them;
 * the double nearest each is decided exactly all the same. The angle is
 * reduced to [0, 45] by subtractions that are exact (Sterbenz), the rational
 * values are read from their table, and every other value is enclosed in an
 * interval of fixed-point integers: pi by Machin's formula, the sine and the
 * cosine by their Taylor series, each an alternating series of decreasing
 * terms whose next term bounds what it leaves out, every product and quotient
 * rounded outward. The one search for the nearest double,
 * #nearest_double_exact, reads the enclosure through its side function
 * #trig_side, which raises the precision until the interval lies clear of the
 * midpoint the search asks about. The geodetic position of decision D6 of the
 * cell walks is the vector of the doubles nearest cos(lat) cos(lon),
 * cos(lat) sin(lon) and sin(lat) (#lonlat_vector_nearest)
 */

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>
/* PostgreSQL */
#include <postgres.h>
/* PostGIS */
#include <liblwgeom.h>
#include <lwgeodetic.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <port/pg_bitutils.h>
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"

/* The precision, in bits below the leading bit of an angle, the enclosure
 * starts from, and the one beyond which it gives up: the distance from a sine
 * or cosine of a double to a midpoint between two doubles is far above it */
#define TRIG_FIRST_BITS 96
#define TRIG_LAST_BITS (1 << 15)

/*****************************************************************************
 * Fixed-point integers
 *****************************************************************************/

/* A non-negative integer of L 32-bit limbs, the lowest first, read as a value
 * at the scale 2^-S of its enclosure */

/* a = 2^k */
static void
fix_set_pow2(uint32_t *a, int L, int k)
{
  memset(a, 0, L * sizeof(uint32_t));
  a[k / 32] = (uint32_t) 1 << (k % 32);
}

static bool
fix_is_zero(const uint32_t *a, int L)
{
  for (int i = 0; i < L; i++)
    if (a[i])
      return false;
  return true;
}

/* a += 1 */
static void
fix_increment(uint32_t *a, int L)
{
  for (int i = 0; i < L; i++)
    if (++a[i] != 0)
      return;
  assert(false);
}

/* r = a + b */
static void
fix_add(const uint32_t *a, const uint32_t *b, uint32_t *r, int L)
{
  uint64_t carry = 0;
  for (int i = 0; i < L; i++)
  {
    uint64_t s = (uint64_t) a[i] + b[i] + carry;
    r[i] = (uint32_t) s;
    carry = s >> 32;
  }
  assert(carry == 0);
}

/* r = max(a - b, 0) */
static void
fix_sub_clamp(const uint32_t *a, const uint32_t *b, uint32_t *r, int L)
{
  uint64_t borrow = 0;
  for (int i = 0; i < L; i++)
  {
    uint64_t s = (uint64_t) a[i] - b[i] - borrow;
    r[i] = (uint32_t) s;
    borrow = (s >> 32) & 1;
  }
  if (borrow)
    memset(r, 0, L * sizeof(uint32_t));
}

/* r = a * m */
static void
fix_mul_small(const uint32_t *a, uint32_t m, uint32_t *r, int L)
{
  uint64_t carry = 0;
  for (int i = 0; i < L; i++)
  {
    uint64_t p = (uint64_t) a[i] * m + carry;
    r[i] = (uint32_t) p;
    carry = p >> 32;
  }
  assert(carry == 0);
}

/* r = a / d, rounded down or, where @p up, up */
static void
fix_div_small(const uint32_t *a, uint32_t d, uint32_t *r, int L, bool up)
{
  uint64_t rem = 0;
  for (int i = L - 1; i >= 0; i--)
  {
    uint64_t cur = (rem << 32) | a[i];
    r[i] = (uint32_t) (cur / d);
    rem = cur % d;
  }
  if (up && rem)
    fix_increment(r, L);
}

/* r = a / 2^k, rounded down or, where @p up, up */
static void
fix_shift_right(const uint32_t *a, int k, uint32_t *r, int L, bool up)
{
  int limbs = k / 32, bits = k % 32;
  bool lost = false;
  for (int i = 0; i < L && i <= limbs; i++)
  {
    if (i < limbs)
      lost |= a[i] != 0;
    else if (bits)
      lost |= (a[i] & (((uint32_t) 1 << bits) - 1)) != 0;
  }
  for (int i = 0; i < L; i++)
  {
    int j = i + limbs;
    uint64_t lo = (j < L) ? a[j] : 0, hi = (j + 1 < L) ? a[j + 1] : 0;
    r[i] = (uint32_t) (((hi << 32) | lo) >> bits);
  }
  if (up && lost)
    fix_increment(r, L);
}

/* r = a * b / 2^S, S a multiple of 32, rounded down or, where @p up, up */
static void
fix_mul(const uint32_t *a, const uint32_t *b, uint32_t *r, int L, int S,
  bool up)
{
  uint32_t *prod = palloc0(2 * L * sizeof(uint32_t));
  for (int i = 0; i < L; i++)
  {
    if (! a[i])
      continue;
    uint64_t carry = 0;
    for (int j = 0; j < L; j++)
    {
      uint64_t p = (uint64_t) a[i] * b[j] + prod[i + j] + carry;
      prod[i + j] = (uint32_t) p;
      carry = p >> 32;
    }
    prod[i + L] = (uint32_t) carry;
  }
  int shift = S / 32;
  bool lost = false;
  for (int i = 0; i < shift; i++)
    lost |= prod[i] != 0;
  for (int i = 0; i < L; i++)
    r[i] = prod[i + shift];
  for (int i = L + shift; i < 2 * L; i++)
    assert(prod[i] == 0);
  pfree(prod);
  if (up && lost)
    fix_increment(r, L);
}

/* p = p * m, m of at most 64 bits */
static void
fix_mul_u64(uint32_t *p, uint64_t m, int L)
{
  uint32_t *u = palloc(L * sizeof(uint32_t));
  fix_mul_small(p, (uint32_t) (m >> 32), u, L);
  fix_mul_small(p, (uint32_t) m, p, L);
  assert(u[L - 1] == 0);
  uint64_t carry = 0;
  for (int i = 0; i < L; i++)
  {
    uint64_t s = (uint64_t) p[i] + (i > 0 ? u[i - 1] : 0) + carry;
    p[i] = (uint32_t) s;
    carry = s >> 32;
  }
  assert(carry == 0);
  pfree(u);
}

/*****************************************************************************
 * The enclosures
 *****************************************************************************/

/**
 * @brief Enclose atan(1/k) at the scale 2^-S in [lo, hi]
 * @details The series sum of (-1)^n / ((2n+1) k^(2n+1)) alternates with
 * decreasing terms, so a partial sum is off by less than its next term; each
 * power is read rounded down for @p lo and up for @p hi
 */
static void
fix_atan_inv(uint32_t k, uint32_t *lo, uint32_t *hi, int L, int S)
{
  uint32_t *plo = palloc(L * sizeof(uint32_t));
  uint32_t *phi = palloc(L * sizeof(uint32_t));
  uint32_t *t = palloc(L * sizeof(uint32_t));
  memset(lo, 0, L * sizeof(uint32_t));
  memset(hi, 0, L * sizeof(uint32_t));
  fix_set_pow2(plo, L, S);
  fix_div_small(plo, k, phi, L, true);
  fix_div_small(plo, k, plo, L, false);
  for (uint32_t n = 0; ; n++)
  {
    if (fix_is_zero(plo, L))
    {
      /* The terms left are below the power read up */
      fix_sub_clamp(lo, phi, lo, L);
      fix_add(hi, phi, hi, L);
      break;
    }
    if (n % 2 == 0)
    {
      fix_div_small(plo, 2 * n + 1, t, L, false);
      fix_add(lo, t, lo, L);
      fix_div_small(phi, 2 * n + 1, t, L, true);
      fix_add(hi, t, hi, L);
    }
    else
    {
      fix_div_small(phi, 2 * n + 1, t, L, true);
      fix_sub_clamp(lo, t, lo, L);
      fix_div_small(plo, 2 * n + 1, t, L, false);
      fix_sub_clamp(hi, t, hi, L);
    }
    fix_div_small(plo, k * k, plo, L, false);
    fix_div_small(phi, k * k, phi, L, true);
  }
  pfree(plo); pfree(phi); pfree(t);
}

/* floor(pi 2^2048), 32-bit limbs, the lowest first, computed in mpmath at
 * 2300 and 4000 bits, which agree; every vector trig_nearest_unit states
 * reads it */
#define PI_TABLE_BITS 2048
static const uint32_t PI_TABLE[PI_TABLE_BITS / 32 + 1] = {
  0x7c72e993, 0xa15486af, 0x1141e8ce, 0xb4cc5c34, 0x2aab10b6, 0x55ca396a,
  0x63e81440, 0x57489862, 0xaa55ab94, 0xe65525f3, 0x55605c60, 0x78af2fda,
  0xbd314b27, 0xd71577c1, 0xb01e8a3e, 0x6c9e0e8b, 0x603a180e, 0x8e79dcb0,
  0xb8db38ef, 0xca417918, 0x286085f0, 0xc5d1b023, 0x2af26013, 0x9c30d539,
  0xc25a59b5, 0x7b54a41d, 0x82154aee, 0x718bcd58, 0x728eb658, 0x0d95748f,
  0xf4933d7e, 0xa458fea3, 0x71574e69, 0x636920d8, 0x858efc16, 0x0801f2e2,
  0xb3916cf7, 0x24a19947, 0xf12c7f99, 0xba7c9045, 0x6a267e96, 0xb8e1afed,
  0xd01adfb7, 0x2ffd72db, 0x98dfb5ac, 0xd1310ba6, 0x8979fb1b, 0x9216d5d9,
  0xb5470917, 0x3f84d5b5, 0xc97c50dd, 0xc0ac29b7, 0x34e90c6c, 0xbe5466cf,
  0x38d01377, 0x452821e6, 0xec4e6c89, 0x082efa98, 0x299f31d0, 0xa4093822,
  0x03707344, 0x13198a2e, 0x85a308d3, 0x243f6a88, 0x00000003,
};

/* floor(180 / pi 2^2048), 32-bit limbs, the lowest first, computed as
 * #PI_TABLE is, in mpmath at 2300 and 4000 bits, which agree, and lying in
 * the bracket #PI_TABLE gives; #degree_angle_enclose reads it */
#define DEG_TABLE_BITS 2048
static const uint32_t DEG_TABLE[DEG_TABLE_BITS / 32 + 1] = {
  0x5940b061, 0xfa6ef8e9, 0xa8ad6367, 0xa37fb02b, 0x81c03402, 0xd88227fb,
  0x525e3fa1, 0x5ba877d8, 0x9ecbd806, 0xef9e3198, 0x12c612a9, 0x2d8f11ad,
  0xa99338f2, 0x0eb27e5f, 0x5db73af1, 0x0f9f81b1, 0x2ca956cc, 0x1e238083,
  0x3a7bc73c, 0xebf21d1b, 0x4064a6b1, 0xb7f8e36d, 0x5ce580f3, 0xba011c3b,
  0x79db066d, 0xa9082376, 0xc363da72, 0x3d1ef8f4, 0x17b2b4ee, 0xf65fa445,
  0xa107a669, 0x748a6106, 0xeed6e553, 0x2ff7aa48, 0xadb853fb, 0xdeb24a13,
  0xfd616a71, 0x652894d3, 0xa7aa5d0c, 0x168c2afd, 0x0df7759a, 0x3d656ff4,
  0xc99824c9, 0x06899720, 0x2b425fff, 0x3d455038, 0x699262ee, 0x20ff6d9b,
  0x6dd616ba, 0xbdc6f832, 0x48a4cc1d, 0x5684a816, 0x73ad5e31, 0x35ba7e47,
  0x4f5c22c2, 0x62cec07b, 0x4e03645a, 0x689d0a6c, 0x2fc0b733, 0x20a897df,
  0x3495f5cd, 0xa5d4dfd0, 0x83ef70c2, 0x4bb834c7, 0x00000039,
};

/**
 * @brief Enclose pi at the scale 2^-S in [lo, hi]
 * @details Up to #PI_TABLE_BITS, lo is the table shifted down, the floor of
 * a floor being the floor, and hi is lo + 1; beyond, Machin's formula
 * pi = 16 atan(1/5) - 4 atan(1/239)
 */
static void
fix_pi(uint32_t *lo, uint32_t *hi, int L, int S)
{
  if (S <= PI_TABLE_BITS)
  {
    int n = PI_TABLE_BITS / 32 + 1;
    uint32_t *t = palloc0(Max(L, n) * sizeof(uint32_t));
    memcpy(t, PI_TABLE, n * sizeof(uint32_t));
    fix_shift_right(t, PI_TABLE_BITS - S, t, Max(L, n), false);
    memcpy(lo, t, L * sizeof(uint32_t));
    pfree(t);
    memcpy(hi, lo, L * sizeof(uint32_t));
    fix_increment(hi, L);
    return;
  }
  uint32_t *alo = palloc(L * sizeof(uint32_t));
  uint32_t *ahi = palloc(L * sizeof(uint32_t));
  uint32_t *blo = palloc(L * sizeof(uint32_t));
  uint32_t *bhi = palloc(L * sizeof(uint32_t));
  fix_atan_inv(5, alo, ahi, L, S);
  fix_atan_inv(239, blo, bhi, L, S);
  fix_mul_small(alo, 16, alo, L);
  fix_mul_small(ahi, 16, ahi, L);
  fix_mul_small(blo, 4, blo, L);
  fix_mul_small(bhi, 4, bhi, L);
  fix_sub_clamp(alo, bhi, lo, L);
  fix_sub_clamp(ahi, blo, hi, L);
  pfree(alo); pfree(ahi); pfree(blo); pfree(bhi);
}

/**
 * @brief Enclose the sine or the cosine of @p a degrees, 0 < @p a <= 45, at
 * the scale 2^-S in [lo, hi]
 * @details The radians x = a pi / 180 are read from the enclosure of pi and
 * the exact double @p a; the Taylor series of the sine (x - x^3/3! + ...) and
 * of the cosine (1 - x^2/2! + ...) alternate with decreasing terms as x < 1,
 * so the sum stops at a term of at most one unit, which bounds the rest
 */
static void fix_trig_fixed(const uint32_t *xlo, const uint32_t *xhi,
  bool is_sin, uint32_t *lo, uint32_t *hi, int L, int S);

static void
fix_trig(double a, bool is_sin, uint32_t *lo, uint32_t *hi, int L, int S)
{
  uint32_t *xlo = palloc(L * sizeof(uint32_t));
  uint32_t *xhi = palloc(L * sizeof(uint32_t));

  /* a = m 2^e exactly, m an integer of 53 bits */
  int e;
  double frac = frexp(a, &e);
  uint64_t m = (uint64_t) ldexp(frac, 53);
  e -= 53;
  assert(e < 0);
  /* x = m pi 2^e / 180, rounded outward */
  fix_pi(xlo, xhi, L, S);
  fix_mul_u64(xlo, m, L);
  fix_mul_u64(xhi, m, L);
  fix_shift_right(xlo, - e, xlo, L, false);
  fix_shift_right(xhi, - e, xhi, L, true);
  fix_div_small(xlo, 180, xlo, L, false);
  fix_div_small(xhi, 180, xhi, L, true);
  fix_trig_fixed(xlo, xhi, is_sin, lo, hi, L, S);
  pfree(xlo); pfree(xhi);
}

/**
 * @brief Enclose the sine or the cosine of every radian angle of
 * [@p xlo, @p xhi] at the scale 2^-S in [lo, hi], 0 <= xlo <= xhi < 1
 * @details The series of #fix_trig on an angle given by its enclosure: each
 * term is read from the end of the interval that moves the bound outward, so
 * the bounds hold over the whole interval
 */
static void
fix_trig_fixed(const uint32_t *xlo, const uint32_t *xhi, bool is_sin,
  uint32_t *lo, uint32_t *hi, int L, int S)
{
  uint32_t *x2lo = palloc(L * sizeof(uint32_t));
  uint32_t *x2hi = palloc(L * sizeof(uint32_t));
  uint32_t *tlo = palloc(L * sizeof(uint32_t));
  uint32_t *thi = palloc(L * sizeof(uint32_t));

  fix_mul(xlo, xlo, x2lo, L, S, false);
  fix_mul(xhi, xhi, x2hi, L, S, true);

  /* The first term: x for the sine, 1 for the cosine */
  if (is_sin)
  {
    memcpy(tlo, xlo, L * sizeof(uint32_t));
    memcpy(thi, xhi, L * sizeof(uint32_t));
  }
  else
  {
    fix_set_pow2(tlo, L, S);
    fix_set_pow2(thi, L, S);
  }
  memcpy(lo, tlo, L * sizeof(uint32_t));
  memcpy(hi, thi, L * sizeof(uint32_t));
  for (uint32_t k = 1; ; k++)
  {
    /* The next term: the last times x^2 / ((2k)(2k+1)) or ((2k-1)(2k)) */
    uint32_t d1 = is_sin ? 2 * k : 2 * k - 1, d = d1 * (d1 + 1);
    fix_mul(tlo, x2lo, tlo, L, S, false);
    fix_div_small(tlo, d, tlo, L, false);
    fix_mul(thi, x2hi, thi, L, S, true);
    fix_div_small(thi, d, thi, L, true);
    bool last = thi[0] <= 1;
    for (int i = 1; i < L && last; i++)
      last = thi[i] == 0;
    if (last)
    {
      /* The rest is less than this term */
      fix_sub_clamp(lo, thi, lo, L);
      fix_add(hi, thi, hi, L);
      break;
    }
    if (k % 2)
    {
      fix_sub_clamp(lo, thi, lo, L);
      fix_sub_clamp(hi, tlo, hi, L);
    }
    else
    {
      fix_add(lo, tlo, lo, L);
      fix_add(hi, thi, hi, L);
    }
  }
  pfree(x2lo); pfree(x2hi);
  pfree(tlo); pfree(thi);
}

/*****************************************************************************
 * The reduction and the products
 *****************************************************************************/

/* A factor of a product: the sine or the cosine of degrees, reduced */
typedef struct
{
  int sign;         /**< -1 or 1 */
  bool is_sin;      /**< Sine (true) or cosine (false) of @p a */
  double a;         /**< Degrees in [0, 45] */
} TrigFactor;

/**
 * @brief Reduce the sine or the cosine of @p deg degrees to the sine or the
 * cosine of an angle in [0, 45], every step exact
 * @details fmod by 360 is exact; 360 - r, 180 - r and 90 - r are exact as r
 * lies within a factor 2 of the subtrahend (Sterbenz)
 */
static void
trig_reduce(double deg, bool is_sin, TrigFactor *f)
{
  f->sign = 1;
  f->is_sin = is_sin;
  double r = fmod(deg, 360.0);
  if (r < 0)
  {
    r = - r;
    if (is_sin)
      f->sign = - f->sign;
  }
  if (r > 180.0)
  {
    r = 360.0 - r;
    if (is_sin)
      f->sign = - f->sign;
  }
  if (r > 90.0)
  {
    r = 180.0 - r;
    if (! is_sin)
      f->sign = - f->sign;
  }
  if (r > 45.0)
  {
    r = 90.0 - r;
    f->is_sin = ! f->is_sin;
  }
  f->a = r;
}

/**
 * @brief Return in @p num the value of a reduced factor where it is rational
 * (Niven: 0, 1/2 or 1 on [0, 45]) and true, else false
 */
static bool
trig_factor_exact(const TrigFactor *f, double *num)
{
  if (f->a == 0.0)
  {
    *num = f->is_sin ? 0.0 : 1.0;
    return true;
  }
  if (f->a == 30.0 && f->is_sin)
  {
    *num = 0.5;
    return true;
  }
  return false;
}

/* The product a side function reads: its factors and its current enclosure */
typedef struct
{
  int nfactors;           /**< Number of irrational factors, 1 or 2 */
  TrigFactor f[2];        /**< Those factors */
  int sign;               /**< Sign of the product */
  int halves;             /**< Number of rational factors 1/2 */
  int bits;               /**< Precision of the enclosure */
  int exp;                /**< Weight of the lowest bit of the bounds */
  int n64;                /**< Number of 64-bit limbs of each bound */
  uint64 *lo64, *hi64;    /**< The bounds of the magnitude */
} TrigProduct;

/**
 * @brief Enclose the magnitude of a product at a precision of @p bits
 */
static void
trig_product_enclose(TrigProduct *p, int bits)
{
  /* The scale keeps @p bits below the leading bit of the smallest angle */
  int lead = 0;
  for (int i = 0; i < p->nfactors; i++)
  {
    int e = ilogb(p->f[i].a);
    if (- e > lead)
      lead = - e;
  }
  int S = ((bits + lead + 64 + 31) / 32) * 32;
  int L = S / 32 + 4;
  uint32_t *lo = palloc(L * sizeof(uint32_t));
  uint32_t *hi = palloc(L * sizeof(uint32_t));
  fix_trig(p->f[0].a, p->f[0].is_sin, lo, hi, L, S);
  if (p->nfactors == 2)
  {
    uint32_t *lo2 = palloc(L * sizeof(uint32_t));
    uint32_t *hi2 = palloc(L * sizeof(uint32_t));
    fix_trig(p->f[1].a, p->f[1].is_sin, lo2, hi2, L, S);
    fix_mul(lo, lo2, lo, L, S, false);
    fix_mul(hi, hi2, hi, L, S, true);
    pfree(lo2); pfree(hi2);
  }
  int n64 = (L + 1) / 2;
  if (p->lo64)
  {
    pfree(p->lo64);
    pfree(p->hi64);
  }
  p->lo64 = palloc0(n64 * sizeof(uint64));
  p->hi64 = palloc0(n64 * sizeof(uint64));
  for (int i = 0; i < L; i++)
  {
    p->lo64[i / 2] |= (uint64) lo[i] << (32 * (i % 2));
    p->hi64[i / 2] |= (uint64) hi[i] << (32 * (i % 2));
  }
  pfree(lo); pfree(hi);
  p->bits = bits;
  /* A rational factor 1/2 moves the weight of the lowest bit */
  p->exp = - S - p->halves;
  p->n64 = n64;
}

/**
 * @brief Return the sign of a product of sines and cosines less @p mid,
 * raising the precision of its enclosure until it lies clear of @p mid
 * @note The product is irrational, so it is never the dyadic @p mid
 */
static int
trig_side(DyadicWideArena *ar, const DyadicWide *mid, const void *arg)
{
  TrigProduct *p = *(TrigProduct * const *) arg;
  while (true)
  {
    /* The product lies between sign * lo and sign * hi */
    int clo = dyadic_wide_cmp_fixed(ar, mid, p->sign, p->lo64, p->n64, p->exp);
    int chi = dyadic_wide_cmp_fixed(ar, mid, p->sign, p->hi64, p->n64, p->exp);
    if (p->sign > 0)
    {
      if (clo < 0)
        return 1;
      if (chi > 0)
        return -1;
    }
    else
    {
      if (chi < 0)
        return 1;
      if (clo > 0)
        return -1;
    }
    if (p->bits >= TRIG_LAST_BITS)
    {
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "The nearest double of a sine or a cosine is undecided");
      return 0;
    }
    trig_product_enclose(p, 2 * p->bits);
  }
}

/**
 * @brief Return the double nearest the product of the sines and cosines of
 * the degrees of @p deg, @p is_sin telling which of each
 * @param[in] deg,is_sin The factors
 * @param[in] n Number of factors, 1 or 2
 */
static double
trig_product_nearest(const double *deg, const bool *is_sin, int n)
{
  TrigProduct p;
  memset(&p, 0, sizeof(p));
  p.sign = 1;
  double exact = 1.0, approx = 1.0;
  for (int i = 0; i < n; i++)
  {
    if (! isfinite(deg[i]))
      return NAN;
    TrigFactor f;
    trig_reduce(deg[i], is_sin[i], &f);
    p.sign *= f.sign;
    double num;
    if (trig_factor_exact(&f, &num))
    {
      exact *= num;
      if (num == 0.5)
        p.halves++;
      continue;
    }
    p.f[p.nfactors++] = f;
    double rad = f.a * (M_PI / 180.0);
    approx *= f.is_sin ? sin(rad) : cos(rad);
  }
  /* A product of 0, 1/2 and 1 is a double; the value 0 is +0 */
  if (exact == 0.0)
    return 0.0;
  if (p.nfactors == 0)
    return p.sign * exact;
  trig_product_enclose(&p, TRIG_FIRST_BITS);
  TrigProduct *pp = &p;
  double result = nearest_double_exact(p.sign * exact * approx, trig_side,
    &pp);
  pfree(p.lo64);
  pfree(p.hi64);
  return result;
}

/*****************************************************************************
 * The angle between two exact vectors
 *****************************************************************************/

/* -1, 0 or 1 as a < b, a = b or a > b */
static int
fix_cmp(const uint32_t *a, const uint32_t *b, int L)
{
  for (int i = L - 1; i >= 0; i--)
    if (a[i] != b[i])
      return a[i] < b[i] ? -1 : 1;
  return 0;
}

/* Index of the highest set bit, -1 for 0 */
static int
fix_top_bit(const uint32_t *a, int L)
{
  for (int i = L - 1; i >= 0; i--)
    if (a[i])
    {
      int b = 31;
      while (! ((a[i] >> b) & 1))
        b--;
      return 32 * i + b;
    }
  return -1;
}

/* The 64-bit limbs of an integer of @p L 32-bit limbs, the lowest first, in
 * `(L + 1) / 2` limbs, and their number, the highest not 0 */
static int
fix_to_limbs(const uint32_t *a, int L, uint64 *o)
{
  int n = (L + 1) / 2;
  for (int i = 0; i < n; i++)
    o[i] = (uint64) a[2 * i] |
      ((2 * i + 1 < L) ? (uint64) a[2 * i + 1] << 32 : 0);
  while (n > 0 && o[n - 1] == 0)
    n--;
  return n;
}

/* An integer of @p L 32-bit limbs from @p n 64-bit limbs, which it holds */
static void
fix_of_limbs(const uint64 *o, int n, uint32_t *a, int L)
{
  for (int i = 0; i < L; i++)
    a[i] = (i / 2 < n) ? (uint32_t) (o[i / 2] >> (32 * (i % 2))) : 0;
}

/* Number of 64-bit words of scratch the square root and the quotient take
 * on the stack, more being allocated */
#define FIX_LIMBS_STACK 192

/* r = floor(sqrt(a)), or its ceiling where @p up, on the limbs of the wide
 * number (#wide_limbs_isqrt); r may be a */
static void
fix_isqrt(const uint32_t *a, uint32_t *r, int L, bool up)
{
  int n64 = (L + 1) / 2;
  size_t need = (size_t) n64 + (size_t) (n64 / 2 + 2);
  uint64 sbuf[FIX_LIMBS_STACK];
  uint64 *buf = (need <= FIX_LIMBS_STACK) ? sbuf :
    palloc(sizeof(uint64) * need);
  uint64 *n = buf, *x = buf + n64;
  int nn = fix_to_limbs(a, L, n);
  bool exact;
  int nx = wide_limbs_isqrt(n, nn, x, &exact);
  /* The root of an integer below 2^(32 L) is below 2^(16 L), so one more
   * stays within the limbs */
  if (up && ! exact)
  {
    int i = 0;
    while (i < nx && ++x[i] == 0)
      i++;
    if (i == nx)
      x[nx++] = 1;
  }
  fix_of_limbs(x, nx, r, L);
  if (buf != sbuf)
    pfree(buf);
}

/* q = floor(a 2^k / d), or its ceiling where @p up, on the limbs of the wide
 * number (#wide_limbs_divmod), d not 0 and the quotient within the limbs;
 * q may be a or d */
static void
fix_div_shift(const uint32_t *a, int k, const uint32_t *d, uint32_t *q,
  int L, bool up)
{
  int n64 = (L + 1) / 2, ks = k / 64;
  int nu_cap = n64 + ks + 1;
  size_t need = 2 * (size_t) nu_cap + 2 * (size_t) n64 + 1;
  uint64 sbuf[FIX_LIMBS_STACK];
  uint64 *buf = (need <= FIX_LIMBS_STACK) ? sbuf :
    palloc(sizeof(uint64) * need);
  uint64 *u = buf, *dv = u + nu_cap, *qt = dv + n64, *rm = qt + nu_cap + 1;
  /* a 2^k: the limbs of a moved up by ks limbs and kb bits */
  memset(u, 0, sizeof(uint64) * (size_t) nu_cap);
  int na = fix_to_limbs(a, L, u + ks);
  int nu = 0;
  if (na)
  {
    nu = na + ks;
    int kb = k % 64;
    if (kb)
    {
      for (int i = nu; i > ks; i--)
        u[i] = (u[i] << kb) | (u[i - 1] >> (64 - kb));
      u[ks] <<= kb;
      nu++;
    }
  }
  int nd = fix_to_limbs(d, L, dv);
  int nq = 0, nr = 0;
  if (nu)
    nq = wide_limbs_divmod(u, nu, dv, nd, qt, rm, &nr);
  if (up && nr)
  {
    int i = 0;
    while (i < nq && ++qt[i] == 0)
      i++;
    if (i == nq)
      qt[nq++] = 1;
  }
  fix_of_limbs(qt, nq, q, L);
  if (buf != sbuf)
    pfree(buf);
}

/**
 * @brief Bound atan(t), 0 <= t <= 1 at the scale 2^-K, below or, where @p up,
 * above, K a multiple of 32
 * @details Two halvings, t / (1 + sqrt(1 + t^2)) each, an increasing
 * function read rounded in the direction of the bound, bring t below
 * tan(pi / 16); the series of the arctangent alternates with decreasing
 * terms there, each power carried in two chains, one rounded up and one
 * down, so every term is bounded in the direction its sign needs; it stops
 * at a term of at most one unit, which bounds the rest; the result is four
 * times that sum
 */
static void
fix_atan_bound(const uint32_t *t, uint32_t *r, int L, int K, bool up)
{
  uint32_t *u = palloc(L * sizeof(uint32_t));
  uint32_t *w = palloc(L * sizeof(uint32_t));
  uint32_t *one = palloc(L * sizeof(uint32_t));
  uint32_t *pup = palloc(L * sizeof(uint32_t));
  uint32_t *pdn = palloc(L * sizeof(uint32_t));
  uint32_t *u2up = palloc(L * sizeof(uint32_t));
  uint32_t *u2dn = palloc(L * sizeof(uint32_t));
  memcpy(u, t, L * sizeof(uint32_t));
  for (int h = 0; h < 2; h++)
  {
    /* w = 2^(2K) + u^2 exactly, its square root at the scale 2^-K rounded
     * against the bound, so the denominator moves the quotient its way */
    fix_mul(u, u, w, L, 0, false);
    fix_set_pow2(one, L, 2 * K);
    fix_add(w, one, w, L);
    fix_isqrt(w, w, L, ! up);
    fix_set_pow2(one, L, K);
    fix_add(w, one, w, L);
    fix_div_shift(u, K, w, u, L, up);
  }
  /* The series u - u^3/3 + u^5/5 - ... */
  fix_mul(u, u, u2up, L, K, true);
  fix_mul(u, u, u2dn, L, K, false);
  memcpy(pup, u, L * sizeof(uint32_t));
  memcpy(pdn, u, L * sizeof(uint32_t));
  memset(r, 0, L * sizeof(uint32_t));
  for (uint32_t n = 0; ; n++)
  {
    /* The term is added where n is even, subtracted where odd: an upper
     * bound adds the larger of a positive term, subtracts the smaller of a
     * negative one, and a lower bound the reverse */
    bool large = (n % 2 == 0) == up;
    fix_div_small(large ? pup : pdn, 2 * n + 1, w, L, large);
    uint32_t *wmax = palloc(L * sizeof(uint32_t));
    fix_div_small(pup, 2 * n + 1, wmax, L, true);
    bool last = fix_top_bit(wmax, L) <= 0;
    pfree(wmax);
    if (last)
    {
      /* The rest, this term included, is at most one unit */
      fix_set_pow2(one, L, 0);
      if (up)
        fix_add(r, one, r, L);
      else
        fix_sub_clamp(r, one, r, L);
      break;
    }
    if (n % 2 == 0)
      fix_add(r, w, r, L);
    else
      fix_sub_clamp(r, w, r, L);
    fix_mul(pup, u2up, pup, L, K, true);
    fix_mul(pdn, u2dn, pdn, L, K, false);
  }
  fix_mul_small(r, 4, r, L);
  pfree(u); pfree(w); pfree(one); pfree(pup); pfree(pdn);
  pfree(u2up); pfree(u2dn);
}

/* Bound atan2(y, x), y, x >= 0 at the scale 2^-K, x and y not both 0, below
 * or, where @p up, above */
static void
fix_atan2_bound(const uint32_t *y, const uint32_t *x, uint32_t *r, int L,
  int K, bool up)
{
  uint32_t *t = palloc(L * sizeof(uint32_t));
  if (fix_is_zero(y, L))
    memset(r, 0, L * sizeof(uint32_t));
  else if (fix_cmp(y, x, L) <= 0)
  {
    fix_div_shift(y, K, x, t, L, up);
    fix_atan_bound(t, r, L, K, up);
  }
  else
  {
    /* pi/2 - atan(x / y), pi/2 at the scale 2^-K being pi at 2^-(K-1) */
    uint32_t *plo = palloc(L * sizeof(uint32_t));
    uint32_t *phi = palloc(L * sizeof(uint32_t));
    fix_div_shift(x, K, y, t, L, ! up);
    fix_atan_bound(t, r, L, K, ! up);
    fix_pi(plo, phi, L, K - 1);
    fix_sub_clamp(up ? phi : plo, r, r, L);
    pfree(plo); pfree(phi);
  }
  pfree(t);
}

/**
 * @brief Return floor(log2 |a|) of a #DyadicWide that is not 0, the weight of
 * its highest bit
 */
static int
wide_log2(const DyadicWide *a)
{
  return dyadic_wide_top(a) - 1;
}

/**
 * @brief Enclose atan2(sqrt(s), c) at the scale 2^-K in [lo, hi], for exact
 * s >= 0 and c, not both 0, or atan2(s, c) where @p root, s being then its
 * own square root
 * @details The pair is scaled by a power of 2, which the angle does not see,
 * so the larger of sqrt(s) and |c| lies below 2^(K-1) at the scale 2^-K;
 * sqrt(s) is the integer square root of s read at twice that scale, every
 * bound rounded outward, and s itself read at that scale where @p root
 */
static void
fix_atan2_enclose_root(const DyadicWide *s, bool root, const DyadicWide *c,
  uint32_t *lo, uint32_t *hi, int L, int K)
{
  int ss = wide_sign(s), sc = wide_sign(c);
  int es = ss ? wide_log2(s) : INT_MIN / 4;
  int ec = sc ? wide_log2(c) : INT_MIN / 4;
  int E = Max(root ? es : (es + 1) / 2, ec);
  int scale = K - 3 - E;
  int n64 = (L + 1) / 2;
  uint64 *buf = palloc(n64 * sizeof(uint64));
  uint32_t *v[4];
  for (int k = 0; k < 4; k++)
  {
    /* 0: s down, 1: s up, 2: |c| down, 3: |c| up */
    v[k] = palloc(L * sizeof(uint32_t));
    int sg = dyadic_wide_to_fixed(k < 2 ? s : c,
      k < 2 && ! root ? 2 * scale : scale, k % 2 == 1, buf, n64);
    assert(sg != 2);
    if (k >= 2)
      sc = sg;
    for (int i = 0; i < L; i++)
      v[k][i] = (uint32_t) (buf[i / 2] >> (32 * (i % 2)));
  }
  if (! root)
  {
    fix_isqrt(v[0], v[0], L, false);
    fix_isqrt(v[1], v[1], L, true);
  }
  if (sc >= 0)
  {
    /* atan(y / x): increasing in y, decreasing in x */
    fix_atan2_bound(v[0], v[3], lo, L, K, false);
    fix_atan2_bound(v[1], v[2], hi, L, K, true);
  }
  else
  {
    /* pi - atan(y / |x|): decreasing in y, increasing in |x| */
    uint32_t *pl = palloc(L * sizeof(uint32_t));
    uint32_t *ph = palloc(L * sizeof(uint32_t));
    uint32_t *a = palloc(L * sizeof(uint32_t));
    fix_pi(pl, ph, L, K);
    fix_atan2_bound(v[1], v[2], a, L, K, true);
    fix_sub_clamp(pl, a, lo, L);
    fix_atan2_bound(v[0], v[3], a, L, K, false);
    fix_sub_clamp(ph, a, hi, L);
    pfree(pl); pfree(ph); pfree(a);
  }
  pfree(buf);
  for (int k = 0; k < 4; k++)
    pfree(v[k]);
}

/**
 * @brief Enclose atan2(sqrt(s), c) at the scale 2^-K in [lo, hi], for exact
 * s >= 0 and c, not both 0 (#fix_atan2_enclose_root)
 */
static void
fix_atan2_enclose(const DyadicWide *s, const DyadicWide *c, uint32_t *lo,
  uint32_t *hi, int L, int K)
{
  fix_atan2_enclose_root(s, false, c, lo, hi, L, K);
}

/*****************************************************************************
 * Directions read exactly
 *
 * The cells of a geodetic trajectory are decided on directions in space: the
 * geodetic position of a vertex or of an instant (#lonlat_vector_nearest),
 * the normal of the great circle of an edge or of a segment, the direction in
 * which two great circles meet, and the sum of two directions, which lies
 * between them on their circle. Each is a vector of exact values
 * (#wide_cross3, #wide_dot), so every sign read on it is exact.
 *****************************************************************************/

/** @brief A direction in space whose components are exact dyadic values,
 * each allocated on its own (#dyadic_wide_dup) */
struct SphereDir
{
  DyadicWide *c[3];
};

/* A direction of the three components of an exact vector, copied out of
 * their arena */
static SphereDir *
sphere_dir_of(DyadicWide *const *v)
{
  SphereDir *r = palloc(sizeof(SphereDir));
  for (int i = 0; i < 3; i++)
    r->c[i] = dyadic_wide_dup(v[i]);
  return r;
}

/**
 * @brief Return the direction of a vector of doubles, read exactly
 */
SphereDir *
sphere_dir_make(const double *v)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *w[3];
  wide_vec_of_double(&ar, v, w, 3);
  SphereDir *r = sphere_dir_of(w);
  dyadic_wide_arena_free(&ar);
  return r;
}

/**
 * @brief Return the cross product of two directions, exactly
 */
SphereDir *
sphere_dir_cross(const SphereDir *a, const SphereDir *b)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *w[3];
  wide_cross3(&ar, a->c, b->c, w);
  SphereDir *r = sphere_dir_of(w);
  dyadic_wide_arena_free(&ar);
  return r;
}

/**
 * @brief Return the sum of two directions, exactly
 */
SphereDir *
sphere_dir_add(const SphereDir *a, const SphereDir *b)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *w[3];
  for (int i = 0; i < 3; i++)
    w[i] = dyadic_wide_add(&ar, a->c[i], b->c[i]);
  SphereDir *r = sphere_dir_of(w);
  dyadic_wide_arena_free(&ar);
  return r;
}

/**
 * @brief Return the opposite of a direction, exactly
 */
SphereDir *
sphere_dir_neg(const SphereDir *a)
{
  SphereDir *r = palloc(sizeof(SphereDir));
  for (int i = 0; i < 3; i++)
  {
    r->c[i] = dyadic_wide_dup(a->c[i]);
    r->c[i]->sign = - r->c[i]->sign;
  }
  return r;
}

/**
 * @brief Free a direction
 */
void
sphere_dir_free(SphereDir *a)
{
  if (! a)
    return;
  for (int i = 0; i < 3; i++)
    pfree(a->c[i]);
  pfree(a);
}

/**
 * @brief Return the sign of the dot product of two directions
 */
int
sphere_dir_dot_sign(const SphereDir *a, const SphereDir *b)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  int result = wide_sign(wide_dot(&ar, a->c, b->c, 3));
  dyadic_wide_arena_free(&ar);
  return result;
}

/**
 * @brief Return the sign of the triple product (a x b) . c
 */
int
sphere_dir_triple_sign(const SphereDir *a, const SphereDir *b,
  const SphereDir *c)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *n[3];
  wide_cross3(&ar, a->c, b->c, n);
  int result = wide_sign(wide_dot(&ar, n, c->c, 3));
  dyadic_wide_arena_free(&ar);
  return result;
}

/**
 * @brief Return the sign of (a . b)(c . d) - (a . d)(c . b)
 * @details Where the dot products of a and c with d are positive, the sign
 * compares the ratios (a . b) / (a . d) and (c . b) / (c . d), the coordinates
 * along b of a and c in the gnomonic chart about d
 */
int
sphere_dir_dot_diff_sign(const SphereDir *a, const SphereDir *b,
  const SphereDir *c, const SphereDir *d)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  const DyadicWide *ab = wide_dot(&ar, a->c, b->c, 3),
    *cd = wide_dot(&ar, c->c, d->c, 3);
  const DyadicWide *ad = wide_dot(&ar, a->c, d->c, 3),
    *cb = wide_dot(&ar, c->c, b->c, 3);
  int result = dyadic_wide_cmp(dyadic_wide_mul(&ar, ab, cd),
    dyadic_wide_mul(&ar, ad, cb));
  dyadic_wide_arena_free(&ar);
  return result;
}

/**
 * @brief Return true if two directions lie on one line through the origin,
 * their cross product being exactly 0
 */
bool
sphere_dir_parallel(const SphereDir *a, const SphereDir *b)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  DyadicWide *n[3];
  wide_cross3(&ar, a->c, b->c, n);
  bool result = wide_vec_is_zero(n, 3);
  dyadic_wide_arena_free(&ar);
  return result;
}

/* sign(f - num/den) for a rational f = fn/fd given by small integers */
static int
fraction_cmp_rational(int64 fn, int64 fd, int64 num, int64 den)
{
  /* fn/fd - num/den: fn and fd at most 2, so fn den and num fd fit */
  int64 l = fn * den, r = num * fd;
  return (l > r) - (l < r);
}

static int fix_of_wide(const DyadicWide *a, int K, bool up, uint32_t *v,
  int L);

/**
 * @brief Return the sign of atan2(y2, x2) / atan2(y1, x1) - p / q for bounded
 * pairs of doubles, -1 or 1, and 2 where the bounds cannot separate the two
 * @details The first tier of #atan2_ratio_cmp, which a caller holding its
 * values in doubles reads before building any exact one: each angle bounded
 * in degrees (#ddb_atan2_degrees_bound), the sign that of phi q - theta p.
 * The coordinates are taken as they are, not squared, so that a caller
 * holding them exactly keeps an exact tie, a half turn's 45 degrees
 * @param[in] y1,x1 The first angle, the denominator, y1 >= 0, atan2 > 0
 * @param[in] y2,x2 The second angle, the numerator, y2 >= 0
 * @param[in] p,q The rational, p >= 0, q > 0
 * @param[out] theta,phi Where not NULL, the bounds on the two angles in
 * degrees, the first the denominator's, an infinite error where the bounded
 * pairs cannot keep one
 */
int
atan2_ratio_cmp_ddb(DDBound y1, DDBound x1, DDBound y2, DDBound x2, DDBound p,
  DDBound q, DDBound *theta, DDBound *phi)
{
  DDBound t1 = ddb_unbounded(), t2 = ddb_unbounded();
  bool ok1 = ddb_atan2_degrees_bound(y1, x1, &t1);
  bool ok2 = ddb_atan2_degrees_bound(y2, x2, &t2);
  if (! ok1)
    t1 = ddb_unbounded();
  if (! ok2)
    t2 = ddb_unbounded();
  if (theta)
    *theta = t1;
  if (phi)
    *phi = t2;
  if (! ok1 || ! ok2)
    return 2;
  int sign = ddb_sign(ddb_sub(ddb_mul(t2, q), ddb_mul(t1, p)));
  return sign == 0 ? 2 : sign;
}

/* A sign decided at the precision of @p K bits on @p L 32-bit limbs, 2 where
 * that precision does not decide it */
typedef int (*WideSignAt)(DyadicWideArena *ar, int L, int K,
  const void *arg);

/**
 * @brief Return the first sign @p at decides at a precision raised from
 * @p kfirst by the factor @p step while it is at most @p kmax, the
 * values of each precision released before the next, 2 where none decides it
 * @details The values @p ar holds on entry are kept, so a caller reads them
 * at every precision
 */
static int
wide_sign_raised_from(DyadicWideArena *ar, WideSignAt at, const void *arg,
  int kfirst, int kmax, int step)
{
  int result = 2;
  for (int K = kfirst; K <= kmax && result == 2; K *= step)
  {
    DyadicWideMark mark = dyadic_wide_arena_mark(ar);
    result = at(ar, (2 * K + 192) / 32, K, arg);
    dyadic_wide_arena_release(ar, mark);
  }
  return result;
}

/* The sign of #wide_sign_raised_from raised from #ANGLE_FIRST_BITS */
static int
wide_sign_raised(DyadicWideArena *ar, WideSignAt at, const void *arg,
  int kmax, int step)
{
  return wide_sign_raised_from(ar, at, arg, ANGLE_FIRST_BITS, kmax, step);
}

/* The values #atan2_ratio_cmp compares at each precision */
typedef struct
{
  const DyadicWide *s1, *c1, *s2, *c2, *p, *q;
} Atan2RatioArgs;

/* The comparison of #atan2_ratio_cmp at the scale 2^-K */
static int
atan2_ratio_cmp_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  (void) ar;
  const Atan2RatioArgs *x = arg;
  int result = 2;
  size_t sz = L * sizeof(uint32_t);
  uint32_t *tl = palloc(sz), *th = palloc(sz), *pl = palloc(sz),
    *ph = palloc(sz), *ql = palloc0(sz), *qh = palloc0(sz),
    *nl = palloc0(sz), *nh = palloc0(sz), *lhs = palloc(sz),
    *rhs = palloc(sz);
  fix_atan2_enclose(x->s1, x->c1, tl, th, L, K);
  fix_atan2_enclose(x->s2, x->c2, pl, ph, L, K);
  if (fix_of_wide(x->q, K, false, ql, L) != 2 &&
      fix_of_wide(x->q, K, true, qh, L) != 2 &&
      fix_of_wide(x->p, K, false, nl, L) != 2 &&
      fix_of_wide(x->p, K, true, nh, L) != 2)
  {
    fix_mul(pl, ql, lhs, L, K, false);
    fix_mul(th, nh, rhs, L, K, true);
    if (fix_cmp(lhs, rhs, L) > 0)
      result = 1;
    else
    {
      fix_mul(ph, qh, lhs, L, K, true);
      fix_mul(tl, nl, rhs, L, K, false);
      if (fix_cmp(lhs, rhs, L) < 0)
        result = -1;
    }
  }
  pfree(tl); pfree(th); pfree(pl); pfree(ph); pfree(ql); pfree(qh);
  pfree(nl); pfree(nh); pfree(lhs); pfree(rhs);
  return result;
}

/**
 * @brief Return the sign of atan2(sqrt(s2), c2) / atan2(sqrt(s1), c1) - r,
 * -1, 0 never, or 1, and 2 where enclosures up to @p kmax bits cannot
 * separate the two
 * @details The ratio of two angles of exact values against an exact
 * nonnegative rational, the one comparison the fraction of a geodetic arc
 * (#geodetic_arc_fraction_cmp) and the spherical parameter of a 3D pose read:
 * each angle is enclosed at the scale 2^-K (#fix_atan2_enclose) and r, brought
 * by a power of two to a denominator in [1/2, 1), exactly for a dyadic, is
 * enclosed at the same scale (#fix_of_wide), so phi q > theta p at every point
 * of the enclosures states the ratio above r and phi q < theta p below; K is
 * raised from #ANGLE_FIRST_BITS until one holds or K passes @p kmax. The
 * first tier reads the four values and r as bounded pairs of doubles
 * (#ddb_of_wide, #ddb_sqrt, #ddb_atan2_degrees_bound), which decide every
 * ratio they separate. An equality is never stated: the caller decides it on
 * its own algebra
 * @param[in] s1,c1 The first angle, the denominator, s1 >= 0, atan2 > 0
 * @param[in] s2,c2 The second angle, the numerator, s2 >= 0
 * @param[in] r The rational, r->p >= 0, r->q > 0
 * @param[in] kmax The largest precision, in bits, at most #ANGLE_LAST_BITS;
 * below #ANGLE_FIRST_BITS the first tier is read alone
 */
int
atan2_ratio_cmp(const DyadicWide *s1, const DyadicWide *c1,
  const DyadicWide *s2, const DyadicWide *c2, const WideFrac *r, int kmax)
{
  /* The first tier, in bounded pairs of doubles (#atan2_ratio_cmp_ddb), on
   * the roots of the squares */
  DDBound S1, C1, S2, C2, P, Q, R1, R2;
  if (ddb_of_wide(s1, &S1) && ddb_of_wide(c1, &C1) && ddb_of_wide(s2, &S2) &&
      ddb_of_wide(c2, &C2) && ddb_of_wide(r->p, &P) &&
      ddb_of_wide(r->q, &Q) && ddb_sqrt(S1, &R1) && ddb_sqrt(S2, &R2))
  {
    int sign = atan2_ratio_cmp_ddb(R1, C1, R2, C2, P, Q, NULL, NULL);
    if (sign != 2)
      return sign;
  }
  if (kmax < ANGLE_FIRST_BITS)
    return 2;
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  int e;
  dyadic_wide_frexp(r->q, &e);
  Atan2RatioArgs x = { s1, c1, s2, c2, dyadic_wide_scaled(ar, r->p, -e),
    dyadic_wide_scaled(ar, r->q, -e) };
  int result = wide_sign_raised(ar, atan2_ratio_cmp_at, &x, kmax, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/* The values #atan2_ratios_cmp compares at each precision */
typedef struct
{
  const DyadicWide *s[4], *c[4];
} Atan2RatiosArgs;

/* The comparison of #atan2_ratios_cmp at the scale 2^-K: theta2 theta3
 * against theta4 theta1, each product of nonnegative enclosures enclosed by
 * the products of their ends */
static int
atan2_ratios_cmp_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  (void) ar;
  const Atan2RatiosArgs *x = arg;
  size_t sz = L * sizeof(uint32_t);
  uint32_t *lo[4], *hi[4];
  for (int i = 0; i < 4; i++)
  {
    lo[i] = palloc(sz);
    hi[i] = palloc(sz);
    fix_atan2_enclose(x->s[i], x->c[i], lo[i], hi[i], L, K);
  }
  uint32_t *al = palloc(sz), *ah = palloc(sz), *bl = palloc(sz),
    *bh = palloc(sz);
  fix_mul(lo[1], lo[2], al, L, K, false);
  fix_mul(hi[1], hi[2], ah, L, K, true);
  fix_mul(lo[3], lo[0], bl, L, K, false);
  fix_mul(hi[3], hi[0], bh, L, K, true);
  int result = (fix_cmp(al, bh, L) > 0) ? 1 :
    (fix_cmp(ah, bl, L) < 0) ? -1 : 2;
  for (int i = 0; i < 4; i++)
  {
    pfree(lo[i]);
    pfree(hi[i]);
  }
  pfree(al); pfree(ah); pfree(bl); pfree(bh);
  return result;
}

/**
 * @brief Return the sign of theta2 / theta1 - theta4 / theta3, the angles
 * `theta_i = atan2(sqrt(s_i), c_i)` of exact values, -1, 0 never, or 1, and 2
 * where enclosures up to @p kmax bits cannot separate the two ratios
 * @details The twin of #atan2_ratio_cmp for a ratio against a ratio: each
 * angle is enclosed at the scale 2^-K (#fix_atan2_enclose), and
 * `theta2 theta3 > theta4 theta1` at every point of the enclosures states the
 * first ratio above the second, `<` below; K is raised from
 * #ANGLE_FIRST_BITS until one holds or K passes @p kmax. An equality is never
 * stated: the caller decides it on its own algebra
 * @param[in] s1,c1 The denominator of the first ratio, atan2 > 0
 * @param[in] s2,c2 The numerator of the first ratio
 * @param[in] s3,c3 The denominator of the second ratio, atan2 > 0
 * @param[in] s4,c4 The numerator of the second ratio
 * @param[in] kmax The largest precision, in bits, at most #ANGLE_LAST_BITS
 */
int
atan2_ratios_cmp(const DyadicWide *s1, const DyadicWide *c1,
  const DyadicWide *s2, const DyadicWide *c2, const DyadicWide *s3,
  const DyadicWide *c3, const DyadicWide *s4, const DyadicWide *c4, int kmax)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  Atan2RatiosArgs x = {{s1, s2, s3, s4}, {c1, c2, c3, c4}};
  int result = wide_sign_raised(ar, atan2_ratios_cmp_at, &x, kmax, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Return twice the angle `alpha = atan2(sqrt(s), c)` in whole degrees,
 * 0, 60, 90, 120 or 180, where `e^(2 i alpha)` is a root of unity, and -1
 * elsewhere, decided exactly
 * @details `cos 2 alpha = (c^2 - s) / (c^2 + s)` is rational, and
 * `e^(2 i alpha)` is a root of unity exactly where it is 1, 1/2, 0, -1/2 or -1
 * (Niven's theorem), each an exact comparison `2 (c^2 - s) = k (c^2 + s)`
 * @param[in] ar The arena of the exact numbers
 * @param[in] c2 The square of c, c at least 0: the class of a negative c,
 * whose square is the same, is that of its absolute value
 * @param[in] s The value s, at least 0, not 0 where @p c2 is
 */
int
atan2_niven_class(DyadicWideArena *ar, const DyadicWide *c2,
  const DyadicWide *s)
{
  const DyadicWide *two = dyadic_wide_of_int64(ar, 2);
  const DyadicWide *num = dyadic_wide_mul(ar, two,
    dyadic_wide_add_signed(ar, c2, 1, s, -1));
  const DyadicWide *den = dyadic_wide_add(ar, c2, s);
  static const int ks[5] = {2, 1, 0, -1, -2};
  static const int degs[5] = {0, 60, 90, 120, 180};
  for (int i = 0; i < 5; i++)
  {
    if (dyadic_wide_cmp(num, dyadic_wide_mul(ar, den,
        dyadic_wide_of_int64(ar, ks[i]))) == 0)
      return degs[i];
  }
  return -1;
}

/**
 * @brief Return twice the angle `alpha = atan2(sqrt(s), c)`, in [0, 180), in
 * whole degrees where `e^(2 i alpha)` is a root of unity, and -1 elsewhere,
 * decided exactly
 * @details The class of |c| (#atan2_niven_class): twice an angle of a
 * negative cosine is 360 degrees less that of its absolute value
 * @param[in] ar The arena of the exact numbers
 * @param[in] c The value c
 * @param[in] s The value s, at least 0, not 0 where @p c is
 */
int
atan2_niven_class_signed(DyadicWideArena *ar, const DyadicWide *c,
  const DyadicWide *s)
{
  int k = atan2_niven_class(ar, dyadic_wide_mul(ar, c, c), s);
  return (k >= 0 && c->sign < 0) ? 360 - k : k;
}

/**
 * @brief Set @p out to `a^p b^q`, with @p a and @p b numbers `x + y sqrt(-d)`
 * of the field of the root sqrt(-d), each given by its two coefficients,
 * computed exactly in a tower of that one root (#tower_pow_k)
 * @param[in] ctx The context of the exact numbers
 * @param[in] d The value under the root, positive
 * @param[in] a,b The two numbers
 * @param[in] p,q Their exponents, at least 0
 * @param[out] out The two coefficients of the product
 */
void
tower_root_pow_product(DyadicCtx *ctx, const DyadicWide *d, const DyadicX *a,
  int64 p, const DyadicX *b, int64 q, DyadicX *out)
{
  DyadicWideArena *ar = &ctx->warena;
  Tower tw = {0};
  tw.depth = 1;
  tower_set(ctx, dx_of_wide(dyadic_wide_neg(ar, d)), 0, tw.h[0].c);
  DyadicX ap[2], bq[2];
  tower_pow_k(ctx, &tw, a, p, 1, ap);
  tower_pow_k(ctx, &tw, b, q, 1, bq);
  tower_mul_k(ctx, &tw, ap, bq, 1, out);
  return;
}

/**
 * @brief Return true where the angles `alpha_n = atan2(sqrt(sn), cn)` and
 * `alpha_d = atan2(sqrt(sd), cd)`, both in [0, 180) degrees, are in the ratio
 * @p t, `alpha_n = t alpha_d`, decided exactly
 * @details With `m >= 0` and `m^2 = sd sn`, the numbers `zd = cd + sqrt(-sd)`
 * and `zn = sd cn + m sqrt(-sd)` of the imaginary quadratic field
 * `F = Q(sqrt(-sd))` have the arguments `alpha_d` and `alpha_n`, and
 * `e = z / conj(z) = e^(2 i alpha)` are points of its unit circle. With
 * `t = p / q` in lowest terms, `q alpha_n = p alpha_d` implies `en^q = ed^p`,
 * which holds where `zn^(2q) conj(zd)^(2p)` is a positive real number of F,
 * and which gives back the equality modulo 180 degrees, closed by bounds on
 * the two angles. Where ed is not a root of unity, `en^q = ed^p` gives `u` in
 * F with `en = u^p` and `ed = u^q`, and u, on the unit circle and no root of
 * unity, is no algebraic integer (Kronecker), so its height is at least
 * `log(2) / 2`: `q` is at most the number of bits of the leading coefficient
 * of the primitive polynomial of ed, `a x^2 - b x + a` with `a = cd^2 + sd`
 * and `b = 2 (cd^2 - sd)`, and `p` that of en. The roots of unity of F, of
 * order 1, 2, 3, 4 or 6, are recognized exactly (#atan2_niven_class), twice
 * an angle of a negative cosine being 360 degrees less that of its absolute
 * value, and compare in integers. The arithmetic of F is the tower of square
 * roots (#Tower) at depth 1, and the ratio is recognized as p / q by
 * #wide_frac_small_denominator
 * @param[in] ctx The wide context of the exact numbers
 * @param[in] sd,cd The angle of the denominator, `sd > 0`
 * @param[in] sn,cn The angle of the numerator, `sn >= 0`
 * @param[in] m The square root of `sd sn`, exact, at least 0
 * @param[in] t The ratio, in [0, 1], its denominator positive
 * @param[in] tval That ratio, as a long double
 */
bool
atan2_ratio_eq_exact(DyadicCtx *ctx, const DyadicWide *sd,
  const DyadicWide *cd, const DyadicWide *sn, const DyadicWide *cn,
  const DyadicWide *m, const WideFrac *t, long double tval)
{
  DyadicWideArena *ar = &ctx->warena;
  assert(sd->sign > 0);
  /* An angle of 0 is at the ratio 0 */
  if (sn->sign == 0)
    return t->p->sign == 0;
  if (t->p->sign == 0)
    return false;
  const DyadicWide *cd2 = dyadic_wide_mul(ar, cd, cd);
  const DyadicWide *cn2 = dyadic_wide_mul(ar, cn, cn);
  int kd = atan2_niven_class_signed(ar, cd, sd);
  int kn = atan2_niven_class_signed(ar, cn, sn);
  if ((kd < 0) != (kn < 0))
    return false;
  if (kd >= 0)
  {
    /* Both angles are whole degrees: 2 alpha_n / 2 alpha_d = t */
    WideFrac r = wide_frac_of_int64(ar, kn, kd);
    return wide_frac_cmp(ar, t, &r) == 0;
  }
  /* The bounds on the exponents, from the leading coefficients of the
   * polynomials of ed and en */
  const DyadicWide *two = dyadic_wide_of_int64(ar, 2);
  const DyadicWide *ad = dyadic_wide_add(ar, cd2, sd);
  const DyadicWide *bd = dyadic_wide_mul(ar, two,
    dyadic_wide_add_signed(ar, cd2, 1, sd, -1));
  const DyadicWide *an = dyadic_wide_add(ar, cn2, sn);
  const DyadicWide *bn = dyadic_wide_mul(ar, two,
    dyadic_wide_add_signed(ar, cn2, 1, sn, -1));
  int64 ed = Min(ad->exp, bd->sign ? bd->exp : ad->exp);
  int64 en = Min(an->exp, bn->sign ? bn->exp : an->exp);
  int64 qmax = dyadic_wide_top(ad) - ed, pmax = dyadic_wide_top(an) - en;
  int64 p, q;
  if (qmax >= (1 << 30) ||
      ! wide_frac_small_denominator(ar, t, tval, qmax, &p, &q) || p > pmax)
    return false;
  /* zn^(2q) conj(zd)^(2p) in F, F the field of the one root sqrt(-sd) */
  DyadicX zn[2] = {dx_of_wide(dyadic_wide_mul(ar, sd, cn)), dx_of_wide(m)};
  DyadicX zd[2] = {dx_of_wide(cd), dx_of_wide(dyadic_wide_of_int64(ar, -1))};
  DyadicX prod[2];
  tower_root_pow_product(ctx, sd, zn, 2 * q, zd, 2 * p, prod);
  if (! tower_zero_k(ctx, &prod[1], 0) || dx_sign(ctx, prod[0]) <= 0)
    return false;
  /* q alpha_n = p alpha_d modulo 180 degrees: the bounds tell they differ by
   * less than 90 */
  DDBound th, ph, qb, pb;
  atan2_degrees_bound_exact(sd, cd, &th);
  atan2_degrees_bound_exact(sn, cn, &ph);
  if (! ddb_set_int64(q, &qb) || ! ddb_set_int64(p, &pb))
    return false;
  DDBound diff = ddb_sub(ddb_mul(qb, ph), ddb_mul(pb, th));
  DDBound right = ddb_of_double(90.0);
  return ddb_sign(ddb_sub(right, diff)) > 0 &&
    ddb_sign(ddb_add(right, diff)) > 0;
}

/**
 * @brief Return true where the angles `atan2(sqrt(S1), w1)` and
 * `atan2(sqrt(S2), w2)` are one, decided exactly
 * @details With `S1, S2 >= 0` both angles lie in [0, 180] degrees, and they
 * are one where their cosines `w / sqrt(w^2 + S)` are one: `w1` and `w2` of
 * one sign and `w1^2 S2 = w2^2 S1` (#dyadic_wide_product_cmp), the twin of
 * #atan2_ratio_eq_exact for a ratio of 1
 * @param[in] ar The arena of the exact numbers
 * @param[in] S1,w1 The terms of the first angle, `S1 >= 0`
 * @param[in] S2,w2 The terms of the second angle, `S2 >= 0`
 */
bool
atan2_sqrt_eq(DyadicWideArena *ar, const DyadicWide *S1, const DyadicWide *w1,
  const DyadicWide *S2, const DyadicWide *w2)
{
  return w1->sign == w2->sign && dyadic_wide_product_cmp(ar,
    dyadic_wide_mul(ar, w1, w1), S2, dyadic_wide_mul(ar, w2, w2), S1) == 0;
}

/**
 * @brief Return the sign of f - num/den, f the fraction of the great-circle
 * arc from @p p0 to @p p1 at which it crosses the great circle of @p a and
 * @p b, read at constant angular speed, -1, 0 or 1; 2 where undecided
 * @details f = angle(p0, x) / angle(p0, p1), x the direction (p0 x p1) x
 * (a x b) or its opposite, whichever lies ahead of p0 on the arc, each angle
 * atan2(|u x v|, u . v) of exact vectors: every product is read exactly in
 * #DyadicWide and each angle enclosed (#fix_atan2_enclose) at a precision
 * raised until f - num/den lies clear of 0. It is 0 exactly where x lies
 * along p0 (f = 0), along p1 (f = 1), or along p0 + p1 with |p0| = |p1|
 * (f = 1/2), as the geodetic oracle of the cell walks decides a crossing
 * @param[in] p0,p1 The geodetic positions of the ends of the arc, D6 vectors
 * (#lonlat_vector_nearest), neither parallel nor antipodal
 * @param[in] a,b Two points of the great circle crossed, not parallel
 * @param[in] num,den The rational, den > 0
 */
int
geodetic_arc_fraction_cmp(const double *p0, const double *p1,
  const double *a, const double *b, int64 num, int64 den)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  DyadicWide *P0[3], *P1[3], *A[3], *B[3];
  wide_vec_of_double(ar, p0, P0, 3);
  wide_vec_of_double(ar, p1, P1, 3);
  wide_vec_of_double(ar, a, A, 3);
  wide_vec_of_double(ar, b, B, 3);
  DyadicWide *M[3], *N[3], *X[3], *C[3], *Y[3], *S[3];
  wide_cross3(ar, P0, P1, M);
  wide_cross3(ar, A, B, N);
  wide_cross3(ar, M, N, X);
  /* x ahead of p0: (p0 x x) . m > 0 */
  wide_cross3(ar, P0, X, C);
  if (wide_sign(wide_dot(ar, C, M, 3)) < 0)
    for (int i = 0; i < 3; i++)
      X[i] = dyadic_wide_neg(ar, X[i]);
  int result = 2;
  /* The exact fractions */
  wide_cross3(ar, X, P0, Y);
  bool at0 = wide_vec_is_zero(Y, 3);
  wide_cross3(ar, X, P1, Y);
  bool at1 = wide_vec_is_zero(Y, 3);
  for (int i = 0; i < 3; i++)
    S[i] = dyadic_wide_add(ar, P0[i], P1[i]);
  wide_cross3(ar, X, S, Y);
  bool athalf = wide_vec_is_zero(Y, 3) &&
    dyadic_wide_cmp(wide_dot(ar, P0, P0, 3), wide_dot(ar, P1, P1, 3)) == 0;
  if (at0)
    result = fraction_cmp_rational(0, 1, num, den);
  else if (at1)
    result = fraction_cmp_rational(1, 1, num, den);
  else if (athalf)
    result = fraction_cmp_rational(1, 2, num, den);
  else
  {
    /* theta = atan2(|m|, p0 . p1), phi = atan2(|p0 x x|, p0 . x) */
    const DyadicWide *s1 = wide_dot(ar, M, M, 3), *c1 = wide_dot(ar, P0, P1, 3);
    wide_cross3(ar, P0, X, C);
    const DyadicWide *s2 = wide_dot(ar, C, C, 3), *c2 = wide_dot(ar, P0, X, 3);
    WideFrac r = wide_frac_of_int64(ar, num, den);
    result = atan2_ratio_cmp(s1, c1, s2, c2, &r, ANGLE_LAST_BITS);
  }
  dyadic_wide_arena_free(ar);
  return result;
}

/*****************************************************************************
 * Intervals of exact values
 *
 * The within distance of two geography point segments on the sphere
 * (#geog_motion_dwithin_at_wide) reads positions that are transcendental in
 * the input: the trigonometry of the input degrees and of an angle along a
 * great circle. Each is enclosed in an interval whose ends are exact values
 * (#DyadicWide), so that sums and products of intervals are exact; only the
 * transcendental steps (a square root, an arc tangent, a sine or a cosine)
 * are read in the fixed-point integers of the enclosures at the scale 2^-K,
 * rounded outward, and the precision is raised until the interval of the
 * sign asked lies clear of 0, as #geodetic_arc_fraction_cmp raises it.
 *****************************************************************************/

/* An interval of exact values, lo <= hi */
typedef struct
{
  DyadicWide *lo;
  DyadicWide *hi;
} WideInterval;

/**
 * @brief Return the value sign * v * 2^-K of a fixed-point integer of @p L
 * 32-bit limbs, exactly
 * @details Each limb is a value of its own made by #dyadic_wide_of_int64 and
 * given the weight 2^(32 i - K) of its lowest bit, as #nearest_exact_side of
 * geo_dyadic.c gives a bound its weight
 */
static DyadicWide *
wide_interval_of_fixed(DyadicWideArena *ar, const uint32_t *v, int L, int K,
  int sign)
{
  DyadicWide *r = dyadic_wide_of_int64(ar, 0);
  for (int i = 0; i < L; i++)
  {
    if (! v[i])
      continue;
    DyadicWide *t = dyadic_wide_of_int64(ar, v[i]);
    dyadic_wide_ldexp(t, 32 * i - K);
    r = dyadic_wide_add(ar, r, t);
  }
  return (sign < 0) ? dyadic_wide_neg(ar, r) : r;
}

/**
 * @brief Write floor(|a| 2^K), or its ceiling where @p up, in @p L 32-bit
 * limbs and return the sign of @p a, 2 where it does not fit
 * (#dyadic_wide_to_fixed, #fix_of_limbs)
 */
static int
fix_of_wide(const DyadicWide *a, int K, bool up, uint32_t *v, int L)
{
  int n64 = (L + 1) / 2;
  uint64 *buf = palloc(n64 * sizeof(uint64));
  int sign = dyadic_wide_to_fixed(a, K, up, buf, n64);
  if (sign != 2)
    fix_of_limbs(buf, n64, v, L);
  pfree(buf);
  return sign;
}

/* The interval of one exact value */
static WideInterval
wide_interval_point(DyadicWide *a)
{
  WideInterval r = { a, a };
  return r;
}

/* The interval of one double */
static inline WideInterval
wide_interval_of_double(DyadicWideArena *ar, double x)
{
  return wide_interval_point(dyadic_wide_of_double(ar, x));
}

/* The interval of one integer */
static inline WideInterval
wide_interval_of_int64(DyadicWideArena *ar, int64 k)
{
  return wide_interval_point(dyadic_wide_of_int64(ar, k));
}

/* The sum of two intervals, exactly */
static WideInterval
wide_interval_add(DyadicWideArena *ar, WideInterval a, WideInterval b)
{
  WideInterval r = { dyadic_wide_add(ar, a.lo, b.lo),
    dyadic_wide_add(ar, a.hi, b.hi) };
  return r;
}

/* The difference of two intervals, exactly */
static WideInterval
wide_interval_sub(DyadicWideArena *ar, WideInterval a, WideInterval b)
{
  WideInterval r = { dyadic_wide_sub(ar, a.lo, b.hi),
    dyadic_wide_sub(ar, a.hi, b.lo) };
  return r;
}

/**
 * @brief The product of two intervals, exactly: the least and the greatest of
 * the products of their ends; the square of an interval, @p a and @p b the
 * same, is not negative
 */
static WideInterval
wide_interval_mul(DyadicWideArena *ar, WideInterval a, WideInterval b)
{
  DyadicWide *p[4] = { dyadic_wide_mul(ar, a.lo, b.lo),
    dyadic_wide_mul(ar, a.lo, b.hi), dyadic_wide_mul(ar, a.hi, b.lo),
    dyadic_wide_mul(ar, a.hi, b.hi) };
  WideInterval r = { p[0], p[0] };
  for (int i = 1; i < 4; i++)
  {
    if (dyadic_wide_cmp(p[i], r.lo) < 0)
      r.lo = p[i];
    if (dyadic_wide_cmp(p[i], r.hi) > 0)
      r.hi = p[i];
  }
  if (a.lo == b.lo && a.hi == b.hi && wide_sign(r.lo) < 0)
    r.lo = dyadic_wide_of_int64(ar, 0);
  return r;
}

/* The cross product a.x b.y - a.y b.x of two vectors of intervals */
static WideInterval
wide_interval_cross(DyadicWideArena *ar, WideInterval ax, WideInterval ay,
  WideInterval bx, WideInterval by)
{
  return wide_interval_sub(ar, wide_interval_mul(ar, ax, by),
    wide_interval_mul(ar, ay, bx));
}

/* The dot product a.x b.x + a.y b.y of two vectors of intervals */
static WideInterval
wide_interval_dot2(DyadicWideArena *ar, WideInterval ax, WideInterval ay,
  WideInterval bx, WideInterval by)
{
  return wide_interval_add(ar, wide_interval_mul(ar, ax, bx),
    wide_interval_mul(ar, ay, by));
}

/* The cross product of two vectors of three intervals */
static void
wide_interval_cross3(DyadicWideArena *ar, const WideInterval *u,
  const WideInterval *v, WideInterval *r)
{
  r[0] = wide_interval_cross(ar, u[1], u[2], v[1], v[2]);
  r[1] = wide_interval_cross(ar, u[2], u[0], v[2], v[0]);
  r[2] = wide_interval_cross(ar, u[0], u[1], v[0], v[1]);
}

/* The dot product of two vectors of three intervals */
static WideInterval
wide_interval_dot3(DyadicWideArena *ar, const WideInterval *u,
  const WideInterval *v)
{
  return wide_interval_add(ar, wide_interval_dot2(ar, u[0], u[1], v[0], v[1]),
    wide_interval_mul(ar, u[2], v[2]));
}

/* The sign of an interval, 2 where it holds 0 */
static int
wide_interval_sign(WideInterval a)
{
  if (wide_sign(a.lo) > 0)
    return 1;
  if (wide_sign(a.hi) < 0)
    return -1;
  return 2;
}

/**
 * @brief The square root of an interval of values that are not negative, at
 * the scale 2^-K, rounded outward; false where it does not fit the limbs
 */
static bool
wide_interval_sqrt(DyadicWideArena *ar, WideInterval a, int L, int K,
  WideInterval *r)
{
  uint32_t *v = palloc(L * sizeof(uint32_t));
  bool ok = true;
  DyadicWide *ends[2] = { NULL, NULL };
  for (int k = 0; k < 2 && ok; k++)
  {
    /* sqrt(floor(a 2^2K)) bounds sqrt(a) 2^K below, the ceilings above */
    int sign = fix_of_wide(k ? a.hi : a.lo, 2 * K, k == 1, v, L);
    if (sign == 2)
      ok = false;
    else
    {
      if (sign < 0)
        memset(v, 0, L * sizeof(uint32_t));
      fix_isqrt(v, v, L, k == 1);
      ends[k] = wide_interval_of_fixed(ar, v, L, K, 1);
    }
  }
  pfree(v);
  if (ok)
  {
    r->lo = ends[0];
    r->hi = ends[1];
  }
  return ok;
}

/**
 * @brief Bound atan2(y, x) at the scale 2^-K below or, where @p up, above,
 * for y >= 0 and x of either sign given by its sign @p sx and its magnitude,
 * the angle in [0, pi], as #fix_atan2_enclose_root reads it
 */
static void
fix_atan2_signed(const uint32_t *y, int sx, const uint32_t *x, uint32_t *r,
  int L, int K, bool up)
{
  if (sx >= 0)
  {
    fix_atan2_bound(y, x, r, L, K, up);
    return;
  }
  /* pi - atan2(y, |x|) */
  uint32_t *pl = palloc(L * sizeof(uint32_t));
  uint32_t *ph = palloc(L * sizeof(uint32_t));
  uint32_t *a = palloc(L * sizeof(uint32_t));
  fix_pi(pl, ph, L, K);
  fix_atan2_bound(y, x, a, L, K, ! up);
  fix_sub_clamp(up ? ph : pl, a, r, L);
  pfree(pl); pfree(ph); pfree(a);
}

/**
 * @brief Enclose atan2(y, x) over the box of two intervals, y >= 0, at the
 * scale 2^-K, an angle in [0, pi]; false where the box reaches the origin
 * or does not fit the limbs
 * @details The angle decreases with x; it increases with y where x > 0 and
 * decreases where x < 0, so its least is at the greatest x and its greatest
 * at the least x, each at the end of y its sign there selects, each
 * magnitude read rounded in the direction that moves the bound outward
 */
static bool
wide_interval_atan2(DyadicWideArena *ar, WideInterval y, WideInterval x,
  int L, int K, WideInterval *r)
{
  if (wide_sign(y.hi) <= 0)
    return false;
  uint32_t *vy = palloc(L * sizeof(uint32_t));
  uint32_t *vx = palloc(L * sizeof(uint32_t));
  uint32_t *a = palloc(L * sizeof(uint32_t));
  bool ok = true;
  for (int k = 0; k < 2 && ok; k++)
  {
    /* k = 0: the least angle, at x = x.hi; k = 1: the greatest, at x.lo */
    bool up = (k == 1);
    const DyadicWide *xe = up ? x.lo : x.hi;
    int sx = wide_sign(xe);
    /* Where x > 0 the angle increases with y, else it decreases */
    bool yhi = (sx > 0) == up;
    int sy = fix_of_wide(yhi ? y.hi : y.lo, K, yhi, vy, L);
    /* A greater |x| lowers the angle where x > 0 and raises it where x < 0 */
    int sxx = fix_of_wide(xe, K, (sx > 0) != up, vx, L);
    if (sy == 2 || sxx == 2)
      ok = false;
    else
    {
      if (sy < 0)
        memset(vy, 0, L * sizeof(uint32_t));
      if (fix_is_zero(vy, L) && fix_is_zero(vx, L))
        ok = false;
      else
      {
        fix_atan2_signed(vy, sx, vx, a, L, K, up);
        if (up)
          r->hi = wide_interval_of_fixed(ar, a, L, K, 1);
        else
          r->lo = wide_interval_of_fixed(ar, a, L, K, 1);
      }
    }
  }
  pfree(vy); pfree(vx); pfree(a);
  return ok;
}

/**
 * @brief Enclose the sine and the cosine of every angle of an interval in
 * [0, pi] at the scale 2^-K; false where it does not fit the limbs
 * @details The quarter y of the angle lies in [0, pi / 4], below 1, where
 * the series of #fix_trig_fixed enclose sin y and cos y, both not negative;
 * two doublings, sin 2u = 2 sin u cos u and cos 2u = cos^2 u - sin^2 u,
 * give the sine and the cosine of the angle, cos 2y being not negative and
 * sin 4y the double of such a product, every bound of those read in fixed
 * point rounded outward, and cos 4y, of either sign, the exact difference of
 * the two squares
 * @param[in] x Angle in radians
 * @param[out] s,c Sine and cosine, @p c NULL where not asked
 */
static bool
wide_interval_sincos(DyadicWideArena *ar, WideInterval x, int L, int K,
  WideInterval *s, WideInterval *c)
{
  uint32_t *v[12];
  for (int i = 0; i < 12; i++)
    v[i] = palloc(L * sizeof(uint32_t));
  uint32_t *ylo = v[0], *yhi = v[1], *sl = v[2], *sh = v[3], *cl = v[4],
    *ch = v[5], *t = v[6], *u = v[7], *s2l = v[8], *s2h = v[9], *c2l = v[10],
    *c2h = v[11];
  /* y = x / 4, floor(x 2^(K-2)) and its ceiling */
  int sg0 = fix_of_wide(x.lo, K - 2, false, ylo, L);
  int sg1 = fix_of_wide(x.hi, K - 2, true, yhi, L);
  bool ok = (sg0 != 2 && sg1 != 2);
  if (ok)
  {
    if (sg0 < 0)
      memset(ylo, 0, L * sizeof(uint32_t));
    if (sg1 < 0)
      memset(yhi, 0, L * sizeof(uint32_t));
    fix_trig_fixed(ylo, yhi, true, sl, sh, L, K);
    fix_trig_fixed(ylo, yhi, false, cl, ch, L, K);
    /* sin 2y = 2 sin y cos y */
    fix_mul(sl, cl, s2l, L, K, false);
    fix_mul_small(s2l, 2, s2l, L);
    fix_mul(sh, ch, s2h, L, K, true);
    fix_mul_small(s2h, 2, s2h, L);
    /* cos 2y = cos^2 y - sin^2 y, not negative */
    fix_mul(cl, cl, t, L, K, false);
    fix_mul(sh, sh, u, L, K, true);
    fix_sub_clamp(t, u, c2l, L);
    fix_mul(ch, ch, t, L, K, true);
    fix_mul(sl, sl, u, L, K, false);
    fix_sub_clamp(t, u, c2h, L);
    /* sin 4y = 2 sin 2y cos 2y */
    fix_mul(s2l, c2l, t, L, K, false);
    fix_mul_small(t, 2, t, L);
    s->lo = wide_interval_of_fixed(ar, t, L, K, 1);
    fix_mul(s2h, c2h, t, L, K, true);
    fix_mul_small(t, 2, t, L);
    s->hi = wide_interval_of_fixed(ar, t, L, K, 1);
    if (c)
    {
      /* cos 4y = cos^2 2y - sin^2 2y */
      fix_mul(c2l, c2l, t, L, K, false);
      fix_mul(s2h, s2h, u, L, K, true);
      c->lo = dyadic_wide_sub(ar, wide_interval_of_fixed(ar, t, L, K, 1),
        wide_interval_of_fixed(ar, u, L, K, 1));
      fix_mul(c2h, c2h, t, L, K, true);
      fix_mul(s2l, s2l, u, L, K, false);
      c->hi = dyadic_wide_sub(ar, wide_interval_of_fixed(ar, t, L, K, 1),
        wide_interval_of_fixed(ar, u, L, K, 1));
    }
  }
  for (int i = 0; i < 12; i++)
    pfree(v[i]);
  return ok;
}

/**
 * @brief Enclose the sine and the cosine of @p deg degrees at the scale
 * 2^-K, exactly where they are rational (#trig_factor_exact)
 * @details Each is reduced to the sine or the cosine of an angle in [0, 45]
 * (#trig_reduce) and enclosed by #fix_trig, as #sind_nearest reads it
 */
static void
wide_interval_sincos_deg(DyadicWideArena *ar, double deg, int L, int K,
  WideInterval *s, WideInterval *c)
{
  uint32_t *lo = palloc(L * sizeof(uint32_t));
  uint32_t *hi = palloc(L * sizeof(uint32_t));
  for (int k = 0; k < 2; k++)
  {
    TrigFactor f;
    trig_reduce(deg, k == 0, &f);
    WideInterval *r = (k == 0) ? s : c;
    double num;
    if (trig_factor_exact(&f, &num))
    {
      *r = wide_interval_of_double(ar, f.sign * num);
      continue;
    }
    fix_trig(f.a, f.is_sin, lo, hi, L, K);
    if (f.sign > 0)
    {
      r->lo = wide_interval_of_fixed(ar, lo, L, K, 1);
      r->hi = wide_interval_of_fixed(ar, hi, L, K, 1);
    }
    else
    {
      r->lo = wide_interval_of_fixed(ar, hi, L, K, -1);
      r->hi = wide_interval_of_fixed(ar, lo, L, K, -1);
    }
  }
  pfree(lo); pfree(hi);
}

/**
 * @brief Enclose the quotient of two positive integers below 2^62 at the
 * scale 2^-K (#fix_div_shift)
 */
static WideInterval
wide_interval_ratio(DyadicWideArena *ar, uint64 num, uint64 den, int L,
  int K)
{
  uint32_t *a = palloc0(L * sizeof(uint32_t));
  uint32_t *d = palloc0(L * sizeof(uint32_t));
  uint32_t *q = palloc(L * sizeof(uint32_t));
  a[0] = (uint32_t) num; a[1] = (uint32_t) (num >> 32);
  d[0] = (uint32_t) den; d[1] = (uint32_t) (den >> 32);
  WideInterval r;
  fix_div_shift(a, K, d, q, L, false);
  r.lo = wide_interval_of_fixed(ar, q, L, K, 1);
  fix_div_shift(a, K, d, q, L, true);
  r.hi = wide_interval_of_fixed(ar, q, L, K, 1);
  pfree(a); pfree(d); pfree(q);
  return r;
}

/* The unit vector of a longitude and a latitude in degrees, enclosed */
static void
wide_interval_unit(DyadicWideArena *ar, const POINT2D *p, int L, int K,
  WideInterval *v)
{
  WideInterval sla, cla, slo, clo;
  wide_interval_sincos_deg(ar, p->y, L, K, &sla, &cla);
  wide_interval_sincos_deg(ar, p->x, L, K, &slo, &clo);
  v[0] = wide_interval_mul(ar, cla, clo);
  v[1] = wide_interval_mul(ar, cla, slo);
  v[2] = sla;
}

/**
 * @brief Set the scaled position N and the scale s of a geography point
 * segment at the fraction num / den, its position being N / s, enclosed
 * @details With A and B the unit vectors of its ends and om the angle between
 * them, the position at the fraction f is the spherical interpolation
 * (sin((1 - f) om) A + sin(f om) B) / sin(om), and sin(om) = |A x B|, so no
 * quotient is taken; a segment whose ends are one position stands at A, s
 * being 1
 * @return False where the precision does not suffice
 */
static bool
wide_interval_geogsegm(DyadicWideArena *ar, const POINT2D *p0,
  const POINT2D *p1, uint64 num, uint64 den, int L, int K, WideInterval *N,
  WideInterval *s)
{
  WideInterval A[3], B[3], X[3];
  wide_interval_unit(ar, p0, L, K, A);
  if (lonlat_same_position(p0, p1, false))
  {
    for (int i = 0; i < 3; i++)
      N[i] = A[i];
    *s = wide_interval_of_int64(ar, 1);
    return true;
  }
  wide_interval_unit(ar, p1, L, K, B);
  wide_interval_cross3(ar, A, B, X);
  WideInterval x2 = wide_interval_dot3(ar, X, X);
  WideInterval dot = wide_interval_dot3(ar, A, B);
  WideInterval om, th, ph, sth, sph;
  if (! wide_interval_sqrt(ar, x2, L, K, s) ||
      ! wide_interval_atan2(ar, *s, dot, L, K, &om))
    return false;
  th = wide_interval_mul(ar, om, wide_interval_ratio(ar, num, den, L, K));
  ph = wide_interval_mul(ar, om,
    wide_interval_ratio(ar, den - num, den, L, K));
  if (! wide_interval_sincos(ar, th, L, K, &sth, NULL) ||
      ! wide_interval_sincos(ar, ph, L, K, &sph, NULL))
    return false;
  for (int i = 0; i < 3; i++)
    N[i] = wide_interval_add(ar, wide_interval_mul(ar, sph, A[i]),
      wide_interval_mul(ar, sth, B[i]));
  return true;
}

/* The interval a 2^e, exactly: copies of its ends by #dyadic_wide_ldexp */
static WideInterval
wide_interval_ldexp(DyadicWideArena *ar, WideInterval a, int e)
{
  WideInterval r = { dyadic_wide_scaled(ar, a.lo, e),
    dyadic_wide_scaled(ar, a.hi, e) };
  return r;
}

/**
 * @brief Enclose dist / (2 radius) at the scale 2^-K, both positive doubles
 * and the quotient below 2
 */
static WideInterval
wide_interval_half_angle(DyadicWideArena *ar, double dist, double radius,
  int L, int K)
{
  int ed, er;
  uint64 md = (uint64) ldexp(frexp(dist, &ed), 53);
  uint64 mr = (uint64) ldexp(frexp(radius, &er), 53);
  /* dist / (2 radius) = md / mr 2^(ed - er - 1) */
  int k = K + ed - er - 1;
  if (k < 0)
  {
    /* Below 2^-K: [0, 2^-K] */
    WideInterval r;
    r.lo = dyadic_wide_of_int64(ar, 0);
    r.hi = dyadic_wide_of_int64(ar, 1);
    dyadic_wide_ldexp(r.hi, - K);
    return r;
  }
  /* The ratio read at the scale 2^-k is the value at the scale 2^-K */
  return wide_interval_ldexp(ar, wide_interval_ratio(ar, md, mr, L, k),
    k - K);
}

/* The segments, the distance and the time #geog_motion_dwithin_at_wide
 * reads at each precision */
typedef struct
{
  const POINT2D *ends[2][2];
  double dist, radius;
  int64 D, n;
} GeogDwithinArgs;

/* The comparison of #geog_motion_dwithin_at_wide at the scale 2^-K: 1 or 0,
 * 2 where it is undecided */
static int
geog_motion_dwithin_at(DyadicWideArena *ar, int L, int K,
  const void *arg)
{
  const GeogDwithinArgs *x = arg;
  WideInterval N[2][3], s[2], sx;
  bool ok = true;
  for (int k = 0; k < 2 && ok; k++)
    ok = wide_interval_geogsegm(ar, x->ends[k][0], x->ends[k][1],
      (uint64) x->n, (uint64) x->D, L, K, N[k], &s[k]);
  if (ok)
    ok = wide_interval_sincos(ar, wide_interval_half_angle(ar, x->dist,
      x->radius, L, K), L, K, &sx, NULL);
  if (! ok)
    return 2;
  /* 4 sin^2(d / 2R) s1^2 s2^2 - |s2 N1 - s1 N2|^2 */
  WideInterval lim = wide_interval_mul(ar, sx, wide_interval_mul(ar,
    s[0], s[1]));
  WideInterval rhs = wide_interval_mul(ar, lim, lim);
  rhs = wide_interval_add(ar, rhs, rhs);
  rhs = wide_interval_add(ar, rhs, rhs);
  WideInterval v[3];
  for (int i = 0; i < 3; i++)
    v[i] = wide_interval_sub(ar, wide_interval_mul(ar, s[1], N[0][i]),
      wide_interval_mul(ar, s[0], N[1][i]));
  WideInterval h = wide_interval_sub(ar, rhs, wide_interval_dot3(ar, v, v));
  if (wide_sign(h.lo) >= 0)
    return 1;
  if (wide_sign(h.hi) < 0)
    return 0;
  return 2;
}

/**
 * @brief Return 1 or 0 where two geography point segments are within a
 * distance on the sphere at the microsecond @p n of a segment of @p D
 * microseconds, or not, 2 where the precision does not decide it
 * @details The precise tier of #geog_motion_dwithin_at_exact, the geodetic
 * twin of the wide tier of the planar kernel
 * (#point_motion_dwithin_period_exact). With each position P = N / s
 * (#wide_interval_geogsegm), the two are within the distance d where
 * |P1 - P2| <= 2 sin(d / 2R), that is where
 * 4 sin^2(d / 2R) s1^2 s2^2 - |s2 N1 - s1 N2|^2 is not negative, read on
 * intervals of exact values at a precision raised until the interval lies
 * clear of 0
 * @param[in] a0,a1 Ends of the first segment, longitude and latitude
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] dist Distance, positive, below pi times @p radius
 * @param[in] radius Radius of the sphere
 * @param[in] D Duration of the segment in microseconds, below 2^62
 * @param[in] n Microsecond from the start of the segment
 */
int
geog_motion_dwithin_at_wide(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double dist, double radius, int64 D,
  int64 n)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  GeogDwithinArgs x = { { { a0, a1 }, { b0, b1 } }, dist, radius, D, n };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  int result = wide_sign_raised(ar, geog_motion_dwithin_at, &x,
    ANGLE_LAST_BITS, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/*****************************************************************************
 * The side of a great circle, on the degrees
 *
 * The side of the great circle from A to B on which a position P lies is the
 * sign of det[A, B, P], A, B and P the true unit vectors of their degrees.
 * It is read first on their bounded unit vectors (#lonlat_vector_bounded),
 * accepted where it clears the bound by which their error and the evaluation
 * in doubles move it; then on intervals of exact values
 * at a precision raised until the interval lies clear of 0, as
 * #geog_motion_dwithin_at_wide raises it. A determinant that is 0 is never
 * clear of 0: it is recognized exactly by the reduction of a sum of roots of
 * unity (#geodetic_triple_is_zero), a position in degrees being a rational
 * multiple of pi.
 *****************************************************************************/

/* Sign of det[A, B, C] of three bounded unit vectors (#lonlat_vector_bounded),
 * each coordinate within its bound e of the exact one, where the evaluation
 * in doubles decides it (#triple_product_filter), else 2: each vector lies
 * within sqrt(3) e of its own, moving the determinant by at most
 * sqrt(3) (ea + eb + ec) (1 + sqrt(3) e)^2 < 2 (ea + eb + ec) */
static int
geodetic_side_filter(const double *a, const double *b, const double *c)
{
  int result = triple_product_filter(a, b, c,
    2.0 * (a[3] + b[3] + c[3]) * (1.0 + 0x1p-40));
  return result ? result : 2;
}

/**
 * @brief Return the sign of det[A, B, C] of the unit vectors of three
 * positions in degrees, or of C . B - (A . B)(A . C) where @p form, enclosed
 * at the scale 2^-K on @p L limbs in the arena @p ar, 2 where the enclosure
 * holds 0
 */
static int
geodetic_sign_at(DyadicWideArena *ar, const POINT2D *a, const POINT2D *b,
  const POINT2D *c, bool form, int L, int K)
{
  WideInterval A[3], B[3], C[3], X[3];
  wide_interval_unit(ar, a, L, K, A);
  wide_interval_unit(ar, b, L, K, B);
  wide_interval_unit(ar, c, L, K, C);
  WideInterval v;
  if (form)
    v = wide_interval_sub(ar, wide_interval_dot3(ar, C, B),
      wide_interval_mul(ar, wide_interval_dot3(ar, A, B),
        wide_interval_dot3(ar, A, C)));
  else
  {
    wide_interval_cross3(ar, B, C, X);
    v = wide_interval_dot3(ar, A, X);
  }
  return wide_interval_sign(v);
}

static bool geodetic_triple_is_zero(const POINT2D *a, const POINT2D *b,
  const POINT2D *c, const POINT2D *d);

/* The positions and the question #geodetic_sign_raised reads */
typedef struct
{
  const POINT2D *a, *b, *c;
  bool form, zero;
} GeodeticSignArgs;

/* The sign of #geodetic_sign_raised at the scale 2^-K */
static int
geodetic_sign_at_k(DyadicWideArena *ar, int L, int K, const void *arg)
{
  const GeodeticSignArgs *x = arg;
  int result = geodetic_sign_at(ar, x->a, x->b, x->c, x->form, L, K);
  if (result == 2 && x->zero && K == ANGLE_FIRST_BITS &&
      geodetic_triple_is_zero(x->a, x->b, x->c, NULL))
    result = 0;
  return result;
}

/**
 * @brief Return the sign #geodetic_sign_at encloses, at a precision raised
 * until it lies clear of 0 (#wide_sign_raised); where @p zero, a determinant
 * whose first enclosure holds 0 is tested for being 0
 * (#geodetic_triple_is_zero)
 * @return -1, 0 or 1, and 2 where the precision does not decide it
 */
static int
geodetic_sign_raised(const POINT2D *a, const POINT2D *b, const POINT2D *c,
  bool form, bool zero)
{
  GeodeticSignArgs x = { a, b, c, form, zero };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  int result = wide_sign_raised(ar, geodetic_sign_at_k, &x, ANGLE_LAST_BITS,
    2);
  dyadic_wide_arena_free(ar);
  return result;
}

/* The order of the roots of unity a class of #geodetic_triple_is_zero reads,
 * the turn of 12 degrees, and the coefficients of the cyclotomic polynomial
 * Phi_30 = x^8 + x^7 - x^5 - x^4 - x^3 + x + 1, the lowest first */
#define ZERO_ORDER 30
static const int PHI30[9] = { 1, 1, 0, -1, -1, -1, 0, 1, 1 };

/* A class of the terms of the sum: the degrees of its first term modulo 12,
 * and the coefficient of each power of the turn of 12 degrees */
typedef struct
{
  const DyadicWide *rest;
  int64 coef[ZERO_ORDER];
} ZeroClass;

/**
 * @brief Return true where det[A, B, C] of the unit vectors of three
 * positions in degrees is proved to be 0, or det[A, B, C + D] of four
 * @details A coordinate of a unit vector is a product of cosines and sines of
 * degrees, cos t = (e^{it} + e^{-it}) / 2 and sin t = cos(t - 90), so the
 * determinant is 1/64 of a sum of 192 terms c e^{i alpha}, 384 for the sum
 * of two determinants, c an integer and
 * alpha a sum of the degrees, each taken once, less or plus, and of quarter
 * turns. Every alpha is a rational number of degrees, so every e^{i alpha} is
 * a root of unity. By the theorem of H. B. Mann on linear relations between
 * roots of unity, the ratio of two roots of a minimal vanishing sum with
 * rational coefficients has an order that is a product of distinct primes;
 * the order of e^{i (alpha - beta)} has no prime factor but 2, 3 and 5, a
 * number of degrees having for denominator a power of 2, so it divides 30
 * and alpha - beta is a multiple of 12 degrees. A vanishing sum being a sum
 * of minimal ones, the sum vanishes exactly where the terms of each class of
 * their degrees modulo 12 sum to 0, that is where the polynomial of the class
 * in the turn of 12 degrees is a multiple of Phi_30, the minimal polynomial
 * of that turn. The degrees are read over a common denominator @p q. The sum
 * of the classes is 0 where each is, whatever @p q; where @p q has another
 * prime factor than 2, 3 and 5 the sum may be 0 with one of them not 0, and
 * the answer is false
 * @param[in] ar Arena holding the degrees
 * @param[in] deg Latitude and longitude of each position times @p q, each
 * below 600 q in magnitude
 * @param[in] npts Number of positions, 3 or 4
 * @param[in] q Denominator, below 2^62
 */
static bool
geodetic_degrees_zero(DyadicWideArena *ar, DyadicWide *(*deg)[2], int npts,
  int64 q)
{
  /* The monomials of each coordinate, (lat, lon, quarter turns), and the
   * integer coefficient of each, 1/4 being the unit */
  static const int MONO[3][4][3] = {
    { { 1, 1, 0 }, { -1, -1, 0 }, { 1, -1, 0 }, { -1, 1, 0 } },
    { { 1, 1, -1 }, { 1, -1, 1 }, { -1, 1, -1 }, { -1, -1, 1 } },
    { { 1, 0, -1 }, { -1, 0, 1 }, { 0, 0, 0 }, { 0, 0, 0 } } };
  static const int NMONO[3] = { 4, 4, 2 }, CMONO[3] = { 1, 1, 2 };
  static const int PERM[6][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 0, 1 },
    { 0, 2, 1 }, { 2, 1, 0 }, { 1, 0, 2 } };
  static const int SPERM[6] = { 1, 1, 1, -1, -1, -1 };

  const DyadicWide *wq = dyadic_wide_of_int64(ar, q),
    *turn = dyadic_wide_mul(ar, wq, dyadic_wide_of_int64(ar, 12));
  ZeroClass *cls = palloc(192 * (npts - 2) * sizeof(ZeroClass));
  int ncls = 0;
  /* The six products of each determinant, the second one reading the fourth
   * position in the place of the third */
  for (int u = 0; u < 6 * (npts - 2); u++)
  {
    int s = u % 6, last = 2 + u / 6;
    const int *p = PERM[s];
    for (int i = 0; i < NMONO[p[0]]; i++)
      for (int j = 0; j < NMONO[p[1]]; j++)
        for (int k = 0; k < NMONO[p[2]]; k++)
        {
          const int *mono[3] = { MONO[p[0]][i], MONO[p[1]][j],
            MONO[p[2]][k] };
          int coef = SPERM[s] * CMONO[p[0]] * CMONO[p[1]] * CMONO[p[2]];
          /* alpha, raised by 3960 degrees to be positive: the six degrees
           * are below 600 in magnitude and the quarter turns below 3 */
          int quarters = mono[0][2] + mono[1][2] + mono[2][2];
          const DyadicWide *alpha = dyadic_wide_mul(ar, wq,
            dyadic_wide_of_int64(ar, 3960 + 90 * quarters));
          for (int l = 0; l < 3; l++)
            for (int t = 0; t < 2; t++)
              if (mono[l][t])
                alpha = dyadic_wide_add_signed(ar, alpha, 1,
                  deg[l == 2 ? last : l][t], mono[l][t]);
          /* The number of turns of 12 degrees in alpha, estimated in doubles
           * and set right on the rest */
          int64 turns = floor(dyadic_wide_approx(alpha) / (12.0 * q));
          const DyadicWide *rest = dyadic_wide_sub(ar, alpha,
            dyadic_wide_mul(ar, turn, dyadic_wide_of_int64(ar, turns)));
          for (; rest->sign < 0; turns--)
            rest = dyadic_wide_add(ar, rest, turn);
          for (; dyadic_wide_cmp(rest, turn) >= 0; turns++)
            rest = dyadic_wide_sub(ar, rest, turn);
          int J = turns % ZERO_ORDER;
          int n = 0;
          while (n < ncls && dyadic_wide_cmp(cls[n].rest, rest) != 0)
            n++;
          if (n == ncls)
          {
            cls[n].rest = rest;
            memset(cls[n].coef, 0, sizeof(cls[n].coef));
            ncls++;
          }
          cls[n].coef[J] += coef;
        }
  }
  bool zero = true;
  for (int n = 0; n < ncls && zero; n++)
  {
    /* The remainder of the polynomial of the class modulo Phi_30; each step
     * at most doubles the greatest coefficient, below 2^10 at the start */
    int64 *r = cls[n].coef;
    for (int m = ZERO_ORDER - 1; m >= 8; m--)
    {
      int64 lead = r[m];
      if (! lead)
        continue;
      for (int k = 0; k <= 8; k++)
        r[m - 8 + k] -= lead * PHI30[k];
    }
    for (int m = 0; m < 8 && zero; m++)
      zero = (r[m] == 0);
  }
  pfree(cls);
  return zero;
}

/* Set the latitude and the longitude of a position times @p q, exactly, the
 * degrees modulo 360 (fmod is exact) */
static void
geodetic_degrees_set(DyadicWideArena *ar, const POINT2D *p, int64 q,
  DyadicWide **deg)
{
  const DyadicWide *wq = dyadic_wide_of_int64(ar, q);
  deg[0] = dyadic_wide_mul(ar, dyadic_wide_of_double(ar, fmod(p->y, 360.0)),
    wq);
  deg[1] = dyadic_wide_mul(ar, dyadic_wide_of_double(ar, fmod(p->x, 360.0)),
    wq);
  return;
}

/**
 * @brief Return true where det[A, B, C] of the unit vectors of three
 * positions in degrees is exactly 0, or det[A, B, C + D] where a fourth one
 * @p d is given (#geodetic_degrees_zero)
 */
static bool
geodetic_triple_is_zero(const POINT2D *a, const POINT2D *b, const POINT2D *c,
  const POINT2D *d)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  const POINT2D *pts[4] = { a, b, c, d };
  DyadicWide *deg[4][2];
  int npts = d ? 4 : 3;
  for (int i = 0; i < npts; i++)
    geodetic_degrees_set(ar, pts[i], 1, deg[i]);
  bool result = geodetic_degrees_zero(ar, deg, npts, 1);
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Return the sign of det[A, B, C] of the unit vectors of three
 * positions in degrees, exactly: -1, 0 or 1, and 2 where the precision does
 * not decide a determinant that is not 0
 * @param[in] a,b,c Positions, longitude and latitude in degrees
 * @param[in] va,vb,vc Their bounded unit vectors (#lonlat_vector_bounded),
 * four doubles each
 */
int
geodetic_side(const POINT2D *a, const POINT2D *b, const POINT2D *c,
  const double *va, const double *vb, const double *vc)
{
  int result = geodetic_side_filter(va, vb, vc);
  return (result != 2) ? result : geodetic_sign_raised(a, b, c, false, true);
}

/**
 * @brief Return true where the middle of the great circle segment between two
 * positions lies on the great circle through @p a and @p b, exactly
 * @details The middle is C + D up to its length, for the unit vectors C and D
 * of the two (#geodetic_triple_is_zero)
 * @pre The positions @p c and @p d are not antipodal
 */
bool
geodetic_middle_on_circle(const POINT2D *a, const POINT2D *b,
  const POINT2D *c, const POINT2D *d)
{
  return geodetic_triple_is_zero(a, b, c, d);
}

/**
 * @brief Return true where the great circle through @p a and @p b is proved
 * to pass through a position one of whose degrees moves linearly in time, at
 * the microsecond @p n of a segment of @p D microseconds
 * (#geodetic_degrees_zero)
 * @param[in] a,b Positions, longitude and latitude in degrees
 * @param[in] c Position at the start of the segment
 * @param[in] lat True where the latitude moves, on past a pole on the
 * meridian of the start, false where the longitude does
 * @param[in] d Three doubles whose sum is what it moves by, at most 180
 * @param[in] n,D Microsecond and duration, below 2^62
 */
bool
geodetic_motion_on_circle(const POINT2D *a, const POINT2D *b,
  const POINT2D *c, bool lat, const double *d, int64 n, int64 D)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  DyadicWide *deg[3][2];
  geodetic_degrees_set(ar, a, D, deg[0]);
  geodetic_degrees_set(ar, b, D, deg[1]);
  geodetic_degrees_set(ar, c, D, deg[2]);
  deg[2][lat ? 0 : 1] = wide_linear_value(ar,
    fmod(lat ? c->y : c->x, 360.0), d, n, D);
  bool result = geodetic_degrees_zero(ar, deg, 3, D);
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Return the sign of C . B - (A . B)(A . C) of the unit vectors of
 * three positions in degrees, 2 where the precision does not decide it
 * @details For a position C on the great circle of the edge from A to B,
 * C . B - (A . B)(A . C) = (A x C) . (A x B) is positive where C lies on the
 * side of A that B lies on, and 0 only where C is A or its antipode
 * @pre C is neither A nor its antipode
 */
int
geodetic_order_sign(const POINT2D *a, const POINT2D *b, const POINT2D *c)
{
  return geodetic_sign_raised(a, b, c, true, false);
}

/*****************************************************************************
 * The meeting of two geography edges with heights
 *
 * The height of an edge runs linearly with the angle between its ends, so two
 * edges meet where their great-circle arcs do and their heights are equal
 * there. Where the arcs meet is read on the degrees (#geodetic_side,
 * #geodetic_order_sign). The difference of the two heights at a common
 * position X is
 *   za - zb + fa ra - fb rb
 * for the heights za and zb of the starts, the rises ra and rb, and the
 * fractions fa and fb at which the edges pass X, each the quotient of two
 * angles. Its sign is that of an interval of exact values at a precision
 * raised until it lies clear of 0. A difference that is 0 is never clear of
 * 0: it is recognized where the degrees prove both fractions rational, or
 * one edge the mirror of the other, as #geogpointsegm_meeting proves the
 * meeting of two moving points. Any other one is undecided.
 *****************************************************************************/

/* The edges and the common position #geodetic_height_sign_at reads, x NULL
 * where it is the crossing of the two arcs */
typedef struct
{
  const POINT4D *e[2][2];
  const POINT2D *x;
} GeodeticHeightArgs;

/* The longitude and the latitude of a position */
static inline POINT2D
point4d_lonlat(const POINT4D *p)
{
  POINT2D result = { p->x, p->y };
  return result;
}

/**
 * @brief Set the angle between two directions, enclosed at the scale 2^-K,
 * and return false where the precision does not state it
 */
static bool
wide_interval_angle(DyadicWideArena *ar, const WideInterval *u,
  const WideInterval *v, int L, int K, WideInterval *r)
{
  WideInterval c[3], s;
  wide_interval_cross3(ar, u, v, c);
  return wide_interval_sqrt(ar, wide_interval_dot3(ar, c, c), L, K, &s) &&
    wide_interval_atan2(ar, s, wide_interval_dot3(ar, u, v), L, K, r);
}

/**
 * @brief Set the crossing of two great-circle arcs, up to its length, on the
 * side of the first one, enclosed at the scale 2^-K
 * @return False where the precision does not decide that side
 */
static bool
geodetic_crossing_at(DyadicWideArena *ar, const POINT4D *const e[2][2], int L,
  int K, WideInterval *X)
{
  WideInterval u[2][2][3], n[2][3], sum[3];
  for (int k = 0; k < 2; k++)
  {
    for (int i = 0; i < 2; i++)
    {
      POINT2D p = point4d_lonlat(e[k][i]);
      wide_interval_unit(ar, &p, L, K, u[k][i]);
    }
    wide_interval_cross3(ar, u[k][0], u[k][1], n[k]);
  }
  for (int i = 0; i < 3; i++)
    sum[i] = wide_interval_add(ar, u[0][0][i], u[0][1][i]);
  wide_interval_cross3(ar, n[0], n[1], X);
  int side = wide_interval_sign(wide_interval_dot3(ar, X, sum));
  if (side == 2)
    return false;
  if (side < 0)
  {
    WideInterval zero = wide_interval_of_int64(ar, 0);
    for (int i = 0; i < 3; i++)
      X[i] = wide_interval_sub(ar, zero, X[i]);
  }
  return true;
}

/**
 * @brief Return the sign of the difference of the heights of two edges at a
 * common position, enclosed at the scale 2^-K, 2 where the enclosure holds 0
 */
static int
geodetic_height_sign_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  const GeodeticHeightArgs *a = arg;
  WideInterval X[3];
  if (a->x)
    wide_interval_unit(ar, a->x, L, K, X);
  else if (! geodetic_crossing_at(ar, a->e, L, K, X))
    return 2;
  /* za - zb, then + ra pa / oa and - rb pb / ob, times the angles oa, ob */
  WideInterval h = wide_interval_sub(ar,
    wide_interval_of_double(ar, a->e[0][0]->z),
    wide_interval_of_double(ar, a->e[1][0]->z));
  WideInterval scale = wide_interval_of_int64(ar, 1);
  for (int k = 0; k < 2; k++)
  {
    const POINT4D *p = a->e[k][0], *q = a->e[k][1];
    if (p->z == q->z)
      continue;
    WideInterval P[3], Q[3], om, ph;
    POINT2D p2 = point4d_lonlat(p), q2 = point4d_lonlat(q);
    wide_interval_unit(ar, &p2, L, K, P);
    wide_interval_unit(ar, &q2, L, K, Q);
    if (! wide_interval_angle(ar, P, Q, L, K, &om) ||
        ! wide_interval_angle(ar, P, X, L, K, &ph))
      return 2;
    WideInterval rise = wide_interval_sub(ar,
      wide_interval_of_double(ar, q->z), wide_interval_of_double(ar, p->z));
    WideInterval t = wide_interval_mul(ar, wide_interval_mul(ar, rise, ph),
      scale);
    h = wide_interval_mul(ar, h, om);
    h = k ? wide_interval_sub(ar, h, t) : wide_interval_add(ar, h, t);
    scale = wide_interval_mul(ar, scale, om);
  }
  return wide_interval_sign(h);
}

/**
 * @brief Return true where the degrees prove the fraction at which an edge
 * passes a position rational, set as the quotient of two exact values
 * @details It is 0 or 1 at an end; the fraction of the longitudes on the
 * equator and of the latitudes on a meridian, where the degrees run linearly
 * with the angle; and 1/2 where the middle of the edge lies on the great
 * circle of the other one (#geodetic_middle_on_circle), the two circles being
 * distinct. An edge at one height needs no fraction
 * @param[in] ar Arena
 * @param[in] e,f Edge and the other edge
 * @param[in] x Position, NULL where its degrees are not known
 * @param[in] distinct True where the two edges lie on distinct circles
 * @param[out] num,den Fraction, den not 0
 */
static bool
geodetic_fraction_exact(DyadicWideArena *ar, const POINT4D *const e[2],
  const POINT4D *const f[2], const POINT2D *x, bool distinct,
  DyadicWide **num, DyadicWide **den)
{
  POINT2D p = point4d_lonlat(e[0]), q = point4d_lonlat(e[1]);
  *num = dyadic_wide_of_int64(ar, 0);
  *den = dyadic_wide_of_int64(ar, 1);
  if (e[0]->z == e[1]->z || (x && lonlat_same_position(&p, x, false)))
    return true;
  if (x && lonlat_same_position(&q, x, false))
  {
    *num = *den;
    return true;
  }
  if (x)
  {
    bool equator = p.y == 0.0 && q.y == 0.0 && x->y == 0.0 &&
      fabs(q.x - p.x) < 179.0 && Min(p.x, q.x) < x->x && x->x < Max(p.x, q.x);
    if (equator || (p.x == q.x && p.x == x->x))
    {
      const DyadicWide *start =
        dyadic_wide_of_double(ar, equator ? p.x : p.y);
      *num = dyadic_wide_sub(ar,
        dyadic_wide_of_double(ar, equator ? x->x : x->y), start);
      *den = dyadic_wide_sub(ar,
        dyadic_wide_of_double(ar, equator ? q.x : q.y), start);
      return true;
    }
  }
  if (! distinct)
    return false;
  POINT2D c = point4d_lonlat(f[0]), d = point4d_lonlat(f[1]);
  if (! geodetic_middle_on_circle(&c, &d, &p, &q))
    return false;
  *num = dyadic_wide_of_int64(ar, 1);
  *den = dyadic_wide_of_int64(ar, 2);
  return true;
}

/**
 * @brief Return the sign of the difference of the heights of two edges at a
 * common position: -1, 0 or 1, and 2 where it is undecided
 * @param[in] a0,a1,b0,b1 Ends of the edges, an edge with one end twice being
 * a position at a height
 * @param[in] x Common position, NULL where it is the crossing of the arcs
 * @param[in] distinct True where the edges lie on distinct great circles
 */
static int
geodetic_height_sign(const POINT4D *a0, const POINT4D *a1, const POINT4D *b0,
  const POINT4D *b1, const POINT2D *x, bool distinct)
{
  GeodeticHeightArgs args = { { { a0, a1 }, { b0, b1 } }, x };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  DyadicWide *n0, *d0, *n1, *d1;
  int result = 2;
  /* Two edges that cross and are the mirror of one another, in either
   * direction, pass their crossing at one height */
  const POINT4D e1[4] = { *a0, *a1, *b0, *b1 }, e2[4] = { *a0, *a1, *b1, *b0 };
  /* The crossing of the equator and a meridian has known degrees */
  POINT2D known;
  if (! x)
  {
    bool ea = a0->y == 0.0 && a1->y == 0.0, eb = b0->y == 0.0 && b1->y == 0.0;
    if ((ea && b0->x == b1->x) || (eb && a0->x == a1->x))
    {
      known.x = ea ? b0->x : a0->x;
      known.y = 0.0;
      args.x = x = &known;
    }
  }
  if (geodetic_fraction_exact(ar, args.e[0], args.e[1], x, distinct, &n0,
        &d0) &&
      geodetic_fraction_exact(ar, args.e[1], args.e[0], x, distinct, &n1,
        &d1))
  {
    /* (za - zb) d0 d1 + n0 d1 ra - n1 d0 rb, over d0 d1 */
    DyadicWide *z[4];
    const POINT4D *ends[4] = { a0, a1, b0, b1 };
    for (int i = 0; i < 4; i++)
      z[i] = dyadic_wide_of_double(ar, ends[i]->z);
    const DyadicWide *dd = dyadic_wide_mul(ar, d0, d1);
    const DyadicWide *h = dyadic_wide_mul(ar,
      dyadic_wide_sub(ar, z[0], z[2]), dd);
    h = dyadic_wide_add(ar, h, dyadic_wide_mul(ar,
      dyadic_wide_mul(ar, n0, d1), dyadic_wide_sub(ar, z[1], z[0])));
    h = dyadic_wide_sub(ar, h, dyadic_wide_mul(ar,
      dyadic_wide_mul(ar, n1, d0), dyadic_wide_sub(ar, z[3], z[2])));
    result = wide_sign(h) * wide_sign(dd);
  }
  else if (! args.x && (geogpointsegm_height_mirrored(e1) ||
      geogpointsegm_height_mirrored(e2)))
    result = 0;
  else
    result = wide_sign_raised(ar, geodetic_height_sign_at, &args,
      ANGLE_LAST_BITS, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/* The value at the microsecond n of a segment of D microseconds from z0 to
 * z1, times D, exactly (#wide_linear_value) */
static WideInterval
wide_interval_linear(DyadicWideArena *ar, double z0, double z1, int64 n,
  int64 D)
{
  const double d[3] = { z1, - z0, 0.0 };
  return wide_interval_point(wide_linear_value(ar, z0, d, n, D));
}

/* The operands of #geog_motion_edge_height_sign */
typedef struct
{
  const POINT4D *p[2];   /**< Ends of the segment */
  const POINT4D *e[2];   /**< Ends of the edge */
  int64 D, n;            /**< Duration and microsecond */
} GeogEdgeHeightArgs;

/* The sign of #geog_motion_edge_height_sign at the scale 2^-K: the height of
 * the edge is za + (zb - za) ph / om, ph the angle from its start and om its
 * own, all times om and the duration */
static int
geog_motion_edge_height_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  const GeogEdgeHeightArgs *x = arg;
  POINT2D p0 = point4d_lonlat(x->p[0]), p1 = point4d_lonlat(x->p[1]),
    a = point4d_lonlat(x->e[0]), b = point4d_lonlat(x->e[1]);
  WideInterval N[3], A[3], B[3], c[3], s, om, ph;
  if (! wide_interval_geogsegm(ar, &p0, &p1, x->n, x->D, L, K, N, &s))
    return 2;
  wide_interval_unit(ar, &a, L, K, A);
  wide_interval_unit(ar, &b, L, K, B);
  if (! wide_interval_angle(ar, A, B, L, K, &om) ||
      ! wide_interval_angle(ar, A, N, L, K, &ph))
    return 2;
  /* The angle is negative before the start of the edge */
  WideInterval n[3];
  wide_interval_cross3(ar, A, N, c);
  wide_interval_cross3(ar, A, B, n);
  int before = wide_interval_sign(wide_interval_dot3(ar, c, n));
  if (before == -1)
    ph = wide_interval_sub(ar, wide_interval_of_int64(ar, 0), ph);
  else if (before != 1)
    ph.lo = wide_interval_sub(ar, wide_interval_of_int64(ar, 0), ph).lo;
  WideInterval D = wide_interval_of_int64(ar, x->D),
    za = wide_interval_of_double(ar, x->e[0]->z),
    rise = wide_interval_sub(ar, wide_interval_of_double(ar, x->e[1]->z), za);
  return wide_interval_sign(wide_interval_sub(ar,
    wide_interval_mul(ar, wide_interval_sub(ar,
        wide_interval_linear(ar, x->p[0]->z, x->p[1]->z, x->n, x->D),
      wide_interval_mul(ar, za, D)), om),
    wide_interval_mul(ar, wide_interval_mul(ar, rise, ph), D)));
}

/* Set the coordinates of the ends of a segment and of an edge on one great
 * circle, p0, p1, a and b, where one runs with the angle: the fraction of the
 * edge where the two ends of the segment are ends of the edge, and the degree
 * on the equator and on a meridian */
static bool
geog_motion_edge_coords(const POINT4D *p0, const POINT4D *p1,
  const POINT4D *a, const POINT4D *b, double *u)
{
  const POINT4D *p[4] = { p0, p1, a, b };
  POINT2D q[4];
  for (int k = 0; k < 4; k++)
    q[k] = point4d_lonlat(p[k]);
  u[2] = 0.0;
  u[3] = 1.0;
  bool ends = true;
  for (int k = 0; k < 2 && ends; k++)
  {
    u[k] = lonlat_same_position(&q[k], &q[3], false) ? 1.0 : 0.0;
    ends = u[k] == 1.0 || lonlat_same_position(&q[k], &q[2], false);
  }
  if (ends)
    return true;
  bool meridian = p0->x == p1->x && a->x == b->x && p0->x == a->x,
    equator = p0->y == 0.0 && p1->y == 0.0 && a->y == 0.0 && b->y == 0.0 &&
      fabs(p0->x - p1->x) < 179.0 && fabs(a->x - b->x) < 179.0 &&
      Min(a->x, b->x) <= Max(p0->x, p1->x) &&
      Min(p0->x, p1->x) <= Max(a->x, b->x);
  for (int k = 0; k < 4; k++)
    u[k] = equator ? p[k]->x : p[k]->y;
  return meridian || equator;
}

/**
 * @brief Return the sign of the height of a geography point segment above the
 * edge on whose great circle it lies at the microsecond @p n of a segment of
 * @p D microseconds, -1, 0 or 1, and 2 where it is undecided
 * @details The heights of the segment and of the edge are linear with the
 * angle, the one of the edge past its ends too. The sign is exact at an end of
 * both, where the edge is level, and where a coordinate runs with the angle
 * (#geog_motion_edge_coords); elsewhere it is read on enclosures of raised
 * precision
 * @param[in] p0,p1 Ends of the segment
 * @param[in] a,b Ends of the edge, two positions
 */
int
geog_motion_edge_height_sign(const POINT4D *p0, const POINT4D *p1,
  const POINT4D *a, const POINT4D *b, int64 D, int64 n)
{
  /* At an end of the two, or at rest there, the heights are given */
  const POINT4D *p = (n == 0) ? p0 : ((n == D) ? p1 : NULL);
  if (p)
    for (int k = 0; k < 2; k++)
    {
      const POINT4D *e = k ? b : a;
      POINT2D pp = point4d_lonlat(p), pe = point4d_lonlat(e);
      if (lonlat_same_position(&pp, &pe, false))
        return (p->z > e->z) - (p->z < e->z);
    }
  GeogEdgeHeightArgs x = { { p0, p1 }, { a, b }, D, n };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  double u[4];
  int result;
  if (geog_motion_edge_coords(p0, p1, a, b, u) || a->z == b->z)
  {
    WideInterval wD = wide_interval_of_int64(ar, D),
      za = wide_interval_of_double(ar, a->z),
      h = wide_interval_sub(ar,
        wide_interval_linear(ar, p0->z, p1->z, n, D),
        wide_interval_mul(ar, za, wD));
    /* Every term is exact, the two ends of its interval one */
    if (a->z == b->z)
      result = wide_sign(h.lo);
    else
    {
      /* The coordinate of the segment, times its duration */
      WideInterval c0 = wide_interval_of_double(ar, u[2]),
        run = wide_interval_sub(ar, wide_interval_of_double(ar, u[3]),
          c0),
        at = wide_interval_linear(ar, u[0], u[1], n, D),
        rise = wide_interval_sub(ar, wide_interval_of_double(ar, b->z), za);
      WideInterval v = wide_interval_sub(ar, wide_interval_mul(ar, h, run),
        wide_interval_mul(ar, rise, wide_interval_sub(ar, at,
          wide_interval_mul(ar, c0, wD))));
      result = wide_sign(v.lo) * wide_interval_sign(run);
    }
  }
  else
    result = wide_sign_raised(ar, geog_motion_edge_height_at, &x,
      ANGLE_LAST_BITS, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Return 1 or 0 where two geography edges with heights meet or not,
 * exactly, and 2 where it is undecided
 * @details An edge whose two ends are one position is vertical, and a point
 * where its heights are equal too. Two edges on one great circle share an
 * arc, along which the difference of their heights is linear: they meet where
 * its signs at the two ends of the arc, each an end of an edge, are opposite
 * or one of them is 0
 * @param[in] a0,a1,b0,b1 Ends of the edges, longitudes and latitudes in
 * degrees and heights
 */
int
geodetic_edges_meet(const POINT4D *a0, const POINT4D *a1, const POINT4D *b0,
  const POINT4D *b1)
{
  /* The heights alone may part them */
  if (Max(a0->z, a1->z) < Min(b0->z, b1->z) ||
      Max(b0->z, b1->z) < Min(a0->z, a1->z))
    return 0;
  const POINT4D *e[2][2] = { { a0, a1 }, { b0, b1 } };
  POINT2D p[2][2];
  double v[2][2][4];
  for (int k = 0; k < 2; k++)
    for (int i = 0; i < 2; i++)
    {
      p[k][i] = point4d_lonlat(e[k][i]);
      lonlat_vector_bounded(p[k][i].x, p[k][i].y, v[k][i]);
    }
  bool point[2];
  for (int k = 0; k < 2; k++)
  {
    point[k] = lonlat_same_position(&p[k][0], &p[k][1], false);
    /* Antipodal ends state no great circle */
    if (! point[k] && lonlat_same_position(&p[k][0], &p[k][1], true))
      return 2;
  }
  if (point[0] && point[1])
    return lonlat_same_position(&p[0][0], &p[1][0], false) ? 1 : 0;
  if (point[0] || point[1])
  {
    /* The height of the edge at the position lies between the two */
    int m = point[0] ? 1 : 0, w = 1 - m;
    int on = geog_edge_holds_lonlat(&p[m][0], &p[m][1], &p[w][0]);
    if (on != 1)
      return on;
    const POINT4D *lo = e[w][0], *hi = e[w][1];
    if (lo->z > hi->z)
    {
      lo = e[w][1];
      hi = e[w][0];
    }
    int s0 = geodetic_height_sign(e[m][0], e[m][1], lo, lo, &p[w][0], false);
    int s1 = geodetic_height_sign(e[m][0], e[m][1], hi, hi, &p[w][0], false);
    if (s0 == -1 || s1 == 1)
      return 0;
    return (s0 == 2 || s1 == 2) ? 2 : 1;
  }

  /* The sides of the ends of each edge with respect to the other one */
  int side[2][2];
  for (int k = 0; k < 2; k++)
  {
    int o = 1 - k;
    for (int i = 0; i < 2; i++)
      side[k][i] = geodetic_side(&p[o][0], &p[o][1], &p[k][i], v[o][0],
        v[o][1], v[k][i]);
    if (side[k][0] == side[k][1] && abs(side[k][0]) == 1)
      return 0;
  }
  if (side[0][0] == 2 || side[0][1] == 2 || side[1][0] == 2 ||
      side[1][1] == 2)
    return 2;
  /* Two ends of an edge that is no half circle on the other one's circle
   * make the two circles one */
  bool distinct = (side[0][0] != 0 || side[0][1] != 0);
  bool above = false, below = false, unknown = false, end = false;
  for (int k = 0; k < 2; k++)
    for (int i = 0; i < 2; i++)
    {
      if (side[k][i] != 0)
        continue;
      end = true;
      int on = geog_edge_holds_lonlat(&p[1 - k][0], &p[1 - k][1],
        &p[k][i]);
      if (on == 0)
        continue;
      int s = (on == 2) ? 2 : geodetic_height_sign(a0, a1, b0, b1, &p[k][i],
        distinct);
      if (s == 0)
        return 1;
      above = above || s == 1;
      below = below || s == -1;
      unknown = unknown || s == 2;
    }
  if (end)
  {
    if (above && below)
      return 1;
    return unknown ? 2 : 0;
  }
  /* The circles cross inside the two arcs, or inside one and the antipode of
   * the other where the two orientations differ
   * (#geog_motion_segm_meet_period) */
  if (side[1][0] == side[0][0])
    return 0;
  int s = geodetic_height_sign(a0, a1, b0, b1, NULL, true);
  return (s == 2) ? 2 : (s == 0);
}

/*****************************************************************************
 * Bodies in rigid motion
 *
 * A body in rigid motion in the plane, from the pose (x0, y0, th0) to the
 * pose (x1, y1, th1), places its point u, given in its own frame, at the
 * fraction t of the segment at C(t) + R(th(t)) u, where
 * C(t) = C0 + (C1 - C0) t and th(t) = th0 + om t, om being the turn
 * #posesegm_interpolate takes: the difference of the two angles, less or plus
 * a full turn where it exceeds a half turn.  A body at rest has its point u
 * at u.  Each position is enclosed on the intervals of exact values above,
 * the sine and the cosine of the angle being those of radians.
 *****************************************************************************/

/* The number of cells #rigid_convex_apart reads before it answers 2 */
#define RIGID_CELL_BUDGET 4096

/** @brief The motion of a body in a segment, enclosed */
typedef struct
{
  bool still;              /**< True for a body at rest */
  WideInterval cx, cy;     /**< Position at the start, C0 */
  WideInterval dx, dy;     /**< Displacement, C1 - C0 */
  WideInterval th0;        /**< Angle at the start */
  WideInterval om;         /**< Turn */
} RigidMotion;

/** @brief A vertex of a body placed at a time or over an interval of time,
 * with its first and second derivatives in time */
typedef struct
{
  WideInterval x, y;
  WideInterval dx, dy;
  WideInterval ddx, ddy;
} RigidPlaced;

/* The interval of the opposites of the values of an interval */
static WideInterval
wide_interval_neg(DyadicWideArena *ar, WideInterval a)
{
  WideInterval r = { dyadic_wide_neg(ar, a.hi), dyadic_wide_neg(ar, a.lo) };
  return r;
}

/* The values #atan2_linear_form_sign reads at each precision */
typedef struct
{
  int n;
  const DyadicWide *const *s, *const *c, *const *coef;
  const DyadicWide *coefpi, *coef0;
} Atan2FormArgs;

/* The sign of #atan2_linear_form_sign at the scale 2^-K: each angle and pi
 * enclosed (#fix_atan2_enclose_root, #fix_pi) and the form summed in exact
 * intervals (#wide_interval_mul, #wide_interval_add, #wide_interval_sign) */
static int
atan2_linear_form_sign_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  const Atan2FormArgs *x = arg;
  size_t sz = L * sizeof(uint32_t);
  uint32_t *fl = palloc(sz), *fh = palloc(sz);
  WideInterval sum = wide_interval_point((DyadicWide *) x->coef0);
  for (int i = 0; i <= x->n; i++)
  {
    const DyadicWide *coef = (i < x->n) ? x->coef[i] : x->coefpi;
    if (coef->sign == 0)
      continue;
    bool neg = false;
    if (i < x->n)
    {
      /* atan2(-y, x) = -atan2(y, x) */
      neg = x->s[i]->sign < 0;
      fix_atan2_enclose_root(neg ? dyadic_wide_neg(ar, x->s[i]) : x->s[i],
        true, x->c[i], fl, fh, L, K);
    }
    else
      fix_pi(fl, fh, L, K);
    WideInterval v = { wide_interval_of_fixed(ar, fl, L, K, 1),
      wide_interval_of_fixed(ar, fh, L, K, 1) };
    if (neg)
      v = wide_interval_neg(ar, v);
    sum = wide_interval_add(ar, sum, wide_interval_mul(ar,
      wide_interval_point((DyadicWide *) coef), v));
  }
  pfree(fl); pfree(fh);
  return wide_interval_sign(sum);
}

/**
 * @brief Return the sign of the linear form
 * `sum coef[i] atan2(s[i], c[i]) + coefpi pi + coef0` of angles of exact
 * values, -1 or 1, and 2 where enclosures up to @p kmax bits cannot
 * separate it from 0
 * @details Each angle, in (-pi, pi], and pi are enclosed at the scale 2^-K
 * (#fix_atan2_enclose_root, #fix_pi) and the form is bounded exactly by the
 * ends of the enclosures its coefficients need; K is raised from
 * #ANGLE_FIRST_BITS until the bounds have one sign or K passes @p kmax. A
 * zero is never stated: the caller decides it on its own algebra
 * @param[in] n Number of angles
 * @param[in] s,c The angles, `s[i]` and `c[i]` not both 0
 * @param[in] coef Their coefficients
 * @param[in] coefpi,coef0 The coefficient of pi and the constant term
 * @param[in] kmax The largest precision, in bits, at most #ANGLE_LAST_BITS
 */
int
atan2_linear_form_sign(int n, const DyadicWide *const *s,
  const DyadicWide *const *c, const DyadicWide *const *coef,
  const DyadicWide *coefpi, const DyadicWide *coef0, int kmax)
{
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  Atan2FormArgs x = {n, s, c, coef, coefpi, coef0};
  int result = wide_sign_raised(ar, atan2_linear_form_sign_at, &x, kmax, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/* The interval of pi at the scale 2^-S read at the scale 2^-K: pi itself
 * where S = K, pi / 2 where S = K - 1, 2 pi where S = K + 1 */
static WideInterval
wide_interval_pi(DyadicWideArena *ar, int L, int S, int K)
{
  uint32_t *lo = palloc(L * sizeof(uint32_t));
  uint32_t *hi = palloc(L * sizeof(uint32_t));
  fix_pi(lo, hi, L, S);
  WideInterval r = { wide_interval_of_fixed(ar, lo, L, K, 1),
    wide_interval_of_fixed(ar, hi, L, K, 1) };
  pfree(lo); pfree(hi);
  return r;
}

/**
 * @brief Enclose the sine and the cosine of the angle @p x in radians, an
 * interval of width at most pi / 4, at the scale 2^-K
 * @details The angle is reduced by the multiple k pi / 2 of a right angle
 * that brings its middle into [pi / 4, 3 pi / 4], pi enclosed (#fix_pi), so
 * that the reduced angle lies in [0, pi], where #wide_interval_sincos
 * encloses its sine and cosine; the quadrant k mod 4 turns them back
 * @return False where the width or the reduction does not allow it
 */
static bool
wide_interval_sincos_rad(DyadicWideArena *ar, WideInterval x, int L, int K,
  WideInterval *s, WideInterval *c)
{
  double xlo = dyadic_wide_approx(x.lo), xhi = dyadic_wide_approx(x.hi);
  if (! isfinite(xlo) || ! isfinite(xhi) || xhi - xlo > M_PI_4 ||
      fabs(xlo) > 1.0e6 || fabs(xhi) > 1.0e6)
    return false;
  int64 k = llround(0.5 * (xlo + xhi) / M_PI_2) - 1;
  /* pi / 2 at the scale 2^-K is pi at the scale 2^-(K - 1) */
  WideInterval half = wide_interval_pi(ar, L, K - 1, K);
  WideInterval y = wide_interval_sub(ar, x, wide_interval_mul(ar,
    wide_interval_of_int64(ar, k), half));
  if (wide_sign(y.lo) < 0)
    return false;
  WideInterval sy, cy;
  if (! wide_interval_sincos(ar, y, L, K, &sy, &cy))
    return false;
  int64 quadrant = ((k % 4) + 4) % 4;
  switch (quadrant)
  {
    case 0: *s = sy; *c = cy; break;
    case 1: *s = cy; *c = wide_interval_neg(ar, sy); break;
    case 2: *s = wide_interval_neg(ar, sy); *c = wide_interval_neg(ar, cy);
      break;
    default: *s = wide_interval_neg(ar, cy); *c = sy; break;
  }
  return true;
}

/**
 * @brief Return the whole turns the shortest step from the angle @p a0 to the
 * angle @p a1 adds to their difference, decided exactly
 * @details With the whole turn `T = 2 M_PI` and `D = a1 - a0` exactly, the
 * step is `D` where `-M_PI < D <= M_PI`, `D - T` where `D > M_PI` and `D + T`
 * where `D <= -M_PI`, a half turn being taken counter-clockwise. The double
 * nearest D is above or below M_PI only where D is, rounding being monotone,
 * so D is read exactly (#dyadic_wide_add_double) only where that double is
 * +-M_PI
 * @param[in] a0,a1 Angles of the start and of the end of the step
 * @return -1, 0 or 1, the step being `a1 - a0 + turns T`
 */
int
angle_step_turns(double a0, double a1)
{
  double dd = a1 - a0;
  if (dd > M_PI)
    return -1;
  if (dd < -M_PI)
    return 1;
  if (dd != M_PI && dd != -M_PI)
    return 0;
  int result = 0;
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  const DyadicWide *d = dyadic_wide_add_double(ar,
    dyadic_wide_of_double(ar, a1), a0, -1);
  if (dyadic_wide_add_double(ar, d, M_PI, -1)->sign > 0)
    result = -1;
  else if (dyadic_wide_add_double(ar, d, M_PI, 1)->sign <= 0)
    result = 1;
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Set the motion of a body from its poses @p pose0 and @p pose1,
 * x, y and the angle in radians, or at rest where they are NULL
 * @details The turn is the one of #posesegm_interpolate, decided on the
 * exact difference of the angles (#angle_step_turns), and read exactly: the
 * difference of the two angles, less or plus 2 pi enclosed
 */
static void
rigid_motion_set(DyadicWideArena *ar, const double *pose0,
  const double *pose1, int L, int K, RigidMotion *m)
{
  WideInterval zero = wide_interval_of_int64(ar, 0);
  m->still = (pose0 == NULL);
  m->cx = m->cy = m->dx = m->dy = m->th0 = m->om = zero;
  if (m->still)
    return;
  DyadicWide *xy0[2], *dxy[2];
  wide_vec_of_double(ar, pose0, xy0, 2);
  m->cx = wide_interval_point(xy0[0]);
  m->cy = wide_interval_point(xy0[1]);
  wide_diff_from(ar, pose1, xy0, dxy, 2);
  m->dx = wide_interval_point(dxy[0]);
  m->dy = wide_interval_point(dxy[1]);
  DyadicWide *t0 = dyadic_wide_of_double(ar, pose0[2]);
  m->th0 = wide_interval_point(t0);
  double delta = pose1[2] - pose0[2];
  if (delta == 0.0)
    return;
  m->om = wide_interval_point(dyadic_wide_sub(ar,
    dyadic_wide_of_double(ar, pose1[2]), t0));
  int turn = angle_step_turns(pose0[2], pose1[2]);
  if (turn != 0)
  {
    /* 2 pi at the scale 2^-K is pi at the scale 2^-(K + 1) */
    WideInterval twopi = wide_interval_pi(ar, L, K + 1, K);
    m->om = (turn > 0) ? wide_interval_add(ar, m->om, twopi) :
      wide_interval_sub(ar, m->om, twopi);
  }
  return;
}

/**
 * @brief Place the @p n vertices @p xy of a body moving with @p m at the
 * times @p t, an interval, with their first and, where @p second, their
 * second derivatives in time
 * @return False where the angle is not enclosed (#wide_interval_sincos_rad)
 */
static bool
rigid_place(DyadicWideArena *ar, const RigidMotion *m, const double *xy,
  int n, WideInterval t, bool second, int L, int K, RigidPlaced *p)
{
  WideInterval s, c;
  if (m->still)
  {
    s = wide_interval_of_int64(ar, 0);
    c = wide_interval_of_int64(ar, 1);
  }
  else if (! wide_interval_sincos_rad(ar, wide_interval_add(ar, m->th0,
      wide_interval_mul(ar, m->om, t)), L, K, &s, &c))
    return false;
  WideInterval cx = wide_interval_add(ar, m->cx, wide_interval_mul(ar, m->dx,
    t));
  WideInterval cy = wide_interval_add(ar, m->cy, wide_interval_mul(ar, m->dy,
    t));
  WideInterval om2 = wide_interval_mul(ar, m->om, m->om);
  for (int i = 0; i < n; i++)
  {
    WideInterval ux = wide_interval_of_double(ar, xy[2 * i]);
    WideInterval uy = wide_interval_of_double(ar, xy[2 * i + 1]);
    /* R(th) u */
    WideInterval rx = wide_interval_sub(ar, wide_interval_mul(ar, c, ux),
      wide_interval_mul(ar, s, uy));
    WideInterval ry = wide_interval_add(ar, wide_interval_mul(ar, s, ux),
      wide_interval_mul(ar, c, uy));
    p[i].x = wide_interval_add(ar, cx, rx);
    p[i].y = wide_interval_add(ar, cy, ry);
    /* C1 - C0 + om R(th + pi / 2) u */
    p[i].dx = wide_interval_sub(ar, m->dx, wide_interval_mul(ar, m->om, ry));
    p[i].dy = wide_interval_add(ar, m->dy, wide_interval_mul(ar, m->om, rx));
    if (second)
    {
      /* - om^2 R(th) u */
      p[i].ddx = wide_interval_neg(ar, wide_interval_mul(ar, om2, rx));
      p[i].ddy = wide_interval_neg(ar, wide_interval_mul(ar, om2, ry));
    }
  }
  return true;
}

/* The greatest magnitude of the values of an interval */
static DyadicWide *
wide_interval_absmax(DyadicWideArena *ar, WideInterval a)
{
  DyadicWide *lo = (wide_sign(a.lo) < 0) ? dyadic_wide_neg(ar, a.lo) : a.lo;
  DyadicWide *hi = (wide_sign(a.hi) < 0) ? dyadic_wide_neg(ar, a.hi) : a.hi;
  return (dyadic_wide_cmp(lo, hi) > 0) ? lo : hi;
}

/**
 * @brief Return true where @p sign c(t), c(t) = (b - a) x (v - a) the side of
 * the vertex @p v of the edge from @p a to @p b, is positive at every time of
 * the cell of half width @p h
 * @details It reads the value and the first derivative of c at the middle of
 * the cell (@p am, @p bm, @p vm) and its second derivative over the cell
 * (@p ac, @p bc, @p vc), with the bound by which the root finder of the
 * temporal rigid geometries excludes a root from a cell (#distfun_roots):
 * c(t) >= c(m) - |c'(m)| h - max |c''| h^2 / 2.  With @p h NULL it reads the
 * value at the middle alone.
 */
static bool
rigid_side_holds(DyadicWideArena *ar, const RigidPlaced *am,
  const RigidPlaced *bm, const RigidPlaced *vm, const RigidPlaced *ac,
  const RigidPlaced *bc, const RigidPlaced *vc, const DyadicWide *h,
  int sign)
{
  WideInterval ex = wide_interval_sub(ar, bm->x, am->x);
  WideInterval ey = wide_interval_sub(ar, bm->y, am->y);
  WideInterval wx = wide_interval_sub(ar, vm->x, am->x);
  WideInterval wy = wide_interval_sub(ar, vm->y, am->y);
  WideInterval c = wide_interval_cross(ar, ex, ey, wx, wy);
  const DyadicWide *low = (sign > 0) ? c.lo : dyadic_wide_neg(ar, c.hi);
  if (h == NULL || wide_sign(low) <= 0)
    return wide_sign(low) > 0;
  /* c' = e' x w + e x w' at the middle */
  WideInterval c1 = wide_interval_add(ar,
    wide_interval_cross(ar, wide_interval_sub(ar, bm->dx, am->dx),
      wide_interval_sub(ar, bm->dy, am->dy), wx, wy),
    wide_interval_cross(ar, ex, ey, wide_interval_sub(ar, vm->dx, am->dx),
      wide_interval_sub(ar, vm->dy, am->dy)));
  /* c'' = e'' x w + 2 e' x w' + e x w'' over the cell */
  WideInterval Ex = wide_interval_sub(ar, bc->x, ac->x);
  WideInterval Ey = wide_interval_sub(ar, bc->y, ac->y);
  WideInterval Wx = wide_interval_sub(ar, vc->x, ac->x);
  WideInterval Wy = wide_interval_sub(ar, vc->y, ac->y);
  WideInterval mid = wide_interval_cross(ar,
    wide_interval_sub(ar, bc->dx, ac->dx),
    wide_interval_sub(ar, bc->dy, ac->dy),
    wide_interval_sub(ar, vc->dx, ac->dx),
    wide_interval_sub(ar, vc->dy, ac->dy));
  WideInterval c2 = wide_interval_add(ar, wide_interval_add(ar,
    wide_interval_cross(ar, wide_interval_sub(ar, bc->ddx, ac->ddx),
      wide_interval_sub(ar, bc->ddy, ac->ddy), Wx, Wy),
    wide_interval_add(ar, mid, mid)),
    wide_interval_cross(ar, Ex, Ey, wide_interval_sub(ar, vc->ddx, ac->ddx),
      wide_interval_sub(ar, vc->ddy, ac->ddy)));
  const DyadicWide *r1 = dyadic_wide_mul(ar, wide_interval_absmax(ar, c1), h);
  DyadicWide *r2 = dyadic_wide_mul(ar, wide_interval_absmax(ar, c2),
    dyadic_wide_mul(ar, h, h));
  dyadic_wide_ldexp(r2, -1);
  return wide_sign(dyadic_wide_sub(ar, dyadic_wide_sub(ar, low, r1),
    r2)) > 0;
}

/**
 * @brief Return the orientation of the polygon of @p n >= 3 vertices @p xy,
 * the sign of twice its signed area, exactly
 */
static int
rigid_orientation(DyadicWideArena *ar, const double *xy, int n)
{
  const DyadicWide *area = dyadic_wide_of_int64(ar, 0);
  for (int i = 0; i < n; i++)
  {
    int j = (i + 1) % n;
    area = dyadic_wide_add(ar, area, dyadic_wide_sub(ar,
      dyadic_wide_mul(ar, dyadic_wide_of_double(ar, xy[2 * i]),
        dyadic_wide_of_double(ar, xy[2 * j + 1])),
      dyadic_wide_mul(ar, dyadic_wide_of_double(ar, xy[2 * j]),
        dyadic_wide_of_double(ar, xy[2 * i + 1]))));
  }
  return wide_sign(area);
}

/**
 * @brief Return 1 where the cell [@p t0, @p t1] proves two convex bodies apart
 * over it, 0 where it proves them meeting at the time @p tmid inside it, 2
 * where it proves neither, and 3 where it is too wide to be read whole, at
 * the scale 2^-K, see #rigid_convex_apart
 */
static int
rigid_cell(DyadicWideArena *ar, const double *const *xy, const int *n,
  const RigidMotion *m, const int *outer, double t0, double tmid, double t1,
  int L, int K)
{
  DyadicWide *a = dyadic_wide_of_double(ar, t0);
  DyadicWide *b = dyadic_wide_of_double(ar, t1);
  /* The middle and the greater of its distances to the ends, exactly */
  DyadicWide *tm = dyadic_wide_of_double(ar, tmid);
  const DyadicWide *h = dyadic_wide_sub(ar, tm, a);
  const DyadicWide *h2 = dyadic_wide_sub(ar, b, tm);
  if (dyadic_wide_cmp(h2, h) > 0)
    h = h2;
  WideInterval cellt = { a, b };
  RigidPlaced *pm[2], *pc[2];
  for (int k = 0; k < 2; k++)
  {
    pm[k] = palloc(sizeof(RigidPlaced) * n[k]);
    pc[k] = palloc(sizeof(RigidPlaced) * n[k]);
  }
  bool ok = true, whole = true;
  for (int k = 0; k < 2 && ok; k++)
  {
    ok = rigid_place(ar, &m[k], xy[k], n[k], wide_interval_point(tm), false,
      L, K, pm[k]);
    /* A cell over which an angle turns too far is not read whole */
    if (ok && whole)
      whole = rigid_place(ar, &m[k], xy[k], n[k], cellt, true, L, K, pc[k]);
  }
  int result = 2;
  /* Apart: an edge of one body with every vertex of the other strictly on
   * its outer side over the cell */
  for (int k = 0; k < 2 && ok && whole && result == 2; k++)
  {
    int o = 1 - k;
    if (n[k] < 2 || outer[k] == 0)
      continue;
    for (int i = 0; i < n[k] && result == 2; i++)
    {
      int j = (i + 1) % n[k];
      bool all = true;
      for (int v = 0; v < n[o] && all; v++)
        all = rigid_side_holds(ar, &pm[k][i], &pm[k][j], &pm[o][v],
          &pc[k][i], &pc[k][j], &pc[o][v], h, outer[k]);
      if (all)
        result = 1;
    }
  }
  /* Meeting at the middle: a vertex of one body strictly inside the other */
  for (int k = 0; k < 2 && ok && result == 2; k++)
  {
    int o = 1 - k;
    if (n[k] < 3 || outer[k] == 0)
      continue;
    for (int v = 0; v < n[o] && result == 2; v++)
    {
      bool inside = true;
      for (int i = 0; i < n[k] && inside; i++)
        inside = rigid_side_holds(ar, &pm[k][i], &pm[k][(i + 1) % n[k]],
          &pm[o][v], NULL, NULL, NULL, NULL, - outer[k]);
      if (inside)
        result = 0;
    }
  }
  /* Or an edge of each body with the ends of the other strictly on its two
   * sides */
  for (int i = 0; i < n[0] && ok && n[0] >= 2 && n[1] >= 2 && result == 2;
      i++)
    for (int j = 0; j < n[1] && result == 2; j++)
    {
      const RigidPlaced *p = &pm[0][i], *q = &pm[0][(i + 1) % n[0]];
      const RigidPlaced *r = &pm[1][j], *s = &pm[1][(j + 1) % n[1]];
      for (int sg = -1; sg <= 1 && result == 2; sg += 2)
        for (int sh = -1; sh <= 1 && result == 2; sh += 2)
          if (rigid_side_holds(ar, p, q, r, NULL, NULL, NULL, NULL, sg) &&
              rigid_side_holds(ar, p, q, s, NULL, NULL, NULL, NULL, - sg) &&
              rigid_side_holds(ar, r, s, p, NULL, NULL, NULL, NULL, sh) &&
              rigid_side_holds(ar, r, s, q, NULL, NULL, NULL, NULL, - sh))
            result = 0;
    }
  for (int k = 0; k < 2; k++)
  {
    pfree(pm[k]); pfree(pc[k]);
  }
  if (! ok)
    return 2;
  return (result == 2 && ! whole) ? 3 : result;
}

/**
 * @brief Return the time at which #rigid_convex_apart halves the cell
 * [@p a, @p b] of fractions of a segment, @p a below @p b
 * @details A cell at least 2^-53 long is halved at its middle, where the
 * Taylor bound of #rigid_cell is the tightest.  A shorter one is halved at
 * the middle of its doubles, as #monotone_halve halves a bracket of the bit
 * patterns of the doubles, which order as the doubles do from 0 up.  Halving
 * the length of a cell next to 0, where the doubles go down to 2^-1074,
 * takes over a thousand halvings to reach a cell with no double inside,
 * where a cell elsewhere takes about 53; halving its doubles takes 64 at
 * most.  Two bodies that touch at the start of a segment, which no cell next
 * to it proves apart or meeting, spent those thousand cells at each
 * precision.  Above 2^-53 the two middles are the same within a range of
 * doubles of one spacing, and below it a cell is shorter than the spacing of
 * the doubles next to 1.
 */
static inline double
rigid_cell_mid(double a, double b)
{
  if (b - a >= 0x1p-53)
    return a + 0.5 * (b - a);
  uint64 abits, bbits;
  memcpy(&abits, &a, sizeof(abits));
  memcpy(&bbits, &b, sizeof(bbits));
  uint64 mbits = abits + (bbits - abits) / 2;
  double mid;
  memcpy(&mid, &mbits, sizeof(mid));
  return mid;
}

/* The bodies and the period #rigid_convex_apart reads at each precision */
typedef struct
{
  const double *xy[2];
  int n[2];
  const double *pose0[2], *pose1[2];
  int outer[2];
  double t0, t1;
  double *meet;      /**< The time the bodies meet at, where they do */
} RigidApartArgs;

/* The answer of #rigid_convex_apart at the scale 2^-K, 2 where the cells of
 * its budget do not decide it */
static int
rigid_convex_apart_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  const RigidApartArgs *x = arg;
  RigidMotion m[2];
  for (int k = 0; k < 2; k++)
    rigid_motion_set(ar, x->pose0[k], x->pose1[k], L, K, &m[k]);
  /* The cells on a stack, the earliest on top */
  int size = 64, count = 1, cells = 0;
  double *stack = palloc(sizeof(double) * 2 * size);
  stack[0] = x->t0;
  stack[1] = x->t1;
  int result = 1;
  while (count > 0 && result == 1)
  {
    count--;
    double a = stack[2 * count], b = stack[2 * count + 1];
    double mid = rigid_cell_mid(a, b);
    DyadicWideMark cmark = dyadic_wide_arena_mark(ar);
    int r = rigid_cell(ar, x->xy, x->n, m, x->outer, a, mid, b, L, K);
    dyadic_wide_arena_release(ar, cmark);
    if (r == 1)
      continue;
    if (r == 0)
    {
      *x->meet = mid;
      result = 0;
      break;
    }
    if (++cells > RIGID_CELL_BUDGET || mid <= a || mid >= b)
    {
      result = 2;
      break;
    }
    if (count + 2 > size)
    {
      size *= 2;
      stack = repalloc(stack, sizeof(double) * 2 * size);
    }
    stack[2 * count] = mid; stack[2 * count + 1] = b; count++;
    stack[2 * count] = a; stack[2 * count + 1] = mid; count++;
  }
  pfree(stack);
  return result;
}

/**
 * @brief Return 1 where two convex bodies in rigid motion are apart at every
 * time of [@p t0, @p t1], 0 where they meet at a time of it, 2 where the
 * precision decides neither
 * @details Each body is a point, a segment or a convex polygon of vertices
 * @p axy, @p bxy, x, y pairs in its own frame, the first not repeated, which
 * moves from the pose @p apose0 to @p apose1, @p bpose0 to @p bpose1, x, y
 * and the angle in radians, as #posesegm_interpolate places it, or is at rest
 * where its poses are NULL; the times are fractions of the segment.  Two
 * convex bodies are apart where an edge of one has every vertex of the other
 * strictly on its outer side, which a cell of time proves by the Taylor
 * bound of the side at its middle (#rigid_side_holds), and meet where a
 * vertex of one is strictly inside the other, or an edge of each has the
 * ends of the other strictly on its two sides.  A cell that proves neither
 * is halved (#rigid_cell_mid), within a budget of cells, and the precision is
 * raised where the budget is spent, as #geog_motion_dwithin_at_wide raises
 * it.  The outer
 * side of the edges of a polygon is decided by its orientation, exactly; a
 * segment is read as its two edges, one each way, each with its right side
 * as the outer one.
 * @param[out] tmeet A time at which the bodies meet, where they do
 */
int
rigid_convex_apart(const double *axy, int na, const double *apose0,
  const double *apose1, const double *bxy, int nb, const double *bpose0,
  const double *bpose1, double t0, double t1, double *tmeet)
{
  assert(axy); assert(bxy); assert(na >= 1); assert(nb >= 1);
  assert(0.0 <= t0 && t0 <= t1 && t1 <= 1.0);
  const double *xy[2] = { axy, bxy };
  const int n[2] = { na, nb };
  const double *pose0[2] = { apose0, bpose0 };
  const double *pose1[2] = { apose1, bpose1 };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  /* The outer side of the edges: the right of a counterclockwise polygon,
   * the right of each edge of a segment, none for a point or a polygon that
   * bounds no area */
  int outer[2];
  for (int k = 0; k < 2; k++)
    outer[k] = (n[k] == 2) ? -1 :
      ((n[k] >= 3) ? - rigid_orientation(ar, xy[k], n[k]) : 0);
  double meet = t0;
  RigidApartArgs x = { { xy[0], xy[1] }, { n[0], n[1] },
    { pose0[0], pose0[1] }, { pose1[0], pose1[1] }, { outer[0], outer[1] },
    t0, t1, &meet };
  int result = wide_sign_raised(ar, rigid_convex_apart_at, &x,
    4 * ANGLE_FIRST_BITS, 4);
  if (result == 0)
    *tmeet = meet;
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Set bounds @p lon / @p lod and @p hin / @p hid of the square of the
 * distance between the vertex @p v and the edge from @p a to @p b, whose
 * square of length is @p len2, exactly
 * @details The distance to the line of the edge, |e x w| / |e|, is no more
 * than the distance to the edge, and the distances to its ends are no less.
 * Where the projection of the vertex lies strictly before or after the edge,
 * the distance is the one to the nearer end; where it lies on the edge, the
 * one to the line.
 */
static void
rigid_edge_dist2(DyadicWideArena *ar, const RigidPlaced *a,
  const RigidPlaced *b, const RigidPlaced *v, const DyadicWide *len2,
  const DyadicWide **lon, const DyadicWide **lod, const DyadicWide **hin,
  const DyadicWide **hid)
{
  WideInterval ex = wide_interval_sub(ar, b->x, a->x);
  WideInterval ey = wide_interval_sub(ar, b->y, a->y);
  WideInterval wx = wide_interval_sub(ar, v->x, a->x);
  WideInterval wy = wide_interval_sub(ar, v->y, a->y);
  WideInterval zx = wide_interval_sub(ar, v->x, b->x);
  WideInterval zy = wide_interval_sub(ar, v->y, b->y);
  WideInterval cr = wide_interval_cross(ar, ex, ey, wx, wy);
  WideInterval perp = wide_interval_mul(ar, cr, cr);
  WideInterval s = wide_interval_dot2(ar, ex, ey, wx, wy);
  WideInterval wa = wide_interval_dot2(ar, wx, wy, wx, wy);
  WideInterval wb = wide_interval_dot2(ar, zx, zy, zx, zy);
  const DyadicWide *one = dyadic_wide_of_int64(ar, 1);
  bool before = wide_sign(s.hi) < 0;
  bool after = dyadic_wide_cmp(s.lo, len2) > 0;
  bool within = wide_sign(s.lo) >= 0 && dyadic_wide_cmp(s.hi, len2) <= 0;
  if (before)
  {
    *lon = wa.lo;
    *lod = one;
  }
  else if (after)
  {
    *lon = wb.lo;
    *lod = one;
  }
  else
  {
    *lon = perp.lo;
    *lod = len2;
  }
  *hin = within ? perp.hi :
    ((dyadic_wide_cmp(wa.hi, wb.hi) < 0) ? wa.hi : wb.hi);
  *hid = within ? len2 : one;
  return;
}

/* -1, 0 or 1 as n1 / d1 is below, equal to or above n2 / d2, d1, d2 > 0 */
static int
rigid_ratio_cmp(DyadicWideArena *ar, const DyadicWide *n1,
  const DyadicWide *d1, const DyadicWide *n2, const DyadicWide *d2)
{
  return dyadic_wide_cmp(dyadic_wide_mul(ar, n1, d2),
    dyadic_wide_mul(ar, n2, d1));
}

/**
 * @brief Return the double nearest the distance at the time @p t between two
 * convex bodies in rigid motion that do not meet then, or -1 where the
 * precision does not decide it
 * @details The bodies are those of #rigid_convex_apart.  The distance of two
 * convex bodies apart is the least of the distances between a vertex of one
 * and an edge of the other, or the distance of their vertices where both are
 * points, each bounded by exact quotients (#rigid_edge_dist2), the least of
 * which bound the least; the length of an edge is that of its vertices in
 * the frame of its body, exactly.  The double nearest the square root of the
 * lower bound is the answer where it is also the one of the upper bound, the
 * rounding being monotone, and the precision is raised until it is.
 */
double
rigid_convex_distance(const double *axy, int na, const double *apose0,
  const double *apose1, const double *bxy, int nb, const double *bpose0,
  const double *bpose1, double t)
{
  assert(axy); assert(bxy); assert(na >= 1); assert(nb >= 1);
  const double *xy[2] = { axy, bxy };
  const int n[2] = { na, nb };
  const double *pose0[2] = { apose0, bpose0 };
  const double *pose1[2] = { apose1, bpose1 };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  double result = -1.0;
  for (int K = ANGLE_FIRST_BITS; K <= ANGLE_LAST_BITS && result < 0.0;
      K *= 2)
  {
    DyadicWideMark mark = dyadic_wide_arena_mark(ar);
    int L = (2 * K + 192) / 32;
    WideInterval tt = wide_interval_of_double(ar, t);
    RigidPlaced *p[2];
    bool ok = true;
    for (int k = 0; k < 2; k++)
    {
      RigidMotion m;
      rigid_motion_set(ar, pose0[k], pose1[k], L, K, &m);
      p[k] = palloc(sizeof(RigidPlaced) * n[k]);
      if (ok)
        ok = rigid_place(ar, &m, xy[k], n[k], tt, false, L, K, p[k]);
    }
    const DyadicWide *lon = NULL, *lod = NULL, *hin = NULL, *hid = NULL;
    for (int k = 0; k < 2 && ok; k++)
    {
      int o = 1 - k;
      for (int i = 0; i < n[k] && n[k] >= 2; i++)
      {
        int j = (i + 1) % n[k];
        DyadicWide *e[2];
        wide_diff(ar, &xy[k][2 * j], &xy[k][2 * i], e, 2);
        const DyadicWide *len2 = wide_dot(ar, e, e, 2);
        if (! len2->sign)
          continue;
        for (int v = 0; v < n[o]; v++)
        {
          const DyadicWide *a, *b, *c, *d;
          rigid_edge_dist2(ar, &p[k][i], &p[k][j], &p[o][v], len2, &a, &b,
            &c, &d);
          if (! lon || rigid_ratio_cmp(ar, a, b, lon, lod) < 0)
          {
            lon = a;
            lod = b;
          }
          if (! hin || rigid_ratio_cmp(ar, c, d, hin, hid) < 0)
          {
            hin = c;
            hid = d;
          }
        }
      }
    }
    if (ok && n[0] == 1 && n[1] == 1)
    {
      WideInterval dx = wide_interval_sub(ar, p[1][0].x, p[0][0].x);
      WideInterval dy = wide_interval_sub(ar, p[1][0].y, p[0][0].y);
      WideInterval d2 = wide_interval_dot2(ar, dx, dy, dx, dy);
      lon = d2.lo;
      hin = d2.hi;
      lod = hid = dyadic_wide_of_int64(ar, 1);
    }
    if (ok && lon && hin)
    {
      double lo = dyadic_wide_nearest_root(ar, lon, lod);
      double hi = dyadic_wide_nearest_root(ar, hin, hid);
      if (lo == hi)
        result = lo;
    }
    pfree(p[0]); pfree(p[1]);
    dyadic_wide_arena_release(ar, mark);
  }
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Set the range of the heights z, the sines of the latitudes, of the
 * points of a minor great circle arc of angle @p t whose ends have their
 * heights in [@p zlo, @p zhi], false where @p t is 2 or more
 * @details A point X of the arc from A to B is X = a A + b B for a, b >= 0,
 * a + b = cos((1 - 2s) t / 2) / cos(t / 2) for some s in [0, 1], between 1
 * and 1 / cos(t / 2), so that its height lies between those of the ends,
 * each taken times 1 or 1 / cos(t / 2), the farther from 0. With
 * cos(t / 2) >= 1 - t^2 / 8, the factor is enlarged by a margin far above
 * the rounding of the doubles
 */
bool
geog_arc_z_range(double zlo, double zhi, double t, double *lo, double *hi)
{
  if (! (t < 2.0))
    return false;
  double k = (1.0 + 0x1p-40) / (1.0 - t * t / 8.0);
  *lo = (zlo >= 0.0) ? zlo : zlo * k;
  *hi = (zhi >= 0.0) ? zhi * k : zhi;
  return true;
}

/*****************************************************************************
 * Within distance on the spheroid, precise tier
 *
 * The precise tier of #geog_motion_dwithin_crossings_exact, the twin of its
 * bounded doubles on the intervals of exact values above, as
 * #geog_motion_dwithin_at_wide is that of the sphere: the canonical inverse
 * problem of Karney's "Algorithms for geodesics" at the precision 2^-K,
 * raised until the distance lies clear of the distance asked.
 *****************************************************************************/

/** Greatest order of the series of the precise tier, its coefficients
 * binomial(1/2, j) = (-1)^(j-1) 2 Catalan(j-1) / 4^j held in 64 bits */
#define SPHEROID_WIDE_MAXSERIES 33

/**
 * @brief Return the numerator of the coefficient binomial(1/2, @p j) of
 * sqrt(1 + x) over 4^j, exact: (-1)^(j-1) 2 Catalan(j-1), 1 at j = 0
 * @details Catalan(j) = Catalan(j-1) 2 (2j - 1) / (j + 1); held in 64 bits
 * up to j = #SPHEROID_WIDE_MAXSERIES
 */
int64
spheroid_sqrt_coef(int j)
{
  assert(0 <= j && j <= SPHEROID_WIDE_MAXSERIES);
  if (j == 0)
    return 1;
  int64 cat = 1;
  for (int i = 1; i < j; i++)
    cat = cat * 2 * (2 * i - 1) / (i + 1);
  return (j % 2) ? 2 * cat : - 2 * cat;
}

/**
 * @brief Set the bounds @p t1 and @p t3 of the tails past the order @p J of
 * the two series of the geodesic integrals in k^2, for k^2 at most @p x
 * below 1/4 and sigma2 - sigma1 at most @p w in magnitude: each term past
 * the order is at most x (resp. 2x) times the one before, the terms of the
 * first at most w x^j / 2 and those of the third 1.2 w (2x)^j, each bound
 * doubled to cover the rounding of pow
 */
void
spheroid_series_tails(double x, double w, int J, double *t1, double *t3)
{
  assert(x < 0.25);
  *t1 = 2.0 * w * pow(x, J + 1) / (2.0 * (1.0 - x));
  *t3 = 2.0 * w * 1.2 * pow(2.0 * x, J + 1) / (1.0 - 2.0 * x);
  return;
}

/**
 * @brief Return the azimuth at the first end of the great circle joining
 * two positions of the sphere of the reduced latitudes, given by their sines
 * and cosines, @p lam apart in longitude (#sphere_direction): the start of
 * the search of the azimuth of the canonical inverse problem
 */
static double
spheroid_start_azimuth(double sb1, double cb1, double sb2, double cb2,
  double lam)
{
  GEOGRAPHIC_POINT g1 = { 0.0, atan2(sb1, cb1) };
  GEOGRAPHIC_POINT g2 = { lam, atan2(sb2, cb2) };
  return sphere_direction(&g1, &g2, 0.0);
}

/**
 * @brief Return the azimuth the search of the canonical inverse problem
 * starts from: @p start where it lies in [0, pi], as the bounded tier
 * hands it over, else the azimuth of #spheroid_start_azimuth, kept below pi
 */
double
spheroid_search_start(double start, double sb1, double cb1, double sb2,
  double cb2, double lam)
{
  double x0 = start;
  if (! (x0 >= 0.0 && x0 <= M_PI))
    x0 = spheroid_start_azimuth(sb1, cb1, sb2, cb2, lam);
  return fmin(fmax(x0, 0.0), M_PI - 1e-9);
}

/**
 * @brief Return the start of the search of the azimuth of the canonical
 * inverse problem on the precise tiers as its offset pi / 2 - alpha1, with in
 * @p step the distance to the second azimuth the secant reads
 * @details Next to the equator the longitude reached varies with alpha1 on the
 * scale of |beta1|, which a double next to pi / 2 does not resolve, and the
 * azimuth between two positions close to each other follows from differences
 * that doubles cancel: the offset is read there from the sphere of the reduced
 * latitudes, with a small relative error, from @p diff, the sine of
 * beta2 - beta1 the tier computes. The step is taken on the scale of the offset
 * and of beta1
 */
static double
spheroid_start_offset(double start, double sb1, double cb1, double sb2,
  double cb2, double lam, double diff, double *step)
{
  double off = M_PI_2 - spheroid_search_start(start, sb1, cb1, sb2, cb2, lam);
  double half = sin(0.5 * lam), across = cb2 * sin(lam),
    along = diff + 2.0 * sb1 * cb2 * half * half;
  if (hypot(off, sb1) < 1e-3 || hypot(along, across) < 1e-3)
    off = Max(atan2(along, across), - (M_PI_2 - 1e-9));
  *step = 1e-12 * fmin(1.0, hypot(off, sb1));
  return off;
}

/* The greatest number of steps of the search on the precise tiers */
#define SPHEROID_SEARCH_STEPS 32

/* pi / 2 less its double M_PI_2, rounded */
#define PI_2_LOW (0.5 * DDB_PI_LO)

/* True where the four ends of two geography point segments lie on the
 * equator exactly */
static inline bool
geog_ends_on_equator(const POINT2D *a0, const POINT2D *a1, const POINT2D *b0,
  const POINT2D *b1)
{
  return a0->y == 0.0 && a1->y == 0.0 && b0->y == 0.0 && b1->y == 0.0;
}


/**
 * @brief The quotient of two intervals, the divisor of one sign, at the scale
 * 2^-K, rounded outward; false where the divisor reaches 0 or a value does
 * not fit the limbs
 * @details The twin of #wide_interval_sqrt, the ends read as fixed-point
 * integers by #fix_of_wide and divided by #fix_div_shift. With d > 0 the
 * quotient increases with n, and decreases with d where n > 0 and increases
 * where n < 0, so its least is n.lo over d.hi where n.lo >= 0 and over d.lo
 * otherwise, and its greatest n.hi over d.lo where n.hi >= 0 and over d.hi
 * otherwise, each magnitude rounded in the direction that moves its bound
 * outward; a negative divisor is the opposite of a positive one
 */
static bool
wide_interval_div(DyadicWideArena *ar, WideInterval n, WideInterval d, int L,
  int K, WideInterval *r)
{
  if (wide_sign(d.hi) < 0)
  {
    n = wide_interval_neg(ar, n);
    d = wide_interval_neg(ar, d);
  }
  if (wide_sign(d.lo) <= 0)
    return false;
  uint32_t *a = palloc(L * sizeof(uint32_t));
  uint32_t *b = palloc(L * sizeof(uint32_t));
  uint32_t *q = palloc(L * sizeof(uint32_t));
  bool ok = true;
  DyadicWide *ends[2] = { NULL, NULL };
  for (int k = 0; k < 2 && ok; k++)
  {
    /* k = 0: the least, k = 1: the greatest */
    const DyadicWide *num = k ? n.hi : n.lo;
    int sn = wide_sign(num);
    bool up = (k == 1) == (sn >= 0);
    const DyadicWide *den = up ? d.lo : d.hi;
    int s1 = fix_of_wide(num, K, up, a, L);
    int s2 = fix_of_wide(den, K, ! up, b, L);
    if (s1 == 2 || s2 == 2 || fix_is_zero(b, L))
      ok = false;
    else
    {
      fix_div_shift(a, K, b, q, L, up);
      ends[k] = wide_interval_of_fixed(ar, q, L, K, sn < 0 ? -1 : 1);
    }
  }
  pfree(a); pfree(b); pfree(q);
  if (ok)
  {
    r->lo = ends[0];
    r->hi = ends[1];
  }
  return ok;
}

/**
 * @brief Round an interval outward to the scale 2^-K, its ends read as
 * #wide_interval_sqrt reads them, so that a product of products keeps the
 * limbs of the scale; false where it does not fit them
 */
static bool
wide_interval_round(DyadicWideArena *ar, WideInterval *a, int L, int K)
{
  uint32_t *v = palloc(L * sizeof(uint32_t));
  bool ok = true;
  for (int k = 0; k < 2 && ok; k++)
  {
    const DyadicWide *e = k ? a->hi : a->lo;
    /* The magnitude moves outward: up for the greatest of a positive or the
     * least of a negative */
    bool up = (k == 1) == (wide_sign(e) >= 0);
    int sign = fix_of_wide(e, K, up, v, L);
    if (sign == 2)
      ok = false;
    else
    {
      DyadicWide *r = wide_interval_of_fixed(ar, v, L, K, sign < 0 ? -1 : 1);
      if (k)
        a->hi = r;
      else
        a->lo = r;
    }
  }
  pfree(v);
  return ok;
}

/* The middle of an interval, exact */
static inline DyadicWide *
wide_interval_mid(DyadicWideArena *ar, WideInterval a)
{
  return dyadic_wide_mid(ar, a.lo, a.hi);
}

/**
 * @brief Enclose atan2(y, x) over the box of two intervals, y of any sign, at
 * the scale 2^-K: the angle of #wide_interval_atan2 for y >= 0, its opposite
 * for y <= 0, and 0 for y = 0 where x > 0, as at a position on the equator;
 * where y takes both signs, x > 0 and the angle, increasing with y, lies
 * between those of the two ends of y
 */
static bool
wide_interval_atan2_signed(DyadicWideArena *ar, WideInterval y,
  WideInterval x, int L, int K, WideInterval *r)
{
  if (wide_sign(y.lo) == 0 && wide_sign(y.hi) == 0 && wide_sign(x.lo) > 0)
  {
    *r = wide_interval_of_int64(ar, 0);
    return true;
  }
  if (wide_sign(y.lo) >= 0)
    return wide_interval_atan2(ar, y, x, L, K, r);
  if (wide_sign(y.hi) <= 0)
  {
    if (! wide_interval_atan2(ar, wide_interval_neg(ar, y), x, L, K, r))
      return false;
    *r = wide_interval_neg(ar, *r);
    return true;
  }
  if (wide_sign(x.lo) <= 0)
    return false;
  DyadicWide *zero = dyadic_wide_of_int64(ar, 0);
  WideInterval yl = { zero, dyadic_wide_neg(ar, y.lo) };
  WideInterval yh = { zero, y.hi };
  WideInterval al, ah;
  if (! wide_interval_atan2(ar, yl, x, L, K, &al) ||
      ! wide_interval_atan2(ar, yh, x, L, K, &ah))
    return false;
  r->lo = dyadic_wide_neg(ar, al.hi);
  r->hi = ah.hi;
  return true;
}

/* The ellipsoid and the series of the precise tier at one precision */
typedef struct
{
  DyadicWideArena *ar;
  int L, K, J;
  WideInterval a, b, f, omf, e2, ep2;
  WideInterval c1[SPHEROID_WIDE_MAXSERIES + 1];
  WideInterval c3[SPHEROID_WIDE_MAXSERIES + 1];
} SpheroidWide;

/**
 * @brief Set the ellipsoid and the series of the precise tier, as
 * #spheroid_set sets those of the bounded doubles
 */
static bool
spheroid_wide_set(SpheroidWide *w, DyadicWideArena *ar, double a, double b,
  int L, int K)
{
  w->ar = ar;
  w->L = L;
  w->K = K;
  /* Each term past the order J is at most 2 k^2 < 1/64 times the one before
   * (#spheroid_integrals) */
  w->J = Min(K / 6 + 4, SPHEROID_WIDE_MAXSERIES);
  w->a = wide_interval_of_double(ar, a);
  w->b = wide_interval_of_double(ar, b);
  WideInterval amb = wide_interval_sub(ar, w->a, w->b);
  WideInterval apb = wide_interval_add(ar, w->a, w->b);
  WideInterval one = wide_interval_of_int64(ar, 1);
  WideInterval r;
  if (! wide_interval_div(ar, amb, w->a, L, K, &w->f) ||
      ! wide_interval_div(ar, w->b, w->a, L, K, &w->omf) ||
      ! wide_interval_div(ar, wide_interval_mul(ar, amb, apb),
        wide_interval_mul(ar, w->a, w->a), L, K, &w->e2) ||
      ! wide_interval_div(ar, wide_interval_mul(ar, amb, apb),
        wide_interval_mul(ar, w->b, w->b), L, K, &w->ep2) ||
      ! wide_interval_div(ar, w->omf, wide_interval_add(ar, one, w->omf), L,
        K, &r))
    return false;
  w->c1[0] = one;
  for (int j = 1; j <= w->J; j++)
  {
    w->c1[j] = wide_interval_ldexp(ar,
      wide_interval_of_int64(ar, spheroid_sqrt_coef(j)), - 2 * j);
  }
  w->c3[0] = one;
  for (int j = 1; j <= w->J; j++)
  {
    WideInterval sum = wide_interval_of_int64(ar, 0);
    for (int i = 1; i <= j; i++)
      sum = wide_interval_add(ar, sum, wide_interval_mul(ar, w->c1[i],
        w->c3[j - i]));
    w->c3[j] = wide_interval_neg(ar, wide_interval_mul(ar, r, sum));
    if (! wide_interval_round(ar, &w->c3[j], L, K))
      return false;
  }
  return true;
}

/* The canonical inverse problem on intervals (#SpheroidInverse) */
typedef struct
{
  WideInterval sb1, cb1, sb2, cb2, lam12;
} SpheroidWideInverse;

/**
 * @brief Return true where the differences I1(sigma2) - I1(sigma1) and
 * I3(sigma2) - I3(sigma1) of the integrals of the distance and of the
 * longitude are enclosed, set in @p r1 and @p r3
 * @details The twin of #spheroid_integrals on the intervals of exact values,
 * the tails of the series bounded as there
 * @param[in] w Ellipsoid and series
 * @param[in] k2 Square of the parameter k of the geodesic
 * @param[in] sig1,sig2 Arcs of the two ends on the auxiliary sphere
 * @param[in] ss1,cs1,ss2,cs2 Their sines and cosines
 * @param[out] r1,r3 The differences
 */
static bool
spheroid_wide_integrals(const SpheroidWide *w, WideInterval k2,
  WideInterval sig1, WideInterval sig2, WideInterval ss1, WideInterval cs1,
  WideInterval ss2, WideInterval cs2, WideInterval *r1, WideInterval *r3)
{
  DyadicWideArena *ar = w->ar;
  int L = w->L, K = w->K;
  /* The series of #spheroid_integrals */
  WideInterval q1 = wide_interval_mul(ar, ss1, ss1);
  WideInterval q2 = wide_interval_mul(ar, ss2, ss2);
  WideInterval p1 = wide_interval_mul(ar, ss1, cs1);
  WideInterval p2 = wide_interval_mul(ar, ss2, cs2);
  WideInterval dS = wide_interval_sub(ar, sig2, sig1);
  WideInterval kp = wide_interval_of_int64(ar, 1);
  WideInterval d1 = dS, d3 = dS;
  for (int j = 1; j <= w->J; j++)
  {
    WideInterval m = wide_interval_of_int64(ar, 2 * j - 1);
    WideInterval den = wide_interval_of_int64(ar, 2 * j);
    if (! wide_interval_div(ar, wide_interval_sub(ar,
        wide_interval_mul(ar, m, dS), wide_interval_sub(ar, p2, p1)), den, L,
        K, &dS))
      return false;
    p1 = wide_interval_mul(ar, p1, q1);
    p2 = wide_interval_mul(ar, p2, q2);
    kp = wide_interval_mul(ar, kp, k2);
    WideInterval tj = wide_interval_mul(ar, kp, dS);
    d1 = wide_interval_add(ar, d1, wide_interval_mul(ar, w->c1[j], tj));
    d3 = wide_interval_add(ar, d3, wide_interval_mul(ar, w->c3[j], tj));
    if (! wide_interval_round(ar, &p1, L, K) ||
        ! wide_interval_round(ar, &p2, L, K) ||
        ! wide_interval_round(ar, &kp, L, K) ||
        ! wide_interval_round(ar, &d1, L, K) ||
        ! wide_interval_round(ar, &d3, L, K))
      return false;
  }
  /* Doubles above the magnitudes of k^2 and of sigma2 - sigma1 */
  DDBound xb, wb;
  if (! ddb_of_wide(wide_interval_absmax(ar, k2), &xb) ||
      ! ddb_of_wide(wide_interval_absmax(ar, wide_interval_sub(ar, sig2, sig1)),
        &wb))
    return false;
  double x = ddb_mag_up(xb);
  if (! (x < 0.25))
    return false;
  double wd = ddb_mag_up(wb);
  double t1, t3;
  spheroid_series_tails(x, wd, w->J, &t1, &t3);
  WideInterval e1 = { dyadic_wide_of_double(ar, - t1),
    dyadic_wide_of_double(ar, t1) };
  WideInterval e3 = { dyadic_wide_of_double(ar, - t3),
    dyadic_wide_of_double(ar, t3) };
  d1 = wide_interval_add(ar, d1, e1);
  d3 = wide_interval_add(ar, d3, e3);
  *r1 = d1;
  *r3 = d3;
  return true;
}

/**
 * @brief Return true where the canonical inverse problem is evaluated at an
 * exact azimuth, set: lambda12(alpha1) less the target in @p F and, where
 * @p s12 is not NULL, the length of the geodesic in @p s12
 * @details The twin of #spheroid_inverse_eval and #spheroid_integrals on the
 * intervals of exact values, the tails of the series bounded as there
 */
static bool
spheroid_wide_eval(const SpheroidWide *w, const SpheroidWideInverse *iv,
  const DyadicWide *alpha, WideInterval *F, WideInterval *s12)
{
  DyadicWideArena *ar = w->ar;
  int L = w->L, K = w->K;
  WideInterval sa1, ca1, ss1, cs1, ss2, cs2, sig1, sig2, om1, om2, r;
  if (! wide_interval_sincos_rad(ar, wide_interval_point(
      dyadic_wide_signed(ar, alpha, 1)), L, K, &sa1, &ca1))
    return false;
  WideInterval sa0 = wide_interval_mul(ar, sa1, iv->cb1);
  WideInterval t = wide_interval_mul(ar, sa1, iv->sb1);
  WideInterval ca0sq = wide_interval_dot2(ar, ca1, t, ca1, t);
  WideInterval x1 = wide_interval_mul(ar, ca1, iv->cb1);
  WideInterval rad = wide_interval_dot2(ar, x1,
    wide_interval_sub(ar, iv->sb1, iv->sb2), x1,
    wide_interval_add(ar, iv->sb1, iv->sb2));
  if (wide_sign(rad.lo) < 0 || ! wide_interval_sqrt(ar, rad, L, K, &r) ||
      ! wide_interval_atan2_signed(ar, iv->sb1, x1, L, K, &sig1) ||
      ! wide_interval_atan2_signed(ar, iv->sb2, r, L, K, &sig2) ||
      ! wide_interval_sincos_rad(ar, sig1, L, K, &ss1, &cs1) ||
      ! wide_interval_sincos_rad(ar, sig2, L, K, &ss2, &cs2) ||
      ! wide_interval_atan2_signed(ar, wide_interval_mul(ar, sa0, ss1), cs1,
        L, K, &om1) ||
      ! wide_interval_atan2_signed(ar, wide_interval_mul(ar, sa0, ss2), cs2,
        L, K, &om2))
    return false;
  WideInterval k2 = wide_interval_mul(ar, w->ep2, ca0sq);
  WideInterval d1, d3;
  if (! spheroid_wide_integrals(w, k2, sig1, sig2, ss1, cs1, ss2, cs2, &d1,
      &d3))
    return false;
  *F = wide_interval_sub(ar, wide_interval_sub(ar, wide_interval_sub(ar,
    om2, om1), wide_interval_mul(ar, w->f, wide_interval_mul(ar, sa0, d3))),
    iv->lam12);
  if (s12)
    *s12 = wide_interval_mul(ar, w->b, d1);
  return true;
}

/**
 * @brief Set in @p s the length @p s12 of the geodesic at an azimuth widened
 * by a cos beta2 |F|, @p F its longitude less the target, which encloses the
 * geodesic distance (#spheroid_inverse_solve)
 */
static void
spheroid_wide_enclose(const SpheroidWide *w, const SpheroidWideInverse *iv,
  WideInterval F, WideInterval s12, WideInterval *s)
{
  DyadicWideArena *ar = w->ar;
  /* a cos beta2 |F|, from the largest magnitudes */
  WideInterval par = wide_interval_mul(ar, wide_interval_mul(ar, w->a,
    wide_interval_point(wide_interval_absmax(ar, iv->cb2))),
    wide_interval_point(wide_interval_absmax(ar, F)));
  s->lo = dyadic_wide_sub(ar, s12.lo, par.hi);
  s->hi = dyadic_wide_add(ar, s12.hi, par.hi);
}

/* 1, 0 or 2 where an enclosed distance @p s is within the distance @p d,
 * beyond it, or where its enclosure does not decide, as #ddb_within_side
 * decides it on pairs of doubles */
static inline int
wide_interval_within_side(WideInterval s, const DyadicWide *d)
{
  return (dyadic_wide_cmp(s.hi, d) <= 0) ? 1 :
    ((dyadic_wide_cmp(s.lo, d) > 0) ? 0 : 2);
}

/**
 * @brief Return true where the geodesic distance of the canonical inverse
 * problem is enclosed, set in @p s
 * @details The twin of #spheroid_inverse_solve: the secant from the azimuth
 * pi / 2 - @p off and the one @p step past it (#spheroid_start_offset), each
 * step taken on exact values from the middles of the computed ones, the
 * distance enclosed at the azimuth of least |F| read. As F increases with the
 * azimuth, a step that leaves the azimuths between which F changes sign goes
 * to their middle. The search stops where that enclosure lies clear of
 * @p d, which decides the question, or where F holds 0, past which the steps
 * follow the rounding of F
 */
static bool
spheroid_wide_distance(const SpheroidWide *w, const SpheroidWideInverse *iv,
  double off, double step, const DyadicWide *d, WideInterval *s)
{
  DyadicWideArena *ar = w->ar;
  int L = w->L, K = w->K;
  const DyadicWide *x0 = dyadic_wide_sub(ar, dyadic_wide_add(ar,
    dyadic_wide_of_double(ar, M_PI_2), dyadic_wide_of_double(ar, PI_2_LOW)),
    dyadic_wide_of_double(ar, off));
  const DyadicWide *x1 = dyadic_wide_add(ar, x0,
    dyadic_wide_of_double(ar, step));
  /* Azimuths at which F is certainly negative and certainly positive */
  const DyadicWide *lo = NULL, *hi = NULL;
  WideInterval F0, F1, S0, S1;
  if (! spheroid_wide_eval(w, iv, x0, &F0, &S0) ||
      ! spheroid_wide_eval(w, iv, x1, &F1, &S1))
    return false;
  /* Each evaluation states the length too, so the least |F| keeps its own */
  const DyadicWide *fb = wide_interval_absmax(ar, F1);
  WideInterval F = F1, s12 = S1;
  {
    const DyadicWide *f0 = wide_interval_absmax(ar, F0);
    if (dyadic_wide_cmp(f0, fb) < 0)
    {
      fb = f0;
      F = F0;
      s12 = S0;
    }
  }
  if (wide_interval_sign(F0) == -1)
    lo = x0;
  else if (wide_interval_sign(F0) == 1)
    hi = x0;
  for (int it = 0; it < SPHEROID_SEARCH_STEPS; it++)
  {
    spheroid_wide_enclose(w, iv, F, s12, s);
    if (wide_interval_sign(F1) == -1 && (! lo || dyadic_wide_cmp(x1, lo) > 0))
      lo = x1;
    else if (wide_interval_sign(F1) == 1 &&
        (! hi || dyadic_wide_cmp(x1, hi) < 0))
      hi = x1;
    if (wide_interval_sign(F1) == 2 ||
        (d && wide_interval_within_side(*s, d) != 2))
      break;
    const DyadicWide *m0 = wide_interval_mid(ar, F0);
    DyadicWide *m1 = wide_interval_mid(ar, F1);
    WideInterval dF = wide_interval_point(dyadic_wide_sub(ar, m1, m0));
    WideInterval dx = wide_interval_point(dyadic_wide_sub(ar, x1, x0));
    WideInterval q;
    if (wide_sign(dF.lo) == 0 ||
        ! wide_interval_div(ar, wide_interval_mul(ar,
          wide_interval_point(m1), dx), dF, L, K, &q))
      break;
    const DyadicWide *nx = dyadic_wide_sub(ar, x1, wide_interval_mid(ar, q));
    if (lo && hi && (dyadic_wide_cmp(nx, lo) <= 0 ||
        dyadic_wide_cmp(nx, hi) >= 0))
    {
      nx = dyadic_wide_mid(ar, lo, hi);
    }
    if (dyadic_wide_cmp(nx, x1) == 0)
      break;
    x0 = x1; F0 = F1;
    x1 = nx;
    if (! spheroid_wide_eval(w, iv, x1, &F1, &S1))
      return false;
    const DyadicWide *f1 = wide_interval_absmax(ar, F1);
    if (dyadic_wide_cmp(f1, fb) < 0)
    {
      fb = f1;
      F = F1;
      s12 = S1;
    }
  }
  spheroid_wide_enclose(w, iv, F, s12, s);
  return true;
}

/**
 * @brief Return true where an end of a geodesic is set on intervals from its
 * scaled position, as #spheroid_end sets one on bounded doubles, with in
 * @p pole whether it is not told from a pole
 */
static bool
spheroid_wide_end(const SpheroidWide *w, const WideInterval *N,
  WideInterval sc, WideInterval *P, WideInterval *sb, WideInterval *cb,
  bool *pole)
{
  DyadicWideArena *ar = w->ar;
  int L = w->L, K = w->K;
  for (int i = 0; i < 3; i++)
    if (! wide_interval_div(ar, N[i], sc, L, K, &P[i]))
      return false;
  WideInterval rho, W;
  WideInterval one = wide_interval_of_int64(ar, 1);
  *pole = false;
  if (! wide_interval_sqrt(ar, wide_interval_dot2(ar, P[0], P[1], P[0], P[1]),
        L, K, &rho) ||
      ! wide_interval_sqrt(ar, wide_interval_sub(ar, one, wide_interval_mul(ar,
        w->e2, wide_interval_mul(ar, P[2], P[2]))), L, K, &W) ||
      ! wide_interval_div(ar, wide_interval_mul(ar, w->omf, P[2]), W, L, K,
        sb) ||
      ! wide_interval_div(ar, rho, W, L, K, cb))
    return false;
  *pole = wide_sign(rho.lo) <= 0;
  return true;
}

/**
 * @brief Return the canonical longitude difference of two positions,
 * enclosed in [0, pi]: the angle of the horizontal parts, its sign dropped,
 * as the reflection of #spheroid_distance_bounded drops it, and from 0 where
 * the two lie on one meridian up to the precision
 */
static bool
spheroid_wide_lam(DyadicWideArena *ar, const WideInterval *P0,
  const WideInterval *P1, int L, int K, WideInterval *lam)
{
  WideInterval cr = wide_interval_cross(ar, P0[0], P0[1], P1[0], P1[1]);
  WideInterval dt = wide_interval_dot2(ar, P0[0], P0[1], P1[0], P1[1]);
  int scr = wide_interval_sign(cr);
  bool meridian = (scr == 2);
  WideInterval y;
  if (meridian)
  {
    y.lo = dyadic_wide_of_int64(ar, 0);
    y.hi = wide_interval_absmax(ar, cr);
  }
  else
    y = (scr < 0) ? wide_interval_neg(ar, cr) : cr;
  if (wide_sign(y.hi) == 0)
  {
    *lam = wide_interval_of_int64(ar, 0);
    return wide_sign(dt.lo) > 0;
  }
  if (! wide_interval_atan2(ar, y, dt, L, K, lam))
    return false;
  if (meridian)
    lam->lo = dyadic_wide_of_int64(ar, 0);
  return true;
}

/**
 * @brief Return true where the geodesic distance of two positions of which one
 * at least is not told from a pole is enclosed, set in @p s
 * @details A pole is joined to every position by a meridian, whose length is
 * b |I1(beta2) - I1(beta1)| for k^2 = e'^2, beta = +-pi / 2 at the pole. A
 * position at the sine rho from the axis is within pi / 2 Rhi rho of the
 * pole, Rhi = a^2 / b, by which the length is widened: rho vanishes with the
 * precision at a pole
 */
static bool
spheroid_wide_polar(const SpheroidWide *w, WideInterval P[2][3],
  const WideInterval *sb, const WideInterval *cb, const bool *pole,
  WideInterval *s)
{
  DyadicWideArena *ar = w->ar;
  int L = w->L, K = w->K;
  WideInterval be[2], sn[2], cs[2], d1, d3, Rhi;
  WideInterval off = wide_interval_of_int64(ar, 0);
  if (! wide_interval_div(ar, wide_interval_mul(ar, w->a, w->a), w->b, L, K,
        &Rhi))
    return false;
  for (int k = 0; k < 2; k++)
  {
    if (! pole[k])
    {
      if (! wide_interval_atan2_signed(ar, sb[k], cb[k], L, K, &be[k]) ||
          ! wide_interval_sincos_rad(ar, be[k], L, K, &sn[k], &cs[k]))
        return false;
      continue;
    }
    int side = wide_interval_sign(P[k][2]);
    if (side == 2)
      return false;
    /* pi / 2 at the scale 2^-K is pi at the scale 2^-(K - 1) */
    be[k] = wide_interval_pi(ar, L, K - 1, K);
    if (side < 0)
      be[k] = wide_interval_neg(ar, be[k]);
    sn[k] = wide_interval_of_int64(ar, side);
    cs[k] = wide_interval_of_int64(ar, 0);
    /* rho <= |x| + |y|, and pi / 2 < 2 */
    for (int i = 0; i < 2; i++)
      off = wide_interval_add(ar, off, wide_interval_point(
        wide_interval_absmax(ar, P[k][i])));
  }
  if (! spheroid_wide_integrals(w, w->ep2, be[0], be[1], sn[0], cs[0], sn[1],
        cs[1], &d1, &d3))
    return false;
  d1 = wide_interval_mul(ar, w->b, d1);
  off = wide_interval_mul(ar, wide_interval_mul(ar, wide_interval_of_int64(ar,
    2), Rhi), off);
  int side = wide_interval_sign(d1);
  if (side == 2)
  {
    s->lo = dyadic_wide_of_int64(ar, 0);
    s->hi = dyadic_wide_add(ar, wide_interval_absmax(ar, d1), off.hi);
    return true;
  }
  if (side < 0)
    d1 = wide_interval_neg(ar, d1);
  s->lo = dyadic_wide_sub(ar, d1.lo, off.hi);
  s->hi = dyadic_wide_add(ar, d1.hi, off.hi);
  return true;
}

/* The width of an enclosed distance, relative to it, below which it is given as
 * the distance (#geog_spheroid_distance_at) */
#define SPHEROID_DISTANCE_WIDTH 0x1p-70
/* The bits its precision is raised to */
#define SPHEROID_DISTANCE_BITS 1024

/* The problem #geog_spheroid_dwithin_at_wide decides at each precision */
typedef struct
{
  const POINT2D *ends[2][2];  /**< Ends of the two segments */
  uint64 un[2], uD[2];        /**< Microsecond and duration of each */
  double dist, slack, a, b, start;   /**< Distance, what is added to it,
                                          semi-axes, start of the azimuth */
  bool equator;               /**< True where every end is on the equator */
  DDBound *result;            /**< The distance where it is asked for and not
                                   its side, else NULL */
  const double *z;            /**< Heights of the four ends, read at the
                                   fractions of the segments, NULL where none
                                   enters the distance; the slack then adds to
                                   the square of the distance */
} SpheroidWideArgs;

/**
 * @brief Return 1 or 0 where an enclosed distance on the surface and the
 * difference of the heights of two segments are within a distance, or not, 2
 * where the enclosure does not decide it
 * @details The two are within the distance d where s^2 + h^2 <= d^2, read as
 * #point_within_distance_sign reads the planar one, on squares: h times the
 * durations D and D1 of the two segments is a sum of products of the input
 * values, so that every term is exact and only s is an interval. The slack
 * adds to d^2
 */
static int
spheroid_wide_height_side(DyadicWideArena *ar, const SpheroidWideArgs *x,
  WideInterval s)
{
  WideInterval D[2] = { wide_interval_of_int64(ar, x->uD[0]),
    wide_interval_of_int64(ar, x->uD[1]) }, h[2];
  for (int k = 0; k < 2; k++)
  {
    h[k] = wide_interval_mul(ar, wide_interval_linear(ar, x->z[2 * k],
      x->z[2 * k + 1], (int64) x->un[k], (int64) x->uD[k]), D[1 - k]);
  }
  WideInterval both = wide_interval_mul(ar, D[0], D[1]);
  WideInterval dz = wide_interval_sub(ar, h[0], h[1]);
  WideInterval d = wide_interval_of_double(ar, x->dist);
  WideInterval d2 = wide_interval_add(ar, wide_interval_mul(ar, d, d),
    wide_interval_of_double(ar, x->slack));
  if (wide_sign(s.lo) < 0)
    s.lo = dyadic_wide_of_int64(ar, 0);
  WideInterval rest = wide_interval_sub(ar, wide_interval_mul(ar,
    wide_interval_sub(ar, d2, wide_interval_mul(ar, s, s)),
    wide_interval_mul(ar, both, both)), wide_interval_mul(ar, dz, dz));
  if (wide_sign(rest.lo) >= 0)
    return 1;
  return (wide_sign(rest.hi) < 0) ? 0 : 2;
}

/* An enclosed distance as a bounded pair of doubles, 2 where its width is not
 * below #SPHEROID_DISTANCE_WIDTH of it */
static int
spheroid_wide_result(WideInterval s, DDBound *r)
{
  if (! ddb_of_wide_range(s.lo, s.hi, r))
    return 2;
  return (r->e <= SPHEROID_DISTANCE_WIDTH * fabs(r->hi)) ? 1 : 2;
}

/* The decision of #geog_spheroid_dwithin_at_wide, or the distance of
 * #geog_spheroid_distance_at, at the scale 2^-K */
static int
spheroid_wide_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  const SpheroidWideArgs *x = arg;
  int result = 2;
  SpheroidWide w;
  const DyadicWide *lim = dyadic_wide_add(ar,
    dyadic_wide_of_double(ar, x->dist), dyadic_wide_of_double(ar, x->slack));
  WideInterval N[2][3], sc[2], P[2][3], sb[2], cb[2], s, lam;
  bool pole[2] = { false, false };
  bool ok = spheroid_wide_set(&w, ar, x->a, x->b, L, K);
  for (int k = 0; k < 2 && ok; k++)
    ok = wide_interval_geogsegm(ar, x->ends[k][0], x->ends[k][1], x->un[k],
        x->uD[k], L, K, N[k], &sc[k]) &&
      spheroid_wide_end(&w, N[k], sc[k], P[k], &sb[k], &cb[k], &pole[k]);
  /* The canonical form of #spheroid_distance_bounded, the latitudes compared
   * past the doubles, which do not tell those of positions close together */
  int i0 = 0, i1 = 1;
  if (ok && dyadic_wide_cmp(wide_interval_absmax(ar, sb[0]),
      wide_interval_absmax(ar, sb[1])) < 0)
  {
    i0 = 1;
    i1 = 0;
  }
  bool polar = pole[0] || pole[1];
  ok = ok && (polar || spheroid_wide_lam(ar, P[i0], P[i1], L, K, &lam));
  if (ok && polar)
    ok = spheroid_wide_polar(&w, P, sb, cb, pole, &s);
  else if (ok && (x->equator || (wide_sign(sb[i0].lo) <= 0 &&
      wide_sign(sb[i0].hi) >= 0)))
  {
    /* The equator joins two of its positions up to a longitude difference of
     * (1 - f) pi, where s = a lambda12. A position not told from it is within
     * pi / 2 Rhi |z| of the one of its longitude, Rhi = a^2 / b, by which the
     * length is widened: z vanishes with the precision on the equator */
    WideInterval half = wide_interval_mul(ar, w.omf,
      wide_interval_pi(ar, L, K, K));
    ok = dyadic_wide_cmp(lam.hi, half.lo) < 0;
    if (ok)
      s = wide_interval_mul(ar, w.a, lam);
    WideInterval Rhi;
    if (ok && ! x->equator)
    {
      ok = wide_interval_div(ar, wide_interval_mul(ar, w.a, w.a), w.b, L, K,
        &Rhi);
      if (ok)
      {
        WideInterval off = wide_interval_mul(ar, wide_interval_mul(ar,
          wide_interval_of_int64(ar, 2), Rhi), wide_interval_add(ar,
          wide_interval_point(wide_interval_absmax(ar, P[0][2])),
          wide_interval_point(wide_interval_absmax(ar, P[1][2]))));
        s.lo = dyadic_wide_sub(ar, s.lo, off.hi);
        s.hi = dyadic_wide_add(ar, s.hi, off.hi);
      }
    }
  }
  else if (ok)
  {
    SpheroidWideInverse iv = { sb[i0], cb[i0], sb[i1], cb[i1], lam };
    if (wide_sign(iv.sb1.lo) > 0)
    {
      iv.sb1 = wide_interval_neg(ar, iv.sb1);
      iv.sb2 = wide_interval_neg(ar, iv.sb2);
    }
    ok = wide_sign(iv.sb1.hi) < 0;
    if (ok)
    {
      /* The start of #spheroid_inverse_solve, or the azimuth on the
       * sphere of the reduced latitudes */
      double step, off = spheroid_start_offset(x->start,
        dyadic_wide_approx(wide_interval_mid(ar, iv.sb1)),
        dyadic_wide_approx(wide_interval_mid(ar, iv.cb1)),
        dyadic_wide_approx(wide_interval_mid(ar, iv.sb2)),
        dyadic_wide_approx(wide_interval_mid(ar, iv.cb2)),
        dyadic_wide_approx(wide_interval_mid(ar, lam)),
        dyadic_wide_approx(wide_interval_mid(ar, wide_interval_sub(ar,
          wide_interval_mul(ar, iv.cb1, iv.sb2),
          wide_interval_mul(ar, iv.sb1, iv.cb2)))), &step);
      ok = spheroid_wide_distance(&w, &iv, off, step,
        (x->result || x->z) ? NULL : lim, &s);
    }
  }
  if (ok && x->result)
    return spheroid_wide_result(s, x->result);
  if (ok && x->z)
    return spheroid_wide_height_side(ar, x, s);
  if (ok)
  {
    int side = wide_interval_within_side(s, lim);
    if (side != 2)
      result = side;
  }
  return result;
}

/**
 * @brief Return 1 or 0 where two geography point segments are within a
 * distance on the spheroid at the microsecond @p n of a segment of @p D
 * microseconds, or not, 2 where the precision does not decide it
 * @details The precise tier of #geog_motion_dwithin_crossings_exact, the
 * spheroid twin of #geog_motion_dwithin_at_wide: the positions
 * (#wide_interval_geogsegm), the canonical form of
 * #spheroid_distance_bounded and the distance of #spheroid_wide_distance,
 * read at a precision raised until the distance lies clear of @p dist
 * @param[in] a0,a1 Ends of the first segment, longitude and latitude
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] dist Distance in metres, positive
 * @param[in] a,b Semi-axes of the ellipsoid
 * @param[in] D Duration of the segment in microseconds, below 2^62
 * @param[in] n Microsecond from the start of the segment
 * @param[in] D1,n1 Those of the second segment, read at the fraction n1 / D1,
 * D1 below 2^62: @p D and @p n for two segments of one motion, the fraction
 * of the point read of an edge
 * @param[in] slack What is added to the distance, exactly
 * @param[in] start Estimate in [0, pi] of the azimuth of the canonical
 * problem, which only starts its search; outside it, as -1, the search
 * starts from the azimuth on the sphere of the reduced latitudes
 */
int
geog_spheroid_dwithin_at_wide(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double dist, double a, double b,
  int64 D, int64 n, int64 D1, int64 n1, double slack, double start)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  SpheroidWideArgs x = { { { a0, a1 }, { b0, b1 } },
    { (uint64) n, (uint64) n1 }, { (uint64) D, (uint64) D1 }, dist, slack, a, b,
    start, geog_ends_on_equator(a0, a1, b0, b1), NULL, NULL };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  /* The bounded doubles leave a microsecond open within about 3e-7 m of the
   * distance; 64 bits enclose it within about 2e-8 m, which decides most of
   * them at a fraction of the cost of 128 */
  int result = wide_sign_raised_from(ar, spheroid_wide_at, &x,
    ANGLE_FIRST_BITS / 2, ANGLE_LAST_BITS, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/*****************************************************************************
 * The middle tier of the spheroid, on bounded pairs of doubles
 *****************************************************************************/

/** Order of the series of the middle tier: each term past it is at most
 * 2 k^2 < 1/64 times the one before (#spheroid_integrals), so that its tail
 * lies far below the bound of a pair of doubles */
#define SPHEROID_DD_SERIES 20

/** Sine from the axis below which the middle tier reads a position as a pole,
 * the distance widened by at most 2 Rhi times it, below 1e-17 m */
#define SPHEROID_DD_POLE 1e-25

/* The ellipsoid and the series of the middle tier, as #SpheroidWide holds
 * them on intervals */
typedef struct
{
  DDBound a, b, f, omf, e2, ep2;
  DDBound c1[SPHEROID_DD_SERIES + 1];
  DDBound c3[SPHEROID_DD_SERIES + 1];
} SpheroidDD;

/* The canonical inverse problem of the middle tier (#SpheroidInverse) */
typedef struct
{
  DDBound sb1, cb1, sb2, cb2, lam12;
} SpheroidDDInverse;

/* The radians of atan2(y, x) of two bounded pairs, false where the signs it
 * reads are not certain (#ddb_atan2_degrees_bound); where the bound of y holds
 * 0 and x > 0, as at a position on the equator, it is at most |y| / x, and
 * where the bound of x holds 0, as for two positions a quarter turn apart, it
 * is within |x| / |y| of pi / 2, with the sign of y */
static bool
spheroid_dd_atan2(DDBound y, DDBound x, DDBound *r)
{
  DDBound deg, pi = ddb_pi();
  if (ddb_sign(y) == 0 && ddb_sign(x) > 0)
  {
    double least = ddb_low(x);
    if (! (least > 0.0))
      return false;
    *r = ddb_of_double(0.0);
    r->e = ddb_mag_up(y) / least * DDB_UP * DDB_UP + DBL_MIN;
    return true;
  }
  if (ddb_sign(x) == 0 && ddb_sign(y) != 0)
  {
    double least = ddb_low(ddb_abs(y));
    if (! (least > 0.0))
      return false;
    *r = ddb_mul(ddb_of_double(0.5 * ddb_sign(y)), pi);
    r->e = (r->e + ddb_mag_up(x) / least * DDB_UP * DDB_UP + DBL_MIN) *
      DDB_UP;
    return true;
  }
  if (! ddb_atan2_degrees_bound(y, x, &deg))
    return false;
  *r = ddb_mul(deg, ddb_div_int(pi, 180));
  return true;
}

/**
 * @brief Set the ellipsoid and the series of the middle tier, as
 * #spheroid_wide_set sets those of the precise tier
 */
static bool
spheroid_dd_set(SpheroidDD *w, double a, double b)
{
  w->a = ddb_of_double(a);
  w->b = ddb_of_double(b);
  DDBound amb = ddb_sub(w->a, w->b), apb = ddb_add(w->a, w->b);
  DDBound one = ddb_of_double(1.0), r;
  if (! ddb_div(amb, w->a, &w->f) || ! ddb_div(w->b, w->a, &w->omf) ||
      ! ddb_div(ddb_mul(amb, apb), ddb_mul(w->a, w->a), &w->e2) ||
      ! ddb_div(ddb_mul(amb, apb), ddb_mul(w->b, w->b), &w->ep2) ||
      ! ddb_div(w->omf, ddb_add(one, w->omf), &r))
    return false;
  w->c1[0] = one;
  for (int j = 1; j <= SPHEROID_DD_SERIES; j++)
    w->c1[j] = ddb_of_double(ldexp((double) spheroid_sqrt_coef(j), - 2 * j));
  w->c3[0] = one;
  for (int j = 1; j <= SPHEROID_DD_SERIES; j++)
  {
    DDBound sum = ddb_of_double(0.0);
    for (int i = 1; i <= j; i++)
      sum = ddb_add(sum, ddb_mul(w->c1[i], w->c3[j - i]));
    w->c3[j] = ddb_neg(ddb_mul(r, sum));
  }
  return true;
}

/* 1, 0 or 2 where a bounded distance @p s is within the distance @p d, beyond
 * it, or where its bound does not decide */
static inline int
ddb_within_side(DDBound s, DDBound d)
{
  int side = ddb_sign(ddb_sub(s, d));
  return (side < 0) ? 1 : ((side > 0) ? 0 : 2);
}

/* The unit vector of a longitude and a latitude in degrees, bounded */
static bool
spheroid_dd_unit(const POINT2D *p, DDBound *v)
{
  DDBound sla, cla, slo, clo;
  if (! ddb_sincos_degrees_fraction(ddb_of_double(p->y), 1, 1, &sla, &cla) ||
      ! ddb_sincos_degrees_fraction(ddb_of_double(p->x), 1, 1, &slo, &clo))
    return false;
  v[0] = ddb_mul(cla, clo);
  v[1] = ddb_mul(cla, slo);
  v[2] = sla;
  return true;
}

/**
 * @brief Set the scaled position N and the scale s of a geography point
 * segment at the fraction n / D, its position being N / s, bounded, as
 * #wide_interval_geogsegm sets them on intervals
 */
static bool
spheroid_dd_geogsegm(const POINT2D *p0, const POINT2D *p1, int64 n, int64 D,
  DDBound *N, DDBound *s)
{
  DDBound A[3], B[3], X[3];
  if (! spheroid_dd_unit(p0, A))
    return false;
  if (lonlat_same_position(p0, p1, false))
  {
    for (int i = 0; i < 3; i++)
      N[i] = A[i];
    *s = ddb_of_double(1.0);
    return true;
  }
  if (! spheroid_dd_unit(p1, B))
    return false;
  ddb_cross3(A, B, X);
  DDBound x2 = ddb_dot3(X, X), dot = ddb_dot3(A, B);
  DDBound om, num, rest, den, fn, fm, sth, cth, sph, cph;
  if (! ddb_sqrt(x2, s) || ! spheroid_dd_atan2(*s, dot, &om) ||
      ! ddb_set_int64(n, &num) || ! ddb_set_int64(D - n, &rest) ||
      ! ddb_set_int64(D, &den) || ! ddb_div(num, den, &fn) ||
      ! ddb_div(rest, den, &fm) ||
      ! ddb_sincos(ddb_mul(om, fn), &sth, &cth) ||
      ! ddb_sincos(ddb_mul(om, fm), &sph, &cph))
    return false;
  for (int i = 0; i < 3; i++)
    N[i] = ddb_add(ddb_mul(sph, A[i]), ddb_mul(sth, B[i]));
  return true;
}

/**
 * @brief Return true where the position N / s of a scaled position N and its
 * scale s (#spheroid_dd_geogsegm) is set in @p P
 */
static bool
spheroid_dd_position(const DDBound *N, DDBound sc, DDBound *P)
{
  for (int i = 0; i < 3; i++)
    if (! ddb_div(N[i], sc, &P[i]))
      return false;
  return true;
}

/**
 * @brief Return true where an end of a geodesic is set from its scaled
 * position, as #spheroid_wide_end sets one on intervals
 */
static bool
spheroid_dd_end(const SpheroidDD *w, const DDBound *N, DDBound sc,
  DDBound *P, DDBound *sb, DDBound *cb)
{
  if (! spheroid_dd_position(N, sc, P))
    return false;
  DDBound rho, W, h[3] = { P[0], P[1], ddb_of_double(0.0) };
  return ddb_sqrt(ddb_dot3(h, h), &rho) &&
    ddb_sqrt(ddb_sub(ddb_of_double(1.0), ddb_mul(w->e2,
      ddb_mul(P[2], P[2]))), &W) &&
    ddb_div(ddb_mul(w->omf, P[2]), W, sb) &&
    ddb_div(rho, W, cb);
}

/**
 * @brief Return true where the differences I1(sigma2) - I1(sigma1) and
 * I3(sigma2) - I3(sigma1) of the integrals of the distance and of the
 * longitude are enclosed, set in @p d1 and @p d3, on bounded pairs of
 * doubles: the series of #spheroid_integrals, its tails bounded by
 * #spheroid_series_tails
 * @param[in] w Ellipsoid and series
 * @param[in] k2 Square of the parameter k of the geodesic
 * @param[in] sig1,sig2 Arcs of the two ends on the auxiliary sphere
 * @param[in] ss1,cs1,ss2,cs2 Their sines and cosines
 * @param[out] d1,d3 The differences
 */
static bool
spheroid_dd_integrals(const SpheroidDD *w, DDBound k2, DDBound sig1,
  DDBound sig2, DDBound ss1, DDBound cs1, DDBound ss2, DDBound cs2,
  DDBound *d1, DDBound *d3)
{
  DDBound q1 = ddb_mul(ss1, ss1), q2 = ddb_mul(ss2, ss2);
  DDBound p1 = ddb_mul(ss1, cs1), p2 = ddb_mul(ss2, cs2);
  DDBound dS = ddb_sub(sig2, sig1), kp = ddb_of_double(1.0);
  *d1 = *d3 = dS;
  for (int j = 1; j <= SPHEROID_DD_SERIES; j++)
  {
    dS = ddb_div_int(ddb_sub(ddb_mul(ddb_of_double(2.0 * j - 1.0), dS),
      ddb_sub(p2, p1)), 2 * j);
    p1 = ddb_mul(p1, q1);
    p2 = ddb_mul(p2, q2);
    kp = ddb_mul(kp, k2);
    DDBound tj = ddb_mul(kp, dS);
    *d1 = ddb_add(*d1, ddb_mul(w->c1[j], tj));
    *d3 = ddb_add(*d3, ddb_mul(w->c3[j], tj));
  }
  double x = ddb_mag_up(k2);
  if (! (x < 0.25))
    return false;
  double wd = ddb_mag_up(ddb_sub(sig2, sig1));
  double t1, t3;
  spheroid_series_tails(x, wd, SPHEROID_DD_SERIES, &t1, &t3);
  d1->e = (d1->e + t1) * DDB_UP;
  d3->e = (d3->e + t3) * DDB_UP;
  return true;
}

/**
 * @brief Return true where the canonical inverse problem is evaluated at an
 * exact azimuth, as #spheroid_wide_eval evaluates it on intervals, the
 * tails of the series bounded as there
 */
static bool
spheroid_dd_eval(const SpheroidDD *w, const SpheroidDDInverse *iv,
  DDBound alpha, DDBound *F, DDBound *s12)
{
  DDBound sa1, ca1, ss1, cs1, ss2, cs2, sig1, sig2, om1, om2, r;
  if (! ddb_sincos(alpha, &sa1, &ca1))
    return false;
  DDBound sa0 = ddb_mul(sa1, iv->cb1);
  DDBound t = ddb_mul(sa1, iv->sb1);
  DDBound ca0sq = ddb_add(ddb_mul(ca1, ca1), ddb_mul(t, t));
  DDBound x1 = ddb_mul(ca1, iv->cb1);
  DDBound rad = ddb_add(ddb_mul(x1, x1), ddb_mul(ddb_sub(iv->sb1, iv->sb2),
    ddb_add(iv->sb1, iv->sb2)));
  if (! ddb_sqrt(rad, &r) ||
      ! spheroid_dd_atan2(iv->sb1, x1, &sig1) ||
      ! spheroid_dd_atan2(iv->sb2, r, &sig2) ||
      ! ddb_sincos(sig1, &ss1, &cs1) || ! ddb_sincos(sig2, &ss2, &cs2) ||
      ! spheroid_dd_atan2(ddb_mul(sa0, ss1), cs1, &om1) ||
      ! spheroid_dd_atan2(ddb_mul(sa0, ss2), cs2, &om2))
    return false;
  DDBound k2 = ddb_mul(w->ep2, ca0sq), d1, d3;
  if (! spheroid_dd_integrals(w, k2, sig1, sig2, ss1, cs1, ss2, cs2, &d1,
      &d3))
    return false;
  *F = ddb_sub(ddb_sub(ddb_sub(om2, om1), ddb_mul(w->f,
    ddb_mul(sa0, d3))), iv->lam12);
  *s12 = ddb_mul(w->b, d1);
  return true;
}

/* The length @p s12 at an azimuth widened by a cos beta2 |F|, which
 * encloses the geodesic distance (#spheroid_wide_enclose) */
static DDBound
spheroid_dd_enclose(const SpheroidDD *w, const SpheroidDDInverse *iv,
  DDBound F, DDBound s12)
{
  double par = ddb_mag_up(w->a) * ddb_mag_up(iv->cb2) * ddb_mag_up(F) *
    DDB_UP * DDB_UP;
  s12.e = (s12.e + par) * DDB_UP;
  return s12;
}

/**
 * @brief Return true where the geodesic distance of the canonical inverse
 * problem is enclosed, set in @p s, as #spheroid_wide_distance encloses it,
 * the search going on to the end where @p d is NULL
 */
static bool
spheroid_dd_distance(const SpheroidDD *w, const SpheroidDDInverse *iv,
  double off, double step, const DDBound *d, DDBound *s)
{
  DDBound x0 = ddb_mid(ddb_sub(ddb_add(ddb_of_double(M_PI_2),
    ddb_of_double(PI_2_LOW)), ddb_of_double(off)));
  DDBound x1 = ddb_mid(ddb_add(x0, ddb_of_double(step))), F0, F1, S0, S1;
  /* The azimuths between which F changes sign (#spheroid_wide_distance) */
  DDBound lo = x0, hi = x0;
  bool haslo = false, hashi = false;
  if (! spheroid_dd_eval(w, iv, x0, &F0, &S0) ||
      ! spheroid_dd_eval(w, iv, x1, &F1, &S1))
    return false;
  /* Each evaluation states the length too, so the least |F| keeps its own */
  DDBound F = F1, s12 = S1;
  double fb = ddb_mag_up(F1);
  if (ddb_mag_up(F0) < fb)
  {
    fb = ddb_mag_up(F0);
    F = F0;
    s12 = S0;
  }
  if (ddb_sign(F0) < 0)
    haslo = true;
  else if (ddb_sign(F0) > 0)
    hashi = true;
  for (int it = 0; it < SPHEROID_SEARCH_STEPS; it++)
  {
    *s = spheroid_dd_enclose(w, iv, F, s12);
    if (ddb_sign(F1) < 0 && (! haslo || ddb_sign(ddb_sub(x1, lo)) > 0))
    {
      lo = x1;
      haslo = true;
    }
    else if (ddb_sign(F1) > 0 && (! hashi || ddb_sign(ddb_sub(x1, hi)) < 0))
    {
      hi = x1;
      hashi = true;
    }
    if (ddb_sign(F1) == 0 || (d && ddb_within_side(*s, *d) != 2))
      break;
    DDBound dF = ddb_sub(ddb_mid(F1), ddb_mid(F0));
    DDBound dx = ddb_sub(x1, x0), q;
    /* The divisor of either sign, #ddb_div reading a positive one */
    DDBound num = ddb_mul(ddb_mid(F1), dx);
    if (! (dF.hi < 0.0 ? ddb_div(ddb_neg(num), ddb_neg(dF), &q) :
        ddb_div(num, dF, &q)))
      break;
    DDBound nx = ddb_mid(ddb_sub(x1, ddb_mid(q)));
    if (haslo && hashi && (ddb_sign(ddb_sub(nx, lo)) <= 0 ||
        ddb_sign(ddb_sub(nx, hi)) >= 0))
      nx = ddb_mid(ddb_mul(ddb_of_double(0.5), ddb_add(lo, hi)));
    if (nx.hi == x1.hi && nx.lo == x1.lo)
      break;
    x0 = x1;
    F0 = F1;
    x1 = nx;
    if (! spheroid_dd_eval(w, iv, x1, &F1, &S1))
      return false;
    if (ddb_mag_up(F1) < fb)
    {
      fb = ddb_mag_up(F1);
      F = F1;
      s12 = S1;
    }
  }
  *s = spheroid_dd_enclose(w, iv, F, s12);
  return true;
}

/**
 * @brief Return true where the geodesic distance of two geography point
 * segments, each at its own fraction, is enclosed on bounded pairs of doubles,
 * set in @p r (#geog_spheroid_dwithin_at_dd); where @p d is not NULL, only as
 * closely as tells it from @p d
 */
static bool
spheroid_dd_distance_at(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double a, double b, int64 D, int64 n,
  int64 D1, int64 n1, double start, const DDBound *d, DDBound *r)
{
  const bool equator = geog_ends_on_equator(a0, a1, b0, b1);
  const bool meridian = (a0->x == a1->x && a1->x == b0->x &&
    b0->x == b1->x);
  const POINT2D *ends[2][2] = { { a0, a1 }, { b0, b1 } };
  SpheroidDD w;
  bool pole[2];
  DDBound N[2][3], sc[2], P[2][3], sb[2], cb[2], lam, s;
  if (! spheroid_dd_set(&w, a, b))
    return false;
  for (int k = 0; k < 2; k++)
    if (! spheroid_dd_geogsegm(ends[k][0], ends[k][1], k ? n1 : n, k ? D1 : D,
          N[k], &sc[k]) ||
        ! spheroid_dd_position(N[k], sc[k], P[k]))
      return false;
    else
    {
      pole[k] = ddb_mag_up(P[k][0]) + ddb_mag_up(P[k][1]) < SPHEROID_DD_POLE &&
        ddb_sign(P[k][2]) != 0;
      if (! pole[k] &&
          ! spheroid_dd_end(&w, N[k], sc[k], P[k], &sb[k], &cb[k]))
        return false;
    }
  /* Two positions on one meridian are joined by it, alpha0 = 0 and
   * sigma = beta, so that s = b |I1(beta2) - I1(beta1)| with k^2 = e'^2, as a
   * pole is to every position (#spheroid_wide_polar) */
  if (meridian || pole[0] || pole[1])
  {
    DDBound be[2], sn[2], cs[2], d1, d3;
    double off = 0.0;
    for (int k = 0; k < 2; k++)
      if (pole[k])
      {
        int side = ddb_sign(P[k][2]);
        be[k] = ddb_mul(ddb_of_double(0.5 * side), ddb_pi());
        sn[k] = ddb_of_double(side);
        cs[k] = ddb_of_double(0.0);
        off += ddb_mag_up(P[k][0]) + ddb_mag_up(P[k][1]);
      }
      else if (! spheroid_dd_atan2(sb[k], cb[k], &be[k]) ||
          ! ddb_sincos(be[k], &sn[k], &cs[k]))
        return false;
    if (! spheroid_dd_integrals(&w, w.ep2, be[0], be[1], sn[0], cs[0],
        sn[1], cs[1], &d1, &d3))
      return false;
    s = ddb_abs(ddb_mul(w.b, d1));
    s.e = (s.e + 2.0 * (a * a / b) * off) * DDB_UP * DDB_UP;
    *r = s;
    return true;
  }
  /* The canonical form of #spheroid_distance_bounded, as #spheroid_wide_at
   * reads it */
  int i0 = 0, i1 = 1;
  if (ddb_sub(ddb_abs(sb[0]), ddb_abs(sb[1])).hi < 0.0)
  {
    i0 = 1;
    i1 = 0;
  }
  /* The angle of the horizontal parts, as #spheroid_wide_lam reads it */
  const DDBound zero = ddb_of_double(0.0);
  DDBound h0[3] = { P[i0][0], P[i0][1], zero }, h1[3] = { P[i1][0], P[i1][1],
    zero }, X[3];
  ddb_cross3(h0, h1, X);
  DDBound cr = X[2], dt = ddb_dot3(h0, h1);
  if (ddb_sign(cr) == 0 || ! spheroid_dd_atan2(ddb_abs(cr), dt, &lam))
    return false;
  /* Two positions on the equator are joined by it up to a longitude
   * difference of (1 - f) pi, where s = a lambda12, widened where they are
   * only not told from it (#spheroid_wide_at) */
  if (equator || ddb_sign(sb[i0]) == 0)
  {
    DDBound pi = ddb_pi();
    DDBound lim = ddb_mul(w.omf, pi);
    if (ddb_within_side(ddb_abs(lam), lim) != 1)
      return false;
    s = ddb_mul(w.a, lam);
    if (! equator)
      s.e = (s.e + 2.0 * (a * a / b) * (ddb_mag_up(P[0][2]) +
        ddb_mag_up(P[1][2]))) * DDB_UP * DDB_UP;
    *r = s;
    return true;
  }
  SpheroidDDInverse iv = { sb[i0], cb[i0], sb[i1], cb[i1], lam };
  if (ddb_sign(iv.sb1) > 0)
  {
    iv.sb1 = ddb_neg(iv.sb1);
    iv.sb2 = ddb_neg(iv.sb2);
  }
  if (ddb_sign(iv.sb1) >= 0)
    return false;
  /* The start of #spheroid_inverse_solve, or the azimuth on the sphere of
   * the reduced latitudes */
  double step, off = spheroid_start_offset(start, iv.sb1.hi, iv.cb1.hi,
    iv.sb2.hi, iv.cb2.hi, lam.hi, ddb_sub(ddb_mul(iv.cb1, iv.sb2),
    ddb_mul(iv.sb1, iv.cb2)).hi, &step);
  if (! spheroid_dd_distance(&w, &iv, off, step, d, &s))
    return false;
  *r = s;
  return true;
}

/**
 * @brief Return true where the geodesic distance of two geography point
 * segments, each at its own fraction, is enclosed, set in @p s, within
 * #SPHEROID_DISTANCE_WIDTH of it where @p wide is true
 * @details It is read on bounded pairs of doubles as
 * #geog_spheroid_dwithin_at_dd reads it. A short geodesic that turns next to
 * its end leaves half their digits, in a square root: where @p wide is true it
 * is then read as #geog_spheroid_dwithin_at_wide reads it
 */
bool
geog_spheroid_distance_at(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double a, double b, int64 D, int64 n,
  int64 D1, int64 n1, bool wide, DDBound *s)
{
  assert(D > 0); assert(0 <= n && n <= D);
  assert(D1 > 0); assert(0 <= n1 && n1 <= D1);
  bool found = spheroid_dd_distance_at(a0, a1, b0, b1, a, b, D, n, D1, n1,
    -1.0, NULL, s);
  if (! wide || (found && s->e <= SPHEROID_DISTANCE_WIDTH * fabs(s->hi)))
    return found;
  SpheroidWideArgs x = { { { a0, a1 }, { b0, b1 } },
    { (uint64) n, (uint64) n1 }, { (uint64) D, (uint64) D1 }, 0.0, 0.0, a, b,
    -1.0, geog_ends_on_equator(a0, a1, b0, b1), s, NULL };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  int result = wide_sign_raised_from(ar, spheroid_wide_at, &x,
    ANGLE_FIRST_BITS, SPHEROID_DISTANCE_BITS, 2);
  dyadic_wide_arena_free(ar);
  return result == 1;
}

/**
 * @brief Return 1 or 0 where two geography point segments are within a
 * distance on the spheroid at the microsecond @p n of a segment of @p D
 * microseconds, or not, 2 where bounded pairs of doubles do not decide it
 * @details The middle tier of #geog_motion_dwithin_crossings_exact,
 * between its bounded doubles and its precise tier
 * (#geog_spheroid_dwithin_at_wide), which it reads on bounded pairs of
 * doubles, about 2^-100 relative: the positions (#spheroid_dd_geogsegm),
 * the canonical form and the distance (#spheroid_dd_distance). Two segments
 * on the equator, or on one meridian, are joined by it, whose length is a
 * closed form, as #spheroid_distance_bounded reads the equator: a lambda12,
 * and b |I1(beta2) - I1(beta1)| for k^2 = e'^2. A sign it cannot certify
 * leaves the microsecond to the precise tier
 * @param[in] a0,a1 Ends of the first segment, longitude and latitude
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] dist Distance in metres, positive
 * @param[in] a,b Semi-axes of the ellipsoid
 * @param[in] D Duration of the segment in microseconds, below 2^62
 * @param[in] n Microsecond from the start of the segment
 * @param[in] D1,n1 Those of the second segment, read at the fraction n1 / D1,
 * D1 below 2^62: @p D and @p n for two segments of one motion, the fraction
 * of the point read of an edge
 * @param[in] slack What is added to the distance, exactly
 * @param[in] start Estimate in [0, pi] of the azimuth of the canonical
 * problem, which only starts its search; outside it, as -1, the search
 * starts from the azimuth on the sphere of the reduced latitudes
 */
int
geog_spheroid_dwithin_at_dd(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double dist, double a, double b,
  int64 D, int64 n, int64 D1, int64 n1, double slack, double start)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  DDBound d = ddb_add(ddb_of_double(dist), ddb_of_double(slack)), s;
  if (! spheroid_dd_distance_at(a0, a1, b0, b1, a, b, D, n, D1, n1, start, &d,
        &s))
    return 2;
  return ddb_within_side(s, d);
}

/* The side of #spheroid_wide_height_side on bounded pairs of doubles, 2 where
 * they do not decide it */
static int
spheroid_dd_height_side(const double *z, double dist, double slack2,
  const int64 *D, const int64 *n, DDBound s)
{
  DDBound u[2], h[2];
  for (int k = 0; k < 2; k++)
  {
    DDBound v;
    if (! ddb_set_int64(D[k], &u[k]) || ! ddb_set_int64(n[k], &v))
      return 2;
    h[k] = ddb_add(ddb_mul(ddb_of_double(z[2 * k]), ddb_sub(u[k], v)),
      ddb_mul(ddb_of_double(z[2 * k + 1]), v));
  }
  DDBound both = ddb_mul(u[0], u[1]), d = ddb_of_double(dist),
    dz = ddb_sub(ddb_mul(h[0], u[1]), ddb_mul(h[1], u[0]));
  int side = ddb_sign(ddb_sub(ddb_mul(ddb_sub(ddb_add(ddb_mul(d, d),
    ddb_of_double(slack2)), ddb_mul(s, s)), ddb_mul(both, both)),
    ddb_mul(dz, dz)));
  return (side == 0) ? 2 : (side > 0);
}

/**
 * @brief Return 1 or 0 where two geography point segments with heights are
 * within a distance on the spheroid or on the sphere at the microsecond @p n
 * of a segment of @p D microseconds, or not, 2 where it is undecided
 * @details The twin of #geog_spheroid_dwithin_at_dd and
 * #geog_spheroid_dwithin_at_wide, read in turn, for positions with a
 * height, whose distance is that of the square s^2 + h^2 for their distance s
 * on the surface and the difference h of their heights
 * (#spheroid_wide_height_side), no square root of the sum being taken. The
 * heights alone decide where they lie farther apart than the distance, and
 * where the two positions are proved to be one
 * @param[in] a0,a1 Ends of the first segment
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] dist Distance in metres, not negative
 * @param[in] slack2 What is added to the square of the distance, exactly
 * @param[in] a,b Semi-axes of the ellipsoid, equal for a sphere
 * @param[in] D Duration of the segment in microseconds, below 2^62
 * @param[in] n Microsecond from the start of the segment
 * @param[in] D1,n1 Those of the second segment, read at the fraction n1 / D1:
 * @p D and @p n for two segments of one motion, the fraction of the point read
 * of an edge
 */
int
geog_height_dwithin_at_exact(const POINT4D *a0, const POINT4D *a1,
  const POINT4D *b0, const POINT4D *b1, double dist, double slack2, double a,
  double b, int64 D, int64 n, int64 D1, int64 n1)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist >= 0.0);
  assert(D1 > 0); assert(0 <= n1 && n1 <= D1);
  const int64 ds[2] = { D, D1 }, ns[2] = { n, n1 };
  POINT2D p[4] = { point4d_lonlat(a0), point4d_lonlat(a1),
    point4d_lonlat(b0), point4d_lonlat(b1) };
  const double z[4] = { a0->z, a1->z, b0->z, b1->z };
  SpheroidWideArgs x = { { { &p[0], &p[1] }, { &p[2], &p[3] } },
    { n, n1 }, { D, D1 }, dist, slack2, a, b, -1.0,
    geog_ends_on_equator(&p[0], &p[1], &p[2], &p[3]), NULL, z };
  DDBound s;
  int side = spheroid_dd_distance_at(&p[0], &p[1], &p[2], &p[3], a, b, D, n,
    D1, n1, -1.0, NULL, &s) ?
    spheroid_dd_height_side(z, dist, slack2, ds, ns, s) : 2;
  if (side != 2)
    return side;
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  /* The end each segment stands at, -1 for none: the two are at one position
   * where their ends are, or where they follow one arc together */
  int at[2];
  for (int k = 0; k < 2; k++)
    at[k] = (ns[k] == 0 ||
      lonlat_same_position(&p[2 * k], &p[2 * k + 1], false)) ? 0 :
      (ns[k] == ds[k] ? 1 : -1);
  bool same = (at[0] >= 0 && at[1] >= 0) ?
    lonlat_same_position(&p[at[0]], &p[2 + at[1]], false) :
    (D == D1 && n == n1 && lonlat_same_position(&p[0], &p[2], false) &&
      lonlat_same_position(&p[1], &p[3], false));
  /* At a distance 0 on the surface the heights decide */
  int result = spheroid_wide_height_side(ar, &x, wide_interval_of_int64(ar,
    0));
  if (result == 1 && ! same)
    result = wide_sign_raised_from(ar, spheroid_wide_at, &x,
      ANGLE_FIRST_BITS / 2, ANGLE_LAST_BITS, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Return 1 or 0 where two geography point segments are within a
 * distance on the sphere of radius @p radius at the microsecond @p n of a
 * segment of @p D microseconds, or not, 2 where bounded pairs of doubles do
 * not decide it
 * @details The middle tier of #geog_motion_dwithin_crossings_exact on the
 * sphere, between its bounded doubles and its precise tier
 * (#geog_motion_dwithin_at_wide), on the positions of the spheroid's middle
 * tier (#spheroid_dd_geogsegm): the arc between two unit vectors is within
 * dist / radius, below pi / 2 here, where their chord squared is within
 * 4 sin^2(dist / (2 radius))
 * @param[in] a0,a1 Ends of the first segment, longitude and latitude
 * @param[in] b0,b1 Ends of the second segment
 * @param[in] dist Distance in metres, positive
 * @param[in] radius Radius of the sphere
 * @param[in] D Duration of the segment in microseconds, below 2^62
 * @param[in] n Microsecond from the start of the segment
 */
int
geog_sphere_dwithin_at_dd(const POINT2D *a0, const POINT2D *a1,
  const POINT2D *b0, const POINT2D *b1, double dist, double radius, int64 D,
  int64 n)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  if (! (dist < 1.5 * radius))
    return 2;
  const POINT2D *ends[2][2] = { { a0, a1 }, { b0, b1 } };
  DDBound N[3], sc, U[2][3], half, sn, cs;
  for (int k = 0; k < 2; k++)
    if (! spheroid_dd_geogsegm(ends[k][0], ends[k][1], n, D, N, &sc) ||
        ! spheroid_dd_position(N, sc, U[k]))
      return 2;
  if (! ddb_div(ddb_of_double(dist), ddb_of_double(2.0 * radius), &half) ||
      ! ddb_sincos(half, &sn, &cs))
    return 2;
  DDBound diff[3];
  for (int i = 0; i < 3; i++)
    diff[i] = ddb_sub(U[0][i], U[1][i]);
  return ddb_within_side(ddb_dot3(diff, diff),
    ddb_scale(ddb_mul(sn, sn), 4.0));
}

/**
 * @brief Return 1 or 0 where a sign of a geography point segment against an
 * edge of a geography on the sphere holds at the microsecond @p n of a
 * segment of @p D microseconds, or not, 2 where bounded pairs of doubles do
 * not decide it
 * @details The middle tier of #geog_motion_segm_dwithin_crossings_exact, on
 * the positions of #geog_sphere_dwithin_at_dd. With N / s the position, A and
 * B the unit vectors of the ends of the edge and X = A x B, the position lies
 * within dist / radius of the great circle of the edge where a quarter turn
 * is reached or (N . X)^2 is at most sin^2(dist / radius) s^2 |X|^2
 * (#GEOG_EDGE_STRIP), and on the side of the edge of its start where
 * N . (X x A) is positive (#GEOG_EDGE_START) and of its end where
 * N . (B x X) is (#GEOG_EDGE_END); it lies on the left of the edge where
 * N . X is (#GEOG_EDGE_LEFT)
 * @param[in] p0,p1 Ends of the segment, longitude and latitude
 * @param[in] a,b Ends of the edge, neither one position nor antipodal
 * @param[in] dist Distance, positive, below pi times @p radius
 * @param[in] radius Radius of the sphere
 * @param[in] D Duration of the segment in microseconds, below 2^62
 * @param[in] n Microsecond from the start of the segment
 * @param[in] which Sign read
 */
int
geog_segm_edge_sign_at_dd(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, double dist, double radius, int64 D,
  int64 n, GeogEdgeSign which)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  DDBound N[3], sc, A[3], B[3], X[3], half, sn, cs;
  if (! spheroid_dd_geogsegm(p0, p1, n, D, N, &sc) ||
      ! spheroid_dd_unit(a, A) || ! spheroid_dd_unit(b, B))
    return 2;
  ddb_cross3(A, B, X);
  if (which != GEOG_EDGE_STRIP)
  {
    DDBound M[3];
    if (which == GEOG_EDGE_START)
      ddb_cross3(X, A, M);
    else if (which == GEOG_EDGE_END)
      ddb_cross3(B, X, M);
    int sign = ddb_sign(ddb_dot3(N, which == GEOG_EDGE_LEFT ? X : M));
    return (sign > 0) ? 1 : ((sign < 0) ? 0 : 2);
  }
  if (! ddb_div(ddb_of_double(dist), ddb_of_double(2.0 * radius), &half) ||
      ! ddb_sincos(half, &sn, &cs))
    return 2;
  /* cos(dist / radius) = cos^2 - sin^2 of its half */
  int quarter = ddb_sign(ddb_sub(ddb_mul(cs, cs), ddb_mul(sn, sn)));
  if (quarter <= 0)
    return (quarter < 0) ? 1 : 2;
  DDBound t = ddb_dot3(N, X);
  DDBound lim = ddb_mul(ddb_mul(ddb_of_double(2.0), ddb_mul(sn, cs)), sc);
  return ddb_within_side(ddb_mul(t, t),
    ddb_mul(ddb_mul(lim, lim), ddb_dot3(X, X)));
}

/* The segment, the edge, the distance, the time and the sign
 * #geog_segm_edge_sign_at_wide reads at each precision */
typedef struct
{
  const POINT2D *p0, *p1, *a, *b;
  double dist, radius;
  int64 D, n;
  GeogEdgeSign which;
} GeogEdgeSignArgs;

/* The sign of #geog_segm_edge_sign_at_wide at the scale 2^-K: 1 or 0, 2
 * where it is undecided */
static int
geog_segm_edge_sign_at(DyadicWideArena *ar, int L, int K, const void *arg)
{
  const GeogEdgeSignArgs *x = arg;
  WideInterval N[3], sc, A[3], B[3], X[3], sn, cs;
  if (! wide_interval_geogsegm(ar, x->p0, x->p1, (uint64) x->n,
      (uint64) x->D, L, K, N, &sc))
    return 2;
  wide_interval_unit(ar, x->a, L, K, A);
  wide_interval_unit(ar, x->b, L, K, B);
  wide_interval_cross3(ar, A, B, X);
  int sign;
  if (x->which != GEOG_EDGE_STRIP)
  {
    WideInterval M[3];
    if (x->which == GEOG_EDGE_START)
      wide_interval_cross3(ar, X, A, M);
    else if (x->which == GEOG_EDGE_END)
      wide_interval_cross3(ar, B, X, M);
    sign = wide_interval_sign(wide_interval_dot3(ar, N,
      x->which == GEOG_EDGE_LEFT ? X : M));
    return (sign == 2) ? 2 : (sign > 0);
  }
  if (! wide_interval_sincos(ar, wide_interval_half_angle(ar, x->dist,
      x->radius, L, K), L, K, &sn, &cs))
    return 2;
  sign = wide_interval_sign(wide_interval_sub(ar,
    wide_interval_mul(ar, cs, cs), wide_interval_mul(ar, sn, sn)));
  if (sign != 1)
    return (sign == 2) ? 2 : 1;
  WideInterval t = wide_interval_dot3(ar, N, X);
  WideInterval lim = wide_interval_mul(ar, wide_interval_mul(ar, sn, cs), sc);
  lim = wide_interval_add(ar, lim, lim);
  sign = wide_interval_sign(wide_interval_sub(ar, wide_interval_mul(ar,
    wide_interval_mul(ar, lim, lim), wide_interval_dot3(ar, X, X)),
    wide_interval_mul(ar, t, t)));
  return (sign == 2) ? 2 : (sign > 0);
}

/**
 * @brief Return 1 or 0 where a sign of a geography point segment against an
 * edge of a geography on the sphere holds at the microsecond @p n of a
 * segment of @p D microseconds, or not, 2 where the precision does not decide
 * it
 * @details The precise tier of #geog_motion_segm_dwithin_crossings_exact: the
 * signs of #geog_segm_edge_sign_at_dd on intervals of exact values, at a
 * precision raised until the interval lies clear of 0, as
 * #geog_motion_dwithin_at_wide raises it. The sine of a distance over the
 * radius, a rational angle other than 0, is transcendental and the position
 * algebraic, so that #GEOG_EDGE_STRIP is never at 0
 * @param[in] p0,p1,a,b,dist,radius,D,n,which As for
 * #geog_segm_edge_sign_at_dd
 */
int
geog_segm_edge_sign_at_wide(const POINT2D *p0, const POINT2D *p1,
  const POINT2D *a, const POINT2D *b, double dist, double radius, int64 D,
  int64 n, GeogEdgeSign which)
{
  assert(D > 0); assert(0 <= n && n <= D); assert(dist > 0.0);
  GeogEdgeSignArgs x = { p0, p1, a, b, dist, radius, D, n, which };
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  int result = wide_sign_raised(ar, geog_segm_edge_sign_at, &x,
    ANGLE_LAST_BITS, 2);
  dyadic_wide_arena_free(ar);
  return result;
}

/*****************************************************************************
 * Exported functions
 *****************************************************************************/

/**
 * @brief Return the double nearest the sine of @p deg degrees
 */
double
sind_nearest(double deg)
{
  bool s = true;
  return trig_product_nearest(&deg, &s, 1);
}

/**
 * @brief Return the double nearest the cosine of @p deg degrees
 */
double
cosd_nearest(double deg)
{
  bool s = false;
  return trig_product_nearest(&deg, &s, 1);
}

/**
 * @brief Return in @p v the geodetic position of a longitude and a latitude
 * in degrees: the doubles nearest cos(lat) cos(lon), cos(lat) sin(lon) and
 * sin(lat), the same on every platform (decision D6 of the cell walks)
 */
void
lonlat_vector_nearest(double lon, double lat, double *v)
{
  const double deg[2] = {lat, lon};
  const bool cc[2] = {false, false}, cs[2] = {false, true};
  v[0] = trig_product_nearest(deg, cc, 2);
  v[1] = trig_product_nearest(deg, cs, 2);
  v[2] = sind_nearest(lat);
}

/*****************************************************************************
 * The degrees of an exact vector
 *
 * The inverse of #lonlat_vector_nearest: the longitude and the latitude of a
 * vector of integers, read exactly, as the doubles nearest their degrees. A
 * corner of an S2 cell is such a vector (decision D7 of the cell walks), so
 * every platform reads the same corner.
 *****************************************************************************/

/* The magnitude of an int64 */
static uint64
int64_magnitude(int64 x)
{
  return x < 0 ? (uint64) 0 - (uint64) x : (uint64) x;
}

/* The magnitude of an int64, exactly, 2^63 included */
static DyadicWide *
wide_of_magnitude(DyadicWideArena *ar, int64 x)
{
  DyadicWide *r = dyadic_wide_of_int64(ar, x);
  if (r->sign < 0)
    r->sign = 1;
  return r;
}

/*****************************************************************************
 * A point of a face of an icosahedral gnomonic grid
 *****************************************************************************/

/**
 * @brief Return the integer N of the decimal literal @p s, of value
 * N 10^-q, and q in @p q, exactly
 */
static DyadicWide *
wide_of_decimal(DyadicWideArena *ar, const char *s, int *q)
{
  bool neg = (*s == '-');
  if (*s == '-' || *s == '+')
    s++;
  DyadicWide *r = dyadic_wide_of_int64(ar, 0);
  const DyadicWide *ten = dyadic_wide_of_int64(ar, 10);
  int frac = -1;
  for (; *s; s++)
  {
    if (*s == '.')
    {
      frac = 0;
      continue;
    }
    assert(*s >= '0' && *s <= '9');
    r = dyadic_wide_add(ar, dyadic_wide_mul(ar, r, ten),
      dyadic_wide_of_int64(ar, *s - '0'));
    if (frac >= 0)
      frac++;
  }
  *q = frac < 0 ? 0 : frac;
  return neg ? dyadic_wide_neg(ar, r) : r;
}

/* b^e exactly, e >= 0 */
static DyadicWide *
wide_pow(DyadicWideArena *ar, int64 b, int e)
{
  DyadicWide *r = dyadic_wide_of_int64(ar, 1);
  const DyadicWide *w = dyadic_wide_of_int64(ar, b);
  for (int i = 0; i < e; i++)
    r = dyadic_wide_mul(ar, r, w);
  return r;
}

/**
 * @brief Enclose the value of a decimal literal at the scale 2^-K, its
 * digits over the power of ten divided outward (#fix_div_shift), as
 * #wide_interval_ratio encloses a quotient
 */
static WideInterval
wide_interval_decimal(DyadicWideArena *ar, const char *s, int L, int K)
{
  int q;
  const DyadicWide *n = wide_of_decimal(ar, s, &q);
  int sign = n->sign;
  int n64 = (L + 1) / 2;
  uint64 *buf = palloc0(n64 * sizeof(uint64));
  uint32_t *a = palloc0(L * sizeof(uint32_t));
  uint32_t *d = palloc0(L * sizeof(uint32_t));
  uint32_t *v = palloc(L * sizeof(uint32_t));
  dyadic_wide_to_fixed(n, 0, false, buf, n64);
  fix_of_limbs(buf, n64, a, L);
  dyadic_wide_to_fixed(wide_pow(ar, 10, q), 0, false, buf, n64);
  fix_of_limbs(buf, n64, d, L);
  WideInterval r;
  /* The magnitude rounded down and up, the ends swapped for a negative */
  fix_div_shift(a, K, d, v, L, sign < 0);
  r.lo = wide_interval_of_fixed(ar, v, L, K, sign < 0 ? -1 : 1);
  fix_div_shift(a, K, d, v, L, sign >= 0);
  r.hi = wide_interval_of_fixed(ar, v, L, K, sign < 0 ? -1 : 1);
  if (sign < 0)
  {
    DyadicWide *t = r.lo;
    r.lo = r.hi;
    r.hi = t;
  }
  pfree(buf); pfree(a); pfree(d); pfree(v);
  return r;
}

/**
 * @brief The exact parts of a point of a face of an icosahedral gnomonic
 * grid (#GnomonicFacePoint), read once
 * @details H3's formula (`_hex2dToVec3` and `vec3ToLatLng` of its
 * faceijk.c and vec3d.h) places the planar point p = (x, y) of a face of
 * center c at the distance r = atan(|p| k) along the azimuth
 * az = axis - atan2(y, x): v = cos r c + sin r (cos az n + sin az e), with n
 * the unit north at c (the pole less its part along c, normalized), e = n x c
 * and k the gnomonic length of the unit at the resolution. Its longitude and
 * latitude are those of the direction of v, so a positive factor leaves them
 * unchanged: tan r = |p| k and |p| cos az = cos(axis) x + sin(axis) y, |p|
 * sin az = sin(axis) x - cos(axis) y turn it into
 * v ~ |n| c + k [(cos(axis) x + sin(axis) y) n + (sin(axis) x - cos(axis) y)
 * (n x c)] with n unnormalized. With the center C / P and the gnomonic length
 * G 10^-g read on their literals, the point (U, W sqrt 3) / (2D) and
 * k = 7^-m [7^-1/2] [1/3] G 10^-g at the resolution 2m [+1] of a [substrate]
 * grid, the factor 2D 7^m [sqrt 7] [3] 10^g P^3 leaves
 * v ~ f1 [sqrt 7] |N| C + G P a N + G b (N x C), with N = P^2 n integer,
 * a = cos(axis) U + sin(axis) W sqrt 3, b = sin(axis) U - cos(axis) W sqrt 3
 * and f1 = 2D 7^m [3] 10^g: integers but for sqrt 3, sqrt 7, |N| and the sine
 * and cosine of the axis, which #gnomonic_vector encloses at each precision
 */
typedef struct
{
  DyadicWideArena ar;        /**< Arena of the values below */
  const char *axis;          /**< Literal of the azimuth of the first axis */
  const char *rotation;      /**< Literal of the turn of the angle, or NULL */
  bool odd;                  /**< The resolution is odd: a factor sqrt 7 */
  DyadicWide *C[3];          /**< Center of the face, its digits */
  DyadicWide *N[3];          /**< North at the center, unnormalized */
  DyadicWide *NC[3];         /**< N x C */
  DyadicWide *NN;            /**< N . N 2^(-2 nn_e), in [1, 4) */
  int nn_e;                  /**< Its scale */
  DyadicWide *f1;            /**< Factor of the term along C */
  DyadicWide *GP;            /**< Factor of the term along N */
  DyadicWide *G;             /**< Factor of the term along N x C */
  DyadicWide *U, *W;         /**< The point, (U, W sqrt 3) / (2D) */
} GnomonicExact;

/* Read the exact parts of the point p (#GnomonicExact) */
static void
gnomonic_exact_init(GnomonicExact *ge, const GnomonicFacePoint *p)
{
  DyadicWideArena *ar = &ge->ar;
  dyadic_wide_arena_init(ar);
  ge->axis = p->axis;
  ge->rotation = p->rotation;
  ge->odd = (p->res % 2) == 1;
  /* The center on the scale of its longest literal */
  int q[3], qc = 0;
  for (int i = 0; i < 3; i++)
  {
    ge->C[i] = wide_of_decimal(ar, p->center[i], &q[i]);
    qc = Max(qc, q[i]);
  }
  for (int i = 0; i < 3; i++)
    ge->C[i] = dyadic_wide_mul(ar, ge->C[i], wide_pow(ar, 10, qc - q[i]));
  const DyadicWide *P = wide_pow(ar, 10, qc);
  /* N = P^2 (pole - (pole . c) c) = (-Cz Cx, -Cz Cy, P^2 - Cz^2) */
  ge->N[0] = dyadic_wide_neg(ar, dyadic_wide_mul(ar, ge->C[2], ge->C[0]));
  ge->N[1] = dyadic_wide_neg(ar, dyadic_wide_mul(ar, ge->C[2], ge->C[1]));
  ge->N[2] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, P, P),
    dyadic_wide_mul(ar, ge->C[2], ge->C[2]));
  for (int i = 0; i < 3; i++)
  {
    int j = (i + 1) % 3, k = (i + 2) % 3;
    ge->NC[i] = dyadic_wide_sub(ar, dyadic_wide_mul(ar, ge->N[j], ge->C[k]),
      dyadic_wide_mul(ar, ge->N[k], ge->C[j]));
  }
  const DyadicWide *nn = wide_dot(ar, ge->N, ge->N, 3);
  /* N . N scaled by an even power of 2 into [1, 4) */
  int e;
  (void) frexp(dyadic_wide_approx(nn), &e);
  ge->nn_e = (e - 1) / 2;
  ge->NN = dyadic_wide_scaled(ar, nn, - 2 * ge->nn_e);
  /* The point: a vertex of the lattice, or the crossing of p0 p1 with the
   * line e0 e1 at the fraction num / den of the segment, all on the lattice,
   * where crossing two lines commutes with the map (x, y) -> (2x, 2y/sqrt 3) */
  int64 D = 1;
  if (! p->crossing)
  {
    ge->U = dyadic_wide_of_int64(ar, p->p0[0]);
    ge->W = dyadic_wide_of_int64(ar, p->p0[1]);
  }
  else
  {
    int64 s1x = p->p1[0] - p->p0[0], s1y = p->p1[1] - p->p0[1];
    int64 s2x = p->e1[0] - p->e0[0], s2y = p->e1[1] - p->e0[1];
    int64 num = s2x * (p->p0[1] - p->e0[1]) - s2y * (p->p0[0] - p->e0[0]);
    D = - s2x * s1y + s1x * s2y;
    if (D < 0)
    {
      D = - D;
      num = - num;
    }
    const DyadicWide *wD = dyadic_wide_of_int64(ar, D);
    const DyadicWide *wnum = dyadic_wide_of_int64(ar, num);
    ge->U = dyadic_wide_add(ar, dyadic_wide_mul(ar,
      dyadic_wide_of_int64(ar, p->p0[0]), wD), dyadic_wide_mul(ar, wnum,
      dyadic_wide_of_int64(ar, s1x)));
    ge->W = dyadic_wide_add(ar, dyadic_wide_mul(ar,
      dyadic_wide_of_int64(ar, p->p0[1]), wD), dyadic_wide_mul(ar, wnum,
      dyadic_wide_of_int64(ar, s1y)));
  }
  int qg;
  ge->G = wide_of_decimal(ar, p->gnomonic, &qg);
  ge->GP = dyadic_wide_mul(ar, ge->G, P);
  ge->f1 = dyadic_wide_mul(ar, dyadic_wide_of_int64(ar, 2 * D),
    dyadic_wide_mul(ar, wide_pow(ar, 7, p->res / 2), wide_pow(ar, 10, qg)));
  if (p->substrate)
    ge->f1 = dyadic_wide_mul(ar, ge->f1, dyadic_wide_of_int64(ar, 3));
}

/* The azimuth of the first axis less the turn of the angle of the point,
 * enclosed: H3 turns the angle of the center of a Class III cell by
 * M_AP7_ROT_RADS before reading it from the axis (`_hex2dToVec3`) */
static WideInterval
gnomonic_axis(GnomonicExact *ge, int L, int K)
{
  WideInterval a = wide_interval_decimal(&ge->ar, ge->axis, L, K);
  if (ge->rotation)
    a = wide_interval_sub(&ge->ar, a,
      wide_interval_decimal(&ge->ar, ge->rotation, L, K));
  return a;
}

/**
 * @brief Enclose a vector of the direction of a point of a face at the scale
 * 2^-K (#GnomonicExact), scaled exactly by a power of 2 so that its largest
 * component lies below 2; false where an enclosure does not fit the limbs
 */
static bool
gnomonic_vector(GnomonicExact *ge, int L, int K, WideInterval *v)
{
  DyadicWideArena *ar = &ge->ar;
  WideInterval s3, s7, nn, sa, ca;
  if (! wide_interval_sqrt(ar, wide_interval_of_int64(ar, 3), L, K, &s3) ||
      ! wide_interval_sqrt(ar, wide_interval_point(ge->NN), L, K, &nn) ||
      ! wide_interval_sincos_rad(ar, gnomonic_axis(ge, L, K), L, K, &sa,
        &ca))
    return false;
  nn = wide_interval_ldexp(ar, nn, ge->nn_e);
  if (ge->odd)
  {
    if (! wide_interval_sqrt(ar, wide_interval_of_int64(ar, 7), L, K, &s7))
      return false;
  }
  else
    s7 = wide_interval_of_int64(ar, 1);
  WideInterval U = wide_interval_point(ge->U);
  WideInterval W3 = wide_interval_mul(ar, wide_interval_point(ge->W), s3);
  WideInterval a = wide_interval_add(ar, wide_interval_mul(ar, ca, U),
    wide_interval_mul(ar, sa, W3));
  WideInterval b = wide_interval_sub(ar, wide_interval_mul(ar, sa, U),
    wide_interval_mul(ar, ca, W3));
  WideInterval t1 = wide_interval_mul(ar, wide_interval_point(ge->f1),
    wide_interval_mul(ar, s7, nn));
  WideInterval ta = wide_interval_mul(ar, wide_interval_point(ge->GP), a);
  WideInterval tb = wide_interval_mul(ar, wide_interval_point(ge->G), b);
  int emax = INT_MIN;
  for (int i = 0; i < 3; i++)
  {
    v[i] = wide_interval_add(ar, wide_interval_add(ar,
      wide_interval_mul(ar, t1, wide_interval_point(ge->C[i])),
      wide_interval_mul(ar, ta, wide_interval_point(ge->N[i]))),
      wide_interval_mul(ar, tb, wide_interval_point(ge->NC[i])));
    for (int k = 0; k < 2; k++)
    {
      double d = dyadic_wide_approx(k ? v[i].hi : v[i].lo);
      if (d != 0.0)
      {
        int e;
        (void) frexp(d, &e);
        emax = Max(emax, e);
      }
    }
  }
  if (emax == INT_MIN)
    return false;
  for (int i = 0; i < 3; i++)
    v[i] = wide_interval_ldexp(ar, v[i], - emax);
  return true;
}

/**
 * @brief Enclose the magnitude of the longitude, or where @p lat the
 * latitude, of a point of a face in radians at the scale 2^-K and return its
 * sign, or 0 where this precision does not decide it
 * @details The longitude is atan2(vy, vx) and the latitude
 * atan2(vz, sqrt(vx^2 + vy^2)), as `vec3ToLatLng` reads them; the magnitude
 * is atan2 of the magnitude of the first over the second
 * (#wide_interval_atan2)
 */
static int
gnomonic_angle_enclose(GnomonicExact *ge, bool lat, int L, int K,
  uint32_t *lo, uint32_t *hi)
{
  DyadicWideArena *ar = &ge->ar;
  DyadicWideMark mark = dyadic_wide_arena_mark(ar);
  int sign = 0;
  WideInterval v[3];
  if (gnomonic_vector(ge, L, K, v))
  {
    WideInterval y, x, r;
    bool ok = true;
    if (lat)
    {
      y = v[2];
      ok = wide_interval_sqrt(ar, wide_interval_dot2(ar, v[0], v[1], v[0],
        v[1]), L, K, &x);
    }
    else
    {
      y = v[1];
      x = v[0];
    }
    if (ok)
    {
      int sy = wide_interval_sign(y);
      if (sy == 1)
        sign = 1;
      else if (sy == -1)
      {
        sign = -1;
        y = wide_interval_neg(ar, y);
      }
    }
    if (sign != 0 && (! wide_interval_atan2(ar, y, x, L, K, &r) ||
        fix_of_wide(r.lo, K, false, lo, L) == 2 ||
        fix_of_wide(r.hi, K, true, hi, L) == 2))
      sign = 0;
  }
  dyadic_wide_arena_release(ar, mark);
  return sign;
}

/** @brief The degrees of an angle atan2(sqrt(s), c) in [0, 180], or 90 less
 * it, or of the latitude atan(sinh(pi r)) of a Web Mercator row, or of the
 * longitude or latitude of a point of a face of a gnomonic grid, or the
 * angle atan2(p, w) of the root w of the foot of a point on an ellipsoid,
 * and an enclosure of their magnitude, the twin of #TrigProduct */
typedef struct
{
  const DyadicWide *s, *c;   /**< The angle atan2(sqrt(s), c) */
  bool root;                /**< The angle is atan2(s, c) */
  bool mercator;            /**< The angle is atan(sinh(pi r)), not s and c */
  GnomonicExact *gnomonic;  /**< The angle of a point of a face, not s and c */
  EcefFoot *ecef;           /**< The angle of a foot, not s and c */
  bool lat;                 /**< The latitude of that point, not its longitude */
  double r;                 /**< The row of a Mercator angle, 0 < r <= 1 */
  bool complement;          /**< The degrees are 90 less the angle */
  int sign;                 /**< Sign of the degrees, -1 or 1 */
  int bits;                 /**< Precision of the enclosure */
  int exp;                  /**< Weight of the lowest bit of the bounds */
  int n64;                  /**< Number of 64-bit limbs of each bound */
  uint64 *lo64, *hi64;      /**< The bounds of the magnitude */
} DegreeAngle;

/**
 * @brief Enclose e^x at the scale 2^-K in [lo, hi], x in [0, 4) given by its
 * enclosure [xlo, xhi], K a multiple of 32
 * @details e^x is (e^(x/8))^8: x/8 lies below 1/2, where every term of the
 * Taylor series 1 + u + u^2/2! + ... is positive and the terms from the k-th
 * on sum to less than twice the k-th, so the sum stops at a term of at most
 * one unit and adds two units above; each term is read rounded down for
 * @p lo and up for @p hi, and so are the three squarings, as e^x increases
 * with x
 */
static void
fix_exp_enclose(const uint32_t *xlo, const uint32_t *xhi, uint32_t *lo,
  uint32_t *hi, int L, int K)
{
  uint32_t *ulo = palloc(L * sizeof(uint32_t));
  uint32_t *uhi = palloc(L * sizeof(uint32_t));
  uint32_t *tlo = palloc(L * sizeof(uint32_t));
  uint32_t *thi = palloc(L * sizeof(uint32_t));
  fix_shift_right(xlo, 3, ulo, L, false);
  fix_shift_right(xhi, 3, uhi, L, true);
  fix_set_pow2(tlo, L, K);
  fix_set_pow2(thi, L, K);
  memcpy(lo, tlo, L * sizeof(uint32_t));
  memcpy(hi, thi, L * sizeof(uint32_t));
  for (uint32_t k = 1; ; k++)
  {
    fix_mul(tlo, ulo, tlo, L, K, false);
    fix_div_small(tlo, k, tlo, L, false);
    fix_mul(thi, uhi, thi, L, K, true);
    fix_div_small(thi, k, thi, L, true);
    if (fix_top_bit(thi, L) <= 0)
    {
      /* The rest, this term included, is below two units */
      fix_set_pow2(tlo, L, 1);
      fix_add(hi, tlo, hi, L);
      break;
    }
    fix_add(lo, tlo, lo, L);
    fix_add(hi, thi, hi, L);
  }
  for (int i = 0; i < 3; i++)
  {
    fix_mul(lo, lo, lo, L, K, false);
    fix_mul(hi, hi, hi, L, K, true);
  }
  pfree(ulo); pfree(uhi); pfree(tlo); pfree(thi);
}

/**
 * @brief Enclose the latitude atan(sinh(pi r)) in radians of the row @p r of
 * the Web Mercator grid, 0 < r <= 1, at the scale 2^-K in [lo, hi]
 * @details The latitude is the Gudermannian 2 atan(e^t) - pi/2 of
 * t = pi r, which increases with t: t is read from the enclosure of pi and
 * the exact double @p r, e^t is enclosed by #fix_exp_enclose and its
 * arctangent by #fix_atan2_bound, every bound rounded outward
 */
static void
fix_mercator_enclose(double r, uint32_t *lo, uint32_t *hi, int L, int K)
{
  uint32_t *tlo = palloc(L * sizeof(uint32_t));
  uint32_t *thi = palloc(L * sizeof(uint32_t));
  uint32_t *elo = palloc(L * sizeof(uint32_t));
  uint32_t *ehi = palloc(L * sizeof(uint32_t));
  uint32_t *one = palloc(L * sizeof(uint32_t));
  /* r = m 2^e exactly, m an integer of 53 bits, and e < 0 as r <= 1 */
  int e;
  double frac = frexp(r, &e);
  uint64_t m = (uint64_t) ldexp(frac, 53);
  e -= 53;
  assert(e < 0);
  fix_pi(tlo, thi, L, K);
  fix_mul_u64(tlo, m, L);
  fix_mul_u64(thi, m, L);
  fix_shift_right(tlo, - e, tlo, L, false);
  fix_shift_right(thi, - e, thi, L, true);
  fix_exp_enclose(tlo, thi, elo, ehi, L, K);
  /* atan(e^t), then twice it less pi/2, pi/2 at the scale 2^-K being pi at
   * the scale 2^-(K-1) */
  fix_set_pow2(one, L, K);
  fix_atan2_bound(elo, one, tlo, L, K, false);
  fix_atan2_bound(ehi, one, thi, L, K, true);
  fix_mul_small(tlo, 2, tlo, L);
  fix_mul_small(thi, 2, thi, L);
  fix_pi(elo, ehi, L, K - 1);
  fix_sub_clamp(tlo, ehi, lo, L);
  fix_sub_clamp(thi, elo, hi, L);
  pfree(tlo); pfree(thi); pfree(elo); pfree(ehi); pfree(one);
}

/**
 * @brief Enclose atan2(p, w) at the scale 2^-K in [lo, hi], w the root of
 * the foot @p f, p^2 its exact x^2 + y^2, the twin of #fix_mercator_enclose
 * @details The bracket [w_lo, w_hi] of the root is narrowed
 * (#ecef_foot_narrow) until its width is at most w_lo 2^-(K+4): the angle
 * moves by p / (p^2 + w^2) <= 1 / (2 w) per unit of w, so by at most
 * 2^-(K+5) across it. The angle decreases in w, so its lower bound is that
 * of w_hi and its upper bound that of w_lo (#fix_atan2_enclose_root).
 */
static void
fix_ecef_enclose(EcefFoot *f, uint32_t *lo, uint32_t *hi, int L, int K)
{
  DyadicWideArena *ar = f->ar;
  while (true)
  {
    DyadicWideMark mark = dyadic_wide_arena_mark(ar);
    const DyadicWide *d = dyadic_wide_add_signed(ar, f->hi, 1, f->lo, -1);
    const DyadicWide *t = dyadic_wide_scaled(ar, f->lo, - (K + 4));
    bool narrow = dyadic_wide_cmp(d, t) <= 0;
    dyadic_wide_arena_release(ar, mark);
    if (narrow)
      break;
    ecef_foot_narrow(f);
  }
  uint32_t *other = palloc(L * sizeof(uint32_t));
  fix_atan2_enclose_root(f->p2, false, f->hi, lo, other, L, K);
  fix_atan2_enclose_root(f->p2, false, f->lo, other, hi, L, K);
  pfree(other);
}

/**
 * @brief Enclose the magnitude of the degrees of an angle at a precision of
 * @p bits, the twin of #trig_product_enclose
 * @details The angle in radians is enclosed by #fix_atan2_enclose_root, or
 * for the latitude of a Mercator row by #fix_mercator_enclose, and
 * its degrees are the radians times 180 over pi, each bound multiplied by
 * the bound of 180 / pi of #DEG_TABLE that moves it outward, or, beyond the
 * table, divided by the bound of pi (#fix_pi) that does
 */
static void
degree_angle_enclose(DegreeAngle *p, int bits)
{
  /* The divisions by pi shift by K bits, so the limbs hold twice K, as the
   * enclosures of #geodetic_arc_fraction_cmp size them */
  int K = ((bits + 31) / 32) * 32 + 32;
  int L = (2 * K + 192) / 32;
  uint32_t *tlo = palloc(L * sizeof(uint32_t));
  uint32_t *thi = palloc(L * sizeof(uint32_t));
  uint32_t *plo = palloc(L * sizeof(uint32_t));
  uint32_t *phi = palloc(L * sizeof(uint32_t));
  uint32_t *dlo = palloc(L * sizeof(uint32_t));
  uint32_t *dhi = palloc(L * sizeof(uint32_t));
  if (p->gnomonic)
  {
    /* A precision leaving the sign undecided gives the widest enclosure,
     * [0, pi], which the side reads as undecided and raises */
    if (gnomonic_angle_enclose(p->gnomonic, p->lat, L, K, tlo, thi) !=
        p->sign)
    {
      memset(tlo, 0, L * sizeof(uint32_t));
      fix_pi(plo, thi, L, K);
    }
  }
  else if (p->mercator)
    fix_mercator_enclose(p->r, tlo, thi, L, K);
  else if (p->ecef)
    fix_ecef_enclose(p->ecef, tlo, thi, L, K);
  else
    fix_atan2_enclose_root(p->s, p->root, p->c, tlo, thi, L, K);
  if (K <= DEG_TABLE_BITS)
  {
    /* 180 / pi at the scale 2^-K: the table shifted down, the floor of a
     * floor being the floor, below it, and that floor plus one above it */
    int n = DEG_TABLE_BITS / 32 + 1;
    uint32_t *t = palloc0(Max(L, n) * sizeof(uint32_t));
    memcpy(t, DEG_TABLE, n * sizeof(uint32_t));
    fix_shift_right(t, DEG_TABLE_BITS - K, t, Max(L, n), false);
    memcpy(plo, t, L * sizeof(uint32_t));
    pfree(t);
    memcpy(phi, plo, L * sizeof(uint32_t));
    fix_increment(phi, L);
    fix_mul(tlo, plo, dlo, L, K, false);
    fix_mul(thi, phi, dhi, L, K, true);
  }
  else
  {
    fix_pi(plo, phi, L, K);
    fix_mul_small(tlo, 180, tlo, L);
    fix_mul_small(thi, 180, thi, L);
    fix_div_shift(tlo, K, phi, dlo, L, false);
    fix_div_shift(thi, K, plo, dhi, L, true);
  }
  if (p->complement)
  {
    /* 90 - d: its lower bound from the upper one of d, and conversely */
    uint32_t *n = palloc(L * sizeof(uint32_t));
    fix_set_pow2(n, L, K);
    fix_mul_small(n, 90, n, L);
    fix_sub_clamp(n, dhi, tlo, L);
    fix_sub_clamp(n, dlo, thi, L);
    memcpy(dlo, tlo, L * sizeof(uint32_t));
    memcpy(dhi, thi, L * sizeof(uint32_t));
    pfree(n);
  }
  int n64 = (L + 1) / 2;
  if (p->lo64)
  {
    pfree(p->lo64);
    pfree(p->hi64);
  }
  p->lo64 = palloc0(n64 * sizeof(uint64));
  p->hi64 = palloc0(n64 * sizeof(uint64));
  for (int i = 0; i < L; i++)
  {
    p->lo64[i / 2] |= (uint64) dlo[i] << (32 * (i % 2));
    p->hi64[i / 2] |= (uint64) dhi[i] << (32 * (i % 2));
  }
  pfree(tlo); pfree(thi); pfree(plo); pfree(phi); pfree(dlo); pfree(dhi);
  p->bits = bits;
  p->exp = - K;
  p->n64 = n64;
}

/**
 * @brief Return the sign of the degrees of an angle less @p mid, raising
 * the precision of their enclosure until it lies clear of @p mid, the twin
 * of #trig_side
 * @note The degrees of the angles that reach this test are irrational, the
 * rational ones being answered before, so they are never the dyadic @p mid
 */
static int
degree_angle_side(DyadicWideArena *ar, const DyadicWide *mid, const void *arg)
{
  DegreeAngle *p = *(DegreeAngle * const *) arg;
  while (true)
  {
    int clo = dyadic_wide_cmp_fixed(ar, mid, p->sign, p->lo64, p->n64, p->exp);
    int chi = dyadic_wide_cmp_fixed(ar, mid, p->sign, p->hi64, p->n64, p->exp);
    if (p->sign > 0)
    {
      if (clo < 0)
        return 1;
      if (chi > 0)
        return -1;
    }
    else
    {
      if (chi < 0)
        return 1;
      if (clo > 0)
        return -1;
    }
    if (p->bits >= TRIG_LAST_BITS)
    {
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "The nearest double of the degrees of an angle is undecided");
      return 0;
    }
    degree_angle_enclose(p, 2 * p->bits);
  }
}

/**
 * @brief Return the double nearest the degrees of an angle, @p approx its
 * estimate in doubles
 */
static double
degree_angle_nearest(DegreeAngle *p, double approx)
{
  degree_angle_enclose(p, TRIG_FIRST_BITS);
  DegreeAngle *pp = p;
  double result = nearest_double_exact(approx, degree_angle_side, &pp);
  pfree(p->lo64);
  pfree(p->hi64);
  return result;
}

/**
 * @brief Set @p deg to a bound on the degrees of atan2(sqrt(s), c) of exact
 * values, s >= 0 and c not both 0, for any magnitudes
 * @details The enclosure of #degree_angle_enclose at #TRIG_FIRST_BITS read as
 * a bounded pair of doubles, its two ends moved outward: the bound the
 * bounded pairs of #ddb_atan2_degrees_bound give, where the values lie
 * outside their range or their signs or sides are not decided there, as
 * #degree_angle_nearest rounds the same enclosure to a double
 */
void
atan2_degrees_bound_exact(const DyadicWide *s, const DyadicWide *c,
  DDBound *deg)
{
  DegreeAngle p;
  memset(&p, 0, sizeof(p));
  p.s = s;
  p.c = c;
  p.sign = 1;
  degree_angle_enclose(&p, TRIG_FIRST_BITS);
  /* Each end as an exact value, read as one double with its bound
   * (#dyadic_wide_of_fixed, #dyadic_wide_approx_bound) and moved outward by
   * that bound */
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  double elo, ehi;
  double lo = dyadic_wide_approx_bound(dyadic_wide_of_fixed(&ar, 1, p.lo64,
    p.n64, p.exp), &elo);
  double hi = dyadic_wide_approx_bound(dyadic_wide_of_fixed(&ar, 1, p.hi64,
    p.n64, p.exp), &ehi);
  dyadic_wide_arena_free(&ar);
  pfree(p.lo64);
  pfree(p.hi64);
  lo = fmax(0.0, lo - elo);
  hi += ehi;
  double mid = lo / 2.0 + hi / 2.0;
  *deg = (DDBound) {mid, 0.0, fmax(hi - mid, mid - lo) * (1.0 + 0x1p-50) +
    0x1p-1074};
}

/**
 * @brief Set @p deg to a bound on the degrees of atan2(sqrt(s), c) of exact
 * values, s >= 0 and c not both 0
 * @details The bounded pairs of doubles of #ddb_atan2_degrees_bound on
 * sqrt(s) and c where they hold the values (#ddb_of_wide, #ddb_sqrt), and
 * elsewhere the bound on the exact values (#atan2_degrees_bound_exact)
 */
void
atan2_degrees_bound(const DyadicWide *s, const DyadicWide *c, DDBound *deg)
{
  DDBound sd, rd, cd;
  if (! ddb_of_wide(s, &sd) || ! ddb_sqrt(sd, &rd) || ! ddb_of_wide(c, &cd) ||
      ! ddb_atan2_degrees_bound(rd, cd, deg))
    atan2_degrees_bound_exact(s, c, deg);
  return;
}

/* The double nearest the degrees of atan2(ay, x), signed by sign, ay > 0
 * and x exact, read by #nearest_double_exact on an enclosure of its degrees
 * (#degree_angle_enclose) with ay as its own square root, from guess: the
 * last tier of #vector_lon_nearest and #point_lon_nearest */
static double
lon_degrees_exact(const DyadicWide *ay, const DyadicWide *x, int sign,
  double guess)
{
  DegreeAngle p;
  memset(&p, 0, sizeof(p));
  p.s = ay;
  p.root = true;
  p.c = x;
  p.sign = sign;
  return degree_angle_nearest(&p, guess);
}

/**
 * @brief Return the double nearest the longitude in degrees of the vector of
 * integers @p v, read exactly, atan2(y, x) in (-180, 180]
 * @details The inverse of #lonlat_vector_nearest, with
 * #vector_lat_nearest. The degrees are rational exactly where Niven's
 * theorem allows, a tangent y / x of 0, 1 or -1, read on the integers; any
 * other is irrational: the double nearest it is read first in bounded pairs
 * of doubles (#ddb_vector_lon_nearest), and where their bound cannot tell,
 * by #nearest_double_exact on an enclosure of its degrees
 * (#degree_angle_enclose), atan2(|y|, x) read with |y| as its own square
 * root. A vector on the z axis answers 0.
 * @param[in] v Vector of three integers
 */
double
vector_lon_nearest(const int64 *v)
{
  int64 x = v[0], y = v[1];
  if (y == 0)
    return x < 0 ? 180.0 : 0.0;
  if (x == 0)
    return y > 0 ? 90.0 : -90.0;
  uint64 ay = int64_magnitude(y);
  if (int64_magnitude(x) == ay)
    return (x > 0 ? 45.0 : 135.0) * (y > 0 ? 1.0 : -1.0);
  /* Bounded pairs of doubles first, the enclosure where they cannot tell */
  double first;
  if (ddb_vector_lon_nearest(v, &first))
    return first;
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  double result = lon_degrees_exact(wide_of_magnitude(&ar, y),
    dyadic_wide_of_int64(&ar, x), y > 0 ? 1 : -1,
    atan2((double) y, (double) x) * (180.0 / M_PI));
  dyadic_wide_arena_free(&ar);
  return result;
}

/**
 * @brief Return the double nearest the longitude in degrees of the point of
 * doubles (@p x, @p y), read exactly, atan2(y, x) in (-180, 180]
 * @details The double sibling of #vector_lon_nearest, read in the same
 * tiers: the degrees are rational exactly where the tangent y / x is 0, 1 or
 * -1 (Niven), read on the exact doubles; any other is irrational, rounded in
 * bounded pairs of doubles (#ddb_point_lon_nearest) and, where their bound
 * cannot tell, by #nearest_double_exact on an enclosure of its degrees
 * (#degree_angle_enclose), atan2(|y|, x) read with |y| as its own square
 * root. A point on the z axis answers 0.
 * @param[in] x,y Coordinates, finite
 */
double
point_lon_nearest(double x, double y)
{
  assert(isfinite(x) && isfinite(y));
  if (y == 0.0)
    return x < 0.0 ? 180.0 : 0.0;
  if (x == 0.0)
    return y > 0.0 ? 90.0 : -90.0;
  if (fabs(x) == fabs(y))
    return (x > 0.0 ? 45.0 : 135.0) * (y > 0.0 ? 1.0 : -1.0);
  /* Bounded pairs of doubles first, the enclosure where they cannot tell */
  double first;
  if (ddb_point_lon_nearest(x, y, &first))
    return first;
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  double result = lon_degrees_exact(dyadic_wide_of_double(&ar, fabs(y)),
    dyadic_wide_of_double(&ar, x), y > 0.0 ? 1 : -1,
    atan2(y, x) * (180.0 / M_PI));
  dyadic_wide_arena_free(&ar);
  return result;
}

/**
 * @brief Return the double nearest the latitude in degrees of the vector of
 * integers @p v, read exactly, atan2(z, sqrt(x^2 + y^2)) in [-90, 90]
 * @details The inverse of #lonlat_vector_nearest, with
 * #vector_lon_nearest. The degrees are rational exactly where Niven's
 * theorem allows, a squared tangent z^2 / (x^2 + y^2) of 0, 1/3, 1 or 3,
 * read on the exact integers; any other is irrational and is rounded by
 * #nearest_double_exact on an enclosure of its degrees
 * (#degree_angle_enclose), 90 less the angle atan2(sqrt(x^2 + y^2), |z|).
 * Before both, bounded pairs of doubles answer wherever their bound places
 * the degrees inside the rounding cell of one double
 * (#ddb_vector_lat_nearest), a rational latitude, a double, included.
 * A zero vector answers 0.
 * @param[in] v Vector of three integers
 */
double
vector_lat_nearest(const int64 *v)
{
  int64 x = v[0], y = v[1], z = v[2];
  if (z == 0)
    return 0.0;
  double sz = z > 0 ? 1.0 : -1.0;
  if (x == 0 && y == 0)
    return 90.0 * sz;
  /* Bounded pairs of doubles first, the exact reading where they cannot
   * tell */
  double result;
  if (ddb_vector_lat_nearest(v, &result))
    return result;
  DyadicWideArena arena, *ar = &arena;
  dyadic_wide_arena_init(ar);
  DyadicWide *XY[2] = {dyadic_wide_of_int64(ar, x),
    dyadic_wide_of_int64(ar, y)};
  const DyadicWide *AZ = wide_of_magnitude(ar, z);
  const DyadicWide *ZZ = dyadic_wide_mul(ar, AZ, AZ);
  const DyadicWide *RR = wide_dot(ar, XY, XY, 2);
  const DyadicWide *three = dyadic_wide_of_int64(ar, 3);
  bool rational = true;
  if (dyadic_wide_cmp(ZZ, RR) == 0)
    result = 45.0 * sz;
  else if (dyadic_wide_cmp(ZZ, dyadic_wide_mul(ar, three, RR)) == 0)
    result = 60.0 * sz;
  else if (dyadic_wide_cmp(dyadic_wide_mul(ar, three, ZZ), RR) == 0)
    result = 30.0 * sz;
  else
    rational = false;
  if (! rational)
  {
    /* The angle is 90 less atan2(sqrt(x^2 + y^2), |z|) */
    DegreeAngle p;
    memset(&p, 0, sizeof(p));
    p.s = RR;
    p.c = AZ;
    p.complement = true;
    p.sign = z > 0 ? 1 : -1;
    double approx = atan2((double) z, sqrt((double) x * (double) x +
      (double) y * (double) y)) * (180.0 / M_PI);
    result = degree_angle_nearest(&p, approx);
  }
  dyadic_wide_arena_free(ar);
  return result;
}

/**
 * @brief Return the double nearest the latitude in degrees of the row @p r of
 * the Web Mercator grid, atan(sinh(pi r)) in degrees, -1 <= @p r <= 1
 * @details A row boundary y of a grid of n tiles a side, or its centroid
 * y + 1/2, is the row r = 1 - 2 y / n, a double exactly for the grids of
 * QUADBIN. The latitude is odd in r and irrational for every r but 0
 * (e^(pi r) is transcendental, Gelfond): bounded pairs of doubles answer
 * wherever their bound places it inside the rounding cell of one double
 * (#ddb_mercator_lat_nearest), and elsewhere it is rounded by
 * #nearest_double_exact on an enclosure of its degrees
 * (#degree_angle_enclose, #fix_mercator_enclose)
 * @param[in] r Row, -1 to 1
 */
double
mercator_lat_nearest(double r)
{
  if (isnan(r))
    return NAN;
  assert(fabs(r) <= 1.0);
  if (r == 0.0)
    return 0.0;
  double result;
  if (ddb_mercator_lat_nearest(r, &result))
    return result;
  DegreeAngle p;
  memset(&p, 0, sizeof(p));
  p.mercator = true;
  p.r = fabs(r);
  p.sign = r > 0 ? 1 : -1;
  return degree_angle_nearest(&p, atan(sinh(M_PI * r)) * (180.0 / M_PI));
}

/** @brief The foot of a point read for its height, for #ecef_h_side */
typedef struct
{
  EcefFoot *f;      /**< Foot, its bracket narrowed as the sides ask */
  const DyadicWide *e2;  /**< Squared eccentricity, > 0 */
  bool *undecided;  /**< Set where the finest bracket leaves a side open */
} EcefHeight;

/* The sign of d sqrt(s) / (e2 w) - mid, s, e2 and w > 0, d not 0: that of
 * d sqrt(s) - mid e2 w, read on the squares where both sides share a sign */
static int
ecef_h_corner_side(DyadicWideArena *ar, const DyadicWide *d,
  const DyadicWide *s, const DyadicWide *w, const DyadicWide *e2,
  const DyadicWide *mid)
{
  const DyadicWide *r = dyadic_wide_mul(ar, dyadic_wide_mul(ar, mid, e2), w);
  if (d->sign != r->sign)
    return d->sign > r->sign ? 1 : -1;
  int c = dyadic_wide_cmp(dyadic_wide_mul(ar, dyadic_wide_mul(ar, d, d), s),
    dyadic_wide_mul(ar, r, r));
  return d->sign > 0 ? c : - c;
}

/* The sign of h - mid, h = (|z| - k w) sqrt(p^2 + w^2) / (e^2 w) the height
 * of the foot (#ddb_ecef_h_nearest): over the bracket |z| - k w falls,
 * p^2 + w^2 rises and 1 / w falls, so the height lies between its values at
 * two corners of the bracket, which is narrowed (#ecef_foot_narrow) until
 * both lie on one side of mid, its exact root a bracket of no width */
static int
ecef_h_side(DyadicWideArena *ar, const DyadicWide *mid, const void *arg)
{
  const EcefHeight *q = (const EcefHeight *) arg;
  EcefFoot *f = q->f;
  for (int i = 0; i <= 4000; i++)
  {
    DyadicWideMark mark = dyadic_wide_arena_mark(ar);
    const DyadicWide *dlo = dyadic_wide_add_signed(ar, f->z, 1,
      dyadic_wide_mul(ar, f->k, f->hi), -1);
    const DyadicWide *dhi = dyadic_wide_add_signed(ar, f->z, 1,
      dyadic_wide_mul(ar, f->k, f->lo), -1);
    if (dlo->sign != 0 && dlo->sign == dhi->sign)
    {
      const DyadicWide *slo = dyadic_wide_add_signed(ar, f->p2, 1,
        dyadic_wide_mul(ar, f->lo, f->lo), 1);
      const DyadicWide *shi = dyadic_wide_add_signed(ar, f->p2, 1,
        dyadic_wide_mul(ar, f->hi, f->hi), 1);
      int sl, su;
      if (dlo->sign > 0)
      {
        sl = ecef_h_corner_side(ar, dlo, slo, f->hi, q->e2, mid);
        su = ecef_h_corner_side(ar, dhi, shi, f->lo, q->e2, mid);
      }
      else
      {
        sl = ecef_h_corner_side(ar, dlo, shi, f->lo, q->e2, mid);
        su = ecef_h_corner_side(ar, dhi, slo, f->hi, q->e2, mid);
      }
      dyadic_wide_arena_release(ar, mark);
      if (sl > 0)
        return 1;
      if (su < 0)
        return -1;
      if (sl == 0 && su == 0)
        return 0;
    }
    else
      dyadic_wide_arena_release(ar, mark);
    ecef_foot_narrow(f);
  }
  *q->undecided = true;
  return 1;
}

/** @brief A squared distance to the centre and a radius, for
 * #radial_h_side */
typedef struct
{
  const DyadicWide *s2, *a;
} RadialHeight;

/* The sign of sqrt(s2) - a - mid, that of s2 - (a + mid)^2 where
 * a + mid >= 0 */
static int
radial_h_side(DyadicWideArena *ar, const DyadicWide *mid, const void *arg)
{
  const RadialHeight *q = (const RadialHeight *) arg;
  const DyadicWide *t = dyadic_wide_add_signed(ar, q->a, 1, mid, 1);
  if (t->sign < 0)
    return 1;
  return dyadic_wide_cmp(q->s2, dyadic_wide_mul(ar, t, t));
}

/**
 * @brief Set @p lon, @p lat and @p h to the doubles nearest the geodetic
 * longitude and latitude in degrees and the height in metres of the point
 * (@p x, @p y, @p z), read exactly, over the ellipsoid of semi-major axis
 * @p a and squared eccentricity @p e2, 0 <= e2 < 1/2, and return true, or
 * raise an error and return false where two points of the ellipsoid are
 * nearest to it
 * @details The longitude is #point_lon_nearest, 0 on the axis. The foot of
 * the normal lies at the latitude atan2(w, p), w the root of the quartic of
 * #EcefFoot, unique: on the axis it is 90 or -90, on the equatorial plane 0
 * where p >= a e^2, and within a e^2 of the centre on that plane, or at the
 * centre, the two feet of either sign are equally near. Any other latitude
 * is irrational in degrees but at 0 and 90 (Niven), rounded in bounded pairs
 * of doubles (#ddb_ecef_lat_nearest) and, where their bound cannot tell, by
 * #nearest_double_exact on an enclosure of its degrees, 90 less
 * atan2(p, |w|) (#fix_ecef_enclose), the shape of #mercator_lat_nearest.
 * The height is that of #ddb_ecef_h_nearest on the same foot, p - a on the
 * equatorial plane and the distance to the centre less a over a sphere
 * (#ddb_radial_h_nearest), and, where their bound cannot tell, the double
 * #nearest_double_exact finds on the exact side of the height
 * (#ecef_h_side, #radial_h_side); a midpoint of two doubles that the bracket
 * halved 4000 times leaves on neither side raises an error. An error the
 * rounding of a degree raises is returned as false.
 * @param[in] x,y,z Coordinates, finite
 * @param[in] a,e2 Semi-major axis and squared eccentricity
 * @param[out] lon,lat,h Longitude and latitude in degrees, height in metres
 */
bool
ecef_geodetic_nearest(double x, double y, double z, double a, double e2,
  double *lon, double *lat, double *h)
{
  assert(isfinite(x) && isfinite(y) && isfinite(z));
  int last_errno = meos_errno_reset();
  bool axis = x == 0.0 && y == 0.0;
  *lon = axis ? 0.0 : point_lon_nearest(x, y);
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  EcefFoot f;
  ecef_foot_init(&ar, x, y, z, a, e2, &f);
  /* The squared distance to the centre where the height is radial */
  const DyadicWide *s2 = NULL;
  bool hok;
  if (z == 0.0)
  {
    bool ok = ! axis;
    /* The feet off the plane, w^2 = (a^2 e^4 - p^2) / (1 - e^2), meet it
     * at p = a e^2 */
    if (ok && e2 != 0.0)
      ok = dyadic_wide_cmp(f.p2, f.a2e4) >= 0;
    if (! ok)
    {
      dyadic_wide_arena_free(&ar);
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Two points of the ellipsoid are nearest the point (%.17g, %.17g, 0)",
        x, y);
      return false;
    }
    *lat = 0.0;
    s2 = f.p2;
    hok = ddb_radial_h_nearest(&ar, s2, a, h);
  }
  else
  {
    if (axis)
      *lat = z > 0.0 ? 90.0 : -90.0;
    else if (! ddb_ecef_lat_nearest(&f, x, y, z, a, e2, lat))
    {
      DegreeAngle p;
      memset(&p, 0, sizeof(p));
      p.ecef = &f;
      p.complement = true;
      p.sign = z > 0.0 ? 1 : -1;
      *lat = degree_angle_nearest(&p,
        atan2(z, hypot(x, y) * (1.0 - e2)) * (180.0 / M_PI));
    }
    if (e2 == 0.0)
    {
      /* Over a sphere the height is the distance to the centre less a */
      const DyadicWide *Z = dyadic_wide_of_double(&ar, z);
      s2 = dyadic_wide_add_signed(&ar, f.p2, 1, dyadic_wide_mul(&ar, Z, Z), 1);
      hok = ddb_radial_h_nearest(&ar, s2, a, h);
    }
    else
      hok = ddb_ecef_h_nearest(&f, z, a, e2, h);
  }
  bool undecided = false;
  if (! hok)
  {
    /* The height of the latitude found, the start of the search */
    double sl = sin(*lat * (M_PI / 180.0)), cl = cos(*lat * (M_PI / 180.0));
    double guess = hypot(x, y) * cl + z * sl - a * sqrt(1.0 - e2 * sl * sl);
    if (s2)
    {
      RadialHeight q = {s2, dyadic_wide_of_double(&ar, a)};
      *h = nearest_double_exact(guess, radial_h_side, &q);
    }
    else
    {
      EcefHeight q = {&f, dyadic_wide_of_double(&ar, e2), &undecided};
      *h = nearest_double_exact(guess, ecef_h_side, &q);
    }
  }
  dyadic_wide_arena_free(&ar);
  if (undecided)
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The nearest double of the height of the point (%.17g, %.17g, %.17g) "
      "is undecided", x, y, z);
    return false;
  }
  /* The rounding of a degree raises an error where its side stays open */
  if (meos_errno())
    return false;
  meos_errno_restore(last_errno);
  return true;
}

/** @brief A quotient of two exact values, for #rational_side */
typedef struct
{
  const DyadicWide *n, *d;
} RationalQuotient;

/* The sign of n / d - mid, d > 0, that of n - mid d */
static int
rational_side(DyadicWideArena *ar, const DyadicWide *mid, const void *arg)
{
  const RationalQuotient *q = (const RationalQuotient *) arg;
  return dyadic_wide_cmp(q->n, dyadic_wide_mul(ar, mid, q->d));
}

/**
 * @brief Return the double nearest the rational @p num / @p den, @p den > 0
 * @details The coordinate of an S2 corner on its cube face is such a
 * rational (decision D7 of the cell walks), rounded by
 * #nearest_double_exact on the exact sign of num - mid den
 */
double
rational_nearest(int64 num, int64 den)
{
  DyadicWideArena ar;
  dyadic_wide_arena_init(&ar);
  RationalQuotient q = { dyadic_wide_of_int64(&ar, num),
    dyadic_wide_of_int64(&ar, den) };
  double result = nearest_double_exact((double) num / (double) den,
    rational_side, &q);
  dyadic_wide_arena_free(&ar);
  return result;
}

/**
 * @brief Return in @p lon and @p lat the doubles nearest the degrees of the
 * longitude and the latitude of a point of a face of an icosahedral gnomonic
 * grid, the value H3's formula gives a vertex of a cell (decision D8 of the
 * cell walks), every constant read on its decimal literal
 * @details Bounded pairs of doubles answer each coordinate their bound
 * places inside the rounding cell of one double
 * (#ddb_gnomonic_face_point_nearest). Elsewhere the direction of the point
 * is enclosed exactly (#GnomonicExact, #gnomonic_vector) and its longitude
 * and latitude are rounded by #nearest_double_exact on an enclosure of their
 * degrees
 * (#degree_angle_enclose), the sign of each read first at the precision that
 * decides it. The degrees are irrational, so the rounding never meets a
 * midpoint between two doubles.
 * @param[in] p Point
 * @param[out] lon,lat Its longitude and latitude in degrees
 */
void
gnomonic_face_point_nearest(const GnomonicFacePoint *p, double *lon,
  double *lat)
{
  /* Bounded pairs of doubles first, the enclosure where they cannot tell,
   * as #vector_lon_nearest reads #ddb_vector_lon_nearest first */
  bool decided[2];
  ddb_gnomonic_face_point_nearest(p, lon, lat, decided);
  if (decided[0] && decided[1])
    return;
  GnomonicExact ge;
  gnomonic_exact_init(&ge, p);
  for (int k = 0; k < 2; k++)
  {
    if (decided[k])
      continue;
    DegreeAngle a;
    memset(&a, 0, sizeof(a));
    a.gnomonic = &ge;
    a.lat = (k == 1);
    /* The sign and an estimate of the degrees, at the first precision that
     * decides the sign */
    double approx = 0.0;
    for (int bits = TRIG_FIRST_BITS; bits <= TRIG_LAST_BITS && ! a.sign;
         bits *= 2)
    {
      int K = ((bits + 31) / 32) * 32 + 32;
      int L = (2 * K + 192) / 32;
      uint32_t *tlo = palloc(L * sizeof(uint32_t));
      uint32_t *thi = palloc(L * sizeof(uint32_t));
      a.sign = gnomonic_angle_enclose(&ge, a.lat, L, K, tlo, thi);
      if (a.sign)
      {
        DyadicWideMark mark = dyadic_wide_arena_mark(&ge.ar);
        approx = a.sign * dyadic_wide_approx(wide_interval_of_fixed(&ge.ar,
          tlo, L, K, 1)) * (180.0 / M_PI);
        dyadic_wide_arena_release(&ge.ar, mark);
      }
      pfree(tlo);
      pfree(thi);
    }
    if (! a.sign)
    {
      dyadic_wide_arena_free(&ge.ar);
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "The sign of a coordinate of a point of a gnomonic face is undecided");
      return;
    }
    double d = degree_angle_nearest(&a, approx);
    if (k == 0)
      *lon = d;
    else
      *lat = d;
  }
  dyadic_wide_arena_free(&ge.ar);
}
