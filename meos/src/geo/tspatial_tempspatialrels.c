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
 * @brief Spatiotemporal relationships for temporal geos
 * @details These relationships are applied at each instant and result in a
 * temporal Boolean.
 *
 * The following relationships are supported for a temporal geometry point
 * and a geometry: `tcontains`, `tdisjoint`, `tintersects`, `ttouches`, and
 * `tdwithin`.
 *
 * The following relationships are supported for two temporal geometry points:
 * `tdwithin`.
 *
 * The following relationships are supported for two temporal geography points:
 * `tdisjoint`, `tintersects`, `tdwithin`.
 */

#include "geo/tgeo_tempspatialrels.h"

/* C */
#include <assert.h>
#include <limits.h>
#include <math.h>
/* PostgreSQL */
#include <utils/timestamp.h>
/* PostGIS */
#include <liblwgeom.h>
#include <lwgeodetic.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/span.h"
#include "temporal/lifting.h"
#include "temporal/tbool_ops.h"
#include "temporal/temporal_compops.h"
#include "temporal/tinstant.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo_restrict.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tgeo_spatialrels.h"
#include "cbuffer/tcbuffer_spatialrels.h"

/*****************************************************************************
 * Generic functions for computing the spatiotemporal relationships
 * with arbitrary geometries
 *****************************************************************************/

/*
 * Examples of values returned by PostGIS for the intersection
 * of a line and an arbitrary geometry

select st_astext(st_intersection(
geometry 'linestring(0 1,2 1)',
geometry 'polygon((0 0,1 1,2 0,0 0))'))
-- "POINT(1 1)"

select st_astext(st_intersection(
geometry 'linestring(0 1,4 1)',
geometry 'polygon((0 0,1 1,2 0.5,3 1,4 0,0 0))'))
-- "MULTIPOINT(1 1,3 1)"

select st_astext(st_intersection(
geometry 'linestring(0 1,2 1)',
geometry 'polygon((1 0,2 0,2 1,1 1,1 0))'))
-- "LINESTRING(1 1,2 1)"

select st_astext(st_intersection(
geometry 'linestring(0 2,5 2)',
geometry 'polygon((1 0,1 3,2 3,2 1,3 1,3 3,4 3,4 0,1 0))'))
-- "MULTILINESTRING((1 2,2 2),(3 2,4 2))"

select st_astext(st_intersection(
geometry 'linestring(0 1,4 1)',
geometry 'polygon((0 0,1 1,2 0.5,3 1,4 1,4 0,0 0))'))
-- "GEOMETRYCOLLECTION(POINT(1 1),LINESTRING(3 1,4 1))"
*/

/*****************************************************************************
 * `tintersects` and `tdisjoint` functions
 * The case for a temporal point and a geometry allow a fast implementation by
 * (1) using bounding box tests, and (2) splitting temporal point sequences
 * into an array of simple (that is, not self-intersecting) fragments where
 * the answer is computed for each fragment with a single call to PostGIS.
 *****************************************************************************/

/**
 * @brief Return a temporal Boolean that states whether a spatiotemporal
 * instant and a base value intersect or are disjoint
 * @param[in] inst Spatiotemporal value
 * @param[in] base Base value
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 * @param[in] func Spatial relationship function to be applied
 */
TInstant *
tinterrel_tspatialinst_base(const TInstant *inst, Datum base, bool tinter,
  datum_func2 func)
{
  /* Result depends on whether we are computing tintersects or tdisjoint */
  bool result = DatumGetBool(func(tinstant_value_p(inst), base));
  /* Invert the result for disjoint */
  if (! tinter)
    result = ! result;
  return tinstant_make(BoolGetDatum(result), T_TBOOL, inst->t);
}

/**
 * @brief Return a temporal Boolean that states whether a spatiotemporal
 * sequence and a base value intersect or are disjoint
 * @param[in] seq Spatiotemporal value
 * @param[in] base Base value
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 * @param[in] func Spatial relationship function to be applied
 */
TSequence *
tinterrel_tspatialseq_discstep_base(const TSequence *seq, Datum base,
  bool tinter, datum_func2 func)
{
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  assert(interp == DISCRETE || interp == STEP);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    bool result = DatumGetBool(func(tinstant_value_p(inst), base));
    /* Invert the result for disjoint */
    if (! tinter)
      result = ! result;
    instants[i] = tinstant_make(BoolGetDatum(result), T_TBOOL, inst->t);
  }
  return tsequence_make_free(instants, seq->count, seq->period.lower_inc,
     seq->period.upper_inc, interp, NORMALIZE_NO);
}

/**
 * @brief Return an array of temporal Boolean sequences that state whether a
 * temporal point sequence and a geometry intersect or are disjoint
 * @details The temporal point sequence has linear interpolation and is simple.
 * @param[in] seq Temporal point
 * @param[in] gs Geometry
 * @param[in] box Bounding box of the base value
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 * @param[out] count Number of elements in the resulting array
 * @pre The temporal point has linear interpolation and is simple, that is,
 * it is non self-intersecting
 */
static TSequence **
tinterrel_tpointseq_simple_geo(const TSequence *seq, const GSERIALIZED *gs,
  const STBox *box, bool tinter, int *count)
{
  /* The temporal sequence has at least 2 instants since
   * (1) the instantaneous full sequence test is done in the calling function
   * (2) the simple components of a non self-intersecting sequence have at
   *     least two instants */
  assert(seq->count > 1); assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  TSequence **result;
  /* Result depends on whether we are computing tintersects or tdisjoint */
  Datum datum_yes = tinter ? BoolGetDatum(true) : BoolGetDatum(false);
  Datum datum_no = tinter ? BoolGetDatum(false) : BoolGetDatum(true);

  /* Bounding box test */
  const STBox *box1 = TSEQUENCE_BBOX_PTR(seq);
  if (! overlaps_stbox_stbox(box1, box))
  {
    result = palloc(sizeof(TSequence *));
    result[0] = tsequence_from_base_tstzspan(datum_no, T_TBOOL, &seq->period,
      STEP);
    *count = 1;
    return result;
  }

  const TInstant *start = TSEQUENCE_INST_N(seq, 0);
  const TInstant *end = TSEQUENCE_INST_N(seq, seq->count - 1);
  bool stationary = (seq->count == 2 &&
    datum_point_eq(tinstant_value_p(start), tinstant_value_p(end)));

  GSERIALIZED *traj = tpointseq_linear_trajectory(seq, UNARY_UNION_NO);
  GSERIALIZED *inter = geom_intersection2d(traj, gs);
  pfree(traj);
  if (gserialized_is_empty(inter))
  {
    result = palloc(sizeof(TSequence *));
    result[0] = tsequence_from_base_tstzspan(datum_no, T_TBOOL,
      &seq->period, STEP);
    *count = 1;
    pfree(inter);
    return result;
  }
  if (stationary)
  {
    result = palloc(sizeof(TSequence *));
    result[0] = tsequence_from_base_tstzspan(datum_yes, T_TBOOL,
      &seq->period, STEP);
    *count = 1;
    pfree(inter);
    return result;
  }
  int npers;
  Span *periods = tpointseq_interperiods(seq, inter, &npers);
  pfree(inter);
  if (npers == 0)
  {
    result = palloc(sizeof(TSequence *));
    result[0] = tsequence_from_base_tstzspan(datum_no, T_TBOOL,
      &seq->period, STEP);
    *count = 1;
    return result;
  }

  SpanSet *ss;
  if (npers == 1)
    ss = minus_span_span(&seq->period, &periods[0]);
  else
  {
    /* It is necessary to sort the periods */
    SpanSet *ps1 = spanset_make_exp(periods, npers, npers, NORMALIZE, ORDER);
    ss = minus_span_spanset(&seq->period, ps1);
    pfree(ps1);
  }
  int nseqs = npers;
  if (ss)
    nseqs += ss->count;
  result = palloc(sizeof(TSequence *) * nseqs);
  for (int i = 0; i < npers; i++)
    result[i] = tsequence_from_base_tstzspan(datum_yes, T_TBOOL, &periods[i],
      STEP);
  if (ss)
  {
    for (int i = 0; i < ss->count; i++)
      result[i + npers] = tsequence_from_base_tstzspan(datum_no, T_TBOOL,
        SPANSET_SP_N(ss, i), STEP);
    tseqarr_sort(result, nseqs);
    pfree(ss);
  }
  *count = nseqs;
  pfree(periods);
  return result;
}

/**
 * @brief Return an array of temporal Boolean sequences that state whether a
 * temporal point sequence and a geometry intersect or are disjoint
 * @details The temporal point sequence has linear interpolation. This is an
 * iterator function. The function splits the temporal geo in an array of
 * fragments that are simple (that is, not self-intersecting) and loops for
 * each fragment
 * @param[in] seq Temporal point
 * @param[in] gs Geometry
 * @param[in] box Bounding box of the base value
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 * @param[in] func Spatial relationship function to be applied
 * @param[out] count Number of elements in the output array
 */
static TSequence **
tinterrel_tpointseq_linear_geo_iter(const TSequence *seq, const GSERIALIZED *gs,
  const STBox *box, bool tinter, datum_func2 func, int *count)
{
  assert(seq); assert(box); assert(count); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    TInstant *inst = tinterrel_tspatialinst_base(TSEQUENCE_INST_N(seq, 0),
      PointerGetDatum(gs), tinter, func);
    TSequence **result = palloc(sizeof(TSequence *));
    result[0] = tinstant_to_tsequence_free(inst, STEP);
    *count = 1;
    return result;
  }

  /* Split the temporal point in an array of non self-intersecting temporal
   * points */
  int nsimple;
  TSequence **simpleseqs = tpointseq_make_simple(seq, &nsimple);
  TSequence ***sequences = palloc(sizeof(TSequence *) * nsimple);
  /* palloc0 used to initialize the counters to 0 */
  int *countseqs = palloc0(sizeof(int) * nsimple);
  int totalcount = 0;
  for (int i = 0; i < nsimple; i++)
  {
    sequences[i] = tinterrel_tpointseq_simple_geo(simpleseqs[i], gs, box,
      tinter, &countseqs[i]);
    totalcount += countseqs[i];
    pfree(simpleseqs[i]);
  }
  pfree(simpleseqs);
  *count = totalcount;
  return tseqarr2_to_tseqarr(sequences, countseqs, nsimple, totalcount);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal point with
 * linear interpolation and a geometry intersect or are disjoint
 * @details The function splits the temporal point in an array of temporal
 * point sequences that are simple (that is, not self-intersecting) and loops
 * for each piece.
 * @param[in] seq Temporal point
 * @param[in] gs Geometry
 * @param[in] box Bounding box of the base value
 * @param[in] func Spatial relationship function to be applied
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 */
TSequenceSet *
tinterrel_tpointseq_linear_geo(const TSequence *seq, const GSERIALIZED *gs,
  const STBox *box, bool tinter, datum_func2 func)
{
  assert(seq); assert(box); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Split the temporal point in an array of non self-intersecting
   * temporal points */
  int count;
  TSequence **sequences = tinterrel_tpointseq_linear_geo_iter(seq, gs, box,
    tinter, func, &count);
  return tsequenceset_make_free(sequences, count, NORMALIZE);
}

/**
 * @brief Return a temporal Boolean that states whether a spatiotemporal
 * sequence set and a base value intersect or are disjoint
 * @param[in] ss Spatiotemporal value
 * @param[in] base Base value
 * @param[in] box Bounding box of the base value
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 * @param[in] func Spatial relationship function to be applied
 */
TSequenceSet *
tinterrel_tspatialseqset_base(const TSequenceSet *ss, Datum base,
  const STBox *box, bool tinter, datum_func2 func)
{
  /* Singleton sequence set */
  if (ss->count == 1)
  {
    if (MEOS_FLAGS_LINEAR_INTERP(ss->flags))
      return tinterrel_tpointseq_linear_geo(TSEQUENCESET_SEQ_N(ss, 0), 
        DatumGetGserializedP(base), box, tinter, func);
    TSequence *res = tinterrel_tspatialseq_discstep_base(
      TSEQUENCESET_SEQ_N(ss, 0), base, tinter, func);
    TSequenceSet *result = tsequence_as_tsequenceset(res);
    pfree(res);
    return result;
  }

  int totalcount;
  TSequence **allseqs;

  /* Linear interpolation */
  if (MEOS_FLAGS_LINEAR_INTERP(ss->flags))
  {
    TSequence ***sequences = palloc(sizeof(TSequence *) * ss->count);
    /* palloc0 used to initialize the counters to 0 */
    int *countseqs = palloc0(sizeof(int) * ss->count);
    totalcount = 0;
    for (int i = 0; i < ss->count; i++)
    {
      sequences[i] = tinterrel_tpointseq_linear_geo_iter(
        TSEQUENCESET_SEQ_N(ss, i), DatumGetGserializedP(base), box, tinter,
          func, &countseqs[i]);
      totalcount += countseqs[i];
    }
    allseqs = tseqarr2_to_tseqarr(sequences, countseqs, ss->count, totalcount);
  }
  else
  {
    allseqs = palloc(sizeof(TSequence *) * ss->count);
    for (int i = 0; i < ss->count; i++)
      allseqs[i] = tinterrel_tspatialseq_discstep_base(
        TSEQUENCESET_SEQ_N(ss, i), base, tinter, func);
    totalcount = ss->count;
  }
  return tsequenceset_make_free(allseqs, totalcount, NORMALIZE);
}

/**
 * @brief Return a temporal Boolean that states whether a spatialtemporal
 * value and a base value intersect or are disjoint
 * @param[in] temp Spatiotemporal value
 * @param[in] base Base value
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 * @param[in] func Spatial relationship function to be applied
 * @note The function assumes that all validity tests have been previously done
 */
Temporal *
tinterrel_tspatial_base(const Temporal *temp, Datum base, bool tinter,
  datum_func2 func)
{
  assert(temp); assert(DatumGetPointer(base));
  /* Bounding box test */
  MeosType basetype = temptype_basetype(temp->temptype);
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  /* Non-empty geometries have a bounding box */
  spatial_set_stbox(base, basetype, &box2);
  if (! overlaps_stbox_stbox(&box1, &box2))
    return tinter ?
      /* Computing intersection */
      temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp) :
      /* Computing disjoint */
      temporal_from_base_temp(BoolGetDatum(true), T_TBOOL, temp);

  Temporal *result = NULL;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tinterrel_tspatialinst_base((TInstant *) temp,
        base, tinter, func);
      break;
    case TSEQUENCE:
      result = MEOS_FLAGS_LINEAR_INTERP(temp->flags) ?
        (Temporal *) tinterrel_tpointseq_linear_geo((TSequence *) temp,
          DatumGetGserializedP(base), &box2, tinter, func) :
        (Temporal *) tinterrel_tspatialseq_discstep_base((TSequence *) temp,
          base, tinter, func);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tinterrel_tspatialseqset_base(
        (TSequenceSet *) temp, base, &box2, tinter, func);
  }
  return result;
}

/*****************************************************************************/

/**
 * @brief Return a temporal Boolean that states whether a temporal geo and a
 * geometry intersect or are disjoint
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 */
Temporal *
tinterrel_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, bool tinter)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_geo(temp, gs))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(! tinter), T_TBOOL, temp);

  /* Operands of different dimensions read the dimensions both have */
  const Temporal *t;
  const GSERIALIZED *g;
  void *flat = tgeo_geo_common_dims(temp, gs, &t, &g);
  if (! t || ! g)
    return NULL;
  if (flat)
  {
    Temporal *res = tinterrel_tgeo_geo(t, g, tinter);
    pfree(flat);
    return res;
  }

  /* tintersects is tdwithin with a zero distance and tdisjoint is its
   * negation (as in the static case, geo_intersects =
   * geo_dwithin(., ., 0.0)). For geodetic coordinates the planar
   * intersects below is not applicable; route through the
   * geodetic-capable tdwithin kernel. */
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
  {
    /* A temporal geography point meets a geography point exactly where it
     * equals it, an instant the temporal equality finds on the great circle,
     * whereas a distance of zero is a degenerate crossing of the geodetic
     * distance */
    Temporal *res = (tpoint_type(temp->temptype) &&
        gserialized_get_type(gs) == POINTTYPE) ?
      tcomp_temporal_base(temp, PointerGetDatum(gs), &datum2_eq) :
      tdwithin_tgeo_geo(temp, gs, 0.0, true);
    if (! res || tinter)
      return res;
    Temporal *result = tnot_tbool(res);
    pfree(res);
    return result;
  }

  /* In 3D, a point with linear interpolation intersects a geometry where it is
   * within a distance of zero of it. The operands both have Z here or neither
   * does */
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
      MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags))
  {
    Temporal *res = tpoint_linear_dwithin_geom3d(temp, gs, 0.0);
    if (! res || tinter)
      return res;
    Temporal *result = tnot_tbool(res);
    pfree(res);
    return result;
  }

  /* Native fast path for a temporal geometry point with linear interpolation
   * over a geometry the clip engine supports, avoiding the intersection of the
   * trajectory with the geometry (#geom_intersection2d) done by the general
   * path below. Instantaneous values and geometries with types the
   * clip does not handle fall through to the general path below. */
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT &&
      MEOS_FLAGS_GET_INTERP(temp->flags) == LINEAR)
  {
    LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
    if (! lwgeom)
      return NULL;
    bool supported = geom_meos_coverage(lwgeom) == 1;
    lwgeom_free(lwgeom);
    if (supported)
    {
      Temporal *res = tpoint_linear_inter_geom(temp, gs, false);
      if (tinter)
        return res;
      Temporal *result = tnot_tbool(res);
      pfree(res);
      return result;
    }
  }

  /* 3D only if both arguments are 3D */
  datum_func2 func = MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags) ?
      &datum_geom_intersects3d : &datum_geom_intersects2d;
  return tinterrel_tspatial_base(temp, PointerGetDatum(gs), tinter, func);
}

/*****************************************************************************
 * Relationships of a temporal point and a temporal geometry
 *****************************************************************************/

/**
 * @brief Return true if two temporal geos are a temporal point with linear
 * interpolation and a planar temporal geometry with step interpolation that
 * is not a point, in either order
 * @details The geometry keeps its value from one of its instants to the next
 * while the point moves, so the relationship changes at instants that
 * neither value holds, which the lifting of the two values, applied at their
 * instants, does not read
 * @param[in] temp1,temp2 Temporal geos
 */
bool
tgeo_tgeo_moving_point(const Temporal *temp1, const Temporal *temp2)
{
  assert(temp1); assert(temp2);
  if (MEOS_FLAGS_GET_GEODETIC(temp1->flags) ||
      MEOS_FLAGS_GET_GEODETIC(temp2->flags))
    return false;
  bool point1 = tpoint_type(temp1->temptype);
  bool point2 = tpoint_type(temp2->temptype);
  if (point1 == point2)
    return false;
  const Temporal *tpoint = point1 ? temp1 : temp2;
  const Temporal *tgeo = point1 ? temp2 : temp1;
  return MEOS_FLAGS_LINEAR_INTERP(tpoint->flags) &&
    MEOS_FLAGS_GET_INTERP(tgeo->flags) == STEP;
}

