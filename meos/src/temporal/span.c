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
 * @brief General functions for spans (a.k.a. ranges) composed of two `Datum`
 * values and two `Boolean` values stating whether the bounds are inclusive
 */

#include "temporal/span.h"

/* C */
#include <assert.h>
#include <float.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <common/hashfn.h>
#include <common/int.h>
#include "port/pg_bitutils.h"
#include <utils/date.h>
#include <utils/float.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/meos_catalog.h"
#include "temporal/set.h"
#include "temporal/temporal.h"
#include "temporal/tnumber_mathfuncs.h"
#include "temporal/type_parser.h"
#include "temporal/type_inout.h"
#include "temporal/type_util.h"
#include "temporal/bbox_index.h"
#include "temporal/span_index.h"

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>
#include <pg_int.h>
#include <pg_interval.h>

/*****************************************************************************
 * Parameter tests
 *****************************************************************************/

/**
 * @brief Ensure that a span is of a given span type
 */
bool
ensure_span_isof_type(const Span *s, MeosType spantype)
{
  if (s->spantype == spantype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The span must be of type %s", meostype_name(spantype));
  return false;
}

/**
 * @brief Ensure that a span is of a given base type
 */
bool
ensure_span_isof_basetype(const Span *s, MeosType basetype)
{
  if (s->basetype == basetype)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "Operation on mixed span and base types: %s and %s",
    meostype_name(s->spantype), meostype_name(basetype));
  return false;
}

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @brief Deconstruct a span
 * @param[in] s Span value
 * @param[out] lower,upper Bounds
 */
void
span_deserialize(const Span *s, SpanBound *lower, SpanBound *upper)
{
  if (lower)
  {
    lower->val = s->lower;
    lower->inclusive = s->lower_inc;
    lower->lower = true;
    lower->spantype = s->spantype;
    lower->basetype = s->basetype;
  }
  if (upper)
  {
    upper->val = s->upper;
    upper->inclusive = s->upper_inc;
    upper->lower = false;
    upper->spantype = s->spantype;
    upper->basetype = s->basetype;
  }
  return;
}

/**
 * @brief Compare two span boundary points, returning <0, 0, or >0 according to
 * whether the first one is less than, equal to, or greater than the second one
 * @details The boundaries can be any combination of upper and lower; so it is
 * useful for a variety of operators.
 *
 * The simple case is when b1 and b2 are both inclusive, in which
 * case the result is just a comparison of the values held in b1 and b2.
 *
 * If a bound is exclusive, then we need to know whether it's a lower bound,
 * in which case we treat the boundary point as "just greater than" the held
 * value; or an upper bound, in which case we treat the boundary point as
 * "just less than" the held value.
 *
 * There is only one case where two boundaries compare equal but are not
 * identical: when both bounds are inclusive and hold the same value,
 * but one is an upper bound and the other a lower bound.
 */
int
span_bound_cmp(const SpanBound *b1, const SpanBound *b2)
{
  assert(b1); assert(b2); assert(b1->basetype == b2->basetype);
  /* Compare the values */
  int32 result = datum_cmp(b1->val, b2->val, b1->basetype);

  /*
   * If the comparison is not equal and the bounds are both inclusive or
   * both exclusive, we're done. If they compare equal, we still have to
   * consider whether the boundaries are inclusive or exclusive.
  */
  if (result == 0)
  {
    if (! b1->inclusive && ! b2->inclusive)
    {
      /* both bounds are exclusive */
      if (b1->lower == b2->lower)
        /* both are lower bound */
        return 0;
      else
        return b1->lower ? 1 : -1;
    }
    else if (! b1->inclusive)
      return b1->lower ? 1 : -1;
    else if (! b2->inclusive)
      return b2->lower ? -1 : 1;
  }

  return result;
}

/**
 * @brief Comparison function for sorting span bounds
 */
int
span_bound_qsort_cmp(const void *a1, const void *a2)
{
  const SpanBound *b1 = (const SpanBound *) a1;
  const SpanBound *b2 = (const SpanBound *) a2;
  return span_bound_cmp(b1, b2);
}

/**
 * @brief Compare the lower bounds of two spans, returning <0, 0, or >0 according to
 * whether the first bound is less than, equal to, or greater than the second one
 * @note The function is equivalent to #span_bound_cmp but avoids
 * deserializing the spans into lower and upper bounds
 */
int
span_lower_cmp(const Span *s1, const Span *s2)
{
  assert(s1); assert(s2); assert(s1->basetype == s2->basetype);
  int result = datum_cmp(s1->lower, s2->lower, s1->basetype);
  if (result != 0)
    return result;
  /* The bound values are equal */
  if (s1->lower_inc == s2->lower_inc)
    /* both are inclusive or exclusive */
    return 0;
  else if (s1->lower_inc)
    /* first is inclusive and second is exclusive */
    return -1;
  else
    /* first is exclusive and second is inclusive */
    return 1;
}

/**
 * @brief Compare the upper bounds of two spans
 * @details The function returns <0, 0, or >0 according to whether the first
 * bound is less than, equal to, or greater than the second one.
 * @note The function is equivalent to #span_bound_cmp but avoids
 * deserializing the spans into lower and upper bounds
 */
int
span_upper_cmp(const Span *s1, const Span *s2)
{
  assert(s1); assert(s2); assert(s1->basetype == s2->basetype);
  int result = datum_cmp(s1->upper, s2->upper, s1->basetype);
  if (result != 0)
    return result;
  /* The bound values are equal */
  if (s1->upper_inc == s2->upper_inc)
    /* both are inclusive or exclusive */
    return 0;
  else if (s1->upper_inc)
    /* first is inclusive and second is exclusive */
    return 1;
  else
    /* first is exclusive and second is inclusive */
    return -1;
}

/**
 * @brief Ensure that a bound of a discrete span has a next value, which the
 * canonical form of the span needs
 * @details The canonical form of an integer or a date span has an inclusive
 * lower bound and an exclusive upper bound, so an exclusive lower bound or an
 * inclusive upper bound takes the next value as its bound. The type maximum
 * has no next value, and the span is refused with the message PostgreSQL
 * raises for the ranges of these types.
 */
bool
ensure_span_bound_has_next(Datum value, MeosType basetype)
{
  switch (basetype)
  {
    case T_INT4:
      if (DatumGetInt32(value) == PG_INT32_MAX)
      {
        meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE, "integer out of range");
        return false;
      }
      return true;
    case T_INT8:
      if (DatumGetInt64(value) == PG_INT64_MAX)
      {
        meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE, "bigint out of range");
        return false;
      }
      return true;
    case T_DATE:
      if (DatumGetDateADT(value) == DATEVAL_NOEND)
      {
        meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "date out of range");
        return false;
      }
      return true;
    default:
      return true;
  }
}

/**
 * @brief Return the bound increased by 1 for accounting for canonicalized spans
 */
Datum
span_incr_bound(Datum lower, MeosType basetype)
{
  Datum result;
  switch (basetype)
  {
    case T_INT4:
      result = Int32GetDatum(DatumGetInt32(lower) + (int32) 1);
      break;
    case T_INT8:
      result = Int64GetDatum(DatumGetInt64(lower) + (int64) 1);
      break;
    case T_DATE:
      result = DateADTGetDatum(DatumGetDateADT(lower) + 1);
      break;
    case T_FLOAT8:
    case T_TIMESTAMPTZ:
      /* A continuous type has no next value, so the bound is unchanged */
      result = lower;
      break;
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown base type for a span bound: %s", meostype_name(basetype));
      return lower;
  }
  return result;
}

/**
 * @brief Return the bound decreased by 1 for accounting for canonicalized spans
 */
Datum
span_decr_bound(Datum lower, MeosType basetype)
{
  Datum result;
  switch (basetype)
  {
    case T_INT4:
      result = Int32GetDatum(DatumGetInt32(lower) - (int32) 1);
      break;
    case T_INT8:
      result = Int64GetDatum(DatumGetInt64(lower) - (int64) 1);
      break;
    case T_DATE:
      result = DateADTGetDatum(DatumGetDateADT(lower) - 1);
      break;
    case T_FLOAT8:
    case T_TIMESTAMPTZ:
      /* A continuous type has no previous value, so the bound is unchanged */
      result = lower;
      break;
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown base type for a span bound: %s", meostype_name(basetype));
      return lower;
  }
  return result;
}

/**
 * @brief Normalize an array of spans
 * @details The input spans may overlap and may be non contiguous.
 * The normalized spans are new spans that must be freed.
 * @param[in] spans Array of spans
 * @param[in] count Number of elements in the input array
 * @param[in] order True if the spans should be ordered
 * @param[out] newcount Number of elements in the output array
 * @pre @p count is greater than 0
 */
