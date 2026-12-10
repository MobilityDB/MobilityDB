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
 * @brief Bounding box functions for temporal types
 * @details The bounding box of temporal values are
 * - a `Span` for temporal Boolean and temporal text values
 * - a `TBox` for temporal integers and floats, where the *x* coordinate is for
 * the value dimension and the *t* coordinate is for the time dimension.
 * The following functions are defined: `overlaps`, `contains`, `contained`,
 * `same`, and `adjacent`.
 *
 * The functions consider as many dimensions as they are shared in both
 * arguments: only the value dimension, only the time dimension, or both
 * the value and the time dimensions.
 */

#include "temporal/temporal_boxops.h"

/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/span.h"
#include "temporal/tbox.h"
#include "temporal/temporal.h"
/* MobilityDB */
#include "pg_temporal/temporal.h"  /* temporal_slice */
#include "pg_temporal/type_util.h"

/*****************************************************************************
 * Boxes function
 *****************************************************************************/

PGDLLEXPORT Datum Temporal_spans(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_spans);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of spans from a temporal value
 * @sqlfn spans()
 */
Datum
Temporal_spans(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int count;
  Span *spans = temporal_spans(temp, &count);
  ArrayType *result = spanarr_to_array(spans, count);
  pfree(spans);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Tnumber_tboxes(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_tboxes);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of temporal boxes from a temporal number
 * @sqlfn tboxes()
 */
Datum
Tnumber_tboxes(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int count;
  TBox *boxes = tnumber_tboxes(temp, &count);
  ArrayType *result = tboxarr_to_array(boxes, count);
  pfree(boxes);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_ARRAYTYPE_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Temporal_split_n_spans(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_split_n_spans);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of N spans from the instants or segments of a
 * temporal value
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn splitNSpans()
 */
Datum
Temporal_split_n_spans(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  Span *spans = temporal_split_n_spans(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = spanarr_to_array(spans, count);
  pfree(spans);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Tnumber_split_n_tboxes(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_split_n_tboxes);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of N temporal boxes from the instants or segments of
 * a temporal number
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn splitNTboxes()
 */
Datum
Tnumber_split_n_tboxes(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  TBox *boxes = tnumber_split_n_tboxes(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = tboxarr_to_array(boxes, count);
  pfree(boxes);
  PG_RETURN_ARRAYTYPE_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Temporal_split_each_n_spans(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_split_each_n_spans);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of spans from the instants or segments of a
 * temporal value
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn splitEachNSpans()
 */
Datum
Temporal_split_each_n_spans(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  Span *spans = temporal_split_each_n_spans(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = spanarr_to_array(spans, count);
  pfree(spans);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Temporal_merge_n_spans(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_merge_n_spans);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of N time spans obtained by merging the boxes of the
 * elements of a temporal value, each time the consecutive pair whose union adds
 * the least size to theirs
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn mergeNSpans()
 */
Datum
Temporal_merge_n_spans(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  Span *spans = temporal_merge_n_spans(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = spanarr_to_array(spans, count);
  pfree(spans);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Temporal_merge_each_n_spans(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_merge_each_n_spans);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of time spans obtained by merging the boxes of the
 * elements of a temporal value, each time the consecutive pair whose union adds
 * the least size to theirs, until a box holds on average a given number of them
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn mergeEachNSpans()
 */
Datum
Temporal_merge_each_n_spans(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  Span *spans = temporal_merge_each_n_spans(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = spanarr_to_array(spans, count);
  pfree(spans);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Temporal_merge_query_spans(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_merge_query_spans);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of boxes obtained by merging the boxes of
 * the instants or segments of a temporal value into those a query of the width of
 * a query time span is expected to read least
 * @details The width of the query box are the extents of the query, its
 * position is not read, and a dimension it lacks restricts no query
 * @sqlfn mergeQuerySpans()
 */
Datum
Temporal_merge_query_spans(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Span *query = PG_GETARG_SPAN_P(1);
  int count;
  Span *spans = temporal_merge_query_spans(temp, query, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = spanarr_to_array(spans, count);
  pfree(spans);
  PG_RETURN_ARRAYTYPE_P(result);
}


PGDLLEXPORT Datum Tnumber_split_each_n_tboxes(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_split_each_n_tboxes);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of temporal boxes from the instants or segments of a
 * temporal number
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn splitEachNTboxes()
 */
Datum
Tnumber_split_each_n_tboxes(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  TBox *boxes = tnumber_split_each_n_tboxes(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = tboxarr_to_array(boxes, count);
  pfree(boxes);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Tnumber_merge_n_tboxes(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_merge_n_tboxes);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of N temporal boxes obtained by merging the boxes of
 * the elements of a temporal number, each time the consecutive pair whose union
 * adds the least size to theirs
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn mergeNTboxes()
 */
Datum
Tnumber_merge_n_tboxes(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  TBox *boxes = tnumber_merge_n_tboxes(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = tboxarr_to_array(boxes, count);
  pfree(boxes);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Tnumber_merge_each_n_tboxes(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_merge_each_n_tboxes);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of temporal boxes obtained by merging the boxes of the
 * elements of a temporal number, each time the consecutive pair whose union
 * adds the least size to theirs, until a box holds on average a given number of
 * them
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @sqlfn mergeEachNTboxes()
 */
Datum
Tnumber_merge_each_n_tboxes(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int max_count = PG_GETARG_INT32(1);
  int count;
  TBox *boxes = tnumber_merge_each_n_tboxes(temp, max_count, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = tboxarr_to_array(boxes, count);
  pfree(boxes);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Tnumber_merge_query_tboxes(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_merge_query_tboxes);
/**
 * @ingroup mobilitydb_temporal_bbox_split
 * @brief Return an array of boxes obtained by merging the boxes of
 * the instants or segments of a temporal number into those a query of the widths of
 * a query box is expected to read least
 * @details The widths of the query box are the extents of the query, its
 * position is not read, and a dimension it lacks restricts no query
 * @sqlfn mergeQueryTboxes()
 */
Datum
Tnumber_merge_query_tboxes(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  TBox *query = PG_GETARG_TBOX_P(1);
  int count;
  TBox *boxes = tnumber_merge_query_tboxes(temp, query, &count);
  PG_FREE_IF_COPY(temp, 0);
  ArrayType *result = tboxarr_to_array(boxes, count);
  pfree(boxes);
  PG_RETURN_ARRAYTYPE_P(result);
}


/* GENERATED-BOXOPS-BEGIN tstzspan — tools/codegen/inherited/generate.py from templates/boxops.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/boxtypes.yaml and re-run. */
/*****************************************************************************
 * Generic box functions
 *****************************************************************************/

/**
 * @brief Generic bounding box function for a timestamptz span set and a temporal value
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_tstzspanset_temporal(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const Span *))
{
  SpanSet *box = PG_GETARG_SPANSET_P(0);
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(1));
  bool result = boxop_temporal_tstzspanset(temp, box, func, INVERT);
  PG_FREE_IF_COPY(temp, 1);
  PG_FREE_IF_COPY(box, 0);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic bounding box function for a temporal value and a
 * timestamptz span set
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_temporal_tstzspanset(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const Span *))
{
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(0));
  SpanSet *box = PG_GETARG_SPANSET_P(1);
  bool result = boxop_temporal_tstzspanset(temp, box, func, INVERT_NO);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(box, 1);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic bounding box function for a timestamptz span and a temporal value
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_tstzspan_temporal(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const Span *))
{
  Span *box = PG_GETARG_SPAN_P(0);
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(1));
  bool result = boxop_temporal_tstzspan(temp, box, func, INVERT);
  PG_FREE_IF_COPY(temp, 1);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic bounding box function for a temporal value and a
 * timestamptz span
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_temporal_tstzspan(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const Span *))
{
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(0));
  Span *box = PG_GETARG_SPAN_P(1);
  bool result = boxop_temporal_tstzspan(temp, box, func, INVERT_NO);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic topological function for two temporal values
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_temporal_temporal(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const Span *))
{
  Temporal *temp1 = temporal_slice(PG_GETARG_DATUM(0));
  Temporal *temp2 = temporal_slice(PG_GETARG_DATUM(1));
  bool result = boxop_temporal_temporal(temp1, temp2, func);
  PG_FREE_IF_COPY(temp1, 0);
  PG_FREE_IF_COPY(temp2, 1);
  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * overlaps
 *****************************************************************************/

PGDLLEXPORT Datum Overlaps_tstzspanset_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tstzspanset_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span set and the timestamptz span set of a
 * temporal value overlap
 * @sqlfn spanOverlaps(), tboxOverlaps(), stboxOverlaps(), tpcboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_tstzspanset_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspanset_temporal(fcinfo, &overlaps_span_span);
}

PGDLLEXPORT Datum Overlaps_temporal_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_temporal_tstzspanset);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span set of a temporal value and
 * a timestamptz span set overlap
 * @sqlfn spanOverlaps(), tboxOverlaps(), stboxOverlaps(), tpcboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_temporal_tstzspanset(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspanset(fcinfo, &overlaps_span_span);
}

PGDLLEXPORT Datum Overlaps_tstzspan_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tstzspan_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span and the timestamptz span of a
 * temporal value overlap
 * @sqlfn spanOverlaps(), tboxOverlaps(), stboxOverlaps(), tpcboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_tstzspan_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspan_temporal(fcinfo, &overlaps_span_span);
}

PGDLLEXPORT Datum Overlaps_temporal_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_temporal_tstzspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span of a temporal value and
 * a timestamptz span overlap
 * @sqlfn spanOverlaps(), tboxOverlaps(), stboxOverlaps(), tpcboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_temporal_tstzspan(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspan(fcinfo, &overlaps_span_span);
}

PGDLLEXPORT Datum Overlaps_temporal_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_temporal_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz spans of two temporal values
 * overlap
 * @sqlfn spanOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_temporal_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_temporal(fcinfo, &overlaps_span_span);
}

/*****************************************************************************
 * contains
 *****************************************************************************/

PGDLLEXPORT Datum Contains_tstzspanset_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tstzspanset_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span set contains the one of a
 * temporal value
 * @sqlfn spanContains(), tboxContains(), stboxContains(), tpcboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_tstzspanset_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspanset_temporal(fcinfo, &contains_span_span);
}

PGDLLEXPORT Datum Contains_temporal_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_temporal_tstzspanset);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span set of a temporal value
 * contains a timestamptz span set
 * @sqlfn spanContains(), tboxContains(), stboxContains(), tpcboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_temporal_tstzspanset(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspanset(fcinfo, &contains_span_span);
}

PGDLLEXPORT Datum Contains_tstzspan_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tstzspan_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span contains the one of a
 * temporal value
 * @sqlfn spanContains(), tboxContains(), stboxContains(), tpcboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_tstzspan_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspan_temporal(fcinfo, &contains_span_span);
}

PGDLLEXPORT Datum Contains_temporal_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_temporal_tstzspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span of a temporal value
 * contains a timestamptz span
 * @sqlfn spanContains(), tboxContains(), stboxContains(), tpcboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_temporal_tstzspan(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspan(fcinfo, &contains_span_span);
}

PGDLLEXPORT Datum Contains_temporal_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_temporal_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span of the first temporal value
 * contains the one of the second temporal value
 * @sqlfn spanContains()
 * @sqlop @p @>
 */
inline Datum
Contains_temporal_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_temporal(fcinfo, &contains_span_span);
}

/*****************************************************************************
 * contained
 *****************************************************************************/

PGDLLEXPORT Datum Contained_tstzspanset_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tstzspanset_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span set is contained in the
 * timestamptz span set of a temporal value
 * @sqlfn spanContained(), tboxContained(), stboxContained(), tpcboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_tstzspanset_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspanset_temporal(fcinfo, &contained_span_span);
}

PGDLLEXPORT Datum Contained_temporal_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_temporal_tstzspanset);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span set of a temporal value is
 * contained in the timestamptz span set
 * @sqlfn spanContained(), tboxContained(), stboxContained(), tpcboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_temporal_tstzspanset(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspanset(fcinfo, &contained_span_span);
}

PGDLLEXPORT Datum Contained_tstzspan_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tstzspan_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span is contained in the
 * timestamptz span of a temporal value
 * @sqlfn spanContained(), tboxContained(), stboxContained(), tpcboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_tstzspan_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspan_temporal(fcinfo, &contained_span_span);
}

PGDLLEXPORT Datum Contained_temporal_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_temporal_tstzspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span of a temporal value is
 * contained in the timestamptz span
 * @sqlfn spanContained(), tboxContained(), stboxContained(), tpcboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_temporal_tstzspan(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspan(fcinfo, &contained_span_span);
}

PGDLLEXPORT Datum Contained_temporal_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_temporal_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span of the first temporal value
 * is contained in the one of the second temporal value
 * @sqlfn spanContained()
 * @sqlop @p <@
 */
inline Datum
Contained_temporal_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_temporal(fcinfo, &contained_span_span);
}

/*****************************************************************************
 * same
 *****************************************************************************/

PGDLLEXPORT Datum Same_tstzspanset_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tstzspanset_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span set and the timestamptz span set of a
 * temporal value are equal in the common dimensions
 * @sqlfn spanSame(), tboxSame(), stboxSame(), tpcboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_tstzspanset_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspanset_temporal(fcinfo, &same_span_span);
}

PGDLLEXPORT Datum Same_temporal_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_temporal_tstzspanset);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span set of a temporal value and
 * a timestamptz span set are equal in the common dimensions
 * @sqlfn spanSame(), tboxSame(), stboxSame(), tpcboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_temporal_tstzspanset(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspanset(fcinfo, &same_span_span);
}

PGDLLEXPORT Datum Same_tstzspan_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tstzspan_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span and the timestamptz span of a
 * temporal value are equal in the common dimensions
 * @sqlfn spanSame(), tboxSame(), stboxSame(), tpcboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_tstzspan_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspan_temporal(fcinfo, &same_span_span);
}

PGDLLEXPORT Datum Same_temporal_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_temporal_tstzspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span of a temporal value and
 * a timestamptz span are equal in the common dimensions
 * @sqlfn spanSame(), tboxSame(), stboxSame(), tpcboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_temporal_tstzspan(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspan(fcinfo, &same_span_span);
}

PGDLLEXPORT Datum Same_temporal_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_temporal_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz spans of two temporal values
 * are equal in the common dimensions
 * @sqlfn spanSame()
 * @sqlop @p ~=
 */
inline Datum
Same_temporal_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_temporal(fcinfo, &same_span_span);
}

/*****************************************************************************
 * adjacent
 *****************************************************************************/

PGDLLEXPORT Datum Adjacent_tstzspanset_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tstzspanset_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span set and the timestamptz span set of a
 * temporal value are adjacent
 * @sqlfn spanAdjacent(), tboxAdjacent(), stboxAdjacent(), tpcboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_tstzspanset_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspanset_temporal(fcinfo, &adjacent_span_span);
}

PGDLLEXPORT Datum Adjacent_temporal_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_temporal_tstzspanset);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span set of a temporal value
 * and a timestamptz span set are adjacent
 * @sqlfn spanAdjacent(), tboxAdjacent(), stboxAdjacent(), tpcboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_temporal_tstzspanset(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspanset(fcinfo, &adjacent_span_span);
}

PGDLLEXPORT Datum Adjacent_tstzspan_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tstzspan_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a timestamptz span and the timestamptz span of a
 * temporal value are adjacent
 * @sqlfn spanAdjacent(), tboxAdjacent(), stboxAdjacent(), tpcboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_tstzspan_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_tstzspan_temporal(fcinfo, &adjacent_span_span);
}

