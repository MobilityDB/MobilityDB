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
 * @brief Selectivity of the operators of spatial and spatiotemporal values,
 * estimated from the statistics of a column and a constant box, or of two
 * columns
 */

#include "geo/tspatial_stats.h"

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/span_stats.h"
#include "temporal/temporal_stats.h"
#include "geo/geo_funcs.h"

/*****************************************************************************
 * Dimensions of the operators
 *****************************************************************************/

/**
 * @brief Return true if the operator is a position operator of the space
 * dimension
 */
static bool
space_position_oper(MeosOper oper)
{
  return position_oper_dim(oper) >= 0;
}

/**
 * @brief Return true if the operator is a position operator of the time
 * dimension
 */
static bool
time_position_oper(MeosOper oper)
{
  return (oper == BEFORE_OP || oper == OVERBEFORE_OP ||
    oper == AFTER_OP || oper == OVERAFTER_OP);
}

/**
 * @brief Determine whether the space, the time, or both dimensions are taken
 * into account for estimating the selectivity of an operator on spatiotemporal
 * values with respect to a constant box
 * @param[in] bbox Constant box
 * @param[in] oper Operator
 * @param[out] space,time Dimensions of the operator that the box has
 * @return False when the box lacks the dimensions of the operator
 */
bool
tspatial_sel_dimensions(const STBox *bbox, MeosOper oper, bool *space,
  bool *time)
{
  assert(bbox); assert(space); assert(time);
  *space = MEOS_FLAGS_GET_X(bbox->flags) && ! time_position_oper(oper);
  *time = MEOS_FLAGS_GET_T(bbox->flags) && ! space_position_oper(oper);
  return *space || *time;
}

/**
 * @brief Return true if a type is a spatiotemporal box
 */
static bool
spatialbox_type(MeosType type)
{
  return type == T_STBOX
#if POINTCLOUD
    || type == T_TPCBOX
#endif
    ;
}

/**
 * @brief Determine whether the space, the time, or both dimensions are taken
 * into account for estimating the join selectivity of an operator on
 * spatiotemporal values and their boxes
 * @param[in] oper Operator
 * @param[in] type1,type2 Types of the operands, one of them spatiotemporal or a
 * box
 * @param[out] space,time Dimensions of the operator
 */
void
tspatial_joinsel_dimensions(MeosOper oper, MeosType type1, MeosType type2,
  bool *space, bool *time)
{
  assert(space); assert(time);
  /* Get the argument which may be neither a spatiotemporal value nor a box */
  MeosType arg = (tspatial_type(type1) || spatialbox_type(type1)) ?
    type2 : type1;

  if (spatial_basetype(arg) || space_position_oper(oper) ||
    oper == ADJACENT_OP)
  {
    *space = true;
    *time = false;
  }
  else if (time_type(arg) || time_position_oper(oper))
  {
    *space = false;
    *time = true;
  }
  else if ((tspatial_type(arg) || spatialbox_type(arg)) &&
    (oper == OVERLAPS_OP || oper == CONTAINS_OP || oper == CONTAINED_OP ||
     oper == SAME_OP))
  {
    *space = true;
    *time = true;
  }
  else
  {
    /* By default only the time dimension is taken into account */
    *space = false;
    *time = true;
  }
  return;
}

/*****************************************************************************
 * Restriction selectivity
 *****************************************************************************/

/**
 * @brief Return true if the space dimension of an operator is estimated from
 * the histograms
 */
static bool
space_estimated_oper(MeosOper oper)
{
  return space_position_oper(oper) || oper == OVERLAPS_OP ||
    oper == CONTAINS_OP || oper == CONTAINED_OP || oper == SAME_OP;
}

/**
 * @brief Return an estimate of the selectivity of the space dimension of an
 * operator with respect to a constant box
 * @details The estimate is a default one when the statistics have no
 * histogram, when the histogram or the box lacks the dimension a position
 * operator compares, and for an operator that is not estimated from the
 * histograms
 * @param[in] stats Statistics
 * @param[in] oper Operator
 * @param[in] bbox Constant box with X
 */
