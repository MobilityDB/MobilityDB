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
 * @brief Functions for parsing base, set, span, tbox, and temporal types
 * @details Many functions make two passes for parsing, the first one to obtain
 * the number of elements in order to do memory allocation with @p palloc, the
 * second one to create the type. This is the only approach we can see at the
 * moment which is both correct and simple.
 */

#include "temporal/type_parser.h"

/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/temporal.h"
#include "temporal/type_util.h"
#include "geo/tspatial_parser.h"
#if RGEO
  #include "rgeo/trgeo_parser.h"
#endif /* RGEO */

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/*****************************************************************************/
/* Function defined in formatting.c */
extern bool scanner_isspace(char ch);

/*****************************************************************************/

/**
 * @brief Ensure there is no more input excepted white spaces
 */
bool
ensure_end_input(const char **str, const char *type)
{
  p_whitespace(str);
  if (**str != 0)
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Extraneous characters at the end", type);
    return false;
  }
  return true;
}

/**
 * @brief Input a white space from the buffer
 */
void
p_whitespace(const char **str)
{
  while (**str == ' ' || **str == '\n' || **str == '\r' || **str == '\t')
    *str += 1;
  return;
}

/**
 * @brief Input an opening brace from the buffer
 */
bool
p_delimchar(const char **str, char delim)
{
  p_whitespace(str);
  if (**str == delim)
  {
    *str += 1;
    return true;
  }
  return false;
}

/**
 * @brief Input an opening brace from the buffer
 */
bool
p_obrace(const char **str)
{
  p_whitespace(str);
  if (**str == '{')
  {
    *str += 1;
    return true;
  }
  return false;
}

/**
 * @brief Ensure to input an opening brace from the buffer
 */
bool
ensure_obrace(const char **str, const char *type)
{
  if (! p_obrace(str))
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing opening brace", type);
    return false;
  }
  return true;
}

/**
 * @brief Input a closing brace from the buffer
 */
bool
p_cbrace(const char **str)
{
  p_whitespace(str);
  if (**str == '}')
  {
    *str += 1;
    return true;
  }
  return false;
}

/**
 * @brief Ensure to input a closing brace from the buffer
 */
bool
ensure_cbrace(const char **str, const char *type)
{
  if (! p_cbrace(str))
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing closing brace", type);
    return false;
  }
  return true;
}

/**
 * @brief Input an opening bracket from the buffer
 */
bool
p_obracket(const char **str)
{
  p_whitespace(str);
  if (**str == '[')
  {
    *str += 1;
    return true;
  }
  return false;
}

/**
 * @brief Input a closing bracket from the buffer
 */
bool
p_cbracket(const char **str)
{
  p_whitespace(str);
  if (**str == ']')
  {
    *str += 1;
    return true;
  }
  return false;
}

/**
 * @brief Input an opening parenthesis from the buffer
 */
bool
p_oparen(const char **str)
{
  p_whitespace(str);
  if (**str == '(')
  {
    *str += 1;
    return true;
  }
  return false;
}

/**
 * @brief Ensure to input an opening parenthesis from the buffer
 */
bool
ensure_oparen(const char **str, const char *type)
{
  if (!p_oparen(str))
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Could not parse %s value: Missing opening parenthesis", type);
    return false;
  }
  return true;
}

/**
 * @brief Input a closing parenthesis from the buffer
 */
bool
p_cparen(const char **str)
{
  p_whitespace(str);
  if (**str == ')')
  {
    *str += 1;
    return true;
  }
  return false;
}

/**
 * @brief Ensure to input a closing parenthesis from the buffer
 */
bool
ensure_cparen(const char **str, const char *type)
{
  if (!p_cparen(str))
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing closing parenthesis", type);
    return false;
  }
  return true;
}

/**
 * @brief Input a comma from the buffer
 */
bool
p_comma(const char **str)
{
  p_whitespace(str);
  if (**str == ',')
  {
    *str += 1;
    return true;
  }
  return false;
}

/*****************************************************************************/

