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
 * @brief Selectivity of the operators of spans, estimated from the statistics
 * of a column of spans and a constant span, or of two columns of spans
 */

#include "temporal/span_stats.h"

/* C */
#include <assert.h>
#include <float.h>
#include <math.h>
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
 * @brief Return a default selectivity estimate for given operator, when we
 * don't have statistics or cannot use them for some reason
 * @details The estimate an operator receives is the one its shape justifies,
 * as PostgreSQL's @p default_range_selectivity gives the range operators it
 * is the counterpart of. An inequality admits about a third of a column and
 * a containment far less, so answering one constant for every operator
 * misprices whichever of them it was not chosen for.
 */
double
span_sel_default(MeosOper oper)
{
  switch (oper)
  {
    case OVERLAPS_OP:
      return 0.01;

    case CONTAINS_OP:
    case CONTAINED_OP:
      return DEFAULT_RANGE_INEQ_SEL;

    case LT_OP:
    case LE_OP:
    case GT_OP:
    case GE_OP:
    case LEFT_OP:
    case OVERLEFT_OP:
    case RIGHT_OP:
    case OVERRIGHT_OP:
    case BEFORE_OP:
    case OVERBEFORE_OP:
    case AFTER_OP:
    case OVERAFTER_OP:
      /* These are similar to regular scalar inequalities */
      return DEFAULT_INEQ_SEL;

    default:
      /* All span operators are handled above, but just in case */
      return DEFAULT_TEMP_SEL;
  }
}

/*****************************************************************************/

/**
 * @brief Binary search on an array of span bounds
 * @details Return the greatest index of span bound in array which is less (less
 * or equal) than given span bound. If all span bounds in array are greater or
 * equal (greater) than given span bound, return -1. When "equal" flag is set,
 * the conditions in parenthesis are used.
 *
 * This function is used for scalar operator selectivity estimation. Another
 * goal of this function is to find a histogram bin where to stop interpolation
 * of portion of bounds which are less or equal to given bound.
 */
static int
span_bound_bsearch(const SpanBound *value, const SpanBound *hist,
  int hist_nvalues, bool equal)
{
  int lower = -1, upper = hist_nvalues - 1;
  while (lower < upper)
  {
    int middle = (lower + upper + 1) / 2;
    int cmp = span_bound_cmp(&hist[middle], value);
    if (cmp < 0 || (equal && cmp == 0))
      lower = middle;
    else
      upper = middle - 1;
  }
  return lower;
}

/**
 * @brief Measure distance between two span bounds
 */
static double
span_bound_distance(const SpanBound *bound1, const SpanBound *bound2)
{
  return distance_value_value_double(bound2->val, bound1->val,
    bound2->basetype);
}

/**
 * @brief Get relative position of value in histogram bin in [0,1] span
 */
static double
span_position(const SpanBound *value, const SpanBound *hist1,
  const SpanBound *hist2)
{
  /* Calculate relative position using distance function. */
  double bin_width = span_bound_distance(hist1, hist2);
  if (bin_width <= 0.0)
    return 0.5;      /* zero width bin */

  double position = span_bound_distance(hist1, value) / bin_width;
  /* Relative position must be in [0,1] span */
  position = Max(position, 0.0);
  position = Min(position, 1.0);
  return position;
}

/*****************************************************************************/
/**
 * @brief Binary search on length histogram
 * @details Return greatest index of period length in histogram which is less
 * than (less than or equal) the given length value. If all lengths in the
 * histogram are greater than (greater than or equal) the given length, returns
 * -1.
 * @note Function copied from file rangetypes_selfuncs.c snce it is not exported
 */
static int
length_hist_bsearch(const double *hist_length, int hist_length_nvalues,
  double value, bool equal)
{
  int lower = -1, upper = hist_length_nvalues - 1;
  while (lower < upper)
  {
    int middle = (lower + upper + 1) / 2;
    double middleval = hist_length[middle];
    if (middleval < value || (equal && middleval <= value))
      lower = middle;
    else
      upper = middle - 1;
  }
  return lower;
}

/**
 * @brief Get relative position of a value in a length histogram bin in a [0,1]
 * range
 * @note Function derived from PostgreSQL file `rangetypes_selfuncs.c`
 */
static double
get_len_position(double value, double hist1, double hist2)
{
  assert(hist1 != hist2);
  return 1.0 - (hist2 - value) / (hist2 - hist1);
}

