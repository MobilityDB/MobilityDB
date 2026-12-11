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
 * @brief Operators for span set types
 */

/* PostgreSQL */
#include <postgres.h>
#include <fmgr.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/temporal.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/spanset.h"
#include "pg_temporal/temporal.h"

/*****************************************************************************
 * Boolean operators
 *****************************************************************************/

/**
 * @brief Generic function for set operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Boolop_base_spanset(FunctionCallInfo fcinfo,
  bool (*func)(Datum, const SpanSet *))
{
  Datum value = PG_GETARG_ANYDATUM(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  bool result = func(value, ss);
  DATUM_FREE_IF_COPY(value, ss->basetype, 0);
  PG_FREE_IF_COPY(ss, 1);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic function for boolean operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Boolop_spanset_base(FunctionCallInfo fcinfo,
  bool (*func)(const SpanSet *, Datum))
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Datum value = PG_GETARG_ANYDATUM(1);
  bool result = func(ss, value);
  DATUM_FREE_IF_COPY(value, ss->basetype, 1);
  PG_FREE_IF_COPY(ss, 0);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic function for boolean operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Boolop_span_spanset(FunctionCallInfo fcinfo,
  bool (*func)(const Span *, const SpanSet *))
{
  Span *s = PG_GETARG_SPAN_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  bool result = func(s, ss);
  PG_FREE_IF_COPY(ss, 1);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic function for boolean operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Boolop_spanset_span(FunctionCallInfo fcinfo,
  bool (*func)(const SpanSet *, const Span *))
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  bool result = func(ss, s);
  PG_FREE_IF_COPY(ss, 0);
  PG_RETURN_BOOL(result);
}

/**
 * @brief Generic function for boolean operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Boolop_spanset_spanset(FunctionCallInfo fcinfo,
  bool (*func)(const SpanSet *, const SpanSet *))
{
  SpanSet *ss1 = PG_GETARG_SPANSET_P(0);
  SpanSet *ss2 = PG_GETARG_SPANSET_P(1);
  bool result = func(ss1, ss2);
  PG_FREE_IF_COPY(ss1, 0);
  PG_FREE_IF_COPY(ss2, 1);
  PG_RETURN_BOOL(result);
}

/*****************************************************************************
 * Contains
 *****************************************************************************/

PGDLLEXPORT Datum Contains_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_spanset_value);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span contains a value
 * @sqlfn spansetContains()
 * @sqlop @p @>
 */
inline Datum
Contains_spanset_value(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_base(fcinfo, &contains_spanset_value);
}

PGDLLEXPORT Datum Contains_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_spanset_span);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span set contains a span
 * @sqlfn spansetContains()
 * @sqlop @p @>
 */
inline Datum
Contains_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &contains_spanset_span);
}

PGDLLEXPORT Datum Contains_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_span_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span contains a span set
 * @sqlfn spanContains()
 * @sqlop @p @>
 */
inline Datum
Contains_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &contains_span_spanset);
}

PGDLLEXPORT Datum Contains_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contains_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if the first span set contains the second one
 * @sqlfn spansetContains()
 * @sqlop @p @>
 */
inline Datum
Contains_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &contains_spanset_spanset);
}

/*****************************************************************************
 * Contained
 *****************************************************************************/

PGDLLEXPORT Datum Contained_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_value_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a value is contained in a span set
 * @sqlfn spansetContained()
 * @sqlop @p <@
 */
inline Datum
Contained_value_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_base_spanset(fcinfo, &contained_value_spanset);
}

PGDLLEXPORT Datum Contained_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_span_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span is contained in a span set
 * @sqlfn spanContained()
 * @sqlop @p <@
 */
inline Datum
Contained_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &contained_span_spanset);
}

PGDLLEXPORT Datum Contained_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_spanset_span);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span set is contained in a span
 * @sqlfn spansetContained()
 * @sqlop @p <@
 */
inline Datum
Contained_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &contained_spanset_span);
}

PGDLLEXPORT Datum Contained_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Contained_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if the first span set is contained in the second one
 * @sqlfn spansetContained()
 * @sqlop @p <@
 */
inline Datum
Contained_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &contained_spanset_spanset);
}

/*****************************************************************************
 * Overlaps
 *****************************************************************************/