PGDLLEXPORT Datum Adjacent_temporal_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_temporal_tstzspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz span of a temporal value
 * and a timestamptz span are adjacent
 * @sqlfn spanAdjacent(), tboxAdjacent(), stboxAdjacent(), tpcboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_temporal_tstzspan(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_tstzspan(fcinfo, &adjacent_span_span);
}

PGDLLEXPORT Datum Adjacent_temporal_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_temporal_temporal);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the timestamptz spans of two temporal values
 * are adjacent
 * @sqlfn spanAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_temporal_temporal(PG_FUNCTION_ARGS)
{
  return Boxop_temporal_temporal(fcinfo, &adjacent_span_span);
}

/*****************************************************************************/
/* GENERATED-BOXOPS-END tstzspan */

/* GENERATED-BOXOPS-BEGIN tbox — tools/codegen/inherited/generate.py from templates/boxops.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/boxtypes.yaml and re-run. */
/*****************************************************************************
 * Generic box functions
 *****************************************************************************/

/**
 * @brief Generic bounding box function for a number span and a temporal number
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_numspan_tnumber(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const Span *))
{
  Span *box = PG_GETARG_SPAN_P(0);
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(1));
  bool result = boxop_tnumber_numspan(temp, box, func, INVERT);
  PG_FREE_IF_COPY(temp, 1);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic bounding box function for a temporal number and a
 * number span
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_tnumber_numspan(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const Span *))
{
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(0));
  Span *box = PG_GETARG_SPAN_P(1);
  bool result = boxop_tnumber_numspan(temp, box, func, INVERT_NO);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic bounding box function for a temporal box and a temporal number
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_tbox_tnumber(FunctionCallInfo fcinfo,
  bool (*func)(const TBox *, const TBox *))
{
  TBox *box = PG_GETARG_TBOX_P(0);
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(1));
  bool result = boxop_tnumber_tbox(temp, box, func, INVERT);
  PG_FREE_IF_COPY(temp, 1);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic bounding box function for a temporal number and a
 * temporal box
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_tnumber_tbox(FunctionCallInfo fcinfo,
  bool (*func)(const TBox *, const TBox *))
{
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(0));
  TBox *box = PG_GETARG_TBOX_P(1);
  bool result = boxop_tnumber_tbox(temp, box, func, INVERT_NO);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic topological function for two temporal numbers
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Bounding box function
 */