/**
 * @brief Calculate the average of function P(x) in the interval
 * [length1, length2]
 * @details P(x) is the fraction of tuples with length < x (or length <= x if
 * 'equal' is true).
 * @note Function derived from PostgreSQL file rangetypes_selfuncs.c.
 */
static double
calc_length_hist_frac(const double *hist_length, int hist_length_nvalues,
  double length1, double length2, bool equal)
{
  double frac, A, B, PA, PB, pos, area;
  int i;

  assert(length2 >= length1);

  if (length2 < 0.0)
    return 0.0;        /* shouldn't happen, but doesn't hurt to check */

  /* All lengths in the table are <= infinite. */
  if (isinf(length2) && equal)
    return 1.0;

  /*----------
   * The average of a function between A and B can be calculated by the
   * formula:
   *
   *          B
   *    1     /
   * -------  | P(x)dx
   *  B - A   /
   *          A
   *
   * The geometrical interpretation of the integral is the area under the
   * graph of P(x). P(x) is defined by the length histogram. We calculate
   * the area in a piecewise fashion, iterating through the length histogram
   * bins. Each bin is a trapezoid:
   *
   *       P(x2)
   *        /|
   *       / |
   * P(x1)/  |
   *     |   |
   *     |   |
   *  ---+---+--
   *     x1  x2
   *
   * where x1 and x2 are the boundaries of the current histogram, and P(x1)
   * and P(x1) are the cumulative fraction of tuples at the boundaries.
   *
   * The area of each trapezoid is 1/2 * (P(x2) + P(x1)) * (x2 - x1)
   *
   * The first bin contains the lower bound passed by the caller, so we
   * use linear interpolation between the previous and next histogram bin
   * boundary to calculate P(x1). Likewise for the last bin: we use linear
   * interpolation to calculate P(x2). For the bins in between, x1 and x2
   * lie on histogram bin boundaries, so P(x1) and P(x2) are simply:
   * P(x1) =    (bin index) / (number of bins)
   * P(x2) = (bin index + 1 / (number of bins)
   */

  /* First bin, the one that contains lower bound */
  i = length_hist_bsearch(hist_length, hist_length_nvalues, length1, equal);
  if (i >= hist_length_nvalues - 1)
    return 1.0;

  if (i < 0)
  {
    i = 0;
    pos = 0.0;
  }
  else
  {
    /* Interpolate length1's position in the bin */
    pos = get_len_position(length1, hist_length[i],
      hist_length[i + 1]);
  }
  PB = (((double) i) + pos) / (double) (hist_length_nvalues - 1);
  B = length1;

  /*
   * In the degenerate case that length1 == length2, simply return
   * P(length1). This is not merely an optimization: if length1 == length2,
   * we'd divide by zero later on.
   */
  if (length2 == length1)
    return PB;

  /*
   * Loop through all the bins, until we hit the last bin, the one that
   * contains the upper bound. (if lower and upper bounds are in the same
   * bin, this falls out immediately)
   */
  area = 0.0;
  for (; i < hist_length_nvalues - 1; i++)
  {
    double bin_upper = hist_length[i + 1];

    /* Check if we've reached the last bin */
    if (!(bin_upper < length2 || (equal && bin_upper <= length2)))
      break;

    /* the upper bound of previous bin is the lower bound of this bin */
    A = B;
    PA = PB;

    B = bin_upper;
    PB = (double) i / (double) (hist_length_nvalues - 1);

    /*
     * Add the area of this trapezoid to the total. The point of the
     * if-check is to avoid NaN, in the corner case that PA == PB == 0,
     * and B - A == Inf. The area of a zero-height trapezoid (PA == PB ==
     * 0) is zero, regardless of the width (B - A).
     */
    if (PA > 0 || PB > 0)
      area += 0.5 * (PB + PA) * (B - A);
  }

  /* Last bin */
  A = B;
  PA = PB;

  B = length2;        /* last bin ends at the constant upper bound */
  if (i >= hist_length_nvalues - 1)
    pos = 0.0;
  else
  {
    if (hist_length[i] ==
        hist_length[i + 1])
      pos = 0.0;
    else
      pos = get_len_position(length2, hist_length[i],
        hist_length[i + 1]);
  }
  PB = (((double) i) + pos) / (double) (hist_length_nvalues - 1);

  if (PA > 0 || PB > 0)
    area += 0.5 * (PB + PA) * (B - A);

  /*
   * Ok, we have calculated the area, i.e. the integral. Divide by width to
   * get the requested average.
   *
   * Avoid NaN arising from infinite / infinite. This happens at least if
   * length2 is infinite. It's not clear what the correct value would be in
   * that case, so 0.5 seems as good as any value.
   */
  if (isinf(area) && isinf(length2))
    frac = 0.5;
  else
    frac = area / (length2 - length1);

  return frac;
}

