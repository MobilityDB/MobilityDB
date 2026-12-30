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
 * @brief Functions for selectivity estimation of span types
 * @details These functions are based on those of the file
 * `rangetypes_selfuncs.c`.
 * Estimates are based on histograms of lower and upper bounds.
 */

#include "pg_temporal/span_selfuncs.h"

/* C */
#include <assert.h>
#include <math.h>
/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include <access/htup_details.h>
#include "utils/syscache.h"
#include <utils/lsyscache.h>
#include <catalog/pg_statistic.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/span_stats.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h"
#include "pg_temporal/span_analyze.h"
#include "pg_temporal/temporal_selfuncs.h"

/*****************************************************************************/

/**
 * @brief Determine whether we can estimate selectivity for the operator
 */
static bool
value_oper_sel(Oid operid UNUSED, MeosType ltype,
  MeosType rtype)
{
  if ((numset_type(ltype) || numspan_basetype(ltype) || numspan_type(ltype) ||
        spanset_type(ltype)) &&
      (numset_type(rtype) || numspan_basetype(rtype) || numspan_type(rtype) ||
        spanset_type(rtype)))
    return true;
  return false;
}

/**
 * @brief Determine whether we can estimate selectivity for the operator
 */
bool
time_oper_sel(MeosOper oper UNUSED, MeosType ltype,
  MeosType rtype)
{
  if ((timeset_type(ltype) || timespan_basetype(ltype) || timespan_type(ltype) ||
        timespanset_type(ltype)) &&
      (timeset_type(rtype) || timespan_basetype(rtype) || timespan_type(rtype) ||
        timespanset_type(rtype)))
    return true;
  return false;
}

/*****************************************************************************/

/*****************************************************************************/

/**
 * @brief Build the statistics of spans from the slots of `pg_statistic`
 * holding the histograms of the span bounds and of the span lengths
 * @param[in] hslot Slot of the bounds
 * @param[in] lslot Slot of the lengths, NULL when the operator does not read it
 * @param[out] stats Statistics, whose histograms are freed by the caller
 */
static void
span_stats_set_slots(const AttStatsSlot *hslot, const AttStatsSlot *lslot,
  SpanStats *stats)
{
  memset(stats, 0, sizeof(SpanStats));
  stats->nbounds = hslot->nvalues;
  stats->bounds = palloc(sizeof(Span) * hslot->nvalues);
  for (int i = 0; i < hslot->nvalues; i++)
    stats->bounds[i] = *DatumGetSpanP(hslot->values[i]);
  stats->spantype = stats->bounds[0].spantype;
  stats->basetype = stats->bounds[0].basetype;
  if (lslot)
  {
    stats->nlengths = lslot->nvalues;
    stats->lengths = palloc(sizeof(double) * lslot->nvalues);
    for (int i = 0; i < lslot->nvalues; i++)
      stats->lengths[i] = DatumGetFloat8(lslot->values[i]);
  }
  return;
}

/**
 * @brief Calculate the selectivity of a span operator from the slots of
 * `pg_statistic` holding the histograms of the span bounds and, for `@>` and
 * `<@`, of the span lengths
 */
static Selectivity
span_sel_slots(const AttStatsSlot *hslot, const AttStatsSlot *lslot,
  const Span *constval, MeosOper oper)
{
  bool lengths = (oper == CONTAINS_OP || oper == CONTAINED_OP);
  SpanStats stats;
  span_stats_set_slots(hslot, lengths ? lslot : NULL, &stats);
  Selectivity result = span_stats_sel(&stats, oper, constval);
  pfree(stats.bounds);
  if (lengths)
    pfree(stats.lengths);
  return result;
}

/**
 * @brief Calculate the join selectivity of a span operator from the slots of
 * `pg_statistic` holding the histograms of the span bounds of the two columns
 * and, for `@>` and `<@`, of the span lengths of the second one
 */
