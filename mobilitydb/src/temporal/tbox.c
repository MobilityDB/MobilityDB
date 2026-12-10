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

/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include <fmgr.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/tbox.h"
#include "temporal/temporal.h"
#include "temporal/type_inout.h"
#include "temporal/type_util.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/temporal.h"
#include "pg_temporal/type_util.h"

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

PGDLLEXPORT Datum Tbox_in(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_in);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return a temporal box from its Well-Known Text (WKT) representation
 * @details Examples of input:
 * @code
 * TBOX XT([1.0, 3.0), [2020-01-01, 2020-01-03])   -- Both X and T dimensions
 * TBOXINT X([1, 3))     -- Only X dimension, integer span
 * TBOXFLOAT X([1, 3))   -- Only X dimension, float span
 * TBOX X([1.0, 3.0))    -- Only X dimension, float span is assumed
 * TBOX T([2020-01-01, 2020-01-03])  -- Only T dimension
 * @endcode
 * @sqlfn tbox_in()
 */
Datum
Tbox_in(PG_FUNCTION_ARGS)
{
  const char *input = PG_GETARG_CSTRING(0);
  PG_RETURN_TBOX_P(tbox_in(input));
}

PGDLLEXPORT Datum Tbox_from_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_from_text);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return a temporal box from its Well-Known Text (WKT) representation
 * @sqlfn tboxFromText()
 */
Datum
Tbox_from_text(PG_FUNCTION_ARGS)
{
  text *txt = PG_GETARG_TEXT_P(0);
  char *str = text_to_cstring(txt);
  TBox *result = tbox_in(str);
  pfree(str);
  PG_FREE_IF_COPY(txt, 0);
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Tbox_out(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_out);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal box
 * @sqlfn tbox_out()
 */
Datum
Tbox_out(PG_FUNCTION_ARGS)
{
  size_t size_out;
  TBox *box = PG_GETARG_TBOX_P(0);
  if (! box)
    PG_RETURN_NULL();
  PG_RETURN_CSTRING(tbox_out(box, OUT_DEFAULT_DECIMAL_DIGITS, &size_out));
}

PGDLLEXPORT Datum Tbox_recv(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_recv);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return a temporal box from its Well-Known Binary (WKB) representation
 * @sqlfn tbox_recv()
 */
Datum
Tbox_recv(PG_FUNCTION_ARGS)
{
  StringInfo buf = (StringInfo) PG_GETARG_POINTER(0);
  TBox *result = tbox_from_wkb((uint8_t *) buf->data, buf->len);
  /* Set cursor to the end of buffer (so the backend is happy) */
  buf->cursor = buf->len;
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Tbox_send(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_send);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return the Well-Known Binary (WKB) representation of a temporal box
 * @sqlfn tbox_send()
 */
Datum
Tbox_send(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  size_t wkb_size;
  /* A span does not have an extended variant */
  uint8_t *wkb = tbox_as_wkb(box, 0, &wkb_size);
  bytea *result = bstring2bytea(wkb, wkb_size);
  pfree(wkb);
  PG_RETURN_BYTEA_P(result);
}

/*****************************************************************************
 * Input/output in WKT, WKB, and HexWKB representation
 *****************************************************************************/

PGDLLEXPORT Datum Tbox_as_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_as_text);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal box
 * @sqlfn asText()
 */
Datum
Tbox_as_text(PG_FUNCTION_ARGS)
{
  size_t size_out;
  TBox *box = PG_GETARG_TBOX_P(0);
  int dbl_dig_for_wkt = OUT_DEFAULT_DECIMAL_DIGITS;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    dbl_dig_for_wkt = PG_GETARG_INT32(1);
  char *str = tbox_out(box, dbl_dig_for_wkt, &size_out);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_RETURN_TEXT_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Tbox_from_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_from_wkb);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return a temporal box from its Well-Known Binary (WKB) representation
 * @sqlfn tboxFromBinary()
 */
Datum
Tbox_from_wkb(PG_FUNCTION_ARGS)
{
  bytea *bytea_wkb = PG_GETARG_BYTEA_P(0);
  uint8_t *wkb = (uint8_t *) VARDATA(bytea_wkb);
  TBox *result = tbox_from_wkb(wkb, VARSIZE(bytea_wkb) - VARHDRSZ);
  PG_FREE_IF_COPY(bytea_wkb, 0);
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Tbox_from_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_from_hexwkb);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return a temporal box from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) representation
 * @sqlfn tboxFromHexWKB()
 */