/*****************************************************************************/

/**
 * @brief Estimate the fraction of values less than (or equal to, if 'equal'
 * argument is true) a given const in a histogram of span bounds
 */
static double
span_sel_scalar(const SpanBound *constbound, const SpanBound *hist,
  int nhist, bool equal)
{
  /*
   * Find the histogram bin the given constant falls into. Estimate
   * selectivity as the number of preceding whole bins.
   */
  int index = span_bound_bsearch(constbound, hist, nhist, equal);
  double selec = (double) (Max(index, 0)) /
    (double) (nhist - 1);

  /* Adjust using linear interpolation within the bin */
  if (index >= 0 && index < nhist - 1)
    selec += span_position(constbound, &hist[index], &hist[index + 1]) /
      (double) (nhist - 1);

  return selec;
}

/**
 * @brief Calculate the selectivity of "var && const" operator
 * @details The selectivity estimates the fraction of spans that overlap the
 * constant lower and upper bounds using the histograms of span lower and upper
 * bounds. Note that A && B <=> NOT (A <<# B OR A #>> B).
 *
 * Since A <<# B and A #>> B are mutually exclusive events we can
 * sum their probabilities to find probability of (A <<# B OR A #>> B).
 *
 * "(span/spanset) @> timestamptz" is equivalent to "span && [elem,elem]".
 * The caller already constructed the singular span from the element
 * constant, so just treat it the same as &&.
 */
static double
span_sel_overlaps(const SpanBound *const_lower, const SpanBound *const_upper,
  const SpanBound *hist_lower, const SpanBound *hist_upper, int nhist)
{
  /* If the spans do not overlap return 0.0 */
  if (span_bound_cmp(const_lower, &hist_upper[nhist - 1]) > 0 ||
      span_bound_cmp(&hist_lower[0], const_upper) > 0)
    return 0.0;

  /*
   * Sel = 1.0 - ( Sel(A <<# B) + Sel(A #>> B) )
   * Since
   * A << B when upper(A) < lower(B) and
   * A >> B when lower(A) > upper(B) then
   * Sel = 1.0 - ( Sel(upper(A) < lower(B)) + Sel(lower(A) > upper(B)) )
   * Sel = 1.0 - ( Sel(upper(A) < lower(B)) + ( 1 - Sel(lower(A) <= upper(B)) ) )
   */
  //EZ
  // double selec = span_sel_scalar(const_upper, hist_lower, nhist, false);
  // selec += (1.0 - span_sel_scalar(const_lower, hist_upper, nhist, true));
  // selec = 1.0 - selec;

  double selec = span_sel_scalar(const_lower, hist_upper, nhist, false);
  selec += (1.0 - span_sel_scalar(const_upper, hist_lower, nhist, true));
  selec = 1.0 - selec;
  return selec;
}

/**
 * @brief Calculate selectivity of "var <@ const" operator, i.e., estimate the
 * fraction of spans that fall within the constant lower and upper bounds
 * @details This uses the histograms of span lower bounds and span lengths, on
 * the assumption that the span lengths are independent of the lower bounds.
 */
