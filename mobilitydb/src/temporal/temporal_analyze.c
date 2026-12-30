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
 * @brief Functions for gathering statistics from temporal alphanumeric columns
 * @details Various kind of statistics are collected for both the value and the
 * time
 * dimension of temporal types. Please refer to the PostgreSQL file pg_statistic_d.h
 * for more information about the statistics collected.
 *
 * - Slot 1
 * - `stakind` contains the type of statistics which is `STATISTIC_KIND_VALUE_BOUNDS_HISTOGRAM`.
 * - `staop` contains the "<" operator of the value dimension.
 * - `stavalues` stores the histogram of spans for the value dimension.
 * - `numvalues` contains the number of buckets in the histogram.
 * - Slot 2
 * - `stakind` contains the type of statistics which is `STATISTIC_KIND_VALUE_LENGTH_HISTOGRAM`.
 * - `staop` contains the "<" operator to the value dimension.
 * - `stavalues` stores the length of the histogram of spans for the value dimension.
 * - `numvalues` contains the number of buckets in the histogram.
 * - Slot 3
 * - `stakind` contains the type of statistics which is `STATISTIC_KIND_TIME_BOUNDS_HISTOGRAM`.
 * - `staop` contains the "<" operator of the time dimension.
 * - `stavalues` stores the histogram of periods for the time dimension.
 * - `numvalues` contains the number of buckets in the histogram.
 * - Slot 4
 * - `stakind` contains the type of statistics which is `STATISTIC_KIND_TIME_LENGTH_HISTOGRAM`.
 * - `staop` contains the "<" operator of the time dimension.
 * - `stavalues` stores the length of the histogram of periods for the time dimension.
 * - `numvalues` contains the number of buckets in the histogram.
 *
 * In the case of temporal types having a timestamptz span as bounding box,
 * that is, tbool and ttext, no statistics are collected for the value
 * dimension and the statistics for the temporal dimension are stored in slots
 * 1 and 2.
 */

#include "pg_temporal/temporal_analyze.h"

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
#include <utils/typcache.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/tbox.h"
#include "temporal/temporal.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/span_analyze.h"
#include "pg_temporal/temporal.h"

/*
 * To avoid consuming too much memory, IO and CPU load during analysis, and/or
 * too much space in the resulting pg_statistic rows, we ignore temporal values
 * that are wider than TEMPORAL_WIDTH_THRESHOLD (after detoasting!).  Note that
 * this number is bigger than the similar WIDTH_THRESHOLD limit used in
 * analyze.c's standard typanalyze code, which is 1024.
 */
#define TEMPORAL_WIDTH_THRESHOLD 4096 // Should it be 0x10000 i.e. 64K as before ?

/*
 * Global variable for extra data for the compute_stats function.
 * While statistic functions are running, we keep a pointer to the extra data
 * here for use by assorted subroutines.  The functions doesn't currently need
 * to be re-entrant, so avoiding this is not worth the extra notational cruft
 * that would be needed.
 */
TemporalAnalyzeExtraData *temporal_extra_data;

/*****************************************************************************
 * Generic statistics functions for alphanumeric temporal types.
 *****************************************************************************/

/**
 * @brief Compute statistics for alphanumeric temporal columns
 * @param[in] stats Structure storing statistics information
 * @param[in] fetchfunc Fetch function
 * @param[in] samplerows Number of sample rows
 * @param[in] totalrows Only used for spatiotemporal types.
 * @note Function derived from compute_span_stats of file spantypes_typanalyze.c
 */