Datum
Boxop_tnumber_tnumber(FunctionCallInfo fcinfo,
  bool (*func)(const TBox *, const TBox *))
{
  Temporal *temp1 = temporal_slice(PG_GETARG_DATUM(0));
  Temporal *temp2 = temporal_slice(PG_GETARG_DATUM(1));
  bool result = boxop_tnumber_tnumber(temp1, temp2, func);
  PG_FREE_IF_COPY(temp1, 0);
  PG_FREE_IF_COPY(temp2, 1);
  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * overlaps
 *****************************************************************************/

PGDLLEXPORT Datum Overlaps_numspan_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_numspan_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a number span and the number span of a
 * temporal number overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_numspan_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_numspan_tnumber(fcinfo, &overlaps_span_span);
}

PGDLLEXPORT Datum Overlaps_tnumber_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tnumber_numspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the number span of a temporal number and
 * a number span overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_tnumber_numspan(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_numspan(fcinfo, &overlaps_span_span);
}

PGDLLEXPORT Datum Overlaps_tbox_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tbox_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a temporal box and the temporal box of a
 * temporal number overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_tbox_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tbox_tnumber(fcinfo, &overlaps_tbox_tbox);
}

PGDLLEXPORT Datum Overlaps_tnumber_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tnumber_tbox);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal box of a temporal number and
 * a temporal box overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_tnumber_tbox(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tbox(fcinfo, &overlaps_tbox_tbox);
}