static double
span_sel_contained(const SpanBound *const_lower, SpanBound *const_upper,
  const SpanBound *hist_lower, int hist_nvalues, const double *hist_length,
  int hist_length_nvalues)
{
  int i, upper_index;
  double prev_dist;
  double bin_width, upper_bin_width, sum_frac;

  /*
   * Begin by finding the bin containing the upper bound, in the lower bound
   * histogram. Any span with a lower bound > constant upper bound can't
   * match, i.e. there are no matches in bins greater than upper_index.
   */
  const_upper->inclusive = ! const_upper->inclusive;
  const_upper->lower = true;
  upper_index = span_bound_bsearch(const_upper, hist_lower, hist_nvalues,
    false);

  /*
   * If the upper bound is below the lower limit of the histogram, there are
   * no matches.
   */
  if (upper_index < 0)
    return 0.0;

  /*
   * If the upper bound is at or beyond the upper limit of the histogram,
   * start the loop at the last bin, as though the upper bound were within that
   * bin; span_position clamps its result to 1.0.
   */
  upper_index = Min(upper_index, hist_nvalues - 2);

  /*
   * Calculate upper_bin_width, i.e., the fraction of the (upper_index,
   * upper_index + 1) bin which is less than constant upper bound
   * using linear interpolation of distance function.
   */
  upper_bin_width = span_position(const_upper, &hist_lower[upper_index],
    &hist_lower[upper_index + 1]);

  /*
   * In the loop, dist and prev_dist are the distance of the "current" bin's
   * lower and upper bounds from the constant upper bound.
   *
   * bin_width represents the width of the current bin. Normally it is 1.0,
   * meaning a full width bin, but can be less in the corner cases: start
   * and end of the loop. We start with bin_width = upper_bin_width, because
   * we begin at the bin containing the upper bound.
   */
  prev_dist = 0.0;
  bin_width = upper_bin_width;

  sum_frac = 0.0;
  for (i = upper_index; i >= 0; i--)
  {
    double dist, hist_length_frac;
    bool final_bin = false;

    /*
     * dist -- distance from constant upper bound to the lower bound of
     * the current bin in the lower bound histogram. Or to the lower bound
     * of the constant span, if this is the final bin, containing the
     * constant lower bound.
     */
    if (span_bound_cmp(&hist_lower[i], const_lower) < 0)
    {
      dist = span_bound_distance(const_lower, const_upper);

      /*
       * Subtract from bin_width the portion of this bin that we want to
       * ignore.
       */
      bin_width -= span_position(const_lower, &hist_lower[i],
        &hist_lower[i + 1]);
      if (bin_width < 0.0)
        bin_width = 0.0;
      final_bin = true;
    }
    else
      dist = span_bound_distance(&hist_lower[i], const_upper);

    /*
     * Estimate the fraction of tuples in this bin that are narrow enough
     * to not exceed the distance to the constant upper bound.
     */
    hist_length_frac = calc_length_hist_frac(hist_length,
      hist_length_nvalues, prev_dist, dist, true);

    /*
     * Add the fraction of tuples in this bin, with a suitable length, to
     * the total.
     */
    sum_frac += hist_length_frac * bin_width / (double) (hist_nvalues - 1);

    if (final_bin)
      break;

    bin_width = 1.0;
    prev_dist = dist;
  }

  return sum_frac;
}

/**
 * @brief Calculate selectivity of "var @> const" operator, i.e., estimate the
 * fraction of spans that contain the constant lower and upper bounds
 * @details This uses the histograms of span lower bounds and span lengths, on
 * the assumption that the span lengths are independent of the lower bounds.
 */
static double
span_sel_contains(const SpanBound *const_lower, const SpanBound *const_upper,
  const SpanBound *hist_lower, int hist_nvalues, const double *hist_length,
  int hist_length_nvalues)
{
  int i, lower_index;
  double bin_width, lower_bin_width, sum_frac;
  double prev_dist;

  /* Find the bin containing the constant lower bound */
  lower_index = span_bound_bsearch(const_lower, hist_lower, hist_nvalues, true);

  /*
   * Calculate lower_bin_width, i.e., the fraction of the (lower_index,
   * lower_index + 1) bin which is greater than the constant lower bound
   * using linear interpolation of distance function.
   */
  if (lower_index >= 0 && lower_index < hist_nvalues - 1)
    lower_bin_width = span_position(const_lower, &hist_lower[lower_index],
      &hist_lower[lower_index + 1]);
  else
    lower_bin_width = 0.0;

  /*
   * Loop through all the lower bound bins, smaller than the constant lower
   * bound. In the loop, dist and prev_dist are the distance of the
   * "current" bin's lower and upper bounds from the constant upper bound.
   * We begin from constant lower bound, and walk afterwards, so the first bin's
   * upper bound is the constant lower bound, and its distance to the constant
   * upper bound is the length of the constant span.
   *
   * bin_width represents the width of the current bin. Normally it is 1.0,
   * meaning a full width bin, except for the first bin, which is only
   * counted up to the constant lower bound.
   */
  prev_dist = span_bound_distance(const_lower, const_upper);
  sum_frac = 0.0;
  bin_width = lower_bin_width;
  for (i = lower_index; i >= 0; i--)
  {
    double dist;
    double hist_length_frac;

    /*
     * dist -- distance from constant upper bound to the current value
     * of lower bound histogram or constant lower bound (if we've
     * reach it).
     */
    dist = span_bound_distance(&hist_lower[i], const_upper);

    /*
     * Get average fraction of length histogram which covers intervals
     * longer than (or equal to) distance to the constant upper bound.
     */
    hist_length_frac = 1.0 - calc_length_hist_frac(hist_length,
      hist_length_nvalues, prev_dist, dist, false);

    sum_frac += hist_length_frac * bin_width / (double) (hist_nvalues - 1);

    bin_width = 1.0;
    prev_dist = dist;
  }

  return sum_frac;
}

