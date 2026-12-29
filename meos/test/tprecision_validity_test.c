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
 * @brief A program that tests how the function setting the time precision of
 * a timestamptz set of the MEOS API reports an invalid set under the noexit
 * error handler
 * @details A public MEOS function tests the conditions its internal form
 * asserts, so a binding calling it with a null pointer or a value of another
 * type receives an error it can raise in its host language.
 *
 * The program verifies that #tstzset_tprecision reports a null set and a set
 * of integers by answering NULL and setting #meos_errno, as
 * #tstzspan_tprecision reports a null span, and that a timestamptz set
 * answers its values set to the precision with no error left behind.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tprecision_validity_test tprecision_validity_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

/* Report the answer of a call and check the error code it leaves */
static void
check(const char *call, const Set *result, bool answered, int errcode)
{
  printf("%s: %s, errno %d\n", call, result ? "a set" : "NULL",
    meos_errno());
  assert((result != NULL) == answered);
  assert(meos_errno() == errcode);
  meos_errno_reset();
}

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  text *utc = cstring_to_text("UTC");
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  Interval *day = interval_in("1 day", -1);
  Set *ints = intset_in("{1, 2}");
  Set *times = tstzset_in("{2001-01-01 08:00, 2001-01-02 08:00}");
  assert(day); assert(ints); assert(times);

  /* A null set and a set of another type are reported rather than read */
  check("tstzset_tprecision(NULL, day, 0)",
    tstzset_tprecision(NULL, day, 0, utc), false, MEOS_ERR_INVALID_ARG);
  Set *wrong = tstzset_tprecision(ints, day, 0, utc);
  printf("tstzset_tprecision(intset, day, 0): %s, errno %d\n",
    wrong ? "a set" : "NULL", meos_errno());
  assert(wrong == NULL); assert(meos_errno() != 0);
  meos_errno_reset();

  /* A timestamptz set answers its values set to the precision */
  Set *result = tstzset_tprecision(times, day, 0, utc);
  check("tstzset_tprecision(tstzset, day, 0)", result, true, 0);
  Set *expected = tstzset_in("{2001-01-01, 2001-01-02}");
  assert(expected);
  bool equal = set_eq(result, expected);
  printf("the answer is {2001-01-01, 2001-01-02}: %s\n",
    equal ? "true" : "false");
  assert(equal);

  meos_free(expected);
  meos_free(result);

  /* The precision and the samples by the months of a zone, from the default
   * origin */
  text *brussels = cstring_to_text("Europe/Brussels");
  Interval *month = interval_in("1 month", -1);
  TimestampTz torigin = timestamptz_in("-infinity", -1);
  assert(timestamptz_tprecision(timestamptz_in("2026-06-30 22:30+00", -1),
    month, torigin, brussels) == timestamptz_in("2026-07-01 00:00+02", -1));
  Set *instants = tstzset_in("{2026-06-30 21:30+00, 2026-06-30 22:30+00, "
    "2026-07-15 00:00+00}");
  result = tstzset_tprecision(instants, month, torigin, brussels);
  expected = tstzset_in("{2026-06-01 00:00+02, 2026-07-01 00:00+02}");
  assert(result && set_eq(result, expected));
  meos_free(expected); meos_free(result); meos_free(instants);
  Span *span = tstzspan_in("[2026-06-15 00:00+02, 2026-08-15 00:00+02]");
  Span *months = tstzspan_tprecision(span, month, torigin, brussels);
  Span *whole = tstzspan_in("[2026-06-01 00:00+02, 2026-09-01 00:00+02)");
  assert(months && span_eq(months, whole));
  meos_free(span); meos_free(months); meos_free(whole);
  SpanSet *spans = tstzspanset_in("{[2026-06-15 00:00+02, "
    "2026-06-16 00:00+02], [2026-08-15 00:00+02, 2026-08-16 00:00+02]}");
  SpanSet *bins = tstzspanset_tprecision(spans, month, torigin, brussels);
  SpanSet *expbins = tstzspanset_in("{[2026-06-01 00:00+02, "
    "2026-07-01 00:00+02), [2026-08-01 00:00+02, 2026-09-01 00:00+02)}");
  assert(bins && spanset_eq(bins, expbins));
  meos_free(spans); meos_free(bins); meos_free(expbins);
  /* A sequence ending, without its bound, where a month starts has no value
   * in that month */
  Temporal *temp = tfloat_in("[1@2026-06-01 00:00+02, 3@2026-07-01 00:00+02, "
    "5@2026-08-01 00:00+02)");
  Temporal *prec = temporal_tprecision(temp, month, torigin, brussels);
  Temporal *expprec = tfloat_in("[2@2026-06-01 00:00+02, "
    "4@2026-07-01 00:00+02]");
  assert(prec && temporal_eq(prec, expprec));
  Temporal *sample = temporal_tsample(temp, month, torigin, DISCRETE,
    brussels);
  Temporal *expsample = tfloat_in("{1@2026-06-01 00:00+02, "
    "3@2026-07-01 00:00+02}");
  assert(sample && temporal_eq(sample, expsample));
  meos_errno_reset();
  check("temporal_tprecision(temp, month, torigin, NULL)",
    (Set *) temporal_tprecision(temp, month, torigin, NULL), false,
    MEOS_ERR_INVALID_ARG);
  check("temporal_tsample(temp, month, torigin, DISCRETE, NULL)",
    (Set *) temporal_tsample(temp, month, torigin, DISCRETE, NULL), false,
    MEOS_ERR_INVALID_ARG);
  meos_free(temp); meos_free(prec); meos_free(expprec);
  meos_free(sample); meos_free(expsample);
  meos_free(month); meos_free(brussels);
  printf("the precision and the samples by months: true\n");

  meos_free(times);
  meos_free(ints);
  meos_free(day);

  /* Finalize MEOS */
  meos_free(utc);
  meos_finalize();
  return EXIT_SUCCESS;
}
