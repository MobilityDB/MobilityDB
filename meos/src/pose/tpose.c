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
 * @brief General functions for temporal pose objects
 */

/* C */
#include <assert.h>
/* Postgres */
#include <postgres.h>
#include <common/hashfn.h>
#include <utils/timestamp.h>
/* MEOS */
#include <meos.h>
#include <meos_pose.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/lifting.h"
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#include "pose/pose.h"
#include "pose/tpose.h"

/*****************************************************************************
 * Validity functions
 *****************************************************************************/

/**
 * @brief Ensure the validity of a temporal pose and a geometry
 */
bool
ensure_valid_tpose_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  VALIDATE_TPOSE(temp, false); VALIDATE_NOT_NULL(gs, false);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a temporal pose and a pose
 */
bool
ensure_valid_tpose_pose(const Temporal *temp, const Pose *pose)
{
  VALIDATE_TPOSE(temp, false); VALIDATE_NOT_NULL(pose, false);
  if (! ensure_same_srid(tspatial_srid(temp), pose_srid(pose)) ||
      ! ensure_same_spatial_dimensionality(temp->flags, pose->flags))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a temporal pose and a spatiotemporal box
 */
bool
ensure_valid_tpose_stbox(const Temporal *temp, const STBox *box)
{
  VALIDATE_TPOSE(temp, false); VALIDATE_NOT_NULL(box, false);
  if (! ensure_has_X(T_STBOX, box->flags) || 
      ! ensure_same_srid(tspatial_srid(temp), box->srid))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of two temporal poses
 */
bool
ensure_valid_tpose_tpose(const Temporal *temp1, const Temporal *temp2)
{
  VALIDATE_TPOSE(temp1, false); VALIDATE_TPOSE(temp2, false);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)))
    return false;
  return true;
}

/*****************************************************************************
 * Intersection functions
 *****************************************************************************/

/* The place of a pose on a segment and the duration of the segment, the
 * operands of #tposesegm_offset_sign */
typedef struct
{
  PoseLocation loc;   /**< The place of the pose (#posesegm_location) */
  int64 d;            /**< Duration of the segment in microseconds */
} TposesegmCrossing;

/* The exact sign of `x / d - place` at the offset `x = m + half` */
static int
tposesegm_offset_sign(const void *ctx, int64 m, double half)
{
  const TposesegmCrossing *c = (const TposesegmCrossing *) ctx;
  return - pose_location_cmp(&c->loc, m, half, c->d);
}

/**
 * @brief Return true if a temporal pose segment takes a pose strictly inside
 * its period, and the microsecond nearest to the instant it takes it in the
 * output argument
 * @details The pose is placed on the segment exactly (#posesegm_location),
 * and the instant is dated by the exact sign of the offset against that place
 * (#linear_crossing_nearest), as #tfloatsegm_crossing dates a float: the
 * nearest microsecond, a tie going to the even timestamp, and an instant whose
 * nearest microsecond is a bound belonging to the bound
 * @param[in] start,end Values of the segment
 * @param[in] value Value
 * @param[in] lower,upper Timestamps defining the segment
 * @param[out] t Microsecond nearest to the instant
 */
bool
tposesegm_crossing(const Pose *start, const Pose *end, const Pose *value,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  assert(lower < upper); assert(t);
  TposesegmCrossing c;
  if (! posesegm_location(start, end, value, &c.loc))
    return false;
  c.d = upper - lower;
  double x = (double) (pose_location_value(&c.loc) * (long double) c.d);
  return linear_crossing_nearest(&tposesegm_offset_sign, &c, -1, 1, x, -1.0,
    lower, upper, t);
}

/**
 * @brief Return 1 if a temporal pose segment takes a pose strictly inside its
 * period, at the microsecond nearest to the instant it takes it
 * (#tposesegm_crossing), return 0 otherwise
 * @param[in] start,end Base values defining the segment
 * @param[in] value Base value
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t1,t2 Timestamps defining the resulting period, equal
 */
int
tposesegm_intersection_value(Datum start, Datum end, Datum value,
  TimestampTz lower, TimestampTz upper, TimestampTz *t1, TimestampTz *t2)
{
  assert(lower < upper); assert(t1); assert(t2);
  if (! tposesegm_crossing(DatumGetPoseP(start), DatumGetPoseP(end),
      DatumGetPoseP(value), lower, upper, t1))
    return 0;
  *t2 = *t1;
  return 1;
}

/**
 * @brief Return 1 if two temporal pose segments intersect during the period
 * defined by the output timestamps, return 0 otherwise
 * @param[in] start1,end1 Temporal instants defining the first segment
 * @param[in] start2,end2 Temporal instants defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t1,t2 Timestamps defining the resulting period, may be equal
 * @details Two 2D pose segments meet where their positions and their angles
 * are one, decided exactly and dated at the microsecond nearest to it
 * (#pose2dsegm_meet), so the lifting reads the one pose they take there
 * (#tsegment_meet_decided). For 3D poses the candidate instant is that of
 * the positions (#tgeompointsegm_intersection), at which the lifting
 * compares the two poses
 */