/*****************************************************************************/

/**
 * @brief Return the lower and the upper bounds of the histogram of the bounds
 * of statistics
 */
static void
span_stats_deserialize_bounds(const SpanStats *stats, SpanBound **lower,
  SpanBound **upper)
{
  *lower = palloc(sizeof(SpanBound) * stats->nbounds);
  *upper = palloc(sizeof(SpanBound) * stats->nbounds);
  for (int i = 0; i < stats->nbounds; i++)
    span_deserialize(&stats->bounds[i], &(*lower)[i], &(*upper)[i]);
  return;
}

/**
 * @brief Return true if the statistics of spans have the histograms the
 * estimate of an operator reads, those of the lengths being read by `@>` and
 * `<@` alone
 */
bool
span_stats_has_histograms(const SpanStats *stats, MeosOper oper)
{
  return stats->nbounds >= 2 && (stats->nlengths >= 2 ||
    (oper != CONTAINS_OP && oper != CONTAINED_OP));
}

/**
 * @ingroup meos_setspan_stats
 * @brief Return the fraction of the spans of a column that satisfy an operator
 * with respect to a constant span, estimated from the statistics of the column
 * @details The column is the left operand of the operator. The estimate is for
 * the values that are not null and lies between 0 and 1. It is a default one
 * when the statistics have no histogram or the operator is not one of `<`,
 * `<=`, `>`, `>=`, `&&`, `@>`, `<@`, and the position operators of the value
 * and the time dimensions.
 * @param[in] stats Statistics of the spans of the column
 * @param[in] oper Operator
 * @param[in] s Constant span
 * @errval DBL_MAX
 * @csqlfn #Span_stats_sel()
 */
double
span_stats_sel(const SpanStats *stats, MeosOper oper, const Span *s)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats, DBL_MAX); VALIDATE_NOT_NULL(s, DBL_MAX);
  if (! ensure_span_isof_type(s, stats->spantype))
    return DBL_MAX;

  if (! span_stats_has_histograms(stats, oper))
    return span_sel_default(oper);

  /* Convert the histogram of spans into histograms of its lower and upper
   * bounds, and extract the bounds of the constant */
  int nhist = stats->nbounds;
  SpanBound *hist_lower, *hist_upper;
  span_stats_deserialize_bounds(stats, &hist_lower, &hist_upper);
  SpanBound const_lower, const_upper;
  span_deserialize(s, &const_lower, &const_upper);

  double selec;
  /*
   * Calculate the restriction selectivity of the various operators.
   *
   * The regular B-tree comparison operators (<, <=, >, >=) compare
   * the lower bounds first, and then the upper bounds for values with
   * equal lower bounds. Estimate that by comparing the lower bounds
   * only. This gives a fairly accurate estimate assuming there
   * aren't many rows with a lower bound equal to the constant's
   * lower bound. These operators work only for the span,span
   * combination of parameters. This is because the B-tree stores the
   * values, not their bounding boxes.
   *
   * For the relative position operators (<<#, &<#, #>>, #>&) which are
   * based on bounding boxes the selectivity is estimated by determining
   * the fraction of values less than (or less than or equal to) a given
   * constant in the histograms of span bounds.
   *
   * The other operators (&&, @>, <@, and -|-) have specific procedures
   * above.
   */
  if (oper == LT_OP)
    selec = span_sel_scalar(&const_lower, hist_lower, nhist, false);
  else if (oper == LE_OP)
    selec = span_sel_scalar(&const_lower, hist_lower, nhist, true);
  else if (oper == GT_OP)
    selec = 1.0 - span_sel_scalar(&const_lower, hist_lower, nhist, false);
  else if (oper == GE_OP)
    selec = 1.0 - span_sel_scalar(&const_lower, hist_lower, nhist, true);
  else if (oper == LEFT_OP || oper == BEFORE_OP)
    /* var <<# const when upper(var) < lower(const)*/
    selec = span_sel_scalar(&const_lower, hist_upper, nhist, false);
  else if (oper == OVERLEFT_OP || oper == OVERBEFORE_OP)
    /* var &<# const when upper(var) <= upper(const) */
    selec = span_sel_scalar(&const_upper, hist_upper, nhist, true);
  else if (oper == RIGHT_OP || oper == AFTER_OP)
    /* var #>> const when lower(var) > upper(const) */
    selec = 1.0 - span_sel_scalar(&const_upper, hist_lower, nhist, true);
  else if (oper == OVERRIGHT_OP || oper == OVERAFTER_OP)
    /* var #&> const when lower(var) >= lower(const)*/
    selec = 1.0 - span_sel_scalar(&const_lower, hist_lower, nhist, false);
  else if (oper == OVERLAPS_OP)
    selec = span_sel_overlaps(&const_lower, &const_upper, hist_lower,
      hist_upper, nhist);
  else if (oper == CONTAINS_OP)
    selec = span_sel_contains(&const_lower, &const_upper, hist_lower,
      nhist, stats->lengths, stats->nlengths);
  else if (oper == CONTAINED_OP)
    selec = span_sel_contained(&const_lower, &const_upper, hist_lower,
      nhist, stats->lengths, stats->nlengths);
  else if (oper == ADJACENT_OP)
    // TODO Analyze whether a similar approach as PostgreSQL selectivity
    // estimation for equality can be used. There, they estimate 1/n if
    // the value is not in the MCV
    selec = span_sel_default(oper);
  else
    selec = span_sel_default(oper);

  pfree(hist_lower); pfree(hist_upper);
  return Min(Max(selec, 0.0), 1.0);
}

