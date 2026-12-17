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
 * @brief Mathematical operators (+, -, *, /) and functions (round, degrees,
 * ...) for temporal numbers
 */

/* C */
#include <assert.h>
#include <float.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/float.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/lifting.h"
#include "temporal/temporal.h"
#include "temporal/tinstant.h"
#include "temporal/tnumber_mathfuncs.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/geo_dyadic.h"

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>
#include <pg_int.h>

/*****************************************************************************
 * General functions on datums
 *****************************************************************************/

/* The magnitude, 2^450, below which the values of two float segments keep
 * every product of #tfloat_arithop_turnpt clear of overflow */
#define FLOATSEGM_PRODUCT_MAX 0x1p450

/* The operands of the derivative of the product of two float segments, for
 * #floatsegm_product_slope_half */
typedef struct
{
  ExactSum sums[6];   /**< Differences of the ends and the ends themselves */
  int64 d;            /**< Duration of the segments in microseconds */
} FloatsegmProduct;

/**
 * @brief Return the sign of the derivative of the product of two float
 * segments at an offset from their start, exactly, the sign
 * #linear_crossing_nearest reads
 * @details With the first segment from `x1` to `x2` and the second from `x3`
 * to `x4` over `d` microseconds, `a = x2 - x1` and `c = x4 - x3`, the
 * derivative of the product at the offset `x` times `d^2` is
 * `(a x3 + c x1)(d - x) + (a x4 + c x2) x`, a polynomial in the doubles and
 * in `x = m + half` and `d - x`, each an exact sum of two doubles
 * (#int64_half_split), whose sign #polynomial_sign_exact decides
 */
static int
floatsegm_product_slope_half(const void *ctx, int64 m, double half)
{
  const FloatsegmProduct *p = (const FloatsegmProduct *) ctx;
  ExactSum sums[8];
  memcpy(sums, p->sums, sizeof(p->sums));
  double t[2];
  int64_half_split(p->d - m, - half, &t[0], &t[1]);
  exact_sum_set(&sums[6], t, 2);
  int64_half_split(m, half, &t[0], &t[1]);
  exact_sum_set(&sums[7], t, 2);
  /* Sums 0 and 1 are a and c, 2 to 5 are x1 to x4, 6 is d - x and 7 is x */
  const PolyTerm terms[4] = {
    {.coef = 1.0, .deg = 3, .sum = {0, 4, 6}},
    {.coef = 1.0, .deg = 3, .sum = {1, 2, 6}},
    {.coef = 1.0, .deg = 3, .sum = {0, 5, 7}},
    {.coef = 1.0, .deg = 3, .sum = {1, 3, 7}}};
  return polynomial_sign_exact(sums, terms, 4);
}

/* The sign of a double, 0 for zero and for not a number */
#define DOUBLE_SIGN(v) (((v) > 0.0) - ((v) < 0.0))

/**
 * @brief Return 1 if the product of two temporal float segments has an
 * extremum strictly inside their period, dated in the output argument by the
 * microsecond nearest to it, 0 otherwise
 * @details With the first segment from `x1` to `x2` and the second from `x3`
 * to `x4`, `a = x2 - x1` and `c = x4 - x3`, the derivative of the product
 * moves linearly from `a x3 + c x1` at the start to `a x4 + c x2` at the end,
 * so the product has an extremum strictly inside where their signs are
 * opposite; where the four products have the sign of their factors in common
 * no arithmetic is needed. The filter of this function computes both in
 * doubles with an error bound, the sign being the exact one where the value
 * exceeds the bound and otherwise that of a cross product of the doubles
 * (#cross_product_sign), and the offset of the extremum with its bound,
 * which proves its nearest microsecond where it keeps the offset clear of the
 * middle of two microseconds (#offset_nearest_bounded); a nearest
 * microsecond on a bound means the extremum belongs to the bound, which
 * states its value. Elsewhere #linear_crossing_nearest dates it from the
 * exact sign of the derivative (#floatsegm_product_slope_half), a tie going
 * to the even timestamp. The extremum lies midway between the instants at
 * which the segments are zero, which also places the instant a quotient of
 * the two segments adds
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] param Additional parameter
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] tps Array of the instants found
 * @param[out] values Values of the function at the instants, which this
 * function does not write, NULL
 * @param[in] cap Number of instants @p tps holds
 * @note This function is called only when both sequences are linear, and
 * supposes that they are synchronized
 */
