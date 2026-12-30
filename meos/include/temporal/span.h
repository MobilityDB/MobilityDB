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
 * @brief Basic routines for spans (a.k.a. ranges) composed of two `Datum`
 * values and two Boolean values stating whether the bounds are inclusive
 */

#ifndef __SPAN_H__
#define __SPAN_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include "temporal/temporal.h"
#include "temporal/meos_catalog.h"

/*****************************************************************************/

/**
 * Internal representation of either bound of a span (not what's on disk)
 */
typedef struct
{
  Datum val;            /**< bound value */
  bool inclusive;       /**< bound is inclusive (vs exclusive) */
  bool lower;           /**< this is the lower (vs upper) bound */
  uint8 spantype;       /**< span type */
  uint8 basetype;       /**< span basetype */
} SpanBound;

/*
 * fmgr macros for span types
 */

#define DatumGetSpanP(X)           ((Span *) DatumGetPointer(X))
#define SpanPGetDatum(X)           PointerGetDatum(X)
#define PG_GETARG_SPAN_P(X)        DatumGetSpanP(PG_GETARG_DATUM(X))
#define PG_RETURN_SPAN_P(X)        PG_RETURN_POINTER(X)

#if MEOS
  #define DatumGetSpanSetP(X)      ((SpanSet *) DatumGetPointer(X))
#else
  #define DatumGetSpanSetP(X)      ((SpanSet *) PG_DETOAST_DATUM(X))
#endif /* MEOS */
#define SpanSetPGetDatum(X)        PointerGetDatum(X)
#define PG_GETARG_SPANSET_P(X)     ((SpanSet *) PG_GETARG_VARLENA_P(X))
#define PG_RETURN_SPANSET_P(X)     PG_RETURN_POINTER(X)

/**
 * @brief Structure to shift and/or scale the values of an extent, which is the
 * one of a set, a span, a span set or a temporal number
 */
typedef struct
{
  MeosType basetype;   /**< Type of the values */
  bool hasshift;       /**< True when the values are shifted */
  bool hasscale;       /**< True when the width of the extent changes */
  bool canmeet;        /**< True when distinct values can give the same one */
  bool meet;           /**< True when two consecutive values of the sequences
                            shifted and/or scaled so far are the same */
  Datum delta;         /**< Shift of the values */
  Datum first, last;   /**< First and last values of the input */
  Datum first1, last1; /**< First and last values of the result */
  uint64 width, width1;    /**< Widths of the input and the result, for the
                                integers, the big integers and the dates */
  double dwidth, dwidth1;  /**< Widths of the input and the result, for the
                                floats */
} ShiftScale;

/*****************************************************************************/

/* General functions */

pg_nodiscard extern bool ensure_span_isof_type(const Span *s, MeosType spantype);
pg_nodiscard extern bool ensure_span_isof_basetype(const Span *s, MeosType basetype);
pg_nodiscard extern bool ensure_finite_span_bounds(const Span *s);
/**
 * @brief Return true if two spans have the same type
 */
static inline bool
span_type_is_same(const Span *s1, const Span *s2)
{
  return s1->spantype == s2->spantype;
}

/**
 * @brief Ensure that two spans have the same type
 */
pg_nodiscard static inline bool
ensure_same_span_type(const Span *s1, const Span *s2)
{
  if (span_type_is_same(s1, s2))
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "Operation on mixed span types: %s and %s",
    meostype_name(s1->spantype), meostype_name(s2->spantype));
  return false;
}

/**
 * @brief Ensure that two spans are valid
 */
pg_nodiscard static inline bool
ensure_valid_span_span(const Span *s1, const Span *s2)
{
  VALIDATE_NOT_NULL(s1, false); VALIDATE_NOT_NULL(s2, false);
  return ensure_same_span_type(s1, s2);
}

extern void span_deserialize(const Span *s, SpanBound *lower,
  SpanBound *upper);
extern int span_bound_cmp(const SpanBound *b1, const SpanBound *b2);
extern size_t span_sortkey_body_size(MeosType basetype);
extern uint8_t *span_sortkey_body(const Span *s, uint8_t *out);
extern int span_bound_qsort_cmp(const void *s1, const void *s2);
extern int span_lower_cmp(const Span *s1, const Span *s2);
extern int span_upper_cmp(const Span *s1, const Span *s2);
pg_nodiscard extern bool ensure_span_bound_has_next(Datum value, MeosType basetype);
pg_nodiscard extern bool ensure_finite_span_value(Datum value, MeosType basetype);
extern Datum span_decr_bound(Datum upper, MeosType basetype);
extern Datum span_incr_bound(Datum upper, MeosType basetype);
extern int spanarr_clip(Span *spans, int from, int count, const Span *s);
extern Span *spanarr_normalize(Span *spans, int count, bool sort,
  int *newcount);
pg_nodiscard extern bool span_bounds_shift_scale_time(const Interval *shift,
  const Interval *duration, TimestampTz *lower, TimestampTz *upper);
pg_nodiscard extern bool timestamps_shift_scale(const Interval *shift,
  const Interval *duration, TimestampTz *first, TimestampTz *last);
extern void floatspan_floor_ceil_iter(Span *s, datum_func1 func);
pg_nodiscard extern bool shift_scale_init(Datum first, Datum last,
  Datum shift, Datum width, MeosType basetype, bool hasshift, bool haswidth,
  ShiftScale *state);
extern Datum datum_shift_scale(Datum value, const ShiftScale *state);
extern void numspan_delta_scale_iter(Span *s, const ShiftScale *state);
extern bool tstz_bounds_whole_us(TimestampTz lower, TimestampTz upper,
  bool lower_inc, bool upper_inc, TimestampTz *first, TimestampTz *last);
extern void tstzspan_delta_scale_iter(Span *s, TimestampTz origin,
  TimestampTz delta, double scale);
pg_nodiscard extern bool numspan_shift_scale_iter(Span *s, Datum shift,
  Datum width, bool hasshift, bool haswidth, ShiftScale *state);
pg_nodiscard extern bool tstzspan_shift_scale1(Span *s, const Interval *shift,
  const Interval *duration, TimestampTz *delta, double *scale);

extern int mi_span_span(const Span *s1, const Span *s2, Span *result);
extern int mi_span_value(const Span *s, Datum value, Span *result);

extern Datum distance_sentinel(MeosType type);
extern double distance_double(Datum dist, MeosType type);
extern double distance_value_value_double(Datum l, Datum r, MeosType type);
extern double distance_span_span_double(const Span *s1, const Span *s2);

/*****************************************************************************/

#endif /* __SPAN_H__ */
