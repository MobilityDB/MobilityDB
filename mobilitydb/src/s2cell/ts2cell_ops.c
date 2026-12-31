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
 * @brief PG V1 wrappers for the temporal `ts2cell` cell operations
 * @details Each wrapper delegates to the generic cell-index entry point in
 * `meos_cellindex.h`, which reads the `s2_cellops` descriptor
 * (`meos/src/s2cell/ts2cell_ops.c`) to reach the S2 kernel. The six
 * operations every DGGS shares are wrapped here under the names the
 * descriptor fixes; the token is S2's own and has no H3 or QUADBIN
 * analogue.
 *
 * A cell is a region of the WGS84 sphere, so the centre is a
 * `tgeogpoint` and the boundary a temporal geography, both in SRID
 * 4326, where the Web-Mercator `tquadbin` answers planar ones. The
 * family declares no SRID surface: its reference system is fixed by
 * the S2 specification rather than carried by a value.
 */

/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
#include <access/htup_details.h>
#include <funcapi.h>
/* MEOS */
#include <meos.h>
#include <meos_cellindex.h>
#include <meos_s2cell.h>
#include "temporal/temporal.h"
#include "temporal/tcellindex.h"
#include "s2cell/ts2cell.h"
#include "geo/stbox.h"
/* MobilityDB */
#include "pg_temporal/temporal.h"

PGDLLEXPORT Datum Ts2cell_get_resolution(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_get_resolution);
/**
 * @ingroup mobilitydb_s2cell_accessor
 * @brief Return the resolution (level) of each cell of a temporal S2 value
 * @sqlfn getResolution()
 */
