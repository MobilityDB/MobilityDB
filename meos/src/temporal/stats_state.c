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
 * @brief State of the aggregates building the statistics of values
 * @details The aggregates of the statistics of spans, of temporal values, and
 * of spatial values have the same state. Its transition and final functions
 * are those of each type, and the other functions are common to all of them.
 */

#include "temporal/stats_state.h"

/* C */
#include <assert.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/memutils.h>  /* MaxAllocSize */
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/span_stats.h"
#include "temporal/span.h"
#include "temporal/temporal.h"
#include "temporal/temporal_stats.h"
#include "temporal/type_inout.h"

/* Number of boxes of a new state */
#define STATS_STATE_INITIAL 64
/* The kind in the bytes of a state is the one of its statistics with this bit,
 * so that the reader of the ones refuses the bytes of the others */
#define STATS_KIND_STATE 0x80

/*****************************************************************************
 * Construction
 *****************************************************************************/

/**
 * @brief Return the size in bytes of the box a state keeps of a value
 */
static size_t
stats_state_box_size(uint8 kind, MeosType type)
{
  if (kind == STATS_KIND_SPATIAL)
    return sizeof(STBox);
  return (kind == STATS_KIND_TEMPORAL && tnumber_type(type)) ?
    2 * sizeof(Span) : sizeof(Span);
}

/**
 * @brief Return the maximum number of boxes of a state
 * @details The state is a single block of memory, which PostgreSQL limits to
 * MaxAllocSize.
 */
static int
stats_state_max_boxes(uint8 kind, MeosType type)
{
  return (int) ((MaxAllocSize - MAXALIGN(sizeof(StatsState))) /
    stats_state_box_size(kind, type));
}

/**
 * @brief Ensure that a state has space for a number of values more
 */
static bool
ensure_stats_state_space(const StatsState *state, int count, int nboxes)
{
  if (count <= INT_MAX - state->count &&
      nboxes <= stats_state_max_boxes(state->kind, state->type) -
        state->nboxes)
    return true;
  meos_error(ERROR, MEOS_ERR_VALUE_OUT_OF_RANGE,
    "Too many values for their statistics");
  return false;
}

/**
 * @brief Return a state without values
 * @param[in] kind Kind of the statistics
 * @param[in] type,srid,geodetic Type, SRID, and geodetic flag of the values
 * @param[in] nbins Number of bins
 * @param[in] maxboxes Number of boxes to have space for
 */
StatsState *
stats_state_make(uint8 kind, MeosType type, int32_t srid, bool geodetic,
  int nbins, int maxboxes)
{
  maxboxes = Max(maxboxes, STATS_STATE_INITIAL);
  StatsState *result = palloc(MAXALIGN(sizeof(StatsState)) +
    stats_state_box_size(kind, type) * (size_t) maxboxes);
  memset(result, 0, sizeof(StatsState));
  result->kind = kind;
  result->type = (uint8) type;
  result->srid = srid;
  result->geodetic = geodetic;
  result->nbins = nbins;
  result->maxboxes = maxboxes;
  return result;
}

/**
 * @brief Return the state with space for a number of boxes more, the state
 * being freed when it is another one
 * @pre The state can have these boxes, see #ensure_stats_state_space
 */
static StatsState *
stats_state_enlarge(StatsState *state, int nboxes)
{
  int64 needed = (int64) state->nboxes + nboxes;
  if (needed <= state->maxboxes)
    return state;
  int64 maxboxes = Min(Max(needed, (int64) state->maxboxes * 2),
    stats_state_max_boxes(state->kind, state->type));
  state = repalloc(state, MAXALIGN(sizeof(StatsState)) +
    stats_state_box_size(state->kind, state->type) * (size_t) maxboxes);
  state->maxboxes = (int) maxboxes;
  return state;
}

/**
 * @brief Count one value more in a state and return the place of its box,
 * which the caller writes
 * @param[in,out] state State, which is another one when its space is full
 */
void *
stats_state_add(StatsState **state)
{
  *state = stats_state_enlarge(*state, 1);
  size_t size = stats_state_box_size((*state)->kind, (*state)->type);
  void *result = (char *) STATS_STATE_BOXES(*state) +
    size * (size_t) (*state)->nboxes;
  memset(result, 0, size);
  (*state)->nboxes++;
  (*state)->count++;
  return result;
}

/**
 * @brief Ensure that a state is one of the statistics of a kind
 */
