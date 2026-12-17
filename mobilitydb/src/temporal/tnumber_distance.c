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
 * @brief Distance functions for temporal numbers
 */

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/tbox.h"
#include "temporal/span.h"
#include "temporal/temporal.h"
#include "temporal/type_util.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/temporal.h"

/*****************************************************************************
 * Temporal distance
 *****************************************************************************/

/* GENERATED-DISTFNS-BEGIN tbox_tdistance — tools/codegen/inherited/generate.py from templates/distpairs.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/boxtypes.yaml and re-run. */
PGDLLEXPORT Datum Tdistance_number_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tdistance_number_tnumber);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the temporal distance between a number and a temporal number
 * @sqlfn tDistance()
 * @sqlop @p <->
 */
Datum
Tdistance_number_tnumber(PG_FUNCTION_ARGS)
{
  Datum value = PG_GETARG_DATUM(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  Temporal *result = tdistance_tnumber_number(temp, value);
  PG_FREE_IF_COPY(temp, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tdistance_tnumber_number(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tdistance_tnumber_number);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the temporal distance between a temporal number and a number
 * @sqlfn tDistance()
 * @sqlop @p <->
 */
Datum
Tdistance_tnumber_number(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Datum value = PG_GETARG_DATUM(1);
  Temporal *result = tdistance_tnumber_number(temp, value);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tdistance_tnumber_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tdistance_tnumber_tnumber);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the temporal distance between two temporal numbers
 * @sqlfn tDistance()
 * @sqlop @p <->
 */
Datum
Tdistance_tnumber_tnumber(PG_FUNCTION_ARGS)
{
  if (temporal_slices_share_no_time(PG_GETARG_DATUM(0),
      PG_GETARG_DATUM(1)))
    PG_RETURN_NULL();
  Temporal *temp1 = PG_GETARG_TEMPORAL_P(0);
  Temporal *temp2 = PG_GETARG_TEMPORAL_P(1);
  Temporal *result = tdistance_tnumber_tnumber(temp1, temp2);
  PG_FREE_IF_COPY(temp1, 0);
  PG_FREE_IF_COPY(temp2, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}
/* GENERATED-DISTFNS-END tbox_tdistance */

/*****************************************************************************
 * Nearest approach distance
 *****************************************************************************/

/* GENERATED-NADOPS-BEGIN tbox — tools/codegen/inherited/generate.py from templates/nadops.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/boxtypes.yaml and re-run. */
PGDLLEXPORT Datum NAD_number_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_number_tnumber);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a number and a temporal
 * number
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_number_tnumber(PG_FUNCTION_ARGS)
{
  Datum value = PG_GETARG_DATUM(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  MeosType basetype = temptype_basetype(temp->temptype);
  Datum result = nad_tnumber_number(temp, value);
  PG_FREE_IF_COPY(temp, 1);
  /* A number has no time, so the operands share the time of the temporal
   * value and always have a nearest approach */
  PG_RETURN_FLOAT8(distance_double(result, basetype));
}

PGDLLEXPORT Datum NAD_tnumber_number(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tnumber_number);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal number and a
 * number
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tnumber_number(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Datum value = PG_GETARG_DATUM(1);
  MeosType basetype = temptype_basetype(temp->temptype);
  Datum result = nad_tnumber_number(temp, value);
  PG_FREE_IF_COPY(temp, 0);
  /* A number has no time, so the operands share the time of the temporal
   * value and always have a nearest approach */
  PG_RETURN_FLOAT8(distance_double(result, basetype));
}

PGDLLEXPORT Datum NAD_tbox_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tbox_tbox);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between two temporal boxes
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tbox_tbox(PG_FUNCTION_ARGS)
{
  TBox *box1 = PG_GETARG_TBOX_P(0);
  TBox *box2 = PG_GETARG_TBOX_P(1);
  double result = nad_tbox_tbox(box1, box2);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

/**
 * @brief Return true when a temporal number and a temporal box share time, the
 * condition on which #nad_tnumber_tbox answers a distance rather than the
 * sentinel of the base type, a value a distance also reaches
 */
static bool
NAD_tnumber_tbox_share_time(const Temporal *temp, const TBox *box)
{
  if (! MEOS_FLAGS_GET_T(box->flags))
    return true;
  Temporal *at = temporal_restrict_tstzspan(temp, &box->period, REST_AT);
  if (! at)
    return false;
  pfree(at);
  return true;
}

PGDLLEXPORT Datum NAD_tbox_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tbox_tnumber);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal box and a
 * temporal number
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tbox_tnumber(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_valid_tnumber_tbox(temp, box) ||
      ! ensure_has_X(T_TBOX, box->flags))
  {
    PG_FREE_IF_COPY(temp, 1);
    PG_RETURN_NULL();
  }
  MeosType basetype = temptype_basetype(temp->temptype);
  Datum result = nad_tnumber_tbox(temp, box);
  /* The sentinel of the base type, a value a distance also reaches, states no
   * answer only where the operands share no time */
  bool none = datum_eq(result, distance_sentinel(basetype), basetype) &&
    ! NAD_tnumber_tbox_share_time(temp, box);
  PG_FREE_IF_COPY(temp, 1);
  if (none)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(distance_double(result, basetype));
}

PGDLLEXPORT Datum NAD_tnumber_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tnumber_tbox);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal number and a
 * temporal box
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tnumber_tbox(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_valid_tnumber_tbox(temp, box) ||
      ! ensure_has_X(T_TBOX, box->flags))
  {
    PG_FREE_IF_COPY(temp, 0);
    PG_RETURN_NULL();
  }
  MeosType basetype = temptype_basetype(temp->temptype);
  Datum result = nad_tnumber_tbox(temp, box);
  /* The sentinel of the base type, a value a distance also reaches, states no
   * answer only where the operands share no time */
  bool none = datum_eq(result, distance_sentinel(basetype), basetype) &&
    ! NAD_tnumber_tbox_share_time(temp, box);
  PG_FREE_IF_COPY(temp, 0);
  if (none)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(distance_double(result, basetype));
}

