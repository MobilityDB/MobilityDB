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
 * @brief Functions for gathering statistics from spatiotemporal columns
 * @details
 * Various kind of statistics are collected for both the value and the time
 * dimensions of temporal types. The kind of statistics depends on the subtype
 * of the temporal type, which is defined in the table schema by the `typmod`
 * attribute. Please refer to the PostgreSQL file `pg_statistic_d.h` and the
 * PostGIS file `gserialized_estimate.c` for more information about the
 * statistics collected.
 *
 * For the spatial dimension, the statistics collected are the same for all
 * subtypes. These statistics are obtained by calling the PostGIS function
 * `gserialized_analyze_nd`.
 * - Slot 1
 * - `stakind` contains the type of statistics which is `STATISTIC_SLOT_2D`.
 * - `stanumbers` stores the 2D histogram of occurrence of features.
 * - Slot 2
 * - `stakind` contains the type of statistics which is `STATISTIC_SLOT_ND`.
 * - `stanumbers` stores the ND histogram of occurrence of features.
 *
 * For the time dimension, the statistics collected in Slots 3 and 4 depend on
 * the subtype. Please refer to file temporal_analyze.c for more information.
 */

#include "pg_geo/tspatial_analyze.h"

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/temporal.h"
#include "geo/stbox.h"
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/tpcbox.h"
  #include "pointcloud/tpc_boxops.h"
#endif /* POINTCLOUD */
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/span_analyze.h"
#include "pg_temporal/temporal.h"
#include "pg_temporal/temporal_analyze.h"

/*****************************************************************************
 * Functions copied from PostGIS file gserialized_estimate.c
 *****************************************************************************/

/*
* 1-100: reserved for assignment by the core Postgres project
* 100-199: reserved for assignment by PostGIS
* 200-9999: reserved for other globally-known stats kinds
* 10000-32767: reserved for private site-local use
*/

/**
 * @brief Assign a number to the n-dimensional statistics kind
 */
#define STATISTIC_KIND_ND 102
#define STATISTIC_KIND_2D 103
#define STATISTIC_SLOT_ND 0
#define STATISTIC_SLOT_2D 1

/**
 * @brief Give the backend a chance of interrupting the computation of a
 * histogram
 */
static void
analyze_delay_point(void)
{
#if POSTGRESQL_VERSION_NUMBER >= 180000
  vacuum_delay_point(true);
#else
  vacuum_delay_point();
#endif
  return;
}

/**
 * @brief Store in a slot the multidimensional histogram of the boxes of a
 * spatial column
 */
static void
stbox_compute_stats(VacAttrStats *stats, const STBox *boxes, int count,
  int sample_rows, double total_rows, int slot, int kind, int maxdims)
{
#if POSTGRESQL_VERSION_NUMBER >= 170000
  int target = stats->attstattarget;
#else
  int target = stats->attr->attstattarget;
#endif
  size_t size;
  MemoryContext old_context = MemoryContextSwitchTo(stats->anl_context);
  ND_STATS *nd_stats = nd_stats_build(boxes, count, maxdims, target,
    sample_rows, total_rows, &analyze_delay_point, &size);
  MemoryContextSwitchTo(old_context);
  if (! nd_stats)
  {
    elog(NOTICE, " no features lie in the stats histogram, invalid stats");
    stats->stats_valid = false;
    return;
  }
  stats->stakind[slot] = (int16) kind;
  stats->staop[slot] = InvalidOid;
  stats->stanumbers[slot] = (float4 *) nd_stats;
  stats->numnumbers[slot] = (int) (size / sizeof(float4));
  stats->stats_valid = true;
  return;
}

/**
 * @brief Store the statistics of the spatial dimensions of a column
 */
static void
spatial_compute_stats(VacAttrStats *stats, const STBox *boxes, int count,
  int sample_rows, double total_rows)
{
  stbox_compute_stats(stats, boxes, count, sample_rows, total_rows,
    STATISTIC_SLOT_2D, STATISTIC_KIND_2D, 2);
  stbox_compute_stats(stats, boxes, count, sample_rows, total_rows,
    STATISTIC_SLOT_ND, STATISTIC_KIND_ND, 0);
  return;
}

/*****************************************************************************
 * Statistics for spatial sets
 *****************************************************************************/

/**
 * @brief Compute the statistics for spatial set columns (callback function)
 */
