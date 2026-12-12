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
 * @brief Spatiotemporal relationships for temporal circular buffers
 * @details These relationships are applied at each instant and result in a
 * temporal Boolean.
 *
 * The following relationships are supported: `tcontains`, `tcovers`,
 * `tdisjoint`, `tintersects`, `ttouches`, and `tdwithin`.
 */

#include "geo/tgeo_tempspatialrels.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/timestamp.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal_geo.h>
#include "temporal/lifting.h"
#include "temporal/span.h"
#include "temporal/tbool_ops.h"
#include "temporal/temporal_compops.h"
#include "temporal/tinstant.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tgeo_spatialrels.h"
#include "cbuffer/cbuffer.h"
#include "cbuffer/tcbuffer.h"
#include "cbuffer/tcbuffer_boxops.h"
#include "cbuffer/tcbuffer_spatialfuncs.h"
#include "cbuffer/tcbuffer_spatialrels.h"

/*****************************************************************************
 * Generic functions
 *****************************************************************************/

/**
 * @brief Return the value of a spatial relationship between the disc of a
 * temporal circular buffer instant and a geometry
 * @param[in] inst Temporal instant
 * @param[in] gs Geometry
 * @param[in] invert True if the arguments should be inverted
 * @param[in] func Spatial relationship function to be applied
 */
static Datum
tcbufferinst_geo_rel(const TInstant *inst, const GSERIALIZED *gs, bool invert,
  datum_func2 func)
{
  const Cbuffer *cb = DatumGetCbufferP(tinstant_value_p(inst));
  /* The containment of a geometry by the disc is read from the distances of
   * the geometry to the centre, which are exact for a circular arc, where a
   * relationship of the rendered disc is read from a polygonal approximation
   * of it */
  if (! invert)
  {
    int res = -1;
    if (func == &datum_geom_contains)
      res = cbuffer_contains_geo(cb, gs);
    else if (func == &datum_geom_covers)
      res = cbuffer_covers_geo(cb, gs);
    if (res >= 0)
      return BoolGetDatum(res > 0);
  }

  GSERIALIZED *disc = cbuffer_to_geom(cb);
  int result = spatialrel_geo_geo(disc, gs, (Datum) NULL, (varfunc) func, 2,
    invert);
  pfree(disc);
  return BoolGetDatum(result > 0);
}

/**
 * @brief Return a temporal sequence Boolean assembled from the values computed
 * for the instants of a temporal circular buffer sequence
 * @details An exclusive upper bound excludes the last instant from the
 * sequence, so step interpolation carries the value of the previous instant
 * there
 * @param[in] instants Instants of the result, freed by the function
 * @param[in] count Number of instants
 * @param[in] lower_inc,upper_inc Bounds of the sequence
 * @param[in] interp Interpolation of the result
 */
static TSequence *
tcbufferseq_geo_rel_seq(TInstant **instants, int count, bool lower_inc,
  bool upper_inc, interpType interp)
{
  if (interp == STEP && count > 1 && ! upper_inc)
  {
    TInstant *last = instants[count - 1];
    instants[count - 1] = tinstant_make(
      tinstant_value_p(instants[count - 2]), T_TBOOL, last->t);
    pfree(last);
  }
  return tsequence_make_free(instants, count, lower_inc, upper_inc, interp,
    NORMALIZE);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a geometry satisfy a spatial relationship
 * @details The relationship holds between the disc at each value and the
 * geometry, the granularity at which the ever and always relationships of this
 * family read it
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] invert True if the arguments should be inverted
 * @param[in] func Spatial relationship function to be applied
 */
Temporal *
tspatialrel_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs,
  bool invert, datum_func2 func)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
  {
    const TInstant *inst = (TInstant *) temp;
    return (Temporal *) tinstant_make(
      tcbufferinst_geo_rel(inst, gs, invert, func), T_TBOOL, inst->t);
  }

  int count;
  const TInstant **instants = temporal_insts_p(temp, &count);
  TInstant **res = palloc(sizeof(TInstant *) * count);
  for (int i = 0; i < count; i++)
    res[i] = tinstant_make(tcbufferinst_geo_rel(instants[i], gs, invert, func),
      T_TBOOL, instants[i]->t);
  pfree(instants);

  /* The result of a relationship is a Boolean, which has no interpolation */
  interpType interp =
    (MEOS_FLAGS_GET_INTERP(temp->flags) == DISCRETE) ? DISCRETE : STEP;
  if (temp->subtype == TSEQUENCE)
  {
    const TSequence *seq = (TSequence *) temp;
    return (Temporal *) tcbufferseq_geo_rel_seq(res, count,
      seq->period.lower_inc, seq->period.upper_inc, interp);
  }

  /* TSEQUENCESET */
  const TSequenceSet *ss = (TSequenceSet *) temp;
  TSequence **seqs = palloc(sizeof(TSequence *) * ss->count);
  int k = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    TInstant **sinsts = palloc(sizeof(TInstant *) * seq->count);
    for (int j = 0; j < seq->count; j++)
      sinsts[j] = res[k++];
    seqs[i] = tcbufferseq_geo_rel_seq(sinsts, seq->count,
      seq->period.lower_inc, seq->period.upper_inc, interp);
  }
  pfree(res);
  return (Temporal *) tsequenceset_make_free(seqs, ss->count, NORMALIZE);
}

/**
 * @brief Return a temporal Boolean that states whether two temporal circular
 * buffers satisfy a spatial relationship
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] func Spatial relationship function to be applied
 */
Temporal *
tspatialrel_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  datum_func2 func)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2))
    return NULL;
  return tspatialrel_tspatial_tspatial(temp1, temp2, NULL,
    (varfunc) func, 0, INVERT_NO);
}

/*****************************************************************************
 * `tintersects` and `tdisjoint` functions with a geometry
 * Note that these functions with a cbuffer are provided for all spatial types
 *****************************************************************************/

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer instant and a geometry intersect or are disjoint
 * @param[in] inst Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
Temporal *
tinterrel_tcbufferinst_geom(const TInstant *inst, const GSERIALIZED *gs,
  bool tinter)
{
  assert(inst); assert(gs); assert(! gserialized_is_empty(gs));
  assert(inst->temptype == T_TCBUFFER);
  GSERIALIZED *trav = tcbufferinst_traversed_area(inst);
  /* The intersection is NULL both where the two do not meet and where it
   * raises an error, which the error number set since the reset tells apart */
  int last_errno = meos_errno_reset();
  GSERIALIZED *inter = geom_intersection2d_coll(trav, gs);
  pfree(trav);
  if (! inter && meos_errno())
    return NULL;
  meos_errno_restore(last_errno);
  Datum datum_true = tinter ? BoolGetDatum(true) : BoolGetDatum(false);
  Datum datum_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  /* If there is no intersection */
  if (! inter)
    return (Temporal *) tinstant_make(datum_false, T_TBOOL, inst->t);
  pfree(inter);
  return (Temporal *) tinstant_make(datum_true, T_TBOOL, inst->t);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer sequence and a geometry intersect or are disjoint
 * @details The sequence has discrete interpolation.
 * @param[in] seq Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
static Temporal *
tinterrel_tcbufferseq_disc_geom(const TSequence *seq, const GSERIALIZED *gs,
  bool tinter)
{
  assert(seq); assert(gs); assert(! gserialized_is_empty(gs));
  assert(seq->count > 1); assert(seq->temptype == T_TCBUFFER);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  /* Compute the intersection of the traversed area of a temporal circular
   * buffer and the geometry */
  GSERIALIZED *trav = tcbufferseq_traversed_area(seq, false);
  /* The intersection is NULL both where the two do not meet and where it
   * raises an error, which the error number set since the reset tells apart */
  int last_errno = meos_errno_reset();
  GSERIALIZED *inter = geom_intersection2d_coll(trav, gs);
  pfree(trav);
  if (! inter && meos_errno())
    return NULL;
  meos_errno_restore(last_errno);
  /* If there is no intersection */
  Datum datum_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  if (! inter)
    return (Temporal *) tsequence_from_base_temp(datum_false, T_TBOOL, seq);
  /* Get the points composing the intersection */
  int npoints;
  GSERIALIZED **points = geo_pointarr(inter, &npoints);
  pfree(inter);
  Set *s = NULL;
  /* Iterate for the points composing the intersection */
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    GSERIALIZED *circle = tcbufferinst_traversed_area(inst);
    /* Loop for each point in the intersection */
    bool found = false;
    for (int j = 0; j < npoints; j++)
    {
      found = geom_intersects2d(circle, points[j]);
      if (found)
        break;
    }
    /* If intersection found */
    if (found)
    {
      if (! s)
        /* Initialize the set for the first time */
        s = value_set(TimestampTzGetDatum(inst->t), T_TIMESTAMPTZ);
      else
      {
        /* Compute the union of the set and the newly found timestamp */
        Set *s1 = union_set_value(s, TimestampTzGetDatum(inst->t));
        pfree(s);
        s = s1;
      }
    }
    pfree(circle);
  }
  pfree_array((void *) points, npoints);
  /* Compute the result */
  Datum bool_true = tinter ? BoolGetDatum(true) : BoolGetDatum(false);
  Datum bool_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  /* If no individual instant intersects */
  if (! s)
    return (Temporal *) tsequence_from_base_temp(bool_false, T_TBOOL, seq);
  TSequence *res_true = tsequence_from_base_tstzset(bool_true, T_TBOOL, s);
  int count;
  TimestampTz *times = tsequence_timestamps(seq, &count);
  Datum *datumarr = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; i++)
    datumarr[i] = TimestampTzGetDatum(times[i]);
  pfree(times);
  Set *s_time = set_make_free(datumarr, count, T_TIMESTAMPTZ, ORDER);
  Set *s_minus = minus_set_set(s_time, s);
  /* If the result is true for the whole sequence set `s_minus` is empty */
  Temporal *result;
  if (s_minus)
  {
    TSequence *res_false = tsequence_from_base_tstzset(bool_false, T_TBOOL,
      s_minus);
    result = tsequence_merge(res_true, res_false);
    pfree(res_true); pfree(s_minus); pfree(res_false);
  }
  else
    result = (Temporal *) res_true;
  pfree(s); pfree(s_time); 
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer sequence and a geometry intersect or are disjoint
 * @details The sequence has step interpolation.
 * @param[in] seq Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
static Temporal *
tinterrel_tcbufferseq_step_geom(const TSequence *seq, const GSERIALIZED *gs,
  bool tinter)
{
  assert(seq); assert(gs); assert(! gserialized_is_empty(gs));
  assert(seq->count > 1); assert(seq->temptype == T_TCBUFFER);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == STEP);
  /* Compute the intersection of the traversed area of a temporal circular
   * buffer and the geometry */
  GSERIALIZED *trav = tcbufferseq_traversed_area(seq, false);
  /* The intersection is NULL both where the two do not meet and where it
   * raises an error, which the error number set since the reset tells apart */
  int last_errno = meos_errno_reset();
  GSERIALIZED *inter = geom_intersection2d_coll(trav, gs);
  pfree(trav);
  if (! inter && meos_errno())
    return NULL;
  meos_errno_restore(last_errno);
  /* If there is no intersection */
  Datum datum_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  if (! inter)
    return (Temporal *) tsequence_from_base_temp(datum_false, T_TBOOL, seq);
  /* Get the points composing the intersection */
  int npoints;
  GSERIALIZED **points = geo_pointarr(inter, &npoints);
  pfree(inter);
  SpanSet *ss = NULL;
  bool lower_inc = seq->period.lower_inc;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    const TInstant *next = (i < seq->count - 1) ?
      TSEQUENCE_INST_N(seq, i + 1) : inst;
    TimestampTz mint = DT_NOEND, maxt = DT_NOBEGIN;
    bool upper_inc = (i == seq->count - 1) ? false : seq->period.upper_inc;
    GSERIALIZED *circle = tcbufferinst_traversed_area(inst);
    /* Loop for each point in the intersection */
    for (int j = 0; j < npoints; j++)
    {
      if (geom_intersects2d(circle, points[j]))
      {
        if (timestamptz_cmp_internal(inst->t, mint) < 0)
          mint = inst->t;
        if (timestamptz_cmp_internal(next->t, maxt) > 0)
          maxt = next->t;
      }
    }
    /* If intersection found */
    if (mint != DT_NOEND && maxt != DT_NOBEGIN)
    {
      /* If mint and maxt are equal they cannot be at an exclusive bound */
      if (mint != maxt || ( ! (mint == inst->t && ! lower_inc) &&
           ! (mint == next->t && ! upper_inc) ) )
      {
        bool lower_inc1, upper_inc1;
        if (mint == maxt)
        {
          lower_inc1 = upper_inc1 = true;
        }
        else
        {
          lower_inc1 = (mint == inst->t) ? lower_inc : true;
          upper_inc1 = (maxt == next->t) ? upper_inc : true;
        }
        Span *s = span_make(TimestampTzGetDatum(mint),
          TimestampTzGetDatum(maxt), lower_inc1, upper_inc1, T_TIMESTAMPTZ);
        if (! ss)
          /* Initialize the spanset for the first time */
          ss = span_to_spanset(s);
        else
        {
          /* Compute the union of the spanset and the newly found span bounds */
          SpanSet *ss1 = union_spanset_span(ss, s);
          pfree(ss);
          ss = ss1;
        }
        pfree(s);
      }
    }
    pfree(circle);
  }
  pfree_array((void *) points, npoints);
  /* If there is no intersection */
  if (! ss)
    return NULL;
  Temporal *result = tbool_value_on_tstzspanset((const Temporal *) seq, ss,
    tinter);
  pfree(ss);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer sequence with linear interpolation and a geometry intersect
 * @param[in] seq Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