/**
 * @brief Input a double from the buffer
 * @errval false
 */
bool
double_parse(const char **str, double *result)
{
  char *nextstr = (char *) *str;
  /* Locale-safe: pins the decimal separator to '.' (see meos_strtod). */
  *result = double_zero_canon(meos_strtod(*str, &nextstr));
  if (*str == nextstr)
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Invalid input syntax for type double");
    return false;
  }
  if (! ensure_finite(*result))
    return false;
  *str = nextstr;
  return true;
}

/**
 * @brief Parse a base value from the buffer
 * @errval false
 */
bool
basetype_parse(const char **str, MeosType basetype, char delim, Datum *result)
{
  p_whitespace(str);
  size_t pos = 0;
  /* Save the original string for error handling */
  char *origstr = (char *) *str;
  char *str1;

  /* ttext values must be enclosed between double quotes */
  if (**str == '"')
  {
    /* Unescape the quoted value (inverse of #string_escape) and require the
     * delimiter to follow it, possibly after some whitespace */
    size_t consumed = string_unescape(*str, &str1);
    if (! consumed)
      return false;
    pos += consumed;
    while ((*str)[pos] != '\0' && (*str)[pos] != delim &&
        scanner_isspace((*str)[pos]))
      pos++;
    if ((*str)[pos] != delim)
    {
      pfree(str1);
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Missing delimeter character '%c': %s", delim, origstr);
      return false;
    }
  }
  else
  {
    while ((*str)[pos] != delim && (*str)[pos] != '\0')
      pos++;
    if ((*str)[pos] == '\0')
    {
      meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
        "Missing delimeter character '%c': %s", delim, origstr);
      return false;
    }
    str1 = (char *) palloc(sizeof(char) * (pos + 1));
    for (size_t i = 0; i < pos; i++)
      str1[i] = (*str)[i];
    str1[pos] = '\0';
  }
  bool success = basetype_in(str1, basetype, false, result);
  pfree(str1);
  if (! success)
    return false;
  /* The delimeter is NOT consumed */
  *str += pos;
  return true;
}

/*****************************************************************************/

/**
 * @brief Parse a temporal box value from the buffer
 * @errval NULL
 */
TBox *
tbox_parse(const char **str)
{
  bool hasx = false, hast = false;
  Span span;
  Span period;
  const char *type_str = meostype_name(T_TBOX);

  p_whitespace(str);
  /* By default the span type is float span */
  MeosType spantype = T_FLOATSPAN;
  if (pg_strncasecmp(*str, "TBOXBIGINT", 10) == 0)
  {
    spantype = T_BIGINTSPAN;
    *str += 10;
    p_whitespace(str);
  }
  else if (pg_strncasecmp(*str, "TBOXINT", 7) == 0)
  {
    spantype = T_INTSPAN;
    *str += 7;
    p_whitespace(str);
  }
  else if (pg_strncasecmp(*str, "TBOXFLOAT", 9) == 0)
  {
    *str += 9;
    p_whitespace(str);
  }
  else if (pg_strncasecmp(*str, "TBOX", 4) == 0)
  {
    *str += 4;
    p_whitespace(str);
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT, 
      "Could not parse %s value: Missing prefix 'TBox'", type_str);
    return NULL;
  }
  /* Determine whether the box has X and/or T dimensions */
  if (pg_strncasecmp(*str, "XT", 2) == 0)
  {
    hasx = hast = true;
    *str += 2;
    p_whitespace(str);
  }
  else if (pg_strncasecmp(*str, "X", 1) == 0)
  {
    hasx = true;
    *str += 1;
    p_whitespace(str);
  }
  else if (pg_strncasecmp(*str, "T", 1) == 0)
  {
    hast = true;
    *str += 1;
    p_whitespace(str);
  }
  else
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing dimension information", type_str);
    return NULL;
  }
  /* Parse opening parenthesis */
  if (! ensure_oparen(str, type_str))
    return NULL;

  if (hasx)
  {
    if (! span_parse(str, spantype, false, &span))
      return NULL;
    if (hast)
    {
      /* Consume the optional comma separating the span and the period */
      p_whitespace(str);
      p_comma(str);
    }
  }

  if (hast)
    if (! span_parse(str, T_TSTZSPAN, false, &period))
      return NULL;

  /* Parse closing parenthesis */
  p_whitespace(str);
  if (! ensure_cparen(str, type_str) ||
      /* Ensure there is no more input */
      ! ensure_end_input(str, type_str))
    return NULL;

  return tbox_make(hasx ? &span: NULL, hast ? &period : NULL);
}