static Selectivity
span_joinsel_slots(const AttStatsSlot *hslot1, const AttStatsSlot *hslot2,
  const AttStatsSlot *lslot, MeosOper oper)
{
  bool lengths = (oper == CONTAINS_OP || oper == CONTAINED_OP);
  SpanStats stats1, stats2;
  span_stats_set_slots(hslot1, NULL, &stats1);
  span_stats_set_slots(hslot2, lengths ? lslot : NULL, &stats2);
  Selectivity result = span_stats_joinsel(&stats1, oper, &stats2);
  pfree(stats1.bounds); pfree(stats2.bounds);
  if (lengths)
    pfree(stats2.lengths);
  return result;
}

/**
 * @brief Calculate span operator selectivity using histograms of span bounds
 * @note This estimate is for the portion of values that are not NULL
 */
Selectivity
span_sel_hist(VariableStatData *vardata, const Span *constval, MeosOper oper,
  bool value)
{
  AttStatsSlot hslot, lslot;
  Selectivity selec;

  memset(&hslot, 0, sizeof(hslot));

  int stats_kind = value ?
    STATISTIC_KIND_VALUE_BOUNDS_HISTOGRAM :
    STATISTIC_KIND_TIME_BOUNDS_HISTOGRAM;
  /* Try to get histogram of span bounds of vardata */
  if (!(HeapTupleIsValid(vardata->statsTuple) &&
      get_attstatsslot(&hslot, vardata->statsTuple,
        stats_kind, InvalidOid, ATTSTATSSLOT_VALUES)))
    return -1.0;
  /* Check that it's a histogram, not just a dummy entry */
  if (hslot.nvalues < 2)
  {
    free_attstatsslot(&hslot);
    return -1.0;
  }
  /* A column of temporal numbers and a box of another number type have no
   * estimate, the execution of their operator raises the error */
  if (DatumGetSpanP(hslot.values[0])->spantype != constval->spantype)
  {
    free_attstatsslot(&hslot);
    return -1.0;
  }

  /* @> and @< also need a histogram of span lengths */
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
  {
    memset(&lslot, 0, sizeof(lslot));

    /* The lengths are read as doubles by #span_sel_contains and
     * #span_sel_contained, so the slot is the histogram of span lengths */
    int length_kind = value ?
      STATISTIC_KIND_VALUE_LENGTH_HISTOGRAM :
      STATISTIC_KIND_TIME_LENGTH_HISTOGRAM;
    if (!(HeapTupleIsValid(vardata->statsTuple) &&
        get_attstatsslot(&lslot, vardata->statsTuple,
          length_kind, InvalidOid, ATTSTATSSLOT_VALUES)))
    {
      free_attstatsslot(&hslot);
      return -1.0;
    }
    /* check that it's a histogram, not just a dummy entry */
    if (lslot.nvalues < 2)
    {
      free_attstatsslot(&lslot);
      free_attstatsslot(&hslot);
      return -1.0;
    }
  }

  selec = span_sel_slots(&hslot, &lslot, constval, oper);

  free_attstatsslot(&hslot);
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
    free_attstatsslot(&lslot);
  return selec;
}

/*****************************************************************************/

/**
 * @brief Return true if the constant has a span to be reduced to
 * @details These are the types #span_const_to_span converts. A set whose
 * bounding box is not a span -- a geometry, cell, pose or text set -- has no
 * span for an estimate to be read from, and its operators reach the span
 * estimator through the @p span_sel they declare.
 */
bool
span_const_convertible(const Node *other)
{
  MeosType type = oid_meostype(((const Const *) other)->consttype);
  return span_basetype(type) || set_spantype(type) || span_type(type) ||
    spanset_type(type) || talpha_type(type);
}

/**
 * @brief Transform the constant into a span
 */