static Temporal *
tinterrel_tcbufferseq_linear_geom(const TSequence *seq, const GSERIALIZED *gs,
  bool tinter)
{
  assert(seq); assert(gs); assert(seq->count > 1);
  assert(! gserialized_is_empty(gs)); assert(seq->temptype == T_TCBUFFER);
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  /* Compute the intersection of the traversed area of a temporal circular
   * buffer and the geometry */
  GSERIALIZED *trav = tcbufferseq_traversed_area(seq, false);
  /* The intersection is NULL both where the two do not meet and where it
   * raises an error, which the error number set since the reset tells apart */
  int last_errno = meos_errno_reset();
  GSERIALIZED *inter = geom_intersection2d_coll(trav, gs);
  pfree(trav);
  if (! inter && meos_errno())
    return NULL;
  meos_errno_restore(last_errno);
  /* If there is no intersection */
  Datum datum_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  if (! inter)
    return (Temporal *) tsequence_from_base_temp(datum_false, T_TBOOL, seq);
  /* Get the points composing the intersection */
  int npoints;
  GSERIALIZED **points = geo_pointarr(inter, &npoints);
  pfree(inter);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  SpanSet *ss = NULL;
  bool lower_inc = seq->period.lower_inc;
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    TimestampTz mint = DT_NOEND, maxt = DT_NOBEGIN;
    /* Loop for each point in the intersection */
    const Cbuffer *cb1_start = DatumGetCbufferP(tinstant_value_p(inst1));
    const Cbuffer *cb1_end   = DatumGetCbufferP(tinstant_value_p(inst2));
    for (int j = 0; j < npoints; j++)
    {
      Cbuffer *cb = cbuffer_make(points[j], 0.0);
      /* Check whether the segment endpoints already satisfy the condition,
       * on the exact sign #cbuffer_intersects reads, since a distance that
       * rounds to 0 does not say the discs meet */
      bool start_in = (cbuffer_intersects(cb1_start, cb) != 0);
      bool end_in   = (cbuffer_intersects(cb1_end,   cb) != 0);
      TimestampTz t1, t2;
      int found = tcbuffersegm_intersection_value(tinstant_value_p(inst1),
        tinstant_value_p(inst2), PointerGetDatum(cb), inst1->t, inst2->t,
        &t1, &t2);
      TimestampTz seg_t1 = DT_NOEND, seg_t2 = DT_NOBEGIN;
      if (found == 0)
      {
        /* No crossing root: wholly inside or wholly outside */
        if (start_in)
        {
          seg_t1 = inst1->t;
          seg_t2 = inst2->t;
        }
      }
      else if (found == 1)
      {
        /* One crossing: either entry or exit */
        if (start_in)
        {
          seg_t1 = inst1->t; /* start is inside → root is exit */
          seg_t2 = t1;
        }
        else
        {
          seg_t1 = t1;       /* start is outside → root is entry */
          seg_t2 = inst2->t;
        }
      }
      else /* found == 2 */
      {
        seg_t1 = t1;
        seg_t2 = t2;
      }
      /* Suppress: if end is outside and start is also outside but we set
       * seg_t2 = inst2->t above, verify the end condition */
      if (found == 1 && ! start_in && ! end_in)
        seg_t2 = t1; /* tangent touch: point span */
      if (seg_t1 != DT_NOEND && seg_t2 != DT_NOBEGIN)
      {
        if (timestamptz_cmp_internal(seg_t1, mint) < 0)
          mint = seg_t1;
        if (timestamptz_cmp_internal(seg_t2, maxt) > 0)
          maxt = seg_t2;
      }
      pfree(cb);
    }
    /* If intersection found */
    if (mint != DT_NOEND && maxt != DT_NOBEGIN)
    {
      bool lower_inc1 = (mint == inst1->t) ? lower_inc : true;
      bool upper_inc1 = (maxt == inst2->t) ? seq->period.upper_inc : true;
      Span *s = span_make(TimestampTzGetDatum(mint), TimestampTzGetDatum(maxt),
        lower_inc1, upper_inc1, T_TIMESTAMPTZ);
      if (! ss)
        /* Initialize the spanset for the first time */
        ss = span_to_spanset(s);
      else
      {
        /* Compute the union of the spanset and the newly found span bounds */
        SpanSet *ss1 = union_spanset_span(ss, s);
        pfree(ss);
        ss = ss1;
      }
      pfree(s);
    }
    inst1 = inst2;
  }
  pfree_array((void *) points, npoints);
  /* If there is no intersection */
  if (! ss)
    return NULL;
  Temporal *result = tbool_value_on_tstzspanset((const Temporal *) seq, ss,
    tinter);
  pfree(ss);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer sequence and a geometry intersect (dispatch function)
 * @param[in] seq Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
static Temporal *
tinterrel_tcbufferseq_geom(const TSequence *seq, const GSERIALIZED *gs,
  bool tinter)
{
  assert(seq); assert(gs); assert(! gserialized_is_empty(gs)); 
  assert(seq->temptype == T_TCBUFFER);

  /* Instantaneous sequence */
  if (seq->count == 1)
    return tinterrel_tcbufferinst_geom(TSEQUENCE_INST_N(seq, 0), gs, tinter);

  /* General case */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  if (interp == DISCRETE)
    return tinterrel_tcbufferseq_disc_geom(seq, gs, tinter);
  else if (interp == STEP)
    return tinterrel_tcbufferseq_step_geom(seq, gs, tinter);
  else /* interp == LINEAR */
    return tinterrel_tcbufferseq_linear_geom(seq, gs, tinter);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer sequence set and a geometry intersect (dispatch function)
 * @param[in] ss Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
static Temporal *
tinterrel_tcbufferseqset_geom(const TSequenceSet *ss, const GSERIALIZED *gs,
  bool tinter)
{
  assert(ss); assert(gs); assert(! gserialized_is_empty(gs)); 
  assert(ss->temptype == T_TCBUFFER);
  assert(MEOS_FLAGS_LINEAR_INTERP(ss->flags));

  /* Singleton sequence set */
  if (ss->count == 1)
    return tinterrel_tcbufferseq_geom(TSEQUENCESET_SEQ_N(ss, 0), gs, tinter);

  /* General case */
  Temporal **res_seq = palloc(sizeof(Temporal *) * ss->count);
  int count = 0;
  for (int i = 0; i < ss->count; i++)
  {
    Temporal *res = tinterrel_tcbufferseq_geom(TSEQUENCESET_SEQ_N(ss, i), gs,
      tinter);
    if (res)
      res_seq[count++] = res;
  }
  /* If there is no intersection */
  Datum datum_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  if (! count)
  {
    pfree(res_seq);
    return (Temporal *) tsequenceset_from_base_temp(datum_false, T_TBOOL, ss);
  }
  /* Compute the result */
  Temporal *result;
  if (count == 1)
  {
    result = res_seq[0];
    pfree(res_seq);
    return result;
  }
  result = temporal_merge_array(res_seq, count);
  pfree_array((void *) res_seq, count);
  return result;
}

/*****************************************************************************
 * Native temporal intersects/disjoint with a geometry
 *
 * These mirror the traversed-area functions above but discover the
 * intersecting sub-periods from the exact swept-capsule distance kernel
 * instead of intersecting the traversed area with the geometry
 * (#geom_intersection2d_coll). The boundary is
 * decomposed into straight and circular-arc edges, so they are used for curved
 * input (circular strings, compound curves, curve polygons, and the multi
 * types grouping them) as well; the traversed-area functions remain the
 * fallback for a geometry that has no edge decomposition, that is, a TIN or a
 * polyhedral surface.
 *****************************************************************************/

/**
 * @brief Native version of #tinterrel_tcbufferinst_geom
 */
static Temporal *
tinterrel_tcbufferinst_geo_native(const TInstant *inst, bool tinter,
  double dist, const void *ctx)
{
  bool within = tcbuffer_disc_within_ctx(
    DatumGetCbufferP(tinstant_value_p(inst)), dist, ctx);
  Datum d = (within == tinter) ? BoolGetDatum(true) : BoolGetDatum(false);
  return (Temporal *) tinstant_make(d, T_TBOOL, inst->t);
}

/**
 * @brief Native version of #tinterrel_tcbufferseq_disc_geom
 */
static Temporal *
tinterrel_tcbufferseq_disc_geo_native(const TSequence *seq, bool tinter,
  double dist, const void *ctx)
{
  Set *s = NULL;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (tcbuffer_disc_within_ctx(DatumGetCbufferP(tinstant_value_p(inst)),
          dist, ctx))
    {
      if (! s)
        s = value_set(TimestampTzGetDatum(inst->t), T_TIMESTAMPTZ);
      else
      {
        Set *s1 = union_set_value(s, TimestampTzGetDatum(inst->t));
        pfree(s);
        s = s1;
      }
    }
  }
  Datum bool_true = tinter ? BoolGetDatum(true) : BoolGetDatum(false);
  Datum bool_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  if (! s)
    return (Temporal *) tsequence_from_base_temp(bool_false, T_TBOOL, seq);
  TSequence *res_true = tsequence_from_base_tstzset(bool_true, T_TBOOL, s);
  int count;
  TimestampTz *times = tsequence_timestamps(seq, &count);
  Datum *datumarr = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; i++)
    datumarr[i] = TimestampTzGetDatum(times[i]);
  pfree(times);
  Set *s_time = set_make_free(datumarr, count, T_TIMESTAMPTZ, ORDER);
  Set *s_minus = minus_set_set(s_time, s);
  Temporal *result;
  if (s_minus)
  {
    TSequence *res_false = tsequence_from_base_tstzset(bool_false, T_TBOOL,
      s_minus);
    result = tsequence_merge(res_true, res_false);
    pfree(res_true); pfree(s_minus); pfree(res_false);
  }
  else
    result = (Temporal *) res_true;
  pfree(s); pfree(s_time);
  return result;
}

/**
 * @brief Build the intersects/disjoint temporal Boolean of a sequence from the
 * spanset @p ss of intersecting sub-periods
 * @details The function is shared by the step and linear native paths.
 */
static Temporal *
tinterrel_tcbufferseq_from_spanset(const TSequence *seq, const SpanSet *ss,
  bool tinter)
{
  /* No intersecting sub-period: the relationship is false over the whole
   * sequence (resp. true for disjoint), matching the traversed-area path */
  if (! ss)
    return (Temporal *) tsequence_from_base_temp(BoolGetDatum(! tinter),
      T_TBOOL, seq);
  return tbool_value_on_tstzspanset((const Temporal *) seq, ss, tinter);
}

/**
 * @brief Return the spanset of sub-periods during which a step-interpolated
 * temporal circular buffer sequence intersects the geometry
 * @details The sub-periods are those during which the sequence is within
 * @p dist of the geometry, which for a distance of 0 means that they
 * intersect. The function returns NULL if the sequence never intersects the
 * geometry.
 * @note Shared by the temporal-relationship tbool builder and the ever/always
 * coverage projection
 */
