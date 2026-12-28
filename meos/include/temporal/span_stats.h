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
 * @brief Statistics of spans from which the selectivity of their operators is
 * estimated
 */

#ifndef __SPAN_STATS_H__
#define __SPAN_STATS_H__

/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include "temporal/meos_catalog.h"
#include "temporal/temporal.h"
#include "temporal/type_inout.h"
#include "temporal/span.h"

/*****************************************************************************
 * Data structures
 *****************************************************************************/

/**
 * @brief Structure to represent the statistics of an array of spans
 * @details The two histograms hold the same number of entries: two or more, or
 * none for the statistics of a single span. The i-th entry of the histogram of
 * the bounds is a span holding the i-th lower bound and the i-th upper bound,
 * which come from different spans of the array.
 */
struct SpanStats
{
  uint8 spantype;       /**< Type of the spans */
  uint8 basetype;       /**< Base type of the spans */
  int nbounds;          /**< Number of entries of the histogram of the bounds */
  int nlengths;         /**< Number of entries of the histogram of the lengths */
  Span *bounds;         /**< Histogram of the bounds, NULL without entries @nullable */
  double *lengths;      /**< Histogram of the lengths, NULL without entries @nullable */
};

/*****************************************************************************
 * Bytes
 *****************************************************************************/

/* Header of the bytes of the statistics of every type: the magic, the version,
 * the kind of the statistics, and the byte order and the type of the values as
 * #type_header_to_wkb_buf writes them for the values themselves */
#define STATS_MAGIC_0       'M'
#define STATS_MAGIC_1       'S'
#define STATS_VERSION       1
#define STATS_KIND_SPAN     1
#define STATS_PREFIX_SIZE   4
#define STATS_HEADER_SIZE   (STATS_PREFIX_SIZE + MEOS_WKB_BYTE_SIZE + \
  MEOS_WKB_INT2_SIZE)

extern uint8_t *stats_put_header(uint8_t kind, MeosType type, uint8_t *pos);
extern MeosType stats_get_header(const uint8 *bytes, size_t size, uint8_t kind,
  meos_wkb_parse_state *reader);
extern size_t span_stats_size(const SpanStats *stats);
extern uint8_t *span_stats_put(const SpanStats *stats, uint8_t *pos);
extern SpanStats *span_stats_get(meos_wkb_parse_state *reader,
  MeosType spantype);

/*****************************************************************************
 * Default estimates
 *****************************************************************************/

/* Fraction of the values that satisfy an inequality with a constant */
#ifndef DEFAULT_INEQ_SEL
#define DEFAULT_INEQ_SEL 0.3333333333333333
#endif
/* Fraction of the values that satisfy a containment with a constant */
#ifndef DEFAULT_RANGE_INEQ_SEL
#define DEFAULT_RANGE_INEQ_SEL 0.005
#endif
/* Fraction of the values that satisfy another operator with a constant */
#define DEFAULT_TEMP_SEL 0.0001

/*****************************************************************************/

extern double span_sel_default(MeosOper oper);
extern double span_sel_scalar(const SpanBound *constbound,
  const SpanBound *hist, int nhist, bool equal);
extern double span_sel_contained(const SpanBound *const_lower,
  SpanBound *const_upper, const SpanBound *hist_lower, int hist_nvalues,
  const double *hist_length, int hist_length_nvalues);
extern double span_sel_contains(const SpanBound *const_lower,
  const SpanBound *const_upper, const SpanBound *hist_lower, int hist_nvalues,
  const double *hist_length, int hist_length_nvalues);

/*****************************************************************************/

#endif /* __SPAN_STATS_H__ */
