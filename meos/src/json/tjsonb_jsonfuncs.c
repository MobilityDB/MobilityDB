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
 * @brief Basic functions for temporal JSONB
 */

/* C */
#include <assert.h>
#include <ctype.h>
#include <limits.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include "utils/varlena.h"
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_json.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include <pgtypes.h>
#include "geo/geo_funcs.h"
#include "temporal/meos_catalog.h"
#include "temporal/temporal.h"
#include "temporal/lifting.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "json/tjsonb.h"

/*****************************************************************************
 * Miscellaneous
 *****************************************************************************/

#define NULLHANDLING_STR_MAXLEN 16

/**
 * @brief Global constant array of the names corresponding to the enumeration
 * `nullHandleType` defined in file `meos_json.h`
 */
static const char * MEOS_NULLHANDLETYPE_NAMES[] =
{
  [NULL_INVALID] = "invalid_value",
  [NULL_ERROR] = "raise_exception",
  [NULL_JSON_NULL] = "use_json_null",
  [NULL_DELETE] = "delete_key",
  [NULL_RETURN] = "return_null"
};

/**
 * @ingroup meos_json_json
 * @brief Return the name of the handling of a SQL NULL: `invalid_value`,
 * `raise_exception`, `use_json_null`, `delete_key` or `return_null`
 * @param[in] handletype Handling of a SQL NULL
 * @note This is the counterpart of #nullhandletype_from_string()
 * @errval NULL
 */
const char *
nullhandletype_name(nullHandleType handletype)
{
  const int n = (int) (sizeof(MEOS_NULLHANDLETYPE_NAMES) / sizeof(char *));
  if ((int) handletype < 0 || (int) handletype >= n)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Unknown null handling type: %d", (int) handletype);
    return NULL;
  }
  return MEOS_NULLHANDLETYPE_NAMES[handletype];
}

/**
 * @ingroup meos_json_json
 * @brief Return the handling of a SQL NULL corresponding to its name
 * @details The name is read without regard to case
 * @param[in] str Name: `raise_exception`, `use_json_null`, `delete_key` or
 * `return_null`
 * @note This is the parser counterpart of #nullhandletype_name()
 * @errval NULL_INVALID
 */
nullHandleType
nullhandletype_from_string(const char *str)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(str, NULL_INVALID);

  int n = sizeof(MEOS_NULLHANDLETYPE_NAMES) / sizeof(char *);
  for (int i = 0; i < n; i++)
  {
    if (pg_strncasecmp(str, MEOS_NULLHANDLETYPE_NAMES[i],
        NULLHANDLING_STR_MAXLEN) == 0)
      return i;
  }
  /* Error */
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
    "Unknown null handling type: %s", str);
  return NULL_INVALID; /* make compiler quiet */
}

/*****************************************************************************
 * Datum functions on JSON
 * These functions  are used by the lifting infrastructure
 *****************************************************************************/

/**
 * @brief Return the concatenation of two JSONB values (objects ou arrays)
 */
Datum
datum_jsonb_concat(Datum l, Datum r)
{
  return PointerGetDatum(pg_jsonb_concat(DatumGetJsonbP(l),
    DatumGetJsonbP(r)));
}

/*****************************************************************************/

/**
 * @brief Return true if the first JSON value is contained into the second one
 */
Datum
datum_jsonb_contained(Datum l, Datum r)
{
  return BoolGetDatum(contained_jsonb_jsonb(DatumGetJsonbP(l),
    DatumGetJsonbP(r)));
}

/**
 * @brief Return true if the first JSON value contains the second one
 */
Datum
datum_jsonb_contains(Datum l, Datum r)
{
  return BoolGetDatum(contains_jsonb_jsonb(DatumGetJsonbP(l),
    DatumGetJsonbP(r)));
}

/*****************************************************************************/

/**
 * @brief Return a copy of the JSONB value with the indicated item removed
 */
Datum
datum_jsonb_delete(Datum jb, Datum key)
{
  return PointerGetDatum(pg_jsonb_delete(DatumGetJsonbP(jb),
    DatumGetTextP(key)));
}

/**
 * @brief Return a copy of the JSONB value with the indicated item removed
 */
Datum
datum_jsonb_delete_array(Datum jb, Datum array, Datum count)
{
  return PointerGetDatum(pg_jsonb_delete_array(DatumGetJsonbP(jb),
    (text **) DatumGetPointer(array), DatumGetInt32(count)));
}

/**
 * @brief Return a copy of the JSONB value with the indicated index removed
 */
Datum
datum_jsonb_delete_index(Datum jb, Datum idx)
{
  return PointerGetDatum(pg_jsonb_delete_index(DatumGetJsonbP(jb),
    DatumGetInt32(idx)));
}

/*****************************************************************************/

/**
 * @brief Extract an element from a JSONB value array
 */
Datum
datum_json_array_element(Datum txt, Datum element)
{
  return PointerGetDatum(pg_json_array_element(DatumGetTextP(txt),
    DatumGetInt32(element)));
}

/**
 * @brief Extract an element from a JSONB value array
 */
Datum
datum_jsonb_array_element(Datum jb, Datum element)
{
  return PointerGetDatum(pg_jsonb_array_element(DatumGetJsonbP(jb),
    DatumGetInt32(element)));
}

/**
 * @brief Extract an element from a JSONB value array
 */
Datum
datum_json_array_element_text(Datum txt, Datum element)
{
  return PointerGetDatum(pg_json_array_element_text(DatumGetTextP(txt),
    DatumGetInt32(element)));
}

/**
 * @brief Extract an element from a JSONB value array
 */
Datum
datum_jsonb_array_element_text(Datum jb, Datum element)
{
  return PointerGetDatum(pg_jsonb_array_element_text(DatumGetJsonbP(jb),
    DatumGetInt32(element)));
}

/*****************************************************************************/

/**
 * @brief Return true if the text string exist as a top-level key or array
 * element within the JSON value
 */
Datum
datum_jsonb_exists(Datum l, Datum r)
{
  return BoolGetDatum(pg_jsonb_exists(DatumGetJsonbP(l), DatumGetTextP(r)));
}

/**
 * @brief Return a copy of the JSONB value with the indicated item removed
 */
Datum
datum_jsonb_exists_array(Datum value, Datum array, Datum count, Datum any)
{
  return BoolGetDatum(pg_jsonb_exists_array(DatumGetJsonbP(value),
    (text **) DatumGetPointer(array), DatumGetInt32(count),
    DatumGetBool(any)));
}

/*****************************************************************************/

/**
 * @brief Return the length of a JSON array
 */
Datum
datum_json_array_length(Datum txt)
{
  return Int32GetDatum(pg_json_array_length(DatumGetTextP(txt)));
}

/**
 * @brief Return the length of a JSONB array
 */
Datum
datum_jsonb_array_length(Datum txt)
{
  return Int32GetDatum(pg_jsonb_array_length(DatumGetJsonbP(txt)));
}

/*****************************************************************************/

/**
 * @brief Return a JSON object field with the given key
 */
Datum
datum_json_object_field(Datum txt, Datum key)
{
  return PointerGetDatum(pg_json_object_field(DatumGetTextP(txt),
    DatumGetTextP(key)));
}

/**
 * @brief Return a JSONB object field with the given key
 */
Datum
datum_jsonb_object_field(Datum jb, Datum key)
{
  return PointerGetDatum(pg_jsonb_object_field(DatumGetJsonbP(jb),
    DatumGetTextP(key)));
}

/**
 * @brief Return a JSON object field with the given key
 */
Datum
datum_json_object_field_text(Datum txt, Datum key)
{
  return PointerGetDatum(pg_json_object_field_text(DatumGetTextP(txt),
    DatumGetTextP(key)));
}

/**
 * @brief Return a JSONB object field with the given key
 */
Datum
datum_jsonb_object_field_text(Datum jb, Datum key)
{
  return PointerGetDatum(pg_jsonb_object_field_text(DatumGetJsonbP(jb),
    DatumGetTextP(key)));
}

/*****************************************************************************/