int
tposesegm_intersection(Datum start1, Datum end1, Datum start2, Datum end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t1, TimestampTz *t2)
{
  assert(lower < upper); assert(t1); assert(t2);
  if (! MEOS_FLAGS_GET_Z(DatumGetPoseP(start1)->flags))
  {
    if (! pose2dsegm_meet(DatumGetPoseP(start1), DatumGetPoseP(end1),
        DatumGetPoseP(start2), DatumGetPoseP(end2), lower, upper, t1))
      return 0;
    *t2 = *t1;
    return 1;
  }
  GSERIALIZED *gs1 = pose_to_point(DatumGetPoseP(start1));
  GSERIALIZED *gs2 = pose_to_point(DatumGetPoseP(end1));
  GSERIALIZED *gs3 = pose_to_point(DatumGetPoseP(start2));
  GSERIALIZED *gs4 = pose_to_point(DatumGetPoseP(end2));
  int result = tgeompointsegm_intersection(PointerGetDatum(gs1),
    PointerGetDatum(gs2), PointerGetDatum(gs3), PointerGetDatum(gs4),
    lower, upper, t1, t2);
  pfree(gs1); pfree(gs2); pfree(gs3); pfree(gs4);
  return result;
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_pose_inout
 * @brief Return a temporal pose from its Well-Known Text (WKT) or Extended
 * Well-Known Text (EWKT) representation
 * @details A leading brace opens a discrete sequence or a sequence set, as in
 * the text of every temporal type, and a value inside it may be quoted, as
 * #tjsonb_in reads it. A GeoPose document is read by #tpose_from_geopose.
 * @param[in] str String
 * @csqlfn #Tpose_in(), #Tspatial_from_ewkt()
 */
Temporal *
tpose_in(const char *str)
{
  VALIDATE_NOT_NULL(str, NULL);
  return tspatial_parse(&str, T_TPOSE);
}

/**
 * @ingroup meos_internal_pose_inout
 * @brief Return a temporal pose instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 */
TInstant *
tposeinst_in(const char *str)
{
  /* Call the superclass function */
  Temporal *temp = tpose_in(str);
  assert(temp->subtype == TINSTANT);
  return (TInstant *) temp;
}

/**
 * @ingroup meos_internal_pose_inout
 * @brief Return a temporal pose sequence from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] interp Interpolation
 */
TSequence *
tposeseq_in(const char *str, interpType interp UNUSED)
{
  /* Call the superclass function */
  Temporal *temp = tpose_in(str);
  assert (temp->subtype == TSEQUENCE);
  return (TSequence *) temp;
}

/**
 * @ingroup meos_internal_pose_inout
 * @brief Return a temporal pose sequence set from its Well-Known
 * Text (WKT) representation
 * @param[in] str String
 */
TSequenceSet *
tposeseqset_in(const char *str)
{
  /* Call the superclass function */
  Temporal *temp = tpose_in(str);
  assert(temp->subtype == TSEQUENCESET);
  return (TSequenceSet *) temp;
}

/**
 * @ingroup meos_pose_inout
 * @brief Return a temporal pose from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
tpose_from_mfjson(const char *mfjson)
{
  VALIDATE_NOT_NULL(mfjson, NULL);
  return temporal_from_mfjson(mfjson, T_TPOSE);
}

/*****************************************************************************
 * Costructor functions
 *****************************************************************************/

/**
 * @brief Return a temporal pose instant from the temporal point and a temporal
 * float instants
 * @param[in] inst1 Temporal point
 * @param[in] inst2 Temporal float
 * @pre The temporal point and the temporal float are synchronized
 */
static TInstant *
tgeompoint_tfloat_to_tposeinst(const TInstant *inst1, const TInstant *inst2)
{
  assert(inst1); assert(inst2); assert(inst1->temptype == T_TGEOMPOINT);
  assert(inst2->temptype == T_TFLOAT);
  const GSERIALIZED *gs = DatumGetGserializedP(tinstant_value_p(inst1));
  const POINT4D *p = (const POINT4D *) GS_POINT_PTR(gs);
  double radius = DatumGetFloat8(tinstant_value_p(inst2));
  Pose *pose = pose_make_2d(p->x, p->y, radius,
    FLAGS_GET_GEODETIC(gs->gflags), gserialized_get_srid(gs));
  TInstant *result = tinstant_make(PointerGetDatum(pose), T_TPOSE, inst1->t);
  pfree(pose);
  return result;
}

/**
 * @brief Return a temporal pose sequence from a temporal point and a temporal
 * float sequences
 * @param[in] seq1 Temporal point
 * @param[in] seq2 Temporal float
 * @pre The temporal point and the temporal float are synchronized
 */
static TSequence *
tposeseq_make(const TSequence *seq1, const TSequence *seq2)
{
  assert(seq1); assert(seq2); assert(seq1->temptype == T_TGEOMPOINT);
  assert(seq2->temptype == T_TFLOAT);

  const TInstant *inst1 = TSEQUENCE_INST_N(seq1, 0);
  const TInstant *inst2 = TSEQUENCE_INST_N(seq2, 0);
  interpType interp = MEOS_FLAGS_GET_INTERP(seq1->flags);

  /* Instantaneous sequence */
  if (seq1->count == 1)
  {
    TInstant *inst = tgeompoint_tfloat_to_tposeinst(inst1, inst2);
    TSequence *result = tinstant_as_tsequence(inst, interp);
    pfree(inst);
    return result;
  }

  /* General case */
  TInstant **instants = palloc(sizeof(TInstant *) * seq1->count);
  for (int i = 0; i < seq1->count; i++)
  {
    inst1 = TSEQUENCE_INST_N(seq1, i);
    inst2 = TSEQUENCE_INST_N(seq2, i);
    instants[i] = tgeompoint_tfloat_to_tposeinst(inst1, inst2);
  }
  TSequence *result = tsequence_make(instants, seq1->count,
    seq1->period.lower_inc, seq1->period.upper_inc, interp, NORMALIZE);
  pfree_array((void **) instants, seq1->count);
  return result;
}

/**
 * @brief Return a temporal pose sequence set from a temporal point and a
 * temporal float sequence sets
 * @param[in] ss1 Temporal point
 * @param[in] ss2 Temporal float
 * @pre The temporal point and the temporal float are synchronized
 */
static TSequenceSet *
tposeseqset_make(const TSequenceSet *ss1, const TSequenceSet *ss2)
{
  assert(ss1); assert(ss2); assert(ss1->temptype == T_TGEOMPOINT);
  assert(ss2->temptype == T_TFLOAT);

  const TSequence *seq1 = TSEQUENCESET_SEQ_N(ss1, 0);
  const TSequence *seq2 = TSEQUENCESET_SEQ_N(ss2, 0);

  /* Instantaneous sequence */
  if (ss1->count == 1)
  {
    TSequence *seq = tposeseq_make(seq1, seq2);
    TSequenceSet *result = tsequence_as_tsequenceset(seq);
    pfree(seq);
    return result;
  }

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * ss1->count);
  for (int i = 0; i < ss1->count; i++)
  {
    seq1 = TSEQUENCESET_SEQ_N(ss1, i);
    seq2 = TSEQUENCESET_SEQ_N(ss2, i);
    sequences[i] = tposeseq_make(seq1, seq2);
  }
  TSequenceSet *result = tsequenceset_make(sequences, ss1->count, NORMALIZE);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_pose_conversion
 * @brief Return a temporal pose from a temporal point and a temporal float
 * @param[in] tpoint Temporal point
 * @param[in] ttheta Temporal float
 * @csqlfn #Tpose_make()
 */
Temporal *
tpose_make(const Temporal *tpoint, const Temporal *ttheta)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEOMPOINT(tpoint, NULL); VALIDATE_TFLOAT(ttheta, NULL);
  if (! ensure_has_not_Z(tpoint->temptype, tpoint->flags) ||
      ! ensure_not_geodetic(tpoint->flags))
    return NULL;

  Temporal *sync1, *sync2;
  /* Return false if the temporal values do not intersect in time
   * The operation is synchronization without adding crossings */
  if (! intersection_temporal_temporal(tpoint, ttheta, SYNCHRONIZE_NOCROSS,
      &sync1, &sync2))
    return NULL;

  Temporal *result;
  assert(temptype_subtype(sync1->subtype));
  switch (sync1->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tgeompoint_tfloat_to_tposeinst((TInstant *) sync1,
        (TInstant *) sync2);
      break;
    case TSEQUENCE:
      result = (Temporal *) tposeseq_make((TSequence *) sync1, 
        (TSequence *) sync2);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tposeseqset_make((TSequenceSet *) sync1,
        (TSequenceSet *) sync2);
  }
  pfree(sync1); pfree(sync2);
  return result;
}

