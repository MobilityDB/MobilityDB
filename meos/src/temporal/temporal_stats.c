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
 * @brief Statistics of temporal values from which the selectivity of their
 * operators is estimated
 * @details The statistics of temporal values are the statistics of spans of
 * their time dimension and, for temporal numbers, of their value dimension.
 */

#include "temporal/temporal_stats.h"

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/temporal.h"

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @brief Return the statistics of temporal values from their bounding spans
 * @param[in] boxes For each value its period, which its value span follows
 * when the values are temporal numbers
 * @param[in] count Number of values
 * @param[in] nbins Maximum number of bins of a histogram
 * @param[in] temptype Type of the values
 */
TemporalStats *
temporal_stats_make_spans(const Span *boxes, int count, int nbins,
  MeosType temptype)
{
  TemporalStats *result = palloc0(sizeof(TemporalStats));
  result->temptype = (uint8) temptype;
  if (! tnumber_type(temptype))
  {
    result->time = span_stats_make(boxes, count, nbins);
    return result;
  }
  Span *spans = palloc(sizeof(Span) * count);
  for (int i = 0; i < count; i++)
    spans[i] = boxes[2 * i];
  result->time = span_stats_make(spans, count, nbins);
  for (int i = 0; i < count; i++)
    spans[i] = boxes[2 * i + 1];
  result->value = span_stats_make(spans, count, nbins);
  pfree(spans);
  return result;
}

/**
 * @ingroup meos_temporal_stats
 * @brief Return the statistics of an array of temporal values
 * @details The statistics hold those #span_stats_make computes for the
 * bounding periods of the values and, for temporal numbers, for their value
 * spans.
 * @param[in] temparr Array of temporal values of the same type
 * @param[in] count Number of elements in the array
 * @param[in] nbins Maximum number of bins of a histogram
 * @errval NULL
 */
TemporalStats *
temporal_stats_make(Temporal **temparr, int count, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temparr, NULL);
  if (! ensure_not_empty_array(count) || ! ensure_positive(nbins))
    return NULL;
  for (int i = 0; i < count; i++)
  {
    VALIDATE_NOT_NULL(temparr[i], NULL);
    if (! ensure_same_temporal_type(temparr[0], temparr[i]))
      return NULL;
  }

  bool tnumber = tnumber_type(temparr[0]->temptype);
  int nspans = tnumber ? 2 : 1;
  Span *boxes = palloc(sizeof(Span) * count * nspans);
  for (int i = 0; i < count; i++)
  {
    temporal_set_tstzspan(temparr[i], &boxes[i * nspans]);
    if (tnumber)
      tnumber_set_span(temparr[i], &boxes[i * nspans + 1]);
  }
  TemporalStats *result = temporal_stats_make_spans(boxes, count, nbins,
    temparr[0]->temptype);
  pfree(boxes);
  return result;
}

/**
 * @ingroup meos_temporal_stats
 * @brief Free the statistics of an array of temporal values
 * @param[in] stats Statistics @nullable @freed
 */
void
temporal_stats_free(TemporalStats *stats)
{
  if (! stats)
    return;
  span_stats_free(stats->value);
  span_stats_free(stats->time);
  pfree(stats);
  return;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @brief Return a copy of the statistics of spans
 */
static SpanStats *
span_stats_copy(const SpanStats *stats)
{
  SpanStats *result = palloc(sizeof(SpanStats));
  *result = *stats;
  int count;
  result->bounds = span_stats_bounds(stats, &count);
  result->lengths = span_stats_lengths(stats, &count);
  return result;
}

/**
 * @ingroup meos_temporal_stats
 * @brief Return a copy of the statistics of the bounding periods of temporal
 * values
 * @param[in] stats Statistics
 * @errval NULL
 * @csqlfn #Temporal_stats_time()
 */
SpanStats *
temporal_stats_time(const TemporalStats *stats)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL);
  return span_stats_copy(stats->time);
}

/**
 * @ingroup meos_temporal_stats
 * @brief Return a copy of the statistics of the value spans of temporal
 * numbers
 * @details The values of the other temporal types have no span and raise an
 * error.
 * @param[in] stats Statistics
 * @errval NULL
 * @csqlfn #Temporal_stats_value()
 */
SpanStats *
temporal_stats_value(const TemporalStats *stats)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL);
  if (! ensure_tnumber_type(stats->temptype))
    return NULL;
  return span_stats_copy(stats->value);
}

/*****************************************************************************
 * Input and output of the bytes
 *****************************************************************************/

/**
 * @ingroup meos_temporal_stats
 * @brief Return the bytes of the statistics of temporal values, read back by
 * #temporal_stats_deserialize
 * @details The bytes are the same on every machine:
 * - the header of the statistics of every type, as #span_stats_serialize
 *   states it, whose kind is 2 and whose type is that of the temporal values
 * - for temporal numbers, the two histograms of the value spans, as
 *   #span_stats_serialize writes them after its header
 * - the two histograms of the bounding periods, written likewise
 * @param[in] stats Statistics
 * @param[out] size_out Size of the result in bytes
 * @errval NULL
 */
uint8 *
temporal_stats_serialize(const TemporalStats *stats, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, NULL); VALIDATE_NOT_NULL(size_out, NULL);

  size_t size = STATS_HEADER_SIZE + span_stats_size(stats->time) +
    (stats->value ? span_stats_size(stats->value) : 0);
  uint8_t *result = palloc(size);
  uint8_t *pos = stats_put_header(STATS_KIND_TEMPORAL, stats->temptype,
    result);
  if (stats->value)
    pos = span_stats_put(stats->value, pos);
  pos = span_stats_put(stats->time, pos);
  assert((size_t) (pos - result) == size);
  *size_out = size;
  return result;
}

/**
 * @ingroup meos_temporal_stats
 * @brief Return the statistics of temporal values written by
 * #temporal_stats_serialize
 * @param[in] bytes Bytes
 * @param[in] size Size of the bytes
 * @errval NULL
 */
TemporalStats *
temporal_stats_deserialize(const uint8 *bytes, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bytes, NULL);
  meos_wkb_parse_state reader;
  MeosType temptype = stats_get_header(bytes, size, STATS_KIND_TEMPORAL,
    &reader);
  if (temptype == T_UNKNOWN)
    return NULL;
  if (! temporal_type(temptype))
  {
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid type of the statistics of temporal values: %s",
      meostype_name(temptype));
    return NULL;
  }

  TemporalStats *result = palloc0(sizeof(TemporalStats));
  result->temptype = (uint8) temptype;
  bool tnumber = tnumber_type(temptype);
  if (tnumber)
    result->value = span_stats_get(&reader,
      basetype_spantype(temptype_basetype(temptype)));
  if (! tnumber || result->value)
    result->time = span_stats_get(&reader, T_TSTZSPAN);
  /* #span_stats_get raises its own error */
  if (! result->time)
  {
    temporal_stats_free(result);
    return NULL;
  }
  if (wkb_bytes_left(&reader) > 0)
  {
    temporal_stats_free(result);
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "The bytes of the statistics of temporal values are followed by other "
      "bytes");
    return NULL;
  }
  return result;
}

/*****************************************************************************/
