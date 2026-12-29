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
 * @brief Analytics for time and temporal values
 */

#include "temporal/temporal_analytics.h"

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <funcapi.h>
#include <access/htup_details.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <pgtypes.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/temporal.h"
/* MobilityDB */
#include "pg_temporal/skiplist.h" /* For set_aggregation_context */
#include "pg_temporal/temporal.h" /* For input_interp_string */

/*****************************************************************************
 * Time precision functions for time types
 *****************************************************************************/

PGDLLEXPORT Datum Timestamptz_tprecision(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Timestamptz_tprecision);
/**
 * @ingroup mobilitydb_temporal_analytics_reduction
 * @brief Return the initial timestamptz of the bin in which a timestamptz
 * falls
 * @sqlfn tprecision()
 */
Datum
Timestamptz_tprecision(PG_FUNCTION_ARGS)
{
  TimestampTz t = PG_GETARG_TIMESTAMPTZ(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  TimestampTz origin = PG_GETARG_TIMESTAMPTZ(2);
  text *utc = cstring_to_text("UTC");
  TimestampTz result = timestamptz_tprecision(t, duration, origin, utc);
  pfree(utc);
  PG_RETURN_TIMESTAMPTZ(result);
}

PGDLLEXPORT Datum Tstzset_tprecision(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tstzset_tprecision);
/**
 * @ingroup mobilitydb_temporal_analytics_reduction
 * @brief Return a tstzset with the precision set to time bins
 * @sqlfn tprecision()
 */
Datum
Tstzset_tprecision(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  TimestampTz origin = PG_GETARG_TIMESTAMPTZ(2);
  text *utc = cstring_to_text("UTC");
  Set *result = tstzset_tprecision(s, duration, origin, utc);
  pfree(utc);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Tstzspan_tprecision(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tstzspan_tprecision);
/**
 * @ingroup mobilitydb_temporal_analytics_reduction
 * @brief Return a tstzspan with the precision set to time bins
 * @sqlfn tprecision()
 */
Datum
Tstzspan_tprecision(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  TimestampTz origin = PG_GETARG_TIMESTAMPTZ(2);
  text *utc = cstring_to_text("UTC");
  Span *result = tstzspan_tprecision(s, duration, origin, utc);
  pfree(utc);
  PG_RETURN_SPAN_P(result);
}

PGDLLEXPORT Datum Tstzspanset_tprecision(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tstzspanset_tprecision);
/**
 * @ingroup mobilitydb_temporal_analytics_reduction
 * @brief Return a tstzspanset value with the precision set to time bins
 * @sqlfn tprecision()
 */
Datum
Tstzspanset_tprecision(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  TimestampTz origin = PG_GETARG_TIMESTAMPTZ(2);
  text *utc = cstring_to_text("UTC");
  SpanSet *result = tstzspanset_tprecision(ss, duration, origin, utc);
  pfree(utc);
  PG_FREE_IF_COPY(ss, 0);
  PG_RETURN_SPANSET_P(result);
}

/*****************************************************************************
 * Time precision and sample functions for temporal types
 *****************************************************************************/

PGDLLEXPORT Datum Temporal_tprecision(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_tprecision);
/**
 * @ingroup mobilitydb_temporal_analytics_reduction
 * @brief Return a temporal value with the precision set to time bins
 * @sqlfn tprecision()
 */
Datum
Temporal_tprecision(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  TimestampTz origin = PG_GETARG_TIMESTAMPTZ(2);
  text *utc = cstring_to_text("UTC");
  Temporal *result = temporal_tprecision(temp, duration, origin, utc);
  pfree(utc);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Temporal_tsample(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_tsample);
/**
 * @ingroup mobilitydb_temporal_analytics_reduction
 * @brief Return a temporal value sampled at time bins
 * @sqlfn tsample()
 */
Datum
Temporal_tsample(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Interval *duration = PG_GETARG_INTERVAL_P(1);
  TimestampTz origin = PG_GETARG_TIMESTAMPTZ(2);
  interpType interp = input_interp_string(fcinfo, 3);
  text *utc = cstring_to_text("UTC");
  Temporal *result = temporal_tsample(temp, duration, origin, interp, utc);
  pfree(utc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Linear space computation of the similarity distance
 *****************************************************************************/

/**
 * @brief Generic similarity function between two temporal values
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] simfunc Similarity function
 * @param[in] spheroid True when measuring temporal geographies on the
 * spheroid, false on the sphere
 */
static Datum
Temporal_similarity(FunctionCallInfo fcinfo, SimFunc simfunc, bool spheroid)
{
  Temporal *temp1 = PG_GETARG_TEMPORAL_P(0);
  Temporal *temp2 = PG_GETARG_TEMPORAL_P(1);
  double result;
  switch (simfunc)
  {
    case HAUSDORFF:
      result = temporal_hausdorff_distance(temp1, temp2, spheroid);
      break;
    case AVERAGEHAUSDORFF:
      result = temporal_average_hausdorff_distance(temp1, temp2, spheroid);
      break;
    case LCSS:
      result = temporal_lcss_distance(temp1, temp2, PG_GETARG_FLOAT8(2),
        spheroid);
      break;
    case FRECHET:
      result = temporal_frechet_distance(temp1, temp2, spheroid);
      break;
    default: /* DYNTIMEWARP */
      result = temporal_dyn_time_warp_distance(temp1, temp2, spheroid);
  }
  PG_FREE_IF_COPY(temp1, 0);
  PG_FREE_IF_COPY(temp2, 1);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Temporal_frechet_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_frechet_distance);
/**
 * @ingroup mobilitydb_temporal_analytics_similarity
 * @brief Return the discrete Frechet distance between two temporal values
 * @sqlfn frechetDistance()
 */
Datum
Temporal_frechet_distance(PG_FUNCTION_ARGS)
{
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  return Temporal_similarity(fcinfo, FRECHET, spheroid);
}

PGDLLEXPORT Datum Temporal_dyn_time_warp_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_dyn_time_warp_distance);
/**
 * @ingroup mobilitydb_temporal_analytics_similarity
 * @brief Return the Dynamic Time Warp (DTW) distance between two temporal
 * values
 * @sqlfn dynTimeWarpDistance()
 */
Datum
Temporal_dyn_time_warp_distance(PG_FUNCTION_ARGS)
{
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  return Temporal_similarity(fcinfo, DYNTIMEWARP, spheroid);
}

PGDLLEXPORT Datum Temporal_hausdorff_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_hausdorff_distance);
/**
 * @ingroup mobilitydb_temporal_analytics_similarity
 * @brief Return the Hausdorff distance between two temporal values
 * @sqlfn hausdorffDistance()
 */
Datum
Temporal_hausdorff_distance(PG_FUNCTION_ARGS)
{
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  return Temporal_similarity(fcinfo, HAUSDORFF, spheroid);
}

/*****************************************************************************
 * Similarity path between two temporal values from the distance matrix
 *****************************************************************************/

/**
 * @brief Create the initial state that persists across multiple calls of the
 * function
 * @param[in] path Match path
 * @param[in] size Size of the path
 * @pre The size argument must be greater to 0.
 */
static SimilarityPathState *
similarity_path_state_make(Match *path, int size)
{
  assert(path); assert(size > 0);

  SimilarityPathState *state = palloc0(sizeof(SimilarityPathState));
  /* Fill in state */
  state->done = false;
  state->size = size;
  state->i = 0;
  state->path = path;
  return state;
}

/**
 * @brief Increment the current state to the next warp of the path
 * @param[in] state State to increment
 */
static void
similarity_path_state_next(SimilarityPathState *state)
{
  if (! state || state->done)
    return;
  /* Move to the next match */
  state->i++;
  if (state->i >= state->size)
    state->done = true;
  return;
}

/*****************************************************************************
 * Quadratic space computation of the similarity path
 *****************************************************************************/

/**
 * @brief Compute the similarity path between two temporal values
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] simfunc Similarity function, i.e., Frechet or DTW
 * @param[in] spheroid True when measuring temporal geographies on the
 * spheroid, false on the sphere
 */
static Datum
Temporal_similarity_path(FunctionCallInfo fcinfo, SimFunc simfunc,
  bool spheroid)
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
    Temporal *temp1 = PG_GETARG_TEMPORAL_P(0);
    Temporal *temp2 = PG_GETARG_TEMPORAL_P(1);
    /* Compute the path */
    int count;
    Match *path = (simfunc == FRECHET) ?
      temporal_frechet_distance_path(temp1, temp2, spheroid, &count) :
      temporal_dyn_time_warp_path(temp1, temp2, spheroid, &count);
    /* Create function state */
    funcctx->user_fctx = similarity_path_state_make(path, count);
    /* Build a tuple description for the function output */
    get_call_result_type(fcinfo, 0, &funcctx->tuple_desc);
    BlessTupleDesc(funcctx->tuple_desc);
    MemoryContextSwitchTo(oldcontext);
    PG_FREE_IF_COPY(temp1, 0);
    PG_FREE_IF_COPY(temp2, 1);
  }

  /* Stuff done on every call of the function */
  funcctx = SRF_PERCALL_SETUP();
  /* Get state */
  SimilarityPathState *state = funcctx->user_fctx;
  /* Stop when we've used up all bins */
  if (state->done)
  {
    /* Switch to memory context appropriate for multiple function calls */
    MemoryContext oldcontext =
      MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);
    pfree(state->path);
    pfree(state);
    MemoryContextSwitchTo(oldcontext);
    SRF_RETURN_DONE(funcctx);
  }
  /* Store index */
  Datum values[2]; /* used to construct the composite return value */
  values[0] = Int32GetDatum(state->path[state->i].i);
  values[1] = Int32GetDatum(state->path[state->i].j);
  /* Advance state */
  similarity_path_state_next(state);
  /* Form tuple and return */
  bool isnull[2] = {0,0}; /* needed to say no value is null */
  HeapTuple tuple = heap_form_tuple(funcctx->tuple_desc, values, isnull);
  Datum result = HeapTupleGetDatum(tuple);
  SRF_RETURN_NEXT(funcctx, result);
}