static SpanSet *
tcbufferseq_step_within_spanset(const TSequence *seq, double dist,
  const void *ctx)
{
  SpanSet *ss = NULL;
  bool lower_inc = seq->period.lower_inc;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    const TInstant *next = (i < seq->count - 1) ?
      TSEQUENCE_INST_N(seq, i + 1) : inst;
    bool upper_inc = (i == seq->count - 1) ? false : seq->period.upper_inc;
    if (! tcbuffer_disc_within_ctx(DatumGetCbufferP(tinstant_value_p(inst)),
        dist, ctx))
      continue;
    /* The step value is constant over [inst, next), so the span is exactly
     * [inst->t, next->t); mint/maxt equal the segment endpoints, hence the
     * endpoint inclusivity is the sequence's own lower_inc/upper_inc. For the
     * last instant (next == inst) the span degenerates to a point. */
    TimestampTz mint = inst->t, maxt = next->t;
    if (mint == maxt && (! lower_inc || ! upper_inc))
      continue;
    bool lower_inc1, upper_inc1;
    if (mint == maxt)
      lower_inc1 = upper_inc1 = true;
    else
    {
      lower_inc1 = lower_inc;
      upper_inc1 = upper_inc;
    }
    Span *sp = span_make(TimestampTzGetDatum(mint), TimestampTzGetDatum(maxt),
      lower_inc1, upper_inc1, T_TIMESTAMPTZ);
    if (! ss)
      ss = span_to_spanset(sp);
    else
    {
      SpanSet *ss1 = union_spanset_span(ss, sp);
      pfree(ss);
      ss = ss1;
    }
    pfree(sp);
  }
  return ss;
}

/**
 * @brief Native version of #tinterrel_tcbufferseq_step_geom
 */
static Temporal *
tinterrel_tcbufferseq_step_geo_native(const TSequence *seq, bool tinter,
  double dist, const void *ctx)
{
  SpanSet *ss = tcbufferseq_step_within_spanset(seq, dist, ctx);
  Temporal *result = tinterrel_tcbufferseq_from_spanset(seq, ss, tinter);
  if (ss)
    pfree(ss);
  return result;
}

/**
 * @brief Return the spanset of sub-periods during which a linear temporal
 * circular buffer sequence intersects the geometry
 * @details Intersecting means being within distance 0 of the geometry. The
 * spanset is computed from the exact swept-capsule kernel; the result is NULL
 * if the sequence never intersects the geometry.
 * @note Shared by the temporal-relationship tbool builder and the
 * ever/always coverage projection, so both use the identical crossing kernel
 */
static SpanSet *
tcbufferseq_linear_within_spanset(const TSequence *seq, double dist,
  const void *ctx)
{
  int maxo = tcbufferseg_roots_max(ctx);
  double *rlo = palloc(sizeof(double) * maxo);
  double *rhi = palloc(sizeof(double) * maxo);
  int64 *nlo = palloc(sizeof(int64) * MOTION_EDGE_PERIODS * maxo);
  int64 *nhi = palloc(sizeof(int64) * MOTION_EDGE_PERIODS * maxo);
  SpanSet *ss = NULL;
  bool lower_inc = seq->period.lower_inc;
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    bool upper_inc = seq->period.upper_inc;
    const Cbuffer *cb1 = DatumGetCbufferP(tinstant_value_p(inst1));
    const Cbuffer *cb2 = DatumGetCbufferP(tinstant_value_p(inst2));
    /* The exact engine dates the periods in whole microseconds; a geometry
     * it does not answer, faces that overlap, takes the roots */
    int64 D = inst2->t - inst1->t;
    int nr = tcbufferseg_within_exact_ctx(cb1, cb2, dist, ctx, D, nlo, nhi);
    if (nr < 0)
    {
      double dur = (double) D;
      nr = tcbufferseg_within_ctx(cb1, cb2, dist, ctx, rlo, rhi, maxo);
      for (int j = 0; j < nr; j++)
      {
        nlo[j] = llround(rlo[j] * dur);
        nhi[j] = llround(rhi[j] * dur);
      }
    }
    for (int j = 0; j < nr; j++)
    {
      TimestampTz mint = inst1->t + (TimestampTz) nlo[j];
      TimestampTz maxt = inst1->t + (TimestampTz) nhi[j];
      if (mint < inst1->t) mint = inst1->t;
      if (maxt > inst2->t) maxt = inst2->t;
      bool lower_inc1 = (mint == inst1->t) ? lower_inc : true;
      bool upper_inc1 = (maxt == inst2->t) ? upper_inc : true;
      if (mint == maxt && ! (lower_inc1 && upper_inc1))
        continue;
      Span *sp = span_make(TimestampTzGetDatum(mint),
        TimestampTzGetDatum(maxt), lower_inc1, upper_inc1, T_TIMESTAMPTZ);
      if (! ss)
        ss = span_to_spanset(sp);
      else
      {
        SpanSet *ss1 = union_spanset_span(ss, sp);
        pfree(ss);
        ss = ss1;
      }
      pfree(sp);
    }
    inst1 = inst2;
  }
  pfree(rlo); pfree(rhi); pfree(nlo); pfree(nhi);
  return ss;
}

/**
 * @brief Native version of #tinterrel_tcbufferseq_linear_geom
 */
static Temporal *
tinterrel_tcbufferseq_linear_geo_native(const TSequence *seq, bool tinter,
  double dist, const void *ctx)
{
  SpanSet *ss = tcbufferseq_linear_within_spanset(seq, dist, ctx);
  Temporal *result = tinterrel_tcbufferseq_from_spanset(seq, ss, tinter);
  if (ss)
    pfree(ss);
  return result;
}

/**
 * @brief Native dispatch over a temporal circular buffer sequence
 */
static Temporal *
tinterrel_tcbufferseq_geo_native(const TSequence *seq, bool tinter,
  double dist, const void *ctx)
{
  if (seq->count == 1)
    return tinterrel_tcbufferinst_geo_native(TSEQUENCE_INST_N(seq, 0), tinter,
      dist, ctx);
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
    return tinterrel_tcbufferseq_disc_geo_native(seq, tinter, dist, ctx);
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == STEP)
    return tinterrel_tcbufferseq_step_geo_native(seq, tinter, dist, ctx);
  return tinterrel_tcbufferseq_linear_geo_native(seq, tinter, dist, ctx);
}

/**
 * @brief Native dispatch over a temporal circular buffer sequence set
 */
static Temporal *
tinterrel_tcbufferseqset_geo_native(const TSequenceSet *ss, bool tinter,
  double dist, const void *ctx)
{
  if (ss->count == 1)
    return tinterrel_tcbufferseq_geo_native(TSEQUENCESET_SEQ_N(ss, 0), tinter,
      dist, ctx);
  Temporal **res_seq = palloc(sizeof(Temporal *) * ss->count);
  int count = 0;
  for (int i = 0; i < ss->count; i++)
  {
    Temporal *res = tinterrel_tcbufferseq_geo_native(TSEQUENCESET_SEQ_N(ss, i),
      tinter, dist, ctx);
    if (res)
      res_seq[count++] = res;
  }
  Datum datum_false = tinter ? BoolGetDatum(false) : BoolGetDatum(true);
  if (! count)
  {
    pfree(res_seq);
    return (Temporal *) tsequenceset_from_base_temp(datum_false, T_TBOOL, ss);
  }
  Temporal *result;
  if (count == 1)
  {
    result = res_seq[0];
    pfree(res_seq);
    return result;
  }
  result = temporal_merge_array(res_seq, count);
  pfree_array((void *) res_seq, count);
  return result;
}

/*****************************************************************************
 * Ever/always intersects and disjoint
 *
 * aIntersects and eDisjoint are the two ever/always intersection predicates
 * that do NOT reduce to the nearest-approach running minimum used by
 * eIntersects/aDisjoint. Instead of materializing the temporal intersects
 * Boolean and projecting it, they scan the same exact within-distance-0
 * sub-period set as the temporal relationship and test whether it COVERS the
 * whole definition time, with early exit on the first uncovered (disjoint)
 * instant or sequence:
 *   eDisjoint(temp, gs) ⟺ ∃t disk(t) ∩ gs = ∅ ⟺ the intersecting 
 *     sub-periods do not cover the definition time;
 *   aIntersects(temp, gs) ⟺ ¬eDisjoint(temp, gs).
 * A geometry that has no edge decomposition (no context) returns -1 so the
 * caller keeps the exact traversed-area path.
 *****************************************************************************/

/**
 * @brief Return true if a temporal circular buffer sequence is ever disjoint
 * from the geometry
 * @details This is the case when the intersecting sub-periods do not cover
 * the whole sequence period.
 */
static bool
tcbufferseq_ever_disjoint_native(const TSequence *seq, const void *ctx)
{
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  /* Discrete and single-instant sequences are defined only at their instants;
   * an instant is disjoint when its disc is not within the geometry. */
  if (seq->count == 1 || interp == DISCRETE)
  {
    for (int i = 0; i < seq->count; i++)
      if (! tcbuffer_disc_within_ctx(
          DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i))), 0.0,
          ctx))
        return true;
    return false;
  }
  /* Step and linear: a vertex whose disc is already disjoint decides the
   * ever-disjoint result immediately, without building the intersecting
   * sub-periods. This is the common case for a buffer that spends most of its
   * life away from the geometry, and reuses the same instant test as the
   * discrete branch. */
  for (int i = 0; i < seq->count; i++)
    if (! tcbuffer_disc_within_ctx(
        DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i))), 0.0,
        ctx))
      return true;
  /* Every vertex intersects; a disjoint gap can still open inside a segment for
   * a non-convex geometry, so build the exact intersecting sub-periods (the same
   * set the temporal relationship uses) and test full coverage of the period. */
  SpanSet *ss = (interp == STEP) ?
    tcbufferseq_step_within_spanset(seq, 0.0, ctx) :
    tcbufferseq_linear_within_spanset(seq, 0.0, ctx);
  bool covered = (ss != NULL) && contains_spanset_span(ss, &seq->period);
  if (ss)
    pfree(ss);
  return ! covered;
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return whether a temporal circular buffer is ever disjoint from a
 * geometry
 * @details The result is 1 if it is ever disjoint, 0 if it always intersects,
 * and -1 for a geometry that has no edge decomposition (the caller then uses
 * the traversed-area path).
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 */
int
edisjoint_tcbuffer_geo_native(const Temporal *temp, const GSERIALIZED *gs)
{
  void *ctx = tcbuffer_geo_ctx_make(gs, false);
  if (! ctx)
    return -1;
  int result = 0;
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
    result = tcbuffer_disc_within_ctx(
      DatumGetCbufferP(tinstant_value_p((TInstant *) temp)), 0.0, ctx) ? 0 : 1;
  else if (temp->subtype == TSEQUENCE)
    result = tcbufferseq_ever_disjoint_native((TSequence *) temp, ctx) ? 1 : 0;
  else /* TSEQUENCESET */
  {
    const TSequenceSet *ss = (TSequenceSet *) temp;
    for (int i = 0; i < ss->count; i++)
      if (tcbufferseq_ever_disjoint_native(TSEQUENCESET_SEQ_N(ss, i), ctx))
      {
        result = 1;
        break;
      }
  }
  tcbuffer_geo_ctx_free(ctx);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer expanded by a distance and a geometry intersect or are disjoint
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 * @param[in] dist Distance by which the circular buffer is expanded, used to
 * back `tdwithin`; zero for `tintersects` and `tdisjoint`
 * @details The distance is threaded to the native within kernels, which fold
 * it into the disc radius, avoiding a separate radius-expansion pass. For a
 * geometry that has no native kernel, the radius is expanded and the
 * traversed-area path is used
 */
static Temporal *
tinterrel_tcbuffer_geo_dist(const Temporal *temp, const GSERIALIZED *gs,
  bool tinter, double dist)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(! tinter), T_TBOOL, temp);

  /* A value composed of discs of a zero radius is a temporal point, whose
   * conversion is exact, and the temporal point relationships of the geo
   * family resolve the contact at a zero clearance that the disc kernels below
   * read from a disc boundary. A strictly positive distance reaches here only
   * from `tdwithin`, which computes the intersection semantics */
  if (tcbuffer_is_tpoint(temp))
  {
    Temporal *tpoint = tcbuffer_to_tgeompoint(temp);
    Temporal *result = (dist > 0.0) ?
      tdwithin_tgeo_geo(tpoint, gs, dist, true) :
      tinterrel_tgeo_geo(tpoint, gs, tinter);
    pfree(tpoint);
    return result;
  }

  /* Bounding box test, expanding the temporal box by the distance */
  STBox box1, box1_exp, box2;
  tspatial_set_stbox(temp, &box1);
  if (dist > 0.0)
  {
    stbox_expand_space_set(&box1, dist, &box1_exp);
    box1 = box1_exp;
  }
  /* Non-empty geometries have a bounding box */
  if (! geo_set_stbox(gs, &box2))
    return NULL;
  if (! overlaps_stbox_stbox(&box1, &box2))
    return tinter ?
      /* Computing intersection */
      temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp) :
      /* Computing disjoint */
      temporal_from_base_temp(BoolGetDatum(true), T_TBOOL, temp);

  /* Native path, straight and circular-arc edges alike; the traversed-area
   * path remains the fallback for a geometry that has no edge decomposition */
  void *ctx = tcbuffer_geo_ctx_make(gs, false);
  Temporal *result = NULL;
  assert(temptype_subtype(temp->subtype));
  if (ctx)
  {
    switch (temp->subtype)
    {
      case TINSTANT:
        result = tinterrel_tcbufferinst_geo_native((TInstant *) temp, tinter,
          dist, ctx);
        break;
      case TSEQUENCE:
        result = tinterrel_tcbufferseq_geo_native((TSequence *) temp, tinter,
          dist, ctx);
        break;
      default: /* TSEQUENCESET */
        result = tinterrel_tcbufferseqset_geo_native((TSequenceSet *) temp,
          tinter, dist, ctx);
    }
    tcbuffer_geo_ctx_free(ctx);
    return result;
  }
  /* A geometry that has no edge decomposition: expand the radius by the
   * distance (a no-op for a zero distance) and fall back to the traversed-area
   * path */
  const Temporal *tw = (dist > 0.0) ? tcbuffer_expand(temp, dist) : temp;
  switch (temp->subtype)
  {
    case TINSTANT:
      result = tinterrel_tcbufferinst_geom((TInstant *) tw, gs, tinter);
      break;
    case TSEQUENCE:
      result = tinterrel_tcbufferseq_geom((TSequence *) tw, gs, tinter);
      break;
    default: /* TSEQUENCESET */
      result = tinterrel_tcbufferseqset_geom((TSequenceSet *) tw, gs,
        tinter);
  }
  if (tw != temp)
    pfree((Temporal *) tw);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a geometry intersect or are disjoint
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
Temporal *
tinterrel_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs,
  bool tinter)
{
  return tinterrel_tcbuffer_geo_dist(temp, gs, tinter, 0.0);
}