PGDLLEXPORT Datum Overlaps_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_span_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span and a span set overlap
 * @sqlfn spanOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &overlaps_span_spanset);
}

PGDLLEXPORT Datum Overlaps_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_spanset_span);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span set and a span overlap
 * @sqlfn spansetOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &overlaps_spanset_span);
}

PGDLLEXPORT Datum Overlaps_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overlaps_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if two span sets overlap
 * @sqlfn spansetOverlaps()
 * @sqlop @p &&
 */
inline Datum
Overlaps_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &overlaps_spanset_spanset);
}

/*****************************************************************************
 * Adjacent to (but not overlapping)
 *****************************************************************************/

PGDLLEXPORT Datum Adjacent_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_value_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a value and a span set are adjacent
 * @sqlfn spansetAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_value_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_base_spanset(fcinfo, &adjacent_value_spanset);
}

PGDLLEXPORT Datum Adjacent_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_spanset_value);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span set and a value are adjacent
 * @sqlfn spansetAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_spanset_value(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_base(fcinfo, &adjacent_spanset_value);
}

PGDLLEXPORT Datum Adjacent_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_span_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span and a span set are adjacent
 * @sqlfn spanAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &adjacent_span_spanset);
}

PGDLLEXPORT Datum Adjacent_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_spanset_span);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if a span set and a span are adjacent
 * @sqlfn spansetAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &adjacent_spanset_span);
}

PGDLLEXPORT Datum Adjacent_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Adjacent_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_topo
 * @brief Return true if two span sets are adjacent
 * @sqlfn spansetAdjacent()
 * @sqlop @p -|-
 */
inline Datum
Adjacent_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &adjacent_spanset_spanset);
}

/*****************************************************************************
 * Strictly left of
 *****************************************************************************/

PGDLLEXPORT Datum Left_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value is to the left of a span set
 * @sqlfn spansetLeft()
 * @sqlop @p <<
 */
inline Datum
Left_value_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_base_spanset(fcinfo, &left_value_spanset);
}

PGDLLEXPORT Datum Left_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span is to the left of a span set
 * @sqlfn spanLeft()
 * @sqlop @p <<
 */
inline Datum
Left_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &left_span_spanset);
}

PGDLLEXPORT Datum Left_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is to the left of a value
 * @sqlfn spansetLeft()
 * @sqlop @p <<
 */
inline Datum
Left_spanset_value(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_base(fcinfo, &left_spanset_value);
}

PGDLLEXPORT Datum Left_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is to the left a span
 * @sqlfn spansetLeft()
 * @sqlop @p <<
 */
inline Datum
Left_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &left_spanset_span);
}

PGDLLEXPORT Datum Left_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Left_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set is to the left of the second one
 * @sqlfn spansetLeft()
 * @sqlop @p <<
 */
inline Datum
Left_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &left_spanset_spanset);
}

/*****************************************************************************
 * Strictly right of
 *****************************************************************************/

PGDLLEXPORT Datum Right_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value is to the right of a span set
 * @sqlfn spansetRight()
 * @sqlop @p >>
 */
inline Datum
Right_value_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_base_spanset(fcinfo, &right_value_spanset);
}

PGDLLEXPORT Datum Right_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span is to the right of a span set
 * @sqlfn spanRight()
 * @sqlop @p >>
 */
inline Datum
Right_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &right_span_spanset);
}

PGDLLEXPORT Datum Right_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is to the right of a value
 * @sqlfn spansetRight()
 * @sqlop @p >>
 */
inline Datum
Right_spanset_value(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_base(fcinfo, &right_spanset_value);
}

PGDLLEXPORT Datum Right_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is to the right of a span
 * @sqlfn spansetRight()
 * @sqlop @p >>
 */
inline Datum
Right_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &right_spanset_span);
}

PGDLLEXPORT Datum Right_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Right_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set is to the right of the second one
 * @sqlfn spansetRight()
 * @sqlop @p >>
 */
inline Datum
Right_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &right_spanset_spanset);
}

/*****************************************************************************
 * Does not extend to right of
 *****************************************************************************/

PGDLLEXPORT Datum Overleft_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value does not extend to the right of a span set
 * @sqlfn spansetOverleft()
 * @sqlop @p &<
 */