static void
temporal_compute_stats(VacAttrStats *stats, AnalyzeAttrFetchFunc fetchfunc,
  int samplerows, double totalrows UNUSED)
{
  int null_cnt = 0, non_null_cnt = 0, slot_idx = 0;
  Span *values = NULL; /* make compiler quiet */
  double total_width = 0;
  MeosType type = oid_meostype(stats->attrtypid);
  assert(temporal_type(type));
  bool tnumber = tnumber_type(type);

  /* Store in global variable */
  temporal_extra_data = (TemporalAnalyzeExtraData *)stats->extra_data;

  if (tnumber)
    values = palloc(sizeof(Span) * samplerows);
  Span *periods = palloc(sizeof(Span) * samplerows);

  /* Loop over the temporal values. */
  for (int i = 0; i < samplerows; i++)
  {
    /* Give backend a chance of interrupting us */
#if POSTGRESQL_VERSION_NUMBER >= 180000
    vacuum_delay_point(true);
#else
    vacuum_delay_point();
#endif

    bool isnull;
    Datum value = fetchfunc(stats, i, &isnull);
    if (isnull)
    {
      /* Temporal is null, just count that */
      null_cnt++;
      continue;
    }

    total_width += VARSIZE_ANY(DatumGetPointer(value));

    /* Get the header of the temporal value, which has its bounding box */
    Temporal *temp = temporal_slice(value);

    /* Remember the spans for further usage in histograms */
    if (tnumber)
      tnumber_set_span(temp, &values[non_null_cnt]);
    temporal_set_tstzspan(temp, &periods[non_null_cnt]);

    /* Free up memory if the temporal value was copied */
    PG_FREE_IF_COPY_P(temp, DatumGetPointer(value));

    /* Increment non null count */
    non_null_cnt++;
  }

  /* We can only compute real stats if we found some non-null values. */
  if (non_null_cnt > 0)
  {
    stats->stats_valid = true;
    /* Do the simple null-frac and width stats */
    stats->stanullfrac = (float4) null_cnt / (float4) samplerows;
    stats->stawidth = (int) (total_width / non_null_cnt);

    /* Estimate that non-null values are unique */
    stats->stadistinct = (float4) (-1.0 * (1.0 - stats->stanullfrac));

    if (tnumber)
    {
      /* The last argument determines the slot for number/time statistics */
      span_compute_stats_generic(stats, values, non_null_cnt, &slot_idx, true);
    }

    /* The last argument determines the slot for number/time statistics */
    span_compute_stats_generic(stats, periods, non_null_cnt, &slot_idx, false);
  }
  else if (null_cnt > 0)
  {
    /* We found only nulls; assume the column is entirely null */
    stats->stats_valid = true;
    stats->stanullfrac = 1.0;
    stats->stawidth = 0;       /* unknown */
    stats->stadistinct = 0.0;  /* unknown */
  }

  if (tnumber)
    pfree(values);
  pfree(periods);
  return;
}

/*****************************************************************************
 * Statistics functions for temporal types
 *****************************************************************************/

/**
 * @brief Collect extra information about the temporal type and its base and
 * time types
 */