/*****************************************************************************/
/* Time Types */

/**
 * @brief Parse a timestamp value from the buffer
 * @errval DT_NOEND
 */
TimestampTz
timestamp_parse(const char **str)
{
  p_whitespace(str);
  int pos = 0;
  while ((*str)[pos] != ',' && (*str)[pos] != ']' && (*str)[pos] != ')' &&
    (*str)[pos] != '}' && (*str)[pos] != '\0')
    pos++;

  char *str1 = palloc(sizeof(char) * (pos + 1));
  strncpy(str1, *str, pos);
  str1[pos] = '\0';
  /* A failed parse is told by the error number, and the value read must be
   * finite, since a temporal value holds finite timestamps only; both return
   * DT_NOEND, which the callers read as a failure. The last argument is for
   * an unused typmod */
  int last_errno = meos_errno_reset();
  TimestampTz result = pg_timestamptz_in(str1, -1);
  pfree(str1);
  *str += pos;
  if (meos_errno())
    return DT_NOEND;
  meos_errno_restore(last_errno);
  if (! ensure_finite_timestamptz(result))
    return DT_NOEND;
  return result;
}

/*****************************************************************************/
/* Set and Span Types */

/**
 * @brief Parse a element value from the buffer
 * @errval false
 */
bool
elem_parse(const char **str, MeosType basetype, Datum *result)
{
  p_whitespace(str);
  char *str1;
  size_t consumed;
  /* ttext and geometry/geography values must be enclosed between double quotes */
  if (**str == '"')
  {
    /* Unescape the quoted value (inverse of #string_escape); the set parser
     * consumes the delimiter (',' or '}') that follows */
    consumed = string_unescape(*str, &str1);
    if (! consumed)
      return false;
  }
  else
  {
    size_t pos = 0;
    while ((*str)[pos] != ',' && (*str)[pos] != '}' &&
        (*str)[pos] != '\0')
      pos++;
    str1 = palloc(sizeof(char) * (pos + 1));
    strncpy(str1, *str, pos);
    str1[pos] = '\0';
    consumed = pos;
  }
  bool success = basetype_in(str1, basetype, false, result);
  pfree(str1);
  if (! success)
    return false;
  *str += consumed;
  return true;
}

/**
 * @brief Return true if the text of a set element, from @p start to @p end,
 * states an SRID
 * @details A value states its SRID before itself (a geometry) or inside
 * itself (a circular buffer, a pose), so the whole text of the element is
 * read. Only the text tells an element that wrote the SRID its type takes when
 * none is written (4326 for a geography) from one that wrote nothing, as for
 * the values of #spatial_parse_elem.
 */
static bool
elem_text_states_srid(const char *start, const char *end)
{
  for (const char *p = start; p + 5 <= end; p++)
  {
    if (pg_strncasecmp(p, "SRID=", 5) == 0)
      return true;
  }
  return false;
}

/**
 * @brief Parse a set value from the buffer
 * @errval NULL
 */