/*****************************************************************************
 * Join selectivity
 *****************************************************************************/

/**
 * @brief Return a default join selectivity estimate for given operator, when
 * we don't have statistics or cannot use them for some reason
 * @details One estimate answers every operator here, which is what PostgreSQL
 * does on the join side as well: @p areajoinsel and @p contjoinsel each answer
 * a constant of their own and read neither the operator nor the operands.
 */
double
span_joinsel_default(MeosOper oper UNUSED)
{
  return DEFAULT_TEMP_JOINSEL;
}

/*****************************************************************************/

/**
 * @brief Given two histograms of span bounds, estimate the fraction of values
 * in the first histogram that are less than (or equal to, if `equal` argument
 * is true) a value in the second histogram
 *
 * This function is used for estimating the join selectivity for all span
 * operators. This estimation is described in the following paper:
 *
 * Diogo Repas, Zhicheng Luo, Maxime Schoemans, and Mahmoud Sakr, 2022
 * Selectivity Estimation of Inequality Joins In Databases
 * https://doi.org/10.48550/arXiv.2206.07396
 *
 * The attributes being joined will be treated as random variables that follow
 * a distribution modeled by a Probability Density Function (PDF). Let the two
 * attributes be denoted X, Y. This function finds the probability P(X < Y).
 * Note that the PDFs of the two variables can easily be obtained from their
 * bounds histogram, respectively `hist1` and `hist2`.
 *
 * Let the PDF of X, Y be denoted as f_X, f_Y. The probability P(X < Y) can be
 * formalized as follows:
 * P(X < Y)= integral_-inf^inf( integral_-inf^y ( f_X(x) * f_Y(y) dx dy ) )
 *         = integral_-inf^inf( F_X(y) * f_Y(y) dy )
 * where F_X(y) denote the Cumulative Distribution Function of X at y. Note
 * that F_X is the restriction (non-join) selectivity estimation, which is
 * implemented using the function `span_sel_scalar`.
 *
 * Now given the histograms of the two attributes X, Y, we note the following:
 * - The PDF of Y is a step (that is, constant piece-wise) function where each
 *   piece is defined in a bin of Y's histogram
 * - The CDF of X is linear piece-wise, where each piece is defined in a bin
 *   of X's histogram)
 * This leads to the conclusion that their product (used to calculate the
 * equation above) is also linear piece-wise. A new piece starts whenever
 * either the bin of X or the bin of Y changes. By performing a parallel scan
 * of the two span bound histograms of X and Y, we evaluate one piece of the
 * result between every two consecutive span bounds in the union of the two
 * histograms.
 *
 * Given that the product F_X * f_y is linear in the interval between every two
 * consecutive span bounds, let them be denoted `prev`, `cur`, it can be shown
 * that the above formula can be discretized into the following:
 * P(X < Y) =
 *   0.5 * sum_0^{n+m-1} ( ( F_X(prev) + F_X(cur) ) * ( F_Y(cur) - F_Y(prev) ) )
 * where n, m are the lengths of the two histograms.
 *
 * As such, it is possible to fully compute the join selectivity as a summation
 * of CDFs, iterating over the bounds of the two histograms. This maximizes
 * code reuse, since the CDF is computed using the `span_sel_scalar` function,
 * which is used for restriction (non-join) selectivity estimation.
 */
