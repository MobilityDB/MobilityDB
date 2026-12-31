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
 * @brief Tests of the selectivity of the operators of temporal values: each
 * estimate is compared with the fraction of the values, or of the pairs of
 * values, that satisfy the operator, counted by the operator itself
 */

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

#define COUNT 2000
#define JOIN_COUNT 150
#define NUM_BOXES 6
/* Largest difference between an estimate and the fraction it estimates */
#define TOLERANCE 0.015

/* A handler of a host: it counts the errors */
static int errors = 0;
static void
host_handler(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

static int failures = 0, cases = 0;

static void
check(bool ok, const char *what)
{
  cases++;
  if (! ok || errors != 0)
  {
    printf("  %s: %s, %d error(s)\n", what, ok ? "true" : "false", errors);
    failures++;
  }
  errors = 0;
}

/* The call before it raises one error or more */
static void
check_error(bool ok, const char *what)
{
  cases++;
  if (! ok || errors == 0)
  {
    printf("  %s: %s, %d error(s)\n", what, ok ? "true" : "false", errors);
    failures++;
  }
  errors = 0;
}

/* The first types are temporal numbers */
static const char *type_names[] = {"tint", "tbigint", "tfloat", "tbool",
  "ttext"};
#define NUM_TYPES 5
#define NUM_TNUMBERS 3

#define HOUR INT64_C(3600000000)

/* Sequence of the k-th type of two instants, whose values and dates are
 * independent. The second array starts later and has greater values. */
static Temporal *
make_temporal(int k, int i, int shift)
{
  int v1 = shift + (i * 3571) % 1009, v2 = v1 + 1 + (i * 7919) % 211;
  TimestampTz t1 = ((TimestampTz) shift + (i * 5557) % 4999) * HOUR;
  TimestampTz t2 = t1 + (1 + (i * 6007) % 997) * HOUR;
  TInstant *instants[2];
  if (k == 0)
  {
    instants[0] = tintinst_make(v1, t1);
    instants[1] = tintinst_make(v2, t2);
  }
  else if (k == 1)
  {
    instants[0] = tbigintinst_make(v1, t1);
    instants[1] = tbigintinst_make(v2, t2);
  }
  else if (k == 2)
  {
    instants[0] = tfloatinst_make(v1 + 0.5, t1);
    instants[1] = tfloatinst_make(v2 + 0.5, t2);
  }
  else if (k == 3)
  {
    instants[0] = tboolinst_make(true, t1);
    instants[1] = tboolinst_make(false, t2);
  }
  else
  {
    text *txt = text_in("A");
    instants[0] = ttextinst_make(txt, t1);
    instants[1] = ttextinst_make(txt, t2);
    free(txt);
  }
  Temporal *result = (Temporal *) tsequence_make(instants, 2, true, true,
    k == 2 ? LINEAR : STEP, true);
  free(instants[0]); free(instants[1]);
  return result;
}

/* Value span of a constant of the k-th type */
static Span *
make_span(int k, int lower, int upper)
{
  switch (k)
  {
    case 0: return intspan_make(lower, upper, true, false);
    case 1: return bigintspan_make(lower, upper, true, false);
    default: return floatspan_make(lower, upper, true, false);
  }
}

typedef struct
{
  MeosOper oper;      /* Operator */
  bool value;         /* True for an operator of the value dimension alone */
  bool (*number)(const Temporal *temp, const TBox *box);
  bool (*time)(const Temporal *temp, const Span *s);
  bool (*numbers)(const Temporal *temp1, const Temporal *temp2);
  bool (*times)(const Temporal *temp1, const Temporal *temp2);
  const char *name;
} OperTest;

static const OperTest opers[] =
{
  {OVERLAPS_OP, false, overlaps_tnumber_tbox, overlaps_temporal_tstzspan,
    overlaps_tnumber_tnumber, overlaps_temporal_temporal, "&&"},
  {CONTAINS_OP, false, contains_tnumber_tbox, contains_temporal_tstzspan,
    contains_tnumber_tnumber, contains_temporal_temporal, "@>"},
  {CONTAINED_OP, false, contained_tnumber_tbox, contained_temporal_tstzspan,
    contained_tnumber_tnumber, contained_temporal_temporal, "<@"},
  {BEFORE_OP, false, before_tnumber_tbox, before_temporal_tstzspan,
    before_tnumber_tnumber, before_temporal_temporal, "<<#"},
  {OVERBEFORE_OP, false, overbefore_tnumber_tbox, overbefore_temporal_tstzspan,
    overbefore_tnumber_tnumber, overbefore_temporal_temporal, "&<#"},
  {AFTER_OP, false, after_tnumber_tbox, after_temporal_tstzspan,
    after_tnumber_tnumber, after_temporal_temporal, "#>>"},
  {OVERAFTER_OP, false, overafter_tnumber_tbox, overafter_temporal_tstzspan,
    overafter_tnumber_tnumber, overafter_temporal_temporal, "#&>"},
  {LEFT_OP, true, left_tnumber_tbox, NULL, left_tnumber_tnumber, NULL, "<<"},
  {OVERLEFT_OP, true, overleft_tnumber_tbox, NULL, overleft_tnumber_tnumber,
    NULL, "&<"},
  {RIGHT_OP, true, right_tnumber_tbox, NULL, right_tnumber_tnumber, NULL,
    ">>"},
  {OVERRIGHT_OP, true, overright_tnumber_tbox, NULL, overright_tnumber_tnumber,
    NULL, "&>"},
};

/* Bounds of the value span and of the period, in hours, of the constants */
static const int boxes[NUM_BOXES][4] = {{400, 600, 2000, 3000},
  {0, 1300, 0, 6100}, {500, 520, 2500, 2520}, {-50, 100, -50, 300},
  {2000, 2100, 9000, 9100}, {100, 900, 500, 4500}};

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(&host_handler);

  int nopers = (int) (sizeof(opers) / sizeof(OperTest));
  char what[128];
  double worst = 0.0, worst_join = 0.0;
  for (int k = 0; k < NUM_TYPES; k++)
  {
    bool tnumber = k < NUM_TNUMBERS;
    Temporal **values = malloc(sizeof(Temporal *) * COUNT);
    for (int i = 0; i < COUNT; i++)
      values[i] = make_temporal(k, i, 0);
    TemporalStats *stats = temporal_stats_make(values, COUNT, 100);
    TemporalStats *single = temporal_stats_make(values, 1, 100);

    /* Restrictions by a box with the value, the time, and both dimensions */
    for (int b = 0; b < NUM_BOXES; b++)
    {
      Span *s = tnumber ? make_span(k, boxes[b][0], boxes[b][1]) : NULL;
      Span *p = tstzspan_make(boxes[b][2] * HOUR, boxes[b][3] * HOUR, true,
        false);
      for (int d = tnumber ? 1 : 2; d <= (tnumber ? 3 : 2); d++)
      {
        TBox *box = tbox_make(d & 1 ? s : NULL, d & 2 ? p : NULL);
        for (int o = 0; o < nopers; o++)
        {
          double selec = temporal_stats_sel(stats, opers[o].oper, box);
          snprintf(what, sizeof(what), "%s %s box %d dimensions %d: %g",
            type_names[k], opers[o].name, b, d, selec);
          /* The estimate is a default one when the box or the type lacks the
           * dimension of the operator */
          bool position = o >= 3;
          if (! tnumber ? opers[o].value :
              (position && ! (d & (opers[o].value ? 1 : 2))))
          {
            check(fabs(selec - 1.0 / 3) < 1e-9, what);
            continue;
          }
          int actual = 0;
          for (int i = 0; i < COUNT; i++)
            actual += tnumber ? opers[o].number(values[i], box) :
              opers[o].time(values[i], p);
          double diff = fabs(selec - (double) actual / COUNT);
          worst = fmax(worst, diff);
          check(selec >= 0.0 && selec <= 1.0 && diff <= TOLERANCE, what);
          /* The statistics of a single value give a default estimate */
          selec = temporal_stats_sel(single, opers[o].oper, box);
          check(selec > 0.0 && selec < 0.5, "default estimate");
        }
        /* The other operators */
        MeosOper others[] = {LT_OP, LE_OP, GT_OP, GE_OP, SAME_OP, ADJACENT_OP};
        for (int o = 0; o < 6; o++)
        {
          double selec = temporal_stats_sel(stats, others[o], box);
          check(selec >= 0.0 && selec <= 1.0, "another operator");
        }
        free(box);
      }
      free(s); free(p);
    }

    /* Joins in both orders of the operands */
    Temporal **later = malloc(sizeof(Temporal *) * JOIN_COUNT);
    for (int i = 0; i < JOIN_COUNT; i++)
      later[i] = make_temporal(k, i, 300);
    TemporalStats *jstats[2] = {temporal_stats_make(values, JOIN_COUNT, 100),
      temporal_stats_make(later, JOIN_COUNT, 100)};
    Temporal **arrays[2] = {values, later};
    for (int a = 0; a < 2; a++)
    {
      for (int o = 0; o < nopers; o++)
      {
        if (! tnumber && opers[o].value)
          continue;
        int actual = 0;
        for (int i = 0; i < JOIN_COUNT; i++)
          for (int j = 0; j < JOIN_COUNT; j++)
            actual += (tnumber ? opers[o].numbers : opers[o].times)(
              arrays[a][i], arrays[1 - a][j]);
        double fraction = (double) actual / ((double) JOIN_COUNT * JOIN_COUNT);
        double selec = temporal_stats_joinsel(jstats[a], opers[o].oper,
          jstats[1 - a]);
        double diff = fabs(selec - fraction);
        worst_join = fmax(worst_join, diff);
        snprintf(what, sizeof(what), "%s join %s %d: %g for %g", type_names[k],
          opers[o].name, a, selec, fraction);
        check(selec >= 0.0 && selec <= 1.0 && diff <= TOLERANCE, what);
      }
      MeosOper others[] = {LT_OP, LE_OP, GT_OP, GE_OP, SAME_OP, ADJACENT_OP};
      for (int o = 0; o < 6; o++)
      {
        double selec = temporal_stats_joinsel(jstats[a], others[o],
          jstats[1 - a]);
        check(selec >= 0.0 && selec <= 1.0, "another operator of a join");
      }
      double selec = temporal_stats_joinsel(jstats[a], OVERLAPS_OP, single);
      check(selec > 0.0 && selec < 0.5, "default estimate of a join");
    }

    /* Invalid arguments */
    Span *s = make_span((k + 1) % NUM_TNUMBERS, 1, 2);
    TBox *box = tbox_make(s, NULL);
    check_error(temporal_stats_sel(stats, OVERLAPS_OP, box) == DBL_MAX,
      "a box of another type");
    check_error(temporal_stats_sel(NULL, OVERLAPS_OP, box) == DBL_MAX,
      "no statistics");
    check_error(temporal_stats_sel(stats, OVERLAPS_OP, NULL) == DBL_MAX,
      "no box");
    Temporal *temp = make_temporal((k + 1) % NUM_TYPES, 1, 0);
    TemporalStats *other = temporal_stats_make(&temp, 1, 100);
    check_error(temporal_stats_joinsel(stats, OVERLAPS_OP, other) == DBL_MAX,
      "statistics of another type");
    check_error(temporal_stats_joinsel(NULL, OVERLAPS_OP, other) == DBL_MAX,
      "no first statistics");
    check_error(temporal_stats_joinsel(other, OVERLAPS_OP, NULL) == DBL_MAX,
      "no second statistics");
    free(s); free(box); free(temp);
    temporal_stats_free(other); temporal_stats_free(single);
    temporal_stats_free(stats);
    temporal_stats_free(jstats[0]); temporal_stats_free(jstats[1]);
    for (int i = 0; i < COUNT; i++)
      free(values[i]);
    for (int i = 0; i < JOIN_COUNT; i++)
      free(later[i]);
    free(values); free(later);
  }

  printf("Largest difference %g, of a join %g\n", worst, worst_join);
  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