/**
 * @ingroup meos_pose_constructor
 * @brief Return a temporal pose instant from a pose and a timestamptz
 * @param[in] pose Value
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
tposeinst_make(const Pose *pose, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL);
  return tinstant_make(PointerGetDatum(pose), T_TPOSE, t);
}

/**
 * @ingroup meos_pose_constructor
 * @brief Return a temporal pose from a pose and the time frame of another
 * temporal value
 * @param[in] pose Value
 * @param[in] temp Temporal value
 */
Temporal *
tpose_from_base_temp(const Pose *pose, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_NOT_NULL(temp, NULL);
  return temporal_from_base_temp(PointerGetDatum(pose), T_TPOSE, temp);
}

/**
 * @ingroup meos_pose_constructor
 * @brief Return a temporal pose discrete sequence from a pose and a
 * timestamptz set
 * @param[in] pose Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
tposeseq_from_base_tstzset(const Pose *pose, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_TSTZSET(s, NULL);
  return tsequence_from_base_tstzset(PointerGetDatum(pose), T_TPOSE, s);
}

/**
 * @ingroup meos_pose_constructor
 * @brief Return a temporal pose sequence from a pose and a timestamptz span
 * @param[in] pose Value
 * @param[in] s Span
 * @param[in] interp Interpolation
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
tposeseq_from_base_tstzspan(const Pose *pose, const Span *s, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_TSTZSPAN(s, NULL);
  return tsequence_from_base_tstzspan(PointerGetDatum(pose), T_TPOSE, s,
    interp);
}

/**
 * @ingroup meos_pose_constructor
 * @brief Return a temporal pose sequence set from a pose and a timestamptz
 * span set
 * @param[in] pose Value
 * @param[in] ss Span set
 * @param[in] interp Interpolation
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
tposeseqset_from_base_tstzspanset(const Pose *pose, const SpanSet *ss,
  interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pose, NULL); VALIDATE_TSTZSPANSET(ss, NULL);
  return tsequenceset_from_base_tstzspanset(PointerGetDatum(pose), T_TPOSE,
    ss, interp);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_pose_conversion
 * @brief Return a temporal point from a temporal pose
 * @details The result is a temporal geometry point for a planar pose and a
 * temporal geography point for a geodetic pose
 * @param[in] temp Temporal pose
 * @note The type of the result follows the pose, unlike #tpose_to_tgeompoint and
 * #tpose_to_tgeogpoint
 */