/**
 * @brief Return the text representation of a JSONB value
 */
Datum
datum_json_strip_nulls(Datum txt, Datum strip_in_arrays)
{
  return PointerGetDatum(pg_json_strip_nulls(DatumGetTextP(txt),
    DatumGetBool(strip_in_arrays)));
}

/**
 * @brief Return the text representation of a JSONB value
 */
Datum
datum_jsonb_strip_nulls(Datum jb, Datum strip_in_arrays)
{
  return PointerGetDatum(pg_jsonb_strip_nulls(DatumGetJsonbP(jb),
    DatumGetBool(strip_in_arrays)));
}

/*****************************************************************************/


/**
 * @brief Convert a temporal JSONB value to pretty-printed, indented text
 */
Datum
datum_jsonb_pretty(Datum jb)
{
  return PointerGetDatum(pg_jsonb_pretty(DatumGetJsonbP(jb)));
}

/*****************************************************************************/

/**
 * @brief Extract an item specified by a path from a temporal JSON value
 */
Datum
datum_json_extract_path(Datum txt, Datum path_elems, Datum path_len)
{
  return PointerGetDatum(pg_json_extract_path(DatumGetTextP(txt),
    (text **) DatumGetPointer(path_elems), DatumGetInt32(path_len)));
}

/**
 * @brief Extract a JSONB value specified by a path
 */
Datum
datum_jsonb_extract_path(Datum jb, Datum path_elems, Datum path_len)
{
  return PointerGetDatum(pg_jsonb_extract_path(DatumGetJsonbP(jb),
    (text **) DatumGetPointer(path_elems), DatumGetInt32(path_len)));
}

/**
 * @brief Extract an item from a temporal JSON value with a path as text
 */
Datum
datum_json_extract_path_text(Datum txt, Datum path_elems, Datum path_len)
{
  return PointerGetDatum(pg_json_extract_path_text(DatumGetTextP(txt),
    (text **) DatumGetPointer(path_elems), DatumGetInt32(path_len)));
}

/**
 * @brief Extract a JSONB value specified by a path as text
 */
Datum
datum_jsonb_extract_path_text(Datum jb, Datum path_elems, Datum path_len)
{
  return PointerGetDatum(pg_jsonb_extract_path_text(DatumGetJsonbP(jb),
    (text **) DatumGetPointer(path_elems), DatumGetInt32(path_len)));
}

/*****************************************************************************/

/**
 * @brief Replace a value specified by a path with a new value in a temporal
 * JSONB value
 */
Datum
datum_jsonb_set(Datum jb, Datum keys, Datum count, Datum newjb, Datum create)
{
  return PointerGetDatum(pg_jsonb_set(DatumGetJsonbP(jb),
    (text **) DatumGetPointer(keys), DatumGetInt32(count),
    DatumGetJsonbP(newjb), DatumGetBool(create)));
}

/**
 * @brief Replace a value specified by a path with a new value in a temporal
 * JSONB value using the lax mode
 */
Datum
datum_jsonb_set_lax(Datum jb, Datum keys, Datum count, Datum newjb,
  Datum create, Datum null_handle)
{
  /* The value and the treatment of a NULL value may be NULL */
  return PointerGetDatum(pg_jsonb_set_lax(DatumGetJsonbP(jb),
    (text **) DatumGetPointer(keys), DatumGetInt32(count),
    DatumGetPointer(newjb) ? DatumGetJsonbP(newjb) : NULL,
    DatumGetBool(create),
    DatumGetPointer(null_handle) ? DatumGetTextP(null_handle) : NULL));
}

/*****************************************************************************/

/**
 * @brief Delete a JSONB value specified by a path 
 */
Datum
datum_jsonb_delete_path(Datum jb, Datum keys, Datum count)
{
  return PointerGetDatum(pg_jsonb_delete_path(DatumGetJsonbP(jb),
    (text **) DatumGetPointer(keys), DatumGetInt32(count)));
}

/*****************************************************************************/

/**
 * @brief Insert a new value into a JSONB value specified by a path
 */
Datum
datum_jsonb_insert(Datum jb, Datum keys, Datum count, Datum newjb, Datum after)
{
  return PointerGetDatum(pg_jsonb_insert(DatumGetJsonbP(jb),
    (text **) DatumGetPointer(keys), DatumGetInt32(count),
    DatumGetJsonbP(newjb), DatumGetBool(after)));
}

/*****************************************************************************/

/**
 * @brief Return true if a JSON path expression returns at least one item for a
 * JSONB value, or the error value of a Boolean when the path raises an error
 * it is asked to suppress
 * @note The answer of PostgreSQL is then missing (SQL NULL), told apart from
 * true by the error value of #jsonb_to_alphanum_error, as #datum_jsonb_to_alphanum
 * tells a missing key
 */
Datum
datum_jsonb_path_exists(Datum jb, Datum jp, Datum vars, Datum silent, Datum tz)
{
  int result = pg_jsonb_path_exists(DatumGetJsonbP(jb),
    DatumGetJsonPathP(jp), (vars == (Datum) 0) ? NULL : DatumGetJsonbP(vars),
    DatumGetBool(silent), DatumGetBool(tz));
  return (result < 0) ? jsonb_to_alphanum_error(T_BOOL) :
    BoolGetDatum(result == 1);
}

/*****************************************************************************/

/**
 * @brief Return the result of a JSON path predicate check for a JSONB value,
 * or the error value of a Boolean when the answer is missing
 * @note As in #datum_jsonb_path_exists, a missing answer is told apart from
 * true by the error value of #jsonb_to_alphanum_error
 */
Datum
datum_jsonb_path_match(Datum jb, Datum jp, Datum vars, Datum silent, Datum tz)
{
  int result = pg_jsonb_path_match(DatumGetJsonbP(jb),
    DatumGetJsonPathP(jp), (vars == (Datum) 0) ? NULL : DatumGetJsonbP(vars),
    DatumGetBool(silent), DatumGetBool(tz));
  return (result < 0) ? jsonb_to_alphanum_error(T_BOOL) :
    BoolGetDatum(result == 1);
}

/*****************************************************************************/

/**
 * @brief Return true if a JSON path expression returns at least one item for a
 * JSONB value
 */
Datum
datum_jsonb_path_query_array(Datum jb, Datum jp, Datum vars, Datum silent,
  Datum tz)
{
  return PointerGetDatum(pg_jsonb_path_query_array(DatumGetJsonbP(jb),
    DatumGetJsonPathP(jp), (vars == (Datum) 0) ? NULL : DatumGetJsonbP(vars),
    DatumGetBool(silent), DatumGetBool(tz)));
}

/*****************************************************************************/

/**
 * @brief Return true if a json path expression returns at least one item for a
 * JSONB value
 */
Datum
datum_jsonb_path_query_first(Datum jb, Datum jp, Datum vars, Datum silent,
  Datum tz)
{
  return PointerGetDatum(pg_jsonb_path_query_first(DatumGetJsonbP(jb),
    DatumGetJsonPathP(jp), (vars == (Datum) 0) ? NULL : DatumGetJsonbP(vars),
    DatumGetBool(silent), DatumGetBool(tz)));
}

/*****************************************************************************/

/**
 * @brief Return the text representation of a JSONB value
 */
Datum
datum_jsonb_to_text(Datum jb)
{
  char *str = pg_jsonb_out(DatumGetJsonbP(jb));
  text *result = pg_cstring_to_text(str);
  pfree(str);
  return PointerGetDatum(result);
}

/**
 * @brief Return the a JSONB value from its text representation
 */
Datum
datum_text_to_jsonb(Datum txt)
{
  char *str = pg_text_to_cstring(DatumGetTextP(txt));
  Jsonb *result = pg_jsonb_in(str);
  pfree(str);
  return PointerGetDatum(result);
}

/*****************************************************************************
 * Temporal JSON functions
 *****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Return the length of a temporal JSON array
 * @param[in] temp Temporal JSON value
 * @csqlfn #Tjson_array_length()
 */
