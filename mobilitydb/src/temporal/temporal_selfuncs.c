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
 * @brief Functions for selectivity estimation of operators on temporal types
 * whose bounding box is a `tstzspan`, that is, the `talpha` types
 * @details The operators currently supported are as follows
 * - B-tree comparison operators: `<`, `<=`, `>`, `>=`
 * - Bounding box operators: `&&`, `@>`, `<@`, `~=`
 * - Relative position operators: `<<#`, `&<#`, `#>>`, `#>>`
 * - Ever/always comparison operators: `?=`, `%=`, `?<>`, `%<>`, `?<, `%<`,
 * ... These still need to be defined. TODO
 */

#include "pg_temporal/temporal_selfuncs.h"

/* C */
#include <assert.h>
/* PostgreSQL */
#include <parser/parsetree.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/span.h"
#include "temporal/span_stats.h"
#include "temporal/tbox.h"
#include "geo/stbox.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/span_selfuncs.h"
#include "pg_geo/tspatial_selfuncs.h"
#if POINTCLOUD
  #include <meos_pointcloud.h>
  #include "pointcloud/tpcbox.h"
  #include "pointcloud/tpc_boxops.h"
#endif

/*****************************************************************************
 * Internal functions computing selectivity
 * The functions assume that the value and time dimensions of temporal values
 * are independent and thus the selectivity values obtained by analyzing the
 * histograms for each dimension can be multiplied.
 *****************************************************************************/

/**
 * @brief Transform the constant into a timestamptz span
 */
static bool
temporal_const_to_tstzspan(Node *other, Span *s)
{
  Oid consttype = ((Const *) other)->consttype;
  Datum constvalue = ((Const *) other)->constvalue;
  MeosType type = oid_meostype(consttype);
  if (time_type(type))
    span_const_to_span(other, s);
  else if (talpha_type(type))
    temporal_set_bbox(DatumGetTemporalP(constvalue), s);
  else
    return false;
  return true;
}

/**
 * @brief Transform the constant into a temporal box
 */
bool
tnumber_const_to_span_tstzspan(const Node *other, Span **s, Span **p)
{
  Oid consttypid = ((Const *) other)->consttype;
  MeosType type = oid_meostype(consttypid);
  Span span;
  /* A constant of the time domain bounds the time dimension and one of the
   * number domain bounds the value dimension; either is reduced to its
   * bounding span by the same converter, whether it is a base value, a set, a
   * span or a span set */
  if (time_type(type))
  {
    span_const_to_span(other, &span);
    *p = span_copy(&span);
  }
  else if (span_basetype(type) || set_spantype(type) || span_type(type) ||
    spanset_type(type))
  {
    span_const_to_span(other, &span);
    *s = span_copy(&span);
  }
  else if (type == T_TBOX)
  {
    const TBox *box = DatumGetTboxP(((Const *) other)->constvalue);
    if (MEOS_FLAGS_GET_X(box->flags))
      *s = span_copy(&box->span);
    if (MEOS_FLAGS_GET_T(box->flags))
      *p = span_copy(&box->period);
  }
  else if (tnumber_type(type))
  {
    const Temporal *temp = DatumGetTemporalP(((Const *) other)->constvalue);
    TBox box;
    tnumber_set_tbox(temp, &box);
    *s = span_copy(&box.span);
    *p = span_copy(&box.period);
  }
  else
  {
    /* Error */
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Unknown type for selectivity estimation: %d", type);
    return false;
  }
  return true;
}

/**
 * @brief Transform the constant into a spatiotemporal box
 * @note This function is also used for temporal network points
 */
static bool
tspatial_const_to_stbox(Node *other, STBox *box)
{
  Oid consttype = ((Const *) other)->consttype;
  Datum constvalue = ((Const *) other)->constvalue;
  MeosType type = oid_meostype(consttype);
  if (spatial_basetype(type))
    spatial_set_stbox(constvalue, type, box);
  else if (time_type(type))
  {
    /* A constant of the time domain bounds the time dimension alone, whether
     * it is a timestamptz, a set, a span or a span set */
    Span span;
    span_const_to_span(other, &span);
    tstzspan_set_stbox(&span, box);
  }
  else if (type == T_STBOX)
    memcpy(box, DatumGetSTboxP(constvalue), sizeof(STBox));
  else if (tspatial_type(type))
    tspatial_set_stbox(DatumGetTemporalP(constvalue), box);
#if POINTCLOUD
  /* A temporal pointcloud value bounds itself with a `TPCBox`, whose leading
   * fields are those of an `STBox`; the estimator reads the spatial and time
   * dimensions and the `pcid` the box carries beyond them is recovered by the
   * operator's own recheck, exactly as the SP-GiST opclasses do. */
  else if (type == T_TPCBOX)
    tpcbox_set_stbox(DatumGetTpcboxP(constvalue), box);
  else if (tpointcloud_temptype(type))
  {
    TPCBox tpcbox;
    temporal_set_bbox(DatumGetTemporalP(constvalue), &tpcbox);
    tpcbox_set_stbox(&tpcbox, box);
  }
#endif /* POINTCLOUD */
  else
  {
    /* Error */
    meos_error(ERROR, MEOS_ERR_INTERNAL_ERROR,
      "Unknown type for selectivity estimation: %d", type);
    return false;
  }
  return true;
}

/*****************************************************************************/

/**
 * @brief Return a default selectivity estimate for the operator when we don't
 * have statistics or cannot use them for some reason
 */
static double
temporal_sel_default(MeosOper oper)
{
  switch (oper)
  {
    case OVERLAPS_OP:
      return 0.005;

    case CONTAINS_OP:
    case CONTAINED_OP:
      return 0.002;

    case SAME_OP:
      return 0.001;

    case LEFT_OP:
    case RIGHT_OP:
    case OVERLEFT_OP:
    case OVERRIGHT_OP:
    case AFTER_OP:
    case BEFORE_OP:
    case OVERAFTER_OP:
    case OVERBEFORE_OP:

      /* these are similar to regular scalar inequalities */
      return DEFAULT_INEQ_SEL;

    default:
      /* all operators should be handled above, but just in case */
      return 0.001;
  }
}

/**
 * @brief Return a default selectivity estimate for the operator when we don't
 * have statistics or cannot use them for some reason
 */
float8
tnumber_sel_default(MeosOper operator)
{
  switch (operator)
  {
    case OVERLAPS_OP:
      return 0.005;

    case CONTAINS_OP:
    case CONTAINED_OP:
      return 0.002;

    case SAME_OP:
      return 0.001;

    case LEFT_OP:
    case RIGHT_OP:
    case OVERLEFT_OP:
    case OVERRIGHT_OP:
    case ABOVE_OP:
    case BELOW_OP:
    case OVERABOVE_OP:
    case OVERBELOW_OP:
    case AFTER_OP:
    case BEFORE_OP:
    case OVERAFTER_OP:
    case OVERBEFORE_OP:

      /* these are similar to regular scalar inequalities */
      return DEFAULT_INEQ_SEL;

    default:
      /* all operators should be handled above, but just in case */
      return 0.001;
  }
}

/**
 * @brief Return a default restriction selectivity estimate for a given
 * operator, when we don't have statistics or cannot use them for some reason
 */
static float8
tspatial_sel_default(MeosOper oper)
{
  switch (oper)
  {
    case OVERLAPS_OP:
      return 0.005;

    case CONTAINS_OP:
    case CONTAINED_OP:
      return 0.002;

    case SAME_OP:
      return 0.001;

    case LEFT_OP:
    case RIGHT_OP:
    case OVERLEFT_OP:
    case OVERRIGHT_OP:
    case ABOVE_OP:
    case BELOW_OP:
    case OVERABOVE_OP:
    case OVERBELOW_OP:
    case FRONT_OP:
    case BACK_OP:
    case OVERFRONT_OP:
    case OVERBACK_OP:
    case AFTER_OP:
    case BEFORE_OP:
    case OVERAFTER_OP:
    case OVERBEFORE_OP:
      /* these are similar to regular scalar inequalities */
      return DEFAULT_INEQ_SEL;

    default:
      /* all operators should be handled above, but just in case */
      return 0.001;
  }
}

/*****************************************************************************/

/**
 * @brief Return a default join selectivity estimate for given operator, when
 * we don't have statistics or cannot use them for some reason
 */
float8
temporal_joinsel_default(Oid operid UNUSED)
{
  // TODO take care of the operators
  return 0.001;
}

/**
 * @brief Return a default join selectivity estimate for given operator, when
 * we don't have statistics or cannot use them for some reason
 */
float8
tnumber_joinsel_default(MeosOper oper UNUSED)
{
  // TODO take care of the operators
  return 0.001;
}

/**
 * @brief Return a default join selectivity estimate for a given operator,
 * when we don't have statistics or cannot use them for some reason
 */
static float8
tspatial_joinsel_default(MeosOper oper)
{
  switch (oper)
  {
    case OVERLAPS_OP:
      return 0.005;

    case CONTAINS_OP:
    case CONTAINED_OP:
      return 0.002;

    case SAME_OP:
      return 0.001;

    case LEFT_OP:
    case RIGHT_OP:
    case OVERLEFT_OP:
    case OVERRIGHT_OP:
    case ABOVE_OP:
    case BELOW_OP:
    case OVERABOVE_OP:
    case OVERBELOW_OP:
    case FRONT_OP:
    case BACK_OP:
    case OVERFRONT_OP:
    case OVERBACK_OP:
    case AFTER_OP:
    case BEFORE_OP:
    case OVERAFTER_OP:
    case OVERBEFORE_OP:
      /* these are similar to regular scalar inequalities */
      return DEFAULT_INEQ_SEL;

    default:
      /* all operators should be handled above, but just in case */
      return 0.001;
  }
}

/*****************************************************************************/

/**
 * @brief Return true if the type is a time type, that is, the type of the time
 * dimension that every temporal bounding box carries
 */
static bool
time_sel_type(MeosType type)
{
  return timespan_basetype(type) || timeset_type(type) ||
    timespan_type(type) || timespanset_type(type);
}

/**
 * @brief Return true if the type may be an operand of an operator whose
 * selectivity is estimated for the `Temporal` family
 * @details Such a type is a time type or a temporal type whose bounding box is
 * a `tstzspan`.
 */
static bool
temporal_sel_type(MeosType type)
{
  return time_sel_type(type) || talpha_type(type);
}

/**
 * @brief Return true if the type may be an operand of an operator whose
 * selectivity is estimated for the `TNumber` family
 * @details Such a type is a time type, a type of the number value domain, or
 * a temporal type whose bounding box is a `tbox`.
 */
static bool
tnumber_sel_type(MeosType type)
{
  return time_sel_type(type) || tnumber_basetype(type) ||
    numset_type(type) || numspan_type(type) || type == T_TBOX ||
    tnumber_type(type);
}

/**
 * @brief Return true if the type may be an operand of an operator whose
 * selectivity is estimated for the `TSpatial` family
 * @details This is the case for a time type, a spatial base type, or a
 * temporal type whose bounding box is an `stbox`.
 */
static bool
tspatial_sel_type(MeosType type)
{
  if (time_sel_type(type) || spatial_basetype(type) || type == T_STBOX ||
      tspatial_type(type))
    return true;
#if POINTCLOUD
  /* A temporal pointcloud value and its box are estimated for this family
   * through the `STBox` prefix that a `TPCBox` carries */
  if (type == T_TPCBOX || tpointcloud_temptype(type))
    return true;
#endif /* POINTCLOUD */
  return false;
}

/**
 * @brief Return true if the selectivity of the operator is estimated for the
 * `Temporal` family
 */
static bool
temporal_oper_sel(MeosOper oper UNUSED, MeosType ltype,
  MeosType rtype)
{
  return temporal_sel_type(ltype) && temporal_sel_type(rtype);
}

/**
 * @brief Return true if the selectivity of the operator is estimated for the
 * `TNumber` family
 */
bool
tnumber_oper_sel(Oid operid UNUSED, MeosType ltype,
  MeosType rtype)
{
  return tnumber_sel_type(ltype) && tnumber_sel_type(rtype);
}

/**
 * @brief Return true if the selectivity of the operator is estimated for the
 * `TSpatial` family
 */
static bool
tspatial_oper_sel(Oid operid UNUSED, MeosType ltype,
  MeosType rtype)
{
  return tspatial_sel_type(ltype) && tspatial_sel_type(rtype);
}

/**
 * @brief Get enumeration value associated to the operator according to the
 * family
 */
static bool
temporal_oper_sel_family(MeosOper oper UNUSED, MeosType ltype,
  MeosType rtype, TemporalFamily tempfamily)
{
  /* Get enumeration value associated to the operator */
  assert(tempfamily == TEMPORALTYPE || tempfamily == TNUMBERTYPE ||
    tempfamily == TSPATIALTYPE);

  if (tempfamily == TEMPORALTYPE)
    return temporal_oper_sel(oper, ltype, rtype);
  else if (tempfamily == TNUMBERTYPE)
    return tnumber_oper_sel(oper, ltype, rtype);
  else /* tempfamily == TSPATIALTYPE */
    return tspatial_oper_sel(oper, ltype, rtype);
}

/*****************************************************************************/

/**
 * @brief Return the product of the selectivity estimated so far and that of
 * one more dimension, negative when either is negative, that is, when the
 * column has no statistics for a dimension
 */
static Selectivity
sel_dim_product(Selectivity selec, Selectivity dimselec)
{
  return (selec < 0.0 || dimselec < 0.0) ? -1.0 : selec * dimselec;
}

/**
 * @brief Return true if the operator is a position operator of the space or
 * value dimension
 * @details The restriction estimate of #temporal_sel and the join estimate of
 * #tspatial_joinsel_components read the dimension of an operator from it
 */
static bool
space_position_oper(MeosOper oper)
{
  return (oper == LEFT_OP || oper == OVERLEFT_OP ||
    oper == RIGHT_OP || oper == OVERRIGHT_OP ||
    oper == BELOW_OP || oper == OVERBELOW_OP ||
    oper == ABOVE_OP || oper == OVERABOVE_OP ||
    oper == FRONT_OP || oper == OVERFRONT_OP ||
    oper == BACK_OP || oper == OVERBACK_OP);
}

/**
 * @brief Return true if the operator is a position operator of the time
 * dimension
 * @details The restriction estimate of #temporal_sel and the join estimate of
 * #tspatial_joinsel_components read the dimension of an operator from it
 */
static bool
time_position_oper(MeosOper oper)
{
  return (oper == BEFORE_OP || oper == OVERBEFORE_OP ||
    oper == AFTER_OP || oper == OVERAFTER_OP);
}

/**
 * @brief Return an estimate of the selectivity of the search period and the
 * operator for columns of temporal values
 * @details For the traditional comparison operators (<, <=, ...), we follow the
 * approach for range types in PostgreSQL, this function computes the
 * selectivity for <, <=, >, and >=, while the selectivity functions for = and
 * <> are eqsel and neqsel, respectively.
 */
Selectivity
temporal_sel_tstzspan(VariableStatData *vardata, Span *s, MeosOper oper)
{
  Selectivity selec;

  /*
   * There is no ~= operator for time types and thus it is necessary to
   * take care of this operator here.
   */
  if (oper == SAME_OP)
  {
    Oid operid = meosoper_oid(EQ_OP, T_TSTZSPAN, T_TSTZSPAN);
    selec = var_eq_const(vardata, operid, DEFAULT_COLLATION_OID,
      SpanPGetDatum(s), false, false, false);
  }
  else if (oper == OVERLAPS_OP || oper == CONTAINS_OP ||
    oper == CONTAINED_OP ||  oper == ADJACENT_OP ||
    oper == BEFORE_OP || oper == OVERBEFORE_OP ||
    oper == AFTER_OP || oper == OVERAFTER_OP ||
    /* For b-tree comparisons, temporal values are first compared wrt
     * their bounding boxes, and if these are equal, other criteria apply.
     * For selectivity estimation we approximate by taking into account
     * only the bounding boxes. In the case here the bounding box is a
     * period and thus we can use the period selectivity estimation */
    oper == LT_OP || oper == LE_OP || oper == GT_OP || oper == GE_OP)
  {
    /* Convert the period as a span to call the span selectivity functions */
    selec = span_sel_hist(vardata, s, oper, TIME_SEL);
  }
  else /* Unknown operator */
  {
    selec = temporal_sel_default(oper);
  }
  return selec;
}

/**
 * @brief Return an estimate of the selectivity of the temporal search box and
 * the operator for columns of temporal numbers
 * @details For the traditional comparison operators (<, <=, ...) we follow the
 * approach for span types in PostgreSQL, this function computes the selectivity
 * for <, <=, >, and >=, while the selectivity functions for = and <> are eqsel
 * and neqsel, respectively.
 */
Selectivity
tnumber_sel_span_tstzspan(VariableStatData *vardata, Span *span, Span *period,
  MeosOper oper)
{
  /* Enable the multiplication of the selectivity of the value and time
   * dimensions since either may be missing */
  Selectivity selec = 1.0;

  /*
   * There is no ~= operator for span/time types and thus it is necessary to
   * take care of this operator here.
   */
  if (oper == SAME_OP)
  {
    /* Selectivity for the value dimension */
    if (span)
    {
      Oid value_oprid = meosoper_oid(EQ_OP, span->spantype, span->spantype);
      selec *= var_eq_const(vardata, value_oprid, DEFAULT_COLLATION_OID,
        PointerGetDatum(span), false, false, false);
    }
    /* Selectivity for the time dimension */
    if (period)
    {
      Oid tstzspan_oprid = meosoper_oid(EQ_OP, period->spantype, period->spantype);
      selec *= var_eq_const(vardata, tstzspan_oprid, DEFAULT_COLLATION_OID,
        SpanPGetDatum(period), false, false, false);
    }
  }
  else if (oper == OVERLAPS_OP || oper == CONTAINS_OP ||
    oper == CONTAINED_OP ||
    /* For b-tree comparisons, temporal values are first compared wrt
     * their bounding boxes, and if these are equal, other criteria apply.
     * For selectivity estimation we approximate by taking into account
     * only the bounding boxes. */
    oper == LT_OP || oper == LE_OP ||
    oper == GT_OP || oper == GE_OP)
  {
    /* Selectivity for the value dimension */
    if (span)
      selec = sel_dim_product(selec,
        span_sel_hist(vardata, span, oper, VALUE_SEL));
    /* Selectivity for the time dimension */
    if (period)
      /* Convert the period as a span to call the span selectivity functions */
      selec = sel_dim_product(selec,
        span_sel_hist(vardata, (Span *) period, oper, TIME_SEL));
  }
  else if (oper == LEFT_OP || oper == RIGHT_OP ||
    oper == OVERLEFT_OP || oper == OVERRIGHT_OP)
  {
    /* Selectivity for the value dimension, the default one when the
     * constant lacks it */
    selec = span ? span_sel_hist(vardata, span, oper, VALUE_SEL) : -1.0;
  }
  else if (oper == BEFORE_OP || oper == AFTER_OP ||
    oper == OVERBEFORE_OP || oper == OVERAFTER_OP)
  {
    /* Selectivity for the time dimension, the default one when the
     * constant lacks it */
    selec = period ?
      span_sel_hist(vardata, (Span *) period, oper, TIME_SEL) : -1.0;
  }
  else /* Unknown operator */
  {
    selec = tnumber_sel_default(oper);
  }
  return selec;
}

/*****************************************************************************/

/**
 * @brief Estimate the selectivity value of the operators for temporal types
 * whose bounding box is a timestamptz span, that is, tbool and ttext
 */
Selectivity
temporal_sel(PlannerInfo *root, Oid operid, List *args, int varRelid,
  TemporalFamily tempfamily)
{
  VariableStatData vardata;
  Node *other;
  bool varonleft;
  Selectivity selec;

  /* Determine whether we can estimate selectivity for the operator */
  MeosType ltype, rtype;
  MeosOper oper = oid_meosoper(operid, &ltype, &rtype);
  if (! temporal_oper_sel_family(oper, ltype, rtype, tempfamily))
    /* In the case of unknown operator */
    return DEFAULT_TEMP_SEL;

  /*
   * If expression is not (variable op something) or (something op
   * variable), then punt and return a default estimate.
   */
  if (! get_restriction_variable(root, args, varRelid, &vardata, &other,
      &varonleft))
  {
    if (tempfamily == TEMPORALTYPE)
      return temporal_sel_default(oper);
    else if (tempfamily == TNUMBERTYPE)
      return tnumber_sel_default(oper);
    else /* tempfamily == TSPATIALTYPE */
      return tspatial_sel_default(oper);
  }

  /*
   * Can't do anything useful if the something is not a constant, either.
   */
  if (!IsA(other, Const))
  {
    ReleaseVariableStats(vardata);
    if (tempfamily == TEMPORALTYPE)
      return temporal_sel_default(oper);
    else if(tempfamily == TNUMBERTYPE)
      return tnumber_sel_default(oper);
    else /* tempfamily == TSPATIALTYPE */
      return tspatial_sel_default(oper);
  }

  /*
   * All the bounding box operators are strict, so we can cope with a NULL
   * constant right away.
   */
  if (((Const *) other)->constisnull)
  {
    ReleaseVariableStats(vardata);
    return 0.0;
  }

  /*
   * The same operator is estimated with the equality of the spans of each
   * dimension, which reads the most common values of the column. Those of a
   * column of boxes are boxes, which the equality of the spans cannot read,
   * so a column that is not of a temporal type takes the default selectivity.
   */
  if (oper == SAME_OP && ! temporal_type(oid_meostype(vardata.vartype)))
  {
    ReleaseVariableStats(vardata);
    if (tempfamily == TEMPORALTYPE)
      return temporal_sel_default(oper);
    else if (tempfamily == TNUMBERTYPE)
      return tnumber_sel_default(oper);
    else /* tempfamily == TSPATIALTYPE */
      return tspatial_sel_default(oper);
  }

  /*
   * If var is on the right, commute the operator, so that we can assume the
   * var is on the left in what follows.
   */
  if (! varonleft)
  {
    /* we have other Op var, commute to make var Op other */
    operid = get_commutator(operid);
    if (! operid)
    {
      /* Use default selectivity (should we raise an error instead?) */
      ReleaseVariableStats(vardata);
      if (tempfamily == TEMPORALTYPE)
        return temporal_sel_default(oper);
      else if (tempfamily == TNUMBERTYPE)
        return tnumber_sel_default(oper);
      else /* tempfamily == TSPATIALTYPE */
        return tspatial_sel_default(oper);
    }
    oper = oid_meosoper(operid, &ltype, &rtype);
  }

  /* Transform the constant into a bounding box and compute the selectivity */
  if (tempfamily == TEMPORALTYPE)
  {
    Span period;
    if (! temporal_const_to_tstzspan(other, &period))
      /* In the case of unknown constant */
      return temporal_sel_default(oper);
    /* Compute the selectivity, the default one when the column has no
     * statistics */
    selec = temporal_sel_tstzspan(&vardata, &period, oper);
    if (selec < 0.0)
      selec = temporal_sel_default(oper);
  }
  else if (tempfamily == TNUMBERTYPE)
  {
    /* Transform the constant into a value and/or a timestamptz span */
    Span *s = NULL;
    Span *p = NULL;
    if (! tnumber_const_to_span_tstzspan(other, &s, &p))
      /* In the case of unknown constant */
      return tnumber_sel_default(oper);

    /* Compute the selectivity, the default one when the column has no
     * statistics */
    selec = tnumber_sel_span_tstzspan(&vardata, s, p, oper);
    if (selec < 0.0)
      selec = tnumber_sel_default(oper);
    /* Free variables */
    if (s) pfree(s);
    if (p) pfree(p);
  }
  else /* tempfamily == TSPATIALTYPE */
  {
    /*
     * Transform the constant into an STBox
     */
    STBox box;
    if (! tspatial_const_to_stbox(other, &box))
      /* In the case of unknown constant */
      return tspatial_sel_default(oper);

    assert(MEOS_FLAGS_GET_X(box.flags) || MEOS_FLAGS_GET_T(box.flags));

    /* Enable the multiplication of the selectivity of the spatial and time
     * dimensions since either may be missing */
    selec = 1.0;
    /* Selectivity of a dimension, negative when the column has no statistics
     * for it */
    Selectivity dimselec;
    /* A position operator compares a single dimension, which the constant
     * may lack */
    bool space = MEOS_FLAGS_GET_X(box.flags) && ! time_position_oper(oper);
    bool time = MEOS_FLAGS_GET_T(box.flags) && ! space_position_oper(oper);
    if (! space && ! time)
      selec = -1.0;

    /*
     * Estimate selectivity for the spatial dimension
     */
    if (space)
    {
      /* PostGIS does not provide selectivity for the traditional
       * comparisons <, <=, >, >= */
      if (oper == LT_OP || oper == LE_OP || oper == GT_OP || oper == GE_OP)
        dimselec = tspatial_sel_default(oper);
      else
        dimselec = geo_sel(&vardata, &box, oper);
      selec = sel_dim_product(selec, dimselec);
    }
    /*
     * Estimate selectivity for the time dimension
     */
    if (time)
    {
      /* Transform the STBox into a timestamptz span */
      Span period;
      memcpy(&period, &box.period, sizeof(Span));

      /* Compute the selectivity */
      dimselec = temporal_sel_tstzspan(&vardata, &period, oper);
      selec = sel_dim_product(selec, dimselec);
    }
    /* The default selectivity when the column has no statistics or the
     * constant lacks the dimension of the operator */
    if (selec < 0.0)
      selec = tspatial_sel_default(oper);
  }

  ReleaseVariableStats(vardata);
  CLAMP_PROBABILITY(selec);
#if DEBUG_SELECTIVITY
  elog(WARNING, "Selectivity: %lf, Operator: %s, Left: %s, Right: %s\n",
    selec, meosoper_name(oper), meostype_name(ltype), meostype_name(rtype));
#endif
  return selec;
}

/*
 * Estimate the restriction selectivity value of the operators for the
 * various families of temporal types.
 */
Selectivity
temporal_sel_family(FunctionCallInfo fcinfo, TemporalFamily tempfamily)
{
  PlannerInfo *root = (PlannerInfo *) PG_GETARG_POINTER(0);
  Oid operid = PG_GETARG_OID(1);
  List *args = (List *) PG_GETARG_POINTER(2);
  int varRelid = PG_GETARG_INT32(3);

  assert(tempfamily == TEMPORALTYPE || tempfamily == TNUMBERTYPE ||
         tempfamily == TSPATIALTYPE);
  Selectivity selec = temporal_sel(root, operid, args, varRelid, tempfamily);
  return selec;
}

PGDLLEXPORT Datum Temporal_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_sel);
/**
 * @brief Estimate the selectivity value of the operators for temporal types
 * whose bounding box is a timestamptz span, that is, `tbool` and `ttext`
 */
Datum
Temporal_sel(PG_FUNCTION_ARGS)
{
  return Float8GetDatum(temporal_sel_family(fcinfo, TEMPORALTYPE));
}

PGDLLEXPORT Datum Tnumber_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_sel);
/**
 * @brief Estimate the selectivity value of the operators for temporal numbers
 */
Datum
Tnumber_sel(PG_FUNCTION_ARGS)
{
  return Float8GetDatum(temporal_sel_family(fcinfo, TNUMBERTYPE));
}

PGDLLEXPORT Datum Tspatial_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_sel);
/**
 * @brief Estimate the restriction selectivity of the operators for temporal
 * points
 */
Datum
Tspatial_sel(PG_FUNCTION_ARGS)
{
  return Float8GetDatum(temporal_sel_family(fcinfo, TSPATIALTYPE));
}

/*****************************************************************************
 * Estimate the join selectivity
 *****************************************************************************/

/**
 * @brief Determine whether the value, the time, or both components are taken
 * into account for computing the join selectivity
 * @details The components depend on the operator and the arguments.
 */
static bool
tnumber_joinsel_components(MeosOper oper, MeosType oprleft,
  MeosType oprright, bool *value, bool *time)
{
  /* Get the argument which may not a temporal number */
  MeosType arg = tnumber_type(oprleft) ? oprright : oprleft;

  /* Determine the components */
  if (tnumber_basetype(arg) || tnumber_spantype(arg) ||
    oper == LEFT_OP || oper == OVERLEFT_OP ||
    oper == RIGHT_OP || oper == OVERRIGHT_OP)
  {
    *value = true;
    *time = false;
  }
  else if (time_type(arg) ||
    oper == BEFORE_OP || oper == OVERBEFORE_OP ||
    oper == AFTER_OP || oper == OVERAFTER_OP)
  {
    *value = false;
    *time = true;
  }
  else if (tnumber_type(arg) && (oper == OVERLAPS_OP ||
    oper == CONTAINS_OP || oper == CONTAINED_OP ||
    oper == SAME_OP || oper == ADJACENT_OP))
  {
    *value = true;
    *time = true;
  }
  else
  {
    /* By default only the time component is taken into account */
    *value = false;
    *time = true;
  }
  return true;
}

/**
 * @brief Determine whether the space, the time, or both components are taken
 * into account for computing the join selectivity
 * @details The components are determined depending on the operator and the
 * arguments.
 */
static bool
tspatial_joinsel_components(MeosOper oper, MeosType oprleft,
  MeosType oprright, bool *space, bool *time)
{
  /* Get the argument which may not be a temporal point */
  MeosType arg = tspatial_type(oprleft) ? oprright : oprleft;

  /* Determine the components */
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
  else if (tspatial_type(arg) && (oper == OVERLAPS_OP ||
    oper == CONTAINS_OP || oper == CONTAINED_OP ||
    oper == SAME_OP || oper == ADJACENT_OP))
  {
    *space = true;
    *time = true;
  }
  else
  {
    /* By default only the time component is taken into account */
    *space = false;
    *time = true;
  }
  return true;
}

/**
 * @brief Return an estimate of the join selectivity for columns of temporal
 * values
 * @details For the traditional comparison operators (<, <=, ...), we follow the
 * approach for range types in PostgreSQL, this function  computes the
 * selectivity for <, <=, >, and >=, while the selectivity functions for
 * = and <> are eqsel and neqsel, respectively.
 */
Selectivity
temporal_joinsel(PlannerInfo *root, Oid operid, List *args, JoinType jointype,
  SpecialJoinInfo *sjinfo, TemporalFamily tempfamily)
{
  assert(tempfamily == TEMPORALTYPE || tempfamily == TNUMBERTYPE ||
         tempfamily == TSPATIALTYPE);

  Node *arg1 = (Node *) linitial(args);
  Node *arg2 = (Node *) lsecond(args);
  Var *var1 = (Var *) arg1;
  Var *var2 = (Var *) arg2;

  /* We only do column joins right now, no functional joins */
  /* TODO: handle t1 <op> expandX(t2) */
  if (!IsA(arg1, Var) || !IsA(arg2, Var))
    return DEFAULT_TEMP_JOINSEL;

  /* Determine whether we can estimate selectivity for the operator */
  MeosType ltype, rtype;
  MeosOper oper = oid_meosoper(operid, &ltype, &rtype);
  if (! temporal_oper_sel_family(oper, ltype, rtype, tempfamily))
    /* In the case of unknown operator */
    return DEFAULT_TEMP_SEL;

  /*
   * Determine whether the value/space and/or the time components are
   * taken into account for the selectivity estimation
   */
  bool value = false, space = false, time = false;
  if (tempfamily == TEMPORALTYPE)
  {
    value = false;
    time = true;
  }
  else if (tempfamily == TNUMBERTYPE)
  {
    MeosType oprleft = oid_meostype(var1->vartype);
    MeosType oprright = oid_meostype(var2->vartype);
    if (! tnumber_joinsel_components(oper, oprleft, oprright, &value, &time))
      /* In the case of unknown arguments */
      return tnumber_joinsel_default(oper);
  }
  else /* tempfamily == TSPATIALTYPE */
  {
    MeosType oprleft = oid_meostype(var1->vartype);
    MeosType oprright = oid_meostype(var2->vartype);
    if (! tspatial_joinsel_components(oper, oprleft, oprright, &space, &time))
      /* In the case of unknown arguments */
      return tspatial_joinsel_default(oper);
  }
  /*
   * Multiply the components of the join selectivity estimation
   */
  Selectivity selec = 1.0;
  if (value)
  {
    /*
     * There is no ~= operator for time types and thus it is necessary to
     * take care of this operator here.
     */
    if (oper == SAME_OP)
      // TODO
      selec *= span_joinsel_default(oper);
    else
      /* Estimate join selectivity for value dimension */
      selec *= span_joinsel(root, true, oper, args, jointype, sjinfo);
  }
  if (space)
  {
    /* What are the Oids of our tables/relations? */
    Oid relid1 = rt_fetch(var1->varno, root->parse->rtable)->relid;
    Oid relid2 = rt_fetch(var2->varno, root->parse->rtable)->relid;

    /* Pull the stats from the stats system. */
    int mode = Int32GetDatum(0) /* ND mode TO GENERALIZE */;
    ND_STATS *stats1 = pg_get_nd_stats(relid1, var1->varattno, mode, false);
    ND_STATS *stats2 = pg_get_nd_stats(relid2, var2->varattno, mode, false);

    /* If we can't get stats, we have to stop here! */
    if (! stats1 || ! stats2)
      selec *= tspatial_joinsel_default(oper);
    else
      selec *= geo_joinsel(stats1, stats2);
    if (stats1)
      pfree(stats1);
    if (stats2)
      pfree(stats2);
  }
  if (time)
  {
    /*
     * Return default selectivity for the time dimension for the following cases
     * - There is no ~= operator for time types
     * - The support functions for the ever spatial relationships add a
     *   bounding box test with the && operator, but we need to exclude
     *   the dwithin operator since it takes 3 arguments and thus the
     *   PostgreSQL function get_join_variables cannot be invoked.
     */
    if (oper == SAME_OP ||
      (oper == OVERLAPS_OP && list_length(args) != 2))
      selec *= span_joinsel_default(oper);
    else
      /* Estimate join selectivity for time dimension */
      selec *= span_joinsel(root, false, oper, args, jointype, sjinfo);
  }

  CLAMP_PROBABILITY(selec);
#if DEBUG_SELECTIVITY
  elog(WARNING, "Join selectivity: %lf, Operator: %s, Left: %s, Right: %s\n",
    selec, meosoper_name(oper), meostype_name(ltype), meostype_name(rtype));
#endif
  return selec;
}

/*
 * @brief Estimate the join selectivity value of the operators for temporal
 * alphanumeric types
 */
Selectivity
temporal_joinsel_family(FunctionCallInfo fcinfo, TemporalFamily tempfamily)
{
  PlannerInfo *root = (PlannerInfo *) PG_GETARG_POINTER(0);
  Oid operid = PG_GETARG_OID(1);
  List *args = (List *) PG_GETARG_POINTER(2);
  JoinType jointype = (JoinType) PG_GETARG_INT16(3);
  SpecialJoinInfo *sjinfo = (SpecialJoinInfo *) PG_GETARG_POINTER(4);

  /* Check length of args and punt on > 2 */
  if (list_length(args) != 2)
    return DEFAULT_TEMP_JOINSEL;

  /* Only respond to an inner join/unknown context join */
  if (jointype != JOIN_INNER)
    return DEFAULT_TEMP_JOINSEL;

  Selectivity selec = temporal_joinsel(root, operid, args, jointype, sjinfo,
      tempfamily);
  return selec;
}

PGDLLEXPORT Datum Temporal_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Temporal_joinsel);
/*
 * Estimate the join selectivity value of the operators for temporal types
 * whose bounding box is a timestamptz span, that is, tbool and ttext.
 */
Datum
Temporal_joinsel(PG_FUNCTION_ARGS)
{
  return Float8GetDatum((float8) temporal_joinsel_family(fcinfo, TEMPORALTYPE));
}

PGDLLEXPORT Datum Tnumber_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tnumber_joinsel);
/**
 * @brief Estimate the join selectivity value of the operators for temporal
 * numbers
 */
Datum
Tnumber_joinsel(PG_FUNCTION_ARGS)
{
  return Float8GetDatum((float8) temporal_joinsel_family(fcinfo, TNUMBERTYPE));
}

PGDLLEXPORT Datum Tspatial_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_joinsel);
/**
 * @brief Estimate the join selectivity value of the operators for temporal
 * points
 */
Datum
Tspatial_joinsel(PG_FUNCTION_ARGS)
{
  return Float8GetDatum((float8) temporal_joinsel_family(fcinfo, TSPATIALTYPE));
}

/*****************************************************************************/