static double
span_joinsel_scalar(const SpanBound *hist1, int nhist1, const SpanBound *hist2,
  int nhist2, bool equal UNUSED)
{
  /* A histogram will never have less than 2 values (1 bin) */
  assert(nhist1 > 1);
  assert(nhist2 > 1);

  /* Fast-forward i and j to start of iteration */
  int i, j;
  for (i = 0; i < nhist1 && span_bound_cmp(&hist1[i], &hist2[0]) < 0; i++);
  for (j = 0; j < nhist2 && span_bound_cmp(&hist2[j], &hist1[0]) < 0; j++);

  /* Do the estimation on overlapping regions */
  double selec = 0.0,  /* initialisation */
    prev_sel1 = -1.0,  /* to skip the first iteration */
    prev_sel2 = 0.0;   /* make compiler quiet */
  while (i < nhist1 && j < nhist2)
  {
    SpanBound cur_sync;
    if (span_bound_cmp(&hist1[i], &hist2[j]) < 0)
      cur_sync = hist1[i++];
    else if (span_bound_cmp(&hist1[i], &hist2[j]) > 0)
      cur_sync = hist2[j++];
    else
    {
      /* If equal, skip one */
      cur_sync = hist1[i];
      i++;
      j++;
    }
    double cur_sel1 = span_sel_scalar(&cur_sync, hist1, nhist1, false);
    double cur_sel2 = span_sel_scalar(&cur_sync, hist2, nhist2, false);

    /* Skip the first iteration */
    if (prev_sel1 >= 0)
      selec += (prev_sel1 + cur_sel1) * (cur_sel2 - prev_sel2);

    /* Prepare for the next iteration */
    prev_sel1 = cur_sel1;
    prev_sel2 = cur_sel2;
  }
  selec /= 2;

  /* Include remainder of hist2 if any */
  if (j < nhist2)
    selec += 1 - prev_sel2;

  return selec;
}

/**
 * @brief Look up the fraction of values in the first histogram that satisfy an
 * operator with respect to a value in the second histogram
 * @details For `@>` and `<@`, each entry of the first histogram is a constant
 * on the left of the operator, so the spans of the second column that a
 * constant contains are those estimated by #span_sel_contained, and those that
 * contain it by #span_sel_contains. The lengths are those of the second column.
 */
static double
span_joinsel_oper(const SpanBound *lower1, SpanBound *upper1, int nhist1,
  const SpanBound *lower2, const SpanBound *upper2, int nhist2,
  const double *length, int length_nvalues, MeosOper oper)
{
  /* If the spans do not overlap return 0.0 */
  if (span_bound_cmp(&lower1[0], &upper2[nhist2 - 1]) > 0 ||
      span_bound_cmp(&lower2[0], &upper1[nhist1 - 1]) > 0)
    return 0.0;

  double selec = 0.0; /* make compiler quiet */
  if (oper == OVERLAPS_OP)
  {
    selec = 1.0;
    selec -= span_joinsel_scalar(upper1, nhist1, lower2, nhist2, false);
    selec -= span_joinsel_scalar(upper2, nhist2, lower1, nhist1, true);
  }
  else if (oper == CONTAINS_OP)
  {
    for (int i = 0; i < nhist1 - 1; ++i)
      selec += span_sel_contained(&lower1[i], &upper1[i], lower2, nhist2,
        length, length_nvalues);
    selec /= (nhist1 - 1);
  }
  else if (oper == CONTAINED_OP)
  {
    for (int i = 0; i < nhist1 - 1; ++i)
      selec += span_sel_contains(&lower1[i], &upper1[i], lower2, nhist2,
        length, length_nvalues);
    selec /= (nhist1 - 1);
  }
  return selec;
}

/**
 * @ingroup meos_setspan_stats
 * @brief Return the fraction of the pairs of spans of two columns that satisfy
 * an operator, estimated from the statistics of the columns
 * @details The first column is the left operand of the operator. The estimate
 * is for the values that are not null and lies between 0 and 1. It is a
 * default one when the statistics have no histogram or the operator is not one
 * of `<`, `<=`, `>`, `>=`, `&&`, `@>`, `<@`, and the position operators of the
 * value and the time dimensions.
 * @param[in] stats1 Statistics of the spans of the first column
 * @param[in] oper Operator
 * @param[in] stats2 Statistics of the spans of the second column
 * @errval DBL_MAX
 * @csqlfn #Span_stats_joinsel()
 */
