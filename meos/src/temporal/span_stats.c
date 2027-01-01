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
 * @details The histograms are those the file rangetypes_typanalyze.c of
 * PostgreSQL builds for the ranges.
 */

#include "temporal/span_stats.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/span.h"
#include "temporal/temporal.h"
#include "temporal/type_inout.h"
#include "temporal/type_util.h"

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @ingroup meos_setspan_stats
 * @brief Return the statistics of an array of spans
 * @details The statistics hold two histograms with evenly spaced entries, from
 * the first to the last, of the ordered values: one of the lower and upper
 * bounds, each ordered on its own, and one of the lengths. A length is
 * expressed in days for dates and in seconds for timestamptz values. A
 * histogram has one entry per span up to @p nbins spans and @p nbins + 1
 * entries beyond, and the statistics of a single span have no histogram. A
 * span of floats longer than the largest double has no length and is left out
 * of both histograms.
 * @param[in] spans Array of spans
 * @param[in] count Number of elements in the array
 * @param[in] nbins Maximum number of bins of a histogram
 * @errval NULL
 */
SpanStats *
span_stats_make(const Span *spans, int count, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(spans, NULL);
  if (! ensure_not_empty_array(count) || ! ensure_positive(nbins))
    return NULL;
  for (int i = 1; i < count; i++)
  {
    if (! ensure_same_span_type(&spans[0], &spans[i]))
      return NULL;
  }

  SpanStats *result = palloc0(sizeof(SpanStats));
  result->spantype = spans[0].spantype;
  result->basetype = spans[0].basetype;
  /* Order the lower bounds, the upper bounds, and the lengths */
  SpanBound *lowers = palloc(sizeof(SpanBound) * count);
  SpanBound *uppers = palloc(sizeof(SpanBound) * count);
  double *lengths = palloc(sizeof(double) * count);
  int nspans = 0;
  for (int i = 0; i < count; i++)
  {
    double length = distance_value_value_double(spans[i].upper,
      spans[i].lower, spans[i].basetype);
    if (! isfinite(length))
      continue;
    span_deserialize(&spans[i], &lowers[nspans], &uppers[nspans]);
    lengths[nspans++] = length;
  }
  count = nspans;
  if (count < 2)
  {
    pfree(lowers); pfree(uppers); pfree(lengths);
    return result;
  }
  qsort(lowers, (size_t) count, sizeof(SpanBound), span_bound_qsort_cmp);
  qsort(uppers, (size_t) count, sizeof(SpanBound), span_bound_qsort_cmp);
  qsort(lengths, (size_t) count, sizeof(double), float8_qsort_cmp);

  int nhist = (count > nbins) ? nbins + 1 : count;
  result->nbounds = result->nlengths = nhist;
  result->bounds = palloc0(sizeof(Span) * nhist);
  result->lengths = palloc(sizeof(double) * nhist);

  /* The i-th entry is read at the position (i * (count - 1)) / (nhist - 1).
   * Computing that position directly risks integer overflow, so its integral
   * and fractional parts are advanced separately at each step */
  int delta = (count - 1) / (nhist - 1);
  int deltafrac = (count - 1) % (nhist - 1);
  int pos = 0, posfrac = 0;
  for (int i = 0; i < nhist; i++)
  {
    span_set(lowers[pos].val, uppers[pos].val, lowers[pos].inclusive,
      uppers[pos].inclusive, result->basetype, result->spantype,
      &result->bounds[i]);
    result->lengths[i] = lengths[pos];
    pos += delta;
    posfrac += deltafrac;
    if (posfrac >= nhist - 1)
    {
      /* The fractional part exceeds 1, carry to the integral part */
      pos++;
      posfrac -= nhist - 1;
    }
  }
  pfree(lowers); pfree(uppers); pfree(lengths);
  return result;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Free the statistics of an array of spans
 * @param[in] stats Statistics @nullable @freed
 */
void
span_stats_free(SpanStats *stats)
{
  if (! stats)
    return;
  if (stats->bounds)
    pfree(stats->bounds);
  if (stats->lengths)
    pfree(stats->lengths);
  pfree(stats);
  return;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_setspan_stats
 * @brief Return a copy of the histogram of the bounds of the statistics of
 * spans
 * @details The i-th span holds the i-th entry of the lower bounds and the i-th
 * entry of the upper bounds. The statistics of a single span have no histogram
 * and give NULL and a count of 0 without raising an error.
 * @param[in] stats Statistics
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Span_stats_bounds()
 */
Span *
span_stats_bounds(const SpanStats *stats, int *count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL); VALIDATE_NOT_NULL(count, NULL);
  *count = stats->nbounds;
  if (! stats->nbounds)
    return NULL;
  Span *result = palloc(sizeof(Span) * stats->nbounds);
  memcpy(result, stats->bounds, sizeof(Span) * stats->nbounds);
  return result;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Return a copy of the histogram of the lengths of the statistics of
 * spans
 * @details A length is expressed in days for dates and in seconds for
 * timestamptz values. The statistics of a single span have no histogram and
 * give NULL and a count of 0 without raising an error.
 * @param[in] stats Statistics
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Span_stats_lengths()
 */
double *
span_stats_lengths(const SpanStats *stats, int *count)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL); VALIDATE_NOT_NULL(count, NULL);
  *count = stats->nlengths;
  if (! stats->nlengths)
    return NULL;
  double *result = palloc(sizeof(double) * stats->nlengths);
  memcpy(result, stats->lengths, sizeof(double) * stats->nlengths);
  return result;
}