void
spatialset_compute_stats(VacAttrStats *stats, AnalyzeAttrFetchFunc fetchfunc,
  int sample_rows, double total_rows)
{
  int notnull_cnt = 0;      /* # not null rows in the sample */
  int null_cnt = 0;         /* # null rows in the sample */
  double total_width = 0;   /* # of bytes used by sample */

  STBox *boxes = palloc(sizeof(STBox) * sample_rows);

  /*
   * First scan for obtaining the number of nulls and not nulls, the total
   * width and the bounding boxes
   */
  for (int i = 0; i < sample_rows; i++)
  {
    /* Get value and determine whether is null */
    bool is_null;
    Datum value = fetchfunc(stats, i, &is_null);
    /* Skip all NULLs. */
    if (is_null)
    {
      null_cnt++;
      continue;
    }

    /* Get spatial set */
    Set *set = DatumGetSetP(value);
    spatialset_set_stbox(set, &boxes[notnull_cnt]);

    /* How many bytes does this sample use? */
    total_width += VARSIZE_ANY(DatumGetPointer(value));

    /* Increment our "good feature" count */
    notnull_cnt++;

    /* Free up memory if our sample temporal point was copied */
    PG_FREE_IF_COPY_P(set, DatumGetPointer(value));

    /* Give backend a chance of interrupting us */
#if POSTGRESQL_VERSION_NUMBER >= 180000
    vacuum_delay_point(true);
#else
    vacuum_delay_point();
#endif
  }

  /* We can only compute real stats if we found some non-null values. */
  if (notnull_cnt > 0)
  {
    stats->stats_valid = true;
    /* Do the simple null-frac and width stats */
    stats->stanullfrac = (float4) null_cnt / (float4) sample_rows;
    stats->stawidth = (int) (total_width / notnull_cnt);

    /* Estimate that non-null values are unique */
    stats->stadistinct = (float4) (-1.0 * (1.0 - stats->stanullfrac));

    /* Compute statistics for spatial dimension */
    spatial_compute_stats(stats, boxes, notnull_cnt, sample_rows, total_rows);
  }
  else if (null_cnt > 0)
  {
    /* We found only nulls; assume the column is entirely null */
    stats->stats_valid = true;
    stats->stanullfrac = 1.0;
    stats->stawidth = 0;       /* unknown */
    stats->stadistinct = 0.0;  /* unknown */
  }

  pfree(boxes);
  return;
}

/*****************************************************************************
 * Statistics for temporal points
 *****************************************************************************/

/**
 * @brief Compute the statistics for spatiotemporal columns (callback function)
 */
void
tspatial_compute_stats(VacAttrStats *stats, AnalyzeAttrFetchFunc fetchfunc,
  int sample_rows, double total_rows)
{
  int notnull_cnt = 0;      /* # not null rows in the sample */
  int null_cnt = 0;         /* # null rows in the sample */
  int slot_idx = 2;         /* Starting slot for storing temporal statistics */
  double total_width = 0;   /* # of bytes used by sample */

  Span *periods = palloc(sizeof(Span) * sample_rows);
  STBox *boxes = palloc(sizeof(STBox) * sample_rows);

  /*
   * First scan for obtaining the number of nulls and not nulls, the total
   * width and the bounding boxes
   */
  for (int i = 0; i < sample_rows; i++)
  {
    /* Get value and determine whether is null */
    bool is_null;
    Datum value = fetchfunc(stats, i, &is_null);
    /* Skip all NULLs. */
    if (is_null)
    {
      null_cnt++;
      continue;
    }

    /* Get the header of the temporal point, which has its bounding box */
    Temporal *temp = temporal_slice(value);

    /* How many bytes does this sample use? */
    total_width += VARSIZE_ANY(DatumGetPointer(value));

    /* Remember the period for further usage in histograms */
    temporal_set_tstzspan(temp, &periods[notnull_cnt]);
    tspatial_set_stbox(temp, &boxes[notnull_cnt]);

    /* Increment our "good feature" count */
    notnull_cnt++;

    /* Free up memory if our sample temporal point was copied */
    PG_FREE_IF_COPY_P(temp, DatumGetPointer(value));

    /* Give backend a chance of interrupting us */
#if POSTGRESQL_VERSION_NUMBER >= 180000
    vacuum_delay_point(true);
#else
    vacuum_delay_point();
#endif
  }

  /* We can only compute real stats if we found some non-null values. */
  if (notnull_cnt > 0)
  {
    stats->stats_valid = true;
    /* Do the simple null-frac and width stats */
    stats->stanullfrac = (float4) null_cnt / (float4) sample_rows;
    stats->stawidth = (int) (total_width / notnull_cnt);

    /* Estimate that non-null values are unique */
    stats->stadistinct = (float4) (-1.0 * (1.0 - stats->stanullfrac));

    /* Compute statistics for spatial dimension */
    spatial_compute_stats(stats, boxes, notnull_cnt, sample_rows, total_rows);

    /* Last argument is false to compute statistics for time dimension */
    span_compute_stats_generic(stats, periods, notnull_cnt, &slot_idx, false);
  }
  else if (null_cnt > 0)
  {
    /* We found only nulls; assume the column is entirely null */
    stats->stats_valid = true;
    stats->stanullfrac = 1.0;
    stats->stawidth = 0;       /* unknown */
    stats->stadistinct = 0.0;  /* unknown */
  }

  pfree(boxes); pfree(periods);
  return;
}