inline Datum
Overleft_value_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_base_spanset(fcinfo, &overleft_value_spanset);
}

PGDLLEXPORT Datum Overleft_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set does not extend to the right of a value
 * @sqlfn spansetOverleft()
 * @sqlop @p &<
 */
inline Datum
Overleft_spanset_value(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_base(fcinfo, &overleft_spanset_value);
}

PGDLLEXPORT Datum Overleft_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span does not extend to the right of a span set
 * @sqlfn spanOverleft()
 * @sqlop @p &<
 */
inline Datum
Overleft_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &overleft_span_spanset);
}

PGDLLEXPORT Datum Overleft_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set does not extend to the right of a span
 * @sqlfn spansetOverleft()
 * @sqlop @p &<
 */
inline Datum
Overleft_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &overleft_spanset_span);
}

PGDLLEXPORT Datum Overleft_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overleft_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set does not extend to the right of the
 * second one
 * @sqlfn spansetOverleft()
 * @sqlop @p &<
 */
inline Datum
Overleft_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &overleft_spanset_spanset);
}

/*****************************************************************************
 * Does not extend to left of
 *****************************************************************************/

PGDLLEXPORT Datum Overright_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value does not extend to the left of a span set
 * @sqlfn spansetOverright()
 * @sqlop @p &>
 */
inline Datum
Overright_value_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_base_spanset(fcinfo, &overright_value_spanset);
}

PGDLLEXPORT Datum Overright_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set does not extend to the left of a value
 * @sqlfn spansetOverright()
 * @sqlop @p &>
 */
inline Datum
Overright_spanset_value(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_base(fcinfo, &overright_spanset_value);
}

PGDLLEXPORT Datum Overright_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span does not extend to the left of a span set
 * @sqlfn spanOverright()
 * @sqlop @p &>
 */
inline Datum
Overright_span_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_span_spanset(fcinfo, &overright_span_spanset);
}

PGDLLEXPORT Datum Overright_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set does not extend to the left of a span
 * @sqlfn spansetOverright()
 * @sqlop @p &>
 */
inline Datum
Overright_spanset_span(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_span(fcinfo, &overright_spanset_span);
}

PGDLLEXPORT Datum Overright_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overright_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set does not extend to the left of the
 * second one
 * @sqlfn spansetOverright()
 * @sqlop @p &>
 */
inline Datum
Overright_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Boolop_spanset_spanset(fcinfo, &overright_spanset_spanset);
}

/*****************************************************************************
 * Set operators
 *****************************************************************************/

/**
 * @brief Generic function for set operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_base_spanset(FunctionCallInfo fcinfo,
  SpanSet * (*func)(Datum, const SpanSet *))
{
  Datum value = PG_GETARG_ANYDATUM(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  SpanSet *result = func(value, ss);
  DATUM_FREE_IF_COPY(value, ss->basetype, 0);
  PG_FREE_IF_COPY(ss, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/**
 * @brief Generic function for set operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_spanset_base(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const SpanSet *, Datum))
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Datum value = PG_GETARG_ANYDATUM(1);
  SpanSet *result = func(ss, value);
  DATUM_FREE_IF_COPY(value, ss->basetype, 1);
  PG_FREE_IF_COPY(ss, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/**
 * @brief Generic function for set operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_span_spanset(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const Span *, const SpanSet *))
{
  Span *s = PG_GETARG_SPAN_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  SpanSet *result = func(s, ss);
  PG_FREE_IF_COPY(ss, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/**
 * @brief Generic function for set operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_spanset_span(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const SpanSet *, const Span *))
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  SpanSet *result = func(ss, s);
  PG_FREE_IF_COPY(ss, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/**
 * @brief Generic function for set operators on span sets
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_spanset_spanset(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const SpanSet *, const SpanSet *))
{
  SpanSet *ss1 = PG_GETARG_SPANSET_P(0);
  SpanSet *ss2 = PG_GETARG_SPANSET_P(1);
  SpanSet *result = func(ss1, ss2);
  PG_FREE_IF_COPY(ss1, 0);
  PG_FREE_IF_COPY(ss2, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/*****************************************************************************
 * Set union
 *****************************************************************************/

PGDLLEXPORT Datum Union_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_value_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a value and a span set
 * @sqlfn spansetUnion()
 * @sqlop @p +
 */
