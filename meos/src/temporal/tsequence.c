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
 * @brief General functions for temporal sequences
 */

#include "temporal/tsequence.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <varatt.h>
#include <utils/float.h>
#include <utils/timestamp.h>
#include <common/hashfn.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/tpc_boxops.h"
#endif
#include "temporal/doublen.h"
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/spanset.h"
#include "temporal/temporal.h"
#include "temporal/tinstant.h"
#include "temporal/tsequenceset.h"
#include "temporal/temporal_boxops.h"
#include "temporal/temporal_restrict.h"
#include "temporal/type_util.h"
#include "temporal/type_parser.h"
#include "geo/geo_funcs.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/tspatial_parser.h"
#if CBUFFER
  #include "cbuffer/cbuffer.h"
  #include "cbuffer/tcbuffer.h"
#endif
#if NPOINT
  #include "npoint/tnpoint.h"
  #include "npoint/tnpoint_spatialfuncs.h"
#endif
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/pcpoint.h"
#endif
#if POSE
  #include <meos_pose.h>
  #include "pose/pose.h"
  #include "pose/posechain.h"
  #include "pose/tpose.h"
  #include "pose/tpose_spatialfuncs.h"
  #include "pose/tposechain.h"
#endif
#if RGEO
  #include "rgeo/trgeo.h"
  #include "rgeo/trgeo_inst.h"
  #include "rgeo/trgeo_seq.h"
#endif

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/*****************************************************************************
 * Collinear functions
 * Are the three values collinear?
 * These functions suppose that the segments are not constant.
 *****************************************************************************/

/**
 * @brief Split a duration into two doubles whose sum is the duration exactly
 * @details The nearest double to a duration of 2^53 microseconds or more,
 * some 285 years, drops its last bits, which the second double carries. The
 * nearest double to a duration below 2^63 is at most 2^63, and its difference
 * with the duration is computed without overflow
 */
static inline void
duration_split(TimestampTz duration, double *hi, double *lo)
{
  *hi = (double) duration;
  *lo = (*hi >= 0x1p63) ? (double) ((duration - PG_INT64_MAX) - 1) :
    (double) (duration - (int64) *hi);
  return;
}

/**
 * @brief Return true if the value at the middle timestamp lies on the line
 * through the other two, decided exactly
 * @details The three values are collinear exactly where the cross product
 * `(t2 - t1) * (x3 - x1) - (x2 - x1) * (t3 - t1)` is zero. Its operands are
 * input values, so it has one answer, which #cross_product_sign gives: its
 * filter decides where the double evaluation carries the sign, and the sign
 * is decided exactly elsewhere, so a zero is an exact zero. Exact
 * collinearity is transitive, which makes the normalization of a sequence
 * its own fixed point. Each duration enters as two doubles whose sum is the
 * duration exactly (#duration_split), and values so large that the product
 * of their difference and a duration would overflow are scaled by a power of
 * two, which leaves the sign unchanged. Values that are not all finite are
 * collinear only where they are equal.
 * @param[in] x1,x2,x3 Values
 * @param[in] t1,t2,t3 Timestamps of the values, in increasing order
 * @note Exact where no product of a difference of the values and a duration
 * underflows
 */
bool
float_collinear(double x1, double x2, double x3, TimestampTz t1,
  TimestampTz t2, TimestampTz t3)
{
  if (! isfinite(x1) || ! isfinite(x2) || ! isfinite(x3))
    return (x1 == x2 && x2 == x3);
  /* A duration is below 2^63 and the difference of two values below 2^959
   * is below 2^960, so their product does not overflow */
  if (Max(fabs(x1), Max(fabs(x2), fabs(x3))) > 0x1p958)
  {
    x1 = ldexp(x1, -128);
    x2 = ldexp(x2, -128);
    x3 = ldexp(x3, -128);
  }
  double hi2, lo2, hi3, lo3;
  duration_split(t2 - t1, &hi2, &lo2);
  duration_split(t3 - t1, &hi3, &lo3);
  return (cross_product_sign(- lo2, x1, hi2, x2, - lo3, x1, hi3, x3) == 0);
}

/*****************************************************************************/

/**
 * @brief Return true if the three values are collinear
 * @param[in] value1,value2,value3 Input values
 * @param[in] basetype Type of the values
 * @param[in] t1,t2,t3 Input timestamps
 */
static bool
datum_collinear(Datum value1, Datum value2, Datum value3, MeosType basetype,
  TimestampTz t1, TimestampTz t2, TimestampTz t3)
{
  switch (basetype)
  {
    case T_FLOAT8:
      return float_collinear(DatumGetFloat8(value1), DatumGetFloat8(value2),
        DatumGetFloat8(value3), t1, t2, t3);
    case T_DOUBLE2:
      return double2_collinear(DatumGetDouble2P(value1),
        DatumGetDouble2P(value2), DatumGetDouble2P(value3),
        t1, t2, t3);
    /* The members of #geo_basetype */
    case T_GEOMETRY:
    case T_GEOGRAPHY:
    {
      GSERIALIZED *gs = (GSERIALIZED *)DatumGetPointer(value1);
      bool hasz = (bool) FLAGS_GET_Z(gs->gflags);
      bool geodetic = (bool) FLAGS_GET_GEODETIC(gs->gflags);
      return geopoint_collinear(value1, value2, value3, t1, t2, t3, hasz,
        geodetic);
    }
    case T_DOUBLE3:
      return double3_collinear(DatumGetDouble3P(value1),
        DatumGetDouble3P(value2), DatumGetDouble3P(value3),
        t1, t2, t3);
    case T_DOUBLE4:
      return double4_collinear(DatumGetDouble4P(value1),
        DatumGetDouble4P(value2), DatumGetDouble4P(value3),
        t1, t2, t3);
#if CBUFFER
    case T_CBUFFER:
      return cbuffer_collinear(DatumGetCbufferP(value1),
        DatumGetCbufferP(value2), DatumGetCbufferP(value3),
        t1, t2, t3);
#endif
#if NPOINT
    case T_NPOINT:
      return npoint_collinear(DatumGetNpointP(value1), DatumGetNpointP(value2),
        DatumGetNpointP(value3), t1, t2, t3);
#endif
#if POINTCLOUD
    case T_PCPOINT:
      return pcpoint_collinear(DatumGetPcpointP(value1),
        DatumGetPcpointP(value2), DatumGetPcpointP(value3), t1, t2, t3);
#endif
#if POSE
    case T_POSE:
      return pose_collinear(DatumGetPoseP(value1), DatumGetPoseP(value2),
        DatumGetPoseP(value3), t1, t2, t3);
    case T_POSECHAIN:
      return posechain_collinear(DatumGetPoseChainP(value1),
        DatumGetPoseChainP(value2), DatumGetPoseChainP(value3),
        t1, t2, t3);
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown collinear function for type: %s", meostype_name(basetype));
      return false;
  }
}

/*****************************************************************************
 * Locate functions
 *****************************************************************************/

/**
 * @brief Return a float in (0,1) if a float segment intersects a float with
 * respect to an epsilon value
 * @details The function returns -1.0 if the value is not located in the
 * segment or if it is approximately equal to the start or the end value.
 * @param[in] start,end Values defining the segment
 * @param[in] value Value to locate
 * @return The function returns -1.0 if the value is approximately equal to the
 * start or the end value
 * @note The function is used in the lifting infrastructure for
 * determining the crossings or the turning points after verifying that the
 * bounds of the segment are not equal to the value.
 */
long double
floatsegm_locate(double start, double end, double value)
{
  double min = Min(start, end);
  double max = Max(start, end);
  /* if value is to the left or to the right of the span */
  if (value <= min || value >= max)
    return -1.0;

  double span = (max - min);
  double partial = (value - min);
  long double fraction = start < end ? partial / span : 1 - partial / span;
  if (fraction <= MEOS_EPSILON || fraction >= (1.0 - MEOS_EPSILON))
    return -1.0;
  return fraction;
}

/**
 * @brief Return a float value in (0,1) if a segment of base values intersects
 * a base value, return -1.0 otherwise
 * @param[in] value1,value2 Values defining the segment
 * @param[in] value Value to locate
 * @param[in] basetype Type of the values
 * @return Return -1.0 if the value is not located in the segment or if the
 * value is equal to the first or the last value. The reason is that the
 * function is used in the lifting infrastructure for determining the crossings
 * after testing whether the bounds of the segments are equal to a value.
 */
long double
datumsegm_locate(Datum value1, Datum value2, Datum value, MeosType basetype)
{
  switch (basetype)
  {
    case T_FLOAT8:
      return floatsegm_locate(DatumGetFloat8(value1), DatumGetFloat8(value2),
        DatumGetFloat8(value));
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown locate function for type: %s", meostype_name(basetype));
      return -1.0;
  }
}

/*****************************************************************************
 * Exact crossings of float segments
 *
 * Two float segments over the same period of `d` microseconds, the first from
 * `start1` to `end1` and the second from `start2` to `end2`, differ at the
 * offset `x` from their start by the gap `x1(x) - x2(x)`, and
 * `d (x1(x) - x2(x)) = (start1 - start2)(d - x) + (end1 - end2) x`.
 * A segment against a value is the case `start2 = end2 = value`. The sign of
 * the gap is the sign of a cross product of the doubles, which
 * #cross_product_sign decides exactly, so whether the segments cross, on
 * which side of the crossing an instant lies, and which microsecond is the
 * nearest to the crossing are decided on the doubles, with no fraction formed
 * and no band.
 *****************************************************************************/

/**
 * @brief Return the sign of the gap of two float segments at an offset from
 * their start, exactly
 * @details The gap times the duration @p d at the offset `x = m + half` is
 * the cross product of `(d - x, end2 - end1)` and `(x, start1 - start2)`.
 * Each abscissa is an exact sum of two doubles (#int64_half_split), so the
 * vectors of #cross_product_sign are those of the doubles exactly and its
 * sign is the sign of the gap
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] d Duration of the segments in microseconds
 * @param[in] m,half Offset from the start in microseconds, @p half being 0 or
 * 1/2
 * @return 1, -1 or 0 where the first segment is above, below or on the second
 */
static int
floatsegm_gap_sign(double start1, double end1, double start2, double end2,
  int64 d, int64 m, double half)
{
  double ahi, alo, chi, clo;
  int64_half_split(d - m, - half, &ahi, &alo);
  int64_half_split(m, half, &chi, &clo);
  return cross_product_sign(- alo, end1, ahi, end2, - clo, start2, chi,
    start1);
}

/* The sign a search for the nearest crossing reads and what it keeps of it
 * (#linear_crossing_beyond) */
typedef struct
{
  LinearSignFn sign;   /**< Sign at an offset */
  const void *ctx;     /**< Operands of the sign */
  int sstart;          /**< Sign at the start */
  uint64 hikey;        /**< Last key read past the start sign */
  int hisign;          /**< Sign at that key */
} LinearCrossing;

/**
 * @brief Return 1 where a sign linear in the offset keeps its sign at the
 * start half a microsecond after the microsecond `key - 1`, 0 where it has
 * left it: the side #linear_crossing_nearest gives #monotone_search
 * @details The key 0 stands for the microsecond -1, before the crossing,
 * which lies past the start. The last key read past the start sign keeps
 * the sign there, which tells a tie
 */
static int
linear_crossing_beyond(uint64 key, void *arg)
{
  LinearCrossing *lc = (LinearCrossing *) arg;
  if (key == 0)
    return 1;
  int s = lc->sign(lc->ctx, (int64) key - 1, 0.5);
  if (lc->sstart * s > 0)
    return 1;
  lc->hikey = key;
  lc->hisign = s;
  return 0;
}

/**
 * @brief Return true if a function linear in the offset whose signs at the
 * bounds of a period are opposite crosses zero strictly inside it, and the
 * microsecond nearest to the crossing in the output argument
 * @details The crossing lies at the offset `x*` where @p sign changes. The
 * nearest microsecond is the least `m` at which the sign at `m + 1/2` has
 * left the sign at the start, so that `x*` lies in `(m - 1/2, m + 1/2]`, the
 * sign at `d + 1/2` being that at the end. Where the caller knows `x*`
 * within @p err of @p x, @p err below 1/2, `x*` lies in `(m - 1/2, m + 3/2)`
 * for `m` the integer part of @p x, and the one sign at `m + 1/2` tells `m`,
 * `m + 1` or a tie; otherwise the one search (#monotone_search) finds it
 * among the keys `m + 1` from the microsecond nearest to @p x, each step
 * reading one exact sign, so an estimate that is off costs time and never
 * the answer. A crossing exactly at `m + 1/2`, where the sign is 0, is a tie
 * between `m` and `m + 1`, which goes to the even timestamp: the parity is
 * that of `lower + m`, not of `m`, so that a crossing gets the same instant
 * whatever instant its period starts at. A nearest microsecond on a bound
 * means the crossing belongs to the bound
 * @param[in] sign,ctx Exact sign at an offset and its operands
 * @param[in] sstart,send Signs at the start and at the end, opposite
 * @param[in] x Offset of the crossing computed in doubles, the start of the
 * search, the middle of the period where it is not a number
 * @param[in] err Bound on the distance of @p x to the crossing, negative
 * where none is known
 * @param[in] lower,upper Timestamps defining the period
 * @param[out] t Microsecond nearest to the crossing, a bound where the
 * crossing belongs to it
 * @return False where the microsecond nearest to the crossing is a bound
 */
bool
linear_crossing_nearest(LinearSignFn sign, const void *ctx, int sstart,
  int send, double x, double err, TimestampTz lower, TimestampTz upper,
  TimestampTz *t)
{
  assert(sstart != 0); assert(sstart == - send);
  int64 d = upper - lower;
  int64 m;
  if (err >= 0.0 && err < 0.5 && x >= 0.0 && x < (double) d)
  {
    m = (int64) x;
    int s = sign(ctx, m, 0.5);
    if (s == 0)
      m += ((lower + m) & 1) ? 1 : 0;
    else if (sstart * s > 0)
      m++;
  }
  else
  {
    int64 est = d / 2;
    if (x > 0.0 && x < (double) d)
      est = llrint(x);
    LinearCrossing lc = {sign, ctx, sstart, (uint64) d + 1, send};
    uint64 key = 0;
    (void) monotone_search((uint64) est + 1, (uint64) d + 1,
      &linear_crossing_beyond, &lc, 0, &key);
    m = (int64) key - 1;
    /* A tie goes to the even timestamp */
    int shi = (key == lc.hikey) ? lc.hisign : send;
    if (shi == 0 && ((lower + m) & 1))
      m++;
  }
  /* A crossing whose nearest microsecond is a bound belongs to the bound,
   * which dates it */
  *t = lower + m;
  return (m > 0 && m < d);
}

/* The operands of the gap of two float segments (#floatsegm_gap_half) */
typedef struct
{
  double start1, end1, start2, end2;   /**< Values of the segments */
  int64 d;                             /**< Duration in microseconds */
} FloatsegmGap;

/**
 * @brief Return the sign of the gap of two float segments at an offset, the
 * sign #linear_crossing_nearest reads
 */
static int
floatsegm_gap_half(const void *ctx, int64 m, double half)
{
  const FloatsegmGap *g = (const FloatsegmGap *) ctx;
  return floatsegm_gap_sign(g->start1, g->end1, g->start2, g->end2, g->d, m,
    half);
}

/**
 * @brief Return true if two float segments whose gaps at the bounds have
 * opposite signs cross strictly inside their period, and the microsecond
 * nearest to the crossing in the output argument, searched with exact signs
 * @details #linear_crossing_nearest on the gap (#floatsegm_gap_sign), from
 * the offset of the fraction computed in long doubles. Kept out of line, as
 * #point_motion_dwithin_period_wide is, so that the frame of the search does
 * not enlarge every call the filter of #floatsegm_crossing answers
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] sstart,send Signs of the gap at the start and at the end
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the crossing, set where the segments
 * cross inside the period, a bound where the crossing belongs to it
 */
static pg_noinline bool
floatsegm_crossing_search(double start1, double end1, double start2,
  double end2, int sstart, int send, TimestampTz lower, TimestampTz upper,
  TimestampTz *t)
{
  int64 d = upper - lower;
  /* The estimate of the offset, the middle where the fraction cannot be
   * formed */
  long double gstart = (long double) start1 - start2;
  long double gend = (long double) end1 - end2;
  long double fraction = gstart / (gstart - gend);
  double x = (double) d / 2.0;
  if (fraction > 0.0 && fraction < 1.0)
    x = (double) (fraction * (long double) d);
  FloatsegmGap g = {start1, end1, start2, end2, d};
  return linear_crossing_nearest(&floatsegm_gap_half, &g, sstart, send, x,
    -1.0, lower, upper, t);
}

/**
 * @brief Return true if two float segments cross strictly inside their
 * period, and the microsecond nearest to the crossing in the output argument
 * @details The gap changes sign strictly inside the period where its signs
 * at the bounds, comparisons of the doubles, are opposite. A crossing that
 * #floatsegm_crossing_filter places strictly inside the window of one
 * interior microsecond is dated by it, any other one by the exact search of
 * #floatsegm_crossing_search
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the crossing, set where the segments
 * cross inside the period, a bound where the crossing belongs to it
 */
static inline bool
floatsegm_crossing(double start1, double end1, double start2, double end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  int sstart = (start1 > start2) - (start1 < start2);
  int send = (end1 > end2) - (end1 < end2);
  if (sstart == 0 || sstart != - send)
    return false;
  int64 m;
  if (floatsegm_crossing_filter(start1, end1, start2, end2, upper - lower,
      &m))
  {
    *t = lower + m;
    return true;
  }
  return floatsegm_crossing_search(start1, end1, start2, end2, sstart, send,
    lower, upper, t);
}

/**
 * @brief Return the exact sign of the gap between two float segments at a
 * timestamptz
 * @details The two-segment twin of #tfloatsegm_side
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[in] t Timestamp
 * @return 1, -1 or 0 where the first segment is above, below or on the second
 * at @p t
 * @pre The segments are synchronized and `lower <= t <= upper`
 */
int
tnumbersegm_side(double start1, double end1, double start2, double end2,
  TimestampTz lower, TimestampTz upper, TimestampTz t)
{
  assert(lower < upper); assert(lower <= t); assert(t <= upper);
  return floatsegm_gap_sign(start1, end1, start2, end2, upper - lower,
    t - lower, 0.0);
}

/**
 * @brief Return the exact sign of the difference between a float segment and
 * a value at a timestamptz
 * @details The sign is that of `x(t) - value` on the doubles, where the
 * segment runs from @p start at @p lower to @p end at @p upper, decided by
 * #cross_product_sign with no value interpolated at @p t, which
 * #tsegment_value_at_timestamptz would round
 * @param[in] start,end Values defining the segment
 * @param[in] value Value
 * @param[in] lower,upper Timestamps defining the segment
 * @param[in] t Timestamp
 * @return 1, -1 or 0 where the segment is above, below or at the value at
 * @p t
 * @pre `lower <= t <= upper`
 */