Datum
Ts2cell_get_resolution(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_get_resolution(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_is_valid_cell(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_is_valid_cell);
/**
 * @ingroup mobilitydb_s2cell_accessor
 * @brief Return true for each cell of a temporal S2 value that encodes a
 * valid cell
 * @sqlfn isValidCell()
 */
Datum
Ts2cell_is_valid_cell(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_is_valid_cell(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_cell_to_parent(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_cell_to_parent);
/**
 * @ingroup mobilitydb_s2cell_hierarchy
 * @brief Return the ancestor at the given coarser level of each cell of a
 * temporal S2 value
 * @sqlfn cellToParent()
 */
Datum
Ts2cell_cell_to_parent(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32 resolution = PG_GETARG_INT32(1);
  Temporal *result = tcellindex_cell_to_parent(temp, resolution);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_cell_to_point(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_cell_to_point);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Return the centre of each cell of a temporal S2 value as a
 * temporal geodetic point
 * @sqlfn cellToPoint()
 */
Datum
Ts2cell_cell_to_point(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_cell_to_point(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_to_tgeompoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_to_tgeompoint);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Convert a temporal S2 cell into the temporal geometry point of its centre
 * @sqlfn tgeompoint()
 * @sqlop @p ::
 */
Datum
Ts2cell_to_tgeompoint(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = ts2cell_to_tgeompoint(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_to_tgeometry(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_to_tgeometry);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Convert a temporal S2 cell into the temporal geometry of its polygon
 * @sqlfn tgeometry()
 * @sqlop @p ::
 */
Datum
Ts2cell_to_tgeometry(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = ts2cell_to_tgeometry(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_cell_to_boundary(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_cell_to_boundary);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Return the boundary of each cell of a temporal S2 value as a
 * temporal geography
 * @sqlfn cellToBoundary()
 */
Datum
Ts2cell_cell_to_boundary(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_cell_to_boundary(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_cell_area(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_cell_area);
/**
 * @ingroup mobilitydb_s2cell_accessor
 * @brief Return the area in square metres of each cell of a temporal S2
 * value
 * @sqlfn cellArea()
 */
Datum
Ts2cell_cell_area(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_cell_area(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_cell_to_token(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_cell_to_token);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Return the token of each cell of a temporal S2 value as a
 * temporal text
 * @sqlfn ts2CellToToken()
 */
Datum
Ts2cell_cell_to_token(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = ts2cell_cell_to_token(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Grid distance, also the procedure behind the `<->` operator
 *****************************************************************************/

PGDLLEXPORT Datum Ts2cell_grid_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_grid_distance);
/**
 * @ingroup mobilitydb_s2cell_traversal
 * @brief Return the temporal grid distance of two temporal S2 cells
 * @details As #Th3index_grid_distance is for H3 cells
 * @sqlfn tGridDistance()
 * @sqlop @p <->
 */
Datum
Ts2cell_grid_distance(PG_FUNCTION_ARGS)
{
  Temporal *origin = PG_GETARG_TEMPORAL_P(0);
  Temporal *dest = PG_GETARG_TEMPORAL_P(1);
  Temporal *result = ts2cell_grid_distance(origin, dest);
  PG_FREE_IF_COPY(origin, 0);
  PG_FREE_IF_COPY(dest, 1);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Conversion from a temporal point
 *****************************************************************************/

PGDLLEXPORT Datum Tgeogpoint_to_ts2cell(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeogpoint_to_ts2cell);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Return the temporal S2 cell of a temporal geodetic point at the
 * given level
 * @sqlfn ts2cell()
 */
Datum
Tgeogpoint_to_ts2cell(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32 level = PG_GETARG_INT32(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tgeogpoint_to_ts2cell(temp, level, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeompoint_to_ts2cell(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeompoint_to_ts2cell);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Return the temporal S2 cell of a temporal planar point at the given
 * level (SRID must be 4326)
 * @sqlfn ts2cell()
 */
Datum
Tgeompoint_to_ts2cell(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32 level = PG_GETARG_INT32(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tgeompoint_to_ts2cell(temp, level, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Split
 *****************************************************************************/

/**
 * @brief State of an S2 split, holding the cell and the fragment of every row
 * it has left to return
 */
typedef struct
{
  bool done;          /**< True when every row is returned */
  int i;              /**< Index of the next row */
  int count;          /**< Number of rows */
  Datum *cells;       /**< Cell of each fragment */
  Temporal **frags;   /**< Fragment of each cell */
} S2cellSplitState;

/**
 * @brief Return the fragments of a temporal point split by the S2 cells it
 * crosses, and the cell of each
 * @details The cells come as the datums the rows carry, from the internal
 * function, as #Tnumber_value_time_split_common takes its bins
 */
static Datum
Tpoint_s2cell_split_ext(FunctionCallInfo fcinfo)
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
    Temporal *temp = PG_GETARG_TEMPORAL_P(0);
    int32 level = PG_GETARG_INT32(1);
    bool border_inc = PG_GETARG_BOOL(2);
    /* Create function state */
    S2cellSplitState *state = palloc0(sizeof(S2cellSplitState));
    state->frags = tpoint_s2cell_split(temp, level, border_inc,
      &state->cells, &state->count);
    state->done = (state->count == 0);
    funcctx->user_fctx = state;
    /* Build a tuple description for the function output */
    get_call_result_type(fcinfo, 0, &funcctx->tuple_desc);
    BlessTupleDesc(funcctx->tuple_desc);
    MemoryContextSwitchTo(oldcontext);
  }

  /* Stuff done on every call of the function */
  funcctx = SRF_PERCALL_SETUP();
  /* Get state */
  S2cellSplitState *state = funcctx->user_fctx;
  /* Stop when every row is returned */
  if (state->done)
  {
    /* Switch to memory context appropriate for multiple function calls */
    MemoryContext oldcontext =
      MemoryContextSwitchTo(funcctx->multi_call_memory_ctx);
    if (state->frags)
      pfree(state->frags);
    if (state->cells)
      pfree(state->cells);
    pfree(state);
    MemoryContextSwitchTo(oldcontext);
    SRF_RETURN_DONE(funcctx);
  }

  /* Get the cell and its fragment */
  Datum values[2]; /* used to construct the composite return value */
  values[0] = state->cells[state->i];
  values[1] = PointerGetDatum(state->frags[state->i]);
  /* Advance state */
  if (++state->i == state->count)
    state->done = true;
  /* Form tuple and return */
  bool isnull[2] = {0,0}; /* needed to say no value is null */
  HeapTuple tuple = heap_form_tuple(funcctx->tuple_desc, values, isnull);
  Datum result = HeapTupleGetDatum(tuple);
  SRF_RETURN_NEXT(funcctx, result);
}

PGDLLEXPORT Datum Tgeompoint_s2cell_split(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeompoint_s2cell_split);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Return the fragments of a temporal planar point split by the S2
 * cells it crosses at the given level, and the cell of each
 * @sqlfn s2Split()
 */
Datum
Tgeompoint_s2cell_split(PG_FUNCTION_ARGS)
{
  return Tpoint_s2cell_split_ext(fcinfo);
}

PGDLLEXPORT Datum Tgeogpoint_s2cell_split(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeogpoint_s2cell_split);
/**
 * @ingroup mobilitydb_s2cell_conversion
 * @brief Return the fragments of a temporal geodetic point split by the S2
 * cells it crosses at the given level, and the cell of each
 * @sqlfn s2Split()
 */
Datum
Tgeogpoint_s2cell_split(PG_FUNCTION_ARGS)
{
  return Tpoint_s2cell_split_ext(fcinfo);
}

/*****************************************************************************/

/*****************************************************************************
 * Restriction to a box
 *****************************************************************************/

/**
 * @brief Return a temporal S2 cell restricted to (the complement of) a
 * spatiotemporal box, as #Th3index_restrict_stbox restricts a temporal H3
 * cell
 */
static Datum
Ts2cell_restrict_stbox(FunctionCallInfo fcinfo, bool atfunc)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  STBox *box = PG_GETARG_STBOX_P(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tcellindex_restrict_stbox(temp, box, border_inc, atfunc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Ts2cell_at_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_at_stbox);
/**
 * @ingroup mobilitydb_s2cell_restrict
 * @brief Return a temporal S2 cell restricted to a geodetic box, the times at
 * which its cell shares a position with the box
 * @sqlfn atStbox()
 */
inline Datum
Ts2cell_at_stbox(PG_FUNCTION_ARGS)
{
  return Ts2cell_restrict_stbox(fcinfo, REST_AT);
}

PGDLLEXPORT Datum Ts2cell_minus_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Ts2cell_minus_stbox);
/**
 * @ingroup mobilitydb_s2cell_restrict
 * @brief Return a temporal S2 cell restricted to the complement of a geodetic
 * box, the times at which its cell shares no position with the box
 * @sqlfn minusStbox()
 */
inline Datum
Ts2cell_minus_stbox(PG_FUNCTION_ARGS)
{
  return Ts2cell_restrict_stbox(fcinfo, REST_MINUS);
}

/*****************************************************************************/