inline Datum
Union_value_spanset(PG_FUNCTION_ARGS)
{
  return Setop_base_spanset(fcinfo, &union_value_spanset);
}

PGDLLEXPORT Datum Union_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_span_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a span and a span set
 * @sqlfn spanUnion()
 * @sqlop @p +
 */
inline Datum
Union_span_spanset(PG_FUNCTION_ARGS)
{
  return Setop_span_spanset(fcinfo, &union_span_spanset);
}

PGDLLEXPORT Datum Union_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_spanset_value);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a span set and a value
 * @sqlfn spansetUnion()
 * @sqlop @p +
 */
inline Datum
Union_spanset_value(PG_FUNCTION_ARGS)
{
  return Setop_spanset_base(fcinfo, &union_spanset_value);
}

PGDLLEXPORT Datum Union_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_spanset_span);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a span set and a span
 * @sqlfn spansetUnion()
 * @sqlop @p +
 */
inline Datum
Union_spanset_span(PG_FUNCTION_ARGS)
{
  return Setop_spanset_span(fcinfo, &union_spanset_span);
}

PGDLLEXPORT Datum Union_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of two span sets
 * @sqlfn spansetUnion()
 * @sqlop @p +
 */
inline Datum
Union_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Setop_spanset_spanset(fcinfo, &union_spanset_spanset);
}

/*****************************************************************************
 * Set intersection
 *****************************************************************************/

PGDLLEXPORT Datum Intersection_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_value_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a value and a span set
 * @sqlfn spansetIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_value_spanset(PG_FUNCTION_ARGS)
{
  return Setop_base_spanset(fcinfo, &intersection_value_spanset);
}

PGDLLEXPORT Datum Intersection_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_span_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a span and a span set
 * @sqlfn spanIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_span_spanset(PG_FUNCTION_ARGS)
{
  return Setop_span_spanset(fcinfo, &intersection_span_spanset);
}

PGDLLEXPORT Datum Intersection_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_spanset_value);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a span set and a value
 * @sqlfn spansetIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_spanset_value(PG_FUNCTION_ARGS)
{
  return Setop_spanset_base(fcinfo, &intersection_spanset_value);
}

PGDLLEXPORT Datum Intersection_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_spanset_span);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a span set and a span
 * @sqlfn spansetIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_spanset_span(PG_FUNCTION_ARGS)
{
  return Setop_spanset_span(fcinfo, &intersection_spanset_span);
}

PGDLLEXPORT Datum Intersection_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of two span sets
 * @sqlfn spansetIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Setop_spanset_spanset(fcinfo, &intersection_spanset_spanset);
}

/*****************************************************************************
 * Set difference
 * The functions produce new results that must be freed after
 *****************************************************************************/

PGDLLEXPORT Datum Minus_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_value_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a value and a span set
 * @sqlfn spansetMinus()
 * @sqlop @p -
 */
inline Datum
Minus_value_spanset(PG_FUNCTION_ARGS)
{
  return Setop_base_spanset(fcinfo, &minus_value_spanset);
}

PGDLLEXPORT Datum Minus_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_span_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a span and a span set
 * @sqlfn spanMinus()
 * @sqlop @p -
 */
inline Datum
Minus_span_spanset(PG_FUNCTION_ARGS)
{
  return Setop_span_spanset(fcinfo, &minus_span_spanset);
}

PGDLLEXPORT Datum Minus_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_spanset_value);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a span set and a value
 * @sqlfn spansetMinus()
 * @sqlop @p -
 */
inline Datum
Minus_spanset_value(PG_FUNCTION_ARGS)
{
  return Setop_spanset_base(fcinfo, &minus_spanset_value);
}

PGDLLEXPORT Datum Minus_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_spanset_span);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a span set and a span
 * @sqlfn spansetMinus()
 * @sqlop @p -
 */
inline Datum
Minus_spanset_span(PG_FUNCTION_ARGS)
{
  return Setop_spanset_span(fcinfo, &minus_spanset_span);
}

PGDLLEXPORT Datum Minus_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of two span sets
 * @sqlfn spansetMinus()
 * @sqlop @p -
 */
inline Datum
Minus_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Setop_spanset_spanset(fcinfo, &minus_spanset_spanset);
}