int
tfloatsegm_side(double start, double end, double value, TimestampTz lower,
  TimestampTz upper, TimestampTz t)
{
  return tnumbersegm_side(start, end, value, value, lower, upper, t);
}

/**
 * @brief Return true if two float segments cross strictly inside their
 * period, dated in the output argument by the microsecond nearest to the
 * crossing
 * @details The two-segment twin of #tfloatsegm_crossing. Segments equal at a
 * bound or parallel do not cross inside
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t Microsecond nearest to the crossing, a tie going to the even
 * timestamp, set where the segments cross inside the period, a bound where
 * the crossing belongs to it
 * @return False where the segments do not cross inside the period or where
 * the microsecond nearest to the crossing is a bound
 * @pre The segments are synchronized
 */
bool
tnumbersegm_crossing(double start1, double end1, double start2, double end2,
  TimestampTz lower, TimestampTz upper, TimestampTz *t)
{
  assert(lower < upper); assert(t);
  return floatsegm_crossing(start1, end1, start2, end2, lower, upper, t);
}

/**
 * @brief Return true if a float segment crosses a value strictly inside its
 * period, dated in the output argument by the microsecond nearest to the
 * crossing
 * @details The crossing exists where the value lies strictly between the
 * bound values, a comparison of the doubles. The microsecond `m` dating it is
 * the one whose window `(m - 1/2, m + 1/2]` holds the exact crossing,
 * confirmed by the exact signs of #tfloatsegm_side at the two ends of the
 * window, a tie going to the even timestamp `lower + m`
 * @param[in] start,end Values defining the segment
 * @param[in] value Value to locate
 * @param[in] lower,upper Timestamps defining the segment
 * @param[out] t Microsecond nearest to the crossing, a tie going to the even
 * timestamp, set where the value is strictly between the bound values, a
 * bound where the crossing belongs to it
 * @return False where the value is not strictly between the bound values or
 * where the microsecond nearest to the crossing is a bound
 */
bool
tfloatsegm_crossing(double start, double end, double value, TimestampTz lower,
  TimestampTz upper, TimestampTz *t)
{
  assert(lower < upper); assert(t);
  return floatsegm_crossing(start, end, value, value, lower, upper, t);
}

/*****************************************************************************
 * Interpolate functions
 *****************************************************************************/

/**
 * @brief Return a float interpolated from a float segment with respect to a
 * fraction of its total length
 * @param[in] start,end Values defining the segment
 * @param[in] ratio Value between 0 and 1 representing the fraction of the
 * total length of the segment where the value must be located
 * @note The difference of two finite doubles of opposite signs can exceed the
 * largest double while every value between them is finite, so such a segment
 * is interpolated as the weighted average of its ends, which never exceeds
 * them. The coordinates of #pointsegm_interpolate, #cbuffersegm_interpolate
 * and #double2segm_interpolate are interpolated by this function.
 */
double
floatsegm_interpolate(double start, double end, long double ratio)
{
  assert(ratio >= 0.0 && ratio <= 1.0);
  double delta = end - start;
  if (isfinite(delta))
    return start + (double) ((long double) delta * ratio);
  return (double) ((long double) start * (1.0L - ratio) +
    (long double) end * ratio);
}

/*****************************************************************************/

/**
 * @brief Return base value interpolated from a base segment with respect to
 * a fraction of its total length
 * @param[in] start,end Temporal instants defining the segment
 * @param[in] temptype Temporal type of the value
 * @param[in] ratio Float between 0 and 1 representing the fraction of the
 * total length of the segment where the interpolated buffer must be located
 * @note Return false if the value is equal to the first or the last instant.
 * The reason is that the function is used in the lifting infrastructure for
 * determining the crossings after testing whether the bounds of the segments
 * are equal to the given value.
 */
Datum
datumsegm_interpolate(Datum start, Datum end, MeosType temptype,
  long double ratio)
{
  switch (temptype)
  {
    case T_TFLOAT:
      return Float8GetDatum(floatsegm_interpolate(DatumGetFloat8(start),
        DatumGetFloat8(end), ratio));
    case T_TDOUBLE2:
      return PointerGetDatum(double2segm_interpolate(DatumGetDouble2P(start),
        DatumGetDouble2P(end), ratio));
    case T_TDOUBLE3:
      return PointerGetDatum(double3segm_interpolate(DatumGetDouble3P(start),
        DatumGetDouble3P(end), ratio));
    case T_TDOUBLE4:
      return PointerGetDatum(double4segm_interpolate(DatumGetDouble4P(start),
        DatumGetDouble4P(end), ratio));
    /* The members of #tpoint_type */
    case T_TGEOMPOINT:
    case T_TGEOGPOINT:
      return pointsegm_interpolate(start, end, ratio);
#if CBUFFER
    case T_TCBUFFER:
      return PointerGetDatum(cbuffersegm_interpolate(DatumGetCbufferP(start),
        DatumGetCbufferP(end), ratio));
#endif
#if NPOINT
    case T_TNPOINT:
      return PointerGetDatum(npointsegm_interpolate(DatumGetNpointP(start),
        DatumGetNpointP(end), ratio));
#endif
#if POINTCLOUD
    case T_TPCPOINT:
      return PointerGetDatum(pcpointsegm_interpolate(DatumGetPcpointP(start),
        DatumGetPcpointP(end), ratio));
#endif
#if POSE
    case T_TPOSECHAIN:
      return PointerGetDatum(posechainsegm_interpolate(
        DatumGetPoseChainP(start), DatumGetPoseChainP(end), ratio));
    /* Interpolating a segment is an operation of the base type, so every
     * temporal type whose base type is the pose reaches it, the rigid
     * geometry among them */
    case T_TPOSE:
    case T_TRGEOMETRY:
      return PointerGetDatum(posesegm_interpolate(DatumGetPoseP(start),
        DatumGetPoseP(end), (double) ratio));
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown interpolate function for type: %s",
        meostype_name(temptype));
      return PointerGetDatum(NULL);
  }
}

/*****************************************************************************
 * Normalization functions
 *****************************************************************************/

/**
 * @brief Test whether we can remove the middle instant among 3 consecutive
 * ones during normalization
 */
bool
tsequence_norm_test(Datum value1, Datum value2, Datum value3, MeosType basetype,
  interpType interp, TimestampTz t1, TimestampTz t2, TimestampTz t3)
{
  bool v1v2eq = datum_eq(value1, value2, basetype);
  bool v2v3eq = datum_eq(value2, value3, basetype);
  if (
    /* step sequences and 2 consecutive instants that have the same value
      ... 1@t1, 1@t2, 2@t3, ... -> ... 1@t1, 2@t3, ...
    */
    (interp == STEP && v1v2eq)
    ||
    /* 3 consecutive linear instants that have the same value
      ... 1@t1, 1@t2, 1@t3, ... -> ... 1@t1, 1@t3, ...
    */
    (interp == LINEAR && v1v2eq && v2v3eq)
    ||
    /* collinear linear instants
      ... 1@t1, 2@t2, 3@t3, ... -> ... 1@t1, 3@t3, ...
    */
    (interp == LINEAR && datum_collinear(value1, value2, value3, basetype,
      t1, t2, t3))
    )
    return true;
  else
    return false;
}

#if POSE
/**
 * @brief Return the instants of a linear sequence of poses with every
 * uniform rotation stated by its minimal equal split
 * @details A temporal pose is a function of time, so the instants it stores
 * depend on that function alone. A run of consecutive segments making one
 * uniform motion (#pose_uniform), its position moving linearly and its
 * orientation turning about one axis at one rate, turns by `theta` in total,
 * and is stated by its minimal equal split: `n = floor(theta / pi) + 1`
 * segments, each turning strictly less than half a turn, whose middle
 * instants are at `t1 + k (t2 - t1) / n`. Each one is dated to the
 * microsecond nearest to it, the crossing of the value `k` by a float segment
 * from 0 to `n`, decided exactly by #tfloatsegm_crossing, a tie going to the
 * even timestamp, and states the pose of the exact event (#pose_split_run). A
 * run where an instant of the split would be dated on a bound or on the
 * instant before it, or whose values cannot be stated or would turn the
 * other way round, is kept as recorded: an instant is never nudged
 * @param[in] instants Array of normalized instants
 * @param[in] count Number of elements in the input array, at least two
 * @param[out] newcount Number of elements in the output array
 * @return Array whose instants are those of @p instants and the instants of
 * the splits, which the caller frees (#tinstarr_normalize_free)
 */
static TInstant **
tposeinstarr_split_runs(TInstant **instants, int count, int *newcount)
{
  /* A split has at most one segment more than the run it states, since each
   * step turns by at most half a turn */
  TInstant **result = palloc(sizeof(TInstant *) * 2 * count);
  const Pose **poses = palloc(sizeof(Pose *) * count);
  Pose **values = palloc(sizeof(Pose *) * count);
  result[0] = instants[0];
  int ninsts = 1;
  int i = 0;
  while (i < count - 1)
  {
    /* The run of uniform segments from the instant i to the instant j */
    int j = i + 1;
    while (j < count - 1 && pose_uniform(
        DatumGetPoseP(tinstant_value_p(instants[j - 1])),
        DatumGetPoseP(tinstant_value_p(instants[j])),
        DatumGetPoseP(tinstant_value_p(instants[j + 1])),
        instants[j - 1]->t, instants[j]->t, instants[j + 1]->t))
      j++;
    const TInstant *first = instants[i], *last = instants[j];
    int n = 0;
    if (j > i + 1)
    {
      for (int m = i; m <= j; m++)
        poses[m - i] = DatumGetPoseP(tinstant_value_p(instants[m]));
      n = pose_split_run(poses, j - i + 1, values);
    }
    bool split = n > 0;
    /* The instants of the split, dated exactly */
    int first_new = ninsts;
    TimestampTz prev = first->t;
    for (int k = 1; k < n && split; k++)
    {
      TimestampTz t;
      split = tfloatsegm_crossing(0.0, (double) n, (double) k, first->t,
        last->t, &t) && t > prev;
      if (split)
      {
        result[ninsts++] = tinstant_make(PointerGetDatum(values[k - 1]),
          first->temptype, t);
        prev = t;
      }
    }
    for (int k = 1; k < n; k++)
      pfree(values[k - 1]);
    if (! split)
    {
      for (int m = first_new; m < ninsts; m++)
        pfree(result[m]);
      ninsts = first_new;
      for (int m = i + 1; m < j; m++)
        result[ninsts++] = instants[m];
    }
    result[ninsts++] = instants[j];
    i = j;
  }
  pfree(poses);
  pfree(values);
  *newcount = ninsts;
  return result;
}
#endif /* POSE */

/**
 * @brief Return true if the normalization of a sequence of an instant's type
 * restates whole runs of instants (#tposeinstarr_split_runs), so that keeping
 * a sequence normal takes its whole normalization and not a test of three
 * instants (#tsequence_norm_test)
 * @param[in] inst Instant of the sequence
 * @param[in] interp Interpolation of the sequence
 */
bool
tinstarr_normalize_runs(const TInstant *inst, interpType interp)
{
#if POSE
  return interp == LINEAR && temptype_basetype(inst->temptype) == T_POSE;
#else
  (void) inst;
  (void) interp;
  return false;
#endif /* POSE */
}

/**
 * @brief Grow the estimated size @p insts_size of the instants of a sequence
 * and its maximum number of instants @p maxcount to hold the @p newcount
 * instants of its normal form, which a split of a uniform rotation may make
 * one more than it replaces (#tposeinstarr_split_runs)
 */
void
tinstarr_normalize_grow(size_t *insts_size, int *maxcount, int newcount)
{
  if (*maxcount >= newcount)
    return;
  *insts_size = DOUBLE_PAD((size_t) ((double) *insts_size * newcount /
    *maxcount));
  *maxcount = newcount;
  return;
}

/**
 * @brief Free the array of instants #tinstarr_normalize returns, with the
 * instants it creates
 * @param[in] norminsts,newcount Array of normalized instants and its count
 * @param[in] instants,count Array of input instants and its count
 */
void
tinstarr_normalize_free(TInstant **norminsts, int newcount,
  TInstant **instants, int count)
{
  /* Both arrays are in increasing order of time, so an instant of the
   * normalized array that is not the input instant at its timestamp is one
   * the normalization created */
  int j = 0;
  for (int i = 0; i < newcount; i++)
  {
    while (j < count && instants[j]->t < norminsts[i]->t)
      j++;
    if (j == count || instants[j] != norminsts[i])
      pfree(norminsts[i]);
  }
  pfree(norminsts);
}

/**
 * @brief Normalize the array of temporal instants
 * @param[in] instants Array of input instants
 * @param[in] interp Interpolation
 * @param[in] count Number of elements in the input array
 * @param[out] newcount Number of elements in the output array
 * @return Array of normalized temporal instants
 * @pre The input array has at least two elements
 * @note The array points to a subset of the input instants, and to the
 * instants of the minimal equal splits of the uniform rotations of poses
 * (#tposeinstarr_split_runs), which #tinstarr_normalize_free frees with it
 */
TInstant **
tinstarr_normalize(TInstant **instants, interpType interp, int count,
  int *newcount)
{
  assert(count > 1);
  MeosType basetype = temptype_basetype(instants[0]->temptype);
  TInstant **result = palloc(sizeof(TInstant *) * count);
  /* Remove redundant instants */
  TInstant *inst1 = (TInstant *) instants[0];
  Datum value1 = tinstant_value_p(inst1);
  TInstant *inst2 = (TInstant *) instants[1];
  Datum value2 = tinstant_value_p(inst2);
  result[0] = inst1;
  int ninsts = 1;
  for (int i = 2; i < count; i++)
  {
    TInstant *inst3 = (TInstant *) instants[i];
    Datum value3 = tinstant_value_p(inst3);
    if (tsequence_norm_test(value1, value2, value3, basetype, interp, inst1->t,
      inst2->t, inst3->t))
    {
      inst2 = inst3; value2 = value3;
    }
    else
    {
      result[ninsts++] = inst2;
      inst1 = inst2; value1 = value2;
      inst2 = inst3; value2 = value3;
    }
  }
  result[ninsts++] = inst2;
#if POSE
  /* A uniform rotation of poses is stated by its minimal equal split */
  if (ninsts > 2 && tinstarr_normalize_runs(inst1, interp))
  {
    TInstant **split = tposeinstarr_split_runs(result, ninsts, &ninsts);
    pfree(result);
    result = split;
  }
#endif /* POSE */
  *newcount = ninsts;
  return result;
}

/**
 * @brief Return true if an instant holds the value a segment takes at its
 * timestamp, as the engine constructs it
 * @details A restriction splits a segment at an instant whose value it
 * computes with #tsegment_value_at_timestamptz, a value it rounds, which no
 * collinearity of input values recognizes. The same computation on the ends of
 * the segment answers the same double, so the instant is the point at which
 * the segment was split exactly where the two values are equal, a comparison
 * of the doubles with no tolerance
 * @param[in] inst1,inst2 Ends of the segment
 * @param[in] inst Instant strictly between them
 */
static bool
tinstant_on_segment(const TInstant *inst1, const TInstant *inst,
  const TInstant *inst2)
{
  MeosType basetype = temptype_basetype(inst1->temptype);
  Datum value = tsegment_value_at_timestamptz(tinstant_value_p(inst1),
    tinstant_value_p(inst2), inst1->temptype, inst1->t, inst2->t, inst->t);
  bool result = datum_eq(value, tinstant_value_p(inst), basetype);
  DATUM_FREE(value, basetype);
  return result;
}

/**
 * @brief Return where an instant lies against the value a segment takes at
 * its timestamp: 2 where it is that value (#tinstant_on_segment), 1 where it
 * lies near it, the filter that bounds the search of
 * #tsequence_drop_junctions, and 0 elsewhere
 * @details Near compares the distance from the instant to that value with
 * 1e-9 of the length of the segment, unit-free, so that it reads alike the
 * doubles of a float, the degrees of a geography and the metres of a network.
 * The filter only admits candidates: what it admits, a comparison of doubles
 * decides, and what it refuses is kept. The value is computed once for both
 * answers
 * @param[in] inst1,inst2 Ends of the segment
 * @param[in] inst Instant strictly between them
 */
static int
tinstant_segment_test(const TInstant *inst1, const TInstant *inst,
  const TInstant *inst2)
{
  MeosType basetype = temptype_basetype(inst1->temptype);
  Datum value = tsegment_value_at_timestamptz(tinstant_value_p(inst1),
    tinstant_value_p(inst2), inst1->temptype, inst1->t, inst2->t, inst->t);
  int result;
  if (datum_eq(value, tinstant_value_p(inst), basetype))
    result = 2;
  else
  {
    double d = datum_distance(value, tinstant_value_p(inst), basetype,
      inst1->flags, false);
    double len = datum_distance(tinstant_value_p(inst1),
      tinstant_value_p(inst2), basetype, inst1->flags, false);
    result = (len != 0.0 && d <= 1e-9 * len) ? 1 : 0;
  }
  DATUM_FREE(value, basetype);
  return result;
}

/**
 * @brief Return a linear sequence without the instants at which a
 * restriction split one of its segments, around the junctions of a join
 * @details Two adjacent pieces of a sequence meet at a junction, the instant
 * they share, which their join keeps or removes (#tsequence_join_test). A
 * restriction splits a
 * segment at an instant whose value it computes on the ends of that segment
 * (#tsegment_value_at_timestamptz), and splitting it again keeps those ends,
 * so each split instant holds the value the segment takes there, a double a
 * recomputation states bit for bit (#tinstant_on_segment). The instants a
 * join may make redundant are its junction, or the two instants beside it
 * where the join removed it, and those around them that lie near the segment
 * of their neighbours, split instants kept by an earlier join whose other end
 * had not yet arrived. From the last instant kept, such an instant and
 * those after it up to an instant on its right are dropped where each of
 * them is that value on the segment to that instant, or is collinear with
 * its ends (#tsequence_norm_test), so that the segment that replaces them
 * passes through every one; the instants on its right are read while it
 * lies near their segment (#tinstant_segment_test). Every instant dropped is
 * decided by a comparison of doubles, with no tolerance; the filter only
 * bounds the search
 * @param[in] seq Sequence
 * @param[in] junctions Timestamps of the junctions, in increasing order
 * @param[in] njunctions Number of junctions
 * @return The sequence, or a new one where an instant is dropped
 */