int
tfloat_arithop_turnpt(Datum start1, Datum end1, Datum start2, Datum end2,
  Datum param UNUSED, TimestampTz lower, TimestampTz upper,
  TimestampTz *tps, Datum *values UNUSED, int cap UNUSED)
{
  assert(! values);
  assert(lower < upper); assert(tps); assert(cap >= 2);
  double x1 = DatumGetFloat8(start1);
  double x2 = DatumGetFloat8(end1);
  double x3 = DatumGetFloat8(start2);
  double x4 = DatumGetFloat8(end2);
  /* A constant segment makes the product linear */
  if (x1 == x2 || x3 == x4)
    return 0;
  /* Each of a x3, c x1, a x4 and c x2 has the sign of its factors: where the
   * four agree, the derivative keeps that sign over the segment */
  int sa = (x2 > x1) ? 1 : -1, sc = (x4 > x3) ? 1 : -1;
  int s13 = sa * DOUBLE_SIGN(x3);
  if (s13 != 0 && s13 == sc * DOUBLE_SIGN(x1) &&
      s13 == sa * DOUBLE_SIGN(x4) && s13 == sc * DOUBLE_SIGN(x2))
    return 0;
  int64 d = upper - lower;

  /* The derivative at the start, a x3 + c x1, and at the end, a x4 + c x2,
   * in doubles. Below the magnitude FLOATSEGM_PRODUCT_MAX, which the negation
   * also refuses for not a number, as #point_motion_dwithin_filter refuses
   * its own, no product overflows, and each value differs from the exact one
   * by at most 3u + O(u^2) times the sum of the magnitudes of its two
   * products, u = 2^-53, bounded here by 4u, that is DBL_EPSILON / 2, plus
   * DDB_TINY for the products that underflow */
  double big = Max(Max(fabs(x1), fabs(x2)), Max(fabs(x3), fabs(x4)));
  bool bounded = (big <= FLOATSEGM_PRODUCT_MAX);
  double a = x2 - x1, c = x4 - x3;
  double s1 = a * x3, s2 = c * x1, e1 = a * x4, e2 = c * x2;
  double pstart = s1 + s2, pend = e1 + e2;
  double estart = (fabs(s1) + fabs(s2)) * (DBL_EPSILON / 2.0) + DDB_TINY;
  double eend = (fabs(e1) + fabs(e2)) * (DBL_EPSILON / 2.0) + DDB_TINY;
  /* Each sign is the exact one where the value exceeds its bound, and is
   * otherwise that of the cross product of (a, c) and (x3, -x1) or (x4, -x2)
   * of the doubles */
  bool fstart = bounded && fabs(pstart) > estart;
  bool fend = bounded && fabs(pend) > eend;
  int sstart = fstart ? DOUBLE_SIGN(pstart) :
    cross_product_sign(x1, x3, x2, x4, x1, 0.0, 0.0, x3);
  int send = fend ? DOUBLE_SIGN(pend) :
    cross_product_sign(x1, x3, x2, x4, x2, 0.0, 0.0, x4);
  if (sstart == 0 || sstart != - send)
    return 0;

  /* The offset of the extremum, d |a x3 + c x1| / (|a x3 + c x1| +
   * |a x4 + c x2|). Where both values are within their bounds of the exact
   * ones, whose sum t they leave within a quarter of itself, the quotient is
   * within 2 (estart + eend) / t of the exact one, and its three roundings
   * add 3u of it; the bound below takes 2.5 and 8u to cover its own
   * roundings. A negative bound states that none is known */
  double t = fabs(pstart) + fabs(pend);
  double x = (fabs(pstart) / t) * (double) d;
  double err = -1.0;
  if (fstart && fend && d < FLOATSEGM_FILTER_MAXD &&
      estart + eend <= 0.25 * t)
  {
    err = 2.5 * (double) d * ((estart + eend) / t) + 4.0 * DBL_EPSILON * x;
    int64 m;
    if (offset_nearest_bounded(x, err, d, &m))
    {
      if (m <= 0 || m >= d)
        return 0;
      tps[0] = lower + m;
      return 1;
    }
  }

  /* Elsewhere the exact sign of the derivative dates it */
  FloatsegmProduct prod;
  const double ta[2] = {x2, - x1}, tc[2] = {x4, - x3};
  exact_sum_set(&prod.sums[0], ta, 2);
  exact_sum_set(&prod.sums[1], tc, 2);
  exact_sum_set(&prod.sums[2], &x1, 1);
  exact_sum_set(&prod.sums[3], &x2, 1);
  exact_sum_set(&prod.sums[4], &x3, 1);
  exact_sum_set(&prod.sums[5], &x4, 1);
  prod.d = d;
  return linear_crossing_nearest(&floatsegm_product_slope_half, &prod,
    sstart, send, x, err, lower, upper, &tps[0]) ? 1 : 0;
}

/*****************************************************************************
 * Generic functions
 *****************************************************************************/

/**
 * @brief Generic arithmetic operator on a temporal number and a number
 * @param[in] temp Temporal number
 * @param[in] value Number
 * @param[in] oper Enumeration that states the arithmetic operator
 * @param[in] func Arithmetic function
 * @param[in] invert True if the base value is the first argument of the
 * function
 */
Temporal *
arithop_tnumber_number(const Temporal *temp, Datum value, TArithmetic oper,
  Datum (*func)(Datum, Datum, MeosType), bool invert)
{
  assert(tnumber_type(temp->temptype));
  MeosType basetype = temptype_basetype(temp->temptype);
  /* If division test whether the denominator is zero */
  if (oper == DIV)
  {
    if (invert)
    {
      if (ever_eq_temporal_base(temp, Float8GetDatum(0.0)))
      {
        meos_error(ERROR, MEOS_ERR_DIVISION_BY_ZERO, "Division by zero");
        return NULL;
      }
    }
    else
    {
      double d = datum_double(value, basetype);
      if (d == 0.0)
      {
        meos_error(ERROR, MEOS_ERR_DIVISION_BY_ZERO, "Division by zero");
        return NULL;
      }
    }
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) func;
  lfinfo.numparam = 1;
  lfinfo.param[0] = basetype;
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.argtype[1] = basetype;
  lfinfo.restype = temp->temptype;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.invert = invert;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal_base(temp, value, &lfinfo);
}

/**
 * @brief Generic arithmetic operator on two temporal numbers
 * @param[in] temp1,temp2 Temporal numbers
 * @param[in] oper Enumeration that states the arithmetic operator
 * @param[in] func Arithmetic function
 * @param[in] tpfunc Function determining the turning point
 */
Temporal *
arithop_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2,
  TArithmetic oper, Datum (*func)(Datum, Datum, MeosType), tpfunc_temp tpfunc)
{
  assert(tnumber_type(temp1->temptype));
  assert(temp1->temptype == temp2->temptype);
  bool linear1 = MEOS_FLAGS_LINEAR_INTERP(temp1->flags);
  bool linear2 = MEOS_FLAGS_LINEAR_INTERP(temp2->flags);

  /* If division test whether the denominator will ever be zero during
   * the common timespan */
  if (oper == DIV)
  {
    SpanSet *ss = temporal_time(temp1);
    Temporal *projtemp2 = temporal_restrict_tstzspanset(temp2, ss, REST_AT);
    if (! projtemp2)
    {
      pfree(ss);
      return NULL;
    }
    if (ever_eq_temporal_base(projtemp2, Float8GetDatum(0.0)))
    {
      pfree(projtemp2);
      pfree(ss);
      meos_error(ERROR, MEOS_ERR_DIVISION_BY_ZERO, "Division by zero");
      return NULL;
    }
    pfree(ss);
    pfree(projtemp2);
  }

  /* Fill the lifted structure */
  MeosType basetype = temptype_basetype(temp1->temptype);
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) func;
  lfinfo.numparam = 1;
  lfinfo.param[0] = basetype;
  lfinfo.argtype[0] = lfinfo.argtype[1] = temp1->temptype;
  lfinfo.restype = temp1->temptype;
  lfinfo.reslinear = linear1 || linear2;
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  lfinfo.tpfn_temp = (oper == MUL || oper == DIV) && linear1 && linear2 ?
    tpfunc : NULL;
  return tfunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the division of a big integer and a temporal big integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Div_number_tnumber()
 */