Datum
Tbox_from_hexwkb(PG_FUNCTION_ARGS)
{
  text *hexwkb_text = PG_GETARG_TEXT_P(0);
  char *hexwkb = text_to_cstring(hexwkb_text);
  TBox *result = tbox_from_hexwkb(hexwkb);
  pfree(hexwkb);
  PG_FREE_IF_COPY(hexwkb_text, 0);
  PG_RETURN_TBOX_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Tbox_as_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_as_wkb);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return the Well-Known Binary (WKB) representation of a temporal box
 * @sqlfn asBinary()
 */
Datum
Tbox_as_wkb(PG_FUNCTION_ARGS)
{
  Datum box = PG_GETARG_DATUM(0);
  PG_RETURN_BYTEA_P(Datum_as_wkb(fcinfo, box, T_TBOX, false));
}

PGDLLEXPORT Datum Tbox_as_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_as_hexwkb);
/**
 * @ingroup mobilitydb_box_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a temporal box
 * @sqlfn asHexWKB()
 */
Datum
Tbox_as_hexwkb(PG_FUNCTION_ARGS)
{
  Datum box = PG_GETARG_DATUM(0);
  PG_RETURN_TEXT_P(Datum_as_hexwkb(fcinfo, box, T_TBOX, false));
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

PGDLLEXPORT Datum Number_timestamptz_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Number_timestamptz_to_tbox);
/**
 * @ingroup mobilitydb_box_constructor
 * @brief Return a temporal box constructed from a number and a timestamptz
 * @sqlfn tbox()
 */
Datum
Number_timestamptz_to_tbox(PG_FUNCTION_ARGS)
{
  TimestampTz t = PG_GETARG_TIMESTAMPTZ(1);
  MeosType basetype = oid_meostype(get_fn_expr_argtype(fcinfo->flinfo, 0));
  TBox *result;
  if (basetype == T_INT4)
    result = int_timestamptz_to_tbox(PG_GETARG_INT32(0), t);
  else if (basetype == T_INT8)
    result = bigint_timestamptz_to_tbox(PG_GETARG_INT64(0), t);
  else /* basetype == T_FLOAT8 */
    result = float_timestamptz_to_tbox(PG_GETARG_FLOAT8(0), t);
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Number_tstzspan_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Number_tstzspan_to_tbox);
/**
 * @ingroup mobilitydb_box_constructor
 * @brief Return a temporal box constructed from a number and a timestamptz span
 * @sqlfn tbox()
 */
Datum
Number_tstzspan_to_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(1);
  MeosType basetype = oid_meostype(get_fn_expr_argtype(fcinfo->flinfo, 0));
  TBox *result;
  if (basetype == T_INT4)
    result = int_tstzspan_to_tbox(PG_GETARG_INT32(0), s);
  else if (basetype == T_INT8)
    result = bigint_tstzspan_to_tbox(PG_GETARG_INT64(0), s);
  else /* basetype == T_FLOAT8 */
    result = float_tstzspan_to_tbox(PG_GETARG_FLOAT8(0), s);
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Numspan_timestamptz_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Numspan_timestamptz_to_tbox);
/**
 * @ingroup mobilitydb_box_constructor
 * @brief Return a temporal box constructed from a number span and a timestamptz
 * @sqlfn tbox()
 */
Datum
Numspan_timestamptz_to_tbox(PG_FUNCTION_ARGS)
{
  Span *span = PG_GETARG_SPAN_P(0);
  TimestampTz t = PG_GETARG_TIMESTAMPTZ(1);
  PG_RETURN_TBOX_P(numspan_timestamptz_to_tbox(span, t));
}

PGDLLEXPORT Datum Numspan_tstzspan_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Numspan_tstzspan_to_tbox);
/**
 * @ingroup mobilitydb_box_constructor
 * @brief Return a temporal box constructed from a number span and a
 * timestamptz span
 * @sqlfn tbox()
 */
Datum
Numspan_tstzspan_to_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  Span *p = PG_GETARG_SPAN_P(1);
  PG_RETURN_TBOX_P(numspan_tstzspan_to_tbox(s, p));
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

PGDLLEXPORT Datum Number_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Number_to_tbox);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a number into a temporal box
 * @sqlfn tbox()
 */
Datum
Number_to_tbox(PG_FUNCTION_ARGS)
{
  MeosType basetype = oid_meostype(get_fn_expr_argtype(fcinfo->flinfo, 0));
  TBox *result;
  if (basetype == T_INT4)
    result = int_to_tbox(PG_GETARG_INT32(0));
  else if (basetype == T_INT8)
    result = bigint_to_tbox(PG_GETARG_INT64(0));
  else /* basetype == T_FLOAT8 */
    result = float_to_tbox(PG_GETARG_FLOAT8(0));
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Numeric_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Numeric_to_tbox);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a numeric into a temporal box
 * @sqlfn tbox()
 */