TSequence *
tsequence_drop_junctions(const TSequence *seq, const TimestampTz *junctions,
  int njunctions)
{
  int count = seq->count;
  if (njunctions == 0 || count < 3 || MEOS_FLAGS_GET_INTERP(seq->flags) !=
      LINEAR)
    return (TSequence *) seq;
  MeosType basetype = temptype_basetype(seq->temptype);
  bool *candidate = palloc0(sizeof(bool) * count);
  bool found = false;
  for (int k = 0, i = 1; k < njunctions; k++)
  {
    /* The junction is the instant i, or falls between the instants i - 1
     * and i where the join removed it */
    while (i < count - 1 && TSEQUENCE_INST_N(seq, i)->t < junctions[k])
      i++;
    int lo = (TSEQUENCE_INST_N(seq, i)->t == junctions[k]) ? i : i - 1;
    int hi = i;
    if (lo < 1)
      lo = 1;
    if (hi > count - 2)
      hi = count - 2;
    if (lo > hi)
      continue;
    for (int j = lo; j <= hi; j++)
      candidate[j] = found = true;
    /* The split instants an earlier join kept beside this junction */
    for (int j = lo - 1; j > 0 && ! candidate[j] && tinstant_segment_test(
        TSEQUENCE_INST_N(seq, j - 1), TSEQUENCE_INST_N(seq, j),
        TSEQUENCE_INST_N(seq, j + 1)) > 0; j--)
      candidate[j] = true;
    for (int j = hi + 1; j < count - 1 && ! candidate[j] &&
        tinstant_segment_test(TSEQUENCE_INST_N(seq, j - 1),
          TSEQUENCE_INST_N(seq, j), TSEQUENCE_INST_N(seq, j + 1)) > 0; j++)
      candidate[j] = true;
  }
  if (! found)
  {
    pfree(candidate);
    return (TSequence *) seq;
  }
  const TInstant **instants = palloc(sizeof(TInstant *) * count);
  int ninsts = 0;
  instants[ninsts++] = TSEQUENCE_INST_N(seq, 0);
  for (int i = 1; i < count - 1; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq, i);
    /* The instants from i to j - 1 are dropped where each of them is on the
     * segment from the last instant kept to the instant j, which then
     * follows it */
    int next = i;
    if (candidate[i])
    {
      const TInstant *a = instants[ninsts - 1];
      for (int j = i + 1; j < count && next == i; j++)
      {
        const TInstant *r = TSEQUENCE_INST_N(seq, j);
        int test = tinstant_segment_test(a, inst, r);
        if (! test)
          break;
        bool redundant = true;
        for (int m = i; m < j && redundant; m++)
        {
          const TInstant *mid = TSEQUENCE_INST_N(seq, m);
          redundant = ((m == i) ? test == 2 : tinstant_on_segment(a, mid, r)) ||
            tsequence_norm_test(tinstant_value_p(a), tinstant_value_p(mid),
              tinstant_value_p(r), basetype, LINEAR, a->t, mid->t, r->t);
        }
        if (redundant)
          next = j;
      }
    }
    if (next == i)
      instants[ninsts++] = inst;
    else
      i = next - 1;
  }
  instants[ninsts++] = TSEQUENCE_INST_N(seq, count - 1);
  pfree(candidate);
  if (ninsts == count)
  {
    pfree(instants);
    return (TSequence *) seq;
  }
  /* A run of poses turning uniformly is restated whole by the normalization
   * (#tinstarr_normalize_runs) */
  if (tinstarr_normalize_runs(instants[0], LINEAR))
  {
    TSequence *split = tsequence_make((TInstant **) instants, ninsts,
      seq->period.lower_inc, seq->period.upper_inc, LINEAR, NORMALIZE);
    pfree(instants);
    return split;
  }
  TSequence *result = tsequence_make((TInstant **) instants, ninsts,
    seq->period.lower_inc, seq->period.upper_inc, LINEAR, NORMALIZE_NO);
  pfree(instants);
  return result;
}

/**
 * @brief Return true if one continuous sequence can hold two instants of the
 * same type, which for a temporal network point must be on one route
 * (#ensure_same_rid_tnpointinst)
 * @param[in] inst1,inst2 Temporal instants
 */
bool
tinstant_same_sequence(const TInstant *inst1 UNUSED,
  const TInstant *inst2 UNUSED)
{
#if NPOINT
  if (inst1->temptype == T_TNPOINT)
    return tnpointinst_route(inst1) == tnpointinst_route(inst2);
#endif /* NPOINT */
  return true;
}

/**
 * @brief Test whether two sequences can be joined during normalization
 * @details
 * The input sequences must ordered and either (1) are non-overlapping, or
 * (2) share the same last/first instant in the case we are merging temporal
 * sequences.
 * @param[in] seq1,seq2 Input sequences
 * @param[out] removelast,removefirst State the instants to remove if the
 * sequences can be joined
 * @return True when the input sequences can be joined
 * @pre Both sequences are normalized
 */
bool
tsequence_join_test(const TSequence *seq1, const TSequence *seq2,
  bool *removelast, bool *removefirst)
{
  assert(seq1->temptype == seq2->temptype);
  MeosType basetype = temptype_basetype(seq1->temptype);
  interpType interp = MEOS_FLAGS_GET_INTERP(seq1->flags);
  bool result = false;
  TInstant *last2 = (seq1->count == 1 || interp == DISCRETE) ? NULL :
    (TInstant *) TSEQUENCE_INST_N(seq1, seq1->count - 2);
  Datum last2value = ! last2 ? 0 : tinstant_value_p(last2);
  const TInstant *last1 = TSEQUENCE_INST_N(seq1, seq1->count - 1);
  Datum last1value = tinstant_value_p(last1);
  TInstant *first1 = (TInstant *) TSEQUENCE_INST_N(seq2, 0);
  Datum first1value = tinstant_value_p(first1);
  TInstant *first2 = (seq2->count == 1 || interp == DISCRETE) ? NULL :
    (TInstant *) TSEQUENCE_INST_N(seq2, 1);
  Datum first2value = ! first2 ? 0 : tinstant_value_p(first2);
  bool eq_last2_last1 = ! last2 ? false :
    datum_eq(last2value, last1value, basetype);
  bool eq_last1_first1 = datum_eq(last1value, first1value, basetype);
  bool eq_first1_first2 = ! first2 ? false :
    datum_eq(first1value, first2value, basetype);

  /* We do not use DatumGetTimestampTz() for testing equality */
  bool adjacent = seq1->period.upper == seq2->period.lower &&
    (seq1->period.upper_inc || seq2->period.lower_inc);
  /* If they are adjacent and not instantaneous */
  if (adjacent && last2 && first2 &&
    (
    /* If step and the last segment of the first sequence is constant
       ..., 1@t1, 1@t2) [1@t2, 1@t3, ... -> ..., 1@t1, 2@t3, ...
       ..., 1@t1, 1@t2) [1@t2, 2@t3, ... -> ..., 1@t1, 2@t3, ...
       ..., 1@t1, 1@t2] (1@t2, 2@t3, ... -> ..., 1@t1, 2@t3, ...
     */
    (interp == STEP && eq_last2_last1 && eq_last1_first1)
    ||
    /* If the last/first segments are constant and equal
       ..., 1@t1, 1@t2] (1@t2, 1@t3, ... -> ..., 1@t1, 1@t3, ...
     */
    (eq_last2_last1 && eq_last1_first1 && eq_first1_first2)
    ||
    /* If linear sequences and collinear last/first segments having the same duration
       ..., 1@t1, 2@t2) [2@t2, 3@t3, ... -> ..., 1@t1, 3@t3, ...
       This must be restricted to LINEAR interpolation: unlike
       #tsequence_norm_test, checking temptype_supports_linear (i.e., the
       type CAN be linear) instead of interp == LINEAR (i.e., this sequence
       IS linear) would also match step sequences whose values happen to be
       collinear, e.g., ..., 1@t1, 2@t2] (2@t2, 3@t3, ... which would wrongly
       remove the shared instant 2@t2. For step interpolation, the value at
       the shared boundary timestamp is the inclusive side's value and must
       always survive the join. The shared instant is redundant where its
       value is collinear with those around it, an input value decided
       exactly (#datum_collinear), or where it is the value the segment takes
       at its timestamp as the engine constructs it, the value at which a
       restriction splits a segment (#tinstant_on_segment)
    */
    (interp == LINEAR && eq_last1_first1 &&
      (tinstant_on_segment(last2, first1, first2) ||
       datum_collinear(last2value, first1value, first2value, basetype,
        last2->t, first1->t, first2->t)))
    ))
  {
    /* Remove the last and first instants of the sequences */
    *removelast = true;
    *removefirst = true;
    result = true;
  }
  /* If step sequences and the first one has an exclusive upper bound,
     by definition the first sequence has the last segment constant
     ..., 1@t1, 1@t2) [2@t2, 3@t3, ... -> ..., 1@t1, 2@t2, 3@t3, ...
     ..., 1@t1, 1@t2) [2@t2] -> ..., 1@t1, 2@t2]
     The two values may differ, so one sequence must be able to hold them
   */
  else if (adjacent && interp == STEP && ! seq1->period.upper_inc &&
    tinstant_same_sequence(last1, first1))
  {
    /* Remove the last instant of the first sequence */
    *removelast = true;
    *removefirst = false;
    result = true;
  }
  /* If they are adjacent and have equal last/first value respectively
    Step
    ... 1@t1, 2@t2], (2@t2, 1@t3, ... -> ..., 1@t1, 2@t2, 1@t3, ...
    [1@t1], (1@t1, 2@t2, ... -> ..., 1@t1, 2@t2
    Linear
    ..., 1@t1, 2@t2), [2@t2, 1@t3, ... -> ..., 1@t1, 2@t2, 1@t3, ...
    ..., 1@t1, 2@t2], (2@t2, 1@t3, ... -> ..., 1@t1, 2@t2, 1@t3, ...
    ..., 1@t1, 2@t2), [2@t2] -> ..., 1@t1, 2@t2]
    [1@t1],(1@t1, 2@t2, ... -> [1@t1, 2@t2, ...
  */
  else if (adjacent && eq_last1_first1)
  {
    /* Remove the first instant of the second sequence */
    *removelast = false;
    *removefirst = true;
    result = true;
  }
  return result;
}

/**
 * @brief Join two temporal sequences
 * @param[in] seq1,seq2 Temporal sequences
 * @param[in] removelast,removefirst Remove the last and/or the
 * first instant of the first/second sequence
 * @pre The two input sequences are adjacent and have the same interpolation
 * @note The function is called when normalizing an array of sequences
 * and thus, all validity tests have been already made
 */
TSequence *
tsequence_join(const TSequence *seq1, const TSequence *seq2,
  bool removelast, bool removefirst)
{
  int count1 = removelast ? seq1->count - 1 : seq1->count;
  int start2 = removefirst ? 1 : 0;
  int count = count1 + (seq2->count - start2);
  TInstant **instants = palloc(sizeof(TSequence *) * count);
  int i, ninsts = 0;
  for (i = 0; i < count1; i++)
    instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq1, i);
  for (i = start2; i < seq2->count; i++)
    instants[ninsts++] = (TInstant *) TSEQUENCE_INST_N(seq2, i);
  /* Get the bounding box size */
  size_t bboxsize = DOUBLE_PAD(temporal_bbox_size(seq1->temptype));
  bboxunion bbox;
  memcpy(&bbox, TSEQUENCE_BBOX_PTR(seq1), bboxsize);
  bbox_expand(TSEQUENCE_BBOX_PTR(seq2), &bbox, seq1->temptype);
  /* A join keeps the sequence normal by its junction alone, unless the
   * normalization restates whole runs (#tinstarr_normalize_runs) */
  interpType interp = MEOS_FLAGS_GET_INTERP(seq1->flags);
  TSequence *result = tsequence_make_exp1(instants, count, count,
    seq1->period.lower_inc, seq2->period.upper_inc, interp,
    tinstarr_normalize_runs(instants[0], interp), &bbox);
  pfree(instants);
  return result;
}

/*****************************************************************************
 * General functions
 *****************************************************************************/

/**
 * @brief Return the index of the segment of a temporal continuous sequence
 * containing a timestamp using binary search
 * @details If the timestamp is contained in a temporal sequence, the index of
 * the segment containing the timestamp is returned in the output parameter.
 * Otherwise, return -1.
 *
 * For example, given a value composed of 3 sequences and a timestamp,
 * the value returned in the output parameter is as follows:
 * @code
 *            0     1     2     3
 *            |-----|-----|-----|
 * 1)    t^                             => result = -1
 * 2)        t^                         => result = 0 if the lower bound is inclusive, -1 otherwise
 * 3)              t^                   => result = 1
 * 4)                 t^                => result = 1
 * 5)                          t^       => result = 3 if the upper bound is inclusive, -1 otherwise
 * 6)                             t^    => result = -1
 * @endcode
 *
 * @param[in] seq Temporal continuous sequence
 * @param[in] t Timestamp
 * @return Return -1 if the timestamp is not contained in a temporal sequence
 */
int
tcontseq_find_timestamptz(const TSequence *seq, TimestampTz t)
{
  assert(seq);
  int first = 0;
  int last = seq->count - 1;
  while (first <= last)
  {
    int middle = (first + last) / 2;
    const TInstant *inst1 = TSEQUENCE_INST_N(seq, middle);
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, middle + 1);
    bool lower_inc = (middle == 0) ? seq->period.lower_inc : true;
    bool upper_inc = (middle == seq->count - 1) ? seq->period.upper_inc : false;
    if ((timestamptz_cmp_internal(inst1->t, t) < 0 && 
        timestamptz_cmp_internal(t, inst2->t) < 0) ||
        (lower_inc && inst1->t == t) || (upper_inc && inst2->t == t))
      return middle;
    if (timestamptz_cmp_internal(t, inst1->t) <= 0)
      last = middle - 1;
    else
      first = middle + 1;
  }
  return -1;
}

/**
 * @brief Return the index of a timestamp in a temporal discrete sequence
 * value using binary search
 * @details
 * If the timestamp is contained in the temporal discrete sequence, the index
 * of the composing instant is returned in the output parameter. Otherwise,
 * return -1.
 *
 * For example, given a value composed of 3 instants and a timestamp,
 * the value returned in the output parameter is as follows:
 * @code
 *            0        1        2
 *            |        |        |
 * 1)    t^                             => result = -1
 * 2)        t^                         => result = 0
 * 3)                 t^                => result = 1
 * 4)                          t^       => result = 2
 * 5)                              t^   => result = -1
 * @endcode
 *
 * @param[in] seq Temporal discrete sequence
 * @param[in] t Timestamp
 * @return Return true if the timestamp is contained in the discrete sequence
 */
int
tdiscseq_find_timestamptz(const TSequence *seq, TimestampTz t)
{
  assert(seq);
  int first = 0;
  int last = seq->count - 1;
  while (first <= last)
  {
    int middle = (first + last) / 2;
    int cmp = timestamptz_cmp_internal(TSEQUENCE_INST_N(seq, middle)->t, t);
    if (cmp == 0)
      return middle;
    if (cmp > 0)
      last = middle - 1;
    else
      first = middle + 1;
  }
  return -1;
}

/**
 * @brief Return an array of temporal sequences converted from an array of
 * arrays of temporal sequences
 * @details This function is called by all the functions in which the number of
 * output sequences cannot be determined in advance, typically when each
 * segment of the input sequence can produce an arbitrary number of output
 * sequences, as in the case of @p tcontains.
 * @param[in] sequences Array of array of temporal sequences
 * @param[in] countseqs Array of counters
 * @param[in] count Number of elements in the first dimension of the arrays
 * @param[in] totalseqs Number of elements in the output array
 * @pre @p count and @p totalseqs are greater than 0
 */
TSequence **
tseqarr2_to_tseqarr(TSequence ***sequences, int *countseqs, int count,
  int totalseqs)
{
  assert(sequences); assert(countseqs); assert(count > 0);
  assert(totalseqs > 0);
  TSequence **result = palloc(sizeof(TSequence *) * totalseqs);
  int nseqs = 0;
  for (int i = 0; i < count; i++)
  {
    for (int j = 0; j < countseqs[i]; j++)
      result[nseqs++] = sequences[i][j];
    if (countseqs[i])
      pfree(sequences[i]);
  }
  pfree(sequences); pfree(countseqs);
  return result;
}

/*****************************************************************************
 * Input/output functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal sequence from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] temptype Temporal type
 * @param[in] interp Interpolation
 */
TSequence *
tsequence_in(const char *str, MeosType temptype, interpType interp)
{
  assert(str);
  if (interp == DISCRETE)
    return tdiscseq_parse(&str, temptype);
  return tcontseq_parse(&str, temptype, interp, true);
}

/**
 * @brief Return the Well-Known Text (WKT) representation of a temporal
 * sequence
 * @param[in] seq Temporal sequence
 * @param[in] maxdd Maximum number of decimal digits to output for floating point
 * values
 * @param[in] component True if the output string is a component of a
 * temporal sequence set and thus no interpolation string at the begining of
 * the string should be output
 * @param[in] value_out Function called to output the base value
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tsequence_to_string(const TSequence *seq, int maxdd, bool component,
  outfunc value_out, size_t *size_out)
{
  assert(seq);
  assert(maxdd >= 0);

  char **strings = palloc(sizeof(char *) * seq->count);
  char prefix[13];
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  if (! component && MEOS_FLAGS_GET_CONTINUOUS(seq->flags) &&
      interp == STEP)
    snprintf(prefix, sizeof(prefix), "Interp=Step;");
  else
    prefix[0] = '\0';
  for (int i = 0; i < seq->count; i++)
  {
    strings[i] = tinstant_to_string(TSEQUENCE_INST_N(seq, i), maxdd,
      value_out, NULL);
  }
  char open, close;
  if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
  {
    open = (char) '{';
    close = (char) '}';
  }
  else
  {
    open = seq->period.lower_inc ? (char) '[' : (char) '(';
    close = seq->period.upper_inc ? (char) ']' : (char) ')';
  }
  return stringarr_to_string(strings, seq->count, prefix, open, close,
    QUOTES_NO, SPACES, size_out);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return the Well-Known Text (WKT) representation of a temporal
 * sequence
 * @param[in] seq Temporal sequence
 * @param[in] maxdd Maximum number of decimal digits
 * @param[out] size_out If not NULL, the size of the result, the terminating
 * null character included
 */
char *
tsequence_out(const TSequence *seq, int maxdd, size_t *size_out)
{
  assert(seq);
  return tsequence_to_string(seq, maxdd, false, &basetype_out, size_out);
}

/*****************************************************************************
 * Constructor functions
 * ---------------------
 * The basic constructor functions for temporal sequences is the function
 * #tsequence_make_exp1. This funtion is called in several contexts by the
 * following functions
 * - #tsequence_make_exp: Return a sequence from an array of instants
 * - #tsequence_append_tinstant: Append an instant to an existing sequence
 * - #tsequence_join: Merge two consecutive sequences during the normalization
 *   of sequence sets
 * - #tsequenceset_make_gaps (in file tsequenceset.c): Return a sequence
 *   set from an array of instants where the composing sequences are determined
 *   by space or time gaps between consecutive instants
 * In all these cases, it is necessary to verify the validity of the array of
 * instants and to compute the bounding box of the resulting sequence. In some
 * cases, the computation of the bounding box does not need an iteration and
 * the bounding box is passed as an additional argument to #tsequence_make_exp1.
 * - #tsequence_append_tinstant: The bounding box is computed by expanding the
 *   bounding box of the sequence with the instant
 * - #tsequence_join: The bounding box is computed from the ones of the two
 *   sequences
 * Otherwise, a NULL bounding box is passed to the function so that it does
 * an iteration for computing it.
 *****************************************************************************/