void
span_const_to_span(const Node *other, Span *span)
{
  Oid consttype = ((const Const *) other)->consttype;
  MeosType type = oid_meostype(consttype);
  assert(span_const_convertible(other));
  if (span_basetype(type))
  {
    /* The right argument is a set or span base constant. We convert it into
     * a singleton span */
    Datum value = ((const Const *) other)->constvalue;
    MeosType spantype = basetype_spantype(type);
    span_set(value, value, true, true, type, spantype, span);
  }
  else if (set_spantype(type))
  {
    /* The right argument is a set constant. We convert it into
     * its bounding span. */
    const Set *s = DatumGetSetP(((const Const *) other)->constvalue);
    set_set_span(s, span);
  }
  else if(span_type(type))
  {
    /* The right argument is a span constant. We convert it into
     * its bounding span. */
    const Span *s = DatumGetSpanP(((const Const *) other)->constvalue);
    memcpy(span, s, sizeof(Span));
  }
  else if (spanset_type(type))
  {
    /* The right argument is a set constant. We convert it into
     * its bounding span. */
    const SpanSet *s = DatumGetSpanSetP(((const Const *) other)->constvalue);
    memcpy(span, &s->span, sizeof(Span));
  }
  return;
}

/**
 * @brief Restriction selectivity for span operators
 */
Selectivity
span_sel(PlannerInfo *root, Oid operid, List *args, int varRelid)
{
  VariableStatData vardata;
  Node *other;
  bool varonleft;
  Selectivity selec;
  Span span;
  MeosType ltype, rtype;

  /* The operator every default estimate below is keyed on. A commutation
   * replaces the operator with its mirror, and it is read again there. */
  MeosOper oper = oid_meosoper(operid, &ltype, &rtype);

  /*
   * If expression is not (variable op something) or (something op
   * variable), then punt and return a default estimate.
   */
  if (! get_restriction_variable(root, args, varRelid, &vardata, &other,
      &varonleft))
    return span_sel_default(oper);

  /*
   * Can't do anything useful if the something is not a constant, either.
   */
  if (! IsA(other, Const))
  {
    ReleaseVariableStats(vardata);
    return span_sel_default(oper);
  }

  /*
   * All the span operators are strict, so we can cope with a NULL constant
   * right away.
   */
  if (((const Const *) other)->constisnull)
  {
    ReleaseVariableStats(vardata);
    return 0.0;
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
      /* TODO: check whether there might still be a way to estimate.
       * Use default selectivity (should we raise an error instead?) */
      ReleaseVariableStats(vardata);
      return span_sel_default(UNKNOWN_OP);
    }
    oper = oid_meosoper(operid, &ltype, &rtype);
  }

  /*
   * OK, there's a Var and a Const we're dealing with here. If the constant
   * is not of the span type, it should be converted to a span.
   *
   * A set whose bounding box is not a span reaches here: every set type
   * declares this estimator for its ordering, containment and overlap
   * operators, while only a number or timestamp set has a span for an
   * estimate to be read from. There is nothing to estimate from for the
   * others, which is what the default answers.
   */
  if (! span_const_convertible(other))
  {
    ReleaseVariableStats(vardata);
    return span_sel_default(oper);
  }
  span_const_to_span(other, &span);
  /* Determine whether we can estimate selectivity for the operator */
  bool value = value_oper_sel(oper, ltype, rtype);
  if (! value)
  {
    bool time = time_oper_sel(oper, ltype, rtype);
    if (! time)
    {
      /* Unknown operator */
      ReleaseVariableStats(vardata);
      return span_sel_default(oper);
    }
  }

  /*
   * Estimate using statistics. Note that span_sel need not handle
   * PERIOD_ELEM_CONTAINED_OP.
   */
  float4 null_frac;

  /* First look up the fraction of NULLs spans from pg_statistic. */
  if (HeapTupleIsValid(vardata.statsTuple))
  {
    Form_pg_statistic stats =
      (Form_pg_statistic) GETSTRUCT(vardata.statsTuple);
    null_frac = stats->stanullfrac;
  }
  else
  {
    /*
     * No stats are available. Follow through the calculations below
     * anyway, assuming no NULLs spans. This still allows us
     * to give a better-than-nothing estimate.
     */
    null_frac = 0.0;
  }

  /*
   * Calculate selectivity using bound histograms. If that fails for
   * some reason, e.g. no histogram in pg_statistic, use the default
   * constant estimate. This is still somewhat better than just
   * returning the default estimate, because this still takes into
   * account the fraction of NULL tuples, if we had statistics for them.
   */
  float8 hist_selec = span_sel_hist(&vardata, &span, oper, value);
  if (hist_selec < 0.0)
    hist_selec = span_sel_default(oper);

  selec = hist_selec;

  /* All span operators are strict */
  selec *= (1.0 - null_frac);

  ReleaseVariableStats(vardata);
  CLAMP_PROBABILITY(selec);
