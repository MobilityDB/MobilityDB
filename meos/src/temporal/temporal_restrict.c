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
 * @brief Restriction functions for temporal values
 */

#include "temporal/temporal_restrict.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <utils/float.h>
#include <utils/timestamp.h>
#include <utils/varlena.h>
#include <common/hashfn.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/doublen.h"
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/tinstant.h"
#include "temporal/temporal_boxops.h"
#include "temporal/tsequence.h"
#include "temporal/tsequenceset.h"
#include "temporal/type_util.h"
#include "temporal/type_parser.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"

/*****************************************************************************
 * Bounding box tests for the restriction functions
 *****************************************************************************/

/**
 * @brief Return true if the bounding box of a temporal value contains a base
 * value
 */
bool
temporal_bbox_restrict_value(const Temporal *temp, Datum value)
{
  assert(temp);

  /* Bounding box test */
  if (tnumber_type(temp->temptype))
  {
    Span span1, span2;
    tnumber_set_span(temp, &span1);
    value_set_span(value, temptype_basetype(temp->temptype), &span2);
    return contains_span_span(&span1, &span2);
  }
  if (tspatial_type(temp->temptype))
  {
    MeosType basetype = temptype_basetype(temp->temptype);
    assert(tspatial_srid(temp) == spatial_srid(value, basetype));
    if (tgeo_type_all(temp->temptype))
    {
      /* Test that the geometry is not empty */
      GSERIALIZED *gs = DatumGetGserializedP(value);
      assert(MEOS_FLAGS_GET_Z(temp->flags) == FLAGS_GET_Z(gs->gflags));
      if (gserialized_is_empty(gs))
        return false;
    }
    if (temp->subtype != TINSTANT)
    {
      STBox box1, box2;
      tspatial_set_stbox(temp, &box1);
      spatial_set_stbox(value, basetype, &box2);
      return contains_stbox_stbox(&box1, &box2);
    }
  }
  return true;
}

/**
 * @brief Return true if the bounding box of the temporal number overlaps the
 * span of base values
 */
bool
tnumber_bbox_restrict_span(const Temporal *temp, const Span *s)
{
  assert(temp); assert(s);
  assert(tnumber_type(temp->temptype));
  /* Bounding box test */
  TBox box1, box2;
  tnumber_set_tbox(temp, &box1);
  numspan_set_tbox(s, &box2);
  return overlaps_tbox_tbox(&box1, &box2);
}

/*****************************************************************************
 * Restriction Functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a base value
 * @param[in] temp Temporal value
 * @param[in] value Value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note This function does a bounding box test for the temporal types
 * different from instant. The singleton tests are done in the functions for
 * the specific temporal types.
 * @csqlfn #Temporal_at_value(), #Temporal_minus_value()
 */
