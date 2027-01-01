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
 * @brief General functions for set types composed of an ordered list of
 * distinct values
 */

#include "temporal/set.h"

/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include <access/heaptoast.h>
#include <access/detoast.h>
#include <funcapi.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/span.h"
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

PGDLLEXPORT Datum Set_in(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_in);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation
 * @sqlfn intset_in(), floatset_in(), ...
 */
Datum
Set_in(PG_FUNCTION_ARGS)
{
  const char *input = PG_GETARG_CSTRING(0);
  Oid typid = PG_GETARG_OID(1);
  PG_RETURN_SET_P(set_in(input, oid_meostype(typid)));
}

PGDLLEXPORT Datum Set_from_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_from_text);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return a set from its Well-Known Text (WKT) representation, the type read
 * from the return type of the function
 * @sqlfn intsetFromText(), floatsetFromText(), ...
 */
Datum
Set_from_text(PG_FUNCTION_ARGS)
{
  text *txt = PG_GETARG_TEXT_P(0);
  char *str = text_to_cstring(txt);
  Set *result = set_in(str, oid_meostype(get_fn_expr_rettype(fcinfo->flinfo)));
  pfree(str);
  PG_FREE_IF_COPY(txt, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Set_out(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_out);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return the Well-Known Text (WKT) representation of a set
 * @sqlfn intset_out(), floatset_out(), ...
 */
Datum
Set_out(PG_FUNCTION_ARGS)
{
  size_t str_size;
  Set *s = PG_GETARG_SET_P(0);
  char *result = set_out(s, OUT_DEFAULT_DECIMAL_DIGITS, &str_size);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_CSTRING(result);
}

PGDLLEXPORT Datum Set_recv(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_recv);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return a set from its Well-Known Binary (WKB) representation
 * @sqlfn intset_recv(), floatset_recv(), ...
 */
Datum
Set_recv(PG_FUNCTION_ARGS)
{
  StringInfo buf = (StringInfo) PG_GETARG_POINTER(0);
  Set *result = set_from_wkb((uint8_t *) buf->data, buf->len);
  /* The second argument of a receive function is the type received */
  ensure_wkb_type(result->settype, PG_GETARG_OID(1));
  /* Set cursor to the end of buffer (so the backend is happy) */
  buf->cursor = buf->len;
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Set_send(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_send);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return the Well-Known Binary (WKB) representation of a set
 * @sqlfn intset_send(), floatset_send(), ...
 */
Datum
Set_send(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  size_t wkb_size = VARSIZE_ANY_EXHDR(s);
  /* A set always outputs the SRID */
  uint8_t *wkb = set_as_wkb(s, WKB_EXTENDED, &wkb_size);
  bytea *result = bstring2bytea(wkb, wkb_size);
  pfree(wkb);
  PG_RETURN_BYTEA_P(result);
}

/*****************************************************************************
 * Input/output in WKT, WKB, and HexWKB representation
 *****************************************************************************/

PGDLLEXPORT Datum Set_as_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_as_text);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return the Well-Known Text (WKT) representation of a set
 * @sqlfn asText()
 */
Datum
Set_as_text(PG_FUNCTION_ARGS)
{
  size_t str_size;
  Set *s = PG_GETARG_SET_P(0);
  int dbl_dig_for_wkt = OUT_DEFAULT_DECIMAL_DIGITS;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    dbl_dig_for_wkt = PG_GETARG_INT32(1);
  char *str = set_out(s, dbl_dig_for_wkt, &str_size);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_TEXT_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Set_from_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_from_wkb);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return a set from its Well-Known Binary (WKB) representation
 * @sqlfn intsetFromBinary(), floatsetFromWKB(), ...
 */
Datum
Set_from_wkb(PG_FUNCTION_ARGS)
{
  bytea *bytea_wkb = PG_GETARG_BYTEA_P(0);
  uint8_t *wkb = (uint8_t *) VARDATA(bytea_wkb);
  Set *result = set_from_wkb(wkb, VARSIZE(bytea_wkb) - VARHDRSZ);
  ensure_wkb_type(result->settype, fcinfo_rettype(fcinfo));
  PG_FREE_IF_COPY(bytea_wkb, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Set_from_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_from_hexwkb);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return a set from its ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation
 * @sqlfn intsetFromHexWKB(), floatsetFromHexWKB(), ...
 */
Datum
Set_from_hexwkb(PG_FUNCTION_ARGS)
{
  text *hexwkb_text = PG_GETARG_TEXT_P(0);
  char *hexwkb = text_to_cstring(hexwkb_text);
  Set *result = set_from_hexwkb(hexwkb);
  ensure_wkb_type(result->settype, fcinfo_rettype(fcinfo));
  pfree(hexwkb);
  PG_FREE_IF_COPY(hexwkb_text, 0);
  PG_RETURN_SET_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Set_as_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_as_wkb);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return the Well-Known Binary (WKB) representation of a set
 * @sqlfn asBinary()
 */
Datum
Set_as_wkb(PG_FUNCTION_ARGS)
{
  /* Ensure that the value is detoasted if necessary */
  Set *s = PG_GETARG_SET_P(0);
  MeosType settype = oid_meostype(get_fn_expr_argtype(fcinfo->flinfo, 0));
  bytea *result = Datum_as_wkb(fcinfo, PointerGetDatum(s), settype, false);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Set_as_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_as_hexwkb);
/**
 * @ingroup mobilitydb_setspan_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a set
 * @sqlfn asHexWKB()
 */
Datum
Set_as_hexwkb(PG_FUNCTION_ARGS)
{
  /* Ensure that the value is detoasted if necessary */
  Set *s = PG_GETARG_SET_P(0);
  MeosType settype = oid_meostype(get_fn_expr_argtype(fcinfo->flinfo, 0));
  text *result = Datum_as_hexwkb(fcinfo, PointerGetDatum(s), settype, false);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_TEXT_P(result);
}

/*****************************************************************************
 * Constructor function
 *****************************************************************************/

PGDLLEXPORT Datum Set_constructor(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_constructor);
/**
 * @ingroup mobilitydb_setspan_constructor
 * @brief Return a set from an array of values
 * @sqlfn set()
 * @altsqlfn setMake()
 */
Datum
Set_constructor(PG_FUNCTION_ARGS)
{
  ArrayType *array = PG_GETARG_ARRAYTYPE_P(0);
  MeosType settype = oid_meostype(get_fn_expr_rettype(fcinfo->flinfo));
  MeosType basetype = settype_basetype(settype);
  int count;
  Datum *values = datumarr_extract(array, &count);
  if (! ensure_not_empty_array(count))
    PG_RETURN_NULL();
  Set *result = set_make_free(values, count, basetype, ORDER);
  PG_FREE_IF_COPY(array, 0);
  PG_RETURN_SET_P(result);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

PGDLLEXPORT Datum Value_to_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Value_to_set);
/**
 * @ingroup mobilitydb_setspan_conversion
 * @brief Convert a base value into a set
 * @sqlfn set()
 * @altsqlfn setMake()
 */
Datum
Value_to_set(PG_FUNCTION_ARGS)
{
  Datum d = PG_GETARG_DATUM(0);
  MeosType basetype = oid_meostype(get_fn_expr_argtype(fcinfo->flinfo, 0));
  /* Detoast the value if necessary */
  if (basetype_varlength(basetype))
    d = PointerGetDatum(PG_DETOAST_DATUM(d));
  PG_RETURN_SET_P(value_set(d, basetype));
}

PGDLLEXPORT Datum Intset_to_floatset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intset_to_floatset);
/**
 * @ingroup mobilitydb_setspan_conversion
 * @brief Convert an integer set into a float set
 * @sqlfn floatset()
 * @sqlop @p ::
 */
Datum
Intset_to_floatset(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = intset_to_floatset(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Floatset_to_intset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Floatset_to_intset);
/**
 * @ingroup mobilitydb_setspan_conversion
 * @brief Convert a float set into a integer set
 * @sqlfn intset()
 * @sqlop @p ::
 */
Datum
Floatset_to_intset(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = floatset_to_intset(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Dateset_to_tstzset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Dateset_to_tstzset);
/**
 * @ingroup mobilitydb_setspan_conversion
 * @brief Convert a date set into a timestamptz set
 * @sqlfn tstzset()
 * @sqlop @p ::
 */
Datum
Dateset_to_tstzset(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = dateset_to_tstzset(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Dateset_origins(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Dateset_origins);
/**
 * @ingroup mobilitydb_setspan_conversion
 * @brief Return the origins of the days of a date set in a time zone
 * @sqlfn origins()
 * @note Built as #Dateset_to_tstzset
 */
Datum
Dateset_origins(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  text *zone = PG_GETARG_TEXT_P(1);
  Set *result = dateset_origins(s, zone);
  PG_FREE_IF_COPY(s, 0);
  PG_FREE_IF_COPY(zone, 1);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Dateset_origins_interval(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Dateset_origins_interval);
/**
 * @ingroup mobilitydb_setspan_conversion
 * @brief Return the instants at which the clock of a time zone reads a local
 * time on the days of a date set
 * @sqlfn origins()
 */
Datum
Dateset_origins_interval(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  text *zone = PG_GETARG_TEXT_P(1);
  Interval *local = PG_GETARG_INTERVAL_P(2);
  Set *result = dateset_origins_interval(s, zone, local);
  PG_FREE_IF_COPY(s, 0);
  PG_FREE_IF_COPY(zone, 1);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Tstzset_to_dateset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tstzset_to_dateset);
/**
 * @ingroup mobilitydb_setspan_conversion
 * @brief Convert a timestamptz set into a date set
 * @sqlfn dateset()
 * @sqlop @p ::
 */
Datum
Tstzset_to_dateset(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = tstzset_to_dateset(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

PGDLLEXPORT Datum Set_mem_size(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_mem_size);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the memory size in bytes of a set
 * @sqlfn memSize()
 */
Datum
Set_mem_size(PG_FUNCTION_ARGS)
{
  Datum result = toast_raw_datum_size(PG_GETARG_DATUM(0));
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Set_num_values(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_num_values);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the number of values of a set
 * @sqlfn numValues()
 */
Datum
Set_num_values(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  int result = set_num_values(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_INT32(result);
}

PGDLLEXPORT Datum Set_start_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_start_value);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the start value of a set
 * @sqlfn startValue()
 */
Datum
Set_start_value(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Datum result = set_start_value(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Set_end_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_end_value);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the end value of a set
 * @sqlfn endValue()
 */
Datum
Set_end_value(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Datum result = set_end_value(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Set_value_n(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_value_n);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the n-th value of a set
 * @sqlfn valueN()
 */
Datum
Set_value_n(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  int n = PG_GETARG_INT32(1); /* Assume 1-based */
  Datum result;
  bool found = set_value_n(s, n, &result);
  PG_FREE_IF_COPY(s, 0);
  if (! found)
    PG_RETURN_NULL();
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Set_values(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_values);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the array of values of a set
 * @sqlfn getValues()
 */
Datum
Set_values(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Datum *values = set_vals(s);
  ArrayType *result = datumarr_to_array(values, s->count, s->basetype);
  pfree(values);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_ARRAYTYPE_P(result);
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

PGDLLEXPORT Datum Numset_shift(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Numset_shift);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a number set shifted by a value
 * @sqlfn shift()
 */
Datum
Numset_shift(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Datum shift = PG_GETARG_DATUM(1);
  Set *result = numset_shift_scale(s, shift, 0, true, false);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Tstzset_shift(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tstzset_shift);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a timestamptz set shifted by an interval
 * @sqlfn shift()
 */
Datum
Tstzset_shift(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Interval *shift = PG_GETARG_INTERVAL_P(1);
  Set *result = tstzset_shift(s, shift);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Numset_scale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Numset_scale);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a number set scaled by a value
 * @sqlfn scale()
 */
Datum
Numset_scale(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Datum width = PG_GETARG_DATUM(1);
  Set *result = numset_shift_scale(s, 0, width, false, true);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Tstzset_scale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tstzset_scale);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a timestamptz set scaled by an interval
 * @sqlfn scale()
 */
Datum
Tstzset_scale(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  Set *result = tstzset_scale(s, duration);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Numset_shift_scale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Numset_shift_scale);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a number set shifted and scaled by two values
 * @sqlfn shiftScale()
 */
Datum
Numset_shift_scale(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Datum shift = PG_GETARG_DATUM(1);
  Datum width = PG_GETARG_DATUM(2);
  Set *result = numset_shift_scale(s, shift, width, true, true);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Tstzset_shift_scale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tstzset_shift_scale);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a timestamptz set shifted and scaled by two intervals
 * @sqlfn shiftScale()
 */
Datum
Tstzset_shift_scale(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Interval *shift = PG_GETARG_INTERVAL_P(1);
  Interval *duration = PG_GETARG_INTERVAL_P(2);
  Set *result = tstzset_shift_scale(s, shift, duration);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Floatset_floor(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Floatset_floor);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a float set rounded down to the nearest integer
 * @sqlfn floor()
 * @altsqlfn floatFloor()
 */
Datum
Floatset_floor(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = floatset_floor(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Floatset_ceil(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Floatset_ceil);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a float set rounded up to the nearest integer
 * @sqlfn ceil()
 * @altsqlfn floatCeil()
 */
Datum
Floatset_ceil(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = floatset_ceil(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Set_round(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_round);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a set with the precision of the values set to a number
 * of decimal places
 * @sqlfn round()
 * @altsqlfn floatRound(), geoRound(), cbufferRound(), npointRound(), poseRound(), posechainRound()
 */
Datum
Set_round(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  int maxdd = PG_GETARG_INT32(1);
  Set *result = set_round(s, maxdd);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Floatset_degrees(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Floatset_degrees);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a float set with the values converted to degrees
 * @sqlfn degrees()
 * @altsqlfn floatDegrees()
 */
Datum
Floatset_degrees(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  bool normalize = false;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    normalize = PG_GETARG_BOOL(1);
  Set *result = floatset_degrees(s, normalize);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Floatset_radians(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Floatset_radians);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a float set with the values converted to radians
 * @sqlfn radians()
 * @altsqlfn floatRadians()
 */
Datum
Floatset_radians(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = floatset_radians(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Textset_lower(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Textset_lower);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a text set with the values transformed to lowercase
 * @sqlfn lower()
 * @altsqlfn textLower()
 */
Datum
Textset_lower(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = textset_lower(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Textset_upper(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Textset_upper);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a text set with the values transformed to uppercase
 * @sqlfn upper()
 * @altsqlfn textUpper()
 */
Datum
Textset_upper(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = textset_upper(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Textset_initcap(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Textset_initcap);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a text set with the values transformed to initcap
 * @sqlfn initcap()
 * @altsqlfn textInitcap()
 */
Datum
Textset_initcap(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Set *result = textset_initcap(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Textcat_text_textset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Textcat_text_textset);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a text value concatenated with a text set
 * @sqlfn setConcat()
 * @sqlop @p ||
 */
Datum
Textcat_text_textset(PG_FUNCTION_ARGS)
{
  text *txt = PG_GETARG_TEXT_P(0);
  Set *s = PG_GETARG_SET_P(1);
  Set *result = textcat_textset_text_common(s, txt, INVERT);
  PG_FREE_IF_COPY(txt, 0);
  PG_FREE_IF_COPY(s, 1);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Textcat_textset_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Textcat_textset_text);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return a text set concatenated with a text value
 * @sqlfn setConcat()
 * @sqlop @p ||
 */
Datum
Textcat_textset_text(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  text *txt = PG_GETARG_TEXT_P(1);
  Set *result = textcat_textset_text_common(s, txt, INVERT_NO);
  PG_FREE_IF_COPY(s, 0);
  PG_FREE_IF_COPY(txt, 1);
  PG_RETURN_SET_P(result);
}

/*****************************************************************************
 * Unnest function
 *****************************************************************************/

PGDLLEXPORT Datum Set_unnest(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_unnest);
/**
 * @ingroup mobilitydb_setspan_transf
 * @brief Return the list of values of a set
 * @sqlfn unnest()
 * @altsqlfn setUnnest()
 */
Datum
Set_unnest(PG_FUNCTION_ARGS)
{
  FuncCallContext *funcctx;

  /* If the function is being called for the first time */
  if (SRF_IS_FIRSTCALL())
  {
    /* Initialize the FuncCallContext */
    funcctx = SRF_FIRSTCALL_INIT();
    /* Switch to memory context appropriate for multiple function calls */
    MemoryContext oldcontext =
      MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);
    /* Get input parameters */
    Set *set = PG_GETARG_SET_P(0);
    /* Create function state */
    funcctx->user_fctx = set_unnest_state_make(set);
    MemoryContextSwitchTo(oldcontext);
  }

  /* Stuff done on every call of the function */
  funcctx = SRF_PERCALL_SETUP();
  /* Get state */
  SetUnnestState *state = funcctx->user_fctx;
  /* Stop when we've used up all bins */
  if (state->done)
  {
    /* Switch to memory context appropriate for multiple function calls */
    MemoryContext oldcontext =
      MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);
    // pfree(state->values);
    // pfree(state->set);
    pfree(state);
    MemoryContextSwitchTo(oldcontext);
    SRF_RETURN_DONE(funcctx);
  }

  /* Get value */
  Datum result = state->values[state->i];
  /* Advance state */
  set_unnest_state_next(state);
  /* Return */
  SRF_RETURN_NEXT(funcctx, result);
}

/*****************************************************************************
 * Comparison functions for defining B-tree indexes
 *****************************************************************************/

PGDLLEXPORT Datum Set_cmp(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_cmp);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return -1, 0, or 1 depending on whether the first set is less than,
 * equal to, or greater than the second one
 * @sqlfn cmp()
 */
Datum
Set_cmp(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  int cmp = set_cmp(s1, s2);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  PG_RETURN_INT32(cmp);
}

PGDLLEXPORT Datum Set_eq(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_eq);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return true if the first set is equal to the second one
 * @sqlfn eq()
 * @sqlop @p =
 */
Datum
Set_eq(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  bool result = set_eq(s1, s2);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Set_ne(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_ne);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return true if the first set is different from the second one
 * @sqlfn ne()
 * @sqlop @p <>
 */
Datum
Set_ne(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  bool result = set_ne(s1, s2);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Set_lt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_lt);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return true if the first set is less than the second one
 * @sqlfn lt()
 * @sqlop @p <
 */
Datum
Set_lt(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  bool result = set_lt(s1, s2);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Set_le(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_le);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return true if the first set is less than or equal to the second one
 * @sqlfn le()
 * @sqlop @p <=
 */
Datum
Set_le(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  bool result = set_le(s1, s2);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Set_ge(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_ge);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return true if the first set is greater than or equal to the second
 * one
 * @sqlfn ge()
 * @sqlop @p >=
 */
Datum
Set_ge(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  bool result = set_ge(s1, s2);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Set_gt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_gt);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return true if the first set is greater than the second one
 * @sqlfn gt()
 * @sqlop @p >
 */
Datum
Set_gt(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  bool result = set_gt(s1, s2);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * Functions for defining hash indexes
 *****************************************************************************/

PGDLLEXPORT Datum Set_hash(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_hash);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return the 32-bit hash value of a set
 * @sqlfn hash()
 * @altsqlfn setHash()
 */
Datum
Set_hash(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  uint32 result = set_hash(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_UINT32(result);
}

PGDLLEXPORT Datum Set_hash_extended(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Set_hash_extended);
/**
 * @ingroup mobilitydb_setspan_comp
 * @brief Return the 64-bit hash value of a set using a seed
 * @sqlfn hashExtended()
 * @altsqlfn setHashExtended()
 */
Datum
Set_hash_extended(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  uint64 seed = PG_GETARG_INT64(1);
  uint64 result = set_hash_extended(s, seed);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_UINT64(result);
}

/*****************************************************************************/
