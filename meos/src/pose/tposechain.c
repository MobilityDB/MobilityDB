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
 * @brief General functions for temporal pose chains
 */

/* C */
#include <assert.h>
#include <limits.h>
/* Postgres */
#include <postgres.h>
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
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#include "pose/posechain.h"
#include "pose/tposechain.h"

/*****************************************************************************
 * Validity functions
 *****************************************************************************/

/**
 * @brief Ensure the validity of a temporal pose chain and a geometry
 */
bool
ensure_valid_tposechain_geo(const Temporal *temp, const GSERIALIZED *gs)
{
  VALIDATE_TPOSECHAIN(temp, false); VALIDATE_NOT_NULL(gs, false);
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a temporal pose chain and a pose chain
 */
bool
ensure_valid_tposechain_posechain(const Temporal *temp, const PoseChain *pc)
{
  VALIDATE_TPOSECHAIN(temp, false); VALIDATE_NOT_NULL(pc, false);
  if (! ensure_same_srid(tspatial_srid(temp), posechain_srid(pc)))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of a temporal pose chain and a spatiotemporal box
 */
bool
ensure_valid_tposechain_stbox(const Temporal *temp, const STBox *box)
{
  VALIDATE_TPOSECHAIN(temp, false); VALIDATE_NOT_NULL(box, false);
  if (! ensure_has_X(T_STBOX, box->flags) ||
      ! ensure_same_srid(tspatial_srid(temp), box->srid))
    return false;
  return true;
}

/**
 * @brief Ensure the validity of two temporal pose chains
 */
bool
ensure_valid_tposechain_tposechain(const Temporal *temp1,
  const Temporal *temp2)
{
  VALIDATE_TPOSECHAIN(temp1, false); VALIDATE_TPOSECHAIN(temp2, false);
  if (! ensure_same_srid(tspatial_srid(temp1), tspatial_srid(temp2)))
    return false;
  return true;
}

/**
 * @brief Ensure that two temporal pose chain instants hold the same number of
 * links
 * @details The link count of a temporal pose chain is the same at every
 * instant: a chain that gains a joint is a different structure rather than a
 * later value of the same one. The check holds whatever the interpolation,
 * since it is the identity of the value that requires it and not the blend
 * between two of them.
 * @param[in] inst1,inst2 Temporal instants
 */
bool
ensure_same_count_tposechaininst(const TInstant *inst1, const TInstant *inst2)
{
  assert(inst1); assert(inst2);
  return ensure_same_count_posechain(
    DatumGetPoseChainP(tinstant_value_p(inst1)),
    DatumGetPoseChainP(tinstant_value_p(inst2)));
}

/*****************************************************************************
 * Intersection functions
 *****************************************************************************/

/**
 * @brief Return 1 or 0 if a temporal pose chain segment intersects a pose
 * chain during the period defined by the output timestamps
 * @param[in] start,end Base values defining the segment
 * @param[in] value Base value
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t1,t2 Timestamps defining the resulting period, may be equal
 */
int
tposechainsegm_intersection_value(Datum start, Datum end, Datum value,
  TimestampTz lower, TimestampTz upper, TimestampTz *t1, TimestampTz *t2)
{
  assert(lower < upper); assert(t1); assert(t2);
  /* Locate the value in the segment: every link locates at the ratio the
   * chain moves through, so a chain that differs from the segment in any one
   * of its links is not on it */
  long double fraction = posechainsegm_locate(DatumGetPoseChainP(start),
    DatumGetPoseChainP(end), DatumGetPoseChainP(value));
  if (fraction < 0.0)
    return 0;
  double duration = (double) (upper - lower);
  *t1 = lower + (TimestampTz) (duration * (double) fraction);
  if (t2)
    *t2 = *t1;
  return 1;
}

/**
 * @brief Return 1 if two temporal pose chain segments intersect during the
 * period defined by the output timestamps, return 0 otherwise
 * @param[in] start1,end1 Temporal instants defining the first segment
 * @param[in] start2,end2 Temporal instants defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t1,t2 Timestamps defining the resulting period, may be equal
 * @note The candidate instant is derived from the composed position of the
 * two chains; the lifting infrastructure verifies equality of the whole
 * value at the returned timestamp
 */
int
tposechainsegm_intersection(Datum start1, Datum end1, Datum start2,
  Datum end2, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2)
{
  assert(lower < upper); assert(t1); assert(t2);
  GSERIALIZED *gs1 = posechain_to_point(DatumGetPoseChainP(start1));
  GSERIALIZED *gs2 = posechain_to_point(DatumGetPoseChainP(end1));
  GSERIALIZED *gs3 = posechain_to_point(DatumGetPoseChainP(start2));
  GSERIALIZED *gs4 = posechain_to_point(DatumGetPoseChainP(end2));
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
 * @ingroup meos_posechain_inout
 * @brief Return a temporal pose chain from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @csqlfn #Tposechain_in(), #Tspatial_from_ewkt()
 */
Temporal *
tposechain_in(const char *str)
{
  VALIDATE_NOT_NULL(str, NULL);
  return tspatial_parse(&str, T_TPOSECHAIN);
}

/**
 * @ingroup meos_internal_posechain_inout
 * @brief Return a temporal pose chain instant from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 */
TInstant *
tposechaininst_in(const char *str)
{
  /* Call the superclass function */
  Temporal *temp = tposechain_in(str);
  assert(temp->subtype == TINSTANT);
  return (TInstant *) temp;
}

/**
 * @ingroup meos_internal_posechain_inout
 * @brief Return a temporal pose chain sequence from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] interp Interpolation
 */
TSequence *
tposechainseq_in(const char *str, interpType interp UNUSED)
{
  /* Call the superclass function */
  Temporal *temp = tposechain_in(str);
  assert(temp->subtype == TSEQUENCE);
  return (TSequence *) temp;
}

/**
 * @ingroup meos_internal_posechain_inout
 * @brief Return a temporal pose chain sequence set from its Well-Known Text
 * (WKT) representation
 * @param[in] str String
 */
TSequenceSet *
tposechainseqset_in(const char *str)
{
  /* Call the superclass function */
  Temporal *temp = tposechain_in(str);
  assert(temp->subtype == TSEQUENCESET);
  return (TSequenceSet *) temp;
}

/**
 * @ingroup meos_posechain_inout
 * @brief Return a temporal pose chain from its MF-JSON representation
 * @param[in] mfjson MFJSON string
 * @errval NULL
 * @csqlfn #Temporal_from_mfjson()
 * @see #temporal_from_mfjson()
 */
Temporal *
tposechain_from_mfjson(const char *mfjson)
{
  VALIDATE_NOT_NULL(mfjson, NULL);
  return temporal_from_mfjson(mfjson, T_TPOSECHAIN);
}

/*****************************************************************************
 * Constructor functions
 *****************************************************************************/

/**
 * @ingroup meos_posechain_constructor
 * @brief Return a temporal pose chain instant from a pose chain and a
 * timestamptz
 * @param[in] pc Value
 * @param[in] t Timestamp
 * @csqlfn #Tinstant_constructor()
 */
TInstant *
tposechaininst_make(const PoseChain *pc, TimestampTz t)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pc, NULL);
  return tinstant_make(PointerGetDatum(pc), T_TPOSECHAIN, t);
}

/**
 * @ingroup meos_posechain_constructor
 * @brief Return a temporal pose chain from a pose chain and the time frame of
 * another temporal value
 * @param[in] pc Value
 * @param[in] temp Temporal value
 */
Temporal *
tposechain_from_base_temp(const PoseChain *pc, const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pc, NULL); VALIDATE_NOT_NULL(temp, NULL);
  return temporal_from_base_temp(PointerGetDatum(pc), T_TPOSECHAIN, temp);
}