bool
ensure_stats_state_kind(const StatsState *state, uint8 kind)
{
  if (state->kind == kind)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The state holds the values of different statistics");
  return false;
}

/**
 * @brief Ensure that a state takes one more value of a type
 */
bool
ensure_stats_state(const StatsState *state, uint8 kind, MeosType type)
{
  return ensure_stats_state_kind(state, kind) &&
    ensure_same_stats_type(state->type, type) &&
    ensure_stats_state_space(state, 1, 1);
}

/*****************************************************************************
 * Transition and final functions of spans and temporal values
 *****************************************************************************/

/**
 * @ingroup meos_setspan_stats
 * @brief Transition function of the aggregate building the statistics of
 * spans
 * @param[in,out] state Current aggregate state @nullable
 * @param[in] s Span
 * @param[in] nbins Number of bins of #span_stats_make, read from the first
 * value
 * @return The state holding the value too, which is another one when the
 * space of the first one is full, the first one being freed
 * @errval NULL
 * @csqlfn #Span_stats_transfn()
 * @csqlaggfn #spanStatsTransition()
 */
StatsState *
span_stats_transfn(StatsState *state, const Span *s, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(s, NULL);
  if (! state)
  {
    if (! ensure_positive(nbins))
      return NULL;
    state = stats_state_make(STATS_KIND_SPAN, s->spantype, 0, false, nbins, 0);
  }
  else if (! ensure_stats_state(state, STATS_KIND_SPAN, s->spantype))
    return NULL;
  Span *box = stats_state_add(&state);
  *box = *s;
  return state;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Final function of the aggregate building the statistics of
 * spans
 * @details The statistics are those #span_stats_make returns for the array of
 * the values.
 * @param[in] state Current aggregate state
 * @errval NULL
 * @csqlfn #Span_stats_finalfn()
 */
SpanStats *
span_stats_finalfn(const StatsState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL);
  if (! ensure_stats_state_kind(state, STATS_KIND_SPAN))
    return NULL;
  return span_stats_make(STATS_STATE_BOXES(state), state->count, state->nbins);
}

/**
 * @ingroup meos_temporal_stats
 * @brief Transition function of the aggregate building the statistics of
 * temporal values
 * @param[in,out] state Current aggregate state @nullable
 * @param[in] temp Temporal value
 * @param[in] nbins Number of bins of #temporal_stats_make, read from the first
 * value
 * @return The state holding the value too, which is another one when the
 * space of the first one is full, the first one being freed
 * @errval NULL
 * @csqlfn #Temporal_stats_transfn()
 * @csqlaggfn #temporalStatsTransition()
 */
StatsState *
temporal_stats_transfn(StatsState *state, const Temporal *temp, int nbins)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! state)
  {
    if (! ensure_positive(nbins))
      return NULL;
    state = stats_state_make(STATS_KIND_TEMPORAL, temp->temptype, 0, false,
      nbins, 0);
  }
  else if (! ensure_stats_state(state, STATS_KIND_TEMPORAL, temp->temptype))
    return NULL;
  Span *boxes = stats_state_add(&state);
  temporal_set_tstzspan(temp, &boxes[0]);
  if (tnumber_type(temp->temptype))
    tnumber_set_span(temp, &boxes[1]);
  return state;
}

/**
 * @ingroup meos_temporal_stats
 * @brief Final function of the aggregate building the statistics of
 * temporal values
 * @details The statistics are those #temporal_stats_make returns for the array
 * of the values.
 * @param[in] state Current aggregate state
 * @errval NULL
 * @csqlfn #Temporal_stats_finalfn()
 */
TemporalStats *
temporal_stats_finalfn(const StatsState *state)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL);
  if (! ensure_stats_state_kind(state, STATS_KIND_TEMPORAL))
    return NULL;
  return temporal_stats_make_spans(STATS_STATE_BOXES(state), state->count,
    state->nbins, state->type);
}

/*****************************************************************************
 * Combination and bytes
 *****************************************************************************/

/**
 * @ingroup meos_setspan_stats
 * @brief Combine function of the aggregates building statistics
 * @param[in,out] state1 Current aggregate state @nullable
 * @param[in] state2 Aggregate state to combine with the first one @nullable
 * @return The state holding the values of both, which is the first state when
 * it has space for the values of the second one and a NEW state otherwise, the
 * first state being freed; the second state is left to the caller
 * @errval NULL
 * @csqlfn #Stats_combinefn()
 */