PGDLLEXPORT Datum Overlaps_tnumber_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_tnumber_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal boxes of two temporal numbers
 * overlap
 * @sqlfn tboxOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_tnumber_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tnumber(fcinfo, &overlaps_tbox_tbox);
}

/*****************************************************************************
 * contains
 *****************************************************************************/

PGDLLEXPORT Datum Contains_numspan_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_numspan_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a number span contains the one of a
 * temporal number
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_numspan_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_numspan_tnumber(fcinfo, &contains_span_span);
}

PGDLLEXPORT Datum Contains_tnumber_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tnumber_numspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the number span of a temporal number
 * contains a number span
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_tnumber_numspan(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_numspan(fcinfo, &contains_span_span);
}

PGDLLEXPORT Datum Contains_tbox_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tbox_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a temporal box contains the one of a
 * temporal number
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_tbox_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tbox_tnumber(fcinfo, &contains_tbox_tbox);
}

PGDLLEXPORT Datum Contains_tnumber_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tnumber_tbox);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal box of a temporal number
 * contains a temporal box
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_tnumber_tbox(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tbox(fcinfo, &contains_tbox_tbox);
}

PGDLLEXPORT Datum Contains_tnumber_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_tnumber_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal box of the first temporal number
 * contains the one of the second temporal number
 * @sqlfn tboxContains()
 * @sqlop @p @>
 */