static double
space_stats_sel(const NDStats *stats, MeosOper oper, const STBox *bbox)
{
  const ND_STATS *hist = stats->histogram;
  if (! hist || ! space_estimated_oper(oper) ||
      position_oper_dim(oper) >= Min((int) hist->ndims,
        MEOS_FLAGS_GET_Z(bbox->flags) ? 3 : 2))
    return temporal_sel_default(oper);
  return nd_stats_sel(hist, bbox, oper);
}

/**
 * @brief Ensure that two sets of coordinates have the same SRID and are both
 * geodetic or both planar
 */
static bool
ensure_same_stats_space(int32_t srid1, bool geodetic1, int32_t srid2,
  bool geodetic2)
{
  int16 flags1 = 0, flags2 = 0;
  MEOS_FLAGS_SET_X(flags1, true); MEOS_FLAGS_SET_X(flags2, true);
  MEOS_FLAGS_SET_GEODETIC(flags1, geodetic1);
  MEOS_FLAGS_SET_GEODETIC(flags2, geodetic2);
  return ensure_same_srid(srid1, srid2) && ensure_same_geodetic(flags1, flags2);
}

/**
 * @brief Ensure that a constant box can be compared with the values whose
 * statistics are given
 */
static bool
ensure_valid_stats_stbox(const NDStats *stats, const STBox *bbox)
{
  return ! MEOS_FLAGS_GET_X(bbox->flags) ||
    ensure_same_stats_space(stats->srid, stats->geodetic, bbox->srid,
      MEOS_FLAGS_GET_GEODETIC(bbox->flags));
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the fraction of the geometries or geographies of a column that
 * satisfy an operator with respect to a constant box, estimated from the
 * statistics of the column
 * @details The column is the left operand of the operator. The operators
 * `@>`, `<@`, and `~=` are estimated as `&&`, whose fraction is not less than
 * theirs. The estimate is for the values that are not null and lies between 0
 * and 1. It is a default one when the statistics have no histogram, when the
 * histogram or the box lacks the dimension of the operator, and for the other
 * operators than these and the position operators of the space.
 * @param[in] stats Statistics of the values of the column
 * @param[in] oper Operator
 * @param[in] bbox Constant box
 * @errval DBL_MAX
 * @csqlfn #Geo_stats_sel()
 */
double
geo_stats_sel(const NDStats *stats, MeosOper oper, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, DBL_MAX); VALIDATE_NOT_NULL(bbox, DBL_MAX);
  if (! ensure_has_X(T_STBOX, bbox->flags) ||
      ! ensure_valid_stats_stbox(stats, bbox))
    return DBL_MAX;
  return space_stats_sel(stats, oper, bbox);
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the fraction of the spatiotemporal values of a column that
 * satisfy an operator with respect to a constant box, estimated from the
 * statistics of the column
 * @details The column is the left operand of the operator. For the operators
 * that read both the space and the time dimensions, these are estimated apart,
 * as #geo_stats_sel and #temporal_stats_sel do, and multiplied, and a dimension
 * the box lacks is left out. The position operators of the space are estimated
 * from the space alone and those of the time from the time alone. The estimate
 * is for the values that are not null and lies between 0 and 1. It is a default
 * one when the box lacks the dimension of the operator.
 * @param[in] space Statistics of the space of the values of the column
 * @param[in] time Statistics of the time of the values of the column
 * @param[in] oper Operator
 * @param[in] bbox Constant box
 * @errval DBL_MAX
 * @csqlfn #Tspatial_stats_sel()
 */
double
tspatial_stats_sel(const NDStats *space, const TemporalStats *time,
  MeosOper oper, const STBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(space, DBL_MAX); VALIDATE_NOT_NULL(time, DBL_MAX);
  VALIDATE_NOT_NULL(bbox, DBL_MAX);
  if (! ensure_same_stats_type(space->type, time->temptype) ||
      ! ensure_valid_stats_stbox(space, bbox))
    return DBL_MAX;

  bool hasspace, hastime;
  if (! tspatial_sel_dimensions(bbox, oper, &hasspace, &hastime))
    return temporal_sel_default(oper);
  double result = 1.0;
  if (hasspace)
    result *= space_stats_sel(space, oper, bbox);
  if (hastime)
  {
    TBox period;
    tbox_set(NULL, &bbox->period, &period);
    result *= temporal_stats_sel(time, oper, &period);
  }
  return result;
}

/*****************************************************************************
 * Join selectivity
 *****************************************************************************/

/**
 * @brief Return an estimate of the join selectivity of the space dimension of
 * an operator
 * @details The estimate is a default one when a histogram is missing or lacks
 * the dimension a position operator compares, and for an operator that is not
 * estimated from the histograms. The operator `-|-` is estimated as `&&`.
 */
static double
space_stats_joinsel(const NDStats *stats1, MeosOper oper,
  const NDStats *stats2)
{
  if (! stats1->histogram || ! stats2->histogram ||
      (! space_estimated_oper(oper) && oper != ADJACENT_OP))
    return temporal_sel_default(oper);
  return nd_stats_joinsel(stats1->histogram, stats2->histogram, oper);
}

/**
 * @brief Ensure that the values whose statistics are given can be compared
 */
static bool
ensure_valid_stats_stats(const NDStats *stats1, const NDStats *stats2)
{
  return ensure_same_stats_type(stats1->type, stats2->type) &&
    ensure_same_stats_space(stats1->srid, stats1->geodetic, stats2->srid,
      stats2->geodetic);
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the fraction of the pairs of geometries or geographies of two
 * columns that satisfy an operator, estimated from the statistics of the
 * columns
 * @details The first column is the left operand of the operator. The operators
 * `@>`, `<@`, `~=`, and `-|-` are estimated as `&&`. The estimate is for the
 * values that are not null and lies between 0 and 1. It is a default one when a
 * histogram is missing or lacks the dimension of the operator, and for the
 * other operators than these and the position operators of the space.
 * @param[in] stats1 Statistics of the values of the first column
 * @param[in] oper Operator
 * @param[in] stats2 Statistics of the values of the second column
 * @errval DBL_MAX
 * @csqlfn #Geo_stats_joinsel()
 */
double
geo_stats_joinsel(const NDStats *stats1, MeosOper oper, const NDStats *stats2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats1, DBL_MAX); VALIDATE_NOT_NULL(stats2, DBL_MAX);
  if (! ensure_valid_stats_stats(stats1, stats2))
    return DBL_MAX;
  return space_stats_joinsel(stats1, oper, stats2);
}

/**
 * @ingroup meos_geo_stats
 * @brief Return the fraction of the pairs of spatiotemporal values of two
 * columns that satisfy an operator, estimated from the statistics of the
 * columns
 * @details The first column is the left operand of the operator. For the
 * operators `&&`, `@>`, `<@`, and `~=`, the space and the time dimensions are
 * estimated apart, as #geo_stats_joinsel and #temporal_stats_joinsel do, and
 * multiplied. The position operators of the space and `-|-` are estimated from
 * the space alone, and the other operators from the time alone. The estimate is
 * for the values that are not null and lies between 0 and 1.
 * @param[in] space1,time1 Statistics of the space and of the time of the
 * values of the first column
 * @param[in] oper Operator
 * @param[in] space2,time2 Statistics of the space and of the time of the
 * values of the second column
 * @errval DBL_MAX
 * @csqlfn #Tspatial_stats_joinsel()
 */
double
tspatial_stats_joinsel(const NDStats *space1, const TemporalStats *time1,
  MeosOper oper, const NDStats *space2, const TemporalStats *time2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(space1, DBL_MAX); VALIDATE_NOT_NULL(time1, DBL_MAX);
  VALIDATE_NOT_NULL(space2, DBL_MAX); VALIDATE_NOT_NULL(time2, DBL_MAX);
  if (! ensure_valid_stats_stats(space1, space2) ||
      ! ensure_same_stats_type(space1->type, time1->temptype) ||
      ! ensure_same_stats_type(space2->type, time2->temptype))
    return DBL_MAX;

  bool space, time;
  tspatial_joinsel_dimensions(oper, space1->type, space2->type, &space, &time);
  double result = 1.0;
  if (space)
    result *= space_stats_joinsel(space1, oper, space2);
  if (time)
    result *= temporal_stats_joinsel(time1, oper, time2);
  return result;
}

/*****************************************************************************/
