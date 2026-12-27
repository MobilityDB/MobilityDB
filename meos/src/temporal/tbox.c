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
 * @brief Functions for temporal bounding boxes
 */

#include "temporal/tbox.h"

/* C */
#include <assert.h>
#include <limits.h>
#include <math.h>
/* PostgreSQL */
#include "common/hashfn.h"
#include "port/pg_bitutils.h"
#include "utils/timestamp.h"
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/meos_catalog.h"
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/temporal.h"
#include "temporal/tnumber_mathfuncs.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/** Buffer size for input and output of TBox values */
#define TBOX_MAXLEN    128

/*****************************************************************************
 * Parameter tests
 *****************************************************************************/

/**
 * @brief Ensure that a temporal boxes have the same dimensionality
 */
bool
ensure_same_dimensionality_tbox(const TBox *box1, const TBox *box2)
{
  if (MEOS_FLAGS_GET_X(box1->flags) == MEOS_FLAGS_GET_X(box2->flags) &&
      MEOS_FLAGS_GET_T(box1->flags) == MEOS_FLAGS_GET_T(box2->flags))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "The boxes must be of the same dimensionality");
  return false;
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_box_inout
 * @brief Return a temporal box from its Well-Known Text (WKT) representation
 * @details Examples of input:
 * @code
 * TBOX X([1.0, 4.0)) -> only value
 * TBOX XT([1.0, 4.0),[2001-01-01, 2001-01-02]) -> value and time
 * TBOX T([2001-01-01, 2001-01-02]) -> only time
 * @endcode
 * where the commas are optional.
 * @errval NULL
 * @param[in] str String
 * @csqlfn #Tbox_in(), #Tbox_from_text()
 */
TBox *
tbox_in(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL);
  return tbox_parse(&str);
}

/**
 * @ingroup meos_box_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal box
 * @param[in] bbox Temporal box
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out Size of the result, the terminating null character
 * included
 * @errval NULL
 * @csqlfn #Tbox_out(), #Tbox_as_text()
 */
char *
tbox_out(const TBox *bbox, int maxdd, size_t *size_out)
{
  size_t str_size;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(size_out, NULL);
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  static size_t size = TBOX_MAXLEN + 1;
  char *result = palloc(size);
  char *span = NULL, *period = NULL;
  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);
  assert(hasx || hast);

  /* Generate the strings for the span and/or the period */
  if (hasx)
    span = span_out(&bbox->span, maxdd, &str_size);
  if (hast)
    /* The second argument is not used for periods */
    period = span_out(&bbox->period, maxdd, &str_size);
  if ((hasx && ! span) || (hast && ! period))
  {
    if (span)
      pfree(span);
    if (period)
      pfree(period);
    pfree(result);
    return NULL;
  }

  /* Print the box */
  if (hasx)
  {
    const char *spantype = (bbox->span.basetype == T_INT4) ? "INT" :
      (bbox->span.basetype == T_INT8) ? "BIGINT" : "FLOAT";
    if (hast)
      snprintf(result, size, "TBOX%s XT(%s,%s)", spantype, span, period);
    else
      snprintf(result, size, "TBOX%s X(%s)", spantype, span);
  }
  else if (hast) /* make compiler quiet */
    snprintf(result, size, "TBOX T(%s)", period);

  if (hasx)
    pfree(span);
  if (hast)
    pfree(period);
  return cstring_size(result, size_out);
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/
/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from a number span and a timestamptz span
 * @param[in] s Value span @nullable
 * @param[in] p Time span @nullable
 * @errval NULL
 */
TBox *
tbox_make(const Span *s, const Span *p)
{
  /* Ensure the validity of the arguments */
  if (! ensure_one_not_null((void *) s, (void *) p) ||
      (s && ! ensure_numspan_type(s->spantype)) || 
      (p && ! ensure_span_isof_type(p, T_TSTZSPAN)))
    return NULL;
  /* Note: zero-fill is done in function tbox_set */
  TBox *result = palloc(sizeof(TBox));
  tbox_set(s, p, result);
  return result;
}

/**
 * @ingroup meos_internal_box_constructor
 * @brief Return in the last argument a temporal box constructed from a number
 * span and a timestamptz span
 * @param[in] s Value span
 * @param[in] p Time span
 * @param[out] bbox Result
 * @note This function is equivalent to #tbox_make without memory allocation
 */