/*****************************************************************************
 * Set operators of a set and a span or a span set
 *****************************************************************************/

/**
 * @brief Generic function for set operators on a set and a span, the twin of
 * #Setop_spanset_span
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_set_span(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const Set *, const Span *))
{
  Set *set = PG_GETARG_SET_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  SpanSet *result = func(set, s);
  PG_FREE_IF_COPY(set, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/**
 * @brief Generic function for set operators on a span and a set, the twin of
 * #Setop_span_spanset
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_span_set(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const Span *, const Set *))
{
  Span *s = PG_GETARG_SPAN_P(0);
  Set *set = PG_GETARG_SET_P(1);
  SpanSet *result = func(s, set);
  PG_FREE_IF_COPY(set, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/**
 * @brief Generic function for set operators on a set and a span set, the twin
 * of #Setop_spanset_spanset
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_set_spanset(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const Set *, const SpanSet *))
{
  Set *set = PG_GETARG_SET_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  SpanSet *result = func(set, ss);
  PG_FREE_IF_COPY(set, 0);
  PG_FREE_IF_COPY(ss, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

/**
 * @brief Generic function for set operators on a span set and a set, the twin
 * of #Setop_spanset_spanset
 * @param[in] fcinfo Catalog information about the external function
 * @param[in] func Specific function for the operator
 */
static Datum
Setop_spanset_set(FunctionCallInfo fcinfo,
  SpanSet * (*func)(const SpanSet *, const Set *))
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Set *set = PG_GETARG_SET_P(1);
  SpanSet *result = func(ss, set);
  PG_FREE_IF_COPY(ss, 0);
  PG_FREE_IF_COPY(set, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SPANSET_P(result);
}

PGDLLEXPORT Datum Union_set_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_set_span);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a set and a span
 * @sqlfn setUnion()
 * @sqlop @p +
 */
inline Datum
Union_set_span(PG_FUNCTION_ARGS)
{
  return Setop_set_span(fcinfo, &union_set_span);
}

PGDLLEXPORT Datum Union_span_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_span_set);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a span and a set
 * @sqlfn spanUnion()
 * @sqlop @p +
 */
inline Datum
Union_span_set(PG_FUNCTION_ARGS)
{
  return Setop_span_set(fcinfo, &union_span_set);
}

PGDLLEXPORT Datum Union_set_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_set_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a set and a span set
 * @sqlfn setUnion()
 * @sqlop @p +
 */
inline Datum
Union_set_spanset(PG_FUNCTION_ARGS)
{
  return Setop_set_spanset(fcinfo, &union_set_spanset);
}

PGDLLEXPORT Datum Union_spanset_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Union_spanset_set);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the union of a span set and a set
 * @sqlfn spansetUnion()
 * @sqlop @p +
 */
inline Datum
Union_spanset_set(PG_FUNCTION_ARGS)
{
  return Setop_spanset_set(fcinfo, &union_spanset_set);
}

PGDLLEXPORT Datum Intersection_set_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_set_span);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a set and a span
 * @sqlfn setIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_set_span(PG_FUNCTION_ARGS)
{
  return Setop_set_span(fcinfo, &intersection_set_span);
}

PGDLLEXPORT Datum Intersection_span_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_span_set);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a span and a set
 * @sqlfn spanIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_span_set(PG_FUNCTION_ARGS)
{
  return Setop_span_set(fcinfo, &intersection_span_set);
}

PGDLLEXPORT Datum Intersection_set_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_set_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a set and a span set
 * @sqlfn setIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_set_spanset(PG_FUNCTION_ARGS)
{
  return Setop_set_spanset(fcinfo, &intersection_set_spanset);
}

PGDLLEXPORT Datum Intersection_spanset_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Intersection_spanset_set);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the intersection of a span set and a set
 * @sqlfn spansetIntersection()
 * @sqlop @p *
 */
inline Datum
Intersection_spanset_set(PG_FUNCTION_ARGS)
{
  return Setop_spanset_set(fcinfo, &intersection_spanset_set);
}

PGDLLEXPORT Datum Minus_set_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_set_span);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a set and a span
 * @sqlfn setMinus()
 * @sqlop @p -
 */
