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
 * @brief Functions for parsing temporal rigid geometries
 */

#include "rgeo/trgeo_parser.h"

/* MEOS */
#include <meos.h>
#include <meos_rgeo.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#include "rgeo/trgeo_all.h"

/*****************************************************************************/

/**
 * @brief Parse a temporal rigid geometry instant from the input buffer
 * @param[in] str Input string
 * @param[in] temptype Temporal type
 * @param[in] end Set to true when reading a single instant to ensure there is
 * no more input after the sequence
 * @param[in,out] temp_srid SRID of the temporal rigid geometry
 * @param[in,out] geom Reference geometry, which takes the SRID of the
 * first pose stating one when it states none
 */
TInstant *
trgeoinst_parse(const char **str, MeosType temptype, bool end,
  int *temp_srid, GSERIALIZED *geom)
{
  Datum base;
  if (! spatial_parse_elem(str, temptype, '@', temp_srid, &base))
    return NULL;
  Pose *pose = DatumGetPoseP(base);
  /* An SRID stated before the pose is the SRID of the value, so the
   * reference geometry takes it when it states none */
  if (geom && gserialized_get_srid(geom) == SRID_UNKNOWN &&
      *temp_srid != SRID_UNKNOWN)
    gserialized_set_srid(geom, *temp_srid);

  p_delimchar(str, '@');

  TimestampTz t = timestamp_parse(str);
  if (t == DT_NOEND ||
    /* Ensure there is no more input */
    (end && ! ensure_end_input(str, meostype_name(temptype))))
  {
    pfree(pose);
    return NULL;
  }

  TInstant *result = trgeometryinst_make(geom, pose, t);
  pfree(pose);
  return result;
}

/**
 * @brief Parse a temporal discrete sequence spatial value from the buffer
 * @param[in] str Input string
 * @param[in] temptype Temporal type
 * @param[in,out] temp_srid SRID of the temporal rigid geometry
 * @param[in,out] geom Reference geometry, which takes the SRID of the
 * first pose stating one when it states none
 */
TSequence *
trgeoseq_disc_parse(const char **str, MeosType temptype, int *temp_srid,
  GSERIALIZED *geom)
{
  MeosArray *array = meos_array_create(meostype_length(temptype));
  const char *type_str = meostype_name(temptype);
  TSequence *result = NULL;

  /* Parsing */
  p_whitespace(str);
  /* We are sure to find an opening brace because that was the condition
   * to call this function in the dispatch function #tspatial_parse */
  p_obrace(str);

  TInstant *inst = trgeoinst_parse(str, temptype, false, temp_srid, geom);
  if (! inst)
    goto error;
  meos_array_add_intl(array, inst);
  while (p_comma(str))
  {
    inst = trgeoinst_parse(str, temptype, false, temp_srid, geom);
    if (! inst)
      goto error;
    meos_array_add_intl(array, inst);
  }
  if (! ensure_cbrace(str, type_str) || ! ensure_end_input(str, type_str))
    goto error;

  /* Create the array of instants now with the actual size */
  TInstant **instants = palloc(sizeof(TInstant *) * array->count);
  for (int i = 0; i < (int) array->count; i++)
    instants[i] = (TInstant *) meos_array_get(array, i);
  result = trgeometryseq_make(geom, instants, array->count, true, true,
    DISCRETE, NORMALIZE_NO);
  pfree(instants);

error:
  meos_array_destroy_free(array);
  return result;
}

/**
 * @brief Parse a temporal sequence spatial value from the input buffer
 * @param[in] str Input string
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 * @param[in] end Set to true when reading a single instant to ensure there is
 * no moreinput after the sequence
 * @param[in,out] temp_srid SRID of the temporal rigid geometry
 * @param[in,out] geom Reference geometry, which takes the SRID of the
 * first pose stating one when it states none
 * @return New sequence
 * @errval NULL
 */
TSequence *
trgeoseq_cont_parse(const char **str, MeosType temptype, interpType interp,
  bool end, int *temp_srid, GSERIALIZED *geom)
{
  MeosArray *array = meos_array_create(meostype_length(temptype));
  const char *type_str = meostype_name(temptype);
  TSequence *result = NULL;

  /* Parsing */
  p_whitespace(str);
  bool lower_inc = false, upper_inc = false;
  /* We are sure to find an opening bracket or parenthesis because that was the
   * condition to call this function in the dispatch function tspatial_parse */
  if (p_obracket(str))
    lower_inc = true;
  else if (p_oparen(str))
    lower_inc = false;

  TInstant *inst = trgeoinst_parse(str, temptype, false, temp_srid, geom);
  if (! inst)
    goto error;
  meos_array_add_intl(array, inst);
  while (p_comma(str))
  {
    inst = trgeoinst_parse(str, temptype, false, temp_srid, geom);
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
      type_str);
    goto error;
  }
  /* Ensure there is no more input */
  if (end && ! ensure_end_input(str, type_str))
    goto error;

  /* Create the array of instants now with the actual size */
  TInstant **instants = palloc(sizeof(TInstant *) * array->count);
  for (int i = 0; i < (int) array->count; i++)
    instants[i] = (TInstant *) meos_array_get(array, i);
  p_cbracket(str);
  p_cparen(str);
  result = trgeometryseq_make(geom, instants, array->count, lower_inc,
    upper_inc, interp, NORMALIZE);
  pfree(instants);

