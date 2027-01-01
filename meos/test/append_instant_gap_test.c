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
 * @brief Test where the append of an instant introduces a gap
 * @details A maximum distance and a maximum time interval split the sequence
 * an instant is appended to. The program verifies that a discrete sequence
 * takes the instant whatever the two arguments, that a step sequence that
 * excludes its end continues at that timestamp, that the other sequences are
 * split, and that every answer reads back as itself, with and without room for
 * expansion.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o append_instant_gap_test append_instant_gap_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <pg_interval.h>

/* Append an instant and compare the answer with the expected value */
static void
check(const char *value, const char *instant, interpType interp,
  double maxdist, const char *maxt, const char *expected)
{
  Interval *gap = maxt ? interval_in(maxt, -1) : NULL;
  Temporal *inst = tfloat_in(instant);
  Temporal *exp = tfloat_in(expected);
  for (int expand = 0; expand < 2; expand++)
  {
    meos_errno_reset();
    Temporal *temp = tfloat_in(value);
    Temporal *result = temporal_append_tinstant(temp, (TInstant *) inst,
      interp, maxdist, gap, expand);
    assert(result); assert(meos_errno() == 0);
    size_t size;
    char *str = temporal_out(result, 6, &size);
    printf("%s + %s, expand %d: %s\n", value, instant, expand, str);
    Temporal *back = tfloat_in(str);
    assert(temporal_eq(result, exp)); assert(temporal_eq(result, back));
    meos_free(str); meos_free(back); meos_free(result);
    /* The value is consumed in expandable mode only */
    if (! expand)
      meos_free(temp);
  }
  meos_free(inst); meos_free(exp);
  if (gap)
    meos_free(gap);
  return;
}

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* A discrete sequence has no value between its instants */
  check("{1@2001-01-01, 2@2001-01-02}", "9@2001-01-09", DISCRETE, 0.0,
    "1 day", "{1@2001-01-01, 2@2001-01-02, 9@2001-01-09}");
  check("{1@2001-01-01, 2@2001-01-02}", "9@2001-01-03", DISCRETE, 3.0, NULL,
    "{1@2001-01-01, 2@2001-01-02, 9@2001-01-03}");
  check("1@2001-01-01", "9@2001-01-09", DISCRETE, 3.0, "1 day",
    "{1@2001-01-01, 9@2001-01-09}");
  /* No time passes between an excluded end and the instant at it */
  check("Interp=Step;[1@2001-01-01, 1@2001-01-02)", "9@2001-01-02", STEP, 3.0,
    NULL, "Interp=Step;[1@2001-01-01, 9@2001-01-02]");
  /* The other sequences are split */
  check("Interp=Step;[1@2001-01-01, 1@2001-01-02]", "9@2001-01-03", STEP, 3.0,
    NULL, "Interp=Step;{[1@2001-01-01, 1@2001-01-02], [9@2001-01-03]}");
  check("[1@2001-01-01, 2@2001-01-02]", "3@2001-01-09", LINEAR, 0.0, "1 day",
    "{[1@2001-01-01, 2@2001-01-02], [3@2001-01-09]}");

  meos_finalize();
  printf("append_instant_gap_test: OK\n");
  return 0;
}