/**
 * @brief Return true if a geometry is one point, possibly repeated, which is
 * the only geometry a point contains or covers
 * @details The relate engine reads it (#relate_is_one_point): a point, a
 * multipoint, a curve whose vertices coincide, or a collection of these,
 * nested or holding empty members, all of whose points are one. A polygon
 * whose vertices coincide has no interior and is not one point. GEOS, which
 * PostGIS's ST_Contains reads, answers the same
 * @param[in] gs Geometry
 * @return 1 if the geometry is one point and 0 otherwise
 * @errval -1
 */
int
geo_is_one_point(const GSERIALIZED *gs)
{
  if (gserialized_is_empty(gs))
    return 0;
  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return -1;
  int result = relate_is_one_point(geom) ? 1 : 0;
  lwgeom_free(geom);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal point
 * contains, or covers, a geometry
 * @details A point contains and covers a geometry exactly where the geometry
 * is one point (#geo_is_one_point) and the point is at it, which is where the
 * point intersects it, and any other geometry nowhere
 * @param[in] tpoint Temporal point
 * @param[in] gs Geometry
 */
static Temporal *
tpoint_contains_geo(const Temporal *tpoint, const GSERIALIZED *gs)
{
  int one = geo_is_one_point(gs);
  if (one < 0)
    return NULL;
  return one ? tintersects_tgeo_geo(tpoint, gs) :
    tbool_from_base_temp(false, tpoint);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal point and a
 * geometry satisfy a spatial relationship
 * @param[in] tpoint Temporal point
 * @param[in] gs Geometry
 * @param[in] rel Relationship
 * @param[in] pointfirst True when the relationship is of the point and the
 * geometry in this order, false when it is of the geometry and the point
 */
static Temporal *
tpoint_geo_rel(const Temporal *tpoint, const GSERIALIZED *gs, tgeoRel rel,
  bool pointfirst)
{
  switch (rel)
  {
    case TGEOREL_INTERSECTS:
      return tintersects_tgeo_geo(tpoint, gs);
    case TGEOREL_DISJOINT:
      return tdisjoint_tgeo_geo(tpoint, gs);
    case TGEOREL_TOUCHES:
      return ttouches_tgeo_geo(tpoint, gs);
    default: /* TGEOREL_CONTAINS, TGEOREL_COVERS */
      if (! pointfirst)
        return (rel == TGEOREL_CONTAINS) ? tcontains_geo_tgeo(gs, tpoint) :
          tcovers_geo_tgeo(gs, tpoint);
      return tpoint_contains_geo(tpoint, gs);
  }
}

/**
 * @brief Return the subsequence made of the whole input segments of a
 * temporal sequence with linear interpolation that cover a span, from the
 * last instant at or before its lower bound to the first instant at or after
 * its upper bound, or NULL when these are the whole sequence
 * @details The subsequence interpolates no instant, so its segments are the
 * input segments of the sequence
 * @param[in] seq Temporal sequence
 * @param[in] s Span of timestamps
 */
static TSequence *
tlinearseq_cover_span(const TSequence *seq, const Span *s)
{
  TimestampTz lower = DatumGetTimestampTz(s->lower);
  TimestampTz upper = DatumGetTimestampTz(s->upper);
  int from = 0, to = seq->count - 1, first = 0, last = seq->count - 1;
  while (first <= last)
  {
    int middle = (first + last) / 2;
    if (TSEQUENCE_INST_N(seq, middle)->t <= lower)
    {
      from = middle;
      first = middle + 1;
    }
    else
      last = middle - 1;
  }
  first = 0; last = seq->count - 1;
  while (first <= last)
  {
    int middle = (first + last) / 2;
    if (TSEQUENCE_INST_N(seq, middle)->t >= upper)
    {
      to = middle;
      last = middle - 1;
    }
    else
      first = middle + 1;
  }
  if (from == 0 && to == seq->count - 1)
    return NULL;
  bool lower_inc = (from == 0) ? seq->period.lower_inc : true;
  bool upper_inc = (to == seq->count - 1) ? seq->period.upper_inc : true;
  if (from == to)
    lower_inc = upper_inc = true;
  return tsequence_subseq(seq, from, to, lower_inc, upper_inc);
}

/**
 * @brief Add to an array the relationship of the sequences of a temporal
 * point and a geometry on a stretch of time
 * @param[in] pseqs,npseqs Sequences of the temporal point
 * @param[in] gs Geometry, the value of the temporal geometry on the stretch
 * @param[in] s Stretch
 * @param[in] rel Relationship
 * @param[in] pointfirst True when the relationship is of the point first
 * @param[out] pieces Array of the pieces of the result
 * @param[in,out] npieces,maxpieces Number of pieces and size of the array
 */
static void
tpointseqs_geo_stretch(const TSequence **pseqs, int npseqs,
  const GSERIALIZED *gs, const Span *s, tgeoRel rel, bool pointfirst,
  Temporal ***pieces, int *npieces, int *maxpieces)
{
  for (int j = 0; j < npseqs; j++)
  {
    if (! overlaps_span_span(&pseqs[j]->period, s))
      continue;
    TSequence *cover = tlinearseq_cover_span(pseqs[j], s);
    Temporal *res = tpoint_geo_rel(cover ? (Temporal *) cover :
      (Temporal *) pseqs[j], gs, rel, pointfirst);
    if (cover)
      pfree(cover);
    if (! res)
      continue;
    Temporal *piece = temporal_restrict_tstzspan(res, s, REST_AT);
    pfree(res);
    if (! piece)
      continue;
    if (*npieces == *maxpieces)
    {
      *maxpieces *= 2;
      *pieces = repalloc(*pieces, sizeof(Temporal *) * (*maxpieces));
    }
    (*pieces)[(*npieces)++] = piece;
  }
  return;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal point with
 * linear interpolation and a temporal geometry with step interpolation
 * satisfy a spatial relationship
 * @details The temporal geometry keeps one value on each stretch from one of
 * its instants to the next. On each stretch, the relationship of the point
 * and that value is the relationship of a temporal point and a geometry,
 * computed on the whole input segments of the point that cover the stretch,
 * and the result is restricted to the stretch. The restriction cuts the time
 * axis of the temporal Boolean only, so no position of the point is
 * interpolated, and the instants where the relationship changes are those of
 * the relationship of a temporal point and a geometry.
 * @param[in] temp1,temp2 Temporal geos, one of them a temporal point and the
 * other a temporal geometry (#tgeo_tgeo_moving_point)
 * @param[in] rel Relationship of @p temp1 and @p temp2, in this order
 * @return NULL when the two values share no instant
 */
Temporal *
tspatialrel_tgeo_tpoint_stretch(const Temporal *temp1, const Temporal *temp2,
  tgeoRel rel)
{
  assert(tgeo_tgeo_moving_point(temp1, temp2));
  bool pointfirst = tpoint_type(temp1->temptype);
  const Temporal *tpoint = pointfirst ? temp1 : temp2;
  const Temporal *tgeo = pointfirst ? temp2 : temp1;
  int npseqs, ngseqs;
  const TSequence **pseqs = temporal_sequences_p(tpoint, &npseqs);
  const TSequence **gseqs = temporal_sequences_p(tgeo, &ngseqs);
  int npieces = 0, maxpieces = 16;
  Temporal **pieces = palloc(sizeof(Temporal *) * maxpieces);
  for (int i = 0; i < ngseqs; i++)
  {
    const TSequence *gseq = gseqs[i];
    for (int k = 0; k < gseq->count; k++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(gseq, k);
      Span s;
      if (! tsequence_step_inst_period(gseq, k, &s))
        continue;
      tpointseqs_geo_stretch(pseqs, npseqs,
        DatumGetGserializedP(tinstant_value_p(inst)), &s, rel, pointfirst,
        &pieces, &npieces, &maxpieces);
    }
  }
  pfree(pseqs); pfree(gseqs);
  Temporal *result = NULL;
  if (npieces > 0)
    result = temporal_merge_array(pieces, npieces);
  pfree_array((void **) pieces, npieces);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return a temporal Boolean that states whether two temporal geos
 * intersect or are disjoint
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] tinter True when computing tintersects, false for tdisjoint
 */
Temporal *
tinterrel_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2,
  bool tinter)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tspatial_tspatial(temp1, temp2))
    return NULL;
  /* Operands of different dimensions read the dimensions both have */
  if (tgeo_type_all(temp1->temptype) && tgeo_type_all(temp2->temptype))
  {
    const Temporal *t1, *t2;
    Temporal *flat = tgeo_tgeo_common_dims(temp1, temp2, &t1, &t2);
    if (! t1 || ! t2)
      return NULL;
    if (flat)
    {
      Temporal *res = tinterrel_tspatial_tspatial(t1, t2, tinter);
      pfree(flat);
      return res;
    }
  }
  /* Two temporal points intersect exactly where they are equal */
  if (tpoint_type(temp1->temptype) && tpoint_type(temp2->temptype))
    return tinter ?
      tcomp_temporal_temporal(temp1, temp2, &datum2_eq) :
      tcomp_temporal_temporal(temp1, temp2, &datum2_ne);
  /* A temporal point that moves against a temporal geometry is related to
   * each of its values on the stretch where the value holds */
  if (tgeo_tgeo_moving_point(temp1, temp2))
    return tspatialrel_tgeo_tpoint_stretch(temp1, temp2,
      tinter ? TGEOREL_INTERSECTS : TGEOREL_DISJOINT);
  /* The values of two temporal geometries or geographies are constant
   * between their instants, which have step or discrete interpolation, so
   * they intersect at an instant where their values intersect: in the plane,
   * by the intersection of the two geometries, and on the ellipsoid, where
   * the distance of the two geographies is zero */
  Temporal *res;
  if (MEOS_FLAGS_GET_GEODETIC(temp1->flags))
    res = tdwithin_tgeo_tgeo(temp1, temp2, 0.0, true);
  else
  {
    varfunc func = (MEOS_FLAGS_GET_Z(temp1->flags) &&
      MEOS_FLAGS_GET_Z(temp2->flags)) ?
      (varfunc) &datum_geom_intersects3d : (varfunc) &datum_geom_intersects2d;
    res = tspatialrel_tspatial_tspatial(temp1, temp2, NULL, func, 0,
      INVERT_NO);
  }
  if (! res || tinter)
    return res;
  Temporal *result = tnot_tbool(res);
  pfree(res);
  return result;
}

/*****************************************************************************
 * Generic temporal spatiotemporal relationship functions
 *****************************************************************************/

/**
 * @brief Generic spatiotemporal relationship for a spatiotemporal value and a
 * base value
 * @param[in] temp Spatiotemporal value
 * @param[in] base Base value
 * @param[in] param Parameters of the function, @p numparam of them
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] invert True if the arguments should be inverted
 * @errval NULL
 */
Temporal *
tspatialrel_tspatial_base(const Temporal *temp, Datum base,
  const Datum *param, varfunc func, int numparam, bool invert)
{
  assert(temp); assert(DatumGetPointer(base));
  assert(tspatial_type(temp->temptype));
  /* Fill the lifted structure */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = func;
  lfinfo.numparam = numparam;
  for (int i = 0; i < numparam; i++)
    lfinfo.param[i] = param[i];
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.argtype[1] = temptype_basetype(temp->temptype);
  lfinfo.restype = T_TBOOL;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  lfinfo.invert = invert;
  lfinfo.discont = lfinfo.reslinear; /* If linear interpolation */
  return tfunc_temporal_base(temp, base, &lfinfo);
}

/**
 * @brief Return a temporal Boolean that states whether a temporal geometry
 * and a geometry satisfy a spatial relationship
 * @details The temporal contains relationship for a temporal geometry and a
 * geometry is computed at each instant using the lifting infrastructure
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] func Spatial relationship function to apply
 * @param[in] invert True if the arguments should be inverted
 */
Temporal *
tspatialrel_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs,
 varfunc func, bool invert)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tspatial_geo(temp, gs) ||
      /* The validity function ensures that both have the same geodetic flag */
      ! ensure_not_geodetic_geo(gs) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);
  if (! invert && tpoint_type(temp->temptype))
    return tpoint_contains_geo(temp, gs);
  return tspatialrel_tspatial_base(temp, PointerGetDatum(gs),
    NULL, func, 0, invert);
}

/*****************************************************************************/

/**
 * @brief Generic spatiotemporal relationship for two temporal geometries
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] param Parameters of the function, @p numparam of them
 * @param[in] func Spatial relationship function to be applied
 * @param[in] numparam Number of parameters of the function
 * @param[in] invert True if the arguments should be inverted
 * @errval NULL
 */
Temporal *
tspatialrel_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2,
  const Datum *param, varfunc func, int numparam, bool invert)
{
  assert(temp1); assert(temp2); assert(tspatial_type(temp1->temptype));
  assert(tspatial_type(temp2->temptype));
  /* Fill the lifted structure */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = func;
  lfinfo.numparam = numparam;
  for (int i = 0; i < numparam; i++)
    lfinfo.param[i] = param[i];
  lfinfo.argtype[0] = lfinfo.argtype[1] = temp1->temptype;
  lfinfo.restype = T_TBOOL;
  lfinfo.invert = invert;
  lfinfo.discont = MEOS_FLAGS_LINEAR_INTERP(temp1->flags) ||
    MEOS_FLAGS_LINEAR_INTERP(temp2->flags);
  return tfunc_temporal_temporal(temp1, temp2, &lfinfo);
}

/**
 * @brief Return a temporal Boolean that states whether two temporal geometries
 * satisfy a spatial relationship
 * @param[in] temp1,temp2 Temporal geometries
 * @param[in] func Spatial relationship function
 * @param[in] rel Relationship that @p func computes, applied on the stretches
 * of a temporal point that moves against a temporal geometry
 */
Temporal *
tspatialrel_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2,
  varfunc func, tgeoRel rel)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tgeo_tgeo(temp1, temp2) ||
      /* The validity function ensures that both have the same geodetic flag */
      ! ensure_not_geodetic(temp1->flags) ||
      ! ensure_has_not_Z(temp1->temptype, temp1->flags) ||
      ! ensure_has_not_Z(temp2->temptype, temp2->flags))
    return NULL;
  if (tgeo_tgeo_moving_point(temp1, temp2))
    return tspatialrel_tgeo_tpoint_stretch(temp1, temp2, rel);
  /* A temporal point covers and contains another exactly where they are
   * equal */
  if ((rel == TGEOREL_COVERS || rel == TGEOREL_CONTAINS) &&
      tpoint_type(temp1->temptype) && tpoint_type(temp2->temptype))
    return tcomp_temporal_temporal(temp1, temp2, &datum2_eq);
  return tspatialrel_tspatial_tspatial(temp1, temp2, NULL, func, 0,
    INVERT_NO);
}

/*****************************************************************************
 * Temporal contains
 *****************************************************************************/

/**
 * @brief Return a temporal Boolean true on some periods of a temporal value
 * and false on the rest of its time (#tbool_value_on_tstzspanset); a
 * discrete value keeps its instants, true at those the periods hold
 * @param[in] temp Temporal value
 * @param[in] periods Periods, NULL where there is none
 */