Datum
Numeric_to_tbox(PG_FUNCTION_ARGS)
{
  Datum num = PG_GETARG_DATUM(0);
  Datum d = call_function1(numeric_float8, num);
  PG_RETURN_TBOX_P(float_to_tbox(DatumGetFloat8(d)));
}

PGDLLEXPORT Datum Timestamptz_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Timestamptz_to_tbox);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Conver a timestamptz to a temporal box
 * @sqlfn tbox()
 */
Datum
Timestamptz_to_tbox(PG_FUNCTION_ARGS)
{
  TimestampTz t = PG_GETARG_TIMESTAMPTZ(0);
  PG_RETURN_TBOX_P(timestamptz_to_tbox(t));
}

PGDLLEXPORT Datum Set_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_to_tbox);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a set into a temporal box
 * @sqlfn tbox()
 */
Datum
Set_to_tbox(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  TBox *result = set_to_tbox(s);
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Span_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_to_tbox);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a span into a temporal box
 * @sqlfn tbox()
 */
Datum
Span_to_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *result = span_tbox(s);
  PG_RETURN_TBOX_P(result);
}

/**
 * @brief Peek into a span set datum to find the bounding box
 * @note If the datum needs to be detoasted, extract only the header and not
 * the full object
 */
void
spanset_tbox_slice(Datum d, TBox *box)
{
  SpanSet *ss = NULL;
  if (PG_DATUM_NEEDS_DETOAST((struct varlena *) d))
    ss = (SpanSet *) PG_DETOAST_DATUM_SLICE(d, 0, TIME_MAX_HEADER_SIZE);
  else
    ss = (SpanSet *) d;
  if (numspan_type(ss->span.spantype))
    numspan_set_tbox(&ss->span, box);
  else
    tstzspan_set_tbox(&ss->span, box);
  PG_FREE_IF_COPY_P(ss, DatumGetPointer(d));
  return;
}

PGDLLEXPORT Datum Spanset_to_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spanset_to_tbox);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a span set into a temporal box
 * @sqlfn tbox()
 */
Datum
Spanset_to_tbox(PG_FUNCTION_ARGS)
{
  Datum d = PG_GETARG_DATUM(0);
  TBox *result = palloc(sizeof(TBox));
  spanset_tbox_slice(d, result);
  PG_RETURN_TBOX_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Tbox_to_bigintspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_to_bigintspan);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a temporal box into a big integer span
 * @sqlfn bigintspan()
 */
Datum
Tbox_to_bigintspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  PG_RETURN_SPAN_P(tbox_to_bigintspan(box));
}

PGDLLEXPORT Datum Tbox_to_intspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_to_intspan);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a temporal box into an integer span
 * @sqlfn intspan()
 */
Datum
Tbox_to_intspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  PG_RETURN_SPAN_P(tbox_to_intspan(box));
}

PGDLLEXPORT Datum Tbox_to_floatspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_to_floatspan);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a temporal box into a float span
 * @sqlfn floatspan()
 */
Datum
Tbox_to_floatspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  PG_RETURN_SPAN_P(tbox_to_floatspan(box));
}

PGDLLEXPORT Datum Tbox_to_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_to_tstzspan);
/**
 * @ingroup mobilitydb_box_conversion
 * @brief Convert a temporal box into a timestamptz span
 * @sqlfn timeSpan()
 */
Datum
Tbox_to_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  PG_RETURN_SPAN_P(tbox_to_tstzspan(box));
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

PGDLLEXPORT Datum Tbox_hasx(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_hasx);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return true if a temporal box has value dimension
 * @sqlfn hasX()
 */
Datum
Tbox_hasx(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  PG_RETURN_BOOL(tbox_hasx(box));
}

PGDLLEXPORT Datum Tbox_hast(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_hast);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return true if a temporal box has time dimension
 * @sqlfn hasT()
 */
Datum
Tbox_hast(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  PG_RETURN_BOOL(tbox_hast(box));
}

PGDLLEXPORT Datum Tbox_xmin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_xmin);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return the minimum X value of a temporal box, if any
 * @sqlfn xMin()
 */
