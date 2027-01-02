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
 * @brief Miscellaneous utility functions for temporal types
 */

#ifndef __TYPE_UTIL_H__
#define __TYPE_UTIL_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_npoint.h>
#include "temporal/doublen.h"
#include "temporal/meos_catalog.h"

/*****************************************************************************/

/** Symbolic constants for the *_to_arr() functions */
#define FREE_ALL        true
#define FREE            false

/*****************************************************************************/

/* Miscellaneous functions */

extern Datum datum_copy(Datum value, MeosType typid);
extern Datum datum_zero_canon(Datum value, MeosType basetype);
extern void datum_ptr_zero_canon(void *value, MeosType basetype);
extern double datum_double(Datum d, MeosType type);
extern Datum double_datum(double d, MeosType type);
extern bytea *bstring2bytea(const uint8_t *wkb, size_t size);

/* Input/output functions */

extern bool basetype_in(const char *str, MeosType basetype, bool end, Datum *result);
extern char *basetype_out(Datum value, MeosType type, int maxdd);

/* Array functions */

extern void pfree_array(void **array, int count);
extern bool string_escape(const char *str, int quotes, char **result);
extern size_t string_unescape(const char *str, char **result);
extern char *cstring_size(char *str, size_t *size_out);
extern char *stringarr_to_string(char **strings, int count, char *prefix,
  char open, char close, int quotes, bool spaces, size_t *size_out);

/* Sort functions */

extern void datumarr_sort(Datum *values, int count, MeosType basetype);
extern void tstzarr_sort(TimestampTz *times, int count);
extern void spanarr_sort(Span *spans, int count);
extern void tinstarr_sort(TInstant **instants, int count);
extern void tseqarr_sort(TSequence **sequences, int count);

/* Remove duplicate functions */

extern int datumarr_remove_duplicates(Datum *values, int count,
  MeosType basetype);
extern int tstzarr_remove_duplicates(TimestampTz *values, int count);
extern int tinstarr_remove_duplicates(TInstant **instants, int count);

/* Text functions */


/* Arithmetic functions */

extern Datum datum_add(Datum l, Datum r, MeosType type);
extern Datum datum_sub(Datum l, Datum r, MeosType type);
pg_nodiscard extern bool datum_add_in_range(Datum l, Datum r, MeosType type,
  Datum *result);
pg_nodiscard extern bool datum_sub_in_range(Datum l, Datum r, MeosType type,
  Datum *result);
pg_nodiscard extern bool timestamptz_shift_in_range(TimestampTz t,
  const Interval *interv, TimestampTz *result);
extern Datum datum_mul(Datum l, Datum r, MeosType type);
extern Datum datum_div(Datum l, Datum r, MeosType type);

/* Comparison functions on datums */

extern int datum_cmp(Datum l, Datum r, MeosType type);

/**
 * @brief Return -1, 0 or 1 as a double is below, equal to or above another,
 * as qsort reads a comparator
 * @details The doubles are finite, as every MEOS value is, so the order is
 * total. The comparators of the bounds of spans, such as
 * #span_bound_qsort_cmp, are named alike
 */
static inline int
float8_qsort_cmp(const void *a, const void *b)
{
  double x = *(const double *) a, y = *(const double *) b;
  return (x > y) - (x < y);
}

extern size_t datum_sortkey_size(MeosType type);
extern bool datum_sortkey_type(MeosType type);
extern size_t datum_sortkey_len(Datum d, MeosType type);
extern void datum_sortkey_put(Datum d, MeosType type, uint8_t *out);
extern void sortkey_put_uint64(uint64 v, int nbytes, uint8_t *out);
extern bool datum_eq(Datum l, Datum r, MeosType type);
extern bool datum_ne(Datum l, Datum r, MeosType type);
extern bool datum_lt(Datum l, Datum r, MeosType type);
extern bool datum_le(Datum l, Datum r, MeosType type);
extern bool datum_gt(Datum l, Datum r, MeosType type);
extern bool datum_ge(Datum l, Datum r, MeosType type);

extern Datum datum2_eq(Datum l, Datum r, MeosType type);
extern Datum datum2_ne(Datum l, Datum r, MeosType type);
extern Datum datum2_true(Datum l, Datum r, MeosType type);
extern Datum datum2_false(Datum l, Datum r, MeosType type);
extern Datum datum2_lt(Datum l, Datum r, MeosType type);
extern Datum datum2_le(Datum l, Datum r, MeosType type);
extern Datum datum2_gt(Datum l, Datum r, MeosType type);
extern Datum datum2_ge(Datum l, Datum r, MeosType type);

/* Hypothenuse functions */

extern double hypot3d(double x, double y, double z);

/*****************************************************************************/

#endif /* __TYPE_UTIL_H__ */