Span *
spanarr_normalize(Span *spans, int count, bool order, int *newcount)
{
  assert(spans); assert(count > 0); assert(newcount);
  /* Sort the spans if they are not ordered */
  if (order)
    spanarr_sort(spans, count);
  int nspans = 0;
  Span *result = palloc(sizeof(Span) * count);
  Span *current = &spans[0];
  for (int i = 1; i < count; i++)
  {
    Span *next = &spans[i];
    if (span_contiguous(current, next))
      /* Compute the union of the spans */
      span_expand(next, current);
    else
    {
      result[nspans++] = *current;
      current = next;
    }
  }
  result[nspans++] = *current;
  /* Set the output parameter */
  *newcount = nspans;
  return result;
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_setspan_inout
 * @brief Return a span from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @param[in] spantype Span type
 * @csqlfn #Span_in()
 */
Span *
span_in(const char *str, MeosType spantype)
{
  assert(str);
  Span result;
  if (! span_parse(&str, spantype, true, &result))
    return NULL;
  return span_copy(&result);
}

/**
 * @brief Remove the quotes from the Well-Known Text (WKT) representation of a
 * span
 */
static char *
unquote(char *str)
{
  /* Save the initial pointer */
  char *result = str;
  char *last = str;
  while (*str != '\0')
  {
    if (*str != '"')
      *last++ = *str;
    str++;
  }
  *last = '\0';
  return result;
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return the Well-Known Text (WKT) representation of a span, the output
 * of every span type, as #span_as_wkb writes its Well-Known Binary
 * @param[in] s Span
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @csqlfn #Span_out(), #Span_as_text()
 */
char *
span_out(const Span *s, int maxdd, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL); VALIDATE_NOT_NULL(size_out, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  /* A bound whose output function raised an error has no text form, and the
   * error handler may return */
  char *lower = basetype_out(s->lower, s->basetype, maxdd);
  char *upper = basetype_out(s->upper, s->basetype, maxdd);
  if (! lower || ! upper)
  {
    if (lower)
      pfree(lower);
    if (upper)
      pfree(upper);
    return NULL;
  }
  lower = unquote(lower);
  upper = unquote(upper);
  char open = s->lower_inc ? (char) '[' : (char) '(';
  char close = s->upper_inc ? (char) ']' : (char) ')';
  size_t size = strlen(lower) + strlen(upper) + 5;
  char *result = palloc(size);
  snprintf(result, size, "%c%s, %s%c", open, lower, upper, close);
  pfree(lower); pfree(upper);
  *size_out = size;
  return result;
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return an integer span from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @errval NULL
 * @csqlfn #Span_in(), #Span_from_text()
 */
Span *
intspan_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return span_in(str, T_INTSPAN);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return an integer span from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @errval NULL
 * @csqlfn #Span_in(), #Span_from_text()
 */
Span *
bigintspan_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return span_in(str, T_BIGINTSPAN);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a float span from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @errval NULL
 * @csqlfn #Span_in(), #Span_from_text()
 */
Span *
floatspan_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return span_in(str, T_FLOATSPAN);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a date span from its Well-Known Text (WKT) representation
 * @param[in] str String
 * @errval NULL
 * @csqlfn #Span_in(), #Span_from_text()
 */
Span *
datespan_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return span_in(str, T_DATESPAN);
}

/**
 * @ingroup meos_setspan_inout
 * @brief Return a timestamptz span from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @errval NULL
 * @csqlfn #Span_in(), #Span_from_text()
 */
Span *
tstzspan_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return span_in(str, T_TSTZSPAN);
}

/*****************************************************************************/

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @brief Ensure that a value entering a span is finite
 * @details A float, a timestamp and a date bound are finite, as
 * #ensure_finite, #ensure_finite_timestamptz and #ensure_finite_date state;
 * the values of the other base types have no infinity
 * @param[in] value Value
 * @param[in] basetype Type of the value
 */
bool
ensure_finite_span_value(Datum value, MeosType basetype)
{
  switch (basetype)
  {
    case T_FLOAT8:
      return ensure_finite(DatumGetFloat8(value));
    case T_TIMESTAMPTZ:
      return ensure_finite_timestamptz(DatumGetTimestampTz(value));
    case T_DATE:
      return ensure_finite_date(DatumGetDateADT(value));
    default:
      return true;
  }
}

/**
 * @ingroup meos_internal_setspan_constructor
 * @brief Return a span from the bounds
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @param[in] basetype Type of the bounds
 */
Span *
span_make(Datum lower, Datum upper, bool lower_inc, bool upper_inc,
  MeosType basetype)
{
  /* Ensure that a float bound is finite */
  if (basetype == T_FLOAT8 && (! ensure_finite(DatumGetFloat8(lower)) ||
      ! ensure_finite(DatumGetFloat8(upper))))
    return NULL;
  /* Ensure that a timestamp or a date bound is finite */
  if ((basetype == T_TIMESTAMPTZ || basetype == T_DATE) &&
      (! ensure_finite_span_value(lower, basetype) ||
       ! ensure_finite_span_value(upper, basetype)))
    return NULL;
  /* The span is zero-filled so that a span #span_set refuses to fill keeps
   * no span type */
  Span *s = palloc0(sizeof(Span));
  MeosType spantype = basetype_spantype(basetype);
  span_set(lower, upper, lower_inc, upper_inc, basetype, spantype, s);
  if (s->spantype != spantype)
  {
    pfree(s);
    return NULL;
  }
  return s;
}

/**
 * @ingroup meos_internal_setspan_constructor
 * @brief Return in the last argument a span constructed from the given
 * arguments
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @param[in] basetype Base type
 * @param[in] spantype Span type
 * @param[out] s Result span
 * @see #span_make()
 */
void
span_set(Datum lower, Datum upper, bool lower_inc, bool upper_inc,
  MeosType basetype, MeosType spantype, Span *s)
{
  assert(s); assert(basetype_spantype(basetype) == spantype);
  /* Canonicalize */
  if (span_canon_basetype(basetype))
  {
    if (! lower_inc)
    {
      if (! ensure_span_bound_has_next(lower, basetype))
        return;
      lower = span_incr_bound(lower, basetype);
      lower_inc = true;
    }
    if (upper_inc)
    {
      if (! ensure_span_bound_has_next(upper, basetype))
        return;
      upper = span_incr_bound(upper, basetype);
      upper_inc = false;
    }
  }

  int cmp = datum_cmp(lower, upper, basetype);
  /* error check: if lower bound value is above upper, it's wrong */
  if (cmp > 0)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Span lower bound must be less than or equal to span upper bound");
    return;
  }

  /* error check: if bounds are equal, and not both inclusive, span is empty */
  if (cmp == 0 && ! (lower_inc && upper_inc))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE, "Span cannot be empty");
    return;
  }

  /* Note: zero-fill is required here, just as in heap tuples */
  memset(s, 0, sizeof(Span));
  /* Fill in the span */
  s->lower = datum_zero_canon(lower, basetype);
  s->upper = datum_zero_canon(upper, basetype);
  s->lower_inc = lower_inc;
  s->upper_inc = upper_inc;
  s->spantype = spantype;
  s->basetype = basetype;
  return;
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a copy of a span
 * @param[in] s Span
 */