void
tbox_set(const Span *s, const Span *p, TBox *bbox)
{
  /* At least on of the X or T dimensions should be given */
  assert(s || p); assert(bbox);
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(bbox, 0, sizeof(TBox));
  if (s)
  {
    memcpy(&bbox->span, s, sizeof(Span));
    MEOS_FLAGS_SET_X(bbox->flags, true);
  }
  if (p)
  {
    memcpy(&bbox->period, p, sizeof(Span));
    MEOS_FLAGS_SET_T(bbox->flags, true);
  }
  return;
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a copy of a temporal box
 * @param[in] bbox Temporal box
 */
TBox *
tbox_copy(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);

  TBox *result = palloc(sizeof(TBox));
  memcpy(result, bbox, sizeof(TBox));
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_box_constructor
 * @brief Return a temporal box from an integer and a timestamptz
 * @param[in] value Value
 * @param[in] basetype Type of the value
 * @param[in] t Timestamp
 * @csqlfn #Number_timestamptz_to_tbox()
 */
TBox *
number_timestamptz_to_tbox(Datum value, MeosType basetype, TimestampTz t)
{
  /* A box holds a time span of finite timestamps only */
  if (! ensure_finite_timestamptz(t))
    return NULL;
  Span s, p;
  MeosType spantype = basetype_spantype(basetype);
  span_set(value, value, true, true, basetype, spantype, &s);
  Datum dt = TimestampTzGetDatum(t);
  span_set(dt, dt, true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &p);
  return tbox_make(&s, &p);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from an integer and a timestamptz
 * @param[in] i Value
 * @param[in] t Timestamp
 * @csqlfn #Number_timestamptz_to_tbox()
 */
TBox *
int_timestamptz_to_tbox(int32 i, TimestampTz t)
{
  return number_timestamptz_to_tbox(Int32GetDatum(i), T_INT4, t);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from a big integer and a timestamptz
 * @param[in] i Value
 * @param[in] t Timestamp
 * @csqlfn #Number_timestamptz_to_tbox()
 */
TBox *
bigint_timestamptz_to_tbox(int64 i, TimestampTz t)
{
  return number_timestamptz_to_tbox(Int64GetDatum(i), T_INT8, t);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from a float and a timestamptz
 * @param[in] d Value
 * @param[in] t Timestamp
 * @csqlfn #Number_timestamptz_to_tbox()
 */
TBox *
float_timestamptz_to_tbox(double d, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(d))
    return NULL;
  return number_timestamptz_to_tbox(Float8GetDatum(d), T_FLOAT8, t);
}

/**
 * @ingroup meos_internal_box_constructor
 * @brief Return a temporal box from an integer and a timestamptz span
 * @param[in] value Value
 * @param[in] basetype Type of the value
 * @param[in] s Time span
 * @csqlfn #Number_tstzspan_to_tbox()
 */
TBox *
number_tstzspan_to_tbox(Datum value, MeosType basetype, const Span *s)
{
  assert(s);
  MeosType spantype = basetype_spantype(basetype);
  Span s1;
  span_set(value, value, true, true, basetype, spantype, &s1);
  return tbox_make(&s1, s);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from an integer and a timestamptz span
 * @param[in] i Value
 * @param[in] s Time span
 * @csqlfn #Number_tstzspan_to_tbox()
 */
TBox *
int_tstzspan_to_tbox(int32 i, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  return number_tstzspan_to_tbox(Int32GetDatum(i), T_INT4, s);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from a big integer and a timestamptz span
 * @param[in] i Value
 * @param[in] s Time span
 * @csqlfn #Number_tstzspan_to_tbox()
 */
TBox *
bigint_tstzspan_to_tbox(int64 i, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  return number_tstzspan_to_tbox(Int64GetDatum(i), T_INT8, s);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from a float and a timestamptz span
 * @param[in] d Value
 * @param[in] s Time span
 * @csqlfn #Number_tstzspan_to_tbox()
 */
TBox *
float_tstzspan_to_tbox(double d, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  if (! ensure_finite(d))
    return NULL;
  return number_tstzspan_to_tbox(Float8GetDatum(d), T_FLOAT8, s);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from a number span and a timestamptz
 * @param[in] s Value span
 * @param[in] t Timestamp
 * @csqlfn #Numspan_timestamptz_to_tbox()
 */
TBox *
numspan_timestamptz_to_tbox(const Span *s, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NUMSPAN(s, NULL);
  if (! ensure_finite_timestamptz(t))
    return NULL;

  Datum dt = TimestampTzGetDatum(t);
  Span p;
  span_set(dt, dt, true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &p);
  return tbox_make(s, &p);
}

/**
 * @ingroup meos_box_constructor
 * @brief Return a temporal box from a number span and a timestamptz span
 * @param[in] s Value span
 * @param[in] p Time span
 * @csqlfn #Numspan_tstzspan_to_tbox()
 */
TBox *
numspan_tstzspan_to_tbox(const Span *s, const Span *p)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NUMSPAN(s, NULL); VALIDATE_TSTZSPAN(p, NULL);
  return tbox_make(s, p);
}

/*****************************************************************************
 * Conversion functions
 * The set functions start by setting the output argument box to 0
 *****************************************************************************/

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a number
 * @param[in] value Value
 * @param[in] basetype Type of the value
 * @param[out] bbox Result
 */
void
number_set_tbox(Datum value, MeosType basetype, TBox *bbox)
{
  assert(bbox); assert(tnumber_basetype(basetype));
  Span s;
  MeosType spantype = basetype_spantype(basetype);
  span_set(value, value, true, true, basetype, spantype, &s);
  tbox_set(&s, NULL, bbox);
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a number into a temporal box
 * @param[in] value Value
 * @param[in] basetype Type of the value
 * @csqlfn #Number_to_tbox()
 */
TBox *
number_tbox(Datum value, MeosType basetype)
{
  if (! ensure_tnumber_basetype(basetype))
    return NULL;
  TBox *result = palloc(sizeof(TBox));
  number_set_tbox(value, basetype, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from an
 * integer
 * @param[in] i Value
 * @param[out] bbox Result
 */
void
int_set_tbox(int i, TBox *bbox)
{
  assert(bbox);
  number_set_tbox(Int32GetDatum(i), T_INT4, bbox);
  return;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert an integer into a temporal box
 * @param[in] i Value
 * @csqlfn #Number_to_tbox()
 */
TBox *
int_to_tbox(int32 i)
{
  TBox *result = palloc(sizeof(TBox));
  int_set_tbox(i, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a big
 * integer
 * @param[in] i Value
 * @param[out] box Result
 */
void
bigint_set_tbox(int64 i, TBox *box)
{
  assert(box);
  number_set_tbox(Int64GetDatum(i), T_INT8, box);
  return;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a big integer into a temporal box
 * @param[in] i Value
 * @csqlfn #Number_to_tbox()
 */
TBox *
bigint_to_tbox(int64 i)
{
  TBox *result = palloc(sizeof(TBox));
  bigint_set_tbox(i, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a float
 * @param[in] d Value
 * @param[out] bbox Result
 */
void
float_set_tbox(double d, TBox *bbox)
{
  assert(bbox);
  number_set_tbox(Float8GetDatum(d), T_FLOAT8, bbox);
  return;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a float into a temporal box
 * @param[in] d Value
 * @csqlfn #Number_to_tbox(), #Numeric_to_tbox()
 */
TBox *
float_to_tbox(double d)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(d))
    return NULL;
  TBox *result = palloc(sizeof(TBox));
  float_set_tbox(d, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a
 * timestamptz
 * @param[in] t Timestamp
 * @param[out] bbox Result
 */
void
timestamptz_set_tbox(TimestampTz t, TBox *bbox)
{
  assert(bbox);
  Span p;
  Datum dt = TimestampTzGetDatum(t);
  span_set(dt, dt, true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &p);
  tbox_set(NULL, &p, bbox);
  return;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a timestamptz into a temporal box
 * @param[in] t Timestamp
 * @csqlfn #Timestamptz_to_tbox()
 */
TBox *
timestamptz_to_tbox(TimestampTz t)
{
  /* A box holds a time span of finite timestamps only */
  if (! ensure_finite_timestamptz(t))
    return NULL;
  TBox *result = palloc(sizeof(TBox));
  timestamptz_set_tbox(t, result);
  return result;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a number
 * set
 * @param[in] s Set
 * @param[out] bbox Result
 */
void
numset_set_tbox(const Set *s, TBox *bbox)
{
  assert(s); assert(bbox); assert(numset_type(s->settype));
  Span span;
  set_set_span(s, &span);
  tbox_set(&span, NULL, bbox);
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a
 * timestamptz set
 * @param[in] s Set
 * @param[out] bbox Result
 */
void
tstzset_set_tbox(const Set *s, TBox *bbox)
{
  assert(s); assert(bbox); assert(s->settype == T_TSTZSET);
  Span p;
  set_set_span(s, &p);
  tbox_set(NULL, &p, bbox);
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a number or a timestamptz set into a temporal box
 * @param[in] s Set
 * @csqlfn #Set_to_tbox()
 */
TBox *
set_tbox(const Set *s)
{
  assert(s);
  TBox *result = palloc(sizeof(TBox));
  if (numset_type(s->settype))
    numset_set_tbox(s, result);
  else if (s->settype == T_TSTZSET)
    tstzset_set_tbox(s, result);
  else
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Unknown set type for converting to temporal box: %s",
      meostype_name(s->settype));
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a number or a timestamptz set into a temporal box
 * @param[in] s Set
 * @csqlfn #Set_to_tbox()
 */
TBox *
set_to_tbox(const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  return set_tbox(s);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a number
 * span
 * @param[in] s Span
 * @param[out] bbox Result
 */
void
numspan_set_tbox(const Span *s, TBox *bbox)
{
  assert(s); assert(bbox); assert(numspan_type(s->spantype));
  tbox_set(s, NULL, bbox);
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a
 * timestamptz span
 * @param[in] s Span
 * @param[out] bbox Result
 */
void
tstzspan_set_tbox(const Span *s, TBox *bbox)
{
  assert(s); assert(bbox); assert(s->spantype == T_TSTZSPAN);
  tbox_set(NULL, s, bbox);
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Return in the last argument a temporal box constructed from a
 * timestamptz span set
 * @param[in] ss Span set
 * @param[out] bbox Result
 * @note Mirrors #tstzspanset_set_stbox: the box takes the span bounding the
 * span set
 */
void
tstzspanset_set_tbox(const SpanSet *ss, TBox *bbox)
{
  assert(ss); assert(bbox); assert(ss->spansettype == T_TSTZSPANSET);
  tstzspan_set_tbox(&ss->span, bbox);
  return;
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a number span into a temporal box
 * @param[in] s Span
 * @csqlfn #Span_to_tbox()
 */
TBox *
span_tbox(const Span *s)
{
  assert(s); assert(span_tbox_type(s->spantype));
  TBox *result = palloc(sizeof(TBox));
  if (numspan_type(s->spantype))
    numspan_set_tbox(s, result);
  else /* s->spantype == T_TSTZSPAN */
    tstzspan_set_tbox(s, result);
  return result;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a number span into a temporal box
 * @param[in] s Span
 * @csqlfn #Span_to_tbox()
 */
TBox *
span_to_tbox(const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_span_tbox_type(s->spantype))
    return NULL;
  return span_tbox(s);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a number span set into a temporal box
 * @param[in] ss Span set
 * @csqlfn #Spanset_to_tbox()
 */
TBox *
spanset_tbox(const SpanSet *ss)
{
  assert(ss); assert(span_tbox_type(ss->spantype));
  TBox *result = palloc(sizeof(TBox));
  if (tnumber_spantype(ss->spantype))
    tbox_set(&ss->span, NULL, result);
  else /* ss->spantype == T_TSTZSPAN */
    tbox_set(NULL, &ss->span, result);
  return result;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a number span set into a temporal box
 * @param[in] ss Span set
 * @csqlfn #Spanset_to_tbox()
 * @note This function is only used in MEOS since for MobilityDB we use the
 * #spanset_tbox_slice function for obtaining the first bytes of the spanset
 * to get the precomputed span bounding box
 */
TBox *
spanset_to_tbox(const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, NULL);
  if (! ensure_span_tbox_type(ss->spantype))
    return NULL;
  return spanset_tbox(ss);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a temporal box into a big integer span
 * @param[in] box Temporal box
 * @csqlfn #Tbox_to_bigintspan()
 */
Span *
tbox_bigintspan(const TBox *box)
{
  assert(box); assert(MEOS_FLAGS_GET_X(box->flags));
  MeosType basetype = box->span.basetype;
  if (basetype == T_INT8)
    return span_copy(&box->span);
  /* Convert the span to a big integer span */
  Span *result = palloc(sizeof(Span));
  if (basetype == T_INT4)
    intspan_set_bigintspan(&box->span, result);
  else /* basetype == T_FLOAT8 */
    floatspan_set_bigintspan(&box->span, result);
  return result;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a temporal box into a big integer span
 * @param[in] bbox Temporal box
 * @csqlfn #Tbox_to_bigintspan()
 */
Span *
tbox_to_bigintspan(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags))
    return NULL;
  return tbox_bigintspan(bbox);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a temporal box into an integer span
 * @param[in] box Temporal box
 * @csqlfn #Tbox_to_intspan()
 */
Span *
tbox_intspan(const TBox *box)
{
  assert(box); assert(MEOS_FLAGS_GET_X(box->flags));
  if (box->span.basetype == T_INT4)
    return span_copy(&box->span);
  /* Convert the span to an integer span */
  Span *result = palloc(sizeof(Span));
  if (box->span.basetype == T_INT8)
    bigintspan_set_intspan(&box->span, result);
  else
    floatspan_set_intspan(&box->span, result);
  return result;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a temporal box into an integer span
 * @param[in] bbox Temporal box
 * @csqlfn #Tbox_to_intspan()
 */
Span *
tbox_to_intspan(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags))
    return NULL;
  return tbox_intspan(bbox);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a temporal box into a float span
 * @param[in] box Temporal box
 * @csqlfn #Tbox_to_floatspan()
 */
Span *
tbox_floatspan(const TBox *box)
{
  assert(box); assert(MEOS_FLAGS_GET_X(box->flags));
  if (box->span.basetype == T_FLOAT8)
    return span_copy(&box->span);
  /* Convert the integer span to a float span */
  Span *result = palloc(sizeof(Span));
  if (box->span.basetype == T_INT4)
    intspan_set_floatspan(&box->span, result);
  else /* box->span.basetype == T_INT8 */
    bigintspan_set_floatspan(&box->span, result);
  return result;
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a temporal box into a float span
 * @param[in] bbox Temporal box
 * @csqlfn #Tbox_to_floatspan()
 */
Span *
tbox_to_floatspan(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags))
    return NULL;
  return tbox_floatspan(bbox);
}

/**
 * @ingroup meos_internal_box_conversion
 * @brief Convert a temporal box into a timestamptz span
 * @param[in] box Temporal box
 * @csqlfn #Tbox_to_tstzspan()
 */
Span *
tbox_tstzspan(const TBox *box)
{
  assert(box); assert(MEOS_FLAGS_GET_T(box->flags));
  return span_copy(&box->period);
}

/**
 * @ingroup meos_box_conversion
 * @brief Convert a temporal box into a timestamptz span
 * @param[in] bbox Temporal box
 * @csqlfn #Tbox_to_tstzspan()
 */
Span *
tbox_to_tstzspan(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_T(T_TBOX, bbox->flags))
    return NULL;
  return tbox_tstzspan(bbox);
}

/**
 * @ingroup meos_box_conversion
 * @brief Return the value span of a temporal box, an integer, a big integer or
 * a float span as the box holds
 * @details Where #tbox_to_intspan, #tbox_to_bigintspan and #tbox_to_floatspan
 * convert the value span to their own type, this returns it in the type the
 * box holds, as #tnumber_to_span does for a temporal number. No SQL function
 * answers it: a SQL function returns one span type, and the box type holds
 * three.
 * @param[in] bbox Temporal box
 */
Span *
tbox_to_span(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags))
    return NULL;
  return span_copy(&bbox->span);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_box_accessor
 * @brief Return true if a temporal box has value dimension
 * @param[in] bbox Temporal box
 * @csqlfn #Tbox_hasx()
 */
bool
tbox_hasx(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false);
  return MEOS_FLAGS_GET_X(bbox->flags);
}

/**
 * @ingroup meos_box_accessor
 * @brief Return true if a temporal box has time dimension
 * @param[in] bbox Temporal box
 * @csqlfn #Tbox_hast()
 */
bool
tbox_hast(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false);
  return MEOS_FLAGS_GET_T(bbox->flags);
}

/**
 * @brief Return in the last argument a big integer bound of a temporal box as
 * a double
 * @details A double holds every 32-bit integer and every float bound exactly,
 * but only the big integers up to 2^53. Narrowing a larger one answers a
 * neighbouring value, so it is refused and the exact bound is read from the
 * value span of the box instead.
 * @param[in] i Bound
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 */
static bool
tbox_bigint_bound_double(int64 i, double *result)
{
  double d = (double) i;
  if ((int64) d != i)
  {
    meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
      "The big integer bound of the box is not representable as a double. "
      "Received: " INT64_FORMAT ". Read it from bigintspan(box) instead", i);
    return false;
  }
  *result = d;
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the minimum X value of a temporal box as
 * a double
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_xmin()
 */
bool
tbox_xmin(const TBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  if (bbox->span.basetype == T_INT8)
    return tbox_bigint_bound_double(DatumGetInt64(bbox->span.lower), result);
  *result = datum_double(bbox->span.lower, bbox->span.basetype);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the minimum X value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 */
bool
tboxint_xmin(const TBox *bbox, int *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_INTSPAN))
    return false;
  *result = DatumGetInt32(bbox->span.lower);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the minimum X value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 */
bool
tboxbigint_xmin(const TBox *bbox, int64 *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_BIGINTSPAN))
    return false;
  *result = DatumGetInt64(bbox->span.lower);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the minimum X value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 */
bool
tboxfloat_xmin(const TBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_FLOATSPAN) )
    return false;
  *result = DatumGetFloat8(bbox->span.lower);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument whether the minimum X value of a temporal
 * box is inclusive
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_xmin_inc()
 */
bool
tbox_xmin_inc(const TBox *bbox, bool *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  *result = DatumGetBool(bbox->span.lower_inc);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the maximum X value of a temporal box as
 * a double 
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_xmax()
 */
bool
tbox_xmax(const TBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  if (bbox->span.basetype == T_INT4)
    /* Integer spans are canonicalized, i.e., the upper bound is exclusive */
    *result = (double) (DatumGetInt32(bbox->span.upper) - 1);
  else if (bbox->span.basetype == T_INT8)
    /* Integer spans are canonicalized, i.e., the upper bound is exclusive */
    return tbox_bigint_bound_double(DatumGetInt64(bbox->span.upper) - 1, result);
  else
    *result = DatumGetFloat8(bbox->span.upper);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the maximum X value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 */
bool
tboxint_xmax(const TBox *bbox, int *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_INTSPAN))
    return false;
  *result = DatumGetInt32(bbox->span.upper) - 1;
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the maximum X value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 */
bool
tboxbigint_xmax(const TBox *bbox, int64 *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_BIGINTSPAN))
    return false;
  *result = DatumGetInt64(bbox->span.upper) - 1;
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the maximum X value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 */
bool
tboxfloat_xmax(const TBox *bbox, double *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_FLOATSPAN))
    return false;
  *result = DatumGetFloat8(bbox->span.upper);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument whether the maximum X value of a temporal
 * box is inclusive
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_xmax_inc()
 */
bool
tbox_xmax_inc(const TBox *bbox, bool *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_X(bbox->flags))
    return false;
  *result = DatumGetBool(bbox->span.upper_inc);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the minimum T value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_tmin()
 */
bool
tbox_tmin(const TBox *bbox, TimestampTz *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;

  *result = DatumGetTimestampTz(bbox->period.lower);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument whether the minimum T value of a temporal
 * box is inclusive
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_tmin_inc()
 */
bool
tbox_tmin_inc(const TBox *bbox, bool *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;

  *result = DatumGetBool(bbox->period.lower_inc);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument the maximum T value of a temporal box
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_tmax()
 */
bool
tbox_tmax(const TBox *bbox, TimestampTz *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;

  *result = DatumGetTimestampTz(bbox->period.upper);
  return true;
}

/**
 * @ingroup meos_box_accessor
 * @brief Return in the last argument whether the maximum T value of a temporal
 * box is inclusive
 * @param[in] bbox Box
 * @param[out] result Result
 * @return True when the value is written
 * @errval false
 * @csqlfn #Tbox_tmax_inc()
 */
bool
tbox_tmax_inc(const TBox *bbox, bool *result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, false); VALIDATE_NOT_NULL(result, false);
  if (! MEOS_FLAGS_GET_T(bbox->flags))
    return false;

  *result = DatumGetBool(bbox->period.upper_inc);
  return true;
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the precision of the value span set to a
 * number of decimal places
 * @param[in] bbox Temporal box
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Tbox_round()
 */
TBox *
tbox_round(const TBox *bbox, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags) || ! ensure_not_negative(maxdd) ||
      ! ensure_span_isof_type(&bbox->span, T_FLOATSPAN))
    return NULL;
  TBox *result = tbox_copy(bbox);
  floatspan_round_set(&bbox->span, maxdd, &result->span);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_box_transf
 * @brief Return a temporal box with the value span shifted and/or scaled by
 * the values
 * @param[in] bbox Temporal box
 * @param[in] shift Value to shift the value span
 * @param[in] width Width of the result
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 */
TBox *
tbox_shift_scale_value(const TBox *bbox, Datum shift, Datum width,
  bool hasshift, bool haswidth)
{
  assert(bbox);
  /* Ensure the validity of the arguments */
  if (! ensure_has_X(T_TBOX, bbox->flags) || 
      ! ensure_one_true(hasshift, haswidth) ||
      ! ensure_span_isof_type(&bbox->span, bbox->span.spantype) ||
      (haswidth && ! ensure_positive_datum(width, bbox->span.basetype)))
    return NULL;

  /* Copy the input box to the result */
  TBox *result = tbox_copy(bbox);
  /* Shift and/or scale the span of the resulting box */
  Datum lower = bbox->span.lower;
  Datum upper = bbox->span.upper;
  span_bounds_shift_scale_value(shift, width, bbox->span.basetype, hasshift,
    haswidth, &lower, &upper);
  result->span.lower = lower;
  result->span.upper = upper;
  /* An infinite bound of a float span can give a bound with no value, see
   * #ensure_finite_result */
  if (bbox->span.basetype == T_FLOAT8 &&
      (! ensure_finite_result(DatumGetFloat8(lower)) ||
       ! ensure_finite_result(DatumGetFloat8(upper))))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal integer box with the value span shifted by a value
 * @param[in] bbox Temporal box
 * @param[in] shift Value for shifting the value span
 * @csqlfn #Tbox_shift_value()
 */
TBox *
tintbox_shift_value(const TBox *bbox, int shift)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_span_isof_type(&bbox->span, T_INTSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, Int32GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal integer box with the value span scaled to a width
 * @param[in] bbox Temporal box
 * @param[in] width Width of the result
 * @csqlfn #Tbox_scale_value()
 */
TBox *
tintbox_scale_value(const TBox *bbox, int width)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_span_isof_type(&bbox->span, T_INTSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, 0, Int32GetDatum(width), false, true);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal integer box with the value span shifted by a value
 * and scaled to a width
 * @param[in] bbox Temporal box
 * @param[in] shift Value for shifting the value span
 * @param[in] width Width of the result
 * @csqlfn #Tbox_shift_scale_value()
 */
TBox *
tintbox_shift_scale_value(const TBox *bbox, int shift, int width)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_span_isof_type(&bbox->span, T_INTSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, Int32GetDatum(shift),
    Int32GetDatum(width), true, true);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal big integer box with the value span shifted by a
 * value
 * @param[in] bbox Temporal box
 * @param[in] shift Value for shifting the value span
 * @csqlfn #Tbox_shift_value()
 */
TBox *
tbigintbox_shift_value(const TBox *bbox, int64 shift)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_span_isof_type(&bbox->span, T_BIGINTSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, Int64GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal big integer box with the value span scaled to a
 * width
 * @param[in] bbox Temporal box
 * @param[in] width Width of the result
 * @csqlfn #Tbox_scale_value()
 */
TBox *
tbigintbox_scale_value(const TBox *bbox, int64 width)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_span_isof_type(&bbox->span, T_BIGINTSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, 0, Int64GetDatum(width), false, true);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal big integer box with the value span shifted by a
 * value and scaled to a width
 * @param[in] bbox Temporal box
 * @param[in] shift Value for shifting the value span
 * @param[in] width Width of the result
 * @csqlfn #Tbox_shift_scale_value()
 */
TBox *
tbigintbox_shift_scale_value(const TBox *bbox, int64 shift, int64 width)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_span_isof_type(&bbox->span, T_BIGINTSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, Int64GetDatum(shift),
    Int64GetDatum(width), true, true);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal float box with the value span shifted by a value
 * @param[in] bbox Temporal box
 * @param[in] shift Value for shifting the value span
 * @csqlfn #Tbox_shift_value()
 */
TBox *
tfloatbox_shift_value(const TBox *bbox, double shift)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_finite(shift))
    return NULL;
  if (! ensure_span_isof_type(&bbox->span, T_FLOATSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, Float8GetDatum(shift), 0, true, false);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal float box with the value span scaled to a width
 * @param[in] bbox Temporal box
 * @param[in] width Width of the result
 * @csqlfn #Tbox_scale_value()
 */
TBox *
tfloatbox_scale_value(const TBox *bbox, double width)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_finite(width))
    return NULL;
  if (! ensure_span_isof_type(&bbox->span, T_FLOATSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, 0, Float8GetDatum(width), false, true);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal float box with the value span shifted by a value
 * and scaled to a width
 * @param[in] bbox Temporal box
 * @param[in] shift Value for shifting the value span
 * @param[in] width Width of the result
 * @csqlfn #Tbox_shift_scale_value()
 */
TBox *
tfloatbox_shift_scale_value(const TBox *bbox, double shift, double width)
{
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_finite(shift) || ! ensure_finite(width))
    return NULL;
  if (! ensure_span_isof_type(&bbox->span, T_FLOATSPAN))
    return NULL;
  return tbox_shift_scale_value(bbox, Float8GetDatum(shift),
    Float8GetDatum(width), true, true);
}

/**
 * @ingroup meos_internal_box_transf
 * @brief Return a temporal box with the time span shifted and/or scaled by
 * two intervals
 * @param[in] bbox Temporal box
 * @param[in] shift Interval to shift the time span, NULL for none
 * @param[in] duration Duration of the result, NULL for none
 * @pre The box has a time dimension and at least one of the two intervals is
 * given
 * @csqlfn #Tbox_shift_time(), #Tbox_scale_time(), #Tbox_shift_scale_time()
 */
TBox *
tbox_shift_scale_time_intl(const TBox *bbox, const Interval *shift,
  const Interval *duration)
{
  assert(bbox); assert(MEOS_FLAGS_GET_T(bbox->flags)); assert(shift || duration);
  assert(! duration || positive_duration(duration));
  /* Copy the input period to the result */
  TBox *result = tbox_copy(bbox);
  /* Shift and/or scale the resulting period */
  TimestampTz lower = DatumGetTimestampTz(bbox->period.lower);
  TimestampTz upper = DatumGetTimestampTz(bbox->period.upper);
  span_bounds_shift_scale_time(shift, duration, &lower, &upper);
  result->period.lower = TimestampTzGetDatum(lower);
  result->period.upper = TimestampTzGetDatum(upper);
  return result;
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the time span shifted by an interval
 * @param[in] bbox Temporal box
 * @param[in] shift Interval to shift the time span
 * @csqlfn #Tbox_shift_time()
 */
TBox *
tbox_shift_time(const TBox *bbox, const Interval *shift)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(shift, NULL);
  if (! ensure_has_T(T_TBOX, bbox->flags))
    return NULL;
  return tbox_shift_scale_time_intl(bbox, shift, NULL);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the time span scaled by an interval
 * @param[in] bbox Temporal box
 * @param[in] duration Duration of the result
 * @csqlfn #Tbox_scale_time()
 */
TBox *
tbox_scale_time(const TBox *bbox, const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_has_T(T_TBOX, bbox->flags) ||
      ! ensure_positive_duration(duration))
    return NULL;
  return tbox_shift_scale_time_intl(bbox, NULL, duration);
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the time span shifted and scaled by two
 * intervals
 * @param[in] bbox Temporal box
 * @param[in] shift Interval to shift the time span
 * @param[in] duration Duration of the result
 * @csqlfn #Tbox_shift_scale_time()
 */
TBox *
tbox_shift_scale_time(const TBox *bbox, const Interval *shift,
  const Interval *duration)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(shift, NULL);
  VALIDATE_NOT_NULL(duration, NULL);
  if (! ensure_has_T(T_TBOX, bbox->flags) ||
      ! ensure_positive_duration(duration))
    return NULL;
  return tbox_shift_scale_time_intl(bbox, shift, duration);
}

/**
 * @ingroup meos_internal_box_transf
 * @brief Return the second temporal box expanded with the first one
 * @param[in] box1 Temporal box
 * @param[in,out] box2 Temporal box
 */
void
tbox_expand(const TBox *box1, TBox *box2)
{
  assert(box1); assert(box2);
  if (MEOS_FLAGS_GET_X(box2->flags))
    span_expand(&box1->span, &box2->span);
  if (MEOS_FLAGS_GET_T(box2->flags))
    span_expand(&box1->period, &box2->period);
  return;
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the value span expanded/decreased by a big
 * integer
 * @param[in] bbox Temporal box
 * @param[in] i Value
 * @csqlfn #Tbox_expand_value()
 */
TBox *
tbigintbox_expand(const TBox *bbox, const int64 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_BIGINTSPAN))
    return NULL;
  /* When the value is negative, ensure that its absolute value is less than
   * the width of the span */
  if (i < 0 && llabs(i) >=
        /* Integer spans are always canonicalized */
        (DatumGetInt64(bbox->span.upper) - DatumGetInt64(bbox->span.lower) - 1))
    return NULL;

  TBox *result = tbox_copy(bbox);
  result->span.lower = Int64GetDatum(DatumGetInt64(result->span.lower) - i);
  result->span.upper = Int64GetDatum(DatumGetInt64(result->span.upper) + i);
  return result;
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the value span expanded/decreased by an
 * integer
 * @param[in] bbox Temporal box
 * @param[in] i Value
 * @csqlfn #Tbox_expand_value()
 */
TBox *
tintbox_expand(const TBox *bbox, const int i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags) || 
      ! ensure_span_isof_type(&bbox->span, T_INTSPAN))
    return NULL;
  /* When the value is negative, ensure that its absolute value is less than
   * the width of the span */ 
  if (i < 0 && abs(i) >=
        /* Integer spans are always canonicalized */
        (DatumGetInt32(bbox->span.upper) - DatumGetInt32(bbox->span.lower) - 1))
    return NULL;

  TBox *result = tbox_copy(bbox);
  result->span.lower = Int32GetDatum(DatumGetInt32(result->span.lower) - i);
  result->span.upper = Int32GetDatum(DatumGetInt32(result->span.upper) + i);
  return result;
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the value span expanded/decreased by a
 * double
 * @param[in] bbox Temporal box
 * @param[in] d Value
 * @csqlfn #Tbox_expand_value()
 */
TBox *
tfloatbox_expand(const TBox *bbox, const double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_X(T_TBOX, bbox->flags) ||
      ! ensure_span_isof_type(&bbox->span, T_FLOATSPAN) || ! ensure_finite(d))
    return NULL;
  /* When the value is negative, ensure that its absolute value is less than
   * the width of the span */ 
  if (d < 0.0 && fabs(d) >=
        (DatumGetFloat8(bbox->span.upper) - DatumGetFloat8(bbox->span.lower)))
    return NULL;

  TBox *result = tbox_copy(bbox);
  result->span.lower = Float8GetDatum(DatumGetFloat8(result->span.lower) - d);
  result->span.upper = Float8GetDatum(DatumGetFloat8(result->span.upper) + d);
  /* A bound beyond the largest double raises an error, as #numspan_expand
   * raises it */
  if (! ensure_finite_span_bounds(&result->span))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/**
 * @ingroup meos_internal_box_transf
 * @brief Return a temporal box with the value span expanded/decreased by a
 * value
 * @param[in] bbox Temporal box
 * @param[in] value Value
 * @param[in] basetype Base type
 * @csqlfn #Tbox_expand_value()
 */
TBox *
tbox_expand_value(const TBox *bbox, Datum value, MeosType basetype)
{
  /* Ensure the validity of the arguments */
  assert(bbox); assert(tnumber_basetype(basetype));
  /* A box with no X dimension carries no value base type, so the dimension is
   * read BEFORE the dispatch: the dispatch would otherwise report an unknown
   * base type where the absent dimension is what the caller needs. The expand
   * functions below hold the same check for their own callers */
  if (! ensure_has_X(T_TBOX, bbox->flags))
    return NULL;
  /* A temporal number carries one of THREE base types, and every arm below names
   * all three and then ERRORS. A binary test reads each remaining type as the
   * last one, so it hands an integer Datum to DatumGetFloat8, which reinterprets
   * the bits rather than converting the number, and a base type added later
   * inherits that silently instead of being reported */
  if (bbox->span.basetype == T_INT4)
  {
    /* If it is a temporal integer box */
    if (basetype == T_INT4)
      return tintbox_expand(bbox, DatumGetInt32(value));
    if (basetype == T_INT8)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Invalid value to expand box: " INT64_FORMAT, DatumGetInt64(value));
      return NULL;
    }
    if (basetype == T_FLOAT8)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Invalid value to expand box: %lf", DatumGetFloat8(value));
      return NULL;
    }
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown base type to expand box: %s", meostype_name(basetype));
    return NULL;
  }
  if (bbox->span.basetype == T_INT8)
  {
    /* If it is a temporal big integer box */
    if (basetype == T_INT8)
      return tbigintbox_expand(bbox, DatumGetInt64(value));
    if (basetype == T_INT4)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Invalid value to expand box: %d", DatumGetInt32(value));
      return NULL;
    }
    if (basetype == T_FLOAT8)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Invalid value to expand box: %lf", DatumGetFloat8(value));
      return NULL;
    }
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown base type to expand box: %s", meostype_name(basetype));
    return NULL;
  }
  if (bbox->span.basetype == T_FLOAT8)
  {
    /* If it is a temporal float box, an integer value converts to the box's own
     * representation, which is a double */
    if (basetype == T_INT4)
      return tfloatbox_expand(bbox, (double) DatumGetInt32(value));
    if (basetype == T_INT8)
      return tfloatbox_expand(bbox, (double) DatumGetInt64(value));
    if (basetype == T_FLOAT8)
      return tfloatbox_expand(bbox, DatumGetFloat8(value));
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown base type to expand box: %s", meostype_name(basetype));
    return NULL;
  }
  meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
    "Unknown base type of the temporal box: %s",
    meostype_name(bbox->span.basetype));
  return NULL;
}

/**
 * @ingroup meos_box_transf
 * @brief Return a temporal box with the time span expanded/decreased by an
 * interval
 * @param[in] bbox Temporal box
 * @param[in] interv Interval
 * @csqlfn #Tbox_expand_time()
 */
TBox *
tbox_expand_time(const TBox *bbox, const Interval *interv)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(interv, NULL);
  if (! ensure_has_T(T_TBOX, bbox->flags))
    return NULL;
  Span *s = tstzspan_expand(&bbox->period, interv);
  if (! s)
    return NULL;
  TBox *result = tbox_copy(bbox);
  memcpy(&result->period, s, sizeof(Span));
  pfree(s);
  return result;
}

/*****************************************************************************
 * Topological operators
 *****************************************************************************/

/**
 * @brief Set the ouput variables with the flag values of the boxes
 * @param[in] box1,box2 Input boxes
 * @param[out] hasx,hast Boolean variables
 */
static void
tbox_tbox_flags(const TBox *box1, const TBox *box2, bool *hasx, bool *hast)
{
  assert(box1); assert(box2); assert(hasx); assert(hast);
  *hasx = MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags);
  *hast = MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags);
  return;
}

/**
 * @brief Return true if two temporal boxes are valid for operations
 * @details The boxes are comparable when their value spans measure the same
 * quantity, which the span type states. A box carrying no value span states
 * none, so the pair is comparable whatever the other box holds. Which
 * dimensions an operation needs is the operation's own question, asked after
 * this one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_tbox_is_valid(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  /* Both boxes carry a value span here, so reading its type is what states
   * whether the two of them measure the same quantity */
  return ! MEOS_FLAGS_GET_X(box1->flags) || ! MEOS_FLAGS_GET_X(box2->flags) ||
    span_type_is_same(&box1->span, &box2->span);
}

/**
 * @brief Ensure that two temporal boxes are valid for operations
 * @details As #tbox_tbox_is_valid states
 * @param[in] box1,box2 Temporal boxes
 */
bool
ensure_valid_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (tbox_tbox_is_valid(box1, box2))
    return true;
  /* The span types differ, which the following reports */
  return ensure_same_span_type(&box1->span, &box2->span);
}

/**
 * @ingroup meos_internal_box_bbox_topo
 * @brief Return true if the first temporal box contains the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_contains(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hast;
  tbox_tbox_flags(box1, box2, &hasx, &hast);
  if (hasx && ! span_contains(&box1->span, &box2->span))
    return false;
  if (hast && ! span_contains(&box1->period, &box2->period))
    return false;
  return true;
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the first temporal box contains the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Contains_tbox_tbox()
 */
bool
contains_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return tbox_contains(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_topo
 * @brief Return true if the first temporal box is contained in the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_contained(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  return tbox_contains(box2, box1);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the first temporal box is contained in the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Contained_tbox_tbox()
 */
bool
contained_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return tbox_contained(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_topo
 * @brief Return true if two temporal boxes overlap
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_overlaps(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hast;
  tbox_tbox_flags(box1, box2, &hasx, &hast);
  if (hasx && ! span_overlaps(&box1->span, &box2->span))
    return false;
  if (hast && ! span_overlaps(&box1->period, &box2->period))
    return false;
  return true;
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if two temporal boxes overlap
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Overlaps_tbox_tbox()
 */
bool
overlaps_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return tbox_overlaps(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_topo
 * @brief Return true if two temporal boxes are equal in the common dimensions
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_same(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hast;
  tbox_tbox_flags(box1, box2, &hasx, &hast);
  if (hasx && ! span_eq(&box1->span, &box2->span))
    return false;
  if (hast && ! span_eq(&box1->period, &box2->period))
    return false;
  return true;
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if two temporal boxes are equal in the common dimensions
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Same_tbox_tbox()
 */
bool
same_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return tbox_same(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_topo
 * @brief Return true if two temporal boxes are adjacent
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_adjacent(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hast;
  tbox_tbox_flags(box1, box2, &hasx, &hast);
  /* Boxes are adjacent if they meet in every common dimension and touch in at
   * least one of them. A dimension in which the boxes are apart separates them
   * whatever the remaining dimensions do, so an adjacency in one dimension is
   * an adjacency of the boxes only when the others at least overlap */
  bool adjx = false, adjt = false;
  if (hasx)
  {
    adjx = span_adjacent(&box1->span, &box2->span);
    if (! adjx && ! span_overlaps(&box1->span, &box2->span))
      return false;
  }
  if (hast)
  {
    adjt = span_adjacent(&box1->period, &box2->period);
    if (! adjt && ! span_overlaps(&box1->period, &box2->period))
      return false;
  }
  return (adjx || adjt);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if two temporal boxes are adjacent
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Adjacent_tbox_tbox()
 */
bool
adjacent_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_common_dimension(box1->flags, box2->flags))
    return false;
  return tbox_adjacent(box1, box2);
}

/**
 * @ingroup meos_internal_box_bbox_topo
 * @brief Return true if the union of two temporal boxes is contiguous
 * @param[in] box1,box2 Temporal boxes
 * @note In every common dimension the boxes must overlap or meet at a value
 * that at least one of them includes. The second case is not the one of
 * #tbox_adjacent, which does not read the inclusive flags: the boxes (1,2) and
 * (2,3) are adjacent, but their union leaves out the value 2
 */
bool
tbox_contiguous(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_common_dimension(box1->flags, box2->flags));
  bool hasx, hast;
  tbox_tbox_flags(box1, box2, &hasx, &hast);
  if (hasx && ! span_contiguous(&box1->span, &box2->span))
    return false;
  if (hast && ! span_contiguous(&box1->period, &box2->period))
    return false;
  return true;
}


/*****************************************************************************
 * Position operators
 *****************************************************************************/

/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box is to the left of the second
 * one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_left(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_has_X(T_TBOX, box1->flags));
  assert(ensure_has_X(T_TBOX, box2->flags));
  return span_left(&box1->span, &box2->span);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box is to the left of the second
 * one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Left_tbox_tbox()
 */
bool
left_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_has_X(T_TBOX, box1->flags) ||
      ! ensure_has_X(T_TBOX, box2->flags))
    return false;
  return tbox_left(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box does not extend to the right
 * of the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_overleft(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_has_X(T_TBOX, box1->flags));
  assert(ensure_has_X(T_TBOX, box2->flags));
  return span_overleft(&box1->span, &box2->span);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box does not extend to the right
 * of the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Overleft_tbox_tbox()
 */
bool
overleft_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_has_X(T_TBOX, box1->flags) ||
      ! ensure_has_X(T_TBOX, box2->flags))
    return false;
  return tbox_overleft(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box is to the right of the second
 * one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_right(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_has_X(T_TBOX, box1->flags));
  assert(ensure_has_X(T_TBOX, box2->flags));
  return span_right(&box1->span, &box2->span);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box is to the right of the second
 * one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Right_tbox_tbox()
 */
bool
right_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_has_X(T_TBOX, box1->flags) || 
      ! ensure_has_X(T_TBOX, box2->flags))
    return false;
  return tbox_right(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box does not extend to the left of
 * the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_overright(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_valid_tbox_tbox(box1, box2));
  assert(ensure_has_X(T_TBOX, box1->flags));
  assert(ensure_has_X(T_TBOX, box2->flags));
  return span_overright(&box1->span, &box2->span);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box does not extend to the left of
 * the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Overright_tbox_tbox()
 */
bool
overright_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tbox_tbox(box1, box2) ||
      ! ensure_has_X(T_TBOX, box1->flags) || 
      ! ensure_has_X(T_TBOX, box2->flags))
    return false;
  return tbox_overright(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box is before the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_before(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_TBOX, box1->flags));
  assert(ensure_has_T(T_TBOX, box2->flags));
  return span_left(&box1->period, &box2->period);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box is before the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Before_tbox_tbox()
 */
bool
before_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_TBOX, box1->flags) || 
      ! ensure_has_T(T_TBOX, box2->flags))
    return false;
  return tbox_before(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box is not after the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_overbefore(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_TBOX, box1->flags));
  assert(ensure_has_T(T_TBOX, box2->flags));
  return span_overleft(&box1->period, &box2->period);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box is not after the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Overbefore_tbox_tbox()
 */
bool
overbefore_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_TBOX, box1->flags) || 
      ! ensure_has_T(T_TBOX, box2->flags))
    return false;
  return tbox_overbefore(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box is after the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_after(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_TBOX, box1->flags));
  assert(ensure_has_T(T_TBOX, box2->flags));
  return span_right(&box1->period, &box2->period);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box is after the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #After_tbox_tbox()
 */
bool
after_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_TBOX, box1->flags) || 
      ! ensure_has_T(T_TBOX, box2->flags))
    return false;
  return tbox_after(box1, box2);
}


/**
 * @ingroup meos_internal_box_bbox_pos
 * @brief Return true if the first temporal box is not before the second one
 * @param[in] box1,box2 Temporal boxes
 */
bool
tbox_overafter(const TBox *box1, const TBox *box2)
{
  assert(box1); assert(box2);
  assert(ensure_has_T(T_TBOX, box1->flags));
  assert(ensure_has_T(T_TBOX, box2->flags));
  return span_overright(&box1->period, &box2->period);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the first temporal box is not before the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Overafter_tbox_tbox()
 */
bool
overafter_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);
  if (! ensure_has_T(T_TBOX, box1->flags) || 
      ! ensure_has_T(T_TBOX, box2->flags))
    return false;
  return tbox_overafter(box1, box2);
}


/*****************************************************************************
 * Bounding box functions for a span and a temporal box
 *****************************************************************************/

/**
 * @brief Generic bounding box function for a span and a temporal box, which
 * applies a function on temporal boxes to the box of the span, as
 * #boxop_tnumber_numspan applies a function on spans to the value span of a
 * temporal number
 * @param[in] s Span
 * @param[in] box Temporal box
 * @param[in] func Bounding box function on temporal boxes
 * @param[in] invert True if the temporal box is the first argument of the
 * function
 */
static bool
boxop_span_tbox(const Span *s, const TBox *box,
  bool (*func)(const TBox *, const TBox *), bool invert)
{
  assert(s); assert(box); assert(func); assert(span_tbox_type(s->spantype));
  TBox box1;
  if (s->spantype == T_TSTZSPAN)
    tstzspan_set_tbox(s, &box1);
  else
    numspan_set_tbox(s, &box1);
  return invert ? func(box, &box1) : func(&box1, box);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a number span and a temporal box are
 * adjacent
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Adjacent_numspan_tbox()
 */
bool
adjacent_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &adjacent_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a number span are
 * adjacent
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Adjacent_tbox_numspan()
 */
bool
adjacent_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &adjacent_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a number span is contained in a temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Contained_numspan_tbox()
 */
bool
contained_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &contained_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box is contained in the box of a number span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Contained_tbox_numspan()
 */
bool
contained_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &contained_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a number span contains a temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Contains_numspan_tbox()
 */
bool
contains_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &contains_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box contains the box of a number span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Contains_tbox_numspan()
 */
bool
contains_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &contains_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a number span and a temporal box overlap
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Overlaps_numspan_tbox()
 */
bool
overlaps_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &overlaps_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a number span overlap
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Overlaps_tbox_numspan()
 */
bool
overlaps_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &overlaps_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a number span and a temporal box are equal
 * in the common dimensions
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Same_numspan_tbox()
 */
bool
same_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &same_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a number span are equal
 * in the common dimensions
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Same_tbox_numspan()
 */
bool
same_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &same_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span and a temporal box are
 * adjacent
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Adjacent_tstzspan_tbox()
 */
bool
adjacent_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &adjacent_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a timestamptz span are
 * adjacent
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Adjacent_tbox_tstzspan()
 */
bool
adjacent_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &adjacent_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span is contained in a
 * temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Contained_tstzspan_tbox()
 */
bool
contained_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &contained_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box is contained in the box of a timestamptz
 * span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Contained_tbox_tstzspan()
 */
bool
contained_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &contained_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span contains a temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Contains_tstzspan_tbox()
 */
bool
contains_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &contains_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box contains the box of a timestamptz span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Contains_tbox_tstzspan()
 */
bool
contains_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &contains_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span and a temporal box
 * overlap
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Overlaps_tstzspan_tbox()
 */
bool
overlaps_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &overlaps_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a timestamptz span
 * overlap
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Overlaps_tbox_tstzspan()
 */
bool
overlaps_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &overlaps_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span and a temporal box are
 * equal in the common dimensions
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Same_tstzspan_tbox()
 */
bool
same_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &same_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a timestamptz span are
 * equal in the common dimensions
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Same_tbox_tstzspan()
 */
bool
same_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &same_tbox_tbox, INVERT);
}

/*****************************************************************************/

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a number span is to the left of a temporal
 * box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Left_numspan_tbox()
 */
bool
left_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &left_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is to the left of the box of a number
 * span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Left_tbox_numspan()
 */
bool
left_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &left_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a number span does not extend to the right
 * of a temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Overleft_numspan_tbox()
 */
bool
overleft_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &overleft_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box does not extend to the right of the box
 * of a number span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Overleft_tbox_numspan()
 */
bool
overleft_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &overleft_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a number span does not extend to the left of
 * a temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Overright_numspan_tbox()
 */
bool
overright_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &overright_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box does not extend to the left of the box
 * of a number span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Overright_tbox_numspan()
 */
bool
overright_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &overright_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a number span is to the right of a temporal
 * box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Right_numspan_tbox()
 */
bool
right_numspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &right_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is to the right of the box of a number
 * span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Right_tbox_numspan()
 */
bool
right_tbox_numspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_numspan_type(s->spantype))
    return false;
  return boxop_span_tbox(s, bbox, &right_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span is after a temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #After_tstzspan_tbox()
 */
bool
after_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &after_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is after the box of a timestamptz span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #After_tbox_tstzspan()
 */
bool
after_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &after_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span is before a temporal box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Before_tstzspan_tbox()
 */
bool
before_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &before_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is before the box of a timestamptz span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Before_tbox_tstzspan()
 */
bool
before_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &before_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span is not before a temporal
 * box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Overafter_tstzspan_tbox()
 */
bool
overafter_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &overafter_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is not before the box of a timestamptz
 * span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Overafter_tbox_tstzspan()
 */
bool
overafter_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &overafter_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span is not after a temporal
 * box
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @csqlfn #Overbefore_tstzspan_tbox()
 */
bool
overbefore_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &overbefore_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is not after the box of a timestamptz
 * span
 * @param[in] bbox Temporal box
 * @param[in] s Span
 * @csqlfn #Overbefore_tbox_tstzspan()
 */
bool
overbefore_tbox_tstzspan(const TBox *bbox, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_span_isof_type(s, T_TSTZSPAN))
    return false;
  return boxop_span_tbox(s, bbox, &overbefore_tbox_tbox, INVERT);
}


/*****************************************************************************
 * Bounding box functions for a span set and a temporal box
 *****************************************************************************/

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span set and a temporal box
 * are adjacent
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Adjacent_tstzspanset_tbox()
 */
bool
adjacent_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &adjacent_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a timestamptz span set
 * are adjacent
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Adjacent_tbox_tstzspanset()
 */
bool
adjacent_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &adjacent_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span set is contained in a
 * temporal box
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Contained_tstzspanset_tbox()
 */
bool
contained_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &contained_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box is contained in the box of a
 * timestamptz span
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Contained_tbox_tstzspanset()
 */
bool
contained_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &contained_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span set contains a temporal
 * box
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Contains_tstzspanset_tbox()
 */
bool
contains_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &contains_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box contains the box of a timestamptz span
 * set
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Contains_tbox_tstzspanset()
 */
bool
contains_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &contains_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span set and a temporal box
 * overlap
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Overlaps_tstzspanset_tbox()
 */
bool
overlaps_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &overlaps_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a timestamptz span set
 * overlap
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Overlaps_tbox_tstzspanset()
 */
bool
overlaps_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &overlaps_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if the box of a timestamptz span set and a temporal box
 * are equal in the common dimensions
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Same_tstzspanset_tbox()
 */
bool
same_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &same_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_topo
 * @brief Return true if a temporal box and the box of a timestamptz span set
 * are equal in the common dimensions
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Same_tbox_tstzspanset()
 */
bool
same_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &same_tbox_tbox, INVERT);
}

/*****************************************************************************/

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span set is after a temporal
 * box
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #After_tstzspanset_tbox()
 */
bool
after_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &after_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is after the box of a timestamptz span
 * set
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #After_tbox_tstzspanset()
 */
bool
after_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &after_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span set is before a temporal
 * box
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Before_tstzspanset_tbox()
 */
bool
before_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &before_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is before the box of a timestamptz span
 * set
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Before_tbox_tstzspanset()
 */
bool
before_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &before_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span set is not before a
 * temporal box
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Overafter_tstzspanset_tbox()
 */
bool
overafter_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &overafter_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is not before the box of a timestamptz
 * span
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Overafter_tbox_tstzspanset()
 */
bool
overafter_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &overafter_tbox_tbox, INVERT);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if the box of a timestamptz span set is not after a
 * temporal box
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @csqlfn #Overbefore_tstzspanset_tbox()
 */
bool
overbefore_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &overbefore_tbox_tbox, INVERT_NO);
}