/*****************************************************************************/

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a geometry intersect or are disjoint
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] tinter True when computing `tintersects`, false for `tdisjoint`
 */
Temporal *
tinterrel_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  bool tinter)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return NULL;

  GSERIALIZED *geo = cbuffer_to_geom(cb);
  Temporal *result = tinterrel_tcbuffer_geo(temp, geo, tinter);
  pfree(geo);
  return result;
}

/*****************************************************************************
 * Generic ever/always spatiotemporal relationship functions
 *****************************************************************************/

/**
 * @brief Generic spatiotemporal relationship for a temporal circular buffer
 * and a circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] param Parameter
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] invert True if the arguments should be inverted
 * @errval NULL
 */
static Temporal *
tspatialrel_tcbuffer_cbuffer_intl(const Temporal *temp, const Cbuffer *cb,
  Datum param, varfunc func, int numparam, bool invert)
{
  assert(temp); assert(cb); assert(temp->temptype == T_TCBUFFER);
  /* Fill the lifted structure */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = func;
  lfinfo.numparam = numparam;
  lfinfo.param[0] = param;
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.argtype[1] = temptype_basetype(temp->temptype);
  lfinfo.restype = T_TBOOL;
  lfinfo.invert = invert;
  lfinfo.discont = false;
  return tfunc_temporal_base(temp, PointerGetDatum(cb), &lfinfo);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a geometry satisfy a spatial relationship
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] invert True if the arguments should be inverted
 * @param[in] func Spatial relationship function to be applied
 */
Temporal *
tspatialrel_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb,
  bool invert, datum_func2 func)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return NULL;
  return tspatialrel_tcbuffer_cbuffer_intl(temp, cb, (Datum) NULL,
    (varfunc) func, 0, invert);
}

/*****************************************************************************
 * Temporal contains
 *****************************************************************************/

/* Native temporal contains (@p strict true) / covers (@p strict false) of a
 * moving disk by a geometry, defined with the touch machinery below; returns
 * NULL for a geometry that has no edge decomposition so the caller keeps the
 * per-instant lifting path */
static Temporal *tcontains_geo_tcbuffer_native(const Temporal *temp,
  const GSERIALIZED *gs, bool strict);
extern Temporal *tcontains_disc_tcbuffer_native(const Temporal *temp,
  const Cbuffer *cb, bool container_is_temporal, bool strict);

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry contains a
 * temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Tcontains_geo_tcbuffer()
 */
Temporal *
tcontains_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return NULL;

  /* A value composed of discs of a zero radius is a temporal point, whose
   * conversion is exact. A geometry contains a moving point where the point
   * lies in its open interior, which the paths below read from the clearance
   * of a disc that has none */
  if (tcbuffer_is_tpoint(temp))
  {
    Temporal *tpoint = tcbuffer_to_tgeompoint(temp);
    Temporal *result = tcontains_geo_tgeo(gs, tpoint);
    pfree(tpoint);
    return result;
  }

  Temporal *res = tcontains_geo_tcbuffer_native(temp, gs, true);
  if (res)
    return res;
  return tspatialrel_tcbuffer_geo(temp, gs, INVERT, &datum_geom_contains);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer contains a geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Tcontains_tcbuffer_geo()
 */
Temporal *
tcontains_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tspatialrel_tcbuffer_geo(temp, gs, INVERT_NO,
    &datum_geom_contains);
}

/*****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a circular buffer
 * contains a temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Tcontains_cbuffer_tcbuffer()
 */
Temporal *
tcontains_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return NULL;
  return tcontains_disc_tcbuffer_native(temp, cb, false, true);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer contains a circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Tcontains_tcbuffer_cbuffer()
 */
Temporal *
tcontains_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return NULL;
  return tcontains_disc_tcbuffer_native(temp, cb, true, true);
}

/**
 * @brief Return true if a sequence takes the value of an instant in its period
 * @details The instant is the one at @p i. A linear or step sequence takes
 * the value of its last instant only where the period includes it. A linear
 * sequence takes that of its first instant only where the period includes it,
 * and a step sequence over the stretch up to the next instant, whichever bound
 * the period has, as #tcbufferseq_contains_spanset states its periods. The
 * instants of a single instant and of a discrete sequence are all read
 */
static inline bool
tcbufferseq_inst_held(const TSequence *seq, int i)
{
  if (seq->count == 1 || MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
    return true;
  return (i > 0 || ! MEOS_FLAGS_LINEAR_INTERP(seq->flags) ||
      seq->period.lower_inc) &&
    (i < seq->count - 1 || seq->period.upper_inc);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer contains or covers another one
 * @details The relation is contains when @p strict is true and covers
 * otherwise. Each synchronized segment is split at the clearance crossings so
 * that the result holds on a continuous interval rather than only at the
 * clearance minimum.
 */
static Temporal *
tcontains_covers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  bool strict)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2))
    return NULL;

  /* Two values composed of discs of a zero radius are temporal points, whose
   * conversion is exact. The disc kernel below reads the containment from the
   * clearance of the two disc boundaries, which a disc of a zero radius does
   * not carry: a point contains and covers the point it coincides with */
  if (tcbuffer_is_tpoint(temp1) && tcbuffer_is_tpoint(temp2))
  {
    Temporal *tpoint1 = tcbuffer_to_tgeompoint(temp1);
    Temporal *tpoint2 = tcbuffer_to_tgeompoint(temp2);
    Temporal *result = strict ?
      tcontains_tgeo_tgeo(tpoint1, tpoint2) :
      tcovers_tgeo_tgeo(tpoint1, tpoint2);
    pfree(tpoint1); pfree(tpoint2);
    return result;
  }

  Temporal *sync1, *sync2;
  /* Synchronization without adding crossings; NULL when they share no time */
  if (! intersection_temporal_temporal(temp1, temp2, SYNCHRONIZE_NOCROSS,
      &sync1, &sync2))
    return NULL;

  /* The engine of the temporal dwithin answers the containment, the
   * strictness standing in its parameter where the distance stands */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_cbuffer_contains3;
  lfinfo.numparam = 1;
  lfinfo.param[0] = Float8GetDatum(strict ? 1.0 : 0.0);
  Temporal *result = tdwithin_tspatial_tspatial(sync1, sync2, &lfinfo,
    &tcbuffersegm_contains_turnpt);
  pfree(sync1); pfree(sync2);
  return result;
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer contains another one
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Tcontains_tcbuffer_tcbuffer()
 */
Temporal *
tcontains_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return tcontains_covers_tcbuffer_tcbuffer(temp1, temp2, true);
}

/*****************************************************************************
 * Temporal covers
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry covers a
 * temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Tcovers_geo_tcbuffer()
 */
Temporal *
tcovers_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return NULL;

  /* A value composed of discs of a zero radius is a temporal point, whose
   * conversion is exact. A geometry covers a moving point where the point lies
   * in the closed geometry, which the paths below read from the clearance of a
   * disc that has none */
  if (tcbuffer_is_tpoint(temp))
  {
    Temporal *tpoint = tcbuffer_to_tgeompoint(temp);
    Temporal *result = tcovers_geo_tgeo(gs, tpoint);
    pfree(tpoint);
    return result;
  }

  Temporal *res = tcontains_geo_tcbuffer_native(temp, gs, false);
  if (res)
    return res;
  return tspatialrel_tcbuffer_geo(temp, gs, INVERT, &datum_geom_covers);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer covers a geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Tcovers_tcbuffer_geo()
 */
Temporal *
tcovers_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tspatialrel_tcbuffer_geo(temp, gs, INVERT_NO,
    &datum_geom_covers);
}

/*****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a circular buffer
 * covers a temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Tcovers_cbuffer_tcbuffer()
 */
Temporal *
tcovers_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return NULL;
  return tcontains_disc_tcbuffer_native(temp, cb, false, false);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer covers a circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Tcovers_tcbuffer_cbuffer()
 */
Temporal *
tcovers_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb))
    return NULL;
  return tcontains_disc_tcbuffer_native(temp, cb, true, false);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer covers another one
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Tcovers_tcbuffer_tcbuffer()
 */
Temporal *
tcovers_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  return tcontains_covers_tcbuffer_tcbuffer(temp1, temp2, false);
}

/*****************************************************************************
 * Temporal disjoint
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry and a
 * temporal circular buffer are disjoint
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Tdisjoint_geo_tcbuffer()
 */
Temporal *
tdisjoint_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return tinterrel_tcbuffer_geo(temp, gs, TDISJOINT);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a geometry are disjoint
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Tdisjoint_tcbuffer_geo()
 */
Temporal *
tdisjoint_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tinterrel_tcbuffer_geo(temp, gs, TDISJOINT);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a circular buffer are disjoint
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Tdisjoint_cbuffer_tcbuffer()
 */
Temporal *
tdisjoint_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return tinterrel_tcbuffer_cbuffer(temp, cb, TDISJOINT);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a circular buffer are disjoint
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Tdisjoint_tcbuffer_cbuffer()
 */
Temporal *
tdisjoint_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return tinterrel_tcbuffer_cbuffer(temp, cb, TDISJOINT);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether two temporal circular
 * buffers are disjoint
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Tdisjoint_tcbuffer_tcbuffer()
 */
Temporal *
tdisjoint_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  /* Disjoint is the negation of intersects, as #tinterrel_tgeo_geo reads it */
  Temporal *inter = tintersects_tcbuffer_tcbuffer(temp1, temp2);
  if (! inter)
    return NULL;
  Temporal *result = tnot_tbool(inter);
  pfree(inter);
  return result;
}

/*****************************************************************************
 * Temporal intersects
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a geometry intersect
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Tintersects_tcbuffer_geo()
 */
Temporal *
tintersects_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tinterrel_tcbuffer_geo(temp, gs, TINTERSECTS);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry and a
 * temporal circular buffer intersect
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Tintersects_geo_tcbuffer()
 */
Temporal *
tintersects_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return tinterrel_tcbuffer_geo(temp, gs, TINTERSECTS);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a circular buffer intersect
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Tintersects_cbuffer_tcbuffer()
 */
Temporal *
tintersects_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return tinterrel_tcbuffer_cbuffer(temp, cb, TINTERSECTS);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a circular buffer intersect
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Tintersects_tcbuffer_cbuffer()
 */
Temporal *
tintersects_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return tinterrel_tcbuffer_cbuffer(temp, cb, TINTERSECTS);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether two temporal circular
 * buffers intersect
 * @param[in] temp1,temp2 Temporal circular buffers
 * @csqlfn #Tintersects_tcbuffer_tcbuffer()
 */
