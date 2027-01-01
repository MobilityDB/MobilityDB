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
 * @brief Statistics of spans as SQL values, from which the selectivity of
 * their operators is estimated
 * @details The statistics are a `bytea` holding the bytes that
 * #span_stats_serialize writes, and an operator is given by its name.
 */

#include "pg_temporal/skiplist.h"
#include "pg_temporal/span_stats.h"

/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include <fmgr.h>
#include <catalog/pg_type_d.h>
#include <utils/array.h>
#include <utils/lsyscache.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/meos_catalog.h"
#include "temporal/span.h"
#include "temporal/span_stats.h"
#include "temporal/temporal_stats.h"
#include "temporal/type_util.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/type_util.h"

/*****************************************************************************
 * Arguments of the statistics functions of every type
 *****************************************************************************/

/**
 * @brief Return the operator whose name is an argument of a function
 */
MeosOper
input_meosoper(FunctionCallInfo fcinfo, int argno)
{
  char *name = text_to_cstring(PG_GETARG_TEXT_PP(argno));
  MeosOper result = meosoper_from_string(name);
  if (result == UNKNOWN_OP)
    ereport(ERROR, (errcode(ERRCODE_INVALID_PARAMETER_VALUE),
      errmsg("Unknown operator: %s", name)));
  pfree(name);
  return result;
}

/**
 * @brief Return the number of bins that is an optional argument of a function
 */
int
stats_nbins(FunctionCallInfo fcinfo, int argno)
{
  return (PG_NARGS() > argno && ! PG_ARGISNULL(argno)) ?
    PG_GETARG_INT32(argno) : STATS_DEFAULT_NBINS;
}

/*****************************************************************************
 * State of the aggregates of the statistics of every type
 *****************************************************************************/

PGDLLEXPORT Datum Stats_combinefn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stats_combinefn);
/**
 * @ingroup mobilitydb_setspan_agg
 * @brief Combine function of the aggregates building statistics
 * @sqlfn statsCombine()
 * @sqlaggfn spanStats(), temporalStats(), tspatialStats(), geoStats()
 */