/**
 * @ingroup meos_box_bbox_pos
 * @brief Return true if a temporal box is not after the box of a timestamptz
 * span
 * @param[in] bbox Temporal box
 * @param[in] ss Span set
 * @csqlfn #Overbefore_tbox_tstzspanset()
 */
bool
overbefore_tbox_tstzspanset(const TBox *bbox, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(ss, false); VALIDATE_NOT_NULL(bbox, false);
  if (! ensure_spanset_isof_type(ss, T_TSTZSPANSET))
    return false;
  return boxop_span_tbox(&ss->span, bbox, &overbefore_tbox_tbox, INVERT);
}


/*****************************************************************************
 * Set operators
 *****************************************************************************/

/**
 * @ingroup meos_box_set
 * @brief Return the union of two temporal boxes
 * @param[in] box1,box2 Temporal boxes
 * @param[in] strict True when the union must be contiguous
 * @csqlfn #Union_tbox_tbox()
 */
TBox *
union_tbox_tbox(const TBox *box1, const TBox *box2, bool strict)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, NULL); VALIDATE_NOT_NULL(box2, NULL);
  if (! ensure_same_dimensionality_tbox(box1, box2) ||
      (MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags) &&
        ! ensure_same_span_type(&box1->span, &box2->span)))
    return NULL;

  /* A union that is not contiguous cannot be represented by a box */
  if (strict && ! tbox_contiguous(box1, box2))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Result of box union would not be contiguous");
    return NULL;
  }

  bool hasx = MEOS_FLAGS_GET_X(box1->flags);
  bool hast = MEOS_FLAGS_GET_T(box1->flags);
  Span period, span;
  if (hast)
    bbox_union_span_span(&box1->period, &box2->period, &period);
  if (hasx)
    bbox_union_span_span(&box1->span, &box2->span, &span);
  return tbox_make(hasx ? &span : NULL, hast ? &period : NULL);
}