static void
temporal_extra_info(VacAttrStats *stats)
{
  TypeCacheEntry *typentry;
  TemporalAnalyzeExtraData *extra_data;

  /* Check attribute data type is a temporal type. */
  if (! temporal_type(oid_meostype(stats->attrtypid)))
    elog(ERROR, "temporal_analyze was invoked with invalid temporal type %u",
       stats->attrtypid);

  /* Store our findings for use by stats functions */
  extra_data = palloc(sizeof(TemporalAnalyzeExtraData));

  /* Gather information about the temporal type */
  typentry = lookup_type_cache(stats->attrtypid,
    TYPECACHE_EQ_OPR | TYPECACHE_LT_OPR | TYPECACHE_CMP_PROC_FINFO |
    TYPECACHE_HASH_PROC_FINFO);
  extra_data->typid = typentry->type_id;
  extra_data->eq_opr = typentry->eq_opr;
  extra_data->lt_opr = typentry->lt_opr;
  extra_data->typbyval = typentry->typbyval;
  extra_data->typlen = typentry->typlen;
  extra_data->typalign = typentry->typalign;
  extra_data->cmp = &typentry->cmp_proc_finfo;
  extra_data->hash = &typentry->hash_proc_finfo;

  /* Gather information about the value type */
  MeosType basetype = temptype_basetype(oid_meostype(stats->attrtypid));
  typentry = lookup_type_cache(meostype_oid(basetype),
    TYPECACHE_EQ_OPR | TYPECACHE_LT_OPR | TYPECACHE_CMP_PROC_FINFO |
    TYPECACHE_HASH_PROC_FINFO);
  extra_data->value_typid = typentry->type_id;
  extra_data->value_eq_opr = typentry->eq_opr;
  extra_data->value_lt_opr = typentry->lt_opr;
  extra_data->value_typbyval = typentry->typbyval;
  extra_data->value_typlen = typentry->typlen;
  extra_data->value_typalign = typentry->typalign;
  extra_data->value_cmp = &typentry->cmp_proc_finfo;
  extra_data->value_hash = &typentry->hash_proc_finfo;

  /* Gather information about the time type */
  Oid per_typid = meostype_oid(T_TSTZSPAN);
  typentry = lookup_type_cache(per_typid,
    TYPECACHE_EQ_OPR | TYPECACHE_LT_OPR | TYPECACHE_CMP_PROC_FINFO |
    TYPECACHE_HASH_PROC_FINFO);
  extra_data->time_typid = per_typid;
  extra_data->time_eq_opr = typentry->eq_opr;
  extra_data->time_lt_opr = typentry->lt_opr;
  extra_data->time_typbyval = false;
  extra_data->time_typlen = sizeof(Span);
  extra_data->time_typalign = 'd';
  extra_data->time_cmp = &typentry->cmp_proc_finfo;
  extra_data->time_hash = &typentry->hash_proc_finfo;

  extra_data->std_extra_data = stats->extra_data;
  stats->extra_data = extra_data;

#if POSTGRESQL_VERSION_NUMBER >= 170000
  stats->minrows = 300 * stats->attstattarget;
#else
  stats->minrows = 300 * stats->attr->attstattarget;
#endif
  return;
}

/*****************************************************************************/

/**
 * @brief Generic analyze function for temporal columns
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Analyze function for temporal values
 */
Datum
temporal_analyze(FunctionCallInfo fcinfo,
  void (*func)(VacAttrStats *, AnalyzeAttrFetchFunc, int, double))
{
  VacAttrStats *stats = (VacAttrStats *) PG_GETARG_POINTER(0);

  /*
   * Call the standard typanalyze function. It may fail to find needed
   * operators, in which case we also can't do anything, so just fail.
   */
  if (! std_typanalyze(stats))
    PG_RETURN_BOOL(false);

  /*
   * Ensure temporal type is valid and collect extra information about the
   * temporal type and its base and time types.
   */
  assert(temptype_subtype_all(TYPMOD_GET_TEMPSUBTYPE(stats->attrtypmod)));
  temporal_extra_info(stats);

  /* Set the callback function to compute statistics */
  assert(func);
  stats->compute_stats = func;

  PG_RETURN_BOOL(true);
}

PGDLLEXPORT Datum Temporal_analyze(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_analyze);
/**
 * @brief Compute the statistics for temporal columns where only the time
 * dimension is considered
 */
Datum
Temporal_analyze(PG_FUNCTION_ARGS)
{
  return temporal_analyze(fcinfo, &temporal_compute_stats);
}

/*****************************************************************************
 * Statistics functions for box types
 *****************************************************************************/

/**
 * @brief Compute the statistics that PostgreSQL keeps for a column of boxes
 * and leave the slots before the last one to those of the dimensions
 * @details The most common boxes, from which the equality is estimated, move
 * to the last slot. The histogram and the correlation of the order of the
 * boxes are left out.
 */