/**
 * @ingroup meos_posechain_constructor
 * @brief Return a temporal pose chain discrete sequence from a pose chain and
 * a timestamptz set
 * @param[in] pc Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
tposechainseq_from_base_tstzset(const PoseChain *pc, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pc, NULL); VALIDATE_TSTZSET(s, NULL);
  return tsequence_from_base_tstzset(PointerGetDatum(pc), T_TPOSECHAIN, s);
}

/**
 * @ingroup meos_posechain_constructor
 * @brief Return a temporal pose chain sequence from a pose chain and a
 * timestamptz span
 * @param[in] pc Value
 * @param[in] s Span
 * @param[in] interp Interpolation
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
tposechainseq_from_base_tstzspan(const PoseChain *pc, const Span *s,
  interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pc, NULL); VALIDATE_TSTZSPAN(s, NULL);
  return tsequence_from_base_tstzspan(PointerGetDatum(pc), T_TPOSECHAIN, s,
    interp);
}

/**
 * @ingroup meos_posechain_constructor
 * @brief Return a temporal pose chain sequence set from a pose chain and a
 * timestamptz span set
 * @param[in] pc Value
 * @param[in] ss Span set
 * @param[in] interp Interpolation
 * @csqlfn #Tsequenceset_from_base_tstzspanset()
 */