static Temporal *
tbool_on_periods_temp(const Temporal *temp, const SpanSet *periods)
{
  if (temp->subtype != TINSTANT && ! MEOS_FLAGS_DISCRETE_INTERP(temp->flags))
    return tbool_value_on_tstzspanset(temp, periods, true);
  Temporal *at = periods ? temporal_at_tstzspanset(temp, periods) : NULL;
  Temporal *minus = periods ? temporal_minus_tstzspanset(temp, periods) :
    temporal_copy(temp);
  Temporal *t = at ? tbool_from_base_temp(true, at) : NULL;
  Temporal *f = minus ? tbool_from_base_temp(false, minus) : NULL;
  Temporal *result = (t && f) ? temporal_merge(t, f) :
    (t ? temporal_copy(t) : temporal_copy(f));
  if (t) pfree(t);
  if (f) pfree(f);
  if (at) pfree(at);
  if (minus) pfree(minus);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a polygonal geography
 * covers, contains or touches a temporal geography point, exactly on the
 * degrees
 * @details True on the periods of the relationship, dated as the restriction
 * of the point to the geography dates its crossings
 * (#tgeogpoint_geog_rel_periods), and false on the rest of its time
 * (#tbool_on_periods_temp)
 * @param[in] temp Temporal geography point
 * @param[in] gs Geography, not empty
 * @param[in] rel Relationship: #COVERS, #CONTAINS or #TOUCHES
 * @pre The arguments are valid
 */
static Temporal *
trelate_geog_tgeogpoint(const Temporal *temp, const GSERIALIZED *gs,
  spatialRel rel)
{
  int last_errno = meos_errno_reset();
  SpanSet *periods;
  if (! tgeogpoint_geog_rel_periods(temp, gs, rel, &periods))
    return lifting_result(NULL, last_errno);
  Temporal *result = tbool_on_periods_temp(temp, periods);
  if (periods)
    pfree(periods);
  return lifting_result(result, last_errno);
}

static Temporal *tpoint_boundary_geo(const Temporal *temp,
  const GSERIALIZED *gs);

/* The disjunction of two temporal Booleans, either of which may be NULL, and
 * which are freed */
static Temporal *
tor_tbool_free(Temporal *temp1, Temporal *temp2)
{
  if (! temp1 || ! temp2)
    return temp1 ? temp1 : temp2;
  Temporal *result = boolop_tbool_tbool(temp1, temp2, &datum_or);
  pfree(temp1); pfree(temp2);
  return result;
}

/**
 * @brief Return true if the position of a temporal point at a bound its
 * sequence excludes, which is one of those of a period, is in the interior of
 * a geometry
 * @details The bounds are told as the ever touches tells them
 * (#tpointseq_held_touches_geo)
 */
static bool
tpoint_excluded_bound_inside(const Temporal *temp, const GSERIALIZED *gs,
  const Span *s)
{
  int count = (temp->subtype == TSEQUENCE) ? 1 :
    ((const TSequenceSet *) temp)->count;
  for (int i = 0; i < count; i++)
  {
    const TSequence *seq = (temp->subtype == TSEQUENCE) ?
      (const TSequence *) temp :
      TSEQUENCESET_SEQ_N((const TSequenceSet *) temp, i);
    /* A sequence that holds no microsecond is read whole */
    if (! seq->period.lower_inc && ! seq->period.upper_inc &&
        seq->period.lower == s->lower && seq->period.upper == s->upper)
    {
      GSERIALIZED *traj = tpointseq_linear_trajectory(seq, UNARY_UNION_NO);
      bool result = geom_relate_pattern(gs, traj, "T********");
      pfree(traj);
      return result;
    }
    if ((! seq->period.lower_inc && seq->period.lower == s->lower &&
          geom_contains(gs, DatumGetGserializedP(
            tinstant_value_p(TSEQUENCE_INST_N(seq, 0))))) ||
        (! seq->period.upper_inc && seq->period.upper == s->upper &&
          geom_contains(gs, DatumGetGserializedP(
            tinstant_value_p(TSEQUENCE_INST_N(seq, seq->count - 1))))))
      return true;
  }
  return false;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal point is in
 * the interior of a geometry, from the ones that state whether it is on the
 * geometry, which is freed, and on its boundary, as #tor_tbool_free returns
 * the disjunction of two
 * @details Two microseconds next to each other at which the point is on the
 * boundary leave between them no instant at which it is in the interior,
 * whether it leaves the geometry there or runs along another part of it, and
 * so does one of them beside a bound its sequence excludes, unless the
 * position there is in the interior
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 * @param[in] inter,touch Temporal Booleans
 */
static Temporal *
tpoint_interior_free(const Temporal *temp, const GSERIALIZED *gs,
  Temporal *inter, const Temporal *touch)
{
  Temporal *off = tnot_tbool(touch);
  Temporal *result = boolop_tbool_tbool(inter, off, &datum_and);
  pfree(inter); pfree(off);
  if (temp->subtype == TINSTANT || ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return result;
  SpanSet *ss = tbool_when_true(result);
  if (! ss)
    return result;
  Span *spans = palloc(sizeof(Span) * ss->count);
  int count = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const Span *s = SPANSET_SP_N(ss, i);
    if (s->lower_inc || s->upper_inc || DatumGetTimestampTz(s->upper) -
          DatumGetTimestampTz(s->lower) > 1 ||
        tpoint_excluded_bound_inside(temp, gs, s))
      spans[count++] = *s;
  }
  if (count < ss->count)
  {
    SpanSet *kept = count ? spanset_make(spans, count) : NULL;
    pfree(result);
    result = tbool_value_on_tstzspanset(temp, kept, true);
    if (kept)
      pfree(kept);
  }
  pfree(spans); pfree(ss);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal point with
 * linear interpolation is on the boundary of a collection of lines and areas
 * @details As for the static relationships, a point in the interior of the
 * areas or of the lines is in that of the collection, and not on its boundary:
 * an end of a line within an area, a point at which a line crosses the
 * boundary of an area. The polygons enclosing no area of a multipolygon have
 * no interior, and are read with the boundary of its areas, as the point may
 * run from one to the other between two microseconds
 * @param[in] temp Temporal point
 * @param[in] strata,count The areas, and the lines the areas do not cover
 * @param[in] flat True where the lines are such polygons
 */
static Temporal *
tpoint_boundary_strata(const Temporal *temp, GSERIALIZED **strata, int count,
  bool flat)
{
  Temporal *bound = flat ?
    tpoint_linear_union_boundary(temp, strata[0], strata[1]) : NULL;
  Temporal *inner = NULL;
  count = flat ? 1 : count;
  for (int i = 0; i < count; i++)
  {
    Temporal *inter = tinterrel_tgeo_geo(temp, strata[i], TINTERSECTS);
    Temporal *touch = tpoint_boundary_geo(temp, strata[i]);
    if (touch && inter)
      inter = tpoint_interior_free(temp, strata[i], inter, touch);
    if (! flat)
      bound = tor_tbool_free(bound, touch);
    else if (touch)
      pfree(touch);
    inner = tor_tbool_free(inner, inter);
  }
  if (! bound || ! inner)
  {
    if (inner)
      pfree(inner);
    return bound;
  }
  Temporal *off = tnot_tbool(inner);
  Temporal *result = boolop_tbool_tbool(bound, off, &datum_and);
  pfree(bound); pfree(inner); pfree(off);
  return result;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal point is on
 * the boundary of a geometry, or NULL where that boundary, read as the one of
 * its members apart, is empty
 * @details The boundary of several areas is the one of their union, as for the
 * static relationships: an edge of an area within another one, or shared by
 * two on either side of it, is not on it. That of lines and areas is read from
 * the two apart (#tpoint_boundary_strata). A point that does not move between
 * its instants is read at each of them
 * @param[in] temp Temporal point
 * @param[in] gs Geometry
 */
static Temporal *
tpoint_boundary_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  if (temp->temptype == T_TGEOMPOINT &&
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return tspatialrel_tspatial_base(temp, PointerGetDatum(gs), NULL,
      (varfunc) &datum_geom_touches, 0, INVERT_NO);
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT)
  {
    GSERIALIZED *strata[2];
    if (geom_area_line_strata(gs, &strata[0], &strata[1]))
    {
      int count = strata[1] ? 2 : 1;
      Temporal *touch = tpoint_boundary_strata(temp, strata, count,
        gserialized_get_type(gs) != COLLECTIONTYPE);
      for (int i = 0; i < count; i++)
        pfree(strata[i]);
      return touch;
    }
    Temporal *res = tpoint_linear_union_boundary(temp, gs, NULL);
    if (res)
      return res;
  }
  Temporal *result = NULL;
  GSERIALIZED *gsbound = geom_boundary(gs);
  if (gsbound && ! gserialized_is_empty(gsbound))
    result = tinterrel_tgeo_geo(temp, gsbound, TINTERSECTS);
  if (gsbound)
    pfree(gsbound);
  return result;
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry contains a
 * temporal geometry
 * @details The temporal contains relationship is computed as follows:
 * - For temporal points
 * @code
 *     tcontains(geo, tpoint) = tintersects(geo, tpoint) &
 *     ~ tintersects(st_boundary(geo), tpoint)
 * @endcode
 *   where `&` and `~` are the temporal `and` and the temporal `not` operators.
 *   Notice that `tcontains(tpoint, geo)` is not defined, the `tintersects`
 *   function can be used instead.
 * - For temporal geometries, compute the relationship at each instant using
 *   the lifting infrastructure.
 * @param[in] gs Geometry
 * @param[in] temp Temporal geo
 * @csqlfn #Tcontains_geo_tgeo()
 */
Temporal *
tcontains_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tspatial_geo(temp, gs) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return NULL;
  /* A geography contains a temporal geography point exactly on the degrees */
  bool geog_point = MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
    tpoint_type(temp->temptype);
  if (! geog_point && ! ensure_not_geodetic_geo(gs))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);
  if (geog_point)
    return trelate_geog_tgeogpoint(temp, gs, CONTAINS);

  Temporal *result;
  /* Temporal point case */
  if (tpoint_type(temp->temptype))
  {
    /* A geometry contains a moving point when the point lies in the open
     * interior of the geometry, that is, it intersects the (closed) geometry
     * but not its boundary. Both intersections route through the native
     * arc-clip engine for a temporal geometry point with linear interpolation
     * over a clip-supported (possibly curved) geometry, and fall back to the
     * general path otherwise (see #tinterrel_tgeo_geo). */
    Temporal *inter = tinterrel_tgeo_geo(temp, gs, TINTERSECTS);
    if (! inter)
      return NULL;
    Temporal *touch = tpoint_boundary_geo(temp, gs);
    if (! touch)
      return inter;
    result = tpoint_interior_free(temp, gs, inter, touch);
    pfree(touch);
  }
  else
  /* Temporal geometry case */
  {
    result = tspatialrel_tspatial_base(temp, PointerGetDatum(gs), NULL,
      (varfunc) &datum_geom_contains, 0, INVERT);
  }
  return result;
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geometry
 * contains a geometry
 * @details The temporal contains relationship for a temporal geometry and a
 * geometry is computed at each instant using the lifting infrastructure
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tcontains_tgeo_geo()
 * @note A temporal point contains a geometry exactly where the geometry is
 * one point, possibly repeated, and the temporal point is at it
 */
Temporal *
tcontains_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tspatialrel_tgeo_geo(temp, gs, (varfunc) datum_geom_contains,
    INVERT_NO);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geometry
 * contains another one
 * @details The temporal contains relationship for two temporal geometries
 * is computed at each instant using the lifting infrastructure
 * @param[in] temp1,temp2 Temporal geometries
 * @note The function is not available for temporal points, the `tintersects`
 * function can be used instead.
 * @csqlfn #Tcontains_tgeo_tgeo()
 */
Temporal *
tcontains_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return tspatialrel_tgeo_tgeo(temp1, temp2, (varfunc) &datum_geom_contains,
    TGEOREL_CONTAINS);
}

/*****************************************************************************
 * Temporal covers
 *****************************************************************************/


/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry covers a
 * temporal geometry
 * @details The temporal covers relationship is computed as follows:
 * - For temporal points
 * @code
 *     tcovers(geo, tpoint) = tintersects(geo, tpoint)
 * @endcode
 *   since a geometry covers a point that lies in the closed geometry, that is,
 *   in its interior together with its boundary. Notice that
 *   `tcovers(tpoint, geo)` is not defined, the `tintersects` function can be
 *   used instead.
 * - For temporal geometries, compute the relationship at each instant using
 *   the lifting infrastructure.
 * @param[in] gs Geometry
 * @param[in] temp Temporal geo
 * @csqlfn #Tcovers_geo_tgeo()
 */
Temporal *
tcovers_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tspatial_geo(temp, gs) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  /* A geography covers a temporal geography point exactly on the degrees */
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
    return trelate_geog_tgeogpoint(temp, gs, COVERS);

  /* Temporal point case: a geometry covers a moving point when the point lies
   * in the closed geometry (interior together with boundary), which is exactly
   * the temporal intersects relationship. This routes through the native
   * arc-clip engine for a temporal geometry point with linear interpolation
   * over a clip-supported (possibly curved) geometry, and falls back to the
   * general path otherwise (see #tinterrel_tgeo_geo), keeping `tCovers`
   * consistent with `tIntersects` and `~ tDisjoint`. */
  if (tpoint_type(temp->temptype))
    return tinterrel_tgeo_geo(temp, gs, TINTERSECTS);
  return tspatialrel_tgeo_geo(temp, gs, (varfunc) datum_geom_covers,
    INVERT);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geometry
 * covers a geometry
 * @details The temporal covers relationship for a temporal geometry and a
 * geometry is computed at each instant using the lifting infrastructure
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tcovers_tgeo_geo()
 * @note A temporal point covers a geometry exactly where the geometry is
 * one point, possibly repeated, and the temporal point is at it
 */
Temporal *
tcovers_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tspatialrel_tgeo_geo(temp, gs, (varfunc) datum_geom_covers,
    INVERT_NO);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a spatiotemporal value
 * covers another one
 * @details The temporal covers relationship for two temporal geometries
 * is computed at each instant using the lifting infrastructure
 * @param[in] temp1,temp2 Temporal geometries
 * @note The function is not available for temporal points, the `tintersects`
 * function can be used instead.
 * @csqlfn #Tcovers_tgeo_tgeo()
 */
Temporal *
tcovers_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return tspatialrel_tgeo_tgeo(temp1, temp2, (varfunc) &datum_geom_covers,
    TGEOREL_COVERS);
}

/*****************************************************************************
 * Temporal disjoint
 *****************************************************************************/

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geo and a
 * geometry are disjoint
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tdisjoint_geo_tgeo()
 */
Temporal *
tdisjoint_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return tinterrel_tgeo_geo(temp, gs, TDISJOINT);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geo and a
 * geometry are disjoint
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tdisjoint_tgeo_geo()
 */
Temporal *
tdisjoint_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tinterrel_tgeo_geo(temp, gs, TDISJOINT);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether two temporal geos are
 * disjoint
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Tdisjoint_tgeo_tgeo()
 */
Temporal *
tdisjoint_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return tinterrel_tspatial_tspatial(temp1, temp2, TDISJOINT);
}

/*****************************************************************************
 * Temporal intersects
 *****************************************************************************/

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geo and a
 * geometry intersect
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tintersects_tgeo_geo()
 */
Temporal *
tintersects_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  return tinterrel_tgeo_geo(temp, gs, TINTERSECTS);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geo and a
 * geometry intersect
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tintersects_geo_tgeo()
 */
Temporal *
tintersects_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return tinterrel_tgeo_geo(temp, gs, TINTERSECTS);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether two temporal geos
 * intersect
 * @param[in] temp1,temp2 Temporal geos
 * @csqlfn #Tintersects_tgeo_tgeo()
 */
Temporal *
tintersects_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return tinterrel_tspatial_tspatial(temp1, temp2, TINTERSECTS);
}

/*****************************************************************************
 * Temporal touches
 *****************************************************************************/

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geo touches
 * a geometry
 * @details The temporal touches relationship is computed as follows:
 * - For temporal points
 *     ttouches(tpoint, geo) = tintersects(tpoint, st_boundary(geo))
 * - For temporal geometries, compute the relationship at each instant using
 *   the lifting infrastructure
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Ttouches_tgeo_geo()
 * @note The function does not support 3D since the PostGIS function
 * `ST_Touches` only supports 2D; a geography and a temporal geography point
 * are answered exactly on the degrees
 */
Temporal *
ttouches_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  VALIDATE_TSPATIAL(temp, NULL); VALIDATE_NOT_NULL(gs, NULL);
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tspatial_geo(temp, gs) || ! ensure_has_not_Z_geo(gs) ||
      ! ensure_has_not_Z(temp->temptype, temp->flags))
    return NULL;
  /* The validity function ensures that both have the same geodetic flag; a
   * geography touches a temporal geography point exactly on the degrees */
  bool geog_point = MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
    tpoint_type(temp->temptype);
  if (! geog_point && ! ensure_not_geodetic_geo(gs))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);
  if (geog_point)
    return trelate_geog_tgeogpoint(temp, gs, TOUCHES);

  Temporal *result;
  /* Temporal point case */
  if (tpoint_type(temp->temptype))
  {
    /* A moving point touches a geometry when the point lies on the boundary of
     * the geometry. The boundary intersection routes through the native
     * arc-clip engine for a temporal geometry point with linear interpolation
     * over a clip-supported (possibly curved) boundary, and falls back to the
     * general path otherwise (see #tinterrel_tgeo_geo). When the geometry has
     * an empty boundary (a point or multipoint) the result is false. */
    result = tpoint_boundary_geo(temp, gs);
    if (! result)
      result = temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);
  }
  /* Temporal geometry, temporal cbuffer case */
  else
  {
    result = tspatialrel_tspatial_base(temp, PointerGetDatum(gs), NULL,
      (varfunc) &datum_geom_touches, 0, INVERT_NO);
  }
  return result;
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a geometry touches
 * a temporal geo
 * @details The temporal touches relationship is computed as follows:
 * - For temporal points
 *     ttouches(tpoint, geo) = tintersects(tpoint, st_boundary(geo))
 * - For temporal geometries, compute the relationship at each instant using
 *   the lifting infrastructure
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Ttouches_geo_tgeo()
 * @note The function does not support 3D since the PostGIS function
 * `ST_Touches` only supports 2D; a geography and a temporal geography point
 * are answered exactly on the degrees
 */
Temporal *
ttouches_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp)
{
  return ttouches_tgeo_geo(temp, gs);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geometry
 * touches another one
 * @details The temporal `touches` relationship for two temporal geometries is
 * computed at each instant using the lifting infrastructure
 * @param[in] temp1,temp2 Temporal geo
 * @csqlfn #Ttouches_tgeo_tgeo()
 * @note The function does not support 3D or geographies since the PostGIS
 * function `ST_Touches` only supports 2D geometries.
 * @note The function is not defined for temporal points
 */
Temporal *
ttouches_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2)
{
  return tspatialrel_tgeo_tgeo(temp1, temp2, (varfunc) &datum_geom_touches,
    TGEOREL_TOUCHES);
}

/*****************************************************************************
 * Functions to compute the tdwithin relationship between temporal point
 * sequences. This requires to determine the instants t1 and t2 at which two
 * temporal sequences have a distance d between each other. This amounts to
 * solve the equation
 *     distance(seg1(t), seg2(t)) = d
 * The function assumes that the two segments are synchronized,
 * that they are not instants, and that they are not both constant.
 *
 * Possible cases
 *
 * Parallel (a == 0) within distance

  SELECT tdwithin(
  tgeompoint '[POINT(0 1)@2000-01-01, POINT(1 2)@2000-01-02]',
  tgeompoint '[POINT(0 0)@2000-01-01, POINT(1 1)@2000-01-02]', 1)
  -- "{[t@2000-01-01, t@2000-01-02]}"

 * Parallel (a == 0) but not within distance

  SELECT tdwithin(
  tgeompoint '[POINT(0 2)@2000-01-01, POINT(1 3)@2000-01-02]',
  tgeompoint '[POINT(0 0)@2000-01-01, POINT(1 1)@2000-01-02]', 1)
  -- "{[f@2000-01-01, f@2000-01-02]}"

 * No solution (root < 0)

  SELECT tdwithin(
  tgeompoint '[POINT(2 3)@2000-01-01, POINT(3 4)@2000-01-03]',
  tgeompoint '[POINT(4 4)@2000-01-01, POINT(6 2)@2000-01-03]', 1)
  -- "{[f@2000-01-01, f@2000-01-03]}"

 * One solution (root == 0)
   - solution within segment

  SELECT tdwithin(
  tgeompoint '[POINT(2 2)@2000-01-01, POINT(1 1)@2000-01-03]',
  tgeompoint '[POINT(3 1)@2000-01-01, POINT(2 2)@2000-01-03]', 1)
  -- "{[f@2000-01-01, t@2000-01-02], (f@2000-01-02, f@2000-01-03]}"

   - solution outside to segment

  SELECT tdwithin(
  tgeompoint '[POINT(3 3)@2000-01-01, POINT(2 2)@2000-01-03]',
  tgeompoint '[POINT(4 0)@2000-01-01, POINT(3 1)@2000-01-03]', 1)
  -- "{[f@2000-01-01, f@2000-01-03]}"

 * Two solutions (root > 0)
 - segments contains solution period

  SELECT tdwithin(
  tgeompoint '[POINT(1 1)@2000-01-01, POINT(5 5)@2000-01-05]',
  tgeompoint '[POINT(1 3)@2000-01-01, POINT(5 3)@2000-01-05]', 1)
  -- "{[f@2000-01-01, t@2000-01-02, t@2000-01-04], (f@2000-01-04, f@2000-01-05]}"

  - solution period contains segment

  SELECT tdwithin(
  tgeompoint '[POINT(2.5 2.5)@2000-01-02 12:00, POINT(3.5 3.5)@2000-01-05 12:00]',
  tgeompoint '[POINT(2.5 3.0)@2000-01-02 12:00, POINT(3.5 3.0)@2000-01-03 12:00]', 1)
  -- "{[t@2000-01-02 12:00:00+00, t@2000-01-03 12:00:00+00]}"

  - solution period overlaps to the left segment

  SELECT tdwithin(
  tgeompoint '[POINT(3 3)@2000-01-03, POINT(5 5)@2000-01-05]',
  tgeompoint '[POINT(3 3)@2000-01-03, POINT(5 3)@2000-01-05]', 1)
  -- "{[t@2000-01-03, f@2000-01-04, f@2000-01-05]}"

  - solution period overlaps to the right segment

  SELECT tdwithin(
  tgeompoint '[POINT(1 1)@2000-01-01, POINT(3 3)@2000-01-03]',
  tgeompoint '[POINT(1 3)@2000-01-01, POINT(3 3)@2000-01-03]', 1)
  -- "{[f@2000-01-01, t@2000-01-02, t@2000-01-03]}"

  - solution period intersects at an instant with the segment

  SELECT tdwithin(
  tgeompoint '[POINT(4 4)@2000-01-04, POINT(5 5)@2000-01-05]',
  tgeompoint '[POINT(4 3)@2000-01-04, POINT(5 3)@2000-01-05]', 1)
  -- "{[t@2000-01-04], (f@2000-01-04, f@2000-01-05]}"

 *****************************************************************************/