inline Datum
Minus_set_span(PG_FUNCTION_ARGS)
{
  return Setop_set_span(fcinfo, &minus_set_span);
}

PGDLLEXPORT Datum Minus_span_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_span_set);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a span and a set
 * @sqlfn spanMinus()
 * @sqlop @p -
 */
inline Datum
Minus_span_set(PG_FUNCTION_ARGS)
{
  return Setop_span_set(fcinfo, &minus_span_set);
}

PGDLLEXPORT Datum Minus_set_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_set_spanset);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a set and a span set
 * @sqlfn setMinus()
 * @sqlop @p -
 */
inline Datum
Minus_set_spanset(PG_FUNCTION_ARGS)
{
  return Setop_set_spanset(fcinfo, &minus_set_spanset);
}

PGDLLEXPORT Datum Minus_spanset_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Minus_spanset_set);
/**
 * @ingroup mobilitydb_setspan_set
 * @brief Return the difference of a span set and a set
 * @sqlfn spansetMinus()
 * @sqlop @p -
 */
inline Datum
Minus_spanset_set(PG_FUNCTION_ARGS)
{
  return Setop_spanset_set(fcinfo, &minus_spanset_set);
}

/******************************************************************************
 * Distance functions
 ******************************************************************************/

PGDLLEXPORT Datum Distance_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_value_spanset);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between a value and a span set
 * @sqlfn spansetDistance()
 * @sqlop @p <->
 */