/**
 * @ingroup meos_internal_box_set
 * @brief Return in the last argument the intersection of two
 * temporal boxes
 * @param[in] box1,box2 Temporal boxes
 * @param[out] result Resulting box
 * @note This function is equivalent to @ref intersection_tbox_tbox without
 * memory allocation
 * @csqlfn #Intersection_tbox_tbox()
 */
bool
inter_tbox_tbox(const TBox *box1, const TBox *box2, TBox *result)
{
  assert(box1); assert(box2);
  bool hasx = MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags);
  bool hast = MEOS_FLAGS_GET_T(box1->flags) && MEOS_FLAGS_GET_T(box2->flags);
  /* If there is no common dimension */
  if ((! hasx && ! hast) ||
    /* If they do no intersect in one common dimension */
    (hasx && ! overlaps_span_span(&box1->span, &box2->span)) ||
    (hast && ! overlaps_span_span(&box1->period, &box2->period)))
    return false;

  Span period, span;
  if (hast)
    inter_span_span(&box1->period, &box2->period, &period);
  if (hasx)
    inter_span_span(&box1->span, &box2->span, &span);
  tbox_set(hasx ? &span : NULL, hast ? &period : NULL, result);
  return true;
}

/**
 * @ingroup meos_box_set
 * @brief Return the intersection of two temporal boxes
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Intersection_tbox_tbox()
 */