Datum
Tbox_xmin(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  double result;
  if (! tbox_xmin(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Tbox_xmin_inc(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_xmin_inc);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return true if the minimum X value of a temporal box is inclusive,
 * if any
 * @sqlfn xMinInc()
 */
Datum
Tbox_xmin_inc(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  bool result;
  if (! tbox_xmin_inc(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Tbox_xmax(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_xmax);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return the maximum X value of a temporal box as a double, if any
 * @sqlfn xMax()
 */
Datum
Tbox_xmax(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  double result;
  if (! tbox_xmax(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Tbox_xmax_inc(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_xmax_inc);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return true if the maximum X value of a temporal box is inclusive,
 * if any
 * @sqlfn xMaxInc()
 */
Datum
Tbox_xmax_inc(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  bool result;
  if (! tbox_xmax_inc(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Tbox_tmin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_tmin);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return the minimum timestamp of a temporal box, if any
 * @sqlfn tMin()
 */
Datum
Tbox_tmin(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  TimestampTz result;
  if (! tbox_tmin(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_TIMESTAMPTZ(result);
}

PGDLLEXPORT Datum Tbox_tmin_inc(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_tmin_inc);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return true if the minimum timestamp value of a temporal box is
 * inclusive, if any
 * @sqlfn tMinInc()
 */
Datum
Tbox_tmin_inc(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  bool result;
  if (! tbox_tmin_inc(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Tbox_tmax(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_tmax);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return the maximum timestamp of a temporal box, if any
 * @sqlfn tMax()
 */
Datum
Tbox_tmax(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  TimestampTz result;
  if (! tbox_tmax(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_TIMESTAMPTZ(result);
}

PGDLLEXPORT Datum Tbox_tmax_inc(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_tmax_inc);
/**
 * @ingroup mobilitydb_box_accessor
 * @brief Return true if the maximum timestamp value of a temporal box is
 * inclusive, if any
 * @sqlfn tMaxInc()
 */
Datum
Tbox_tmax_inc(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  bool result;
  if (! tbox_tmax_inc(box, &result))
    PG_RETURN_NULL();
  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

PGDLLEXPORT Datum Tbox_shift_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_shift_value);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the value span shifted by a value
 * @sqlfn shiftValue()
 */
Datum
Tbox_shift_value(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Datum shift = PG_GETARG_DATUM(1);
  PG_RETURN_TBOX_P(tbox_shift_scale_value(box, shift, 0, true, false));
}

PGDLLEXPORT Datum Tbox_shift_time(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_shift_time);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the time span shifted by a value
 * @sqlfn shiftTime()
 */
Datum
Tbox_shift_time(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Interval *shift = PG_GETARG_INTERVAL_P(1);
  PG_RETURN_TBOX_P(tbox_shift_time(box, shift));
}

PGDLLEXPORT Datum Tbox_scale_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_scale_value);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the value span scaled by a value
 * @sqlfn scaleValue()
 */
Datum
Tbox_scale_value(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Datum width = PG_GETARG_DATUM(1);
  PG_RETURN_TBOX_P(tbox_shift_scale_value(box, 0, width, false, true));
}

PGDLLEXPORT Datum Tbox_scale_time(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_scale_time);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the time span scaled by an interval
 * @sqlfn scaleTime()
 */
Datum
Tbox_scale_time(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  PG_RETURN_TBOX_P(tbox_scale_time(box, duration));
}

PGDLLEXPORT Datum Tbox_shift_scale_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_shift_scale_value);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the value span shifted and scaled by two
 * values
 * @sqlfn shiftScaleValue()
 */
Datum
Tbox_shift_scale_value(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Datum shift = PG_GETARG_DATUM(1);
  Datum width = PG_GETARG_DATUM(2);
  PG_RETURN_TBOX_P(tbox_shift_scale_value(box, shift, width, true, true));
}

PGDLLEXPORT Datum Tbox_shift_scale_time(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_shift_scale_time);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the time span shifted and scaled by two
 * intervals
 * @sqlfn shiftScaleTime()
 */
Datum
Tbox_shift_scale_time(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Interval *shift = PG_GETARG_INTERVAL_P(1);
  Interval *duration = PG_GETARG_INTERVAL_P(2);
  PG_RETURN_TBOX_P(tbox_shift_scale_time(box, shift, duration));
}

PGDLLEXPORT Datum Tbox_expand_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_expand_value);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the value span expanded by a value
 * @sqlfn expandValue()
 */
Datum
Tbox_expand_value(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Datum value = PG_GETARG_DATUM(1);
  MeosType basetype = oid_meostype(get_fn_expr_argtype(fcinfo->flinfo, 1));
  TBox *result = tbox_expand_value(box, value, basetype);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Tbox_expand_time(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_expand_time);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the the time span expanded/shrinked by an
 * interval
 * @sqlfn expandTime()
 */
Datum
Tbox_expand_time(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Interval *interval = PG_GETARG_INTERVAL_P(1);
  TBox *result = tbox_expand_time(box, interval);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Tbox_round(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_round);
/**
 * @ingroup mobilitydb_box_transf
 * @brief Return a temporal box with the precision of the value span set to a
 * number of decimal places
 * @sqlfn round()
 * @altsqlfn tboxRound()
 */
Datum
Tbox_round(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  int maxdd = PG_GETARG_INT32(1);
  PG_RETURN_TBOX_P(tbox_round(box, maxdd));
}

/* GENERATED-BOXBOX-BEGIN tbox — tools/codegen/inherited/generate.py from templates/boxbox.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/boxtypes.yaml and re-run. */
/*****************************************************************************
 * Topological operators
 *****************************************************************************/

PGDLLEXPORT Datum Contains_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tbox_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the first temporal box contains the second one
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
Datum
Contains_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contains_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Contained_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tbox_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the first temporal box is contained in the second one
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
Datum
Contained_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contained_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Overlaps_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tbox_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if two temporal boxes overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
Datum
Overlaps_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overlaps_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Same_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tbox_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if two temporal boxes are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
Datum
Same_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(same_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Adjacent_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tbox_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if two temporal boxes are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
Datum
Adjacent_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(adjacent_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Contains_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_numspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a number span contains a temporal box
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
Datum
Contains_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contains_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Contains_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tbox_numspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box contains the box of a number span
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
Datum
Contains_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(contains_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Contained_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_numspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a number span is contained in a temporal box
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
Datum
Contained_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contained_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Contained_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tbox_numspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box is contained in the box of a number span
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
Datum
Contained_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(contained_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Overlaps_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_numspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a number span and a temporal box overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
Datum
Overlaps_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overlaps_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Overlaps_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tbox_numspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a number span overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
Datum
Overlaps_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(overlaps_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Same_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_numspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a number span and a temporal box are equal
 * in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
Datum
Same_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(same_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Same_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tbox_numspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a number span are equal
 * in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
Datum
Same_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(same_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Adjacent_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_numspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a number span and a temporal box are
 * adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
Datum
Adjacent_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(adjacent_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Adjacent_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tbox_numspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a number span are
 * adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
Datum
Adjacent_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(adjacent_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Contains_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span contains a temporal box
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
Datum
Contains_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contains_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Contains_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box contains the box of a timestamptz span
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
Datum
Contains_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(contains_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Contained_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span is contained in a
 * temporal box
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
Datum
Contained_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contained_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Contained_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box is contained in the box of a timestamptz
 * span
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
Datum
Contained_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(contained_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Overlaps_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span and a temporal box
 * overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
Datum
Overlaps_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overlaps_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Overlaps_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a timestamptz span
 * overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
Datum
Overlaps_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(overlaps_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Same_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span and a temporal box are
 * equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
Datum
Same_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(same_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Same_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a timestamptz span are
 * equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
Datum
Same_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(same_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Adjacent_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span and a temporal box are
 * adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
Datum
Adjacent_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(adjacent_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Adjacent_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a timestamptz span are
 * adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
Datum
Adjacent_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(adjacent_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Contains_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span set contains a temporal
 * box
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
Datum
Contains_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contains_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Contains_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box contains the box of a timestamptz span
 * set
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
Datum
Contains_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(contains_tbox_tstzspanset(box, ss));
}

PGDLLEXPORT Datum Contained_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span set is contained in a
 * temporal box
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
Datum
Contained_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(contained_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Contained_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box is contained in the box of a timestamptz
 * span set
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
Datum
Contained_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(contained_tbox_tstzspanset(box, ss));
}

PGDLLEXPORT Datum Overlaps_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span set and a temporal box
 * overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
Datum
Overlaps_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overlaps_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Overlaps_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a timestamptz span set
 * overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
Datum
Overlaps_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(overlaps_tbox_tstzspanset(box, ss));
}

PGDLLEXPORT Datum Same_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span set and a temporal box
 * are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
Datum
Same_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(same_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Same_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a timestamptz span set
 * are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
Datum
Same_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(same_tbox_tstzspanset(box, ss));
}

PGDLLEXPORT Datum Adjacent_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if the box of a timestamptz span set and a temporal box
 * are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
Datum
Adjacent_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(adjacent_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Adjacent_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_topo
 * @brief Return true if a temporal box and the box of a timestamptz span set
 * are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
Datum
Adjacent_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(adjacent_tbox_tstzspanset(box, ss));
}

/*****************************************************************************
 * Position operators
 *****************************************************************************/

PGDLLEXPORT Datum Left_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box is to the left of the second one
 * @sqlfn tboxLeft()
 * @sqlop @p <<
 */
Datum
Left_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(left_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Overleft_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box does not extend to the right of
 * the second one
 * @sqlfn tboxOverleft()
 * @sqlop @p &<
 */
Datum
Overleft_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overleft_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Right_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box is to the right of the second
 * one
 * @sqlfn tboxRight()
 * @sqlop @p >>
 */
Datum
Right_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(right_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Overright_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box does not extend to the left of
 * the second one
 * @sqlfn tboxOverright()
 * @sqlop @p &>
 */
Datum
Overright_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overright_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Before_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box is before the second one
 * @sqlfn tboxBefore()
 * @sqlop @p <<#
 */
Datum
Before_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(before_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Overbefore_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box is not after the second one
 * @sqlfn tboxOverbefore()
 * @sqlop @p &<#
 */
Datum
Overbefore_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overbefore_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum After_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box is after the second one
 * @sqlfn tboxAfter()
 * @sqlop @p #>>
 */
Datum
After_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(after_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Overafter_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_tbox_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the first temporal box is not before the second one
 * @sqlfn tboxOverafter()
 * @sqlop @p #&>
 */
Datum
Overafter_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overafter_tbox_tbox(box1, box2));
}

PGDLLEXPORT Datum Left_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_numspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a number span is to the left of a temporal
 * box
 * @sqlfn tboxLeft()
 * @sqlop @p <<
 */
Datum
Left_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(left_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Left_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_tbox_numspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is to the left of the box of a number
 * span
 * @sqlfn tboxLeft()
 * @sqlop @p <<
 */
Datum
Left_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(left_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Overleft_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_numspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a number span does not extend to the right
 * of a temporal box
 * @sqlfn tboxOverleft()
 * @sqlop @p &<
 */
Datum
Overleft_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overleft_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Overleft_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_tbox_numspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box does not extend to the right of the box
 * of a number span
 * @sqlfn tboxOverleft()
 * @sqlop @p &<
 */
Datum
Overleft_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(overleft_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Right_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_numspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a number span is to the right of a temporal
 * box
 * @sqlfn tboxRight()
 * @sqlop @p >>
 */
Datum
Right_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(right_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Right_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_tbox_numspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is to the right of the box of a number
 * span
 * @sqlfn tboxRight()
 * @sqlop @p >>
 */
Datum
Right_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(right_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Overright_numspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_numspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a number span does not extend to the left of
 * a temporal box
 * @sqlfn tboxOverright()
 * @sqlop @p &>
 */
Datum
Overright_numspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overright_numspan_tbox(s, box));
}

PGDLLEXPORT Datum Overright_tbox_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_tbox_numspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box does not extend to the left of the box
 * of a number span
 * @sqlfn tboxOverright()
 * @sqlop @p &>
 */
Datum
Overright_tbox_numspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(overright_tbox_numspan(box, s));
}

PGDLLEXPORT Datum Before_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span is before a temporal box
 * @sqlfn tboxBefore()
 * @sqlop @p <<#
 */
Datum
Before_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(before_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Before_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is before the box of a timestamptz span
 * @sqlfn tboxBefore()
 * @sqlop @p <<#
 */
Datum
Before_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(before_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Overbefore_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span is not after a temporal
 * box
 * @sqlfn tboxOverbefore()
 * @sqlop @p &<#
 */
Datum
Overbefore_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overbefore_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Overbefore_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is not after the box of a timestamptz
 * span
 * @sqlfn tboxOverbefore()
 * @sqlop @p &<#
 */
Datum
Overbefore_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(overbefore_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum After_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span is after a temporal box
 * @sqlfn tboxAfter()
 * @sqlop @p #>>
 */
Datum
After_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(after_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum After_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is after the box of a timestamptz span
 * @sqlfn tboxAfter()
 * @sqlop @p #>>
 */
Datum
After_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(after_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Overafter_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_tstzspan_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span is not before a temporal
 * box
 * @sqlfn tboxOverafter()
 * @sqlop @p #&>
 */
Datum
Overafter_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overafter_tstzspan_tbox(s, box));
}

PGDLLEXPORT Datum Overafter_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_tbox_tstzspan);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is not before the box of a timestamptz
 * span
 * @sqlfn tboxOverafter()
 * @sqlop @p #&>
 */
Datum
Overafter_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  PG_RETURN_BOOL(overafter_tbox_tstzspan(box, s));
}

PGDLLEXPORT Datum Before_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span set is before a temporal
 * box
 * @sqlfn tboxBefore()
 * @sqlop @p <<#
 */
Datum
Before_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(before_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Before_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is before the box of a timestamptz span
 * set
 * @sqlfn tboxBefore()
 * @sqlop @p <<#
 */
Datum
Before_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(before_tbox_tstzspanset(box, ss));
}

PGDLLEXPORT Datum Overbefore_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span set is not after a
 * temporal box
 * @sqlfn tboxOverbefore()
 * @sqlop @p &<#
 */
Datum
Overbefore_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overbefore_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Overbefore_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is not after the box of a timestamptz
 * span set
 * @sqlfn tboxOverbefore()
 * @sqlop @p &<#
 */
Datum
Overbefore_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(overbefore_tbox_tstzspanset(box, ss));
}

PGDLLEXPORT Datum After_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span set is after a temporal
 * box
 * @sqlfn tboxAfter()
 * @sqlop @p #>>
 */
Datum
After_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(after_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum After_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is after the box of a timestamptz span
 * set
 * @sqlfn tboxAfter()
 * @sqlop @p #>>
 */
Datum
After_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(after_tbox_tstzspanset(box, ss));
}

PGDLLEXPORT Datum Overafter_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if the box of a timestamptz span set is not before a
 * temporal box
 * @sqlfn tboxOverafter()
 * @sqlop @p #&>
 */
Datum
Overafter_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(overafter_tstzspanset_tbox(ss, box));
}

PGDLLEXPORT Datum Overafter_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_box_pos
 * @brief Return true if a temporal box is not before the box of a timestamptz
 * span set
 * @sqlfn tboxOverafter()
 * @sqlop @p #&>
 */
Datum
Overafter_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  PG_RETURN_BOOL(overafter_tbox_tstzspanset(box, ss));
}

/*****************************************************************************/
/* GENERATED-BOXBOX-END tbox */

/*****************************************************************************
 * Set operators
 *****************************************************************************/

PGDLLEXPORT Datum Union_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_tbox_tbox);
/**
 * @ingroup mobilitydb_box_set
 * @brief Return the union of two temporal boxes
 * @sqlfn tboxUnion()
 * @sqlop @p +
 */
Datum
Union_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_TBOX_P(union_tbox_tbox(box1, box2, true));
}

PGDLLEXPORT Datum Intersection_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_tbox_tbox);
/**
 * @ingroup mobilitydb_box_set
 * @brief Return the intersection of two temporal boxes
 * @sqlfn tboxIntersection()
 * @sqlop @p *
 */
Datum
Intersection_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  TBox *result = intersection_tbox_tbox(box1, box2);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TBOX_P(result);
}

/*****************************************************************************
 * Extent aggregation
 *****************************************************************************/

PGDLLEXPORT Datum Tbox_extent_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_extent_transfn);
/**
 * @ingroup mobilitydb_temporal_agg
 * @brief Transition function for extent aggregation of temporal boxes
 * @sqlfn extentTransition()
 * @sqlaggfn extent()
 */
Datum
Tbox_extent_transfn(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_ARGISNULL(0) ? NULL : PG_GETARG_TBOX_P(0);
  const TBox *box2 = PG_ARGISNULL(1) ? NULL : PG_GETARG_TBOX_P(1);
  /* Outside an aggregate the state is a value of the caller, which is
   * expanded in a copy */
  if (box1 && ! AggCheckCallContext(fcinfo, NULL))
    box1 = tbox_copy(box1);
  TBox *result = tbox_extent_transfn(box1, box2);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TBOX_P(result);
}

PGDLLEXPORT Datum Tbox_extent_combinefn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_extent_combinefn);
/**
 * @ingroup mobilitydb_temporal_agg
 * @brief Combine function for extent aggregation of temporal boxes and
 * temporal numbers
 * @sqlfn extentCombine()
 * @sqlaggfn extent()
 */
Datum
Tbox_extent_combinefn(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_ARGISNULL(0) ? NULL : PG_GETARG_TBOX_P(0);
  const TBox *box2 = PG_ARGISNULL(1) ? NULL : PG_GETARG_TBOX_P(1);
  /* Outside an aggregate the state is a value of the caller, which is
   * expanded in a copy */
  if (box1 && ! AggCheckCallContext(fcinfo, NULL))
    box1 = tbox_copy(box1);
  TBox *result = tbox_extent_transfn(box1, box2);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TBOX_P(result);
}

/*****************************************************************************
 * Comparison functions for defining B-tree indexes
 *****************************************************************************/

PGDLLEXPORT Datum Tbox_cmp(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_cmp);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return -1, 0, or 1 depending on whether the first temporal box
 * is less than, equal to, or greater than the second one
 * @sqlfn cmp()
 */
Datum
Tbox_cmp(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_INT32(tbox_cmp(box1, box2));
}

PGDLLEXPORT Datum Tbox_lt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_lt);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return true if the first temporal box is less than the second one
 * @sqlfn lt()
 * @sqlop @p <
 */
Datum
Tbox_lt(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(tbox_lt(box1, box2));
}

PGDLLEXPORT Datum Tbox_le(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_le);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return true if the first temporal box is less than or equal to
 * the second one
 * @sqlfn le()
 * @sqlop @p <=
 */
Datum
Tbox_le(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(tbox_le(box1, box2));
}

PGDLLEXPORT Datum Tbox_ge(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_ge);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return true if the first temporal box is greater than or equal to
 * the second one
 * @sqlfn ge()
 * @sqlop @p >=
 */
Datum
Tbox_ge(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(tbox_ge(box1, box2));
}

PGDLLEXPORT Datum Tbox_gt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_gt);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return true if the first temporal box is greater than the second one
 * @sqlfn gt()
 * @sqlop @p >
 */
Datum
Tbox_gt(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(tbox_gt(box1, box2));
}

PGDLLEXPORT Datum Tbox_eq(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_eq);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return true if two temporal boxes are equal
 * @sqlfn eq()
 * @sqlop @p =
 */
Datum
Tbox_eq(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(tbox_eq(box1, box2));
}

PGDLLEXPORT Datum Tbox_ne(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_ne);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return true if two temporal boxes are different
 * @sqlfn ne()
 * @sqlop @p <>
 */
Datum
Tbox_ne(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  PG_RETURN_BOOL(tbox_ne(box1, box2));
}

/*****************************************************************************/

PGDLLEXPORT Datum Tbox_hash(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_hash);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return the hash value of a temporal box
 * @sqlfn hash()
 * @altsqlfn tboxHash()
 */
Datum
Tbox_hash(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  PG_RETURN_UINT32(tbox_hash(box));
}

PGDLLEXPORT Datum Tbox_hash_extended(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_hash_extended);
/**
 * @ingroup mobilitydb_box_comp
 * @brief Return the hash value of a temporal box
 * @sqlfn hashExtended()
 * @altsqlfn tboxHashExtended()
 */
Datum
Tbox_hash_extended(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  uint64 seed = PG_GETARG_INT64(1);
  PG_RETURN_UINT64(tbox_hash_extended(box, seed));
}

/*****************************************************************************/

/*****************************************************************************
 * Distance of a timestamptz span or span set and the time span of a value
 *****************************************************************************/

PGDLLEXPORT Datum Distance_tstzspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_tstzspan_tbox);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between a timestamptz span and the time span of a temporal box
 * @sqlfn spanDistance()
 */
Datum
Distance_tstzspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  Interval *result = distance_tstzspan_tbox(s, box);
  PG_FREE_IF_COPY(s, 0);
  PG_FREE_IF_COPY(box, 1);
  PG_RETURN_INTERVAL_P(result);
}

PGDLLEXPORT Datum Distance_tbox_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_tbox_tstzspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between the time span of a temporal box and a timestamptz span, the twin of
 * #Distance_tstzspan_tbox
 * @sqlfn spanDistance()
 */
Datum
Distance_tbox_tstzspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  Interval *result = distance_tstzspan_tbox(s, box);
  PG_FREE_IF_COPY(box, 0);
  PG_FREE_IF_COPY(s, 1);
  PG_RETURN_INTERVAL_P(result);
}

PGDLLEXPORT Datum Distance_tstzspanset_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_tstzspanset_tbox);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between a timestamptz span set and the time span of a temporal box
 * @sqlfn spansetDistance()
 */
Datum
Distance_tstzspanset_tbox(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  Interval *result = distance_tstzspanset_tbox(ss, box);
  PG_FREE_IF_COPY(ss, 0);
  PG_FREE_IF_COPY(box, 1);
  PG_RETURN_INTERVAL_P(result);
}

PGDLLEXPORT Datum Distance_tbox_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_tbox_tstzspanset);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between the time span of a temporal box and a timestamptz span set, the twin of
 * #Distance_tstzspanset_tbox
 * @sqlfn spansetDistance()
 */
Datum
Distance_tbox_tstzspanset(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  Interval *result = distance_tstzspanset_tbox(ss, box);
  PG_FREE_IF_COPY(box, 0);
  PG_FREE_IF_COPY(ss, 1);
  PG_RETURN_INTERVAL_P(result);
}

/*****************************************************************************/
