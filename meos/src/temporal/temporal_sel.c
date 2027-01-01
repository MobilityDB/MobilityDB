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
 * @brief Selectivity of the operators of temporal values, estimated from the
 * statistics of a column of temporal values and a constant box, or of two
 * columns of temporal values
 */

#include "temporal/temporal_stats.h"

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/span.h"
#include "temporal/temporal.h"

/*****************************************************************************
 * Default estimates
 *****************************************************************************/

/**
 * @brief Return a default selectivity estimate for an operator on temporal
 * values, when the statistics are missing or cannot be used
 * @param[in] oper Operator
 */
double
temporal_sel_default(MeosOper oper)
{
  switch (oper)
  {
    case OVERLAPS_OP:
      return 0.005;

    case CONTAINS_OP:
    case CONTAINED_OP:
      return 0.002;

    case LEFT_OP:
    case RIGHT_OP:
    case OVERLEFT_OP:
    case OVERRIGHT_OP:
    case BELOW_OP:
    case ABOVE_OP:
    case OVERBELOW_OP:
    case OVERABOVE_OP:
    case FRONT_OP:
    case BACK_OP:
    case OVERFRONT_OP:
    case OVERBACK_OP:
    case BEFORE_OP:
    case AFTER_OP:
    case OVERBEFORE_OP:
    case OVERAFTER_OP:
      /* These are similar to regular scalar inequalities */
      return DEFAULT_INEQ_SEL;

    default:
      /* The operator `~=` and those without an estimate */
      return 0.001;
  }
}

/*****************************************************************************
 * Dimensions of the operators
 *****************************************************************************/

/**
 * @brief Determine whether the value, the time, or both dimensions are taken
 * into account for estimating the selectivity of an operator
 * @details For the comparison operators, temporal values are first compared
 * with respect to their bounding boxes, and if these are equal, other criteria
 * apply. The estimate takes into account only the bounding boxes.
 * @param[in] tnumber True for temporal numbers, false for the temporal values
 * whose estimate reads the time dimension alone
 * @param[in] oper Operator
 * @param[out] value,time Dimensions of the operator
 * @return False when the operator has no estimate from the histograms
 */
bool
temporal_sel_dimensions(bool tnumber, MeosOper oper, bool *value, bool *time)
{
  assert(value); assert(time);
  *value = *time = false;
  switch (oper)
  {
    case OVERLAPS_OP:
    case CONTAINS_OP:
    case CONTAINED_OP:
    case LT_OP:
    case LE_OP:
    case GT_OP:
    case GE_OP:
      *value = tnumber;
      *time = true;
      return true;

    case ADJACENT_OP:
      *time = ! tnumber;
      return ! tnumber;

    case LEFT_OP:
    case RIGHT_OP:
    case OVERLEFT_OP:
    case OVERRIGHT_OP:
      *value = tnumber;
      return tnumber;

    case BEFORE_OP:
    case AFTER_OP:
    case OVERBEFORE_OP:
    case OVERAFTER_OP:
      *time = true;
      return true;

    default:
      return false;
  }
}

/**
 * @brief Determine whether the value, the time, or both dimensions are taken
 * into account for estimating the join selectivity of an operator on temporal
 * numbers and their boxes
 * @param[in] oper Operator
 * @param[in] type1,type2 Types of the operands, one of them a temporal number
 * or a box
 * @param[out] value,time Dimensions of the operator
 */
void
tnumber_joinsel_dimensions(MeosOper oper, MeosType type1, MeosType type2,
  bool *value, bool *time)
{
  assert(value); assert(time);
  /* Get the argument which may be neither a temporal number nor a box */
  MeosType type = (tnumber_type(type1) || type1 == T_TBOX) ? type2 : type1;

  if (tnumber_basetype(type) || tnumber_spantype(type) ||
    oper == LEFT_OP || oper == OVERLEFT_OP ||
    oper == RIGHT_OP || oper == OVERRIGHT_OP)
  {
    *value = true;
    *time = false;
  }
  else if ((tnumber_type(type) || type == T_TBOX) && (oper == OVERLAPS_OP ||
    oper == CONTAINS_OP || oper == CONTAINED_OP ||
    oper == SAME_OP || oper == ADJACENT_OP))
  {
    *value = true;
    *time = true;
  }
  else
  {
    /* The time position operators, the operands of a time type and, by
     * default, the other operators */
    *value = false;
    *time = true;
  }
  return;
}