#if DEBUG_SELECTIVITY
  elog(WARNING, "Selectivity: %lf, Operator: %s, Left: %s, Right: %s\n",
    selec, meosoper_name(oper), meostype_name(ltype), meostype_name(rtype));
#endif
  return selec;
}

PGDLLEXPORT Datum Span_sel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_sel);
/**
 * @brief Restriction selectivity for span operators
 */
Datum
Span_sel(PG_FUNCTION_ARGS)
{
  PlannerInfo *root = (PlannerInfo *) PG_GETARG_POINTER(0);
  Oid operid = PG_GETARG_OID(1);
  List *args = (List *) PG_GETARG_POINTER(2);
  int varRelid = PG_GETARG_INT32(3);
  Selectivity selec = span_sel(root, operid, args, varRelid);
  PG_RETURN_FLOAT8((float8) selec);
}

/*****************************************************************************/

PGDLLEXPORT Datum Span_sel_column(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_sel_column);
/**
 * @brief Utility function to read the calculated selectivity for a given
 * table/column, operator, and search span
 * @note Used for debugging the selectivity code
 * @sqlfn spanSel()
 */
Datum
Span_sel_column(PG_FUNCTION_ARGS)
{
  Oid relid = PG_GETARG_OID(0);
  text *att_text = PG_GETARG_TEXT_P(1);
  Oid operid = PG_GETARG_OID(2);
  Span *s = PG_GETARG_SPAN_P(3);

  /* Test input parameters */
  char *relname = get_rel_name(relid);
  if (! relname)
    ereport(ERROR, (errcode(ERRCODE_UNDEFINED_TABLE),
      errmsg("Oid %u does not refer to a table", relid)));
  const char *att_name = text_to_cstring(att_text);
  AttrNumber att_num;
  /* We know the name? Look up the num */
  if (att_text)
  {
    /* Get the attribute number */
    att_num = get_attnum(relid, att_name);
    if (! att_num)
      elog(ERROR, "attribute \"%s\" does not exist", att_name);
  }
  else
    elog(ERROR, "attribute name is null");

  /* Determine whether we target the value or the time dimension */
  bool value = (s->basetype != T_TIMESTAMPTZ);
  /* Determine whether we can estimate selectivity for the operator */
  MeosType ltype, rtype;
  MeosOper oper = oid_meosoper(operid, &ltype, &rtype);
  bool found = value ?
    value_oper_sel(oper, ltype, rtype) : time_oper_sel(oper, ltype, rtype);
  if (! found)
    /* In case of unknown operator */
    elog(ERROR, "Unknown span operator %d", operid);

  /* Retrieve the stats object */
  HeapTuple stats_tuple = NULL;
  AttStatsSlot hslot, lslot;

  stats_tuple = SearchSysCache3(STATRELATTINH, ObjectIdGetDatum(relid),
    Int16GetDatum(att_num), BoolGetDatum(false));
  if (! stats_tuple)
    elog(ERROR, "stats for \"%s\" do not exist", get_rel_name(relid) ?
      get_rel_name(relid) : "NULL");

  int stats_kind = value ?
    STATISTIC_KIND_VALUE_BOUNDS_HISTOGRAM :
    STATISTIC_KIND_TIME_BOUNDS_HISTOGRAM;
  if (! get_attstatsslot(&hslot, stats_tuple, stats_kind, InvalidOid,
      ATTSTATSSLOT_VALUES))
    elog(ERROR, "no slot of kind %d in stats tuple", stats_kind);
  /* Check that it's a histogram, not just a dummy entry */
  if (hslot.nvalues < 2)
  {
    free_attstatsslot(&hslot);
    elog(ERROR, "Invalid slot of kind %d in stats tuple", stats_kind);
  }

  /* @> and @< also need a histogram of span lengths */
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
  {
    memset(&lslot, 0, sizeof(lslot));

   stats_kind = value ?
    STATISTIC_KIND_VALUE_LENGTH_HISTOGRAM :
    STATISTIC_KIND_TIME_LENGTH_HISTOGRAM;
   if (!(HeapTupleIsValid(stats_tuple) &&
        get_attstatsslot(&lslot, stats_tuple, stats_kind, InvalidOid,
          ATTSTATSSLOT_VALUES)))
    {
      free_attstatsslot(&hslot);
      elog(ERROR, "no slot of kind %d in stats tuple", stats_kind);
    }
    /* check that it's a histogram, not just a dummy entry */
    if (lslot.nvalues < 2)
    {
      free_attstatsslot(&lslot);
      free_attstatsslot(&hslot);
      elog(ERROR, "Invalid slot of kind %d in stats tuple", stats_kind);
    }
  }

  Selectivity selec = span_sel_slots(&hslot, &lslot, s, oper);

  ReleaseSysCache(stats_tuple);
  free_attstatsslot(&hslot);
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
    free_attstatsslot(&lslot);
  PG_RETURN_FLOAT8((float8) selec);
}