/**
 * @brief State of a walk emitting the sequences of a tdwithin result
 * @details Consecutive segments of a lifted walk mostly take the same value,
 * and the constant sequences they yield are joined again by the @p NORMALIZE
 * the sequence set is built with. The walk therefore HOLDS a constant
 * sequence instead of emitting it, and extends it while the segments keep the
 * value, so it allocates one sequence per run of equal value rather than one
 * per segment.
 *
 * Holding changes no answer: a run is extended only where
 * #tsequence_join_test joins, that is where the held sequence and the next
 * one are adjacent and take the same value, and the sequence set is still
 * built with @p NORMALIZE, which joins whatever the walk leaves unjoined. A
 * held sequence also states step interpolation validly whatever its bounds,
 * its two instants taking the same value.
 */
typedef struct
{
  TSequence **result;  /**< Array the emitted sequences are stored in */
  int nseqs;           /**< Number of sequences emitted so far */
  TInstant **instants; /**< Scratch instants an emission is built from */
  bool held;           /**< True when a constant sequence is held */
  Datum value;         /**< Value the held sequence takes */
  TimestampTz lower;   /**< Start of the held sequence */
  TimestampTz upper;   /**< End of the held sequence */
  bool lower_inc;      /**< Whether the held sequence contains its start */
  bool upper_inc;      /**< Whether the held sequence contains its end */
} TDwithinRun;

/**
 * @brief Emit the constant sequence a walk holds, where it holds one
 */
static void
tdwithin_run_flush(TDwithinRun *run)
{
  if (! run->held)
    return;
  tinstant_set(run->instants[0], run->value, run->lower);
  /* A held instant, the touch of a distance at a single instant, is a
   * sequence of one instant */
  int ninsts = 1;
  if (run->upper != run->lower)
    tinstant_set(run->instants[ninsts++], run->value, run->upper);
  run->result[run->nseqs++] = tsequence_make_exp1(run->instants, ninsts,
    ninsts, run->lower_inc, run->upper_inc, STEP, NORMALIZE_NO, NULL);
  run->held = false;
  return;
}

/**
 * @brief Add to a walk the constant sequence a segment yields
 * @details The sequence extends the held one where the two are adjacent and
 * take the same value, which is where #tsequence_join_test joins them
 */
static void
tdwithin_run_add(TDwithinRun *run, Datum value, TimestampTz lower,
  TimestampTz upper, bool lower_inc, bool upper_inc)
{
  if (run->held && run->upper == lower &&
      (run->upper_inc || lower_inc) && datum_eq(run->value, value, T_BOOL))
  {
    run->upper = upper;
    run->upper_inc = upper_inc;
    return;
  }
  tdwithin_run_flush(run);
  run->held = true;
  run->value = value;
  run->lower = lower;
  run->upper = upper;
  run->lower_inc = lower_inc;
  run->upper_inc = upper_inc;
  return;
}

/**
 * @brief Set the values at the bounds of the period a turning point function
 * returns for a segment, true at a bound at an end of the segment
 * @details A bound strictly inside the segment takes the value the value
 * function of the lift states for it (#tcbuffersegm_tdwithin_at); without one,
 * every bound is within the distance
 */
static void
tdwithin_bounds_in(const LiftedFunctionInfo *lfinfo, int solutions,
  Datum start1, Datum end1, Datum start2, Datum end2, TimestampTz lower,
  TimestampTz upper, TimestampTz t1, TimestampTz t2, bool *in1, bool *in2)
{
  *in1 = *in2 = true;
  if (solutions == 0 || ! lfinfo->tpfn_temp_at)
    return;
  if (t1 > lower && t1 < upper)
    *in1 = lfinfo->tpfn_temp_at(start1, end1, start2, end2,
      lfinfo->param[0], lower, upper, t1);
  if (t2 == t1)
    *in2 = *in1;
  else if (t2 > lower && t2 < upper)
    *in2 = lfinfo->tpfn_temp_at(start1, end1, start2, end2,
      lfinfo->param[0], lower, upper, t2);
  return;
}

/**
 * @brief Add to a walk the result of the tdwithin function of a segment from
 * the solutions of the quadratic equation found previously
 * @details The interval of the segment during which the values are within the
 * distance is [@p t1, @p t2], its enter and exit instants, equal for a touch at
 * one instant; @p solutions is 0 when there is none, 1 for a touch and 2
 * otherwise. @p in1 and @p in2 are the values at its bounds where these lie
 * strictly inside the segment, as the value function of the
 * turning point function states them (#tcbuffersegm_tdwithin_at), true at an
 * end of the segment; a bound at which the values are not within the distance
 * is excluded from the run of true values and added to the neighbouring run
 * of false ones, each run extended as #tdwithin_run_add extends it
 */
static void
tdwithin_add_solutions_run(int solutions, TimestampTz lower,
  TimestampTz upper, bool lower_inc, bool upper_inc, bool upper_inc1,
  TimestampTz t1, TimestampTz t2, bool in1, bool in2, TDwithinRun *run)
{
  assert(solutions >= 0 && solutions <= 2);
  const Datum datum_true = BoolGetDatum(true);
  const Datum datum_false = BoolGetDatum(false);
  /* <  F  > */
  if (solutions == 0 ||
  (solutions == 1 && ((t1 == lower && ! lower_inc) ||
    (t1 == upper && ! upper_inc))) ||
  (t1 == t2 && ! in1))
    tdwithin_run_add(run, datum_false, lower, upper, lower_inc, upper_inc1);
  /*
   * A bound strictly inside the segment dated before the values come within
   * the distance, or after they leave it, is an instant at which they are not
   * within, and the run of true values excludes it:
   *  (  F  ](  T  ](  F  )
   */
  else if (! in1 || ! in2)
  {
    if (t1 != lower)
      tdwithin_run_add(run, datum_false, lower, t1, lower_inc, ! in1);
    tdwithin_run_add(run, datum_true, t1, t2,
      (t1 == lower) ? lower_inc : in1, (t2 == upper) ? upper_inc1 : in2);
    if (t2 != upper)
      tdwithin_run_add(run, datum_false, t2, upper, ! in2, upper_inc1);
  }
  /*
   *  <  T  >               2 solutions, lower == t1, upper == t2
   *  [T](  F  )            1 solution, lower == t1 (t1 == t2)
   *  [T  T](  F  )         2 solutions, lower == t1, upper != t2
   *  (  F  )[T]            1 solution && upper == t1, (t1 == t2)
   *  (  F  )[T](  F  )     1 solution, lower != t1 (t1 == t2)
   *  (  F  )[T  T]         2 solutions, lower != t1, upper == t2
   *  (  F  )[T  T](  F  )  2 solutions, lower != t1, upper != t2
   */
  else
  {
    /* The scratch instants a held sequence is emitted from are the ones this
     * branch overwrites, so the walk emits before writing them */
    tdwithin_run_flush(run);
    int ninsts = 0;
    if (t1 != lower)
      tinstant_set(run->instants[ninsts++], datum_false, lower);
    tinstant_set(run->instants[ninsts++], datum_true, t1);
    if (solutions == 2 && t1 != t2)
      tinstant_set(run->instants[ninsts++], datum_true, t2);
    run->result[run->nseqs++] = tsequence_make_exp1(run->instants, ninsts,
      ninsts, lower_inc, (t2 != upper) ? true : upper_inc1, STEP,
      NORMALIZE_NO, NULL);
    if (t2 != upper)
      tdwithin_run_add(run, datum_false, t2, upper, false, upper_inc1);
  }
  return;
}

/**
 * @brief Set in @p result the value of the within relationship of the
 * values @p v1 and @p v2 at an instant, @p ctx being what the surface reads
 * (#tdwithin_loop)
 * @return False where it is not decided, an error raised
 */
typedef bool (*TDwithinInstFn)(void *ctx, Datum v1, Datum v2,
  Datum *result);

/**
 * @brief Add to a run the result of a segment from the values @p sv1,
 * @p ev1 and @p sv2, @p ev2 at its ends, a value with step interpolation
 * holding its start value until the end of the segment
 * @return False where it is not decided, an error raised
 */
typedef bool (*TDwithinSegmFn)(void *ctx, Datum sv1, Datum ev1,
  Datum sv2, Datum ev2, bool linear1, bool linear2, TimestampTz lower,
  TimestampTz upper, bool lower_inc, bool upper_inc, TDwithinRun *run);

/**
 * @brief Add to a run the result of a sequence against a synchronized
 * sequence @p seq2 or, where it is NULL, against the base @p base standing
 * still, its segments read in turn by @p segm and a sequence of one
 * instant by @p inst (#tdwithin_loop)
 * @return False where a value or a segment is not decided
 */
static pg_attribute_always_inline bool
tdwithin_seq_run(TDwithinInstFn inst, TDwithinSegmFn segm, void *ctx,
  const TSequence *seq1,
  const TSequence *seq2, Datum base, TDwithinRun *run)
{
  const TInstant *start1 = TSEQUENCE_INST_N(seq1, 0);
  Datum sv1 = tinstant_value_p(start1);
  Datum sv2 = seq2 ? tinstant_value_p(TSEQUENCE_INST_N(seq2, 0)) : base;
  if (seq1->count == 1)
  {
    Datum value;
    if (! inst(ctx, sv1, sv2, &value))
      return false;
    tdwithin_run_add(run, value, start1->t, start1->t, true, true);
    tdwithin_run_flush(run);
    return true;
  }
  bool linear1 = MEOS_FLAGS_LINEAR_INTERP(seq1->flags);
  bool linear2 = ! seq2 || MEOS_FLAGS_LINEAR_INTERP(seq2->flags);
  TimestampTz lower = start1->t;
  bool lower_inc = seq1->period.lower_inc;
  for (int i = 1; i < seq1->count; i++)
  {
    const TInstant *end1 = TSEQUENCE_INST_N(seq1, i);
    Datum ev1 = tinstant_value_p(end1);
    Datum ev2 = seq2 ? tinstant_value_p(TSEQUENCE_INST_N(seq2, i)) : base;
    bool upper_inc = (i == seq1->count - 1) ? seq1->period.upper_inc : false;
    if (! segm(ctx, sv1, ev1, sv2, ev2, linear1, linear2, lower, end1->t,
        lower_inc, upper_inc, run))
      return false;
    sv1 = ev1;
    sv2 = ev2;
    lower = end1->t;
    lower_inc = true;
  }
  /* Two sequences of a sequence set are never joined */
  tdwithin_run_flush(run);
  return true;
}

/**
 * @brief Return the result of the within loop of a temporal sequence or
 * sequence set against a synchronized one @p temp2 or, where it is NULL,
 * against the base @p base (#tdwithin_seq_run)
 * @return NULL where a value or a segment is not decided
 * @note Inlined, so that each surface calls its instant @p inst and its
 * segment @p segm directly, a segment adding at most @p pieces sequences of
 * at most @p ninstants instants, 2 or 3
 */
static pg_attribute_always_inline Temporal *
tdwithin_loop(TDwithinInstFn inst, TDwithinSegmFn segm, int pieces,
  int ninstants, void *ctx, const Temporal *temp1,
  const Temporal *temp2, Datum base)
{
  assert(temp1->subtype == TSEQUENCE || temp1->subtype == TSEQUENCESET);
  int nseqs = (temp1->subtype == TSEQUENCE) ? 1 :
    ((const TSequenceSet *) temp1)->count;
  int totalcount = (temp1->subtype == TSEQUENCE) ?
    ((const TSequence *) temp1)->count :
    ((const TSequenceSet *) temp1)->totalcount;
  /* Room for the pieces of every segment, so that no sequence of the value
   * grows the array */
  TSequence **sequences = palloc(sizeof(TSequence *) *
    (totalcount * pieces + 4));
  /* The run emits a sequence of one or two instants (#tdwithin_run_flush),
   * the planar segment one of three (#tdwithin_add_solutions_run) */
  TInstant *instants[3];
  instants[0] = tinstant_make(BoolGetDatum(true), T_TBOOL,
    temporal_start_timestamptz(temp1));
  for (int i = 1; i < ninstants; i++)
    instants[i] = tinstant_copy(instants[0]);
  TDwithinRun run = { .result = sequences, .nseqs = 0, .instants = instants,
    .held = false };
  bool ok = true;
  for (int j = 0; j < nseqs && ok; j++)
  {
    const TSequence *seq1 = (temp1->subtype == TSEQUENCE) ?
      (const TSequence *) temp1 : TSEQUENCESET_SEQ_N((TSequenceSet *) temp1, j);
    const TSequence *seq2 = ! temp2 ? NULL : (temp2->subtype == TSEQUENCE) ?
      (const TSequence *) temp2 : TSEQUENCESET_SEQ_N((TSequenceSet *) temp2, j);
    ok = tdwithin_seq_run(inst, segm, ctx, seq1, seq2, base, &run);
  }
  for (int i = 0; i < ninstants; i++)
    pfree(instants[i]);
  if (! ok)
  {
    pfree_array((void **) run.result, run.nseqs);
    return NULL;
  }
  return (Temporal *) tsequenceset_make_free(run.result, run.nseqs,
    NORMALIZE);
}

/* What the planar segment and instant of the within loop read: the lifted
 * function, its turning point function and the base type of the values */
typedef struct
{
  LiftedFunctionInfo *lfinfo;  /**< Function and its parameters */
  tpfunc_temp tpfn;            /**< Turning point function */
  MeosType basetype;           /**< Base type of the values */
} TDwithinPlanar;

/* The value of the lifted function at an instant (#TDwithinInstFn) */
static bool
/* cppcheck-suppress constParameterCallback */
tdwithin_planar_inst(void *ctx, Datum v1, Datum v2,
  Datum *result)
{
  const TDwithinPlanar *pl = (const TDwithinPlanar *) ctx;
  *result = tfunc_base_base(v1, v2, pl->lfinfo);
  return true;
}

/**
 * @brief Add to a run the result of a segment from the interval during which
 * the values are within the distance, one at most, a touch at one instant
 * being the interval of that instant (#TDwithinSegmFn)
 * @details A segment whose two values stand still takes the value at its
 * start throughout; otherwise the turning point function finds the
 * interval, and the end instant of a segment one of whose values is a step
 * takes the value of the end values, which the step reaches only there
 */
static pg_attribute_always_inline bool
tdwithin_planar_segm(void *ctx, Datum sv1, Datum ev1,
  Datum sv2, Datum ev2, bool linear1, bool linear2, TimestampTz lower,
  TimestampTz upper, bool lower_inc, bool upper_inc, TDwithinRun *run)
{
  const TDwithinPlanar *pl = (const TDwithinPlanar *) ctx;
  LiftedFunctionInfo *lfinfo = pl->lfinfo;
  if (datum_eq(sv1, ev1, pl->basetype) && datum_eq(sv2, ev2, pl->basetype))
  {
    Datum value;
    tdwithin_planar_inst(ctx, sv1, sv2, &value);
    tdwithin_run_add(run, value, lower, upper, lower_inc, upper_inc);
    return true;
  }
  TimestampTz tps[2] = {0, 0};
  Datum sev1 = linear1 ? ev1 : sv1;
  Datum sev2 = linear2 ? ev2 : sv2;
  int solutions = pl->tpfn(sv1, sev1, sv2, sev2, lfinfo->param[0], lower,
    upper, tps, NULL, 2);
  assert(solutions <= 2);
  if (solutions == 1)
    tps[1] = tps[0];
  bool upper_inc1 = linear1 && linear2 && upper_inc;
  bool in1 = true, in2 = true;
  tdwithin_bounds_in(lfinfo, solutions, sv1, sev1, sv2, sev2, lower, upper,
    tps[0], tps[1], &in1, &in2);
  tdwithin_add_solutions_run(solutions, lower, upper, lower_inc, upper_inc,
    upper_inc1, tps[0], tps[1], in1, in2, run);
  if (upper_inc && (! linear1 || ! linear2))
  {
    Datum value;
    tdwithin_planar_inst(ctx, ev1, ev2, &value);
    tdwithin_run_flush(run);
    tinstant_set(run->instants[0], value, upper);
    run->result[run->nseqs++] = tinstant_as_tsequence(run->instants[0], STEP);
  }
  return true;
}

/**
 * @brief Return the temporal dwithin relationship of a temporal sequence or
 * sequence set, one of whose values at least has linear interpolation,
 * against a synchronized one @p temp2 or, where it is NULL, against the base
 * @p base, from the turning point function @p tpfn of a segment
 * (#tdwithin_planar_segm)
 */
static Temporal *
tdwithin_planar(const Temporal *temp1, const Temporal *temp2, Datum base,
  LiftedFunctionInfo *lfinfo, tpfunc_temp tpfn)
{
  TDwithinPlanar pl = { lfinfo, tpfn, temptype_basetype(temp1->temptype) };
  /* A segment adds three sequences at most, and an instant at its end */
  return tdwithin_loop(&tdwithin_planar_inst, &tdwithin_planar_segm, 4, 3,
    &pl, temp1, temp2, base);
}

/*****************************************************************************/

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a spatiotemporal value
 * and a base value are within a distance
 * @param[in] temp Spatiotemporal value
 * @param[in] base Base value
 * @param[in] lfinfo Function to be applied and its parameters, the distance
 * first
 * @param[in] tpfn Turning point function to be applied
 * @csqlfn #Tdwithin_tgeo_geo(), #Tdwithin_tcbuffer_cbuffer(), ...
 * @note The function assumes that all validity tests have been previously done
 */
Temporal *
tdwithin_tspatial_spatial(const Temporal *temp, Datum base,
  LiftedFunctionInfo *lfinfo, tpfunc_temp tpfn)
{
  assert(temp); assert(DatumGetPointer(base));
  Temporal *result;
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
    {
      Datum value = tinstant_value_p((TInstant *) temp);
      result = (Temporal *) tinstant_make(tfunc_base_base(value, base,
        lfinfo), T_TBOOL, ((TInstant *) temp)->t);
      break;
    }
    case TSEQUENCE:
    {
      if (MEOS_FLAGS_LINEAR_INTERP(temp->flags))
        result = tdwithin_planar(temp, NULL, base, lfinfo, tpfn);
      else
      {
        result = tspatialrel_tspatial_base(temp, base, lfinfo->param,
          lfinfo->func, lfinfo->numparam, INVERT_NO);
      }
      break;
    }
    default: /* TSEQUENCESET */
      if (MEOS_FLAGS_LINEAR_INTERP(temp->flags))
        result = tdwithin_planar(temp, NULL, base, lfinfo, tpfn);
      else
      {
        result = tspatialrel_tspatial_base(temp, base, lfinfo->param,
          lfinfo->func, lfinfo->numparam, INVERT_NO);
      }
  }
  return result;
}

/*****************************************************************************
 * Temporal dwithin of temporal geography points
 *****************************************************************************/

/**
 * @brief Maximum number of crossings of a distance that the geodetic distance
 * of two geography point segments may have in one segment
 */
#define GEOG_DWITHIN_MAXCROSS 64

