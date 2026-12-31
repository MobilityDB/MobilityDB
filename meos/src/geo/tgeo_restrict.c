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
 * @brief Spatial restriction functions for temporal points
 */

/* C */
#include <assert.h>
#include <limits.h>
/* PostgreSQL */
#include <postgres.h>
#include <utils/float.h>
#include <utils/timestamp.h>
/* PostGIS */
#include <liblwgeom.h>
#include <liblwgeom_internal.h>
#include <lwgeodetic.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include <pgtypes.h>
#include "temporal/lifting.h"
#include "temporal/span.h"
#include "temporal/temporal_restrict.h"
#include "temporal/tcellindex.h"
#include "temporal/tsequence.h"
#include "temporal/type_util.h"
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo.h"
#include "geo/tgeo_restrict.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tgeo_spatialrels.h"

/*****************************************************************************/

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal geo restricted to a geometry/geography
 * @param[in] temp Temporal value
 * @param[in] gs Value
 * @csqlfn #Temporal_at_value()
 */
Temporal *
tgeo_at_value(const Temporal *temp, GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(gs, NULL);
  return temporal_restrict_value(temp, PointerGetDatum(gs), REST_AT);
}

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal geo restricted to the complement of a geo
 * @param[in] temp Temporal value
 * @param[in] gs Value
 * @csqlfn #Temporal_minus_value()
 */
Temporal *
tgeo_minus_value(const Temporal *temp, GSERIALIZED *gs)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(gs, NULL);
  return temporal_restrict_value(temp, PointerGetDatum(gs), REST_MINUS);
}

/**
 * @ingroup meos_geo_accessor
 * @brief Return the value of a temporal geo at a timestamptz
 * @param[in] temp Temporal value
 * @param[in] t Timestamp
 * @param[in] strict True if the timestamp must belong to the temporal value,
 * false when it may be at an exclusive bound
 * @param[out] result Resulting value
 * @csqlfn #Temporal_value_at_timestamptz()
 */
bool
tgeo_value_at_timestamptz(const Temporal *temp, TimestampTz t, bool strict,
  GSERIALIZED **result)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, false); VALIDATE_NOT_NULL(result, false);

  Datum res;
  if (! temporal_value_at_timestamptz(temp, t, strict, &res))
    return false;
  *result = DatumGetGserializedP(res);
  return true;
}

/*****************************************************************************
 * Force a temporal point to be 2D
 *****************************************************************************/

/**
 * @brief Force a point to be in 2D
 */
static Datum
point_force2d(Datum point, Datum srid)
{
  const POINT2D *p = DATUM_POINT2D_P(point);
  GSERIALIZED *result = geopoint_make(p->x, p->y, 0.0, false, false,
    DatumGetInt32(srid));
  return PointerGetDatum(result);
}

/**
 * @brief Force a temporal point to be in 2D
 * @param[in] temp Temporal point
 * @pre The temporal point has Z dimension
 */
static Temporal *
tpoint_force2d(const Temporal *temp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL);
  if (! ensure_tpoint_type(temp->temptype) ||
      ! ensure_has_Z(temp->temptype, temp->flags))
    return NULL;

  LiftedFunctionInfo lfinfo;
  memset(&lfinfo, 0, sizeof(LiftedFunctionInfo));
  lfinfo.func = (varfunc) &point_force2d;
  lfinfo.numparam = 1;
  lfinfo.param[0] = Int32GetDatum(tspatial_srid(temp));
  lfinfo.argtype[0] = temp->temptype;
  lfinfo.restype = T_TGEOMPOINT;
  /* Dropping the Z dimension is affine: linear input -> linear output */
  lfinfo.reslinear = MEOS_FLAGS_LINEAR_INTERP(temp->flags);
  return tfunc_temporal(temp, &lfinfo);
}

/*****************************************************************************/

/**
 * @brief Return the timestamp at which a segment of a geodetic temporal point
 * is equal to a 2D point, using planar (lon/lat-as-Cartesian) arithmetic
 * @details The intersection the point comes from is computed in 2D planar
 * space; the resulting point lies on the planar straight line but deviates
 * from the geodetic great-circle arc by up to a few microradians, which
 * exceeds MEOS_EPSILON when using spherical distance. This function uses 2D
 * Cartesian arithmetic matching that planar computation, so the residual
 * distance is essentially zero.
 * @param[in] inst1,inst2 Temporal values
 * @param[in] gs Intersection point (GSERIALIZED, may be geodetic or planar)
 * @param[out] t Timestamp
 * @return Return true if the point is found within the segment
 */
static bool
tpointsegm_timestamp_at_value_2d_iter(const TInstant *inst1,
  const TInstant *inst2, const GSERIALIZED *gs, TimestampTz *t)
{
  const POINT2D *p1 = tpointinst_point2d(inst1);
  const POINT2D *p2 = tpointinst_point2d(inst2);
  const POINT2D *p  = GSERIALIZED_POINT2D_P(gs);
  if (MEOS_FP_EQ(p->x, p1->x) && MEOS_FP_EQ(p->y, p1->y))
  {
    *t = inst1->t;
    return true;
  }
  if (MEOS_FP_EQ(p->x, p2->x) && MEOS_FP_EQ(p->y, p2->y))
  {
    *t = inst2->t;
    return true;
  }
  const double cp[2] = { p->x, p->y }, c1[2] = { p1->x, p1->y },
    c2[2] = { p2->x, p2->y };
  double foot[2];
  double fraction = point_segment_param_exact(cp, c1, c2, 2, foot);
  POINT2D proj = { foot[0], foot[1] };
  double dist = distance2d_pt_pt(p, &proj);
  if (fraction < 0.0 || fraction > 1.0 || fabs(dist) >= MEOS_EPSILON)
    return false;
  double duration = (double) (inst2->t - inst1->t);
  *t = inst1->t + (TimestampTz) (duration * fraction);
  return true;
}

/**
 * @brief Return the timestamp at which a geodetic temporal point sequence
 * is equal to a point, using planar (lon/lat-as-Cartesian) arithmetic
 * @param[in] seq Temporal point sequence
 * @param[in] gs Intersection point (serialized, may be geodetic or planar)
 * @param[out] t Timestamp
 */
static bool
tpointseq_timestamp_at_value_2d(const TSequence *seq, const GSERIALIZED *gs,
  TimestampTz *t)
{
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    if (tpointsegm_timestamp_at_value_2d_iter(inst1, inst2, gs, t))
      return true;
    inst1 = inst2;
  }
  meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
    "The value has not been found due to roundoff errors");
  return false;
}

/**
 * @brief Return the timestamp at which a segment of a temporal point takes a
 * base value (iterator function)
 * @details To take into account roundoff errors, the function considers that
 * two values are equal even if their coordinates may differ by `MEOS_EPSILON`.
 * @param[in] inst1,inst2 Temporal values
 * @param[in] value Base value
 * @param[out] t Timestamp
 * @return Return true if the point is found in the temporal point segment
 * @pre The segment is not constant and has linear interpolation
 * @note The resulting timestamptz may be at an exclusive bound
 */
static bool
tpointsegm_timestamp_at_value1_iter(const TInstant *inst1,
  const TInstant *inst2, Datum value, TimestampTz *t)
{
  Datum value1 = tinstant_value_p(inst1);
  Datum value2 = tinstant_value_p(inst2);
  /* Is the lower bound the answer? */
  bool result = true;
  if (datum_point_eq(value1, value))
    *t = inst1->t;
  /* Is the upper bound the answer? */
  else if (datum_point_eq(value2, value))
    *t = inst2->t;
  else
  {
    double dist;
    double fraction = (double) pointsegm_locate(value1, value2, value, &dist);
    if (fraction < 0 || fabs(dist) >= MEOS_EPSILON)
      result = false;
    else
    {
      double duration = (double) (inst2->t - inst1->t);
      *t = inst1->t + (TimestampTz) (duration * fraction);
    }
  }
  return result;
}

/**
 * @brief Return the timestamp at which a temporal point sequence is equal to a
 * point
 * @details This function is called by the #tpointseq_interperiods function
 * while computing atGeometry to find the timestamp at which an intersection
 * point found by PostGIS is located.
 * @param[in] seq Temporal point sequence
 * @param[in] value Base value
 * @param[out] t Timestamp
 * @return Return true if the point is found in the temporal point
 * @pre The point is known to belong to the temporal sequence (taking into
 * account roundoff errors), the temporal sequence has linear interpolation,
 * and is simple
 * @note The resulting timestamp may be at an exclusive bound
 */
static bool
tpointseq_timestamp_at_value(const TSequence *seq, Datum value,
  TimestampTz *t)
{
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    /* We are sure that the segment is not constant since the
     * sequence is simple */
    if (tpointsegm_timestamp_at_value1_iter(inst1, inst2, value, t))
      return true;
    inst1 = inst2;
  }
  /* We should never arrive here */
  meos_error(ERROR, MEOS_ERR_TEXT_INPUT,
    "The value has not been found due to roundoff errors");
  return false;
}

/*****************************************************************************
 * Restriction functions for a spatiotemporal box
 *****************************************************************************/

/*
 * Region codes for the Cohen-Sutherland algorithm for 3D line clipping
 */
const int INSIDE  = 0;  /* 000000 */
const int LEFT    = 1;  /* 000001 */
const int RIGHT   = 2;  /* 000010 */
const int BOTTOM  = 4;  /* 000100 */
const int TOP     = 8;  /* 001000 */
const int FRONT   = 16; /* 010000 */
const int BACK    = 32; /* 100000 */

/*
 * Border codes for the excluding the top border of a spatiotemporal box
 */
const int XMAX    = 1;  /* 001 */
const int YMAX    = 2;  /* 010 */
const int ZMAX    = 4;  /* 100 */

/**
 * @brief Compute region code for a point(x, y, z)
 */
static int
computeRegionCode(double x, double y, double z, bool hasz, const STBox *box)
{
  /* Initialized as being inside */
  int code = INSIDE;
  if (x < box->xmin)      /* to the left of the box */
    code |= LEFT;
  else if (x > box->xmax) /* to the right of the box */
    code |= RIGHT;
  if (y < box->ymin)      /* below the box */
    code |= BOTTOM;
  else if (y > box->ymax) /* above the box */
    code |= TOP;
  if (hasz)
  {
    if (z < box->zmin)      /* in front of the box */
      code |= FRONT;
    else if (z > box->zmax) /* behind the the box */
      code |= BACK;
  }
  return code;
}

/**
 * @brief Compute max border code for a point(x, y, z) inside a box
 * @details The coordinates are those of an input point, so the point is on
 * an upper border exactly where a coordinate equals the upper bound
 */
static int
computeMaxBorderCode(double x, double y, double z, bool hasz, const STBox *box)
{
  /* Initialized as being inside */
  int code = INSIDE;
  if (x >= box->xmax) /* on xmax border */
    code |= XMAX;
  if (y >= box->ymax) /* on ymax border */
    code |= YMAX;
  if (hasz && z >= box->zmax) /* on zmax border */
    code |= ZMAX;
  return code;
}

/**
 * @brief Return the sign of the comparison of the parameters at which a
 * segment reaches two clip constraints
 * @details The parameter of the plane `axis = h` is `(h - c1) / (c2 - c1)`
 * on that axis. The difference of two of them on axes a and b, times
 * `(c2_a - c1_a) (c2_b - c1_b)`, is the cross product of the vectors
 * `(h_a, h_b) - (c1_a, c1_b)` and `(c2_a, c2_b) - (c1_a, c1_b)`, whose sign is
 * decided on the input doubles (#cross_product_sign). The parameters 0 and 1
 * compare with that of a plane as the bound compares with `c1` and `c2`.
 * No parameter is computed.
 * @param[in] c1,c2 Coordinates of the start and end points of the segment
 * @param[in] a,b Constraints, a plane on an axis along which the segment moves
 * @return -1, 0 or 1 as the parameter of @p a is less than, equal to or
 * greater than that of @p b
 */
int
clip_plane_param_cmp(const double *c1, const double *c2, ClipPlane a,
  ClipPlane b)
{
  if (a.axis < 0 && b.axis < 0)
    return (a.bound > b.bound) - (a.bound < b.bound);
  if (a.axis < 0)
    return - clip_plane_param_cmp(c1, c2, b, a);
  int sa = (c2[a.axis] > c1[a.axis]) ? 1 : -1;
  if (b.axis < 0)
  {
    double c = (b.bound == 0.0) ? c1[a.axis] : c2[a.axis];
    return sa * ((a.bound > c) - (a.bound < c));
  }
  if (a.axis == b.axis)
    return sa * ((a.bound > b.bound) - (a.bound < b.bound));
  int sb = (c2[b.axis] > c1[b.axis]) ? 1 : -1;
  return sa * sb * cross_product_sign(c1[a.axis], c1[b.axis], a.bound,
    b.bound, c1[a.axis], c1[b.axis], c2[a.axis], c2[b.axis]);
}

/**
 * @brief Return the parameter at which a segment reaches a clip constraint
 * @details The parameter only dates the crossing: which constraint holds an
 * end of the clip is decided by #clip_plane_param_cmp
 */
static double
clip_plane_param(const double *c1, const double *c2, ClipPlane a)
{
  if (a.axis < 0)
    return a.bound;
  return (a.bound - c1[a.axis]) / (c2[a.axis] - c1[a.axis]);
}

/**
 * @brief Return the instant at which a segment reaches a clip constraint, as
 * the offset in microseconds from the start of the segment, truncated
 * @details The offset is the floor of `duration * (h - c1) / (c2 - c1)`. A
 * candidate read from the doubles is moved to it by the sign of
 * `duration * (h - c1) - k * (c2 - c1)`, the cross product of
 * `(h, k) - (c1, 0)` and `(c2, duration) - (c1, 0)` decided on the input
 * (#cross_product_sign), so the truncation is that of the exact parameter.
 * An offset and a duration below 2^53 microseconds, 285 years, are exact
 * doubles. It dates the parameters #clip_plane_param_cmp orders, with the
 * same sign.
 * @param[in] c1,c2 Coordinates of the start and end points of the segment
 * @param[in] a Constraint
 * @param[in] duration Duration of the segment
 * @param[out] whole True when the segment reaches the constraint exactly at
 * the microsecond returned, false when strictly after it
 */
static TimestampTz
clip_plane_offset(const double *c1, const double *c2, ClipPlane a,
  TimestampTz duration, bool *whole)
{
  *whole = true;
  if (a.axis < 0)
    return (a.bound == 0.0) ? 0 : duration;
  double s = c1[a.axis], e = c2[a.axis];
  int sd = (e > s) ? 1 : -1;
  double dur = (double) duration;
  TimestampTz k = (TimestampTz) (dur * clip_plane_param(c1, c2, a));
  if (k < 0)
    k = 0;
  if (k > duration)
    k = duration;
  /* The sign of duration * r - k */
  while (k < duration && sd * cross_product_sign(s, 0.0, a.bound,
      (double) (k + 1), s, 0.0, e, dur) >= 0)
    k++;
  while (k > 0 && sd * cross_product_sign(s, 0.0, a.bound, (double) k, s,
      0.0, e, dur) < 0)
    k--;
  *whole = (cross_product_sign(s, 0.0, a.bound, (double) k, s, 0.0, e,
    dur) == 0);
  return k;
}

/**
 * @brief Compute the max border code of an end of the clip of a segment
 * @details The end lies on the plane `axis = hi` exactly where the parameter
 * of that plane is that of the end; a segment not moving along the axis lies
 * on the plane where its coordinate is the bound
 * @param[in] c1,c2 Coordinates of the start and end points of the segment
 * @param[in] hi Upper bounds of the box
 * @param[in] hasz True if the Z dimension is considered
 * @param[in] end Constraint holding the end of the clip
 */
