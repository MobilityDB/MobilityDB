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
 * @brief PG wrappers for the tpcpatch lifted temporal type
 * @details Structural mirror of mobilitydb/src/pointcloud/tpcpoint.c. The
 * generic Temporal_* dispatch tables handle @c T_TPCPATCH via the base-type
 * wiring; this file holds the wrappers that need to know they are looking at
 * pcpatch data, among them the pcid and point count accessors.
 */

/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
#include <funcapi.h>
#include <access/htup_details.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_pointcloud.h>
#include "temporal/temporal.h"
#include "temporal/tsequence.h"
#include "temporal/tsequenceset.h"
#include "pointcloud/pcpatch.h"
#include "pointcloud/tpcbox.h"
#include "pg_geo/postgis.h"

/*****************************************************************************
 * Conversion to tgeometry
 *
 * The value-level answer — the multipoint of the positions a patch's points
 * occupy — lives in the MEOS function @c pcpatch_to_geom, which @c
 * tpcpatch_to_tgeometry lifts over time. The temporal spatial relationships
 * of the type reach the geometry engine through the cast this wrapper backs.
 *****************************************************************************/

PGDLLEXPORT Datum Tpcpatch_to_tgeometry(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_to_tgeometry);
/**
 * @ingroup mobilitydb_pointcloud_conversion
 * @brief Convert a tpcpatch into the temporal geometry of the multipoints its
 * patches occupy
 * @sqlfn tgeometry()
 */