Temporal *
tjson_array_length(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_json_array_length;
  lfinfo.argtype[1] = T_TEXT;
  lfinfo.restype = T_TINT;
  lfinfo.resnull = NULL_RETURN; /* Handle NULL result */
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return the length of a temporal JSONB array
 * @param[in] temp Temporal JSONB value
 * @csqlfn #Tjsonb_array_length()
 */
Temporal *
tjsonb_array_length(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_jsonb_array_length;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.restype = T_TINT;
  lfinfo.resnull = NULL_DELETE; /* Handle NULL result */
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_json_json
 * @brief Extract a JSON object field with the given key as a JSON or a text
 * @param[in] temp Temporal JSON value
 * @param[in] key Key
 * @param[in] astext True when the output is a temporal text, otherwise is a
 * jsonb
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjson_object_field()
 */
Temporal *
tjson_object_field_common(const Temporal *temp, const text *key, bool astext,
  nullHandleType null_handle)
{
  assert(temp); assert(key); assert(temp->temptype == T_TTEXT);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = astext ? (varfunc) datum_json_object_field_text :
    (varfunc) datum_json_object_field;
  lfinfo.argtype[0] = T_TEXT;
  lfinfo.numparam = 1;
  lfinfo.param[0] = PointerGetDatum(key);
  lfinfo.restype = T_TTEXT;
  lfinfo.resnull = null_handle; /* Handle NULL result */
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_internal_json_json
 * @brief Extract a JSONB object field with the given key as a JSONB or a text
 * @param[in] temp Temporal JSONB value
 * @param[in] key Key
 * @param[in] astext True when the output is a temporal text, otherwise is a
 * temporal jsonb
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_object_field(), #Tjsonb_object_field_text()
 */
Temporal *
tjsonb_object_field_common(const Temporal *temp, const text *key, bool astext,
  nullHandleType null_handle)
{
  assert(temp); assert(key); assert(temp->temptype == T_TJSONB);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = astext ? (varfunc) datum_jsonb_object_field_text :
    (varfunc) datum_jsonb_object_field;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 1;
  lfinfo.param[0] = PointerGetDatum(key);
  lfinfo.restype = astext ? T_TTEXT : T_TJSONB;
  lfinfo.resnull = null_handle; /* Handle NULL result */
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return the concatenation of the values of a temporal JSONB and a
 * JSONB, the JSONB first when `invert` is true
 * @details The public functions #concat_tjsonb_jsonb and #concat_jsonb_tjsonb
 * validate their arguments and call it, one per order of the operands, as
 * #add_float_tfloat and #add_tfloat_float call #arithop_tnumber_number
 * @param[in] temp Temporal JSONB
 * @param[in] jb JSONB
 * @param[in] invert True when the JSONB value is the first operand
 */
static Temporal *
concat_tjsonb_jsonb_intl(const Temporal *temp, const Jsonb *jb, bool invert)
{
  assert(temp); assert(jb); assert(temp->temptype == T_TJSONB);
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_jsonb_concat;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.argtype[1] = T_JSONB;
  lfinfo.restype = T_TJSONB;
  lfinfo.invert = invert;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal_base(temp, PointerGetDatum(jb), &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return the concatenation of a temporal JSONB and a JSONB
 * @param[in] temp Temporal JSONB
 * @param[in] jb JSONB
 * @csqlfn #Concat_tjsonb_jsonb()
 */
Temporal *
concat_tjsonb_jsonb(const Temporal *temp, const Jsonb *jb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(jb, NULL);
  return concat_tjsonb_jsonb_intl(temp, jb, INVERT_NO);
}

/**
 * @ingroup meos_json_json
 * @brief Return the concatenation of a JSONB and a temporal JSONB
 * @param[in] jb JSONB
 * @param[in] temp Temporal JSONB
 * @csqlfn #Concat_jsonb_tjsonb()
 */
Temporal *
concat_jsonb_tjsonb(const Jsonb *jb, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(jb, NULL); VALIDATE_TJSONB(temp, NULL);
  return concat_tjsonb_jsonb_intl(temp, jb, INVERT);
}

/**
 * @ingroup meos_json_json
 * @brief Return the concatenation of two temporal JSONB
 * @param[in] temp1,temp2 Temporal JSONBs
 * @csqlfn #Concat_tjsonb_tjsonb()
 */
Temporal *
concat_tjsonb_tjsonb(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp1, NULL); VALIDATE_TJSONB(temp2, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_jsonb_concat;
  lfinfo.argtype[0] = lfinfo.argtype[1] = T_TJSONB;
  lfinfo.restype = T_TJSONB;
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return the temporal contains of the values of a temporal JSONB and a
 * JSONB, the JSONB being the container when `invert` is true
 * @details The public functions #contains_tjsonb_jsonb,
 * #contains_jsonb_tjsonb, #contained_tjsonb_jsonb and #contained_jsonb_tjsonb
 * validate their arguments and call it, one per order of the operands, as
 * #add_float_tfloat and #add_tfloat_float call #arithop_tnumber_number
 * @param[in] temp Temporal JSONB
 * @param[in] jb JSONB
 * @param[in] invert True when the JSONB value is the container
 */
static Temporal *
contains_tjsonb_jsonb_intl(const Temporal *temp, const Jsonb *jb, bool invert)
{
  assert(temp); assert(jb); assert(temp->temptype == T_TJSONB);
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_jsonb_contains;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.argtype[1] = T_JSONB;
  lfinfo.restype = T_TBOOL;
  lfinfo.invert = invert;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal_base(temp, PointerGetDatum(jb), &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return the temporal contains of the values of a temporal JSONB and a
 * JSONB
 * @param[in] temp Temporal JSONB
 * @param[in] jb JSONB
 * @csqlfn #Contains_tjsonb_jsonb()
 */
Temporal *
contains_tjsonb_jsonb(const Temporal *temp, const Jsonb *jb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(jb, NULL);
  return contains_tjsonb_jsonb_intl(temp, jb, INVERT_NO);
}

/**
 * @ingroup meos_json_json
 * @brief Return the temporal contains of a JSONB and the values of a temporal
 * JSONB
 * @param[in] jb JSONB
 * @param[in] temp Temporal JSONB
 * @csqlfn #Contains_jsonb_tjsonb()
 */
Temporal *
contains_jsonb_tjsonb(const Jsonb *jb, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(jb, NULL); VALIDATE_TJSONB(temp, NULL);
  return contains_tjsonb_jsonb_intl(temp, jb, INVERT);
}

/**
 * @ingroup meos_json_json
 * @brief Return the temporal contained of the values of a temporal JSONB and
 * a JSONB
 * @param[in] temp Temporal JSONB
 * @param[in] jb JSONB
 * @csqlfn #Contained_tjsonb_jsonb()
 */
Temporal *
contained_tjsonb_jsonb(const Temporal *temp, const Jsonb *jb)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(jb, NULL);
  return contains_tjsonb_jsonb_intl(temp, jb, INVERT);
}

/**
 * @ingroup meos_json_json
 * @brief Return the temporal contained of a JSONB and the values of a
 * temporal JSONB
 * @param[in] jb JSONB
 * @param[in] temp Temporal JSONB
 * @csqlfn #Contained_jsonb_tjsonb()
 */
Temporal *
contained_jsonb_tjsonb(const Jsonb *jb, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(jb, NULL); VALIDATE_TJSONB(temp, NULL);
  return contains_tjsonb_jsonb_intl(temp, jb, INVERT_NO);
}

/**
 * @ingroup meos_json_json
 * @brief Return the temporal contains of two temporal JSONB
 * @param[in] temp1,temp2 Temporal JSONBs
 * @csqlfn #Contains_tjsonb_tjsonb()
 */
Temporal *
contains_tjsonb_tjsonb(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp1, NULL); VALIDATE_TJSONB(temp2, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) datum_jsonb_contains;
  lfinfo.argtype[0] = lfinfo.argtype[1] = T_TJSONB;
  lfinfo.restype = T_TBOOL;
  lfinfo.invert = INVERT_NO;
  lfinfo.discont = CONTINUOUS;
  return tfunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return the temporal contained of two temporal JSONB
 * @param[in] temp1,temp2 Temporal JSONBs
 * @csqlfn #Contained_tjsonb_tjsonb()
 */
Temporal *
contained_tjsonb_tjsonb(const Temporal *temp1, const Temporal *temp2)
{
  return contains_tjsonb_tjsonb(temp2, temp1);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Extract an array element from a temporal JSON value
 * @param[in] temp Temporal JSON value
 * @param[in] idx Index
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjson_array_element()
 */
Temporal *
tjson_array_element(const Temporal *temp, int idx, nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_json_array_element;
  lfinfo.argtype[0] = T_TTEXT;
  lfinfo.numparam = 1;
  lfinfo.param[0] = DatumGetInt32(idx);
  lfinfo.restype = T_TTEXT ;
  lfinfo.resnull = null_handle; /* Handle NULL result */
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_internal_json_json
 * @brief Extract an array element from a temporal JSONB value as a JSONB or a
 * text
 * @param[in] temp Temporal JSONB value
 * @param[in] idx Index
 * @param[in] astext True when the output is a temporal text
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_array_element(), #Tjsonb_array_element_text()
 */
Temporal *
tjsonb_array_element_common(const Temporal *temp, int idx, bool astext,
  nullHandleType null_handle)
{
  assert(temp); assert(temp->temptype == T_TJSONB);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = astext ? (varfunc) &datum_jsonb_array_element_text :
    (varfunc) &datum_jsonb_array_element;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 1;
  lfinfo.param[0] = DatumGetInt32(idx);
  lfinfo.restype = astext ? T_TTEXT : T_TJSONB;
  lfinfo.resnull = null_handle; /* Handle NULL result */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Delete a key specified by an index from a temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] idx Index
 * @csqlfn #Tjsonb_delete_index()
 */
Temporal *
tjsonb_delete_index(const Temporal *temp, int idx)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_delete_index;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 1;
  lfinfo.param[0] = DatumGetInt32(idx);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant op may fail on an inapplicable value */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Delete a key or an array element from a temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] key Key
 * @csqlfn #Tjsonb_delete()
 */
Temporal *
tjsonb_delete(const Temporal *temp, const text *key)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_delete;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 1;
  lfinfo.param[0] = PointerGetDatum(key);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant op may fail on an inapplicable value */
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Delete an array of keys from a temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] keys Keys @nullable_elements
 * @param[in] count Number of elements in the input array
 * @csqlfn #Tjsonb_delete_array()
 */
Temporal *
tjsonb_delete_array(const Temporal *temp, text **keys, int count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(keys, NULL);
  if (! ensure_positive(count))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_delete_array;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 2;
  lfinfo.param[0] = PointerGetDatum(keys);
  lfinfo.param[1] = Int32GetDatum(count);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant op may fail on an inapplicable value */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Return a temporal boolean that states if a key exists as a
 * top-level key or array element within a temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] key Key
 * @csqlfn #Tjsonb_exists()
 */
Temporal *
tjsonb_exists(const Temporal *temp, const text *key)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_exists;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 1;
  lfinfo.param[0] = PointerGetDatum(key);
  lfinfo.restype = T_TBOOL;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return a temporal boolean that states if any or all of the keys in
 * a text array exist within a temporal JSONB value
 * @details The keys are searched as top-level keys or array elements. The
 * function is common to the #tjsonb_exists_any() and #tjsonb_exists_all()
 * functions.
 * @param[in] temp Temporal JSONB value
 * @param[in] keys Keys @nullable_elements
 * @param[in] count Number of elements in the input array
 * @param[in] any True for the 'any' semantics, false for the 'all' semantics
 * @csqlfn #Tjsonb_exists_any(), #Tjsonb_exists_all()
 */
Temporal *
tjsonb_exists_array(const Temporal *temp, text **keys, int count, bool any)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(keys, NULL);
  if (! ensure_positive(count))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_exists_array;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 3;
  lfinfo.param[0] = PointerGetDatum(keys);
  lfinfo.param[1] = Int32GetDatum(count);
  lfinfo.param[2] = BoolGetDatum(any);
  lfinfo.restype = T_TBOOL;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return a temporal boolean that states if any of the keys in a text
 * array exist in a temporal JSONB value
 * @details The keys are searched as top-level keys or array elements within
 * the temporal JSONB value.
 * @param[in] temp Temporal JSONB value
 * @param[in] keys Keys @nullable_elements
 * @param[in] count Number of elements in the input array
 * @csqlfn #Tjsonb_exists_any()
 */
Temporal *
tjsonb_exists_any(const Temporal *temp, text **keys, int count)
{
  return tjsonb_exists_array(temp, keys, count, true);
}

/**
 * @ingroup meos_json_json
 * @brief Return a temporal boolean that states if all of the keys in a text
 * array exist within a temporal JSONB value
 * @details The keys exist when they are top-level keys or array elements of
 * the value.
 * @param[in] temp Temporal JSONB value
 * @param[in] keys Keys @nullable_elements
 * @param[in] count Number of elements in the input array
 * @csqlfn #Tjsonb_exists_all()
 */
Temporal *
tjsonb_exists_all(const Temporal *temp, text **keys, int count)
{
  return tjsonb_exists_array(temp, keys, count, false);
}

/**
 * @ingroup meos_internal_json_json
 * @brief Replace a value specified by a path with a new value in a temporal
 * JSONB value,
 * in the lax mode or not
 * @param[in] temp Temporal JSONB value
 * @param[in] keys Keys
 * @param[in] count Number of elements in the input array
 * @param[in] newjb Value, `NULL` in the lax mode treated as @p null_handle
 * states
 * @param[in] create When true, if the last path step is an array index that
 * is out of range, the value is added at the beginning of the array if the
 * index is negative, or at the end of the array if it is positive
 * @param[in] null_handle States the null value treatment, which must be one of
 * 'raise_exception', 'use_json_null', 'delete_key', or 'return_target'
 * @param[in] lax True when the lax mode is used
 * @csqlfn #Tjsonb_set(), #Tjsonb_set_lax()
 */
Temporal *
tjsonb_set_intl(const Temporal *temp, text **keys, int count,
  const Jsonb *newjb, bool create, const text *null_handle, bool lax)
{
  assert(temp); assert(temp->temptype == T_TJSONB); assert(keys);
  assert(count > 0); assert(lax || newjb); assert(! lax || null_handle);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = lax ?
    (varfunc) &datum_jsonb_set_lax : (varfunc) &datum_jsonb_set;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = lax ? 5 : 4;
  lfinfo.param[0] = PointerGetDatum(keys);
  lfinfo.param[1] = Int32GetDatum(count);
  lfinfo.param[2] = PointerGetDatum(newjb);
  lfinfo.param[3] = BoolGetDatum(create);
  if (lax)
    lfinfo.param[4] = PointerGetDatum(null_handle);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant op may fail on an inapplicable value */
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Replace a value specified by a path with a new value in a temporal
 * JSONB value
 * @details The value at the path of each JSONB value, as #jsonb_set replaces
 * it in a JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] keys Keys @nullable_elements
 * @param[in] count Number of elements in the input array
 * @param[in] newjb Value
 * @param[in] create When true, if the last path step is an array index that
 * is out of range, the value is added at the beginning of the array if the
 * index is negative, or at the end of the array if it is positive
 * @csqlfn #Tjsonb_set()
 */
Temporal *
tjsonb_set(const Temporal *temp, text **keys, int count, const Jsonb *newjb,
  bool create)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(keys, NULL);
  VALIDATE_NOT_NULL(newjb, NULL);
  if (! ensure_positive(count))
    return NULL;
  return tjsonb_set_intl(temp, keys, count, newjb, create, NULL, false);
}

/**
 * @ingroup meos_json_json
 * @brief Replace a value specified by a path with a new value in a temporal
 * JSONB value
 * using the lax mode
 * @details The value at the path of each JSONB value, as #jsonb_set_lax
 * replaces it in a JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] keys Keys @nullable_elements
 * @param[in] count Number of elements in the input array
 * @param[in] newjb Value, `NULL` treated as @p null_handle states @nullable
 * @param[in] create When true, if the last path step is an array index that
 * is out of range, the value is added at the beginning of the array if the
 * index is negative, or at the end of the array if it is positive
 * @param[in] null_handle States the null value treatment, which must be one of
 * 'raise_exception', 'use_json_null', 'delete_key', or 'return_target'
 * @csqlfn #Tjsonb_set_lax()
 */
Temporal *
tjsonb_set_lax(const Temporal *temp, text **keys, int count,
  const Jsonb *newjb, bool create, const text *null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(keys, NULL);
  VALIDATE_NOT_NULL(null_handle, NULL);
  if (! ensure_positive(count))
    return NULL;
  return tjsonb_set_intl(temp, keys, count, newjb, create, null_handle,
    true);
}

/*****************************************************************************/

/**
 * @brief Return the value that stands for a missing or invalid value of a
 * key extracted from a JSONB value into a base alphanumeric type
 * @details The lifting functions recognize this value as a missing result, as
 * #tfunc_tinstant and #lfunc_set do with the error value of a lift. For a
 * boolean it is a word that is neither false nor true, so that a false value
 * is not taken for a missing one; for an integer or a float it is the maximum
 * of the type; for a text it is the NULL pointer.
 * @param[in] basetype Base type
 */
Datum
jsonb_to_alphanum_error(MeosType basetype)
{
  assert(alphanum_basetype(basetype));
  switch (basetype)
  {
    case T_BOOL:
      return Int32GetDatum(2);
    case T_INT4:
      return Int32GetDatum(INT_MAX);
    case T_INT8:
      return Int64GetDatum(INT64_MAX);
    case T_FLOAT8:
      return Float8GetDatum(DBL_MAX);
    case T_TEXT:
      return PointerGetDatum(NULL);
    default:
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Unknown alphanumeric base type: %s", meostype_name(basetype));
      return PointerGetDatum(NULL);
  }
}

/**
 * @brief Convert the number of a JSONB value into a base number or boolean
 * @details The number is converted as #jsonb_to_int32, #jsonb_to_int64 and
 * #jsonb_to_float8 convert a JSONB number, that is, as PostgreSQL casts a
 * numeric: an integer is the number rounded to the nearest, half away from
 * zero, and a number outside the range of the integer type is an error, whose
 * value is the one #jsonb_to_alphanum_error states for the type; a float is
 * the double nearest the number. A boolean is true when the number is not
 * zero.
 * @param[in] num Number
 * @param[in] resbasetype Resulting base type
 */
static Datum
numeric_to_alphanum(Numeric num, MeosType resbasetype)
{
  assert(num); assert(resbasetype != T_TEXT);
  switch (resbasetype)
  {
    case T_BOOL:
    {
      Numeric zero = int32_to_numeric(0);
      bool result = pg_numeric_cmp(num, zero) != 0;
      pfree(zero);
      return BoolGetDatum(result);
    }
    case T_INT4:
      return Int32GetDatum(numeric_to_int32(num));
    case T_INT8:
      return Int64GetDatum(numeric_to_int64(num));
    case T_FLOAT8:
      return Float8GetDatum(numeric_to_float8(num));
    default:
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Unknown numeric base type: %s", meostype_name(resbasetype));
      return PointerGetDatum(NULL);
  }
}

/**
 * @brief Convert a JSONB value into a base alphanumeric value
 * @param[in] jb JSONB value
 * @param[in] key Key to extract from the JSONB object
 * @param[in] resbasetype Resulting base type
 * @param[in] null_handle States the null value treatment
 * @param[out] absent True when the result has no value, the key missing or
 * its value invalid, since every number is an answer and none can stand for
 * no value
 * @note Supported JSONB types: boolean, numeric, string. A number, and a
 * string holding one, is converted by #numeric_to_alphanum, as PostgreSQL
 * casts a numeric. A boolean read from a number is true when the number is
 * not zero, as a number read from a boolean is 1 when the boolean is true.
 */
static Datum
jsonb_to_alphanum(const Jsonb *jb, const char *key, MeosType resbasetype,
  nullHandleType null_handle, bool *absent)
{
  assert(jb); assert(key); assert(alphanum_basetype(resbasetype));
  assert(absent);
  *absent = false;

  /* Lookup key in the JSONB object, which writes the value found */
  JsonbValue found;
  JsonbValue *v = JsonContainerIsObject(&jb->root) ?
    getKeyJsonValueFromContainer((JsonbContainer *) &jb->root, key,
      strlen(key), &found) : NULL;

  /* If value is NULL */
  if (! v)
  {
    if (null_handle == NULL_ERROR)
      meos_error(ERROR, MEOS_ERR_NULL_RESULT,
        "The lifted operation returned NULL");
    if (null_handle == NULL_ERROR || null_handle == NULL_RETURN ||
        null_handle == NULL_DELETE)
    {
      *absent = true;
      return jsonb_to_alphanum_error(resbasetype);
    }
    if (null_handle == NULL_JSON_NULL)
      return PointerGetDatum(pg_jsonb_in("null"));
    /* NULL_INVALID or any other unhandled case */
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Invalid null_handle value: %d", null_handle);
    return (Datum) 0;
  }

  /* Transform the value */
  switch (v->type)
  {
    case jbvBool:
    {
      if (resbasetype == T_BOOL)
        return BoolGetDatum(v->val.boolean);
      else if (resbasetype == T_INT4)
        return v->val.boolean ? Int32GetDatum(1) : Int32GetDatum(0);
      else if (resbasetype == T_INT8)
        return v->val.boolean ? Int64GetDatum(1) : Int64GetDatum(0);
      else if (resbasetype == T_FLOAT8)
        return v->val.boolean ? Float8GetDatum(1.0) : Float8GetDatum(0.0);
      else /* resbasetype == T_TEXT */
        return PointerGetDatum(pg_cstring_to_text(v->val.boolean ?
          "true" : "false"));
    }

    case jbvNumeric:
    {
      if (resbasetype != T_TEXT)
        return numeric_to_alphanum(v->val.numeric, resbasetype);
      char *cstr = pg_numeric_out(v->val.numeric);
      Datum val = PointerGetDatum(pg_cstring_to_text(cstr));
      pfree(cstr);
      return val;
    }

    case jbvString:
    {
      Datum val;
      char *buf = palloc(v->val.string.len + 1);
      memcpy(buf, v->val.string.val, v->val.string.len);
      buf[v->val.string.len] = '\0';
      if (resbasetype == T_BOOL)
      {
        return BoolGetDatum(bool_in(buf));
      }
      else if (tnumber_basetype(resbasetype))
      {
        /* The whole string is a number, read exactly by #pg_numeric_in */
        char *endptr;
        (void) strtod(buf, &endptr);
        while (isspace((unsigned char) *endptr))
          endptr++;
        Numeric num = (endptr == buf || *endptr != '\0') ? NULL :
          pg_numeric_in(buf, -1);
        if (! num)
        {
          *absent = true;
          meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
            "Invalid numeric string for key \"%s\": %s", key, buf);
          pfree(buf);
          return jsonb_to_alphanum_error(resbasetype);
        }
        pfree(buf);
        val = numeric_to_alphanum(num, resbasetype);
        pfree(num);
        return val;
      }
      else /* resbasetype == T_TTEXT */
      {
        text *txt = pg_cstring_to_text(buf);
        val = PointerGetDatum(txt);
      }
      pfree(buf);
      return val;
    }

    default:
    {
      *absent = true;
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Unsupported JSONB value type for key \"%s\"", key);
      return jsonb_to_alphanum_error(resbasetype);
    }
  }
}

/**
 * @brief Convert a JSONB value into a base alphanumeric value
 * @details The Datum form of #jsonb_to_alphanum, the function a lift applies
 * @param[in] jb JSONB value
 * @param[in] key Key to extract from the JSONB object
 * @param[in] resbasetype Resulting type
 * @param[in] null_handle States the null value treatment
 * @param[out] absent Pointer to the flag stating that the result has no
 * value, the @p resabsent of the lifted function that @p reportsabsent
 * @note Supported JSONB types: boolean, numeric, string
 */
Datum
datum_jsonb_to_alphanum(Datum jb, Datum key, Datum resbasetype,
  Datum null_handle, Datum absent)
{
  return jsonb_to_alphanum(DatumGetJsonbP(jb),
    (const char *) DatumGetPointer(key), (MeosType) DatumGetInt32(resbasetype),
    (nullHandleType) DatumGetInt32(null_handle),
    (bool *) DatumGetPointer(absent));
}

/**
 * @brief Convert a JSONB value into a spatial value by extracting one key
 * @details The value of the key is a string in the text input format of the
 * base type of the result, as #basetype_in reads it, and it is a point when
 * the result is a temporal point. This is the spatial counterpart of
 * #jsonb_to_alphanum, whose treatment of a missing key it follows.
 * @param[in] jb JSONB value
 * @param[in] key Key to extract from the JSONB object
 * @param[in] restype Resulting temporal type
 * @param[in] null_handle States the null value treatment
 * @return The value, or NULL when the key is missing or its value is invalid
 */
static Datum
jsonb_to_spatial(const Jsonb *jb, const char *key, MeosType restype,
  nullHandleType null_handle)
{
  assert(jb); assert(key); assert(tgeo_type_all(restype));

  /* Lookup key in the JSONB object, which writes the value found */
  JsonbValue found;
  JsonbValue *v = JsonContainerIsObject(&jb->root) ?
    getKeyJsonValueFromContainer((JsonbContainer *) &jb->root, key,
      strlen(key), &found) : NULL;
  if (! v)
  {
    if (null_handle == NULL_ERROR)
    {
      meos_error(ERROR, MEOS_ERR_NULL_RESULT,
        "The lifted operation returned NULL");
      return PointerGetDatum(NULL);
    }
    if (null_handle != NULL_RETURN && null_handle != NULL_DELETE)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Invalid null_handle value: %d", null_handle);
      return PointerGetDatum(NULL);
    }
    return PointerGetDatum(NULL);
  }
  if (v->type != jbvString)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The value of key \"%s\" is not a string", key);
    return PointerGetDatum(NULL);
  }

  /* Read the value in the input format of the base type */
  char *buf = palloc(v->val.string.len + 1);
  memcpy(buf, v->val.string.val, v->val.string.len);
  buf[v->val.string.len] = '\0';
  Datum result;
  bool valid = basetype_in(buf, temptype_basetype(restype), true, &result);
  pfree(buf);
  if (! valid)
    return PointerGetDatum(NULL);
  if (tpoint_type(restype))
  {
    const GSERIALIZED *gs = DatumGetGserializedP(result);
    if (! ensure_point_type(gs) || ! ensure_not_empty(gs))
    {
      pfree(DatumGetPointer(result));
      return PointerGetDatum(NULL);
    }
  }
  return result;
}

/**
 * @brief Convert a JSONB value into a spatial value by extracting one key
 * @param[in] jb JSONB value
 * @param[in] key Key to extract from the JSONB object
 * @param[in] restype Resulting temporal type
 * @param[in] null_handle States the null value treatment
 */
Datum
datum_jsonb_to_spatial(Datum jb, Datum key, Datum restype, Datum null_handle)
{
  return jsonb_to_spatial(DatumGetJsonbP(jb),
    (const char *) DatumGetPointer(key), (MeosType) DatumGetInt32(restype),
    (nullHandleType) DatumGetInt32(null_handle));
}

/**
 * @brief Convert a temporal JSONB value into a temporal alphanumeric value by
 * extracting one key
 * @param[in] temp Temporal JSONB value
 * @param[in] key Key to extract from the JSONB object
 * @param[in] resbasetype Resulting base type
 * @param[in] interp Interpolation
 * @param[in] null_handle States the null value treatment
 * @note Supported JSONB types: boolean, numeric, string
 */
Temporal *
tjsonb_to_talphanum(const Temporal *temp, const char *key,
  MeosType restype, interpType interp, nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  assert(temp); assert(key); assert(temp->temptype == T_TJSONB);
  assert(talphanum_type(restype));

  MeosType resbasetype = temptype_basetype(restype);
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_to_alphanum;
  lfinfo.argtype[0] = T_JSONB;
  lfinfo.numparam = 4;
  lfinfo.param[0] = PointerGetDatum(key);
  lfinfo.param[1] = Int32GetDatum(resbasetype);
  lfinfo.param[2] = null_handle;
  lfinfo.param[3] = PointerGetDatum(&lfinfo.resabsent);
  lfinfo.restype = restype;
  lfinfo.reslinear = (interp == LINEAR);
  /* Every number is an answer, so the function states a result with no
   * value in resabsent */
  lfinfo.reserror = jsonb_to_alphanum_error(resbasetype);
  lfinfo.reportsabsent = true;
  lfinfo.resnull = null_handle; /* per-instant result may be NULL */
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal boolean by extracting
 * one key
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tbool()
 */
Temporal *
tjsonb_to_tbool(const Temporal *temp, const char *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_talphanum(temp, key, T_TBOOL, STEP, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal integer by extracting
 * one key
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tint()
 */
Temporal *
tjsonb_to_tint(const Temporal *temp, const char *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_talphanum(temp, key, T_TINT, STEP, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal big integer by
 * extracting one key
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tbigint()
 */
Temporal *
tjsonb_to_tbigint(const Temporal *temp, const char *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_talphanum(temp, key, T_TBIGINT, STEP, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal float by extracting
 * one key
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] interp Interpolation
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tfloat()
 */
Temporal *
tjsonb_to_tfloat(const Temporal *temp, const char *key, interpType interp,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_talphanum(temp, key, T_TFLOAT, interp, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal text by extracting
 * one key
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_ttext_key()
 */
Temporal *
tjsonb_to_ttext_key(const Temporal *temp, const char *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_talphanum(temp, key, T_TTEXT, STEP, null_handle);
}

/*****************************************************************************/

/**
 * @brief Convert a temporal JSONB value into a temporal geo value by
 * extracting one key
 * @details This is the spatial counterpart of #tjsonb_to_talphanum
 * @param[in] temp Temporal JSONB value
 * @param[in] key Key to extract from the JSONB object
 * @param[in] restype Resulting temporal type
 * @param[in] interp Interpolation
 * @param[in] null_handle States the null value treatment
 */
Temporal *
tjsonb_to_tspatial(const Temporal *temp, const char *key, MeosType restype,
  interpType interp, nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  assert(temp); assert(key); assert(temp->temptype == T_TJSONB);
  assert(tgeo_type_all(restype));

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_to_spatial;
  lfinfo.argtype[0] = T_JSONB;
  lfinfo.numparam = 3;
  lfinfo.param[0] = PointerGetDatum(key);
  lfinfo.param[1] = Int32GetDatum(restype);
  lfinfo.param[2] = null_handle;
  lfinfo.restype = restype;
  lfinfo.reslinear = (interp == LINEAR);
  lfinfo.resnull = null_handle; /* per-instant result may be NULL */
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal geometry point by
 * extracting one key whose value is a point in a text format
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] interp Interpolation
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tgeompoint()
 */
Temporal *
tjsonb_to_tgeompoint(const Temporal *temp, const char *key,
  interpType interp, nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_tspatial(temp, key, T_TGEOMPOINT, interp, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal geography point by
 * extracting one key whose value is a point in a text format
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] interp Interpolation
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tgeogpoint()
 */
Temporal *
tjsonb_to_tgeogpoint(const Temporal *temp, const char *key,
  interpType interp, nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_tspatial(temp, key, T_TGEOGPOINT, interp, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal geometry by extracting
 * one key whose value is a geometry in a text format
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tgeometry()
 */
Temporal *
tjsonb_to_tgeometry(const Temporal *temp, const char *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_tspatial(temp, key, T_TGEOMETRY, STEP, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to a temporal geography by extracting
 * one key whose value is a geography in a text format
 * @param[in] temp Temporal JSONB object
 * @param[in] key Key to extract
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_to_tgeography()
 */
Temporal *
tjsonb_to_tgeography(const Temporal *temp, const char *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_to_tspatial(temp, key, T_TGEOGRAPHY, STEP, null_handle);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Return a temporal JSON value without nulls
 * @param[in] temp Temporal JSON value
 * @param[in] strip_in_arrays True when nulls are removed from the arrays
 * @csqlfn #Tjson_strip_nulls()
 */
Temporal *
tjson_strip_nulls(const Temporal *temp, bool strip_in_arrays)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_json_strip_nulls;
  lfinfo.argtype[0] = T_TTEXT;
  lfinfo.numparam = 1;
  lfinfo.param[0] = BoolGetDatum(strip_in_arrays);
  lfinfo.restype = T_TTEXT;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return a temporal JSONB value without nulls
 * @param[in] temp Temporal JSONB value
 * @param[in] strip_in_arrays True when nulls are removed from the arrays
 * @csqlfn #Tjsonb_strip_nulls()
 */
Temporal *
tjsonb_strip_nulls(const Temporal *temp, bool strip_in_arrays)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_strip_nulls;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 1;
  lfinfo.param[0] = BoolGetDatum(strip_in_arrays);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant result may be NULL */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Convert a temporal JSONB value to pretty-printed, indented text
 * @param[in] temp Temporal JSONB value
 * @csqlfn #Tjsonb_pretty()
 */
Temporal *
tjsonb_pretty(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_pretty;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.restype = T_TTEXT;
    lfinfo.resnull = NULL_RETURN; /* per-instant result may be NULL */
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Extract a JSON object field with the given key from a temporal JSON
 * value
 * @param[in] temp Temporal JSON value
 * @param[in] key Key
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjson_object_field()
 */
Temporal *
tjson_object_field(const Temporal *temp, const text *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjson_object_field_common(temp, key, false, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Extract a JSONB object field with the given key from a temporal
 * JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] key Key
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_object_field()
 */
Temporal *
tjsonb_object_field(const Temporal *temp, const text *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_object_field_common(temp, key, false, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Extract a JSONB object field with the given key from a temporal
 * JSONB value as a temporal text
 * @param[in] temp Temporal JSONB value
 * @param[in] key Key
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_object_field_text()
 */
Temporal *
tjsonb_object_field_text(const Temporal *temp, const text *key,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(key, NULL);
  return tjsonb_object_field_common(temp, key, true, null_handle);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Extract an array element from a temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] idx Index
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_array_element()
 */
Temporal *
tjsonb_array_element(const Temporal *temp, int idx,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL);
  return tjsonb_array_element_common(temp, idx, false, null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Extract an array element from a temporal JSONB value as a temporal
 * text
 * @param[in] temp Temporal JSONB value
 * @param[in] idx Index
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_array_element_text()
 */
Temporal *
tjsonb_array_element_text(const Temporal *temp, int idx,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL);
  return tjsonb_array_element_common(temp, idx, true, null_handle);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Extract a temporal JSONB value specified by a path
 * @param[in] temp Temporal JSONB value
 * @param[in] path_elems Keys @nullable_elements
 * @param[in] path_len Number of elements in the input array
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_extract_path()
 */
Temporal *
tjsonb_extract_path(const Temporal *temp, text **path_elems, int path_len,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(path_elems, NULL);
  if (! ensure_positive(path_len))
    return NULL;
  return tjsonb_extract_path_common(temp, path_elems, path_len, false,
    null_handle);
}

/**
 * @ingroup meos_json_json
 * @brief Extract a temporal JSONB value specified by a path as a temporal
 * text
 * @param[in] temp Temporal JSONB value
 * @param[in] path_elems Keys @nullable_elements
 * @param[in] path_len Number of elements in the input array
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_extract_path_text()
 */
Temporal *
tjsonb_extract_path_text(const Temporal *temp, text **path_elems,
  int path_len, nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(path_elems, NULL);
  if (! ensure_positive(path_len))
    return NULL;
  return tjsonb_extract_path_common(temp, path_elems, path_len, true,
    null_handle);
}

/*****************************************************************************
 * Path functions
 *****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Delete an item specified by a path from a temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] path_elems Array of path elements @nullable_elements
 * @param[in] path_len Number of elements in the input array
 * @csqlfn #Tjsonb_delete_path()
 */
Temporal *
tjsonb_delete_path(const Temporal *temp, text **path_elems, int path_len)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(path_elems, NULL);
  if (! ensure_positive(path_len))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_delete_path;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 2;
  lfinfo.param[0] = PointerGetDatum(path_elems);
  lfinfo.param[1] = Int32GetDatum(path_len);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant op may fail on an inapplicable value */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return true when a path holds a NULL element
 * @details A NULL element is the NULL of the SQL array the path comes from,
 * and a path holding one extracts no value, as in #pg_jsonb_get_element
 * @param[in] path_elems Path elements
 * @param[in] path_len Number of elements in the input array
 */
bool
path_contains_nulls(text **path_elems, int path_len)
{
  for (int i = 0; i < path_len; i++)
  {
    if (! path_elems[i])
      return true;
  }
  return false;
}

/**
 * @ingroup meos_json_json
 * @brief Extract an item specified by a path from a temporal JSON value
 * @param[in] temp Temporal JSON value
 * @param[in] path_elems Keys @nullable_elements
 * @param[in] path_len Number of elements in the input array
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjson_extract_path()
 */
Temporal *
tjson_extract_path(const Temporal *temp, text **path_elems, int path_len,
  nullHandleType null_handle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL); VALIDATE_NOT_NULL(path_elems, NULL);
  if (! ensure_positive(path_len))
    return NULL;
  /* A path holding a NULL element extracts no value */
  if (path_contains_nulls(path_elems, path_len))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_json_extract_path_text;
  lfinfo.argtype[0] = T_TTEXT;
  lfinfo.numparam = 2;
  lfinfo.param[0] = PointerGetDatum(path_elems);
  lfinfo.param[1] = Int32GetDatum(path_len);
  lfinfo.restype = T_TTEXT;
  lfinfo.resnull = null_handle; /* Handle NULL result */
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_internal_json_json
 * @brief Extract a temporal JSONB value specified by a path as a JSONB or a
 * text
 * @param[in] temp Temporal JSONB value
 * @param[in] path_elems Keys
 * @param[in] path_len Number of elements in the input array
 * @param[in] astext True when the output is a temporal text
 * @param[in] null_handle States the null value treatment
 * @csqlfn #Tjsonb_extract_path(), #Tjsonb_extract_path_text()
 */
Temporal *
tjsonb_extract_path_common(const Temporal *temp, text **path_elems,
  int path_len, bool astext, nullHandleType null_handle)
{
  assert(temp); assert(path_elems); assert(path_len > 0);
  assert(temp->temptype == T_TJSONB);
  /* A path holding a NULL element extracts no value */
  if (path_contains_nulls(path_elems, path_len))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = astext ? (varfunc) &datum_jsonb_extract_path_text :
    (varfunc) &datum_jsonb_extract_path;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 2;
  lfinfo.param[0] = PointerGetDatum(path_elems);
  lfinfo.param[1] = Int32GetDatum(path_len);
  lfinfo.restype = astext ? T_TTEXT : T_TJSONB;
  lfinfo.resnull = null_handle; /* Handle NULL result */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Replace a temporal JSONB value specified by a path with a new value
 * @details If the item designated by the path is an array element, new_value
 * will be inserted before that item if insert_after is false (which is the
 * default), or after it if insert_after is true. If the item designated by
 * the path is an object field, new_value will be inserted only if the object
 * does not already contain that key. All earlier steps in the path must exist,
 * or the target is returned unchanged. As with the path oriented operators,
 * negative integers that appear in the path count from the end of JSON arrays.
 * If the last path step is an array index that is out of range, the new value
 * is added at the beginning of the array if the index is negative, or at the
 * end of the array if it is positive.
 * @param[in] temp Temporal JSONB value
 * @param[in] path_elems Array of path elements @nullable_elements
 * @param[in] path_len Number of elements in the input array
 * @param[in] newjb New value
 * @param[in] after When true, if the last path step is an array index that
 * is out of range, the new value is added at the beginning of the array if
 * the index is negative, or at the end of the array if it is positive
 * @csqlfn #Tjsonb_insert()
 */
Temporal *
tjsonb_insert(const Temporal *temp, text **path_elems, int path_len,
  const Jsonb *newjb, bool after)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(path_elems, NULL);
  VALIDATE_NOT_NULL(newjb, NULL);
  if (! ensure_positive(path_len))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_insert;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 4;
  lfinfo.param[0] = PointerGetDatum(path_elems);
  lfinfo.param[1] = Int32GetDatum(path_len);
  lfinfo.param[2] = PointerGetDatum(newjb);
  lfinfo.param[3] = BoolGetDatum(after);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant op may fail on an inapplicable value */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_json_json
 * @brief Return true if a JSON path expression returns at least one item for a
 * temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] jp JSON path expression
 * @param[in] vars JSON variables, NULL for none
 * @param[in] silent When true, the following errors are suppressed: missing
 * object field or array element, unexpected JSON item type, datetime and
 * numeric errors, when false, no errors are suppressed
 * @param[in] tz When true, support comparisons of date/time values that
 * require timezone-aware conversions, false otherwise
 * @csqlfn #Tjsonb_path_exists(), #Tjsonb_path_exists_tz()
 */
Temporal *
tjsonb_path_exists_intl(const Temporal *temp, const JsonPath *jp,
  const Jsonb *vars, bool silent, bool tz)
{
  assert(temp); assert(temp->temptype == T_TJSONB); assert(jp);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_path_exists;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 4;
  lfinfo.param[0] = PointerGetDatum(jp);
  lfinfo.param[1] = PointerGetDatum(vars);
  lfinfo.param[2] = BoolGetDatum(silent);
  lfinfo.param[3] = BoolGetDatum(tz);
  lfinfo.restype = T_TBOOL;
  /* An instant whose path raises a suppressed error has no answer and is left
   * out, as in #tjsonb_path_query_first */
  lfinfo.reserror = jsonb_to_alphanum_error(T_BOOL);
  lfinfo.resnull = NULL_DELETE;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return true if a JSON path expression returns at least one item for a
 * temporal JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] jp JSON path expression
 * @param[in] vars JSON variables
 * @param[in] silent When true, the following errors are suppressed: missing
 * object field or array element, unexpected JSON item type, datetime and
 * numeric errors, when false, no errors are suppressed
 * @param[in] tz When true, support comparisons of date/time values that
 * require timezone-aware conversions, false otherwise
 * @csqlfn #Tjsonb_path_exists(), #Tjsonb_path_exists_tz()
 */
Temporal *
tjsonb_path_exists(const Temporal *temp, const JsonPath *jp, const Jsonb *vars,
  bool silent, bool tz)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(jp, NULL);
  VALIDATE_NOT_NULL(vars, NULL);
  return tjsonb_path_exists_intl(temp, jp, vars, silent, tz);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_json_json
 * @brief Return the result of a JSON path predicate check of a temporal JSONB
 * value
 * @param[in] temp Temporal JSONB value
 * @param[in] jp JSON path expression
 * @param[in] vars JSON variables, NULL for none
 * @param[in] silent When true, the following errors are suppressed: missing
 * object field or array element, unexpected JSON item type, datetime and
 * numeric errors, when false, no errors are suppressed
 * @param[in] tz When true, support comparisons of date/time values that
 * require timezone-aware conversions, false otherwise
 * @csqlfn #Tjsonb_path_match(), #Tjsonb_path_match_tz()
 */
Temporal *
tjsonb_path_match_intl(const Temporal *temp, const JsonPath *jp,
  const Jsonb *vars, bool silent, bool tz)
{
  assert(temp); assert(temp->temptype == T_TJSONB); assert(jp);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_path_match;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 4;
  lfinfo.param[0] = PointerGetDatum(jp);
  lfinfo.param[1] = PointerGetDatum(vars);
  lfinfo.param[2] = BoolGetDatum(silent);
  lfinfo.param[3] = BoolGetDatum(tz);
  lfinfo.restype = T_TBOOL;
  /* An instant whose predicate has no answer is left out, as in
   * #tjsonb_path_query_first */
  lfinfo.reserror = jsonb_to_alphanum_error(T_BOOL);
  lfinfo.resnull = NULL_DELETE;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_json_json
 * @brief Return the result of a JSON path predicate check of a temporal JSONB
 * value
 * @param[in] temp Temporal JSONB value
 * @param[in] jp JSON path expression
 * @param[in] vars JSON variables
 * @param[in] silent When true, the following errors are suppressed: missing
 * object field or array element, unexpected JSON item type, datetime and
 * numeric errors, when false, no errors are suppressed
 * @param[in] tz When true, support comparisons of date/time values that
 * require timezone-aware conversions, false otherwise
 * @csqlfn #Tjsonb_path_match(), #Tjsonb_path_match_tz()
 */
Temporal *
tjsonb_path_match(const Temporal *temp, const JsonPath *jp, const Jsonb *vars,
  bool silent, bool tz)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(jp, NULL);
  VALIDATE_NOT_NULL(vars, NULL);
  return tjsonb_path_match_intl(temp, jp, vars, silent, tz);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Extract the items specified by a JSON path expression from a temporal
 * JSONB value
 * @param[in] temp Temporal JSONB value
 * @param[in] jp JSON path expression
 * @param[in] vars JSON variables
 * @param[in] silent When true, the following errors are suppressed: missing
 * object field or array element, unexpected JSON item type, datetime and
 * numeric errors, when false, no errors are suppressed
 * @param[in] tz When true, support comparisons of date/time values that
 * require timezone-aware conversions, false otherwise
 * @csqlfn #Tjsonb_path_query_array(), #Tjsonb_path_query_array_tz()
 */
Temporal *
tjsonb_path_query_array(const Temporal *temp, const JsonPath *jp,
  const Jsonb *vars, bool silent, bool tz)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(jp, NULL);
  VALIDATE_NOT_NULL(vars, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_path_query_array;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 4;
  lfinfo.param[0] = PointerGetDatum(jp);
  lfinfo.param[1] = PointerGetDatum(vars);
  lfinfo.param[2] = BoolGetDatum(silent);
  lfinfo.param[3] = BoolGetDatum(tz);
  lfinfo.restype = T_TJSONB;
    lfinfo.resnull = NULL_RETURN; /* per-instant result may be NULL */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @ingroup meos_json_json
 * @brief Extract the first item specified by a JSON path expression from a
 * temporal JSONB value
 * @details If there are no items, return NULL.
 * @param[in] temp Temporal JSONB value
 * @param[in] jp JSON path expression
 * @param[in] vars JSON variables
 * @param[in] silent When true, the following errors are suppressed: missing
 * object field or array element, unexpected JSON item type, datetime and
 * numeric errors, when false, no errors are suppressed
 * @param[in] tz When true, support comparisons of date/time values that
 * require timezone-aware conversions, false otherwise
 * @csqlfn #Tjsonb_path_query_first(), #Tjsonb_path_query_first_tz()
 */
Temporal *
tjsonb_path_query_first(const Temporal *temp, const JsonPath *jp,
  const Jsonb *vars, bool silent, bool tz)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TJSONB(temp, NULL); VALIDATE_NOT_NULL(jp, NULL);
  VALIDATE_NOT_NULL(vars, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_jsonb_path_query_first;
  lfinfo.argtype[0] = T_TJSONB;
  lfinfo.numparam = 4;
  lfinfo.param[0] = PointerGetDatum(jp);
  lfinfo.param[1] = PointerGetDatum(vars);
  lfinfo.param[2] = BoolGetDatum(silent);
  lfinfo.param[3] = BoolGetDatum(tz);
  lfinfo.restype = T_TJSONB;
  lfinfo.resnull = NULL_DELETE; /* Handle NULL result */
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