static int
clipMaxBorderCode(const double *c1, const double *c2, const double *hi,
  bool hasz, ClipPlane end)
{
  static const int codes[3] = {XMAX, YMAX, ZMAX};
  int code = INSIDE;
  for (int k = 0; k < (hasz ? 3 : 2); k++)
  {
    ClipPlane upper = {k, hi[k]};
    if ((c1[k] == c2[k]) ? c1[k] >= hi[k] :
        clip_plane_param_cmp(c1, c2, end, upper) == 0)
      code |= codes[k];
  }
  return code;
}

/**
 * @brief Clip a line segment using the Liang-Barsky algorithm
 * @details The clip starts at the greatest of 0 and the parameters of the
 * planes the segment enters the box through, and ends at the least of 1 and
 * those of the planes it leaves it through. Each comparison of two of them
 * is the sign of a determinant on the input coordinates
 * (#clip_plane_param_cmp), so whether the segment meets the box, and which
 * planes hold the ends of the clip, are decided exactly, and each end is
 * dated by the truncation of its exact parameter (#clip_plane_offset).
 * The box holds exactly the microseconds whose exact position lies in it: an
 * end dated at a microsecond before its exact instant states that
 * microsecond as an exclusive start, the trip not being in the box yet, or
 * as an inclusive end, the trip being in the box still
 * @param[in] point1,point2 Input points
 * @param[in] box Bounding box
 * @param[in] hasz Has Z dimension?
 * @param[in] border_inc True when the box contains the upper border, otherwise
 * the upper border is assumed as outside of the box.
 * @param[in] duration Duration of the segment
 * @param[out] p3_inc,p4_inc Does the box hold the microseconds at @p off3
 * and @p off4?
 * @param[out] off3,off4 Offsets in microseconds from the start of the segment
 * at which the clip starts and ends, truncated, in [0, @p duration]; an end
 * offset equal to @p duration states that the clip ends at the end of the
 * segment
 * @return True if the line segment defined by p1,p2 intersects the bounding
 * box, false otherwise.
 * @note It is possible to mix 2D/3D geometries, the Z dimension is only
 * considered if both the temporal point and the box have Z dimension
 * @see The Liang-Barsky algorithm is explained in
 * https://www.researchgate.net/publication/255657434_Some_Improvements_to_a_Parametric_Line_Clipping_Algorithm
 */
static bool
liangBarskyClip(const GSERIALIZED *point1, const GSERIALIZED *point2,
  const STBox *box, bool hasz, bool border_inc, TimestampTz duration,
  bool *p3_inc, bool *p4_inc, TimestampTz *off3, TimestampTz *off4)
{
  assert(MEOS_FLAGS_GET_X(box->flags));
  assert(! geopoint_eq(point1, point2));
  assert(! hasz || (MEOS_FLAGS_GET_Z(box->flags) &&
    (bool) FLAGS_GET_Z(point1->gflags) && (bool) FLAGS_GET_Z(point2->gflags)));
  assert(box->srid == gserialized_get_srid(point1) &&
    box->srid == gserialized_get_srid(point2));

  /* Get the input points */
  double c1[3] = {0.0, 0.0, 0.0}, c2[3] = {0.0, 0.0, 0.0};
  if (hasz)
  {
    const POINT3DZ *pt1 = GSERIALIZED_POINT3DZ_P(point1);
    const POINT3DZ *pt2 = GSERIALIZED_POINT3DZ_P(point2);
    c1[0] = pt1->x; c1[1] = pt1->y; c1[2] = pt1->z;
    c2[0] = pt2->x; c2[1] = pt2->y; c2[2] = pt2->z;
  }
  else
  {
    const POINT2D *pt1 = GSERIALIZED_POINT2D_P(point1);
    const POINT2D *pt2 = GSERIALIZED_POINT2D_P(point2);
    c1[0] = pt1->x; c1[1] = pt1->y;
    c2[0] = pt2->x; c2[1] = pt2->y;
  }
  double lo[3] = {box->xmin, box->ymin, hasz ? box->zmin : 0.0};
  double hi[3] = {box->xmax, box->ymax, hasz ? box->zmax : 0.0};

  /* The constraints holding the start and the end of the clip */
  ClipPlane start = {-1, 0.0}, end = {-1, 1.0};
  for (int k = 0; k < (hasz ? 3 : 2); k++)
  {
    if (c1[k] == c2[k])
    {
      /* A segment not moving along the axis lies between its planes or
       * misses the box */
      if (c1[k] < lo[k] || c1[k] > hi[k])
        return false;
      continue;
    }
    /* A segment moving up enters through the lower plane and leaves through
     * the upper one, a segment moving down the other way around */
    bool up = c2[k] > c1[k];
    ClipPlane enter = {k, up ? lo[k] : hi[k]};
    ClipPlane leave = {k, up ? hi[k] : lo[k]};
    if (clip_plane_param_cmp(c1, c2, enter, start) > 0)
      start = enter;
    if (clip_plane_param_cmp(c1, c2, leave, end) < 0)
      end = leave;
  }
  int order = clip_plane_param_cmp(c1, c2, start, end);
  if (order > 0)
    return false;

  /* Remove the max border */
  bool in3 = true, in4 = true;
  if (! border_inc)
  {
    /* Compute max border codes for the ends of the clip */
    int max_code1 = clipMaxBorderCode(c1, c2, hi, hasz, start);
    int max_code2 = clipMaxBorderCode(c1, c2, hi, hasz, end);
    /* If the whole segment is on a max border, remove it */
    if (max_code1 & max_code2)
      return false;
    /* An end of the clip lies in the box if its max_code is 0 */
    in3 = (max_code1 == 0);
    in4 = (max_code2 == 0);
  }

  /* The truncation is monotone, so the end of the clip is not dated before
   * its start, and a clip reduced to a point takes one instant. The
   * microsecond dating an end lies in the box where the end falls on it and
   * lies in the box; the microsecond before the start of the clip lies
   * outside it, the one before its end inside it */
  if (off3 && off4)
  {
    bool whole3, whole4;
    *off3 = clip_plane_offset(c1, c2, start, duration, &whole3);
    if (order == 0)
    {
      *off4 = *off3;
      whole4 = whole3;
    }
    else
      *off4 = clip_plane_offset(c1, c2, end, duration, &whole4);
    if (p3_inc && p4_inc)
    {
      *p3_inc = whole3 && in3;
      *p4_inc = whole4 ? in4 : true;
    }
  }
  else if (p3_inc && p4_inc)
  {
    *p3_inc = in3;
    *p4_inc = in4;
  }
  return true;
}

/*****************************************************************************/

/**
 * @brief Return a temporal point instant restricted to (the complement of) a
 * spatiotemporal box (iterator function)
 * @pre The box has only spatial dimension and the arguments have the same SRID.
 * @note This function restricts only to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox
 */
static TInstant *
tpointinst_restrict_stbox_iter(const TInstant *inst, const STBox *box,
  bool border_inc, bool atfunc)
{
  assert(! MEOS_FLAGS_GET_T(box->flags));
  bool hasz = MEOS_FLAGS_GET_Z(inst->flags) && MEOS_FLAGS_GET_Z(box->flags);

  /* Restrict to the spatial dimension */
  Datum value = tinstant_value_p(inst);
  /* Get the input point */
  double x, y, z = 0.0;
  if (hasz)
  {
    const POINT3DZ *pt = DATUM_POINT3DZ_P(value);
    x = pt->x;
    y = pt->y;
    z = pt->z;
  }
  else
  {
    const POINT2D *pt = DATUM_POINT2D_P(value);
    x = pt->x;
    y = pt->y;
  }
  /* Compute region code for the input point */
  int reg_code = computeRegionCode(x, y, z, hasz, box);
  int max_code = 0;
  if (! border_inc)
    max_code = computeMaxBorderCode(x, y, z, hasz, box);
  if ((reg_code | max_code) != 0)
    return atfunc ? NULL : (TInstant *) inst;

  /* Point is inside the region */
    return atfunc ? (TInstant *) inst : NULL;
}

/**
 * @brief Return a temporal geo instant restricted to (the complement of) a
 * spatiotemporal box (iterator function)
 * @param[in] inst Temporal geo instant
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The box has only spatial dimension and the arguments have the same SRID.
 * @note This function restricts only to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox
 */
static TInstant *
tgeoinst_restrict_stbox_iter(const TInstant *inst, const STBox *box,
  bool border_inc UNUSED, bool atfunc)
{
  assert(! MEOS_FLAGS_GET_T(box->flags));

  /* Execute the specialized function for temporal points */
  if (tpoint_type(inst->temptype))
    return tpointinst_restrict_stbox_iter(inst, box, border_inc, atfunc);

  /* Get the geometry of the instant and convert the box to a geometry */
  const GSERIALIZED *gs1 = DatumGetGserializedP(tinstant_value_p(inst));
  GSERIALIZED *gs2 = stbox_geo(box);
  /* Restrict to the spatial dimension */
  GSERIALIZED *res = atfunc ? 
    geom_intersection2d(gs1, gs2) : geom_difference2d(gs1, gs2);
  pfree(gs2);
  TInstant *result = NULL;
  if (res)
  {
    if (! gserialized_is_empty(res))
      result = tinstant_make(PointerGetDatum(res), inst->temptype, inst->t);
    pfree(res);
  }
  return result;
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo instant restricted to (the complement of) a
 * spatiotemporal box
 * @param[in] inst temporal geo instant
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The box has only spatial dimension and the arguments have the same SRID.
 * @note This function restricts only to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox
 * @csqlfn #Tgeo_at_stbox(), #Tgeo_minus_stbox()
 */
TInstant *
tgeoinst_restrict_stbox(const TInstant *inst, const STBox *bbox,
  bool border_inc, bool atfunc)
{
  assert(inst); assert(bbox); assert(tgeo_type_all(inst->temptype));
  assert(! MEOS_FLAGS_GET_T(bbox->flags));
  TInstant *res = tgeoinst_restrict_stbox_iter(inst, bbox, border_inc, atfunc);
  if (! res)
    return NULL;
  return tpoint_type(inst->temptype) ? tinstant_copy(res) : res;
}

/**
 * @brief Return a temporal point discrete sequence restricted to (the
 * complement of) a spatiotemporal box
 * @param[in] seq Temporal point discrete sequence
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The box has only spatial dimension, the arguments have the same SRID, and
 * the sequence is not instantaneous.
 * @note The function only restricts to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox.
 */
TSequence *
tgeoseq_disc_restrict_stbox(const TSequence *seq, const STBox *box,
  bool border_inc, bool atfunc)
{
  assert(seq); assert(box); assert(tgeo_type_all(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  assert (seq->count > 1); assert(! MEOS_FLAGS_GET_T(box->flags));

  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int ninsts = 0;
  for (int i = 0; i < seq->count; i++)
  {
    TInstant *res = tgeoinst_restrict_stbox_iter(TSEQUENCE_INST_N(seq, i),
      box, border_inc, atfunc);
    if (res)
      instants[ninsts++] = res;
  }
  TSequence *result = NULL;
  if (ninsts > 0)
    result = tsequence_make(instants, ninsts, true, true, DISCRETE,
      NORMALIZE_NO);
  /* Clean up and return */
  if (tpoint_type(seq->temptype))
    pfree(instants);
  else
    pfree_array((void **) instants, ninsts);
  return result;
}

/**
 * @brief Return a temporal point sequence with step interpolation restricted
 * to a spatiotemporal box
 * @param[in] seq Temporal point
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The box has only spatial dimension, the arguments have the same SRID, and
 * the sequence is not instantaneous.
 * @note This function restricts only to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox
 */
TSequenceSet *
tgeoseq_step_restrict_stbox(const TSequence *seq, const STBox *box,
  bool border_inc, bool atfunc)
{
  assert(seq); assert(box); assert(tgeo_type_all(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == STEP); assert(seq->count > 1);
  assert(! MEOS_FLAGS_GET_T(box->flags));

  /* Restrict to the spatial dimension */
  bool lower_inc;
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  TimestampTz start = DatumGetTimestampTz(seq->period.lower);
  int ninsts = 0, nseqs = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i); 
    TInstant *res = tgeoinst_restrict_stbox_iter(inst, box, border_inc,
      atfunc);
    if (res)
      instants[ninsts++] = res;
    else
    {
      if (ninsts > 0)
      {
        /* Continue the last instant of the sequence until the time of inst2
         * projected to the time dimension (if any) */
        Datum value = tinstant_value_p(instants[ninsts - 1]);
        bool tofree = false;
        bool upper_inc = false;
        /* Continue the last instant of the sequence until the time of inst2 */
        instants[ninsts++] = tinstant_make(value, seq->temptype, inst->t);
        tofree = true;
        lower_inc = (instants[0]->t == start) ? seq->period.lower_inc : true;
        sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc,
          upper_inc, STEP, NORMALIZE_NO);
        if (tofree)
          pfree(instants[ninsts - 1]);
        ninsts = 0;
      }
    }
  }
  /* Add a last sequence with the remaining instants */
  if (ninsts > 0)
  {
    lower_inc = (instants[0]->t == start) ? seq->period.lower_inc : true;
    TimestampTz end = DatumGetTimestampTz(seq->period.upper);
    bool upper_inc = (instants[ninsts - 1]->t == end) ?
      seq->period.upper_inc : false;
    sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc, upper_inc,
      STEP, NORMALIZE_NO);
  }

  /* Clean up and return if no sequences have been found */
  if (tpoint_type(seq->temptype))
    pfree(instants);
  else
    pfree_array((void **) instants, ninsts);
  if (nseqs == 0)
  {
    pfree(sequences);
    return NULL;
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE_NO);
}

/*****************************************************************************/

/**
 * @brief Return the instant at which a geodetic segment reaches a parameter of
 * its path
 * @details The parameter is the fraction of the path's angle, which is the
 * fraction of the segment's duration at which `pointsegm_interpolate` places
 * the position, so the instant is that fraction of the duration, truncated to
 * the microsecond as #tpointseq_linear_at_stbox_xyz dates the crossings of a
 * planar segment and the walks of the cell grids date theirs. Reading the
 * parameter back out of the position it states instead loses its low digits
 * to the coordinates that carry it, and the crossing then falls a microsecond
 * before the instant it happens
 * @param[in] inst1,inst2 Bounds of the segment
 * @param[in] param Parameter along the path
 */
static TimestampTz
tgeogpointsegm_timestamp_at_param(const TInstant *inst1, const TInstant *inst2,
  double param)
{
  if (param <= 0.0)
    return inst1->t;
  if (param >= 1.0)
    return inst2->t;
  return inst1->t +
    (TimestampTz) ((double) (inst2->t - inst1->t) * param);
}

/**
 * @brief Return true if a position lies in the spatial dimensions of a box
 * @param[in] lon,lat Position in degrees
 * @param[in] box Bounding box
 * @param[in] border_inc True when the box contains the upper border
 */
static bool
stbox_holds_lonlat(double lon, double lat, const STBox *box,
  bool border_inc)
{
  if (lon < box->xmin || lat < box->ymin)
    return false;
  return border_inc ? (lon <= box->xmax && lat <= box->ymax) :
    (lon < box->xmax && lat < box->ymax);
}

/**
 * @brief Return true if a height lies in the Z dimension of a box, as
 * #stbox_holds_lonlat states a position in its spatial dimensions
 * @param[in] z Height
 * @param[in] box Bounding box with Z
 * @param[in] border_inc True when the box contains the upper border
 */
static bool
stbox_holds_z(double z, const STBox *box, bool border_inc)
{
  if (z < box->zmin)
    return false;
  return border_inc ? z <= box->zmax : z < box->zmax;
}