Temporal *
div_bigint_tbigint(int64 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), DIV, &datum_div,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal division of an integer and a temporal integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Div_number_tnumber()
 */
Temporal *
div_int_tint(int32 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), DIV, &datum_div,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal division of a float and a temporal float
 * @param[in] d Value
 * @param[in] temp Temporal value
 * @csqlfn #Div_number_tnumber()
 */
Temporal *
div_float_tfloat(double d, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), DIV, &datum_div,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the division of a temporal big integer and a big integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Div_tnumber_number()
 */
Temporal *
div_tbigint_bigint(const Temporal *temp, int64 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), DIV, &datum_div,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal division of a temporal integer and an integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Div_tnumber_number()
 */
Temporal *
div_tint_int(const Temporal *temp, int32 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), DIV, &datum_div,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal division of a temporal float and a float
 * @param[in] temp Temporal value
 * @param[in] d Value
 * @csqlfn #Div_tnumber_number()
 */
Temporal *
div_tfloat_float(const Temporal *temp, double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), DIV, &datum_div,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal division of the temporal numbers
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Div_tnumber_tnumber()
 */
Temporal *
div_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_tnumber(temp1, temp2))
    return NULL;
  MeosType basetype = temptype_basetype(temp1->temptype);
  assert(basetype == T_INT4 || basetype == T_INT8 || basetype == T_FLOAT8);
  return arithop_tnumber_tnumber(temp1, temp2, DIV, &datum_div,
    (basetype == T_INT4) ? NULL : &tfloat_arithop_turnpt);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the multiplication of a big integer and a temporal big integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Mul_number_tnumber()
 */
Temporal *
mul_bigint_tbigint(int64 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), MUL, &datum_mul,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal multiplication of an integer and a temporal
 * integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Mul_number_tnumber()
 */
Temporal *
mul_int_tint(int32 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), MUL, &datum_mul,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal multiplication of a float and a temporal float
 * @param[in] d Value
 * @param[in] temp Temporal value
 * @csqlfn #Mul_number_tnumber()
 */
Temporal *
mul_float_tfloat(double d, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), MUL, &datum_mul,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the multiplication of a temporal big integer and a big integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Mul_tnumber_number()
 */
Temporal *
mul_tbigint_bigint(const Temporal *temp, int64 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), MUL, &datum_mul,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal multiplication of a temporal integer and an
 * integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Mul_tnumber_number()
 */
Temporal *
mul_tint_int(const Temporal *temp, int32 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), MUL, &datum_mul,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal multiplication of a temporal float and a float
 * @param[in] temp Temporal value
 * @param[in] d Value
 * @csqlfn #Mul_tnumber_number()
 */
Temporal *
mul_tfloat_float(const Temporal *temp, double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), MUL, &datum_mul,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal multiplication of the temporal numbers
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Mul_tnumber_tnumber()
 */
Temporal *
mul_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_tnumber(temp1, temp2))
    return NULL;
  MeosType basetype = temptype_basetype(temp1->temptype);
  assert(basetype == T_INT4 || basetype == T_INT8 || basetype == T_FLOAT8);
  return arithop_tnumber_tnumber(temp1, temp2, MUL, &datum_mul,
    (basetype == T_INT4) ? NULL : &tfloat_arithop_turnpt);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the subtraction of a big integer and a temporal big integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Sub_number_tnumber()
 */
Temporal *
sub_bigint_tbigint(int64 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), SUB, &datum_sub,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal subtraction of an integer and a temporal integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Sub_number_tnumber()
 */
Temporal *
sub_int_tint(int32 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), SUB, &datum_sub,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal subtraction of a float and a temporal float
 * @param[in] d Value
 * @param[in] temp Temporal value
 * @csqlfn #Sub_number_tnumber()
 */
Temporal *
sub_float_tfloat(double d, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), SUB, &datum_sub,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the subtraction of a temporal big integer and a big integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Sub_tnumber_number()
 */
Temporal *
sub_tbigint_bigint(const Temporal *temp, int64 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), SUB, &datum_sub,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal subtraction of a temporal integer and an integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Sub_tnumber_number()
 */
Temporal *
sub_tint_int(const Temporal *temp, int32 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), SUB, &datum_sub,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal subtraction of a temporal float and a float
 * @param[in] temp Temporal value
 * @param[in] d Value
 * @csqlfn #Sub_tnumber_number()
 */
Temporal *
sub_tfloat_float(const Temporal *temp, double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), SUB, &datum_sub,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal subtraction of the temporal numbers
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Sub_tnumber_tnumber()
 */
Temporal *
sub_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_tnumber(temp1, temp2))
    return NULL;
  return arithop_tnumber_tnumber(temp1, temp2, SUB, &datum_sub, NULL);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the addition of a big integer and a temporal big integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Add_number_tnumber()
 */
Temporal *
add_bigint_tbigint(int64 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), ADD, &datum_add,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal addition of an integer and a temporal integer
 * @param[in] i Value
 * @param[in] temp Temporal value
 * @csqlfn #Add_number_tnumber()
 */
Temporal *
add_int_tint(int32 i, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), ADD, &datum_add,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal addition of a float and a temporal float
 * @param[in] d Value
 * @param[in] temp Temporal value
 * @csqlfn #Add_number_tnumber()
 */
Temporal *
add_float_tfloat(double d, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), ADD, &datum_add,
    INVERT);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the addition of a temporal big integer and a big integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Add_tnumber_number()
 */
