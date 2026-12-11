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
 * @brief Bounding box operators for temporal geos
 * @details These operators test the bounding boxes of temporal points, which
 * are an `STBox`, where the *x*, *y*, and optional *z* coordinates are for the
 * space (value) dimension and the *t* coordinate is for the time dimension.
 * The following operators are defined: `overlaps`, `contains`, `contained`,
 * `same`.
 *
 * The operators consider as many dimensions as they are shared in both
 * arguments: only the space dimension, only the time dimension, or both
 * the space and the time dimensions.
 */

#include "temporal/tcellindex.h"
#include "geo/tspatial_boxops.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <utils/timestamp.h>
/* PostGIS */
#include <liblwgeom.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/temporal.h"
#include "temporal/temporal_boxops.h"
#include "temporal/bbox_index.h"
#include "geo/stbox.h"
#include "geo/stbox_index.h"
#include "geo/tgeo.h"
#include "geo/tgeo_spatialfuncs.h"
#if CBUFFER
  #include "cbuffer/tcbuffer_boxops.h"
#endif
#if H3
  #include "h3/th3index_boxops.h"
#endif
#if NPOINT
  #include "npoint/tnpoint_boxops.h"
#endif
#if POSE
  #include "pose/pose.h"
  #include "pose/posechain.h"
  #include "pose/tpose_boxops.h"
  #include "pose/tposechain_boxops.h"
#endif
#if QUADBIN
  #include "quadbin/tquadbin_boxops.h"
#endif
#if S2CELL
  #include "s2cell/ts2cell_boxops.h"
#endif
#if RGEO
  #include "rgeo/trgeo.h"
  #include "rgeo/trgeo_boxops.h"
  #include "rgeo/trgeo_inst.h"
#endif

extern void ll2cart(const POINT2D *g, POINT3D *p);
extern int edge_calculate_gbox(const POINT3D *A1, const POINT3D *A2, GBOX *gbox);

/*****************************************************************************
 * Functions computing the bounding box at the creation of a temporal point
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return in the last argument the spatiotemporal box of a temporal geo
 * instant
 * @param[in] inst Temporal instant
 * @param[out] bbox Spatiotemporal box
 */