/**
 * @brief Restrict a geodetic temporal point to the spatial dimensions of a
 * spatiotemporal box
 * @details A geodetic point travels the great circle between two positions,
 * which is no straight line in longitude and latitude: a trip from
 * `Point(10 60)` to `Point(50 60)` passes through latitude 61.518762, and a
 * trip across the antimeridian sweeps the longitudes the other way round from
 * the ones a straight line between its endpoints passes. The box is therefore
 * met where #dggs_arc_lonlat_box_spans() states the path enters and leaves it,
 * and the trip is restricted to the periods those parameters give, as a cell
 * of a grid on the sphere is entered at the parameter of its own crossing.
 * @param[in] seq Temporal point sequence
 * @param[in] box Bounding box
 * @param[in] border_inc True when the box contains the upper border
 * @pre The box has only spatial dimension, the arguments have the same SRID,
 * and the sequence is not instantaneous
 */
static TSequenceSet *
tpointseq_linear_at_stbox_geodetic(const TSequence *seq, const STBox *box,
  bool border_inc)
{
  assert(seq); assert(box); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == LINEAR); assert(seq->count > 1);

  bool hasz = MEOS_FLAGS_GET_Z(seq->flags) && MEOS_FLAGS_GET_Z(box->flags);
  Span *spans = palloc(sizeof(Span) * seq->count * 10);
  int nspans = 0;
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    const GSERIALIZED *p1 = DatumGetGserializedP(tinstant_value_p(inst1));
    const GSERIALIZED *p2 = DatumGetGserializedP(tinstant_value_p(inst2));
    const POINT2D *q1 = GSERIALIZED_POINT2D_P(p1);
    const POINT2D *q2 = GSERIALIZED_POINT2D_P(p2);
    double lon1 = q1->x, lat1 = q1->y, lon2 = q2->x, lat2 = q2->y;
    /* The height of a geodetic point runs linearly in time, so the bounds of
     * the box admit one stretch of the segment, which every span meets in */
    double zlo = 0.0, zhi = 1.0, z1 = 0.0, z2 = 0.0;
    bool zlo_upper = false, zhi_upper = false, zempty = false;
    if (hasz)
    {
      z1 = GSERIALIZED_POINT3DZ_P(p1)->z;
      z2 = GSERIALIZED_POINT3DZ_P(p2)->z;
      if (z1 == z2)
        zempty = ! stbox_holds_z(z1, box, border_inc);
      else
      {
        double a = (box->zmin - z1) / (z2 - z1);
        double b = (box->zmax - z1) / (z2 - z1);
        zlo = Min(a, b); zhi = Max(a, b);
        zlo_upper = (zlo == b); zhi_upper = (zhi == b);
        if (zlo < 0.0) zlo = 0.0;
        if (zhi > 1.0) zhi = 1.0;
        zempty = (zlo > zhi);
      }
    }
    DggsArc arc;
    if (geopoint_eq(p1, p2) || ! dggs_arc_init(lon1, lat1, lon2, lat2, &arc))
    {
      /* A segment holding one position is in the box for the stretch its
       * height spends in the Z dimension of the box, when the position is in
       * its spatial dimensions */
      if (! zempty && stbox_holds_lonlat(lon1, lat1, box, border_inc))
      {
        bool last = (i == seq->count - 1);
        TimestampTz t1 = tgeogpointsegm_timestamp_at_param(inst1, inst2, zlo);
        TimestampTz t2 = tgeogpointsegm_timestamp_at_param(inst1, inst2, zhi);
        bool lower_inc = (zlo <= 0.0) ? true : (border_inc || ! zlo_upper);
        bool upper_inc = (zhi >= 1.0) ? (last && seq->period.upper_inc) :
          (border_inc || ! zhi_upper);
        if (t1 == t2)
          lower_inc = upper_inc = true;
        span_set(TimestampTzGetDatum(t1), TimestampTzGetDatum(t2), lower_inc,
          upper_inc, T_TIMESTAMPTZ, T_TSTZSPAN, &spans[nspans++]);
      }
      inst1 = inst2;
      continue;
    }
    double tin[8], tout[8];
    bool tin_upper[8], tout_upper[8];
    int count = zempty ? 0 : dggs_arc_lonlat_box_spans(&arc, box->xmin,
      box->ymin, box->xmax, box->ymax, border_inc, tin, tout, tin_upper,
      tout_upper, 8);
    /* The ends of the segment are the positions the trip states, so the box
     * holds each by its own coordinates, its height among them, and one the
     * box holds is part of the answer though the path leaves the box at
     * once */
    bool hold1 = stbox_holds_lonlat(lon1, lat1, box, border_inc) && (! hasz ||
      stbox_holds_z(z1, box, border_inc));
    bool hold2 = stbox_holds_lonlat(lon2, lat2, box, border_inc) && (! hasz ||
      stbox_holds_z(z2, box, border_inc));
    bool span1 = false, span2 = false;
    for (int k = 0; k < count; k++)
    {
      if (hasz)
      {
        if (tin[k] < zlo)
        {
          tin[k] = zlo; tin_upper[k] = zlo_upper;
        }
        if (tout[k] > zhi)
        {
          tout[k] = zhi; tout_upper[k] = zhi_upper;
        }
        if (tin[k] > tout[k])
          continue;
      }
      /* A crossing is dated from its parameter, so a box and a tile of a grid
       * meeting at a boundary the path crosses at one parameter state the
       * same instant, and the pieces of a trip split by a grid merge back
       * into it. A bound is part of the span unless it lies on an upper
       * border the box leaves out, as #liangBarskyClip states it for a planar
       * segment, and an end of the segment is part of it when the box holds
       * that end */
      TimestampTz t1 = tgeogpointsegm_timestamp_at_param(inst1, inst2,
        tin[k]);
      TimestampTz t2 = tgeogpointsegm_timestamp_at_param(inst1, inst2,
        tout[k]);
      bool lower_inc = (tin[k] <= 0.0) ? hold1 :
        (border_inc || ! tin_upper[k]);
      bool upper_inc = (tout[k] >= 1.0) ? hold2 :
        (border_inc || ! tout_upper[k]);
      span1 |= (tin[k] <= 0.0);
      span2 |= (tout[k] >= 1.0);
      if (t1 == t2)
      {
        /* A chord shorter than a microsecond holds the instant it is entered
         * at when the box holds its entry, as #tpointseq_linear_at_stbox_xyz
         * keeps it */
        if (! lower_inc)
          continue;
        upper_inc = true;
      }
      span_set(TimestampTzGetDatum(t1), TimestampTzGetDatum(t2), lower_inc,
        upper_inc, T_TIMESTAMPTZ, T_TSTZSPAN, &spans[nspans++]);
    }
    /* An end the box holds and the path leaves at once is held for that
     * instant alone. An end inside the trip is held whatever the bounds of the
     * trip, which the restriction to its period applies at the end */
    if (hold1 && ! span1)
      span_set(TimestampTzGetDatum(inst1->t), TimestampTzGetDatum(inst1->t),
        true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &spans[nspans++]);
    if (hold2 && ! span2)
      span_set(TimestampTzGetDatum(inst2->t), TimestampTzGetDatum(inst2->t),
        true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &spans[nspans++]);
    inst1 = inst2;
  }
  if (nspans == 0)
  {
    pfree(spans);
    return NULL;
  }
  /* The periods the trip holds the box, which the segments state one by one
   * and a span set states as a whole */
  SpanSet *ss = spanset_make_free(spans, nspans, NORMALIZE, ORDER);
  Temporal *res = temporal_restrict_tstzspanset((Temporal *) seq, ss, REST_AT);
  pfree(ss);
  if (! res)
    return NULL;
  if (res->subtype == TSEQUENCE)
    return tsequence_to_tsequenceset_free((TSequence *) res);
  return (TSequenceSet *) res;
}

/**
 * @brief Restrict the temporal point to the spatial dimensions of a
 * spatiotemporal box
 * @param[in] seq Temporal point sequence
 * @param[in] box Bounding box
 * @param[in] border_inc True when the box contains the upper border
 * @pre The box has only spatial dimension, the arguments have the same SRID,
 * and the sequence is not instantaneous.
 * @note The function only restricts to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox.
 */
TSequenceSet *
tpointseq_linear_at_stbox_xyz(const TSequence *seq, const STBox *box,
  bool border_inc)
{
  assert(seq); assert(box); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == LINEAR);
  assert(! MEOS_FLAGS_GET_T(box->flags)); assert(seq->count > 1);

  /* A geodetic point travels the great circle between two positions, which no
   * clip of a straight line in longitude and latitude follows */
  if (MEOS_FLAGS_GET_GEODETIC(seq->flags))
    return tpointseq_linear_at_stbox_geodetic(seq, box, border_inc);

  /* General case */
  bool hasz_seq = MEOS_FLAGS_GET_Z(seq->flags);
  bool hasz_box = MEOS_FLAGS_GET_Z(box->flags);
  bool hasz = hasz_seq && hasz_box;
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  TInstant **tofree = palloc(sizeof(TInstant *) * seq->count * 2);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  const GSERIALIZED *p1 = DatumGetGserializedP(tinstant_value_p(inst1));
  bool lower_inc = seq->period.lower_inc;
  bool upper_inc;
  int ninsts = 0, nseqs = 0, nfree = 0;
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
    const GSERIALIZED *p2 = DatumGetGserializedP(tinstant_value_p(inst2));
    bool makeseq = false;
    if (geopoint_eq(p1, p2))
    {
      /* Constant segment */
      if (tpointinst_restrict_stbox_iter(inst1, box, border_inc, REST_AT))
      {
        /* If ninsts > 0 the instant was added in the previous iteration */
        if (ninsts == 0)
          instants[ninsts++] = (TInstant *) inst1;
        instants[ninsts++] = (TInstant *) inst2;
      }
      else
        makeseq = true;
    }
    else
    {
      /* Clip the segment */
      bool p3_inc = true, p4_inc = true;
      TimestampTz duration = inst2->t - inst1->t, off3, off4;
      bool found = liangBarskyClip(p1, p2, box, hasz, border_inc, duration,
        &p3_inc, &p4_inc, &off3, &off4);
      if (found)
      {
        /* The clip dates each crossing by the truncation of the exact
         * parameter at which the segment reaches the border, as the cell
         * walks date theirs. The clip ends before the end of the segment
         * exactly where it leaves the box, so the sequence ends there */
        TimestampTz t1 = inst1->t + off3, t2 = inst1->t + off4;
        if (off4 < duration || ! p4_inc)
          makeseq = true;
        /* A chord of the box shorter than a microsecond dates both its
         * crossings at one instant, which may be the instant the segment
         * starts at though the chord starts inside it. Entered through a
         * border the box leaves out, it holds no instant: the truncated
         * instant dates the entry, at which the trip is not yet in the box,
         * and nothing of the chord is left after it. It is no part of the
         * answer, as a crossing landing on the instant already stated is no
         * crossing (#tsegment_intersection) */
        if (t1 == t2 && ! p3_inc)
        {
          assert(ninsts == 0);
          inst1 = inst2;
          p1 = DatumGetGserializedP(tinstant_value_p(inst2));
          continue;
        }
        /* Left through a border the box leaves out, such a chord dates its
         * exit at the instant it starts, which the box entered there holds.
         * The chord holds no instant, and a sequence it continues, whose last
         * instant is the start of the segment, ends there with an exclusive
         * bound: one instant alone with it holds nothing */
        if (t1 == t2 && ! p4_inc)
        {
          upper_inc = false;
          if (ninsts == 1)
            ninsts = 0;
          inst1 = inst2;
          p1 = DatumGetGserializedP(tinstant_value_p(inst2));
          if (ninsts > 0)
          {
            sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc,
              upper_inc, LINEAR, NORMALIZE);
            ninsts = 0;
          }
          lower_inc = true;
          continue;
        }
        /* Project the segment to the timestamps if necessary and add the
         * instants */
        Datum inter1 = 0, inter2; /* make compiler quiet */
        bool free1 = false, free2 = false;
        /* If ninsts > 0 the instant was added in the previous iteration */
        if (ninsts == 0)
        {
          if (t1 == inst1->t)
          {
            /* The trip holds the first instant of a segment as its own lower
             * bound states for the first segment alone: every later segment
             * starts at an instant inside the trip */
            instants[ninsts++] = (TInstant *) inst1;
            lower_inc = ((i == 1) ? seq->period.lower_inc : true) && p3_inc;
          }
          else if (t1 != inst2->t)
          {
            inter1 = tsegment_value_at_timestamptz(tinstant_value_p(inst1),
              tinstant_value_p(inst2), inst1->temptype, inst1->t, inst2->t, t1);
            free1 = true;
            instants[ninsts] = tinstant_make(inter1, inst1->temptype, t1);
            tofree[nfree++] = instants[ninsts++];
            lower_inc = p3_inc;
          }
          else /* t1 == inst2->t */
          {
            /* We have t1 == t2 == inst2->t and since found = true, we know
             * that we are on an inclusive border (p3_inc == p4_inc == true).
             * Thus, lower_inc is only false if we are at the last segment
             * and seq->period.upper_inc is false. */
            instants[ninsts++] = (TInstant *) inst2;
            lower_inc = (i == seq->count - 1) ? seq->period.upper_inc : true;
          }
        }
        if (t1 == t2)
        {
          /* If we are here: p3_inc == p4_inc == true, otherwise found would be false.
           * And we also know that p1 != p2, so segment has nonzero length.
           * Thus, we are in 1 of 3 cases: */
          if (t1 == inst1->t)
            /* We are exiting the box at the start of a segment
             * Start of segments are assumed inclusive except for the first one */
            upper_inc = (i == 1) ? seq->period.lower_inc : true;
          else if (t1 == inst2->t)
            /* We are entering the box at the end of a segment
             * End of segments are assumed exclusive except for the last one */
            upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
          else
            /* We clip the box at one of its inclusive corners */
            upper_inc = true;
        }
        else
        {
          if (t2 != inst2->t)
          {
            inter2 = tsegment_value_at_timestamptz(tinstant_value_p(inst1),
              tinstant_value_p(inst2), inst1->temptype, inst1->t, inst2->t, t2);
            free2 = true;
            /* The clip ends at an instant after the one it starts at, which
             * it holds whatever value the segment takes there: two equal
             * values at two instants state where the motion falls below the
             * doubles */
            instants[ninsts] = tinstant_make(inter2, inst1->temptype, t2);
            tofree[nfree++] = instants[ninsts++];
            upper_inc = p4_inc;
          }
          else
          {
            instants[ninsts++] = (TInstant *) inst2;
            upper_inc &= p4_inc;
          }
        }
        if (free1)
          pfree(DatumGetPointer(inter1));
        if (free2)
          pfree(DatumGetPointer(inter2));
      }
      else
        makeseq = true;
    }
    /* A sequence entering or leaving the box at a value interpolated on a
     * segment can have a redundant instant next to it, so the sequences are
     * normalized */
    if (makeseq && ninsts > 0)
    {
      /* We can occasionally have ninsts == 1 and lower_inc == upper_inc == false
       * These are cases where the sequence starts / ends on an inclusive border
       * and we have seq->lower_inc / seq->upper_inc being false.
       * Don't create a sequence, but still reset ninsts and lower_inc */
      if (ninsts > 1 || lower_inc || upper_inc)
        sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc,
          upper_inc, LINEAR, NORMALIZE);
      ninsts = 0;
      lower_inc = true;
    }
    inst1 = inst2;
    p1 = DatumGetGserializedP(tinstant_value_p(inst2));
  }
  /* See above for explanation of condition */
  if (ninsts > 0 && (ninsts > 1 || lower_inc || upper_inc))
    sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc, upper_inc,
      LINEAR, NORMALIZE);
  pfree_array((void **) tofree, nfree);
  pfree(instants);
  if (nseqs == 0)
  {
    pfree(sequences);
    return NULL;
  }
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @brief Return a temporal point sequence restricted to (the complement of) a
 * spatiotemporal box
 * @details The function computes the "at" restriction on all dimensions. Then,
 * for the "minus" restriction, it computes the complement of the "at"
 * restriction with respect to the time dimension.
 * The function first filters the temporal point wrt the time dimension
 * to reduce the number of instants before computing the restriction to the
 * spatial dimension.
 * @param[in] seq temporal point sequence
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The box has only spatial dimension, the arguments have the same SRID, and
 * the sequence is not instantaneous.
 * @note The function only restricts to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox.
 */