Set *
set_parse(const char **str, MeosType settype)
{
  MeosType basetype = settype_basetype(settype);
  MeosArray *array = meos_array_create(sizeof(Datum));
  /* Whether the text of each value states an SRID of its own */
  MeosArray *written = meos_array_create(sizeof(bool));
  const char *type_str = meostype_name(settype);
  Set *result = NULL;

  /* Parsing */
  p_whitespace(str);

  /* Determine whether there is an SRID. If there is one we decode it and
   * advance the bak pointer after the SRID to do not parse it again in the
   * second parsing */
  int set_srid = SRID_UNKNOWN;
  (void) srid_parse(str, &set_srid);

  if (! ensure_obrace(str, type_str))
    goto error;

  Datum d;
  const char *start = *str;
  if (! elem_parse(str, basetype, &d))
    goto error;
  meos_array_add_intl(array, &d);
  bool states = elem_text_states_srid(start, *str);
  meos_array_add_intl(written, &states);
  while (p_comma(str))
  {
    start = *str;
    if (! elem_parse(str, basetype, &d))
      goto error;
    meos_array_add_intl(array, &d);
    states = elem_text_states_srid(start, *str);
    meos_array_add_intl(written, &states);
  }
  if (! ensure_cbrace(str, type_str) || ! ensure_end_input(str, type_str))
    goto error;

  /* Create the array of values now with the actual size */
  p_obrace(str);
  Datum *values = palloc(sizeof(Datum) * array->count);
  for (int i = 0; i < (int) array->count; i++)
    values[i] = *(Datum *) meos_array_get(array, i);
  p_cbrace(str);
  if (set_srid != SRID_UNKNOWN)
  {
    for (int i = 0; i < (int) array->count; i++)
    {
      /* A value stating another SRID than the set is refused, as by
       * #spatial_parse_elem: a value states its SRID in its text, or carries
       * one that is neither unknown nor the SRID a type takes when none is
       * written (4326 for a geography or a cell). A value stating none takes
       * the SRID of the set, which a cell refuses unless it is its own. */
      int base_srid = spatial_srid(values[i], basetype);
      bool states_srid = *(bool *) meos_array_get(written, i) ||
        (base_srid != SRID_UNKNOWN && base_srid != SRID_DEFAULT);
      bool mismatch = states_srid && base_srid != set_srid;
      if (mismatch || (! states_srid &&
          ! spatial_set_srid(values[i], basetype, set_srid)))
      {
        if (! basetype_byvalue(basetype))
          pfree_array((void **) values, array->count);
        else
          pfree(values);
        meos_array_destroy(array);
        meos_array_destroy(written);
        if (mismatch)
        {
          meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
            "The SRID of the %s (%d) does not match the SRID of the %s (%d)",
            meostype_name(basetype), base_srid, type_str, set_srid);
          return NULL;
        }
        meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
          "The SRID %d cannot be stated for the %s", set_srid,
          meostype_name(basetype));
        return NULL;
      }
    }
  }
  result = set_make(values, array->count, basetype, ORDER);
  /* set_make copies each value into the set, so the parsed values are ours to
   * free. A by-reference base type (varlena or fixed-length like npoint) owns
   * a heap allocation per element; a by-value type stores the value inline in
   * the Datum and only the array needs freeing. */
  if (! basetype_byvalue(basetype))
    pfree_array((void **) values, array->count);
  else
    pfree(values);

error:
  meos_array_destroy(array);
  meos_array_destroy(written);
  return result;
}

/**
 * @brief Parse a bound value from the buffer
 * @errval false
 */
bool
bound_parse(const char **str, MeosType basetype, Datum *result)
{
  p_whitespace(str);
  int pos = 0;
  while ((*str)[pos] != ',' && (*str)[pos] != ']' &&
    (*str)[pos] != '}' && (*str)[pos] != ')' && (*str)[pos] != '\0')
    pos++;
  char *str1 = palloc(sizeof(char) * (pos + 1));
  strncpy(str1, *str, pos);
  str1[pos] = '\0';
  bool success = basetype_in(str1, basetype, false, result);
  pfree(str1);
  if (! success)
    return false;
  *str += pos;
  return true;
}

/**
 * @brief Parse a span value from the buffer
 * @errval false
 */
