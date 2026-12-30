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
 * @brief Test of the estimated number of occurrences of a periodic temporal
 * value that meet a period
 * @details The estimate from the means of the statistics is compared with the
 * exact number of origins that #temporal_occurrence_origins finds, over
 * origins every day and every other day of a year, templates of no duration,
 * of an hour and of twelve hours, and periods from an hour to more than a
 * year: it lies within one occurrence, or a tenth, of the exact number.
 */

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

#define USECS_DAY 86400000000LL

/* A handler of a host: it counts the errors */
static int errors = 0;
static void
host_handler(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

static int failures = 0, cases = 0;

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(host_handler);

  TimestampTz first = timestamptz_in("2026-01-01 00:00:00+00", -1);
  int steps[] = {1, 2};
  const char *templates[] = {"1@2026-01-01 08:00:00+00",
    "[1@2026-01-01 08:00:00+00, 2@2026-01-01 09:00:00+00]",
    "[1@2026-01-01 06:00:00+00, 2@2026-01-01 18:00:00+00]"};
  double durations[] = {0, 3600, 43200};
  const char *periods[] = {
    "[2026-06-10 08:30:00+00, 2026-06-10 09:30:00+00]",
    "[2026-06-10 00:00:00+00, 2026-06-11 00:00:00+00]",
    "[2026-06-10 00:00:00+00, 2026-06-17 00:00:00+00]",
    "[2026-06-01 00:00:00+00, 2026-07-01 00:00:00+00]",
    "[2026-04-01 00:00:00+00, 2026-06-30 00:00:00+00]",
    "[2025-12-01 00:00:00+00, 2027-01-05 00:00:00+00]"};

  for (int i = 0; i < 2; i++)
  {
    /* Origins every step days over 2026 */
    TimestampTz values[365];
    int count = 0;
    for (int d = 0; d < 365; d += steps[i])
      values[count++] = first + (TimestampTz) d * USECS_DAY;
    Set *origins = tstzset_make(values, count);
    double length = (double) (values[count - 1] - values[0]) / 1e6;
    for (int j = 0; j < 3; j++)
    {
      Temporal *temp = tfloat_in(templates[j]);
      for (int k = 0; k < 6; k++)
      {
        cases++;
        Span *s = tstzspan_in(periods[k]);
        Set *found = temporal_occurrence_origins(temp, first, origins, s);
        int exact = found ? set_num_values(found) : 0;
        double est = temporal_occurrences_rows((double) count, length,
          durations[j], s);
        double tolerance = fmax(1.0, 0.1 * exact);
        if (errors != 0 || fabs(est - exact) > tolerance)
        {
          printf("  every %d day(s), template %s, period %s: %.2f, exact %d\n",
            steps[i], templates[j], periods[k], est, exact);
          failures++;
        }
        meos_free(found); meos_free(s);
        errors = 0;
      }
      meos_free(temp);
    }
    meos_free(origins);
  }

  Span *day = tstzspan_in("[2026-06-10 00:00:00+00, 2026-06-11 00:00:00+00]");
  /* An unknown length of the span of the origins estimates every origin */
  cases++;
  if (temporal_occurrences_rows(12.0, 0.0, 3600.0, day) != 12.0)
  {
    printf("  unknown length: not every origin\n");
    failures++;
  }
  /* An unknown duration of the template is read as no duration */
  cases++;
  if (temporal_occurrences_rows(365.0, 365.0 * 86400.0, -1.0, day) !=
      temporal_occurrences_rows(365.0, 365.0 * 86400.0, 0.0, day))
  {
    printf("  unknown duration: not read as no duration\n");
    failures++;
  }
  /* A negative number of origins is an error */
  cases++;
  double res = temporal_occurrences_rows(-1.0, 86400.0, 0.0, day);
  if (res != DBL_MAX || errors != 1)
  {
    printf("  negative origins: %g, %d error(s)\n", res, errors);
    failures++;
  }
  errors = 0;
  /* A mean that is not finite is an error */
  cases++;
  res = temporal_occurrences_rows(365.0, NAN, 0.0, day);
  if (res != DBL_MAX || errors != 1)
  {
    printf("  length not finite: %g, %d error(s)\n", res, errors);
    failures++;
  }
  errors = 0;
  meos_free(day);

  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