double
span_stats_joinsel(const SpanStats *stats1, MeosOper oper,
  const SpanStats *stats2)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(stats1, DBL_MAX); VALIDATE_NOT_NULL(stats2, DBL_MAX);
  if (stats1->spantype != stats2->spantype)
  {
    meos_error(ERROR, MEOS_ERR_INVALID_ARG_TYPE,
      "The statistics must be of the same span type: %s, %s",
      meostype_name(stats1->spantype), meostype_name(stats2->spantype));
    return DBL_MAX;
  }

  /* The histogram of the lengths is read for the second column alone */
  int nhist1 = stats1->nbounds, nhist2 = stats2->nbounds;
  if (nhist1 < 2 || ! span_stats_has_histograms(stats2, oper))
    return span_joinsel_default(oper);

  /* Convert the histograms of spans into histograms of their bounds */
  SpanBound *lower1, *upper1, *lower2, *upper2;
  span_stats_deserialize_bounds(stats1, &lower1, &upper1);
  span_stats_deserialize_bounds(stats2, &lower2, &upper2);

  double selec;
  /*
   * Calculate the join selectivity of the various operators.
   *
   * The regular B-tree comparison operators (<, <=, >, >=) compare
   * the lower bounds first, and then the upper bounds for values with
   * equal lower bounds. Estimate that by comparing the lower bounds
   * only. This gives a fairly accurate estimate assuming there
   * aren't many rows with a lower bound equal to the constant's
   * lower bound. These operators work only for the span,span
   * combination of parameters. This is because the B-tree stores the
   * values, not their bounding boxes.
   *
   * For the relative position operators (<<#, &<#, #>>, #>&) which are
   * based on bounding boxes the selectivity is estimated by determining
   * the fraction of values less than (or less than or equal to) a given
   * constant in the histograms of span bounds.
   *
   * The other operators (&&, @>, and <@) have specific procedures above.
   */
  if (oper == LT_OP)
    selec = span_joinsel_scalar(lower1, nhist1, lower2, nhist2, false);
  else if (oper == LE_OP)
    selec = span_joinsel_scalar(lower1, nhist1, lower2, nhist2, true);
  else if (oper == GT_OP)
    selec = 1.0 - span_joinsel_scalar(lower1, nhist1, lower2, nhist2, true);
  else if (oper == GE_OP)
    selec = 1.0 - span_joinsel_scalar(lower1, nhist1, lower2, nhist2, false);
  else if (oper == LEFT_OP)
    /* var1 << var2 when upper(var1) < lower(var2)*/
    selec = span_joinsel_scalar(upper1, nhist1, lower2, nhist2, false);
  else if (oper == OVERLEFT_OP)
    /* var1 &< var2 when upper(var1) <= upper(var2) */
    selec = span_joinsel_scalar(upper1, nhist1, upper2, nhist2, true);
  else if (oper == RIGHT_OP)
    /* var1 >> var2 when lower(var1) > upper(var2) */
    selec = span_joinsel_scalar(upper2, nhist2, lower1, nhist1, false);
  else if (oper == OVERRIGHT_OP)
    /* var1 &> var2 when lower(var1) >= lower(var2) */
    selec = span_joinsel_scalar(lower2, nhist2, lower1, nhist1, true);
  else if (oper == BEFORE_OP)
    /* var1 <<# var2 when upper(var1) < lower(var2)*/
    selec = span_joinsel_scalar(upper1, nhist1, lower2, nhist2, false);
  else if (oper == OVERBEFORE_OP)
    /* var1 &<# var2 when upper(var1) <= upper(var2) */
    selec = span_joinsel_scalar(upper1, nhist1, upper2, nhist2, true);
  else if (oper == AFTER_OP)
    /* var1 #>> var2 when lower(var1) > upper(var2) */
    selec = span_joinsel_scalar(upper2, nhist2, lower1, nhist1, false);
  else if (oper == OVERAFTER_OP)
    /* var1 #&> var2 when lower(var1) >= lower(var2) */
    selec = span_joinsel_scalar(lower2, nhist2, lower1, nhist1, true);
  else if (oper == OVERLAPS_OP || oper == CONTAINS_OP || oper == CONTAINED_OP)
    /* specific function for these operators */
    selec = span_joinsel_oper(lower1, upper1, nhist1, lower2, upper2, nhist2,
      stats2->lengths, stats2->nlengths, oper);
  else if (oper == ADJACENT_OP)
    selec = span_joinsel_default(oper);
  else
    selec = span_sel_default(oper);

  pfree(lower1); pfree(upper1); pfree(lower2); pfree(upper2);
  return Min(Max(selec, 0.0), 1.0);
}

/*****************************************************************************/