Datum
Stats_combinefn(PG_FUNCTION_ARGS)
{
  MemoryContext context = get_aggregation_context(fcinfo);
  StatsState *state1 = PG_ARGISNULL(0) ? NULL :
    (StatsState *) PG_GETARG_POINTER(0);
  StatsState *state2 = PG_ARGISNULL(1) ? NULL :
    (StatsState *) PG_GETARG_POINTER(1);
  MemoryContext oldcontext = MemoryContextSwitchTo(context);
  StatsState *result = stats_combinefn(state1, state2);
  MemoryContextSwitchTo(oldcontext);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

PGDLLEXPORT Datum Statsstate_serialize(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Statsstate_serialize);
/**
 * @ingroup mobilitydb_setspan_agg
 * @brief Serialize the state of an aggregate building statistics
 * @sqlfn statsSerialize()
 * @sqlaggfn spanStats(), temporalStats(), tspatialStats(), geoStats()
 */
Datum
Statsstate_serialize(PG_FUNCTION_ARGS)
{
  StatsState *state = (StatsState *) PG_GETARG_POINTER(0);
  size_t size;
  uint8 *bytes = statsstate_serialize(state, &size);
  bytea *result = bstring2bytea(bytes, size);
  pfree(bytes);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Statsstate_deserialize(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Statsstate_deserialize);
/**
 * @ingroup mobilitydb_setspan_agg
 * @brief Deserialize the state of an aggregate building statistics
 * @sqlfn statsDeserialize()
 * @sqlaggfn spanStats(), temporalStats(), tspatialStats(), geoStats()
 */
Datum
Statsstate_deserialize(PG_FUNCTION_ARGS)
{
  MemoryContext context = get_aggregation_context(fcinfo);
  bytea *bytes = PG_GETARG_BYTEA_PP(0);
  MemoryContext oldcontext = MemoryContextSwitchTo(context);
  StatsState *result = statsstate_deserialize(
    (const uint8 *) VARDATA_ANY(bytes), VARSIZE_ANY_EXHDR(bytes));
  MemoryContextSwitchTo(oldcontext);
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * Statistics of spans
 *****************************************************************************/

PGDLLEXPORT Datum Span_stats_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_stats_transfn);
/**
 * @ingroup mobilitydb_setspan_agg
 * @brief Transition function of the aggregate building the statistics of spans
 * @sqlfn spanStatsTransition()
 * @sqlaggfn spanStats()
 */
Datum
Span_stats_transfn(PG_FUNCTION_ARGS)
{
  MemoryContext context = get_aggregation_context(fcinfo);
  StatsState *state = PG_ARGISNULL(0) ? NULL :
    (StatsState *) PG_GETARG_POINTER(0);
  /* A NULL is not counted */
  if (! PG_ARGISNULL(1))
  {
    MemoryContext oldcontext = MemoryContextSwitchTo(context);
    state = span_stats_transfn(state, PG_GETARG_SPAN_P(1),
      stats_nbins(fcinfo, 2));
    MemoryContextSwitchTo(oldcontext);
  }
  if (! state)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(state);
}

PGDLLEXPORT Datum Span_stats_finalfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_stats_finalfn);
/**
 * @ingroup mobilitydb_setspan_agg
 * @brief Final function of the aggregate building the statistics of spans
 * @sqlfn spanStatsFinal()
 * @sqlaggfn spanStats()
 */
Datum
Span_stats_finalfn(PG_FUNCTION_ARGS)
{
  StatsState *state = (StatsState *) PG_GETARG_POINTER(0);
  SpanStats *stats = span_stats_finalfn(state);
  size_t size;
  uint8 *bytes = span_stats_serialize(stats, &size);
  span_stats_free(stats);
  bytea *result = bstring2bytea(bytes, size);
  pfree(bytes);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Span_stats_bounds(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_stats_bounds);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the histogram of the bounds of the statistics of spans
 * @sqlfn intspanStatsBounds(), floatspanStatsBounds(), ...
 */
Datum
Span_stats_bounds(PG_FUNCTION_ARGS)
{
  SpanStats *stats;
  PG_GETARG_STATS(stats, 0, span_stats_deserialize);
  /* The type of the bounds is that of the elements of the result */
  MeosType spantype = oid_meostype(
    get_element_type(get_fn_expr_rettype(fcinfo->flinfo)));
  if (! ensure_same_stats_type(stats->spantype, spantype))
    PG_RETURN_NULL();
  int count;
  Span *bounds = span_stats_bounds(stats, &count);
  span_stats_free(stats);
  /* The statistics of a single span have no histogram */
  if (! count)
    PG_RETURN_NULL();
  ArrayType *result = spanarr_to_array(bounds, count);
  pfree(bounds);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Span_stats_lengths(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_stats_lengths);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the histogram of the lengths of the statistics of spans
 * @sqlfn spanStatsLengths()
 */
Datum
Span_stats_lengths(PG_FUNCTION_ARGS)
{
  SpanStats *stats;
  PG_GETARG_STATS(stats, 0, span_stats_deserialize);
  int count;
  double *lengths = span_stats_lengths(stats, &count);
  span_stats_free(stats);
  /* The statistics of a single span have no histogram */
  if (! count)
    PG_RETURN_NULL();
  Datum *values = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; i++)
    values[i] = Float8GetDatum(lengths[i]);
  ArrayType *result = construct_array(values, count, FLOAT8OID, sizeof(float8),
    FLOAT8PASSBYVAL, 'd');
  pfree(values); pfree(lengths);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Span_stats_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_stats_sel);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the fraction of the spans that satisfy an operator with a
 * constant, estimated from their statistics
 * @sqlfn spanStatsSel()
 */
Datum
Span_stats_sel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 1);
  Span *s = PG_GETARG_SPAN_P(2);
  SpanStats *stats;
  PG_GETARG_STATS(stats, 0, span_stats_deserialize);
  double result = span_stats_sel(stats, oper, s);
  span_stats_free(stats);
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Span_stats_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_stats_joinsel);
/**
 * @ingroup mobilitydb_setspan_accessor
 * @brief Return the fraction of the pairs of spans of two columns that satisfy
 * an operator, estimated from the statistics of the columns
 * @sqlfn spanStatsJoinsel()
 */
Datum
Span_stats_joinsel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 1);
  SpanStats *stats1, *stats2;
  PG_GETARG_STATS(stats1, 0, span_stats_deserialize);
  PG_GETARG_STATS(stats2, 2, span_stats_deserialize);
  double result = span_stats_joinsel(stats1, oper, stats2);
  span_stats_free(stats1); span_stats_free(stats2);
  PG_RETURN_FLOAT8(result);
}

/*****************************************************************************/
