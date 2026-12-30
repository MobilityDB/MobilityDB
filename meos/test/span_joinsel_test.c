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
 * @brief Test of the join selectivity of the operators of spans
 * @details Each estimate is compared with the fraction of the pairs of spans of
 * two arrays of 150 that satisfy the operator, counted by the operator itself,
 * for the five types of spans and every ordered pair of arrays of short spans,
 * long spans, spans starting in the second half of the range, and spans after
 * all the others.
 */

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

#define COUNT 150
/* Largest difference between an estimate and the fraction it estimates */
#define TOLERANCE 0.01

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

static const char *type_names[] = {"intspan", "bigintspan", "floatspan",
  "datespan", "tstzspan"};

/* Span of the k-th type, whose bounds are inclusive and exclusive */
static Span *
make_span(int k, int lower, int length)
{
  switch (k)
  {
    case 0: return intspan_make(lower, lower + length, true, false);
    case 1: return bigintspan_make(lower, lower + length, true, false);
    case 2: return floatspan_make(lower, lower + length, true, false);
    case 3: return datespan_make(lower, lower + length, true, false);
    default: return tstzspan_make((TimestampTz) lower * 1000000,
      (TimestampTz) (lower + length) * 1000000, true, false);
  }
}

typedef struct
{
  MeosOper oper;                                /* Operator */
  MeosOper timeoper;                            /* That of the time types */
  bool (*func)(const Span *s1, const Span *s2); /* Function computing it */
  const char *name;
} OperTest;

static const OperTest opers[] =
{
  {LT_OP, LT_OP, span_lt, "<"},
  {LE_OP, LE_OP, span_le, "<="},
  {GT_OP, GT_OP, span_gt, ">"},
  {GE_OP, GE_OP, span_ge, ">="},
  {LEFT_OP, BEFORE_OP, left_span_span, "<<"},
  {OVERLEFT_OP, OVERBEFORE_OP, overleft_span_span, "&<"},
  {RIGHT_OP, AFTER_OP, right_span_span, ">>"},
  {OVERRIGHT_OP, OVERAFTER_OP, overright_span_span, "&>"},
  {OVERLAPS_OP, OVERLAPS_OP, overlaps_span_span, "&&"},
  {CONTAINS_OP, CONTAINS_OP, contains_span_span, "@>"},
  {CONTAINED_OP, CONTAINED_OP, contained_span_span, "<@"},
};

/* First lower bound, range of the lower bounds, shortest length, and range of
 * the lengths of the spans of the arrays */
static const int arrays[][4] = {{0, 8760, 1, 24}, {0, 8760, 240, 720},
  {4380, 4380, 1, 240}, {20000, 1000, 1, 24}};

int
main(void)
{
  meos_initialize();
  meos_initialize_error_handler(&host_handler);

  int nopers = (int) (sizeof(opers) / sizeof(OperTest));
  int narrays = (int) (sizeof(arrays) / sizeof(arrays[0]));
  char what[128];
  double worst = 0.0;
  Span *spans[4];
  SpanStats *stats[4];
  for (int k = 0; k < 5; k++)
  {
    for (int a = 0; a < narrays; a++)
    {
      spans[a] = malloc(sizeof(Span) * COUNT);
      for (int i = 0; i < COUNT; i++)
      {
        Span *s = make_span(k, arrays[a][0] + (i * 3571) % arrays[a][1],
          arrays[a][2] + (i * 7919) % arrays[a][3]);
        spans[a][i] = *s;
        free(s);
      }
      stats[a] = span_stats_make(spans[a], COUNT, 100);
    }
    SpanStats *single = span_stats_make(spans[0], 1, 100);
    for (int a = 0; a < narrays; a++)
    {
      for (int b = 0; b < narrays; b++)
      {
        for (int o = 0; o < nopers; o++)
        {
          MeosOper oper = (k < 3) ? opers[o].oper : opers[o].timeoper;
          int actual = 0;
          for (int i = 0; i < COUNT; i++)
            for (int j = 0; j < COUNT; j++)
              actual += opers[o].func(&spans[a][i], &spans[b][j]);
          double fraction = (double) actual / ((double) COUNT * COUNT);
          double selec = span_stats_joinsel(stats[a], oper, stats[b]);
          double diff = fabs(selec - fraction);
          worst = fmax(worst, diff);
          snprintf(what, sizeof(what), "%s %d %s %d: %g for %g",
            type_names[k], a, opers[o].name, b, selec, fraction);
          check(selec >= 0.0 && selec <= 1.0 && diff <= TOLERANCE, what);
        }
      }
      check(span_stats_joinsel(stats[a], ADJACENT_OP, stats[a]) > 0.0, "adjacent");
      /* The statistics of a single span give the default estimate */
      double selec = span_stats_joinsel(stats[a], CONTAINS_OP, single);
      check(selec > 0.0 && selec < 0.5, "default estimate");
      selec = span_stats_joinsel(single, CONTAINS_OP, stats[a]);
      check(selec > 0.0 && selec < 0.5, "default estimate");
    }
    /* Invalid arguments */
    Span *s = make_span((k + 1) % 5, 1, 2);
    SpanStats *other = span_stats_make(s, 1, 100);
    check_error(span_stats_joinsel(stats[0], OVERLAPS_OP, other) == DBL_MAX,
      "other type");
    check_error(span_stats_joinsel(NULL, OVERLAPS_OP, other) == DBL_MAX,
      "no first statistics");
    check_error(span_stats_joinsel(other, OVERLAPS_OP, NULL) == DBL_MAX,
      "no second statistics");
    free(s);
    span_stats_free(other); span_stats_free(single);
    for (int a = 0; a < narrays; a++)
    {
      free(spans[a]);
      span_stats_free(stats[a]);
    }
  }

  printf("Largest difference %g\n", worst);
  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