Span *
span_copy(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  Span *result = palloc(sizeof(Span));
  memcpy((char *) result, (char *) s, sizeof(Span));
  return result;
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return an integer span from the bounds
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @csqlfn #Span_constructor()
 */
Span *
intspan_make(int32 lower, int32 upper, bool lower_inc, bool upper_inc)
{
  /* The span is zero-filled so that a span #span_set refuses to fill keeps
   * no span type */
  Span *s = palloc0(sizeof(Span));
  span_set(Int32GetDatum(lower), Int32GetDatum(upper), lower_inc, upper_inc,
    T_INT4, T_INTSPAN, s);
  if (s->spantype != T_INTSPAN)
  {
    pfree(s);
    return NULL;
  }
  return s;
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a big integer span from the bounds
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @csqlfn #Span_constructor()
 */
Span *
bigintspan_make(int64 lower, int64 upper, bool lower_inc, bool upper_inc)
{
  /* The span is zero-filled so that a span #span_set refuses to fill keeps
   * no span type */
  Span *s = palloc0(sizeof(Span));
  span_set(Int64GetDatum(lower), Int64GetDatum(upper), lower_inc, upper_inc,
    T_INT8, T_BIGINTSPAN, s);
  if (s->spantype != T_BIGINTSPAN)
  {
    pfree(s);
    return NULL;
  }
  return s;
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a float span from the bounds
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @csqlfn #Span_constructor()
 */
Span *
floatspan_make(double lower, double upper, bool lower_inc, bool upper_inc)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(lower) || ! ensure_finite(upper))
    return NULL;
  /* The span is zero-filled so that a span #span_set refuses to fill keeps
   * no span type */
  Span *s = palloc0(sizeof(Span));
  span_set(Float8GetDatum(lower), Float8GetDatum(upper), lower_inc, upper_inc,
    T_FLOAT8, T_FLOATSPAN, s);
  if (s->spantype != T_FLOATSPAN)
  {
    pfree(s);
    return NULL;
  }
  return s;
}

/**
 * @ingroup meos_setspan_constructor
 * @brief Return a date span from the bounds
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @csqlfn #Span_constructor()
 */
Span *
datespan_make(DateADT lower, DateADT upper, bool lower_inc, bool upper_inc)
{
  /* Ensure that the bounds are finite */
  if (! ensure_finite_date(lower) || ! ensure_finite_date(upper))
    return NULL;
  /* The span is zero-filled so that a span #span_set refuses to fill keeps
   * no span type */
  Span *s = palloc0(sizeof(Span));
  span_set(DateADTGetDatum(lower), DateADTGetDatum(upper), lower_inc,
    upper_inc, T_DATE, T_DATESPAN, s);
  if (s->spantype != T_DATESPAN)
  {
    pfree(s);
    return NULL;
  }
  return s;
}
/**
 * @ingroup meos_setspan_constructor
 * @brief Return a timestamptz span from the bounds
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @csqlfn #Span_constructor()
 */
Span *
tstzspan_make(TimestampTz lower, TimestampTz upper, bool lower_inc,
  bool upper_inc)
{
  /* Ensure that the bounds are finite */
  if (! ensure_finite_timestamptz(lower) || ! ensure_finite_timestamptz(upper))
    return NULL;
  /* The span is zero-filled so that a span #span_set refuses to fill keeps
   * no span type */
  Span *s = palloc0(sizeof(Span));
  span_set(TimestampTzGetDatum(lower), TimestampTzGetDatum(upper), lower_inc,
    upper_inc, T_TIMESTAMPTZ, T_TSTZSPAN, s);
  if (s->spantype != T_TSTZSPAN)
  {
    pfree(s);
    return NULL;
  }
  return s;
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return in the last argument a span constructed from a value
 * @param[in] value Value
 * @param[in] basetype Type of the value
 * @param[out] s Result span
 */
void
value_set_span(Datum value, MeosType basetype, Span *s)
{
  assert(s); assert(span_basetype(basetype));
  MeosType spantype = basetype_spantype(basetype);
  span_set(value, value, true, true, basetype, spantype, s);
  return;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Convert a value into a span
 * @param[in] value Value
 * @param[in] basetype Type of the value
 */
Span *
value_span(Datum value, MeosType basetype)
{
  if (! ensure_finite_span_value(value, basetype))
    return NULL;
  Span *result = palloc(sizeof(Span));
  value_set_span(value, basetype, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return in the last argument the bounding span of a set
 * @param[in] s Set
 * @param[in] fromidx,toidx From and to indexes of the values used for the span
 * bounds
 * @param[out] result Span
 */
void
set_set_subspan(const Set *s, int fromidx, int toidx, Span *result)
{
  assert(s); assert(result);
  MeosType spantype = basetype_spantype(s->basetype);
  span_set(SET_VAL_N(s, fromidx), SET_VAL_N(s, toidx), true, true,
    s->basetype, spantype, result);
  return;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return in the last argument the bounding span of a set
 * @param[in] s Set
 * @param[out] result Span
 */
void
set_set_span(const Set *s, Span *result)
{
  assert(s); assert(result);
  return set_set_subspan(s, 0, s->count - 1, result);
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Convert a set into a span
 * @param[in] s Set
 * @csqlfn #Set_to_span()
 */
Span *
set_span(const Set *s)
{
  /* Ensure the validity of the arguments */
  assert(s); assert(set_spantype(s->settype));
  Span *result = palloc(sizeof(Span));
  set_set_span(s, result);
  return result;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a set into a span
 * @param[in] s Set
 * @csqlfn #Set_to_span()
 */
Span *
set_to_span(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_set_spantype(s->settype))
    return NULL;
  return set_span(s);
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the second span initialized with the first one transformed to
 * a big integer span
 * @param[in] s1,s2 Spans
 */
void
intspan_set_bigintspan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_INTSPAN);
  Datum lower = Int64GetDatum((int64) DatumGetInt32(s1->lower));
  Datum upper = Int64GetDatum((int64) (DatumGetInt32(s1->upper) - 1));
  span_set(lower, upper, true, true, T_INT8, T_BIGINTSPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert an integer span into a float span
 * @param[in] s Span
 * @errval NULL
 */
Span *
intspan_to_bigintspan(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  intspan_set_bigintspan(s, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the second span initialized with the first one transformed to
 * an integer span
 * @param[in] s1,s2 Spans
 */
void
bigintspan_set_intspan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_BIGINTSPAN);
  Datum lower = Int32GetDatum((int) DatumGetInt64(s1->lower));
  Datum upper = Int32GetDatum((int) (DatumGetInt64(s1->upper) - 1));
  span_set(lower, upper, true, true, T_INT4, T_INTSPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a big integer span into an integer span
 * @param[in] s Span
 * @errval NULL
 */
Span *
bigintspan_to_intspan(const Span *s)
{
  VALIDATE_BIGINTSPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  bigintspan_set_intspan(s, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the second span initialized with the first one transformed to
 * a float span
 * @param[in] s1,s2 Spans
 */
void
intspan_set_floatspan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_INTSPAN);
  Datum lower = Float8GetDatum((double) DatumGetInt32(s1->lower));
  Datum upper = Float8GetDatum((double) (DatumGetInt32(s1->upper) - 1));
  span_set(lower, upper, true, true, T_FLOAT8, T_FLOATSPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert an integer span into a float span
 * @param[in] s Span
 * @errval NULL
 * @csqlfn #Intspan_to_floatspan()
 */
Span *
intspan_to_floatspan(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  intspan_set_floatspan(s, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the second span initialized with the first one transformed to
 * a float span
 * @param[in] s1,s2 Spans
 */
void
bigintspan_set_floatspan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_BIGINTSPAN);
  Datum lower = Float8GetDatum((double) DatumGetInt64(s1->lower));
  Datum upper = Float8GetDatum((double) (DatumGetInt64(s1->upper) - 1));
  span_set(lower, upper, true, true, T_FLOAT8, T_FLOATSPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a big integer span into a float span
 * @param[in] s Span
 * @errval NULL
 */
Span *
bigintspan_to_floatspan(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  bigintspan_set_floatspan(s, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the second span initialized with the first one transformed to
 * an integer span
 * @param[in] s1,s2 Spans
 */
void
floatspan_set_bigintspan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_FLOATSPAN);
  Datum lower = Int64GetDatum((int64) DatumGetFloat8(s1->lower));
  Datum upper = Int64GetDatum((int64) (DatumGetFloat8(s1->upper)));
  span_set(lower, upper, s1->lower_inc, s1->upper_inc, T_INT8, T_BIGINTSPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a float span into an integer span
 * @param[in] s Span
 * @errval NULL
 */
Span *
floatspan_to_bigintspan(const Span *s)
{
  VALIDATE_FLOATSPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  floatspan_set_bigintspan(s, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the second span initialized with the first one transformed to
 * an integer span
 * @param[in] s1,s2 Spans
 */
void
floatspan_set_intspan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_FLOATSPAN);
  Datum lower = Int32GetDatum((int) DatumGetFloat8(s1->lower));
  Datum upper = Int32GetDatum((int) (DatumGetFloat8(s1->upper)));
  span_set(lower, upper, s1->lower_inc, s1->upper_inc, T_INT4, T_INTSPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a float span into an integer span
 * @param[in] s Span
 * @errval NULL
 * @csqlfn #Floatspan_to_intspan()
 */
Span *
floatspan_to_intspan(const Span *s)
{
  VALIDATE_FLOATSPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  floatspan_set_intspan(s, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the second span initialized with the first one transformed to
 * a timetstamptz span
 * @param[in] s1,s2 Spans
 */
void
datespan_set_tstzspan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_DATESPAN);
  Datum lower =
    TimestampTzGetDatum(date_to_timestamptz(DatumGetDateADT(s1->lower)));
  Datum upper =
    TimestampTzGetDatum(date_to_timestamptz(DatumGetDateADT(s1->upper)));
  /* Date spans are always canonicalized */
  span_set(lower, upper, true, false, T_TIMESTAMPTZ, T_TSTZSPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a date span into a timestamptz span
 * @param[in] s Span
 * @errval NULL
 * @csqlfn #Datespan_to_tstzspan()
 */
Span *
datespan_to_tstzspan(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  datespan_set_tstzspan(s, result);
  return result;
}

/**
 * @ingroup meos_internal_setspan_conversion
 * @brief Return the last span initialized with the first one transformed to a
 * date span
 * @param[in] s1,s2 Spans
 */
void
tstzspan_set_datespan(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == T_TSTZSPAN);
  DateADT lower = timestamptz_to_date(DatumGetTimestampTz(s1->lower));
  DateADT upper = timestamptz_to_date(DatumGetTimestampTz(s1->upper));
  bool lower_inc = s1->lower_inc;
  bool upper_inc = s1->upper_inc;
  /* Both bounds are set to true when the resulting dates are equal, e.g.,
   * (2001-10-18 19:46:00, 2001-10-18 19:50:00) -> [2001-10-18, 2001-10-18] */
  if (lower == upper)
  {
    lower_inc = upper_inc = true;
  }
  /* Canonicalization takes place in the following function */
  span_set(DateADTGetDatum(lower), DateADTGetDatum(upper), lower_inc,
    upper_inc, T_DATE, T_DATESPAN, s2);
  return;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a timestamptz span into a date span
 * @param[in] s Span
 * @errval NULL
 * @csqlfn #Tstzspan_to_datespan()
 */
Span *
tstzspan_to_datespan(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  Span *result = palloc(sizeof(Span));
  tstzspan_set_datespan(s, result);
  return result;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert an integer into a span
 * @param[in] i Value
 * @csqlfn #Value_to_span()
 */
Span *
int_to_span(int32 i)
{
  Span *result = palloc(sizeof(Span));
  /* Account for canonicalized spans */
  span_set(Int32GetDatum(i), Int32GetDatum(i + 1), true, false, T_INT4,
    T_INTSPAN, result);
  return result;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a big integer into a span
 * @param[in] i Value
 * @csqlfn #Value_to_span()
 */
Span *
bigint_to_span(int64 i)
{
  Span *result = palloc(sizeof(Span));
  /* Account for canonicalized spans */
  span_set(Int64GetDatum(i), Int64GetDatum(i + 1), true, false, T_INT8,
    T_BIGINTSPAN, result);
  return result;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a float into a span
 * @param[in] d Value
 * @csqlfn #Value_to_span()
 */
Span *
float_to_span(double d)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(d))
    return NULL;
  Span *result = palloc(sizeof(Span));
  span_set(Float8GetDatum(d), Float8GetDatum(d), true, true, T_FLOAT8,
    T_FLOATSPAN, result);
  return result;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a date into a span
 * @param[in] d Value
 * @csqlfn #Value_to_span()
 */
Span *
date_to_span(DateADT d)
{
  if (! ensure_finite_date(d))
    return NULL;
  Span *result = palloc(sizeof(Span));
  /* Account for canonicalized spans */
  span_set(DateADTGetDatum(d), DateADTGetDatum(d + 1), true, false, T_DATE,
    T_DATESPAN, result);
  return result;
}

/**
 * @ingroup meos_setspan_conversion
 * @brief Convert a timestamptz into a span
 * @param[in] t Value
 * @csqlfn #Value_to_span()
 */
Span *
timestamptz_to_span(TimestampTz t)
{
  if (! ensure_finite_timestamptz(t))
    return NULL;
  Span *result = palloc(sizeof(Span));
  span_set(TimestampTzGetDatum(t), TimestampTzGetDatum(t), true, true,
    T_TIMESTAMPTZ, T_TSTZSPAN, result);
  return result;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_setspan_accessor
 * @brief Return the width of a span
 * @param[in] s Span
 * @csqlfn #Numspan_width()
 */
Datum
numspan_width(const Span *s)
{
  assert(s);
  return distance_value_value(s->upper, s->lower, s->basetype);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the duration of a date span as an interval
 * @param[in] s Span
 * @csqlfn #Datespan_duration()
 */
Interval *
datespan_duration(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, NULL);
  Interval *result = palloc0(sizeof(Interval));
  result->day = DateADTGetDatum(s->upper) - DateADTGetDatum(s->lower);
  return result;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the duration of a timestamptz span as an interval
 * @param[in] s Span
 * @csqlfn #Tstzspan_duration()
 */
Interval *
tstzspan_duration(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  return minus_timestamptz_timestamptz(s->upper, s->lower);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the lower bound of an integer span
 * @errval INT_MAX
 * @param[in] s Span
 * @csqlfn #Span_lower()
 */
int32
intspan_lower(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSPAN(s, INT_MAX);
  return DatumGetInt32(s->lower);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the lower bound of an integer span
 * @param[in] s Span
 * @errval INT64_MAX
 * @csqlfn #Span_lower()
 */
int64
bigintspan_lower(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, INT64_MAX);
  return DatumGetInt64(s->lower);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the lower bound of a float span
 * @param[in] s Span
 * @errval DBL_MAX
 * @csqlfn #Span_lower()
 */
double
floatspan_lower(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, DBL_MAX);
  return DatumGetFloat8(s->lower);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the lower bound of a date span
 * @param[in] s Span
 * @errval DATEVAL_NOEND
 * @csqlfn #Span_lower()
 */
DateADT
datespan_lower(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, DATEVAL_NOEND);
  return DateADTGetDatum(s->lower);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the lower bound of a timestamptz span
 * @param[in] s Span
 * @errval DT_NOEND
 * @csqlfn #Span_lower()
 */
TimestampTz
tstzspan_lower(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, DT_NOEND);
  return TimestampTzGetDatum(s->lower);
}

/*****************************************************************************/

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the upper bound of an integer span
 * @param[in] s Span
 * @errval INT_MAX
 * @csqlfn #Span_upper()
 */
int32
intspan_upper(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSPAN(s, INT_MAX);
  return Int32GetDatum(s->upper);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the upper bound of an integer span
 * @param[in] s Span
 * @errval INT64_MAX
 * @csqlfn #Span_upper()
 */
int64
bigintspan_upper(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, INT64_MAX);
  return Int64GetDatum(s->upper);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the upper bound of a float span
 * @param[in] s Span
 * @errval DBL_MAX
 * @csqlfn #Span_upper()
 */
double
floatspan_upper(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, DBL_MAX);
  return DatumGetFloat8(s->upper);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the upper bound of a date span
 * @param[in] s Span
 * @errval DATEVAL_NOEND
 * @csqlfn #Span_upper()
 */
DateADT
datespan_upper(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, DATEVAL_NOEND);
  return DateADTGetDatum(s->upper);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the upper bound of a timestamptz span
 * @param[in] s Span
 * @errval DT_NOEND
 * @csqlfn #Span_upper()
 */
TimestampTz
tstzspan_upper(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, DT_NOEND);
  return TimestampTzGetDatum(s->upper);
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return true if the lower bound of a span is inclusive
 * @param[in] s Span
 * @csqlfn #Span_lower_inc()
 */
bool
span_lower_inc(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false);
  return s->lower_inc;
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return true if the upper bound of a span is inclusive
 * @param[in] s Span
 * @csqlfn #Span_upper_inc()
 */
bool
span_upper_inc(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false);
  return s->upper_inc;
}

/*****************************************************************************/

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the width of an integer span
 * @param[in] s Span
 * @errval INT_MAX
 * @csqlfn #Numspan_width()
 */
int32
intspan_width(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSPAN(s, INT_MAX);
  return Int32GetDatum(numspan_width(s));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the width of a big integer span
 * @param[in] s Span
 * @errval INT64_MAX
 * @csqlfn #Numspan_width()
 */
int64
bigintspan_width(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, INT64_MAX);
  return Int64GetDatum(numspan_width(s));
}

/**
 * @ingroup meos_setspan_accessor
 * @brief Return the width of a float span
 * @param[in] s Span
 * @errval DBL_MAX
 * @csqlfn #Numspan_width()
 */
double
floatspan_width(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, DBL_MAX);
  return DatumGetFloat8(numspan_width(s));
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return in the last argument a float span with the precision set to a
 * number of decimal places
 * @param[in] s Span
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] result Result span
 */
void
floatspan_round_set(const Span *s, int maxdd, Span *result)
{
  assert(s); assert(s->spantype == T_FLOATSPAN); assert(result);
  /* Set precision of bounds */
  double lower = float8_round(DatumGetFloat8(s->lower), maxdd);
  double upper = float8_round(DatumGetFloat8(s->upper), maxdd);
  /* Fix the bounds */
  bool lower_inc, upper_inc;
  if (float8_eq(lower, upper))
  {
    lower_inc = upper_inc = true;
  }
  else
  {
    lower_inc = s->lower_inc; upper_inc = s->upper_inc;
  }
  /* Set resulting span */
  span_set(Float8GetDatum(lower), Float8GetDatum(upper), lower_inc, upper_inc,
    s->basetype, s->spantype, result);
  return;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span with the precision of the bounds set to a
 * number of decimal places
 * @param[in] s Span
 * @param[in] maxdd Maximum number of decimal digits
 * @errval NULL
 * @csqlfn #Floatspan_round()
 */
Span *
floatspan_round(const Span *s, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  Span *result = palloc(sizeof(Span));
  floatspan_round_set(s, maxdd, result);
  return result;
}

/*****************************************************************************/

/**
 * @brief Round down a span to the nearest integer
 */
void
floatspan_floor_ceil_iter(Span *s, datum_func1 func)
{
  assert(s);
  Datum lower = func(s->lower);
  Datum upper = func(s->upper);
  bool lower_inc = s->lower_inc;
  bool upper_inc = s->upper_inc;
  if (datum_eq(lower, upper, s->basetype))
  {
    lower_inc = upper_inc = true;
  }
  span_set(lower, upper, lower_inc, upper_inc, s->basetype, s->spantype, s);
  return;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span rounded down to the nearest integer
 * @csqlfn #Floatspan_floor()
 */
Span *
floatspan_floor(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  Span *result = span_copy(s);
  floatspan_floor_ceil_iter(result, &datum_floor);
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span rounded up to the nearest integer
 * @csqlfn #Floatspan_ceil()
 */
Span *
floatspan_ceil(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  Span *result = span_copy(s);
  floatspan_floor_ceil_iter(result, &datum_ceil);
  return result;
}

/**
 * @brief Return true when every bound of a span computed from another one is
 * finite, raising an error otherwise
 * @details A bound computed from finite ones can exceed the largest double,
 * see #ensure_finite_result
 * @param[in] s Span
 */
bool
ensure_finite_span_bounds(const Span *s)
{
  if (s->basetype != T_FLOAT8)
    return true;
  return ensure_finite_result(DatumGetFloat8(s->lower)) &&
    ensure_finite_result(DatumGetFloat8(s->upper));
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span with the values converted to degrees
 * @param[in] s Span
 * @param[in] normalize True when the result must be normalized
 * @csqlfn #Floatspan_degrees()
 */
Span *
floatspan_degrees(const Span *s, bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  Span *result = span_copy(s);
  result->lower = datum_degrees(s->lower, normalize);
  result->upper = datum_degrees(s->upper, normalize);
  if (! ensure_finite_span_bounds(result))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span with the values converted to radians
 * @param[in] s Span
 * @csqlfn #Floatspan_radians()
 */
Span *
floatspan_radians(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  Span *result = span_copy(s);
  result->lower = datum_radians(s->lower);
  result->upper = datum_radians(s->upper);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return the second span expanded with the first one
 * @param[in] s1,s2 Spans
 */
void
span_expand(const Span *s1, Span *s2)
{
  assert(s1); assert(s2); assert(s1->spantype == s2->spantype);

  int cmp1 = datum_cmp(s2->lower, s1->lower, s1->basetype);
  int cmp2 = datum_cmp(s2->upper, s1->upper, s1->basetype);
  bool lower1 = cmp1 < 0 || (cmp1 == 0 && (s2->lower_inc || ! s1->lower_inc));
  bool upper1 = cmp2 > 0 || (cmp2 == 0 && (s2->upper_inc || ! s1->upper_inc));
  s2->lower = lower1 ? s2->lower : s1->lower;
  s2->lower_inc = lower1 ? s2->lower_inc : s1->lower_inc;
  s2->upper = upper1 ? s2->upper : s1->upper;
  s2->upper_inc = upper1 ? s2->upper_inc : s1->upper_inc;
  return;
}

/*****************************************************************************/

/**
 * @brief Return true if a number span whose bounds are decreased is empty
 * @param[in] s Span
 * @param[in] value Value, zero or negative
 * @note A bound moved past the range of its type also moves past the other one
 */
static bool
numspan_decrease_empty(const Span *s, Datum value)
{
  int cmp;
  switch (s->basetype)
  {
    case T_INT4:
    case T_DATE:
    {
      /* A date is stored as an integer */
      int64 lower = (int64) DatumGetInt32(s->lower) - DatumGetInt32(value);
      int64 upper = (int64) DatumGetInt32(s->upper) + DatumGetInt32(value);
      cmp = (lower > upper) - (lower < upper);
      break;
    }
    case T_INT8:
    {
      int64 lower, upper;
      if (pg_sub_s64_overflow(DatumGetInt64(s->lower), DatumGetInt64(value),
            &lower) ||
          pg_add_s64_overflow(DatumGetInt64(s->upper), DatumGetInt64(value),
            &upper))
        return true;
      cmp = (lower > upper) - (lower < upper);
      break;
    }
    case T_FLOAT8:
    {
      /* A decrease beyond half the width is told before the bounds round */
      if (DatumGetFloat8(s->upper) * 0.5 - DatumGetFloat8(s->lower) * 0.5 <
          - DatumGetFloat8(value))
        return true;
      double lower = DatumGetFloat8(s->lower) - DatumGetFloat8(value);
      double upper = DatumGetFloat8(s->upper) + DatumGetFloat8(value);
      cmp = (lower > upper) - (lower < upper);
      break;
    }
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Unknown span base type: %s", meostype_name(s->basetype));
      return true;
  }
  return cmp > 0 || (cmp == 0 && (! s->lower_inc || ! s->upper_inc));
}

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return a number span with its bounds expanded/decreased by a value
 * @param[in] s Span
 * @param[in] value Value
 * @csqlfn #Numspan_expand()
 * @note This function can be seen as a 1-dimensional version of the PostGIS
 * function `ST_Buffer`
 */
Span *
numspan_expand(const Span *s, Datum value)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NUMSPAN(s, NULL);
  /* When the value is negative, return NULL if the span resulting by
   * shifting the bounds with the value is empty */ 
  if (datum_cmp(value, (Datum) 0, s->basetype) <= 0 &&
      numspan_decrease_empty(s, value))
    return NULL;
  Span *result = span_copy(s);
  if (! datum_sub_in_range(s->lower, value, s->basetype, &result->lower) ||
      ! datum_add_in_range(s->upper, value, s->basetype, &result->upper) ||
      ! ensure_finite_span_bounds(result))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return an integer span with its bounds expanded/decreased by a value
 * @param[in] s Span
 * @param[in] i Value
 * @csqlfn #Numspan_expand()
 */
Span *
intspan_expand(const Span *s, int i)
{
  return numspan_expand(s, Int32GetDatum(i));
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a big integer span with its bounds expanded/decreased by a
 * value
 * @param[in] s Span
 * @param[in] i Value
 * @csqlfn #Numspan_expand()
 */
Span *
bigintspan_expand(const Span *s, int64 i)
{
  return numspan_expand(s, Int64GetDatum(i));
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span with its bounds expanded/decreased by a value
 * @param[in] s Span
 * @param[in] d Value
 * @csqlfn #Numspan_expand()
 */
Span *
floatspan_expand(const Span *s, double d)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(d))
    return NULL;
  return numspan_expand(s, Float8GetDatum(d));
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz span with its bounds expanded/decreased by an
 * interval
 * @param[in] s Span
 * @param[in] interv Interval
 * @csqlfn #Tstzspan_expand()
 * @note This function can be seen as a 1-dimensional version of the PostGIS
 * function `ST_Buffer`
 */
Span *
tstzspan_expand(const Span *s, const Interval *interv)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL); VALIDATE_NOT_NULL(interv, NULL);
  if (! ensure_finite_interval(interv))
    return NULL;
  /* A decrease longer than the span leaves nothing of it, and is told before
   * its bounds leave the range of the timestamps */
  if (interv->month <= 0 && interv->day <= 0 && interv->time <= 0)
  {
    Interval *decrease = interval_negate(interv);
    if (! decrease)
      return NULL;
    Interval *duration = tstzspan_duration(s);
    int cmp = pg_interval_cmp(duration, decrease);
    pfree(duration); pfree(decrease);
    if (cmp < 0)
      return NULL;
  }

  /* A bound out of range is infinite where its operands are finite */
  TimestampTz lower = DatumGetTimestampTz(s->lower);
  TimestampTz tmin = minus_timestamptz_interval(lower, (Interval *) interv);
  TimestampTz tmax;
  if ((TIMESTAMP_NOT_FINITE(tmin) && ! TIMESTAMP_NOT_FINITE(lower) &&
        ! INTERVAL_NOT_FINITE(interv)) ||
      ! timestamptz_shift_in_range(DatumGetTimestampTz(s->upper), interv,
        &tmax))
    return NULL;
  /* A month has no fixed number of days, so the bounds tell whether anything
   * is left of the span */
  if (tmin > tmax || (tmin == tmax && (! s->lower_inc || ! s->upper_inc)))
    return NULL;
  Span *result = span_copy(s);
  result->lower = TimestampTzGetDatum(tmin);
  result->upper = TimestampTzGetDatum(tmax);
  return result;
}

/*****************************************************************************/

/**
 * @brief Shift and/or scale the first and last values of an extent by two
 * values
 * @param[in] shift Value for shifting the extent
 * @param[in] width Distance from the first to the last value of the result
 * @param[in] basetype Type of the values
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 * @param[in,out] first,last First and last values of the extent
 * @return False, after raising an error, when a value is out of range
 * @note A single value has no width to scale
 */
static bool
extent_shift_scale_value(Datum shift, Datum width, MeosType basetype,
  bool hasshift, bool haswidth, Datum *first, Datum *last)
{
  assert(hasshift || haswidth); assert(first); assert(last);
  assert(! haswidth || positive_datum(width, basetype));

  bool single = datum_eq(*first, *last, basetype);
  if (hasshift)
  {
    if (! datum_add_in_range(*first, shift, basetype, first))
      return false;
    /* The last value of an extent to scale follows from its width */
    if (single)
      *last = *first;
    else if (! haswidth && ! datum_add_in_range(*last, shift, basetype, last))
      return false;
  }
  if (haswidth && ! single)
    return datum_add_in_range(*first, width, basetype, last);
  return true;
}

/**
 * @brief Add a duration to the first timestamp of an extent
 * @param[in] first First timestamp
 * @param[in] duration Positive duration
 * @param[out] last Last timestamp
 * @return False, after raising an error, when the last timestamp is out of
 * range, as #timestamptz_shift_in_range does, or is not after the first one,
 * where a duration of a day and negative hours crosses a change of the clock
 */
static bool
timestamptz_add_duration(TimestampTz first, const Interval *duration,
  TimestampTz *last)
{
  if (! timestamptz_shift_in_range(first, duration, last))
    return false;
  if (*last > first)
    return true;
  char *str = pg_interval_out(duration);
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The interval must be positive: %s", str);
  pfree(str);
  return false;
}

/**
 * @brief Shift and/or scale period bounds by two intervals
 * @param[in] shift Interval to shift the bounds @nullable
 * @param[in] duration Interval for the duration of the result @nullable
 * @param[in,out] lower,upper Bounds of the period
 * @return False, after raising an error, when a bound is out of range
 */
bool
span_bounds_shift_scale_time(const Interval *shift, const Interval *duration,
  TimestampTz *lower, TimestampTz *upper)
{
  assert(shift || duration); assert(lower); assert(upper);
  assert(! duration || positive_duration(duration));
  assert(! shift || ! INTERVAL_NOT_FINITE(shift));

  bool instant = (*lower == *upper);
  if (shift)
  {
    if (! timestamptz_shift_in_range(*lower, shift, lower))
      return false;
    /* The upper bound of a span to scale follows from its duration */
    if (instant)
      *upper = *lower;
    else if (! duration && ! timestamptz_shift_in_range(*upper, shift, upper))
      return false;
  }
  if (duration && ! instant)
    return timestamptz_add_duration(*lower, duration, upper);
  return true;
}

/**
 * @brief Shift and/or scale the first and last timestamps of a collection by
 * two intervals
 * @details The last timestamp moves by as much time as the first one, so that
 * the timestamps of the collection keep their order and their distances. The
 * calendar moves two timestamps by different times: a month after January 30
 * at 23:00 and after January 31 is February 28 at 23:00 and at 00:00.
 * @param[in] shift Interval to shift the timestamps @nullable
 * @param[in] duration Interval for the duration of the result @nullable
 * @param[in,out] first,last First and last timestamps of the collection
 * @return False, after raising an error, when a timestamp is out of range
 */
static bool
timestamps_shift_scale(const Interval *shift, const Interval *duration,
  TimestampTz *first, TimestampTz *last)
{
  assert(shift || duration); assert(first); assert(last);
  assert(! duration || positive_duration(duration));
  assert(! shift || ! INTERVAL_NOT_FINITE(shift));
  assert(IS_VALID_TIMESTAMP(*first)); assert(IS_VALID_TIMESTAMP(*last));
  assert(*first <= *last);

  /* The unsigned difference of two timestamps does not overflow */
  uint64 width = (uint64) *last - (uint64) *first;
  if (shift && ! timestamptz_shift_in_range(*first, shift, first))
    return false;
  if (duration && width > 0)
    return timestamptz_add_duration(*first, duration, last);
  if (width >= (uint64) END_TIMESTAMP - (uint64) *first)
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "timestamp out of range");
    return false;
  }
  *last = (TimestampTz) ((uint64) *first + width);
  return true;
}

/**
 * @brief Return the distance from the first to the last value of an extent of
 * integers, big integers, dates or timestamps
 * @note The unsigned difference of two 64-bit integers does not overflow
 */
static uint64
extent_width(Datum first, Datum last, MeosType basetype)
{
  assert(span_canon_basetype(basetype) || basetype == T_TIMESTAMPTZ);
  if (basetype == T_TIMESTAMPTZ)
    return (uint64) DatumGetTimestampTz(last) -
      (uint64) DatumGetTimestampTz(first);
  if (basetype == T_INT8)
    return (uint64) DatumGetInt64(last) - (uint64) DatumGetInt64(first);
  /* The dates are the integers of their days */
  return (uint64) ((int64) DatumGetInt32(last) - (int64) DatumGetInt32(first));
}

/**
 * @brief Set the structure that shifts and/or scales the values of an extent
 * @param[in] first,last First and last values of the extent
 * @param[in] shift Value for shifting the extent
 * @param[in] width Distance from the first to the last value of the result
 * @param[in] basetype Type of the values
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 * @param[out] state Structure
 * @return False, after raising an error, when a value of the result is out of
 * range
 */
bool
shift_scale_init(Datum first, Datum last, Datum shift, Datum width,
  MeosType basetype, bool hasshift, bool haswidth, ShiftScale *state)
{
  assert(state);
  memset(state, 0, sizeof(ShiftScale));
  state->basetype = basetype;
  state->hasshift = hasshift;
  state->first = state->first1 = first;
  state->last = state->last1 = last;
  if (! extent_shift_scale_value(shift, width, basetype, hasshift, haswidth,
        &state->first1, &state->last1))
    return false;
  bool isfloat = (basetype == T_FLOAT8);
  if (hasshift)
    state->delta = shift;
  /* The rounding of the shifted floats can give the same one */
  state->canmeet = hasshift && isfloat;
  /* A single value has no width to scale */
  if (! haswidth || datum_eq(first, last, basetype))
    return true;
  if (isfloat)
  {
    state->dwidth = distance_value_value_double(last, first, basetype);
    state->dwidth1 = DatumGetFloat8(width);
    state->hasscale = (state->dwidth != state->dwidth1);
  }
  else
  {
    state->width = extent_width(first, last, basetype);
    state->width1 = extent_width(state->first1, state->last1, basetype);
    state->hasscale = (state->width != state->width1);
  }
  /* The rounded last value of a float extent can meet other ones even where the
   * width is the one of the extent */
  state->canmeet |= state->hasscale || isfloat;
  return true;
}

/**
 * @brief Set the structure that shifts and/or scales the timestamps of an
 * extent, as #shift_scale_init does for the numbers
 * @param[in] first,last First and last timestamps of the extent
 * @param[in] shift Interval to shift the extent @nullable
 * @param[in] duration Interval for the duration of the result @nullable
 * @param[out] state Structure
 * @return False, after raising an error, when a timestamp of the result is out
 * of range
 */
bool
tstz_shift_scale_init(TimestampTz first, TimestampTz last,
  const Interval *shift, const Interval *duration, ShiftScale *state)
{
  assert(state); assert(shift || duration);
  memset(state, 0, sizeof(ShiftScale));
  state->basetype = T_TIMESTAMPTZ;
  state->hasshift = (shift != NULL);
  state->first = TimestampTzGetDatum(first);
  state->last = TimestampTzGetDatum(last);
  if (! timestamps_shift_scale(shift, duration, &first, &last))
    return false;
  state->first1 = TimestampTzGetDatum(first);
  state->last1 = TimestampTzGetDatum(last);
  state->width = extent_width(state->first, state->last, T_TIMESTAMPTZ);
  state->width1 = extent_width(state->first1, state->last1, T_TIMESTAMPTZ);
  state->hasscale = (state->width != state->width1);
  /* Distinct timestamps give the same one only in a shorter extent */
  state->canmeet = (state->width1 < state->width);
  return true;
}

/**
 * @brief Return a float shifted and/or scaled with the extent that holds it
 * @param[in] d Value
 * @param[in] state Structure set by #shift_scale_init
 * @note The result is in the extent of the result, beyond which the rounding
 * could place it
 */
static double
float8_shift_scale(double d, const ShiftScale *state)
{
  double first1 = DatumGetFloat8(state->first1);
  double last1 = DatumGetFloat8(state->last1);
  /* The first and last values are those of the result, not rounded again */
  if (d == DatumGetFloat8(state->first))
    return first1;
  if (d == DatumGetFloat8(state->last))
    return last1;
  double result;
  if (state->hasscale)
  {
    double first = DatumGetFloat8(state->first);
    double dist = d - first, width = state->dwidth;
    /* The width of the input can be beyond the largest double, which its half
     * is not */
    if (isinf(width))
    {
      dist = d * 0.5 - first * 0.5;
      width = DatumGetFloat8(state->last) * 0.5 - first * 0.5;
    }
    /* The ratio of two widths can leave the range that they are in */
    double scale = state->dwidth1 / width;
    result = first1 + (isnormal(scale) ? dist * scale :
      dist / width * state->dwidth1);
  }
  else
    result = state->hasshift ? d + DatumGetFloat8(state->delta) : d;
  return Min(Max(result, first1), last1);
}

/**
 * @brief Return a value shifted and/or scaled with the extent of the span, the
 * set or the temporal value that holds it
 * @param[in] value Value
 * @param[in] state Structure set by #shift_scale_init or
 * #tstz_shift_scale_init
 */
Datum
datum_shift_scale(Datum value, const ShiftScale *state)
{
  MeosType type = state->basetype;
  if (type == T_FLOAT8)
    return Float8GetDatum(float8_shift_scale(DatumGetFloat8(value), state));
  if (type == T_TIMESTAMPTZ)
  {
    uint64 dist = extent_width(state->first, value, type);
    uint64 first1 = (uint64) DatumGetTimestampTz(state->first1);
    if (! state->hasscale)
      return TimestampTzGetDatum((TimestampTz) (first1 + dist));
    /* The microsecond nearest to the exact instant, a tie going to the even
     * timestamp */
    uint128 prod = (uint128) dist * state->width1;
    uint64 t = first1 + (uint64) (prod / state->width);
    uint64 rem = (uint64) (prod % state->width), left = state->width - rem;
    if (rem > left || (rem == left && t % 2 != 0))
      t++;
    return TimestampTzGetDatum((TimestampTz) t);
  }
  if (! state->hasscale)
    return state->hasshift ? datum_add(value, state->delta, type) : value;
  /* The offset is at most the width of the result, thus its sum with the first
   * value is in the range of the type */
  uint64 offset = (uint64) ((uint128) extent_width(state->first, value, type) *
    state->width1 / state->width);
  if (type == T_INT8)
    return Int64GetDatum((int64) ((uint64) DatumGetInt64(state->first1) +
      offset));
  return Int32GetDatum((int32) (DatumGetInt32(state->first1) +
    (int64) offset));
}

/**
 * @brief Set as inclusive the bounds of a span computed from another one when
 * the rounding of a float gives the same value for both
 * @param[in,out] s Span
 */
static void
span_close_single(Span *s)
{
  if (datum_eq(s->lower, s->upper, s->basetype))
    s->lower_inc = s->upper_inc = true;
  return;
}

/**
 * @brief Return a number or timestamptz span shifted and/or scaled with the
 * extent of the span set or the temporal value that holds it
 * @param[in] s Span
 * @param[in] state Structure set by #shift_scale_init or
 * #tstz_shift_scale_init
 */
void
numspan_delta_scale_iter(Span *s, const ShiftScale *state)
{
  assert(s); assert(state);
  /* Integer spans have exclusive upper bound */
  s->lower = datum_shift_scale(s->lower, state);
  s->upper = span_incr_bound(datum_shift_scale(
    span_decr_bound(s->upper, s->basetype), state), s->basetype);
  span_close_single(s);
  return;
}

/**
 * @brief Return true if the timestamps between two bounds hold a microsecond
 * @details The first and last whole microseconds are set in the output
 * arguments: a bound is a whole microsecond, and an exclusive one is moved a
 * microsecond inward
 * @param[in] lower,upper Bounds
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @param[out] first,last First and last whole microseconds, the first after
 * the last where the bounds hold none; either may be NULL
 */
bool
tstz_bounds_whole_us(TimestampTz lower, TimestampTz upper, bool lower_inc,
  bool upper_inc, TimestampTz *first, TimestampTz *last)
{
  TimestampTz lo = lower + (lower_inc ? 0 : 1);
  TimestampTz hi = upper - (upper_inc ? 0 : 1);
  if (first)
    *first = lo;
  if (last)
    *last = hi;
  return lo <= hi;
}

/**
 * @brief Return a number span shifted and/or scaled by two values (iterator
 * function)
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @param[in] width Width of the result
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 * @param[out] state Structure that shifts and/or scales the values of the span
 * @return False, after raising an error, when a bound or the width of a span
 * to scale is out of range
 */
bool
numspan_shift_scale_iter(Span *s, Datum shift, Datum width, bool hasshift,
  bool haswidth, ShiftScale *state)
{
  assert(s); assert(state);
  /* Integer spans have exclusive upper bound */
  if (! shift_scale_init(s->lower, span_decr_bound(s->upper, s->basetype),
        shift, width, s->basetype, hasshift, haswidth, state))
    return false;
  Datum upper = state->last1;
  if (span_canon_basetype(s->basetype) &&
      ! datum_add_in_range(upper, 1, s->basetype, &upper))
    return false;
  s->lower = state->first1;
  s->upper = upper;
  span_close_single(s);
  return true;
}

/**
 * @brief Shift and/or scale the extent of a collection of timestamps by two
 * intervals, as #numspan_shift_scale_iter does for the one of numbers
 * @param[in,out] s Extent
 * @param[in] shift Interval to shift the extent @nullable
 * @param[in] duration Interval for the duration of the result @nullable
 * @param[out] state Structure that shifts and/or scales the timestamps of the
 * collection
 * @return False, after raising an error, when a bound is out of range
 */
bool
tstzspan_shift_scale_iter(Span *s, const Interval *shift,
  const Interval *duration, ShiftScale *state)
{
  assert(s); assert(state);
  if (! tstz_shift_scale_init(DatumGetTimestampTz(s->lower),
        DatumGetTimestampTz(s->upper), shift, duration, state))
    return false;
  s->lower = state->first1;
  s->upper = state->last1;
  return true;
}

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return a number span shifted and/or scaled by two values
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @param[in] width Width of the result
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 */
Span *
numspan_shift_scale(const Span *s, Datum shift, Datum width, bool hasshift,
  bool haswidth)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NUMSPAN(s, NULL);
  if (! ensure_one_true(hasshift, haswidth) ||
      (haswidth && ! ensure_positive_datum(width, s->basetype)))
    return NULL;

  /* Copy the input span to the result */
  Span *result = span_copy(s);
  /* Shift and/or scale the resulting span */
  ShiftScale state;
  if (! numspan_shift_scale_iter(result, shift, width, hasshift, haswidth,
        &state) ||
      ! ensure_finite_span_bounds(result))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_base_timestamp
 * @brief Return a timestamptz shifted by an interval
 * @param[in] t Timestamp
 * @param[in] interv Interval to shift the instant
 * @errval DT_NOEND
 * @csqlfn #Timestamptz_shift()
 */
TimestampTz
timestamptz_shift(TimestampTz t, const Interval *interv)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(interv, DT_NOEND);
  return add_timestamptz_interval(t, (Interval *) interv);
}

/**
 * @ingroup meos_base_timestamp
 * @brief Return the microseconds from the Unix epoch of a timestamptz
 * @details A binding converts a timestamptz to the timestamp of its host
 * through this function and back through #unix_us_to_timestamptz, so that
 * every binding answers the same count for the same timestamptz. The count is
 * exact where the Unix seconds #float8_to_timestamptz reads are a double.
 * @param[in] t Timestamp
 * @errval INT64_MAX
 */
int64
timestamptz_to_unix_us(TimestampTz t)
{
  int64 result;
  /* Ensure the validity of the arguments: an infinite timestamp is outside
   * the range of timestamps and has no count, and the count of a timestamp
   * near the end of the range exceeds the range of a 64-bit integer */
  if (! IS_VALID_TIMESTAMP(t) || unlikely(pg_add_s64_overflow(t,
        DELTA_UNIX_POSTGRES_EPOCH * USECS_PER_SEC, &result)))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "timestamp out of range");
    return INT64_MAX;
  }
  return result;
}

/**
 * @ingroup meos_base_timestamp
 * @brief Return the timestamptz of a count of microseconds from the Unix epoch
 * @details The exact counterpart of #float8_to_timestamptz, which reads the
 * Unix seconds as a double
 * @param[in] us Microseconds from the Unix epoch
 * @errval DT_NOEND
 * @see #timestamptz_to_unix_us
 */
TimestampTz
unix_us_to_timestamptz(int64 us)
{
  TimestampTz result;
  /* Ensure the validity of the arguments, as the addition of an offset to a
   * timestamp refuses a result outside the range of timestamps */
  if (unlikely(pg_sub_s64_overflow(us, DELTA_UNIX_POSTGRES_EPOCH *
        USECS_PER_SEC, &result)) || ! IS_VALID_TIMESTAMP(result))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "timestamp out of range");
    return DT_NOEND;
  }
  return result;
}

/**
 * @ingroup meos_base_timestamp
 * @brief Return the milliseconds from the Unix epoch of a timestamptz
 * @details A binding whose host counts its timestamps in milliseconds
 * converts a timestamptz to them through this function and back through
 * #unix_ms_to_timestamptz. The microseconds below a millisecond are dropped
 * toward the past, so the instant a microsecond before the Unix epoch has the
 * count -1. Every timestamptz of the range has a count, including those whose
 * count of microseconds #timestamptz_to_unix_us cannot state.
 * @param[in] t Timestamp
 * @errval INT64_MAX
 * @see #timestamptz_to_unix_us
 */
int64
timestamptz_to_unix_ms(TimestampTz t)
{
  /* Ensure the validity of the arguments: an infinite timestamp is outside
   * the range of timestamps and has no count */
  if (! IS_VALID_TIMESTAMP(t))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "timestamp out of range");
    return INT64_MAX;
  }
  /* The milliseconds from the PostgreSQL epoch, rounded toward the past */
  int64 ms = t / 1000;
  if (t % 1000 < 0)
    ms--;
  /* A timestamp of the range is far enough from the bounds of a 64-bit
   * integer counted in milliseconds that adding the offset of the epochs
   * cannot overflow */
  return ms + DELTA_UNIX_POSTGRES_EPOCH * INT64CONST(1000);
}

/**
 * @ingroup meos_base_timestamp
 * @brief Return the timestamptz of a count of milliseconds from the Unix epoch
 * @details A count whose timestamptz is outside the range of timestamps is
 * refused, including one whose microseconds exceed a 64-bit integer, so a
 * binding passes its host's count unchanged and reads the refusal from
 * #meos_errno
 * @param[in] ms Milliseconds from the Unix epoch
 * @errval DT_NOEND
 * @see #timestamptz_to_unix_ms
 */
TimestampTz
unix_ms_to_timestamptz(int64 ms)
{
  int64 pgms;
  TimestampTz result;
  /* Ensure the validity of the arguments: the count is moved to the
   * PostgreSQL epoch before it is scaled, so that a timestamp of the range
   * whose microseconds from the Unix epoch exceed a 64-bit integer is
   * reached, and a count whose scaling overflows is outside the range */
  if (unlikely(pg_sub_s64_overflow(ms,
        DELTA_UNIX_POSTGRES_EPOCH * INT64CONST(1000), &pgms)) ||
      unlikely(pg_mul_s64_overflow(pgms, 1000, &result)) ||
      ! IS_VALID_TIMESTAMP(result))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "timestamp out of range");
    return DT_NOEND;
  }
  return result;
}

/**
 * @ingroup meos_base_timestamp
 * @brief Return the microseconds from the Unix epoch of a timestamp
 * @details A binding converts a timestamp to the timestamp of its host
 * through this function and back through #unix_us_to_timestamp, as
 * #timestamptz_to_unix_us converts a timestamptz
 * @param[in] ts Timestamp
 * @errval INT64_MAX
 */
int64
timestamp_to_unix_us(Timestamp ts)
{
  /* A timestamp counts microseconds from the PostgreSQL epoch as a
   * timestamptz does, without a time zone */
  return timestamptz_to_unix_us((TimestampTz) ts);
}

/**
 * @ingroup meos_base_timestamp
 * @brief Return the timestamp of a count of microseconds from the Unix epoch
 * @param[in] us Microseconds from the Unix epoch
 * @errval DT_NOEND
 * @see #timestamp_to_unix_us
 */
Timestamp
unix_us_to_timestamp(int64 us)
{
  /* A timestamp counts microseconds from the PostgreSQL epoch as a
   * timestamptz does, without a time zone */
  return (Timestamp) unix_us_to_timestamptz(us);
}

/**
 * @ingroup meos_base_date
 * @brief Return the days from the Unix epoch of a date
 * @details A binding converts a date to the date of its host through this
 * function and back through #unix_days_to_date, as #timestamptz_to_unix_us
 * converts a timestamptz
 * @param[in] d Date
 * @errval INT_MAX
 */
int32
date_to_unix_days(DateADT d)
{
  /* Ensure the validity of the arguments: an infinite date has no count, and
   * the count of every finite date fits in 32 bits since the last date
   * counted from the PostgreSQL epoch is later than the Unix one */
  if (DATE_NOT_FINITE(d))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "date out of range");
    return INT_MAX;
  }
  return d + (POSTGRES_EPOCH_JDATE - UNIX_EPOCH_JDATE);
}

/**
 * @ingroup meos_base_date
 * @brief Return the date of a count of days from the Unix epoch
 * @param[in] days Days from the Unix epoch
 * @errval DATEVAL_NOEND
 * @see #date_to_unix_days
 */
DateADT
unix_days_to_date(int32 days)
{
  DateADT result;
  /* Ensure the validity of the arguments, as the addition of an offset to a
   * date refuses a result outside the range of dates */
  if (unlikely(pg_sub_s32_overflow(days, POSTGRES_EPOCH_JDATE -
        UNIX_EPOCH_JDATE, &result)) || ! IS_VALID_DATE(result))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "date out of range");
    return DATEVAL_NOEND;
  }
  return result;
}

/**
 * @ingroup meos_base_interval
 * @brief Return in the last three arguments the months, the days and the
 * microseconds of an interval
 * @details A binding converts an interval to the duration of its host
 * through this function and back through #interval_from_parts, as
 * #timestamptz_to_unix_us converts a timestamptz. The three parts are those
 * the interval holds: a day of an interval is not 24 hours across a change of
 * the offset of a time zone, nor a month a number of days, so a host duration
 * counting time alone states an interval whose months and days are zero.
 * @param[in] interv Interval
 * @param[out] months Months
 * @param[out] days Days
 * @param[out] us Microseconds
 * @errval false
 */
bool
interval_to_parts(const Interval *interv, int32 *months, int32 *days,
  int64 *us)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(interv, false); VALIDATE_NOT_NULL(months, false);
  VALIDATE_NOT_NULL(days, false); VALIDATE_NOT_NULL(us, false);
  /* An infinite interval has no parts a host states */
  if (INTERVAL_NOT_FINITE(interv))
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "interval out of range");
    return false;
  }
  *months = interv->month;
  *days = interv->day;
  *us = interv->time;
  return true;
}

/**
 * @ingroup meos_base_interval
 * @brief Return the interval of a number of months, days and microseconds
 * @details The exact counterpart of #interval_make, which reads the seconds
 * as a double
 * @param[in] months Months
 * @param[in] days Days
 * @param[in] us Microseconds
 * @errval NULL
 * @see #interval_to_parts
 */
Interval *
interval_from_parts(int32 months, int32 days, int64 us)
{
  Interval *result = palloc(sizeof(Interval));
  result->month = months;
  result->day = days;
  result->time = us;
  /* Ensure the validity of the arguments: the three parts of an infinite
   * interval are the extreme values of their types, which state no finite
   * interval */
  if (INTERVAL_NOT_FINITE(result))
  {
    pfree(result);
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "interval out of range");
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_base_time
 * @brief Return in the last argument the microseconds from midnight of a time
 * @details A binding converts a time to the time of its host through this
 * function and back through #time_from_parts, as #timetz_to_parts converts a
 * time with time zone
 * @param[in] time Time
 * @param[out] us Microseconds from midnight
 * @errval false
 */
bool
time_to_parts(TimeADT time, int64 *us)
{
  /* Ensure the validity of the arguments, as a time is a count within a day */
  VALIDATE_NOT_NULL(us, false);
  if (time < 0 || time > USECS_PER_DAY)
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "time out of range");
    return false;
  }
  *us = time;
  return true;
}

/**
 * @ingroup meos_base_time
 * @brief Return the time of a number of microseconds from midnight
 * @param[in] us Microseconds from midnight, from 0 to 24:00:00
 * @errval INT64_MAX
 * @see #time_to_parts
 */
TimeADT
time_from_parts(int64 us)
{
  /* Ensure the validity of the arguments, as a time refuses a count outside
   * a day */
  if (us < 0 || us > USECS_PER_DAY)
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "time out of range");
    return INT64_MAX;
  }
  return (TimeADT) us;
}

/**
 * @ingroup meos_base_time
 * @brief Return in the last two arguments the microseconds from midnight and
 * the offset from UTC of a time with time zone
 * @details A binding converts a time with time zone to the time of its host
 * through this function and back through #timetz_from_parts, as
 * #timestamptz_to_unix_us converts a timestamptz. The offset is in seconds
 * east of UTC, as ISO 8601 and the hosts state it: a time with time zone
 * holds the seconds west of UTC, so that `12:00:00+01` has the offset 3600.
 * @param[in] timetz Time with time zone
 * @param[out] us Microseconds from midnight
 * @param[out] offset Seconds east of UTC
 * @errval false
 */
bool
timetz_to_parts(const TimeTzADT *timetz, int64 *us, int32 *offset)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(timetz, false); VALIDATE_NOT_NULL(us, false);
  VALIDATE_NOT_NULL(offset, false);
  *us = timetz->time;
  *offset = - timetz->zone;
  return true;
}

/**
 * @ingroup meos_base_time
 * @brief Return the time with time zone of a number of microseconds from
 * midnight and an offset from UTC
 * @param[in] us Microseconds from midnight, from 0 to 24:00:00
 * @param[in] offset Seconds east of UTC
 * @errval NULL
 * @see #timetz_to_parts
 */
TimeTzADT *
timetz_from_parts(int64 us, int32 offset)
{
  /* Ensure the validity of the arguments, as a time with time zone refuses a
   * time outside a day and an offset beyond the one PostgreSQL reads */
  if (us < 0 || us > USECS_PER_DAY)
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE, "time out of range");
    return NULL;
  }
  if (offset < - TZDISP_LIMIT || offset > TZDISP_LIMIT)
  {
    meos_error(ERROR, MEOS_ERR_DATETIME_OUT_OF_RANGE,
      "time zone displacement out of range");
    return NULL;
  }
  TimeTzADT *result = palloc(sizeof(TimeTzADT));
  result->time = us;
  result->zone = - offset;
  return result;
}

/**
 * @ingroup meos_internal_setspan_transf
 * @brief Return a timestamptz span shifted and/or scaled by two intervals
 * @param[in] s Span
 * @param[in] shift Interval to shift the bounds, NULL for none
 * @param[in] duration Duration of the result, NULL for none
 * @pre At least one of the two intervals is given
 * @csqlfn #Tstzspan_shift(), #Tstzspan_scale(), #Tstzspan_shift_scale()
 */
Span *
tstzspan_shift_scale_intl(const Span *s, const Interval *shift,
  const Interval *duration)
{
  assert(s); assert(s->spantype == T_TSTZSPAN); assert(shift || duration);
  assert(! duration || positive_duration(duration));
  assert(! shift || ! INTERVAL_NOT_FINITE(shift));
  /* Shift and/or scale the period */
  TimestampTz lower = DatumGetTimestampTz(s->lower);
  TimestampTz upper = DatumGetTimestampTz(s->upper);
  if (! span_bounds_shift_scale_time(shift, duration, &lower, &upper))
    return NULL;
  Span *result = span_copy(s);
  result->lower = TimestampTzGetDatum(lower);
  result->upper = TimestampTzGetDatum(upper);
  return result;
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz span shifted by an interval
 * @param[in] s Span
 * @param[in] shift Interval to shift the bounds
 * @csqlfn #Tstzspan_shift()
 */
Span *
tstzspan_shift(const Span *s, const Interval *shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL); VALIDATE_NOT_NULL(shift, NULL);
  if (! ensure_finite_interval(shift))
    return NULL;
  return tstzspan_shift_scale_intl(s, shift, NULL);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz span scaled by an interval
 * @param[in] s Span
 * @param[in] duration Duration of the result
 * @csqlfn #Tstzspan_scale()
 */
Span *
tstzspan_scale(const Span *s, const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_positive_duration(duration))
    return NULL;
  return tstzspan_shift_scale_intl(s, NULL, duration);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a timestamptz span shifted and scaled by two intervals
 * @param[in] s Span
 * @param[in] shift Interval to shift the bounds
 * @param[in] duration Duration of the result
 * @csqlfn #Tstzspan_shift_scale()
 */
Span *
tstzspan_shift_scale(const Span *s, const Interval *shift,
  const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL); VALIDATE_NOT_NULL(shift, NULL);
  VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_finite_interval(shift))
    return NULL;
  if (! ensure_positive_duration(duration))
    return NULL;
  return tstzspan_shift_scale_intl(s, shift, duration);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return an integer span shifted by a value
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @csqlfn #Numspan_shift()
 */
Span *
intspan_shift(const Span *s, int32 shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSPAN(s, NULL);
  return numspan_shift_scale(s, Int32GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return an integer span scaled to a width
 * @param[in] s Span
 * @param[in] width Width of the result
 * @csqlfn #Numspan_scale()
 */
Span *
intspan_scale(const Span *s, int32 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSPAN(s, NULL);
  return numspan_shift_scale(s, 0, Int32GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return an integer span shifted by a value and scaled to a width
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @param[in] width Width of the result
 * @csqlfn #Numspan_shift_scale()
 */
Span *
intspan_shift_scale(const Span *s, int32 shift, int32 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_INTSPAN(s, NULL);
  return numspan_shift_scale(s, Int32GetDatum(shift), Int32GetDatum(width),
    true, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a big integer span shifted by a value
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @csqlfn #Numspan_shift()
 */
Span *
bigintspan_shift(const Span *s, int64 shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, NULL);
  return numspan_shift_scale(s, Int64GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a big integer span scaled to a width
 * @param[in] s Span
 * @param[in] width Width of the result
 * @csqlfn #Numspan_scale()
 */
Span *
bigintspan_scale(const Span *s, int64 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, NULL);
  return numspan_shift_scale(s, 0, Int64GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a big integer span shifted by a value and scaled to a width
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @param[in] width Width of the result
 * @csqlfn #Numspan_shift_scale()
 */
Span *
bigintspan_shift_scale(const Span *s, int64 shift, int64 width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_BIGINTSPAN(s, NULL);
  return numspan_shift_scale(s, Int64GetDatum(shift), Int64GetDatum(width),
    true, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span shifted by a value
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @csqlfn #Numspan_shift()
 */
Span *
floatspan_shift(const Span *s, double shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  if (! ensure_finite(shift))
    return NULL;
  return numspan_shift_scale(s, Float8GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span scaled to a width
 * @param[in] s Span
 * @param[in] width Width of the result
 * @csqlfn #Numspan_scale()
 */
Span *
floatspan_scale(const Span *s, double width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  if (! ensure_finite(width))
    return NULL;
  return numspan_shift_scale(s, 0, Float8GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a float span shifted by a value and scaled to a width
 * @param[in] s Span
 * @param[in] shift Value for shifting the bounds
 * @param[in] width Width of the result
 * @csqlfn #Numspan_shift_scale()
 */
Span *
floatspan_shift_scale(const Span *s, double shift, double width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_FLOATSPAN(s, NULL);
  if (! ensure_finite(shift) || ! ensure_finite(width))
    return NULL;
  return numspan_shift_scale(s, Float8GetDatum(shift), Float8GetDatum(width),
    true, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a date span shifted by a number of days
 * @param[in] s Span
 * @param[in] shift Number of days for shifting the bounds
 * @csqlfn #Numspan_shift()
 */
Span *
datespan_shift(const Span *s, int shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, NULL);
  return numspan_shift_scale(s, Int32GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a date span scaled to a width in days
 * @param[in] s Span
 * @param[in] width Width of the result in days
 * @csqlfn #Numspan_scale()
 */
Span *
datespan_scale(const Span *s, int width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, NULL);
  return numspan_shift_scale(s, 0, Int32GetDatum(width), false, true);
}

/**
 * @ingroup meos_setspan_transf
 * @brief Return a date span shifted by a number of days and scaled to a width
 * in days
 * @param[in] s Span
 * @param[in] shift Number of days for shifting the bounds
 * @param[in] width Width of the result in days
 * @csqlfn #Numspan_shift_scale()
 */
Span *
datespan_shift_scale(const Span *s, int shift, int width)
{
  /* Ensure the validity of the arguments */
  VALIDATE_DATESPAN(s, NULL);
  return numspan_shift_scale(s, Int32GetDatum(shift), Int32GetDatum(width),
    true, true);
}

/*****************************************************************************
 * Spans function
 *****************************************************************************/

/**
 * @ingroup meos_setspan_bbox_split
 * @brief Return an array of spans from the values of a set
 * @param[in] s Set
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_spans()
 */
Span *
set_spans(const Set *s, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  /* Output the composing spans */
  Span *result = palloc(sizeof(Span) * s->count);
  for (int i = 0; i < s->count; i++)
    set_set_subspan(s, i, i, &result[i]);
  *count = s->count;
  return result;
}

/**
 * @ingroup meos_setspan_bbox_split
 * @brief Return an array of N spans from the values of a set
 * @param[in] s Set
 * @param[in] span_count Number of spans
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_split_n_spans()
 */
Span *
set_split_n_spans(const Set *s, int span_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_set_spantype(s->settype))
    return NULL;
  if (! ensure_positive(span_count))
    return NULL;

  Span *result = palloc(sizeof(Span) * s->count);
  /* Output the composing spans */
  if (s->count <= span_count)
  {
    for (int i = 0; i < s->count; i++)
      set_set_subspan(s, i, i, &result[i]);
    *count = s->count;
    return result;
  }

  /* Merge consecutive values to reach the maximum number of span */
  /* Minimum number of values merged together in an output span */
  int size = s->count / span_count;
  /* Number of output spans that result from merging (size + 1) values */
  int remainder = s->count % span_count;
  int i = 0; /* Loop variable for input values */
  for (int k = 0; k < span_count; k++)
  {
    int j = i + size;
    if (k < remainder)
      j++;
    set_set_subspan(s, i, j - 1, &result[k]);
    i = j;
  }
  assert(i == s->count);
  *count = span_count;
  return result;
}

/**
 * @ingroup meos_setspan_bbox_split
 * @brief Return an array of N spans obtained by merging the boxes of the
 * consecutive elements of a set, each time the consecutive pair whose union
 * adds the least size to theirs
 * @details The merge twin of #set_split_n_spans, by #bbox_merge_n
 * @param[in] s Set
 * @param[in] span_count Number of boxes
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Set_merge_n_spans()
 */
Span *
set_merge_n_spans(const Set *s, int span_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_set_spantype(s->settype))
    return NULL;
  if (! ensure_positive(span_count))
    return NULL;

  Span *result = set_spans(s, count);
  if (result)
    *count = bbox_merge_n(result->spantype, result, *count, span_count, &span_adjust,
      &span_size);
  return result;
}

/**
 * @ingroup meos_setspan_bbox_split
 * @brief Return an array of spans obtained by merging the boxes of the
 * consecutive elements of a set, each time the consecutive pair whose union
 * adds the least size to theirs, until a box holds on average a number of
 * them
 * @details The merge twin of the function splitting each N elements, by
 * #bbox_merge_each_n
 * @param[in] s Set
 * @param[in] elems_per_span Number of input elements merged into an output box
 * on average
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Set_merge_each_n_spans()
 */
Span *
set_merge_each_n_spans(const Set *s, int elems_per_span, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_set_spantype(s->settype))
    return NULL;
  if (! ensure_positive(elems_per_span))
    return NULL;

  Span *result = set_spans(s, count);
  if (result)
    *count = bbox_merge_each_n(result->spantype, result, *count, elems_per_span,
      &span_adjust, &span_size);
  return result;
}

/**
 * @ingroup meos_setspan_bbox_split
 * @brief Return an array of spans obtained by merging the boxes of the
 * consecutive elements of a set into those a query of the width of a query
 * span is expected to read least
 * @details The query twin of #set_merge_n_spans, by #bbox_merge_query: the
 * width of the query span is the extent of the query, its position is not
 * read
 * @param[in] s Set
 * @param[in] query Query span, of the span type of the set
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Set_merge_query_spans()
 */
Span *
set_merge_query_spans(const Set *s, const Span *query, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL); VALIDATE_NOT_NULL(query, NULL);
  if (! ensure_set_spantype(s->settype) ||
      ! ensure_span_isof_type(query, basetype_spantype(s->basetype)))
    return NULL;

  Span *result = set_spans(s, count);
  if (result)
    *count = bbox_merge_query(result->spantype, result, *count, query,
      &span_adjust, &span_query_size);
  return result;
}


/**
 * @ingroup meos_setspan_bbox_split
 * @brief Return an array of spans from a set obtained by merging consecutive
 * elements
 * @param[in] s Set
 * @param[in] elems_per_span Number of elements merged into an ouput span
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Set_split_each_n_spans()
 */
Span *
set_split_each_n_spans(const Set *s, int elems_per_span, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_set_spantype(s->settype))
    return NULL;
  if (! ensure_positive(elems_per_span))
    return NULL;

  int nspans = ceil((double) s->count / (double) elems_per_span);
  Span *result = palloc(sizeof(Span) * nspans);
  int k = 0;
  for (int i = 0; i < s->count; ++i)
  {
    if (i % elems_per_span == 0)
      value_set_span(SET_VAL_N(s, i), s->basetype, &result[k++]);
    else
    {
      Span span;
      value_set_span(SET_VAL_N(s, i), s->basetype, &span);
      span_expand(&span, &result[k - 1]);
    }
  }
  assert(k == nspans);
  *count = k;
  return result;
}

/*****************************************************************************
 * Comparison functions for defining B-tree indexes
 *****************************************************************************/

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the two spans are equal
 * @note The function #span_cmp() is not used to increase efficiency
 * @param[in] s1,s2 Sets
 * @csqlfn #Span_eq()
 */
bool
span_eq(const Span *s1, const Span *s2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_span_span(s1, s2))
    return false;

  /* The bounds are compared as values of the base type, as #set_eq compares
   * the values of a set, so that the zeros of both signs, equal as doubles,
   * make equal spans as #span_cmp holds them */
  if (s1->lower_inc != s2->lower_inc || s1->upper_inc != s2->upper_inc ||
      datum_ne(s1->lower, s2->lower, s1->basetype) ||
      datum_ne(s1->upper, s2->upper, s1->basetype))
    return false;
  return true;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first span is different from the second one
 * @param[in] s1,s2 Sets
 * @csqlfn #Span_ne()
 */
bool
span_ne(const Span *s1, const Span *s2)
{
  return (! span_eq(s1, s2));
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return -1, 0, or 1 depending on whether the first span is less than,
 * equal to, or greater than the second one
 * @param[in] s1,s2 Sets
 * @errval INT_MAX
 * @note Function used for B-tree comparison
 * @csqlfn #Span_cmp()
 */
int
span_cmp(const Span *s1, const Span *s2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_span_span(s1, s2))
    return INT_MAX;

  int cmp = datum_cmp(s1->lower, s2->lower, s1->basetype);
  if (cmp != 0)
    return cmp;
  if (s1->lower_inc != s2->lower_inc)
    return s1->lower_inc ? -1 : 1;
  cmp = datum_cmp(s1->upper, s2->upper, s1->basetype);
  if (cmp != 0)
    return cmp;
  if (s1->upper_inc != s2->upper_inc)
    return s1->upper_inc ? 1 : -1;
  return 0;
}

/* Inequality operators using the span_cmp function */

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first span is less than the second one
 * @param[in] s1,s2 Spans
 * @csqlfn #Span_lt()
 */
bool
span_lt(const Span *s1, const Span *s2)
{
  return span_cmp(s1, s2) < 0;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first span is less than or equal to the second one
 * @param[in] s1,s2 Spans
 * @csqlfn #Span_le()
 */
bool
span_le(const Span *s1, const Span *s2)
{
  return span_cmp(s1, s2) <= 0;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first span is greater than or equal to the second
 * one
 * @param[in] s1,s2 Spans
 * @csqlfn #Span_ge()
 */
bool
span_ge(const Span *s1, const Span *s2)
{
  return span_cmp(s1, s2) >= 0;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return true if the first span is greater than the second one
 * @param[in] s1,s2 Spans
 * @csqlfn #Span_gt()
 */
bool
span_gt(const Span *s1, const Span *s2)
{
  return span_cmp(s1, s2) > 0;
}

/*****************************************************************************
 * Functions for defining hash indexes
 *****************************************************************************/

/**
 * @ingroup meos_setspan_comp
 * @brief Return the 32-bit hash of a span
 * @param[in] s Span
 * @errval UINT32_MAX
 * @csqlfn #Span_hash()
 */
uint32
span_hash(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, UINT32_MAX);

  /* Create flags from the lower_inc and upper_inc values */
  char flags = '\0';
  if (s->lower_inc)
    flags |= 0x01;
  if (s->upper_inc)
    flags |= 0x02;

  /* Create type from the spantype and basetype values */
  uint16 type = ((uint16) (s->spantype) << 8) | (uint16) (s->basetype);
  uint32 type_hash = hash_bytes_uint32((int32) type);

  /* Apply the hash function to each bound */
  uint32 lower_hash = datum_hash(s->lower, s->basetype);
  uint32 upper_hash = datum_hash(s->upper, s->basetype);

  /* Merge hashes of flags, type, and bounds */
  uint32 result = hash_bytes_uint32((uint32) flags);
  result ^= type_hash;
  result = pg_rotate_left32(result, 1);
  result ^= lower_hash;
  result = pg_rotate_left32(result, 1);
  result ^= upper_hash;

  return result;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return the 64-bit hash of a span using a seed
 * @param[in] s Span
 * @param[in] seed Seed
 * @errval UINT64_MAX
 * @csqlfn #Span_hash_extended()
 */
uint64
span_hash_extended(const Span *s, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, UINT64_MAX);

  char flags = '\0';
  /* Create flags from the lower_inc and upper_inc values */
  if (s->lower_inc)
    flags |= 0x01;
  if (s->upper_inc)
    flags |= 0x02;

  /* Create type from the spantype and basetype values */
  uint16 type = ((uint16) (s->spantype) << 8) | (uint16) (s->basetype);
  uint64 type_hash = hash_uint32_extended((uint32) type, seed);

  /* Apply the hash function to each bound */
  uint64 lower_hash = int64_hash_extended(s->lower, seed);
  uint64 upper_hash = int64_hash_extended(s->upper, seed);

  /* Merge hashes of flags and bounds */
  uint64 result = hash_uint32_extended((uint32) flags, seed);
  result ^= type_hash;
  result = ROTATE_HIGH_AND_LOW_32BITS(result);
  result ^= lower_hash;
  result = ROTATE_HIGH_AND_LOW_32BITS(result);
  result ^= upper_hash;

  return result;
}

/*****************************************************************************
 * Sort keys
 *****************************************************************************/

/**
 * @brief Return the number of bytes the bounds of a span take in a sort key
 * @param[in] basetype Base type of the span
 */
size_t
span_sortkey_body_size(MeosType basetype)
{
  return 2 * (datum_sortkey_size(basetype) + 1);
}

/**
 * @brief Write the bounds of a span into a sort key
 * @details The bounds are written in the order #span_cmp compares them: the
 * lower bound, whether it is exclusive, the upper bound, whether it is
 * inclusive, so that an inclusive lower bound precedes an exclusive one and
 * an inclusive upper bound follows an exclusive one
 * @param[in] s Span
 * @param[out] out Buffer of #span_sortkey_body_size bytes
 * @return The first byte after the bounds
 */
uint8_t *
span_sortkey_body(const Span *s, uint8_t *out)
{
  size_t n = datum_sortkey_size(s->basetype);
  datum_sortkey_put(s->lower, s->basetype, out);
  out += n;
  *out++ = s->lower_inc ? 0 : 1;
  datum_sortkey_put(s->upper, s->basetype, out);
  out += n;
  *out++ = s->upper_inc ? 1 : 0;
  return out;
}

/**
 * @ingroup meos_internal_setspan_comp
 * @brief Return the sort key of a span
 * @details The key is the span type followed by the bounds, each written most
 * significant byte first, so that comparing two keys byte by byte as unsigned
 * values orders the spans as #span_cmp does and two spans have the same key
 * when #span_eq holds
 * @param[in] s Span
 * @param[out] size Number of bytes of the key
 * @see #span_sortkey
 */
uint8 *
span_sortkey_intl(const Span *s, size_t *size)
{
  assert(s); assert(size); assert(datum_sortkey_size(s->basetype) > 0);
  *size = 1 + span_sortkey_body_size(s->basetype);
  uint8_t *result = palloc(*size);
  result[0] = s->spantype;
  span_sortkey_body(s, result + 1);
  return result;
}

/**
 * @ingroup meos_setspan_comp
 * @brief Return the sort key of a span, the bytes whose unsigned byte order
 * is the order of #span_cmp and whose byte equality is #span_eq
 * @param[in] s Span
 * @param[out] size Number of bytes of the key
 * @errval NULL
 */
uint8 *
span_sortkey(const Span *s, size_t *size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL); VALIDATE_NOT_NULL(size, NULL);
  return span_sortkey_intl(s, size);
}

/******************************************************************************/