void
box_compute_stats_std(VacAttrStats *stats, AnalyzeAttrFetchFunc fetchfunc,
  int samplerows, double totalrows)
{
  const int last = STATISTIC_NUM_SLOTS - 1;
  /* The function of PostgreSQL reads its own extra data */
  TemporalAnalyzeExtraData *extra_data = stats->extra_data;
  stats->extra_data = extra_data->std_extra_data;
  extra_data->std_compute_stats(stats, fetchfunc, samplerows, totalrows);
  stats->extra_data = extra_data;

  for (int i = 0; i < last; i++)
  {
    if (stats->stakind[i] == STATISTIC_KIND_MCV)
    {
      stats->stakind[last] = stats->stakind[i];
      stats->staop[last] = stats->staop[i];
      stats->stacoll[last] = stats->stacoll[i];
      stats->stanumbers[last] = stats->stanumbers[i];
      stats->numnumbers[last] = stats->numnumbers[i];
      stats->stavalues[last] = stats->stavalues[i];
      stats->numvalues[last] = stats->numvalues[i];
    }
    stats->stakind[i] = 0;
    stats->staop[i] = InvalidOid;
    stats->stacoll[i] = InvalidOid;
    stats->stanumbers[i] = NULL;
    stats->numnumbers[i] = 0;
    stats->stavalues[i] = NULL;
    stats->numvalues[i] = 0;
  }
  return;
}

/**
 * @brief Generic analyze function for columns of boxes, as #temporal_analyze
 * is for temporal columns
 */
Datum
box_analyze(FunctionCallInfo fcinfo,
  void (*func)(VacAttrStats *, AnalyzeAttrFetchFunc, int, double))
{
  VacAttrStats *stats = (VacAttrStats *) PG_GETARG_POINTER(0);

  /*
   * Call the standard typanalyze function. It may fail to find needed
   * operators, in which case we also can't do anything, so just fail.
   */
  if (! std_typanalyze(stats))
    PG_RETURN_BOOL(false);

  /* Keep the function of PostgreSQL and set the callback function */
  TemporalAnalyzeExtraData *extra_data =
    palloc0(sizeof(TemporalAnalyzeExtraData));
  extra_data->std_compute_stats = stats->compute_stats;
  extra_data->std_extra_data = stats->extra_data;
  stats->extra_data = extra_data;
  stats->compute_stats = func;
  PG_RETURN_BOOL(true);
}

/**
 * @brief Compute the statistics for temporal box columns (callback function)
 * @details A dimension that a box of the sample lacks has no statistics, nor
 * has the value dimension of a column with boxes of several base types.
 */
static void
tbox_compute_stats(VacAttrStats *stats, AnalyzeAttrFetchFunc fetchfunc,
  int samplerows, double totalrows)
{
  int non_null_cnt = 0, slot_idx = 0;
  bool hasx = true, hast = true;

  box_compute_stats_std(stats, fetchfunc, samplerows, totalrows);

  Span *values = palloc(sizeof(Span) * samplerows);
  Span *periods = palloc(sizeof(Span) * samplerows);
  for (int i = 0; i < samplerows; i++)
  {
    /* Give backend a chance of interrupting us */
#if POSTGRESQL_VERSION_NUMBER >= 180000
    vacuum_delay_point(true);
#else
    vacuum_delay_point();
#endif

    bool isnull;
    Datum value = fetchfunc(stats, i, &isnull);
    if (isnull)
      continue;

    /* Remember the spans for further usage in histograms */
    const TBox *box = DatumGetTboxP(value);
    values[non_null_cnt] = box->span;
    periods[non_null_cnt] = box->period;
    hasx = hasx && MEOS_FLAGS_GET_X(box->flags) &&
      box->span.spantype == values[0].spantype;
    hast = hast && MEOS_FLAGS_GET_T(box->flags);
    non_null_cnt++;
  }

  if (non_null_cnt > 0)
  {
    if (hasx)
      span_compute_stats_generic(stats, values, non_null_cnt, &slot_idx, true);
    if (hast)
      span_compute_stats_generic(stats, periods, non_null_cnt, &slot_idx,
        false);
  }
  pfree(values); pfree(periods);
  return;
}

PGDLLEXPORT Datum Tbox_analyze(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tbox_analyze);
/**
 * @brief Compute the statistics for temporal box columns
 */
Datum
Tbox_analyze(PG_FUNCTION_ARGS)
{
  return box_analyze(fcinfo, &tbox_compute_stats);
}

/*****************************************************************************/