TSequenceSet *
tpointseq_linear_restrict_stbox(const TSequence *seq, const STBox *box,
  bool border_inc, bool atfunc)
{
  assert(seq); assert(box); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags)); assert(seq->count > 1);
  assert(! MEOS_FLAGS_GET_T(box->flags));

  /* Compute the "at" restriction for the spatial dimension */
  TSequenceSet *res_at = tpointseq_linear_at_stbox_xyz(seq, box, border_inc);

  /* If "at" restriction, return */
  if (atfunc)
    return res_at;

  /* If "minus" restriction, compute the complement wrt time */
  if (! res_at)
    return tsequence_as_tsequenceset(seq);

  SpanSet *ss = tsequenceset_time(res_at);
  TSequenceSet *result = tcontseq_restrict_tstzspanset(seq, ss, atfunc);
  pfree(ss); pfree(res_at);
  return result;
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo sequence restricted to (the complement of) a
 * spatiotemporal box
 * @param[in] seq temporal geo sequence
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The box has only spatial dimension and the arguments have the same SRID.
 * @note The function only restricts to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox.
 * @csqlfn #Tgeo_at_stbox(), #Tgeo_minus_stbox()
 */
Temporal *
tgeoseq_restrict_stbox(const TSequence *seq, const STBox *bbox,
  bool border_inc, bool atfunc)
{
  assert(seq); assert(bbox); assert(tgeo_type_all(seq->temptype));
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  assert(! MEOS_FLAGS_GET_T(bbox->flags));

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    TInstant *res = tgeoinst_restrict_stbox_iter(TSEQUENCE_INST_N(seq, 0), bbox,
      border_inc, atfunc);
    if (! res)
      return NULL;
    if (tpoint_type(seq->temptype))
      return (interp == DISCRETE) ? (Temporal *) tsequence_copy(seq) :
          (Temporal *) tsequence_as_tsequenceset(seq);
    else
    {
      TSequence *res1 = tinstant_as_tsequence(res, interp);
      TSequenceSet *result = tsequence_as_tsequenceset(res1);
      pfree(res); pfree(res1);
      return (Temporal *) result;
    }
  }

  /* General case */
  if (interp == DISCRETE)
    return (Temporal *) tgeoseq_disc_restrict_stbox((TSequence *) seq, bbox,
      border_inc, atfunc);
  else if (interp == STEP)
    return (Temporal *) tgeoseq_step_restrict_stbox((TSequence *) seq, bbox,
      border_inc, atfunc);
  else /* interp == LINEAR */
    return (Temporal *) tpointseq_linear_restrict_stbox((TSequence *) seq, bbox,
      border_inc, atfunc);
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo sequence set restricted to (the complement of)
 * a spatiotemporal box
 * @param[in] ss Temporal geo sequence set
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The box has only spatial dimension and the arguments have the same SRID.
 * @note The function only restricts to the spatial dimension, the restriction
 * to the time dimension is made in function #tgeo_restrict_stbox.
 * @csqlfn #Tgeo_at_stbox(), #Tgeo_minus_stbox()
 */
TSequenceSet *
tgeoseqset_restrict_stbox(const TSequenceSet *ss, const STBox *bbox,
  bool border_inc, bool atfunc)
{
  assert(ss); assert(bbox); assert(tgeo_type_all(ss->temptype));
  assert(! MEOS_FLAGS_GET_T(bbox->flags));

  /* Singleton sequence set */
  if (ss->count == 1)
    /* We can safely cast since the composing sequences are continuous */
    return (TSequenceSet *) tgeoseq_restrict_stbox(TSEQUENCESET_SEQ_N(ss, 0), 
      bbox, border_inc, atfunc);

  /* General case */

  /* Initialize to 0 due to the bounding box test below */
  TSequenceSet **seqsets = palloc0(sizeof(TSequenceSet *) * ss->count);
  int totalseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    /* Bounding box test */
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    STBox box1;
    tspatialseq_set_stbox(seq, &box1);
    if (atfunc && ! overlaps_stbox_stbox(&box1, bbox))
      continue;
    else
    {
      /* We can safely cast since the composing sequences are continuous */
      seqsets[i] = (TSequenceSet *) tgeoseq_restrict_stbox(seq, bbox,
        border_inc, atfunc);
      if (seqsets[i])
        totalseqs += seqsets[i]->count;
    }
  }
  /* Assemble the sequences from all the sequence sets */
  TSequenceSet *result = NULL;
  if (totalseqs > 0)
    result = tseqsetarr_to_tseqset(seqsets, ss->count, totalseqs);
  pfree_array((void **) seqsets, ss->count);
  return result;
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo restricted to (the complement of) a
 * spatiotemporal box
 * @param[in] temp Temporal geo
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note A temporal point is restricted in 3D: 2D/3D arguments can be mixed,
 * the Z dimension being considered only if both the temporal point and the box
 * have Z dimension. The body of a temporal geometry is clipped in 2D, so a
 * body having Z dimension is refused
 */
Temporal *
tgeo_restrict_stbox(const Temporal *temp, const STBox *bbox, bool border_inc,
  bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(bbox, NULL);
  /* At least one of MEOS_FLAGS_GET_X and MEOS_FLAGS_GET_T is true */
  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  bool hast = MEOS_FLAGS_GET_T(bbox->flags);
  assert(hasx || hast);
  if (hasx && (! ensure_same_geodetic(temp->flags, bbox->flags) ||
      ! ensure_same_srid(tspatial_srid(temp), bbox->srid) ||
      /* Generic 3D geometries cannot be restricted to a spatiotemporal box */
      (tgeo_type(temp->temptype) &&
       ! ensure_has_not_Z(temp->temptype, temp->flags))))
    return NULL;

  /* Short-circuit restriction to only the time dimension */
  if (hast && ! hasx)
    return temporal_restrict_tstzspan(temp, &bbox->period, atfunc);

  /* For minus with a box having both the X and the T dimensions, the
   * result is the complement of the at restriction: at every instant the
   * value is atomically inside or outside the box, so the at and minus
   * restrictions partition the time domain */
  if (! atfunc && hast)
  {
    Temporal *atres = tgeo_restrict_stbox(temp, bbox, border_inc, REST_AT);
    if (! atres)
      return temporal_copy(temp);
    SpanSet *ss = temporal_time(atres);
    Temporal *result = temporal_restrict_tstzspanset(temp, ss, REST_MINUS);
    pfree(atres); pfree(ss);
    return result;
  }

  /* Bounding box test */
  STBox box1;
  tspatial_set_stbox(temp, &box1);
  if (! overlaps_stbox_stbox(&box1, bbox))
    return atfunc ? NULL : temporal_copy(temp);

  /* Restrict to the time dimension */
  Temporal *temp1;
  const STBox *box2;
  if (hast)
  {
    temp1 = temporal_restrict_tstzspan(temp, &bbox->period, atfunc);
    if (! temp1)
      return NULL;
    memcpy(&box1, bbox, sizeof(STBox));
    MEOS_FLAGS_SET_T(box1.flags, false);
    box2 = &box1;
  }
  else
  {
    temp1 = (Temporal *) temp;
    box2 = bbox;
  }

  assert(temptype_subtype(temp1->subtype));
  Temporal *result;
  switch (temp1->subtype)
  {
    case TINSTANT:
      result = (Temporal *) tgeoinst_restrict_stbox((TInstant *) temp1,
        box2, border_inc, atfunc);
      break;
    case TSEQUENCE:
      result = (Temporal *) tgeoseq_restrict_stbox((TSequence *) temp1,
        box2, border_inc, atfunc);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tgeoseqset_restrict_stbox((TSequenceSet *) temp1,
        box2, border_inc, atfunc);
  }
  if (hast)
    pfree(temp1);
  return result;
}

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal geo restricted to a spatiotemporal box
 * @param[in] temp Temporal geo
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @csqlfn #Tgeo_at_stbox()
 */
Temporal *
tgeo_at_stbox(const Temporal *temp, const STBox *bbox, bool border_inc)
{
  return tgeo_restrict_stbox(temp, bbox, border_inc, REST_AT);
}

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal geo restricted to the complement of a
 * spatiotemporal box
 * @param[in] temp Temporal geo
 * @param[in] bbox Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @csqlfn #Tgeo_minus_stbox()
 */
Temporal *
tgeo_minus_stbox(const Temporal *temp, const STBox *bbox, bool border_inc)
{
  return tgeo_restrict_stbox(temp, bbox, border_inc, REST_MINUS);
}

/*****************************************************************************
 * Restriction functions for a spatiotemporal box keeping the original
 * segments WITHOUT clipping
 *****************************************************************************/

/**
 * @brief Return a temporal point sequence with the segments that intersect
 * a spatiotemporal box in ONLY the spatial dimension
 * @param[in] seq temporal point sequence
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @pre The box has X dimension and the arguments have the same SRID.
 * This is verified in #tgeo_restrict_stbox
 * @note This function is ONLY called by the function atGeometry and thus the
 * stbox has NO temporal dimension
 */
static TSequenceSet *
tpointseq_at_stbox_segm(const TSequence *seq, const STBox *box,
  bool border_inc)
{
  assert(seq); assert(box); assert(tpoint_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == LINEAR);
  assert(! MEOS_FLAGS_GET_T(box->flags));

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    if (tpointinst_restrict_stbox_iter(TSEQUENCE_INST_N(seq, 0), box,
        border_inc, REST_AT))
      return tsequence_as_tsequenceset(seq);
    return NULL;
  }

  /* General case */
  bool hasz_seq = MEOS_FLAGS_GET_Z(seq->flags);
  bool hasz_box = MEOS_FLAGS_GET_Z(box->flags);
  bool hasz = hasz_seq && hasz_box;
  TSequence **sequences = palloc(sizeof(TSequence *) * (seq->count - 1));
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  const GSERIALIZED *p1 = DatumGetGserializedP(tinstant_value_p(inst1));
  bool lower_inc = seq->period.lower_inc;
  bool lower_inc_seq = lower_inc, upper_inc;
  int nseqs = 0, ninsts = 0;
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    upper_inc = (i == seq->count - 1) ? seq->period.upper_inc : false;
    const GSERIALIZED *p2 = DatumGetGserializedP(tinstant_value_p(inst2));
    /* Keep the segment if intersects the bounding box */
    bool inter = false;
    if (geopoint_eq(p1, p2))
    {
      /* Constant segment */
      if (tpointinst_restrict_stbox_iter(inst1, box, border_inc, REST_AT))
        inter = true;
    }
    else
    {
      /* Keep the segment if intersects the bounding box in the spatial
       * dimension */
      if (liangBarskyClip(p1, p2, box, hasz, border_inc, 0, NULL, NULL, NULL,
          NULL))
        inter = true;
    }
    if (inter)
    {
      if (ninsts == 0)
        instants[ninsts++] = (TInstant *) inst1;
      instants[ninsts++] = (TInstant *) inst2;
    }
    else if (ninsts > 0)
    {
      sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc_seq,
        upper_inc, LINEAR, NORMALIZE_NO);
      ninsts = 0;
      lower_inc_seq = lower_inc;
    }
    lower_inc = true;
    inst1 = inst2;
    p1 = p2;
  }
  if (ninsts > 0)
    sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc_seq,
      upper_inc, LINEAR, NORMALIZE_NO);
  pfree(instants);
  return tsequenceset_make_free(sequences, nseqs, NORMALIZE);
}

/**
 * @brief Return a temporal point sequence set with the segments that intersect
 * a spatiotemporal box in BOTH the spatial and the temporal dimension (if any)
 * @param[in] ss Temporal point sequence set
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @pre The box has X dimension and the arguments have the same SRID.
 * This is verified in #tgeo_restrict_stbox
 * @note This function is ONLY called by the function atGeometry and thus the
 * stbox has NO temporal dimension
 */
static TSequenceSet *
tpointseqset_at_stbox_segm(const TSequenceSet *ss, const STBox *box,
  bool border_inc)
{
  assert(ss); assert(box); assert(tpoint_type(ss->temptype));
  TSequenceSet *result = NULL;

  /* Singleton sequence set */
  if (ss->count == 1)
    /* We can safely cast since the composing sequences are continuous */
    return (TSequenceSet *) tpointseq_at_stbox_segm(TSEQUENCESET_SEQ_N(ss, 0),
      box, border_inc);

  /* General case */

  /* Initialize to 0 due to the bounding box test below */
  TSequenceSet **seqsets = palloc0(sizeof(TSequenceSet *) * ss->count);
  int totalseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    /* Bounding box test */
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    STBox box1;
    tspatialseq_set_stbox(seq, &box1);
    if (! overlaps_stbox_stbox(&box1, box))
      continue;
    else
    {
      /* We can safely cast since the composing sequences are continuous */
      seqsets[i] = (TSequenceSet *) tpointseq_at_stbox_segm(seq, box,
        border_inc);
      if (seqsets[i])
        totalseqs += seqsets[i]->count;
    }
  }
  /* Assemble the sequences from all the sequence sets */
  if (totalseqs > 0)
    result = tseqsetarr_to_tseqset(seqsets, ss->count, totalseqs);
  pfree_array((void **) seqsets, ss->count);
  return result;
}

/**
 * @brief Return a temporal point with the segments that intersect
 * a spatiotemporal box in ONLY the spatial dimension
 * @param[in] temp Temporal point
 * @param[in] box Spatiotemporal box
 * @param[in] border_inc True when the box contains the upper border
 * @note It is possible to mix 2D/3D geometries, the Z dimension is only
 * considered if both the temporal point and the box have Z dimension
 * @pre This function supposes all the checks have been done in the calling
 * function
 * @note This function is ONLY called by the function atGeometry and thus the
 * stbox has NO temporal dimension
 */
static Temporal *
tpoint_at_stbox_segm(const Temporal *temp, const STBox *box, bool border_inc)
{
  assert(temp); assert(box); assert(tpoint_type(temp->temptype));
  /* The following implies that temp->subtype != TINSTANT */
  assert(MEOS_FLAGS_GET_INTERP(temp->flags) == LINEAR);
  /* The stbox has ONLY spatial dimension */
  assert(MEOS_FLAGS_GET_X(box->flags));
  assert(! MEOS_FLAGS_GET_T(box->flags));
  /* Ensure the validity of the arguments */
  if (! ensure_same_geodetic(temp->flags, box->flags) ||
      (MEOS_FLAGS_GET_X(box->flags) &&
        ! ensure_same_srid(tspatial_srid(temp), stbox_srid(box))))
    return NULL;

  /* Parameter test */
  assert(tspatial_srid(temp) == stbox_srid(box));
  assert(MEOS_FLAGS_GET_GEODETIC(temp->flags) ==
    MEOS_FLAGS_GET_GEODETIC(box->flags));

  /* Bounding box test */
  STBox box1;
  tspatial_set_stbox(temp, &box1);
  if (! overlaps_stbox_stbox(&box1, box))
    return NULL;

  assert(temptype_subtype(temp->subtype));
  if (temp->subtype == TSEQUENCE)
    return (Temporal *) tpointseq_at_stbox_segm((TSequence *) temp,
        box, border_inc);
  else /* temp->subtype == TSEQUENCESET */
    return (Temporal *) tpointseqset_at_stbox_segm((TSequenceSet *) temp,
      box, border_inc);
}