TBox *
intersection_tbox_tbox(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, NULL); VALIDATE_NOT_NULL(box2, NULL);
  if (MEOS_FLAGS_GET_X(box1->flags) && MEOS_FLAGS_GET_X(box2->flags) &&
        ! ensure_same_span_type(&box1->span, &box2->span))
    return NULL;

  TBox *result = palloc(sizeof(TBox));
  if (! inter_tbox_tbox(box1, box2, result))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/*****************************************************************************
 * Comparison functions for defining B-tree indexes
 *****************************************************************************/

/**
 * @ingroup meos_box_comp
 * @brief Return true if two temporal boxes are equal
 * @note The function #tbox_cmp is not used to increase efficiency
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Tbox_eq()
 */
bool
tbox_eq(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, false); VALIDATE_NOT_NULL(box2, false);

  if (MEOS_FLAGS_GET_X(box1->flags) != MEOS_FLAGS_GET_X(box2->flags) ||
      MEOS_FLAGS_GET_T(box1->flags) != MEOS_FLAGS_GET_T(box2->flags) ||
      box1->span.spantype != box2->span.spantype)
    return false;
  /* A dimension the boxes do not carry holds no span to compare, as in
   * #tbox_same */
  if ((MEOS_FLAGS_GET_X(box1->flags) &&
        ! span_eq(&box1->span, &box2->span)) ||
      (MEOS_FLAGS_GET_T(box1->flags) &&
        ! span_eq(&box1->period, &box2->period)))
    return false;
  /* The two boxes are equal */
  return true;
}

