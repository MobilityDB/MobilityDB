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
 * @brief Statistics of spatial and spatiotemporal values as SQL values, from
 * which the selectivity of their operators is estimated
 * @details The statistics are a `bytea` holding the bytes that
 * #tspatial_stats_serialize and #geo_stats_serialize write, and an operator is
 * given by its name.
 */

/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include <fmgr.h>
#include <funcapi.h>
#include <access/htup_details.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include "temporal/stats_state.h"
#include "temporal/temporal.h"
#include "temporal/type_util.h"
#include "geo/stbox.h"
/* MobilityDB */
#include "pg_geo/postgis.h"
#include "pg_temporal/skiplist.h"
#include "pg_temporal/span_stats.h"
#include "pg_temporal/temporal.h"

/*****************************************************************************
 * Aggregate functions
 *****************************************************************************/

PGDLLEXPORT Datum Tspatial_stats_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_stats_transfn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Transition function of the aggregate building the statistics of
 * spatiotemporal values
 * @sqlfn tspatialStatsTransition()
 * @sqlaggfn tspatialStats()
 */
Datum
Tspatial_stats_transfn(PG_FUNCTION_ARGS)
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
    Temporal *temp = PG_GETARG_TEMPORAL_P(1);
    MemoryContext oldcontext = MemoryContextSwitchTo(context);
    state = tspatial_stats_transfn(state, temp, nbins);
    MemoryContextSwitchTo(oldcontext);
    PG_FREE_IF_COPY(temp, 1);
  }
  if (! state)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(state);
}

PGDLLEXPORT Datum Tspatial_stats_finalfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_stats_finalfn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Final function of the aggregate building the statistics of
 * spatiotemporal values
 * @sqlfn tspatialStatsFinal()
 * @sqlaggfn tspatialStats()
 */
Datum
Tspatial_stats_finalfn(PG_FUNCTION_ARGS)
{
  StatsState *state = (StatsState *) PG_GETARG_POINTER(0);
  NDStats *stats = tspatial_stats_finalfn(state);
  size_t size;
  uint8 *bytes = tspatial_stats_serialize(stats, &size);
  tspatial_stats_free(stats);
  bytea *result = bstring2bytea(bytes, size);
  pfree(bytes);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Geo_stats_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_stats_transfn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Transition function of the aggregate building the statistics of
 * geometries or geographies
 * @sqlfn geoStatsTransition()
 * @sqlaggfn geoStats()
 */
Datum
Geo_stats_transfn(PG_FUNCTION_ARGS)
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
    GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(1);
    MemoryContext oldcontext = MemoryContextSwitchTo(context);
    state = geo_stats_transfn(state, gs, nbins);
    MemoryContextSwitchTo(oldcontext);
    PG_FREE_IF_COPY(gs, 1);
  }
  if (! state)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(state);
}

PGDLLEXPORT Datum Geo_stats_finalfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_stats_finalfn);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Final function of the aggregate building the statistics of
 * geometries or geographies
 * @sqlfn geoStatsFinal()
 * @sqlaggfn geoStats()
 */
Datum
Geo_stats_finalfn(PG_FUNCTION_ARGS)
{
  StatsState *state = (StatsState *) PG_GETARG_POINTER(0);
  NDStats *stats = geo_stats_finalfn(state);
  size_t size;
  uint8 *bytes = geo_stats_serialize(stats, &size);
  geo_stats_free(stats);
  bytea *result = bstring2bytea(bytes, size);
  pfree(bytes);
  PG_RETURN_BYTEA_P(result);
}

/*****************************************************************************
 * Accessor and selectivity functions
 *****************************************************************************/

/**
 * @brief Cells of a histogram that the function returning them keeps between
 * its calls
 */
typedef struct
{
  STBox *boxes;     /**< Boxes of the cells */
  double *values;   /**< Values of the cells */
} HistogramCells;

/**
 * @brief Return the cells of the histogram of the statistics of spatial or
 * spatiotemporal values, each one as its box and its value
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] temporal True for the statistics of spatiotemporal values
 */