#if DEBUG_BUILD
/**
 * @brief Function version of the the macro of the same name for
 * debugging purposes
 */
size_t *
TSEQUENCE_OFFSETS_PTR(const TSequence *seq)
{
  return (size_t *)( ((char *) &seq->period) + seq->bboxsize );
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the n-th instant of a temporal sequence
 * @param[in] seq Temporal sequence
 * @param[in] i Index
 * @note The period component of the bbox is already declared in the struct
 * @pre The argument @p i is less than the number of instants in the
 * sequence
 */
const TInstant *
TSEQUENCE_INST_N(const TSequence *seq, int i)
{
  return (const TInstant *)(
    ((char *) &seq->period) + seq->bboxsize +
    sizeof(size_t) * seq->maxcount + (TSEQUENCE_OFFSETS_PTR(seq))[i] );
}
#endif /* DEBUG_BUILD */

/**
 * @brief Return a temporal sequence from an array of temporal instants
 * @details For example, the memory structure of a temporal sequence with two
 * instants is as follows:
 * @code
 * ---------------------------------------------------------
 * ( TSequence )_X | ( bbox )_X | offset_0 | offset_1 | ...
 * ---------------------------------------------------------
 * -------------------------------------
 * ( TInstant_0 )_X | ( TInstant_1 )_X |
 * -------------------------------------
 * @endcode
 * where the @p X are unused bytes added for double padding, @p offset_0 and
 * @p offset_1 are offsets for the corresponding instants.
 * @pre @p maxcount is greater than or equal to @p count
 * @note The validity of the arguments has been tested before
 */
TSequence *
tsequence_make_exp1(TInstant **instants, int count, int maxcount,
  bool lower_inc, bool upper_inc, interpType interp, bool normalize,
  const void *bbox)
{
  assert(instants); assert(maxcount >= count);
  /* Normalize the array of instants */
  TInstant **norminsts = (TInstant **) instants;
  int newcount = count;
  if (interp != DISCRETE && normalize && count > 1)
    norminsts = tinstarr_normalize(instants, interp, count, &newcount);

  /* Get the bounding box size */
  size_t bboxsize = DOUBLE_PAD(temporal_bbox_size(instants[0]->temptype));
  /* The period component of the bbox is already declared in the struct */
  size_t bboxsize_extra = bboxsize - sizeof(Span);

  /* Compute the size of the temporal sequence */
  size_t insts_size = 0;
  /* Size of composing instants */
  for (int i = 0; i < newcount; i++)
    insts_size += DOUBLE_PAD(VARSIZE(norminsts[i]));
  /* Compute the total size for maxcount instants as a proportion of the size
   * of the count instants provided. Note that this is only an initial
   * estimation. The functions adding instants to a sequence must verify both
   * the maximum number of instants and the remaining space for adding an
   * additional variable-length instant of arbitrary size */
  if (count != maxcount)
    insts_size = DOUBLE_PAD((size_t) ((double) insts_size * maxcount / count));
  else
    maxcount = newcount;
  tinstarr_normalize_grow(&insts_size, &maxcount, newcount);
  /* Total size of the struct */
  size_t pdata = DOUBLE_PAD(sizeof(TSequence)) + bboxsize_extra +
    sizeof(size_t) * maxcount;
  size_t memsize = pdata + insts_size;

  /* Create the temporal sequence. The instants are copied over their part of
   * it, so only the struct, the bounding box, the offsets and the bytes no
   * instant covers are zeroed, the bytes `palloc0` would zero */
  TSequence *result = palloc(memsize);
  memset(result, 0, pdata);
  SET_VARSIZE(result, memsize);
  result->count = newcount;
  result->maxcount = maxcount;
  result->temptype = instants[0]->temptype;
  result->subtype = TSEQUENCE;
  result->bboxsize = (int16) bboxsize;
  MEOS_FLAGS_SET_CONTINUOUS(result->flags,
    MEOS_FLAGS_GET_CONTINUOUS(norminsts[0]->flags));
  MEOS_FLAGS_SET_INTERP(result->flags, interp);
  MEOS_FLAGS_SET_X(result->flags, true);
  MEOS_FLAGS_SET_T(result->flags, true);
  if (tspatial_type(instants[0]->temptype))
  {
    MEOS_FLAGS_SET_Z(result->flags, MEOS_FLAGS_GET_Z(instants[0]->flags));
    MEOS_FLAGS_SET_GEODETIC(result->flags,
      MEOS_FLAGS_GET_GEODETIC(instants[0]->flags));
  }
  /* Initialization of the variable-length part */
  /* Store the bounding box passed as parameter or compute it if not given */
  if (bbox)
    memcpy(TSEQUENCE_BBOX_PTR(result), bbox, bboxsize);
  else
    tinstarr_set_bbox(norminsts, newcount, lower_inc, upper_inc, interp,
      TSEQUENCE_BBOX_PTR(result));
  /* Store the composing instants */
  size_t pos = 0;
  for (int i = 0; i < newcount; i++)
  {
    size_t size = VARSIZE(norminsts[i]);
    memcpy(((char *) result) + pdata + pos, norminsts[i], size);
    /* The padding after the piece, when its size is not a multiple of 8 */
    if (DOUBLE_PAD(size) != size)
      memset(((char *) result) + pdata + pos + size, 0,
        DOUBLE_PAD(size) - size);
    (TSEQUENCE_OFFSETS_PTR(result))[i] = pos;
    pos += DOUBLE_PAD(size);
  }
  /* The room reserved for the pieces an expandable value may add */
  if (memsize > pdata + pos)
    memset(((char *) result) + pdata + pos, 0, memsize - pdata - pos);
  if (interp != DISCRETE && normalize && count > 1)
    tinstarr_normalize_free(norminsts, newcount, instants, count);
  return result;
}

/**
 * @brief Return the place of a new instant at the end of an expandable
 * temporal sequence and count the instant, or NULL when the sequence has no
 * room for it
 * @details The place where #tsequence_append_tinstant writes an instant it
 * appends in place: after the last instant of the sequence, at the offset of
 * the last instant plus its size, within the bytes the sequence reserved when
 * it was made expandable (#tsequence_make_exp). The caller writes the
 * instant there, in increasing time, and sets the bounding box of the
 * sequence once its instants are written.
 * @param[in,out] seq Temporal sequence
 * @param[in] size Size of the instant
 */
TInstant *
tsequence_append_slot(TSequence *seq, size_t size)
{
  assert(seq); assert(seq->count > 0);
  if (seq->count >= seq->maxcount)
    return NULL;
  const TInstant *last = TSEQUENCE_INST_N(seq, seq->count - 1);
  size_t size_last = DOUBLE_PAD(VARSIZE(last));
  char *result = (char *) last + size_last;
  if (DOUBLE_PAD(size) > (size_t) ((char *) seq + VARSIZE(seq) - result))
    return NULL;
  (TSEQUENCE_OFFSETS_PTR(seq))[seq->count] =
    (TSEQUENCE_OFFSETS_PTR(seq))[seq->count - 1] + size_last;
  seq->count++;
  return (TInstant *) result;
}

/**
 * @brief Ensure that the timestamp of the first temporal instant is smaller
 * than the one of the second temporal instant
 * @details The timestamps may also be equal if the merge parameter is true.
 * Moreover, the function ensures that the values are the same if the
 * timestamps are equal.
 */
bool
ensure_increasing_timestamps(const TInstant *inst1, const TInstant *inst2,
  bool merge)
{
  if ((merge && inst1->t > inst2->t) || (! merge && inst1->t >= inst2->t))
  {
    char *t1 = pg_timestamptz_out(inst1->t);
    char *t2 = pg_timestamptz_out(inst2->t);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Timestamps for temporal value must be increasing: %s, %s", t1, t2);
    pfree(t1); pfree(t2);
    return false;
  }
  if (merge && inst1->t == inst2->t &&
    ! datum_eq(tinstant_value_p(inst1), tinstant_value_p(inst2),
        temptype_basetype(inst1->temptype)))
  {
    char *t1 = pg_timestamptz_out(inst1->t);
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "The temporal values have different value at their overlapping instant %s",
      t1);
    pfree(t1);
    return false;
  }
  return true;
}

/**
 * @brief Expand the second bounding box with the first one
 */
void
bbox_expand(const void *box1, void *box2, MeosType temptype)
{
  assert(box1); assert(box2);
  assert(temporal_type(temptype));
  /* The box a temporal type carries is the one its catalog row prescribes,
   * so the dispatch reads that and not the class the type belongs to */
  MeosType bboxtype = type_bboxtype(temptype);
  assert(bboxtype != T_UNKNOWN);
  switch (bboxtype)
  {
    case T_TSTZSPAN:
      span_expand((Span *) box1, (Span *) box2);
      break;
    case T_TBOX:
      tbox_expand((TBox *) box1, (TBox *) box2);
      break;
#if POINTCLOUD
    case T_TPCBOX:
      tpcbox_expand((TPCBox *) box1, (TPCBox *) box2);
      break;
#endif
    case T_STBOX:
      stbox_expand((STBox *) box1, (STBox *) box2);
      break;
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Unknown bounding box type: %s", meostype_name(bboxtype));
      return;
  }
  return;
}

/**
 * @brief Ensure the validity of the arguments when creating a temporal sequence
 */
bool
ensure_valid_tinstarr_common(TInstant **instants, int count, bool lower_inc,
  bool upper_inc, interpType interp)
{
  assert(instants); assert(count > 0);
  /* Test the validity of the instants */
  if (! ensure_valid_interp(instants[0]->temptype, interp))
    return false;
  if (count == 1 && (! lower_inc || ! upper_inc))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Instant sequence must have inclusive bounds");
    return false;
  }
  if (interp == STEP && count > 1 && ! upper_inc)
  {
    const TInstant *inst1 = instants[count - 2];
    const TInstant *inst2 = instants[count - 1];
    /* The two values are read before #ensure_valid_tinstarr tests the types
     * of the array */
    if (! ensure_same_temporal_type((Temporal *) instants[0],
          (Temporal *) inst1) ||
        ! ensure_same_temporal_type((Temporal *) instants[0],
          (Temporal *) inst2))
      return false;
    if (datum_ne(tinstant_value_p(inst2), tinstant_value_p(inst1),
          temptype_basetype(inst1->temptype)))
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Invalid end value for temporal sequence with step interpolation");
      return false;
    }
  }
  return true;
}

/**
 * @brief Ensure that all temporal instants of the array are valid
 * @details For this, the instants must have increasing timestamp (or may be
 * equal if the merge parameter is true), and if they are temporal points, have
 * the same SRID and the same dimensionality. If the bounding box output
 * argument is not NULL, the bounding box of the resulting sequence is computed
 * @param[in] instants Array of temporal instants
 * @param[in] count Number of elements in the input array
 * @param[in] merge True if a merge operation, which implies that two
 * consecutive instants may be equal
 * @param[in] interp Interpolation
 * @note The argument @p interp is only used for temporal network points.
 */
bool
ensure_valid_tinstarr(TInstant **instants, int count, bool merge,
  interpType interp)
{
  /* The sequence takes its temporal type from the first instant, both here
   * and in #tsequence_make_exp1, so an array whose instants do not agree on
   * one builds a sequence that states a type its later instants do not
   * carry: the value of such an instant is then read as the type the
   * sequence states wherever a reader dispatches on the sequence, and as its
   * own where a reader dispatches on the instant, so the two disagree. The
   * type is the frame the whole array shares, and it is stated here. */
  MeosType temptype = instants[0]->temptype;
  for (int i = 0; i < count; i++)
  {
    if (instants[i]->subtype != TINSTANT)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
        "Input values must be temporal instants");
      return false;
    }
    if (instants[i]->temptype != temptype)
    {
      meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
        "Input values must be of the same temporal type");
      return false;
    }
    /* Ensure that only point geometries for temporal points */
    if (tpoint_type(instants[i]->temptype) &&
        ! ensure_point_type(DatumGetGserializedP(tinstant_value_p(instants[i]))))
      return false;
    if (i > 0)
    {
      if (! ensure_increasing_timestamps(instants[i - 1], instants[i], merge) ||
          // TODO Should we bypass the tests on tnpoint ?
          (instants[i - 1]->temptype != T_TNPOINT &&
            ! ensure_spatial_validity((Temporal *) instants[i - 1],
            (Temporal *) instants[i])))
        return false;
#if NPOINT
      if (interp != DISCRETE && instants[i]->temptype == T_TNPOINT &&
          ! ensure_same_rid_tnpointinst(instants[i - 1], instants[i]))
        return false;
#endif /* NPOINT */
    }
  }
  return true;
}

/**
 * @brief Ensure the validity of the arguments when creating a temporal sequence
 */