TSequenceSet *
tposechainseqset_from_base_tstzspanset(const PoseChain *pc, const SpanSet *ss,
  interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(pc, NULL); VALIDATE_TSTZSPANSET(ss, NULL);
  return tsequenceset_from_base_tstzspanset(PointerGetDatum(pc),
    T_TPOSECHAIN, ss, interp);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

/**
 * @ingroup meos_posechain_conversion
 * @brief Return a temporal pose from a temporal pose chain
 * @details Every instant holds the pose the whole chain composes to, which is
 * where its innermost frame sits in the frame of the chain.
 * @param[in] temp Temporal pose chain
 * @note The result is a step function. Composing a chain multiplies the
 * rotations of its links, so the pose of the chain interpolated between two
 * instants is not the pose interpolated between the two composed poses, and a
 * linear result would answer a pose the chain never holds. A chain of one
 * link composes to itself, so there the interpolation of the input carries
 * over unchanged.
 * @csqlfn #Tposechain_to_tpose()
 */
Temporal *
tposechain_to_tpose(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_posechain_pose;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = temptype_basetype(temp->temptype);
  lfinfo.restype = T_TPOSE;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags) &&
    tposechain_num_poses(temp) == 1;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_posechain_conversion
 * @brief Convert a temporal pose chain, planar or geodetic, into a temporal
 * geometry point
 * @details The value converts through #tposechain_to_tpose and #tpose_to_tgeompoint, as
 * every spatial type does
 * @param[in] temp Temporal pose chain
 * @errval NULL
 * @csqlfn #Tposechain_to_tgeompoint()
 */
Temporal *
tposechain_to_tgeompoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  Temporal *tpose = tposechain_to_tpose(temp);
  if (! tpose)
    return NULL;
  Temporal *result = tpose_to_tgeompoint(tpose);
  pfree(tpose);
  return result;
}

/**
 * @ingroup meos_posechain_conversion
 * @brief Convert a temporal pose chain, planar or geodetic, into a temporal
 * geography point
 * @details The value converts through #tposechain_to_tpose and #tpose_to_tgeogpoint, as
 * every spatial type does
 * @param[in] temp Temporal pose chain
 * @errval NULL
 * @csqlfn #Tposechain_to_tgeogpoint()
 */
Temporal *
tposechain_to_tgeogpoint(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  Temporal *tpose = tposechain_to_tpose(temp);
  if (! tpose)
    return NULL;
  Temporal *result = tpose_to_tgeogpoint(tpose);
  pfree(tpose);
  return result;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_posechain_accessor
 * @brief Return the number of links every value of a temporal pose chain
 * holds
 * @details The link count is the same at every instant, so one instant
 * answers for the whole value.
 * @param[in] temp Temporal pose chain
 * @errval -1
 * @csqlfn #Tposechain_num_poses()
 */
int
tposechain_num_poses(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, -1);
  const TInstant *inst = temporal_start_inst(temp);
  return posechain_num_poses(DatumGetPoseChainP(tinstant_value_p(inst)));
}