bool
span_parse(const char **str, MeosType spantype, bool end, Span *span)
{
  const char *type_str = meostype_name(spantype);
  bool lower_inc = false, upper_inc = false;
  if (p_obracket(str))
    lower_inc = true;
  else if (p_oparen(str))
    lower_inc = false;
  else
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing opening bracket/parenthesis", type_str);
    return false;
  }
  MeosType basetype = spantype_basetype(spantype);
  Datum lower, upper;
  if (! bound_parse(str, basetype, &lower))
    return false;
  p_comma(str);
  if (! bound_parse(str, basetype, &upper))
    return false;

  if (p_cbracket(str))
    upper_inc = true;
  else if (p_cparen(str))
    upper_inc = false;
  else
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing closing bracket/parenthesis", type_str);
    return false;
  }
  /* Ensure there is no more input */
  if (end && ! ensure_end_input(str, meostype_name(spantype)))
    return false;

  if (span)
  {
    /* The span is zero-filled so that a span #span_set refuses to fill, its
     * lower bound above its upper one or its bounds equal and not both
     * inclusive, keeps no span type */
    memset(span, 0, sizeof(Span));
    span_set(lower, upper, lower_inc, upper_inc, basetype, spantype, span);
    if (span->spantype != spantype)
      return false;
  }
  return true;
}

/**
 * @brief Parse a span set value from the buffer
 * @errval NULL
 */
SpanSet *
spanset_parse(const char **str, MeosType spansettype)
{
  const char *type_str = meostype_name(spansettype);
  if (! ensure_obrace(str, type_str))
    return NULL;
  MeosType spantype = spansettype_spantype(spansettype);

  /* Parsing */
  MeosArray *array = meos_array_create(meostype_length(spantype));
  Span s;
  bool found = span_parse(str, spantype, false, &s);
  if (! found)
    goto error;
  meos_array_add_intl(array, &s);
  while (p_comma(str))
  {
    found = span_parse(str, spantype, false, &s);
    if (! found)
      goto error;
    meos_array_add_intl(array, &s);
  }
  if (! ensure_cbrace(str, type_str) || ! ensure_end_input(str, type_str))
    goto error;

  SpanSet *result = spanset_make_exp((Span *) array->elems, array->count,
    array->count, true, true);
  meos_array_destroy(array);
  return result;

error:
  meos_array_destroy(array);
  return NULL;
}

/*****************************************************************************/
/* Temporal Types */

/**
 * @brief Parse the interpolation prefix of a temporal value from the buffer
 * @details The prefix `Interp=Step;` or `Interp=Linear;` states the
 * interpolation of a sequence (set). Without a prefix, the interpolation is
 * linear for a temporal type that supports it and step otherwise. A temporal
 * type whose values cannot be interpolated linearly refuses the linear prefix
 * as its constructors refuse a linear interpolation
 * @param[in,out] str Input string, advanced past what is read
 * @param[in] temptype Temporal type
 * @param[out] result Interpolation
 * @errval false
 */
bool
interp_parse(const char **str, MeosType temptype, interpType *result)
{
  *result = temptype_supports_linear(temptype) ? LINEAR : STEP;
  if (pg_strncasecmp(*str, "Interp=Step;", 12) == 0)
  {
    *str += 12;
    *result = STEP;
  }
  else if (pg_strncasecmp(*str, "Interp=Linear;", 14) == 0)
  {
    if (! ensure_valid_interp(temptype, LINEAR))
      return false;
    *str += 14;
    *result = LINEAR;
  }
  return true;
}

/**
 * @brief Parse a temporal instant value from the buffer
 * @param[in] str Input string
 * @param[in] temptype Temporal type
 * @param[in] end Set to true when reading a single instant to ensure there is
 * no more input after the instant
 * @errval NULL
 */
TInstant *
tinstant_parse(const char **str, MeosType temptype, bool end)
{
  p_whitespace(str);
  MeosType basetype = temptype_basetype(temptype);
  /* The next two instructions will throw an exception if they fail */
  Datum elem;
  if (! basetype_parse(str, basetype, '@', &elem))
    return NULL;
  p_delimchar(str, '@');
  TimestampTz t = timestamp_parse(str);
  if (t == DT_NOEND ||
    /* Ensure there is no more input */
    (end && ! ensure_end_input(str, meostype_name(temptype))))
  {
    DATUM_FREE(elem, basetype);
    return NULL;
  }
  TInstant *result = tinstant_make(elem, temptype, t);
  DATUM_FREE(elem, basetype);
  return result;
}

