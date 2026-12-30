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
 * @brief A program that tests the scaling of the timestamps of a set, a span
 * set and a temporal value
 * @details A timestamp keeps its place in the extent of the value, dated by
 * the nearest microsecond, a tie going to the even one. The timestamps of a set and the spans of a span set
 * that meet are stated once, while a temporal value two of whose instants meet
 * is refused. The extents cover more microseconds than a signed 64-bit integer
 * holds, and a duration that ends before it starts is refused.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o scale_timestamps_test scale_timestamps_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_rgeo.h>

/* Number of errors raised by a case, of cases, and of cases failed */
static int errors = 0, cases = 0, failures = 0;

/* Count the errors and let the function that raises one return */
static void
count_error(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

/* Verify the text of an answer, or an error and no answer when NULL */
static void
verify(const char *value, const char *duration, char *result,
  const char *expected)
{
  cases++;
  if (expected ? ! result || errors || strcmp(result, expected) != 0 :
      result || ! errors)
  {
    failures++;
    printf("  FAIL %s to %s: %s, expected %s, %d error(s)\n", value, duration,
      result ? result : "NULL", expected ? expected : "an error", errors);
  }
  free(result);
  errors = 0;
}

static void
scale_set(const char *value, const char *duration, const char *expected)
{
  size_t size;
  Set *s = tstzset_in(value);
  Interval *interv = interval_in(duration, -1);
  Set *result = tstzset_scale(s, interv);
  verify(value, duration, result ? set_out(result, 0, &size) : NULL, expected);
  free(s); free(interv); free(result);
}

static void
scale_spanset(const char *value, const char *duration, const char *expected)
{
  size_t size;
  SpanSet *ss = tstzspanset_in(value);
  Interval *interv = interval_in(duration, -1);
  SpanSet *result = tstzspanset_scale(ss, interv);
  verify(value, duration, result ? spanset_out(result, 0, &size) : NULL,
    expected);
  free(ss); free(interv); free(result);
}

static void
scale_span(const char *value, const char *duration, const char *expected)
{
  size_t size;
  Span *s = tstzspan_in(value);
  Interval *interv = interval_in(duration, -1);
  Span *result = tstzspan_scale(s, interv);
  verify(value, duration, result ? span_out(result, 0, &size) : NULL,
    expected);
  free(s); free(interv); free(result);
}

static void
scale_temporal(Temporal *temp, const char *value, const char *duration,
  const char *expected)
{
  size_t size;
  Interval *interv = interval_in(duration, -1);
  Temporal *result = temporal_scale_time(temp, interv);
  verify(value, duration, result ? temporal_out(result, 0, &size) : NULL,
    expected);
  free(temp); free(interv); free(result);
}

static void
scale_tfloat(const char *value, const char *duration, const char *expected)
{
  scale_temporal(tfloat_in(value), value, duration, expected);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(&count_error);

  /* Several timestamps of a set and spans of a span set meet */
  scale_set("{2001-01-01, 2001-01-02, 2001-01-03, 2001-02-01}",
    "2 microseconds",
    "{\"2001-01-01 00:00:00+00\", \"2001-01-01 00:00:00.000002+00\"}");
  scale_spanset("{[2001-01-01, 2001-01-02), [2001-01-03, 2001-01-04], "
    "[2001-02-01, 2001-02-02]}", "2 microseconds",
    "{[2001-01-01 00:00:00+00, 2001-01-01 00:00:00+00], "
    "[2001-01-01 00:00:00.000002+00, 2001-01-01 00:00:00.000002+00]}");

  /* The instants of a temporal value keep distinct timestamps */
  scale_tfloat("[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04]",
    "3 microseconds",
    "[1@2001-01-01 00:00:00+00, 2@2001-01-01 00:00:00.000001+00, "
    "1@2001-01-01 00:00:00.000002+00, 2@2001-01-01 00:00:00.000003+00]");
  scale_tfloat("[1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04]",
    "2 microseconds", NULL);
  scale_tfloat("{1@2001-01-01, 2@2001-01-02, 1@2001-01-03, 2@2001-01-04}",
    "2 microseconds", NULL);

  /* A sequence ends where the next one starts */
  scale_tfloat("{[1@2001-01-01, 2@2001-01-16), [5@2001-01-17, "
    "6@2001-01-31]}", "3 microseconds",
    "{[1@2001-01-01 00:00:00+00, 2@2001-01-01 00:00:00.000002+00), "
    "[5@2001-01-01 00:00:00.000002+00, 6@2001-01-01 00:00:00.000003+00]}");
  scale_tfloat("{[1@2001-01-01, 2@2001-01-16), [2@2001-01-17, "
    "2@2001-01-31]}", "3 microseconds",
    "{[1@2001-01-01 00:00:00+00, 2@2001-01-01 00:00:00.000002+00, "
    "2@2001-01-01 00:00:00.000003+00]}");
  scale_tfloat("{[1@2001-01-01, 2@2001-01-16], [5@2001-01-17, "
    "6@2001-01-31]}", "3 microseconds", NULL);

  /* A rigid geometry keeps its body, which its bounding box covers */
  Temporal *rgeo = trgeometry_in("Polygon((0 0,20 0,20 5,0 0));"
    "{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 0),0)@2001-01-02), "
    "[Pose(Point(6 0),0)@2001-01-02, Pose(Point(9 0),0)@2001-01-03]}");
  Temporal *expected = trgeometry_in("Polygon((0 0,20 0,20 5,0 0));"
    "{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 0),0)@2001-01-01 01:00), "
    "[Pose(Point(6 0),0)@2001-01-01 01:00, "
    "Pose(Point(9 0),0)@2001-01-01 02:00]}");
  Interval *hours = interval_in("2 hours", -1);
  Temporal *scaled = temporal_scale_time(rgeo, hours);
  cases++;
  if (! scaled || ! temporal_eq(scaled, expected))
  {
    failures++;
    printf("  FAIL rigid geometry of a body to 2 hours\n");
  }
  free(rgeo); free(expected); free(hours); free(scaled);

  /* The extent has more microseconds than a signed 64-bit integer holds */
  scale_set("{4713-01-01 BC, 2001-01-01, 294276-12-31}", "10 days",
    "{\"4713-01-01 00:00:00+00 BC\", \"4713-01-01 05:23:18.814922+00 BC\", "
    "\"4713-01-11 00:00:00+00 BC\"}");
  scale_spanset("{[4713-01-01 BC, 2001-01-01], [294276-12-30, "
    "294276-12-31]}", "10 days",
    "{[4713-01-01 00:00:00+00 BC, 4713-01-01 05:23:18.814922+00 BC], "
    "[4713-01-10 23:59:59.992088+00 BC, 4713-01-11 00:00:00+00 BC]}");
  scale_tfloat("[1@4713-01-01 BC, 2@2001-01-01, 1@294276-12-31]", "10 days",
    "[1@4713-01-01 00:00:00+00 BC, 2@4713-01-01 05:23:18.814922+00 BC, "
    "1@4713-01-11 00:00:00+00 BC]");

  /* A day of 23 hours less 23 hours and a half ends before it starts */
  meos_initialize_timezone("Europe/Brussels");
  scale_set("{2025-03-30 00:00, 2025-03-30 01:00}", "1 day -23:30", NULL);
  scale_span("[2025-03-30 00:00, 2025-03-30 01:00]", "1 day -23:30", NULL);
  scale_spanset("{[2025-03-30 00:00, 2025-03-30 01:00], [2025-03-30 04:00, "
    "2025-03-30 05:00]}", "1 day -23:30", NULL);
  scale_tfloat("[1@2025-03-30 00:00, 2@2025-03-30 01:00]", "1 day -23:30",
    NULL);

  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