/**
 * @brief Return the SQL answer of a nearest approach distance of a number span,
 * the distance as a float: the box of a span has no period, so the operands
 * share their time and always have a nearest approach
 */
static Datum
NAD_numspan_result(Datum result, MeosType basetype)
{
  PG_RETURN_FLOAT8(distance_double(result, basetype));
}

PGDLLEXPORT Datum NAD_intspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_intspan_tbox);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between an integer span and a
 * temporal box
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_intspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_has_X(T_TBOX, box->flags) ||
      ! ensure_same_span_type(s, &box->span))
    PG_RETURN_NULL();
  Datum result = nad_numspan_tbox(s, box);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_tbox_intspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tbox_intspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal box and an
 * integer span
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tbox_intspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_has_X(T_TBOX, box->flags) ||
      ! ensure_same_span_type(s, &box->span))
    PG_RETURN_NULL();
  Datum result = nad_numspan_tbox(s, box);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_bigintspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_bigintspan_tbox);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a big integer span and a
 * temporal box
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_bigintspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_has_X(T_TBOX, box->flags) ||
      ! ensure_same_span_type(s, &box->span))
    PG_RETURN_NULL();
  Datum result = nad_numspan_tbox(s, box);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_tbox_bigintspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tbox_bigintspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal box and a big
 * integer span
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tbox_bigintspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_has_X(T_TBOX, box->flags) ||
      ! ensure_same_span_type(s, &box->span))
    PG_RETURN_NULL();
  Datum result = nad_numspan_tbox(s, box);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_floatspan_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_floatspan_tbox);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a float span and a
 * temporal box
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_floatspan_tbox(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  TBox *box = PG_GETARG_TBOX_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_has_X(T_TBOX, box->flags) ||
      ! ensure_same_span_type(s, &box->span))
    PG_RETURN_NULL();
  Datum result = nad_numspan_tbox(s, box);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_tbox_floatspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tbox_floatspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal box and a
 * float span
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tbox_floatspan(PG_FUNCTION_ARGS)
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  /* Ensure the validity of the arguments: the kernel states these as
   * assertions, and this wrapper is an external entry that reaches it with no
   * MEOS function in between */
  if (! ensure_has_X(T_TBOX, box->flags) ||
      ! ensure_same_span_type(s, &box->span))
    PG_RETURN_NULL();
  Datum result = nad_numspan_tbox(s, box);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_tint_intspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tint_intspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal integer and an
 * integer span
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tint_intspan(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  /* The SQL signatures pair each temporal number with the span of its number */
  assert(temptype_basetype(temp->temptype) == s->basetype);
  Datum result = nad_tnumber_numspan(temp, s);
  PG_FREE_IF_COPY(temp, 0);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_intspan_tint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_intspan_tint);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between an integer span and a
 * temporal integer
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_intspan_tint(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  /* The SQL signatures pair each temporal number with the span of its number */
  assert(temptype_basetype(temp->temptype) == s->basetype);
  Datum result = nad_tnumber_numspan(temp, s);
  PG_FREE_IF_COPY(temp, 1);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_tbigint_bigintspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tbigint_bigintspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal big integer
 * and a big integer span
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tbigint_bigintspan(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  /* The SQL signatures pair each temporal number with the span of its number */
  assert(temptype_basetype(temp->temptype) == s->basetype);
  Datum result = nad_tnumber_numspan(temp, s);
  PG_FREE_IF_COPY(temp, 0);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_bigintspan_tbigint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_bigintspan_tbigint);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a big integer span and a
 * temporal big integer
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_bigintspan_tbigint(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  /* The SQL signatures pair each temporal number with the span of its number */
  assert(temptype_basetype(temp->temptype) == s->basetype);
  Datum result = nad_tnumber_numspan(temp, s);
  PG_FREE_IF_COPY(temp, 1);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_tfloat_floatspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tfloat_floatspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a temporal float and a
 * float span
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tfloat_floatspan(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  /* The SQL signatures pair each temporal number with the span of its number */
  assert(temptype_basetype(temp->temptype) == s->basetype);
  Datum result = nad_tnumber_numspan(temp, s);
  PG_FREE_IF_COPY(temp, 0);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_floatspan_tfloat(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_floatspan_tfloat);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between a float span and a
 * temporal float
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_floatspan_tfloat(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  /* The SQL signatures pair each temporal number with the span of its number */
  assert(temptype_basetype(temp->temptype) == s->basetype);
  Datum result = nad_tnumber_numspan(temp, s);
  PG_FREE_IF_COPY(temp, 1);
  return NAD_numspan_result(result, s->basetype);
}

PGDLLEXPORT Datum NAD_tnumber_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(NAD_tnumber_tnumber);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the nearest approach distance between two temporal numbers
 * @sqlfn nearestApproachDistance()
 * @sqlop @p |=|
 */
Datum
NAD_tnumber_tnumber(PG_FUNCTION_ARGS)
{
  if (temporal_slices_share_no_time(PG_GETARG_DATUM(0),
      PG_GETARG_DATUM(1)))
    PG_RETURN_NULL();
  Temporal *temp1 = PG_GETARG_TEMPORAL_P(0);
  Temporal *temp2 = PG_GETARG_TEMPORAL_P(1);
  MeosType basetype = temptype_basetype(temp1->temptype);
  Datum result = nad_tnumber_tnumber(temp1, temp2);
  /* The sentinel of the base type, a value a distance also reaches, states no
   * answer only where the operands share no time, where their temporal
   * distance is NULL */
  bool none = false;
  if (datum_eq(result, distance_sentinel(basetype), basetype))
  {
    Temporal *dist = tdistance_tnumber_tnumber(temp1, temp2);
    none = (dist == NULL);
    if (dist)
      pfree(dist);
  }
  PG_FREE_IF_COPY(temp1, 0);
  PG_FREE_IF_COPY(temp2, 1);
  if (none)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(distance_double(result, basetype));
}
/* GENERATED-NADOPS-END tbox */

/*****************************************************************************/