bool
tsequence_make_valid(TInstant **instants, int count, bool lower_inc,
  bool upper_inc, interpType interp)
{
  if (! ensure_valid_tinstarr_common(instants, count, lower_inc,
        upper_inc, interp) ||
      ! ensure_valid_tinstarr(instants, count, MERGE_NO, interp))
    return false;
  return true;
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal sequence from an array of temporal instants
 * enabling the data structure to expand
 * @param[in] instants Array of instants
 * @param[in] count Number of elements in the array
 * @param[in] maxcount Maximum number of elements in the array
 * @param[in] lower_inc,upper_inc True if the respective bound is inclusive
 * @param[in] interp Interpolation
 * @param[in] normalize True if the resulting value should be normalized
 */
TSequence *
tsequence_make_exp(TInstant **instants, int count, int maxcount,
  bool lower_inc, bool upper_inc, interpType interp, bool normalize)
{
  assert(instants); assert(count > 0); assert(count <= maxcount);
  /* Ensure the validity of the arguments */
  if (! tsequence_make_valid(instants, count, lower_inc, upper_inc, interp))
    return NULL;
  return tsequence_make_exp1(instants, count, maxcount, lower_inc, upper_inc,
    interp, normalize, NULL);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal sequence from an array of temporal instants
 * @param[in] instants Array of instants
 * @param[in] count Number of  elements in the array
 * @param[in] lower_inc,upper_inc True if the respective bound is inclusive
 * @param[in] interp Interpolation
 * @param[in] normalize True if the resulting value should be normalized
 * @csqlfn #Tsequence_constructor()
 */
TSequence *
tsequence_make(TInstant **instants, int count, bool lower_inc, bool upper_inc,
  interpType interp, bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(instants, NULL);
  if (! ensure_not_empty_array(count))
    return NULL;
  for (int i = 0; i < count; i++)
    VALIDATE_NOT_NULL(instants[i], NULL);
#if RGEO
  /* A rigid geometry sequence keeps once the reference geometry its instants
   * carry, which every instant must state alike. The instants taken out of a
   * sequence, as the synchronization of two values takes them, carry none and
   * build a sequence without it. */
  if (instants[0]->temptype == T_TRGEOMETRY)
  {
    for (int i = 0; i < count; i++)
      if (MEOS_FLAGS_GET_GEOM(instants[i]->flags))
        return trgeoseq_make_exp(trgeoinst_geom_p(instants[i]), instants,
          count, count, lower_inc, upper_inc, interp, normalize);
  }
#endif /* RGEO */
  return tsequence_make_exp(instants, count, count, lower_inc, upper_inc,
    interp, normalize);
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal sequence from an array of temporal instants
 * and free the array and the instants after the creation
 * @param[in] instants Array of instants
 * @param[in] count Number of elements in the array
 * @param[in] lower_inc,upper_inc True if the respective bound is inclusive
 * @param[in] interp Interpolation
 * @param[in] normalize True if the resulting value should be normalized
 * @see #tsequence_make
 */
inline TSequence *
tsequence_make_free(TInstant **instants, int count, bool lower_inc,
  bool upper_inc, interpType interp, bool normalize)
{
  assert(instants);
  if (count == 0)
  {
    pfree(instants);
    return NULL;
  }
  TSequence *result = tsequence_make(instants, count, lower_inc, upper_inc,
    interp, normalize);
  pfree_array((void **) instants, count);
  return result;
}

/**
 * @ingroup meos_geo_constructor
 * @brief Return a temporal sequence from arrays of coordinates, one per
 * dimension, and timestamps
 * @param[in] xcoords Array of x coordinates
 * @param[in] ycoords Array of y coordinates
 * @param[in] zcoords Array of z coordinates @nullable
 * @param[in] times Array of z timestamps
 * @param[in] count Number of elements in the arrays
 * @param[in] srid SRID of the spatial coordinates; a geodetic sequence stating
 * none (0 or less) is in WGS84 (EPSG:4326), as every geography is
 * @param[in] geodetic True for tgeogpoint, false for tgeompoint
 * @param[in] lower_inc,upper_inc True if the respective bound is inclusive
 * @param[in] interp Interpolation
 * @param[in] normalize True if the resulting value should be normalized
 */
TSequence *
tpointseq_make_coords(const double *xcoords, const double *ycoords,
  const double *zcoords, const TimestampTz *times, int count, int32 srid,
  bool geodetic, bool lower_inc, bool upper_inc, interpType interp,
  bool normalize)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(xcoords, NULL); VALIDATE_NOT_NULL(ycoords, NULL);
  VALIDATE_NOT_NULL(times, NULL);
  if (! ensure_positive(count))
    return NULL;
  for (int i = 0; i < count; i++)
    if (! ensure_finite(xcoords[i]) || ! ensure_finite(ycoords[i]) ||
        (zcoords && ! ensure_finite(zcoords[i])))
      return NULL;
  bool hasz = (zcoords != NULL);
  /* A geodetic sequence stating no SRID is in WGS84, as every geography is */
  srid = srid_geodetic_default(srid, geodetic);
  if (geodetic && srid != SRID_UNKNOWN && ! ensure_srid_is_latlong(srid))
    return NULL;
  /* The coordinates are finite and the SRID of a geography is geodetic, so
   * the instants are made from the coordinates without testing them again,
   * written in one block, each in a slot of the size of a point instant */
  size_t slot = DOUBLE_PAD(tpointinst_coords_size(hasz));
  char *block = palloc(slot * count);
  TInstant **instants = palloc(sizeof(TInstant *) * count);
  for (int i = 0; i < count; i ++)
  {
    instants[i] = (TInstant *) (block + slot * i);
    /* The first point is written whole, the others with its header */
    tpointinst_coords_set(instants[i], i ? instants[0] : NULL, xcoords[i],
      ycoords[i], hasz ? zcoords[i] : 0.0, hasz, geodetic, srid, times[i]);
  }
  TSequence *result = tsequence_make(instants, count, lower_inc, upper_inc,
    interp, normalize);
  pfree(instants); pfree(block);
  return result;
}

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a copy of a temporal sequence
 * @param[in] seq Temporal sequence
 */
TSequence *
tsequence_copy(const TSequence *seq)
{
  assert(seq);
  TSequence *result = palloc0(VARSIZE(seq));
  memcpy(result, seq, VARSIZE(seq));
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal discrete sequence from a base value and a
 * timestamptz set
 * @param[in] value Value
 * @param[in] temptype Temporal type
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 * etc.
 */
TSequence *
tsequence_from_base_tstzset(Datum value, MeosType temptype, const Set *s)
{
  assert(s); assert(s->settype == T_TSTZSET);
  /* A value that an instant cannot hold leaves nothing to construct */
  if (! ensure_valid_tinstant_value(value, temptype))
    return NULL;
  TInstant **instants = palloc(sizeof(TInstant *) * s->count);
  for (int i = 0; i < s->count; i++)
    instants[i] = tinstant_make_intl(value, temptype,
      DatumGetTimestampTz(SET_VAL_N(s, i)));
  return tsequence_make_free(instants, s->count, true, true, DISCRETE,
    NORMALIZE_NO);
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_constructor
 * @brief Return a temporal sequence from a base value and a timestamptz span
 * @param[in] value Value
 * @param[in] temptype Temporal type
 * @param[in] s Span
 * @param[in] interp Interpolation
 */
TSequence *
tsequence_from_base_tstzspan(Datum value, MeosType temptype, const Span *s,
  interpType interp)
{
  assert(s);
  /* A value that an instant cannot hold leaves nothing to construct */
  if (! ensure_valid_tinstant_value(value, temptype))
    return NULL;
  int count = 1;
  TInstant *instants[2];
  instants[0] = tinstant_make_intl(value, temptype, s->lower);
  if (s->lower != s->upper)
  {
    instants[1] = tinstant_make_intl(value, temptype, s->upper);
    count = 2;
  }
  TSequence *result = tsequence_make(instants, count, s->lower_inc,
    s->upper_inc, interp, NORMALIZE_NO);
  pfree(instants[0]);
  if (count == 2)
    pfree(instants[1]);
  return result;
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal boolean sequence from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] interp Interpolation
 */
inline TSequence *
tboolseq_in(const char *str, interpType interp)
{
  return tsequence_in(str, T_TBOOL, interp);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal integer sequence from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] interp Interpolation
 */
inline TSequence *
tintseq_in(const char *str, interpType interp)
{
  return tsequence_in(str, T_TINT, interp);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal big integer sequence from its Well-Known Text
 * (WKT) representation
 * @param[in] str String
 * @param[in] interp Interpolation
 */
inline TSequence *
tbigintseq_in(const char *str, interpType interp)
{
  return tsequence_in(str, T_TBIGINT, interp);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal float sequence from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] interp Interpolation
 */
inline TSequence *
tfloatseq_in(const char *str, interpType interp)
{
  return tsequence_in(str, T_TFLOAT, interp);
}

/**
 * @ingroup meos_internal_temporal_inout
 * @brief Return a temporal text sequence from its Well-Known Text (WKT)
 * representation
 * @param[in] str String
 * @param[in] interp Interpolation
 */
inline TSequence *
ttextseq_in(const char *str, interpType interp)
{
  return tsequence_in(str, T_TTEXT, interp);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal boolean discrete sequence from a boolean and a
 * timestamptz set
 * @param[in] b Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
tboolseq_from_base_tstzset(bool b, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  return tsequence_from_base_tstzset(BoolGetDatum(b), T_TBOOL, s);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal integer discrete sequence from an integer and a
 * timestamptz set
 * @param[in] i Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
tintseq_from_base_tstzset(int i, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  return tsequence_from_base_tstzset(Int32GetDatum(i), T_TINT, s);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal big integer discrete sequence from a big integer
 * and a timestamptz set
 * @param[in] i Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
tbigintseq_from_base_tstzset(int64 i, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  return tsequence_from_base_tstzset(Int64GetDatum(i), T_TBIGINT, s);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal float discrete sequence from a float and a
 * timestamptz set
 * @param[in] d Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
tfloatseq_from_base_tstzset(double d, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSET(s, NULL);
  if (! ensure_finite(d))
    return NULL;
  return tsequence_from_base_tstzset(Float8GetDatum(d), T_TFLOAT, s);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal text discrete sequence from a text and a
 * timestamptz set
 * @param[in] txt Value
 * @param[in] s Set
 * @csqlfn #Tsequence_from_base_tstzset()
 */
TSequence *
ttextseq_from_base_tstzset(const text *txt, const Set *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(txt, NULL); VALIDATE_TSTZSET(s, NULL);
  return tsequence_from_base_tstzset(PointerGetDatum(txt), T_TTEXT, s);
}

/*****************************************************************************/

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal boolean sequence from a boolean and a timestamptz
 * span
 * @param[in] b Value
 * @param[in] s Span
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
tboolseq_from_base_tstzspan(bool b, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  return tsequence_from_base_tstzspan(BoolGetDatum(b), T_TBOOL, s, STEP);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal integer sequence from an integer and a timestamptz
 * span
 * @param[in] i Value
 * @param[in] s Span
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
tintseq_from_base_tstzspan(int i, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  return tsequence_from_base_tstzspan(Int32GetDatum(i), T_TINT, s, STEP);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal big integer sequence from a big integer and a
 * timestamptz span
 * @param[in] i Value
 * @param[in] s Span
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
tbigintseq_from_base_tstzspan(int64 i, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  return tsequence_from_base_tstzspan(Int64GetDatum(i), T_TBIGINT, s, STEP);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal float sequence from a float and a timestamptz
 * span
 * @param[in] d Value
 * @param[in] s Span
 * @param[in] interp Interpolation
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
tfloatseq_from_base_tstzspan(double d, const Span *s, interpType interp)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  if (! ensure_finite(d))
    return NULL;
  return tsequence_from_base_tstzspan(Float8GetDatum(d), T_TFLOAT, s, interp);
}

/**
 * @ingroup meos_temporal_constructor
 * @brief Return a temporal text sequence from a text and a timestamptz span
 * @param[in] txt Value
 * @param[in] s Span
 * @csqlfn #Tsequence_from_base_tstzspan()
 */
TSequence *
ttextseq_from_base_tstzspan(const text *txt, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_TSTZSPAN(s, NULL);
  VALIDATE_NOT_NULL(txt, NULL);
  return tsequence_from_base_tstzspan(PointerGetDatum(txt), T_TTEXT, s, STEP);
}

/*****************************************************************************
 * Transformation functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a copy of a temporal sequence without any extra storage space
 * @param[in] seq Temporal sequence
 */
TSequence *
tsequence_compact(const TSequence *seq)
{
  assert(seq);
  /* Return a copy of a temporal sequence if there is no free space */
  if (seq->count == seq->maxcount)
    return tsequence_copy(seq);

  /* Compute the new total size of the sequence and allocate memory for it */
  size_t bboxsize_extra = seq->bboxsize - sizeof(Span);
  /* Size of composing instants */
  size_t insts_size = 0;
  for (int i = 0; i < seq->count; i++)
    insts_size += DOUBLE_PAD(VARSIZE(TSEQUENCE_INST_N(seq, i)));
  size_t seqsize = DOUBLE_PAD(sizeof(TSequence)) + bboxsize_extra +
    sizeof(size_t) * seq->count;
  /* Create the sequence */
  TSequence *result = palloc0(seqsize + insts_size);
  /* Copy until the last used element of the offsets array */
  memcpy(result, seq, seqsize);
  /* Set the size and maxcount of the compacted sequence */
  SET_VARSIZE(result, seqsize + insts_size);
  result->maxcount = seq->count;
  /* Copy the instants */
  memcpy(((char *) result) + seqsize, (char *) TSEQUENCE_INST_N(seq, 0),
    insts_size);
#if DEBUG_EXPAND
  meos_error(WARNING, 0, " Sequence -> %d ", seq->count);
#endif
  return result;
}

#if MEOS
/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence restarted by keeping only the last n
 * instants
 * @param[in,out] seq Temporal sequence
 * @param[in] count Number of instants to keep
 */
void
tsequence_restart(TSequence *seq, int count)
{
  assert(seq);
  assert (count > 0 && count < seq->count);
  /* Instantaneous sequence */
  if (seq->count == 1)
    return;

  /* General case */
  TInstant *first = (TInstant *) TSEQUENCE_INST_N(seq, 0);
  const TInstant *last_n;
  size_t inst_size = 0;
  /* Compute the size of the instants to be copied */
  for (int i = 0; i < count; i++)
  {
    last_n = TSEQUENCE_INST_N(seq, seq->count - i - 1);
    inst_size += DOUBLE_PAD(VARSIZE(last_n));
  }
  /* Copy the last instants at the beginning */
  last_n = TSEQUENCE_INST_N(seq, seq->count - count);
  memcpy(first, last_n, inst_size);
  /* Update the count and the bounding box */
  seq->count = count;
  size_t bboxsize = DOUBLE_PAD(temporal_bbox_size(seq->temptype));
  if (bboxsize != 0)
    tsequence_compute_bbox(seq);
  return;
}
#endif /* MEOS */

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a subsequence of a temporal sequence specified by two instants
 * @param[in] seq Temporal sequence
 * @param[in] origin,to Indexes of the first and the last instant kept
 * @param[in] lower_inc,upper_inc True when the bounds are inclusive
 */
TSequence *
tsequence_subseq(const TSequence *seq, int origin, int to, bool lower_inc,
  bool upper_inc)
{
  assert(seq);
  assert (origin <= to && origin >= 0 && to >= 0 && origin < seq->count &&
    to < seq->count);
  /* General case */
  int count = to - origin + 1;
  TInstant **instants = palloc(sizeof(TInstant *) * count);
  for (int i = 0; i < count; i++)
    instants[i] = (TInstant *) TSEQUENCE_INST_N(seq, i + origin);
  TSequence *result = tsequence_make(instants, count, lower_inc, upper_inc,
    MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE_NO);
  pfree(instants);
  return result;
}

/*****************************************************************************/

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal instant transformed into a temporal sequence
 * @param[in] inst Temporal instant
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequence()
 */
TSequence *
tinstant_as_tsequence(const TInstant *inst, interpType interp)
{
  assert(inst);
  return tsequence_make((TInstant **) &inst, 1, true, true, interp,
    NORMALIZE_NO);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal instant transformed into a temporal sequence
 * @param[in] inst Temporal instant
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_as_tsequence()
 */
TSequence *
tinstant_to_tsequence_free(TInstant *inst, interpType interp)
{
  assert(inst);
  TSequence *result = tinstant_as_tsequence((const TInstant *) inst, interp);
  pfree(inst);
  return result;
}

/*****************************************************************************/

/**
 * @brief Transform a temporal discrete sequence to a given interpolation
 */
Temporal *
tdiscseq_set_interp(const TSequence *seq, interpType interp)
{
  assert(seq); assert(MEOS_FLAGS_DISCRETE_INTERP(seq->flags));
  /* If the requested interpolation is discrete return a copy */
  if (interp == DISCRETE)
    return (Temporal *) tsequence_copy(seq);

  const TInstant *inst;
  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    inst = TSEQUENCE_INST_N(seq, 0);
    return (Temporal *) tsequence_make((TInstant **) &inst, 1, true, true,
      interp, NORMALIZE_NO);
  }

  /* General case */
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    inst = TSEQUENCE_INST_N(seq, i);
    sequences[i] = tinstant_as_tsequence(inst, interp);
  }
  return (Temporal *) tsequenceset_make_free(sequences, seq->count,
    NORMALIZE_NO);
}

/**
 * @brief Return a temporal sequence transformed into discrete interpolation
 */
TSequence *
tcontseq_to_discrete(const TSequence *seq)
{
  assert(seq); assert(! MEOS_FLAGS_DISCRETE_INTERP(seq->flags));
  if (seq->count != 1)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot transform input value to a temporal discrete sequence");
    return NULL;
  }
  return tinstant_as_tsequence(TSEQUENCE_INST_N(seq, 0), DISCRETE);
}

/**
 * @brief Return a temporal sequence transformed to step interpolation
 */
TSequence *
tcontseq_to_step(const TSequence *seq)
{
  assert(seq);
  /* If the sequence has step interpolation return a copy */
  if (MEOS_FLAGS_STEP_INTERP(seq->flags))
    return tsequence_copy(seq);

  /* interp == LINEAR */
  MeosType basetype = temptype_basetype(seq->temptype);
  if ((seq->count > 2) ||
      (seq->count == 2 && ! datum_eq(
        tinstant_value_p(TSEQUENCE_INST_N(seq, 0)),
        tinstant_value_p(TSEQUENCE_INST_N(seq, 1)), basetype)))
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_VALUE,
      "Cannot transform input value to step interpolation");
    return NULL;
  }

  TInstant *instants[2];
  for (int i = 0; i < seq->count; i++)
    instants[i] = (TInstant *) TSEQUENCE_INST_N(seq, i);
  return tsequence_make(instants, seq->count, seq->period.lower_inc,
    seq->period.upper_inc, STEP, NORMALIZE_NO);
}

/**
 * @brief Return a temporal sequence with continuous base type transformed from
 * step to linear interpolation (iterator function)
 * @param[in] seq Temporal sequence
 * @param[out] result Array on which the pointers of the newly constructed
 * sequences are stored
 * @return Number of resulting sequences returned
 * @note This function is called for each sequence of a temporal sequence set.
 */
int
tstepseq_to_linear_iter(const TSequence *seq, TSequence **result)
{
  assert(temptype_supports_linear(seq->temptype));
  if (seq->count == 1)
  {
    result[0] = tsequence_copy(seq);
    MEOS_FLAGS_SET_INTERP(result[0]->flags, LINEAR);
    return 1;
  }

  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  Datum value1 = tinstant_value_p(inst1);
  const TInstant *inst2 = NULL; /* keep compiler quiet */
  Datum value2;
  bool lower_inc = seq->period.lower_inc;
  int nseqs = 0;
  MeosType basetype = temptype_basetype(seq->temptype);
  for (int i = 1; i < seq->count; i++)
  {
    inst2 = TSEQUENCE_INST_N(seq, i);
    value2 = tinstant_value_p(inst2);
    TInstant *instants[2];
    instants[0] = (TInstant *) inst1;
    instants[1] = tinstant_make_intl(value1, seq->temptype, inst2->t);
    bool upper_inc = (i == seq->count - 1) ? seq->period.upper_inc &&
      datum_eq(value1, value2, basetype) : false;
    result[nseqs++] = tsequence_make(instants, 2, lower_inc, upper_inc, LINEAR,
      NORMALIZE_NO);
    inst1 = inst2;
    value1 = value2;
    lower_inc = true;
    pfree(instants[1]);
  }
  if (seq->period.upper_inc)
  {
    value1 = tinstant_value_p(TSEQUENCE_INST_N(seq, seq->count - 2));
    value2 = tinstant_value_p(inst2);
    if (datum_ne(value1, value2, basetype))
      result[nseqs++] = tinstant_as_tsequence(inst2, LINEAR);
  }
  return nseqs;
}

/**
 * @brief Return a temporal sequence with continuous base type transformed from
 * step to linear interpolation
 * @param[in] seq Temporal sequence
 */
TSequenceSet *
tstepseq_to_linear(const TSequence *seq)
{
  assert(seq);
  TSequence **sequences = palloc(sizeof(TSequence *) * seq->count);
  int count = tstepseq_to_linear_iter(seq, sequences);
  return tsequenceset_make_free(sequences, count, NORMALIZE);
}

/**
 * @brief Return a temporal sequence transformed to linear interpolation
 */
Temporal *
tcontseq_to_linear(const TSequence *seq)
{
  assert(seq);
  /* If the sequence has linear interpolation return a copy */
  if (MEOS_FLAGS_LINEAR_INTERP(seq->flags))
    return (Temporal *) tsequence_copy(seq);

  /* interp == STEP */
  return (Temporal *) tstepseq_to_linear(seq);
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal value transformed to the given interpolation
 * @param[in] seq Temporal sequence
 * @param[in] interp Interpolation
 * @csqlfn #Temporal_set_interp()
 */
Temporal *
tsequence_set_interp(const TSequence *seq, interpType interp)
{
  assert(seq);
  if (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE)
    return tdiscseq_set_interp(seq, interp);

  if (interp == DISCRETE)
    return (Temporal *) tcontseq_to_discrete(seq);
  else if (interp == STEP)
    return (Temporal *) tcontseq_to_step(seq);
  else /* interp == LINEAR */
    return tcontseq_to_linear(seq);
}

/*****************************************************************************/

/**
 * @brief Shift and/or scale the values of the instants of a temporal sequence
 * (iterator function)
 * @note This function is called for each sequence of a temporal sequence set.
 * @return False when a value is the maximum of an integer type, which a
 * temporal integer cannot hold, as #tinstant_make refuses it
 */
bool
tnumberseq_shift_scale_value_iter(TSequence *seq, ShiftScale *state)
{
  Datum prev = (Datum) 0; /* make compiler quiet */
  for (int i = 0; i < seq->count; i++)
  {
    TInstant *inst = (TInstant *) TSEQUENCE_INST_N(seq, i);
    Datum value = datum_shift_scale(tinstant_value_p(inst), state);
    if (! ensure_span_bound_has_next(value, state->basetype))
      return false;
    tinstant_set(inst, value, inst->t);
    if (state->canmeet && ! state->meet && i > 0)
      state->meet = datum_eq(prev, value, state->basetype);
    prev = value;
  }
  /* The values of floats that meet can reach an exclusive bound of the box */
  const Span *s = &((TBox *) TSEQUENCE_BBOX_PTR(seq))->span;
  if (state->canmeet && state->basetype == T_FLOAT8 &&
      ! (s->lower_inc && s->upper_inc))
    tsequence_compute_bbox(seq);
  return true;
}

/**
 * @brief Return a temporal sequence normalized
 * @param[in] seq Temporal sequence
 */
TSequence *
tsequence_normalize(const TSequence *seq)
{
  assert(seq);
  int count;
  const TInstant **instants = tsequence_insts_p(seq, &count);
  TSequence *result = tsequence_make((TInstant **) instants, count,
    seq->period.lower_inc, seq->period.upper_inc,
    MEOS_FLAGS_GET_INTERP(seq->flags), NORMALIZE);
  pfree(instants);
  return result;
}

/**
 * @brief Shift and/or scale the timestamps of the instants of a temporal
 * sequence (iterator function), as #tnumberseq_shift_scale_value_iter does for
 * its values
 * @param[in,out] seq Temporal sequence
 * @param[in] state Structure set by #tstz_shift_scale_init
 * @note This function is called for each sequence of a temporal sequence set.
 * @return False, after raising an error, when two instants are given the same
 * timestamp
 */
bool
tsequence_shift_scale_time_iter(TSequence *seq, const ShiftScale *state)
{
  const TInstant *prev = NULL;
  for (int i = 0; i < seq->count; i++)
  {
    TInstant *inst = (TInstant *) TSEQUENCE_INST_N(seq, i);
    inst->t = DatumGetTimestampTz(datum_shift_scale(
      TimestampTzGetDatum(inst->t), state));
    if (state->canmeet && prev &&
        ! ensure_increasing_timestamps(prev, inst, false))
      return false;
    prev = inst;
  }
  return true;
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence whose value dimension is shifted and/or
 * scaled by two values
 * @param[in] seq Temporal sequence
 * @param[in] shift Value for shifting the temporal value
 * @param[in] width Width of the result
 * @param[in] hasshift True when the shift argument is given
 * @param[in] haswidth True when the width argument is given
 * @pre The width is greater than 0 if it is not NULL // TODO
 */
TSequence *
tnumberseq_shift_scale_value(const TSequence *seq, Datum shift, Datum width,
  bool hasshift, bool haswidth)
{
  assert(seq); assert(hasshift || haswidth);

  /* Copy the input sequence to the result */
  TSequence *result = tsequence_copy(seq);

  /* Shift and/or scale the bounding span */
  ShiftScale state;
  TBox *box = TSEQUENCE_BBOX_PTR(result);
  if (! numspan_shift_scale_iter(&box->span, shift, width, hasshift, haswidth,
        &state))
  {
    pfree(result);
    return NULL;
  }

  /* Shift and/or scale the result */
  if (! tnumberseq_shift_scale_value_iter(result, &state))
  {
    pfree(result);
    return NULL;
  }
  if (! state.meet || MEOS_FLAGS_GET_INTERP(result->flags) == DISCRETE)
    return result;
  /* Several values can meet after scaling */
  TSequence *normseq = tsequence_normalize(result);
  pfree(result);
  return normseq;
}

/**
 * @ingroup meos_internal_temporal_transf
 * @brief Return a temporal sequence shifted and/or scaled by two intervals
 * @param[in] seq Temporal sequence
 * @param[in] shift Interval for shift
 * @param[in] duration Interval for scale
 * @pre The duration is greater than 0 if it is not NULL
 * @csqlfn #Temporal_shift_time(), #Temporal_scale_time(),
 * #Temporal_shift_scale_time()
 */
TSequence *
tsequence_shift_scale_time(const TSequence *seq, const Interval *shift,
  const Interval *duration)
{
  assert(seq); assert(shift || duration);
  assert(! shift || ! INTERVAL_NOT_FINITE(shift));

  /* Copy the input sequence to the result */
  TSequence *result = tsequence_copy(seq);

  /* Shift and/or scale the bounding period and the instants */
  ShiftScale state;
  if (! tstzspan_shift_scale_iter(&result->period, shift, duration, &state) ||
      ! tsequence_shift_scale_time_iter(result, &state))
  {
    pfree(result);
    return NULL;
  }
  return result;
}

/*****************************************************************************
 * Accessor functions
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of (pointer to the) distinct values of a temporal
 * sequence
 * @param[in] seq Temporal sequence
 * @param[out] count Number of values in the resulting array
 * @return Array of values
 * @csqlfn #Temporal_valueset()
 */
Datum *
tsequence_values_p(const TSequence *seq, int *count)
{
  assert(seq); assert(count);
  Datum *result = palloc(sizeof(Datum *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    result[i] = tinstant_value_p(TSEQUENCE_INST_N(seq, i));
  if (seq->count > 1)
  {
    MeosType basetype = temptype_basetype(seq->temptype);
    datumarr_sort(result, seq->count, basetype);
    *count = datumarr_remove_duplicates(result, seq->count, basetype);
  }
  else
    *count = 1;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the base values of a temporal number sequence as a span set
 * @details For temporal floats with linear interpolation the result is a
 * singleton. Otherwise, the result is a span set composed of instantenous
 * spans, one for each distinct value.
 * @param[in] seq Temporal sequence
 * @csqlfn #Tnumber_valuespans()
 */
SpanSet *
tnumberseq_valuespans(const TSequence *seq)
{
  assert(seq);
  /* Temporal sequence number with linear interpolation */
  if (MEOS_FLAGS_LINEAR_INTERP(seq->flags))
  {
    Span span;
    memcpy(&span, &((TBox *) TSEQUENCE_BBOX_PTR(seq))->span, sizeof(Span));
    return span_to_spanset(&span);
  }

  /* Temporal sequence number with discrete or step interpolation */
  int count;
  MeosType basetype = temptype_basetype(seq->temptype);
  MeosType spantype = basetype_spantype(basetype);
  Datum *values = tsequence_values_p(seq, &count);
  Span *spans = palloc(sizeof(Span) * count);
  for (int i = 0; i < count; i++)
    span_set(values[i], values[i], true, true, basetype, spantype, &spans[i]);
  SpanSet *result = spanset_make_free(spans, count, NORMALIZE, ORDER_NO);
  pfree(values);
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the time frame of a temporal sequence as a span set
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_time()
 */
SpanSet *
tsequence_time(const TSequence *seq)
{
  assert(seq);
  /* Continuous sequence */
  if (! MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
    return span_to_spanset(&seq->period);

  /* Discrete sequence */
  Span *periods = palloc(sizeof(Span) * seq->count);
  for (int i = 0; i < seq->count; i++)
  {
    TimestampTz t = TSEQUENCE_INST_N(seq, i)->t;
    span_set(t, t, true, true, T_TIMESTAMPTZ, T_TSTZSPAN, &periods[i]);
  }
  return spanset_make_free(periods, seq->count, NORMALIZE_NO, ORDER_NO);
}

/**
 * @brief Return a pointer to the instant with minimum base value of a temporal
 * sequence
 * @details The function does not take into account whether the instant is at
 * an exclusive bound or not.
 * @param[in] seq Temporal sequence
 * @param[in] func Function used for the comparison
 */
const TInstant *
tsequence_minmax_inst_p(const TSequence *seq,
  bool (*func)(Datum, Datum, MeosType))
{
  assert(seq);
  Datum min = tinstant_value_p(TSEQUENCE_INST_N(seq, 0));
  int idx = 0;
  MeosType basetype = temptype_basetype(seq->temptype);
  for (int i = 1; i < seq->count; i++)
  {
    Datum value = tinstant_value_p(TSEQUENCE_INST_N(seq, i));
    if (func(value, min, basetype))
    {
      min = value;
      idx = i;
    }
  }
  return TSEQUENCE_INST_N(seq, idx);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the instant with minimum base value of a temporal
 * sequence
 * @details The function does not take into account whether the instant is at
 * an exclusive bound or not.
 * @param[in] seq Temporal sequence
 * @note The function is used, e.g., for computing the shortest line between
 * two temporal points from their temporal distance
 * @csqlfn #Temporal_min_instant()
 */
const TInstant *
tsequence_min_inst_p(const TSequence *seq)
{
  return tsequence_minmax_inst_p(seq, &datum_lt);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a pointer to the instant with minimum base value of a temporal
 * sequence
 * @details The function does not take into account whether the instant is at
 * an exclusive bound or not.
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_max_instant()
 */
const TInstant *
tsequence_max_inst_p(const TSequence *seq)
{
  return tsequence_minmax_inst_p(seq, &datum_gt);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return (a pointer to) the minimum base value of a temporal sequence
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_min_value()
 */
Datum
tsequence_min_val(const TSequence *seq)
{
  assert(seq);
  if (tnumber_type(seq->temptype))
  {
    TBox *box = TSEQUENCE_BBOX_PTR(seq);
    return box->span.lower;
  }

  MeosType basetype = temptype_basetype(seq->temptype);
  Datum result = tinstant_value_p(TSEQUENCE_INST_N(seq, 0));
  for (int i = 1; i < seq->count; i++)
  {
    Datum value = tinstant_value_p(TSEQUENCE_INST_N(seq, i));
    if (datum_lt(value, result, basetype))
      result = value;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return (a pointer to) the maximum base value of a temporal sequence
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_max_value()
 */
Datum
tsequence_max_val(const TSequence *seq)
{
  assert(seq);
  if (tnumber_type(seq->temptype))
  {
    TBox *box = TSEQUENCE_BBOX_PTR(seq);
    Datum max = box->span.upper;
    /* The upper bound of an integer span in canonical form is non exclusive */
    MeosType basetype = temptype_basetype(seq->temptype);
    if (basetype == T_INT4)
      max = Int32GetDatum(DatumGetInt32(max) - 1);
    else if (basetype == T_INT8)
      max = Int64GetDatum(DatumGetInt64(max) - 1);
    return max;
  }

  MeosType basetype = temptype_basetype(seq->temptype);
  Datum result = tinstant_value_p(TSEQUENCE_INST_N(seq, 0));
  for (int i = 1; i < seq->count; i++)
  {
    Datum value = tinstant_value_p(TSEQUENCE_INST_N(seq, i));
    if (datum_gt(value, result, basetype))
      result = value;
  }
  return result;
}

/**
 * @brief Return the average value of a temporal discrete sequence number
 * @param[in] seq Temporal sequence
 */
double
tnumberseq_avg_val(const TSequence *seq)
{
  assert(seq); assert(tnumber_type(seq->temptype));

  MeosType basetype = temptype_basetype(seq->temptype);
  double scale = tnumber_integral_scale(TSEQUENCE_BBOX_PTR(seq));
  double result = 0.0;
  for (int i = 0; i < seq->count; i++)
    result += datum_double(tinstant_value_p(TSEQUENCE_INST_N(seq, i)),
      basetype) * scale;
  return result / seq->count / scale;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the duration of a temporal sequence
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_duration()
 */
Interval *
tsequence_duration(const TSequence *seq)
{
  assert(seq);
  return tstzspan_duration(&seq->period);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument the time span of a temporal sequence
 * @param[in] seq Temporal sequence
 * @param[out] s Span
 */
void
tsequence_set_tstzspan(const TSequence *seq, Span *s)
{
  assert(seq); assert(s);
  memcpy(s, &seq->period, sizeof(Span));
  return;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return a singleton array of pointers to the sequence of a temporal
 * sequence
 * @param[in] seq Temporal sequence
 * @param[out] count Number of elements in the output array
 */
const TSequence **
tsequence_seqs(const TSequence *seq, int *count)
{
  assert(seq); assert(count);
  const TSequence **result = palloc(sizeof(TSequence *));
  result[0] = seq;
  *count = 1;
  return result;
}

/**
 * @brief Return the array of segments of a temporal sequence (iterator
 * function)
 * @param[in] seq Temporal sequence
 * @param[out] result Array on which the pointers of the newly constructed
 * segments are stored
 * @return Number of resulting sequences returned
 * @note This function is called for each sequence of a temporal sequence set
 */
int
tsequence_segments_iter(const TSequence *seq, TSequence **result)
{
  assert(! MEOS_FLAGS_DISCRETE_INTERP(seq->flags));
  /* Singleton sequence */
  if (seq->count == 1)
  {
    result[0] = tsequence_copy(seq);
    return 1;
  }

  /* General case */
  TInstant *instants[2];
  interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
  bool lower_inc = seq->period.lower_inc;
  TInstant *inst1, *inst2;
  int nseqs = 0;
  MeosType basetype = temptype_basetype(seq->temptype);
  for (int i = 1; i < seq->count; i++)
  {
    inst1 = (TInstant *) TSEQUENCE_INST_N(seq, i - 1);
    inst2 = (TInstant *) TSEQUENCE_INST_N(seq, i);
    instants[0] = inst1;
    instants[1] = (interp == LINEAR) ? inst2 :
      tinstant_make_intl(tinstant_value_p(inst1), seq->temptype, inst2->t);
    bool upper_inc;
    if (i == seq->count - 1 && (interp == LINEAR ||
      datum_eq(tinstant_value_p(inst1), tinstant_value_p(inst2), basetype)))
      upper_inc = seq->period.upper_inc;
    else
      upper_inc = false;
    result[nseqs++] = tsequence_make(instants, 2, lower_inc, upper_inc, interp,
      NORMALIZE_NO);
    if (interp != LINEAR)
      pfree(instants[1]);
    lower_inc = true;
  }
  if (interp != LINEAR && seq->period.upper_inc)
  {
    inst1 = (TInstant *) TSEQUENCE_INST_N(seq, seq->count - 1);
    inst2 = (TInstant *) TSEQUENCE_INST_N(seq, seq->count - 2);
    if (! datum_eq(tinstant_value_p(inst1), tinstant_value_p(inst2), basetype))
      result[nseqs++] = tinstant_as_tsequence(inst1, interp);
  }
  return nseqs;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of segments of a temporal sequence
 * @param[in] seq Temporal sequence
 * @param[out] count Number of elements in the output array
 */
TSequence **
tsequence_segments(const TSequence *seq, int *count)
{
  assert(seq); assert(count);
  TSequence **result = palloc(sizeof(TSequence *) * seq->count);

  /* Discrete sequence */
  if (MEOS_FLAGS_DISCRETE_INTERP(seq->flags))
  {
    /* Discrete sequence */
    interpType interp = MEOS_FLAGS_GET_CONTINUOUS(seq->flags) ? LINEAR : STEP;
    for (int i = 0; i < seq->count; i++)
      result[i] = tinstant_as_tsequence(TSEQUENCE_INST_N(seq, i), interp);
    *count = seq->count;
    return result;
  }

  /* Continuous sequence */
  *count = tsequence_segments_iter(seq, result);
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of pointers to distinct instants of a temporal
 * sequence
 * @param[in] seq Temporal sequence
 * @param[out] count Number of elements in the output array
 * @note By definition, all instants of a sequence are distinct. This not the
 * case for temporal sequence sets (see #tsequenceset_insts_p).
 */
const TInstant **
tsequence_insts_p(const TSequence *seq, int *count)
{
  assert(seq);
  const TInstant **result = palloc(sizeof(TInstant *) * seq->count);
  for (int i = 0; i < seq->count; i++)
    result[i] = TSEQUENCE_INST_N(seq, i);
  *count = seq->count;
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the start timestamptz of a temporal sequence
 * @note Reads the bounding period, since the caller may have only the header
 * of the value
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_start_timestamptz()
 */
TimestampTz
tsequence_start_timestamptz(const TSequence *seq)
{
  assert(seq);
  return DatumGetTimestampTz(seq->period.lower);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the end timestamptz of a temporal sequence
 * @note Reads the bounding period, since the caller may have only the header
 * of the value
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_end_timestamptz()
 */
TimestampTz
tsequence_end_timestamptz(const TSequence *seq)
{
  assert(seq);
  return DatumGetTimestampTz(seq->period.upper);
}

/**
 * @brief Return the array of timestamptz values of a temporal sequence
 * (iterator function)
 * @param[in] seq Temporal sequence
 * @param[out] times Timestamps
 * @note This function is called for each sequence of a temporal sequence set
 */
int
tsequence_timestamps_iter(const TSequence *seq, TimestampTz *times)
{
  assert(seq); assert(times);
  for (int i = 0; i < seq->count; i++)
    times[i] = TSEQUENCE_INST_N(seq, i)->t;
  return seq->count;
}

/**
 * @brief Return true if a temporal sequence with step interpolation keeps the
 * value of its n-th instant over a period, which is written in @p s
 * @details The value holds from the instant to the next one excluded, and the
 * value of the last instant holds at the instant alone, where the sequence
 * includes it. Only the ends of the sequence may be excluded, as its bounds
 * state. The timestamps alone are those of #tsequence_timestamps_iter
 * @param[in] seq Temporal sequence
 * @param[in] n Index of the instant
 * @param[out] s Period
 */
bool
tsequence_step_inst_period(const TSequence *seq, int n, Span *s)
{
  assert(seq); assert(s); assert(n >= 0 && n < seq->count);
  bool last = (n == seq->count - 1);
  bool lower_inc = (n > 0) || seq->period.lower_inc;
  bool upper_inc = last && seq->period.upper_inc;
  if (last && ! (lower_inc && upper_inc))
    return false;
  span_set(TimestampTzGetDatum(TSEQUENCE_INST_N(seq, n)->t),
    TimestampTzGetDatum(TSEQUENCE_INST_N(seq, last ? n : n + 1)->t),
    lower_inc, upper_inc, T_TIMESTAMPTZ, T_TSTZSPAN, s);
  return true;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the array of timestamps of a temporal sequence
 * @param[in] seq Temporal sequence
 * @param[out] count Number of elements in the output array
 * @post The output parameter @p count is equal to the number of instants of
 * the input temporal sequence
 * @csqlfn #Temporal_timestamps()
 */
TimestampTz *
tsequence_timestamps(const TSequence *seq, int *count)
{
  assert(seq); assert(count);
  TimestampTz *result = palloc(sizeof(TimestampTz) * seq->count);
  tsequence_timestamps_iter(seq, result);
  *count = seq->count;
  return result;
}

/*****************************************************************************
 * Value at timestamp function
 *****************************************************************************/

/**
 * @brief Return in the last argument the value of a temporal discrete sequence
 * at a timestamptz
 * @note In order to be compatible with the corresponding functions for
 * temporal sequences that need to interpolate the value, it is necessary to
 * return a copy of the value.
 */
bool
tdiscseq_value_at_timestamptz(const TSequence *seq, TimestampTz t,
  Datum *result)
{
  assert(seq); assert(result);
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE);
  int loc = tdiscseq_find_timestamptz(seq, t);
  if (loc < 0)
    return false;

  *result = tinstant_value(TSEQUENCE_INST_N(seq, loc));
  return true;
}

/**
 * @brief Return the base value of the segment of a temporal continuous
 * sequence at a timestamptz
 * @param[in] start,end Base values defining the segment
 * @param[in] temptype Temporal type
 * @param[in] lower, upper Timestamps defining the segment
 * @param[in] t Timestamp
 * @note The function creates a new value that must be freed
 */
Datum
tsegment_value_at_timestamptz(Datum start, Datum end, MeosType temptype,
  TimestampTz lower, TimestampTz upper, TimestampTz t)
{
  assert(lower < upper);
  MeosType basetype = temptype_basetype(temptype);
  /* Constant segment, or t is the lower bound and thus the start of the
   * segment, whose value is the start value */
  if (datum_eq(start, end, basetype) || lower == t)
    return datum_copy(start, basetype);

  /* t is equal to upper bound */
  if (upper == t)
    return datum_copy(end, basetype);

  /* Interpolation for types with linear interpolation */
  long double duration1 = (long double) (t - lower);
  long double duration2 = (long double) (upper - lower);
  long double ratio = duration1 / duration2;
  // TEST !!!! USED FOR ASSESSING FLOATING POINT PRECISION IN MEOS !!!
  // long double ratio = (double)(t - lower) / (double)(upper - lower);
  return datumsegm_interpolate(start, end, temptype, ratio);
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a copy of the value of a temporal
 * continuous sequence at a timestamptz
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @param[in] strict True if inclusive/exclusive bounds are taken into account
 * @param[out] result Result
 * @return Return true if the timestamp is contained in the temporal sequence
 */
bool
tcontseq_value_at_timestamptz(const TSequence *seq, TimestampTz t, bool strict,
  Datum *result)
{
  assert(seq); assert(result); 
  assert(! MEOS_FLAGS_DISCRETE_INTERP(seq->flags));

  const TInstant *inst;
  /* Return the value even when the timestamp is at an exclusive bound */
  if (! strict)
  {
    inst = TSEQUENCE_INST_N(seq, 0);
    /* Instantaneous sequence or t is at lower bound */
    if (inst->t == t)
    {
      *result = tinstant_value(inst);
      return true;
    }
    inst = TSEQUENCE_INST_N(seq, seq->count - 1);
    if (inst->t == t)
    {
      *result = tinstant_value(inst);
      return true;
    }
  }

  /* Bounding box test */
  if (! contains_span_timestamptz(&seq->period, t))
    return false;

  /* Instantaneous sequence */
  if (seq->count == 1)
  {
    *result = tinstant_value(TSEQUENCE_INST_N(seq, 0));
    return true;
  }

  /* General case */
  int n = tcontseq_find_timestamptz(seq, t);
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, n);
  if (t == inst1->t)
    *result = tinstant_value(inst1);
  else
  {
    interpType interp = MEOS_FLAGS_GET_INTERP(seq->flags);
    inst = TSEQUENCE_INST_N(seq, n + 1);
    Datum value1 = tinstant_value_p(inst1);
    Datum value2 = (interp == LINEAR) ? tinstant_value_p(inst) : value1;
    *result = tsegment_value_at_timestamptz(value1, value2, 
      inst1->temptype, inst1->t, inst->t, t);
  }
  return true;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return in the last argument a copy of the value of a temporal
 * sequence at a timestamptz (dispatch function)
 * @param[in] seq Temporal sequence
 * @param[in] t Timestamp
 * @param[in] strict True if inclusive/exclusive bounds are taken into account
 * @param[out] result Result
 * @return Return true if the timestamp is contained in the temporal sequence
 */
bool
tsequence_value_at_timestamptz(const TSequence *seq, TimestampTz t,
  bool strict, Datum *result)
{
  return (MEOS_FLAGS_GET_INTERP(seq->flags) == DISCRETE) ?
    tdiscseq_value_at_timestamptz(seq, t, result) :
    tcontseq_value_at_timestamptz(seq, t, strict, result);
}

/*****************************************************************************
 * Synchronization functions
 *****************************************************************************/

/**
 * @brief Synchronize two temporal sequences
 * @details The resulting values are composed of denormalized sequences
 * covering the intersection of their time spans. The argument @p crossings
 * determines whether potential crossings between successive pair of instants
 * are added. Crossings are only added when at least one of the sequences has
 * linear interpolation.
 * @param[in] seq1,seq2 Input values
 * @param[in] crossings True if turning points are added in the segments
 * @param[out] sync1,sync2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
synchronize_tsequence_tsequence(const TSequence *seq1, const TSequence *seq2,
  TSequence **sync1, TSequence **sync2, bool crossings)
{
  assert(seq1); assert(seq2);
  assert(sync1); assert(sync2);
  /* The temporal types of the arguments may be different */
  /* Test whether the bounding period of the two temporal values overlap */
  Span inter;
  if (! inter_span_span(&seq1->period, &seq2->period, &inter))
    return false;

  interpType interp1 = MEOS_FLAGS_GET_INTERP(seq1->flags);
  interpType interp2 = MEOS_FLAGS_GET_INTERP(seq2->flags);
  TInstant *inst1, *inst2;

  /* If the two sequences intersect at an instant */
  if (inter.lower == inter.upper)
  {
    inst1 = tsequence_at_timestamptz(seq1, inter.lower);
    inst2 = tsequence_at_timestamptz(seq2, inter.lower);
    *sync1 = tinstant_as_tsequence(inst1, interp1);
    *sync2 = tinstant_as_tsequence(inst2, interp2);
    pfree(inst1); pfree(inst2);
    return true;
  }

  /*
   * General case
   * seq1 =  ... *     *   *   *      *>
   * seq2 =       <*            *     * ...
   * sync1 =      <X C * C * C X C X C *>
   * sync2 =      <* C X C X C * C * C X>
   * where X are values added for synchronization and C are values added
   * for the crossings
   */
  inst1 = (TInstant *) TSEQUENCE_INST_N(seq1, 0);
  inst2 = (TInstant *) TSEQUENCE_INST_N(seq2, 0);
  int i = 0, j = 0, ninsts = 0, nfree = 0;
  if (inst1->t < DatumGetTimestampTz(inter.lower))
  {
    i = tcontseq_find_timestamptz(seq1, inter.lower) + 1;
    inst1 = (TInstant *) TSEQUENCE_INST_N(seq1, i);
  }
  else if (inst2->t < DatumGetTimestampTz(inter.lower))
  {
    j = tcontseq_find_timestamptz(seq2, inter.lower) + 1;
    inst2 = (TInstant *) TSEQUENCE_INST_N(seq2, j);
  }
  int count = (seq1->count - i + seq2->count - j) * 2;
  TInstant **instants1 = palloc(sizeof(TInstant *) * count);
  TInstant **instants2 = palloc(sizeof(TInstant *) * count);
  TInstant **tofree = palloc(sizeof(TInstant *) * count * 2);
  MeosType basetype1 = temptype_basetype(seq1->temptype);
  MeosType basetype2 = temptype_basetype(seq2->temptype);
  while (i < seq1->count && j < seq2->count &&
    (inst1->t <= DatumGetTimestampTz(inter.upper) ||
     inst2->t <= DatumGetTimestampTz(inter.upper)))
  {
    int cmp = timestamptz_cmp_internal(inst1->t, inst2->t);
    if (cmp == 0)
    {
      i++; j++;
    }
    else if (cmp < 0)
    {
      /* Interpolate seq2 at inst1->t on its current segment [j-1, j], known
       * from the merge position, avoiding a per-instant binary search */
      i++;
      inst2 = tsegment_at_timestamptz(TSEQUENCE_INST_N(seq2, j - 1), inst2,
        interp2, inst1->t);
      tofree[nfree++] = inst2;
    }
    else
    {
      /* Interpolate seq1 at inst2->t on its current segment [i-1, i] */
      j++;
      inst1 = tsegment_at_timestamptz(TSEQUENCE_INST_N(seq1, i - 1), inst1,
        interp1, inst2->t);
      tofree[nfree++] = inst1;
    }
    /* If not the first instant add potential crossing before adding the new
       instants */
    if (crossings && (interp1 == LINEAR || interp2 == LINEAR) && ninsts > 0)
    {
      Datum start1 = tinstant_value_p(instants1[ninsts - 1]);
      Datum start2 = tinstant_value_p(instants2[ninsts - 1]);
      Datum end1 = tinstant_value_p(inst1);
      Datum end2 = tinstant_value_p(inst2);
      TimestampTz lower = instants1[ninsts - 1]->t, upper = inst2->t;
      TimestampTz tpt1, tpt2;
      int cross = tsegment_intersection(start1, end1, start2, end2,
        seq1->temptype, lower, upper, &tpt1, &tpt2);
      if (cross)
      {
        /* The two sequences take one value at the crossing, which both
         * instants copy before it is freed */
        Datum tpvalue1 = tsegment_value_at_timestamptz(start1, end1,
          inst1->temptype, lower, upper, tpt1);
        instants1[ninsts] = tofree[nfree++] = tinstant_make_intl(tpvalue1,
          seq1->temptype, tpt1);
        instants2[ninsts++] = tofree[nfree++] = tinstant_make_free(tpvalue1,
          seq2->temptype, tpt1);
      }
    }
    instants1[ninsts] = inst1; instants2[ninsts++] = inst2;
    if (i == seq1->count || j == seq2->count)
      break;
    inst1 = (TInstant *) TSEQUENCE_INST_N(seq1, i);
    inst2 = (TInstant *) TSEQUENCE_INST_N(seq2, j);
  }
  /* We are sure that ninsts != 0 due to the period intersection test above */
  /* The last two values of sequences with step interpolation and
     exclusive upper bound must be equal */
  if (! inter.upper_inc && ninsts > 1 && (interp1 != LINEAR) &&
      datum_ne(tinstant_value_p(instants1[ninsts - 2]),
        tinstant_value_p(instants1[ninsts - 1]), basetype1))
  {
    instants1[ninsts - 1] = tinstant_make_intl(tinstant_value_p(instants1[ninsts - 2]),
      instants1[ninsts - 1]->temptype, instants1[ninsts - 1]->t);
    tofree[nfree++] = instants1[ninsts - 1];
  }
  if (! inter.upper_inc && ninsts > 1 && (interp2 != LINEAR) &&
      datum_ne(tinstant_value_p(instants2[ninsts - 2]),
        tinstant_value_p(instants2[ninsts - 1]), basetype2))
  {
    instants2[ninsts - 1] = tinstant_make_intl(tinstant_value_p(instants2[ninsts - 2]),
      instants2[ninsts - 1]->temptype, instants2[ninsts - 1]->t);
    tofree[nfree++] = instants2[ninsts - 1];
  }
  /* The instants are those of two valid sequences or are interpolated in
   * their segments, so the arrays are asserted valid, not tested again */
  assert(tsequence_make_valid(instants1, ninsts, inter.lower_inc,
    inter.upper_inc, interp1));
  assert(tsequence_make_valid(instants2, ninsts, inter.lower_inc,
    inter.upper_inc, interp2));
  *sync1 = tsequence_make_exp1(instants1, ninsts, ninsts, inter.lower_inc,
    inter.upper_inc, interp1, NORMALIZE_NO, NULL);
  *sync2 = tsequence_make_exp1(instants2, ninsts, ninsts, inter.lower_inc,
    inter.upper_inc, interp2, NORMALIZE_NO, NULL);

  pfree_array((void **) tofree, nfree);
  pfree(instants1); pfree(instants2);

  return true;
}

/*****************************************************************************
 * Intersection functions
 *****************************************************************************/

/**
 * @brief Temporally intersect two temporal discrete sequences
 * @param[in] seq1,seq2 Input values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time
 */
bool
intersection_tdiscseq_tdiscseq(const TSequence *seq1, const TSequence *seq2,
  TSequence **inter1, TSequence **inter2)
{
  assert(seq1); assert(seq2);
  assert(inter1); assert(inter2);
  /* The temporal types of the arguments may be different */
  /* Bounding period test */
  if (! overlaps_span_span(&seq1->period, &seq2->period))
    return false;

  int count = Min(seq1->count, seq2->count);
  TInstant **instants1 = palloc(sizeof(TInstant *) * count);
  TInstant **instants2 = palloc(sizeof(TInstant *) * count);
  int i = 0, j = 0, ninsts = 0;
  const TInstant *inst1 = TSEQUENCE_INST_N(seq1, i);
  const TInstant *inst2 = TSEQUENCE_INST_N(seq2, j);
  while (i < seq1->count && j < seq2->count)
  {
    int cmp = timestamptz_cmp_internal(inst1->t, inst2->t);
    if (cmp == 0)
    {
      instants1[ninsts] = (TInstant *) inst1;
      instants2[ninsts++] = (TInstant *) inst2;
      inst1 = TSEQUENCE_INST_N(seq1, ++i);
      inst2 = TSEQUENCE_INST_N(seq2, ++j);
    }
    else if (cmp < 0)
      inst1 = TSEQUENCE_INST_N(seq1, ++i);
    else
      inst2 = TSEQUENCE_INST_N(seq2, ++j);
  }
  if (ninsts != 0)
  {
    *inter1 = tsequence_make(instants1, ninsts, true, true, DISCRETE,
      NORMALIZE_NO);
    *inter2 = tsequence_make(instants2, ninsts, true, true, DISCRETE,
      NORMALIZE_NO);
  }

  pfree(instants1); pfree(instants2);
  return ninsts != 0;
}

/**
 * @brief Temporally intersect two temporal sequences
 * @param[in] seq1,seq2 Input values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time.
 */
bool
intersection_tcontseq_tdiscseq(const TSequence *seq1, const TSequence *seq2,
  TSequence **inter1, TSequence **inter2)
{
  assert(seq1); assert(seq2);
  assert(inter1); assert(inter2);
  /* The temporal types of the arguments may be different */
  /* Test whether the bounding period of the two temporal values overlap */
  if (! overlaps_span_span(&seq1->period, &seq2->period))
    return false;

  TInstant **instants1 = palloc(sizeof(TInstant *) * seq2->count);
  TInstant **instants2 = palloc(sizeof(TInstant *) * seq2->count);
  int ninsts = 0;
  for (int i = 0; i < seq2->count; i++)
  {
    const TInstant *inst = TSEQUENCE_INST_N(seq2, i);
    if (contains_span_timestamptz(&seq1->period, inst->t))
    {
      instants1[ninsts] = tsequence_at_timestamptz(seq1, inst->t);
      instants2[ninsts++] = (TInstant *) inst;
    }
    if (DatumGetTimestampTz(seq1->period.upper) < inst->t)
      break;
  }
  /* The periods may overlap while no instant lies in the continuous sequence */
  if (ninsts == 0)
  {
    pfree(instants1); pfree(instants2);
    return false;
  }
  *inter1 = tsequence_make_free(instants1, ninsts, true, true, DISCRETE,
    MERGE_NO);
  *inter2 = tsequence_make(instants2, ninsts, true, true, DISCRETE, MERGE_NO);
  pfree(instants2);
  return true;
}

/**
 * @brief Temporally intersect two temporal values
 * @param[in] seq1,seq2 Temporal values
 * @param[out] inter1,inter2 Output values
 * @return Return false if the input values do not overlap on time.
 */
inline bool
intersection_tdiscseq_tcontseq(const TSequence *seq1, const TSequence *seq2,
  TSequence **inter1, TSequence **inter2)
{
  return intersection_tcontseq_tdiscseq(seq2, seq1, inter2, inter1);
}

/*****************************************************************************
 * Compute the intersection, if any, of a segment of a temporal sequence and
 * a value. The functions only return true when there is an intersection at
 * the middle of the segment, i.e., they return false if they intersect at a
 * bound. When they return true, they also return in the output parameter
 * the intersection timestampt t. The value taken by the segment and the
 * target value are equal up to the floating point precision.
 * There is no need to add functions for DoubleN, which are used for computing
 * avg and centroid aggregates, since these computations are based on sum and
 * thus they do not need to add intermediate points.
 *****************************************************************************/

/**
 * @brief Return 1 or 2 if a temporal segment intersects a base value during
 * the period defined by the output timestamps, return 0 otherwise
 * @param[in] start,end Values defining the segment
 * @param[in] value Value to locate
 * @param[in] temptype Temporal type
 * @param[in] lower,upper Timestamps defining the segment
 * @param[out] t1,t2 Timestamps defining the resulting period, equal, strictly
 * between the bounds
 * @return Return 0 if the value is equal to the first or the last instant,
 * or where the instant dating the intersection is a bound
 * @details A segment meets a value as it meets the segment standing still at
 * that value. A float crossing and its instant are decided exactly
 * (#tfloatsegm_crossing), a planar point meeting likewise
 * (#tgeompointsegm_crossing), and a geography point meets the value where
 * the doubles of the ends prove it (#tgeogpointsegm_crossing), a pose, the
 * pose of a rigid geometry included, where the segment standing still at it
 * meets the segment (#posesegms_meet), and a pose chain link by link
 * (#posechainsegm_meet), each decided exactly and dated at the
 * microsecond nearest to it. The other types locate the value on the
 * segment (#datumsegm_locate) and date it by the fraction of the period
 * truncated to the microsecond; an instant that is a bound belongs to the
 * bound, where the callers compare the values of the segment, as
 * #tsegment_intersection drops it
 * @note The function is used in the lifting infrastructure for determining
 * whether a temporal segment intersects a value
 */
int
tsegment_intersection_value(Datum start, Datum end, Datum value,
  MeosType temptype, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2)
{
  assert(lower < upper); assert(t1); assert(t2);
  MeosType basetype = temptype_basetype(temptype);
  /* A float crossing and its instant are decided exactly, a value at a bound
   * answering 0 */
  if (basetype == T_FLOAT8)
  {
    if (! tfloatsegm_crossing(DatumGetFloat8(start), DatumGetFloat8(end),
        DatumGetFloat8(value), lower, upper, t1))
      return 0;
    *t2 = *t1;
    return 1;
  }
  if (datum_eq(value, start, basetype) || datum_eq(value, end, basetype))
    return 0;
  /* A point meets the value where the segment standing still at it meets
   * the segment, decided on the doubles of the ends */
  if (temptype == T_TGEOMPOINT || temptype == T_TGEOGPOINT)
  {
    if (! (temptype == T_TGEOMPOINT ?
        tgeompointsegm_crossing(start, end, value, value, lower, upper, t1) :
        tgeogpointsegm_crossing(start, end, value, value, lower, upper, t1)))
      return 0;
    *t2 = *t1;
    return 1;
  }
#if CBUFFER
  /* A circular buffer meets the value as a point with Z of its centre and
   * radius does */
  if (temptype == T_TCBUFFER)
  {
    if (! tcbuffersegm_crossing(start, end, value, value, lower, upper, t1))
      return 0;
    *t2 = *t1;
    return 1;
  }
#endif /* CBUFFER */
#if NPOINT
  /* A network point meets the value where the segment standing still at it
   * meets the segment, on one route where their positions cross
   * (#tnpointsegm_crossing) */
  if (temptype == T_TNPOINT)
  {
    if (! tnpointsegm_crossing(start, end, value, value, lower, upper, t1))
      return 0;
    *t2 = *t1;
    return 1;
  }
#endif /* NPOINT */
#if POSE
  /* A pose, of a temporal pose or of a temporal rigid geometry, meets the
   * value where the segment standing still at it meets the segment
   * (#posesegms_meet) */
  if (basetype == T_POSE)
    return tposesegm_intersection_value(start, end, value, lower, upper, t1,
      t2);
  /* A pose chain meets the value where the segment standing still at it
   * meets the segment, every link at once (#posechainsegm_meet) */
  if (temptype == T_TPOSECHAIN)
    return tposechainsegm_intersection_value(start, end, value, lower, upper,
      t1, t2);
#endif /* POSE */
#if POINTCLOUD
  /* A point cloud point meets the value where the segment standing still at
   * it meets the segment, every dimension of the schema at once */
  if (temptype == T_TPCPOINT)
  {
    if (! tpcpointsegm_crossing(start, end, value, value, lower, upper, t1))
      return 0;
    *t2 = *t1;
    return 1;
  }
#endif /* POINTCLOUD */

  double fraction = datumsegm_locate(start, end, value, basetype);
  if (fraction < 0.0)
    return 0;
  *t1 = lower + (TimestampTz) ((double) (upper - lower) * fraction);
  if (*t1 <= lower || *t1 >= upper)
    return 0;
  *t2 = *t1;
  return 1;
}

/*****************************************************************************/

/**
 * Compute the intersection, if any, of two segments of temporal sequences.
 * These functions suppose that the instants are synchronized, i.e.,
 * `start1->t = start2->t` and `end1->t = end2->t`.
 * The functions return true if there is an intersection at the middle of
 * the segments, i.e., they return false if they intersect at a bound. If
 * they return true, they also return in the output parameter t the
 * intersection timestamp. The two values taken by the segments at the
 * intersection timestamp t are equal up to the floating point precision.
 * For the temporal point case we cannot use the PostGIS functions
 * `lw_dist2d_seg_seg` and `lw_dist3d_seg_seg` since they do not take time
 * into consideration and would return, e.g., that the two segments
 * `[Point(1 1)@t1, Point(3 3)@t2]` and `[Point(3 3)@t1, Point(1 1)@t2]`
 * intersect at `Point(1 1)`, instead of `Point(2 2)`.
 * These functions are used to add intermediate points when lifting
 * operators, in particular for temporal comparisons such as
 * `tfloat <comp> tfloat` where `<comp>` is `<`, `<=`, ... since the
 * comparison changes its value before/at/after the intersection point.
 */

/**
 * @brief Return 1 if two temporal number segments cross strictly inside their
 * period, dated in the output arguments by the microsecond nearest to the
 * crossing, return 0 otherwise
 * @details The crossing and its instant are decided exactly as
 * #tnumbersegm_crossing decides them, inline, so the instant is strictly
 * between the bounds
 * @param[in] start1,end1 Values defining the first segment
 * @param[in] start2,end2 Values defining the second segment
 * @param[in] basetype Base type of the values
 * @param[in] lower,upper Timestamps defining the segments
 * @param[out] t1,t2 Timestamps defining the resulting period, equal
 */
int
tnumbersegm_intersection(Datum start1, Datum end1, Datum start2, Datum end2,
  MeosType basetype, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2)
{
  assert(lower < upper); assert(t1); assert(t2);
  if (! floatsegm_crossing(datum_double(start1, basetype),
      datum_double(end1, basetype), datum_double(start2, basetype),
      datum_double(end2, basetype), lower, upper, t1))
    return 0;
  *t2 = *t1;
  return 1;
}

/**
 * @brief Return true where #tsegment_intersection decides that two segments
 * of a temporal type take one value at the instant it returns, so that the
 * function reads that one value there
 * @details Two float segments cross where their values are one
 * (#floatsegm_crossing), two point segments meet where their positions are
 * one (#tgeompointsegm_meet, #tgeogpointsegm_intersection), two circular
 * buffer segments where their centres and radii are one
 * (#tcbuffersegm_crossing), two network point segments where their routes
 * are one and their positions cross (#tnpointsegm_crossing), two point cloud
 * point segments where every dimension of their schema is one
 * (#tpcpointsegm_crossing), two pose segments where their positions and
 * orientations are one (#posesegms_meet), and two pose chain segments where
 * every pair of their links is (#posechainsegm_meet), each decided exactly;
 * the values interpolated at the microsecond dating it differ by their
 * rounding
 */
bool
tsegment_meet_decided(MeosType temptype)
{
  if (temptype == T_TFLOAT || tpoint_type(temptype))
    return true;
#if CBUFFER
  if (temptype == T_TCBUFFER)
    return true;
#endif
#if NPOINT
  if (temptype == T_TNPOINT)
    return true;
#endif
#if POINTCLOUD
  if (temptype == T_TPCPOINT)
    return true;
#endif
#if POSE
  if (temptype_basetype(temptype) == T_POSE || temptype == T_TPOSECHAIN)
    return true;
#endif
  return false;
}

/**
 * @brief Return 1 if two segments of a temporal type over periods of their own
 * take one value strictly inside a period both hold, 0 if they do not, and -1
 * for a type whose values do not move linearly in every coordinate
 * @details The twin of #tsegment_intersection for segments that are not
 * synchronized, decided on the doubles of their ends (#pointsegms_meet): a
 * float, the position of a geometry point, the centre and the radius of a
 * circular buffer, the position on its route of a network point, and the
 * dimensions of a point cloud point. A geography point, a pose and a pose
 * chain turn along their segments and are not answered
 * @param[in] values Start and end of the first segment, and of the second; a
 * segment standing still has its two ends equal
 * @param[in] t Timestamps of these ends
 * @param[in] temptype Temporal type
 * @param[in] lower,upper Period, one instant where they are equal
 * @param[out] slower,supper Sign of the difference of the segments at the
 * bounds, 0 where they take one value there, set where the answer is not -1
 * @param[out] at Microsecond nearest to the instant of the common value, a
 * bound where it belongs to it, set where the answer is 1
 */
int
tsegments_meet(const Datum values[4], const TimestampTz t[4],
  MeosType temptype, TimestampTz lower, TimestampTz upper, int *slower,
  int *supper, TimestampTz *at)
{
  assert(values); assert(t); assert(slower); assert(supper); assert(at);
  if (temptype == T_TFLOAT)
  {
    double x[4];
    for (int i = 0; i < 4; i++)
      x[i] = DatumGetFloat8(values[i]);
    const double *const v[4] = { &x[0], &x[1], &x[2], &x[3] };
    return pointsegms_meet(v, t, 1, lower, upper, slower, supper, at) ? 1 : 0;
  }
  if (temptype == T_TGEOMPOINT)
    return tgeompointsegms_meet(values, t, lower, upper, slower, supper, at);
#if CBUFFER
  if (temptype == T_TCBUFFER)
    return tcbuffersegms_meet(values, t, lower, upper, slower, supper, at);
#endif /* CBUFFER */
#if NPOINT
  if (temptype == T_TNPOINT)
    return tnpointsegms_meet(values, t, lower, upper, slower, supper, at);
#endif /* NPOINT */
#if POINTCLOUD
  if (temptype == T_TPCPOINT)
    return tpcpointsegms_meet(values, t, lower, upper, slower, supper, at);
#endif /* POINTCLOUD */
  return -1;
}

/**
 * @brief Return 1 or 2 if two temporal segments intersect during the period 
 * defined by the output timestamps, return 0 otherwise
 * @param[in] start1,end1 Base values defining the first segment
 * @param[in] start2,end2 Base values defining the second segment
 * @param[in] temptype Temporal type
 * @param[in] lower, upper Timestampts defining the segments
 * @param[out] t1,t2 Timestamps defining the resulting period, may be equal
 * @pre The instants are synchronized
 */
int
tsegment_intersection(Datum start1, Datum end1, Datum start2, Datum end2,
  MeosType temptype, TimestampTz lower, TimestampTz upper, TimestampTz *t1,
  TimestampTz *t2)
{
  assert(lower < upper); assert(t1); assert(t2);
  MeosType basetype = temptype_basetype(temptype);
  /* If one of the segments is constant */
  if (datum_eq(start1, end1, basetype))
    return tsegment_intersection_value(start2, end2, start1, temptype,
      lower, upper, t1, t2);
  else if (datum_eq(start2, end2, basetype))
    return tsegment_intersection_value(start1, end1, start2, temptype,
      lower, upper, t1, t2);

  /* Both segments have linear interpolation */
  int result = 0; /* Make compiler quiet */
  assert(temporal_type(temptype));
  switch (temptype)
  {
    /* The members of #tnumber_type */
    case T_TINT:
    case T_TBIGINT:
    case T_TFLOAT:
      result = tnumbersegm_intersection(start1, end1, start2, end2, basetype,
        lower, upper, t1, t2);
      break;
    case T_TGEOMPOINT:
      /* The points meet only where their meeting is decided exactly, dated
       * by the microsecond nearest to it (#tgeompointsegm_crossing) */
      if (tgeompointsegm_crossing(start1, end1, start2, end2, lower, upper,
          t1))
      {
        *t2 = *t1;
        result = 1;
      }
      break;
    case T_TGEOGPOINT:
      result = tgeogpointsegm_intersection(start1, end1, start2, end2, lower,
        upper, t1, t2);
      break;
#if CBUFFER
    /* The buffers meet where their centres and their radii meet, decided
     * exactly and dated by the microsecond nearest to it
     * (#tcbuffersegm_crossing) */
    case T_TCBUFFER:
      if (tcbuffersegm_crossing(start1, end1, start2, end2, lower, upper, t1))
      {
        *t2 = *t1;
        result = 1;
      }
      break;
#endif
#if NPOINT
    /* The network points meet where their routes are one and their
     * positions cross, decided exactly and dated by the microsecond nearest
     * to it (#tnpointsegm_crossing) */
    case T_TNPOINT:
      if (tnpointsegm_crossing(start1, end1, start2, end2, lower, upper, t1))
      {
        *t2 = *t1;
        result = 1;
      }
      break;
#endif
#if POINTCLOUD
    /* The points meet where every dimension of their schema meets, decided
     * exactly and dated by the microsecond nearest to it
     * (#tpcpointsegm_crossing) */
    case T_TPCPOINT:
      if (tpcpointsegm_crossing(start1, end1, start2, end2, lower, upper, t1))
      {
        *t2 = *t1;
        result = 1;
      }
      break;
#endif
#if POSE
    /* Intersecting two segments is an operation of the base type, so every
     * temporal type whose base type is the pose reaches it, the rigid
     * geometry among them */
    case T_TPOSE:
    case T_TRGEOMETRY:
      result = tposesegm_intersection(start1, end1, start2, end2, lower,
        upper, t1, t2);
      break;
    /* A pose chain is a base type of its own, so it reaches its own kernel */
    case T_TPOSECHAIN:
      result = tposechainsegm_intersection(start1, end1, start2, end2, lower,
        upper, t1, t2);
      break;
#endif
    default: /* Error! */
      meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
        "Unknown intersection function for type: %s",
        meostype_name(temptype));
      return -1;
  }
  return result;
}

/**
 * @brief Temporally intersect two temporal sequences
 * @param[in] seq,inst Input values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time.
 */
bool
intersection_tsequence_tinstant(const TSequence *seq, const TInstant *inst,
  TInstant **inter1, TInstant **inter2)
{
  assert(seq); assert(inst);
  assert(inter1); assert(inter2);
  TInstant *inst1 = tsequence_at_timestamptz(seq, inst->t);
  if (inst1 == NULL)
    return false;

  *inter1 = inst1;
  *inter2 = tinstant_copy(inst);
  return true;
}

/**
 * @brief Temporally intersect two temporal values
 * @param[in] inst,seq Temporal values
 * @param[out] inter1, inter2 Output values
 * @return Return false if the input values do not overlap on time.
 */
inline bool
intersection_tinstant_tsequence(const TInstant *inst, const TSequence *seq,
  TInstant **inter1, TInstant **inter2)
{
  return intersection_tsequence_tinstant(seq, inst, inter2, inter1);
}

/*****************************************************************************
 * Local aggregate functions
 *****************************************************************************/

/**
 * @brief Return the power of two by which the values of a temporal number are
 * multiplied while it is integrated or averaged, so that no partial sum
 * exceeds the largest double
 * @details A partial sum is at most the largest absolute value times the
 * duration, which is below 2^63 microseconds, so values below 2^957 are
 * integrated as they are. Larger values are multiplied by the power of two
 * bringing the largest one below 2^958, which changes no value that stays a
 * normal double, and the answer is divided by it at the end, as
 * #segment_distance_scale_exponent scales the coordinates of a distance.
 * @param[in] box Bounding box of the temporal number
 */
double
tnumber_integral_scale(const TBox *box)
{
  assert(box);
  if (box->span.basetype != T_FLOAT8)
    return 1.0;
  double max = Max(fabs(DatumGetFloat8(box->span.lower)),
    fabs(DatumGetFloat8(box->span.upper)));
  if (max == 0.0)
    return 1.0;
  int e = ilogb(max);
  return e < 957 ? 1.0 : ldexp(1.0, 957 - e);
}

/**
 * @brief Return the integral of a temporal sequence number whose values are
 * multiplied by a power of two
 * @param[in] seq Temporal sequence
 * @param[in] scale Power of two given by #tnumber_integral_scale()
 */
double
tnumberseq_integral_scaled(const TSequence *seq, double scale)
{
  assert(seq);
  assert(tnumber_type(seq->temptype));
  MeosType basetype = temptype_basetype(seq->temptype);
  double result = 0.0;
  const TInstant *inst1 = TSEQUENCE_INST_N(seq, 0);
  double value1 = datum_double(tinstant_value_p(inst1), basetype) * scale;
  for (int i = 1; i < seq->count; i++)
  {
    const TInstant *inst2 = TSEQUENCE_INST_N(seq, i);
    double value2 = datum_double(tinstant_value_p(inst2), basetype) * scale;
    double duration = (double) (inst2->t - inst1->t);
    result += MEOS_FLAGS_LINEAR_INTERP(seq->flags) ?
      /* Linear interpolation */
      (value1 + value2) * duration / 2.0 :
      /* Step interpolation */
      value1 * duration;
    inst1 = inst2;
    value1 = value2;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the integral (area under the curve) of a temporal sequence
 * number
 * @param[in] seq Temporal sequence
 * @return An infinity where the integral exceeds the largest double
 */
double
tnumberseq_integral(const TSequence *seq)
{
  assert(seq);
  double scale = tnumber_integral_scale(TSEQUENCE_BBOX_PTR(seq));
  return tnumberseq_integral_scaled(seq, scale) / scale;
}

/**
 * @brief Return the time-weighted average of a temporal sequence number
 */
double
tnumberseq_cont_twavg(const TSequence *seq)
{
  assert(seq); assert(tnumber_type(seq->temptype));
  assert(MEOS_FLAGS_GET_INTERP(seq->flags) != DISCRETE);

  double duration = (double) (DatumGetTimestampTz(seq->period.upper) -
    DatumGetTimestampTz(seq->period.lower));
  if (duration == 0.0)
    /* Instantaneous sequence */
    return datum_double(tinstant_value_p(TSEQUENCE_INST_N(seq, 0)),
      temptype_basetype(seq->temptype));
  double scale = tnumber_integral_scale(TSEQUENCE_BBOX_PTR(seq));
  return tnumberseq_integral_scaled(seq, scale) / duration / scale;
}

/**
 * @ingroup meos_internal_temporal_accessor
 * @brief Return the time-weighted average of a temporal sequence number
 * @param[in] seq Temporal sequence
 * @csqlfn #Tnumber_twavg()
 */
double
tnumberseq_twavg(const TSequence *seq)
{
  assert(seq); assert(tnumber_type(seq->temptype));
  return MEOS_FLAGS_DISCRETE_INTERP(seq->flags) ?
    tnumberseq_avg_val(seq) : tnumberseq_cont_twavg(seq);
}

/*****************************************************************************
 * Functions for defining B-tree indexes
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return true if two temporal sequences are equal
 * @param[in] seq1,seq2 Temporal sequences
 * @pre The arguments are of the same base type
 * @note The function #tsequence_cmp() is not used to increase efficiency
 * @csqlfn #Temporal_eq()
 */
bool
tsequence_eq(const TSequence *seq1, const TSequence *seq2)
{
  assert(seq1); assert(seq2);
  assert(seq1->temptype == seq2->temptype);

  /* If number of sequences, flags, or periods are not equal */
  if (seq1->count != seq2->count || seq1->flags != seq2->flags ||
      ! span_eq(&seq1->period, &seq2->period))
    return false;

  /* If bounding boxes are not equal. The box of a geography is written in
   * the longitudes the value spells, and one point of the sphere spelled
   * twice, at 180 and -180 or at a pole, is one value (#geopoint_eq) with two
   * boxes, so the boxes reject a pair of other values only */
  if (temptype_basetype(seq1->temptype) != T_GEOGRAPHY &&
      ! temporal_bbox_eq(TSEQUENCE_BBOX_PTR(seq1), TSEQUENCE_BBOX_PTR(seq2),
        seq1->temptype))
    return false;

  /* Compare the composing instants */
  for (int i = 0; i < seq1->count; i++)
  {
    if (! tinstant_eq(TSEQUENCE_INST_N(seq1, i), TSEQUENCE_INST_N(seq2, i)))
      return false;
  }
  return true;
}

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return -1, 0, or 1 depending on whether the first temporal sequence
 * is less than, equal to, or greater than the second one
 * @param[in] seq1,seq2 Temporal sequences
 * @pre The arguments are of the same base type
 * @note Period and bounding box comparison have been done by the calling
 * function #temporal_cmp()
 * @csqlfn #Temporal_cmp()
 */
int
tsequence_cmp(const TSequence *seq1, const TSequence *seq2)
{
  assert(seq1); assert(seq2);
  assert(seq1->temptype == seq2->temptype);

  /* Compare composing instants */
  int count = Min(seq1->count, seq2->count);
  for (int i = 0; i < count; i++)
  {
    int result = tinstant_cmp(TSEQUENCE_INST_N(seq1, i),
      TSEQUENCE_INST_N(seq2, i));
    if (result)
      return result;
  }

  /* seq1->count == seq2->count because of the bounding box and the
   * composing instant tests above */

  /* Compare flags  */
  if (seq1->flags < seq2->flags)
    return -1;
  if (seq1->flags > seq2->flags)
    return 1;

  /* The two values are equal */
  return 0;
}

/*****************************************************************************
 * Function for defining hash index
 * The function reuses the approach for array types for combining the hash of
 * the elements and the approach for span types for combining the period
 * bounds.
 *****************************************************************************/

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return the 32-bit hash value of a temporal sequence
 * @param[in] seq Temporal sequence
 * @csqlfn #Temporal_hash()
 */
uint32
tsequence_hash(const TSequence *seq)
{
  assert(seq);
  /* Create flags from the lower_inc and upper_inc values */
  char flags = '\0';
  if (seq->period.lower_inc)
    flags |= 0x01;
  if (seq->period.upper_inc)
    flags |= 0x02;
  uint32 result = hash_bytes_uint32((uint32) flags);

  /* Merge with hash of instants */
  for (int i = 0; i < seq->count; i++)
  {
    uint32 inst_hash = tinstant_hash(TSEQUENCE_INST_N(seq, i));
    result = (result << 5) - result + inst_hash;
  }
  return result;
}

/**
 * @ingroup meos_internal_temporal_comp_trad
 * @brief Return the 64-bit hash of a temporal sequence using a seed
 * @param[in] seq Temporal sequence
 * @param[in] seed Seed
 * @csqlfn #Temporal_hash_extended()
 */
uint64
tsequence_hash_extended(const TSequence *seq, uint64 seed)
{
  assert(seq);
  /* Create flags from the lower_inc and upper_inc values */
  char flags = '\0';
  if (seq->period.lower_inc)
    flags |= 0x01;
  if (seq->period.upper_inc)
    flags |= 0x02;
  uint64 result = hash_uint32_extended((uint32) flags, seed);

  /* Merge with hash of instants */
  for (int i = 0; i < seq->count; i++)
  {
    uint64 inst_hash = tinstant_hash_extended(TSEQUENCE_INST_N(seq, i), seed);
    result = (result << 5) - result + inst_hash;
  }
  return result;
}

/*****************************************************************************/