Temporal *
temporal_restrict_value(const Temporal *temp, Datum value, bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); 
  if (tspatial_type(temp->temptype))
  {
    MeosType basetype = temptype_basetype(temp->temptype);
    if (! ensure_same_srid(tspatial_srid(temp),
            spatial_srid(value, basetype)) ||
        ! ensure_same_spatial_dimensionality(temp->flags,
            spatial_flags(value, basetype)))
      return NULL;
  }

  /* A value carrying a reference geometry is restricted on the base values it
   * interpolates, and the geometry rides through the operation unchanged */
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  /* Bounding box test */
  interpType interp = MEOS_FLAGS_GET_INTERP(work->flags);
  if (! temporal_bbox_restrict_value(work, value))
    result = atfunc ? NULL :
      ((work->subtype != TSEQUENCE ||
          MEOS_FLAGS_DISCRETE_INTERP(work->flags)) ?
        temporal_copy(work) :
        (Temporal *) tsequence_as_tsequenceset((TSequence *) work));

  /* For the minus of a spatial type, the direct per-segment restriction splits
   * every segment and normalises the pieces back with a per-merge collinearity
   * test on the spatial base value. Route the minus through the time complement
   * of the at-restriction instead: the at-restriction finds the same crossings
   * but builds a small result, and the time-based minus rebuilds the kept
   * intervals without the value-driven re-split and normalisation. */
  else if (! atfunc && tspatial_type(work->temptype))
  {
    Temporal *at = temporal_restrict_value(work, value, REST_AT);
    if (at == NULL)
      result = (work->subtype != TSEQUENCE ||
          MEOS_FLAGS_DISCRETE_INTERP(work->flags)) ?
        temporal_copy(work) :
        (Temporal *) tsequence_as_tsequenceset((TSequence *) work);
    else
    {
      SpanSet *ss = temporal_time(at);
      result = temporal_restrict_tstzspanset(work, ss, REST_MINUS);
      pfree(at); pfree(ss);
    }
  }

  else
  {
    assert(temptype_subtype(work->subtype));
    switch (work->subtype)
    {
      case TINSTANT:
        result = (Temporal *) tinstant_restrict_value((TInstant *) work, value,
          atfunc);
        break;
      case TSEQUENCE:
        result = (interp == DISCRETE) ?
          (Temporal *) tdiscseq_restrict_value((TSequence *) work, value,
            atfunc) :
          (Temporal *) tcontseq_restrict_value((TSequence *) work, value,
            atfunc);
        break;
      default: /* TSEQUENCESET */
        result = (Temporal *) tsequenceset_restrict_value((TSequenceSet *) work,
          value, atfunc);
    }
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Return true if the bounding boxes of a temporal value and a set
 * overlap
 * @param[in] temp Temporal value
 * @param[in] s Set
 */
bool
temporal_bbox_restrict_set(const Temporal *temp, const Set *s)
{
  assert(temp); assert(s);
  /* Bounding box test */
  if (tnumber_type(temp->temptype))
  {
    Span span1, span2;
    tnumber_set_span(temp, &span1);
    set_set_span(s, &span2);
    return overlaps_span_span(&span1, &span2);
  }
  /* The test reads the box the SET stores, so it asks the catalog whether the
   * set stores one: a spatial set whose elements carry an SRID need not bound
   * itself with an STBox, and a point cloud set stores no box at all */
  if (tspatial_type(temp->temptype) && temp->subtype != TINSTANT &&
      type_bboxtype(s->settype) == T_STBOX)
  {
    STBox box;
    tspatial_set_stbox(temp, &box);
    /* The set bounds every value the restriction may match, so what excludes
     * the temporal value is the two boxes standing apart, exactly as the
     * numeric branch above reads it. Asking the temporal box to CONTAIN the
     * set box makes one set element lying outside the temporal extent discard
     * the elements that do lie inside it, and a restriction to a larger set
     * answers less than a restriction to a smaller one */
    return overlaps_stbox_stbox(&box, (STBox *) SET_BBOX_PTR(s));
  }
  return true;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a set of base
 * values
 * @param[in] temp Temporal value
 * @param[in] s Set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_values(), #Temporal_minus_values()
 */
Temporal *
temporal_restrict_values(const Temporal *temp, const Set *s, bool atfunc)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_set(temp, s) ||
     (tspatial_type(temp->temptype) && 
      (! ensure_same_srid(tspatial_srid(temp), spatialset_srid(s)) ||
       ! ensure_same_spatial_dimensionality(temp->flags, s->flags))))
    return NULL;

  /* Singleton set */
  if (s->count == 1)
    return temporal_restrict_value(temp, SET_VAL_N(s, 0), atfunc);

  /* A value carrying a reference geometry is restricted on the base values it
   * interpolates, and the geometry rides through the operation unchanged */
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  /* Bounding box test */
  interpType interp = MEOS_FLAGS_GET_INTERP(work->flags);
  if (! temporal_bbox_restrict_set(work, s))
    result = atfunc ? NULL :
      ((work->subtype != TSEQUENCE) ? temporal_copy(work) :
        (Temporal *) tsequence_as_tsequenceset((TSequence *) work));
  else
  {
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_restrict_values((TInstant *) work, s,
        atfunc);
      break;
    case TSEQUENCE:
      result = (interp == DISCRETE) ?
        (Temporal *) tdiscseq_restrict_values((TSequence *) work, s, atfunc) :
        (Temporal *) tcontseq_restrict_values((TSequence *) work, s, atfunc);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_restrict_values((TSequenceSet *) work,
        s, atfunc);
  }
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a span of base
 * values
 * @param[in] temp Temporal value
 * @param[in] s Span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Tnumber_at_span(), #Tnumber_minus_span()
 */
Temporal *
tnumber_restrict_span(const Temporal *temp, const Span *s, bool atfunc)
{
  assert(temp); assert(s);
  assert(tnumber_type(temp->temptype));
  /* Bounding box test */
  interpType interp = MEOS_FLAGS_GET_INTERP(temp->flags);
  if (! tnumber_bbox_restrict_span(temp, s))
  {
    if (atfunc)
      return NULL;
    else
      return (temp->subtype == TSEQUENCE && interp != DISCRETE) ?
        (Temporal *) tsequence_as_tsequenceset((TSequence *) temp) :
        temporal_copy(temp);
  }

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tnumberinst_restrict_span((TInstant *) temp,
        s, atfunc);
    case TSEQUENCE:
      return (interp == DISCRETE) ?
        (Temporal *) tnumberseq_disc_restrict_span((TSequence *) temp, s,
          atfunc) :
        (Temporal *) tnumberseq_cont_restrict_span((TSequence *) temp, s,
          atfunc);
    default: /* TSEQUENCESET */
      return (Temporal *) tnumberseqset_restrict_span((TSequenceSet *) temp, s,
        atfunc);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a span set
 * @param[in] temp Temporal value
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Tnumber_at_spanset(), #Tnumber_minus_spanset()
 */
Temporal *
tnumber_restrict_spanset(const Temporal *temp, const SpanSet *ss, bool atfunc)
{
  assert(temp); assert(ss);
  assert(tnumber_type(temp->temptype));
  /* Bounding box test */
  Span s;
  tnumber_set_span(temp, &s);
  interpType interp = MEOS_FLAGS_GET_INTERP(temp->flags);
  if (! overlaps_span_span(&s, &ss->span))
  {
    if (atfunc)
      return NULL;
    else
    {
      if (temp->subtype == TSEQUENCE && interp != DISCRETE)
        return (Temporal *) tsequence_as_tsequenceset((TSequence *) temp);
      else
        return temporal_copy(temp);
    }
  }

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return (Temporal *) tnumberinst_restrict_spanset((TInstant *) temp, ss,
        atfunc);
    case TSEQUENCE:
      return (interp == DISCRETE) ?
        (Temporal *) tnumberseq_disc_restrict_spanset((TSequence *) temp, ss,
          atfunc) :
        (Temporal *) tnumberseq_cont_restrict_spanset((TSequence *) temp, ss,
          atfunc);
    default: /* TSEQUENCESET */
      return (Temporal *) tnumberseqset_restrict_spanset((TSequenceSet *) temp,
        ss, atfunc);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a minimum base value
 * @param[in] temp Temporal value
 * @param[in] min True if the restriction is wrt min, false for max
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_min(), #Temporal_at_max(), #Temporal_minus_min(),
 *   #Temporal_minus_max()
 */
Temporal *
temporal_restrict_minmax(const Temporal *temp, bool min, bool atfunc)
{
  assert(temp);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return atfunc ? (Temporal *) tinstant_copy((TInstant *) temp) : NULL;
    case TSEQUENCE:
      return MEOS_FLAGS_DISCRETE_INTERP(temp->flags) ?
        (Temporal *) tdiscseq_restrict_minmax((TSequence *) temp, min, atfunc) :
        (Temporal *) tcontseq_restrict_minmax((TSequence *) temp, min, atfunc);
    default: /* TSEQUENCESET */
      return (Temporal *) tsequenceset_restrict_minmax((TSequenceSet *) temp,
        min, atfunc);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to a timestamp
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_timestamptz(), Temporal_minus_timestamptz()
 */
Temporal *
temporal_restrict_timestamptz(const Temporal *temp, TimestampTz t, bool atfunc)
{
  assert(temp);
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_restrict_timestamptz((TInstant *) work, t,
        atfunc);
      break;
    case TSEQUENCE:
    {
      if (MEOS_FLAGS_DISCRETE_INTERP(work->flags))
        result = atfunc ?
          (Temporal *) tdiscseq_at_timestamptz((TSequence *) work, t) :
          (Temporal *) tdiscseq_minus_timestamptz((TSequence *) work, t);
      else
        result = atfunc ?
          (Temporal *) tcontseq_at_timestamptz((TSequence *) work, t) :
          (Temporal *) tcontseq_minus_timestamptz((TSequence *) work, t);
      break;
    }
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_restrict_timestamptz(
        (TSequenceSet *) work, t, atfunc);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a copy of the value of a temporal value
 * at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] result Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
temporal_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  Datum *result)
{
  assert(temp); assert(result);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tinstant_value_at_timestamptz((TInstant *) temp, t, result);
    case TSEQUENCE:
      return MEOS_FLAGS_DISCRETE_INTERP(temp->flags) ?
        tdiscseq_value_at_timestamptz((TSequence *) temp, t, result) :
        tsequence_value_at_timestamptz((TSequence *) temp, t, strict, result);
    default: /* TSEQUENCESET */
      return tsequenceset_value_at_timestamptz((TSequenceSet *) temp, t,
        strict, result);
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a timestamp set
 * @param[in] temp Temporal value
 * @param[in] s Set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzset(), #Temporal_minus_tstzset()
 */
Temporal *
temporal_restrict_tstzset(const Temporal *temp, const Set *s, bool atfunc)
{
  assert(temp); assert(s);
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_restrict_tstzset((TInstant *) work, s,
        atfunc);
      break;
    case TSEQUENCE:
    {
      if (MEOS_FLAGS_DISCRETE_INTERP(work->flags))
        result = (Temporal *) tdiscseq_restrict_tstzset((TSequence *) work, s,
          atfunc);
      else
        result = atfunc ?
          (Temporal *) tcontseq_at_tstzset((TSequence *) work, s) :
          (Temporal *) tcontseq_minus_tstzset((TSequence *) work, s);
      break;
    }
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_restrict_tstzset(
        (TSequenceSet *) work, s, atfunc);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a timestamptz span
 * @param[in] temp Temporal value
 * @param[in] s Span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzspan(), #Temporal_minus_tstzspan()
 */
Temporal *
temporal_restrict_tstzspan(const Temporal *temp, const Span *s, bool atfunc)
{
  assert(temp); assert(s);
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_restrict_tstzspan(
        (TInstant *) work, s, atfunc);
      break;
    case TSEQUENCE:
      result = tsequence_restrict_tstzspan((TSequence *) work, s, atfunc);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_restrict_tstzspan(
        (TSequenceSet *) work, s, atfunc);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a span set
 * @param[in] temp Temporal value
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
temporal_restrict_tstzspanset(const Temporal *temp, const SpanSet *ss,
  bool atfunc)
{
  assert(temp); assert(ss);
  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_restrict_tstzspanset(
        (TInstant *) work, ss, atfunc);
      break;
    case TSEQUENCE:
      result = tsequence_restrict_tstzspanset((TSequence *) work, ss, atfunc);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_restrict_tstzspanset(
        (TSequenceSet *) work, ss, atfunc);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/

/**
 * @brief Return the timestamp of the last instant of a continuous sequence
 * at or before a timestamp, or of its first instant where none is
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 */
static TimestampTz
tcontseq_instant_before(const TSequence *seq, TimestampTz t)
{
  int lo = 0, hi = seq->count - 1;
  while (lo < hi)
  {
    int mid = (lo + hi + 1) / 2;
    if (TSEQUENCE_INST_N(seq, mid)->t <= t)
      lo = mid;
    else
      hi = mid - 1;
  }
  return TSEQUENCE_INST_N(seq, lo)->t;
}

/**
 * @brief Return the timestamp of the first instant of a continuous sequence
 * at or after a timestamp, or of its last instant where none is
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 */
static TimestampTz
tcontseq_instant_after(const TSequence *seq, TimestampTz t)
{
  int lo = 0, hi = seq->count - 1;
  while (lo < hi)
  {
    int mid = (lo + hi) / 2;
    if (TSEQUENCE_INST_N(seq, mid)->t >= t)
      hi = mid;
    else
      lo = mid + 1;
  }
  return TSEQUENCE_INST_N(seq, lo)->t;
}

/**
 * @brief Return in the last argument the span of the instants of a
 * continuous temporal value that enclose a period: from its last instant at
 * or before the lower bound of the period to its first instant at or after
 * the upper bound, each taken at the bound of the value the period passes
 * @param[in] temp Temporal value
 * @param[in] p Period
 * @param[out] result Span
 */
static void
tcontinuous_enclosing_span(const Temporal *temp, const Span *p, Span *result)
{
  TimestampTz lower = DatumGetTimestampTz(p->lower),
    upper = DatumGetTimestampTz(p->upper);
  const TSequence *seq1, *seq2;
  if (temp->subtype == TSEQUENCE)
    seq1 = seq2 = (const TSequence *) temp;
  else
  {
    const TSequenceSet *ss = (const TSequenceSet *) temp;
    /* The last sequence starting at or before the lower bound and the first
     * one ending at or after the upper bound */
    int lo = 0, hi = ss->count - 1;
    while (lo < hi)
    {
      int mid = (lo + hi + 1) / 2;
      if (DatumGetTimestampTz(TSEQUENCESET_SEQ_N(ss, mid)->period.lower) <=
          lower)
        lo = mid;
      else
        hi = mid - 1;
    }
    seq1 = TSEQUENCESET_SEQ_N(ss, lo);
    lo = 0, hi = ss->count - 1;
    while (lo < hi)
    {
      int mid = (lo + hi) / 2;
      if (DatumGetTimestampTz(TSEQUENCESET_SEQ_N(ss, mid)->period.upper) >=
          upper)
        hi = mid;
      else
        lo = mid + 1;
    }
    seq2 = TSEQUENCESET_SEQ_N(ss, lo);
  }
  span_set(TimestampTzGetDatum(tcontseq_instant_before(seq1, lower)),
    TimestampTzGetDatum(tcontseq_instant_after(seq2, upper)), true, true,
    T_TIMESTAMPTZ, T_TSTZSPAN, result);
}

/**
 * @brief Return a linear temporal number restricted to the values of a span
 * within a period, every instant the restriction adds cut on a segment of
 * the input
 * @details Restricted to the period and then to the span, the value would be
 * cut at the values of the span on the pieces the period cuts, whose ends no
 * input states. The value is restricted instead to the instants enclosing
 * the period (#tcontinuous_enclosing_span), which adds none, then to the times
 * at which it takes the values of the span within the period, as
 * #tnumber_minus_tbox restricts it to the times of a restriction
 * @param[in] temp Temporal value
 * @param[in] s Span of values
 * @param[in] p Period
 */
Temporal *
tnumber_at_span_tstzspan(const Temporal *temp, const Span *s, const Span *p)
{
  assert(temp); assert(s); assert(p);
  assert(MEOS_FLAGS_LINEAR_INTERP(temp->flags));
  Span enclosing;
  tcontinuous_enclosing_span(temp, p, &enclosing);
  Temporal *temp1 = temporal_restrict_tstzspan(temp, &enclosing, REST_AT);
  if (! temp1)
    return NULL;
  Temporal *result = NULL;
  Temporal *atspan = tnumber_restrict_span(temp1, s, REST_AT);
  if (atspan)
  {
    SpanSet *ss = temporal_time(atspan);
    SpanSet *ss1 = intersection_spanset_span(ss, p);
    if (ss1)
    {
      result = temporal_restrict_tstzspanset(temp1, ss1, REST_AT);
      pfree(ss1);
    }
    pfree(ss); pfree(atspan);
  }
  pfree(temp1);
  return result;
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal number restricted to a temporal box
 * @param[in] temp Temporal value
 * @param[in] bbox Temporal box
 * @csqlfn #Tnumber_at_tbox()
 */
Temporal *
tnumber_at_tbox(const Temporal *temp, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_tbox(temp, bbox))
    return NULL;

  /* Bounding box test */
  TBox box1;
  tnumber_set_tbox(temp, &box1);
  if (! overlaps_tbox_tbox(bbox, &box1))
    return NULL;

  /* At least one of MEOS_FLAGS_GET_T and MEOS_FLAGS_GET_X is true */
  Temporal *temp1;
  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);
  if (hasx && hast && MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return tnumber_at_span_tstzspan(temp, &bbox->span, &bbox->period);
  if (hast)
    temp1 = temporal_restrict_tstzspan(temp, &bbox->period, REST_AT);
  else
    temp1 = (Temporal *) temp;
  /* Despite the bounding box test above, temp1 may be NULL for discrete
    sequences */
  if (! temp1)
    return NULL;

  Temporal *result;
  if (hasx)
    result = tnumber_restrict_span(temp1, &bbox->span, REST_AT);
  else
    result = temp1;
  if (hasx && hast)
    pfree(temp1);
  return result;
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal number restricted to the complement of a temporal
 * box
 * @param[in] temp Temporal value
 * @param[in] bbox Temporal box
 * @note It is not possible to make the difference from each dimension
 * separately, i.e., restrict at the period and then restrict to the span.
 * Therefore, we compute `atTbox` and then compute the complement of the
 * value obtained.
 * @csqlfn #Tnumber_minus_tbox()
 */
Temporal *
tnumber_minus_tbox(const Temporal *temp, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_tbox(temp, bbox))
    return NULL;

  /* Bounding box test */
  TBox box1;
  tnumber_set_tbox(temp, &box1);
  if (! overlaps_tbox_tbox(bbox, &box1))
    return temporal_copy(temp);

  /* The boxes may overlap where the value never lies in the box, its
   * complement then being the whole value, as #tgeo_restrict_stbox answers */
  Temporal *temp1 = tnumber_at_tbox(temp, bbox);
  if (! temp1)
    return temporal_copy(temp);
  SpanSet *ss = temporal_time(temp1);
  Temporal *result = temporal_restrict_tstzspanset(temp, ss, REST_MINUS);
  pfree(temp1); pfree(ss);
  return result;
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal boolean restricted to a boolean
 * @param[in] temp Temporal value
 * @param[in] b Value
 * @csqlfn #Temporal_at_value()
 */
Temporal *
tbool_at_value(const Temporal *temp, bool b)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, NULL); 
  return temporal_restrict_value(temp, BoolGetDatum(b), REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal integer restricted to an integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Temporal_at_value()
 */
Temporal *
tint_at_value(const Temporal *temp, int32 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL); 
  return temporal_restrict_value(temp, Int32GetDatum(i), REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal big integer restricted to a big integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Temporal_at_value()
 */
Temporal *
tbigint_at_value(const Temporal *temp, int64 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return temporal_restrict_value(temp, Int64GetDatum(i), REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal float restricted to a float
 * @param[in] temp Temporal value
 * @param[in] d Value
 * @csqlfn #Temporal_at_value()
 */
Temporal *
tfloat_at_value(const Temporal *temp, double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL); 
  if (! ensure_finite(d))
    return NULL;
  return temporal_restrict_value(temp, Float8GetDatum(d), REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal text restricted to a text
 * @param[in] temp Temporal value
 * @param[in] txt Value
 * @csqlfn #Temporal_at_value()
 */
Temporal *
ttext_at_value(const Temporal *temp, text *txt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL); 
  VALIDATE_NOT_NULL(txt, NULL);
  return temporal_restrict_value(temp, PointerGetDatum(txt), REST_AT);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal boolean restricted to the complement of a boolean
 * @param[in] temp Temporal value
 * @param[in] b Value
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
tbool_minus_value(const Temporal *temp, bool b)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, NULL); 
  return temporal_restrict_value(temp, BoolGetDatum(b), REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal integer restricted to the complement of an integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
tint_minus_value(const Temporal *temp, int32 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, NULL); 
  return temporal_restrict_value(temp, Int32GetDatum(i), REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal big integer restricted to the complement of a big
 * integer
 * @param[in] temp Temporal value
 * @param[in] i Value
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
tbigint_minus_value(const Temporal *temp, int64 i)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, NULL);
  return temporal_restrict_value(temp, Int64GetDatum(i), REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal float restricted to the complement of a float
 * @param[in] temp Temporal value
 * @param[in] d Value
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
tfloat_minus_value(const Temporal *temp, double d)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, NULL); 
  if (! ensure_finite(d))
    return NULL;
  return temporal_restrict_value(temp, Float8GetDatum(d), REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal text restricted to the complement of a text
 * @param[in] temp Temporal value
 * @param[in] txt Value
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
ttext_minus_value(const Temporal *temp, text *txt)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, NULL); 
  VALIDATE_NOT_NULL(txt, NULL);
  return temporal_restrict_value(temp, PointerGetDatum(txt), REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to a set of values
 * @param[in] temp Temporal value
 * @param[in] s Set
 * @csqlfn #Temporal_at_values()
 */
Temporal *
temporal_at_values(const Temporal *temp, const Set *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_set(temp, s))
    return NULL;
  return temporal_restrict_values(temp, s, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of a set of
 * values
 * @param[in] temp Temporal value
 * @param[in] s Set
 * @csqlfn #Temporal_minus_values()
 */
Temporal *
temporal_minus_values(const Temporal *temp, const Set *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_temporal_set(temp, s))
    return NULL;
  return temporal_restrict_values(temp, s, REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal boolean at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] value Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tbool_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  bool *value)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBOOL(temp, false); VALIDATE_NOT_NULL(value, false);
  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *value = DatumGetBool(res);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal integer at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] value Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tint_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  int32 *value)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TINT(temp, false); VALIDATE_NOT_NULL(value, false);
  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *value = DatumGetInt32(res);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal big integer at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] value Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tbigint_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  int64 *value)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TBIGINT(temp, false); VALIDATE_NOT_NULL(value, false);
  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *value = DatumGetInt64(res);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal integer at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] value Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tfloat_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  double *value)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TFLOAT(temp, false); VALIDATE_NOT_NULL(value, false);
  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *value = DatumGetFloat8(res);
  return true;
}

/**
 * @ingroup meos_temporal_accessor
 * @brief Return the value of a temporal integer at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] value Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
ttext_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  text **value)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TTEXT(temp, false); VALIDATE_NOT_NULL(value, false);
  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *value = DatumGetTextP(res);
  return true;
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to its minimum base value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_at_min()
 */
Temporal *
temporal_at_min(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_torder_type(temp->temptype))
    return NULL;
  return temporal_restrict_minmax(temp, GET_MIN, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of its minimum
 * base value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_minus_min()
 */
Temporal *
temporal_minus_min(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_torder_type(temp->temptype))
    return NULL;
  return temporal_restrict_minmax(temp, GET_MIN, REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to its maximum base value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_at_max()
 */
Temporal *
temporal_at_max(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_torder_type(temp->temptype))
    return NULL;
  return temporal_restrict_minmax(temp, GET_MAX, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of its maximum
 * base value
 * @param[in] temp Temporal value
 * @csqlfn #Temporal_minus_max()
 */
Temporal *
temporal_minus_max(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  if (! ensure_torder_type(temp->temptype))
    return NULL;
  return temporal_restrict_minmax(temp, GET_MAX, REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to a span of base values
 * @param[in] temp Temporal value
 * @param[in] s Span
 * @csqlfn #Tnumber_at_span()
 */
Temporal *
tnumber_at_span(const Temporal *temp, const Span *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_numspan(temp, s))
    return NULL;
  return tnumber_restrict_span(temp, s, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of a span of
 * base values
 * @param[in] temp Temporal value
 * @param[in] s Span
 * @csqlfn #Tnumber_minus_span()
 */
Temporal *
tnumber_minus_span(const Temporal *temp, const Span *s)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_numspan(temp, s))
    return NULL;
  return tnumber_restrict_span(temp, s, REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to an array of spans of base
 * values
 * @param[in] temp Temporal value
 * @param[in] ss Span set
 * @csqlfn #Tnumber_at_spanset()
 */
Temporal *
tnumber_at_spanset(const Temporal *temp, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_numspanset(temp, ss))
    return NULL;
  return tnumber_restrict_spanset(temp, ss, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of a span set of
 * base values
 * @param[in] temp Temporal value
 * @param[in] ss Span set
 * @csqlfn #Tnumber_minus_spanset()
 */
Temporal *
tnumber_minus_spanset(const Temporal *temp, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tnumber_numspanset(temp, ss))
    return NULL;
  return tnumber_restrict_spanset(temp, ss, REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @csqlfn #Temporal_at_timestamptz()
 */
Temporal *
temporal_at_timestamptz(const Temporal *temp, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  return temporal_restrict_timestamptz(temp, t, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @csqlfn #Temporal_minus_timestamptz()
 */
Temporal *
temporal_minus_timestamptz(const Temporal *temp, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);
  return temporal_restrict_timestamptz(temp, t, REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to a timestamptz set
 * @param[in] temp Temporal value
 * @param[in] s Timestamp set
 * @csqlfn #Temporal_at_tstzset()
 */
Temporal *
temporal_at_tstzset(const Temporal *temp, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_TSTZSET(s, NULL);
  return temporal_restrict_tstzset(temp, s, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of a timestamptz
 * set
 * @param[in] temp Temporal value
 * @param[in] s Timestamp set
 * @csqlfn #Temporal_minus_tstzset()
 */
Temporal *
temporal_minus_tstzset(const Temporal *temp, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_TSTZSET(s, NULL);
  return temporal_restrict_tstzset(temp, s, REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to a timestamptz span
 * @param[in] temp Temporal value
 * @param[in] s Timestamp span
 * @csqlfn #Temporal_at_tstzspan()
 */
Temporal *
temporal_at_tstzspan(const Temporal *temp, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_TSTZSPAN(s, NULL);
  return temporal_restrict_tstzspan(temp, s, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of a timestamptz
 * span
 * @param[in] temp Temporal value
 * @param[in] s Timestamp span
 * @csqlfn #Temporal_minus_tstzspan()
 */
Temporal *
temporal_minus_tstzspan(const Temporal *temp, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_TSTZSPAN(s, NULL);
  return temporal_restrict_tstzspan(temp, s, REST_MINUS);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to a timestamptz span set
 * @param[in] temp Temporal value
 * @param[in] ss Timestamp span set
 * @csqlfn #Temporal_at_tstzspanset()
 */
Temporal *
temporal_at_tstzspanset(const Temporal *temp, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_TSTZSPANSET(ss, NULL);
  return temporal_restrict_tstzspanset(temp, ss, REST_AT);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Return a temporal value restricted to the complement of a timestamptz
 * span set
 * @param[in] temp Temporal value
 * @param[in] ss Timestamp span set
 * @csqlfn #Temporal_minus_tstzspanset()
 */
Temporal *
temporal_minus_tstzspanset(const Temporal *temp, const SpanSet *ss)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL); VALIDATE_TSTZSPANSET(ss, NULL);
  return temporal_restrict_tstzspanset(temp, ss, REST_MINUS);
}

/*****************************************************************************
 * Restriction Functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal instant to (the complement of) a base value
 * @param[in] inst Temporal instant
 * @param[in] value Value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_value(), #Temporal_minus_value()
 */
TInstant *
tinstant_restrict_value(const TInstant *inst, Datum value, bool atfunc)
{
  assert(inst);
  if (datum_eq(value, tinstant_value_p(inst),
      temptype_basetype(inst->temptype)))
    return atfunc ? tinstant_copy(inst) : NULL;
  return atfunc ? NULL : tinstant_copy(inst);
}

/**
 * @brief Return true if a temporal instant satisfies the restriction to
 * (the complement of) a set of base values
 * @pre There are no duplicates values in the array
 * @note This function is called for each composing instant in a temporal
 * discrete sequence.
 */
bool
tinstant_restrict_values_test(const TInstant *inst, const Set *s, bool atfunc)
{
  MeosType basetype = temptype_basetype(inst->temptype);
  for (int i = 0; i < s->count; i++)
  {
    if (datum_eq(tinstant_value_p(inst), SET_VAL_N(s, i), basetype))
      return atfunc ? true : false;
  }
  return atfunc ? false : true;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal instant to a set of base values
 * @param[in] inst Temporal instant
 * @param[in] s Set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_values(), #Temporal_minus_values()
 */
TInstant *
tinstant_restrict_values(const TInstant *inst, const Set *s, bool atfunc)
{
  assert(inst);
  if (tinstant_restrict_values_test(inst, s, atfunc))
    return tinstant_copy(inst);
  return NULL;
}

/**
 * @brief Return true if a temporal number instant satisfies the restriction to
 * (the complement of) a span of base values
 * @param[in] inst Temporal number
 * @param[in] s Span of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @return Resulting temporal number
 * @note This function is called for each composing instant in a temporal
 * discrete sequence.
 */
bool
tnumberinst_restrict_span_test(const TInstant *inst, const Span *s,
  bool atfunc)
{
  bool contains = contains_span_value(s, tinstant_value_p(inst));
  return atfunc ? contains : ! contains;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal number instant to (the complement of) a span of
 * base values
 * @param[in] inst Temporal number
 * @param[in] s Span of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Tnumber_at_span(), #Tnumber_minus_span()
 */
TInstant *
tnumberinst_restrict_span(const TInstant *inst, const Span *s, bool atfunc)
{
  assert(inst); assert(s);
  if (tnumberinst_restrict_span_test(inst, s, atfunc))
    return tinstant_copy(inst);
  return NULL;
}

/**
 * @brief Return true if a temporal number satisfies the restriction to
 * (the complement of) an array of spans of base values
 * @note This function is called for each composing instant in a temporal
 * discrete sequence.
 */
bool
tnumberinst_restrict_spanset_test(const TInstant *inst, const SpanSet *ss,
  bool atfunc)
{
  assert(inst); assert(ss);
  for (int i = 0; i < ss->count; i++)
  {
    if (contains_span_value(SPANSET_SP_N(ss, i), tinstant_value_p(inst)))
      return atfunc ? true : false;
  }
  return atfunc ? false : true;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal number instant to (the complement of) a span set
 * @param[in] inst Temporal instant
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Tnumber_at_spanset(), #Tnumber_minus_spanset()
 */
TInstant *
tnumberinst_restrict_spanset(const TInstant *inst, const SpanSet *ss,
  bool atfunc)
{
  assert(inst); assert(ss);
  if (tnumberinst_restrict_spanset_test(inst, ss, atfunc))
    return tinstant_copy(inst);
  return NULL;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal instant to (the complement of) a timestamptz
 * @param[in] inst Temporal instant
 * @param[in] t Timestamp
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note Since the corresponding function for temporal sequences need to
 * interpolate the value, it is necessary to return a copy of the value
 * @csqlfn #Temporal_at_timestamptz(), #Temporal_minus_timestamptz()
 */
TInstant *
tinstant_restrict_timestamptz(const TInstant *inst, TimestampTz t, bool atfunc)
{
  assert(inst);
  if (inst->t == t)
    return atfunc ? tinstant_copy(inst) : NULL;
  return atfunc ? NULL : tinstant_copy(inst);
}

/**
 * @brief Return true if a temporal instant satisfies the restriction to
 * (the complement of) a timestamptz set
 * @note This function is called for each composing instant in a temporal
 * discrete sequence.
 */
bool
tinstant_restrict_tstzset_test(const TInstant *inst, const Set *s,
  bool atfunc)
{
  for (int i = 0; i < s->count; i++)
    if (inst->t == DatumGetTimestampTz(SET_VAL_N(s, i)))
      return atfunc ? true : false;
  return atfunc ? false : true;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal instant to (the complement of) a timestamptz set
 * @param[in] inst Temporal instant
 * @param[in] s Set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzset(), #Temporal_minus_tstzset()
 */
TInstant *
tinstant_restrict_tstzset(const TInstant *inst, const Set *s, bool atfunc)
{
  assert(inst); assert(s);
  if (tinstant_restrict_tstzset_test(inst, s, atfunc))
    return tinstant_copy(inst);
  return NULL;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal instant to (the complement of) a timestamptz span
 * @param[in] inst Temporal instant
 * @param[in] s Span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzspan(), #Temporal_minus_tstzspan()
 */
TInstant *
tinstant_restrict_tstzspan(const TInstant *inst, const Span *s, bool atfunc)
{
  assert(inst); assert(s);
  bool contains = contains_span_timestamptz(s, inst->t);
  if ((atfunc && ! contains) || (! atfunc && contains))
    return NULL;
  return tinstant_copy(inst);
}

/**
 * @brief Return true if a temporal instant satisfies the restriction to
 * (the complement of) a timestamptz set
 * @note This function is called for each composing instant in a temporal
 * discrete sequence
 */
bool
tinstant_restrict_tstzspanset_test(const TInstant *inst, const SpanSet *ss,
  bool atfunc)
{
  for (int i = 0; i < ss->count; i++)
    if (contains_span_timestamptz(SPANSET_SP_N(ss, i), inst->t))
      return atfunc ? true : false;
  return atfunc ? false : true;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal instant to (the complement of) a span set
 * @param[in] inst Temporal instant
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzspanset(), #Temporal_minus_tstzspanset()
 */
TInstant *
tinstant_restrict_tstzspanset(const TInstant *inst,const  SpanSet *ss,
  bool atfunc)
{
  assert(inst); assert(ss);
  if (tinstant_restrict_tstzspanset_test(inst, ss, atfunc))
    return tinstant_copy(inst);
  return NULL;
}

/*****************************************************************************
 * Restriction Functions
 *****************************************************************************/

/**
 * @brief Restrict a temporal discrete sequence to (the complement of) a base
 * value
 * @param[in] seq Temporal sequence
 * @param[in] value Base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note There is no bounding box test in this function, it is done in the
 * dispatch function for all temporal types.
 */
TSequence *
tdiscseq_restrict_value(const TSequence *seq, Datum value, bool atfunc)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  MeosType basetype = temptype_basetype(seq->temptype);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    Datum value1 = tinstant_value_p(TSEQUENCE_INST_N(seq, 0));
    bool equal = datum_eq(value, value1, basetype);
    if ((atfunc && ! equal) || (! atfunc && equal))
      return NULL;
    return tsequence_copy(seq);
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int count = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    bool equal = datum_eq(value, tinstant_value_p(inst), basetype);
    if ((atfunc && equal) || (! atfunc && ! equal))
      instants[count++] = (TInstant *) inst;
  }
  TSequence *result = (count == 0) ? NULL :
    tsequence_make(instants, count, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Restrict a temporal discrete sequence to (the complement of) an array
 * of base values
 * @param[in] seq Temporal sequence
 * @param[in] s Set of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre There are no duplicates values in the array
 */
TSequence *
tdiscseq_restrict_values(const TSequence *seq, const Set *s, bool atfunc)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    if (tinstant_restrict_values_test(TSEQUENCE_INST_N(seq, 0), s, atfunc))
      return tsequence_copy(seq);
    return NULL;
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int newcount = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (tinstant_restrict_values_test(inst, s, atfunc))
      instants[newcount++] = (TInstant *) inst;
  }
  TSequence *result = (newcount == 0) ? NULL :
    tsequence_make(instants, newcount, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return the instant of a linear float segment at which it reaches a
 * bound of a span, and in the last argument whether the instant takes a value
 * of the span
 * @details A value strictly between the values of the segment is reached at a
 * crossing dated by the microsecond nearest to it (#tfloatsegm_crossing), so
 * the instant is in the span where the bound is inclusive. The instant takes
 * the value of the segment at that microsecond, so that the pieces of the
 * segment it bounds lie on the segment. A crossing whose nearest microsecond
 * is a bound of the segment belongs to that bound, whose instant is in the
 * span where the segment includes it and its value is in the span
 * @param[in] inst1,inst2 Temporal instants defining the segment
 * @param[in] start,end Values of the instants, read once by the caller
 * @param[in] lower_inc,upper_inc Upper and lower bounds of the segment
 * @param[in] s Span of floats
 * @param[in] c,c_inc Bound of the span and whether it is inclusive
 * @param[in] first True when @p c is the bound the segment reaches first
 * @param[out] inc Whether the instant takes a value of the span
 * @return The instant, newly allocated only when it is a crossing
 */
static TInstant *
tfloatsegm_span_bound(const TInstant *inst1, const TInstant *inst2,
  double start, double end, bool lower_inc, bool upper_inc, const Span *s,
  double c, bool c_inc, bool first, bool *inc)
{
  const TInstant *inst;
  if (Min(start, end) < c && c < Max(start, end))
  {
    /* The crossing, read by the filter of #tfloatsegm_crossing where it
     * tells */
    int64 m;
    TimestampTz t;
    bool cross = floatsegm_crossing_filter(start, end, c, c,
        inst2->t - inst1->t, &m) ?
      (t = inst1->t + m, true) :
      tfloatsegm_crossing(start, end, c, inst1->t, inst2->t, &t);
    if (cross)
    {
      *inc = c_inc;
      return tsegment_at_timestamptz(inst1, inst2, LINEAR, t);
    }
    inst = (t == inst1->t) ? inst1 : inst2;
  }
  else
  {
    /* The bound of the span is not strictly inside the values of the
     * segment, which it overlaps: the bound reached first is at or before
     * the start, along the direction of the segment, or else at the end, and
     * the other one is at or past the end, or else at the start */
    bool increasing = start < end;
    double pc = increasing ? c : - c;
    inst = first ?
      ((pc <= (increasing ? start : - start)) ? inst1 : inst2) :
      ((pc >= (increasing ? end : - end)) ? inst2 : inst1);
  }
  *inc = ((inst == inst1) ? lower_inc : upper_inc) &&
    contains_span_value(s, Float8GetDatum((inst == inst1) ? start : end));
  return (TInstant *) inst;
}

/**
 * @brief Restrict a linear segment of a temporal float to (the complement of)
 * a span of floats
 * @details The segment takes the values of the span from the instant at which
 * it reaches the bound of the span it reaches first to the instant at which it
 * reaches the other one (#tfloatsegm_span_bound). Two such instants dated by
 * the same microsecond are one instant, which belongs to the answer where both
 * include it, so that the spans of the bins of a split share no instant
 * @param[in] inst1,inst2 Temporal instants defining the segment
 * @param[in] lower_inc,upper_inc Upper and lower bounds of the segment
 * @param[in] s Span of floats
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @pre The segment is not constant and @p s overlaps its values
 */
int
tfloatsegm_restrict_span(const TInstant *inst1, const TInstant *inst2,
  bool lower_inc, bool upper_inc, const Span *s, bool atfunc,
  TSequence **result)
{
  double start = DatumGetFloat8(tinstant_value_p(inst1));
  double end = DatumGetFloat8(tinstant_value_p(inst2));
  assert(start != end); assert(s->basetype == T_FLOAT8);
  bool increasing = start < end;
  /* The bounds of the span in the order the segment reaches them */
  bool ainc, binc;
  TInstant *a = tfloatsegm_span_bound(inst1, inst2, start, end, lower_inc,
    upper_inc, s, DatumGetFloat8(increasing ? s->lower : s->upper),
    increasing ? s->lower_inc : s->upper_inc, true, &ainc);
  /* A span of one value is reached once */
  TInstant *b = (DatumGetFloat8(s->lower) == DatumGetFloat8(s->upper)) ? a :
    tfloatsegm_span_bound(inst1, inst2, start, end, lower_inc, upper_inc, s,
      DatumGetFloat8(increasing ? s->upper : s->lower),
      increasing ? s->upper_inc : s->lower_inc, false, &binc);
  if (b == a)
    binc = ainc;
  TInstant *tofree1 = (a != inst1 && a != inst2) ? a : NULL;
  TInstant *tofree2 = (b != a && b != inst1 && b != inst2) ? b : NULL;
  assert(a->t <= b->t);
  /* Two instants dated by one microsecond are one instant, which belongs to
   * the answer where both include it */
  if (a->t == b->t)
  {
    b = a;
    ainc = binc = ainc && binc;
  }
  TInstant *instants[2];
  int nseqs = 0;
  if (atfunc)
  {
    if (a->t < b->t)
    {
      instants[0] = a; instants[1] = b;
      result[nseqs++] = tsequence_make(instants, 2, ainc,
        binc, LINEAR, NORMALIZE_NO);
    }
    else if (ainc)
      result[nseqs++] = tinstant_as_tsequence(a, LINEAR);
  }
  else if (a->t == b->t && ! ainc)
  {
    /* The answer of at is empty */
    instants[0] = (TInstant *) inst1; instants[1] = (TInstant *) inst2;
    result[nseqs++] = tsequence_make(instants, 2,
      lower_inc, upper_inc, LINEAR, NORMALIZE_NO);
  }
  else
  {
    /* The instants of the segment before the first instant of at and after
     * the last one */
    bool aminc = (a == inst1) ? (lower_inc && ! ainc) :
      ((a == inst2) ? (upper_inc && ! ainc) : ! ainc);
    bool bminc = (b == inst1) ? (lower_inc && ! binc) :
      ((b == inst2) ? (upper_inc && ! binc) : ! binc);
    if (a->t > inst1->t)
    {
      instants[0] = (TInstant *) inst1; instants[1] = a;
      result[nseqs++] = tsequence_make(instants, 2,
        lower_inc, aminc, LINEAR, NORMALIZE_NO);
    }
    else if (aminc)
      result[nseqs++] = tinstant_as_tsequence(inst1, LINEAR);
    if (b->t < inst2->t)
    {
      instants[0] = b; instants[1] = (TInstant *) inst2;
      result[nseqs++] = tsequence_make(instants, 2, bminc,
        upper_inc, LINEAR, NORMALIZE_NO);
    }
    else if (bminc)
      result[nseqs++] = tinstant_as_tsequence(inst2, LINEAR);
  }
  if (tofree1)
    pfree(tofree1);
  if (tofree2)
    pfree(tofree2);
  return nseqs;
}

/**
 * @brief Restrict a segment of a temporal sequence to (the complement of) a
 * base value
 * @param[in] inst1,inst2 Temporal instants defining the segment
 * @param[in] interp Interpolation
 * @param[in] lower_inc,upper_inc Upper and lower bounds of the segment
 * @param[in] value Base value
 * @param[in] vspan Span of the value where the segment is a linear float
 * one, built once by the caller for every segment of the sequence, as
 * #tnumbersegm_restrict_span receives one span for every segment
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @param[out] result Array on which the pointers of the newly constructed
 * sequence is stored
 * @return Number of resulting sequences returned
 */
static int
tsegment_restrict_value(const TInstant *inst1, const TInstant *inst2,
  interpType interp, bool lower_inc, bool upper_inc, Datum value,
  const Span *vspan, bool atfunc, TSequence **result)
{
  assert(inst1->temptype == inst2->temptype); assert(interp != DISCRETE);
  Datum start = tinstant_value_p(inst1);
  Datum end = tinstant_value_p(inst2);
  MeosType basetype = temptype_basetype(inst1->temptype);
  TInstant *instants[2];
  /* Is the segment constant? */
  bool isconst = datum_eq(start, end, basetype);
  /* A linear float segment taking the value is restricted to the span of the
   * value */
  if (interp == LINEAR && ! isconst && basetype == T_FLOAT8)
  {
    double dstart = DatumGetFloat8(start), dend = DatumGetFloat8(end);
    double dvalue = DatumGetFloat8(value);
    if (Min(dstart, dend) <= dvalue && dvalue <= Max(dstart, dend))
      return tfloatsegm_restrict_span(inst1, inst2, lower_inc, upper_inc,
        vspan, atfunc, result);
  }
  /* Does the lower bound belong to the answer? */
  bool lower = atfunc ? datum_eq(start, value, basetype) :
    datum_ne(start, value, basetype);
  /* Does the upper bound belong to the answer? */
  bool upper = atfunc ? datum_eq(end, value, basetype) :
    datum_ne(end, value, basetype);
  /* For linear interpolation and not constant segment is the value in the
   * interior of the segment? */
  TimestampTz t1 = 0, t2 = 0; /* make compiler quiet */
  int found = 0;
  if (interp == LINEAR && ! isconst)
    found = tsegment_intersection_value(start, end, value, inst1->temptype,
      inst1->t, inst2->t, &t1, &t2);
  Datum projvalue1 = 0; /* make compiler quiet */
  if (found)
  {
    projvalue1 = tsegment_value_at_timestamptz(start, end, inst1->temptype,
       inst1->t, inst2->t, t1);
    // if (found > 1)
      // projvalue2 = tsegment_value_at_timestamptz(start, end, inst1->temptype,
      // inst1->t, inst2->t, t2);
  }
  
  /* Overall segment does not belong to the answer */
  if ((isconst && ! lower) ||
    (! isconst && atfunc && (interp == LINEAR) && ((lower && ! lower_inc) ||
      (upper && ! upper_inc) || (! lower && ! upper && ! found))))
    return 0;

  /* Segment belongs to the answer but bounds may not */
  if ((isconst && lower) ||
    /* Linear interpolation: Test of bounds */
    (! isconst && (interp == LINEAR) && ! atfunc &&
    (! lower || ! upper || ! found)))
  {
    instants[0] = (TInstant *) inst1;
    instants[1] = (TInstant *) inst2;
    result[0] = tsequence_make(instants, 2, lower_inc && lower,
      upper_inc && upper, interp, NORMALIZE_NO);
    return 1;
  }

  /* Step interpolation */
  if (interp == STEP)
  {
    int nseqs = 0;
    if (lower)
    {
      instants[0] = (TInstant *) inst1;
      instants[1] = tinstant_make(start, inst1->temptype, inst2->t);
      result[nseqs++] = tsequence_make(instants, 2, lower_inc, false, STEP,
        NORMALIZE_NO);
      pfree(instants[1]);
    }
    if (upper_inc && upper)
      result[nseqs++] = tinstant_as_tsequence(inst2, STEP);
    return nseqs;
  }

  /* Linear interpolation: Test of bounds */
  if (atfunc && ((lower && lower_inc) || (upper && upper_inc)))
  {
    result[0] = tinstant_as_tsequence(lower ? inst1 : inst2, LINEAR);
    return 1;
  }
  /* Interpolation */
  if (atfunc)
  {
    TInstant *inst = tinstant_make_free(projvalue1, inst1->temptype, t1);
    result[0] = tinstant_as_tsequence(inst, LINEAR);
    pfree(inst);
    return 1;
  }
  else
  {
    /* Due to roundoff errors t may be equal to inst1-> or ins2->t */
    if (t1 == inst1->t)
    {
      DATUM_FREE(projvalue1, basetype);
      if (! lower_inc)
        return 0;

      instants[0] = (TInstant *) inst1;
      instants[1] = (TInstant *) inst2;
      result[0] = tsequence_make(instants, 2, ! lower_inc, upper_inc, LINEAR,
        NORMALIZE_NO);
      return 1;
    }
    else if (t1 == inst2->t)
    {
      DATUM_FREE(projvalue1, basetype);
      if (! upper_inc)
        return 0;

      instants[0] = (TInstant *) inst1;
      instants[1] = (TInstant *) inst2;
      result[0] = tsequence_make(instants, 2, lower_inc, ! upper_inc, LINEAR,
        NORMALIZE_NO);
      return 1;
    }
    else
    {
      instants[0] = (TInstant *) inst1;
      instants[1] = tinstant_make_free(projvalue1, inst1->temptype, t1);
      result[0] = tsequence_make(instants, 2, lower_inc, false, LINEAR,
        NORMALIZE_NO);
      instants[0] = instants[1];
      instants[1] = (TInstant *) inst2;
      result[1] = tsequence_make(instants, 2, false, upper_inc, LINEAR,
        NORMALIZE_NO);
      pfree(instants[0]);
      return 2;
    }
  }
}

/**
 * @brief Restrict a temporal sequence to (the complement of) a base value
 * (iterator function)
 * @param[in] seq Temporal sequence
 * @param[in] value Base value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @note This function is called for each sequence of a temporal sequence set.
 * For this reason the bounding box and the instantaneous sequence sets are
 * repeated here.
 */
int
tcontseq_restrict_value_iter(const TSequence *seq, Datum value, bool atfunc,
  TSequence **result)
{
  assert(seq); assert(result);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    /* We do not call the function tinstant_restrict_value since this
     * would create a new unnecessary instant that needs to be freed */
    bool equal = datum_eq(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)), value,
      temptype_basetype(seq->temptype));
    if ((atfunc && ! equal) || (! atfunc && equal))
      return 0;
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* Bounding box test */
  if (! temporal_bbox_restrict_value((Temporal *) seq, value))
  {
    if (atfunc)
      return 0;
    /* Minus function */
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* General case */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  /* The span of the value to which a linear float segment is restricted */
  Span vspan;
  if (interp == LINEAR && seq->temptype == T_TFLOAT)
    span_set(value, value, true, true, T_FLOAT8, T_FLOATSPAN, &vspan);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  bool lower_inc = seq->period.lower_inc;
  int nseqs = 0;
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    bool upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
    /* Each iteration adds between 0 and 2 sequences */
    nseqs += tsegment_restrict_value(inst1, inst2, interp, lower_inc, upper_inc,
      value, &vspan, atfunc, &result[nseqs]);
    inst1 = inst2;
    lower_inc = true;
  }
  return nseqs;
}

/**
 * @brief Restrict a temporal sequence to (the complement of) a base value
 * @param[in] seq Temporal sequence
 * @param[in] value Base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note There is no bounding box or instantaneous test in this function,
 * they are done in the @p atValue and @p minusValue functions since the latter
 * are called for each sequence in a sequence set or for each element in the
 * array for the @p atValues and @p minusValues functions.
 */
TSequenceSet *
tcontseq_restrict_value(const TSequence *seq, Datum value, bool atfunc)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  int count = seq->count;
  /* For minus and linear interpolation we need the double of the count */
  if (! atfunc && MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    count *= 2;
  TSequence **sequences = palloc(sizeof(TSequence *) * count);
  int newcount = tcontseq_restrict_value_iter(seq, value, atfunc, sequences);
  return tsequenceset_make_free(sequences, newcount, NORMALIZE);
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal sequence to a set of base values (iterator
 * function)
 * @param[in] seq Temporal sequence
 * @param[in] set Set of base values
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @pre There are no duplicates values in the array
 * @note This function is called for each sequence of a temporal sequence set
 */
int
tsequence_at_values_iter(const TSequence *seq, const Set *set,
  TSequence **result)
{
  const TInstant *inst1, *inst2;

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    inst1 = TSEQUENCE_INST_N(seq, 0);
    TInstant *inst = tinstant_restrict_values(inst1, set, REST_AT);
    if (inst == NULL)
      return 0;
    pfree(inst);
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* Bounding box test */
  if (! temporal_bbox_restrict_set((Temporal *) seq, set))
    return 0;

  /* General case */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  /* The spans of the values to which a linear float segment is restricted */
  Span *vspans = NULL;
  if (interp == LINEAR && seq->temptype == T_TFLOAT)
  {
    vspans = palloc(sizeof(Span) * set->count);
    for (int j = 0; j < set->count; j++)
      span_set(SET_VAL_N(set, j), SET_VAL_N(set, j), true, true, T_FLOAT8,
        T_FLOATSPAN, &vspans[j]);
  }
  inst1 = TSEQUENCE_INST_N(seq, 0);
  bool lower_inc = seq->period.lower_inc;
  int nseqs = 0;
  for (int i = 1; i < seq->count; i++)
  {
    inst2 = TSEQUENCE_INST_N(seq, i);
    bool upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
    for (int j = 0; j < set->count; j++)
      /* Each iteration adds between 0 and 2 sequences */
      nseqs += tsegment_restrict_value(inst1, inst2, interp, lower_inc,
        upper_inc, SET_VAL_N(set, j), vspans ? &vspans[j] : NULL, REST_AT,
        &result[nseqs]);
    inst1 = inst2;
    lower_inc = true;
  }
  if (vspans)
    pfree(vspans);
  if (nseqs > 1)
    tseqarr_sort(result, nseqs);

  return nseqs;
}

/**
 * @brief Restrict a temporal sequence to (the complement of) a set of base
 * values
 * @param[in] seq Temporal sequence
 * @param[in] s Set of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note A bounding box test and an instantaneous sequence test are done in
 * the function #tsequence_at_values_iter since the latter is called
 * for each composing sequence of a temporal sequence set number.
 */
TSequenceSet *
tcontseq_restrict_values(const TSequence *seq, const Set *s, bool atfunc)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count *
    s->count * 2);
  int newcount = tsequence_at_values_iter(seq, s, sequences);
  TSequenceSet *atresult = tsequenceset_make_free(sequences, newcount, NORMALIZE);
  if (atfunc)
    return atresult;

  /*
   * MINUS function
   * Compute the complement of the previous value.
   */
  if (newcount == 0)
    return tsequence_as_tsequenceset(seq);

  SpanSet *ps1 = tsequenceset_time(atresult);
  SpanSet *ps2 = minus_span_spanset(&seq->period, ps1);
  TSequenceSet *result = NULL;
  if (ps2)
  {
    result = tcontseq_restrict_tstzspanset(seq, ps2, REST_AT);
    pfree(ps2);
  }
  pfree(atresult); pfree(ps1);
  return result;
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal discrete number sequence to (the complement of) a
 * span of base values
 * @param[in] seq Temporal number
 * @param[in] s Span of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note A bounding box test has been done in the dispatch function.
 */
TSequence *
tnumberseq_disc_restrict_span(const TSequence *seq, const Span *s, bool atfunc)
{
  assert(seq); assert(s);
  assert(temptype_basetype(seq->temptype) == s->basetype);
  /* Instantaneous sequence */
  if (seq->count == 1)
    return atfunc ? tsequence_copy(seq) : NULL;

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int count = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (tnumberinst_restrict_span_test(inst, s, atfunc))
      instants[count++] = (TInstant *) inst;
  }
  TSequence *result = (count == 0) ? NULL :
    tsequence_make(instants, count, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Restrict a temporal discrete sequence number to (the complement of) an
 * array of spans of base values
 * @param[in] seq Temporal number
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note A bounding box test has been done in the dispatch function.
 */
TSequence *
tnumberseq_disc_restrict_spanset(const TSequence *seq, const SpanSet *ss,
  bool atfunc)
{
  assert(seq); assert(ss);
  const TInstant *inst;

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    inst = TSEQUENCE_INST_N(seq, 0);
    if (tnumberinst_restrict_spanset_test(inst, ss, atfunc))
      return tsequence_copy(seq);
    return NULL;
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int newcount = 0;
  for (int i = 0; i < seq->count; i++)
  {
    inst = TSEQUENCE_INST_N(seq, i);
    if (tnumberinst_restrict_spanset_test(inst, ss, atfunc))
      instants[newcount++] = (TInstant *) inst;
  }
  TSequence *result = (newcount == 0) ? NULL :
    tsequence_make(instants, newcount, true, true, DISCRETE,
      NORMALIZE_NO);
  pfree(instants);
  return result;
}

/*****************************************************************************/

/**
 * @brief Restrict a segment of a temporal number to (the complement of) a span
 * @param[in] inst1,inst2 Temporal instants defining the segment
 * @param[in] lower_inc,upper_inc Upper and lower bounds of the segment
 * @param[in] interp Interpolation of the segment
 * @param[in] s Span of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @param[out] result Array on which the pointers of the newly constructed
 * sequence is stored
 */
static int
tnumbersegm_restrict_span(const TInstant *inst1, const TInstant *inst2,
  interpType interp, bool lower_inc, bool upper_inc, const Span *s,
  bool atfunc, TSequence **result)
{
  Datum start = tinstant_value_p(inst1);
  Datum end = tinstant_value_p(inst2);
  MeosType basetype = temptype_basetype(inst1->temptype);
  MeosType spantype = basetype_spantype(basetype);
  TInstant *instants[2];
  bool found;

  /* Constant segment (step or linear interpolation) */
  if (datum_eq(start, end, basetype))
  {
    found = contains_span_value(s, start);
    if ((atfunc && ! found) || (! atfunc && found))
      return 0;
    instants[0] = (TInstant *) inst1;
    instants[1] = (TInstant *) inst2;
    result[0] = tsequence_make(instants, 2, lower_inc, upper_inc, interp,
      NORMALIZE_NO);
    return 1;
  }

  /* Step interpolation */
  if (interp == STEP)
  {
    int nseqs = 0;
    found = contains_span_value(s, start);
    if ((atfunc && found) || (! atfunc && ! found))
    {
      instants[0] = (TInstant *) inst1;
      instants[1] = tinstant_make(start, inst1->temptype, inst2->t);
      result[nseqs++] = tsequence_make(instants, 2, lower_inc, false, interp,
        NORMALIZE_NO);
      pfree(instants[1]);
    }
    found = contains_span_value(s, end);
    if (upper_inc &&
      ((atfunc && found) || (! atfunc && ! found)))
    {
      result[nseqs++] = tinstant_as_tsequence(inst2, interp);
    }
    return nseqs;
  }

  /* Linear interpolation, compute the intersection of the spans */
  Span valuespan, inter;
  bool increasing = DatumGetFloat8(start) < DatumGetFloat8(end);
  if (increasing)
    span_set(start, end, lower_inc, upper_inc, basetype, spantype, &valuespan);
  else
    span_set(end, start, upper_inc, lower_inc, basetype, spantype, &valuespan);
  found = inter_span_span(&valuespan, s, &inter);
  /* The intersection is empty */
  if (! found)
  {
    if (atfunc)
      return 0;
    /* MINUS */
    instants[0] = (TInstant *) inst1;
    instants[1] = (TInstant *) inst2;
    result[0] = tsequence_make(instants, 2, lower_inc, upper_inc, interp,
      NORMALIZE_NO);
    return 1;
  }

  /* The segment is linear and not constant, so its base type is float */
  return tfloatsegm_restrict_span(inst1, inst2, lower_inc, upper_inc, s,
    atfunc, result);
}

/**
 * @brief Restrict a temporal number to (the complement of) a span (iterator
 * function)
 * @param[in] seq temporal number
 * @param[in] s Span of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @note This function is called for each sequence of a temporal sequence set
 */
int
tnumberseq_cont_restrict_span_iter(const TSequence *seq, const Span *s,
  bool atfunc, TSequence **result)
{
  assert(seq); assert(s); assert(result);
  assert(tnumber_type(seq->temptype)); assert(numspan_type(s->spantype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Bounding box test */
  TBox box1, box2;
  tnumberseq_set_tbox(seq, &box1);
  numspan_set_tbox(s, &box2);
  if (! overlaps_tbox_tbox(&box1, &box2))
  {
    if (atfunc)
      return 0;
    else
    {
      result[0] = tsequence_copy(seq);
      return 1;
    }
  }

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    TInstant *inst = tnumberinst_restrict_span(TSEQUENCE_INST_N(seq, 0), s,
      atfunc);
    if (inst == NULL)
      return 0;
    pfree(inst);
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* General case */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  bool lower_inc = seq->period.lower_inc;
  int nseqs = 0;
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    bool upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
    nseqs += tnumbersegm_restrict_span(inst1, inst2, interp, lower_inc,
      upper_inc, s, atfunc, &result[nseqs]);
    inst1 = inst2;
    lower_inc = true;
  }
  return nseqs;
}

/**
 * @brief Restrict a temporal sequence number to (the complement of) a span
 * @param[in] seq Temporal number
 * @param[in] s Span of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note It is supposed that a bounding box test has been done in the dispatch
 * function.
 */
TSequenceSet *
tnumberseq_cont_restrict_span(const TSequence *seq, const Span *s, bool atfunc)
{
  assert(seq); assert(s); assert(tnumber_type(seq->temptype));
  assert(temptype_basetype(seq->temptype) == s->basetype);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  int count = seq->count;
  /* For minus and linear interpolation we need the double of the count */
  if (! atfunc && MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    count *= 2;
  TSequence **sequences = palloc(sizeof(TSequence *) * count);
  int newcount = tnumberseq_cont_restrict_span_iter(seq, s, atfunc, sequences);
  return tsequenceset_make_free(sequences, newcount, NORMALIZE);
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal number to (the complement of) an array of spans
 * of base values (iterator function)
 * @param[in] seq Temporal number
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @pre The array of spans is normalized
 * @note This function is called for each sequence of a temporal sequence set
 */
int
tnumberseq_cont_restrict_spanset_iter(const TSequence *seq, const SpanSet *ss,
  bool atfunc, TSequence **result)
{
  assert(seq); assert(ss); assert(result);
  assert(tnumber_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    TInstant *inst = tnumberinst_restrict_spanset(TSEQUENCE_INST_N(seq, 0),
      ss, atfunc);
    if (inst == NULL)
      return 0;
    pfree(inst);
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* General case */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  if (atfunc)
  {
    /* AT function */
    const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
    bool lower_inc = seq->period.lower_inc;
    int nseqs = 0;
    for (int i = 1; i < seq->count; i++)
    {
      const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
      bool upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
      for (int j = 0; j < ss->count; j++)
        nseqs += tnumbersegm_restrict_span(inst1, inst2, interp, lower_inc,
          upper_inc, SPANSET_SP_N(ss, j), REST_AT, &result[nseqs]);
      inst1 = inst2;
      lower_inc = true;
    }
    if (nseqs > 1)
      tseqarr_sort(result, nseqs);
    return nseqs;
  }
  else
  {
    /*
     * MINUS function
     * Compute first the tnumberseq_at_spans, then compute its complement
     * Notice that in this case due to rounoff errors it may be the case
     * that temp is not equal to merge(atSpans(temp, .),minusSpans(temp, .),
     * since we kept the span values instead of the projected values when
     * computing atSpans
     */
    TSequenceSet *seqset = tnumberseq_cont_restrict_spanset(seq, ss, REST_AT);
    if (seqset == NULL)
    {
      result[0] = tsequence_copy(seq);
      return 1;
    }

    SpanSet *ps1 = tsequenceset_time(seqset);
    SpanSet *ps2 = minus_span_spanset(&seq->period, ps1);
    int newcount = 0;
    if (ps2)
    {
      newcount = tcontseq_at_tstzspanset1(seq, ps2, result);
      pfree(ps2);
    }
    pfree(seqset); pfree(ps1);
    return newcount;
  }
}

/**
 * @brief Restrict a temporal number to (the complement of) an array of spans
 * @param[in] seq Temporal number
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
TSequenceSet *
tnumberseq_cont_restrict_spanset(const TSequence *seq, const SpanSet *ss,
  bool atfunc)
{
  assert(seq); assert(ss);
  assert(temptype_basetype(seq->temptype) == ss->basetype);
  /* General case */
  int maxcount = seq->count * ss->count;
  /* For minus and linear interpolation we need the double of the count */
  if (! atfunc && MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    maxcount *= 2;
  TSequence **sequences = palloc(sizeof(TSequence *) * maxcount);
  int newcount = tnumberseq_cont_restrict_spanset_iter(seq, ss, atfunc,
    sequences);
  return tsequenceset_make_free(sequences, newcount, NORMALIZE);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal discrete sequence to (the complement of) its
 * minimum/maximum base value
 * @param[in] seq Temporal sequence
 * @param[in] min True if restricted to the minumum value, false for the
 * maximum value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_min(), #Temporal_at_max(), #Temporal_minus_min(),
 * #Temporal_minus_max()
 */
TSequence *
tdiscseq_restrict_minmax(const TSequence *seq, bool min, bool atfunc)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  Datum minmax = min ? tsequence_min_val(seq) : tsequence_max_val(seq);
  return tdiscseq_restrict_value(seq, minmax, atfunc);
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal continuous sequence to (the complement of) its
 * minimum/maximum base value
 * @param[in] seq Temporal sequence
 * @param[in] min True if restricted to the minumum value, false for the
 * maximum value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_min(), #Temporal_at_max(), #Temporal_minus_min(),
 * #Temporal_minus_max()
 */
TSequenceSet *
tcontseq_restrict_minmax(const TSequence *seq, bool min, bool atfunc)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);
  Datum minmax = min ? tsequence_min_val(seq) : tsequence_max_val(seq);
  return tcontseq_restrict_value(seq, minmax, atfunc);
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal discrete sequence to (the complement of) a
 * timestamptz
 * @note In order to be compatible with the corresponding functions for temporal
 * sequences that need to interpolate the value, it is necessary to return
 * a copy of the value.
 */
TInstant *
tdiscseq_at_timestamptz(const TSequence *seq, TimestampTz t)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  /* Bounding box test */
  if (! contains_span_timestamptz(&seq->period, t))
    return NULL;

  /* Instantenous sequence */
  if (seq->count == 1)
    return tinstant_copy(TSEQUENCE_INST_N(seq, 0));

  /* General case */
  const TInstant *inst;
  int loc = tdiscseq_find_timestamptz(seq, t);
  if (loc < 0)
    return NULL;
  inst = TSEQUENCE_INST_N(seq, loc);
  return tinstant_copy(inst);
}

/**
 * @brief Restrict a temporal discrete sequence to (the complement of) a
 * timestamptz
 * @note In order to be compatible with the corresponding functions for temporal
 * sequences that need to interpolate the value, it is necessary to return
 * a copy of the value.
 */
TSequence *
tdiscseq_minus_timestamptz(const TSequence *seq, TimestampTz t)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  /* Bounding box test */
  if (! contains_span_timestamptz(&seq->period, t))
    return tsequence_copy(seq);

  /* Instantenous sequence */
  if (seq->count == 1)
    return NULL;

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int count = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (inst->t != t)
      instants[count++] = (TInstant *) inst;
  }
  TSequence *result = (count == 0) ? NULL :
    tsequence_make(instants, count, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Restrict a temporal discrete sequence to (the complement of) a
 * timestamptz set
 */
TSequence *
tdiscseq_restrict_tstzset(const TSequence *seq, const Set *s, bool atfunc)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  TSequence *result;
  const TInstant *inst;

  /* Singleton timestamp set */
  if (s->count == 1)
  {
    Temporal *temp = atfunc ?
      (Temporal *) tdiscseq_at_timestamptz(seq,
        DatumGetTimestampTz(SET_VAL_N(s, 0))) :
      (Temporal *) tdiscseq_minus_timestamptz(seq,
        DatumGetTimestampTz(SET_VAL_N(s, 0)));
    if (temp == NULL || ! atfunc)
      return (TSequence *) temp;
    /* Transform the result of tdiscseq_at_timestamp into a sequence */
    result = tinstant_as_tsequence((const TInstant *) temp, DISCRETE);
    pfree(temp);
    return result;
  }

  /* Bounding box test */
  Span p;
  set_set_span(s, &p);
  if (! overlaps_span_span(&seq->period, &p))
    return atfunc ? NULL : tsequence_copy(seq);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    inst = TSEQUENCE_INST_N(seq, 0);
    if (tinstant_restrict_tstzset_test(inst, s, atfunc))
      return tsequence_copy(seq);
    return NULL;
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int i = 0, j = 0, ninsts = 0;
  while (i < seq->count && j < s->count)
  {
    inst = TSEQUENCE_INST_N(seq, i);
    TimestampTz t = DatumGetTimestampTz(SET_VAL_N(s, j));
    int cmp = timestamptz_cmp_internal(inst->t, t);
    if (cmp == 0)
    {
      if (atfunc)
        instants[ninsts++] = (TInstant *) inst;
      i++;
      j++;
    }
    else if (cmp < 0)
    {
      if (! atfunc)
        instants[ninsts++] = (TInstant *) inst;
      i++;
    }
    else
      j++;
  }
  /* For minus copy the instants after the discrete sequence */
  if (! atfunc)
  {
    while (i < seq->count)
      instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq, i++);
  }
  result = (ninsts == 0) ? NULL : tsequence_make(instants, ninsts, true, true,
    DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Restrict a temporal discrete sequence to (the complement of) a
 * timestamptz span
 */
TSequence *
tdiscseq_restrict_tstzspan(const TSequence *seq, const Span *s, bool atfunc)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  /* Bounding box test */
  if (! overlaps_span_span(&seq->period, s))
    return atfunc ? NULL : tsequence_copy(seq);

  /* Instantaneous sequence */
  if (seq->count == 1)
    return atfunc ? tsequence_copy(seq) : NULL;

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int count = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    bool contains = contains_span_timestamptz(s, inst->t);
    if ((atfunc && contains) || (! atfunc && ! contains))
      instants[count++] = (TInstant *) inst;
  }
  TSequence *result = (count == 0) ? NULL :
    tsequence_make(instants, count, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Restrict a discrete temporal sequence to (the complement of) a
 * timestamptz span set
 */
TSequence *
tdiscseq_restrict_tstzspanset(const TSequence *seq, const SpanSet *ss,
  bool atfunc)
{
  assert(seq); assert(ss);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  const TInstant *inst;

  /* Singleton span set */
  if (ss->count == 1)
    return tdiscseq_restrict_tstzspan(seq, SPANSET_SP_N(ss, 0), atfunc);

  /* Bounding box test */
  if (! overlaps_span_span(&seq->period, &ss->span))
    return atfunc ? NULL : tsequence_copy(seq);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    inst = TSEQUENCE_INST_N(seq, 0);
    if (tinstant_restrict_tstzspanset_test(inst, ss, atfunc))
      return tsequence_copy(seq);
    return NULL;
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int count = 0;
  for (int i = 0; i < seq->count; i++)
  {
    inst = TSEQUENCE_INST_N(seq, i);
    bool contains = contains_spanset_timestamptz(ss, inst->t);
    if ((atfunc && contains) || (! atfunc && ! contains))
      instants[count++] = (TInstant *) inst;
  }
  TSequence *result = (count == 0) ? NULL :
    tsequence_make(instants, count, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/*****************************************************************************/

/**
 * @brief Restrict the segment of a temporal sequence to a timestamptz
 * @param[in] inst1,inst2 Temporal instants defining the segment
 * @param[in] interp Interpolation of the segment
 * @param[in] t Timestamp
 * @pre The timestamp t satisfies `inst1->t <= t <= inst2->t`
 * @note The function creates a new value that must be freed
 */
TInstant *
tsegment_at_timestamptz(const TInstant *inst1, const TInstant *inst2,
  interpType interp, TimestampTz t)
{
  assert(inst1->t <= t); assert(t <= inst2->t);
  Datum startvalue = tinstant_value_p(inst1);
  if (inst1->t == t || (interp != LINEAR && t < inst2->t))
    return tinstant_make_intl(startvalue, inst1->temptype, t);
  Datum endvalue = tinstant_value_p(inst2);
  if (t == inst2->t)
    return tinstant_make_intl(endvalue, inst1->temptype, t);
  /* The point of a temporal point is written from the coordinates
   * #pointsegm_interpolate interpolates, as #tpointseq_make_coords writes
   * its points, unless the segment is constant, whose start value is the
   * value at every timestamp */
  if (tpoint_type(inst1->temptype) &&
      ! datum_eq(startvalue, endvalue, temptype_basetype(inst1->temptype)))
  {
    const GSERIALIZED *gs = DatumGetGserializedP(startvalue);
    bool hasz = (bool) FLAGS_GET_Z(gs->gflags);
    bool geodetic = (bool) FLAGS_GET_GEODETIC(gs->gflags);
    POINT4D p1, p2, p;
    datum_point4d(startvalue, &p1);
    datum_point4d(endvalue, &p2);
    /* The ratio #tsegment_value_at_timestamptz computes */
    long double ratio = (long double) (t - inst1->t) /
      (long double) (inst2->t - inst1->t);
    point4dsegm_interpolate(&p1, &p2, geodetic, ratio, &p);
    TInstant *result = palloc(tpointinst_coords_size(hasz));
    tpointinst_coords_set(result, NULL, p.x, p.y, hasz ? p.z : 0.0, hasz,
      geodetic, gserialized_get_srid(gs), t);
    return result;
  }
  Datum value = tsegment_value_at_timestamptz(startvalue, endvalue,
    inst1->temptype, inst1->t, inst2->t, t);
  TInstant *result = tinstant_make_intl(value, inst1->temptype, t);
  DATUM_FREE(value, temptype_basetype(inst1->temptype));
  return result;
}

/**
 * @brief Restrict a temporal continuous sequence to a timestamptz
 */
TInstant *
tcontseq_at_timestamptz(const TSequence *seq, TimestampTz t)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Bounding box test */
  if (! contains_span_timestamptz(&seq->period, t))
    return NULL;

  /* Instantaneous sequence */
  if (seq->count == 1)
    return tinstant_copy(TSEQUENCE_INST_N(seq, 0));

  /* General case */
  int n = tcontseq_find_timestamptz(seq, t);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, n);
  if (t == inst1->t)
    return tinstant_copy(inst1);
  else
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, n + 1);
    return tsegment_at_timestamptz(inst1, inst2,
      MEOS_FLAGS_GET_INTERP(seq->flags), t);
  }
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence to a timestamptz
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @csqlfn #Temporal_at_timestamptz() */
TInstant *
tsequence_at_timestamptz(const TSequence *seq, TimestampTz t)
{
  assert(seq);
  if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
    return tdiscseq_at_timestamptz(seq, t);
  else
    return tcontseq_at_timestamptz(seq, t);
}

/*****************************************************************************/

/**
 * @brief Construct a continuous sequence from a cut of a normalized sequence
 * @details The first and the last instants are instants of the sequence or
 * values interpolated on its segments, and the instants between them are
 * consecutive instants of the sequence. The result keeps the instants that
 * are not redundant. An interpolated value differs from
 * the instant it replaces, so it can make the instants next to it redundant.
 * Since no triple of consecutive instants of a normalized sequence is
 * redundant, the triples with the first or the last instant are the only
 * ones that #tinstarr_normalize can remove an instant from, and the result
 * is the normal form of the instants.
 * @param[in] instants Array of instants
 * @param[in] count Number of elements in the array
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 * @param[in] interp Interpolation
 */
static TSequence *
tcontseq_make_cut(TInstant **instants, int count, bool lower_inc,
  bool upper_inc, interpType interp)
{
  assert(instants); assert(count > 0); assert(interp != DISCRETE);
  if (count < 3)
    return tsequence_make(instants, count, lower_inc, upper_inc, interp,
      NORMALIZE_NO);
  /* A cut changes the runs the normalization restates, not only the triples
   * at its ends (#tinstarr_normalize_runs) */
  if (tinstarr_normalize_runs(instants[0], interp))
    return tsequence_make(instants, count, lower_inc, upper_inc, interp,
      NORMALIZE);

  MeosType basetype = temptype_basetype(instants[0]->temptype);
  TInstant **norminsts = palloc(sizeof(TInstant *) * count);
  const TInstant *first = instants[0];
  norminsts[0] = instants[0];
  int ninsts = 1;
  /* Remove the instants that the first instant makes redundant */
  int i = 1;
  while (i < count - 1 && tsequence_norm_test(tinstant_value_p(first),
      tinstant_value_p(instants[i]), tinstant_value_p(instants[i + 1]),
      basetype, interp, first->t, instants[i]->t, instants[i + 1]->t))
    i++;
  if (i < count - 1)
  {
    /* Keep the instants up to the one before the last instant, whose
     * triples are triples of the normalized sequence */
    for (int j = i; j < count - 2; j++)
      norminsts[ninsts++] = instants[j];
    /* Keep the instant before the last one unless the last instant makes it
     * redundant */
    const TInstant *inst1 = instants[count - 3];
    const TInstant *inst2 = instants[count - 2];
    const TInstant *inst3 = instants[count - 1];
    if (i == count - 2 || ! tsequence_norm_test(tinstant_value_p(inst1),
        tinstant_value_p(inst2), tinstant_value_p(inst3), basetype, interp,
        inst1->t, inst2->t, inst3->t))
      norminsts[ninsts++] = instants[count - 2];
  }
  norminsts[ninsts++] = instants[count - 1];
  TSequence *result = tsequence_make(norminsts, ninsts, lower_inc, upper_inc,
    interp, NORMALIZE_NO);
  pfree(norminsts);
  return result;
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal sequence to the complement of a timestamptz
 * (iterator function)
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @note This function is called for each sequence of a temporal sequence set
 */
int
tcontseq_minus_timestamp_iter(const TSequence *seq, TimestampTz t,
  TSequence **result)
{
  assert(seq); assert(result);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Bounding box test */
  if (! contains_span_timestamptz(&seq->period, t))
  {
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* Instantaneous sequence */
  if (seq->count == 1)
    return 0;

  /* General case */
  TInstant **instants = palloc0(sizeof(TInstant *) * seq->count);
  const TInstant *inst1, *inst2;
  inst1 = TSEQUENCE_INST_N(seq, 0);
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  int i, nseqs = 0;
  int n = tcontseq_find_timestamptz(seq, t);
  /* Compute the first sequence until t */
  if (n != 0 || inst1->t < t)
  {
    for (i = 0; i < n; i++)
      instants[i] = (TInstant *) TSEQUENCE_INST_N(seq, i);
    inst1 = TSEQUENCE_INST_N(seq, n);
    if (inst1->t == t)
    {
      if (interp == LINEAR)
      {
        instants[n] = (TInstant *) inst1;
        result[nseqs++] = tsequence_make(instants, n + 1,
          seq->period.lower_inc, false, interp, NORMALIZE_NO);
      }
      else
      {
        instants[n] = tinstant_make_intl(tinstant_value_p(instants[n - 1]),
          inst1->temptype, t);
        result[nseqs++] = tsequence_make(instants, n + 1,
          seq->period.lower_inc, false, interp, NORMALIZE_NO);
        pfree(instants[n]);
      }
    }
    else
    {
      /* inst1->t < t, so an instant follows the n-th one */
      inst2 = TSEQUENCE_INST_N(seq, n + 1);
      instants[n] = (TInstant *) inst1;
      instants[n + 1] = (interp == LINEAR) ?
        tsegment_at_timestamptz(inst1, inst2, interp, t) :
        tinstant_make_intl(tinstant_value_p(inst1), inst1->temptype, t);
      result[nseqs++] = tcontseq_make_cut(instants, n + 2,
        seq->period.lower_inc, false, interp);
      pfree(instants[n + 1]);
    }
  }
  /* Compute the second sequence after t, of which there is none where t is
   * the last instant, the n-th one being then followed by no instant */
  inst1 = TSEQUENCE_INST_N(seq, n);
  inst2 = (n < seq->count - 1) ? TSEQUENCE_INST_N(seq, n + 1) : NULL;
  if (inst2 && t < inst2->t)
  {
    instants[0] = tsegment_at_timestamptz(inst1, inst2, interp, t);
    for (i = 1; i < seq->count - n; i++)
      instants[i] = (TInstant *) TSEQUENCE_INST_N(seq, i + n);
    result[nseqs++] = tcontseq_make_cut(instants, seq->count - n, false,
      seq->period.upper_inc, interp);
    pfree(instants[0]);
  }
  pfree(instants);
  return nseqs;
}

/**
 * @brief Restrict a temporal sequence to the complement of a timestamptz
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 */
TSequenceSet *
tcontseq_minus_timestamptz(const TSequence *seq, TimestampTz t)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  TSequence *sequences[2];
  int count = tcontseq_minus_timestamp_iter(seq, t, sequences);
  if (count == 0)
    return NULL;
  TSequenceSet *result = tsequenceset_make(sequences, count, NORMALIZE_NO);
  for (int i = 0; i < count; i++)
    pfree(sequences[i]);
  return result;
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal sequence to a timestamptz set
 */
TSequence *
tcontseq_at_tstzset(const TSequence *seq, const Set *s)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  TInstant *inst;

  /* Singleton timestamp set */
  if (s->count == 1)
  {
    inst = tsequence_at_timestamptz(seq, DatumGetTimestampTz(SET_VAL_N(s, 0)));
    if (inst == NULL)
      return NULL;
    TSequence *result = tinstant_as_tsequence((const TInstant *) inst,
      DISCRETE);
    pfree(inst);
    return result;
  }

  /* Bounding box test */
  Span p;
  set_set_span(s, &p);
  if (! overlaps_span_span(&seq->period, &p))
    return NULL;

  inst = (TInstant *) TSEQUENCE_INST_N(seq, 0);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    if (! contains_set_value(s, TimestampTzGetDatum(inst->t)))
      return NULL;
    return tinstant_as_tsequence((const TInstant *) inst, DISCRETE);
  }

  /* General case */
  TimestampTz t = Max(DatumGetTimestampTz(seq->period.lower),
    DatumGetTimestampTz(SET_VAL_N(s, 0)));
  int loc;
  set_find_value(s, TimestampTzGetDatum(t), &loc);
  TInstant **instants = palloc(sizeof(TInstant *) * (s->count - loc));
  int ninsts = 0;
  for (int i = loc; i < s->count; i++)
  {
    t = DatumGetTimestampTz(SET_VAL_N(s, i));
    inst = tcontseq_at_timestamptz(seq, t);
    if (inst)
      instants[ninsts++] = inst;
  }
  return tsequence_make_free(instants, ninsts, true, true, DISCRETE,
    NORMALIZE_NO);
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal sequence to the complement of a timestamptz set
 * (iterator function)
 * @param[in] seq Temporal sequence
 * @param[in] s Tstzset
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @note This function is called for each sequence of a temporal sequence set
 * @return Number of resulting sequences returned
 */
int
tcontseq_minus_tstzset_iter(const TSequence *seq, const Set *s,
  TSequence **result)
{
  assert(seq); assert(s); assert(result);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Singleton timestamp set */
  if (s->count == 1)
    return tcontseq_minus_timestamp_iter(seq,
      DatumGetTimestampTz(SET_VAL_N(s, 0)), result);

  /* Bounding box test */
  Span p;
  set_set_span(s, &p);
  if (! overlaps_span_span(&seq->period, &p))
  {
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    if (contains_set_value(s,
          TimestampTzGetDatum(TSEQUENCE_INST_N(seq, 0)->t)))
      return 0;
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* General case */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  TInstant **tofree = palloc(sizeof(TInstant *) * Min(s->count, seq->count));
  bool lower_inc = seq->period.lower_inc;
  int i = 0,    /* current instant of the argument sequence */
    j = 0,      /* current timestamp of the argument timestamp set */
    nseqs = 0,  /* current number of new sequences */
    ninsts = 0, /* number of instants in the currently constructed sequence */
    nfree = 0;  /* number of instants to free */
  while (i < seq->count && j < s->count)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    TimestampTz t = DatumGetTimestampTz(SET_VAL_N(s, j));
    Datum value;
    if (inst->t < t)
    {
      instants[ninsts++] = (TInstant *) inst;
      i++; /* advance instants */
    }
    else if (inst->t == t)
    {
      /* Close the current sequence */
      if (ninsts > 0)
      {
        if (interp == LINEAR)
          instants[ninsts++] = (TInstant *) inst;
        else /* interp == STEP */
        {
          /* Take the value of the previous instant */
          value = tinstant_value_p(instants[ninsts - 1]);
          instants[ninsts] = tinstant_make_intl(value, inst->temptype, inst->t);
          tofree[nfree++] = instants[ninsts++];
        }
        result[nseqs++] = tcontseq_make_cut(instants, ninsts, lower_inc,
          false, interp);
        ninsts = 0;
      }
      /* If it is not the last instant start a new sequence */
      if (i < seq->count - 1)
      {
        instants[ninsts++] = (TInstant *) inst;
        lower_inc = false;
      }
      i++; /* advance instants */
      j++; /* advance timestamps */
    }
    else /* inst->t > t */
    {
      if (ninsts > 0)
      {
        /* Close the current sequence */
        if (interp == LINEAR)
        {
          /* Interpolate */
          Datum startvalue = tinstant_value_p(instants[ninsts - 1]);
          Datum endvalue = tinstant_value_p(inst);
          value = tsegment_value_at_timestamptz(startvalue, endvalue,
            inst->temptype, instants[ninsts - 1]->t, inst->t, t);
        }
        else
          /* Take the value of the previous instant */
          value = tinstant_value_p(instants[ninsts - 1]);
        instants[ninsts] = tinstant_make_intl(value, inst->temptype, t);
        tofree[nfree] = instants[ninsts++];
        result[nseqs++] = tcontseq_make_cut(instants, ninsts, lower_inc,
          false, interp);
        /* Restart a new sequence */
        instants[0] = tofree[nfree++];
        ninsts = 1;
        lower_inc = false;
      }
      j++; /* advance timestamps */
    }
  }
  /* Compute the sequence after the timestamp set */
  if (i < seq->count)
  {
    for (j = i; j < seq->count; j++)
      instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq, j);
  }
  if (ninsts > 0)
  {
    result[nseqs++] = tcontseq_make_cut(instants, ninsts, lower_inc,
      seq->period.upper_inc, interp);
  }
  pfree_array((void **) tofree, nfree);
  pfree(instants);
  return nseqs;
}

/**
 * @brief Restrict a temporal sequence to the complement of a timestamptz set
 */
TSequenceSet *
tcontseq_minus_tstzset(const TSequence *seq, const Set *s)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);
  TSequence **sequences = palloc0(sizeof(TSequence *) * (s->count + 1));
  int count = tcontseq_minus_tstzset_iter(seq, s, sequences);
  return tsequenceset_make_free(sequences, count, NORMALIZE);
}

/*****************************************************************************/

/**
 * @brief Restrict a continuous temporal sequence to a timestamptz span
 */
TSequence *
tcontseq_at_tstzspan(const TSequence *seq, const Span *s)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Bounding box test */
  Span inter;
  if (! inter_span_span(&seq->period, s, &inter))
    return NULL;

  /* Instantaneous sequence */
  if (seq->count == 1)
    return tsequence_copy(seq);

  /* General case */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  TSequence *result;
  /* Intersecting period is instantaneous */
  if (inter.lower == inter.upper)
  {
    TInstant *inst = tcontseq_at_timestamptz(seq, inter.lower);
    result = tinstant_as_tsequence(inst, interp);
    pfree(inst);
    return result;
  }

  int n = tcontseq_find_timestamptz(seq, inter.lower);
  /* If the lower bound of the intersecting period is exclusive */
  if (n == -1)
    n = 0;
  TInstant **instants = palloc(sizeof(TInstant *) * (seq->count - n));
  /* Compute the value at the beginning of the intersecting period */
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, n);
  const TInstant *inst2 = TSEQUENCE_INST_N(seq, n + 1);
  instants[0] = tsegment_at_timestamptz(inst1, inst2, interp, inter.lower);
  int ninsts = 1;
  for (int i = n + 2; i < seq->count; i++)
  {
    /* If the end of the intersecting period is between inst1 and inst2 */
    if (inst1->t <= DatumGetTimestampTz(inter.upper) &&
        DatumGetTimestampTz(inter.upper) <= inst2->t)
      break;

    inst1 = inst2;
    inst2 = TSEQUENCE_INST_N(seq, i);
    /* If the intersecting period contains inst1 */
    if (DatumGetTimestampTz(inter.lower) <= inst1->t &&
        inst1->t <= DatumGetTimestampTz(inter.upper))
      instants[ninsts++] = (TInstant *) inst1;
  }
  /* The last two values of sequences with step interpolation and
   * exclusive upper bound must be equal */
  if (interp == LINEAR || inter.upper_inc)
    instants[ninsts++] = tsegment_at_timestamptz(inst1, inst2, interp,
      inter.upper);
  else
  {
    Datum value = tinstant_value_p(instants[ninsts - 1]);
    instants[ninsts++] = tinstant_make_intl(value, seq->temptype, inter.upper);
  }
  result = tcontseq_make_cut(instants, ninsts, inter.lower_inc,
    inter.upper_inc, interp);

  pfree(instants[0]); pfree(instants[ninsts - 1]); pfree(instants);

  return result;
}

/**
 * @brief Restrict a temporal sequence to the complement of a timestamptz span
 * (iterator function)
 * @param[in] seq Temporal sequence
 * @param[in] s Span
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 */
int
tcontseq_minus_tstzspan_iter(const TSequence *seq, const Span *s,
  TSequence **result)
{
  assert(seq); assert(s); assert(result);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Bounding box test */
  if (! overlaps_span_span(&seq->period, s))
  {
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* Instantaneous sequence */
  if (seq->count == 1)
    return 0;

  /* General case */
  SpanSet *ss = minus_span_span(&seq->period, s);
  if (ss == NULL)
    return 0;
  for (int i = 0; i < ss->count; i++)
    result[i] = tcontseq_at_tstzspan(seq, SPANSET_SP_N(ss, i));
  int count = ss->count;
  pfree(ss);
  return count;
}

/**
 * @brief Restrict a temporal sequence to the complement of a timestamptz span
 */
TSequenceSet *
tcontseq_minus_tstzspan(const TSequence *seq, const Span *s)
{
  assert(seq); assert(s);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  TSequence *sequences[2];
  int count = tcontseq_minus_tstzspan_iter(seq, s, sequences);
  if (count == 0)
    return NULL;
  TSequenceSet *result = tsequenceset_make(sequences, count, NORMALIZE_NO);
  for (int i = 0; i < count; i++)
    pfree(sequences[i]);
  return result;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal value to (the complement of) a timestamptz span
 * @param[in] seq Temporal sequence
 * @param[in] s Span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzspan(), #Temporal_minus_tstzspan()
 */
Temporal *
tsequence_restrict_tstzspan(const TSequence *seq, const Span *s, bool atfunc)
{
  assert(seq); assert(s);
  if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
    return (Temporal *) tdiscseq_restrict_tstzspan(seq, s, atfunc);
  else
    return atfunc ?
      (Temporal *) tcontseq_at_tstzspan(seq, s) :
      (Temporal *) tcontseq_minus_tstzspan(seq, s);
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal sequence to a timestamptz span set
 * @param[in] seq Temporal sequence
 * @param[in] ss Span set
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @note This function is NOT called for each sequence of a temporal sequence
 * set but is called when computing tpointseq minus geometry
 */
int
tcontseq_at_tstzspanset1(const TSequence *seq, const SpanSet *ss,
  TSequence **result)
{
  assert(seq); assert(ss); assert(result);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Singleton span set */
  if (ss->count == 1)
  {
    result[0] = tcontseq_at_tstzspan(seq, SPANSET_SP_N(ss, 0));
    return 1;
  }

  /* Bounding box test */
  if (! overlaps_span_span(&seq->period, &ss->span))
    return 0;

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    if (! contains_spanset_timestamptz(ss, TSEQUENCE_INST_N(seq, 0)->t))
      return 0;
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* General case */
  int loc;
  /* The second argument in the following call should be a Datum */
  spanset_find_value(ss, seq->period.lower, &loc);
  int nseqs = 0;
  for (int i = loc; i < ss->count; i++)
  {
    const Span *s = SPANSET_SP_N(ss, i);
    TSequence *seq1 = tcontseq_at_tstzspan(seq, s);
    if (seq1)
      result[nseqs++] = seq1;
    if (DatumGetTimestampTz(seq->period.upper) < DatumGetTimestampTz(s->upper))
      break;
  }
  return nseqs;
}

/**
 * @brief Restrict a temporal sequence to the complement of a timestamptz span
 * set (iterator function)
 * @param[in] seq Temporal sequence
 * @param[in] ss Span set
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of elements in the output array
 * @note This function is called for each sequence of a temporal sequence set.
 * To avoid roundoff errors in the loop we must use (1) compute the
 * complement of the span set and (2) compute the "at" function
 */
int
tcontseq_minus_tstzspanset_iter(const TSequence *seq, const SpanSet *ss,
  TSequence **result)
{
  assert(seq); assert(ss); assert(result);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Singleton span set */
  if (ss->count == 1)
    return tcontseq_minus_tstzspan_iter(seq, SPANSET_SP_N(ss, 0), result);

  /* The sequence can be split at most into (count + 1) sequences
   *    |----------------------|
   *        |---| |---| |---|
   */

  /* Compute the complement of the span set */
  SpanSet *ss1 = minus_span_spanset(&seq->period, ss);
  if (! ss1)
    return 0;
  int nseqs = 0;
  for (int i = 0; i < ss1->count; i++)
    result[nseqs++] = tcontseq_at_tstzspan(seq, SPANSET_SP_N(ss1, i));
  pfree(ss1);
  return nseqs;
}

/**
 * @brief Restrict a temporal sequence to (the complement of) a timestamptz
 * span set
 * @param[in] seq Temporal sequence
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
TSequenceSet *
tcontseq_restrict_tstzspanset(const TSequence *seq, const SpanSet *ss,
  bool atfunc)
{
  assert(seq); assert(ss);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Bounding box test */
  if (! overlaps_span_span(&seq->period, &ss->span))
    return atfunc ? NULL : tsequence_as_tsequenceset(seq);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    if (contains_spanset_timestamptz(ss, TSEQUENCE_INST_N(seq, 0)->t))
      return atfunc ? tsequence_as_tsequenceset(seq) : NULL;
    return atfunc ? NULL : tsequence_as_tsequenceset(seq);
  }

  /* General case */
  int count = atfunc ? ss->count : ss->count + 1;
  TSequence **sequences = palloc(sizeof(TSequence *) * count);
  int count1 = atfunc ? tcontseq_at_tstzspanset1(seq, ss, sequences) :
    tcontseq_minus_tstzspanset_iter(seq, ss, sequences);
  return tsequenceset_make_free(sequences, count1, NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence to (the complement of) a timestamptz
 * span set
 * @param[in] seq Temporal sequence
 * @param[in] ss Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tsequence_restrict_tstzspanset(const TSequence *seq, const SpanSet *ss,
  bool atfunc)
{
  return MEOS_FLAGS_DISCRETE_INTERP(seq->flags) ?
      (Temporal *) tdiscseq_restrict_tstzspanset(seq, ss, atfunc) :
      (Temporal *) tcontseq_restrict_tstzspanset(seq, ss, atfunc);
}

/*****************************************************************************
 * Restriction Functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence set to (the complement of) a base value
 * @param[in] ss Temporal sequence set
 * @param[in] value Value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note There is no bounding box test in this function, it is done in the
 * dispatch function for all temporal types.
 * @csqlfn #Temporal_at_value(), #Temporal_minus_value()
 */
TSequenceSet *
tsequenceset_restrict_value(const TSequenceSet *ss, Datum value, bool atfunc)
{
  assert(ss);
  /* Singleton sequence set */
  if (ss->count == 1)
    return tcontseq_restrict_value(TSEQUENCESET_SEQ_N(ss, 0), value, atfunc);

  /* General case */
  int count = ss->totalcount;
  /* For minus and linear interpolation we need the double of the count */
  if (! atfunc && MEOS_FLAGS_LINEAR_INTERP(ss->flags))
    count *= 2;
  TSequence **sequences = palloc(sizeof(TSequence *) * count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
    nseqs += tcontseq_restrict_value_iter(TSEQUENCESET_SEQ_N(ss, i), value,
      atfunc, &sequences[nseqs]);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence set to (the complement of) an array of
 * base values
 * @param[in] ss Temporal sequence set
 * @param[in] s Set of base values
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre There are no duplicates values in the array
 * @csqlfn #Temporal_at_values(), #Temporal_minus_values()
 */
TSequenceSet *
tsequenceset_restrict_values(const TSequenceSet *ss, const Set *s,
  bool atfunc)
{
  assert(ss); assert(s);
  /* Singleton sequence set */
  if (ss->count == 1)
    return tcontseq_restrict_values(TSEQUENCESET_SEQ_N(ss, 0), s, atfunc);

  /* General case
   * Compute the AT function */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->totalcount *
     s->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
    nseqs += tsequence_at_values_iter(TSEQUENCESET_SEQ_N(ss, i), s,
      &sequences[nseqs]);
  TSequenceSet *atresult = tsequenceset_make_free(sequences, nseqs, NORMALIZE);
  if (atfunc)
    return atresult;

  /*
   * MINUS function
   * Compute the complement of the previous value.
   */
  if (nseqs == 0)
    return tsequenceset_copy(ss);

  SpanSet *ps1 = tsequenceset_time(ss);
  SpanSet *ps2 = tsequenceset_time(atresult);
  SpanSet *ps = minus_spanset_spanset(ps1, ps2);
  TSequenceSet *result = NULL;
  if (ps)
  {
    result = tsequenceset_restrict_tstzspanset(ss, ps, REST_AT);
    pfree(ps);
  }
  pfree(atresult); pfree(ps1); pfree(ps2);
  return result;
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal number to a span of base values
 * @param[in] ss Temporal sequence set
 * @param[in] s Span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note It is supposed that a bounding box test has been done in the dispatch
 * function.
 * @csqlfn #Tnumber_at_span(), #Tnumber_minus_span()
 */
TSequenceSet *
tnumberseqset_restrict_span(const TSequenceSet *ss, const Span *s,
  bool atfunc)
{
  assert(ss); assert(s);
  /* Singleton sequence set */
  if (ss->count == 1)
    return tnumberseq_cont_restrict_span(TSEQUENCESET_SEQ_N(ss, 0), s, atfunc);

  /* General case */
  int count = ss->totalcount;
  /* For minus and linear interpolation we need the double of the count */
  if (! atfunc && MEOS_FLAGS_LINEAR_INTERP(ss->flags))
    count *= 2;
  TSequence **sequences = palloc(sizeof(TSequence *) * count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
    nseqs += tnumberseq_cont_restrict_span_iter(TSEQUENCESET_SEQ_N(ss, i), s,
      atfunc, &sequences[nseqs]);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal number to (the complement of) an array of
 * spans of base values
 * @param[in] ss Temporal sequence set
 * @param[in] sps Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @return Resulting temporal number value
 * @csqlfn #Tnumber_at_spanset(), #Tnumber_minus_spanset()
 */
TSequenceSet *
tnumberseqset_restrict_spanset(const TSequenceSet *ss, const SpanSet *sps,
  bool atfunc)
{
  assert(ss); assert(sps);
  /* Singleton sequence set */
  if (ss->count == 1)
    return tnumberseq_cont_restrict_spanset(TSEQUENCESET_SEQ_N(ss, 0),
      sps, atfunc);

  /* General case */
  int maxcount = ss->totalcount * sps->count;
  /* For minus and linear interpolation we need the double of the count */
  if (! atfunc && MEOS_FLAGS_LINEAR_INTERP(ss->flags))
    maxcount *= 2;
  TSequence **sequences = palloc(sizeof(TSequence *) * maxcount);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
    nseqs += tnumberseq_cont_restrict_spanset_iter(TSEQUENCESET_SEQ_N(ss, i),
      sps, atfunc, &sequences[nseqs]);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence set to (the complement of) its
 * minimum/maximum base value
 * @param[in] ss Temporal sequence set
 * @param[in] min True if restricted to the minumum value, false for the
 * maximum value
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_min(), #Temporal_at_max(), #Temporal_minus_min(),
 * #Temporal_minus_max()
 */
TSequenceSet *
tsequenceset_restrict_minmax(const TSequenceSet *ss, bool min, bool atfunc)
{
  assert(ss);
  Datum minmax = min ? tsequenceset_min_val(ss) : tsequenceset_max_val(ss);
  return tsequenceset_restrict_value(ss, minmax, atfunc);
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence set to (the complement of) a timestamptz
 * @param[in] ss Temporal sequence set
 * @param[in] t Timestamp
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_timestamptz(), #Temporal_minus_timestamptz()
 */
Temporal *
tsequenceset_restrict_timestamptz(const TSequenceSet *ss, TimestampTz t,
  bool atfunc)
{
  assert(ss);
  /* Bounding box test */
  if (! contains_span_timestamptz(&ss->period, t))
    return atfunc ? NULL : (Temporal *) tsequenceset_copy(ss);

  /* Singleton sequence set */
  if (ss->count == 1)
    return atfunc ?
      (Temporal *) tcontseq_at_timestamptz(TSEQUENCESET_SEQ_N(ss, 0), t) :
      (Temporal *) tcontseq_minus_timestamptz(TSEQUENCESET_SEQ_N(ss, 0), t);

  /* General case */
  const TSequence *seq;
  if (atfunc)
  {
    int loc;
    if (! tsequenceset_find_timestamptz(ss, t, &loc))
      return NULL;
    seq = TSEQUENCESET_SEQ_N(ss, loc);
    return (Temporal *) tsequence_at_timestamptz(seq, t);
  }
  else
  {
    /* At most one composing sequence can be split into two */
    TSequence **sequences = palloc(sizeof(TSequence *) * (ss->count + 1));
    int i, nseqs = 0;
    for (i = 0; i < ss->count; i++)
    {
      seq = TSEQUENCESET_SEQ_N(ss, i);
      nseqs += tcontseq_minus_timestamp_iter(seq, t, &sequences[nseqs]);
      if (t < DatumGetTimestampTz(seq->period.upper))
      {
        i++;
        break;
      }
    }
    /* Copy the remaining sequences if went out of the for loop with the break */
    for (int j = i; j < ss->count; j++)
      sequences[nseqs++] = tsequence_copy(TSEQUENCESET_SEQ_N(ss, j));
    /* nseqs is never equal to 0 since in that case it is a singleton sequence
       set and it has been dealt by tcontseq_minus_timestamp above */
    assert(nseqs > 0);
    return (Temporal *) tsequenceset_make_free(sequences, nseqs, NORMALIZE_NO);
  }
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence set to (the complement of) a timestamptz
 * set
 * @param[in] ss Temporal sequence set
 * @param[in] s Set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzset(), #Temporal_minus_tstzset()
 */
Temporal *
tsequenceset_restrict_tstzset(const TSequenceSet *ss, const Set *s,
  bool atfunc)
{
  assert(ss); assert(s);
  /* Singleton timestamp set */
  if (s->count == 1)
  {
    Temporal *temp = tsequenceset_restrict_timestamptz(ss,
      DatumGetTimestampTz(SET_VAL_N(s, 0)), atfunc);
    if (atfunc && temp)
    {
      Temporal *result = (Temporal *) tinstant_as_tsequence(
        (const TInstant *) temp, DISCRETE);
      pfree(temp);
      return result;
    }
    return temp;
  }

  /* Bounding box test */
  Span s1;
  set_set_span(s, &s1);
  if (! overlaps_span_span(&ss->period, &s1))
    return atfunc ? NULL : (Temporal *) tsequenceset_copy(ss);

  /* Singleton sequence set */
  if (ss->count == 1)
    return atfunc ?
      (Temporal *) tcontseq_at_tstzset(TSEQUENCESET_SEQ_N(ss, 0), s) :
      (Temporal *) tcontseq_minus_tstzset(TSEQUENCESET_SEQ_N(ss, 0), s);

  /* General case */
  const TSequence *seq;
  if (atfunc)
  {
    TInstant **instants = palloc(sizeof(TInstant *) * s->count);
    int count = 0;
    int i = 0, j = 0;
    while (i < s->count && j < ss->count)
    {
      seq = TSEQUENCESET_SEQ_N(ss, j);
      TimestampTz t = DatumGetTimestampTz(SET_VAL_N(s, i));
      if (contains_span_timestamptz(&seq->period, t))
      {
        instants[count++] = tsequence_at_timestamptz(seq, t);
        i++;
      }
      else
      {
        if (t <= DatumGetTimestampTz(seq->period.lower))
          i++;
        if (t >= DatumGetTimestampTz(seq->period.upper))
          j++;
      }
    }
    return (Temporal *) tsequence_make_free(instants, count, true, true,
      DISCRETE, NORMALIZE_NO);
  }
  else
  {
    /* For the minus case each timestamp will split at most one
     * composing sequence into two */
    TSequence **sequences = palloc(sizeof(TSequence *) *
      (ss->count + s->count + 1));
    int nseqs = 0;
    for (int i = 0; i < ss->count; i++)
    {
      seq = TSEQUENCESET_SEQ_N(ss, i);
      nseqs += tcontseq_minus_tstzset_iter(seq, s, &sequences[nseqs]);

    }
    return (Temporal *) tsequenceset_make_free(sequences, nseqs, NORMALIZE);
  }
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence set to (the complement of) a timestamptz
 * span
 * @param[in] ss Temporal sequence set
 * @param[in] s Span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzspan(), #Temporal_minus_tstzspan()
 */
TSequenceSet *
tsequenceset_restrict_tstzspan(const TSequenceSet *ss, const Span *s,
  bool atfunc)
{
  /* Bounding box test */
  if (! overlaps_span_span(&ss->period, s))
    return atfunc ? NULL : tsequenceset_copy(ss);

  TSequence *seq;
  TSequenceSet *result;

  /* Singleton sequence set */
  if (ss->count == 1)
  {
    if (atfunc)
    {
      seq = tcontseq_at_tstzspan(TSEQUENCESET_SEQ_N(ss, 0), s);
      result = tsequence_as_tsequenceset(seq);
      pfree(seq);
      return result;
    }
    else
      return tcontseq_minus_tstzspan(TSEQUENCESET_SEQ_N(ss, 0), s);
  }

  /* General case */
  if (atfunc)
  {
    /* AT */
    int loc;
    tsequenceset_find_timestamptz(ss, DatumGetTimestampTz(s->lower), &loc);
    /* We are sure that loc < ss->count due to the bounding period test above */
    TSequence **sequences = palloc(sizeof(TSequence *) * (ss->count - loc));
    TSequence *tofree[2];
    int nseqs = 0, nfree = 0;
    for (int i = loc; i < ss->count; i++)
    {
      seq = (TSequence *) TSEQUENCESET_SEQ_N(ss, i);
      if (contains_span_span(s, &seq->period))
        sequences[nseqs++] = seq;
      else if (overlaps_span_span(s, &seq->period))
      {
        TSequence *newseq = tcontseq_at_tstzspan(seq, s);
        sequences[nseqs++] = tofree[nfree++] = newseq;
      }
      int cmp = timestamptz_cmp_internal(DatumGetTimestampTz(s->upper),
        DatumGetTimestampTz(seq->period.upper));
      if (cmp < 0 || (cmp == 0 && seq->period.upper_inc))
        break;
    }
    if (nseqs == 0)
    {
      pfree(sequences);
      return NULL;
    }
    /* Since both the tsequenceset and the period are normalized it is not
     * necessary to normalize the result of the projection */
    result = tsequenceset_make(sequences, nseqs, NORMALIZE_NO);
    for (int i = 0; i < nfree; i++)
      pfree(tofree[i]);
    pfree(sequences);
    return result;
  }
  else
  {
    /* MINUS */
    SpanSet *ps = tsequenceset_time(ss);
    SpanSet *resultps = minus_spanset_span(ps, s);
    result = NULL;
    if (resultps)
    {
      result = tsequenceset_restrict_tstzspanset(ss, resultps, REST_AT);
      pfree(resultps);
    }
    pfree(ps);
    return result;
  }
}

/**
 * @ingroup meos_internal_temporal_restrict
 * @brief Restrict a temporal sequence set to (the complement of) a timestamptz
 * span set
 * @param[in] ss Temporal sequence set
 * @param[in] ps Span set
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @csqlfn #Temporal_at_tstzspanset(), #Temporal_minus_tstzspanset()
 */
TSequenceSet *
tsequenceset_restrict_tstzspanset(const TSequenceSet *ss, const SpanSet *ps,
  bool atfunc)
{
  assert(ss); assert(ps);
  /* Singleton span set */
  if (ps->count == 1)
    return tsequenceset_restrict_tstzspan(ss, SPANSET_SP_N(ps, 0), atfunc);

  /* Bounding box test */
  if (! overlaps_span_span(&ss->period, &ps->span))
    return atfunc ? NULL : tsequenceset_copy(ss);

  /* Singleton sequence set */
  if (ss->count == 1)
    return tcontseq_restrict_tstzspanset(TSEQUENCESET_SEQ_N(ss, 0), ps, atfunc);

  /* General case */
  TSequence **sequences;
  int i = 0, j = 0, nseqs = 0;
  if (atfunc)
  {
    TimestampTz t = Max(DatumGetTimestampTz(ss->period.lower),
      DatumGetTimestampTz(ps->span.lower));
    tsequenceset_find_timestamptz(ss, t, &i);
    spanset_find_value(ps, DatumGetTimestampTz(t), &j);
    sequences = palloc(sizeof(TSequence *) * (ss->count + ps->count - i - j));
  }
  else
    sequences = palloc(sizeof(TSequence *) * (ss->count + ps->count));
  while (i < ss->count && j < ps->count)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    const Span *s = SPANSET_SP_N(ps, j);
    /* The sequence and the period do not overlap */
    if (left_span_span(&seq->period, s))
    {
      if (! atfunc)
        /* Copy the sequence */
        sequences[nseqs++] = tsequence_copy(seq);
      i++;
    }
    else if (overlaps_span_span(&seq->period, s))
    {
      if (atfunc)
      {
        /* Compute the restriction of the sequence and the period */
        TSequence *seq1 = tcontseq_at_tstzspan(seq, s);
        if (seq1)
          sequences[nseqs++] = seq1;
        int cmp = timestamptz_cmp_internal(DatumGetTimestampTz(seq->period.upper),
          DatumGetTimestampTz(s->upper));
        if (cmp == 0 && seq->period.upper_inc == s->upper_inc)
        {
          i++; j++;
        }
        else if (cmp < 0 ||
          (cmp == 0 && ! seq->period.upper_inc && s->upper_inc))
          i++;
        else
          j++;
      }
      else
      {
        /* Compute the difference of the sequence and the FULL periodset.
         * Notice that we cannot compute the difference with the
         * current period without replicating the functionality in
         * #tcontseq_minus_tstzspanset_iter */
        nseqs += tcontseq_minus_tstzspanset_iter(seq, ps, &sequences[nseqs]);
        i++;
      }
    }
    else
      j++;
  }
  if (! atfunc)
  {
    /* For minus copy the sequences after the span set */
    while (i < ss->count)
      sequences[nseqs++] = tsequence_copy(TSEQUENCESET_SEQ_N(ss, i++));
  }
  /* It is necessary to normalize despite the fact that both the tsequenceset
  * and the periodset are normalized */
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/*****************************************************************************
 * Restriction Functions: Before and after functions
 *****************************************************************************/

/**
 * @brief Restrict a temporal discrete sequence to the instants after or equal
 * to a timestamptz
 */
TSequence *
tdiscseq_before_timestamptz(const TSequence *seq, TimestampTz t, bool strict)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int count = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (inst->t < t || (! strict && inst->t == t))
      instants[count++] = (TInstant *) inst;
  }
  TSequence *result = (count == 0) ? NULL :
    tsequence_make(instants, count, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Keep the instants of a continuous temporal sequence before or equal
 * to a timestamptz
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly before, false when
 * the restriction is before or equal
 */
TSequence *
tcontseq_before_timestamptz(const TSequence *seq, TimestampTz t, bool strict)
{
  assert(seq);
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  assert(interp != DISCRETE);

  /* General case */
  TInstant **instants = palloc0(sizeof(TInstant *) * seq->count);
  int ninsts = 0;
  bool upper_inc1 = ! strict;
  const TInstant *prev = NULL;
  TInstant *tofree[2] = {0};
  int nfree = 0;
  for (int i = 0; i < seq->count; i++)
  {
    Datum value;
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    int cmp = timestamptz_cmp_internal(inst->t, t);
    if (cmp < 0)
      instants[ninsts++] = (TInstant *) inst;
    else if (cmp == 0)
    {
      value = strict ?
        tinstant_value_p(instants[ninsts - 1]) : tinstant_value_p(inst);
      instants[ninsts++] = tofree[nfree++] = tinstant_make_intl(value,
        inst->temptype, t);
      break;
    }
    else /* inst->t > t  */
    {
      if (interp == STEP)
      {
        value = tinstant_value_p(inst);
        instants[ninsts++] = tofree[nfree++] = tinstant_make_intl(value,
           inst->temptype, t);
      }
      else
      {
        /* Interpolate */
        Datum startvalue, endvalue;
        if (i == 0)
        {
          const TInstant *next = TSEQUENCE_INST_N(seq, 1);
          startvalue = tinstant_value_p(inst);
          endvalue = tinstant_value_p(next);
          value = tsegment_value_at_timestamptz(startvalue, endvalue,
            inst->temptype, inst->t, next->t, t);
          instants[ninsts++] = tofree[nfree++] = tinstant_make_free(value,
            inst->temptype, t);
        }
        if (i > 0)
        {
          startvalue = tinstant_value_p(prev);
          endvalue = tinstant_value_p(inst);
          value = tsegment_value_at_timestamptz(startvalue, endvalue,
            inst->temptype, prev->t, inst->t, t);
          instants[ninsts++] = tofree[nfree++] = tinstant_make_free(value,
            inst->temptype, t);
        }
      }

      break;
    }
    prev = inst;
  }
  /* Construct the result */
  TSequence *result = NULL;
  if (ninsts > 0)
  {
    if (ninsts == 1)
      upper_inc1 = true;
    else
    {
      /* The last two values of sequences with step interpolation and
         exclusive upper bound must be equal */
      MeosType basetype = temptype_basetype(seq->temptype);
      if (interp != LINEAR && datum_ne(tinstant_value_p(instants[ninsts - 2]),
          tinstant_value_p(instants[ninsts - 1]), basetype))
      {
        instants[ninsts - 1] = tinstant_make_intl(tinstant_value_p(instants[ninsts - 2]),
          instants[ninsts - 1]->temptype, instants[ninsts - 1]->t);
        tofree[nfree++] = instants[ninsts - 1];
      }
    }
    result = tsequence_make(instants, ninsts, seq->period.lower_inc,
      upper_inc1, interp, NORMALIZE);
  }
  pfree(instants);
  if (nfree)
  {
    for (int i = 0; i < nfree; i++)
      pfree(tofree[i]);
  }
  return result;
}

/**
 * @brief Keep the instants of a temporal sequence before or equal to a
 * timestamptz
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly before, false when
 * the restriction is before or equal
 */
TSequence *
tsequence_before_timestamptz(const TSequence *seq, TimestampTz t, bool strict)
{
  assert(seq);

  /* When not strict, compare the timestamp with the lower bound */
  if (! strict)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
    if (inst->t == t && seq->period.lower_inc)
      return tinstant_as_tsequence(inst, MEOS_FLAGS_GET_INTERP(seq->flags));
    inst = TSEQUENCE_INST_N(seq, seq->count - 1);
    if (inst->t == t)
      return tsequence_copy(seq);
  }

  /* Bounding box test */
  if (left_span_value(&seq->period, TimestampTzGetDatum(t)))
    return tsequence_copy(seq);
  if (right_span_value(&seq->period, TimestampTzGetDatum(t)) || 
      timestamptz_cmp_internal(t, seq->period.lower) == 0)
    return NULL;

  /* Dispatch according to the interpolation */
  return (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE) ?
    tdiscseq_before_timestamptz(seq, t, strict) :
    tcontseq_before_timestamptz(seq, t, strict);
}

/*****************************************************************************/

/**
 * @brief Restrict a temporal discrete sequence to the instants before or equal
 * to a timestamptz
 * @note We cannot use the same approach as for continuous sequence because 
 * function #tdiscseq_find_timestamptz returns -1 if the timestamp to findfirst
 * is located between two instants.
 */
TSequence *
tdiscseq_after_timestamptz(const TSequence *seq, TimestampTz t, bool strict)
{
  assert(seq); assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int ninsts = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    int cmp = timestamptz_cmp_internal(inst->t, t);
    if (cmp > 0 || (! strict && cmp == 0))
      instants[ninsts++] = (TInstant *) inst;
    else
      break;
  }
  TSequence *result = (ninsts == 0) ? NULL :
    tsequence_make(instants, ninsts, true, true, DISCRETE, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Keep the instants of a continuous temporal sequence after or equal
 * to a timestamptz
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly after, false when
 * the restriction is after or equal
 */
TSequence *
tcontseq_after_timestamptz(const TSequence *seq, TimestampTz t, bool strict)
{
  assert(seq); 
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  assert(interp != DISCRETE);

  /* General case */
  int n = tcontseq_find_timestamptz(seq, t);
  if (n < 0)
    return NULL;
  int count = seq->count - n;
  TInstant **instants = palloc0(sizeof(TInstant *) * count);

  /* Set the first instant */
  const TInstant *inst = TSEQUENCE_INST_N(seq, n);
  TInstant *tofree[2] = {0};
  int nfree = 0;
  if (timestamptz_cmp_internal(inst->t, t) == 0)
    instants[0] = (TInstant *) inst;
  else /* (inst->t > t) */
  {
    Datum value;
    if (interp == STEP)
    {
      value = tinstant_value_p(inst);
      instants[0] = tofree[nfree++] = tinstant_make_intl(value, inst->temptype, t);
    }
    else
    {
      /* Interpolate */
      const TInstant *next = TSEQUENCE_INST_N(seq, n + 1);
      Datum startvalue = tinstant_value_p(inst);
      Datum endvalue = tinstant_value_p(next);
      value = tsegment_value_at_timestamptz(startvalue, endvalue,
        inst->temptype, inst->t, next->t, t);
      instants[0] = tofree[nfree++] = tinstant_make_free(value, inst->temptype,
        t);
    }
  }
  bool lower_inc1 = ! strict;

  /* Continue with the subsequent instants */
  int ninsts = 1;
  for (int i = n + 1; i < seq->count; i++)
    instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq, i);

  /* Construct the result */
  TSequence *result = NULL;
  if (ninsts > 0)
  {
    if (ninsts == 1)
      lower_inc1 = true;
    else
    {
      /* The last two values of sequences with step interpolation and
         exclusive upper bound must be equal */
      MeosType basetype = temptype_basetype(seq->temptype);
      if (interp != LINEAR &&
          datum_ne(tinstant_value_p(instants[ninsts - 2]),
            tinstant_value_p(instants[ninsts - 1]), basetype))
      {
        instants[ninsts - 1] = tinstant_make_intl(tinstant_value_p(instants[ninsts - 2]),
          instants[ninsts - 1]->temptype, instants[ninsts - 1]->t);
        tofree[nfree++] = instants[ninsts - 1];
      }
    }
    result = tsequence_make(instants, ninsts, lower_inc1,
      seq->period.upper_inc, interp, NORMALIZE);
  }
  pfree(instants);
  if (nfree)
  {
    for (int i = 0; i < nfree; i++)
      pfree(tofree[i]);
  }
  return result;
}

/**
 * @brief Keep the instants of a temporal sequence before or equal to a
 * timestamptz
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly before, false when
 * the restriction is before or equal
 */
TSequence *
tsequence_after_timestamptz(const TSequence *seq, TimestampTz t, bool strict)
{
  assert(seq); assert(seq->count > 0);

  /* When not strict, compare the timestamp with the upper bound */
  if (! strict)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, 0);
    if (inst->t == t)
      return tsequence_copy(seq);
    inst = TSEQUENCE_INST_N(seq, seq->count - 1);
    if (inst->t == t && seq->period.upper_inc)
      return tinstant_as_tsequence(inst, MEOS_FLAGS_GET_INTERP(seq->flags));
  }

  /* Bounding box test */
  if (left_span_value(&seq->period, TimestampTzGetDatum(t)) || 
      timestamptz_cmp_internal(t, seq->period.upper) == 0)
    return NULL;
  if (right_span_value(&seq->period, TimestampTzGetDatum(t)))
    return tsequence_copy(seq);

  /* Dispatch according to the interpolation */
  return (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE) ?
    tdiscseq_after_timestamptz(seq, t, strict) :
    tcontseq_after_timestamptz(seq, t, strict);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_modif
 * @brief Keep the instants of a temporal sequence set before or equal to a
 * timestamptz
 * @param[in] ss Temporal sequence set
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly before, false when
 * the restriction is before or equal
 * @csqlfn #Temporal_before_timestamptz()
 */
TSequenceSet *
tsequenceset_before_timestamptz(const TSequenceSet *ss, TimestampTz t,
  bool strict)
{
  assert(ss);

  /* When not strict, compare the timestamp with the lower bound */
  if (! strict)
  {
    const TInstant *inst = TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, 0), 0);
    if (inst->t == t && ss->period.lower_inc)
      return tinstant_as_tsequenceset(inst, MEOS_FLAGS_GET_INTERP(ss->flags));
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, ss->count - 1);
    inst = TSEQUENCE_INST_N(seq, seq->count - 1);
    if (inst->t == t)
      return tsequenceset_copy(ss);
  }

  /* Bounding box test */
  if (left_span_value(&ss->period, TimestampTzGetDatum(t)))
    return tsequenceset_copy(ss);
  if (right_span_value(&ss->period, TimestampTzGetDatum(t)) || 
      timestamptz_cmp_internal(t, ss->period.lower) == 0)
    return NULL;

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * (ss->count));
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    /* We cannot call directly the function tcontseq_before_timestamptz */
    TSequence *seq = tsequence_before_timestamptz(TSEQUENCESET_SEQ_N(ss, i), t,
      strict);
    if (seq)
    {
      sequences[nseqs++] = seq;
      if (timestamptz_cmp_internal(t, seq->period.upper) <= 0)
        break;
    }
  }
  assert(nseqs > 0);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_temporal_modif
 * @brief Keep the instants of a temporal sequence set after or equal to a
 * timestamptz
 * @param[in] ss Temporal sequence set
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly after, false when
 * the restriction is after or equal
 * @csqlfn #Temporal_after_timestamptz()
 */
TSequenceSet *
tsequenceset_after_timestamptz(const TSequenceSet *ss, TimestampTz t,
  bool strict)
{
  assert(ss);

  /* When not strict, compare the timestamp with the lower bound */
  if (! strict)
  {
    const TInstant *inst = TSEQUENCE_INST_N(TSEQUENCESET_SEQ_N(ss, 0), 0);
    if (inst->t == t)
      return tsequenceset_copy(ss);
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, ss->count - 1);
    inst = TSEQUENCE_INST_N(seq, seq->count - 1);
    if (inst->t == t && ss->period.upper_inc)
      return tinstant_as_tsequenceset(inst, MEOS_FLAGS_GET_INTERP(ss->flags));
  }

  /* Bounding box test */
  if (left_span_value(&ss->period, TimestampTzGetDatum(t)) || 
      timestamptz_cmp_internal(t, ss->period.upper) == 0)
    return NULL;
  if (right_span_value(&ss->period, TimestampTzGetDatum(t)))
    return tsequenceset_copy(ss);

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    /* We cannot call directly the function tcontseq_before_timestamptz */
    TSequence *seq = tsequence_after_timestamptz(TSEQUENCESET_SEQ_N(ss, i), t,
      strict);
    if (seq)
      sequences[nseqs++] = seq;
  }
  assert(nseqs > 0);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE_NO);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_restrict
 * @brief Restrict a temporal value to the instants before or equal a
 * timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly before, false when
 * the restriction is before or equal
 * @csqlfn #Temporal_before_timestamptz()
 */
Temporal *
temporal_before_timestamptz(const Temporal *temp, TimestampTz t, bool strict)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_before_timestamptz((TInstant *) work, t,
        strict);
      break;
    case TSEQUENCE:
      result = (Temporal *) tsequence_before_timestamptz((TSequence *) work, t,
        strict);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_before_timestamptz(
        (TSequenceSet *) work, t, strict);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/**
 * @ingroup meos_temporal_restrict
 * @brief Restrict a temporal value to the instants after or equal a
 * timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the restriction is strictly after, false when
 * the restriction is after or equal
 * @csqlfn #Temporal_after_timestamptz(), Temporal_after_eq_timestamptz()
 */
Temporal *
temporal_after_timestamptz(const Temporal *temp, TimestampTz t, bool strict)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(temp, NULL);

  const GSERIALIZED *geom;
  Temporal *work = temporal_strip_geom(temp, &geom);
  if (! work)
    return NULL;

  Temporal *result;
  assert(temptype_subtype(work->subtype));
  switch (work->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinstant_after_timestamptz((TInstant *) work, t,
        strict);
      break;
    case TSEQUENCE:
      result = (Temporal *) tsequence_after_timestamptz((TSequence *) work, t,
        strict);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tsequenceset_after_timestamptz(
        (TSequenceSet *) work, t, strict);
  }
  if (work != temp)
    pfree(work);
  return temporal_attach_geom(geom, result);
}

/*****************************************************************************/