Temporal *
tintersects_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  /* Two disks intersect when the distance between them is zero, as
   * #cbuffer_intersects states it, so the temporal intersects is the temporal
   * within distance zero, whose segment function finds where they meet
   * inside a segment, as #tinterrel_tgeo_geo reads it */
  return tdwithin_tcbuffer_tcbuffer(temp1, temp2, 0.0);
}

/*****************************************************************************
 * Temporal touches
 *
 * A moving disk touches a geometry at the INSTANTS where its boundary meets the
 * geometry boundary with disjoint interiors (#tcbuffer_disc_touch_ctx /
 * #tcbufferseg_touch_roots). For linear interpolation these are isolated contact
 * instants; for step interpolation the constant disk touches over a whole
 * sub-period. The temporal touches Boolean is thus true exactly on the contact
 * set and false elsewhere, the moving-disk analogue of the temporal-point
 * boundary approach ttouches(tpoint, geo) = tintersects(tpoint, boundary(geo)).
 * A geometry that has no edge decomposition (no context) keeps the
 * traversed-area path.
 *****************************************************************************/

/**
 * @brief Union into a spanset a span of timestamps
 */
static SpanSet *
tcbuffer_union_span(SpanSet *ss, TimestampTz lower, TimestampTz upper,
  bool lower_inc, bool upper_inc)
{
  Span sp;
  span_set(TimestampTzGetDatum(lower), TimestampTzGetDatum(upper), lower_inc,
    upper_inc, T_TIMESTAMPTZ, T_TSTZSPAN, &sp);
  if (! ss)
    return span_to_spanset(&sp);
  SpanSet *res = union_spanset_span(ss, &sp);
  pfree(ss);
  return res;
}

/**
 * @brief Union into a spanset a span of timestamps holding a whole microsecond
 * @details Bounds holding none (#tstz_bounds_whole_us) leave the spanset as it
 * is
 */
static SpanSet *
tcbuffer_union_span_us(SpanSet *ss, TimestampTz lower, TimestampTz upper,
  bool lower_inc, bool upper_inc)
{
  if (! tstz_bounds_whole_us(lower, upper, lower_inc, upper_inc, NULL, NULL))
    return ss;
  return tcbuffer_union_span(ss, lower, upper, lower_inc, upper_inc);
}

/**
 * @brief Union the degenerate span [t, t] of a contact instant into a spanset
 */
static SpanSet *
tcbuffer_touch_union_instant(SpanSet *ss, TimestampTz t)
{
  return tcbuffer_union_span(ss, t, t, true, true);
}

/**
 * @brief Return true if a relationship with the geometry of a context holds
 * for the disc of a segment of a linear temporal circular buffer at a
 * normalized time (#cbuffersegm_interpolate)
 * @param[in] cb1,cb2 Discs at the start and at the end of the segment
 * @param[in] f Normalized time in [0, 1]
 * @param[in] held Relationship of a disc and the geometry of a context
 * @param[in] ctx Geometry context (#tcbuffer_geo_ctx_make)
 * @param[in] strict Argument of @p held
 */
static bool
tcbufferseg_held_at(const Cbuffer *cb1, const Cbuffer *cb2, double f,
  bool (*held)(const Cbuffer *, const void *, bool), const void *ctx,
  bool strict)
{
  Cbuffer *cb = cbuffersegm_interpolate(cb1, cb2, (long double) f);
  bool result = held(cb, ctx, strict);
  pfree(cb);
  return result;
}

/**
 * @brief Union into a spanset the parts of a segment of a linear temporal
 * circular buffer at which a relationship with the geometry of a context holds
 * @details The relationship is constant strictly between two consecutive of
 * the roots @p rt, normalized times in [0, 1] in ascending order, so
 * each open sub-interval is read at its midpoint (#cbuffersegm_interpolate)
 * and unioned where the disc there satisfies @p held. A relationship that is
 * @p closed, as touches is, holds at the limit of the discs that satisfy it,
 * so a sub-interval where it holds is unioned with its bounds strictly inside
 * the segment, which joins two such sub-intervals across a root; otherwise
 * each root strictly inside the segment is read and unioned where it holds,
 * as contains is, which a disc of radius zero satisfies only inside a polygon.
 * The ends of the segment are left to the caller
 * @param[in] ss Spanset, NULL for an empty one
 * @param[in] cb1,cb2 Discs at the start and at the end of the segment
 * @param[in] t1,t2 Timestamps of the start and of the end of the segment
 * @param[in] rt Roots in ascending order (#tcbufferseg_boundary_roots)
 * @param[in] nr Number of roots
 * @param[in] held Relationship of a disc and the geometry of a context
 * @param[in] ctx Geometry context (#tcbuffer_geo_ctx_make)
 * @param[in] strict Argument of @p held
 * @param[in] closed True when the relationship holds at the limit of the
 * discs that satisfy it
 */
static SpanSet *
tcbufferseg_union_held(SpanSet *ss, const Cbuffer *cb1, const Cbuffer *cb2,
  TimestampTz t1, TimestampTz t2, const double *rt, int nr,
  bool (*held)(const Cbuffer *, const void *, bool), const void *ctx,
  bool strict, bool closed)
{
  double dur = (double) (t2 - t1);
  double prev = 0.0;
  for (int j = 0; j <= nr; j++)
  {
    double hi = (j < nr) ? rt[j] : 1.0;
    if (hi < prev)
      hi = prev;
    if (hi > prev)
    {
      if (tcbufferseg_held_at(cb1, cb2, 0.5 * (prev + hi), held, ctx, strict))
      {
        TimestampTz mint = t1 + (TimestampTz) llround(prev * dur);
        TimestampTz maxt = t1 + (TimestampTz) llround(hi * dur);
        if (mint < t1) mint = t1;
        if (maxt > t2) maxt = t2;
        if (maxt > mint)
          ss = tcbuffer_union_span(ss, mint, maxt, closed && mint > t1,
            closed && maxt < t2);
      }
    }
    if (! closed && j < nr && rt[j] > 0.0 && rt[j] < 1.0)
    {
      TimestampTz t = t1 + (TimestampTz) llround(rt[j] * dur);
      if (t > t1 && t < t2 &&
          tcbufferseg_held_at(cb1, cb2, rt[j], held, ctx, strict))
        ss = tcbuffer_touch_union_instant(ss, t);
    }
    prev = hi;
  }
  return ss;
}

/**
 * @brief Return true if a disc touches the geometry of a context, in the form
 * of #tcbufferseg_union_held
 */
static bool
tcbuffer_disc_touch_held(const Cbuffer *cb, const void *ctx,
  bool strict UNUSED)
{
  return tcbuffer_disc_touch_ctx(cb, ctx);
}

/**
 * @brief Native temporal touches Boolean for a temporal circular buffer instant
 */
static Temporal *
ttouches_tcbufferinst_geo_native(const TInstant *inst, const void *ctx)
{
  bool touch = tcbuffer_disc_touch_ctx(DatumGetCbufferP(tinstant_value_p(inst)),
    ctx);
  return (Temporal *) tinstant_make(BoolGetDatum(touch), T_TBOOL, inst->t);
}

/**
 * @brief Native temporal touches Boolean for a discrete temporal circular
 * buffer sequence (true at the touching instants, false at the others)
 */
static Temporal *
ttouches_tcbufferseq_disc_geo_native(const TSequence *seq, const void *ctx)
{
  Set *s = NULL;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (tcbuffer_disc_touch_ctx(DatumGetCbufferP(tinstant_value_p(inst)), ctx))
    {
      if (! s)
        s = value_set(TimestampTzGetDatum(inst->t), T_TIMESTAMPTZ);
      else
      {
        Set *s1 = union_set_value(s, TimestampTzGetDatum(inst->t));
        pfree(s);
        s = s1;
      }
    }
  }
  if (! s)
    return (Temporal *) tsequence_from_base_temp(BoolGetDatum(false), T_TBOOL,
      seq);
  TSequence *res_true = tsequence_from_base_tstzset(BoolGetDatum(true), T_TBOOL,
    s);
  int count;
  TimestampTz *times = tsequence_timestamps(seq, &count);
  Datum *datumarr = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; i++)
    datumarr[i] = TimestampTzGetDatum(times[i]);
  pfree(times);
  Set *s_time = set_make_free(datumarr, count, T_TIMESTAMPTZ, ORDER);
  Set *s_minus = minus_set_set(s_time, s);
  Temporal *result;
  if (s_minus)
  {
    TSequence *res_false = tsequence_from_base_tstzset(BoolGetDatum(false),
      T_TBOOL, s_minus);
    result = tsequence_merge(res_true, res_false);
    pfree(res_true); pfree(s_minus); pfree(res_false);
  }
  else
    result = (Temporal *) res_true;
  pfree(s); pfree(s_time);
  return result;
}

/**
 * @brief Return the spanset of sub-periods during which a temporal circular
 * buffer sequence touches the geometry
 * @details The sequence has step or linear interpolation. The result is NULL
 * if the sequence never touches the geometry. It holds the touching
 * sub-periods for step interpolation; for linear, the contact instants and
 * the stretches over which the disc slides tangent to the boundary.
 */
static SpanSet *
tcbufferseq_touch_spanset(const TSequence *seq, const void *ctx)
{
  SpanSet *ss = NULL;
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == STEP)
  {
    bool lower_inc = seq->period.lower_inc;
    for (int i = 0; i < seq->count; i++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, i);
      if (! tcbuffer_disc_touch_ctx(DatumGetCbufferP(tinstant_value_p(inst)),
          ctx))
        continue;
      const TInstant *next = (i < seq->count - 1) ?
        TSEQUENCE_INST_N(seq, i + 1) : inst;
      bool upper_inc = (i == seq->count - 1) ? false : seq->period.upper_inc;
      TimestampTz mint = inst->t, maxt = next->t;
      /* The last instant (next == inst) degenerates to a point */
      if (mint == maxt)
      {
        if (i == 0 ? lower_inc : true)
          ss = tcbuffer_touch_union_instant(ss, mint);
        continue;
      }
      bool lower_inc1 = (i == 0) ? lower_inc : true;
      Span *sp = span_make(TimestampTzGetDatum(mint), TimestampTzGetDatum(maxt),
        lower_inc1, upper_inc, T_TIMESTAMPTZ);
      if (! ss)
        ss = span_to_spanset(sp);
      else
      {
        SpanSet *s1 = union_spanset_span(ss, sp);
        pfree(ss);
        ss = s1;
      }
      pfree(sp);
    }
    return ss;
  }
  /* Linear: contact instants at the sequence instants and at each segment's
   * interior touch roots */
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (tcbuffer_disc_touch_ctx(DatumGetCbufferP(tinstant_value_p(inst)), ctx))
      ss = tcbuffer_touch_union_instant(ss, inst->t);
  }
  int maxo = tcbufferseg_roots_max(ctx);
  double *rt = palloc(sizeof(double) * maxo);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    const Cbuffer *cb1 = DatumGetCbufferP(tinstant_value_p(inst1));
    const Cbuffer *cb2 = DatumGetCbufferP(tinstant_value_p(inst2));
    double dur = (double) (inst2->t - inst1->t);
    int nr = tcbufferseg_touch_roots(cb1, cb2, ctx, rt, maxo);
    for (int j = 0; j < nr; j++)
    {
      TimestampTz t = inst1->t + (TimestampTz) llround(rt[j] * dur);
      if (t <= inst1->t || t >= inst2->t)
        continue;
      ss = tcbuffer_touch_union_instant(ss, t);
    }
    /* A disc sliding tangent to the boundary touches it over the stretch
     * between two roots of either side */
    nr = tcbufferseg_boundary_roots(cb1, cb2, ctx, rt, maxo);
    ss = tcbufferseg_union_held(ss, cb1, cb2, inst1->t, inst2->t, rt, nr,
      &tcbuffer_disc_touch_held, ctx, false, true);
    inst1 = inst2;
  }
  pfree(rt);
  return ss;
}

/**
 * @brief Native temporal touches Boolean for a step- or linear-interpolated
 * temporal circular buffer sequence
 */
static Temporal *
ttouches_tcbufferseq_geo_native(const TSequence *seq, const void *ctx)
{
  if (seq->count == 1)
    return ttouches_tcbufferinst_geo_native(TSEQUENCE_INST_N(seq, 0), ctx);
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
    return ttouches_tcbufferseq_disc_geo_native(seq, ctx);
  SpanSet *ss = tcbufferseq_touch_spanset(seq, ctx);
  Temporal *result = tinterrel_tcbufferseq_from_spanset(seq, ss, true);
  if (ss)
    pfree(ss);
  return result;
}