inline Datum
Contains_tnumber_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tnumber(fcinfo, &contains_tbox_tbox);
}

/*****************************************************************************
 * contained
 *****************************************************************************/

PGDLLEXPORT Datum Contained_numspan_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_numspan_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a number span is contained in the
 * number span of a temporal number
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_numspan_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_numspan_tnumber(fcinfo, &contained_span_span);
}

PGDLLEXPORT Datum Contained_tnumber_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tnumber_numspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the number span of a temporal number is
 * contained in the number span
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_tnumber_numspan(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_numspan(fcinfo, &contained_span_span);
}

PGDLLEXPORT Datum Contained_tbox_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tbox_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a temporal box is contained in the
 * temporal box of a temporal number
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_tbox_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tbox_tnumber(fcinfo, &contained_tbox_tbox);
}

PGDLLEXPORT Datum Contained_tnumber_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tnumber_tbox);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal box of a temporal number is
 * contained in the temporal box
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_tnumber_tbox(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tbox(fcinfo, &contained_tbox_tbox);
}

PGDLLEXPORT Datum Contained_tnumber_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_tnumber_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal box of the first temporal number
 * is contained in the one of the second temporal number
 * @sqlfn tboxContained()
 * @sqlop @p <@
 */
inline Datum
Contained_tnumber_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tnumber(fcinfo, &contained_tbox_tbox);
}