Temporal *
tpose_to_tpoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_pose_geopoint;
  lfinfo.argtype[0] = temptype_basetype(temp->temptype);
  lfinfo.restype = MEOS_FLAGS_GET_GEODETIC(temp->flags) ?
    T_TGEOGPOINT : T_TGEOMPOINT;
  /* Position projection is affine: linear input -> linear output */
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  Temporal *result = tfunc_temporal(temp, &lfinfo);
  return result;
}

/**
 * @ingroup meos_pose_conversion
 * @brief Convert a temporal pose, planar or geodetic, into a temporal geometry
 * point
 * @details A geodetic value converts through #tgeogpoint_to_tgeompoint, as every
 * spatial type does
 * @param[in] temp Temporal pose
 * @errval NULL
 * @csqlfn #Tpose_to_tgeompoint()
 */
Temporal *
tpose_to_tgeompoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  Temporal *tpoint = tpose_to_tpoint(temp);
  if (! tpoint || ! MEOS_FLAGS_GET_GEODETIC(tpoint->flags))
    return tpoint;
  Temporal *result = tgeogpoint_to_tgeompoint(tpoint);
  pfree(tpoint);
  return result;
}

/**
 * @ingroup meos_pose_conversion
 * @brief Convert a temporal pose, planar or geodetic, into a temporal geography
 * point
 * @details A planar value converts through #tgeompoint_to_tgeogpoint, as every
 * spatial type does
 * @param[in] temp Temporal pose
 * @errval NULL
 * @csqlfn #Tpose_to_tgeogpoint()
 */
Temporal *
tpose_to_tgeogpoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  Temporal *tpoint = tpose_to_tpoint(temp);
  if (! tpoint || MEOS_FLAGS_GET_GEODETIC(tpoint->flags))
    return tpoint;
  Temporal *result = tgeompoint_to_tgeogpoint(tpoint);
  pfree(tpoint);
  return result;
}

/*****************************************************************************
 * Composition and inversion lifted over time
 *****************************************************************************/

/**
 * @brief Fill the lifted-function descriptor shared by the composition lifts
 * @details A pose interpolates linearly in position and along the shortest arc
 * in rotation, and the composition is exact at every instant, so the result
 * carries the interpolation of its inputs. Between two instants the composed
 * position is the chord of the arc the rotation sweeps, the trade-off the
 * temporal point trajectories already take.
 */