PGDLLEXPORT Datum Temporal_frechet_distance_path(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_frechet_distance_path);
/**
 * @ingroup mobilitydb_temporal_analytics_similarity
 * @brief Return the Frechet path between two temporal values
 * @sqlfn frechetDistancePath()
 */
Datum
Temporal_frechet_distance_path(PG_FUNCTION_ARGS)
{
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  return Temporal_similarity_path(fcinfo, FRECHET, spheroid);
}

PGDLLEXPORT Datum Temporal_dyn_time_warp_path(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_dyn_time_warp_path);
/**
 * @ingroup mobilitydb_temporal_analytics_similarity
 * @brief Return the Dynamic Time Warp (DTW) path between two temporal values
 * @sqlfn dynTimeWarpPath()
 */
Datum
Temporal_dyn_time_warp_path(PG_FUNCTION_ARGS)
{
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  return Temporal_similarity_path(fcinfo, DYNTIMEWARP, spheroid);
}

/*****************************************************************************/

PGDLLEXPORT Datum Temporal_min_dist_simplify(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_min_dist_simplify);
/**
 * @ingroup mobilitydb_temporal_analytics_simplify
 * @brief Return a temporal sequence (set) float or point simplified ensuring
 * that consecutive values are at least a given distance apart
 * @sqlfn minDistSimplify()
 */