/**
 * @ingroup meos_box_comp
 * @brief Return true if two temporal boxes are different
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Tbox_ne()
 */
bool
tbox_ne(const TBox *box1, const TBox *box2)
{
  return ! tbox_eq(box1, box2);
}

/**
 * @ingroup meos_box_comp
 * @brief Return -1, 0, or 1 depending on whether the first temporal box
 * is less than, equal to, or greater than the second one
 * @param[in] box1,box2 Temporal boxes
 * @errval INT_MAX
 * @note The flags stating the dimensions are compared first, then the span
 * type of the value dimension, then the time dimension, and finally the value
 * dimension, so that boxes of different dimensions or value types are totally
 * ordered
 * @csqlfn #Tbox_cmp()
 */
int
tbox_cmp(const TBox *box1, const TBox *box2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(box1, INT_MAX); VALIDATE_NOT_NULL(box2, INT_MAX);

  /* Compare the flags and the span type of the value dimension, so that the
   * dimensions read below are those of both boxes and of the same type */
  if (box1->flags < box2->flags)
    return -1;
  if (box1->flags > box2->flags)
    return 1;
  if (box1->span.spantype < box2->span.spantype)
    return -1;
  if (box1->span.spantype > box2->span.spantype)
    return 1;

  int cmp;
  if (MEOS_FLAGS_GET_T(box1->flags))
  {
    cmp = span_cmp(&box1->period, &box2->period);
    /* Compare the box minima */
    if (cmp != 0)
      return cmp;
  }
  if (MEOS_FLAGS_GET_X(box1->flags))
  {
    cmp = span_cmp(&box1->span, &box2->span);
    /* Compare the box minima */
    if (cmp != 0)
      return cmp;
  }
  /* The two boxes are equal */
  return 0;
}