Datum
Distance_value_spanset(PG_FUNCTION_ARGS)
{
  Datum value = PG_GETARG_DATUM(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  Datum result = distance_spanset_value(ss, value);
  PG_FREE_IF_COPY(ss, 1);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_span_spanset);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance in seconds between a span and a span set
 * @sqlfn spanDistance()
 * @sqlop @p <->
 */
Datum
Distance_span_spanset(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  Datum result = distance_spanset_span(ss, s);
  PG_FREE_IF_COPY(ss, 1);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_spanset_value);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between a span set and a value
 * @sqlfn spansetDistance()
 * @sqlop @p <->
 */
Datum
Distance_spanset_value(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Datum value = PG_GETARG_DATUM(1);
  Datum result = distance_spanset_value(ss, value);
  PG_FREE_IF_COPY(ss, 0);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_spanset_span);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between a span set and a span
 * @sqlfn spansetDistance()
 * @sqlop @p <->
 */
Datum
Distance_spanset_span(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  Datum result = distance_spanset_span(ss, s);
  PG_FREE_IF_COPY(ss, 0);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between two span sets
 * @sqlfn spansetDistance()
 * @sqlop @p <->
 */
Datum
Distance_spanset_spanset(PG_FUNCTION_ARGS)
{
  SpanSet *ss1 = PG_GETARG_SPANSET_P(0);
  SpanSet *ss2 = PG_GETARG_SPANSET_P(1);
  Datum result = distance_spanset_spanset(ss1, ss2);
  PG_FREE_IF_COPY(ss1, 0);
  PG_FREE_IF_COPY(ss2, 1);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_set_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_set_span);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between a set and a span, the twin of
 * #Distance_spanset_span
 * @sqlfn setDistance()
 * @sqlop @p <->
 */
Datum
Distance_set_span(PG_FUNCTION_ARGS)
{
  Set *set = PG_GETARG_SET_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  Datum result = distance_set_span(set, s);
  PG_FREE_IF_COPY(set, 0);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_span_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_span_set);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between a span and a set, the twin of
 * #Distance_span_spanset
 * @sqlfn spanDistance()
 * @sqlop @p <->
 */
Datum
Distance_span_set(PG_FUNCTION_ARGS)
{
  Span *s = PG_GETARG_SPAN_P(0);
  Set *set = PG_GETARG_SET_P(1);
  Datum result = distance_set_span(set, s);
  PG_FREE_IF_COPY(set, 1);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_set_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_set_spanset);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between a set and a span set, the twin of
 * #Distance_spanset_spanset
 * @sqlfn setDistance()
 * @sqlop @p <->
 */
Datum
Distance_set_spanset(PG_FUNCTION_ARGS)
{
  Set *set = PG_GETARG_SET_P(0);
  SpanSet *ss = PG_GETARG_SPANSET_P(1);
  Datum result = distance_set_spanset(set, ss);
  PG_FREE_IF_COPY(set, 0);
  PG_FREE_IF_COPY(ss, 1);
  PG_RETURN_DATUM(result);
}

PGDLLEXPORT Datum Distance_spanset_set(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_spanset_set);
/**
 * @ingroup mobilitydb_setspan_dist
 * @brief Return the distance between a span set and a set, the twin of
 * #Distance_spanset_spanset
 * @sqlfn spansetDistance()
 * @sqlop @p <->
 */
Datum
Distance_spanset_set(PG_FUNCTION_ARGS)
{
  SpanSet *ss = PG_GETARG_SPANSET_P(0);
  Set *set = PG_GETARG_SET_P(1);
  Datum result = distance_set_spanset(set, ss);
  PG_FREE_IF_COPY(ss, 0);
  PG_FREE_IF_COPY(set, 1);
  PG_RETURN_DATUM(result);
}

/******************************************************************************/

/*****************************************************************************
 * Time-axis names for the relative position operators
 *
 * A 1-D span/set is ordered on a single axis, so its "before/after" (time)
 * relation is the same bound comparison as its "left/right" (value) relation
 * and reuses the value wrapper's code.  Each time-axis SQL name nonetheless
 * needs its OWN wrapper carrying the matching @sqlfn/@sqlop, so the catalog
 * (which maps one wrapper -> one SQL name) resolves before/after rather than
 * folding them onto left/right.
 *****************************************************************************/

PGDLLEXPORT Datum Before_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span is before a span set
 * @sqlfn spanBefore()
 * @sqlop @p <<#
 * @note Time-axis name for the same 1-D bound comparison as #Left_span_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Before_span_spanset(PG_FUNCTION_ARGS)
{
  return Left_span_spanset(fcinfo);
}

PGDLLEXPORT Datum After_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span is after a span set
 * @sqlfn spanAfter()
 * @sqlop @p #>>
 * @note Time-axis name for the same 1-D bound comparison as #Right_span_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
After_span_spanset(PG_FUNCTION_ARGS)
{
  return Right_span_spanset(fcinfo);
}

PGDLLEXPORT Datum Overbefore_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span is not after a span set
 * @sqlfn spanOverbefore()
 * @sqlop @p &<#
 * @note Time-axis name for the same 1-D bound comparison as #Overleft_span_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overbefore_span_spanset(PG_FUNCTION_ARGS)
{
  return Overleft_span_spanset(fcinfo);
}

PGDLLEXPORT Datum Overafter_span_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_span_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span is not before a span set
 * @sqlfn spanOverafter()
 * @sqlop @p #&>
 * @note Time-axis name for the same 1-D bound comparison as #Overright_span_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overafter_span_spanset(PG_FUNCTION_ARGS)
{
  return Overright_span_spanset(fcinfo);
}

PGDLLEXPORT Datum Before_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is before a span
 * @sqlfn spansetBefore()
 * @sqlop @p <<#
 * @note Time-axis name for the same 1-D bound comparison as #Left_spanset_span; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Before_spanset_span(PG_FUNCTION_ARGS)
{
  return Left_spanset_span(fcinfo);
}

PGDLLEXPORT Datum After_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is after a span
 * @sqlfn spansetAfter()
 * @sqlop @p #>>
 * @note Time-axis name for the same 1-D bound comparison as #Right_spanset_span; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
After_spanset_span(PG_FUNCTION_ARGS)
{
  return Right_spanset_span(fcinfo);
}

PGDLLEXPORT Datum Overbefore_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is not after a span
 * @sqlfn spansetOverbefore()
 * @sqlop @p &<#
 * @note Time-axis name for the same 1-D bound comparison as #Overleft_spanset_span; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overbefore_spanset_span(PG_FUNCTION_ARGS)
{
  return Overleft_spanset_span(fcinfo);
}

PGDLLEXPORT Datum Overafter_spanset_span(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_spanset_span);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is not before a span
 * @sqlfn spansetOverafter()
 * @sqlop @p #&>
 * @note Time-axis name for the same 1-D bound comparison as #Overright_spanset_span; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overafter_spanset_span(PG_FUNCTION_ARGS)
{
  return Overright_spanset_span(fcinfo);
}

PGDLLEXPORT Datum Before_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is before a value
 * @sqlfn spansetBefore()
 * @sqlop @p <<#
 * @note Time-axis name for the same 1-D bound comparison as #Left_spanset_value; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Before_spanset_value(PG_FUNCTION_ARGS)
{
  return Left_spanset_value(fcinfo);
}

PGDLLEXPORT Datum After_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is after a value
 * @sqlfn spansetAfter()
 * @sqlop @p #>>
 * @note Time-axis name for the same 1-D bound comparison as #Right_spanset_value; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
After_spanset_value(PG_FUNCTION_ARGS)
{
  return Right_spanset_value(fcinfo);
}

PGDLLEXPORT Datum Overbefore_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is not after a value
 * @sqlfn spansetOverbefore()
 * @sqlop @p &<#
 * @note Time-axis name for the same 1-D bound comparison as #Overleft_spanset_value; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overbefore_spanset_value(PG_FUNCTION_ARGS)
{
  return Overleft_spanset_value(fcinfo);
}

PGDLLEXPORT Datum Overafter_spanset_value(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_spanset_value);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a span set is not before a value
 * @sqlfn spansetOverafter()
 * @sqlop @p #&>
 * @note Time-axis name for the same 1-D bound comparison as #Overright_spanset_value; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overafter_spanset_value(PG_FUNCTION_ARGS)
{
  return Overright_spanset_value(fcinfo);
}

PGDLLEXPORT Datum Before_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value is before a span set
 * @sqlfn spansetBefore()
 * @sqlop @p <<#
 * @note Time-axis name for the same 1-D bound comparison as #Left_value_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Before_value_spanset(PG_FUNCTION_ARGS)
{
  return Left_value_spanset(fcinfo);
}

PGDLLEXPORT Datum After_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value is after a span set
 * @sqlfn spansetAfter()
 * @sqlop @p #>>
 * @note Time-axis name for the same 1-D bound comparison as #Right_value_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
After_value_spanset(PG_FUNCTION_ARGS)
{
  return Right_value_spanset(fcinfo);
}

PGDLLEXPORT Datum Overbefore_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value is not after a span set
 * @sqlfn spansetOverbefore()
 * @sqlop @p &<#
 * @note Time-axis name for the same 1-D bound comparison as #Overleft_value_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overbefore_value_spanset(PG_FUNCTION_ARGS)
{
  return Overleft_value_spanset(fcinfo);
}

PGDLLEXPORT Datum Overafter_value_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_value_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if a value is not before a span set
 * @sqlfn spansetOverafter()
 * @sqlop @p #&>
 * @note Time-axis name for the same 1-D bound comparison as #Overright_value_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overafter_value_spanset(PG_FUNCTION_ARGS)
{
  return Overright_value_spanset(fcinfo);
}

PGDLLEXPORT Datum Before_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Before_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set is before the second one
 * @sqlfn spansetBefore()
 * @sqlop @p <<#
 * @note Time-axis name for the same 1-D bound comparison as #Left_spanset_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Before_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Left_spanset_spanset(fcinfo);
}

PGDLLEXPORT Datum After_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(After_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set is after the second one
 * @sqlfn spansetAfter()
 * @sqlop @p #>>
 * @note Time-axis name for the same 1-D bound comparison as #Right_spanset_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
After_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Right_spanset_spanset(fcinfo);
}

PGDLLEXPORT Datum Overbefore_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overbefore_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set is not after the second one
 * @sqlfn spansetOverbefore()
 * @sqlop @p &<#
 * @note Time-axis name for the same 1-D bound comparison as #Overleft_spanset_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overbefore_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Overleft_spanset_spanset(fcinfo);
}

PGDLLEXPORT Datum Overafter_spanset_spanset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Overafter_spanset_spanset);
/**
 * @ingroup mobilitydb_setspan_pos
 * @brief Return true if the first span set is not before the second one
 * @sqlfn spansetOverafter()
 * @sqlop @p #&>
 * @note Time-axis name for the same 1-D bound comparison as #Overright_spanset_spanset; a distinct
 * wrapper so the SQL name/operator resolve correctly in the generated catalog.
 */
Datum
Overafter_spanset_spanset(PG_FUNCTION_ARGS)
{
  return Overright_spanset_spanset(fcinfo);
}