/*****************************************************************************
 * Restriction functions for geometry
 * N.B. In the current PostGIS version there is no true ST_Intersection
 * function for geography, it is implemented as ST_DWithin with tolerance 0
 *****************************************************************************/

/**
 * @brief Return a temporal point instant restricted to (the complement of) a
 * spatiotemporal box (iterator function)
 * @pre The arguments have the same SRID, the geometry is 2D and is not empty.
 * This is verified in #tgeo_restrict_geom
 */
TInstant *
tpointinst_restrict_geom_iter(const TInstant *inst, const GSERIALIZED *gs,
  bool atfunc)
{
  /* A point and a geometry that both have Z meet in three dimensions, by the
   * exact 3D intersects the relationships read (#datum_geom_intersects3d),
   * and in the XY dimension otherwise */
  const GSERIALIZED *point = DatumGetGserializedP(tinstant_value_p(inst));
  bool meets = (FLAGS_GET_Z(point->gflags) && FLAGS_GET_Z(gs->gflags)) ?
    geom_intersects3d_intl(point, gs) : geom_intersects2d(point, gs);
  if (! meets)
      /* For temporal point types we return the instants of the input value */
      return atfunc ? NULL : (TInstant *) inst;

  /* The point intersects the geometry */
  return atfunc ? (TInstant *) inst : NULL;
}

/**
 * @brief Return a temporal geo instant restricted to (the complement of) a
 * geometry (iterator function)
 * @param[in] inst Temporal geo instant
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The arguments have the same SRID. This is verified in
 * #tgeo_restrict_geom
 */