/*****************************************************************************/

PGDLLEXPORT Datum Spatialset_analyze(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_analyze);
/**
 * @brief Compute the statistics for spatial set columns
 */
Datum
Spatialset_analyze(PG_FUNCTION_ARGS)
{
  VacAttrStats *stats = (VacAttrStats *) PG_GETARG_POINTER(0);

  /* Ensure type has a STBox as a bounding box */
  assert(type_bboxtype(oid_meostype(stats->attrtypid)) == T_STBOX);

  /*
   * Call the standard typanalyze function. It may fail to find needed
   * operators, in which case we also can't do anything, so just fail.
   */
  if (! std_typanalyze(stats))
    PG_RETURN_BOOL(false);

  /* Set the callback function to compute statistics. */
  stats->compute_stats = spatialset_compute_stats;

  PG_RETURN_BOOL(true);
}

PGDLLEXPORT Datum Tspatial_analyze(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_analyze);
/**
 * @brief Compute the statistics for spatiotemporal columns
 */
Datum
Tspatial_analyze(PG_FUNCTION_ARGS)
{
  return temporal_analyze(fcinfo, &tspatial_compute_stats);
}

/*****************************************************************************
 * Statistics for spatiotemporal boxes
 *****************************************************************************/

/**
 * @brief Compute the statistics for columns of spatiotemporal boxes or of
 * temporal pointcloud boxes (callback function), as #tspatial_compute_stats
 * does for spatiotemporal columns
 * @details A dimension that a box of the sample lacks has no statistics
 */
static void
spatialbox_compute_stats(VacAttrStats *stats, AnalyzeAttrFetchFunc fetchfunc,
  int sample_rows, double total_rows)
{
  int notnull_cnt = 0;      /* # not null rows in the sample */
  int slot_idx = 2;         /* Starting slot for storing temporal statistics */
  bool hasx = true, hast = true;

  box_compute_stats_std(stats, fetchfunc, sample_rows, total_rows);

  Span *periods = palloc(sizeof(Span) * sample_rows);
  STBox *boxes = palloc(sizeof(STBox) * sample_rows);
  for (int i = 0; i < sample_rows; i++)
  {
    /* Get value and determine whether is null */
    bool is_null;
    Datum value = fetchfunc(stats, i, &is_null);
    /* Skip all NULLs. */
    if (is_null)
      continue;

    /* Remember the box and its period for further usage in histograms */
    STBox *box = &boxes[notnull_cnt];
#if POINTCLOUD
    if (oid_meostype(stats->attrtypid) == T_TPCBOX)
      tpcbox_set_stbox(DatumGetTpcboxP(value), box);
    else
#endif /* POINTCLOUD */
      memcpy(box, DatumGetSTboxP(value), sizeof(STBox));
    periods[notnull_cnt] = box->period;
    hasx = hasx && MEOS_FLAGS_GET_X(box->flags);
    hast = hast && MEOS_FLAGS_GET_T(box->flags);
    notnull_cnt++;

    /* Give backend a chance of interrupting us */
    analyze_delay_point();
  }

  if (notnull_cnt > 0)
  {
    if (hasx)
    {
      spatial_compute_stats(stats, boxes, notnull_cnt, sample_rows,
        total_rows);
      /* The other statistics are valid when the space has no histogram */
      stats->stats_valid = true;
    }
    if (hast)
      span_compute_stats_generic(stats, periods, notnull_cnt, &slot_idx,
        false);
  }
  pfree(boxes); pfree(periods);
  return;
}

PGDLLEXPORT Datum Stbox_analyze(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Stbox_analyze);
/**
 * @brief Compute the statistics for spatiotemporal box columns
 */
Datum
Stbox_analyze(PG_FUNCTION_ARGS)
{
  return box_analyze(fcinfo, &spatialbox_compute_stats);
}

/*****************************************************************************/