Temporal *
add_tbigint_bigint(const Temporal *temp, int64 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return arithop_tnumber_number(temp, Int64GetDatum(i), ADD, &datum_add,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal addition of a temporal integer and an integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Add_tnumber_number()
 */
Temporal *
add_tint_int(const Temporal *temp, int32 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL);
  return arithop_tnumber_number(temp, Int32GetDatum(i), ADD, &datum_add,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal addition of a temporal float and a float
 * @param[in] temp Temporal value
 * @param[in] d Value
 * @csqlfn #Add_tnumber_number()
 */
Temporal *
add_tfloat_float(const Temporal *temp, double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  if (! ensure_finite(d))
    return NULL;
  return arithop_tnumber_number(temp, Float8GetDatum(d), ADD, &datum_add,
    INVERT_NO);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the temporal addition of the temporal numbers
 * @param[in] temp1,temp2 Temporal values
 * @csqlfn #Add_tnumber_tnumber()
 */
Temporal *
add_tnumber_tnumber(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_temporal(temp1, temp2))
    return NULL;
  return arithop_tnumber_tnumber(temp1, temp2, ADD, &datum_add, NULL);
}

/*****************************************************************************
 * Absolute value
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the absolute value of a temporal number instant
 * @param[in] inst Temporal instant
 * @csqlfn #Tnumber_abs()
 */
TInstant *
tnumberinst_abs(const TInstant *inst)
{
  assert(inst); assert(tnumber_type(inst->temptype));
  MeosType basetype = temptype_basetype(inst->temptype);
  assert(tnumber_basetype(basetype));
  Datum value = tinstant_value_p(inst);
  Datum absvalue;
  /* The most negative value of a two's complement integer has no positive
   * counterpart, which is why PostgreSQL's own abs reports it out of range */
  if (basetype == T_INT4)
  {
    int32 i = DatumGetInt32(value);
    if (i == PG_INT32_MIN)
    {
      meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE, "Integer out of range");
      return NULL;
    }
    absvalue = Int32GetDatum(abs(i));
  }
  else if (basetype == T_INT8)
  {
    int64 i = DatumGetInt64(value);
    if (i == PG_INT64_MIN)
    {
      meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE, "Bigint out of range");
      return NULL;
    }
    absvalue = Int64GetDatum(llabs(i));
  }
  else /* basetype == T_FLOAT8 */
    absvalue = Float8GetDatum(fabs(DatumGetFloat8(value)));
  return tinstant_make(absvalue, inst->temptype, inst->t);
}

/**
 * @brief Return the absolute value of a temporal number sequence
 */
static TSequence *
tnumberseq_iter_abs(const TSequence *seq)
{
  assert(seq); assert(tnumber_type(seq->temptype));
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    instants[i] = tnumberinst_abs(TSEQUENCE_INST_N(seq, i));
    /* An instant whose absolute value the type cannot represent reports the
     * range error and answers NULL, which an error handler installed by a
     * MEOS program returns through, so the instants built here are released */
    if (! instants[i])
    {
      pfree_array((void **) instants, i);
      return NULL;
    }
  }
  return tsequence_make_free(instants, seq->count,
    seq->period.lower_inc, seq->period.upper_inc, interp, NORMALIZE);
}

/**
 * @brief Return the absolute value of a temporal number sequence
 */