/*****************************************************************************
 * Join selectivity
 *****************************************************************************/

/**
 * @brief Calculate span operator selectivity using histograms of span bounds
 * @note This estimate is for the portion of values that are not NULL
 */
static Selectivity
span_joinsel_hist(VariableStatData *vardata1, VariableStatData *vardata2,
  bool value, MeosOper oper)
{
  /* There is only one lslot, see explanation below */
  AttStatsSlot hslot1, hslot2, lslot;
  Form_pg_statistic stats1 = NULL, stats2 = NULL;
  Selectivity selec;
  bool have_hist1 = false, have_hist2 = false;
  int bounds_hist = value ? STATISTIC_KIND_VALUE_BOUNDS_HISTOGRAM :
    STATISTIC_KIND_TIME_BOUNDS_HISTOGRAM;
  int lengths_hist = value ? STATISTIC_KIND_VALUE_LENGTH_HISTOGRAM :
    STATISTIC_KIND_TIME_LENGTH_HISTOGRAM;

  memset(&hslot1, 0, sizeof(hslot1));
  memset(&hslot2, 0, sizeof(hslot2));

  /* Try to get histogram of spans of vardata1 and vardata2 */
  if (HeapTupleIsValid(vardata1->statsTuple))
  {
    stats1 = (Form_pg_statistic) GETSTRUCT(vardata1->statsTuple);

    have_hist1 = get_attstatsslot(&hslot1, vardata1->statsTuple,
      bounds_hist, InvalidOid,  // TODO
      ATTSTATSSLOT_VALUES);
    /* Check that it's a histogram, not just a dummy entry */
    if (hslot1.nvalues < 2)
    {
      free_attstatsslot(&hslot1);
      return -1.0;
    }
  }
  if (HeapTupleIsValid(vardata2->statsTuple))
  {
    stats2 = (Form_pg_statistic) GETSTRUCT(vardata2->statsTuple);
    have_hist2 = get_attstatsslot(&hslot2, vardata2->statsTuple,
      bounds_hist, InvalidOid, // TODO
      ATTSTATSSLOT_VALUES);
    /* Check that it's a histogram, not just a dummy entry */
    if (hslot2.nvalues < 2)
    {
      free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
      return -1.0;
    }
  }

  if (! have_hist1 || ! have_hist2)
  {
    /*
     * We do not have histograms for both sides.  Estimate the join
     * selectivity as MIN(1/nd1,1/nd2)*(1-nullfrac1)*(1-nullfrac2). This
     * is plausible if we assume that the join operator is strict and the
     * non-null values are about equally distributed: a given non-null
     * tuple of rel1 will join to either zero or N2*(1-nullfrac2)/nd2 rows
     * of rel2, so total join rows are at most
     * N1*(1-nullfrac1)*N2*(1-nullfrac2)/nd2 giving a join selectivity of
     * not more than (1-nullfrac1)*(1-nullfrac2)/nd2. By the same logic it
     * is not more than (1-nullfrac1)*(1-nullfrac2)/nd1, so the expression
     * with MIN() is an upper bound.  Using the MIN() means we estimate
     * from the point of view of the relation with smaller nd (since the
     * larger nd is determining the MIN).  It is reasonable to assume that
     * most tuples in this rel will have join partners, so the bound is
     * probably reasonably tight and should be taken as-is.
     *
     * XXX Can we be smarter if we have an histogram for just one side? It
     * seems that if we assume equal distribution for the other side, we
     * end up with the same answer anyway.
     */
    bool isdefault1, isdefault2;
    double nd1 = get_variable_numdistinct(vardata1, &isdefault1);
    double nd2 = get_variable_numdistinct(vardata2, &isdefault2);
    double nullfrac1 = stats1 ? stats1->stanullfrac : 0.0;
    double nullfrac2 = stats2 ? stats2->stanullfrac : 0.0;

    selec = (1.0 - nullfrac1) * (1.0 - nullfrac2);
    if (nd1 > nd2)
      selec /= nd1;
    else
      selec /= nd2;
    return selec;
  }

  /* The columns of boxes of integers and of boxes of floats have value spans
   * of different types, which have no common estimate */
  if (hslot1.valuetype != hslot2.valuetype)
  {
    free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
    return -1.0;
  }

  /* @> and @< also need a histogram of span lengths */
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
  {
    /* We only get the lengths of vardata2 since for computing the join
     * selectivity we loop over values of the first histogram assuming
     * they are constant and call the restriction selectivity over the
     * second histogram */
    memset(&lslot, 0, sizeof(lslot));

    if (!(HeapTupleIsValid(vardata2->statsTuple) &&
        get_attstatsslot(&lslot, vardata2->statsTuple,
          lengths_hist, InvalidOid, // TODO
          ATTSTATSSLOT_VALUES)))
    {
      free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
      return -1.0;
    }
    /* check that it's a histogram, not just a dummy entry */
    if (lslot.nvalues < 2)
    {
      free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
      free_attstatsslot(&lslot);
      return -1.0;
    }
  }

  selec = span_joinsel_slots(&hslot1, &hslot2, &lslot, oper);

  free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
    free_attstatsslot(&lslot);
  return selec;
}