/*****************************************************************************
 * same
 *****************************************************************************/

PGDLLEXPORT Datum Same_numspan_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_numspan_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a number span and the number span of a
 * temporal number are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_numspan_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_numspan_tnumber(fcinfo, &same_span_span);
}

PGDLLEXPORT Datum Same_tnumber_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tnumber_numspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the number span of a temporal number and
 * a number span are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_tnumber_numspan(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_numspan(fcinfo, &same_span_span);
}

PGDLLEXPORT Datum Same_tbox_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tbox_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a temporal box and the temporal box of a
 * temporal number are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_tbox_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tbox_tnumber(fcinfo, &same_tbox_tbox);
}

PGDLLEXPORT Datum Same_tnumber_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tnumber_tbox);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal box of a temporal number and
 * a temporal box are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_tnumber_tbox(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tbox(fcinfo, &same_tbox_tbox);
}

PGDLLEXPORT Datum Same_tnumber_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Same_tnumber_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal boxes of two temporal numbers
 * are equal in the common dimensions
 * @sqlfn tboxSame()
 * @sqlop @p ~=
 */
inline Datum
Same_tnumber_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tnumber(fcinfo, &same_tbox_tbox);
}

/*****************************************************************************
 * adjacent
 *****************************************************************************/

PGDLLEXPORT Datum Adjacent_numspan_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_numspan_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a number span and the number span of a
 * temporal number are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_numspan_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_numspan_tnumber(fcinfo, &adjacent_span_span);
}