static TSequence *
tnumberseq_linear_abs(const TSequence *seq)
{
  assert(seq);
  /* A temporal number with linear interpolation is a temporal float, whose
   * doubles are read once per instant, the end value of a segment being the
   * start value of the next */
  assert(seq->temptype == T_TFLOAT);
  const TInstant *inst1;

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    inst1 = TSEQUENCE_INST_N(seq, 0);
    return tinstant_to_tsequence_free(tnumberinst_abs(inst1), LINEAR);
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count * 2);
  inst1 = TSEQUENCE_INST_N(seq, 0);
  instants[0] = tnumberinst_abs(inst1);
  double dvalue1 = DatumGetFloat8(tinstant_value_p(inst1));
  int ninsts = 1;
  Datum dzero = Float8GetDatum(0.0);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    double dvalue2 = DatumGetFloat8(tinstant_value_p(inst2));
    /* Add the instant dating the crossing of zero strictly inside the
     * segment, read by the filter of #tfloatsegm_crossing where it tells */
    if ((dvalue1 < 0 && dvalue2 > 0) || (dvalue1 > 0 && dvalue2 < 0))
    {
      int64 m;
      TimestampTz t;
      if (floatsegm_crossing_filter(dvalue1, dvalue2, 0.0, 0.0,
          inst2->t - inst1->t, &m))
        instants[ninsts++] = tinstant_make(dzero, seq->temptype,
          inst1->t + m);
      else if (tfloatsegm_crossing(dvalue1, dvalue2, 0.0, inst1->t, inst2->t,
          &t))
        instants[ninsts++] = tinstant_make(dzero, seq->temptype, t);
    }
    instants[ninsts++] = tnumberinst_abs(inst2);
    inst1 = inst2;
    dvalue1 = dvalue2;
  }
  /* We are sure that ninsts > 0 */
  return tsequence_make_free(instants, ninsts, seq->period.lower_inc,
    seq->period.upper_inc, LINEAR, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the absolute value of a temporal number sequence
 * @param[in] seq Temporal sequence
 * @csqlfn #Tnumber_abs()
 */
TSequence *
tnumberseq_abs(const TSequence *seq)
{
  assert(seq); assert(tnumber_type(seq->temptype));
  return MEOS_FLAGS_LINEAR_INTERP(seq->flags) ?
    tnumberseq_linear_abs(seq) : tnumberseq_iter_abs(seq);
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the absolute value of a temporal number sequence set
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tnumber_abs()
 */
TSequenceSet *
tnumberseqset_abs(const TSequenceSet *ss)
{
  assert(ss); assert(tnumber_type(ss->temptype));
  bool linear = MEOS_FLAGS_LINEAR_INTERP(ss->flags);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    sequences[i] = linear ?
      tnumberseq_linear_abs(seq) : tnumberseq_iter_abs(seq);
    if (! sequences[i])
    {
      pfree_array((void **) sequences, i);
      return NULL;
    }
  }
  return tsequenceset_make_free(sequences, ss->count, NORMALIZE);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the absolute value of a temporal number
 * @param[in] temp Temporal value
 * @csqlfn #Tnumber_abs()
 */
Temporal *
tnumber_abs(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tnumberinst_abs((TInstant *) temp);
    case TSEQUENCE:
      return (Temporal *) tnumberseq_abs((TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) tnumberseqset_abs((TSequenceSet *) temp);
  }
}

/*****************************************************************************
 * Delta value
 *****************************************************************************/

/**
 * @brief Return the delta value of two numbers
 * @details The difference of two numbers can exceed the largest one, which
 * raises an error, as PostgreSQL does and as #datum_sub does
 */
static Datum
delta_value(Datum value1, Datum value2, MeosType basetype)
{
  assert(basetype == T_INT4 || basetype == T_INT8 || basetype == T_FLOAT8);
  if (basetype == T_INT4)
    return Int32GetDatum(minus_int32_int32(DatumGetInt32(value2),
      DatumGetInt32(value1)));
  else if (basetype == T_INT8)
    return Int64GetDatum(minus_int64_int64(DatumGetInt64(value2),
      DatumGetInt64(value1)));
  /* basetype == T_FLOAT8: the difference of two finite floats can exceed the
   * largest one */
  double result = DatumGetFloat8(value2) - DatumGetFloat8(value1);
  ensure_finite_result(result);
  return Float8GetDatum(result);
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the delta value of a temporal number sequence
 */
TSequence *
tnumberseq_delta_value(const TSequence *seq)
{
  assert(seq); assert(tnumber_type(seq->temptype));
  /* Instantaneous sequence */
  if (seq->count == 1)
    return NULL;

  /* General case */
  /* We are sure that there are at least 2 instants */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  Datum value1 = tinstant_value_p(inst1);
  MeosType basetype = temptype_basetype(seq->temptype);
  Datum delta = 0; /* make compiler quiet */
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    Datum value2 = tinstant_value_p(inst2);
    delta = delta_value(value1, value2, basetype);
    instants[i - 1] = tinstant_make(delta, seq->temptype, inst1->t);
    inst1 = inst2;
    value1 = value2;
  }
  instants[seq->count - 1] = tinstant_make(delta, seq->temptype, inst1->t);
  /* Resulting sequence has discrete or step interpolation */
  interpType interp = MEOS_FLAGS_DISCRETE_INTERP(seq->flags) ? DISCRETE : STEP;
  return tsequence_make_free(instants, seq->count, seq->period.lower_inc,
    interp == DISCRETE ? true : false, interp, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the delta value of a temporal number sequence set
 * @param[in] ss Temporal sequence set
 */
TSequenceSet *
tnumberseqset_delta_value(const TSequenceSet *ss)
{
  assert(ss); assert(tnumber_type(ss->temptype));
  TSequence *delta;
  /* Singleton sequence set */
  if (ss->count == 1)
  {
    delta = tnumberseq_delta_value(TSEQUENCESET_SEQ_N(ss, 0));
    return tsequence_to_tsequenceset_free(delta);
  }

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    delta = tnumberseq_delta_value(TSEQUENCESET_SEQ_N(ss, i));
    if (delta)
      sequences[nseqs++] = delta;
  }
  /* Resulting sequence set has step interpolation */
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the delta value of a temporal number
 * @param[in] temp Temporal value
 * @csqlfn #Tnumber_delta_value()
 */
Temporal *
tnumber_delta_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return NULL;
    case TSEQUENCE:
      return (Temporal *) tnumberseq_delta_value((TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) tnumberseqset_delta_value((TSequenceSet *) temp);
  }
}

/*****************************************************************************
 * Angular difference
 *****************************************************************************/

/**
 * @brief Return the angular difference, i.e., the smaller angle between the
 * two degree values
 */
static Datum
angular_difference(Datum degrees1, Datum degrees2)
{
  double diff = fabs(DatumGetFloat8(degrees1) - DatumGetFloat8(degrees2));
  if (diff > 180)
   diff = fabs(diff - 360);
  return Float8GetDatum(diff);
}

/**
 * @ingroup meos_base_float
 * @brief Return the angular difference, i.e., the smaller angle between the
 * two degree values
 * @param[in] degrees1,degrees2 Values
 * @errval DBL_MAX
 * @csqlfn #Float_angular_difference()
 */
double
float_angular_difference(double degrees1, double degrees2)
{
  if (! ensure_finite(degrees1) || ! ensure_finite(degrees2))
    return DBL_MAX;
  double result = DatumGetFloat8(angular_difference(Float8GetDatum(degrees1),
    Float8GetDatum(degrees2)));
  /* An infinite angle has no difference with another one */
  if (! ensure_finite_result(result))
    return DBL_MAX;
  return result;
}

/**
 * @brief Return the temporal angular difference of a temporal number
 */
static int
tnumberseq_angular_difference_iter(const TSequence *seq, TInstant **result)
{
  /* Instantaneous sequence */
  if (seq->count == 1)
    return 0;

  /* General case */
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  Datum value1 = tinstant_value_p(inst1);
  Datum angdiff = Float8GetDatum(0);
  int ninsts = 0;
  if (seq->period.lower_inc)
    result[ninsts++] = tinstant_make(angdiff, seq->temptype, inst1->t);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    Datum value2 = tinstant_value_p(inst2);
    angdiff = angular_difference(value1, value2);
    if (i != seq->count - 1 || seq->period.upper_inc)
      result[ninsts++] = tinstant_make(angdiff, seq->temptype, inst2->t);
    value1 = value2;
  }
  return ninsts;
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the temporal angular difference of a temporal number sequence
 * @param[in] seq Temporal sequence
 */
TSequence *
tnumberseq_angular_difference(const TSequence *seq)
{
  assert(seq);
  /* Instantaneous sequence */
  if (seq->count == 1)
    return NULL;

  /* General case */
  /* We are sure that there are at least 2 instants */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int ninsts = tnumberseq_angular_difference_iter(seq, instants);
  /* Resulting sequence has discrete interpolation */
  return tsequence_make_free(instants, ninsts, true, true, DISCRETE, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the angular difference of a temporal number sequence set
 * @param[in] ss Temporal sequence set
 */
TSequence *
tnumberseqset_angular_difference(const TSequenceSet *ss)
{
  assert(ss);
  /* Singleton sequence set */
  if (ss->count == 1)
    return tnumberseq_angular_difference(TSEQUENCESET_SEQ_N(ss, 0));

  /* General case */
  TInstant **instants = palloc(sizeof(TSequence *) * ss->totalcount);
  int ninsts = 0;
  for (int i = 0; i < ss->count; i++)
    ninsts += tnumberseq_angular_difference_iter(TSEQUENCESET_SEQ_N(ss, i),
      &instants[ninsts]);
  /* Resulting sequence has discrete interpolation */
  return tsequence_make_free(instants, ninsts, true, true, DISCRETE,
    NORMALIZE);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the angular difference of a temporal number
 * @param[in] temp Temporal value
 */
Temporal *
tnumber_angular_difference(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TNUMBER(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return NULL;
    case TSEQUENCE:
      return (Temporal *) tnumberseq_angular_difference((TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) tnumberseqset_angular_difference((TSequenceSet *) temp);
  }
}

/*****************************************************************************
 * Trend functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the trend of a temporal sequence number
 * @param[in] seq Temporal sequence number
 * @csqlfn #Tnumber_trend()
 */
TSequence *
tnumberseq_trend(const TSequence *seq)
{
  assert(seq); 

  /* Instantaneous sequence */
  if (seq->count == 1)
    return NULL;

  /* General case */
  MeosType basetype = temptype_basetype(seq->temptype);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  Datum value1 = tinstant_value_p(inst1);
  int trend = 0; /* make compiler quiet */
  for (int i = 0; i < seq->count - 1; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i + 1);
    Datum value2 = tinstant_value_p(inst2);
    trend = datum_cmp(value1, value2, basetype) * -1;
    instants[i] = tinstant_make(Int32GetDatum(trend), T_TINT, inst1->t);
    inst1 = inst2;
    value1 = value2;
  }
  instants[seq->count - 1] = tinstant_make(Int32GetDatum(trend),
    T_TINT, seq->period.upper);
  /* The resulting sequence has step interpolation */
  TSequence *result = tsequence_make(instants, seq->count,
    seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
  pfree_array((void **) instants, seq->count);
  return result;
}

/**
 * @ingroup meos_internal_temporal_math
 * @brief Return the trend of a temporal sequence set number
 * @param[in] ss Temporal sequence set
 * @csqlfn #Tnumber_trend()
 */
TSequenceSet *
tnumberseqset_trend(const TSequenceSet *ss)
{
  assert(ss);
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    if (seq->count > 1)
      sequences[nseqs++] = tnumberseq_trend(seq);
  }
  /* The resulting sequence set has step interpolation */
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the trend of a temporal number
 * @param[in] temp Temporal number
 * @see #tnumberseq_trend()
 * @see #tnumberseqset_trend()
 * @csqlfn #Tnumber_trend()
 */
Temporal *
tnumber_trend(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  /* trend is defined for both step and linear interpolation */
  VALIDATE_TNUMBER(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return NULL;
    case TSEQUENCE:
      return (Temporal *) tnumberseq_trend((TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) tnumberseqset_trend((TSequenceSet *) temp);
  }
}

/*****************************************************************************
 * Exponential functions
 *****************************************************************************/

/**
 * @brief Return the exponential of a double
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_exp(Datum d)
{
  return Float8GetDatum(float8_exp(DatumGetFloat8(d)));
}

/**
 * @brief Return 1 if the chord-error maximum of exp lies strictly inside a
 * linear segment, 0 otherwise
 * @details The maximum is sought strictly inside (@p lower, @p upper) on the
 * linear segment [start@lower, end@upper]. The function solves the
 * slope-matching equation
 * @p e^(x*) = (e^@p end - e^@p start) / (@p end - @p start)
 * for @p x*, the unique point where the slope of @p exp equals the chord
 * slope.  Inserting one instant there reduces the piecewise-linear
 * approximation error from first- to second-order in the segment width.
 * @pre The segment is not constant.
 */
static int
tfloat_exp_turnpt(Datum start, Datum end,
  TimestampTz lower, TimestampTz upper, TimestampTz *tps, int cap UNUSED)
{
  assert(lower < upper); assert(tps); assert(cap >= 2);
  double a = DatumGetFloat8(start);
  double b = DatumGetFloat8(end);
  if (a == b) return 0;
  /* Compute in IEEE-754 double (not long double): long double is 80-bit on
   * x86 but 128-bit on aarch64, so it makes the turning point platform-
   * dependent.  double is identical across platforms. */
  double duration = (double) (upper - lower);
  /* The slope is e^a * (e^d - 1) / d with d = b - a, so log(slope) - a is
   * log((e^d - 1) / d), which stays finite where e^a nears the largest
   * double. Where e^d - 1 exceeds the largest double it is
   * d + log1p(-e^-d) - log(d). Where d itself exceeds it, the fraction,
   * 1 - log(d) / d for d > 0 and log(-d) / -d for d < 0, lies within
   * MEOS_EPSILON of an end of the segment */
  double d = b - a;
  if (! isfinite(d))
    return 0;
  double e = expm1(d);
  double fraction = isfinite(e) ? log(e / d) / d :
    1.0 + (log1p(- exp(- d)) - log(d)) / d;
  if (fraction <= MEOS_EPSILON || fraction >= 1.0 - MEOS_EPSILON)
    return 0;
  tps[0] = lower + (TimestampTz) (duration * fraction);
  return 1;
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the exponential of a double
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_exp()
 */
Temporal *
tfloat_exp(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_exp;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.tpfn_unary = lfinfo.reslinear ? &tfloat_exp_turnpt : NULL;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************
 * Logarithm functions
 *****************************************************************************/

/**
 * @brief Return the natural logarithm of a double
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_ln(Datum d)
{
  return Float8GetDatum(float8_ln(DatumGetFloat8(d)));
}

/**
 * @brief Return 1 if the chord-error maximum of ln lies strictly inside
 * (@p lower, @p upper) on a linear segment, 0 otherwise
 * @details The linear segment is [start@lower, end@upper]. The slope-matching
 * point is the logarithmic mean
 * @p x* = (@p end - @p start) / ln(@p end / @p start), which always lies
 * strictly between @p start and @p end for unequal positive values; the
 * in-range guard is defensive against floating-point rounding.
 * @pre The segment is not constant; both endpoints are strictly positive.
 */
static int
tfloat_ln_turnpt(Datum start, Datum end,
  TimestampTz lower, TimestampTz upper, TimestampTz *tps, int cap UNUSED)
{
  assert(lower < upper); assert(tps); assert(cap >= 2);
  double a = DatumGetFloat8(start);
  double b = DatumGetFloat8(end);
  if (a == b) return 0;
  /* Compute in IEEE-754 double (not long double): long double is 80-bit on
   * x86 but 128-bit on aarch64, so it makes the turning point platform-
   * dependent.  double is identical across platforms. */
  double duration = (double) (upper - lower);
  double xstar = (b - a) / (log(b) - log(a));
  double fraction = (xstar - a) / (b - a);
  if (fraction <= MEOS_EPSILON || fraction >= 1.0 - MEOS_EPSILON)
    return 0;
  tps[0] = lower + (TimestampTz) (duration * fraction);
  return 1;
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the natural logarithm of a double
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_ln()
 */
Temporal *
tfloat_ln(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  /* Cannot compute logarithm of 0 or negative value */
  if (ever_le_temporal_base(temp, Float8GetDatum(0.0)))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot take logarithm of zero or a negative number");
    return NULL;
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_ln;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.tpfn_unary = lfinfo.reslinear ? &tfloat_ln_turnpt : NULL;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return the logarithm base 10 of a double
 * @param[in] d Value
 * @note Function used for lifting
 */
static Datum
datum_log10(Datum d)
{
  return Float8GetDatum(float8_log10(DatumGetFloat8(d)));
}

/**
 * @brief Return 1 if the chord-error maximum of log10 lies strictly inside
 * (@p lower, @p upper), 0 otherwise
 * @details log10(x) = ln(x)/ln(10); the constant factor cancels in the
 * slope-matching condition, so the turning-point fraction is identical to
 * #tfloat_ln_turnpt.
 */
static int
tfloat_log10_turnpt(Datum start, Datum end,
  TimestampTz lower, TimestampTz upper, TimestampTz *tps, int cap)
{
  return tfloat_ln_turnpt(start, end, lower, upper, tps, cap);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the base 10 logarithm of a double
 * @param[in] temp Temporal value
 * @csqlfn #Tfloat_log10()
 */
Temporal *
tfloat_log10(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  /* Cannot compute logarithm of 0 or negative value */
  if (ever_le_temporal_base(temp, Float8GetDatum(0.0)))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot take logarithm of zero or a negative number");
    return NULL;
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_log10;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.tpfn_unary = lfinfo.reslinear ? &tfloat_log10_turnpt : NULL;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/*****************************************************************************
 * Trigonometric functions
 *****************************************************************************/

/**
 * @brief Return the sine of a double
 * @param[in] d Value (in radians)
 */
static Datum
datum_sin(Datum d)
{
  return Float8GetDatum(sin(DatumGetFloat8(d)));
}

/**
 * @brief Exact turning points of an oscillatory trigonometric lift over a linear
 * float segment
 * @details The argument theta(t) varies linearly from @p v1 (at @p lower) to
 * @p v2 (at @p upper). sin/cos have a local extremum wherever their derivative
 * vanishes, i.e. at theta = (k + @p offset) * pi: offset 1/2 for sin (where
 * cos(theta) = 0) and offset 0 for cos (where sin(theta) = 0). This writes in
 * @p tps, in ascending time order and up to @p cap of them, the timestamps of
 * every such extremum STRICTLY inside the segment, and returns their count,
 * which may exceed @p cap. Each extremum is the crossing of the segment with
 * the double nearest to (k + @p offset) * pi, dated by the microsecond nearest
 * to it, which #tfloatsegm_crossing decides exactly.
 */
static int
tfloatseg_trig_extrema(double v1, double v2, TimestampTz lower,
  TimestampTz upper, double offset, TimestampTz *tps, int cap)
{
  assert(tps); assert(cap > 0);
  double dv = v2 - v1;
  double lo = (v1 < v2) ? v1 : v2;
  double hi = (v1 < v2) ? v2 : v1;
  /* Critical arguments are (k + offset)*pi; bracket the integer range of k. */
  long kmin = (long) floor(lo / M_PI - offset);
  long kmax = (long) ceil(hi / M_PI - offset);
  int n = 0;
  /* The last timestamp kept, with which the next one is compared whether or
   * not it is written */
  TimestampTz last = 0;
  /* Iterate k so the resulting timestamps come out in ascending time order
   * (k increasing for an increasing segment, decreasing otherwise). */
  long kfrom = (dv > 0) ? kmin : kmax;
  long kto   = (dv > 0) ? kmax : kmin;
  long kstep = (dv > 0) ? 1 : -1;
  /* The crossing of theta lies at the offset d (theta - v1) / (v2 - v1),
   * computed from the factor q = d / (v2 - v1) read once per segment: the
   * two differences, the quotient and the product each round within a
   * relative u = 2^-53, where q and the offset are normal, a difference
   * being exact below the normal range, so the offset is within 4.01 u of
   * the exact one, which #floatsegm_offset_filter decides; an overflowing
   * difference makes q 0 or the offset infinite, which it refuses */
  int64 d = upper - lower;
  double dd = d;
  double q = dd / dv;
  bool filter = d < FLOATSEGM_FILTER_MAXD && fabs(q) >= 0x1p-1000;
  for (long k = kfrom; (kstep > 0) ? (k <= kto) : (k >= kto); k += kstep)
  {
    double theta = (k + offset) * M_PI;
    if (theta <= lo || theta >= hi)
      continue;
    /* The instant dating the crossing of theta, strictly interior; keep
     * strictly increasing timestamps (dedup ties) */
    TimestampTz t;
    int64 m;
    if (filter && floatsegm_offset_filter((theta - v1) * q, d, &m))
      t = lower + m;
    else if (! tfloatsegm_crossing(v1, v2, theta, lower, upper, &t))
      continue;
    if (n == 0 || t > last)
    {
      if (n < cap)
        tps[n] = t;
      last = t;
      n++;
    }
  }
  return n;
}

/**
 * @brief Exact turning points (extrema, where cos(theta) = 0) of sin over a
 * linear float segment; see #tfloatseg_trig_extrema
 */
static int
tfloatseg_sin_turnpt(Datum start, Datum end, TimestampTz lower,
  TimestampTz upper, TimestampTz *tps, int cap)
{
  return tfloatseg_trig_extrema(DatumGetFloat8(start), DatumGetFloat8(end),
    lower, upper, 0.5, tps, cap);
}

/**
 * @brief Exact turning points (extrema, where sin(theta) = 0) of cos over a
 * linear float segment; see #tfloatseg_trig_extrema
 */
static int
tfloatseg_cos_turnpt(Datum start, Datum end, TimestampTz lower,
  TimestampTz upper, TimestampTz *tps, int cap)
{
  return tfloatseg_trig_extrema(DatumGetFloat8(start), DatumGetFloat8(end),
    lower, upper, 0.0, tps, cap);
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the sine of a temporal float
 * @param[in] temp Temporal value (in radians)
 * @note sin is oscillatory with an arbitrary number of turning points per linear
 * segment, but their locations are ANALYTIC (the extrema where cos = 0). The
 * result is densified at those EXACT turning points (no approximation); see
 * #tfunc_tlinearseq_turnpt and #tfloatseg_sin_turnpt.
 * @csqlfn #Tfloat_sin()
 */
Temporal *
tfloat_sin(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_sin;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.tpfn_unary = lfinfo.reslinear ? &tfloatseg_sin_turnpt : NULL;
  lfinfo.tpfn_many = true;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return the cosine of a double
 * @param[in] d Value (in radians)
 */
static Datum
datum_cos(Datum d)
{
  return Float8GetDatum(cos(DatumGetFloat8(d)));
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the cosine of a temporal float
 * @param[in] temp Temporal value (in radians)
 * @note cos is oscillatory with an arbitrary number of turning points per linear
 * segment, but their locations are ANALYTIC (the extrema where sin = 0). The
 * result is densified at those EXACT turning points (no approximation); see
 * #tfunc_tlinearseq_turnpt and #tfloatseg_cos_turnpt.
 * @csqlfn #Tfloat_cos()
 */
Temporal *
tfloat_cos(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_cos;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.tpfn_unary = lfinfo.reslinear ? &tfloatseg_cos_turnpt : NULL;
  lfinfo.tpfn_many = true;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return the tangent of a double
 * @param[in] d Value (in radians)
 * @note tan is undefined at π/2 + kπ where cos(d) = 0; per-instant
 * errors are not raised here since cos is never exactly 0 in floating-point
 * for finite inputs, and the C library returns ±Inf naturally.
 */
static Datum
datum_tan(Datum d)
{
  return Float8GetDatum(tan(DatumGetFloat8(d)));
}

/**
 * @brief Return true if a value of the interval [@p lo, @p hi] is a pole of
 * the tangent, that is, π/2 + kπ for an integer k
 * @param[in] lo, hi Bounds of the interval, @p lo <= @p hi
 */
static bool
float_interval_has_tan_pole(double lo, double hi)
{
  double pole = M_PI_2 + ceil((lo - M_PI_2) / M_PI) * M_PI;
  return pole <= hi;
}

/**
 * @brief Return true if a temporal float reaches a pole of the tangent
 * @details This is the case if one of its values is π/2 + kπ for an integer k,
 * or if a segment of a sequence with linear interpolation passes through one.
 * @param[in] temp Temporal float
 */
static bool
tfloat_reaches_tan_pole(const Temporal *temp)
{
  int count;
  const TInstant **instants = temporal_insts_p(temp, &count);
  bool result = false;
  for (int i = 0; i < count && ! result; i++)
  {
    double value = DatumGetFloat8(tinstant_value_p(instants[i]));
    result = float_interval_has_tan_pole(value, value);
  }
  pfree(instants);
  if (result || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return result;

  const TSequence **seqs = temporal_sequences_p(temp, &count);
  for (int i = 0; i < count && ! result; i++)
  {
    double value1 =
      DatumGetFloat8(tinstant_value_p(TSEQUENCE_INST_N(seqs[i], 0)));
    for (int j = 1; j < seqs[i]->count && ! result; j++)
    {
      double value2 =
        DatumGetFloat8(tinstant_value_p(TSEQUENCE_INST_N(seqs[i], j)));
      result = float_interval_has_tan_pole(Min(value1, value2),
        Max(value1, value2));
      value1 = value2;
    }
  }
  pfree(seqs);
  return result;
}

/**
 * @ingroup meos_temporal_math
 * @brief Return the tangent of a temporal float
 * @param[in] temp Temporal value (in radians)
 * @note tan is undefined at its poles π/2 + kπ, so a temporal float that
 * reaches a pole, at an instant or along a segment with linear interpolation,
 * is refused, as #tfloat_ln refuses a temporal float that reaches zero. Within
 * a branch between two poles tan is monotone and so has no extrema, but its
 * curvature grows without bound near a pole, and unlike sin and cos it has no
 * closed-form critical points, so it is densified by adaptive recursive
 * bisection (see #tfunc_tlinearseq_adaptive).
 * @csqlfn #Tfloat_tan()
 */
Temporal *
tfloat_tan(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL);
  /* Cannot compute the tangent at a pole */
  if (tfloat_reaches_tan_pole(temp))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot take the tangent of pi/2 plus a multiple of pi");
    return NULL;
  }

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_tan;
  lfinfo.argtype[0] = T_TFLOAT;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.tpfn_adaptive = true;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/