static void
tpose_compose_lfinfo(LiftedFunctionInfo *lfinfo, bool linear, bool invert)
{
  memset(lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo->func = (varfunc) &datum_pose_compose;
  lfinfo->numparam = 0;
  lfinfo->argtype[0] = T_TPOSE;
  lfinfo->argtype[1] = T_TPOSE;
  lfinfo->restype = T_TPOSE;
  lfinfo->reslinear = linear;
  lfinfo->invert = invert;
  return;
}

/**
 * @ingroup meos_pose_transf
 * @brief Return the composition of a temporal pose with the frame a pose names
 * @details The temporal value is the body, expressed in the frame @p frame
 * names; the result is the body in the frame @p frame is itself expressed in.
 * @param[in] body Temporal pose expressed in the frame the other one names
 * @param[in] frame Pose naming that frame
 * @errval NULL
 * @csqlfn #Tpose_apply_pose()
 */
Temporal *
tpose_compose_pose(const Temporal *body, const Pose *frame)
{
  VALIDATE_TPOSE(body, NULL); VALIDATE_NOT_NULL(frame, NULL);
  LiftedFunctionInfo lfinfo;
  tpose_compose_lfinfo(&lfinfo, MEOS_FLAGS_LINEAR_INTERP(body->flags), false);
  return tfunc_temporal_base(body, PointerGetDatum(frame), &lfinfo);
}

/**
 * @ingroup meos_pose_transf
 * @brief Return the composition of a pose with the frame a temporal pose names
 * @details The static value is the body, expressed in the frame the temporal
 * pose names, so a fixed child of a frame that moves is carried through the
 * whole movement of its parent.
 * @param[in] body Pose expressed in the frame the other one names
 * @param[in] frame Temporal pose naming that frame
 * @errval NULL
 * @csqlfn #Pose_apply_tpose()
 */
Temporal *
pose_compose_tpose(const Pose *body, const Temporal *frame)
{
  VALIDATE_NOT_NULL(body, NULL); VALIDATE_TPOSE(frame, NULL);
  LiftedFunctionInfo lfinfo;
  tpose_compose_lfinfo(&lfinfo, MEOS_FLAGS_LINEAR_INTERP(frame->flags), true);
  return tfunc_temporal_base(frame, PointerGetDatum(body), &lfinfo);
}

/**
 * @ingroup meos_pose_transf
 * @brief Return the composition of two temporal poses
 * @details Both frames move, so the result is defined on the time the two
 * share.
 * @param[in] body Temporal pose expressed in the frame the other one names
 * @param[in] frame Temporal pose naming that frame
 * @errval NULL
 * @csqlfn #Tpose_apply_tpose()
 */
Temporal *
tpose_compose_tpose(const Temporal *body, const Temporal *frame)
{
  VALIDATE_TPOSE(body, NULL); VALIDATE_TPOSE(frame, NULL);
  LiftedFunctionInfo lfinfo;
  tpose_compose_lfinfo(&lfinfo,
    MEOS_FLAGS_LINEAR_INTERP(body->flags) &&
    MEOS_FLAGS_LINEAR_INTERP(frame->flags), false);
  return tfunc_temporal_temporal(body, frame, &lfinfo);
}

/**
 * @ingroup meos_pose_transf
 * @brief Return the inverse of a temporal pose
 * @details The inverse of the pose of a body in a frame is the pose of that
 * frame in the body, so inverting a temporal pose changes the point of view
 * onto a moving object for the whole of its movement.
 * @param[in] temp Temporal pose
 * @errval NULL
 * @csqlfn #Tpose_inverse()
 */
Temporal *
tpose_inverse(const Temporal *temp)
{
  VALIDATE_TPOSE(temp, NULL);
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_pose_inverse;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TPOSE;
  lfinfo.restype = T_TPOSE;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************
 * Rigid motion functions
 *****************************************************************************/

/**
 * @brief Return a temporal pose moved by the rigid motion a pose states
 * @details The motion is lifted as #tpose_compose_pose lifts a composition
 * with a fixed frame, and it is exact between the instants as well as at them:
 * a fixed frame carries the linear interpolation of positions and the
 * shortest arc of rotations between two poses to those between the moved
 * poses, so the result keeps the interpolation of the input
 * @param[in] temp Temporal pose
 * @param[in] frame Pose stating the motion
 * @pre The temporal pose is not geodetic and shares the SRID of the frame
 */
Temporal *
tpose_motion(const Temporal *temp, const Pose *frame)
{
  assert(temp); assert(frame);
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_pose_motion;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TPOSE;
  lfinfo.argtype[1] = T_TPOSE;
  lfinfo.restype = T_TPOSE;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal_base(temp, PointerGetDatum(frame), &lfinfo);
}

/**
 * @brief Return a temporal pose moved by a frame, which the function frees,
 * as #tpose_motion moves it
 */
static Temporal *
tpose_motion_free(const Temporal *temp, Pose *frame)
{
  Temporal *result = tpose_motion(temp, frame);
  pfree(frame);
  return result;
}

/**
 * @ingroup meos_pose_transf
 * @brief Return a temporal pose translated by offsets
 * @details The offsets are those #tgeo_translate takes. A vertical offset
 * moves a two-dimensional value out of its plane, so the result is
 * three-dimensional; without one the value keeps its dimension
 * @param[in] temp Temporal pose
 * @param[in] deltax,deltay,deltaz Offsets
 * @csqlfn #Tpose_translate()
 */
Temporal *
tpose_translate(const Temporal *temp, double deltax, double deltay,
  double deltaz)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  if (! ensure_finite(deltax) || ! ensure_finite(deltay) ||
      ! ensure_finite(deltaz))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tpose_motion_free(temp, pose_motion_translate(deltax, deltay, deltaz,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_pose_transf
 * @brief Return a temporal pose rotated counter-clockwise about the vertical
 * through a point, as #tgeo_rotate rotates a temporal geo
 * @param[in] temp Temporal pose
 * @param[in] angle Angle in radians
 * @param[in] x0,y0 Coordinates of the centre of the rotation
 * @csqlfn #Tpose_rotate()
 */
Temporal *
tpose_rotate(const Temporal *temp, double angle, double x0, double y0)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  if (! ensure_finite(angle) || ! ensure_finite(x0) || ! ensure_finite(y0))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tpose_motion_free(temp, pose_motion_rotate(angle, x0, y0,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_pose_transf
 * @brief Return a temporal pose rotated counter-clockwise about the x axis,
 * as #tgeo_rotate_x rotates a temporal geo
 * @details The rotation moves a two-dimensional value out of its plane, so
 * the result is three-dimensional
 * @param[in] temp Temporal pose
 * @param[in] angle Angle in radians
 * @csqlfn #Tpose_rotate_x()
 */
Temporal *
tpose_rotate_x(const Temporal *temp, double angle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  if (! ensure_finite(angle))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tpose_motion_free(temp, pose_motion_rotate_x(angle,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_pose_transf
 * @brief Return a temporal pose rotated counter-clockwise about the y axis,
 * as #tgeo_rotate_y rotates a temporal geo
 * @details The rotation moves a two-dimensional value out of its plane, so
 * the result is three-dimensional
 * @param[in] temp Temporal pose
 * @param[in] angle Angle in radians
 * @csqlfn #Tpose_rotate_y()
 */
Temporal *
tpose_rotate_y(const Temporal *temp, double angle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  if (! ensure_finite(angle))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tpose_motion_free(temp, pose_motion_rotate_y(angle,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_pose_transf
 * @brief Return a temporal pose rotated counter-clockwise about the z axis,
 * as #tgeo_rotate_z rotates a temporal geo
 * @param[in] temp Temporal pose
 * @param[in] angle Angle in radians
 * @csqlfn #Tpose_rotate_z()
 */
Temporal *
tpose_rotate_z(const Temporal *temp, double angle)
{
  if (! ensure_finite(angle))
    return NULL;
  return tpose_rotate(temp, angle, 0.0, 0.0);
}

/**
 * @brief Lifted form of the projection of a pose to the ground: its x and y and
 * its yaw, the form of #datum_pose_yaw for a pose
 */
static Datum
datum_pose_force2d(Datum value)
{
  const Pose *pose = DatumGetPoseP(value);
  if (! MEOS_FLAGS_GET_Z(pose->flags))
    return PosePGetDatum(pose_copy(pose));
  return PosePGetDatum(pose_make_2d(pose->data[0], pose->data[1],
    pose_yaw(pose), MEOS_FLAGS_GET_GEODETIC(pose->flags), pose_srid(pose)));
}

/**
 * @brief Return true if every pose of a temporal value whose values are poses,
 * a temporal pose or a temporal rigid geometry, turns only about the
 * vertical
 * @details A quaternion turns about the vertical exactly where its X and Y
 * components are zero, read on the doubles the pose holds. The rotation of a
 * segment between two such poses is then about the vertical too, where its
 * projection to the ground agrees with it between the instants
 * (#tpose_force2d). A pose in two dimensions turns about the vertical
 * @param[in] temp Temporal value whose values are poses
 */
bool
tpose_turns_about_vertical(const Temporal *temp)
{
  if (! MEOS_FLAGS_GET_Z(temp->flags))
    return true;
  int count;
  Datum *values = temporal_values_p(temp, &count);
  bool result = true;
  for (int i = 0; result && i < count; i++)
  {
    const Pose *pose = DatumGetPoseP(values[i]);
    result = pose->data[4] == 0.0 && pose->data[5] == 0.0;
  }
  pfree(values);
  return result;
}

/**
 * @ingroup meos_pose_transf
 * @brief Return a temporal pose projected to the ground: the x and y of each
 * instant and its yaw, as #tgeo_force2d_intl drops the Z of a temporal geo
 * @details The rotation of a 3D segment takes the shortest arc between two
 * quaternions and that of a 2D segment the shortest way between two yaws, so
 * the two values agree at the instants, and between them where the rotation of
 * the segment is about the vertical
 * @param[in] temp Temporal pose
 * @csqlfn #Tpose_force2d()
 */
Temporal *
tpose_force2d(const Temporal *temp)
{
  VALIDATE_TPOSE(temp, NULL);
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_pose_force2d;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.restype = temp->temptype;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @brief Lift a pose-to-double Datum function through a temporal pose,
 * returning a temporal float
 * @details Shared backend for the @p yaw / @p pitch /
 * @p roll accessors below.
 * @details The interpolation of the result follows the dimension. A 2D pose
 * interpolates its stored angle linearly and that angle is its yaw, so the
 * projection of a linear 2D temporal pose is itself linear, and its pitch and
 * roll are constant. A 3D pose interpolates by SLERP, whose Tait-Bryan
 * decomposition is not linear in time, so the projection of a 3D temporal
 * pose is a step function: reading it between two instants answers the
 * angle of the instant on the left rather than an angle no pose holds.
 */
static Temporal *
tpose_lift_to_tfloat(const Temporal *temp, varfunc func)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = func;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TPOSE;
  lfinfo.restype = T_TFLOAT;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
    ! MEOS_FLAGS_GET_Z(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_pose_geopose_accessor
 * @brief Return the yaw angle of a temporal pose (radians) as a temporal
 * float, ZYX intrinsic Tait-Bryan convention
 * @param[in] temp Temporal pose
 * @csqlfn #Tpose_yaw()
 */
Temporal *
tpose_yaw(const Temporal *temp)
{
  VALIDATE_TPOSE(temp, NULL);
  return tpose_lift_to_tfloat(temp, (varfunc) &datum_pose_yaw);
}

/**
 * @ingroup meos_pose_geopose_accessor
 * @brief Return the pitch angle of a temporal pose (radians) as a temporal
 * float, ZYX intrinsic Tait-Bryan convention
 * @param[in] temp Temporal pose
 * @csqlfn #Tpose_pitch()
 */
Temporal *
tpose_pitch(const Temporal *temp)
{
  VALIDATE_TPOSE(temp, NULL);
  return tpose_lift_to_tfloat(temp, (varfunc) &datum_pose_pitch);
}

/**
 * @ingroup meos_pose_geopose_accessor
 * @brief Return the roll angle of a temporal pose (radians) as a temporal
 * float, ZYX intrinsic Tait-Bryan convention
 * @param[in] temp Temporal pose
 * @csqlfn #Tpose_roll()
 */
Temporal *
tpose_roll(const Temporal *temp)
{
  VALIDATE_TPOSE(temp, NULL);
  return tpose_lift_to_tfloat(temp, (varfunc) &datum_pose_roll);
}

/**
 * @ingroup meos_pose_geopose_accessor
 * @brief Return the speed of a temporal pose as a temporal float
 * @details The result is the magnitude of the position-component
 * velocity, i.e. distance travelled per unit time. The orientation
 * component is not part of this scalar — angular velocity has its own
 * accessor @p tpose_angular_speed.
 * @param[in] temp Temporal pose
 * @errval NULL
 * @csqlfn #Tpose_speed()
 */
Temporal *
tpose_speed(const Temporal *temp)
{
  VALIDATE_TPOSE(temp, NULL);
  Temporal *traj = tpose_to_tpoint(temp);
  if (! traj)
    return NULL;
  Temporal *result = tpoint_speed(traj, true);
  pfree(traj);
  return result;
}

/**
 * @brief Per-segment angular speed for a TSequence of tpose with linear
 * interpolation
 * @details Builds a step-interpolation TSequence of tfloat where each instant
 * carries the constant @p |omega| of the segment that starts at it.
 */
static TSequence *
tposeseq_angular_speed(const TSequence *seq)
{
  assert(seq); assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));

  /* Instantaneous sequence — no segment, no angular speed. */
  if (seq->count == 1)
    return NULL;

  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  const Pose *pose1 = DatumGetPoseP(tinstant_value_p(inst1));
  double angspeed = 0.0;
  for (int i = 0; i < seq->count - 1; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i + 1);
    const Pose *pose2 = DatumGetPoseP(tinstant_value_p(inst2));
    double dt = (double) (inst2->t - inst1->t) / 1000000.0;
    angspeed = (dt > 0.0) ?
      pose_angular_distance(pose1, pose2) / dt : 0.0;
    instants[i] = tinstant_make(Float8GetDatum(angspeed), T_TFLOAT, inst1->t);
    inst1 = inst2;
    pose1 = pose2;
  }
  /* The trailing instant carries the previous segment's value, so the
   * step-interpolated tfloat is well-defined on the closed interval. */
  instants[seq->count - 1] = tinstant_make(Float8GetDatum(angspeed),
    T_TFLOAT, seq->period.upper);
  TSequence *result = tsequence_make(instants, seq->count,
    seq->period.lower_inc, seq->period.upper_inc, STEP, NORMALIZE);
  pfree_array((void **) instants, seq->count);
  return result;
}

/**
 * @brief Per-sequenceset angular speed
 */
static TSequenceSet *
tposeseqset_angular_speed(const TSequenceSet *ss)
{
  TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
  int nseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    TSequence *r = tposeseq_angular_speed(seq);
    if (r) sequences[nseqs++] = r;
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @ingroup meos_pose_geopose_accessor
 * @brief Return the angular speed of a temporal pose (radians per unit
 * time) as a step-interpolated temporal float
 * @details For 2D poses this is the per-segment shortest-arc theta delta
 * divided by the segment duration. For 3D poses this is the angle by which
 * the segment turns (#pose_angular_distance) divided by the segment
 * duration; a segment turns about one axis at one rate, so the resulting
 * tfloat is step-interpolated.
 * @param[in] temp Temporal pose with linear interpolation
 * @note An instantaneous tpose spans no duration to turn over, so it has no
 * angular speed and the answer is NULL
 * @errval NULL
 * @csqlfn #Tpose_angular_speed()
 */
Temporal *
tpose_angular_speed(const Temporal *temp)
{
  VALIDATE_TPOSE(temp, NULL);
  if (! ensure_linear_interp(temp->flags))
    return NULL;
  switch (temp->subtype)
  {
    case TINSTANT:
      return NULL;
    case TSEQUENCE:
      return (Temporal *) tposeseq_angular_speed((TSequence *) temp);
    default: /* TSEQUENCESET */
      return (Temporal *) tposeseqset_angular_speed(
        (TSequenceSet *) temp);
  }
}

/**
 * @brief Apply the rigid-body transform of the pose of each instant of a
 * sequence to the body geometry
 * @details This is the per-sequence builder of @p applyPose, producing a
 * tgeompoint sequence with the same temporal shape as the input.
 */
static TSequence *
tposeseq_apply_geo(const TSequence *seq, const GSERIALIZED *body)
{
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    const Pose *pose = DatumGetPoseP(tinstant_value_p(inst));
    GSERIALIZED *world = pose_apply_geo(pose, body);
    if (world == NULL)
    {
      for (int j = 0; j < i; j++) pfree(instants[j]);
      pfree(instants);
      return NULL;
    }
    instants[i] = tinstant_make(GserializedPGetDatum(world), T_TGEOMPOINT,
      inst->t);
    pfree(world);
  }
  TSequence *result = tsequence_make(instants, seq->count,
    seq->period.lower_inc, seq->period.upper_inc,
    MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE);
  pfree_array((void **) instants, seq->count);
  return result;
}

/**
 * @ingroup meos_pose_geopose_accessor
 * @brief Return the world-frame trajectory obtained by applying a
 * temporal pose to a body-frame geometry
 * @details Per instant the rigid-body transform @p R(q_i) · v + p_i is
 * applied to the body geometry; the result is a temporal point with the
 * same subtype and interpolation as the input @p tpose. The output is a
 * tgeompoint carrying the per-instant transformed point, so the body
 * geometry must be a point here, unlike in the static
 * #pose_apply_geo(). Linear interpolation of
 * the resulting trajectory is the chord on each segment, which
 * approximates the true rigid-body trajectory (a circular arc under
 * SLERP); the same linear-interpolation trade-off MobilityDB already
 * uses for spatial trajectories.
 * @param[in] temp Temporal pose
 * @param[in] body Body-frame point
 * @errval NULL
 * @csqlfn #Tpose_apply_geo()
 */
Temporal *
tpose_apply_geo(const Temporal *temp, const GSERIALIZED *body)
{
  VALIDATE_TPOSE(temp, NULL); VALIDATE_NOT_NULL(body, NULL);

  switch (temp->subtype)
  {
    case TINSTANT:
    {
      const TInstant *inst = (const TInstant *) temp;
      const Pose *pose = DatumGetPoseP(tinstant_value_p(inst));
      GSERIALIZED *world = pose_apply_geo(pose, body);
      if (world == NULL) return NULL;
      return (Temporal *) tinstant_make(GserializedPGetDatum(world),
        T_TGEOMPOINT, inst->t);
    }
    case TSEQUENCE:
      return (Temporal *) tposeseq_apply_geo((const TSequence *) temp, body);
    default: /* TSEQUENCESET */
    {
      const TSequenceSet *ss = (const TSequenceSet *) temp;
      TSequence **sequences = palloc(sizeof(TSequence *) * ss->count);
      for (int i = 0; i < ss->count; i++)
      {
        TSequence *r = tposeseq_apply_geo(TSEQUENCESET_SEQ_N(ss, i), body);
        if (! r)
        {
          for (int j = 0; j < i; j++) pfree(sequences[j]);
          pfree(sequences);
          return NULL;
        }
        sequences[i] = r;
      }
      return (Temporal *) tsequenceset_make_free(sequences, ss->count, NORMALIZE);
    }
  }
}

/*****************************************************************************/

/**
 * @ingroup meos_pose_accessor
 * @brief Return a copy of the start value of a temporal pose
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_start_value()
 */
Pose *
tpose_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  return DatumGetPoseP(temporal_start_value(temp));
}

/**
 * @ingroup meos_pose_accessor
 * @brief Return a copy of the end value of a temporal pose
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_end_value()
 */
Pose *
tpose_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  return DatumGetPoseP(temporal_end_value(temp));
}

/**
 * @ingroup meos_pose_accessor
 * @brief Return a copy of the n-th value of a temporal pose
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
tpose_value_n(const Temporal *temp, int n, Pose **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetPoseP(dresult);
  return true;
}

/**
 * @ingroup meos_pose_accessor
 * @brief Return the array of copies of base values of a temporal pose
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
Pose **
tpose_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  Pose **result = palloc(sizeof(Pose *) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = pose_copy(DatumGetPoseP(datumarr[i]));
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_pose_transf
 * @brief Return the distinct values of a temporal pose, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
tpose_unnest(const Temporal *temp, Pose ***values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  Pose **vals = palloc(sizeof(Pose *) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetPoseP(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/*****************************************************************************/

/**
 * @brief Return the points of a temporal pose
 */
Set *
tposeinst_points(const TInstant *inst)
{
  const Pose *pose = DatumGetPoseP(tinstant_value_p(inst));
  GSERIALIZED *gs = pose_to_point(pose);
  Datum value = PointerGetDatum(gs);
  Set *result = set_make_exp(&value, 1, 1, T_GEOMETRY, ORDER_NO);
  pfree(gs);
  return result;
}

/**
 * @brief Return the points of a temporal pose
 */
Set *
tposeseq_points(const TSequence *seq)
{
  Datum *values = palloc(sizeof(Datum) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    const Pose *pose = DatumGetPoseP(tinstant_value_p(TSEQUENCE_INST_N(seq, i)));
    values[i] = PointerGetDatum(pose_to_point(pose));
  }
  datumarr_sort(values, seq->count, T_GEOMETRY);
  int count = datumarr_remove_duplicates(values, seq->count, T_GEOMETRY);
  Set *result = set_make_exp(values, count, count, T_GEOMETRY, ORDER_NO);
  for (int i = 0; i < seq->count; i++)
    pfree(DatumGetPointer(values[i]));
  pfree(values);
  return result;
}

/**
 * @brief Return the points of a temporal pose
 */
Set *
tposeseqset_points(const TSequenceSet *ss)
{
  Datum *values = palloc(sizeof(int64) * ss->totalcount);
  int nvalues = 0;
  for (int i = 0; i < ss->count; i++)
  {
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    for (int j = 0; j < seq->count; j++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, j);
      const Pose *pose = DatumGetPoseP(tinstant_value_p(inst));
      values[nvalues++] = PointerGetDatum(pose_to_point(pose));
    }
  }
  datumarr_sort(values, ss->totalcount, T_GEOMETRY);
  int count = datumarr_remove_duplicates(values, ss->totalcount, T_GEOMETRY);
  Set *result = set_make_exp(values, count, count, T_GEOMETRY, ORDER_NO);
  for (int i = 0; i < ss->totalcount; i++)
    pfree(DatumGetPointer(values[i]));
  pfree(values);
  return result;
}

/**
 * @ingroup meos_pose_accessor
 * @brief Return the array of points of a temporal pose
 * @csqlfn #Tpose_points()
 */
Set *
tpose_points(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL);

  assert(temptype_subtype(temp->subtype));
  switch (temp->subtype)
  {
    case TINSTANT:
      return tposeinst_points((TInstant *) temp);
    case TSEQUENCE:
      return tposeseq_points((TSequence *) temp);
    default: /* TSEQUENCESET */
      return tposeseqset_points((TSequenceSet *) temp);
  }
}

/**
 * @ingroup meos_pose_accessor
 * @brief Return the value of a temporal pose at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] result Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tpose_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  Pose **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(result, false); VALIDATE_TPOSE(temp, false);

  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *result = DatumGetPoseP(res);
  return true;
}

/*****************************************************************************
 * Restriction functions
 *****************************************************************************/

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal pose restricted to a pose
 * @param[in] temp Temporal value
 * @param[in] pose Value
 * @csqlfn #Temporal_at_value()
 */
Temporal *
tpose_at_pose(const Temporal *temp, const Pose *pose)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSE(temp, NULL); VALIDATE_NOT_NULL(pose, NULL);
  return temporal_restrict_value(temp, PointerGetDatum(pose), REST_AT);
}

/**
 * @ingroup meos_pose_restrict
 * @brief Return a temporal pose restricted to the complement of a 
 * pose
 * @param[in] temp Temporal value
 * @param[in] pose Value
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
tpose_minus_pose(const Temporal *temp, const Pose *pose)
{
  VALIDATE_TPOSE(temp, NULL); VALIDATE_NOT_NULL(pose, NULL);
  return temporal_restrict_value(temp, PointerGetDatum(pose), REST_MINUS);
}

/*****************************************************************************/