/**
 * @ingroup meos_posechain_accessor
 * @brief Return the array of copies of base values of a temporal pose chain
 * @param[in] temp Temporal value
 * @param[out] count Number of values in the output array
 */
PoseChain **
tposechain_values(const Temporal *temp, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  Datum *datumarr = temporal_values_p(temp, count);
  PoseChain **result = palloc(sizeof(PoseChain *) * *count);
  for (int i = 0; i < *count; i++)
    result[i] = posechain_copy(DatumGetPoseChainP(datumarr[i]));
  pfree(datumarr);
  return result;
}

/**
 * @ingroup meos_posechain_accessor
 * @brief Return a copy of the start value of a temporal pose chain
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_start_value()
 */
PoseChain *
tposechain_start_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  return DatumGetPoseChainP(temporal_start_value(temp));
}

/**
 * @ingroup meos_posechain_accessor
 * @brief Return a copy of the end value of a temporal pose chain
 * @param[in] temp Temporal value
 * @errval NULL
 * @csqlfn #Temporal_end_value()
 */
PoseChain *
tposechain_end_value(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  return DatumGetPoseChainP(temporal_end_value(temp));
}

/**
 * @ingroup meos_posechain_accessor
 * @brief Return the value of a temporal pose chain at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] result Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tposechain_value_at_timestamptz(const Temporal *temp, TimestampTz t,
  bool strict, PoseChain **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_at_timestamptz(temp, t, strict, &dresult))
    return false;
  *result = DatumGetPoseChainP(dresult);
  return true;
}

/**
 * @ingroup meos_posechain_accessor
 * @brief Return a copy of the n-th value of a temporal pose chain
 * @param[in] temp Temporal value
 * @param[in] n Number
 * @param[out] result Value
 * @csqlfn #Temporal_value_n()
 */
bool
tposechain_value_n(const Temporal *temp, int n, PoseChain **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, false); VALIDATE_NOT_NULL(result, false);
  Datum dresult;
  if (! temporal_value_n(temp, n, &dresult))
    return false;
  *result = DatumGetPoseChainP(dresult);
  return true;
}

/**
 * @ingroup meos_posechain_transf
 * @brief Return the distinct values of a temporal pose chain, each with the span set on
 * which it is taken
 * @param[in] temp Temporal value
 * @param[out] values Array of the distinct values
 * @param[out] count Number of values in the output arrays
 * @return Array of span sets, the i-th one the time on which @p temp takes
 * the i-th value
 * @csqlfn #Temporal_unnest()
 */
SpanSet **
tposechain_unnest(const Temporal *temp, PoseChain ***values, int *count)
{
  /* The out parameter is defined even when a later check fails */
  VALIDATE_NOT_NULL(count, NULL);
  *count = 0;
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL); VALIDATE_NOT_NULL(values, NULL);
  if (! ensure_nonlinear_interp(temp->flags))
    return NULL;

  Datum *datums;
  SpanSet **result = temporal_unnest(temp, &datums, count);
  /* The datums are copies, so the values take them over */
  PoseChain **vals = palloc(sizeof(PoseChain *) * *count);
  for (int i = 0; i < *count; i++)
    vals[i] = DatumGetPoseChainP(datums[i]);
  *values = vals;
  pfree(datums);
  return result;
}

/*****************************************************************************
 * Rigid motion functions
 *****************************************************************************/

/**
 * @brief Return a temporal pose chain moved by the rigid motion a pose
 * states, as #tpose_motion moves a temporal pose
 * @details The motion carries the first link of every value and the later
 * links keep theirs, so a chain interpolated link by link keeps its
 * interpolation
 * @param[in] temp Temporal pose chain
 * @param[in] frame Pose stating the motion, which the function frees
 */
static Temporal *
tposechain_motion_free(const Temporal *temp, Pose *frame)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_posechain_motion;
  lfinfo.numparam = 0;
  lfinfo.argtype[0] = T_TPOSECHAIN;
  lfinfo.argtype[1] = T_TPOSE;
  lfinfo.restype = T_TPOSECHAIN;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  Temporal *result = tfunc_temporal_base(temp, PointerGetDatum(frame),
    &lfinfo);
  pfree(frame);
  return result;
}