StatsState *
stats_combinefn(StatsState *state1, const StatsState *state2)
{
  if (! state2)
    return state1;
  if (! state1)
  {
    size_t size = MAXALIGN(sizeof(StatsState)) +
      stats_state_box_size(state2->kind, state2->type) *
      (size_t) state2->maxboxes;
    StatsState *result = palloc(size);
    size -= stats_state_box_size(state2->kind, state2->type) *
      (size_t) (state2->maxboxes - state2->nboxes);
    memcpy(result, state2, size);
    return result;
  }
  if (! ensure_stats_state_kind(state2, state1->kind) ||
      ! ensure_same_stats_type(state1->type, state2->type))
    return NULL;
  if (state1->srid != state2->srid ||
      state1->geodetic != state2->geodetic)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The states hold values of different spatial reference systems");
    return NULL;
  }
  if (! ensure_stats_state_space(state1, state2->count, state2->nboxes))
    return NULL;
  state1 = stats_state_enlarge(state1, state2->nboxes);
  size_t size = stats_state_box_size(state1->kind, state1->type);
  memcpy((char *) STATS_STATE_BOXES(state1) + size * (size_t) state1->nboxes,
    STATS_STATE_BOXES(state2), size * (size_t) state2->nboxes);
  state1->nboxes += state2->nboxes;
  state1->count += state2->count;
  return state1;
}

/**
 * @brief Return the size of the bytes of each box of a state
 */
static size_t
stats_state_entry_size(const StatsState *state)
{
  /* Whether the box has Z, and its six bounds */
  if (state->kind == STATS_KIND_SPATIAL)
    return MEOS_WKB_INT4_SIZE + 6 * MEOS_WKB_DOUBLE_SIZE;
  if (state->nboxes == 0)
    return 1;
  const Span *spans = STATS_STATE_BOXES(state);
  size_t result = span_to_wkb_size(&spans[0], false);
  if (state->kind == STATS_KIND_TEMPORAL && tnumber_type(state->type))
    result += span_to_wkb_size(&spans[1], false);
  return result;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Return the bytes of the state of an aggregate building statistics,
 * read back by #statsstate_deserialize
 * @details The bytes are the same on every machine: the header of the
 * statistics #span_stats_serialize states, whose kind has its high bit set,
 * then the SRID, the geodetic flag, the number of bins, of values, and of
 * boxes as `int32`, and the boxes. A span is its WKB; the box of a temporal
 * number is the WKB of its period and of its value span; and the box of a
 * spatial value is an `int32`, 1 when it has Z, and its bounds as `float64`.
 * @param[in] state State
 * @param[out] size_out Size of the result in bytes
 * @errval NULL
 * @csqlfn #Statsstate_serialize()
 */
uint8 *
statsstate_serialize(const StatsState *state, size_t *size_out)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(state, NULL); VALIDATE_NOT_NULL(size_out, NULL);

  size_t size = STATS_HEADER_SIZE + 5 * MEOS_WKB_INT4_SIZE +
    stats_state_entry_size(state) * (size_t) state->nboxes;
  uint8_t *result = palloc(size);
  uint8_t *pos = stats_put_header(state->kind | STATS_KIND_STATE, state->type,
    result);
  pos = int32_to_wkb_buf(state->srid, pos, WKB_NDR);
  pos = int32_to_wkb_buf(state->geodetic ? 1 : 0, pos, WKB_NDR);
  pos = int32_to_wkb_buf(state->nbins, pos, WKB_NDR);
  pos = int32_to_wkb_buf(state->count, pos, WKB_NDR);
  pos = int32_to_wkb_buf(state->nboxes, pos, WKB_NDR);
  if (state->kind == STATS_KIND_SPATIAL)
  {
    const STBox *boxes = STATS_STATE_BOXES(state);
    for (int i = 0; i < state->nboxes; i++)
    {
      const STBox *b = &boxes[i];
      const double bounds[6] = {b->xmin, b->xmax, b->ymin, b->ymax, b->zmin,
        b->zmax};
      pos = int32_to_wkb_buf(MEOS_FLAGS_GET_Z(b->flags) ? 1 : 0, pos, WKB_NDR);
      for (int j = 0; j < 6; j++)
        pos = double_to_wkb_buf(bounds[j], pos, WKB_NDR);
    }
  }
  else
  {
    const Span *spans = STATS_STATE_BOXES(state);
    size_t nspans = (size_t) state->nboxes *
      (stats_state_box_size(state->kind, state->type) / sizeof(Span));
    for (size_t i = 0; i < nspans; i++)
      pos = span_to_wkb_buf(&spans[i], pos, WKB_NDR, false);
  }
  assert((size_t) (pos - result) == size);
  *size_out = size;
  return result;
}