TInstant *
tgeoinst_restrict_geom_iter(const TInstant *inst, const GSERIALIZED *gs,
  bool atfunc)
{
  assert(inst); assert(gs); assert(tgeo_type_all(inst->temptype));
  assert(! gserialized_is_empty(gs));
  /* Execute the specialized function for temporal points */
  if (tpoint_type(inst->temptype))
    return tpointinst_restrict_geom_iter(inst, gs, atfunc);

  /* Get the geometry of the instant */
  const GSERIALIZED *gs1 = DatumGetGserializedP(tinstant_value_p(inst));
  /* Restrict to the spatial dimension */
  GSERIALIZED *res = atfunc ? 
    geom_intersection2d(gs1, gs) : geom_difference2d(gs1, gs);
  TInstant *result = NULL;
  if (res)
  {
    if (! gserialized_is_empty(res))
      result = tinstant_make(PointerGetDatum(res), inst->temptype, inst->t);
    pfree(res);
  }
  return result;
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo instant restricted to (the complement of) a
 * geometry
 * @param[in] inst Temporal geo
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
TInstant *
tgeoinst_restrict_geom(const TInstant *inst, const GSERIALIZED *gs,
  bool atfunc)
{
  assert(inst); assert(gs); assert(tgeo_type_all(inst->temptype));
  TInstant *res = tgeoinst_restrict_geom_iter(inst, gs, atfunc);
  if (! res)
    return NULL;
  return tpoint_type(inst->temptype) ? tinstant_copy(res) : res;
}

/**
 * @brief Return a temporal geo discrete sequence restricted to
 * (the complement of) a geometry
 * @param[in] seq Temporal geo
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre Instantaneous sequences have been managed in the calling function
 */
TSequence *
tgeoseq_disc_restrict_geom(const TSequence *seq, const GSERIALIZED *gs,
  bool atfunc)
{
  assert(seq); assert(gs); assert(tgeo_type_all(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  assert(seq->count > 1);

  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  int ninsts = 0;
  for (int i = 0; i < seq->count; i++)
  {
    TInstant *res = tgeoinst_restrict_geom_iter(TSEQUENCE_INST_N(seq, i), gs,
      atfunc);
    if (res)
      instants[ninsts++] = res;
  }
  TSequence *result = NULL;
  if (ninsts > 0)
    result = tsequence_make(instants, ninsts, true, true, DISCRETE,
      NORMALIZE_NO);
  /* Clean up and return */
  if (tpoint_type(seq->temptype))
    pfree(instants);
  else
    pfree_array((void **) instants, ninsts);
  return result;
}

/**
 * @brief Return a temporal geo sequence with step interpolation
 * restricted to a geometry
 * @param[in] seq Temporal geo
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre Instantaneous sequences have been managed in the calling function
 * @note The function computes the "at" restriction on all dimensions. Then,
 * for the "minus" restriction, it computes the complement of the "at"
 * restriction with respect to the time dimension.
 */
TSequenceSet *
tgeoseq_step_restrict_geom(const TSequence *seq, const GSERIALIZED *gs,
   bool atfunc)
{
  assert(seq); assert(gs); assert(tgeo_type_all(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == STEP);
  assert(seq->count > 1);

  /* Compute the sequences for "at" restriction */
  bool lower_inc;
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  TInstant **instants = palloc(sizeof(TInstant *) * seq->count);
  TimestampTz start = DatumGetTimestampTz(seq->period.lower);
  int ninsts = 0, nseqs = 0;
  for (int i = 0; i < seq->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    TInstant *res = tgeoinst_restrict_geom_iter(inst, gs, REST_AT);
    if (res)
      instants[ninsts++] = res;
    else
    {
      if (ninsts > 0)
      {
        /* Continue the last instant of the sequence until the time of inst2 */
        Datum value = tinstant_value_p(instants[ninsts - 1]);
        bool tofree = false;
        bool upper_inc = false;
        instants[ninsts++] = tinstant_make(value, seq->temptype, inst->t);
        tofree = true;
        lower_inc = (instants[0]->t == start) ? seq->period.lower_inc : true;
        sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc,
          upper_inc, STEP, NORMALIZE_NO);
        if (tofree)
          pfree(instants[ninsts - 1]);
        ninsts = 0;
      }
    }
  }
  /* Add a last sequence with the remaining instants */
  if (ninsts > 0)
  {
    lower_inc = (instants[0]->t == start) ? seq->period.lower_inc : true;
    TimestampTz end = DatumGetTimestampTz(seq->period.upper);
    bool upper_inc = (instants[ninsts - 1]->t == end) ?
      seq->period.upper_inc : false;
    sequences[nseqs++] = tsequence_make(instants, ninsts, lower_inc, upper_inc,
      STEP, NORMALIZE_NO);
  }
  if (tpoint_type(seq->temptype))
    pfree(instants);
  else
    pfree_array((void **) instants, ninsts);

  /* Clean up and return if no sequences have been found with "at" */
  if (nseqs == 0)
  {
    pfree(sequences);
    return atfunc ? NULL : tsequence_as_tsequenceset(seq);
  }

  /* Construct the result for "at" restriction */
  TSequenceSet *result_at = tsequenceset_make_free(sequences, nseqs,
    NORMALIZE_NO);
  /* If "at" restriction, return */
  if (atfunc)
    return result_at;

  /* If "minus" restriction, compute the complement wrt time */
  SpanSet *ss = tsequenceset_time(result_at);
  TSequenceSet *result = tcontseq_restrict_tstzspanset(seq, ss, atfunc);
  pfree(ss); pfree(result_at);
  return result;
}

/*****************************************************************************/

/**
 * @brief Get the periods at which a temporal point sequence with linear
 * interpolation intersects a geometry
 * @param[in] seq Temporal point
 * @param[in] gsinter Intersection of the temporal point and the geometry
 * @param[out] count Number of elements in the resulting array
 * @pre The temporal sequence is simple, that is, non self-intersecting and
 * the intersecting geometry is non empty
 */
Span *
tpointseq_interperiods(const TSequence *seq, const GSERIALIZED *gsinter,
  int *count)
{
  /* The temporal sequence has at least 2 instants since
   * (1) the test for instantaneous full sequence is done in the calling function
   * (2) the simple components of a non self-intersecting sequence have at least
   *     two instants */
  assert(seq->count > 1);
  const TInstant *start = TSEQUENCE_INST_N(seq, 0);
  const TInstant *end = TSEQUENCE_INST_N(seq, seq->count - 1);
  Span *result;

  /* If the sequence is stationary the whole sequence intersects with the
   * geometry since gsinter is not empty */
  if (seq->count == 2 &&
    datum_point_eq(tinstant_value_p(start), tinstant_value_p(end)))
  {
    result = palloc(sizeof(Span));
    result[0] = seq->period;
    *count = 1;
    return result;
  }

  /* General case */
  LWGEOM *geom_inter = lwgeom_from_gserialized(gsinter);
  int type = geom_inter->type;
  int ninter;
  LWPOINT *point_inter = NULL; /* make compiler quiet */
  LWLINE *line_inter = NULL; /* make compiler quiet */
  LWCOLLECTION *coll = NULL; /* make compiler quiet */
  if (type == POINTTYPE)
  {
    ninter = 1;
    point_inter = lwgeom_as_lwpoint(geom_inter);
  }
  else if (type == LINETYPE)
  {
    ninter = 1;
    line_inter = lwgeom_as_lwline(geom_inter);
  }
  else
  /* It is a collection of type MULTIPOINTTYPE, MULTILINETYPE, or
   * COLLECTIONTYPE */
  {
    coll = lwgeom_as_lwcollection(geom_inter);
    ninter = coll->ngeoms;
  }
  Span *periods = palloc(sizeof(Span) * ninter);
  int npers = 0;
  for (int i = 0; i < ninter; i++)
  {
    if (ninter > 1)
    {
      /* Find the i-th intersection */
      LWGEOM *subgeom = coll->geoms[i];
      if (subgeom->type == POINTTYPE)
        point_inter = lwgeom_as_lwpoint(subgeom);
      else /* type == LINETYPE */
        line_inter = lwgeom_as_lwline(subgeom);
      type = subgeom->type;
    }
    bool geodetic = MEOS_FLAGS_GET_GEODETIC(seq->flags);
    TimestampTz t1, t2;
    GSERIALIZED *gspoint;
    /* Each intersection is either a point or a linestring */
    if (type == POINTTYPE)
    {
      gspoint = geo_serialize((LWGEOM *) point_inter);
      if (geodetic)
        tpointseq_timestamp_at_value_2d(seq, gspoint, &t1);
      else
        tpointseq_timestamp_at_value(seq, PointerGetDatum(gspoint), &t1);
      pfree(gspoint);
      /* If the intersection is not at an exclusive bound */
      if ((seq->period.lower_inc || t1 > start->t) &&
          (seq->period.upper_inc || t1 < end->t))
        span_set(t1, t1, true, true, T_TIMESTAMPTZ, T_TSTZSPAN,
          &periods[npers++]);
    }
    else
    {
      /* Get the fraction of the start point of the intersecting line */
      LWPOINT *point = lwline_get_lwpoint(line_inter, 0);
      gspoint = geo_serialize((LWGEOM *) point);
      lwpoint_free(point);
      if (geodetic)
        tpointseq_timestamp_at_value_2d(seq, gspoint, &t1);
      else
        tpointseq_timestamp_at_value(seq, PointerGetDatum(gspoint), &t1);
      pfree(gspoint);
      /* Get the fraction of the end point of the intersecting line */
      point = lwline_get_lwpoint(line_inter, line_inter->points->npoints - 1);
      gspoint = geo_serialize((LWGEOM *) point);
      lwpoint_free(point);
      if (geodetic)
        tpointseq_timestamp_at_value_2d(seq, gspoint, &t2);
      else
        tpointseq_timestamp_at_value(seq, PointerGetDatum(gspoint), &t2);
      pfree(gspoint);
      /* If t1 == t2 and the intersection is not at an exclusive bound */
      if (t1 == t2)
      {
        if ((seq->period.lower_inc || t1 > start->t) &&
            (seq->period.upper_inc || t1 < end->t))
          span_set(t1, t1, true, true, T_TIMESTAMPTZ, T_TSTZSPAN,
            &periods[npers++]);
      }
      else
      {
        TimestampTz lower1 = Min(t1, t2);
        TimestampTz upper1 = Max(t1, t2);
        bool lower_inc1 = (lower1 == start->t) ? seq->period.lower_inc : true;
        bool upper_inc1 = (upper1 == end->t) ? seq->period.upper_inc : true;
        span_set(lower1, upper1, lower_inc1, upper_inc1, T_TIMESTAMPTZ,
          T_TSTZSPAN, &periods[npers++]);
      }
    }
  }
  lwgeom_free(geom_inter);

  if (npers == 0)
  {
    *count = npers;
    pfree(periods);
    return NULL;
  }
  if (npers == 1)
  {
    *count = npers;
    return periods;
  }

  int newcount;
  result = spanarr_normalize(periods, npers, ORDER, &newcount);
  *count = newcount;
  pfree(periods);
  return result;
}

/**
 * @brief Set the unit normal of the plane of the great circle of the edge
 * from @p q1 to @p q2, and return false where the two vertices state no
 * single plane: at one position or at opposite ends of a diameter, decided
 * exactly on their degrees (#lonlat_same_position), or a normal that is 0 in
 * doubles
 * @details The normal is read from the angles of the vertices
 * (#robust_cross_product), as the edges of a cell are read in tcellindex.c:
 * the Cartesian cross product of their unit vectors loses to cancellation all
 * but the rounding of a unit vector on a short edge. Read by
 * #dggs_arc_geog_poly_spans for the cuts of a path and by
 * #geog_path_vertex_param for the parameter at which a path passes through a
 * vertex, so that both state one parameter. A plane read from two vertices
 * that nearly coincide only cuts the path at one more parameter, splitting a
 * piece whose two halves answer alike
 */
static bool
geog_edge_plane_normal(const POINT2D *q1, const POINT2D *q2, double m[3])
{
  if (lonlat_same_position(q1, q2, false) ||
      lonlat_same_position(q1, q2, true))
    return false;
  GEOGRAPHIC_POINT g1, g2;
  POINT3D n;
  geographic_point_init(q1->x, q1->y, &g1);
  geographic_point_init(q2->x, q2->y, &g2);
  robust_cross_product(&g1, &g2, &n);
  if (n.x == 0.0 && n.y == 0.0 && n.z == 0.0)
    return false;
  normalize(&n);
  m[0] = n.x; m[1] = n.y; m[2] = n.z;
  return true;
}

/**
 * @brief Return the parameters at which a great-circle path enters and leaves
 * a polygon read on the sphere
 * @details An edge of a geography joins its two vertices along the great
 * circle through them, so it lies in the plane through the centre of the
 * sphere whose normal is the cross product of those vertices as unit vectors,
 * and the path meets the edge only where it meets that plane. Every such
 * parameter cuts the path, and a piece between two consecutive cuts lies
 * wholly inside the polygon or wholly outside it, which the position halfway
 * along it states. A parameter where the path crosses the plane of an edge
 * away from the edge itself only splits a piece in two, and both halves
 * answer the same, so the extent of an edge needs no test of its own.
 * @param[in] arc Great-circle path
 * @param[in] poly Polygon whose rings are read as geodetic
 * @param[in] cover The polygon read for the positions it covers
 * @param[out] tin,tout Parameters at which the path enters and leaves
 * @param[in] maxout Maximum number of spans to state
 * @return The number of spans stated
 */
/* The most spans a path states in one polygon (#dggs_arc_geog_poly_spans) */
#define GEOG_MAX_SPANS 16

static int
dggs_arc_geog_poly_spans(const DggsArc *arc, const LWPOLY *poly,
  const GeogPolyCover *cover, double *tin, double *tout, int maxout)
{
  assert(arc); assert(poly); assert(tin); assert(tout);
  if (maxout < 1)
    return 0;
  /* The path is cut at its ends and wherever it crosses the plane of an edge */
  uint32_t npoints = 0;
  for (uint32_t r = 0; r < poly->nrings; r++)
    npoints += poly->rings[r]->npoints;
  double *cuts = palloc(sizeof(double) * (size_t) (2 * npoints + 2));
  int ncuts = 0;
  cuts[ncuts++] = 0.0;
  cuts[ncuts++] = 1.0;
  for (uint32_t r = 0; r < poly->nrings; r++)
  {
    const POINTARRAY *pa = poly->rings[r];
    for (uint32_t i = 0; i + 1 < pa->npoints; i++)
    {
      /* The unit normal of the plane the edge lies in; two vertices at one
       * position, or at opposite ends of a diameter, state no single plane
       * and therefore no edge to cross */
      double m[3];
      if (! geog_edge_plane_normal(getPoint2d_cp(pa, i),
          getPoint2d_cp(pa, i + 1), m))
        continue;
      double params[2];
      int count = dggs_arc_plane_params(arc, m, 0.0, params);
      for (int k = 0; k < count; k++)
        cuts[ncuts++] = params[k];
    }
  }
  /* In ascending order, which is the order the path passes them */
  for (int i = 1; i < ncuts; i++)
  {
    double v = cuts[i];
    int j = i - 1;
    while (j >= 0 && cuts[j] > v)
    {
      cuts[j + 1] = cuts[j]; j--;
    }
    cuts[j + 1] = v;
  }
  /* A piece halfway inside the polygon is inside it, and a piece following one
   * that is inside extends its span */
  int nspans = 0;
  for (int i = 0; i + 1 < ncuts; i++)
  {
    if (cuts[i + 1] <= cuts[i])
      continue;
    double lon, lat;
    if (! dggs_arc_point(arc, (cuts[i] + cuts[i + 1]) / 2.0, &lon, &lat))
      continue;
    if (geog_poly_cover_lonlat(cover, lon * 180.0 / M_PI,
        lat * 180.0 / M_PI) != 1)
      continue;
    if (nspans > 0 && tout[nspans - 1] == cuts[i])
      tout[nspans - 1] = cuts[i + 1];
    else if (nspans < maxout)
    {
      tin[nspans] = cuts[i];
      tout[nspans++] = cuts[i + 1];
    }
    else
      break;
  }
  pfree(cuts);
  return nspans;
}

/**
 * @brief Return where the polygons of a geography place a position, exactly
 * on its degrees: #GEOG_LOCATE_INTERIOR inside one of them,
 * #GEOG_LOCATE_BOUNDARY on the boundary of one and inside none, and
 * #GEOG_LOCATE_OUTSIDE otherwise, as #geog_contains reads a multipolygon
 * @param[in] covers Polygons the geography states, read for the positions
 * they cover
 * @param[in] npolys Number of polygons
 * @param[in] lon,lat Position, in degrees
 * @errval INT_MAX
 */
int
geog_polys_locate_lonlat(GeogPolyCover **covers, int npolys, double lon,
  double lat)
{
  int result = GEOG_LOCATE_OUTSIDE;
  for (int i = 0; i < npolys; i++)
  {
    if (! covers[i])
      continue;
    int loc = geog_poly_locate_lonlat(covers[i], lon, lat);
    if (loc == INT_MAX || loc == GEOG_LOCATE_INTERIOR)
      return loc;
    if (loc == GEOG_LOCATE_BOUNDARY)
      result = GEOG_LOCATE_BOUNDARY;
  }
  return result;
}

/**
 * @brief Return the polygons a geography states
 * @param[in] lwgeom Geography
 * @param[out] count Number of polygons
 */
static LWPOLY **
geog_polys(LWGEOM *lwgeom, int *count)
{
  LWPOLY **result;
  if (lwgeom->type == MULTIPOLYGONTYPE)
  {
    LWCOLLECTION *coll = lwgeom_as_lwcollection(lwgeom);
    *count = (int) coll->ngeoms;
    result = palloc(sizeof(LWPOLY *) * (size_t) (*count));
    for (int i = 0; i < *count; i++)
      result[i] = lwgeom_as_lwpoly(coll->geoms[i]);
  }
  else
  {
    *count = 1;
    result = palloc(sizeof(LWPOLY *));
    result[0] = lwgeom_as_lwpoly(lwgeom);
  }
  return result;
}

/**
 * @brief Append the period from @p t1 to @p t2 that a position located at
 * @p loc holds (#geog_polys_locate_lonlat) to @p pieces where it lies in the
 * polygons of a geography, and to @p bound where it lies on their boundary
 * @param[in] loc Location of the position
 * @param[in] t1,t2 Bounds of the period, its lower bound included
 * @param[in] piece_inc,bound_inc Whether the upper bound is included in the
 * piece and in the boundary
 * @param[in,out] pieces,npieces Periods in the polygons, appended to
 * @param[in,out] bound,nbound Periods on their boundary, appended to
 */
static void
geog_loc_append_spans(int loc, TimestampTz t1, TimestampTz t2,
  bool piece_inc, bool bound_inc, Span *pieces, int *npieces, Span *bound,
  int *nbound)
{
  if (loc != GEOG_LOCATE_OUTSIDE)
    span_set(TimestampTzGetDatum(t1), TimestampTzGetDatum(t2), true,
      piece_inc, T_TIMESTAMPTZ, T_TSTZSPAN, &pieces[(*npieces)++]);
  if (loc == GEOG_LOCATE_BOUNDARY)
    span_set(TimestampTzGetDatum(t1), TimestampTzGetDatum(t2), true,
      bound_inc, T_TIMESTAMPTZ, T_TSTZSPAN, &bound[(*nbound)++]);
}

/**
 * @brief Return 1 where an edge of the polygons of a geography holds two
 * positions, 0 where none does, and 2 where an exact sign is undecided
 * (#geog_edge_holds_lonlat)
 * @details The shorter great-circle arc between two positions on one edge
 * lies on that edge, so a path between them runs along the boundary
 */
static int
geog_polys_common_edge(LWPOLY **polys, int npolys, const POINT2D *p,
  const POINT2D *q)
{
  for (int i = 0; i < npolys; i++)
  {
    if (! polys[i])
      continue;
    for (uint32_t r = 0; r < polys[i]->nrings; r++)
    {
      const POINTARRAY *pa = polys[i]->rings[r];
      for (uint32_t k = 0; k + 1 < pa->npoints; k++)
      {
        const POINT2D *a = getPoint2d_cp(pa, k),
          *b = getPoint2d_cp(pa, k + 1);
        int hp = geog_edge_holds_lonlat(a, b, p);
        if (hp == 2)
          return 2;
        if (hp == 0)
          continue;
        int hq = geog_edge_holds_lonlat(a, b, q);
        if (hq != 0)
          return hq;
      }
    }
  }
  return 0;
}

/**
 * @brief Return the parameter at which a great-circle path from @p a to @p b
 * passes through the vertex @p k of a ring, read where the path cuts the
 * plane of an edge of the vertex as #dggs_arc_geog_poly_spans cuts it, and -2
 * where an exact sign is undecided
 * @details An edge whose great circle holds both ends of the path, decided
 * exactly (#geodetic_side), states no cut: the path lies in its plane, where
 * the signs of the plane read in doubles are those of the rounding. Where the
 * great circles of both edges hold the path, the restriction cuts the path at
 * no parameter there, and the parameter is the angle from the first end of
 * the path to the vertex over the angle of the path
 * (#dggs_arc_fraction_approx)
 * @pre The path passes through the vertex, which is not one of its ends
 */
static double
geog_path_vertex_param(const DggsArc *arc, const POINT2D *a, const POINT2D *b,
  const POINTARRAY *pa, uint32_t k)
{
  /* The edges of the vertex, the ring closing on its first vertex */
  uint32_t n = pa->npoints - 1;
  uint32_t next = (k + 1) % n, prev = (k + n - 1) % n;
  const POINT2D *v = getPoint2d_cp(pa, k);
  const POINT2D *ends[2][2] = {
    { v, getPoint2d_cp(pa, next) }, { getPoint2d_cp(pa, prev), v } };
  double va[4], vb[4];
  lonlat_vector_bounded(a->x, a->y, va);
  lonlat_vector_bounded(b->x, b->y, vb);
  for (int e = 0; e < 2; e++)
  {
    double m[3], params[2];
    if (! geog_edge_plane_normal(ends[e][0], ends[e][1], m))
      continue;
    double v1[4], v2[4];
    lonlat_vector_bounded(ends[e][0]->x, ends[e][0]->y, v1);
    lonlat_vector_bounded(ends[e][1]->x, ends[e][1]->y, v2);
    int sa = geodetic_side(ends[e][0], ends[e][1], a, v1, v2, va);
    int sb = geodetic_side(ends[e][0], ends[e][1], b, v1, v2, vb);
    if (sa == 2 || sb == 2)
      return -2.0;
    if (sa == 0 && sb == 0)
      continue;
    if (dggs_arc_plane_params(arc, m, 0.0, params) == 1)
      return params[0];
  }
  double vv[4];
  lonlat_vector_bounded(v->x, v->y, vv);
  return dggs_arc_fraction_approx(va, vb, vv);
}

/* A position on the boundary along a path: its parameter and its degrees */
typedef struct
{
  double param;
  POINT2D p;
} GeogPathMark;

/* The order of the parameters of two positions along a path (#qsort) */
static int
geog_path_mark_cmp(const void *a, const void *b)
{
  return pg_float8_cmp(((const GeogPathMark *) a)->param,
    ((const GeogPathMark *) b)->param);
}

/**
 * @brief Append to @p spans the periods at which a linear segment of a
 * temporal geodetic point lies on the boundary of the polygons of a geography
 * @details The path is covered between the parameters at which it enters and
 * leaves a polygon, @p tin and @p tout, @p nspan of them for each polygon, as
 * #dggs_arc_geog_poly_spans states them, and lies on the boundary at each of
 * those parameters strictly inside the segment, passing there from
 * one side of the boundary to the other; each is dated by
 * #tgeogpointsegm_timestamp_at_param, so that one crossing states one instant
 * in the covers, the touches and the contains.
 * The path lies on the boundary too at an end located there exactly
 * (#geog_polys_locate_lonlat), at a vertex it passes through, decided
 * exactly (#geog_edge_holds_lonlat) and dated at the parameter at which it
 * cuts the plane of an edge of the vertex
 * (#geog_path_vertex_param), and between two such positions that one edge
 * holds, along which it runs (#geog_polys_common_edge). An instant whose
 * microsecond is a bound of the segment belongs to the bound, which states
 * its own position
 * @return The number of spans, -1 on error
 */
static int
tgeogpointsegm_geog_boundary(const TInstant *inst1, const TInstant *inst2,
  const POINT2D *a, const POINT2D *b, const DggsArc *arc, LWPOLY **polys,
  GeogPolyCover **covers, int npolys, const double *tin, const double *tout,
  const int *nspan, Span *spans, int nspans)
{
  int la = geog_polys_locate_lonlat(covers, npolys, a->x, a->y);
  int lb = geog_polys_locate_lonlat(covers, npolys, b->x, b->y);
  if (la == INT_MAX || lb == INT_MAX)
    return -1;
  int nmarks = 0, maxmarks = 2;
  for (int i = 0; i < npolys; i++)
    if (polys[i])
      for (uint32_t r = 0; r < polys[i]->nrings; r++)
        maxmarks += (int) polys[i]->rings[r]->npoints;
  GeogPathMark *marks = palloc(sizeof(GeogPathMark) * (size_t) maxmarks);
  if (la == GEOG_LOCATE_BOUNDARY)
    marks[nmarks++] = (GeogPathMark) { 0.0, *a };
  if (lb == GEOG_LOCATE_BOUNDARY)
    marks[nmarks++] = (GeogPathMark) { 1.0, *b };
  /* The vertices the path passes through */
  for (int i = 0; i < npolys; i++)
  {
    if (! polys[i])
      continue;
    for (uint32_t r = 0; r < polys[i]->nrings; r++)
    {
      const POINTARRAY *pa = polys[i]->rings[r];
      for (uint32_t k = 0; k + 1 < pa->npoints; k++)
      {
        const POINT2D *v = getPoint2d_cp(pa, k);
        if (lonlat_same_position(v, a, false) ||
            lonlat_same_position(v, b, false))
          continue;
        int on = geog_edge_holds_lonlat(a, b, v);
        if (on == 2)
        {
          meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
            "Whether a geography point segment passes through a vertex is "
            "undecided");
          pfree(marks);
          return -1;
        }
        double param = on ? geog_path_vertex_param(arc, a, b, pa, k) : -1.0;
        if (param == -2.0)
        {
          meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
            "Where a geography point segment passes through a vertex is "
            "undecided");
          pfree(marks);
          return -1;
        }
        if (param > 0.0 && param < 1.0)
          marks[nmarks++] = (GeogPathMark) { param, *v };
      }
    }
  }
  qsort(marks, (size_t) nmarks, sizeof(GeogPathMark), &geog_path_mark_cmp);
  for (int m = 0; m < nmarks; m++)
  {
    TimestampTz t = tgeogpointsegm_timestamp_at_param(inst1, inst2,
      marks[m].param);
    span_set(TimestampTzGetDatum(t), TimestampTzGetDatum(t), true, true,
      T_TIMESTAMPTZ, T_TSTZSPAN, &spans[nspans++]);
    if (m + 1 == nmarks || marks[m + 1].param <= marks[m].param)
      continue;
    /* The path runs along an edge between two positions it holds */
    int run = geog_polys_common_edge(polys, npolys, &marks[m].p,
      &marks[m + 1].p);
    if (run == 2)
    {
      meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
        "Whether a geography point segment runs along an edge is undecided");
      pfree(marks);
      return -1;
    }
    if (run)
    {
      TimestampTz t2 = tgeogpointsegm_timestamp_at_param(inst1, inst2,
        marks[m + 1].param);
      span_set(TimestampTzGetDatum(t), TimestampTzGetDatum(t2), true, true,
        T_TIMESTAMPTZ, T_TSTZSPAN, &spans[nspans++]);
    }
  }
  pfree(marks);
  /* The parameters at which the path enters or leaves a polygon strictly
   * inside the segment */
  for (int j = 0; j < npolys; j++)
  {
    for (int k = 0; k < nspan[j]; k++)
    {
      TimestampTz ts[2] = {
        tgeogpointsegm_timestamp_at_param(inst1, inst2,
          tin[GEOG_MAX_SPANS * j + k]),
        tgeogpointsegm_timestamp_at_param(inst1, inst2,
          tout[GEOG_MAX_SPANS * j + k]) };
      for (int e = 0; e < 2; e++)
        if (ts[e] > inst1->t && ts[e] < inst2->t)
          span_set(TimestampTzGetDatum(ts[e]), TimestampTzGetDatum(ts[e]),
            true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &spans[nspans++]);
    }
  }
  return nspans;
}

/**
 * @brief Append to @p pieces the periods at which a temporal geodetic point
 * sequence lies in the polygons of a geography, and to @p bound those at
 * which it lies on their boundary, exactly on the degrees of its positions
 * @details A geodetic point travels the great circle between two positions
 * and a geography joins its own vertices the same way, so a linear segment
 * lies in the region between the parameters at which its path crosses the
 * edges, which #dggs_arc_geog_poly_spans states once for each polygon, and on
 * its boundary at the instants #tgeogpointsegm_geog_boundary states from
 * them. A segment of a sequence that does not interpolate holds the position
 * of its first instant up to the next instant, and an instant of a sequence
 * of discrete interpolation holds it at its instant alone, each position
 * located once (#geog_polys_locate_lonlat). The periods are clipped to the one
 * of the sequence, whose bounds the spans of its segments do not state
 * @param[in] seq Temporal point sequence
 * @param[in] polys,npolys Polygons the geography states
 * @param[in] covers The polygons read for the positions they cover
 * @param[in,out] pieces,npieces Periods in the polygons, appended to
 * @param[in,out] bound,nbound Periods on their boundary, appended to
 * @pre The sequence is geodetic and the arguments have the same SRID
 * @errval false
 */