/**
 * @brief Parse a temporal discrete sequence from the buffer
 * @param[in] str Input string
 * @param[in] temptype Base type
 * @errval NULL
 */
TSequence *
tdiscseq_parse(const char **str, MeosType temptype)
{
  MeosArray *array = meos_array_create(meostype_length(temptype));
  const char *type_str = meostype_name(temptype);
  TSequence *result = NULL;

  /* Parsing */
  p_whitespace(str);
  /* We are sure to find an opening brace because that was the condition
   * to call this function in the dispatch function #temporal_parse */
  p_obrace(str);

  TInstant *inst = tinstant_parse(str, temptype, false);
  if (! inst)
    goto error;
  meos_array_add_intl(array, inst);
  while (p_comma(str))
  {
    inst = tinstant_parse(str, temptype, false);
    if (! inst)
      goto error;
    meos_array_add_intl(array, inst);
  }
  if (! ensure_cbrace(str, type_str) || ! ensure_end_input(str, type_str))
    goto error;
  p_cbrace(str);

  /* Create the array of instants now with the actual size */
  TInstant **instants = palloc(sizeof(TInstant *) * array->count);
  for (size_t i = 0; i < array->count; i++)
    instants[i] = (TInstant *) meos_array_get(array, i);
  result = tsequence_make(instants, array->count, true, true, DISCRETE,
    NORMALIZE_NO);
  pfree(instants);

error:
  meos_array_destroy_free(array);
  return result;
}

/**
 * @brief Parse a temporal sequence value from the buffer
 * @param[in] str Input string
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 * @param[in] end Set to true when reading a single sequence to ensure there is
 * no more input after the sequence
 * @errval NULL
 */
TSequence *
tcontseq_parse(const char **str, MeosType temptype, interpType interp,
  bool end)
{
  MeosArray *array = meos_array_create(meostype_length(temptype));
  TSequence *result = NULL;

  /* Parsing */
  p_whitespace(str);
  bool lower_inc = false, upper_inc = false;
  /* We are sure to find an opening bracket or parenthesis because that was the
   * condition to call this function in the dispatch function temporal_parse */
  if (p_obracket(str))
    lower_inc = true;
  else if (p_oparen(str))
    lower_inc = false;
  TInstant *inst = tinstant_parse(str, temptype, false);
  if (! inst)
    goto error;
  meos_array_add_intl(array, inst);
  while (p_comma(str))
  {
    inst = tinstant_parse(str, temptype, false);
    if (! inst)
      goto error;
    meos_array_add_intl(array, inst);
  }
  if (p_cbracket(str))
    upper_inc = true;
  else if (p_cparen(str))
    upper_inc = false;
  else
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse %s value: Missing closing bracket/parenthesis",
      meostype_name(temptype));
      goto error;
  }
  /* Ensure there is no more input */
  if (end && ! ensure_end_input(str, meostype_name(temptype)))
    goto error;
  p_cbracket(str);
  p_cparen(str);

  /* Create the array of instants now with the actual size */
  TInstant **instants = palloc(sizeof(TInstant *) * array->count);
  for (size_t i = 0; i < array->count; i++)
    instants[i] = (TInstant *) meos_array_get(array, i);
  result = tsequence_make(instants, array->count, lower_inc, upper_inc, interp,
    NORMALIZE);
  pfree(instants);

error:
  meos_array_destroy_free(array);
  return result;
}

/**
 * @brief Parse a temporal sequence set from the buffer
 * @param[in] str Input string
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 * @errval NULL
 */