/*****************************************************************************/

/**
 * @brief Estimate join selectivity for spans
 */
Selectivity
span_joinsel(PlannerInfo *root, bool value, MeosOper oper, List *args,
  JoinType jointype UNUSED, SpecialJoinInfo *sjinfo)
{
  VariableStatData vardata1, vardata2;
  bool join_is_reversed;
  get_join_variables(root, args, sjinfo, &vardata1, &vardata2,
    &join_is_reversed);

  /* Estimate join selectivity */
  Selectivity selec = span_joinsel_hist(&vardata1, &vardata2, value, oper);
  /* The default selectivity when a column has no histogram of spans */
  if (selec < 0.0)
    selec = span_joinsel_default(oper);

  ReleaseVariableStats(vardata1);
  ReleaseVariableStats(vardata2);
  CLAMP_PROBABILITY(selec);
  return selec;
}

PGDLLEXPORT Datum Span_joinsel(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_joinsel);
/**
 * @brief Join selectivity for spans
 * @details The selectivity is the ratio of the number of rows we think will be
 * returned divided the maximum number of rows the join could possibly return
 * (the full combinatoric join), that is
 *   joinsel = estimated_nrows / (totalrows1 * totalrows2)
 *
 * This function is inspired from function eqjoinsel in file selfuncs.c
 */