static bool
tgeogpointseq_geog_spans(const TSequence *seq, LWPOLY **polys, int npolys,
  GeogPolyCover **covers, Span *pieces, int *npieces, Span *bound,
  int *nbound)
{
  bool linear = MEOS_FLAGS_LINEAR_INTERP(seq->flags);
  int npieces0 = *npieces, nbound0 = *nbound;
  /* The instants of a sequence with discrete interpolation state positions of
   * their own and no path between them, so each one answers for itself */
  if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags) || seq->count == 1)
  {
    for (int i = 0; i < seq->count; i++)
    {
      const TInstant *inst = TSEQUENCE_INST_N(seq, i);
      const POINT2D *q = tpointinst_point2d(inst);
      int loc = geog_polys_locate_lonlat(covers, npolys, q->x, q->y);
      if (loc == INT_MAX)
        return false;
      geog_loc_append_spans(loc, inst->t, inst->t, true, true, pieces,
        npieces, bound, nbound);
    }
    return true;
  }
  double *tin = palloc(sizeof(double) * GEOG_MAX_SPANS * (size_t) npolys);
  double *tout = palloc(sizeof(double) * GEOG_MAX_SPANS * (size_t) npolys);
  int *nspan = palloc(sizeof(int) * (size_t) npolys);
  bool ok = true;
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  for (int i = 1; i < seq->count && ok; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    const GSERIALIZED *p1 = DatumGetGserializedP(tinstant_value_p(inst1));
    const GSERIALIZED *p2 = DatumGetGserializedP(tinstant_value_p(inst2));
    const POINT2D *q1 = GSERIALIZED_POINT2D_P(p1);
    const POINT2D *q2 = GSERIALIZED_POINT2D_P(p2);
    bool last = (i == seq->count - 1);
    DggsArc arc;
    if (! linear || geopoint_eq(p1, p2) ||
        ! dggs_arc_init(q1->x, q1->y, q2->x, q2->y, &arc))
    {
      /* A segment holding one position is in the region when that position
       * is, and on its boundary when that position is; held up to the next
       * instant, the position excludes it unless the segment is linear */
      int loc = geog_polys_locate_lonlat(covers, npolys, q1->x, q1->y);
      if (loc == INT_MAX)
      {
        ok = false;
        break;
      }
      geog_loc_append_spans(loc, inst1->t, inst2->t,
        (last && linear) ? seq->period.upper_inc : false, linear, pieces,
        npieces, bound, nbound);
      /* The last instant of a sequence that does not interpolate states its
       * own position rather than the one before it */
      if (! linear && last && seq->period.upper_inc)
      {
        loc = geog_polys_locate_lonlat(covers, npolys, q2->x, q2->y);
        if (loc == INT_MAX)
        {
          ok = false;
          break;
        }
        geog_loc_append_spans(loc, inst2->t, inst2->t, true, true, pieces,
          npieces, bound, nbound);
      }
      inst1 = inst2;
      continue;
    }
    for (int j = 0; j < npolys; j++)
    {
      double *ti = &tin[GEOG_MAX_SPANS * j], *to = &tout[GEOG_MAX_SPANS * j];
      nspan[j] = polys[j] ? dggs_arc_geog_poly_spans(&arc, polys[j],
        covers[j], ti, to, GEOG_MAX_SPANS) : 0;
      for (int k = 0; k < nspan[j]; k++)
      {
        /* A crossing is dated from its parameter, so two regions meeting at
         * an edge the path crosses at one parameter state the same instant */
        TimestampTz t1 = tgeogpointsegm_timestamp_at_param(inst1, inst2,
          ti[k]);
        TimestampTz t2 = tgeogpointsegm_timestamp_at_param(inst1, inst2,
          to[k]);
        bool lower_inc = (t1 == inst1->t && i == 1) ?
          seq->period.lower_inc : true;
        bool upper_inc = (t2 == inst2->t) ?
          (last ? seq->period.upper_inc : false) : true;
        if (t1 == t2)
        {
          if (! lower_inc || ! upper_inc)
            continue;        /* the path holds the region for no time at all */
          upper_inc = true;
        }
        span_set(TimestampTzGetDatum(t1), TimestampTzGetDatum(t2), lower_inc,
          upper_inc, T_TIMESTAMPTZ, T_TSTZSPAN, &pieces[(*npieces)++]);
      }
    }
    int n = tgeogpointsegm_geog_boundary(inst1, inst2, q1, q2, &arc, polys,
      covers, npolys, tin, tout, nspan, bound, *nbound);
    if (n < 0)
      ok = false;
    else
      *nbound = n;
    inst1 = inst2;
  }
  pfree(tin); pfree(tout); pfree(nspan);
  /* A bound the sequence excludes may be an instant of another sequence at
   * another position */
  *npieces = spanarr_clip(pieces, npieces0, *npieces, &seq->period);
  *nbound = spanarr_clip(bound, nbound0, *nbound, &seq->period);
  return ok;
}

/**
 * @brief Return true where the boxes of two geodetic values prove that no
 * position of the one is a position of the other
 * @details The bounds are degrees, and a position may be stated by more than
 * one longitude: a pole by every one, and the meridian at 180 degrees by -180
 * too. Two boxes apart in longitude hold a common position where both reach
 * one pole, or where one reaches -180 and the other 180
 * @param[in] box1,box2 Boxes, geodetic
 */
bool
geog_stboxes_apart(const STBox *box1, const STBox *box2)
{
  assert(box1); assert(box2);
  if (overlaps_stbox_stbox(box1, box2))
    return false;
  if (box1->ymax < box2->ymin || box2->ymax < box1->ymin)
    return true;
  return ! ((box1->ymax >= 90.0 && box2->ymax >= 90.0) ||
    (box1->ymin <= -90.0 && box2->ymin <= -90.0) ||
    (box1->xmin <= -180.0 && box2->xmax >= 180.0) ||
    (box2->xmin <= -180.0 && box1->xmax >= 180.0));
}

/**
 * @brief Return in @p result the periods at which a polygonal geography
 * covers, contains or touches a temporal geodetic point, NULL where there is
 * none, exactly on the degrees of its positions
 * @details The point is covered where it lies in the geography, its boundary
 * included, touched where it lies on the boundary, and contained where it is
 * covered and not on the boundary. A linear segment lies inside a polygon
 * between the parameters at which it enters and leaves it, and on its
 * boundary at the instants #tgeogpointsegm_geog_boundary states, both dated
 * as #tgeogpointsegm_timestamp_at_param dates a parameter
 * (#tgeogpointseq_geog_spans), so that one crossing states one instant in
 * the covers, the contains and the touches. The ever and always relationships
 * read these periods; the temporal ones and the restriction read those of
 * #tgeogpoint_geog_rel_periods, which hold whole microseconds alone. The point
 * is covered on the union of the two: a piece of a path read halfway along it
 * misses a boundary it meets only at an end, at a vertex it grazes, or along
 * an edge it runs on, whose position the half way rounds to either side.
 *
 * A region on the sphere is bounded by great-circle edges, which only a
 * polygonal geography states; a point lies on any other geography only where
 * it travels along it, a meeting refused here, and a temporal geography that
 * is not a point is refused as its restriction is
 * @param[in] temp Temporal geodetic value
 * @param[in] gs Geography, not empty
 * @param[in] rel Relationship: #COVERS, #CONTAINS or #TOUCHES
 * @param[out] result Periods
 * @pre The arguments have the same SRID
 * @errval false
 */
bool
tgeogpoint_geog_periods(const Temporal *temp, const GSERIALIZED *gs,
  spatialRel rel, SpanSet **result)
{
  assert(temp); assert(gs); assert(MEOS_FLAGS_GET_GEODETIC(temp->flags));
  assert(rel == COVERS || rel == CONTAINS || rel == TOUCHES);
  *result = NULL;
  /* The body of a temporal geography covers a region of the sphere bounded
   * by great-circle edges of its own, as its restriction states */
  if (! tpoint_type(temp->temptype))
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Whether a geography %s a %s is not provided: the region they share is "
      "bounded where great-circle arcs meet, which MEOS does not decide",
      rel == COVERS ? "covers" : (rel == CONTAINS ? "contains" : "touches"),
      meostype_name(temp->temptype));
    return false;
  }
  uint32_t gstype = gserialized_get_type(gs);
  if (gstype != POLYGONTYPE && gstype != MULTIPOLYGONTYPE)
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Restriction of a temporal geodetic point to a geography of type %s is "
      "not provided: the point lies on it only where it travels along it, a "
      "meeting of a moving position that MEOS decides only where its inputs "
      "prove it", geo_typename((int) gstype));
    return false;
  }

  /* Bounding box test */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  if (! geo_set_stbox(gs, &box2))
    return false;
  if (geog_stboxes_apart(&box1, &box2))
    return true;

  LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
  if (! lwgeom)
    return false;
  int npolys, nvertices = 0;
  LWPOLY **polys = geog_polys(lwgeom, &npolys);
  GeogPolyCover **covers = palloc(sizeof(GeogPolyCover *) * (size_t) npolys);
  for (int i = 0; i < npolys; i++)
  {
    covers[i] = (polys[i] && ! lwgeom_is_empty((LWGEOM *) polys[i])) ?
      geog_poly_cover_make(polys[i]) : NULL;
    if (! covers[i])
    {
      polys[i] = NULL;
      continue;
    }
    for (uint32_t r = 0; r < polys[i]->nrings; r++)
      nvertices += (int) polys[i]->rings[r]->npoints;
  }

  /* A segment states up to GEOG_MAX_SPANS pieces per polygon; for its
   * boundary, two instants for each of them, and for its ends and each
   * vertex an instant and a run along an edge */
  int ninsts = temporal_num_instants(temp) + 1;
  int maxpieces = ninsts * (GEOG_MAX_SPANS * npolys + 2);
  int maxbound = ninsts * (2 * GEOG_MAX_SPANS * npolys + 2 * nvertices + 4);
  Span *pieces = palloc(sizeof(Span) * (size_t) maxpieces);
  Span *bound = palloc(sizeof(Span) * (size_t) maxbound);
  int npieces = 0, nbound = 0;
  bool ok = true;
  if (temp->subtype == TINSTANT)
  {
    const TInstant *inst = (const TInstant *) temp;
    const POINT2D *q = tpointinst_point2d(inst);
    int loc = geog_polys_locate_lonlat(covers, npolys, q->x, q->y);
    if (loc == INT_MAX)
      ok = false;
    else
      geog_loc_append_spans(loc, inst->t, inst->t, true, true, pieces,
        &npieces, bound, &nbound);
  }
  else
  {
    const TSequenceSet *ss = (temp->subtype == TSEQUENCESET) ?
      (const TSequenceSet *) temp : NULL;
    int nseqs = ss ? ss->count : 1;
    for (int i = 0; i < nseqs && ok; i++)
      ok = tgeogpointseq_geog_spans(ss ? TSEQUENCESET_SEQ_N(ss, i) :
        (const TSequence *) temp, polys, npolys, covers, pieces, &npieces,
        bound, &nbound);
  }
  for (int i = 0; i < npolys; i++)
    geog_poly_cover_free(covers[i]);
  pfree(covers);
  pfree(polys);
  lwgeom_free(lwgeom);
  if (! ok)
  {
    pfree(pieces); pfree(bound);
    return false;
  }

  SpanSet *boundary = NULL;
  if (nbound > 0)
  {
    boundary = spanset_make_free(bound, nbound, NORMALIZE, ORDER);
  }
  else
    pfree(bound);
  if (rel == TOUCHES)
  {
    pfree(pieces);
    *result = boundary;
    return true;
  }
  SpanSet *inside = npieces > 0 ?
    spanset_make_free(pieces, npieces, NORMALIZE, ORDER) : NULL;
  if (npieces == 0)
    pfree(pieces);
  SpanSet *covered;
  if (inside && boundary)
  {
    covered = union_spanset_spanset(inside, boundary);
    pfree(inside);
  }
  else
    covered = inside ? inside : (boundary ? spanset_copy(boundary) : NULL);
  if (rel == CONTAINS && covered && boundary)
  {
    *result = minus_spanset_spanset(covered, boundary);
    pfree(covered);
  }
  else
    *result = covered;
  if (boundary)
    pfree(boundary);
  return true;
}

/**
 * @brief Return a temporal geodetic point restricted to (the complement of) a
 * geography
 * @details The periods the value holds the region state the restriction whole
 * (#tgeogpoint_geog_rel_periods): the `at` restriction keeps them and the
 * `minus` restriction keeps the rest, so the two partition the time domain by
 * construction. The value returns the dimensions the path does not state,
 * exactly as the restriction to a box does.
 * @param[in] temp Temporal geodetic point
 * @param[in] gs Geography
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @pre The arguments have the same SRID and the geography is not empty
 */
static Temporal *
tpoint_geog_restrict_geom(const Temporal *temp, const GSERIALIZED *gs,
  bool atfunc)
{
  SpanSet *covered;
  if (! tgeogpoint_geog_rel_periods(temp, gs, COVERS, &covered))
    return NULL;
  if (! covered)
    return atfunc ? NULL : temporal_copy(temp);
  Temporal *result = temporal_restrict_tstzspanset(temp, covered,
    atfunc ? REST_AT : REST_MINUS);
  pfree(covered);
  return result;
}

/**
 * @brief Return a temporal point sequence with linear interpolation
 * restricted to a geometry
 * @details The computation is based on the native intersection
 * #geom_intersection2d of the trajectory and the geometry, which is computed
 * on the plane. The geometry must be in 2D. The Z values of the temporal point
 * are dropped before computing the intersection, since the intersection reads
 * the Z values of its answer back from its operands (#geo_overlay_lifted).
 * After this computation, the Z values are recovered by restricting the
 * original sequence to the time span of the 2D result.
 * @pre The arguments have the same SRID, the geometry is 2D and is not empty.
 * This is verified in #tgeo_restrict_geom
 */