Datum
Temporal_min_dist_simplify(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double dist = PG_GETARG_FLOAT8(1);
  Temporal *result = temporal_min_dist_simplify(temp, dist);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Temporal_min_time_delta_simplify(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_min_time_delta_simplify);
/**
 * @ingroup mobilitydb_temporal_analytics_simplify
 * @brief Return a temporal sequence (set) float or point simplified ensuring
 * that consecutive values are at least a given distance apart
 * @sqlfn minTimeDeltaSimplify()
 */
Datum
Temporal_min_time_delta_simplify(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Interval *mint = PG_GETARG_INTERVAL_P(1);
  Temporal *result = temporal_min_time_delta_simplify(temp, mint);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Temporal_max_dist_simplify(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_max_dist_simplify);
/**
 * @ingroup mobilitydb_temporal_analytics_simplify
 * @brief Return a temporal sequence (set) float or point simplified using a
 * single-pass Douglas-Peucker line simplification algorithm
 * @sqlfn maxDistSimplify()
 */
Datum
Temporal_max_dist_simplify(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double dist = PG_GETARG_FLOAT8(1);
  bool syncdist = true;
  if (PG_NARGS() > 2 && ! PG_ARGISNULL(2))
    syncdist = PG_GETARG_BOOL(2);
  Temporal *result = temporal_max_dist_simplify(temp, dist, syncdist);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Temporal_douglas_peucker_simplify(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_douglas_peucker_simplify);
/**
 * @ingroup mobilitydb_temporal_analytics_simplify
 * @brief Return a temporal sequence (set) float or point simplified using a
 * Douglas-Peucker line simplification algorithm
 * @sqlfn douglasPeuckerSimplify()
 */
Datum
Temporal_douglas_peucker_simplify(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double dist = PG_GETARG_FLOAT8(1);
  bool syncdist = true;
  if (PG_NARGS() > 2 && ! PG_ARGISNULL(2))
    syncdist = PG_GETARG_BOOL(2);
  Temporal *result = temporal_douglas_peucker_simplify(temp, dist, syncdist);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}


PGDLLEXPORT Datum Temporal_extended_kalman_filter(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_extended_kalman_filter);
/**
 * @ingroup mobilitydb_temporal_analytics_simplify
 * @brief Return a temporal sequence (set) filtered using an EKF with gating
 * @sqlfn extendedKalmanFilter()
 */
Datum
Temporal_extended_kalman_filter(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double gate = PG_GETARG_FLOAT8(1);
  double q = PG_GETARG_FLOAT8(2);
  double variance = PG_GETARG_FLOAT8(3);
  bool to_drop = true;
  if (PG_NARGS() > 4 && ! PG_ARGISNULL(4))
    to_drop = PG_GETARG_BOOL(4);
  Temporal *result = temporal_extended_kalman_filter(temp, gate, q, variance,
    to_drop);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Reachability filter
 *****************************************************************************/

PGDLLEXPORT Datum Temporal_reachability_filter(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_reachability_filter);
/**
 * @ingroup mobilitydb_temporal_analytics_simplify
 * @brief Return a temporal value with the instants a reachability walk keeps
 * @details As #Temporal_extended_kalman_filter, with NULL when the value is
 * dropped whole
 * @sqlfn reachabilityFilter()
 */
Datum
Temporal_reachability_filter(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double maxspeed = PG_GETARG_FLOAT8(1);
  Temporal *result = temporal_reachability_filter(temp, maxspeed);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Temporal_reachability_filter_transfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_reachability_filter_transfn);
/**
 * @ingroup mobilitydb_temporal_agg
 * @brief Transition function of the reachability filter aggregate
 * @details As #Temporal_app_tinst_transfn, over a state of its own. The
 * aggregate takes the Agg name in PostgreSQL as well, since the function
 * reachabilityFilter() holds the same arguments
 * @sqlfn reachabilityFilterAggTransition()
 * @sqlaggfn reachabilityFilterAgg()
 */
Datum
Temporal_reachability_filter_transfn(PG_FUNCTION_ARGS)
{
  MemoryContext ctx = set_aggregation_context(fcinfo);
  ReachabilityState *state = PG_ARGISNULL(0) ? NULL :
    (ReachabilityState *) PG_GETARG_POINTER(0);
  if (PG_ARGISNULL(1) || PG_ARGISNULL(2))
  {
    unset_aggregation_context(ctx);
    if (state)
      PG_RETURN_POINTER(state);
    PG_RETURN_NULL();
  }
  Temporal *inst = PG_GETARG_TEMPORAL_P(1);
  double maxspeed = PG_GETARG_FLOAT8(2);
  state = temporal_reachability_filter_transfn(state, (TInstant *) inst,
    maxspeed);
  PG_FREE_IF_COPY(inst, 1);
  unset_aggregation_context(ctx);
  PG_RETURN_POINTER(state);
}

PGDLLEXPORT Datum Temporal_reachability_filter_finalfn(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_reachability_filter_finalfn);
/**
 * @ingroup mobilitydb_temporal_agg
 * @brief Final function of the reachability filter aggregate
 * @details As #Temporal_append_finalfn, the final function releasing the
 * state
 * @sqlfn reachabilityFilterAggFinal()
 * @sqlaggfn reachabilityFilterAgg()
 */
Datum
Temporal_reachability_filter_finalfn(PG_FUNCTION_ARGS)
{
  if (PG_ARGISNULL(0))
    PG_RETURN_NULL();
  MemoryContext ctx = set_aggregation_context(fcinfo);
  ReachabilityState *state = (ReachabilityState *) PG_GETARG_POINTER(0);
  Temporal *result = temporal_reachability_filter_finalfn(state);
  unset_aggregation_context(ctx);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Temporal_average_hausdorff_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_average_hausdorff_distance);
/**
 * @ingroup mobilitydb_temporal_analytics_similarity
 * @brief Return the average Hausdorff distance between two temporal values
 * @sqlfn averageHausdorffDistance()
 */
Datum
Temporal_average_hausdorff_distance(PG_FUNCTION_ARGS)
{
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  return Temporal_similarity(fcinfo, AVERAGEHAUSDORFF, spheroid);
}

PGDLLEXPORT Datum Temporal_lcss_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_lcss_distance);
/**
 * @ingroup mobilitydb_temporal_analytics_similarity
 * @brief Return the Longest Common SubSequence (LCSS) distance between two
 * temporal values
 * @sqlfn lcssDistance()
 */
Datum
Temporal_lcss_distance(PG_FUNCTION_ARGS)
{
  bool spheroid = true;
  if (PG_NARGS() > 3)
    spheroid = PG_GETARG_BOOL(3);
  return Temporal_similarity(fcinfo, LCSS, spheroid);
}