/**
 * @brief Native temporal touches Boolean for a temporal circular buffer
 * sequence set
 */
static Temporal *
ttouches_tcbufferseqset_geo_native(const TSequenceSet *ss, const void *ctx)
{
  if (ss->count == 1)
    return ttouches_tcbufferseq_geo_native(TSEQUENCESET_SEQ_N(ss, 0), ctx);
  Temporal **res_seq = palloc(sizeof(Temporal *) * ss->count);
  int count = 0;
  for (int i = 0; i < ss->count; i++)
  {
    Temporal *res = ttouches_tcbufferseq_geo_native(TSEQUENCESET_SEQ_N(ss, i),
      ctx);
    if (res)
      res_seq[count++] = res;
  }
  if (! count)
  {
    pfree(res_seq);
    return (Temporal *) tsequenceset_from_base_temp(BoolGetDatum(false),
      T_TBOOL, ss);
  }
  Temporal *result;
  if (count == 1)
  {
    result = res_seq[0];
    pfree(res_seq);
    return result;
  }
  result = temporal_merge_array(res_seq, count);
  pfree_array((void *) res_seq, count);
  return result;
}

/*****************************************************************************
 * Temporal contains and covers
 *
 * A geometry covers a moving disk on the sub-periods where the disk centre
 * lies in a polygon of the geometry and the disk does not cross its boundary
 * (signed clearance sg >= 0), and contains it, as OGC defines it, on the same
 * sub-periods, except that a disk of a zero radius must clear the boundary
 * (sg > 0) (#tcbuffer_disc_contains_ctx). The value changes only where sg
 * crosses 0, the same
 * segment roots the touch predicate uses; between consecutive roots the disk
 * stays clear of the boundary so the relation is constant and decided by the
 * interior test at a sample point. A geometry with no polygonal component
 * cannot contain a positive-radius disk, which the point-in-polygon guard makes
 * false. A geometry that has no edge decomposition (no context) keeps the
 * lifting path.
 *****************************************************************************/

/**
 * @brief Native temporal contains/covers Boolean for a temporal circular buffer
 * instant
 */
static Temporal *
tcontains_tcbufferinst_geo_native(const TInstant *inst, const void *ctx,
  bool strict)
{
  bool c = tcbuffer_disc_contains_ctx(DatumGetCbufferP(tinstant_value_p(inst)),
    ctx, strict);
  return (Temporal *) tinstant_make(BoolGetDatum(c), T_TBOOL, inst->t);
}

/**
 * @brief Native temporal contains/covers Boolean for a discrete temporal
 * circular buffer sequence
 */
static Temporal *
tcontains_tcbufferseq_disc_geo_native(const TSequence *seq, const void *ctx,
  bool strict)
{
  Set *s = NULL;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    if (tcbuffer_disc_contains_ctx(DatumGetCbufferP(tinstant_value_p(inst)),
        ctx, strict))
    {
      if (! s)
        s = value_set(TimestampTzGetDatum(inst->t), T_TIMESTAMPTZ);
      else
      {
        Set *s1 = union_set_value(s, TimestampTzGetDatum(inst->t));
        pfree(s);
        s = s1;
      }
    }
  }
  if (! s)
    return (Temporal *) tsequence_from_base_temp(BoolGetDatum(false), T_TBOOL,
      seq);
  TSequence *res_true = tsequence_from_base_tstzset(BoolGetDatum(true), T_TBOOL,
    s);
  int count;
  TimestampTz *times = tsequence_timestamps(seq, &count);
  Datum *datumarr = palloc(sizeof(Datum) * count);
  for (int i = 0; i < count; i++)
    datumarr[i] = TimestampTzGetDatum(times[i]);
  pfree(times);
  Set *s_time = set_make_free(datumarr, count, T_TIMESTAMPTZ, ORDER);
  Set *s_minus = minus_set_set(s_time, s);
  Temporal *result;
  if (s_minus)
  {
    TSequence *res_false = tsequence_from_base_tstzset(BoolGetDatum(false),
      T_TBOOL, s_minus);
    result = tsequence_merge(res_true, res_false);
    pfree(res_true); pfree(s_minus); pfree(res_false);
  }
  else
    result = (Temporal *) res_true;
  pfree(s); pfree(s_time);
  return result;
}

/**
 * @brief Return the spanset of sub-periods during which the geometry contains
 * or covers a temporal circular buffer sequence
 * @details The geometry contains the sequence when @p strict is true and
 * covers it otherwise. The sequence has step or linear interpolation. The
 * result is NULL if the relationship never holds.
 */
static SpanSet *
tcbufferseq_contains_spanset(const TSequence *seq, const void *ctx, bool strict)
{
  SpanSet *ss = NULL;
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == STEP)
  {
    /* The value of an instant holds from it up to the next instant, which
     * carries its own value, and that of the last one only at it, where the
     * period includes it (#tcbufferseq_inst_held) */
    for (int i = 0; i < seq->count; i++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, i);
      if (! tcbufferseq_inst_held(seq, i) ||
          ! tcbuffer_disc_contains_ctx(
            DatumGetCbufferP(tinstant_value_p(inst)), ctx, strict))
        continue;
      if (i == seq->count - 1)
      {
        ss = tcbuffer_touch_union_instant(ss, inst->t);
        continue;
      }
      Span *sp = span_make(TimestampTzGetDatum(inst->t),
        TimestampTzGetDatum(TSEQUENCE_INST_N(seq, i + 1)->t),
        i > 0 || seq->period.lower_inc, false, T_TIMESTAMPTZ);
      if (! ss)
        ss = span_to_spanset(sp);
      else
      {
        SpanSet *s1 = union_spanset_span(ss, sp);
        pfree(ss);
        ss = s1;
      }
      pfree(sp);
    }
    return ss;
  }
  /* Linear: the relation is constant between consecutive sg = 0 roots, taken
   * from either side of the boundary — containment changes at the internal
   * tangency just as it does at the external one, so the touch roots alone
   * would miss the instant the disk starts poking out of the geometry. Union
   * each vertex/root instant where it holds and each open sub-interval whose
   * interpolated midpoint satisfies it; the spanset union normalizes the
   * endpoint inclusivity, preserving an isolated tangency (covers) or a grazing
   * hole (contains). */
  int maxo = tcbufferseg_roots_max(ctx);
  double *rt = palloc(sizeof(double) * maxo);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  if (seq->period.lower_inc && tcbuffer_disc_contains_ctx(
      DatumGetCbufferP(tinstant_value_p(inst1)), ctx, strict))
    ss = tcbuffer_touch_union_instant(ss, inst1->t);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    const Cbuffer *cb1 = DatumGetCbufferP(tinstant_value_p(inst1));
    const Cbuffer *cb2 = DatumGetCbufferP(tinstant_value_p(inst2));
    /* A segment clear of the box of the geometry is never in it */
    if (tcbufferseg_clear_of_box_ctx(cb1, cb2, ctx))
    {
      inst1 = inst2;
      continue;
    }
    /* Against a disc the period holds exactly the whole microseconds at which
     * the relation holds, the ends of the segment included
     * (#tcbuffer_disc_seg_period) */
    int64 n1, n2, D = inst2->t - inst1->t;
    int np = tcbuffer_disc_seg_period(cb1, cb2, ctx, strict, D, &n1, &n2);
    if (np >= 0)
    {
      if (np > 0)
      {
        bool li = n1 > 0 || i > 1 || seq->period.lower_inc;
        bool ui = n2 < D || i < seq->count - 1 || seq->period.upper_inc;
        ss = tcbuffer_union_span_us(ss, inst1->t + n1, inst1->t + n2, li, ui);
      }
      inst1 = inst2;
      continue;
    }
    int nr = tcbufferseg_boundary_roots(cb1, cb2, ctx, rt, maxo);
    ss = tcbufferseg_union_held(ss, cb1, cb2, inst1->t, inst2->t, rt, nr,
      &tcbuffer_disc_contains_ctx, ctx, strict, false);
    bool inc2 = (i < seq->count - 1) ? true : seq->period.upper_inc;
    if (inc2 && tcbuffer_disc_contains_ctx(cb2, ctx, strict))
      ss = tcbuffer_touch_union_instant(ss, inst2->t);
    inst1 = inst2;
  }
  pfree(rt);
  return ss;
}

/**
 * @brief Native temporal contains/covers Boolean for a step- or
 * linear-interpolated temporal circular buffer sequence
 */
static Temporal *
tcontains_tcbufferseq_geo_native(const TSequence *seq, const void *ctx,
  bool strict)
{
  if (seq->count == 1)
    return tcontains_tcbufferinst_geo_native(TSEQUENCE_INST_N(seq, 0), ctx,
      strict);
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
    return tcontains_tcbufferseq_disc_geo_native(seq, ctx, strict);
  SpanSet *ss = tcbufferseq_contains_spanset(seq, ctx, strict);
  Temporal *result = tinterrel_tcbufferseq_from_spanset(seq, ss, true);
  if (ss)
    pfree(ss);
  return result;
}

/**
 * @brief Native temporal contains/covers Boolean for a temporal circular buffer
 * sequence set
 */
static Temporal *
tcontains_tcbufferseqset_geo_native(const TSequenceSet *ss, const void *ctx,
  bool strict)
{
  if (ss->count == 1)
    return tcontains_tcbufferseq_geo_native(TSEQUENCESET_SEQ_N(ss, 0), ctx,
      strict);
  Temporal **res_seq = palloc(sizeof(Temporal *) * ss->count);
  int count = 0;
  for (int i = 0; i < ss->count; i++)
  {
    Temporal *res = tcontains_tcbufferseq_geo_native(TSEQUENCESET_SEQ_N(ss, i),
      ctx, strict);
    if (res)
      res_seq[count++] = res;
  }
  if (! count)
  {
    pfree(res_seq);
    return (Temporal *) tsequenceset_from_base_temp(BoolGetDatum(false),
      T_TBOOL, ss);
  }
  Temporal *result;
  if (count == 1)
  {
    result = res_seq[0];
    pfree(res_seq);
    return result;
  }
  result = temporal_merge_array(res_seq, count);
  pfree_array((void *) res_seq, count);
  return result;
}

/**
 * @brief Native temporal contains/covers of a moving disk by a geometry (NULL
 * for a geometry that has no edge decomposition so the caller falls back)
 */
static Temporal *
tcontains_geo_tcbuffer_native(const Temporal *temp, const GSERIALIZED *gs,
  bool strict)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  /* Bounding box test: a moving disk whose radius-aware bounding box is
   * disjoint from the geometry is never inside it, so it never contains/covers.
   * This constant-time reject avoids the per-segment clearance kernel on the
   * common non-overlapping case (e.g. a spatial join over disjoint extents) */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (! geo_set_stbox(gs, &box2))
    return NULL;
  if (! overlaps_stbox_stbox(&box1, &box2))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  void *ctx = tcbuffer_geo_ctx_make(gs, true);
  if (! ctx)
    return NULL;
  Temporal *result = NULL;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      result = tcontains_tcbufferinst_geo_native((TInstant *) temp, ctx,
        strict);
      break;
    case TSEQUENCE:
      result = tcontains_tcbufferseq_geo_native((TSequence *) temp, ctx,
        strict);
      break;
    default: /* TSEQUENCESET */
      result = tcontains_tcbufferseqset_geo_native((TSequenceSet *) temp, ctx,
        strict);
  }
  tcbuffer_geo_ctx_free(ctx);
  return result;
}

/*****************************************************************************
 * Ever/always touches
 *
 * eTouches and aTouches derive from the same contact set as the temporal
 * touches Boolean, so they are exactly consistent with ever/always(tTouches).
 * eTouches scans the instants and segment contact roots with early exit on the
 * first contact; aTouches tests whether the contact sub-periods cover the whole
 * definition time (true only in degenerate always-tangent configurations).
 * A geometry that has no edge decomposition (no context) returns -1 so the
 * caller keeps the traversed-area path.
 *****************************************************************************/

/**
 * @brief Return true if a temporal circular buffer sequence ever touches the
 * geometry
 * @details The function scans the instants and (for linear interpolation) the
 * per-segment contact roots with early exit.
 */
