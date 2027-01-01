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
 * @brief A program that tests that a shift, a scale or an expansion out of the
 * range of its type raises an error and answers NULL
 * @details The bounds of a span, a set, a span set, a box and a temporal value
 * are shifted, scaled and expanded past the largest and the smallest value of
 * their type. Each case expects at least one error and no value. A decrease
 * that leaves nothing of a span or a box expects no value and no error. The
 * cases of a result in the range of the type, whose computation can leave it,
 * expect that value and no error.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o shift_range_test shift_range_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal.h>

/* Number of errors raised by a case, of cases, and of cases failed */
static int errors = 0, cases = 0, failures = 0;

/* Count the errors and let the function that raises one return */
static void
count_error(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

/* Verify that a case raises an error and answers no value */
static void
refused(const char *name, void *result, int nerrors)
{
  cases++;
  if (! result && nerrors)
    return;
  failures++;
  printf("  FAIL %s: %s, %d error(s)\n", name, result ? "a value" : "NULL",
    nerrors);
  free(result);
}

/* Verify the text of a value answered without an error */
static void
answered(const char *name, char *result, const char *expected, int nerrors)
{
  cases++;
  if (! result || nerrors || strcmp(result, expected) != 0)
  {
    failures++;
    printf("  FAIL %s: %s, expected %s, %d error(s)\n", name,
      result ? result : "NULL", expected, nerrors);
  }
  free(result);
}

#define REFUSED(call) \
  do { errors = 0; void *r = (call); refused(#call, r, errors); } while (0)

#define EMPTY(call) \
  do { errors = 0; void *r = (call); refused(#call, r, ! errors); } while (0)

#define ANSWERED(call, out, expected) \
  do { \
    errors = 0; \
    size_t size; \
    void *r = (call); \
    char *str = r ? out : NULL; \
    answered(#call, str, expected, errors); \
    free(r); \
  } while (0)

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(&count_error);

  Interval *back = interval_in("-20000 years", -1);
  Interval *more = interval_in("290000 years", -1);
  Interval *less = interval_in("-1500000000 days", -1);
  Interval *far = interval_in("100000 years", -1);
  Interval *day = interval_in("1 day", -1);
  Interval *yearless = interval_in("-12 months 361 days", -1);
  Span *twomonths = tstzspan_in("[2001-01-01, 2001-03-01]");
  Temporal *tflarge = tfloat_in("[1e307@2001-01-01, 1.1e308@2001-01-02]");
  SpanSet *fslarge = floatspanset_in("{[1e307, 2e307], [1e308, 1.1e308]}");
  Interval *lessmonth = interval_in("-1 month", -1);
  Span *fround = floatspan_in("[10000000000000000, 10000000000000004]");
  Span *tmonths = tstzspan_in("[2001-07-01, 2001-08-30]");
  SpanSet *bswide = bigintspanset_in(
    "{[-9000000000000000000, 9000000000000000000)}");
  Temporal *tconst = tint_in("[5@2001-01-01, 5@2001-01-02]");
  Span *ineg = intspan_in("[-10, 5)");
  Span *twide = tstzspan_in("[2001-01-01, 200000-01-01]");
  Set *defar = dateset_in("{29379-01-01, 29379-01-05, 29379-01-10}");
  SpanSet *dsfar = datespanset_in(
    "{[29379-01-01, 29379-01-05), [29379-01-07, 29379-01-10)}");
  Span *d = datespan_in("[2001-01-01, 2001-01-10)");
  Span *i = intspan_in("[1, 10)");
  Span *iwide = intspan_in("[-2000000000, 2000000000)");
  Span *b = bigintspan_in("[1, 10)");
  Span *ffar = floatspan_in("[1e308, 1.1e308)");
  Span *t = tstzspan_in("[2001-01-01, 2001-01-10)");
  Span *tfar = tstzspan_in("[200000-01-01, 200000-01-10)");
  SpanSet *ds = datespanset_in(
    "{[2001-01-01, 2001-01-10), [2002-01-01, 2002-01-10)}");
  SpanSet *is = intspanset_in("{[1, 10), [20, 30)}");
  SpanSet *bs = bigintspanset_in("{[1, 10), [20, 30)}");
  SpanSet *fsfar = floatspanset_in("{[1, 2), [1e308, 1.1e308)}");
  SpanSet *ts = tstzspanset_in(
    "{[2001-01-01, 2001-01-10), [2002-01-01, 2002-01-10)}");
  Set *de = dateset_in("{2001-01-01, 2001-01-10}");
  Set *ie = intset_in("{1, 10}");
  Set *iewide = intset_in("{-2000000000, 0, 2000000000}");
  Set *be = bigintset_in("{1, 10}");
  Set *fefar = floatset_in("{1, 1e308}");
  Set *te = tstzset_in("{2001-01-01, 2001-01-10}");
  TBox *ib = tbox_in("TBOXINT XT([1, 10),[2001-01-01, 2001-01-10])");
  TBox *bb = tbox_in("TBOXBIGINT XT([1, 10),[2001-01-01, 2001-01-10])");
  STBox *sb = stbox_in("STBOX XT(((1,1),(2,2)),[2001-01-01, 2001-01-10])");
  Temporal *ti = tint_in("[1@2001-01-01, 10@2001-01-10]");
  Temporal *tinst = tint_in("10@2001-01-01");
  Temporal *tss = tint_in(
    "{[1@2001-01-01, 10@2001-01-10], [1@2002-01-01, 2@2002-01-02]}");
  Temporal *tb = tbigint_in("[1@2001-01-01, 10@2001-01-10]");
  Temporal *tffar = tfloat_in("[1@2001-01-01, 1e308@2001-01-10]");
  if (errors)
  {
    printf("An input of the program is refused\n");
    return EXIT_FAILURE;
  }

  printf("Results out of the range of their type:\n");
  REFUSED(datespan_shift(d, INT_MAX - 5));
  REFUSED(datespan_shift(d, INT_MIN + 5));
  REFUSED(datespan_scale(d, INT_MAX - 5));
  REFUSED(datespanset_shift(ds, INT_MAX - 5));
  REFUSED(datespanset_shift(ds, INT_MIN + 5));
  REFUSED(datespanset_scale(ds, INT_MAX - 5));
  REFUSED(dateset_shift(de, INT_MAX - 5));
  REFUSED(dateset_shift(de, INT_MIN + 5));
  REFUSED(dateset_scale(de, INT_MAX - 5));
  REFUSED(intspan_shift(i, INT_MAX - 5));
  REFUSED(intspan_scale(i, INT_MAX));
  REFUSED(intspan_expand(i, INT_MAX));
  REFUSED(intspanset_shift(is, INT_MAX - 5));
  REFUSED(intspanset_scale(is, INT_MAX));
  REFUSED(intset_shift(ie, INT_MAX - 5));
  REFUSED(intset_scale(ie, INT_MAX));
  REFUSED(bigintspan_shift(b, INT64_MAX - 5));
  REFUSED(bigintspan_scale(b, INT64_MAX));
  REFUSED(bigintspan_expand(b, INT64_MAX));
  REFUSED(bigintspanset_shift(bs, INT64_MAX - 5));
  REFUSED(bigintspanset_scale(bs, INT64_MAX));
  REFUSED(bigintset_shift(be, INT64_MAX - 5));
  REFUSED(bigintset_scale(be, INT64_MAX));
  REFUSED(floatspan_shift(ffar, 1.5e308));
  REFUSED(floatspan_expand(ffar, 1.5e308));
  REFUSED(floatset_shift(fefar, 1.5e308));
  REFUSED(floatspanset_shift(fsfar, 1.5e308));
  REFUSED(tstzspan_shift(t, back));
  REFUSED(tstzspan_shift(tfar, more));
  REFUSED(tstzspan_scale(tfar, more));
  REFUSED(tstzspan_expand(t, more));
  REFUSED(tstzspanset_shift(ts, back));
  REFUSED(tstzset_shift(te, back));
  REFUSED(tintbox_shift_value(ib, INT_MAX - 5));
  REFUSED(tintbox_scale_value(ib, INT_MAX));
  REFUSED(tintbox_expand(ib, INT_MAX));
  REFUSED(tbigintbox_shift_value(bb, INT64_MAX - 5));
  REFUSED(tbigintbox_scale_value(bb, INT64_MAX));
  REFUSED(tbigintbox_expand(bb, INT64_MAX));
  REFUSED(tbox_shift_time(ib, back));
  REFUSED(tbox_expand_time(ib, more));
  REFUSED(stbox_shift_time(sb, back));
  REFUSED(stbox_expand_time(sb, more));
  REFUSED(tint_shift_value(ti, INT_MAX - 5));
  REFUSED(tint_scale_value(ti, INT_MAX));
  REFUSED(tint_shift_value(tinst, INT_MAX - 5));
  REFUSED(tbigint_shift_value(tb, INT64_MAX - 5));
  REFUSED(tbigint_scale_value(tb, INT64_MAX));
  REFUSED(tfloat_shift_value(tffar, 1.5e308));
  REFUSED(temporal_shift_time(ti, back));
  REFUSED(temporal_shift_time(tinst, back));
  REFUSED(temporal_shift_time(tss, back));

  printf("Spans and boxes that a decrease leaves empty:\n");
  EMPTY(intspan_expand(i, -2000000000));
  EMPTY(intspan_expand(i, INT_MIN));
  EMPTY(bigintspan_expand(b, INT64_MIN));
  EMPTY(floatspan_expand(ffar, -1.5e308));
  EMPTY(numspan_expand(d, -5));
  EMPTY(floatspan_expand(fround, -2.1));
  EMPTY(tstzspan_expand(tmonths, lessmonth));
  EMPTY(tstzspan_expand(t, yearless));
  EMPTY(tstzspan_expand(t, less));
  EMPTY(tintbox_expand(ib, -5));
  EMPTY(tintbox_expand(ib, INT_MIN));
  EMPTY(tbigintbox_expand(bb, INT64_MIN));

  printf("Results within the range of their type:\n");
  ANSWERED(tstzspan_expand(twomonths, lessmonth), span_out(r, 0, &size),
    "[2001-02-01 00:00:00+00, 2001-02-01 00:00:00+00]");
  ANSWERED(tfloat_shift_scale_value(tflarge, 1e308, 1e300),
    temporal_out(r, 17, &size), "[1.1e+308@2001-01-01 00:00:00+00, "
    "1.10000001e+308@2001-01-02 00:00:00+00]");
  ANSWERED(floatspanset_shift_scale(fslarge, 1e308, 1e300),
    spanset_out(r, 17, &size), "{[1.1e+308, 1.100000001e+308], "
    "[1.100000009e+308, 1.10000001e+308]}");
  ANSWERED(numspan_expand(d, -1), span_out(r, 0, &size),
    "[2001-01-02, 2001-01-09)");
  ANSWERED(intspanset_shift_scale(is, INT_MAX - 5, 2), spanset_out(r, 0, &size),
    "{[2147483643, 2147483646)}");
  ANSWERED(tint_shift_scale_value(ti, INT_MAX - 5, 2),
    temporal_out(r, 0, &size), "[2147483643@2001-01-01 00:00:00+00, "
    "2147483645@2001-01-10 00:00:00+00]");
  ANSWERED(tint_scale_value(tconst, 3), temporal_out(r, 0, &size),
    "[5@2001-01-01 00:00:00+00, 5@2001-01-02 00:00:00+00]");
  ANSWERED(bigintspanset_scale(bswide, INT64_MAX), spanset_out(r, 0, &size),
    "{[-9000000000000000000, 223372036854775808)}");
  ANSWERED(intspan_expand(i, -4), span_out(r, 0, &size), "[5, 6)");
  ANSWERED(intspan_shift_scale(i, INT_MAX - 5, 2), span_out(r, 0, &size),
    "[2147483643, 2147483646)");
  ANSWERED(intspan_scale(ineg, INT_MAX), span_out(r, 0, &size),
    "[-10, 2147483638)");
  ANSWERED(intset_scale(iewide, 10), set_out(r, 0, &size),
    "{-2000000000, -1999999995, -1999999990}");
  ANSWERED(dateset_shift(defar, -3000000), set_out(r, 0, &size),
    "{21165-04-13, 21165-04-17, 21165-04-22}");
  ANSWERED(datespanset_shift(dsfar, -3000000), spanset_out(r, 0, &size),
    "{[21165-04-13, 21165-04-17), [21165-04-19, 21165-04-22)}");
  ANSWERED(tstzspan_shift_scale(twide, far, day), span_out(r, 0, &size),
    "[102001-01-01 00:00:00+00, 102001-01-02 00:00:00+00]");
  ANSWERED(intspan_shift(i, INT_MAX - 10), span_out(r, 0, &size),
    "[2147483638, 2147483647)");
  ANSWERED(intspan_scale(iwide, 10), span_out(r, 0, &size),
    "[-2000000000, -1999999989)");
  ANSWERED(intset_shift(ie, INT_MAX - 10), set_out(r, 0, &size),
    "{2147483638, 2147483647}");
  ANSWERED(bigintspan_shift(b, INT64_MAX - 10), span_out(r, 0, &size),
    "[9223372036854775798, 9223372036854775807)");
  ANSWERED(datespan_shift(d, 9), span_out(r, 0, &size),
    "[2001-01-10, 2001-01-19)");
  ANSWERED(dateset_shift(de, 9), set_out(r, 0, &size),
    "{2001-01-10, 2001-01-19}");
  ANSWERED(tintbox_expand(ib, 1), tbox_out(r, 0, &size),
    "TBOXINT XT([0, 11),[2001-01-01 00:00:00+00, 2001-01-10 00:00:00+00])");

  printf("%d of %d case(s) failed\n", failures, cases);
  free(less); free(far); free(day); free(ineg); free(twide); free(defar);
  free(dsfar); free(lessmonth); free(fround); free(tmonths); free(bswide);
  free(tconst); free(yearless); free(twomonths); free(tflarge); free(fslarge);
  free(back); free(more); free(d); free(i); free(iwide); free(b); free(ffar);
  free(t); free(tfar); free(ds); free(is); free(bs); free(fsfar); free(ts);
  free(de); free(ie); free(iewide); free(be); free(fefar); free(te); free(ib);
  free(bb); free(sb); free(ti); free(tinst); free(tss); free(tb); free(tffar);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