/**
 * @brief Read the box of a spatial value of the bytes of a state
 * @return False if the bytes are not those of a box
 */
static bool
stats_state_get_stbox(meos_wkb_parse_state *reader, int32_t srid,
  bool geodetic, STBox *result)
{
  double *bounds[6] = {&result->xmin, &result->xmax, &result->ymin,
    &result->ymax, &result->zmin, &result->zmax};
  int32_t hasz = int32_from_wkb_state(reader);
  if (reader->error || (hasz != 0 && hasz != 1))
    return false;
  for (int j = 0; j < 6; j++)
  {
    *bounds[j] = double_from_wkb_state(reader);
    if (reader->error || (j % 2 == 1 && *bounds[j - 1] > *bounds[j]))
      return false;
  }
  result->srid = srid;
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_Z(result->flags, hasz == 1);
  MEOS_FLAGS_SET_GEODETIC(result->flags, geodetic);
  return true;
}

/**
 * @brief Read the values of the bytes of a state after their header
 * @return NULL if the bytes are not those of a state
 */
static StatsState *
stats_state_get(meos_wkb_parse_state *reader, uint8 kind, MeosType type)
{
  int32_t head[5];
  for (int i = 0; i < 5; i++)
  {
    head[i] = int32_from_wkb_state(reader);
    if (reader->error)
      return NULL;
  }
  int32_t srid = head[0], geodetic = head[1], nbins = head[2], count = head[3],
    nboxes = head[4];
  /* Only spatial values may have no box, those that are empty or not finite. A
   * box has one byte or more, so the bytes left bound their number */
  if ((geodetic != 0 && geodetic != 1) ||
      (kind != STATS_KIND_SPATIAL && geodetic) ||
      (geo_basetype(type) && geodetic != (type == T_GEOGRAPHY)) ||
      nbins < 1 || count < 1 ||
      nboxes < 0 || nboxes > count ||
      (kind != STATS_KIND_SPATIAL && nboxes != count) ||
      nboxes > stats_state_max_boxes(kind, type) ||
      (size_t) nboxes > wkb_bytes_left(reader))
    return NULL;

  StatsState *result = stats_state_make(kind, type, srid, geodetic == 1, nbins,
    STATS_STATE_INITIAL);
  bool valid = true;
  for (int i = 0; valid && i < nboxes; i++)
  {
    void *box = stats_state_add(&result);
    if (kind == STATS_KIND_SPATIAL)
      valid = stats_state_get_stbox(reader, srid, geodetic == 1, box);
    else
    {
      Span *spans = box;
      valid = stats_get_span(reader, kind == STATS_KIND_SPAN ?
        type : T_TSTZSPAN, &spans[0]);
      if (valid && kind == STATS_KIND_TEMPORAL && tnumber_type(type))
        valid = stats_get_span(reader,
          basetype_spantype(temptype_basetype(type)),
          &spans[1]);
    }
  }
  if (! valid || wkb_bytes_left(reader) > 0)
  {
    pfree(result);
    return NULL;
  }
  result->count = count;
  return result;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Return the state of an aggregate building statistics written by
 * #statsstate_serialize
 * @param[in] bytes Bytes
 * @param[in] size Size of the bytes
 * @errval NULL
 * @csqlfn #Statsstate_deserialize()
 */
StatsState *
statsstate_deserialize(const uint8 *bytes, size_t size)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(bytes, NULL);
  uint8 kind = (size < STATS_PREFIX_SIZE) ? 0 : bytes[3] & ~STATS_KIND_STATE;
  meos_wkb_parse_state reader;
  MeosType type = stats_get_header(bytes, size, kind | STATS_KIND_STATE,
    &reader);
  if (type == T_UNKNOWN)
    return NULL;
  bool valid = (kind == STATS_KIND_SPAN && span_type(type)) ||
    (kind == STATS_KIND_TEMPORAL && temporal_type(type)) ||
    (kind == STATS_KIND_SPATIAL && (tspatial_type(type) ||
      geo_basetype(type)));
  StatsState *result = valid ? stats_state_get(&reader, kind, type) : NULL;
  if (! result && (! valid || ! reader.error))
    meos_error(ERROR, MEOS_ERR_WKB_INPUT,
      "Invalid bytes of the state of an aggregate of statistics");
  return result;
}

/*****************************************************************************/