static bool
tcbufferseq_ever_touches_native(const TSequence *seq, const void *ctx)
{
  for (int i = 0; i < seq->count; i++)
    if (tcbuffer_disc_touch_ctx(
        DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i))), ctx))
      return true;
  /* For discrete and step interpolation a contact can only occur at an instant
   * (the disk is constant over each step), already covered above */
  if (seq->count == 1 || ! MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    return false;
  int maxo = tcbufferseg_roots_max(ctx);
  double *rt = palloc(sizeof(double) * maxo);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  bool found = false;
  for (int i = 1; i < seq->count && ! found; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    if (tcbufferseg_touch_roots(DatumGetCbufferP(tinstant_value_p(inst1)),
        DatumGetCbufferP(tinstant_value_p(inst2)), ctx, rt, maxo) > 0)
      found = true;
    inst1 = inst2;
  }
  pfree(rt);
  return found;
}

/**
 * @brief Return true if a temporal circular buffer sequence always touches the
 * geometry, that is, the contact sub-periods cover the whole sequence period
 */
static bool
tcbufferseq_always_touches_native(const TSequence *seq, const void *ctx)
{
  if (seq->count == 1 || MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
  {
    for (int i = 0; i < seq->count; i++)
      if (! tcbuffer_disc_touch_ctx(
          DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i))), ctx))
        return false;
    return true;
  }
  SpanSet *ss = tcbufferseq_touch_spanset(seq, ctx);
  bool covered = (ss != NULL) && contains_spanset_span(ss, &seq->period);
  if (ss)
    pfree(ss);
  return covered;
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return whether a temporal circular buffer ever/always touches a
 * geometry
 * @details The function returns 1 if it does, 0 if not, and -1 for a geometry
 * that has no edge decomposition, in which case the caller uses the
 * traversed-area path.
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 */
int
eatouches_tcbuffer_geo_native(const Temporal *temp, const GSERIALIZED *gs,
  bool ever)
{
  void *ctx = tcbuffer_geo_ctx_make(gs, true);
  if (! ctx)
    return -1;
  int result;
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
    result = tcbuffer_disc_touch_ctx(
      DatumGetCbufferP(tinstant_value_p((TInstant *) temp)), ctx) ? 1 : 0;
  else if (temp->subtype == TSEQUENCE)
    result = (ever ?
      tcbufferseq_ever_touches_native((TSequence *) temp, ctx) :
      tcbufferseq_always_touches_native((TSequence *) temp, ctx)) ? 1 : 0;
  else /* TSEQUENCESET */
  {
    const TSequenceSet *ss = (TSequenceSet *) temp;
    result = ever ? 0 : 1;
    for (int i = 0; i < ss->count; i++)
    {
      bool r = ever ?
        tcbufferseq_ever_touches_native(TSEQUENCESET_SEQ_N(ss, i), ctx) :
        tcbufferseq_always_touches_native(TSEQUENCESET_SEQ_N(ss, i), ctx);
      if (ever && r) { result = 1; break; }
      if (! ever && ! r) { result = 0; break; }
    }
  }
  tcbuffer_geo_ctx_free(ctx);
  return result;
}

/*****************************************************************************
 * Ever/always contains and covers
 *
 * eContains/aContains (and the covers variants) ask whether the relation
 * holds at some or at every instant, over continuous time: the instants a
 * sequence holds are read as instants and the stretches between them as
 * stretches, whether or not they hold a whole microsecond, which the temporal
 * contains Boolean states. Against a disc each segment of a linear sequence
 * is read exactly; against a geometry it is read between the boundary roots
 * computed in doubles, and always asks whether the sub-periods of the
 * temporal form cover the period of the sequence.
 *****************************************************************************/

/**
 * @brief Return true if the geometry ever contains (@p strict) or covers a
 * temporal circular buffer sequence
 * @details The relationship ever holds when it holds at some instant of the
 * sequence, decided over continuous time: the instants of a single instant
 * or of a discrete or step sequence that it holds (#tcbufferseq_inst_held),
 * read in order up to the first one at which it holds, and otherwise some
 * instant strictly inside a segment of a linear sequence. Against a disc
 * (@p disc) each segment is read strictly inside, exactly
 * (#tcbuffer_disc_seg_inside). Against a geometry the relationship is read
 * between the roots of its boundary (#tcbufferseg_boundary_roots), which
 * MEOS computes in doubles.
 */
static bool
tcbufferseq_ever_contains_native(const TSequence *seq, const void *ctx,
  bool strict, bool disc)
{
  for (int i = 0; i < seq->count; i++)
    if (tcbufferseq_inst_held(seq, i) &&
        tcbuffer_disc_contains_ctx(
          DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i))), ctx,
          strict))
      return true;
  if (seq->count == 1 || ! MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    return false;
  if (disc)
  {
    for (int i = 1; i < seq->count; i++)
      if (tcbuffer_disc_seg_inside(
            DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i - 1))),
            DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i))), ctx,
            strict, true))
        return true;
    return false;
  }
  /* Against a geometry the relationship is constant between the roots of the
   * boundary, so it is read at the middle of each piece of a segment between
   * them and at each root strictly inside, up to the first piece or root at
   * which it holds, however short: over continuous time, where
   * #tcbufferseg_union_held keeps the whole microseconds */
  int maxo = tcbufferseg_roots_max(ctx);
  double *rt = palloc(sizeof(double) * maxo);
  bool found = false;
  for (int i = 1; i < seq->count && ! found; i++)
  {
    const Cbuffer *cb1 = DatumGetCbufferP(
      tinstant_value_p(TSEQUENCE_INST_N(seq, i - 1)));
    const Cbuffer *cb2 = DatumGetCbufferP(
      tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
    /* A segment clear of the box of the geometry is never in it */
    if (tcbufferseg_clear_of_box_ctx(cb1, cb2, ctx))
      continue;
    int nr = tcbufferseg_boundary_roots(cb1, cb2, ctx, rt, maxo);
    double prev = 0.0;
    for (int j = 0; j <= nr && ! found; j++)
    {
      double hi = (j < nr) ? rt[j] : 1.0;
      if (hi < prev)
        hi = prev;
      if (hi > prev)
        found = tcbufferseg_held_at(cb1, cb2, 0.5 * (prev + hi),
          &tcbuffer_disc_contains_ctx, ctx, strict);
      if (! found && j < nr && rt[j] > 0.0 && rt[j] < 1.0)
        found = tcbufferseg_held_at(cb1, cb2, rt[j],
          &tcbuffer_disc_contains_ctx, ctx, strict);
      prev = hi;
    }
  }
  pfree(rt);
  return found;
}

/**
 * @brief Return true if the geometry always contains or covers a temporal
 * circular buffer sequence
 * @details The geometry contains the sequence when @p strict is true and
 * covers it otherwise. The relationship always holds when it holds at every
 * instant of the sequence, decided over continuous time. It holds over a
 * single instant or a discrete sequence where it holds at each instant. Over
 * a step sequence, and over a linear one against a geometry, the
 * sub-periods during which it holds (#tcbufferseq_contains_spanset) cover
 * the sequence period, their bounds against a geometry computed in doubles.
 * Over a linear sequence against a disc (@p disc) it fails where it fails at
 * an instant the period holds, each one exact sign. Otherwise it holds over a
 * segment strictly inside where it covers at both its ends, the gap being
 * convex, so over a linear sequence where it holds at every instant, the
 * excluded bounds included; a segment ending at an excluded bound at which it
 * fails is read strictly inside, exactly (#tcbuffer_disc_seg_inside).
 */
static bool
tcbufferseq_always_contains_native(const TSequence *seq, const void *ctx,
  bool strict, bool disc)
{
  bool linear = MEOS_FLAGS_LINEAR_INTERP(seq->flags);
  if (seq->count == 1 || MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE ||
      (linear && disc))
  {
    bool first = true, last = true;
    for (int i = 0; i < seq->count; i++)
    {
      if (! tcbuffer_disc_contains_ctx(
          DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, i))), ctx,
          strict))
      {
        if (tcbufferseq_inst_held(seq, i))
          return false;
        if (i == 0)
          first = false;
        else
          last = false;
      }
    }
    if (! linear)
      return true;
    /* A bound the period excludes, at which the relationship fails, leaves
     * the segment it ends to be read strictly inside */
    int n = seq->count;
    return (first || tcbuffer_disc_seg_inside(
        DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, 0))),
        DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, 1))), ctx,
        strict, false)) &&
      (last || tcbuffer_disc_seg_inside(
        DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, n - 2))),
        DatumGetCbufferP(tinstant_value_p(TSEQUENCE_INST_N(seq, n - 1))), ctx,
        strict, false));
  }
  SpanSet *ss = tcbufferseq_contains_spanset(seq, ctx, strict);
  bool covered = (ss != NULL) && contains_spanset_span(ss, &seq->period);
  if (ss)
    pfree(ss);
  return covered;
}

/**
 * @brief Return 1 if a context ever/always contains or covers a temporal
 * circular buffer, 0 if not
 * @details The choice between contains and covers is given by @p strict. The
 * context abstracts either a geometry boundary or a static disc (@p disc);
 * each sequence is read by #tcbufferseq_ever_contains_native or
 * #tcbufferseq_always_contains_native.
 */
static int
eacontains_tcbuffer_ctx_native(const Temporal *temp, const void *ctx,
  bool ever, bool strict, bool disc)
{
  int result;
  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
    result = tcbuffer_disc_contains_ctx(
      DatumGetCbufferP(tinstant_value_p((TInstant *) temp)), ctx, strict) ?
      1 : 0;
  else if (temp->subtype == TSEQUENCE)
    result = (ever ?
      tcbufferseq_ever_contains_native((TSequence *) temp, ctx, strict, disc) :
      tcbufferseq_always_contains_native((TSequence *) temp, ctx, strict,
        disc)) ?
      1 : 0;
  else /* TSEQUENCESET */
  {
    const TSequenceSet *ss = (TSequenceSet *) temp;
    result = ever ? 0 : 1;
    for (int i = 0; i < ss->count; i++)
    {
      bool r = ever ?
        tcbufferseq_ever_contains_native(TSEQUENCESET_SEQ_N(ss, i), ctx,
          strict, disc) :
        tcbufferseq_always_contains_native(TSEQUENCESET_SEQ_N(ss, i), ctx,
          strict, disc);
      if (ever && r) { result = 1; break; }
      if (! ever && ! r) { result = 0; break; }
    }
  }
  return result;
}

/**
 * @brief Return true when some unit of a temporal circular buffer could have
 * its disk inside the box @p bxmin, @p bymin, @p bxmax, @p bymax
 * @details A disk inside a geometry is inside the box of that geometry, so its
 * centre lies in that box shrunk by the radius on every side, and a shrunk box
 * that comes out empty admits no disk at all. Over a unit the centres lie in
 * their own box and the radius is at least the smaller of the two endpoint
 * radii, so testing that centre box against the box shrunk by that smaller
 * radius accepts every disk the unit really holds. A value for which no unit
 * passes is inside the geometry at no instant, which refutes ever contains and
 * ever covers.
 *
 * The relaxation is one-sided, so a passing unit proves nothing and the running
 * scan decides it. Reading the radius off the centre this way, instead of
 * comparing the radius-widened box of the value, is what makes the test bite
 * when the disks are large next to the geometry.
 */
static bool
tcbuffer_disk_may_fit_box(const Temporal *temp, double bxmin, double bymin,
  double bxmax, double bymax)
{
  assert(temp); assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TINSTANT)
  {
    const Cbuffer *cb = DatumGetCbufferP(tinstant_value_p((TInstant *) temp));
    const POINT2D *p = cbuffer_point2d_p(cb);
    double r = cb->radius;
    return p->x >= bxmin + r && p->x <= bxmax - r &&
      p->y >= bymin + r && p->y <= bymax - r;
  }
  int nseqs = (temp->subtype == TSEQUENCE) ? 1 :
    ((TSequenceSet *) temp)->count;
  for (int s = 0; s < nseqs; s++)
  {
    const TSequence *seq = (temp->subtype == TSEQUENCE) ?
      (const TSequence *) temp :
      TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, s);
    const Cbuffer *cb1 = DatumGetCbufferP(
      tinstant_value_p(TSEQUENCE_INST_N(seq, 0)));
    const POINT2D *p1 = cbuffer_point2d_p(cb1);
    if (seq->count == 1)
    {
      double r = cb1->radius;
      if (p1->x >= bxmin + r && p1->x <= bxmax - r &&
          p1->y >= bymin + r && p1->y <= bymax - r)
        return true;
      continue;
    }
    for (int i = 1; i < seq->count; i++)
    {
      const Cbuffer *cb2 = DatumGetCbufferP(
        tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
      const POINT2D *p2 = cbuffer_point2d_p(cb2);
      double r = fmin(cb1->radius, cb2->radius);
      if (fmax(p1->x, p2->x) >= bxmin + r && fmin(p1->x, p2->x) <= bxmax - r &&
          fmax(p1->y, p2->y) >= bymin + r && fmin(p1->y, p2->y) <= bymax - r)
        return true;
      cb1 = cb2; p1 = p2;
    }
  }
  return false;
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return 1 if a geometry ever/always contains (@p strict) or covers a
 * temporal circular buffer, 0 if not, and -1 for a geometry that has no edge
 * decomposition (the caller then uses the traversed-area path)
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] strict True for contains, false for covers
 */