static Datum
Nd_stats_histogram(FunctionCallInfo fcinfo, bool temporal)
{
  FuncCallContext *funcctx;
  if (SRF_IS_FIRSTCALL())
  {
    funcctx = SRF_FIRSTCALL_INIT();
    MemoryContext oldcontext =
      MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);
    NDStats *stats;
    if (temporal)
      PG_GETARG_STATS(stats, 0, tspatial_stats_deserialize);
    else
      PG_GETARG_STATS(stats, 0, geo_stats_deserialize);
    HistogramCells *cells = palloc0(sizeof(HistogramCells));
    int count;
    cells->boxes = temporal ?
      tspatial_stats_histogram(stats, &cells->values, &count) :
      geo_stats_histogram(stats, &cells->values, &count);
    tspatial_stats_free(stats);
    funcctx->max_calls = count;
    funcctx->user_fctx = cells;
    get_call_result_type(fcinfo, 0, &funcctx->tuple_desc);
    BlessTupleDesc(funcctx->tuple_desc);
    MemoryContextSwitchTo(oldcontext);
  }

  funcctx = SRF_PERCALL_SETUP();
  if (funcctx->call_cntr >= funcctx->max_calls)
    SRF_RETURN_DONE(funcctx);

  HistogramCells *cells = funcctx->user_fctx;
  bool isnull[2] = {false, false}; /* needed to say no value is null */
  Datum values[2]; /* used to construct the composite return value */
  values[0] = STboxPGetDatum(&cells->boxes[funcctx->call_cntr]);
  values[1] = Float8GetDatum(cells->values[funcctx->call_cntr]);
  HeapTuple tuple = heap_form_tuple(funcctx->tuple_desc, values, isnull);
  SRF_RETURN_NEXT(funcctx, HeapTupleGetDatum(tuple));
}

PGDLLEXPORT Datum Tspatial_stats_histogram(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_stats_histogram);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the cells of the histogram of the statistics of spatiotemporal
 * values, each one as its box and its value
 * @sqlfn tspatialStatsHistogram()
 */
Datum
Tspatial_stats_histogram(PG_FUNCTION_ARGS)
{
  return Nd_stats_histogram(fcinfo, true);
}

PGDLLEXPORT Datum Geo_stats_histogram(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_stats_histogram);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the cells of the histogram of the statistics of geometries or
 * geographies, each one as its box and its value
 * @sqlfn geoStatsHistogram()
 */
Datum
Geo_stats_histogram(PG_FUNCTION_ARGS)
{
  return Nd_stats_histogram(fcinfo, false);
}

PGDLLEXPORT Datum Tspatial_stats_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_stats_sel);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the fraction of the spatiotemporal values that satisfy an
 * operator with a constant box, estimated from the statistics of their space
 * and of their time
 * @sqlfn tspatialStatsSel()
 */
Datum
Tspatial_stats_sel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 2);
  STBox *box = PG_GETARG_STBOX_P(3);
  NDStats *space;
  TemporalStats *time;
  PG_GETARG_STATS(space, 0, tspatial_stats_deserialize);
  PG_GETARG_STATS(time, 1, temporal_stats_deserialize);
  double result = tspatial_stats_sel(space, time, oper, box);
  tspatial_stats_free(space); temporal_stats_free(time);
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Tspatial_stats_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_stats_joinsel);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the fraction of the pairs of spatiotemporal values of two
 * columns that satisfy an operator, estimated from the statistics of the
 * columns
 * @sqlfn tspatialStatsJoinsel()
 */
Datum
Tspatial_stats_joinsel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 2);
  NDStats *space1, *space2;
  TemporalStats *time1, *time2;
  PG_GETARG_STATS(space1, 0, tspatial_stats_deserialize);
  PG_GETARG_STATS(time1, 1, temporal_stats_deserialize);
  PG_GETARG_STATS(space2, 3, tspatial_stats_deserialize);
  PG_GETARG_STATS(time2, 4, temporal_stats_deserialize);
  double result = tspatial_stats_joinsel(space1, time1, oper, space2, time2);
  tspatial_stats_free(space1); temporal_stats_free(time1);
  tspatial_stats_free(space2); temporal_stats_free(time2);
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Geo_stats_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_stats_sel);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the fraction of the geometries or geographies that satisfy an
 * operator with a constant box, estimated from their statistics
 * @sqlfn geoStatsSel()
 */
Datum
Geo_stats_sel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 1);
  STBox *box = PG_GETARG_STBOX_P(2);
  NDStats *stats;
  PG_GETARG_STATS(stats, 0, geo_stats_deserialize);
  double result = geo_stats_sel(stats, oper, box);
  geo_stats_free(stats);
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Geo_stats_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_stats_joinsel);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the fraction of the pairs of geometries or geographies of two
 * columns that satisfy an operator, estimated from the statistics of the
 * columns
 * @sqlfn geoStatsJoinsel()
 */
Datum
Geo_stats_joinsel(PG_FUNCTION_ARGS)
{
  MeosOper oper = input_meosoper(fcinfo, 1);
  NDStats *stats1, *stats2;
  PG_GETARG_STATS(stats1, 0, geo_stats_deserialize);
  PG_GETARG_STATS(stats2, 2, geo_stats_deserialize);
  double result = geo_stats_joinsel(stats1, oper, stats2);
  geo_stats_free(stats1); geo_stats_free(stats2);
  PG_RETURN_FLOAT8(result);
}

/*****************************************************************************/
