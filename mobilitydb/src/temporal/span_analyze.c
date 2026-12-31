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
 * @brief Functions for gathering statistics from span type columns
 * @details These functions are based on those of the file
 * rangetypes_typanalyze.c.
 * For a span type column, histograms of lower and upper bounds, and
 * the fraction of NULL spans are collected.
 *
 * Both histograms have the same length, and they are combined into a
 * single array of spans. This has the same shape as the histogram that
 * std_typanalyze would collect, but the values are different. Each span
 * in the array is a valid span, even though the lower and upper bounds
 * come from different tuples. In theory, the standard scalar selectivity
 * functions could be used with the combined histogram.
 */
#include "pg_temporal/span_analyze.h"

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
#include <catalog/pg_operator.h>
#include <utils/typcache.h>
#include <varatt.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/set.h"
#include "temporal/span_stats.h"
#include "temporal/type_util.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"

/*****************************************************************************/

/**
 * @brief Store in the slots of a column the statistics of the spans of its
 * values, which #span_stats_make computes
 *
 * @param[in] stats Structure storing statistics information
 * @param[in] spans Array of the spans of the rows that are not null
 * @param[in] count Number of elements in the array
 * @param[in,out] slot_idx Index of the slot where the statistics will be stored
 * @param[in] valuedim True for storing the statistics of the value dimension,
 * false for the time dimension
 */
void
span_compute_stats_generic(VacAttrStats *stats, const Span *spans, int count,
  int *slot_idx, bool valuedim)
{
#if POSTGRESQL_VERSION_NUMBER >= 170000
  int num_bins = stats->attstattarget;
#else
  int num_bins = stats->attr->attstattarget;
#endif

  /* The histograms must be allocated in anl_context */
  MemoryContext old_cxt = MemoryContextSwitchTo(stats->anl_context);
  SpanStats *sstats = span_stats_make(spans, count, num_bins);

  /* Generate a bounds histogram slot entry if there are at least two values */
  if (sstats->nbounds > 0)
  {
    Datum *bound_hist_values = palloc(sizeof(Datum) * sstats->nbounds);
    for (int i = 0; i < sstats->nbounds; i++)
      bound_hist_values[i] = PointerGetDatum(&sstats->bounds[i]);
    stats->stakind[*slot_idx] = valuedim ?
      STATISTIC_KIND_VALUE_BOUNDS_HISTOGRAM :
      STATISTIC_KIND_TIME_BOUNDS_HISTOGRAM;
    stats->staop[*slot_idx] = meosoper_oid(LT_OP, sstats->basetype,
      sstats->basetype);
    stats->stavalues[*slot_idx] = bound_hist_values;
    stats->numvalues[*slot_idx] = sstats->nbounds;
    stats->statypid[*slot_idx] = meostype_oid(sstats->spantype);
    stats->statyplen[*slot_idx] = sizeof(Span);
    stats->statypbyval[*slot_idx] = false;
    stats->statypalign[*slot_idx] = 'd';
    (*slot_idx)++;
  }

  /*
   * Generate a length histogram slot entry. Even when there is no histogram,
   * store an empty array to mean "no histogram". We can't just leave stavalues
   * NULL, because get_attstatsslot() errors if you ask for stavalues, and it's
   * NULL.
   */
  Datum *length_hist_values = palloc(sizeof(Datum) * sstats->nlengths);
  for (int i = 0; i < sstats->nlengths; i++)
    length_hist_values[i] = Float8GetDatum(sstats->lengths[i]);
  stats->stakind[*slot_idx] = valuedim ?
      STATISTIC_KIND_VALUE_LENGTH_HISTOGRAM :
      STATISTIC_KIND_TIME_LENGTH_HISTOGRAM;
  stats->staop[*slot_idx] = Float8LessOperator;
  stats->stavalues[*slot_idx] = length_hist_values;
  stats->numvalues[*slot_idx] = sstats->nlengths;
  stats->statypid[*slot_idx] = FLOAT8OID;
  stats->statyplen[*slot_idx] = sizeof(float8);
  stats->statypbyval[*slot_idx] = true;
  stats->statypalign[*slot_idx] = 'd';
  (*slot_idx)++;

  MemoryContextSwitchTo(old_cxt);
  return;
}

/**
 * @brief Compute statistics for set, span, and span set columns
 * @param[in] stats Structure storing statistics information
 * @param[in] fetchfunc Fetch function
 * @param[in] samplerows Number of sample rows
 * @param[in] totalrows Total number of rows
 */
