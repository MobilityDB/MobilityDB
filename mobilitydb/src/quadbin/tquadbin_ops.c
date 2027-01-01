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
 * @brief PG V1 wrappers for the lifted temporal `tquadbin` cell operations
 * @details The shared DGGS operations (resolution, validity, parent, centroid
 * point, boundary, area) route through the generic `tcellindex_*`
 * entry points, which dispatch to the `quadbin_cellops` descriptor.
 * The quadbin-unique quadkey lift calls the typed
 * `tquadbin_cell_to_quadkey` directly because the quadkey string has
 * no DGGS analogue and is not part of the descriptor.
 */

/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
#include <access/htup_details.h>
#include <funcapi.h>
/* MEOS */
#include <meos.h>
#include <meos_quadbin.h>
#include "temporal/temporal.h"
#include "temporal/tcellindex.h"
#include "quadbin/tquadbin.h"
#include "geo/stbox.h"
/* MobilityDB */
#include "pg_temporal/temporal.h"

/*****************************************************************************
 * Resolution + validity
 *****************************************************************************/

PGDLLEXPORT Datum Tquadbin_get_resolution(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_get_resolution);
/**
 * @ingroup mobilitydb_quadbin_accessor
 * @brief Return the temporal resolution (zoom level) of a temporal
 * quadbin cell
 * @sqlfn getResolution()
 */