/**
 * @ingroup meos_box_comp
 * @brief Return true if the first temporal box is less than the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Tbox_lt()
 */
bool
tbox_lt(const TBox *box1, const TBox *box2)
{
  return tbox_cmp(box1, box2) < 0;
}

/**
 * @ingroup meos_box_comp
 * @brief Return true if the first temporal box is less than or equal to the
 * second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Tbox_le()
 */
bool
tbox_le(const TBox *box1, const TBox *box2)
{
  return tbox_cmp(box1, box2) <= 0;
}

/**
 * @ingroup meos_box_comp
 * @brief Return true if the first temporal box is greater than or equal
 * to the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Tbox_ge()
 */
bool
tbox_ge(const TBox *box1, const TBox *box2)
{
  int cmp = tbox_cmp(box1, box2);
  return cmp >= 0;
}

/**
 * @ingroup meos_box_comp
 * @brief Return true if the first temporal box is greater than the second one
 * @param[in] box1,box2 Temporal boxes
 * @csqlfn #Tbox_gt()
 */
bool
tbox_gt(const TBox *box1, const TBox *box2)
{
  return tbox_cmp(box1, box2) > 0;
}

/*****************************************************************************
 * Sort keys
 *****************************************************************************/

/**
 * @brief Return the number of bytes of the sort key of a temporal box
 * @param[in] box Temporal box
 */