Datum
Span_joinsel(PG_FUNCTION_ARGS)
{
  PlannerInfo *root = (PlannerInfo *) PG_GETARG_POINTER(0);
  Oid operid = PG_GETARG_OID(1);
  List *args = (List *) PG_GETARG_POINTER(2);
  JoinType jointype = (JoinType) PG_GETARG_INT16(3);
  SpecialJoinInfo *sjinfo = (SpecialJoinInfo *) PG_GETARG_POINTER(4);

  /* Determine the operator the default estimates are keyed on */
  MeosType ltype, rtype;
  MeosOper oper = oid_meosoper(operid, &ltype, &rtype);

  /* Check length of args and punt on > 2 */
  if (list_length(args) != 2)
    PG_RETURN_FLOAT8(span_joinsel_default(oper));

  /* Only respond to an inner join/unknown context join */
  if (jointype != JOIN_INNER)
    PG_RETURN_FLOAT8(span_joinsel_default(oper));

  Node *arg1 = (Node *) linitial(args);
  Node *arg2 = (Node *) lsecond(args);

  /* We only do column joins right now, no functional joins */
  /* TODO: handle t1 <op> expandX(t2) */
  if (!IsA(arg1, Var) || !IsA(arg2, Var))
    PG_RETURN_FLOAT8(span_joinsel_default(oper));

  /* Determine whether we can estimate selectivity for the operator */
  bool value = value_oper_sel(oper, ltype, rtype);
  if (! value)
  {
    bool time = time_oper_sel(oper, ltype, rtype);
    if (! time)
      /* Return default selectivity */
      PG_RETURN_FLOAT8(span_joinsel_default(oper));
  }

  Selectivity selec = span_joinsel(root, value, oper, args, jointype, sjinfo);
#if DEBUG_SELECTIVITY
  elog(WARNING, "Join selectivity: %lf, Operator: %s, Left: %s, Right: %s\n",
    selec, meosoper_name(oper), meostype_name(ltype), meostype_name(rtype));
#endif
  PG_RETURN_FLOAT8((float8) selec);
}

PGDLLEXPORT Datum Span_joinsel_columns(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Span_joinsel_columns);
/**
 * @brief Utility function to read the calculated selectivity for a given
 * couple of table/column, and operator
 * @note Used for testing the selectivity code
 * @sqlfn spanJoinSel()
 */