PGDLLEXPORT Datum Adjacent_tnumber_numspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tnumber_numspan);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the number span of a temporal number
 * and a number span are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_tnumber_numspan(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_numspan(fcinfo, &adjacent_span_span);
}

PGDLLEXPORT Datum Adjacent_tbox_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tbox_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if a temporal box and the temporal box of a
 * temporal number are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_tbox_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tbox_tnumber(fcinfo, &adjacent_tbox_tbox);
}

PGDLLEXPORT Datum Adjacent_tnumber_tbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tnumber_tbox);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal box of a temporal number
 * and a temporal box are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_tnumber_tbox(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tbox(fcinfo, &adjacent_tbox_tbox);
}

PGDLLEXPORT Datum Adjacent_tnumber_tnumber(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_tnumber_tnumber);
/**
 * @ingroup mobilitydb_temporal_bbox_topo
 * @brief Return true if the temporal boxes of two temporal numbers
 * are adjacent
 * @sqlfn tboxAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_tnumber_tnumber(PG_FUNCTION_ARGS)
{
  return Boxop_tnumber_tnumber(fcinfo, &adjacent_tbox_tbox);
}

/*****************************************************************************/
/* GENERATED-BOXOPS-END tbox */

/*****************************************************************************
 * Distance of a timestamptz span or span set and the time span of a value
 *****************************************************************************/

PGDLLEXPORT Datum Distance_tstzspan_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_tstzspan_temporal);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between a timestamptz span and the time span of a temporal value
 * @sqlfn spanDistance()
 */
Datum
Distance_tstzspan_temporal(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  Interval *result = distance_tstzspan_temporal(s, temp);
  PG_FREE_IF_COPY(s, 0);
  PG_FREE_IF_COPY(temp, 1);
  PG_RETURN_INTERVAL_P(result);
}

PGDLLEXPORT Datum Distance_temporal_tstzspan(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_temporal_tstzspan);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between the time span of a temporal value and a timestamptz span, the twin of
 * #Distance_tstzspan_temporal
 * @sqlfn spanDistance()
 */
Datum
Distance_temporal_tstzspan(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  Interval *result = distance_tstzspan_temporal(s, temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(s, 1);
  PG_RETURN_INTERVAL_P(result);
}

PGDLLEXPORT Datum Distance_tstzspanset_temporal(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_tstzspanset_temporal);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between a timestamptz span set and the time span of a temporal value
 * @sqlfn spansetDistance()
 */
Datum
Distance_tstzspanset_temporal(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  Interval *result = distance_tstzspanset_temporal(ss, temp);
  PG_FREE_IF_COPY(ss, 0);
  PG_FREE_IF_COPY(temp, 1);
  PG_RETURN_INTERVAL_P(result);
}

PGDLLEXPORT Datum Distance_temporal_tstzspanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_temporal_tstzspanset);
/**
 * @ingroup mobilitydb_temporal_dist
 * @brief Return the distance between the time span of a temporal value and a timestamptz span set, the twin of
 * #Distance_tstzspanset_temporal
 * @sqlfn spansetDistance()
 */
Datum
Distance_temporal_tstzspanset(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  Interval *result = distance_tstzspanset_temporal(ss, temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(ss, 1);
  PG_RETURN_INTERVAL_P(result);
}

/*****************************************************************************/