Datum
Tpcpatch_to_tgeometry(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tpcpatch_to_tgeometry(temp);
  PG_FREE_IF_COPY(temp, 0);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

PGDLLEXPORT Datum Tpcpatch_to_tgeography(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_to_tgeography);
/**
 * @ingroup mobilitydb_pointcloud_conversion
 * @brief Convert a temporal point cloud patch into a temporal geography
 * @sqlfn tgeography()
 * @sqlop @p ::
 */
Datum
Tpcpatch_to_tgeography(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tpcpatch_to_tgeography(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Per-type accessors
 *****************************************************************************/

PGDLLEXPORT Datum Tpcpatch_pcid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_pcid);
/**
 * @ingroup mobilitydb_pointcloud_accessor
 * @brief Return the pgpointcloud schema id (pcid) of a tpcpatch
 * @sqlfn pcid()
 */
Datum
Tpcpatch_pcid(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  uint32_t result = tpcpatch_pcid(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_INT32((int32) result);
}

PGDLLEXPORT Datum Tpcpatch_start_num_points(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_start_num_points);
/**
 * @ingroup mobilitydb_pointcloud_accessor
 * @brief Return the number of points in the first instant's pcpatch
 * @sqlfn startNumPoints()
 */
Datum
Tpcpatch_start_num_points(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  uint32_t result = tpcpatch_start_num_points(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_INT32((int32) result);
}

PGDLLEXPORT Datum Tpcpatch_end_num_points(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_end_num_points);
/**
 * @ingroup mobilitydb_pointcloud_accessor
 * @brief Return the number of points in the last instant's pcpatch
 * @sqlfn endNumPoints()
 */
Datum
Tpcpatch_end_num_points(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  uint32_t result = tpcpatch_end_num_points(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_INT32((int32) result);
}

PGDLLEXPORT Datum Tpcpatch_num_points(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_num_points);
/**
 * @ingroup mobilitydb_pointcloud_accessor
 * @brief Return the total number of points across every instant's pcpatch in a
 * tpcpatch value
 * @sqlfn numPoints()
 */
Datum
Tpcpatch_num_points(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int64 result = tpcpatch_num_points(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_INT64(result);
}

PGDLLEXPORT Datum Tpcpatch_swath(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_swath);
/**
 * @ingroup mobilitydb_pointcloud_accessor
 * @brief Return the swath of a tpcpatch, the region of the plane its patches
 * sweep
 * @sqlfn swath()
 * @note The function is not strict, since the largest gap joined is optional
 */
Datum
Tpcpatch_swath(PG_FUNCTION_ARGS)
{
  if (PG_ARGISNULL(0))
    PG_RETURN_NULL();
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Interval *maxt = PG_ARGISNULL(1) ? NULL : PG_GETARG_INTERVAL_P(1);
  GSERIALIZED *result = tpcpatch_swath(temp, maxt);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * Per-point restrict by TPCBox (atTpcboxFine / minusTpcboxFine)
 *****************************************************************************/

PGDLLEXPORT Datum Tpcpatch_at_tpcbox_fine(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_at_tpcbox_fine);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Restrict a tpcpatch to only the points inside the supplied TPCBox
 * @details Per-point granularity: each surviving instant carries a
 *   freshly-built pcpatch containing only the points inside the box.
 *   Instants whose patches have zero points inside are dropped, an instant
 *   outside the period of the box having none.
 * @sqlfn atTpcboxFine()
 */
Datum
Tpcpatch_at_tpcbox_fine(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  TPCBox *box = PG_GETARG_TPCBOX_P(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tpcpatch_at_tpcbox_fine(temp, box, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

PGDLLEXPORT Datum Tpcpatch_minus_tpcbox_fine(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_minus_tpcbox_fine);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Restrict a tpcpatch to the points outside the supplied TPCBox
 * @details Mirror of atTpcboxFine; instants whose every point is inside
 *   the box are dropped.
 * @sqlfn minusTpcboxFine()
 */
Datum
Tpcpatch_minus_tpcbox_fine(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  TPCBox *box = PG_GETARG_TPCBOX_P(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tpcpatch_minus_tpcbox_fine(temp, box, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * Per-point restrict by geometry (atGeometry / minusGeometry on tpcpatch)
 *****************************************************************************/

PGDLLEXPORT Datum Tpcpatch_at_geometry(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_at_geometry);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Restrict a tpcpatch to only the points whose XY projection intersects
 * the supplied geometry
 * @sqlfn atGeometry()
 */
Datum
Tpcpatch_at_geometry(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(1);
  Temporal *result = tpcpatch_at_geometry(temp, gs);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(gs, 1);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

PGDLLEXPORT Datum Tpcpatch_minus_geometry(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_minus_geometry);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Restrict a tpcpatch to only the points whose XY projection does NOT
 * intersect the supplied geometry
 * @sqlfn minusGeometry()
 */
Datum
Tpcpatch_minus_geometry(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(1);
  Temporal *result = tpcpatch_minus_geometry(temp, gs);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(gs, 1);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * Spatial relationships — eIntersects / aIntersects(tpcpatch, geometry)
 *****************************************************************************/

PGDLLEXPORT Datum Eintersects_tpcpatch_geo(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Eintersects_tpcpatch_geo);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Return true iff at least one point in any of the tpcpatch's instants
 * intersects the geometry
 * @details Walks instants in order, short-circuiting on the first
 *   hit. No patch rebuild, no allocations beyond the temporary
 *   per-instant decompression.
 * @sqlfn eIntersects()
 */
Datum
Eintersects_tpcpatch_geo(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(1);
  bool result = eintersects_tpcpatch_geo(temp, gs);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(gs, 1);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Tpcpatch_at_tpcbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_at_tpcbox);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Restrict a tpcpatch to the patches whose extent overlaps the box
 * and whose timestamp falls in its period
 * @details Patch-level granularity: each surviving instant keeps its
 *   pcpatch payload verbatim. The X and Y extent is the PCBOUNDS header of
 *   the patch, and the Z extent, tested when the box has Z, the one its
 *   points state.
 * @sqlfn atTpcbox()
 */
Datum
Tpcpatch_at_tpcbox(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  TPCBox *box = PG_GETARG_TPCBOX_P(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tpcpatch_at_tpcbox(temp, box, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

PGDLLEXPORT Datum Tpcpatch_minus_tpcbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_minus_tpcbox);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Remove from a tpcpatch the instants whose patch passes the
 * extent-overlap + timestamp-in-period predicate
 * @sqlfn minusTpcbox()
 */
Datum
Tpcpatch_minus_tpcbox(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  TPCBox *box = PG_GETARG_TPCBOX_P(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tpcpatch_minus_tpcbox(temp, box, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result) PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

/*****************************************************************************
 * points(tpcpatch) — set-returning function emitting one row per
 * (timestamp, pcpoint) pair, as #tpcpatch_points returns them
 *****************************************************************************/

/**
 * @brief Points of a temporal point cloud patch kept across the calls of
 * #Tpcpatch_points
 */
typedef struct
{
  Pcpoint **points;     /**< Points */
  TimestampTz *times;   /**< Timestamp of each point */
} TpcpatchPointsState;

PGDLLEXPORT Datum Tpcpatch_points(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpcpatch_points);
/**
 * @ingroup mobilitydb_pointcloud_temp
 * @brief Set-returning function emitting one (timestamptz, pcpoint) row per
 * point per instant of a tpcpatch
 * @sqlfn points()
 */
Datum
Tpcpatch_points(PG_FUNCTION_ARGS)
{
  FuncCallContext *funcctx;

  if (SRF_IS_FIRSTCALL())
  {
    funcctx = SRF_FIRSTCALL_INIT();
    MemoryContext oldctx = MemoryContextSwitchTo(
      funcctx->multi_call_memory_ctx);
    Temporal *temp = PG_GETARG_TEMPORAL_P(0);
    TpcpatchPointsState *state = palloc0(sizeof(TpcpatchPointsState));
    int count;
    state->points = tpcpatch_points(temp, &state->times, &count);
    funcctx->user_fctx = state;
    funcctx->max_calls = count;
    get_call_result_type(fcinfo, 0, &funcctx->tuple_desc);
    BlessTupleDesc(funcctx->tuple_desc);
    MemoryContextSwitchTo(oldctx);
  }

  funcctx = SRF_PERCALL_SETUP();
  if (funcctx->call_cntr >= funcctx->max_calls)
    SRF_RETURN_DONE(funcctx);

  const TpcpatchPointsState *state = funcctx->user_fctx;
  Datum values[2] = {
    TimestampTzGetDatum(state->times[funcctx->call_cntr]),
    PointerGetDatum(state->points[funcctx->call_cntr]) };
  bool isnull[2] = { false, false };
  HeapTuple tuple = heap_form_tuple(funcctx->tuple_desc, values, isnull);
  SRF_RETURN_NEXT(funcctx, HeapTupleGetDatum(tuple));
}

/*****************************************************************************/