error:
  meos_array_destroy_free(array);
  return result;
}

/**
 * @brief Parse a temporal sequence set spatial value from the input buffer
 * @param[in] str Input string
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 * @param[in,out] temp_srid SRID of the temporal rigid geometry
 * @param[in,out] geom Reference geometry, which takes the SRID of the
 * first pose stating one when it states none
 */
TSequenceSet *
trgeoseqset_parse(const char **str, MeosType temptype, interpType interp,
  int *temp_srid, GSERIALIZED *geom)
{
  MeosArray *array = meos_array_create(meostype_length(temptype));
  const char *type_str = meostype_name(temptype);
  TSequenceSet *result = NULL;

  /* Parsing */
  p_whitespace(str);
  /* We are sure to find an opening brace because that was the condition
   * to call this function in the dispatch function tspatial_parse */
  p_obrace(str);
  TSequence *seq = trgeoseq_cont_parse(str, temptype, interp, false, temp_srid,
    geom);
  if (! seq)
    goto error;
  meos_array_add_intl(array, seq);
  while (p_comma(str))
  {
    seq = trgeoseq_cont_parse(str, temptype, interp, false, temp_srid, geom);
    if (! seq)
      goto error;
    meos_array_add_intl(array, seq);
  }
  if (! ensure_cbrace(str, type_str) || ! ensure_end_input(str, type_str))
    goto error;

  /* Create the array of sequences now with the actual size */
  TSequence **sequences = palloc(sizeof(TSequence *) * array->count);
  for (int i = 0; i < (int) array->count; i++)
    sequences[i] = (TSequence *) meos_array_get(array, i);
  p_cbrace(str);
  result = trgeometryseqset_make(geom, sequences, array->count, NORMALIZE);
  pfree(sequences);

error:
  meos_array_destroy_free(array);
  return result;
}

/*****************************************************************************/

/**
 * @brief Parse the reference geometry of a temporal rigid geometry
 * @param[in,out] str Input string, advanced past what is read
 * @param[in,out] temp_srid SRID of the temporal rigid geometry
 */
GSERIALIZED *
trgeometry_parse_geom(const char **str, int32_t temp_srid)
{
  p_whitespace(str);
  int pos = 0;
  while ((*str)[pos] != ';' && (*str)[pos] != '\0')
    pos++;
  if ((*str)[pos] == '\0')
  {
    meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
      "Could not parse element value");
    return NULL;
  }
  char *str1 = palloc(sizeof(char) * (pos + 1));
  strncpy(str1, *str, pos);
  str1[pos] = '\0';
  Datum geom;
  bool success = basetype_in(str1, T_GEOMETRY, false, &geom);
  pfree(str1);
  if (! success)
    return NULL;
  /* The delimeter is consumed */
  *str += pos + 1;

  GSERIALIZED *result = DatumGetGserializedP(geom);
  if (! ensure_not_empty(result) || ! ensure_has_not_M_geo(result))
  {
    pfree(result);
    return NULL;
  }
  /* Reconcile the SRID of the geometry and the temporal rigid geometry: copy
   * the known SRID onto the one that is unknown, and error if both are known and
   * differ */
  int32_t geom_srid = gserialized_get_srid(result);
  int32_t srid;
  if (! ensure_srid_reconcile(geom_srid, temp_srid, &srid))
  {
    pfree(result);
    return NULL;
  }
  if (geom_srid == SRID_UNKNOWN && srid != SRID_UNKNOWN)
    gserialized_set_srid(result, srid);
  return result;
}

/**
 * @brief Parse a temporal rigid geometry from the buffer
 * @param[in,out] str Input string, advanced past what is read
 * @param[in] temptype Temporal type
 */
Temporal *
trgeometry_parse(const char **str, MeosType temptype)
{
  p_whitespace(str);

  /* Get the SRID if it is given */
  int temp_srid = SRID_UNKNOWN;
  srid_parse(str, &temp_srid);

  interpType interp;
  if (! interp_parse(str, temptype, &interp))
    return NULL;

  /* Parse the reference geometry */
  GSERIALIZED *geom = NULL;
  if (temptype == T_TRGEOMETRY)
  {
    geom = trgeometry_parse_geom(str, temp_srid);
    if (! geom)
      return NULL;
  }

  p_whitespace(str);

  Temporal *result = NULL; /* keep compiler quiet */
  /* Determine the subtype of the temporal rigid geometry and call the
   * function corresponding to the subtype passing the SRID */
  if (**str != '{' && **str != '[' && **str != '(')
    result = (Temporal *) trgeoinst_parse(str, temptype, true, &temp_srid,
      geom);
  else if (**str == '[' || **str == '(')
    result = (Temporal *) trgeoseq_cont_parse(str, temptype, interp, true,
      &temp_srid, geom);
  else if (**str == '{')
  {
    const char *bak = *str;
    p_obrace(str);
    p_whitespace(str);
    if (**str == '[' || **str == '(')
    {
      *str = bak;
      result = (Temporal *) trgeoseqset_parse(str, temptype, interp,
        &temp_srid, geom);
    }
    else
    {
      *str = bak;
      result = (Temporal *) trgeoseq_disc_parse(str, temptype, &temp_srid,
        geom);
    }
  }
  /* The reference geometry is copied into the result */
  if (geom)
    pfree(geom);
  return result;
}

/*****************************************************************************/