size_t
tbox_sortkey_size(const TBox *box)
{
  size_t result = datum_sortkey_size(T_INT4) + 1;
  if (MEOS_FLAGS_GET_T(box->flags))
    result += span_sortkey_body_size(box->period.basetype);
  if (MEOS_FLAGS_GET_X(box->flags))
    result += span_sortkey_body_size(box->span.basetype);
  return result;
}

/**
 * @brief Write the sort key of a temporal box
 * @details The fields are written in the order #tbox_cmp compares them: the
 * flags, the span type of the value dimension, the bounds of the period when
 * the box has a time dimension, then the bounds of the value span when it has
 * a value dimension
 * @param[in] box Temporal box
 * @param[out] out Buffer of #tbox_sortkey_size bytes
 * @return The first byte after the key
 */
uint8_t *
tbox_sortkey_put(const TBox *box, uint8_t *out)
{
  datum_sortkey_put(Int32GetDatum(box->flags), T_INT4, out);
  out += datum_sortkey_size(T_INT4);
  *out++ = box->span.spantype;
  if (MEOS_FLAGS_GET_T(box->flags))
    out = span_sortkey_body(&box->period, out);
  if (MEOS_FLAGS_GET_X(box->flags))
    out = span_sortkey_body(&box->span, out);
  return out;
}

/**
 * @ingroup meos_internal_box_comp
 * @brief Return the sort key of a temporal box
 * @details The key is the flags, written as an integer, the span type of the
 * value dimension, then the bounds of the period when the box has a time
 * dimension and the bounds of the value span when it has a value dimension,
 * as #span_sortkey_intl writes them, so that comparing two keys byte by byte
 * as unsigned values orders the boxes as #tbox_cmp does and two boxes have the
 * same key when #tbox_eq holds. The span type orders the boxes of integer, big
 * integer and float values, which are one type, before their value spans.
 * @param[in] bbox Temporal box
 * @param[out] size Number of bytes of the key
 * @see #tbox_sortkey
 */
uint8 *
tbox_sortkey_intl(const TBox *bbox, size_t *size)
{
  assert(bbox); assert(size);
  *size = tbox_sortkey_size(bbox);
  uint8_t *result = palloc(*size);
  tbox_sortkey_put(bbox, result);
  return result;
}

/**
 * @ingroup meos_box_comp
 * @brief Return the sort key of a temporal box, the bytes whose unsigned byte
 * order is the order of #tbox_cmp and whose byte equality is #tbox_eq
 * @param[in] bbox Temporal box
 * @param[out] size Number of bytes of the key
 * @errval NULL
 */
uint8 *
tbox_sortkey(const TBox *bbox, size_t *size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, NULL); VALIDATE_NOT_NULL(size, NULL);
  return tbox_sortkey_intl(bbox, size);
}

/*****************************************************************************/

/**
 * @ingroup meos_box_comp
 * @brief Return the 32-bit hash of a temporal box
 * @param[in] bbox Temporal box
 * @errval UINT32_MAX
 * @csqlfn #Tbox_hash()
 */
uint32
tbox_hash(const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, UINT32_MAX);

  /* Determine the dimensions of the temporal box */
  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);

  /* Merge hashes of period, span, and flags */
  uint32 result = 0;
  if (hast)
    result = span_hash(&bbox->period);
  if (hasx)
  {
    result ^= span_hash(&bbox->span);
    result = pg_rotate_left32(result, 1);
  }
  result ^= hash_uint32(bbox->flags);
  result = pg_rotate_left32(result, 1);
  return result;
}

/**
 * @ingroup meos_box_comp
 * @brief Return the 64-bit hash of a temporal box using a seed
 * @param[in] bbox Temporal box
 * @param[in] seed Seed
 * @errval UINT64_MAX
 * @csqlfn #Tbox_hash_extended()
 */
uint64
tbox_hash_extended(const TBox *bbox, uint64 seed)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bbox, UINT64_MAX);

  /* Determine the dimensions of the temporal box */
  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);

  /* Merge hashes of period, span, and flags */
  uint64 result = 0;
  if (hast)
    result = span_hash_extended(&bbox->period, seed);
  if (hasx)
  {
    result ^= span_hash_extended(&bbox->span, seed);
    result = ROTATE_HIGH_AND_LOW_32BITS(result);
  }
  result ^= hash_uint32_extended(bbox->flags, seed);
  result = ROTATE_HIGH_AND_LOW_32BITS(result);

  return result;
}

/*****************************************************************************
 * Distance of a timestamptz span or span set and the time span of a
 * temporal box
 *****************************************************************************/

/**
 * @ingroup meos_temporal_dist
 * @brief Return the distance between a timestamptz span and the time span of
 * a temporal box, as #distance_tstzspan_tstzspan answers for two spans
 * @param[in] s Span
 * @param[in] bbox Temporal box
 * @errval NULL
 * @csqlfn #Distance_tstzspan_tbox(), #Distance_tbox_tstzspan()
 */
Interval *
distance_tstzspan_tbox(const Span *s, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL); VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_T(T_TBOX, bbox->flags))
    return NULL;
  return DatumGetIntervalP(distance_span_span(s, &bbox->period));
}

/**
 * @ingroup meos_temporal_dist
 * @brief Return the distance between a timestamptz span set and the time span
 * of a temporal box, the distance of the span bounding the span set, as
 * #distance_tstzspanset_tstzspan answers for a span
 * @param[in] ss Span set
 * @param[in] bbox Temporal box
 * @errval NULL
 * @csqlfn #Distance_tstzspanset_tbox(), #Distance_tbox_tstzspanset()
 */
Interval *
distance_tstzspanset_tbox(const SpanSet *ss, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPANSET(ss, NULL); VALIDATE_NOT_NULL(bbox, NULL);
  if (! ensure_has_T(T_TBOX, bbox->flags))
    return NULL;
  return DatumGetIntervalP(distance_spanset_span(ss, &bbox->period));
}

/*****************************************************************************/