Datum
Tquadbin_get_resolution(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_get_resolution(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tquadbin_is_valid_cell(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_is_valid_cell);
/**
 * @ingroup mobilitydb_quadbin_accessor
 * @brief Return the temporal validity of a temporal quadbin cell
 * @sqlfn isValidCell()
 */
Datum
Tquadbin_is_valid_cell(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_is_valid_cell(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Hierarchy
 *****************************************************************************/

PGDLLEXPORT Datum Tquadbin_cell_to_parent(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_cell_to_parent);
/**
 * @ingroup mobilitydb_quadbin_hierarchy
 * @brief Return the temporal parent cell at the given coarser resolution
 * @sqlfn cellToParent()
 */
Datum
Tquadbin_cell_to_parent(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32 resolution = PG_GETARG_INT32(1);
  Temporal *result = tcellindex_cell_to_parent(temp, resolution);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Centroid point / boundary (planar lon/lat, SRID 4326)
 *****************************************************************************/

PGDLLEXPORT Datum Tquadbin_cell_to_point(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_cell_to_point);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Return the per-instant cell centroid as a temporal point
 * @sqlfn cellToPoint()
 */
Datum
Tquadbin_cell_to_point(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_cell_to_point(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tquadbin_to_tgeogpoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_to_tgeogpoint);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Convert a temporal quadbin cell into the temporal geography point of its centre
 * @sqlfn tgeogpoint()
 * @sqlop @p ::
 */
Datum
Tquadbin_to_tgeogpoint(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tquadbin_to_tgeogpoint(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tquadbin_to_tgeography(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_to_tgeography);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Convert a temporal quadbin cell into the temporal geography of its polygon
 * @sqlfn tgeography()
 * @sqlop @p ::
 */
Datum
Tquadbin_to_tgeography(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tquadbin_to_tgeography(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tquadbin_cell_to_boundary(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_cell_to_boundary);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Return the per-instant square cell boundary as a temporal
 * geometry
 * @sqlfn cellToBoundary()
 */
Datum
Tquadbin_cell_to_boundary(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_cell_to_boundary(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Area
 *****************************************************************************/

PGDLLEXPORT Datum Tquadbin_cell_area(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_cell_area);
/**
 * @ingroup mobilitydb_quadbin_accessor
 * @brief Return the per-instant cell area (square metres) as a temporal
 * float
 * @sqlfn cellArea()
 */
Datum
Tquadbin_cell_area(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tcellindex_cell_area(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Quadkey conversion (quadbin-unique, no H3 analogue)
 *****************************************************************************/

PGDLLEXPORT Datum Tquadbin_cell_to_quadkey(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_cell_to_quadkey);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Return the per-instant base-4 slippy-tile quadkey string as a
 * temporal text
 * @sqlfn tquadbinCellToQuadkey()
 */
Datum
Tquadbin_cell_to_quadkey(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tquadbin_cell_to_quadkey(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Grid distance, also the procedure behind the `<->` operator
 *****************************************************************************/

PGDLLEXPORT Datum Tquadbin_grid_distance(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_grid_distance);
/**
 * @ingroup mobilitydb_quadbin_traversal
 * @brief Return the temporal grid distance of two temporal quadbin cells
 * @details As #Th3index_grid_distance is for H3 cells
 * @sqlfn tGridDistance()
 * @sqlop @p <->
 */
Datum
Tquadbin_grid_distance(PG_FUNCTION_ARGS)
{
  Temporal *origin = PG_GETARG_TEMPORAL_P(0);
  Temporal *dest = PG_GETARG_TEMPORAL_P(1);
  Temporal *result = tquadbin_grid_distance(origin, dest);
  PG_FREE_IF_COPY(origin, 0);
  PG_FREE_IF_COPY(dest, 1);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Conversion from a temporal point
 *****************************************************************************/

PGDLLEXPORT Datum Tgeogpoint_to_tquadbin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeogpoint_to_tquadbin);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Return the temporal quadbin cell of a temporal geodetic point at the
 * given resolution
 * @sqlfn tquadbin()
 */
Datum
Tgeogpoint_to_tquadbin(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32 resolution = PG_GETARG_INT32(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tgeogpoint_to_tquadbin(temp, resolution, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeompoint_to_tquadbin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeompoint_to_tquadbin);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Return the temporal quadbin cell of a temporal planar point at the
 * given resolution (SRID must be 4326)
 * @sqlfn tquadbin()
 */
Datum
Tgeompoint_to_tquadbin(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32 resolution = PG_GETARG_INT32(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tgeompoint_to_tquadbin(temp, resolution, border_inc);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Split
 *****************************************************************************/

/**
 * @brief State of a quadbin split, holding the cell and the fragment of every
 * row it has left to return
 */
typedef struct
{
  bool done;          /**< True when every row is returned */
  int i;              /**< Index of the next row */
  int count;          /**< Number of rows */
  Datum *cells;       /**< Cell of each fragment */
  Temporal **frags;   /**< Fragment of each cell */
} QuadbinSplitState;

/**
 * @brief Return the fragments of a temporal point split by the quadbin cells
 * it crosses, and the cell of each
 * @details The cells come as the datums the rows carry, from the internal
 * function, as #Tnumber_value_time_split_common takes its bins
 */
static Datum
Tpoint_quadbin_split_ext(FunctionCallInfo fcinfo)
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
    int32 resolution = PG_GETARG_INT32(1);
    bool border_inc = PG_GETARG_BOOL(2);
    /* Create function state */
    QuadbinSplitState *state = palloc0(sizeof(QuadbinSplitState));
    state->frags = tpoint_quadbin_split(temp, resolution, border_inc,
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
  QuadbinSplitState *state = funcctx->user_fctx;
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

PGDLLEXPORT Datum Tgeompoint_quadbin_split(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeompoint_quadbin_split);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Return the fragments of a temporal planar point split by the quadbin
 * cells it crosses at the given resolution, and the cell of each
 * @sqlfn quadbinSplit()
 */
Datum
Tgeompoint_quadbin_split(PG_FUNCTION_ARGS)
{
  return Tpoint_quadbin_split_ext(fcinfo);
}

PGDLLEXPORT Datum Tgeogpoint_quadbin_split(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeogpoint_quadbin_split);
/**
 * @ingroup mobilitydb_quadbin_conversion
 * @brief Return the fragments of a temporal geodetic point split by the
 * quadbin cells it crosses at the given resolution, and the cell of each
 * @sqlfn quadbinSplit()
 */
Datum
Tgeogpoint_quadbin_split(PG_FUNCTION_ARGS)
{
  return Tpoint_quadbin_split_ext(fcinfo);
}

/*****************************************************************************
 * Restriction to a box
 *****************************************************************************/

/**
 * @brief Return a temporal QUADBIN cell restricted to (the complement of) a
 * spatiotemporal box, as #Tpose_restrict_stbox restricts a temporal pose
 */
static Datum
Tquadbin_restrict_stbox(FunctionCallInfo fcinfo, bool atfunc)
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

PGDLLEXPORT Datum Tquadbin_at_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_at_stbox);
/**
 * @ingroup mobilitydb_quadbin_restrict
 * @brief Return a temporal QUADBIN cell restricted to a spatiotemporal box,
 * the times at which its tile shares a point with the box
 * @sqlfn atStbox()
 */
inline Datum
Tquadbin_at_stbox(PG_FUNCTION_ARGS)
{
  return Tquadbin_restrict_stbox(fcinfo, REST_AT);
}

PGDLLEXPORT Datum Tquadbin_minus_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tquadbin_minus_stbox);
/**
 * @ingroup mobilitydb_quadbin_restrict
 * @brief Return a temporal QUADBIN cell restricted to the complement of a
 * spatiotemporal box, the times at which its tile shares no point with the
 * box
 * @sqlfn minusStbox()
 */
inline Datum
Tquadbin_minus_stbox(PG_FUNCTION_ARGS)
{
  return Tquadbin_restrict_stbox(fcinfo, REST_MINUS);
}

/*****************************************************************************/