static TSequenceSet *
tpointseq_linear_at_geom(const TSequence *seq, const GSERIALIZED *gs)
{
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags)); assert(seq->count > 1);

  /* Bounding box test */
  STBox box1, box2;
  tspatialseq_set_stbox(seq, &box1);
  /* Non-empty geometries have a bounding box */
  if (! geo_set_stbox(gs, &box2))
    return NULL;
  if (! overlaps_stbox_stbox(&box1, &box2))
    return NULL;

  /* A (multi)polygon is clipped natively, as #tgeo_restrict_geom clips every
   * geometry the clip engine covers */
  uint32_t gs_type = gserialized_get_type(gs);
  if (seq->temptype == T_TGEOMPOINT && ! MEOS_FLAGS_GET_GEODETIC(seq->flags) &&
      (gs_type == POLYGONTYPE || gs_type == MULTIPOLYGONTYPE))
    return (TSequenceSet *) tpoint_linear_inter_geom((Temporal *) seq, gs,
      true);

  /* Convert the point to 2D before computing the restriction to geometry */
  bool hasz = MEOS_FLAGS_GET_Z(seq->flags);
  TSequence *seq2d = hasz ?
    (TSequence *) tpoint_force2d((Temporal *) seq) : (TSequence *) seq;

  /* Split the temporal point in an array of non self-intersecting fragments
   * to be able to recover the time dimension after obtaining the spatial
   * intersection */
  int nsimple;
  TSequence **simpleseqs = tpointseq_make_simple(seq2d, &nsimple);
  Span *allperiods = NULL; /* make compiler quiet */
  int totalpers = 0;
  GSERIALIZED *traj, *inter;

  if (nsimple == 1)
  {
    /* Particular case when the input sequence is simple */
    pfree_array((void **) simpleseqs, nsimple);
    traj = tpointseq_linear_trajectory(seq2d, UNARY_UNION_NO);
    inter = geom_intersection2d(traj, gs);
    if (! gserialized_is_empty(inter))
      allperiods = tpointseq_interperiods(seq2d, inter, &totalpers);
    pfree(inter); pfree(traj);
    if (totalpers == 0)
    {
      if (hasz)
        pfree(seq2d);
      return NULL;
    }
  }
  else
  {
    /* General case */
    if (hasz)
      pfree(seq2d);
    Span **periods = palloc(sizeof(Span *) * nsimple);
    int *npers = palloc0(sizeof(int) * nsimple);
    /* Loop for every simple fragment of the sequence */
    for (int i = 0; i < nsimple; i++)
    {
      traj = tpointseq_linear_trajectory(simpleseqs[i], UNARY_UNION_NO);
      inter = geom_intersection2d(traj, gs);
      if (! gserialized_is_empty(inter))
      {
        periods[i] = tpointseq_interperiods(simpleseqs[i], inter, &npers[i]);
        totalpers += npers[i];
      }
      pfree(inter); pfree(traj);
    }
    pfree_array((void **) simpleseqs, nsimple);
    if (totalpers == 0)
    {
      pfree(periods); pfree(npers);
      return NULL;
    }

    /* Assemble the periods into a single array */
    allperiods = palloc(sizeof(Span) * totalpers);
    int k = 0;
    for (int i = 0; i < nsimple; i++)
    {
      for (int j = 0; j < npers[i]; j++)
        allperiods[k++] = periods[i][j];
      if (npers[i] != 0)
        pfree(periods[i]);
    }
    pfree(periods); pfree(npers);
    /* It is necessary to sort the periods */
    spanarr_sort(allperiods, totalpers);
  }
  /* Compute the periodset */
  assert(totalpers > 0);
  SpanSet *ss = spanset_make_free(allperiods, totalpers, NORMALIZE, ORDER);
  /* Recover the Z values from the original sequence */
  TSequenceSet *result = tcontseq_restrict_tstzspanset(seq, ss, REST_AT);
  pfree(ss);
  return result;
}

/**
 * @brief Return a temporal point sequence with linear interpolation
 * restricted to (the complement of) a geometry
 * @details The function first filters the temporal point wrt the time
 * dimension to reduce the number of instants before computing the restriction
 * to the geometry, which is an expensive operation. Notice that we need to
 * filter wrt the Z dimension after that since while doing this, the subtype of
 * the temporal point may change from a sequence to a sequence set.
 * @param[in] seq Temporal point
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 * @note The function computes the "at" restriction on all dimensions. Then,
 * for the "minus" restriction, it computes the complement of the "at"
 * restriction with respect to the time dimension.
 * @pre Instantaneous sequences have been managed in the calling function
 */
TSequenceSet *
tpointseq_linear_restrict_geom(const TSequence *seq, const GSERIALIZED *gs,
  bool atfunc)
{
  VALIDATE_TPOINT(seq, NULL); VALIDATE_NOT_NULL(gs, NULL); 
  assert(MEOS_FLAGS_LINEAR_INTERP(seq->flags));
  assert(seq->count > 1);

  /* Compute atGeometry for the sequence */
  TSequenceSet *result_at = tpointseq_linear_at_geom(seq, gs);

  /* If "at" restriction, return */
  if (atfunc)
    return result_at;

  /* If "minus" restriction, compute the complement wrt time */
  if (! result_at)
    return tsequence_as_tsequenceset(seq);

  SpanSet *ss = tsequenceset_time(result_at);
  TSequenceSet *result = tcontseq_restrict_tstzspanset(seq, ss, atfunc);
  pfree(ss); pfree(result_at);
  return result;
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo sequence restricted to (the complement of) a
 * geometry
 * @param[in] seq Temporal geo
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tgeoseq_restrict_geom(const TSequence *seq, const GSERIALIZED *gs,
  bool atfunc)
{
  assert(seq); assert(gs); assert(tgeo_type_all(seq->temptype));
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    TInstant *res = tgeoinst_restrict_geom_iter(TSEQUENCE_INST_N(seq, 0), gs,
      atfunc);
    if (! res)
      return NULL;
    if (tpoint_type(seq->temptype))
      return (interp == DISCRETE) ? (Temporal *) tsequence_copy(seq) :
          (Temporal *) tsequence_as_tsequenceset(seq);
    else
    {
      TSequence *res1 = tinstant_as_tsequence(res, interp);
      TSequenceSet *result = tsequence_as_tsequenceset(res1);
      pfree(res); pfree(res1);
      return (Temporal *) result;
    }
  }

  /* General case */
  if (interp == DISCRETE)
    return (Temporal *) tgeoseq_disc_restrict_geom((TSequence *) seq, gs,
      atfunc);
  else if (interp == STEP)
    return (Temporal *) tgeoseq_step_restrict_geom((TSequence *) seq, gs,
      atfunc);
  else /* interp == LINEAR */
    return (Temporal *) tpointseq_linear_restrict_geom((TSequence *) seq, gs,
      atfunc);
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo sequence set restricted to (the complement
 * of) a geometry
 * @param[in] ss Temporal geo
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
TSequenceSet *
tgeoseqset_restrict_geom(const TSequenceSet *ss, const GSERIALIZED *gs,
  bool atfunc)
{
  assert(ss); assert(gs); assert(tgeo_type_all(ss->temptype));

  /* Singleton sequence set */
  if (ss->count == 1)
    /* We can safely cast since the composing sequences are continuous */
    return (TSequenceSet *) tgeoseq_restrict_geom(TSEQUENCESET_SEQ_N(ss, 0), 
      gs, atfunc);

  /* General case */
  STBox box2;
  /* Non-empty geometries have a bounding box */
  if (! geo_set_stbox(gs, &box2))
    return NULL;

  /* Initialize to 0 due to the bounding box test below */
  TSequenceSet **seqsets = palloc0(sizeof(TSequenceSet *) * ss->count);
  int totalseqs = 0;
  for (int i = 0; i < ss->count; i++)
  {
    /* Bounding box test */
    const TSequence *seq = TSEQUENCESET_SEQ_N(ss, i);
    STBox box1;
    tspatialseq_set_stbox(seq, &box1);
    if (atfunc && ! overlaps_stbox_stbox(&box1, &box2))
      continue;
    else
    {
      /* We can safely cast since the composing sequences are continuous */
      seqsets[i] = (TSequenceSet *) tgeoseq_restrict_geom(seq, gs, atfunc);
      if (seqsets[i])
        totalseqs += seqsets[i]->count;
    }
  }
  TSequenceSet *result = NULL;
  /* Assemble the sequences from all the sequence sets */
  if (totalseqs > 0)
    result = tseqsetarr_to_tseqset(seqsets, ss->count, totalseqs);
  pfree_array((void **) seqsets, ss->count);
  return result;
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal geo restricted to (the complement of) a geometry
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tgeo_restrict_geom(const Temporal *temp, const GSERIALIZED *gs,
  bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TGEO(temp, NULL); VALIDATE_NOT_NULL(gs, NULL); 
  /* Ensure the validity of the arguments */
  if (! ensure_same_srid(tspatial_srid(temp), gserialized_get_srid(gs)) ||
      /* Generic 3D geometries cannot be restricted to a geometry */
      (tgeo_type(temp->temptype) &&
       ! ensure_has_not_Z(temp->temptype, temp->flags)))
    return NULL;

  /* A geometry with Z is read on the dimensions the value has, as the
   * relationships read it (#tgeo_different_dimensions): in two dimensions by
   * a value without Z, which keeps its own dimensions as
   * #trgeometry_restrict_geom keeps them, and in three dimensions by a
   * point with Z held at each instant, which the exact 3D intersects tells to
   * meet the geometry or not (#tpointinst_restrict_geom_iter); the path of a
   * point with Z in linear interpolation crosses the faces of the geometry at
   * instants no kernel dates, and a geography is not read in three
   * dimensions. No value has an M, so that of the geometry is not read */
  bool readz = FLAGS_GET_Z(gs->gflags) && MEOS_FLAGS_GET_Z(temp->flags);
  if (readz != (bool) FLAGS_GET_Z(gs->gflags) || FLAGS_GET_M(gs->gflags))
  {
    GSERIALIZED *read = readz ? geo_drop_measure_intl(gs) :
      geo_force2d_intl(gs);
    if (! read)
      return NULL;
    Temporal *result = tgeo_restrict_geom(temp, read, atfunc);
    pfree(read);
    return result;
  }
  if (readz && MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      ! ensure_has_not_Z_geo(gs))
    return NULL;

  /* Empty geometry, which no value meets in any dimension */
  if (gserialized_is_empty(gs))
    return atfunc ? NULL : temporal_copy(temp);

  if (FLAGS_GET_Z(gs->gflags) && temp->subtype != TINSTANT &&
      MEOS_FLAGS_LINEAR_INTERP(temp->flags))
  {
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Restriction of a %s with Z in linear interpolation to a geometry "
      "with Z is not implemented", meostype_name(temp->temptype));
    return NULL;
  }

  /* A geodetic point travels the great circle between two positions and a
   * geography is bounded by great-circle edges, neither of which a clip of
   * straight lines in longitude and latitude follows */
  if (MEOS_FLAGS_GET_GEODETIC(temp->flags))
  {
    if (tpoint_type(temp->temptype))
      return tpoint_geog_restrict_geom(temp, gs, atfunc);
    /* The body of a temporal geography covers a region of the sphere bounded
     * by great-circle edges of its own, and the region two such bodies share
     * is no path that a parameter dates */
    meos_error(ERROR, MEOS_ERR_FEATURE_NOT_SUPPORTED,
      "Restriction of a %s to a geography is not provided: the region it "
      "shares with the geography is bounded where great-circle arcs meet, "
      "which MEOS does not decide", meostype_name(temp->temptype));
    return NULL;
  }

  /* Bounding box test */
  STBox box1, box2;
  tspatial_set_stbox(temp, &box1);
  /* Non-empty geometries have a bounding box */
  if (! geo_set_stbox(gs, &box2))
    return NULL;
  if (! overlaps_stbox_stbox(&box1, &box2))
    return atfunc ? NULL : temporal_copy(temp);

  /* Native fast path for a temporal geometry point with linear interpolation
   * over a geometry the clip engine supports, avoiding the intersection of the
   * trajectory with the geometry (#geom_intersection2d) done by the general
   * path below. Instantaneous values, step/discrete interpolation,
   * geodetic points, non-point temporal geos, and geometries with types the
   * clip does not handle fall through to the general path below. */
  if (temp->temptype == T_TGEOMPOINT && temp->subtype != TINSTANT &&
      ! MEOS_FLAGS_GET_GEODETIC(temp->flags) &&
      MEOS_FLAGS_GET_INTERP(temp->flags) == LINEAR)
  {
    LWGEOM *lwgeom = lwgeom_from_gserialized(gs);
    if (! lwgeom)
      return NULL;
    bool supported = geom_meos_coverage(lwgeom) == 1;
    lwgeom_free(lwgeom);
    if (supported)
      return tpoint_linear_restrict_geom(temp, gs, atfunc);
  }

  /* Restrict to atStbox prior to do atGeom to improve efficiency */
  interpType interp = MEOS_FLAGS_GET_INTERP(temp->flags);
  Temporal *temp1;
  if (interp == LINEAR && atfunc)
  {
    temp1 = tpoint_at_stbox_segm(temp, &box2, BORDER_INC);
    /* This is not redundant with the bounding box check above */
    if (! temp1)
      return NULL;
  }
  else
    temp1 = (Temporal *) temp;

  Temporal *result;
  assert(temptype_subtype(temp1->subtype));
  switch (temp1->subtype)
  {
    case TINSTANT:
      return (Temporal *) tgeoinst_restrict_geom((TInstant *) temp1, gs,
        atfunc);
      break;
    case TSEQUENCE:
      result = tgeoseq_restrict_geom((TSequence *) temp1, gs, atfunc);
      break;
    default: /* TSEQUENCESET */
      result = (Temporal *) tgeoseqset_restrict_geom((TSequenceSet *) temp1,
         gs, atfunc);
  }
  if (interp == LINEAR && atfunc)
    pfree(temp1);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal geo restricted to a geometry
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tgeo_at_geom()
 */
Temporal *
tgeo_at_geom(const Temporal *temp, const GSERIALIZED *gs)
{
  return tgeo_restrict_geom(temp, gs, REST_AT);
}

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal geo restricted to the complement of a geometry
 * @param[in] temp Temporal geo
 * @param[in] gs Geometry
 * @csqlfn #Tgeo_minus_geom()
 */
Temporal *
tgeo_minus_geom(const Temporal *temp, const GSERIALIZED *gs)
{
  return tgeo_restrict_geom(temp, gs, REST_MINUS);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal point restricted to (the complement of) an
 * elevation span
 * @details The elevation is the Z coordinate of a point, read through
 * #tpoint_get_coord, so a temporal geometry whose values are not points is
 * refused
 * @param[in] temp Temporal point
 * @param[in] s Elevation span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tgeo_restrict_elevation(const Temporal *temp, const Span *s, bool atfunc)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TPOINT(temp, NULL); VALIDATE_NOT_NULL(s, NULL);
  if (! ensure_has_Z(temp->temptype, temp->flags))
    return NULL;
  return tgeo_restrict_elevation_intl(temp, s, atfunc);
}

/**
 * @ingroup meos_internal_geo_restrict
 * @brief Return a temporal point restricted to (the complement of) an
 * elevation span, for a caller that has validated its arguments
 * @details The internal twin of #tgeo_restrict_elevation, as
 * #rtree_search_intl is of #rtree_search: it asserts the conditions the
 * validating entry tests, for a temporal point the caller derived itself, such
 * as the positions of a temporal pose
 * @param[in] temp Temporal point with Z
 * @param[in] s Elevation span
 * @param[in] atfunc True if the restriction is `at`, false for `minus`
 */
Temporal *
tgeo_restrict_elevation_intl(const Temporal *temp, const Span *s, bool atfunc)
{
  assert(temp); assert(s); assert(tpoint_type(temp->temptype));
  assert(MEOS_FLAGS_GET_Z(temp->flags));

  /* Bounding box test */
  STBox box;
  tspatial_set_stbox(temp, &box);
  /* Non-empty geometries have a bounding box */
  Span s1;
  span_set(Float8GetDatum(box.zmin), Float8GetDatum(box.zmax), true, true,
    T_FLOAT8, T_FLOATSPAN, &s1);
  if (! overlaps_span_span(&s1, s))
    return atfunc ? NULL : temporal_copy(temp);

  /* Get the Z coordinate as a temporal float, project the temporal float to
     the span, and project the temporal geometry */
  Temporal *temp1 = tpoint_get_coord(temp, 2);
  Temporal *temp2 = tnumber_restrict_span(temp1, s, atfunc);
  Temporal *result = NULL;
  if (temp2)
  {
    SpanSet *ss = temporal_time(temp2);
    result = temporal_restrict_tstzspanset(temp, ss, REST_AT);
    pfree(ss); pfree(temp2);
  }
  /* Clean out and return */
  pfree(temp1);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal point restricted to an elevation span
 * @param[in] temp Temporal point
 * @param[in] s Elevation span
 * @csqlfn #Tgeo_at_elevation()
 */
Temporal *
tpoint_at_elevation(const Temporal *temp, const Span *s)
{
  return tgeo_restrict_elevation(temp, s, REST_AT);
}

/**
 * @ingroup meos_geo_restrict
 * @brief Return a temporal point restricted to the complement of an elevation
 * span
 * @param[in] temp Temporal point
 * @param[in] s Elevation span
 * @csqlfn #Tgeo_minus_elevation()
 */
Temporal *
tpoint_minus_elevation(const Temporal *temp, const Span *s)
{
  return tgeo_restrict_elevation(temp, s, REST_MINUS);
}

/*****************************************************************************/