/*****************************************************************************
 * Restriction selectivity
 *****************************************************************************/

/**
 * @ingroup meos_temporal_stats
 * @brief Return the fraction of the temporal values of a column that satisfy
 * an operator with respect to a constant box, estimated from the statistics of
 * the column
 * @details The column is the left operand of the operator. The box states the
 * value span, the period, or both, of the constant. The value and the time
 * dimensions are estimated apart with #span_stats_sel and multiplied, and a
 * dimension the box lacks is left out. The estimate is for the values that are
 * not null and lies between 0 and 1. It is a default one when a histogram or
 * the box lacks the dimension of the operator, and when the operator is not
 * one of `<`, `<=`, `>`, `>=`, `&&`, `@>`, `<@`, and the position operators of
 * the dimensions of the type.
 * @param[in] stats Statistics of the temporal values of the column
 * @param[in] oper Operator
 * @param[in] bbox Constant box
 * @errval DBL_MAX
 * @csqlfn #Temporal_stats_sel()
 */
double
temporal_stats_sel(const TemporalStats *stats, MeosOper oper, const TBox *bbox)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, DBL_MAX); VALIDATE_NOT_NULL(bbox, DBL_MAX);
  bool hasx = MEOS_FLAGS_GET_X(bbox->flags);
  if (hasx && (! ensure_tnumber_type(stats->temptype) ||
      ! ensure_span_isof_type(&bbox->span, stats->value->spantype)))
    return DBL_MAX;

  bool value, time;
  if (! temporal_sel_dimensions(stats->value != NULL, oper, &value, &time))
    return temporal_sel_default(oper);
  value = value && hasx;
  time = time && MEOS_FLAGS_GET_T(bbox->flags);
  if ((! value && ! time) ||
      (value && ! span_stats_has_histograms(stats->value, oper)) ||
      (time && ! span_stats_has_histograms(stats->time, oper)))
    return temporal_sel_default(oper);

  double result = 1.0;
  if (value)
    result *= span_stats_sel(stats->value, oper, &bbox->span);
  if (time)
    result *= span_stats_sel(stats->time, oper, &bbox->period);
  return result;
}

/*****************************************************************************
 * Join selectivity
 *****************************************************************************/

/**
 * @brief Ensure that two statistics are of values of the same type
 */
bool
ensure_same_stats_type(MeosType type1, MeosType type2)
{
  if (type1 == type2)
    return true;
  meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
    "The statistics must be of the same type: %s, %s", meostype_name(type1),
    meostype_name(type2));
  return false;
}

/**
 * @ingroup meos_temporal_stats
 * @brief Return the fraction of the pairs of temporal values of two columns
 * that satisfy an operator, estimated from the statistics of the columns
 * @details The first column is the left operand of the operator. The value and
 * the time dimensions are estimated apart with #span_stats_joinsel and
 * multiplied. The value dimension is read for the operators `&&`, `@>`, `<@`,
 * and the position operators of the value dimension. The estimate is for the
 * values that are not null and lies between 0 and 1. The estimate of a
 * dimension is a default one when the statistics lack its histogram.
 * @param[in] stats1 Statistics of the temporal values of the first column
 * @param[in] oper Operator
 * @param[in] stats2 Statistics of the temporal values of the second column
 * @errval DBL_MAX
 * @csqlfn #Temporal_stats_joinsel()
 */
double
temporal_stats_joinsel(const TemporalStats *stats1, MeosOper oper,
  const TemporalStats *stats2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats1, DBL_MAX); VALIDATE_NOT_NULL(stats2, DBL_MAX);
  if (! ensure_same_stats_type(stats1->temptype, stats2->temptype))
    return DBL_MAX;

  bool value = false, time = true;
  if (stats1->value)
    tnumber_joinsel_dimensions(oper, stats1->temptype, stats2->temptype,
      &value, &time);

  /* The operator `~=` has no estimate from the histograms */
  double result = 1.0;
  if (value)
    result *= (oper == SAME_OP) ? span_joinsel_default(oper) :
      span_stats_joinsel(stats1->value, oper, stats2->value);
  if (time)
    result *= (oper == SAME_OP) ? span_joinsel_default(oper) :
      span_stats_joinsel(stats1->time, oper, stats2->time);
  return result;
}

/*****************************************************************************/