int
eacontains_tcbuffer_geo_native(const Temporal *temp, const GSERIALIZED *gs,
  bool ever, bool strict)
{
  if (gserialized_is_empty(gs))
    return -1;

  /* Bounding box test: a moving disk whose radius-aware bounding box is
   * disjoint from the geometry is never inside it, so it never contains/covers
   * at any instant. This constant-time reject avoids the per-segment clearance
   * scan on the common non-overlapping case (e.g. a spatial join over disjoint
   * extents), giving 0 for both the ever and always semantics */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (! geo_set_stbox(gs, &box2))
    return -1;
  if (! overlaps_stbox_stbox(&box1, &box2))
    return 0;

  /* A disk inside the geometry fits inside the geometry box, which the box
   * overlap above does not test: the box of the value is widened by the radius,
   * so it overlaps wherever the disks merely reach the geometry. A value no
   * unit of which admits a disk inside that box is inside the geometry at no
   * instant, and neither ever nor always contains or covers it. This spares the
   * edge decomposition below for a pair whose disks are large next to the
   * geometry, the common case for a wide buffer over small polygons. */
  if (! tcbuffer_disk_may_fit_box(temp, box2.xmin, box2.ymin, box2.xmax,
      box2.ymax))
    return 0;

  void *ctx = tcbuffer_geo_ctx_make(gs, true);
  if (! ctx)
    return -1;
  int result = eacontains_tcbuffer_ctx_native(temp, ctx, ever, strict, false);
  tcbuffer_geo_ctx_free(ctx);
  return result;
}

/**
 * @ingroup meos_internal_cbuffer_rel_ever
 * @brief Return whether a temporal and a static circular buffer ever/always
 * satisfy a containment or covering relationship
 * @details The result is 1 if the temporal circular buffer ever/always
 * contains (@p strict) or covers the static circular buffer, or the static
 * circular buffer the temporal one, 0 if not.
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Static circular buffer
 * @param[in] ever True for the ever semantics, false for the always semantics
 * @param[in] container_is_temporal True if @p temp is the container
 * @param[in] strict True for contains, false for covers
 */
int
eacontains_tcbuffer_cbuffer_native(const Temporal *temp, const Cbuffer *cb,
  bool ever, bool container_is_temporal, bool strict)
{
  /* Bounding box test: two disjoint radius-aware bounding boxes cannot contain
   * one another at any instant */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  cbuffer_set_stbox(cb, &box2);
  if (! overlaps_stbox_stbox(&box1, &box2))
    return 0;

  void *ctx = tcbuffer_disc_ctx_make(cb, container_is_temporal);
  int result = eacontains_tcbuffer_ctx_native(temp, ctx, ever, strict, true);
  tcbuffer_disc_ctx_free(ctx);
  return result;
}

/**
 * @brief Native temporal contains/covers Boolean for a temporal circular buffer
 * and a static circular buffer, exact disc in disc
 */
Temporal *
tcontains_disc_tcbuffer_native(const Temporal *temp, const Cbuffer *cb,
  bool container_is_temporal, bool strict)
{
  /* Bounding box test: a false everywhere the boxes are disjoint */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  cbuffer_set_stbox(cb, &box2);
  if (! overlaps_stbox_stbox(&box1, &box2))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  void *ctx = tcbuffer_disc_ctx_make(cb, container_is_temporal);
  Temporal *result = NULL;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      result = tcontains_tcbufferinst_geo_native((TInstant *) temp, ctx,
        strict);
      break;
    case TSEQUENCE:
      result = tcontains_tcbufferseq_geo_native((TSequence *) temp, ctx,
        strict);
      break;
    default: /* TSEQUENCESET */
      result = tcontains_tcbufferseqset_geo_native((TSequenceSet *) temp, ctx,
        strict);
  }
  tcbuffer_disc_ctx_free(ctx);
  return result;
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer touches a geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @csqlfn #Ttouches_tcbuffer_geo()
 */
Temporal *
ttouches_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_geo(temp, gs))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  /* A value composed of discs of a zero radius is a temporal point, whose
   * conversion is exact. A disc of a strictly positive radius carries an
   * interior, and the native path below reads the contact from its boundary; a
   * point is its own interior, and touches the geometry where it lies on the
   * boundary of the geometry, which is the temporal point relationship */
  if (tcbuffer_is_tpoint(temp))
  {
    Temporal *tpoint = tcbuffer_to_tgeompoint(temp);
    Temporal *result = ttouches_tgeo_geo(tpoint, gs);
    pfree(tpoint);
    return result;
  }

  /* Bounding box test: a moving disk whose radius-aware bounding box is
   * disjoint from the geometry never reaches it, so it never touches */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (! geo_set_stbox(gs, &box2))
    return NULL;
  if (! overlaps_stbox_stbox(&box1, &box2))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  /* Native path: the moving-disk boundary contact instants, for straight and
   * circular-arc edges alike. A geometry that has no edge decomposition keeps
   * the traversed-area path. */
  void *ctx = tcbuffer_geo_ctx_make(gs, true);
  if (! ctx)
    return tspatialrel_tcbuffer_geo(temp, gs, INVERT_NO, &datum_geom_touches);

  Temporal *result = NULL;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      result = ttouches_tcbufferinst_geo_native((TInstant *) temp, ctx);
      break;
    case TSEQUENCE:
      result = ttouches_tcbufferseq_geo_native((TSequence *) temp, ctx);
      break;
    default: /* TSEQUENCESET */
      result = ttouches_tcbufferseqset_geo_native((TSequenceSet *) temp, ctx);
  }
  tcbuffer_geo_ctx_free(ctx);
  return result;
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry touches a
 * temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Ttouches_geo_tcbuffer()
 */
Temporal *
ttouches_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp)
{
  return ttouches_tcbuffer_geo(temp, gs);
}

/*****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a circular buffer
 * touches a temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @csqlfn #Ttouches_cbuffer_tcbuffer()
 */
Temporal *
ttouches_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp)
{
  return tspatialrel_tcbuffer_cbuffer(temp, cb, INVERT,
    &datum_cbuffer_touches);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer touches a circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @csqlfn #Ttouches_tcbuffer_cbuffer()
 */
Temporal *
ttouches_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb)
{
  return tspatialrel_tcbuffer_cbuffer(temp, cb, INVERT_NO,
    &datum_cbuffer_touches);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer touches another one
 * @param[in] temp1,temp2 Temporal circular buffer
 * @csqlfn #Ttouches_tcbuffer_tcbuffer()
 */
Temporal *
ttouches_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2))
    return NULL;

  /* Two values composed of discs of a zero radius are temporal points, whose
   * conversion is exact. The disc kernel below reads a touch from the two disc
   * boundaries meeting at the sum of the radii, which a pair of coinciding
   * points meets at a zero distance while their interiors coincide */
  if (tcbuffer_is_tpoint(temp1) && tcbuffer_is_tpoint(temp2))
  {
    Temporal *tpoint1 = tcbuffer_to_tgeompoint(temp1);
    Temporal *tpoint2 = tcbuffer_to_tgeompoint(temp2);
    Temporal *result = ttouches_tgeo_tgeo(tpoint1, tpoint2);
    pfree(tpoint1); pfree(tpoint2);
    return result;
  }

  return tspatialrel_tcbuffer_tcbuffer(temp1, temp2, &datum_cbuffer_touches);
}

/*****************************************************************************
 * Temporal dwithin
 *****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a geometry are within a distance
 * @param[in] temp Temporal circular buffer
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @csqlfn #Tdwithin_tcbuffer_geo()
 */
Temporal *
tdwithin_tcbuffer_geo(const Temporal *temp, const GSERIALIZED *gs, double dist)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(dist))
    return NULL;
  if (! ensure_valid_tcbuffer_geo(temp, gs) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  /* A point is the circular buffer of radius 0 at it, the same set, against
   * which the period within the distance is decided exactly over continuous
   * time (#tcbuffersegm_tdwithin_turnpt), as #ea_dwithin_tgeo_geo carries a
   * point to the exact pair of temporal points. No other geometry is a
   * circular buffer, and each keeps the native path below */
  if (gserialized_get_type(gs) == POINTTYPE)
  {
    Cbuffer *cb = cbuffer_make(gs, 0.0);
    Temporal *result = tdwithin_tcbuffer_cbuffer(temp, cb, dist);
    pfree(cb);
    return result;
  }
  return tinterrel_tcbuffer_geo_dist(temp, gs, TINTERSECTS, dist);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry and a
 * temporal circular buffer are within a distance
 * @param[in] gs Geometry
 * @param[in] temp Temporal circular buffer
 * @param[in] dist Distance
 * @csqlfn #Tdwithin_geo_tcbuffer()
 */
Temporal *
tdwithin_geo_tcbuffer(const GSERIALIZED *gs, const Temporal *temp, double dist)
{
  if (! ensure_finite(dist))
    return NULL;
  return tdwithin_tcbuffer_geo(temp, gs, dist);
}

/*****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal circular
 * buffer and a circular buffer are within a distance
 * @param[in] temp Temporal circular buffer
 * @param[in] cb Circular buffer
 * @param[in] dist Distance
 * @csqlfn #Tdwithin_tcbuffer_cbuffer()
 */
Temporal *
tdwithin_tcbuffer_cbuffer(const Temporal *temp, const Cbuffer *cb, double dist)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(dist))
    return NULL;
  if (! ensure_valid_tcbuffer_cbuffer(temp, cb) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;

  /* Call the generic function passing the distance and the turning point
   * functions to be applied */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_cbuffer_dwithin;
  lfinfo.numparam = 1;
  lfinfo.param[0] = Float8GetDatum(dist);
  lfinfo.tpfn_temp_at = &tcbuffersegm_tdwithin_at;
  return tdwithin_tspatial_spatial(temp, PointerGetDatum(cb), &lfinfo,
    &tcbuffersegm_tdwithin_turnpt);
}

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether a circular buffer and
 * a temporal circular buffer are within a distance
 * @param[in] cb Circular buffer
 * @param[in] temp Temporal circular buffer
 * @param[in] dist Distance
 * @csqlfn #Tdwithin_cbuffer_tcbuffer()
 */
Temporal *
tdwithin_cbuffer_tcbuffer(const Cbuffer *cb, const Temporal *temp, double dist)
{
  if (! ensure_finite(dist))
    return NULL;
  return tdwithin_tcbuffer_cbuffer(temp, cb, dist);
}

/*****************************************************************************/

/**
 * @ingroup meos_cbuffer_rel_temp
 * @brief Return a temporal Boolean that states whether two temporal circular
 * buffers are within a distance
 * @param[in] temp1,temp2 Temporal circular buffers
 * @param[in] dist Distance
 * @csqlfn #Tdwithin_tcbuffer_tcbuffer()
 */
Temporal *
tdwithin_tcbuffer_tcbuffer(const Temporal *temp1, const Temporal *temp2,
  double dist)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(dist))
    return NULL;
  if (! ensure_valid_tcbuffer_tcbuffer(temp1, temp2) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;

  Temporal *sync1, *sync2;
  /* Return false if the temporal circular buffers do not intersect in time
   * The operation is synchronization without adding crossings */
  if (! intersection_temporal_temporal(temp1, temp2, SYNCHRONIZE_NOCROSS,
      &sync1, &sync2))
    return NULL;

  /* Call the generic function passing the distance and the turning point
   * functions to be applied */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_cbuffer_dwithin;
  lfinfo.numparam = 1;
  lfinfo.param[0] = Float8GetDatum(dist);
  lfinfo.tpfn_temp_at = &tcbuffersegm_tdwithin_at;
  Temporal *result = tdwithin_tspatial_tspatial(sync1, sync2, &lfinfo,
    &tcbuffersegm_tdwithin_turnpt);
  pfree(sync1); pfree(sync2);
  return result;
}

/*****************************************************************************/