/**
 * @ingroup meos_posechain_transf
 * @brief Return a temporal pose chain translated by offsets, as
 * #tpose_translate translates a temporal pose
 * @param[in] temp Temporal pose chain
 * @param[in] deltax,deltay,deltaz Offsets
 * @csqlfn #Tposechain_translate()
 */
Temporal *
tposechain_translate(const Temporal *temp, double deltax, double deltay,
  double deltaz)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  if (! ensure_finite(deltax) || ! ensure_finite(deltay) ||
      ! ensure_finite(deltaz))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tposechain_motion_free(temp, pose_motion_translate(deltax, deltay,
    deltaz, tspatial_srid(temp)));
}

/**
 * @ingroup meos_posechain_transf
 * @brief Return a temporal pose chain rotated counter-clockwise about the
 * vertical through a point, as #tpose_rotate rotates a temporal pose
 * @param[in] temp Temporal pose chain
 * @param[in] angle Angle in radians
 * @param[in] x0,y0 Coordinates of the centre of the rotation
 * @csqlfn #Tposechain_rotate()
 */
Temporal *
tposechain_rotate(const Temporal *temp, double angle, double x0, double y0)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  if (! ensure_finite(angle) || ! ensure_finite(x0) || ! ensure_finite(y0))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tposechain_motion_free(temp, pose_motion_rotate(angle, x0, y0,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_posechain_transf
 * @brief Return a temporal pose chain rotated counter-clockwise about the x
 * axis, as #tpose_rotate_x rotates a temporal pose
 * @param[in] temp Temporal pose chain
 * @param[in] angle Angle in radians
 * @csqlfn #Tposechain_rotate_x()
 */
Temporal *
tposechain_rotate_x(const Temporal *temp, double angle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  if (! ensure_finite(angle))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tposechain_motion_free(temp, pose_motion_rotate_x(angle,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_posechain_transf
 * @brief Return a temporal pose chain rotated counter-clockwise about the y
 * axis, as #tpose_rotate_y rotates a temporal pose
 * @param[in] temp Temporal pose chain
 * @param[in] angle Angle in radians
 * @csqlfn #Tposechain_rotate_y()
 */
Temporal *
tposechain_rotate_y(const Temporal *temp, double angle)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOSECHAIN(temp, NULL);
  if (! ensure_finite(angle))
    return NULL;
  if (! ensure_not_geodetic(temp->flags))
    return NULL;
  return tposechain_motion_free(temp, pose_motion_rotate_y(angle,
    tspatial_srid(temp)));
}

/**
 * @ingroup meos_posechain_transf
 * @brief Return a temporal pose chain rotated counter-clockwise about the z
 * axis, as #tpose_rotate_z rotates a temporal pose
 * @param[in] temp Temporal pose chain
 * @param[in] angle Angle in radians
 * @csqlfn #Tposechain_rotate_z()
 */
Temporal *
tposechain_rotate_z(const Temporal *temp, double angle)
{
  if (! ensure_finite(angle))
    return NULL;
  return tposechain_rotate(temp, angle, 0.0, 0.0);
}

/*****************************************************************************
 * Restriction functions
 *****************************************************************************/

/**
 * @ingroup meos_posechain_restrict
 * @brief Return a temporal pose chain restricted to a pose chain
 * @param[in] temp Temporal value
 * @param[in] pc Pose chain
 * @csqlfn #Temporal_at_value()
 */
Temporal *
tposechain_at_value(const Temporal *temp, const PoseChain *pc)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tposechain_posechain(temp, pc))
    return NULL;
  return temporal_restrict_value(temp, PointerGetDatum(pc), REST_AT);
}

/**
 * @ingroup meos_posechain_restrict
 * @brief Return a temporal pose chain restricted to the complement of a pose
 * chain
 * @param[in] temp Temporal value
 * @param[in] pc Pose chain
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
tposechain_minus_value(const Temporal *temp, const PoseChain *pc)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tposechain_posechain(temp, pc))
    return NULL;
  return temporal_restrict_value(temp, PointerGetDatum(pc), REST_MINUS);
}

/*****************************************************************************/

/**
 * @brief Return the pose of joint @p n of a pose chain, the composition of
 * its first @p n links, as a datum
 */
static Datum
datum_posechain_joint_pose(Datum pc, Datum n)
{
  return PointerGetDatum(posechain_prefix_pose(DatumGetPoseChainP(pc),
    DatumGetInt32(n)));
}

/**
 * @brief Return the temporal pose of joint @p n of a temporal pose chain
 * @details Joint 1 is the first link, which moves as the link moves. A joint
 * composed of more than one link is a step function, as
 * #tposechain_to_tpose holds the composed pose of the chain: composing the
 * links multiplies their rotations, so the joint interpolated between two
 * instants is not the pose interpolated between its two composed poses
 * @param[in] temp Temporal pose chain
 * @param[in] n Joint, from 1 to the number of links of the chain
 */
static Temporal *
tposechain_joint_tpose(const Temporal *temp, int n)
{
  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &datum_posechain_joint_pose;
  lfinfo.numparam = 1;
  lfinfo.param[0] = Int32GetDatum(n);
  lfinfo.argtype[0] = temptype_basetype(temp->temptype);
  lfinfo.restype = T_TPOSE;
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags) && n == 1;
  return tfunc_temporal(temp, &lfinfo);
}

/**
 * @ingroup meos_internal_posechain_restrict
 * @brief Return a temporal pose chain restricted to (the complement of) a
 * spatiotemporal box
 * @details A chain lies in a box at a time when any of its joints lies in it,
 * as the box of a chain covers every joint (#posechain_set_stbox): the
 * restriction keeps the union of the times at which the position of a joint
 * lies in the box (#tposechain_joint_tpose, #tgeo_restrict_stbox), or the
 * other times
 * @param[in] temp Temporal pose chain
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tposechain_restrict_stbox(const Temporal *temp, const STBox *box,
  bool border_inc, bool atfunc)
{
  /* Ensure the validity of the arguments */
  if (! ensure_valid_tposechain_stbox(temp, box))
    return NULL;

  int count = tposechain_num_poses(temp);
  SpanSet *inside = NULL;
  for (int n = 1; n <= count; n++)
  {
    Temporal *tpose = tposechain_joint_tpose(temp, n);
    Temporal *tpoint = tpose_to_tpoint(tpose);
    Temporal *res = tgeo_restrict_stbox(tpoint, box, border_inc, REST_AT);
    if (res)
    {
      SpanSet *ss = temporal_time(res);
      if (! inside)
        inside = ss;
      else
      {
        SpanSet *acc = union_spanset_spanset(inside, ss);
        pfree(inside); pfree(ss);
        inside = acc;
      }
      pfree(res);
    }
    pfree(tpoint); pfree(tpose);
  }
  if (! inside)
    return atfunc ? NULL : temporal_copy(temp);
  Temporal *result = temporal_restrict_tstzspanset(temp, inside, atfunc);
  pfree(inside);
  return result;
}

/**
 * @ingroup meos_posechain_restrict
 * @brief Return a temporal pose chain restricted to a spatiotemporal box,
 * the times at which one of its joints lies in the box
 * @param[in] temp Temporal pose chain
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @errval NULL
 * @csqlfn #Tposechain_at_stbox()
 */
Temporal *
tposechain_at_stbox(const Temporal *temp, const STBox *bbox, bool border_inc)
{
  return tposechain_restrict_stbox(temp, bbox, border_inc, REST_AT);
}

/**
 * @ingroup meos_posechain_restrict
 * @brief Return a temporal pose chain restricted to the complement of a
 * spatiotemporal box, the times at which none of its joints lies in the box
 * @param[in] temp Temporal pose chain
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @errval NULL
 * @csqlfn #Tposechain_minus_stbox()
 */
Temporal *
tposechain_minus_stbox(const Temporal *temp, const STBox *bbox,
  bool border_inc)
{
  return tposechain_restrict_stbox(temp, bbox, border_inc, REST_MINUS);
}

/*****************************************************************************/
