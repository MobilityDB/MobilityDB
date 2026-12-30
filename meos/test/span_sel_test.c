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
 * @brief Test of the selectivity of the operators of spans
 * @details Each estimate is compared with the fraction of the spans of an
 * array of 2000 that satisfy the operator, counted by the operator itself, for
 * the five types of spans and constants before, inside, across and after the
 * spans of the array.
 */

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

#define COUNT 2000
/* Largest difference between an estimate and the fraction it estimates */
#define TOLERANCE 0.005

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

/* Lower bound and length of the constants, over spans in [0, 9000) */
static const int consts[][2] = {{-500, 100}, {-500, 600}, {-500, 10000},
  {10, 5}, {1000, 1}, {1000, 100}, {3000, 3000}, {8000, 700}, {8700, 1000},
  {9500, 100}};

int
main(void)
{
  meos_initialize();
  meos_initialize_error_handler(&host_handler);

  int nopers = (int) (sizeof(opers) / sizeof(OperTest));
  int nconsts = (int) (sizeof(consts) / sizeof(consts[0]));
  char what[128];
  double worst = 0.0;
  Span *spans = malloc(sizeof(Span) * COUNT);
  for (int k = 0; k < 5; k++)
  {
    for (int i = 0; i < COUNT; i++)
    {
      Span *s = make_span(k, (i * 3571) % 8760, 1 + (i * 7919) % 240);
      spans[i] = *s;
      free(s);
    }
    SpanStats *stats = span_stats_make(spans, COUNT, 100);
    SpanStats *single = span_stats_make(spans, 1, 100);
    for (int c = 0; c < nconsts; c++)
    {
      Span *s = make_span(k, consts[c][0], consts[c][1]);
      for (int o = 0; o < nopers; o++)
      {
        MeosOper oper = (k < 3) ? opers[o].oper : opers[o].timeoper;
        int actual = 0;
        for (int i = 0; i < COUNT; i++)
          actual += opers[o].func(&spans[i], s);
        double selec = span_stats_sel(stats, oper, s);
        double diff = fabs(selec - (double) actual / COUNT);
        worst = fmax(worst, diff);
        snprintf(what, sizeof(what), "%s %s [%d, %d): %g for %g",
          type_names[k], opers[o].name, consts[c][0],
          consts[c][0] + consts[c][1], selec, (double) actual / COUNT);
        check(selec >= 0.0 && selec <= 1.0 && diff <= TOLERANCE, what);
        /* The statistics of a single span give the default estimate */
        selec = span_stats_sel(single, oper, s);
        check(selec > 0.0 && selec < 0.5, "default estimate");
      }
      check(span_stats_sel(stats, ADJACENT_OP, s) > 0.0, "adjacent");
      check(span_stats_sel(stats, UNKNOWN_OP, s) > 0.0, "unknown operator");
      free(s);
    }
    /* Invalid arguments */
    Span *other = make_span((k + 1) % 5, 1, 2);
    check_error(span_stats_sel(stats, OVERLAPS_OP, other) == DBL_MAX, "other type");
    check_error(span_stats_sel(NULL, OVERLAPS_OP, other) == DBL_MAX, "no statistics");
    check_error(span_stats_sel(stats, OVERLAPS_OP, NULL) == DBL_MAX, "no constant");
    free(other);
    span_stats_free(stats); span_stats_free(single);
  }
  free(spans);

  printf("Largest difference %g\n", worst);
  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