/**
 * @brief Two geography point segments over the same period
 * @details A geography point segment moves along the great circle of its ends
 * at a constant angular speed, where #interpolate_point4d_spheroid places it
 * for #pointsegm_interpolate: at the fraction f of the segment it stands at
 * A cos(om f) + C sin(om f)
 * on the unit sphere, A being its start, C the unit vector orthogonal to A in
 * the plane of the great circle toward its end, and om the angle between its
 * ends. A constant segment has om = 0. The walks of the within distance set
 * these circles from the ends (#geog_motion_dwithin_crossings_exact)
 */
typedef struct
{
  POINT2D s1, e1;   /**< Ends of the first segment, longitude and latitude */
  POINT2D s2, e2;   /**< Ends of the second segment */
  double z[4];      /**< Heights of the four ends, linear over the segment */
  bool hasz;        /**< True where both have heights, which then enter the
                         distance */
  SPHEROID s;       /**< Model of the earth on which the distance is measured,
                         a sphere where its semi-axes are equal */
} GeogSegmPair;

/**
 * @brief Return the scalar product of two vectors
 */
static inline double
geog3d_dot(const POINT3D *u, const POINT3D *v)
{
  return u->x * v->x + u->y * v->y + u->z * v->z;
}

/**
 * @brief Set the vector product of two vectors
 */
static inline void
geog3d_cross(const POINT3D *u, const POINT3D *v, POINT3D *w)
{
  w->x = u->y * v->z - u->z * v->y;
  w->y = u->z * v->x - u->x * v->z;
  w->z = u->x * v->y - u->y * v->x;
  return;
}

/**
 * @brief Set the great circle on which a geography point segment moves
 * @return False when the ends of the segment are antipodal, which states no
 * great circle, decided exactly (#lonlat_same_position)
 */
static bool
geogsegm_circle(const POINT2D *p1, const POINT2D *p2, POINT3D *A, POINT3D *C,
  double *om)
{
  if (lonlat_same_position(p1, p2, true))
    return false;
  GEOGRAPHIC_POINT g1, g2;
  POINT3D B;
  geographic_point_init(p1->x, p1->y, &g1);
  geographic_point_init(p2->x, p2->y, &g2);
  geog2cart(&g1, A);
  geog2cart(&g2, &B);
  double dot = geog3d_dot(A, &B);
  POINT3D cr;
  geog3d_cross(A, &B, &cr);
  double crn = sqrt(geog3d_dot(&cr, &cr));
  C->x = B.x - dot * A->x;
  C->y = B.y - dot * A->y;
  C->z = B.z - dot * A->z;
  double norm = sqrt(geog3d_dot(C, C));
  if (crn == 0.0 || norm == 0.0)
  {
    C->x = C->y = C->z = 0.0;
    *om = 0.0;
    return dot > 0.0;
  }
  C->x /= norm; C->y /= norm; C->z /= norm;
  *om = atan2(crn, dot);
  return true;
}

/**
 * @brief Add to a walk the values of the temporal dwithin of one segment of
 * two geography points from @p prev up to a crossing dated at @p t, the
 * dated microsecond being one at which the two are within
 * @details Where the two are within before the crossing, @p t is the last
 * microsecond within and the value before it holds through it; where they
 * are not, @p t is the first microsecond within and the value before it
 * holds up to it, excluded
 */
static void
tdwithin_geogsegm_cross(TDwithinRun *run, bool value, TimestampTz t,
  TimestampTz *prev, bool *previnc)
{
  if (value)
  {
    if (t > *prev || (t == *prev && *previnc))
      tdwithin_run_add(run, BoolGetDatum(true), *prev, t, *previnc, true);
    *previnc = false;
  }
  else
  {
    if (t > *prev)
      tdwithin_run_add(run, BoolGetDatum(false), *prev, t, *previnc, false);
    *previnc = true;
  }
  *prev = t;
}

/**
 * @brief Add to a walk the values of the temporal dwithin of one segment from
 * its crossings (#tdwithin_geogsegm_cross)
 * @param[in] value Whether the two are within at the start of the segment
 * @param[in] dated,after,ncross Microseconds dating the crossings from the
 * start, increasing, and the values after them
 * @param[in] lower,upper,lower_inc,upper_inc Period of the segment
 * @param[in] step,inend As for #tdwithin_geogsegm_run
 * @param[in,out] run The walk
 */
static void
tdwithin_geogsegm_emit(bool value, const int64 *dated, const bool *after,
  int ncross, TimestampTz lower, TimestampTz upper, bool lower_inc,
  bool upper_inc, bool step, bool inend, TDwithinRun *run)
{
  TimestampTz prev = lower;
  bool previnc = false;
  if (lower_inc)
    tdwithin_run_add(run, BoolGetDatum(value), lower, lower, true, true);
  for (int k = 0; k < ncross; k++)
  {
    tdwithin_geogsegm_cross(run, value, lower + dated[k], &prev, &previnc);
    value = after[k];
  }
  /* A within period holds the whole microseconds at which the two are
   * within, so that the value after the last crossing is the one at the last
   * microsecond, which the run holds where it states the end itself */
  if (upper > prev)
    tdwithin_run_add(run, BoolGetDatum(value), prev, upper, previnc, false);
  if (upper_inc)
    tdwithin_run_add(run, BoolGetDatum(step ? inend : value), upper, upper,
      true, true);
  return;
}

/**
 * @brief Add to a walk the result of the temporal dwithin of one segment of
 * two geography points, from the crossings of the distance in the segment
 * @details A within period holds exactly the whole microseconds at which the
 * two are within, as #point_motion_dwithin_period_exact states a planar one:
 * a crossing between two microseconds is dated by the one at which the two
 * are within (#tdwithin_geogsegm_cross), and a touch between two
 * microseconds states no instant. The value at every microsecond is decided
 * exactly, on the sphere and on the spheroid
 * (#geog_motion_dwithin_crossings_exact)
 * @param[in] step True where a segment is a step, whose end instant holds a
 * value the segment does not reach
 * @param[in] inend Whether the two are within the distance at the values of
 * the instants ending the segment, read where @p upper_inc and @p step;
 * elsewhere the value the crossings leave at the end of the segment is the
 * one of the instants ending it
 * @param[in] beyond True for two segments proved beyond the distance over
 * the whole segment (#geog_segms_beyond), which are never within it
 */
static bool
tdwithin_geogsegm_run(const GeogSegmPair *sp, double dist,
  TimestampTz lower, TimestampTz upper, bool lower_inc, bool upper_inc,
  bool step, bool inend, bool beyond, TDwithinRun *run)
{
  int64 dated[GEOG_DWITHIN_MAXCROSS];
  bool after[GEOG_DWITHIN_MAXCROSS], value = false;
  int ncross = beyond ? 0 : geog_motion_dwithin_crossings_exact(&sp->s1,
    &sp->e1, &sp->s2, &sp->e2, sp->hasz ? sp->z : NULL, dist, sp->s.a,
    sp->s.b, upper - lower, &value, dated, after, GEOG_DWITHIN_MAXCROSS);
  if (ncross < 0)
    return false;
  tdwithin_geogsegm_emit(value, dated, after, ncross, lower, upper, lower_inc,
    upper_inc, step, inend, run);
  return true;
}

/**
 * @brief Return true where two geography points at rest are within a
 * distance, set in @p result, as the walk of #tdwithin_tgeogpoint_geogpoint
 * measures it: exactly, on the sphere and on the spheroid
 * (#geog_motion_dwithin_at_exact)
 * @return False where no precision decides it
 */
static bool
tdwithin_geogpoints_at_rest(const GeogSegmPair *sp, Datum v1, Datum v2,
  double dist, bool *result)
{
  const POINT2D *p1 = DATUM_POINT2D_P(v1), *p2 = DATUM_POINT2D_P(v2);
  double z[4];
  if (sp->hasz)
  {
    z[0] = z[1] = DATUM_POINT3DZ_P(v1)->z;
    z[2] = z[3] = DATUM_POINT3DZ_P(v2)->z;
  }
  return geog_motion_dwithin_at_exact(p1, p1, p2, p2, sp->hasz ? z : NULL,
    dist, sp->s.a, sp->s.b, 1, 0, result);
}

/* What the segment and the instant of the within loop of two geography
 * points read (#tdwithin_loop) */
typedef struct
{
  GeogSegmPair sp;  /**< Surface and the segment pair being read */
  double dist;      /**< Distance */
} TDwithinGeogPoints;

/* Two geography points at an instant (#TDwithinInstFn,
 * #tdwithin_geogpoints_at_rest) */
static bool
tdwithin_geogpoints_inst(void *ctx, Datum v1, Datum v2,
  Datum *result)
{
  TDwithinGeogPoints *gp = (TDwithinGeogPoints *) ctx;
  bool within;
  if (! tdwithin_geogpoints_at_rest(&gp->sp, v1, v2, gp->dist, &within))
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "The distance of two geography points could not be decided");
    return false;
  }
  *result = BoolGetDatum(within);
  return true;
}

/**
 * @brief Add to a run the result of a segment of two geography points from
 * the crossings of their distance (#TDwithinSegmFn, #tdwithin_geogsegm_run)
 */
static pg_attribute_always_inline bool
tdwithin_geogpoints_segm(void *ctx, Datum sv1, Datum ev1,
  Datum sv2, Datum ev2, bool linear1, bool linear2, TimestampTz lower,
  TimestampTz upper, bool lower_inc, bool upper_inc, TDwithinRun *run)
{
  TDwithinGeogPoints *gp = (TDwithinGeogPoints *) ctx;
  GeogSegmPair *sp = &gp->sp;
  double dist = gp->dist;
  sp->s1 = *DATUM_POINT2D_P(sv1);
  sp->e1 = linear1 ? *DATUM_POINT2D_P(ev1) : sp->s1;
  sp->s2 = *DATUM_POINT2D_P(sv2);
  sp->e2 = linear2 ? *DATUM_POINT2D_P(ev2) : sp->s2;
  if (sp->hasz)
  {
    sp->z[0] = DATUM_POINT3DZ_P(sv1)->z;
    sp->z[1] = linear1 ? DATUM_POINT3DZ_P(ev1)->z : sp->z[0];
    sp->z[2] = DATUM_POINT3DZ_P(sv2)->z;
    sp->z[3] = linear2 ? DATUM_POINT3DZ_P(ev2)->z : sp->z[2];
  }
  /* Two segments proved beyond the distance over the whole segment are
   * never within it, read before their great circles are set: the heights
   * only add to the distance on the surface */
  bool beyond = geog_segms_beyond(&sp->s1, &sp->e1, &sp->s2, &sp->e2, dist,
    sp->s.a, sp->s.b);
  /* The distance at the end of the last segment is the one of the values
   * of the two instants, which a step segment reaches only there */
  bool step = ! linear1 || ! linear2;
  Datum inend = BoolGetDatum(false);
  if (upper_inc && step && ! tdwithin_geogpoints_inst(ctx, ev1, ev2, &inend))
    return false;
  /* The walks read their own bounded circles, so that the loop only
   * refuses the antipodal segments, tested exactly as
   * #geog_ptarray_no_antipodal_edge tests an edge */
  if (! beyond &&
      (lonlat_same_position(&sp->s1, &sp->e1, true) ||
       lonlat_same_position(&sp->s2, &sp->e2, true)))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "A segment between antipodal positions states no great circle");
    return false;
  }
  if (! tdwithin_geogsegm_run(sp, dist, lower, upper, lower_inc, upper_inc,
      step, DatumGetBool(inend), beyond, run))
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "The crossings of the distance of two geography points could not "
      "be isolated");
    return false;
  }
  return true;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal geography
 * point and a geography point, or two synchronized temporal geography points,
 * are within a distance, from the crossings of their geodetic distance
 * @param[in] temp1 Temporal geography point with linear interpolation, or
 * one of two synchronized temporal geography points
 * @param[in] temp2 The other synchronized temporal geography point @nullable
 * @param[in] gs Geography point when @p temp2 is NULL
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, as #geog_dwithin measures
 * @pre The temporal values are sequences or sequence sets
 */
static Temporal *
tdwithin_tgeogpoint_geogpoint(const Temporal *temp1, const Temporal *temp2,
  const GSERIALIZED *gs, double dist, bool spheroid)
{
  assert(temp1); assert((temp2 == NULL) != (gs == NULL));
  assert(MEOS_FLAGS_GET_GEODETIC(temp1->flags)); assert(dist >= 0.0);
  TDwithinGeogPoints gp;
  memset(&gp, 0, sizeof(TDwithinGeogPoints));
  gp.dist = dist;
  gp.sp.hasz = MEOS_FLAGS_GET_Z(temp1->flags) &&
    (gs ? FLAGS_GET_Z(gs->gflags) : MEOS_FLAGS_GET_Z(temp2->flags));
  geog_measure_spheroid(tspatial_srid(temp1), spheroid, &gp.sp.s);
  /* A segment adds two sequences per crossing at most, and its bounds */
  return tdwithin_loop(&tdwithin_geogpoints_inst, &tdwithin_geogpoints_segm,
    2 * GEOG_DWITHIN_MAXCROSS + 4, 2, &gp, temp1, temp2,
    gs ? PointerGetDatum(gs) : (Datum) 0);
}

/*****************************************************************************
 * Temporal dwithin of a temporal geography point and a geography that is not
 * a point
 *****************************************************************************/

/**
 * @brief A segment of a temporal geography point moving along a great circle,
 * and the vertices and the edges of a geography on the unit sphere
 * @details The segment stands at A cos(om f) + C sin(om f) at the fraction f
 * of it, as in #GeogSegmPair. An edge of the geography is the minor arc of
 * the great circle of its ends, of pole @p pole as #unit_normal states it.
 * The cosine of the angle from the segment to a vertex, the sine of the angle
 * to the great circle of an edge, and the sides of the two planes bounding
 * the lune over which the nearest point of an edge lies inside it are each a
 * sinusoid a cos(om f) + b sin(om f) of the fraction.
 */
typedef struct
{
  POINT2D s, e;           /**< Ends of the segment, longitude and latitude */
  POINT3D A, C;           /**< Great circle of the segment */
  double om;              /**< Angle the segment sweeps */
  POINT3D *vert;          /**< Vertices */
  int nvert;              /**< Number of vertices */
  POINT3D *pole;          /**< Poles of the great circles of the edges */
  POINT3D *lune1, *lune2; /**< Normals of the planes bounding the lune of an
                               edge, its ends on their positive side */
  int nedge;              /**< Number of edges */
  LWGEOM *geom;           /**< Geography the within test reads */
  SPHEROID sph;           /**< Model of the earth on which the distance is
                               measured */
} GeogSegmGeog;

/**
 * @brief Add the vertices of a point array to the primitives of a geography,
 * and the edges between them when they state a line or a ring
 */
static void
geogsegmgeog_add_points(GeogSegmGeog *sg, const POINTARRAY *pa, bool edges)
{
  for (uint32_t i = 0; i < pa->npoints; i++)
  {
    const POINT2D *p = getPoint2d_cp(pa, i);
    GEOGRAPHIC_POINT g;
    geographic_point_init(p->x, p->y, &g);
    geog2cart(&g, &sg->vert[sg->nvert++]);
    if (! edges || i == 0)
      continue;
    const POINT3D *a = &sg->vert[sg->nvert - 2];
    const POINT3D *b = &sg->vert[sg->nvert - 1];
    /* A repeated vertex states no edge */
    if (a->x == b->x && a->y == b->y && a->z == b->z)
      continue;
    POINT3D n;
    unit_normal(a, b, &n);
    if (n.x == 0.0 && n.y == 0.0 && n.z == 0.0)
      continue;
    int k = sg->nedge++;
    sg->pole[k] = n;
    geog3d_cross(&n, a, &sg->lune1[k]);
    geog3d_cross(b, &n, &sg->lune2[k]);
  }
  return;
}

/**
 * @brief Add the primitives of a geography to the ones gathered
 * @return False for a type a geography does not state
 */
static bool
geogsegmgeog_add(GeogSegmGeog *sg, const LWGEOM *geom)
{
  switch (geom->type)
  {
    case POINTTYPE:
      geogsegmgeog_add_points(sg, ((const LWPOINT *) geom)->point, false);
      return true;
    case LINETYPE:
      geogsegmgeog_add_points(sg, ((const LWLINE *) geom)->points, true);
      return true;
    case POLYGONTYPE:
    {
      const LWPOLY *poly = (const LWPOLY *) geom;
      for (uint32_t i = 0; i < poly->nrings; i++)
        geogsegmgeog_add_points(sg, poly->rings[i], true);
      return true;
    }
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
      for (uint32_t i = 0; i < coll->ngeoms; i++)
        if (! geogsegmgeog_add(sg, coll->geoms[i]))
          return false;
      return true;
    }
    default:
      return false;
  }
}

/**
 * @brief Return true when the position of the segment at a fraction of it is
 * within a distance of the geography, as #geog_dwithin decides it
 * @details The position is the one #interpolate_point4d_spheroid places for
 * #pointsegm_interpolate
 */
static bool
geogsegmgeog_within(const GeogSegmGeog *sg, double f, double dist)
{
  POINT4D s = { sg->s.x, sg->s.y, 0.0, 0.0 };
  POINT4D e = { sg->e.x, sg->e.y, 0.0, 0.0 };
  POINT4D p;
  interpolate_point4d_spheroid(&s, &e, &p, NULL, f);
  LWGEOM *point = lwpoint_as_lwgeom(lwpoint_make2d(sg->geom->srid, p.x, p.y));
  lwgeom_set_geodetic(point, true);
  double d = lwgeom_distance_spheroid(point, sg->geom, &sg->sph, dist);
  lwgeom_free(point);
  return d >= 0.0 && d <= dist;
}

/**
 * @brief Return the distance from the position of the segment at a fraction
 * of it to the geography, measured on the model of the earth of the segment
 * @details The position is the one #geogsegmgeog_within reads
 */
static double
geogsegmgeog_dist(const GeogSegmGeog *sg, double f)
{
  POINT4D s = { sg->s.x, sg->s.y, 0.0, 0.0 };
  POINT4D e = { sg->e.x, sg->e.y, 0.0, 0.0 };
  POINT4D p;
  interpolate_point4d_spheroid(&s, &e, &p, NULL, f);
  LWGEOM *point = lwpoint_as_lwgeom(lwpoint_make2d(sg->geom->srid, p.x, p.y));
  lwgeom_set_geodetic(point, true);
  double d = lwgeom_distance_spheroid(point, sg->geom, &sg->sph, 0.0);
  lwgeom_free(point);
  return d;
}

/**
 * @brief Add to the fractions of a segment those in (0, 1) at which the
 * sinusoid a cos(om f) + b sin(om f) of the fraction equals c
 * @details The sinusoid is rho cos(om f - phi), which takes c at
 * om f = phi -+ acos(c / rho), every angle being taken modulo 2 pi
 */