TSequenceSet *
tsequenceset_parse(const char **str, MeosType temptype, interpType interp)
{
  MeosArray *array = meos_array_create(meostype_length(temptype));
  const char *type_str = meostype_name(temptype);
  TSequenceSet *result = NULL;

  /* Parsing */
  p_whitespace(str);
  /* We are sure to find an opening brace because that was the condition
   * to call this function in the dispatch function temporal_parse */
  p_obrace(str);
  TSequence *seq = tcontseq_parse(str, temptype, interp, false);
  if (! seq)
    goto error;
  meos_array_add_intl(array, seq);
  while (p_comma(str))
  {
    seq = tcontseq_parse(str, temptype, interp, false);
    if (! seq)
      goto error;
    meos_array_add_intl(array, seq);
  }
  if (! ensure_cbrace(str, type_str) || ! ensure_end_input(str, type_str))
    goto error;
  p_cbrace(str);

  /* Create the array of sequences now with the actual size */
  TSequence **sequences = palloc(sizeof(TSequence *) * array->count);
  for (size_t i = 0; i < array->count; i++)
    sequences[i] = (TSequence *) meos_array_get(array, i);
  result = tsequenceset_make(sequences, array->count, NORMALIZE);
  pfree(sequences);

error:
  meos_array_destroy_free(array);
  return result;
}

/**
 * @brief Parse a temporal value from the buffer (dispatch function)
 * @param[in,out] str Input string, advanced past what is read
 * @param[in] temptype Temporal type
 * @errval NULL
 */
Temporal *
temporal_parse(const char **str, MeosType temptype)
{
#if RGEO
  /* A temporal rigid geometry states its reference geometry ahead of the
   * temporal value, a form the general shape below does not read, so the
   * parser owning that form answers for it. Without this a caller holding the
   * type rather than the name cannot read a value that trgeometry_in reads. */
  if (temptype == T_TRGEOMETRY)
    return trgeometry_parse(str, temptype);
#endif /* RGEO */
  /* A spatiotemporal value may state its SRID ahead of the value, the form its
   * extended text is written in, which the general shape below does not read,
   * so the spatial parser answers for it, as #tgeometry_in reads it.
   * Without this a temporal cell or point cloud read by its type cannot read
   * back what asEWKT writes for it */
  if (tspatial_type(temptype))
    return tpoint_type(temptype) ?
      tpoint_parse(str, temptype) : tspatial_parse(str, temptype);
  p_whitespace(str);
  Temporal *result = NULL;  /* keep compiler quiet */
  interpType interp;
  if (! interp_parse(str, temptype, &interp))
    return NULL;

  /* Allow spaces after Interp */
  p_whitespace(str);

  if (**str != '{' && **str != '[' && **str != '(')
  {
    TInstant *inst = tinstant_parse(str, temptype, true);
    if (! inst)
      return NULL;
    result = (Temporal *) inst;
  }
  else if (**str == '[' || **str == '(')
  {
    TSequence *seq = tcontseq_parse(str, temptype, interp, true);
    if (! seq)
      return NULL;
    result = (Temporal *) seq;
  }
  else if (**str == '{')
  {
    const char *bak = *str;
    p_obrace(str);
    p_whitespace(str);
    if (**str == '[' || **str == '(')
    {
      *str = bak;
      result = (Temporal *) tsequenceset_parse(str, temptype, interp);
    }
    else
    {
      *str = bak;
      result = (Temporal *) tdiscseq_parse(str, temptype);
    }
  }
  return result;
}

/**
 * @brief Return a temporal value read from a text if it has the given subtype,
 * or raise an error
 * @details The functions that read an instant, a sequence or a sequence set,
 * such as #tgeompointinst_in, read the text of any temporal value, and test
 * the subtype of the value with this function
 * @param[in] temp Temporal value, freed if it has another subtype, or NULL if
 * the text could not be read @nullable
 * @param[in] subtype Subtype
 * @errval NULL
 */
Temporal *
temporal_in_subtype(Temporal *temp, tempSubtype subtype)
{
  /* The function that read the text raised the error */
  if (! temp)
    return NULL;
  if (temp->subtype == subtype)
    return temp;
  meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
    "The text of a temporal value of subtype %s was expected, not %s",
    tempsubtype_name(subtype), tempsubtype_name(temp->subtype));
  pfree(temp);
  return NULL;
}

/*****************************************************************************/