/*****************************************************************************
 * Input and output of the bytes
 *****************************************************************************/

/**
 * @brief Return the size of the WKB of the spans of a given base type
 */
static size_t
span_stats_entry_size(MeosType basetype)
{
  Span s;
  memset(&s, 0, sizeof(Span));
  s.basetype = (uint8) basetype;
  return span_to_wkb_size(&s, false);
}

/**
 * @brief Read the number of entries of a histogram, return false when the
 * bytes left do not hold them
 * @param[in] reader Reader
 * @param[in] size Size in bytes of an entry
 * @param[out] result Number of entries
 */
static bool
stats_get_count(meos_wkb_parse_state *reader, size_t size, int *result)
{
  int32_t count = int32_from_wkb_state(reader);
  if (reader->error || count < 0 || count == 1 ||
      (size_t) count > wkb_bytes_left(reader) / size)
    return false;
  *result = count;
  return true;
}

/**
 * @brief Write the header of the bytes of statistics and return the position
 * after it
 * @details The header is the same for the statistics of every type, so that
 * the type of the values is read from the header alone, also for statistics
 * without histograms. The byte order and the type are those
 * #type_header_to_wkb_buf writes.
 * @param[in] kind Kind of the statistics
 * @param[in] type Type of the values
 * @param[out] pos Position
 */
uint8_t *
stats_put_header(uint8_t kind, MeosType type, uint8_t *pos)
{
  *pos++ = STATS_MAGIC_0;
  *pos++ = STATS_MAGIC_1;
  *pos++ = STATS_VERSION;
  *pos++ = kind;
  return type_header_to_wkb_buf(type, pos, WKB_NDR);
}

/**
 * @brief Read the header of the bytes of statistics that #stats_put_header
 * writes and return the type of the values
 * @param[in] bytes Bytes
 * @param[in] size Size of the bytes
 * @param[in] kind Kind of the statistics expected
 * @param[out] reader Reader of the bytes after the header
 * @errval T_UNKNOWN
 */
MeosType
stats_get_header(const uint8 *bytes, size_t size, uint8_t kind,
  meos_wkb_parse_state *reader)
{
  if (size < STATS_HEADER_SIZE || bytes[0] != STATS_MAGIC_0 ||
      bytes[1] != STATS_MAGIC_1 || bytes[3] != kind ||
      ! wkb_parse_state_start(reader, bytes + STATS_PREFIX_SIZE,
        size - STATS_PREFIX_SIZE))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT, "Invalid header of statistics");
    return T_UNKNOWN;
  }
  if (bytes[2] != STATS_VERSION)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Unknown version of the bytes of statistics: %d", bytes[2]);
    return T_UNKNOWN;
  }
  int type = (uint16_t) int16_from_wkb_state(reader);
  if (type == T_UNKNOWN || type >= NUM_MEOS_TYPES)
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid type in the header of statistics: %d", type);
    return T_UNKNOWN;
  }
  return (MeosType) type;
}

/**
 * @brief Read a span of a given type of the bytes of statistics
 * @return False if the bytes are not those of such a span
 */
bool
stats_get_span(meos_wkb_parse_state *reader, MeosType spantype, Span *result)
{
  size_t size = span_stats_entry_size(spantype_basetype(spantype));
  if (wkb_bytes_left(reader) < size)
    return false;
  Span *s = span_from_wkb(reader->pos, size);
  if (! s)
  {
    /* The function reading the WKB raises its own error */
    reader->error = true;
    return false;
  }
  *result = *s;
  pfree(s);
  reader->pos += size;
  return result->spantype == spantype;
}

/**
 * @brief Return the size of the bytes that #span_stats_put writes
 */
size_t
span_stats_size(const SpanStats *stats)
{
  return MEOS_WKB_INT4_SIZE +
    span_stats_entry_size(stats->basetype) * (size_t) stats->nbounds +
    MEOS_WKB_INT4_SIZE + MEOS_WKB_DOUBLE_SIZE * (size_t) stats->nlengths;
}

/**
 * @brief Write the histograms of the statistics of spans and return the
 * position after them
 */