void
geogsegm_sinusoid_roots(double a, double b, double c, double om,
  double *frac, int *nfrac)
{
  double rho = hypot(a, b);
  if (rho == 0.0 || fabs(c) > rho)
    return;
  double phi = atan2(b, a), delta = acos(c / rho);
  const double roots[2] = { phi - delta, phi + delta };
  for (int i = 0; i < (delta == 0.0 ? 1 : 2); i++)
    for (int k = -1; k <= 1; k++)
    {
      double t = roots[i] + 2.0 * M_PI * k;
      if (t > 0.0 && t < om)
        frac[(*nfrac)++] = t / om;
    }
  return;
}

/**
 * @brief Add to the fractions of a segment those at which a sinusoid of the
 * fraction stops increasing or decreasing, the zeros of its derivative
 * om (b cos(om f) - a sin(om f))
 */
static void
geogsegm_sinusoid_extrema(double a, double b, double om, double *frac,
  int *nfrac)
{
  geogsegm_sinusoid_roots(b, -a, 0.0, om, frac, nfrac);
  return;
}

/**
 * @brief Return the number of fractions #geogsegmgeog_fractions can set
 * @details Each sinusoid adds at most two roots, each tried over three
 * periods; a vertex has two sinusoids and an edge six
 */
static int
geogsegmgeog_maxfractions(const GeogSegmGeog *sg)
{
  return 6 * (2 * sg->nvert + 6 * sg->nedge);
}

/**
 * @brief Set in @p frac the fractions of a segment, sorted and distinct,
 * between two consecutive of which the segment is within the distance of the
 * geography over the whole piece or over none of it
 * @details The distance from a position to the geography is the least of its
 * distances to the vertices and to the edges, the distance to an edge being
 * the one to its great circle over the lune of the edge and the one to its
 * nearest end elsewhere. A position inside a polygon is at distance zero, and
 * the boundary is crossed only where the distance to an edge is zero. The
 * fractions are those at which the distance to a vertex or to the great
 * circle of an edge reaches the given distance or zero or stops increasing or
 * decreasing, and those at which the segment leaves the lune of an edge, so
 * that each of these distances is monotone and on one side of the given
 * distance between two consecutive fractions.
 * @return Number of fractions
 */
static int
geogsegmgeog_fractions(const GeogSegmGeog *sg, double dist, double *frac)
{
  int nfrac = 0;
  double ang = dist / sg->sph.radius;
  /* A distance of half a great circle holds the whole sphere */
  if (ang >= M_PI)
    return 0;
  double cosd = cos(ang), sind = (ang >= M_PI_2) ? 1.0 : sin(ang);
  for (int i = 0; i < sg->nvert; i++)
  {
    double a = geog3d_dot(&sg->A, &sg->vert[i]);
    double b = geog3d_dot(&sg->C, &sg->vert[i]);
    geogsegm_sinusoid_roots(a, b, cosd, sg->om, frac, &nfrac);
    geogsegm_sinusoid_extrema(a, b, sg->om, frac, &nfrac);
  }
  for (int i = 0; i < sg->nedge; i++)
  {
    double a = geog3d_dot(&sg->A, &sg->pole[i]);
    double b = geog3d_dot(&sg->C, &sg->pole[i]);
    geogsegm_sinusoid_roots(a, b, sind, sg->om, frac, &nfrac);
    geogsegm_sinusoid_roots(a, b, -sind, sg->om, frac, &nfrac);
    geogsegm_sinusoid_roots(a, b, 0.0, sg->om, frac, &nfrac);
    geogsegm_sinusoid_extrema(a, b, sg->om, frac, &nfrac);
    geogsegm_sinusoid_roots(geog3d_dot(&sg->A, &sg->lune1[i]),
      geog3d_dot(&sg->C, &sg->lune1[i]), 0.0, sg->om, frac, &nfrac);
    geogsegm_sinusoid_roots(geog3d_dot(&sg->A, &sg->lune2[i]),
      geog3d_dot(&sg->C, &sg->lune2[i]), 0.0, sg->om, frac, &nfrac);
  }
  qsort(frac, nfrac, sizeof(double), &float8_qsort_cmp);
  int n = 0;
  for (int i = 0; i < nfrac; i++)
    if (n == 0 || frac[i] > frac[n - 1])
      frac[n++] = frac[i];
  return n;
}

/**
 * @brief Add to the fractions of a segment those at which a sinusoid of the
 * fraction stops increasing or decreasing at an angle near a given angle
 * @param[in] a,b Sinusoid a cos(om f) + b sin(om f)
 * @param[in] om Angle the segment sweeps
 * @param[in] edge True when the sinusoid is the sine of the angle to the great
 * circle of an edge, false when it is the cosine of the angle to a vertex
 * @param[in] ang Angle of the distance
 * @param[in] band Relative width around the angle of the distance
 * @param[out] frac,nfrac Fractions
 */
static void
geogsegm_sinusoid_near_extrema(double a, double b, double om, bool edge,
  double ang, double band, double *frac, int *nfrac)
{
  double ext[6];
  int next = 0;
  geogsegm_sinusoid_extrema(a, b, om, ext, &next);
  for (int i = 0; i < next; i++)
  {
    double v = a * cos(om * ext[i]) + b * sin(om * ext[i]);
    v = fmax(-1.0, fmin(1.0, v));
    double angle = edge ? asin(fabs(v)) : acos(v);
    if (fabs(angle - ang) <= band * fmax(angle, ang))
      frac[(*nfrac)++] = ext[i];
  }
  return;
}

/**
 * @brief Set in @p ext the fractions, sorted, at which the distance on the
 * sphere to a vertex or to the great circle of an edge stops increasing or
 * decreasing at a value whose distance on the spheroid may lie on either side
 * of the given distance
 * @details A length on the spheroid lies between a (1 - e^2) / R and
 * a^2 / (b R) times the length of the same path on the sphere of radius R,
 * the least and the greatest radii of curvature of the spheroid over R, and
 * so does a distance. An extremum on the sphere farther from the given
 * distance than twice the width of these bounds has its extremum on the
 * spheroid on the same side of the distance.
 * @return Number of fractions
 */
static int
geogsegmgeog_spheroid_extrema(const GeogSegmGeog *sg, double dist,
  double *ext)
{
  double R = sg->sph.radius;
  double band = 2.0 * (sg->sph.a * sg->sph.a / (sg->sph.b * R) -
    sg->sph.a * (1.0 - sg->sph.e_sq) / R);
  double ang = dist / R;
  int next = 0;
  for (int i = 0; i < sg->nvert; i++)
    geogsegm_sinusoid_near_extrema(geog3d_dot(&sg->A, &sg->vert[i]),
      geog3d_dot(&sg->C, &sg->vert[i]), sg->om, false, ang, band, ext, &next);
  for (int i = 0; i < sg->nedge; i++)
    geogsegm_sinusoid_near_extrema(geog3d_dot(&sg->A, &sg->pole[i]),
      geog3d_dot(&sg->C, &sg->pole[i]), sg->om, true, ang, band, ext, &next);
  qsort(ext, next, sizeof(double), &float8_qsort_cmp);
  return next;
}

/**
 * @brief Return the fraction at which the distance from the segment to the
 * geography reaches its extremum within a window, by a golden-section search
 * @param[in] sg Segment and geography
 * @param[in] a,b Window, on which the distance has a single extremum
 * @param[in] min True for a minimum, false for a maximum
 */
static double
geogsegmgeog_extremum(const GeogSegmGeog *sg, double a, double b, bool min)
{
  const double ratio = 0.6180339887498949;
  double x1 = b - ratio * (b - a), x2 = a + ratio * (b - a);
  double f1 = geogsegmgeog_dist(sg, x1), f2 = geogsegmgeog_dist(sg, x2);
  for (int i = 0; i < 100 && b - a > 4 * DBL_EPSILON; i++)
  {
    if (min ? f1 <= f2 : f1 >= f2)
    {
      b = x2; x2 = x1; f2 = f1;
      x1 = b - ratio * (b - a);
      f1 = geogsegmgeog_dist(sg, x1);
    }
    else
    {
      a = x1; x1 = x2; f1 = f2;
      x2 = a + ratio * (b - a);
      f2 = geogsegmgeog_dist(sg, x2);
    }
  }
  return a + (b - a) / 2;
}

/**
 * @brief Return the fraction at which the segment crosses the distance of the
 * geography between two fractions on different sides of it
 * @details The crossing is bisected until its bounds are consecutive doubles,
 * on the test #geog_dwithin decides, and the bound within the distance is
 * kept
 */
static double
geogsegmgeog_cross(const GeogSegmGeog *sg, double lo, double hi, bool inlo,
  double dist)
{
  for (int i = 0; i < 200; i++)
  {
    double mid = lo + (hi - lo) / 2;
    if (mid <= lo || mid >= hi)
      break;
    if (geogsegmgeog_within(sg, mid, dist) == inlo)
      lo = mid;
    else
      hi = mid;
  }
  return inlo ? lo : hi;
}

/**
 * @brief Add to a walk the value up to the crossing between two fractions of
 * a segment read on different sides of the distance, and the crossing
 * @details The crossing is bisected by #geogsegmgeog_cross and dated by
 * truncation; nothing is added when both fractions are on the same side
 */
static void
tdwithin_geogsegmgeog_change(const GeogSegmGeog *sg, double dist, double f1,
  bool in1, double f2, bool in2, TimestampTz lower, TimestampTz upper,
  TimestampTz *prev, TDwithinRun *run)
{
  if (in1 == in2)
    return;
  double c = geogsegmgeog_cross(sg, f1, f2, in1, dist);
  TimestampTz t = lower + (TimestampTz) ((double) (upper - lower) * c);
  if (t > *prev && t < upper)
  {
    tdwithin_run_add(run, BoolGetDatum(in1), *prev, t, false, false);
    tdwithin_run_add(run, BoolGetDatum(true), t, t, true, true);
    *prev = t;
  }
  return;
}

/**
 * @brief Add to a walk the result of the temporal dwithin of a segment of a
 * temporal geography point and a geography
 * @details The segment takes one value between two consecutive fractions of
 * #geogsegmgeog_fractions, read at the middle of the piece. Where two
 * consecutive pieces differ, the crossing between their middles is bisected
 * on the test #geog_dwithin decides, so that the value at each instant is the
 * one of the static relationship. Each crossing is an instant at which the
 * segment is within the distance, dated by truncation as
 * #tdwithin_geogsegm_run dates one. On the spheroid, the fractions are those
 * of the sphere, and each one at which the distance on the sphere stops
 * increasing or decreasing near the given distance
 * (#geogsegmgeog_spheroid_extrema) is moved to the extremum of the distance
 * on the spheroid between the middles beside it and read there as well, so
 * that a distance on the spheroid reaching the given one where the distance
 * on the sphere does not is met.
 */
static void
tdwithin_geogsegmgeog_run(const GeogSegmGeog *sg, double dist, double *frac,
  double *ext, TimestampTz lower, TimestampTz upper, bool lower_inc,
  bool upper_inc, bool inend, TDwithinRun *run)
{
  if (lower_inc)
    tdwithin_run_add(run, BoolGetDatum(geogsegmgeog_within(sg, 0.0, dist)),
      lower, lower, true, true);
  int nfrac = (sg->om == 0.0) ? 0 : geogsegmgeog_fractions(sg, dist, frac);
  bool spheroid = (sg->sph.a != sg->sph.b);
  int next = (spheroid && nfrac > 0) ?
    geogsegmgeog_spheroid_extrema(sg, dist, ext) : 0;
  int j = 0;
  TimestampTz prev = lower;
  double mprev = nfrac ? frac[0] / 2 : 0.5;
  bool inprev = geogsegmgeog_within(sg, mprev, dist);
  /* On the spheroid the distance may cross the given one between an end of
   * the segment and the middle beside it, where the distance on the sphere
   * does not cross it */
  if (spheroid)
    tdwithin_geogsegmgeog_change(sg, dist, 0.0,
      geogsegmgeog_within(sg, 0.0, dist), mprev, inprev, lower, upper, &prev,
      run);
  for (int k = 0; k < nfrac; k++)
  {
    double fnext = (k == nfrac - 1) ? 1.0 : frac[k + 1];
    double mnext = frac[k] + (fnext - frac[k]) / 2;
    bool innext = geogsegmgeog_within(sg, mnext, dist);
    while (j < next && ext[j] < frac[k])
      j++;
    if (j < next && ext[j] == frac[k])
    {
      double dc = geogsegmgeog_dist(sg, frac[k]);
      double da = geogsegmgeog_dist(sg, mprev);
      double db = geogsegmgeog_dist(sg, mnext);
      double c = frac[k];
      if (dc <= da && dc <= db)
        c = geogsegmgeog_extremum(sg, mprev, mnext, true);
      else if (dc >= da && dc >= db)
        c = geogsegmgeog_extremum(sg, mprev, mnext, false);
      bool inc = geogsegmgeog_within(sg, c, dist);
      tdwithin_geogsegmgeog_change(sg, dist, mprev, inprev, c, inc, lower,
        upper, &prev, run);
      tdwithin_geogsegmgeog_change(sg, dist, c, inc, mnext, innext, lower,
        upper, &prev, run);
    }
    else if (innext != inprev)
      tdwithin_geogsegmgeog_change(sg, dist, mprev, inprev, mnext, innext,
        lower, upper, &prev, run);
    inprev = innext;
    mprev = mnext;
  }
  if (spheroid)
  {
    bool in1 = geogsegmgeog_within(sg, 1.0, dist);
    TimestampTz last = prev;
    tdwithin_geogsegmgeog_change(sg, dist, mprev, inprev, 1.0, in1, lower,
      upper, &prev, run);
    /* A crossing dated at the end leaves the piece before it as it is */
    if (prev != last)
      inprev = in1;
  }
  tdwithin_run_add(run, BoolGetDatum(inprev), prev, upper, false, false);
  if (upper_inc)
    tdwithin_run_add(run, BoolGetDatum(inend), upper, upper, true, true);
  return;
}

/* An edge of a geography, its two ends one position for a point */
typedef struct
{
  const POINT2D *a, *b;
  double va[4], vb[4];     /**< Their unit vectors (#lonlat_vector_bounded) */
  double za, zb;           /**< Their heights, read where they enter the
                                distance */
  bool area;               /**< True for an edge of a polygon */
} GeogEdge;

/* Greatest number of crossings of the distance of an edge in a segment, and of
 * steps of a microsecond bracketing the crossing of its great circle
 * (#geog_motion_segm_circle_bracket) */
#define GEOG_EDGE_MAXCROSS 16
#define GEOG_EDGE_MAXSPLITS 2
/* Greatest number of periods an edge gives, one more than half its crossings
 * and one for each split */
#define GEOG_EDGE_MAXPERIODS (GEOG_EDGE_MAXCROSS / 2 + 1 + GEOG_EDGE_MAXSPLITS)

/* What the segment and the instant of the within loop of a geography point
 * and its edges read (#tdwithin_loop) */
typedef struct
{
  double dist;             /**< Distance */
  double a, b;             /**< Semi-axes, equal for a sphere */
  double rhi;              /**< Bound on the greatest radius of curvature */
  GeogEdge *edges;         /**< Edges of the geography */
  int nedges;              /**< Number of edges */
  GeogPolyCover **covers;  /**< Polygons read for the positions they cover */
  int ncovers;             /**< Number of polygons */
  const POINT2D *s, *e;    /**< Ends of the segment being read */
  bool hasz;               /**< True where the heights enter the distance: the
                                two have some, and the geography no polygon,
                                whose inside states none */
  double zs, ze;           /**< Heights of the ends of the segment */
  int64 D;                 /**< Its duration in microseconds */
  TimestampTz lower;       /**< Its start */
  int64 *per;              /**< Periods of its edges */
  int64 *lo, *hi;          /**< Bounds of its periods */
  int64 *dated;            /**< Its crossings, two for each period */
  bool *after;             /**< The values after them */
} TDwithinGeogEdges;

/**
 * @brief Add the edges of a point array, one position for one that is a point
 */
static void
geog_edges_add_points(TDwithinGeogEdges *ge, const POINTARRAY *pa, bool area)
{
  uint32_t nedges = (pa->npoints > 1) ? pa->npoints - 1 : pa->npoints;
  for (uint32_t i = 0; i < nedges; i++)
  {
    GeogEdge *ed = &ge->edges[ge->nedges++];
    ed->a = getPoint2d_cp(pa, i);
    ed->b = getPoint2d_cp(pa, (pa->npoints > 1) ? i + 1 : i);
    ed->area = area;
    if (ge->hasz)
    {
      ed->za = getPoint3d_cp(pa, i)->z;
      ed->zb = getPoint3d_cp(pa, (pa->npoints > 1) ? i + 1 : i)->z;
    }
    /* The end of the edge before is the start of this one */
    if (i > 0)
      memcpy(ed->va, (ed - 1)->vb, sizeof(ed->va));
    else
      lonlat_vector_bounded(ed->a->x, ed->a->y, ed->va);
    lonlat_vector_bounded(ed->b->x, ed->b->y, ed->vb);
  }
  return;
}

/**
 * @brief Add the edges and the polygons of a geography
 * @return False for a type a geography does not state or where a polygon is
 * refused
 */
static bool
geog_edges_add(TDwithinGeogEdges *ge, const LWGEOM *geom)
{
  if (lwgeom_is_empty(geom))
    return true;
  switch (geom->type)
  {
    case POINTTYPE:
      geog_edges_add_points(ge, ((const LWPOINT *) geom)->point, false);
      return true;
    case LINETYPE:
      geog_edges_add_points(ge, ((const LWLINE *) geom)->points, false);
      return true;
    case POLYGONTYPE:
    {
      const LWPOLY *poly = (const LWPOLY *) geom;
      for (uint32_t i = 0; i < poly->nrings; i++)
        geog_edges_add_points(ge, poly->rings[i], true);
      GeogPolyCover *cover = geog_poly_cover_make(poly);
      if (! cover)
        return false;
      ge->covers[ge->ncovers++] = cover;
      return true;
    }
    case MULTIPOINTTYPE:
    case MULTILINETYPE:
    case MULTIPOLYGONTYPE:
    case COLLECTIONTYPE:
    {
      const LWCOLLECTION *coll = (const LWCOLLECTION *) geom;
      for (uint32_t i = 0; i < coll->ngeoms; i++)
        if (! geog_edges_add(ge, coll->geoms[i]))
          return false;
      return true;
    }
    default:
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "The geography must be a point, a line, a polygon or a collection "
        "of them");
      return false;
  }
}

/**
 * @brief Return true where no edge of the polygons of a geography separates a
 * position from the exact one of the segment at the microsecond @p n, which
 * lies within the angle @p err of it, so that the polygons locate the two alike
 * @details An edge does not separate them where its great circle is farther
 * from the position than @p err, the sine of the angle to it being at least
 * the determinant of the three vectors, which the doubles compute within
 * 2^-45; where the edge is farther than @p err from the exact position
 * (#geog_motion_segm_dwithin_at_exact); or where the two lie on one side of
 * that circle (#geog_motion_segm_side_at)
 */
