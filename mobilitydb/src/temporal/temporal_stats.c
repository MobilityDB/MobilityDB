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
 * @brief Statistics of temporal values as SQL values, from which the
 * selectivity of their operators is estimated
 * @details The statistics are a `bytea` holding the bytes that
 * #temporal_stats_serialize writes, and an operator is given by its name.
 */

/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include <fmgr.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/stats_state.h"
#include "temporal/tbox.h"
#include "temporal/temporal.h"
#include "temporal/type_util.h"
/* MobilityDB */
#include "pg_temporal/skiplist.h"
#include "pg_temporal/span_stats.h"
#include "pg_temporal/temporal.h"

/*****************************************************************************/

PGDLLEXPORT Datum Temporal_stats_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_stats_transfn);
/**
 * @ingroup mobilitydb_temporal_agg
 * @brief Transition function of the aggregate building the statistics of
 * temporal values
 * @sqlfn temporalStatsTransition()
 * @sqlaggfn temporalStats()
 */
Datum
Temporal_stats_transfn(PG_FUNCTION_ARGS)
{
  MemoryContext context = get_aggregation_context(fcinfo);
  StatsState *state = PG_ARGISNULL(0) ? NULL :
    (StatsState *) PG_GETARG_POINTER(0);
  int nbins = STATS_DEFAULT_NBINS;
  if (PG_NARGS() > 2 && ! PG_ARGISNULL(2))
    nbins = PG_GETARG_INT32(2);
  /* A NULL is not counted */
  if (! PG_ARGISNULL(1))
  {
    Temporal *value = PG_GETARG_TEMPORAL_P(1);
    MemoryContext oldcontext = MemoryContextSwitchTo(context);
    state = temporal_stats_transfn(state, value, nbins);
    MemoryContextSwitchTo(oldcontext);
    PG_FREE_IF_COPY(value, 1);
  }
  if (! state)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(state);
}

PGDLLEXPORT Datum Temporal_stats_finalfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_stats_finalfn);
/**
 * @ingroup mobilitydb_temporal_agg
 * @brief Final function of the aggregate building the statistics of
 * temporal values
 * @sqlfn temporalStatsFinal()
 * @sqlaggfn temporalStats()
 */
Datum
Temporal_stats_finalfn(PG_FUNCTION_ARGS)
{
  StatsState *state = (StatsState *) PG_GETARG_POINTER(0);
  TemporalStats *stats = temporal_stats_finalfn(state);
  size_t size;
  uint8 *bytes = temporal_stats_serialize(stats, &size);
  temporal_stats_free(stats);
  bytea *result = bstring2bytea(bytes, size);
  pfree(bytes);
  PG_RETURN_BYTEA_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Temporal_stats_time(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_stats_time);
/**
 * @ingroup mobilitydb_temporal_accessor
 * @brief Return the statistics of the bounding periods of the statistics of
 * temporal values
 * @sqlfn temporalStatsTime()
 */
Datum
Temporal_stats_time(PG_FUNCTION_ARGS)
{
  TemporalStats *stats;
  PG_GETARG_STATS(stats, 0, temporal_stats_deserialize);
  SpanStats *part = temporal_stats_time(stats);
  temporal_stats_free(stats);
  size_t size;
  uint8 *bytes = span_stats_serialize(part, &size);
  span_stats_free(part);
  bytea *result = bstring2bytea(bytes, size);
  pfree(bytes);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Temporal_stats_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_stats_value);
/**
 * @ingroup mobilitydb_temporal_accessor
 * @brief Return the statistics of the value spans of the statistics of
 * temporal values
 * @sqlfn temporalStatsValue()
 */
Datum
Temporal_stats_value(PG_FUNCTION_ARGS)
{
  TemporalStats *stats;
  PG_GETARG_STATS(stats, 0, temporal_stats_deserialize);
  SpanStats *part = temporal_stats_value(stats);
  temporal_stats_free(stats);
  size_t size;
  uint8 *bytes = span_stats_serialize(part, &size);
  span_stats_free(part);
  bytea *result = bstring2bytea(bytes, size);
  pfree(bytes);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Temporal_stats_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_stats_sel);
/**
 * @ingroup mobilitydb_temporal_accessor
 * @brief Return the fraction of the temporal values that satisfy an operator
 * with a constant box, estimated from their statistics
 * @sqlfn temporalStatsSel()
 */
Datum
Temporal_stats_sel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 1);
  TBox *box = PG_GETARG_TBOX_P(2);
  TemporalStats *stats;
  PG_GETARG_STATS(stats, 0, temporal_stats_deserialize);
  double result = temporal_stats_sel(stats, oper, box);
  temporal_stats_free(stats);
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Temporal_stats_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_stats_joinsel);
/**
 * @ingroup mobilitydb_temporal_accessor
 * @brief Return the fraction of the pairs of temporal values of two columns
 * that satisfy an operator, estimated from the statistics of the columns
 * @sqlfn temporalStatsJoinsel()
 */
Datum
Temporal_stats_joinsel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 1);
  TemporalStats *stats1, *stats2;
  PG_GETARG_STATS(stats1, 0, temporal_stats_deserialize);
  PG_GETARG_STATS(stats2, 2, temporal_stats_deserialize);
  double result = temporal_stats_joinsel(stats1, oper, stats2);
  temporal_stats_free(stats1); temporal_stats_free(stats2);
  PG_RETURN_FLOAT8(result);
}

/*****************************************************************************/