static void
span_compute_stats(VacAttrStats *stats, AnalyzeAttrFetchFunc fetchfunc,
  int samplerows, double totalrows UNUSED)
{
  int null_cnt = 0, non_null_cnt = 0;
  double total_width = 0;
  MeosType type = oid_meostype(stats->attrtypid);

  /* Allocate memory to hold the (bounding) spans of the sample values */
  Span *spans = palloc(sizeof(Span) * samplerows);

  /* Loop over the sample span values. */
  for (int i = 0; i < samplerows; i++)
  {
    /* Get value and determine whether is null */
    bool isnull;
    Datum value = fetchfunc(stats, i, &isnull);
    /* Skip all NULLs. */
    if (isnull)
    {
      null_cnt++;
      continue;
    }

    /* Remember the (bounding) span for further usage in histograms */
    assert(set_type(type) || span_type(type) || spanset_type(type));
    if (set_type(type))
    {
      Set *s = DatumGetSetP(value);
      set_set_span(s, &spans[non_null_cnt]);
      /* Adjust the size. It is the one of the uncompressed set, from which
       * the estimate of the rows of occurrences derives the number of values */
      total_width += VARSIZE(s);
      /* Free up memory if the set was copied */
      PG_FREE_IF_COPY_P(s, DatumGetPointer(value));
    }
    else if(span_type(type))
    {
      spans[non_null_cnt] = *DatumGetSpanP(value);
      /* Adjust the size */
      total_width += sizeof(Span);
    }
    else /* spanset_type(type) */
    {
      SpanSet *ss = DatumGetSpanSetP(value);
      spans[non_null_cnt] = ss->span;
      /* Adjust the size */
      total_width += VARSIZE_ANY(DatumGetPointer(value));
      /* Free up memory if the span set was copied */
      PG_FREE_IF_COPY_P(ss, DatumGetPointer(value));
    }

    /* Increment non null count */
    non_null_cnt++;

    /* Give backend a chance of interrupting us */
#if POSTGRESQL_VERSION_NUMBER >= 180000
    vacuum_delay_point(true);
#else
    vacuum_delay_point();
#endif
  }

  /* We can only compute real stats if we found some non-null values. */
  if (non_null_cnt > 0)
  {
    stats->stats_valid = true;
    /* Do the simple null-frac and width stats */
    stats->stanullfrac = (float4) ((double) null_cnt / (double) samplerows);
    stats->stawidth = (int32) (total_width / (double) non_null_cnt);

    /* Estimate that non-null values are unique */
    stats->stadistinct = (float4) (-1.0 * (1.0 - stats->stanullfrac));

    /* Store the value/time statistics.
     * Statistics for integer/float spans are stored in slots 0 and 1, while
     * statistics for tstzspan are stored in the value in slots 2 and 3 */
    bool value = numspan_type(type);
    int slot_idx = value ? 0 : 2;
    span_compute_stats_generic(stats, spans, non_null_cnt, &slot_idx, value);
  }
  else if (null_cnt > 0)
  {
    /* We found only nulls; assume the column is entirely null */
    stats->stats_valid = true;
    stats->stanullfrac = 1.0;
    stats->stawidth = 0;       /* unknown */
    stats->stadistinct = 0.0;  /* unknown */
  }

  pfree(spans);
  return;
}

/*****************************************************************************/

PGDLLEXPORT Datum Span_analyze(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_analyze);
/**
 * @brief Compute statistics for span columns
 */
Datum
Span_analyze(PG_FUNCTION_ARGS)
{
  VacAttrStats *stats = (VacAttrStats *) PG_GETARG_POINTER(0);

  /* Ensure type has a span as a bounding box */
  assert(type_span_bbox(oid_meostype(stats->attrtypid)));

  /* Call the standard typanalyze function. It may fail to find needed
   * operators, in which case we also can't do anything, so just fail */
  if (! std_typanalyze(stats))
    PG_RETURN_BOOL(false);

  /* Set the callback function to compute statistics. */
  stats->compute_stats = &span_compute_stats;

#if POSTGRESQL_VERSION_NUMBER >= 170000
  if (stats->attstattarget < 0)
    stats->attstattarget = default_statistics_target;

  /* same as in std_typanalyze */
  stats->minrows = 300 * stats->attstattarget;
#else
  if (stats->attr->attstattarget < 0)
    stats->attr->attstattarget = default_statistics_target;

  /* same as in std_typanalyze */
  stats->minrows = 300 * stats->attr->attstattarget;
#endif

  PG_RETURN_BOOL(true);
}

/*****************************************************************************/