static bool
geog_edges_apart(const TDwithinGeogEdges *ge, int64 n, const POINT2D *q,
  double err)
{
  double v[4];
  lonlat_vector_bounded(q->x, q->y, v);
  for (int i = 0; i < ge->nedges; i++)
  {
    const GeogEdge *ed = &ge->edges[i];
    if (! ed->area || lonlat_same_position(ed->a, ed->b, false))
      continue;
    const double *a = ed->va, *b = ed->vb;
    if (triple_product_filter(v, a, b, err + 0x1p-45) != 0)
      continue;
    bool within;
    if (geog_motion_segm_dwithin_at_exact(ge->s, ge->e, ed->a, ed->b, NULL,
          err * ge->rhi * (1.0 + 4.0 * DBL_EPSILON), ge->a, ge->b, ge->D, n,
          &within) && ! within)
      continue;
    /* A segment on the circle is on no side of it */
    double vs[4], ve[4];
    lonlat_vector_bounded(ge->s->x, ge->s->y, vs);
    lonlat_vector_bounded(ge->e->x, ge->e->y, ve);
    if (geodetic_side(ed->a, ed->b, ge->s, a, b, vs) == 0 &&
        geodetic_side(ed->a, ed->b, ge->e, a, b, ve) == 0)
      return false;
    int side = geodetic_side(ed->a, ed->b, q, a, b, v);
    if ((side != 1 && side != -1) || side != geog_motion_segm_side_at(ge->s,
        ge->e, ed->a, ed->b, ge->D, n))
      return false;
  }
  return true;
}

/* The positions #geog_edges_gap_inside reads about the one of a microsecond:
 * itself, then eight about it at each of three distances */
#define GEOG_GAP_POSITIONS 25

/**
 * @brief Return 1 or 0 where a gap between the periods within the distance of
 * the edges lies in the polygons of a geography or not (#PeriodGapFn), -1
 * where it is not decided
 * @details No edge is crossed in the gap, so that one of its microseconds
 * answers for it. The position at a microsecond is read at the doubles of its
 * degrees (#geog_motion_position), where the polygons locate it exactly, and
 * answers for the exact one where no edge separates the two: the exact one
 * lies farther from the edges than the distance, which exceeds the rounding of
 * the degrees or not, the edges then telling it (#geog_edges_apart). Next to
 * an edge a position a few roundings away is read, and then another
 * microsecond of the gap
 */
static int
geog_edges_gap_inside(const void *ctx, int64 n0, int64 n1)
{
  const TDwithinGeogEdges *ge = (const TDwithinGeogEdges *) ctx;
  static const int DIR[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
    { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 } };
  const int64 at[3] = { n0 + (n1 - n0) / 2, n0, n1 };
  for (int k = 0; k < 3 * GEOG_GAP_POSITIONS; k++)
  {
    int64 n = at[k / GEOG_GAP_POSITIONS];
    int j = k % GEOG_GAP_POSITIONS;
    POINT2D p;
    double err;
    if (! geog_motion_position(ge->s, ge->e, ge->D, n, &p, &err))
      continue;
    POINT2D q = p;
    if (j > 0)
    {
      /* A step of 2^-44 degrees, two roundings of a longitude, or 8 or 64
       * times it */
      double step = 0x1p-44 * (double) (1 << (3 * ((j - 1) / 8)));
      q.x += step * DIR[(j - 1) % 8][0];
      q.y += step * DIR[(j - 1) % 8][1];
      if (fabs(q.x) > 180.0 || fabs(q.y) > 90.0)
        continue;
      /* The angle between the two is at most the sum of their differences of
       * degrees, each below 2^-5 radians */
      err += (fabs(q.x - p.x) + fabs(q.y - p.y)) * 0x1p-5;
    }
    if (err > 0.0 && err * ge->rhi * (1.0 + 4.0 * DBL_EPSILON) >= ge->dist &&
        ! geog_edges_apart(ge, n, &q, err))
      continue;
    int loc = geog_polys_locate_lonlat(ge->covers, ge->ncovers, q.x, q.y);
    return (loc == INT_MAX) ? -1 : loc != GEOG_LOCATE_OUTSIDE;
  }
  return -1;
}

/**
 * @brief Add the periods at which the segment of a geography point lies on
 * the edges of a geography (#geog_motion_segm_meet_period), and return their
 * number, -1 where a sign is not decided
 */
static int
geog_edges_meet_periods(TDwithinGeogEdges *ge)
{
  int np = 0;
  bool still = lonlat_same_position(ge->s, ge->e, false);
  double vs[4], ve[4];
  if (! still || ge->hasz)
  {
    lonlat_vector_bounded(ge->s->x, ge->s->y, vs);
    lonlat_vector_bounded(ge->e->x, ge->e->y, ve);
  }
  for (int i = 0; i < ge->nedges; i++)
  {
    const GeogEdge *ed = &ge->edges[i];
    int64 *per = &ge->per[2 * np];
    per[0] = 0;
    per[1] = ge->D;
    int on = still ? geog_edge_holds_lonlat(ed->a, ed->b, ge->s) :
      geog_motion_segm_meet_period(ge->s, ge->e, vs, ve, ed->a, ed->b, ed->va,
        ed->vb, ed->area, ge->D, ge->lower, &per[0], &per[1]);
    if ((on == 0 || on == 1) && ge->hasz)
    {
      POINT4D p[4] = { { ge->s->x, ge->s->y, ge->zs, 0.0 },
        { ge->e->x, ge->e->y, ge->ze, 0.0 },
        { ed->a->x, ed->a->y, ed->za, 0.0 },
        { ed->b->x, ed->b->y, ed->zb, 0.0 } };
      on = geog_motion_segm_height_period(&p[0], &p[1], vs, ve, &p[2], &p[3],
        ed->va, ed->vb, ge->D, ge->lower, on == 1, &per[0], &per[1]);
    }
    if (on == 2 || on == -1)
      return -1;
    np += on;
  }
  return np;
}

/* Whether two sides (#geodetic_side) are one, off the circle */
static inline bool
geog_sides_same(int s0, int s1)
{
  return s0 == s1 && (s0 == 1 || s0 == -1);
}

/**
 * @brief Return true where the segment of a geography point is proved within
 * a positive distance of a geography over the whole segment: within it of one
 * vertex (#geog_segm_within_position), or starting in a polygon and crossing
 * no edge of one
 */
static bool
geog_edges_within_whole(const TDwithinGeogEdges *ge)
{
  for (int i = 0; i < ge->nedges; i++)
    if (geog_segm_within_position(ge->s, ge->e, ge->edges[i].a, ge->dist,
          ge->a, ge->b) ||
        geog_segm_within_position(ge->s, ge->e, ge->edges[i].b, ge->dist,
          ge->a, ge->b))
      return true;
  int loc = geog_polys_locate_lonlat(ge->covers, ge->ncovers, ge->s->x,
    ge->s->y);
  if (loc == INT_MAX || loc == GEOG_LOCATE_OUTSIDE)
    return false;
  double vs[4], ve[4];
  lonlat_vector_bounded(ge->s->x, ge->s->y, vs);
  lonlat_vector_bounded(ge->e->x, ge->e->y, ve);
  for (int i = 0; i < ge->nedges; i++)
  {
    const GeogEdge *ed = &ge->edges[i];
    /* The two arcs do not meet where the ends of one lie on one side of the
     * other */
    if (ed->area && ! lonlat_same_position(ed->a, ed->b, false) &&
        ! geog_sides_same(geodetic_side(ed->a, ed->b, ge->s, ed->va, ed->vb,
          vs), geodetic_side(ed->a, ed->b, ge->e, ed->va, ed->vb, ve)) &&
        ! geog_sides_same(geodetic_side(ge->s, ge->e, ed->a, vs, ve, ed->va),
          geodetic_side(ge->s, ge->e, ed->b, vs, ve, ed->vb)))
      return false;
  }
  return true;
}

/**
 * @brief Set the periods, in microseconds from its start, during which the
 * segment of a geography point is within the distance of a geography, decided
 * exactly, and return their number, -1 where a sign is not decided
 * @details The geodetic twin of #motion_edges_dwithin_periods: the periods
 * within the distance of each edge (#geog_motion_segm_dwithin_crossings_exact),
 * an edge proved beyond it over the whole segment contributing none
 * (#geog_segms_beyond), and the gaps between them inside a polygon
 * (#within_periods_merge). A segment that moves by more than the distance in
 * a microsecond may cross an edge between two microseconds that are both
 * beyond it, so that the gaps are split at every microsecond at which it may
 * cross the great circle of an edge (#geog_motion_segm_circle_bracket). At a
 * distance of 0 the periods are those at which it lies on the edges
 * (#geog_edges_meet_periods). A segment within the distance throughout, told
 * by #geog_edges_within_whole or by one edge, reads no other edge
 */
static int
geog_edges_dwithin_periods(TDwithinGeogEdges *ge)
{
  bool zero = (ge->dist == 0.0);
  int np = zero ? geog_edges_meet_periods(ge) : 0;
  if (np < 0)
    return -1;
  if (! zero && ! ge->hasz && geog_edges_within_whole(ge))
  {
    ge->lo[0] = 0;
    ge->hi[0] = ge->D;
    return 1;
  }
  /* The angle of a segment is at most pi */
  bool fast = ge->ncovers > 0 && M_PI * ge->rhi >= ge->dist * (double) ge->D;
  for (int i = 0; i < ge->nedges && ! zero; i++)
  {
    const GeogEdge *ed = &ge->edges[i];
    if (! geog_segms_beyond(ge->s, ge->e, ed->a, ed->b, ge->dist, ge->a, ge->b))
    {
      int64 dated[GEOG_EDGE_MAXCROSS], start = 0;
      bool after[GEOG_EDGE_MAXCROSS], in;
      const double z[4] = { ge->zs, ge->ze, ed->za, ed->zb };
      int n = geog_motion_segm_dwithin_crossings_exact(ge->s, ge->e, ed->a,
        ed->b, ge->hasz ? z : NULL, ge->dist, ge->a, ge->b, ge->D, &in, dated, after,
        GEOG_EDGE_MAXCROSS);
      if (n < 0)
        return -1;
      if (n == 0 && in)
      {
        ge->lo[0] = 0;
        ge->hi[0] = ge->D;
        return 1;
      }
      /* A crossing dates the start of the period it enters or the end of the
       * one it leaves */
      for (int k = 0; k <= n; k++)
      {
        if (in)
        {
          ge->per[2 * np] = start;
          ge->per[2 * np + 1] = (k < n) ? dated[k] : ge->D;
          np++;
        }
        if (k < n)
        {
          start = dated[k];
          in = after[k];
        }
      }
    }
    if (fast && ed->area && ! lonlat_same_position(ed->a, ed->b, false))
    {
      int64 l, h;
      if (! geog_motion_segm_circle_bracket(ge->s, ge->e, ed->a, ed->b, ge->D,
          &l, &h))
        return -1;
      for (int64 n = l; n < h; n++)
      {
        ge->per[2 * np] = n + 1;
        ge->per[2 * np + 1] = n;
        np++;
      }
    }
  }
  return within_periods_merge(ge->per, np, ge->D,
    ge->ncovers ? &geog_edges_gap_inside : NULL, ge, ge->lo, ge->hi);
}

/* The error of a within answer no precision decides */
static bool
tdwithin_geog_undecided(void)
{
  meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
    "The distance of a geography point and a geography could not be decided");
  return false;
}

/* A geography point and the geography at an instant (#TDwithinInstFn), the
 * point at rest over one microsecond */
static bool
tdwithin_geogedges_inst(void *ctx, Datum v1, Datum v2, Datum *result)
{
  (void) v2;
  TDwithinGeogEdges *ge = (TDwithinGeogEdges *) ctx;
  ge->s = ge->e = DATUM_POINT2D_P(v1);
  if (ge->hasz)
    ge->zs = ge->ze = DATUM_POINT3DZ_P(v1)->z;
  ge->D = 1;
  ge->lower = 0;
  int count = geog_edges_dwithin_periods(ge);
  *result = BoolGetDatum(count > 0);
  return (count < 0) ? tdwithin_geog_undecided() : true;
}

/**
 * @brief Add to a run the result of a segment of a geography point against
 * a geography, from its periods (#TDwithinSegmFn,
 * #geog_edges_dwithin_periods)
 */
static pg_attribute_always_inline bool
tdwithin_geogedges_segm(void *ctx, Datum sv1, Datum ev1, Datum sv2, Datum ev2,
  bool linear1, bool linear2, TimestampTz lower, TimestampTz upper,
  bool lower_inc, bool upper_inc, TDwithinRun *run)
{
  (void) sv2; (void) ev2; (void) linear1; (void) linear2;
  TDwithinGeogEdges *ge = (TDwithinGeogEdges *) ctx;
  ge->s = DATUM_POINT2D_P(sv1);
  ge->e = DATUM_POINT2D_P(ev1);
  if (ge->hasz)
  {
    ge->zs = DATUM_POINT3DZ_P(sv1)->z;
    ge->ze = DATUM_POINT3DZ_P(ev1)->z;
  }
  ge->D = upper - lower;
  ge->lower = lower;
  if (lonlat_same_position(ge->s, ge->e, true))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "A segment between antipodal positions states no great circle");
    return false;
  }
  int count = geog_edges_dwithin_periods(ge), ncross = 0;
  if (count < 0)
    return tdwithin_geog_undecided();
  for (int i = 0; i < count; i++)
  {
    if (ge->lo[i] > 0)
    {
      ge->dated[ncross] = ge->lo[i];
      ge->after[ncross++] = true;
    }
    if (ge->hi[i] < ge->D)
    {
      ge->dated[ncross] = ge->hi[i];
      ge->after[ncross++] = false;
    }
  }
  tdwithin_geogsegm_emit(count > 0 && ge->lo[0] == 0, ge->dated, ge->after,
    ncross, lower, upper, lower_inc, upper_inc, false, false, run);
  return true;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal geography
 * point moving along great circles and a geography that is not a point are
 * within a distance, decided exactly at every microsecond
 * (#geog_edges_dwithin_periods)
 * @details The distance to an edge is the least one over its points, on the
 * spheroid as on the sphere. At a distance of 0 the point lies on the
 * geography, and it states the microsecond nearest to the instant at which it
 * crosses a line or meets a point
 * @param[in] temp Temporal geography point with linear interpolation
 * @param[in] gs Geography
 * @param[in] geom The same geography, deserialized
 * @param[in] dist Distance
 * @param[in] sa,sb Semi-axes, equal for a sphere
 * @param[in] boundary True to read the edges of the polygons as lines, and
 * not the polygons they bound
 * @errval NULL
 */
static Temporal *
tdwithin_tgeogpoint_geog_exact(const Temporal *temp, const GSERIALIZED *gs,
  const LWGEOM *geom, double dist, double sa, double sb, bool boundary)
{
  int npoints = (int) lwgeom_count_vertices(geom);
  TDwithinGeogEdges ge;
  memset(&ge, 0, sizeof(TDwithinGeogEdges));
  ge.dist = dist;
  ge.a = sa;
  ge.b = sb;
  ge.rhi = sa * sa / sb * (1.0 + 4.0 * DBL_EPSILON);
  ge.hasz = MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(geom->flags) &&
    lwgeom_dimension(geom) <= 1;
  ge.edges = palloc(sizeof(GeogEdge) * npoints);
  ge.covers = palloc(sizeof(GeogPolyCover *) * npoints);
  Temporal *result = NULL;
  if (geog_edges_add(&ge, geom))
  {
    int ncovers = ge.ncovers;
    if (boundary)
    {
      ge.ncovers = 0;
      for (int i = 0; i < ge.nedges; i++)
        ge.edges[i].area = false;
    }
    int maxper = ge.nedges * GEOG_EDGE_MAXPERIODS + 1;
    ge.per = palloc(sizeof(int64) * 2 * maxper);
    ge.lo = palloc(sizeof(int64) * maxper);
    ge.hi = palloc(sizeof(int64) * maxper);
    ge.dated = palloc(sizeof(int64) * 2 * maxper);
    ge.after = palloc(sizeof(bool) * 2 * maxper);
    /* A segment adds two sequences per crossing at most, and its bounds */
    result = tdwithin_loop(&tdwithin_geogedges_inst, &tdwithin_geogedges_segm,
      4 * maxper + 4, 2, &ge, temp, NULL, PointerGetDatum(gs));
    pfree(ge.per); pfree(ge.lo); pfree(ge.hi); pfree(ge.dated);
    pfree(ge.after);
    ge.ncovers = ncovers;
  }
  for (int i = 0; i < ge.ncovers; i++)
    geog_poly_cover_free(ge.covers[i]);
  pfree(ge.edges); pfree(ge.covers);
  return result;
}

/* What the segment and the instant of the within loop of a geography point
 * and a geography read (#tdwithin_loop) */
typedef struct
{
  GeogSegmGeog sg;  /**< The geography and the segment being read */
  double dist;      /**< Distance */
  double *frac;     /**< Fractions of a segment (#geogsegmgeog_fractions) */
  double *ext;      /**< Extrema of a segment on the spheroid */
} TDwithinGeogGeog;

/* A geography point and the geography at an instant (#TDwithinInstFn) */
static bool
tdwithin_geogpointgeog_inst(void *ctx, Datum v1, Datum v2,
  Datum *result)
{
  (void) v2;
  TDwithinGeogGeog *gg = (TDwithinGeogGeog *) ctx;
  gg->sg.s = gg->sg.e = *DATUM_POINT2D_P(v1);
  *result = BoolGetDatum(geogsegmgeog_within(&gg->sg, 0.0, gg->dist));
  return true;
}

/**
 * @brief Add to a run the result of a segment of a geography point against
 * a geography (#TDwithinSegmFn, #tdwithin_geogsegmgeog_run)
 */
static pg_attribute_always_inline bool
tdwithin_geogpointgeog_segm(void *ctx, Datum sv1, Datum ev1,
  Datum sv2, Datum ev2, bool linear1, bool linear2, TimestampTz lower,
  TimestampTz upper, bool lower_inc, bool upper_inc, TDwithinRun *run)
{
  (void) sv2; (void) linear1; (void) linear2;
  TDwithinGeogGeog *gg = (TDwithinGeogGeog *) ctx;
  GeogSegmGeog *sg = &gg->sg;
  /* The end of the last segment is the value of its last instant */
  Datum inend = BoolGetDatum(false);
  if (upper_inc)
    tdwithin_geogpointgeog_inst(ctx, ev1, ev2, &inend);
  sg->s = *DATUM_POINT2D_P(sv1);
  sg->e = *DATUM_POINT2D_P(ev1);
  if (! geogsegm_circle(&sg->s, &sg->e, &sg->A, &sg->C, &sg->om))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "A segment between antipodal positions states no great circle");
    return false;
  }
  tdwithin_geogsegmgeog_run(sg, gg->dist, gg->frac, gg->ext, lower,
    upper, lower_inc, upper_inc, DatumGetBool(inend), run);
  return true;
}

/**
 * @brief Return a temporal Boolean that states whether a temporal geography
 * point moving along great circles and a geography that is not a point are
 * within a distance
 * @details The value changes at the instants at which the distance from the
 * position of the temporal geography point to the geography crosses the
 * given distance (#tdwithin_geogsegmgeog_run)
 * @param[in] temp Temporal geography point with linear interpolation
 * @param[in] gs Geography
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, as #geog_dwithin measures
 * @pre The temporal value is a sequence or a sequence set, and the geography
 * is not empty
 */