void
tgeoinst_set_stbox(const TInstant *inst, STBox *bbox)
{
  assert(tgeo_type_all(inst->temptype));
  const GSERIALIZED *gs = DatumGetGserializedP(tinstant_value_p(inst));
  geo_set_stbox(gs, bbox);
  span_set(TimestampTzGetDatum(inst->t), TimestampTzGetDatum(inst->t),
    true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &bbox->period);
  MEOS_FLAGS_SET_T(bbox->flags, true);
  return;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return in the last argument the spatiotemporal box of a temporal 
 * spatial instant
 * @param[in] inst Temporal value
 * @param[out] box Result
 */
void
tspatialinst_set_stbox(const TInstant *inst, STBox *box)
{
  assert(inst); assert(temporal_type(inst->temptype)); assert(box);
  if (tgeo_type_all(inst->temptype))
    tgeoinst_set_stbox(inst, (STBox *) box);
#if CBUFFER
  else if (inst->temptype == T_TCBUFFER)
    tcbufferinst_set_stbox(inst, (STBox *) box);
#endif
#if H3
  else if (inst->temptype == T_TH3INDEX)
    th3indexinst_set_stbox(inst, (STBox *) box);
#endif
#if NPOINT
  else if (inst->temptype == T_TNPOINT)
    tnpointinst_set_stbox(inst, (STBox *) box);
#endif
#if POSE
  else if (inst->temptype == T_TPOSE)
    tposeinst_set_stbox(inst, (STBox *) box);
  else if (inst->temptype == T_TPOSECHAIN)
    tposechaininst_set_stbox(inst, (STBox *) box);
#endif
#if QUADBIN
  else if (inst->temptype == T_TQUADBIN)
    tquadbininst_set_stbox(inst, (STBox *) box);
#endif
#if S2CELL
  else if (inst->temptype == T_TS2CELL)
    ts2cellinst_set_stbox(inst, (STBox *) box);
#endif
#if RGEO
  else if (inst->temptype == T_TRGEOMETRY)
    /* The value of a rigid geometry is a body placed by a pose, so its box is
     * the box of that body and not of the position the pose names */
    trgeoinst_set_stbox(trgeoinst_geom_p(inst), inst, (STBox *) box);
#endif
  else
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown temporal type for bounding box function: %s",
      meostype_name(inst->temptype));
  return;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return in the last argument the spatiotemporal box of a temporal
 * spatial sequence
 * @param[in] seq Temporal sequence
 * @param[out] bbox Spatiotemporal box
 * @note The function copes with both temporal points and temporal network
 * points
 */
void
tspatialseq_set_stbox(const TSequence *seq, STBox *bbox)
{
  assert(seq); assert(bbox); assert(tspatial_type(seq->temptype));
  memcpy(bbox, TSEQUENCE_BBOX_PTR(seq), sizeof(STBox));
  return;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return in the last argument the spatiotemporal box of a temporal
 * spatial sequence set
 * @param[in] ss Temporal sequence set
 * @param[out] bbox Spatiotemporal box
 * @note The function copes with both temporal points and temporal network
 * points
 */
void
tspatialseqset_set_stbox(const TSequenceSet *ss, STBox *bbox)
{
  assert(ss); assert(bbox); assert(tspatial_type(ss->temptype));
  memcpy(bbox, TSEQUENCESET_BBOX_PTR(ss), sizeof(STBox));
  return;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return in the last argument the spatiotemporal box of an array of
 * temporal geo instants
 * @param[in] instants Temporal instant values
 * @param[in] count Number of elements in the output array
 * @param[out] box Spatiotemporal box
 * @note Temporal instant values do not have a precomputed bounding box
 */
void
tgeoinstarr_set_stbox(TInstant **instants, int count, STBox *box)
{
  assert(instants); assert(box);
  /* Initialize the bounding box with the first instant */
  tgeoinst_set_stbox(instants[0], box);
  /* Prepare for the iteration */
  bool hasz = MEOS_FLAGS_GET_Z(instants[0]->flags);
  bool geodetic = MEOS_FLAGS_GET_GEODETIC(instants[0]->flags);
  for (int i = 1; i < count; i++)
  {
    STBox box1;
    const GSERIALIZED *gs = DatumGetGserializedP(tinstant_value_p(instants[i]));
    geo_set_stbox(gs, &box1);
    box->xmin = Min(box->xmin, box1.xmin);
    box->xmax = Max(box->xmax, box1.xmax);
    box->ymin = Min(box->ymin, box1.ymin);
    box->ymax = Max(box->ymax, box1.ymax);
    if (hasz)
    {
      box->zmin = Min(box->zmin, box1.zmin);
      box->zmax = Max(box->zmax, box1.zmax);
    }
    box->period.lower = TimestampTzGetDatum(
      Min(DatumGetTimestampTz(box->period.lower), instants[i]->t));
    box->period.upper = TimestampTzGetDatum(
      Max(DatumGetTimestampTz(box->period.upper), instants[i]->t));
  }
  MEOS_FLAGS_SET_Z(box->flags, hasz);
  MEOS_FLAGS_SET_GEODETIC(box->flags, geodetic);
  return;
}

/**
 * @brief Extend a spatiotemporal box by the geodesics a temporal point travels
 * between its instants
 * @details A geodetic point moves along the great circle between two
 * positions, so the box of the positions alone does not hold the path: a trip
 * from `Point(10 60)` to `Point(50 60)` passes through latitude 61.518762, and
 * one whose endpoints lie more than half the globe apart in longitude crosses
 * the antimeridian. A box that does not hold the path answers no for a box the
 * trip meets, which every operator and every index reading the box then
 * answers too. A step interpolation holds each position until the next, so its
 * box is the box of the positions.
 * @param[in] instants Temporal instants
 * @param[in] count Number of instants
 * @param[inout] box Spatiotemporal box
 */
static void
tgeoinstarr_extend_stbox_geodetic(TInstant **instants, int count, STBox *box)
{
  assert(instants); assert(box); assert(count > 0);
  for (int i = 1; i < count; i++)
  {
    const GSERIALIZED *gs1 =
      DatumGetGserializedP(tinstant_value_p(instants[i - 1]));
    const GSERIALIZED *gs2 =
      DatumGetGserializedP(tinstant_value_p(instants[i]));
    if (gserialized_get_type(gs1) != POINTTYPE ||
        gserialized_get_type(gs2) != POINTTYPE)
      continue;
    const POINT2D *p1 = GSERIALIZED_POINT2D_P(gs1);
    const POINT2D *p2 = GSERIALIZED_POINT2D_P(gs2);
    dggs_lonlat_segment_extend_box(p1->x, p1->y, p2->x, p2->y, &box->xmin,
      &box->ymin, &box->xmax, &box->ymax);
  }
  return;
}

/**
 * @brief Set a bounding box from an array of spatiotemporal instant values
 * @param[in] instants Temporal instants
 * @param[in] count Number of elements in the array
 * @param[in] lower_inc,upper_inc Period bounds
 * @param[in] interp Interpolation
 * @param[out] box Bounding box
 */
void
tspatialinstarr_set_stbox(TInstant **instants, int count, bool lower_inc,
  bool upper_inc, interpType interp, void *box)
{
  MeosType temptype = instants[0]->temptype;
  assert(tspatial_type(temptype));
  if (tgeo_type_all(temptype))
  {
    tgeoinstarr_set_stbox(instants, count, (STBox *) box);
    if (count > 1 && interp == LINEAR &&
        MEOS_FLAGS_GET_GEODETIC(instants[0]->flags))
      tgeoinstarr_extend_stbox_geodetic(instants, count, (STBox *) box);
  }
#if CBUFFER
  else if (temptype == T_TCBUFFER)
    tcbufferinstarr_set_stbox(instants, count, (STBox *) box);
#endif
#if H3
  else if (temptype == T_TH3INDEX)
    th3indexinstarr_set_stbox(instants, count, (STBox *) box);
#endif
#if NPOINT
  else if (temptype == T_TNPOINT)
    tnpointinstarr_set_stbox(instants, count, interp, (STBox *) box);
#endif
#if POSE
  else if (temptype == T_TPOSE)
    tposeinstarr_set_stbox(instants, count, (STBox *) box);
  else if (temptype == T_TPOSECHAIN)
    tposechaininstarr_set_stbox(instants, count, (STBox *) box);
#endif
#if QUADBIN
  else if (temptype == T_TQUADBIN)
    tquadbininstarr_set_stbox(instants, count, (STBox *) box);
#endif
#if S2CELL
  else if (temptype == T_TS2CELL)
    ts2cellinstarr_set_stbox(instants, count, (STBox *) box);
#endif
#if RGEO
  else if (temptype == T_TRGEOMETRY)
    tposeinstarr_set_stbox(instants, count, (STBox *) box);
#endif
  else
  {
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown temporal type for bounding box function: %s",
      meostype_name(temptype));
    return;
  }
  /* Set the lower_inc and upper_inc bounds of the period at the beginning
   * of the bounding box */
  Span *s = (Span *) box;
  s->lower_inc = lower_inc;
  s->upper_inc = upper_inc;
  return;
}

/**
 * @brief Expand the bounding box of a temporal point sequence with an instant
 * @param[in] seq Temporal sequence
 * @param[in] inst Temporal instant
 */
void
tgeoseq_expand_stbox(TSequence *seq, const TInstant *inst)
{
  assert(seq); assert(inst);
  STBox box;
  tgeoinst_set_stbox(inst, &box);
  stbox_expand(&box, (STBox *) TSEQUENCE_BBOX_PTR(seq));
  /* The instant adds the geodesic from the last position of the sequence to
   * its own, which the box of the two positions does not hold */
  if (seq->count > 0 && MEOS_FLAGS_LINEAR_INTERP(seq->flags) &&
      MEOS_FLAGS_GET_GEODETIC(seq->flags))
  {
    TInstant *instants[2];
    instants[0] = (TInstant *) TSEQUENCE_INST_N(seq, seq->count - 1);
    instants[1] = (TInstant *) inst;
    tgeoinstarr_extend_stbox_geodetic(instants, 2,
      (STBox *) TSEQUENCE_BBOX_PTR(seq));
  }
  return;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Expand the bounding box of a spatiotemporal sequence with an
 * additional instant
 * @param[inout] seq Temporal sequence
 * @param[in] inst Temporal instant
 */
void
tspatialseq_expand_stbox(TSequence *seq, const TInstant *inst)
{
  assert(tspatial_type(seq->temptype));
  if (tgeo_type_all(seq->temptype))
    tgeoseq_expand_stbox(seq, inst);
#if CBUFFER
  else if (seq->temptype == T_TCBUFFER)
    tcbufferseq_expand_stbox(seq, inst);
#endif
#if H3
  else if (seq->temptype == T_TH3INDEX)
    th3indexseq_expand_stbox(seq, inst);
#endif
#if NPOINT
  else if (seq->temptype == T_TNPOINT)
    tnpointseq_expand_stbox(seq, inst);
#endif
#if POSE
  else if (seq->temptype == T_TPOSE)
    tposeseq_expand_stbox(seq, inst);
  else if (seq->temptype == T_TPOSECHAIN)
    tposechainseq_expand_stbox(seq, inst);
#endif
#if QUADBIN
  else if (seq->temptype == T_TQUADBIN)
    tquadbinseq_expand_stbox(seq, inst);
#endif
#if S2CELL
  else if (seq->temptype == T_TS2CELL)
    ts2cellseq_expand_stbox(seq, inst);
#endif
#if RGEO
  else if (seq->temptype == T_TRGEOMETRY)
    tposeseq_expand_stbox(seq, inst);
#endif
  else
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown temporal type for bounding box function: %s",
      meostype_name(seq->temptype));
  return;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return in the last argument the spatiotemporal box of an array of
 * temporal geo sequences
 * @param[in] sequences Temporal instant values
 * @param[in] count Number of elements in the output array
 * @param[out] box Spatiotemporal box
 */
void
tspatialseqarr_set_stbox(TSequence **sequences, int count, STBox *box)
{
  assert(sequences); assert(box);
  memcpy(box, TSEQUENCE_BBOX_PTR(sequences[0]), sizeof(STBox));
  for (int i = 1; i < count; i++)
  {
    const STBox *box1 = TSEQUENCE_BBOX_PTR(sequences[i]);
    stbox_expand(box1, box);
  }
  return;
}

/**
 * @brief Set a bounding box from an array of spatial set values
 * @param[in] values Values
 * @param[in] basetype Type of the values
 * @param[in] count Number of elements in the array
 * @param[out] box Bounding box
 * @note Currently, only spatial set types have bounding box
 */
void
spatialarr_set_bbox(const Datum *values, MeosType basetype, int count,
  void *box)
{
  assert(spatial_basetype(basetype));
  if (geo_basetype(basetype))
    geoarr_set_stbox(values, count, (STBox *) box);
#if CBUFFER
  else if (basetype == T_CBUFFER)
    cbufferarr_set_stbox(values, count, (STBox *) box);
#endif
#if H3
  else if (basetype == T_H3INDEX)
    h3indexarr_set_stbox(values, count, (STBox *) box);
#endif
#if NPOINT
  else if (basetype == T_NPOINT)
    npointarr_set_stbox(values, count, (STBox *) box);
#endif
#if POSE
  else if (basetype == T_POSE)
    posearr_set_stbox(values, count, (STBox *) box);
  else if (basetype == T_POSECHAIN)
    posechainarr_set_stbox(values, count, (STBox *) box);
#endif
#if QUADBIN
  else if (basetype == T_QUADBIN)
    quadbinarr_set_stbox(values, count, (STBox *) box);
#endif
#if S2CELL
  else if (basetype == T_S2CELL)
    s2cellarr_set_stbox(values, count, (STBox *) box);
#endif
  else
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown set type for computing the bounding box: %s",
      meostype_name(basetype));
  return;
}

/*****************************************************************************
 * Boxes functions
 * These functions can be used for defining MultiEntry Search Trees indexes
 * https://www.pgcon.org/2014/schedule/events/696.en.html
 * https://github.com/MobilityDB/mest
 *****************************************************************************/

/* GENERATED-BOXSPLIT-BEGIN tgeo — tools/codegen/inherited/generate.py from templates/boxsplit.c.tmpl; DO NOT EDIT BY HAND;
 * edit the template + manifest.d/boxsplit.yaml and re-run. */
/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return a singleton array of spatiotemporal boxes from a
 * temporal geo instant
 * @param[in] inst Temporal instant
 */
STBox *
tgeoinst_stboxes(const TInstant *inst)
{
  assert(inst); assert(tspatial_type(inst->temptype));
  /* One bounding box per instant */
  STBox *result = palloc(sizeof(STBox));
  tspatialinst_set_stbox(inst, &result[0]);
  return result;
}

/**
 * @brief Return an array of spatiotemporal boxes from the instants
 * of a temporal geo sequence with discrete interpolation
 * @param[in] seq Temporal sequence
 */
static STBox *
tgeoseq_disc_stboxes(const TSequence *seq)
{
  assert(seq); assert(tspatial_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  /* One bounding box per instant */
  STBox *result = palloc(sizeof(STBox) * seq->count);
  for (int i = 0; i < seq->count; i++)
    tspatialinst_set_stbox(TSEQUENCE_INST_N(seq, i), &result[i]);
  return result;
}

/**
 * @brief Return an array of spatiotemporal boxes from the segments of a
 * temporal geo sequence with continuous interpolation (iterator function)
 * @param[in] seq Temporal sequence
 * @param[out] result Array of boxes
 * @return Number of elements in the ouput array
 */
static int
tgeoseq_cont_stboxes_iter(const TSequence *seq, STBox *result)
{
  assert(seq); assert(result); assert(tspatial_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    tsequence_set_bbox_slice(seq, 0, 0, &result[0]);
    return 1;
  }

  /* One bounding box per segment */
  for (int i = 0; i < seq->count - 1; i++)
    tsequence_set_bbox_slice(seq, i, i + 1, &result[i]);
  return seq->count - 1;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes from the instants or segments
 * of a temporal geo sequence
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @param[in] seq Temporal sequence
 * @param[out] count Number of elements in the output array
 */
STBox *
tgeoseq_stboxes(const TSequence *seq, int *count)
{
  assert(seq); assert(count); assert(tspatial_type(seq->temptype));

  /* Discrete case */
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
  {
    *count = seq->count;
    return tgeoseq_disc_stboxes(seq);
  }

  /* Continuous case */
  int nboxes = (seq->count == 1) ? 1 : seq->count - 1;
  STBox *result = palloc(sizeof(STBox) * nboxes);
  *count = tgeoseq_cont_stboxes_iter(seq, result);
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes from the segments of a
 * temporal geo sequence set
 * @param[in] ss Temporal sequence set
 * @param[out] count Number of elements in the output array
 */
STBox *
tgeoseqset_stboxes(const TSequenceSet *ss, int *count)
{
  assert(ss); assert(count); assert(tspatial_type(ss->temptype));

  /* One bounding box per segment */
  STBox *result = palloc(sizeof(STBox) * ss->totalcount);
  int nboxes = 0;
  for (int i = 0; i < ss->count; i++)
    nboxes += tgeoseq_cont_stboxes_iter(TSEQUENCESET_SEQ_N(ss, i),
      &result[nboxes]);
  assert(nboxes <= ss->totalcount);
  *count = nboxes;
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes from the instants or segments
 * of a temporal geo, its arguments valid
 * @details The internal twin of #tgeo_stboxes, which an index calls
 * @param[in] temp Temporal geo
 * @param[out] count Number of values of the output array
 */
STBox *
tgeo_stboxes_intl(const Temporal *temp, int *count)
{
  assert(temp); assert(count); assert(tspatial_type(temp->temptype));
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      *count = 1;
      return tgeoinst_stboxes((TInstant *) temp);
    case TSEQUENCE:
      return tgeoseq_stboxes((TSequence *) temp, count);
    default: /* TSEQUENCESET */
      return tgeoseqset_stboxes((TSequenceSet *) temp, count);
  }
}

/**
 * @ingroup meos_geo_bbox_split
 * @brief Return an array of spatiotemporal boxes from the instants or segments
 * of a temporal geo
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @param[in] temp Temporal geo
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Tgeo_stboxes()
 */
STBox *
tgeo_stboxes(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL);
  return tgeo_stboxes_intl(temp, count);
}

/*****************************************************************************/

/**
 * @brief Return an array of N spatiotemporal boxes from the instants
 * of a temporal geo sequence with discrete interpolation
 * @param[in] seq Temporal sequence
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 */
static STBox *
tgeoseq_disc_split_n_stboxes(const TSequence *seq, int box_count, int *count)
{
  assert(seq); assert(count); assert(tspatial_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  assert(box_count > 0);

  /* One bounding box per instant */
  if (seq->count <= box_count)
  {
    *count = seq->count;
    return tgeoseq_disc_stboxes(seq);
  }

  /* One bounding box per several consecutive instants */
  STBox *result = palloc(sizeof(STBox) * box_count);
  /* Minimum number of input instants merged together in an output box */
  int size = seq->count / box_count;
  /* Number of output boxes that result from merging (size + 1) instants */
  int remainder = seq->count % box_count;
  int i = 0; /* Loop variable for input instants */
  for (int k = 0; k < box_count; k++)
  {
    int j = i + size;
    if (k < remainder)
      j++;
    tspatialinst_set_stbox(TSEQUENCE_INST_N(seq, i), &result[k]);
    for (int l = i + 1; l < j; l++)
    {
      STBox box;
      tspatialinst_set_stbox(TSEQUENCE_INST_N(seq, l), &box);
      stbox_expand(&box, &result[k]);
    }
    i = j;
  }
  assert(i == seq->count);
  *count = box_count;
  return result;
}

/**
 * @brief Return an array of N spatiotemporal boxes from the segments of a 
 * temporal geo sequence with continuous interpolation (iterator function)
 * @param[in] seq Temporal geo
 * @param[in] box_count Number of boxes
 * @param[out] result Array of boxes
 */
static int
tgeoseq_cont_split_n_stboxes_iter(const TSequence *seq, int box_count,
  STBox *result)
{
  assert(seq); assert(result); assert(tspatial_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);
  assert(box_count > 0);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    tsequence_set_bbox_slice(seq, 0, 0, &result[0]);
    return 1;
  }

  /* One bounding box per segment */
  int nsegs = seq->count - 1;
  if (nsegs <= box_count)
    return tgeoseq_cont_stboxes_iter(seq, result);

  /* One bounding box per several consecutive segments */
  /* Minimum number of input segments merged together in an output box */
  int size = nsegs / box_count;
  /* Number of output boxes that result from merging (size + 1) segments */
  int remainder = nsegs % box_count;
  int i = 0; /* Loop variable for input segments */
  for (int k = 0; k < box_count; k++)
  {
    int j = i + size;
    if (k < remainder)
      j++;
    tsequence_set_bbox_slice(seq, i, j, &result[k]);
    i = j;
  }
  assert(i == nsegs);
  return box_count;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatiotemporal boxes from the instants or
 * segments of a temporal geo sequence
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @param[in] seq Temporal sequence
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 * @return If `seq->count <= box_count`, the result contains one box
 * per instant or segment. Otherwise, consecutive instants or segments are
 * combined into a single box in the result to reach the given number of
 * boxes.
 */
STBox *
tgeoseq_split_n_stboxes(const TSequence *seq, int box_count, int *count)
{
  assert(seq); assert(count); assert(tspatial_type(seq->temptype));
  assert(box_count > 0);

  /* Discrete case */
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
    return tgeoseq_disc_split_n_stboxes(seq, box_count, count);

  /* Continuous case */
  int nboxes = (seq->count <= box_count) ?
    (seq->count == 1 ? 1 : seq->count - 1) : box_count;
  STBox *result = palloc(sizeof(STBox) * nboxes);
  *count = tgeoseq_cont_split_n_stboxes_iter(seq, box_count, result);
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatiotemporal boxes from the segments of a
 * temporal geo sequence set
 * @param[in] ss Temporal sequence set
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 * @return If `ss->totalcount <= box_count`, the result contains one box per
 * segment. Otherwise, consecutive input segments are combined into a single box
 * in
 * the result to reach the given number of boxes.
 */
STBox *
tgeoseqset_split_n_stboxes(const TSequenceSet *ss, int box_count, int *count)
{
  assert(ss); assert(count); assert(tspatial_type(ss->temptype));
  assert(box_count > 0);

  /* One bounding box per segment */
  if (ss->totalcount <= box_count)
    return tgeoseqset_stboxes(ss, count);

  /* At most box_count boxes, the segments being more */
  STBox *result = palloc(sizeof(STBox) * box_count);

  /* Number of bounding boxes per composing sequence determined from the
   * proportion of seq->count and ss->totalcount */
  if (ss->count <= box_count)
  {
    int nboxes1 = 0;
    for (int i = 0; i < ss->count; i++)
    {
      bool end = false;
      const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
      int nboxes_seq = (int) (box_count * seq->count * 1.0 / ss->totalcount);
      if (! nboxes_seq)
        nboxes_seq = 1;
      if (nboxes_seq + nboxes1 >= box_count)
      {
        end = true;
        nboxes_seq = box_count - nboxes1;
      }
      nboxes1 += tgeoseq_cont_split_n_stboxes_iter(seq, nboxes_seq,
        &result[nboxes1]);
      if (end)
        break;
    }
    assert(nboxes1 <= box_count);
    *count = nboxes1;
    return result;
  }

  /* Merge consecutive sequences to reach the maximum number of boxes */
  /* Minimum number of sequences merged together in an output box */
  int size = ss->count / box_count;
  /* Number of output boxes that result from merging (size + 1) sequences */
  int remainder = ss->count % box_count;
  int i = 0; /* Loop variable for input sequences */
  for (int k = 0; k < box_count; k++)
  {
    int j = i + size;
    if (k < remainder)
      j++;
    tgeoseq_cont_split_n_stboxes_iter(TSEQUENCESET_SEQ_N(ss, i), 1,
      &result[k]);
    for (int l = i + 1; l < j; l++)
    {
      STBox box;
      tgeoseq_cont_split_n_stboxes_iter(TSEQUENCESET_SEQ_N(ss, l), 1, &box);
      stbox_expand(&box, &result[k]);
    }
    i = j;
  }
  assert(i == ss->count);
  *count = box_count;
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatiotemporal boxes obtained by merging
 * consecutive instants or segments of a temporal geo, its arguments valid
 * @details The internal twin of #tgeo_split_n_stboxes, which an index calls
 * @param[in] temp Temporal geo
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 */
STBox *
tgeo_split_n_stboxes_intl(const Temporal *temp, int box_count, int *count)
{
  assert(temp); assert(count); assert(tspatial_type(temp->temptype));
  assert(box_count > 0);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      *count = 1;
      return tgeoinst_stboxes((TInstant *) temp);
    case TSEQUENCE:
      return tgeoseq_split_n_stboxes((TSequence *) temp, box_count, count);
    default: /* TSEQUENCESET */
      return tgeoseqset_split_n_stboxes((TSequenceSet *) temp, box_count,
        count);
  }
}

/**
 * @ingroup meos_geo_bbox_split
 * @brief Return an array of N spatiotemporal boxes obtained by merging
 * consecutive instants or segments of a temporal geo
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @param[in] temp Temporal geo
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 * @errval NULL
 * @csqlfn #Tgeo_split_n_stboxes()
 */
STBox *
tgeo_split_n_stboxes(const Temporal *temp, int box_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL);
  if (! ensure_positive(box_count))
    return NULL;
  return tgeo_split_n_stboxes_intl(temp, box_count, count);
}

/*****************************************************************************
 * split_each_n_stboxes function
 *****************************************************************************/

/**
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * consecutive instants of a temporal geo sequence with discrete interpolation
 * @param[in] seq Temporal sequence
 * @param[in] elem_count Number of input instants merged into an output box
 * @param[out] count Number of elements in the output array
 */
static STBox *
tgeoseq_disc_split_each_n_stboxes(const TSequence *seq, int elem_count,
  int *count)
{
  assert(seq); assert(count); assert(tspatial_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  assert(elem_count > 0);

  int nboxes = ceil((double) seq->count / (double) elem_count);
  STBox *result = palloc(sizeof(STBox) * nboxes);
  int k = 0;
  for (int i = 0; i < seq->count; ++i)
  {
    if (i % elem_count == 0)
      tspatialinst_set_stbox(TSEQUENCE_INST_N(seq, i), &result[k++]);
    else
    {
      STBox box;
      tspatialinst_set_stbox(TSEQUENCE_INST_N(seq, i), &box);
      stbox_expand(&box, &result[k - 1]);
    }
  }
  assert(k == nboxes);
  *count = k;
  return result;
}

/**
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * consecutive segments of a temporal geo sequence (iterator function)
 * @details The sequence has continuous interpolation.
 * @param[in] seq Temporal sequence
 * @param[in] elem_count Number of input segments merged into an output box
 * @param[out] result Array of boxes
 * @return Number of elements in the output array
 */
static int
tgeoseq_cont_split_each_n_stboxes_iter(const TSequence *seq,
  int elem_count, STBox *result)
{
  assert(seq); assert(result); assert(tspatial_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);
  assert(elem_count > 0);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    tspatialseq_set_stbox(seq, &result[0]);
    return 1;
  }

  /* General case */
  int nboxes = ceil((double) (seq->count - 1) / (double) elem_count);
  for (int k = 0; k < nboxes; k++)
  {
    int first = k * elem_count;
    int last = Min(first + elem_count, seq->count - 1);
    tsequence_set_bbox_slice(seq, first, last, &result[k]);
  }
  return nboxes;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * consecutive instants or segments of a temporal geo sequence
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @param[in] seq Temporal sequence
 * @param[in] elem_count Number of input segments merged into an output box
 * @param[out] count Number of elements in the output array
 */
STBox *
tgeoseq_split_each_n_stboxes(const TSequence *seq, int elem_count,
  int *count)
{
  assert(seq); assert(count); assert(tspatial_type(seq->temptype));
  assert(elem_count > 0);

  if (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
    return tgeoseq_disc_split_each_n_stboxes(seq, elem_count, count);

  /* Number of instants or segments */
  int nelems = (seq->count == 1) ? 1 : seq->count - 1;
  int nboxes = ceil((double) nelems / (double) elem_count);
  STBox *result = palloc(sizeof(STBox) * nboxes);
  *count = tgeoseq_cont_split_each_n_stboxes_iter(seq, elem_count,
    result);
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * consecutive segments of a temporal geo sequence set 
 * @param[in] ss Temporal sequence set
 * @param[in] elem_count Number of input segments merged into an output box
 * @param[out] count Number of elements in the output array
 */
STBox *
tgeoseqset_split_each_n_stboxes(const TSequenceSet *ss, int elem_count,
  int *count)
{
  assert(ss); assert(count); assert(tspatial_type(ss->temptype));
  assert(elem_count > 0);

  /* Singleton sequence set */
  if (ss->count == 1)
    return tgeoseq_split_each_n_stboxes(TSEQUENCESET_SEQ_N(ss, 0),
      elem_count, count);

  /* Iterate for every composing sequence */
  int nboxes = 0;
  STBox *result = palloc(sizeof(STBox) * ss->totalcount);
  for (int i = 0; i < ss->count; ++i)
    nboxes += tgeoseq_cont_split_each_n_stboxes_iter(
      TSEQUENCESET_SEQ_N(ss, i), elem_count, &result[nboxes]);
  *count = nboxes;
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * consecutive instants or segments of a temporal geo, its arguments valid
 * @details The internal twin of #tgeo_split_each_n_stboxes, which an index
 * calls
 * @param[in] temp Temporal value
 * @param[in] elem_count Number of input instants or segments merged into an
 * output box
 * @param[out] count Number of values of the output array
 */
STBox *
tgeo_split_each_n_stboxes_intl(const Temporal *temp, int elem_count,
  int *count)
{
  assert(temp); assert(count); assert(tspatial_type(temp->temptype));
  assert(elem_count > 0);
  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      *count = 1;
      return tgeoinst_stboxes((TInstant *) temp);
    case TSEQUENCE:
      return tgeoseq_split_each_n_stboxes((TSequence *) temp, elem_count,
        count);
    default: /* TSEQUENCESET */
      return tgeoseqset_split_each_n_stboxes((TSequenceSet *) temp,
        elem_count, count);
  }
}

/**
 * @ingroup meos_geo_bbox_split
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * consecutive instants or segments of a temporal geo
 * @details The choice between instants or segments depends, respectively, on
 * whether the interpolation is discrete or continuous.
 * @param[in] temp Temporal value
 * @param[in] elem_count Number of input instants or segments merged into an
 * output box
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Tgeo_split_each_n_stboxes()
 */
STBox *
tgeo_split_each_n_stboxes(const Temporal *temp, int elem_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL);
  if (! ensure_positive(elem_count))
    return NULL;
  return tgeo_split_each_n_stboxes_intl(temp, elem_count, count);
}

/*****************************************************************************
 * merge_n_stboxes and merge_each_n_stboxes functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatiotemporal boxes obtained by merging the
 * boxes of
 * the consecutive instants or segments of a temporal geo, each time the
 * consecutive pair whose union adds the least size to theirs, its arguments
 * valid
 * @details The internal twin of #tgeo_merge_n_stboxes, which an index calls
 * @param[in] temp Temporal value
 * @param[in] box_count Number of boxes
 * @param[out] count Number of values of the output array
 */
STBox *
tgeo_merge_n_stboxes_intl(const Temporal *temp, int box_count, int *count)
{
  assert(temp); assert(count); assert(tspatial_type(temp->temptype));
  assert(box_count > 0);
  STBox *result = tgeo_stboxes_intl(temp, count);
  if (result)
    *count = bbox_merge_n(T_STBOX, result, *count, box_count, &stbox_adjust,
      &stbox_size);
  return result;
}

/**
 * @ingroup meos_geo_bbox_split
 * @brief Return an array of N spatiotemporal boxes obtained by merging the
 * boxes of
 * the consecutive instants or segments of a temporal geo, each time the
 * consecutive pair whose union adds the least size to theirs
 * @details The merge twin of #tgeo_split_n_stboxes, by #bbox_merge_n
 * @param[in] temp Temporal value
 * @param[in] box_count Number of boxes
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Tgeo_merge_n_stboxes()
 */
STBox *
tgeo_merge_n_stboxes(const Temporal *temp, int box_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL);
  if (! ensure_positive(box_count))
    return NULL;
  return tgeo_merge_n_stboxes_intl(temp, box_count, count);
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes obtained by merging the boxes
 * of the
 * consecutive instants or segments of a temporal geo, each time the consecutive
 * pair whose union adds the least size to theirs, until a box holds on
 * average a number of them, its arguments valid
 * @details The internal twin of #tgeo_merge_each_n_stboxes, which an index
 * calls
 * @param[in] temp Temporal value
 * @param[in] elem_count Number of input instants or segments merged into an
 * output box on average
 * @param[out] count Number of values of the output array
 */
STBox *
tgeo_merge_each_n_stboxes_intl(const Temporal *temp, int elem_count,
  int *count)
{
  assert(temp); assert(count); assert(tspatial_type(temp->temptype));
  assert(elem_count > 0);
  STBox *result = tgeo_stboxes_intl(temp, count);
  if (result)
    *count = bbox_merge_each_n(T_STBOX, result, *count, elem_count,
      &stbox_adjust, &stbox_size);
  return result;
}

/**
 * @ingroup meos_geo_bbox_split
 * @brief Return an array of spatiotemporal boxes obtained by merging the boxes
 * of the
 * consecutive instants or segments of a temporal geo, each time the consecutive
 * pair whose union adds the least size to theirs, until a box holds on
 * average a number of them
 * @details The merge twin of #tgeo_split_each_n_stboxes, by
 * #bbox_merge_each_n
 * @param[in] temp Temporal value
 * @param[in] elem_count Number of input instants or segments merged into an
 * output box on average
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Tgeo_merge_each_n_stboxes()
 */
STBox *
tgeo_merge_each_n_stboxes(const Temporal *temp, int elem_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL);
  if (! ensure_positive(elem_count))
    return NULL;
  return tgeo_merge_each_n_stboxes_intl(temp, elem_count, count);
}

/*****************************************************************************
 * merge_query_stboxes function
 *****************************************************************************/

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * the boxes of the consecutive instants or segments of a
 * temporal geo into those a query of the extents of a query box
 * is expected to read least, its arguments valid
 * @details The internal twin of #tgeo_merge_query_stboxes, which an index
 * calls
 * @param[in] temp Temporal value
 * @param[in] query Query box
 * @param[out] count Number of values of the output array
 */
STBox *
tgeo_merge_query_stboxes_intl(const Temporal *temp, const STBox *query,
  int *count)
{
  assert(temp); assert(query); assert(count);
  assert(tspatial_type(temp->temptype));
  assert(ensure_valid_tspatial_stbox(temp, query));
  STBox *result = tgeo_stboxes_intl(temp, count);
  if (result)
    *count = bbox_merge_query(T_STBOX, result, *count, query, &stbox_adjust,
      &stbox_query_size);
  return result;
}

/**
 * @ingroup meos_geo_bbox_split
 * @brief Return an array of spatiotemporal boxes obtained by merging
 * the boxes of the consecutive instants or segments of a
 * temporal geo into those a query of the extents of a query box
 * is expected to read least
 * @details The query twin of #tgeo_merge_n_stboxes, by #bbox_merge_query:
 * the widths of the query box are the extents of the query, its position is
 * not read, and a dimension it lacks restricts no query
 * @param[in] temp Temporal value
 * @param[in] query Query box
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Tgeo_merge_query_stboxes()
 */
STBox *
tgeo_merge_query_stboxes(const Temporal *temp, const STBox *query,
  int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, NULL); VALIDATE_NOT_NULL(query, NULL);
  if (! ensure_valid_tspatial_stbox(temp, query))
    return NULL;
  return tgeo_merge_query_stboxes_intl(temp, query, count);
}
/* GENERATED-BOXSPLIT-END tgeo */

/*****************************************************************************
 * Gboxes function
 *****************************************************************************/

/**
 * @brief Return the @p GBOX in the last argument initialized with a @p LWPOINT
 * @param[in] p Point
 * @param[in] hasz True when the box has Z dimension
 * @param[in] hasm True when the box has M dimension
 * @param[in] geodetic True when the box has geodetic coordinates
 * @param[out] box GBOX
 */
void
lwpoint_init_gbox(const POINT4D *p, bool hasz, bool hasm, bool geodetic,
  GBOX *box)
{
  assert(p); assert(box);
  /* Note: zero-fill is required here, just as in heap tuples */
  memset(box, 0, sizeof(GBOX));
  /* Initialize existing dimensions */
  box->xmin = box->xmax = p->x;
  box->ymin = box->ymax = p->y;
  if (hasz || geodetic)
    box->zmin = box->zmax = p->z;
  if (hasm)
    box->mmin = box->mmax = p->m;
  FLAGS_SET_Z(box->flags, hasz);
  FLAGS_SET_M(box->flags, hasm);
  FLAGS_SET_GEODETIC(box->flags, geodetic);
  return;
}

/**
 * @brief Return the @p GBOX in the last argument merged with a @p LWPOINT
 * @param[in] p Point
 * @param[in] hasz True when the box has Z dimension
 * @param[in] hasm True when the box has M dimension
 * @param[in] geodetic True when the box has geodetic coordinates
 * @param[out] box GBOX
 */
void
lwpoint_merge_gbox(const POINT4D *p, bool hasz, bool hasm, bool geodetic,
  GBOX *box)
{
  assert(p); assert(box);
  if (box->xmin > p->x) box->xmin = p->x;
  if (box->xmax < p->x) box->xmax = p->x;
  if (box->ymin > p->y) box->ymin = p->y;
  if (box->ymax < p->y) box->ymax = p->y;
  if (hasz || geodetic)
  {
    if (box->zmin > p->z) box->zmin = p->z;
    if (box->zmax < p->z) box->zmax = p->z;
  }
  if (hasm)
  {
    if (box->mmin > p->m) box->mmin = p->m;
    if (box->mmax < p->m) box->mmax = p->m;
  }
  return;
}

/**
 * @brief Return an array of N spatial boxes from the segments of a line
 * (iterator function)
 * @param[in] lwline Line
 * @param[out] result Spatial box
 * @param[in] geodetic True when the line is geodetic
 * @return Number of elements in the ouput array
 * @note Temporal instant values do not have a precomputed bounding box
 */
static int
line_gboxes_iter(const LWLINE *lwline, bool geodetic, GBOX *result)
{
  assert(lwline); assert(result); assert(lwline->points->npoints > 1);
  POINTARRAY *pa = lwline->points;
  int npoints = lwline->points->npoints;
  bool hasz = FLAGS_GET_Z(pa->flags);
  bool hasm = FLAGS_GET_M(pa->flags);
  const POINT4D *pt;

  /* Line has only 1 point */
  if (npoints == 1)
  {
    pt = (POINT4D *) getPoint_internal(pa, 0);
    lwpoint_init_gbox(pt, hasz, hasm, geodetic, &result[0]);
    return 1;
  }

  /* One bounding box per segment */
  pt = (POINT4D *) getPoint_internal(pa, 0);
  for (int i = 0; i < npoints - 1; i++)
  {
    lwpoint_init_gbox(pt, hasz, hasm, geodetic, &result[i]);
    pt = (POINT4D *) getPoint_internal(pa, i + 1);
    lwpoint_merge_gbox(pt, hasz, hasm, geodetic, &result[i]);
  }
  return npoints - 1;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatial boxes obtained by merging consecutive
 * segments of a line
 * @param[in] gs Line
 * @param[out] count Number of elements in the output array
 */
GBOX *
line_gboxes(const GSERIALIZED *gs, int *count)
{
  assert(gs); assert(count); assert(gserialized_get_type(gs) == LINETYPE);
  assert(! gserialized_is_empty(gs));

  bool geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  LWLINE *lwline = lwgeom_as_lwline(lwgeom_from_gserialized(gs));
  if (! lwline)
    return NULL;
  int npoints = lwline->points->npoints;
  /* No points in the point array */
  if (! npoints)
  {
    lwline_free(lwline);
    return NULL;
  }

  int nboxes = npoints == 1 ? 1 : npoints - 1;
  GBOX *result = palloc(sizeof(GBOX) * nboxes);
  *count = line_gboxes_iter(lwline, geodetic, result);
  lwline_free(lwline);
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatial boxes obtained by merging consecutive
 * segments of a multiline
 * @param[in] gs Multiline
 * @param[out] count Number of elements in the output array
 */
GBOX *
multiline_gboxes(const GSERIALIZED *gs, int *count)
{
  assert(gs); assert(count); assert(gserialized_get_type(gs) == MULTILINETYPE);
  assert(! gserialized_is_empty(gs));

  bool geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  LWMLINE *lwmline = lwgeom_as_lwmline(lwgeom_from_gserialized(gs));
  if (! lwmline)
    return NULL;
  int nlines = lwmline->ngeoms;
  /* No points in the point array */
  if (! nlines)
  {
    lwmline_free(lwmline);
    return NULL;
  }

  int totalpoints = 0;
  for (int i = 0; i < nlines; i++)
  {
    const LWLINE *lwline = lwmline->geoms[i];
    totalpoints += lwline->points->npoints;
  }
  GBOX *result = palloc(sizeof(GBOX) * totalpoints);
  /* One bounding box per segment */
  int nboxes = 0;
  for (int i = 0; i < nlines; i++)
    nboxes += line_gboxes_iter(lwmline->geoms[i], geodetic, &result[nboxes]);
  lwmline_free(lwmline);
  *count = nboxes;
  assert(nboxes <= totalpoints);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_bbox
 * @brief Return an array of N spatial boxes obtained by merging consecutive
 * segments of a (multi)line
 * @param[in] gs (Multi)line
 * @param[out] count Number of elements in the output array
 * @errval NULL
 */
GBOX *
geo_gboxes(const GSERIALIZED *gs, int *count)
{
  assert(gs); assert(count); assert(! gserialized_is_empty(gs));
  assert(mline_type(gs));
  return (gserialized_get_type(gs) == LINETYPE) ?
    line_gboxes(gs, count) : multiline_gboxes(gs, count);
}

/**
 * @ingroup meos_geo_base_bbox
 * @brief Return an array of spatial boxes from the segments of a 
 * (mult)linestring
 * @param[in] gs Geometry
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Geo_stboxes()
 */
STBox *
geo_stboxes(const GSERIALIZED *gs, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_mline_type(gs))
    return NULL;
  /* An empty geometry has no point, so it has no box */
  if (gserialized_is_empty(gs))
    return NULL;
  
  GBOX *gboxes = geo_gboxes(gs, count);
  assert(gboxes);
  int32_t srid = gserialized_get_srid(gs);
  /* A box is filled for the dimensions of its geometry, so it starts from
   * zero, as #trgeoinst_set_stbox starts its box */
  STBox *result = palloc0(sizeof(STBox) * *count);
  for (int i = 0; i < *count; i++)
    gbox_set_stbox(&gboxes[i], srid, &result[i]);
  pfree(gboxes);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return an array of N spatial boxes obtained by merging consecutive 
 * segments of a line (iterator function)
 * @param[in] lwline Line
 * @param[in] box_count Number of boxes
 * @param[in] geodetic True when the line is geodetic
 * @param[out] result Array of boxes. If `totalpoints <= box_count`, the result
 * contains one box per segment. Otherwise, consecutive input segments are
 * combined into a single box in the result to reach the given number of boxes.
 * @return Number of elements in the output array
 * @note We must pass the `geodetic` flag since `LWLINE` does not have this
 * flag set
 */
static int
line_split_n_gboxes_iter(const LWLINE *lwline, int box_count, bool geodetic,
  GBOX *result)
{
  assert(lwline); assert(result); assert(lwline->points->npoints > 1);
  assert(box_count > 0);

  POINTARRAY *pa = lwline->points;
  int npoints = lwline->points->npoints;
  bool hasz = FLAGS_GET_Z(pa->flags);
  bool hasm = FLAGS_GET_M(pa->flags);
  const POINT4D *pt;

  /* Line has only 1 point */
  if (npoints == 1)
  {
    pt = (POINT4D *) getPoint_internal(pa, 0);
    lwpoint_init_gbox(pt, hasz, hasm, geodetic, &result[0]);
    return 1;
  }

  /* One bounding box per segment */
  int nsegs = npoints - 1;
  if (nsegs <= box_count)
    return line_gboxes_iter(lwline, geodetic, result);

  /* One bounding box per several consecutive segments */
  /* Minimum number of input segments merged together in an output box */
  int size = nsegs / box_count;
  /* Number of output boxes that result from merging (size + 1) segments */
  int remainder = nsegs % box_count;
  int i = 0; /* Loop variable for input segments */
  for (int k = 0; k < box_count; k++)
  {
    int j = i + size;
    if (k < remainder)
      j++;
    assert(i < j);
    pt = (POINT4D *) getPoint_internal(pa, i);
    lwpoint_init_gbox(pt, hasz, hasm, geodetic, &result[k]);
    for (int l = i + 1; l <= j; l++)
    {
      pt = (POINT4D *) getPoint_internal(pa, l);
      lwpoint_merge_gbox(pt, hasz, hasm, geodetic, &result[k]);
    }
    i = j;
  }
  assert(i == nsegs);
  return box_count;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatial boxes obtained by merging consecutive
 * segments of a line
 * @param[in] gs Line
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 * @return If `totalpoints <= box_count`, the result contains one box per
 * segment. Otherwise, consecutive input segments are combined into a single
 * box in the result to reach the given number of boxes.
 */
GBOX *
line_split_n_gboxes(const GSERIALIZED *gs, int box_count, int *count)
{
  assert(gs); assert(count); assert(gserialized_get_type(gs) == LINETYPE);
  assert(! gserialized_is_empty(gs)); assert(box_count > 0);

  bool geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  LWLINE *lwline = lwgeom_as_lwline(lwgeom_from_gserialized(gs));
  if (! lwline)
    return NULL;
  int npoints = lwline->points->npoints;
  /* No points in the point array */
  if (! npoints)
  {
    lwline_free(lwline);
    return NULL;
  }

  int nboxes = (npoints <= box_count) ?
    ( npoints == 1 ? 1 : npoints - 1 ) : box_count;
  GBOX *result = palloc(sizeof(GBOX) * nboxes);
  *count = line_split_n_gboxes_iter(lwline, box_count, geodetic, result);
  lwline_free(lwline);
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of N spatial boxes obtained by merging consecutive
 * segments of a multiline
 * @param[in] gs Multiline
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 * @return If `totalpoints <= box_count`, the result contains one box per
 * segment. Otherwise, consecutive input segments are combined into a single
 * box in the result to reach the given number of boxes.
 */
GBOX *
multiline_split_n_gboxes(const GSERIALIZED *gs, int box_count, int *count)
{
  assert(gs); assert(count); assert(gserialized_get_type(gs) == MULTILINETYPE);
  assert(! gserialized_is_empty(gs)); assert(box_count > 0);

  bool geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  LWMLINE *lwmline = lwgeom_as_lwmline(lwgeom_from_gserialized(gs));
  if (! lwmline)
    return NULL;
  int nlines = lwmline->ngeoms;
  /* No points in the point array */
  if ( ! nlines )
    return NULL;

  int totalpoints = 0;
  const LWLINE *lwline;
  for (int i = 0; i < nlines; i++)
  {
    lwline = lwmline->geoms[i];
    totalpoints += lwline->points->npoints;
  }
  int nboxes = (totalpoints <= box_count) ? totalpoints : box_count;
  GBOX *result = palloc(sizeof(GBOX) * nboxes);
  int nboxes1;

  /* One bounding box per segment */
  if (totalpoints <= box_count)
  {
    nboxes1 = 0;
    for (int i = 0; i < nlines; i++)
      nboxes1 += line_split_n_gboxes_iter(lwmline->geoms[i], box_count,
        geodetic, &result[nboxes1]);
    *count = nboxes1;
    assert(nboxes1 <= totalpoints);
    return result;
  }

  /* Number of bounding boxes per composing lines determined from the
   * proportion of nlines and totalpoints */
  if (nlines <= box_count)
  {
    nboxes1 = 0;
    for (int i = 0; i < nlines; i++)
    {
      bool end = false;
      lwline = lwmline->geoms[i];
      int nboxes_line = (int) (box_count * lwline->points->npoints * 1.0 /
        totalpoints);
      if (! nboxes_line)
        nboxes_line = 1;
      if (nboxes_line + nboxes1 >= box_count)
      {
        end = true;
        nboxes_line = box_count - nboxes1;
      }
      nboxes1 += line_split_n_gboxes_iter(lwline, nboxes_line,
        geodetic, &result[nboxes1]);
      if (end)
        break;
    }
    assert(nboxes1 <= box_count);
    *count = nboxes1;
    return result;
  }

  /* Merge consecutive sequences to reach the maximum number of boxes */
  /* Minimum number of sequences merged together in an output box */
  int size = nlines / box_count;
  /* Number of output boxes that result from merging (size + 1) sequences */
  int remainder = nlines % box_count;
  int i = 0; /* Loop variable for input sequences */
  for (int k = 0; k < box_count; k++)
  {
    int j = i + size;
    if (k < remainder)
      j++;
    line_split_n_gboxes_iter(lwmline->geoms[i], 1, geodetic, &result[k]);
    for (int l = i + 1; l < j; l++)
    {
      GBOX box;
      line_split_n_gboxes_iter(lwmline->geoms[l], 1, geodetic, &box);
      gbox_merge(&box, &result[k]);
    }
    i = j;
  }
  assert(i == nlines);
  *count = box_count;
  return result;
}

/**
 * @ingroup meos_internal_geo_base_bbox
 * @brief Return an array of N spatial boxes obtained by merging consecutive
 * segments of a (multi)line
 * @param[in] gs (Multi)line
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 * @errval NULL
 */
GBOX *
geo_split_n_gboxes(const GSERIALIZED *gs, int box_count, int *count)
{
  assert(gs); assert(count); assert(! gserialized_is_empty(gs));
  assert(box_count > 0); assert(mline_type(gs));
  return (gserialized_get_type(gs) == LINETYPE) ?
    line_split_n_gboxes(gs, box_count, count) :
    multiline_split_n_gboxes(gs, box_count, count);
}

/**
 * @ingroup meos_geo_base_bbox
 * @brief Return an array of N spatial boxes from the segments of a 
 * (multi)linestring
 * @param[in] gs (Multi)line
 * @param[in] box_count Number of boxes
 * @param[out] count Number of elements in the output array
 * @sqlfn splitNStboxes()
 * @csqlfn #Geo_split_n_stboxes()
 */
STBox *
geo_split_n_stboxes(const GSERIALIZED *gs, int box_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_positive(box_count) || ! ensure_mline_type(gs))
    return NULL;
  /* An empty geometry has no point, so it has no box */
  if (gserialized_is_empty(gs))
    return NULL;

  GBOX *gboxes = geo_split_n_gboxes(gs, box_count, count);
  if (! gboxes)
    return NULL;
  int32_t srid = gserialized_get_srid(gs);
  /* A box is filled for the dimensions of its geometry, so it starts from
   * zero, as #trgeoinst_set_stbox starts its box */
  STBox *result = palloc0(sizeof(STBox) * *count);
  for (int i = 0; i < *count; i++)
    gbox_set_stbox(&gboxes[i], srid, &result[i]);
  pfree(gboxes);
  return result;
}

/**
 * @ingroup meos_geo_base_bbox
 * @brief Return an array of N spatiotemporal boxes obtained by merging the boxes of the
 * consecutive segments of a (multi)line, each time the consecutive pair whose union
 * adds the least size to theirs
 * @details The merge twin of #geo_split_n_stboxes, by #bbox_merge_n
 * @param[in] gs (multi)line
 * @param[in] box_count Number of boxes
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Geo_merge_n_stboxes()
 */
STBox *
geo_merge_n_stboxes(const GSERIALIZED *gs, int box_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_mline_type(gs))
    return NULL;
  if (! ensure_positive(box_count))
    return NULL;

  STBox *result = geo_stboxes(gs, count);
  if (result)
    *count = bbox_merge_n(T_STBOX, result, *count, box_count, &stbox_adjust,
      &stbox_size);
  return result;
}

/**
 * @ingroup meos_geo_base_bbox
 * @brief Return an array of spatiotemporal boxes obtained by merging the boxes of the
 * consecutive segments of a (multi)line, each time the consecutive pair whose union
 * adds the least size to theirs, until a box holds on average a number of
 * them
 * @details The merge twin of the function splitting each N elements, by
 * #bbox_merge_each_n
 * @param[in] gs (multi)line
 * @param[in] elem_count Number of input elements merged into an output box
 * on average
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Geo_merge_each_n_stboxes()
 */
STBox *
geo_merge_each_n_stboxes(const GSERIALIZED *gs, int elem_count, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_mline_type(gs))
    return NULL;
  if (! ensure_positive(elem_count))
    return NULL;

  STBox *result = geo_stboxes(gs, count);
  if (result)
    *count = bbox_merge_each_n(T_STBOX, result, *count, elem_count,
      &stbox_adjust, &stbox_size);
  return result;
}

/**
 * @ingroup meos_geo_base_bbox
 * @brief Return an array of spatiotemporal boxes obtained by merging the
 * boxes of the consecutive segments of a (multi)line into those a query of
 * the extents of a query box is expected to read least
 * @details The query twin of #geo_merge_n_stboxes, by #bbox_merge_query: the
 * widths of the query box are the extents of the query, its position is not
 * read, and a dimension it lacks restricts no query
 * @param[in] gs (multi)line
 * @param[in] query Query box
 * @param[out] count Number of values of the output array
 * @errval NULL
 * @csqlfn #Geo_merge_query_stboxes()
 */
STBox *
geo_merge_query_stboxes(const GSERIALIZED *gs, const STBox *query, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL); VALIDATE_NOT_NULL(query, NULL);
  if (! ensure_mline_type(gs))
    return NULL;
  if (MEOS_FLAGS_GET_X(query->flags) && ! ensure_valid_stbox_geo(query, gs))
    return NULL;

  STBox *result = geo_stboxes(gs, count);
  if (result)
    *count = bbox_merge_query(T_STBOX, result, *count, query, &stbox_adjust,
      &stbox_query_size);
  return result;
}


/*****************************************************************************/

/**
 * @brief Return an array of spatial boxes from the segments of a line
 * (iterator function)
 * @param[in] lwline Line
 * @param[in] elems_per_box Number of input segments merged into an output box
 * @param[in] geodetic True when the line is geodetic
 * @param[out] result Array of boxes
 * @return Number of elements in the output array. If the number of segments <=
 * `elems_per_box`, the result contains a single box. Otherwise, consecutive
 * input segments are combined into a single output box.
 * @note We must pass the `geodetic` flag since `LWLINE` does not have this
 * flag set
 */
static int
line_split_each_n_gboxes_iter(const LWLINE *lwline, int elems_per_box,
  bool geodetic, GBOX *result)
{
  assert(lwline); assert(result); assert(elems_per_box > 0);

  POINTARRAY *pa = lwline->points;
  int npoints = lwline->points->npoints;
  bool hasz = FLAGS_GET_Z(pa->flags);
  bool hasm = FLAGS_GET_M(pa->flags);
  const POINT4D *pt;

  /* Line has only 1 point */
  if (npoints == 1)
  {
    pt = (POINT4D *) getPoint_internal(pa, 0);
    lwpoint_init_gbox(pt, hasz, hasm, geodetic, &result[0]);
    return 1;
  }

  /* General case */
  int k = 0;
  pt = (POINT4D *) getPoint_internal(pa, 0);
  lwpoint_init_gbox(pt, hasz, hasm, geodetic, &result[k]);
  for (int i = 1; i < npoints; ++i)
  {
    GBOX box;
    pt = (POINT4D *) getPoint_internal(pa, i);
    lwpoint_init_gbox(pt, hasz, hasm, geodetic, &box);
    gbox_merge(&box, &result[k]);
    if ((i % elems_per_box == 0) && (i < npoints - 1))
      result[++k] = box;
  }
  int nboxes = ceil((double) (npoints - 1) / (double) elems_per_box);
  assert(k + 1 == nboxes);
  return nboxes;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatial boxes obtained by merging consecutive
 * segments of a line
 * @param[in] gs Line
 * @param[in] elems_per_box Number of input segments merged into an output box
 * @param[out] count Number of elements in the output array
 * @return If the number of segments <= `elems_per_box`, the result contains a 
 * single box. Otherwise, consecutive input segments are combined into a single
 * output box.
 */
GBOX *
line_split_each_n_gboxes(const GSERIALIZED *gs, int elems_per_box, int *count)
{
  assert(gs); assert(gserialized_get_type(gs) == LINETYPE);
  assert(! gserialized_is_empty(gs)); assert(elems_per_box > 0);

  LWLINE *lwline = lwgeom_as_lwline(lwgeom_from_gserialized(gs));
  if (! lwline)
    return NULL;
  int npoints = lwline->points->npoints;
  /* No points in the point array */
  if (! npoints)
  {
    lwline_free(lwline);
    return NULL;
  }

  /* Number of segments */
  int nsegs = (npoints == 1) ? 1 : npoints - 1;
  int nboxes = ceil((double) nsegs / (double) elems_per_box);
  GBOX *result = palloc(sizeof(GBOX) * nboxes);
  bool geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  *count = line_split_each_n_gboxes_iter(lwline, elems_per_box, geodetic,
    result);
  lwline_free(lwline);
  return result;
}

/**
 * @ingroup meos_internal_geo_bbox
 * @brief Return an array of spatial boxes obtained by merging consecutive
 * segments of a multiline
 * @param[in] gs Multiline
 * @param[in] elems_per_box Number of input segments merged into an output box
 * @param[out] count Number of elements in the output array
 */
GBOX *
multiline_split_each_n_gboxes(const GSERIALIZED *gs, int elems_per_box,
  int *count)
{
  assert(gs); assert(gserialized_get_type(gs) == MULTILINETYPE);
  assert(! gserialized_is_empty(gs)); assert(elems_per_box > 0);

  LWMLINE *lwmline = lwgeom_as_lwmline(lwgeom_from_gserialized(gs));
  if (! lwmline)
    return NULL;
  int nlines = lwmline->ngeoms;
  /* No points in the point array */
  if (! nlines)
  {
    lwmline_free(lwmline);
    return NULL;
  }

  /* Compute the total number of points */
  int totalpoints = 0;
  for (int i = 0; i < nlines; i++)
  {
    const LWLINE *lwline = lwmline->geoms[i];
    totalpoints += lwline->points->npoints;
  }

  /* Iterate for every composing line */
  int nboxes = 0;
  GBOX *result = palloc(sizeof(GBOX) * totalpoints);
  bool geodetic = FLAGS_GET_GEODETIC(gs->gflags);
  for (int i = 0; i < nlines; ++i)
    nboxes += line_split_each_n_gboxes_iter(lwmline->geoms[i], elems_per_box,
      geodetic, &result[nboxes]);
  *count = nboxes;
  return result;
}

/**
 * @ingroup meos_internal_geo_base_bbox
 * @brief Return an array of spatial boxes obtained by merging consecutive
 * segments of a (multi)line
 * @param[in] gs (Multi)line
 * @param[in] elems_per_box Number of input segments combined in an output box
 * @param[out] count Number of boxes in the output array
 * @return If the number of segments is <= `elems_per_box`, the result contains
 * a single box. Otherwise, consecutive input segments are combined into an
 * output box in the result.
 * @errval NULL
 */
GBOX *
geo_split_each_n_gboxes(const GSERIALIZED *gs, int elems_per_box, int *count)
{
  assert(gs); assert(count); assert(! gserialized_is_empty(gs));
  assert(elems_per_box > 0);
  uint32_t geotype = gserialized_get_type(gs);
  assert(geotype == LINETYPE || geotype == MULTILINETYPE);

  return (geotype == LINETYPE) ?
    line_split_each_n_gboxes(gs, elems_per_box, count) :
    multiline_split_each_n_gboxes(gs, elems_per_box, count);
}

/**
 * @ingroup meos_geo_base_bbox
 * @brief Return an array of spatial boxes from the segments of a
 * (multi)linestring
 * @param[in] gs (Multi)line
 * @param[in] elems_per_box Number of input segments merged into an output box
 * @param[out] count Number of elements in the output array
 * @csqlfn #Geo_split_each_n_stboxes()
 */
STBox *
geo_split_each_n_stboxes(const GSERIALIZED *gs, int elems_per_box, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_positive(elems_per_box) || ! ensure_mline_type(gs))
    return NULL;
  /* An empty geometry has no point, so it has no box */
  if (gserialized_is_empty(gs))
    return NULL;

  GBOX *gboxes = geo_split_each_n_gboxes(gs, elems_per_box, count);
  if (! gboxes)
    return NULL;
  int32_t srid = gserialized_get_srid(gs);
  /* A box is filled for the dimensions of its geometry, so it starts from
   * zero, as #trgeoinst_set_stbox starts its box */
  STBox *result = palloc0(sizeof(STBox) * *count);
  for (int i = 0; i < *count; i++)
    gbox_set_stbox(&gboxes[i], srid, &result[i]);
  pfree(gboxes);
  return result;
}

/*****************************************************************************
 * Generic box functions
 *****************************************************************************/

/**
 * @brief Generic bounding box function for a spatiotemporal value and a
 * spatiotemporal box
 */
bool
boxop_tspatial_stbox(const Temporal *temp, const STBox *box,
  bool (*func)(const STBox *, const STBox *), bool inverted)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp, false); 
  VALIDATE_NOT_NULL(func, false); 

  STBox box1;
  tspatial_set_stbox(temp, &box1);
  return inverted ? func(box, &box1) : func(&box1, box);
}

/**
 * @brief Generic topological function for two spatiotemporal values
 */
bool
boxop_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2,
  bool (*func)(const STBox *, const STBox *))
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSPATIAL(temp1, false); VALIDATE_TSPATIAL(temp2, false);
  VALIDATE_NOT_NULL(func, false);

  STBox box1, box2;
  tspatial_set_stbox(temp1, &box1);
  tspatial_set_stbox(temp2, &box2);
  return func(&box1, &box2);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if a spatiotemporal box and the spatiotemporal box of a
 * spatiotemporal value are adjacent
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @csqlfn #Adjacent_stbox_tspatial()
 */
bool
adjacent_stbox_tspatial(const STBox *bbox, const Temporal *temp)
{
  return boxop_tspatial_stbox(temp, bbox, &adjacent_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal box of a spatiotemporal value and
 * a spatiotemporal box are adjacent
 * @param[in] temp Spatiotemporal value
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Adjacent_tspatial_stbox()
 */
bool
adjacent_tspatial_stbox(const Temporal *temp, const STBox *bbox)
{
  return boxop_tspatial_stbox(temp, bbox, &adjacent_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal boxes of two spatiotemporal values
 * are adjacent
 * @param[in] temp1,temp2 Spatiotemporal values
 * @csqlfn #Adjacent_tspatial_tspatial()
 */
bool
adjacent_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2)
{
  return boxop_tspatial_tspatial(temp1, temp2, &adjacent_stbox_stbox);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if a spatiotemporal box and the spatiotemporal box of a
 * spatiotemporal value are equal in the common dimensions
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @csqlfn #Same_stbox_tspatial()
 */
bool
same_stbox_tspatial(const STBox *bbox, const Temporal *temp)
{
  return boxop_tspatial_stbox(temp, bbox, &same_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal box of a spatiotemporal value and
 * a spatiotemporal box are equal in the common dimensions
 * @param[in] temp Spatiotemporal value
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Same_tspatial_stbox()
 */
bool
same_tspatial_stbox(const Temporal *temp, const STBox *bbox)
{
  return boxop_tspatial_stbox(temp, bbox, &same_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal boxes of two spatiotemporal
 * values are equal in the common dimensions
 * @param[in] temp1,temp2 Spatiotemporal values
 * @csqlfn #Same_tspatial_tspatial()
 */
bool
same_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2)
{
  return boxop_tspatial_tspatial(temp1, temp2, &same_stbox_stbox);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if a spatiotemporal box is contained in the
 * spatiotemporal box of a spatiotemporal value
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @csqlfn #Contained_stbox_tspatial()
 */
bool
contained_stbox_tspatial(const STBox *bbox, const Temporal *temp)
{
  return boxop_tspatial_stbox(temp, bbox, &contained_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal box of a spatiotemporal value is
 * contained in the spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Contained_tspatial_stbox()
 */
bool
contained_tspatial_stbox(const Temporal *temp, const STBox *bbox)
{
  return boxop_tspatial_stbox(temp, bbox, &contained_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal box of the first spatiotemporal
 * value is contained in the one of the second spatiotemporal value
 * @param[in] temp1,temp2 Spatiotemporal values
 * @csqlfn #Contained_tspatial_tspatial()
 */
bool
contained_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2)
{
  return boxop_tspatial_tspatial(temp1, temp2, &contained_stbox_stbox);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if a spatiotemporal box contains the one of a temporal
 * point
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @csqlfn #Contains_stbox_tspatial()
 */
bool
contains_stbox_tspatial(const STBox *bbox, const Temporal *temp)
{
  return boxop_tspatial_stbox(temp, bbox, &contains_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal box of a spatiotemporal value
 * contains a spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Contains_tspatial_stbox()
 */
bool
contains_tspatial_stbox(const Temporal *temp, const STBox *bbox)
{
  return boxop_tspatial_stbox(temp, bbox, &contains_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal box of the first spatiotemporal
 * value contains the one of the second spatiotemporal value
 * @param[in] temp1,temp2 Spatiotemporal values
 * @csqlfn #Contains_tspatial_tspatial()
 */
bool
contains_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2)
{
  return boxop_tspatial_tspatial(temp1, temp2, &contains_stbox_stbox);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if a spatiotemporal box and the spatiotemporal box of a
 * spatiotemporal value overlap
 * @param[in] bbox Spatiotemporal box
 * @param[in] temp Spatiotemporal value
 * @csqlfn #Overlaps_stbox_tspatial()
 */
bool
overlaps_stbox_tspatial(const STBox *bbox, const Temporal *temp)
{
  return boxop_tspatial_stbox(temp, bbox, &overlaps_stbox_stbox, INVERT);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal box of a spatiotemporal value and
 * a spatiotemporal box overlap
 * @param[in] temp Spatiotemporal value
 * @param[in] bbox Spatiotemporal box
 * @csqlfn #Overlaps_tspatial_stbox()
 */
bool
overlaps_tspatial_stbox(const Temporal *temp, const STBox *bbox)
{
  return boxop_tspatial_stbox(temp, bbox, &overlaps_stbox_stbox, INVERT_NO);
}

/**
 * @ingroup meos_geo_bbox_topo
 * @brief Return true if the spatiotemporal boxes of two spatiotemporal
 * values overlap
 * @param[in] temp1,temp2 Spatiotemporal values
 * @csqlfn #Overlaps_tspatial_tspatial()
 */
bool
overlaps_tspatial_tspatial(const Temporal *temp1, const Temporal *temp2)
{
  return boxop_tspatial_tspatial(temp1, temp2, &overlaps_stbox_stbox);
}

/*****************************************************************************/