Datum
Span_joinsel_columns(PG_FUNCTION_ARGS)
{
  Oid table1_oid = PG_GETARG_OID(0);
  text *att1_text = PG_GETARG_TEXT_P(1);
  Oid table2_oid = PG_GETARG_OID(2);
  text *att2_text = PG_GETARG_TEXT_P(3);
  Oid operid = PG_GETARG_OID(4);

  /* Test input parameters */
  char *table1_name = get_rel_name(table1_oid);
  if (! table1_name)
    ereport(ERROR, (errcode(ERRCODE_UNDEFINED_TABLE),
      errmsg("Oid %u does not refer to a table", table1_oid)));
  const char *att1_name = text_to_cstring(att1_text);
  AttrNumber att1_num;
  /* Get the attribute number */
  att1_num = get_attnum(table1_oid, att1_name);
  if (! att1_num)
    elog(ERROR, "attribute \"%s\" does not exist", att1_name);
  // /* Get the attribute type */
  // MeosType atttype1 = oid_meostype(get_atttype(table1_oid, att1_num));

  char *table2_name = get_rel_name(table2_oid);
  if (! table2_name)
    ereport(ERROR, (errcode(ERRCODE_UNDEFINED_TABLE),
      errmsg("Oid %u does not refer to a table", table2_oid)));
  const char *att2_name = text_to_cstring(att2_text);
  AttrNumber att2_num;
  /* Get the attribute number */
  att2_num = get_attnum(table2_oid, att2_name);
  if (! att2_num)
    elog(ERROR, "attribute \"%s\" does not exist", att2_name);
  // /* Get the attribute type */
  // MeosType atttype2 = oid_meostype(get_atttype(table1_oid, att1_num));

  /* Determine whether we can estimate selectivity for the operator */
  MeosType ltype, rtype;
  MeosOper oper = oid_meosoper(operid, &ltype, &rtype);
  bool value = value_oper_sel(oper, ltype, rtype);
  if (! value)
  {
    bool time = time_oper_sel(oper, ltype, rtype);
    if (! time)
      /* In case of unknown operator */
      elog(ERROR, "Unknown span operator %d", operid);
  }

  /* Retrieve the stats objects */
  HeapTuple stats1_tuple = NULL, stats2_tuple = NULL;
  AttStatsSlot hslot1, hslot2, lslot;
  int stats_kind = value ?
    STATISTIC_KIND_VALUE_BOUNDS_HISTOGRAM :
    STATISTIC_KIND_TIME_BOUNDS_HISTOGRAM;
  memset(&hslot1, 0, sizeof(hslot1));
  memset(&hslot2, 0, sizeof(hslot2));

  /* First table */
  stats1_tuple = SearchSysCache3(STATRELATTINH, ObjectIdGetDatum(table1_oid),
    Int16GetDatum(att1_num), BoolGetDatum(false));
  if (! stats1_tuple)
    elog(ERROR, "stats for \"%s\" do not exist", table1_name);

  if (! get_attstatsslot(&hslot1, stats1_tuple, stats_kind, InvalidOid,
      ATTSTATSSLOT_VALUES))
    elog(ERROR, "no slot of kind %d in stats tuple", stats_kind);

  /* Check that it's a histogram, not just a dummy entry */
  if (hslot1.nvalues < 2)
  {
    free_attstatsslot(&hslot1);
    elog(ERROR, "Invalid slot of kind %d in stats tuple", stats_kind);
  }

  /* Second table */
  stats2_tuple = SearchSysCache3(STATRELATTINH, ObjectIdGetDatum(table2_oid),
    Int16GetDatum(att2_num), BoolGetDatum(false));
  if (! stats2_tuple)
    elog(ERROR, "stats for \"%s\" do not exist", table2_name);

  if (! get_attstatsslot(&hslot2, stats2_tuple, stats_kind, InvalidOid,
      ATTSTATSSLOT_VALUES))
    elog(ERROR, "no slot of kind %d in stats tuple", stats_kind);

  /* Check that it's a histogram, not just a dummy entry */
  if (hslot2.nvalues < 2)
  {
    free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
    elog(ERROR, "Invalid slot of kind %d in stats tuple", stats_kind);
  }

  /* @> and @< also need a histogram of span lengths */
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
  {
    /* We only get histograms for the second table since for computing the
     * join selectivity we loop over values of the first histogram assuming
     * they are constant and call the restriction selectivity over the
     * second histogram */
    stats_kind = value ?
      STATISTIC_KIND_VALUE_LENGTH_HISTOGRAM :
      STATISTIC_KIND_TIME_LENGTH_HISTOGRAM;
    memset(&lslot, 0, sizeof(lslot));

    if (! get_attstatsslot(&lslot, stats2_tuple, stats_kind, InvalidOid,
        ATTSTATSSLOT_VALUES))
    {
      free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
      elog(ERROR, "no slot of kind %d in stats tuple", stats_kind);
    }
    /* Check that it's a histogram, not just a dummy entry */
    if (lslot.nvalues < 2)
    {
      free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
      free_attstatsslot(&lslot);
      elog(ERROR, "Invalid slot of kind %d in stats tuple", stats_kind);
    }
  }

  /* Compute selectivity */
  Selectivity selec = span_joinsel_slots(&hslot1, &hslot2, &lslot, oper);

  ReleaseSysCache(stats1_tuple); ReleaseSysCache(stats2_tuple);
  free_attstatsslot(&hslot1); free_attstatsslot(&hslot2);
  if (oper == CONTAINS_OP || oper == CONTAINED_OP)
    free_attstatsslot(&lslot);

  PG_RETURN_FLOAT8((float8) selec);
}

/*****************************************************************************/