static Temporal *
tdwithin_tgeogpoint_geog(const Temporal *temp, const GSERIALIZED *gs,
  double dist, bool spheroid)
{
  assert(temp); assert(gs); assert(MEOS_FLAGS_GET_GEODETIC(temp->flags));
  assert(dist >= 0.0);
  TDwithinGeogGeog gg;
  memset(&gg, 0, sizeof(TDwithinGeogGeog));
  gg.dist = dist;
  GeogSegmGeog *sg = &gg.sg;
  geog_measure_spheroid(tspatial_srid(temp), spheroid, &sg->sph);
  sg->geom = lwgeom_from_gserialized(gs);
  if (! sg->geom)
    return NULL;
  /* The bounds of the heights hold below 1.5 b^2 / a
   * (#geog_motion_segm_dwithin_crossings_exact) */
  if (MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags) &&
      lwgeom_dimension(sg->geom) <= 1 &&
      ! (dist < 1.5 * sg->sph.b * sg->sph.b / sg->sph.a &&
         sg->sph.a * sg->sph.a < 2.0 * sg->sph.b * sg->sph.b))
  {
    lwgeom_free(sg->geom);
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "The distance of a geography line with heights is read up to 1.5 times "
      "the least radius of the earth, about 9500 km");
    return NULL;
  }
  /* A distance above 1.5 b^2 / a on the spheroid, about 9500 km, is read
   * below, as is a positive one where e'^2 = a^2 / b^2 - 1 is not below 1,
   * the bounds of #geog_motion_segm_dwithin_crossings_exact not holding on a
   * spheroid that flat */
  if (dist == 0.0 || sg->sph.a == sg->sph.b ||
      (dist < 1.5 * sg->sph.b * sg->sph.b / sg->sph.a &&
       sg->sph.a * sg->sph.a < 2.0 * sg->sph.b * sg->sph.b))
  {
    Temporal *res = tdwithin_tgeogpoint_geog_exact(temp, gs, sg->geom,
      dist, sg->sph.a, sg->sph.b, false);
    lwgeom_free(sg->geom);
    return res;
  }
  int npoints = (int) lwgeom_count_vertices(sg->geom);
  sg->vert = palloc(sizeof(POINT3D) * npoints);
  sg->pole = palloc(sizeof(POINT3D) * npoints);
  sg->lune1 = palloc(sizeof(POINT3D) * npoints);
  sg->lune2 = palloc(sizeof(POINT3D) * npoints);
  if (! geogsegmgeog_add(sg, sg->geom))
  {
    pfree(sg->vert); pfree(sg->pole); pfree(sg->lune1); pfree(sg->lune2);
    lwgeom_free(sg->geom);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "The geography must be a point, a line, a polygon or a collection of them");
    return NULL;
  }
  int maxfrac = geogsegmgeog_maxfractions(sg);
  gg.frac = palloc(sizeof(double) * (maxfrac + 1));
  /* Two extrema per sinusoid and period, of a vertex or an edge */
  gg.ext = palloc(sizeof(double) * (6 * (sg->nvert + sg->nedge) + 1));
  /* A segment yields a piece and an instant per fraction, and its bounds */
  Temporal *result = tdwithin_loop(&tdwithin_geogpointgeog_inst,
    &tdwithin_geogpointgeog_segm, 2 * maxfrac + 4, 2, &gg, temp, NULL,
    PointerGetDatum(gs));
  pfree(sg->vert); pfree(sg->pole); pfree(sg->lune1); pfree(sg->lune2);
  pfree(gg.frac); pfree(gg.ext);
  lwgeom_free(sg->geom);
  return result;
}

/* The periods at which a temporal geography point with linear interpolation
 * lies on a polygonal geography, or on its boundary, NULL where there is none
 * @errval false
 */
static bool
tgeogpoint_geog_on_periods(const Temporal *temp, const GSERIALIZED *gs,
  const LWGEOM *geom, bool boundary, SpanSet **result)
{
  /* The surface plays no role at a distance of zero */
  Temporal *on = tdwithin_tgeogpoint_geog_exact(temp, gs, geom, 0.0,
    WGS84_RADIUS, WGS84_RADIUS, boundary);
  if (! on)
    return false;
  *result = tbool_when_true(on);
  pfree(on);
  return true;
}

/**
 * @brief Return in @p result the periods at which a polygonal geography
 * covers, contains or touches a temporal geography point, NULL where there is
 * none, as the temporal relationships and the restriction state them
 * @details The geodetic twin of the planar relationships. A point with linear
 * interpolation is covered at the whole microseconds at which it lies on the
 * geography, as #tintersects_tgeo_geo states them. It touches the geography
 * where it lies on the boundary, a line: it follows an edge at the whole
 * microseconds at which it lies on it, and crosses one at the microsecond
 * nearest to the instant. It is contained where it is covered and does not
 * touch. Any other point has a position at each instant alone and is read by
 * #tgeogpoint_geog_periods, as are the ever and always relationships, which
 * hold over continuous time whether or not a whole microsecond does
 * @param[in] temp Temporal geodetic value
 * @param[in] gs Geography, not empty
 * @param[in] rel Relationship: #COVERS, #CONTAINS or #TOUCHES
 * @param[out] result Periods
 * @pre The arguments have the same SRID
 * @errval false
 */
bool
tgeogpoint_geog_rel_periods(const Temporal *temp, const GSERIALIZED *gs,
  spatialRel rel, SpanSet **result)
{
  assert(temp); assert(gs); assert(MEOS_FLAGS_GET_GEODETIC(temp->flags));
  assert(rel == COVERS || rel == CONTAINS || rel == TOUCHES);
  uint32_t gstype = gserialized_get_type(gs);
  if (! tpoint_type(temp->temptype) || temp->subtype == TINSTANT ||
      ! MEOS_FLAGS_LINEAR_INTERP(temp->flags) ||
      (gstype != POLYGONTYPE && gstype != MULTIPOLYGONTYPE))
    return tgeogpoint_geog_periods(temp, gs, rel, result);

  *result = NULL;
  /* Bounding box test */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (! geo_set_stbox(gs, &box2))
    return false;
  if (geog_stboxes_apart(&box1, &box2))
    return true;

  LWGEOM *geom = lwgeom_from_gserialized(gs);
  if (! geom)
    return false;
  SpanSet *covered = NULL, *boundary = NULL;
  bool ok = (rel == TOUCHES ||
      tgeogpoint_geog_on_periods(temp, gs, geom, false, &covered)) &&
    (rel == COVERS || (rel == CONTAINS && ! covered) ||
      tgeogpoint_geog_on_periods(temp, gs, geom, true, &boundary));
  lwgeom_free(geom);
  if (ok && rel == CONTAINS && covered && boundary)
    *result = minus_spanset_spanset(covered, boundary);
  else if (ok)
  {
    *result = (rel == TOUCHES) ? boundary : covered;
    if (rel == TOUCHES)
      boundary = NULL;
    else
      covered = NULL;
  }
  if (covered)
    pfree(covered);
  if (boundary)
    pfree(boundary);
  return ok;
}

/*****************************************************************************
 * Temporal dwithin
 *****************************************************************************/

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geo and
 * a geometry are within a distance
 * @details The temporal `tdwithin` relationship is computed as follows:
 * - For temporal points, compute the instants in which the temporal sequence
 *   has a distance `d` from the geometry, which amounts to solve the equation
 *   `distance(seg(t), geo) = d` for each segment `seg` of the sequence. The
 *   distance is in 3D when both arguments have Z, and in 2D otherwise.
 * - For temporal geometries, compute the relationship at each instant using
 *   the lifting infrastructure.
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #edwithin_tgeo_geo reads it
 * @csqlfn #Tdwithin_tgeo_geo()
 * @note A temporal geography point with linear interpolation is answered from
 * the crossings of its geodetic distance to the geography, which a segment may
 * cross several times
 */
Temporal *
tdwithin_tgeo_geo(const Temporal *temp, const GSERIALIZED *gs, double dist,
  bool spheroid)
{
  /* Ensure the validity of the arguments. ensure_valid_tspatial_geo
   * already enforces that the temporal geo and the geometry have the
   * same geodetic flag, so geodetic coordinates are supported here the
   * same way as in #Tdistance_tgeo_geo. Non-point geometries are routed
   * through the polygonal buffer below. */
  if (! ensure_finite(dist))
    return NULL;
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(temp->flags);
  if (! ensure_valid_tspatial_geo(temp, gs) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;
  /* An empty geometry has no point, so it meets no value at any instant */
  if (gserialized_is_empty(gs))
    return temporal_from_base_temp(BoolGetDatum(false), T_TBOOL, temp);

  /* Operands of different dimensions read the dimensions both have */
  if (! geodetic)
  {
    const Temporal *t;
    const GSERIALIZED *g;
    void *flat = tgeo_geo_common_dims(temp, gs, &t, &g);
    if (! t || ! g)
      return NULL;
    if (flat)
    {
      Temporal *res = tdwithin_tgeo_geo(t, g, dist, spheroid);
      pfree(flat);
      return res;
    }
  }

  /* A temporal geography point moving along great circles and a geography
   * that is not a point are within the distance between the crossings of
   * their distance, on the sphere or on the spheroid */
  if (tpoint_type(temp->temptype) && geodetic && temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
      gserialized_get_type(gs) != POINTTYPE)
    return tdwithin_tgeogpoint_geog(temp, gs, dist, spheroid);

  /* A temporal geography point moving along great circles and a geography
   * point are within the distance between the crossings of their geodetic
   * distance; at a distance of zero they are where they are equal */
  if (tpoint_type(temp->temptype) && MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      temp->subtype != TINSTANT && MEOS_FLAGS_LINEAR_INTERP(temp->flags))
    return (dist == 0.0) ?
      tcomp_temporal_base(temp, PointerGetDatum(gs), &datum2_eq) :
      tdwithin_tgeogpoint_geogpoint(temp, NULL, gs, dist, spheroid);

  /* A temporal geometry point passes a point at one instant, which the
   * intersection dates to the nearest microsecond */
  if (dist == 0.0 && temp->temptype == T_TGEOMPOINT &&
      temp->subtype != TINSTANT && MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
      gserialized_get_type(gs) == POINTTYPE)
    return tinterrel_tgeo_geo(temp, gs, TINTERSECTS);

  /* A temporal geometry point against a geometry that is not a point */
  if (tpoint_type(temp->temptype) && gserialized_get_type(gs) != POINTTYPE &&
      ! geodetic)
  {
    bool linear = temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags);
    /* A point moving in 2D takes the native within engine for the geometries
     * the clip engine supports, curves included. It solves the periods within
     * the distance of each segment in closed form, as the engine of the
     * temporal circular buffers does for a moving disc. */
    if (linear && ! MEOS_FLAGS_GET_Z(temp->flags) && ! FLAGS_GET_Z(gs->gflags))
    {
      LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
      if (! lwgeom)
        return NULL;
      bool supported = geom_meos_coverage(lwgeom) == 1;
      lwgeom_free(lwgeom);
      if (supported)
        return tpoint_linear_dwithin_geom(temp, gs, dist);
    }
    /* A zero distance is the intersection relationship, which the buffer below
     * cannot express: the buffer of a geometry of a lower dimension than a
     * surface by a zero distance is empty, and an empty geometry carries no
     * relationship */
    if (dist == 0.0)
      return tinterrel_tgeo_geo(temp, gs, TINTERSECTS);
    if (linear && MEOS_FLAGS_GET_Z(temp->flags) && FLAGS_GET_Z(gs->gflags))
      return tpoint_linear_dwithin_geom3d(temp, gs, dist);
    /* Where the clip engine does not support the geometry, the point is within
     * the distance in 2D where it intersects the buffer of the geometry */
    if (linear)
    {
      GSERIALIZED *buffer = geom_buffer(gs, dist, "");
      if (! buffer)
        return NULL;
      Temporal *result = tinterrel_tgeo_geo(temp, buffer, TINTERSECTS);
      pfree(buffer);
      return result;
    }
    /* A point that is constant between its instants takes the lifting below,
     * as #ea_dwithin_tgeo_geo_intl does: it reads the distance at each
     * instant, in 3D for two arguments in 3D, and needs no buffer, whose
     * exact computation is costly for curves */
  }

  /* Determine the distance and the turning point functions to be applied.
   * The selectors choose the geodetic dwithin for geodetic coordinates and the
   * 2D/3D planar dwithin otherwise, mirroring how Tdistance_tgeo_geo selects
   * its distance function. A temporal point against a point geometry carries a
   * point pair at every instant, whose distance is a question about the four
   * coordinates, so it takes the exact sign of #point_within_distance_sign
   * rather than the generic any-geometry entry; this is the twin of the choice Tdwithin_tgeo_tgeo
   * makes for two temporal points. The geometry here is never empty, the
   * validity check above returning on an empty one. */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  geo_dwithin_lfinfo_geo(temp->flags, gs->gflags, dist, spheroid, &lfinfo);
  if (tpoint_type(temp->temptype) && gserialized_get_type(gs) == POINTTYPE)
    lfinfo.func = pt_dwithin_fn_geo(temp->flags, gs->gflags);
  lfinfo.tpfn_temp_at = &tpointsegm_tdwithin_at;
  /* Call the generic function passing the two functions as arguments */
  return tdwithin_tspatial_spatial(temp, PointerGetDatum(gs), &lfinfo,
    &tpointsegm_tdwithin_turnpt);
}

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether a temporal geo and a
 * geometry are within a distance
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #tdwithin_tgeo_geo reads it
 * @csqlfn #Tdwithin_geo_tgeo()
 */
Temporal *
tdwithin_geo_tgeo(const GSERIALIZED *gs, const Temporal *temp, double dist,
  bool spheroid)
{
  if (! ensure_finite(dist))
    return NULL;
  return tdwithin_tgeo_geo(temp, gs, dist, spheroid);
}

/*****************************************************************************/

/**
 * @brief Return a temporal Boolean that states whether two temporal geos
 * are within a distance
 * @pre The spatiotemporal values are synchronized.
 */
Temporal *
tdwithin_tspatial_tspatial(const Temporal *sync1, const Temporal *sync2,
  LiftedFunctionInfo *lfinfo, tpfunc_temp tpfn)
{
  assert(sync1); assert(sync2);
  Temporal *result;
  assert(temptype_subtype(sync1->subtype));
  switch (sync1->subtype)
  {
    case TINSTANT:
    {
      Datum value1 = tinstant_value_p((TInstant *) sync1);
      Datum value2 = tinstant_value_p((TInstant *) sync2);
      result = (Temporal *) tinstant_make(tfunc_base_base(value1, value2,
        lfinfo), T_TBOOL, ((TInstant *) sync1)->t);
      break;
    }
    case TSEQUENCE:
    {
      interpType interp1 = MEOS_FLAGS_GET_INTERP(sync1->flags);
      interpType interp2 = MEOS_FLAGS_GET_INTERP(sync2->flags);
      if (interp1 == LINEAR || interp2 == LINEAR)
        result = tdwithin_planar(sync1, sync2, (Datum) 0, lfinfo, tpfn);
      else
      {
        /* Both sequences have either discrete or step interpolation */
        result = tspatialrel_tspatial_tspatial(sync1, sync2, lfinfo->param,
          lfinfo->func, lfinfo->numparam, INVERT_NO);
      }
      break;
    }
    default: /* TSEQUENCESET */
    {
      interpType interp1 = MEOS_FLAGS_GET_INTERP(sync1->flags);
      interpType interp2 = MEOS_FLAGS_GET_INTERP(sync2->flags);
      if (interp1 == LINEAR || interp2 == LINEAR)
        result = tdwithin_planar(sync1, sync2, (Datum) 0, lfinfo, tpfn);
      else
      {
        /* Both sequence sets have step interpolation */
        result = tspatialrel_tspatial_tspatial(sync1, sync2, lfinfo->param,
          lfinfo->func, lfinfo->numparam, INVERT_NO);
      }
    }
  }
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_rel_temp
 * @brief Return a temporal Boolean that states whether two temporal geos
 * are within a distance
 * @details The temporal `tdwithin` relationship is computed as follows:
 * - For temporal points, compute the instants at which two temporal sequences
 *   have a distance `d` between each other, which amounts to solve the
 *   equation `distance(seg1(t), seg2(t)) = d` for each pair of synchronized
 *   segments `seg1`, `seg2`.
 * - For temporal geometries, compute the relationship at each instant with the
 *   lifting infrastructure.
 * @param[in] temp1,temp2 Temporal geos
 * @param[in] dist Distance
 * @param[in] spheroid True when measuring on the spheroid, false on the
 * sphere, read for geographies only, as #edwithin_tgeo_tgeo reads it
 * @csqlfn #Tdwithin_tgeo_tgeo()
 * @note Two temporal geography points are answered from the crossings of
 * their geodetic distance, which a pair of segments may cross several times
 */
Temporal *
tdwithin_tgeo_tgeo(const Temporal *temp1, const Temporal *temp2, double dist,
  bool spheroid)
{
  /* Ensure the validity of the arguments */
  if (! ensure_finite(dist))
    return NULL;
  if (! ensure_valid_tgeo_tgeo(temp1, temp2) ||
      ! ensure_not_negative_datum(Float8GetDatum(dist), T_FLOAT8))
    return NULL;

  Temporal *sync1, *sync2;
  /* Return false if the temporal geos do not intersect in time
   * The operation is synchronization without adding crossings */
  if (! intersection_temporal_temporal(temp1, temp2, SYNCHRONIZE_NOCROSS,
      &sync1, &sync2))
    return NULL;

  /* Two temporal geography points, one of which moves along great circles,
   * are within the distance between the crossings of their geodetic
   * distance */
  if (tpoint_type(sync1->temptype) && MEOS_FLAGS_GET_GEODETIC(sync1->flags) &&
      sync1->subtype != TINSTANT && (MEOS_FLAGS_LINEAR_INTERP(sync1->flags) ||
        MEOS_FLAGS_LINEAR_INTERP(sync2->flags)))
  {
    /* At a distance of zero they are where they are equal */
    Temporal *result = (dist == 0.0) ?
      tcomp_temporal_temporal(temp1, temp2, &datum2_eq) :
      tdwithin_tgeogpoint_geogpoint(sync1, sync2, NULL, dist, spheroid);
    pfree(sync1); pfree(sync2);
    return result;
  }

  /* Call the generic function passing the distance and the turning point
   * functions to be applied */
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  geo_dwithin_lfinfo(sync1->flags, sync2->flags, dist, spheroid, &lfinfo);
  /* A temporal point carries a point at every instant, so the pair is answered
   * by the exact sign of #point_within_distance_sign rather than by the
   * generic any-geometry entry */
  if (tpoint_type(sync1->temptype) && tpoint_type(sync2->temptype))
    lfinfo.func = pt_dwithin_fn(sync1->flags, sync2->flags);
  lfinfo.tpfn_temp_at = &tpointsegm_tdwithin_at;
  Temporal *result = tdwithin_tspatial_tspatial(sync1, sync2, &lfinfo,
    &tpointsegm_tdwithin_turnpt);
  pfree(sync1); pfree(sync2);
  return result;
}

/*****************************************************************************/