uint8_t *
span_stats_put(const SpanStats *stats, uint8_t *pos)
{
  pos = int32_to_wkb_buf(stats->nbounds, pos, WKB_NDR);
  for (int i = 0; i < stats->nbounds; i++)
    pos = span_to_wkb_buf(&stats->bounds[i], pos, WKB_NDR, false);
  pos = int32_to_wkb_buf(stats->nlengths, pos, WKB_NDR);
  for (int i = 0; i < stats->nlengths; i++)
    pos = double_to_wkb_buf(stats->lengths[i], pos, WKB_NDR);
  return pos;
}

/**
 * @brief Read the histograms of the statistics of spans, return false when the
 * bytes are not those of such statistics
 * @details The two histograms have the same number of entries and each one is
 * ordered, as the estimators search it.
 */
static bool
span_stats_get_histograms(meos_wkb_parse_state *reader, SpanStats *stats)
{
  /* Histogram of the bounds */
  size_t size = span_stats_entry_size(stats->basetype);
  if (! stats_get_count(reader, size, &stats->nbounds))
    return false;
  if (stats->nbounds)
    stats->bounds = palloc0(sizeof(Span) * stats->nbounds);
  for (int i = 0; i < stats->nbounds; i++)
  {
    if (! stats_get_span(reader, stats->spantype, &stats->bounds[i]) ||
        (i > 0 &&
          (span_lower_cmp(&stats->bounds[i - 1], &stats->bounds[i]) > 0 ||
           span_upper_cmp(&stats->bounds[i - 1], &stats->bounds[i]) > 0)))
      return false;
  }

  /* Histogram of the lengths */
  if (! stats_get_count(reader, MEOS_WKB_DOUBLE_SIZE, &stats->nlengths) ||
      stats->nlengths != stats->nbounds)
    return false;
  if (stats->nlengths)
    stats->lengths = palloc(sizeof(double) * stats->nlengths);
  for (int i = 0; i < stats->nlengths; i++)
  {
    stats->lengths[i] = double_from_wkb_state(reader);
    if (reader->error ||
        stats->lengths[i] < (i > 0 ? stats->lengths[i - 1] : 0.0))
      return false;
  }
  return true;
}

/**
 * @brief Return the statistics of spans of a given type read from the
 * histograms that #span_stats_put writes
 * @param[in] reader Reader
 * @param[in] spantype Type of the spans
 * @errval NULL
 */
SpanStats *
span_stats_get(meos_wkb_parse_state *reader, MeosType spantype)
{
  assert(span_type(spantype));
  SpanStats *result = palloc0(sizeof(SpanStats));
  result->spantype = (uint8) spantype;
  result->basetype = (uint8) spantype_basetype(spantype);
  if (span_stats_get_histograms(reader, result))
    return result;
  span_stats_free(result);
  /* The functions reading the WKB raise their own error */
  if (! reader->error)
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid bytes of the statistics of spans");
  return NULL;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Return the bytes of the statistics of spans, read back by
 * #span_stats_deserialize
 * @details The bytes are the same on every machine:
 * - the header of the statistics of every type: the magic `MS`, the version,
 *   the kind of the statistics, which is 1 for spans, and the byte order, which
 *   is 1 for little endian, a byte each, and the type of the values on 2 bytes,
 *   as the WKB of a value states them
 * - the number of entries of the histogram of the bounds on 4 bytes, and the
 *   WKB of each entry
 * - the number of entries of the histogram of the lengths on 4 bytes, and each
 *   entry as a double
 * @param[in] stats Statistics
 * @param[out] size_out Size of the result in bytes
 * @errval NULL
 */
uint8 *
span_stats_serialize(const SpanStats *stats, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL); VALIDATE_NOT_NULL(size_out, NULL);

  size_t size = STATS_HEADER_SIZE + span_stats_size(stats);
  uint8_t *result = palloc(size);
  uint8_t *pos = stats_put_header(STATS_KIND_SPAN, stats->spantype, result);
  pos = span_stats_put(stats, pos);
  assert((size_t) (pos - result) == size);
  *size_out = size;
  return result;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Return the statistics of spans written by #span_stats_serialize
 * @param[in] bytes Bytes
 * @param[in] size Size of the bytes
 * @errval NULL
 */
SpanStats *
span_stats_deserialize(const uint8 *bytes, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bytes, NULL);
  meos_wkb_parse_state reader;
  MeosType spantype = stats_get_header(bytes, size, STATS_KIND_SPAN, &reader);
  if (spantype == T_UNKNOWN)
    return NULL;
  if (! span_type(spantype))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid type of the statistics of spans: %s", meostype_name(spantype));
    return NULL;
  }

  SpanStats *result = span_stats_get(&reader, spantype);
  if (result && wkb_bytes_left(&reader) > 0)
  {
    span_stats_free(result);
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "The bytes of the statistics of spans are followed by other bytes");
    return NULL;
  }
  return result;
}

/*****************************************************************************/
