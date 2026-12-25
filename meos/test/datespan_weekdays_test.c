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
 * @brief Test of the dates of a date span falling on given days of the week
 * @details The expected dates are those PostgreSQL answers for the same span
 * and mask, the dates of `generate_series` whose `extract(isodow ...)` is a
 * bit of the mask. Over the 128 masks and a year, the number of dates of a
 * mask is the sum of the numbers of dates of its days.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>

/* A handler of a host: it counts the errors */
static int errors = 0;
static void
host_handler(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

static int failures = 0, cases = 0;

/* Expected is the output of the date set, "{}" when no date falls on the
 * days, or NULL when the arguments raise an error */
static void
check(const char *span, int weekdays, const char *expected)
{
  cases++;
  Span *s = datespan_in(span);
  Set *res = datespan_weekdays(s, weekdays);
  size_t size;
  char *out = res ? set_out(res, 15, &size) : NULL;
  bool ok;
  if (! expected)
    ok = ! res && errors == 1 && meos_errno() != 0;
  else if (strcmp(expected, "{}") == 0)
    ok = ! res && errors == 0;
  else
    ok = res && errors == 0 && strcmp(out, expected) == 0;
  if (! ok)
  {
    printf("  datespan_weekdays(%s, %d): %s, %d error(s)\n  expected %s\n",
      span, weekdays, out ? out : "NULL", errors,
      expected ? expected : "an error");
    failures++;
  }
  meos_free(s); meos_free(res); meos_free(out);
  errors = 0;
  meos_errno_reset();
}

/* The number of dates of a mask over a span, 0 when there is none */
static int
count(const Span *s, int weekdays)
{
  Set *res = datespan_weekdays(s, weekdays);
  int result = res ? set_num_values(res) : 0;
  meos_free(res);
  return result;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(host_handler);

  /* Monday to Friday and the weekend across a year */
  check("[2026-12-24, 2027-01-06)", 31,
    "{2026-12-24, 2026-12-25, 2026-12-28, 2026-12-29, 2026-12-30, "
    "2026-12-31, 2027-01-01, 2027-01-04, 2027-01-05}");
  check("[2026-12-24, 2027-01-06)", 96,
    "{2026-12-26, 2026-12-27, 2027-01-02, 2027-01-03}");
  /* Mondays across the leap day of 2024 */
  check("[2024-02-26, 2024-03-05)", 1, "{2024-02-26, 2024-03-04}");
  /* Sundays before the epoch of the dates, held as negative numbers */
  check("[1999-12-06, 1999-12-31)", 64,
    "{1999-12-12, 1999-12-19, 1999-12-26}");
  /* Every day across the spring change of daylight saving in Europe: the
   * dates carry no time zone */
  check("[2026-03-27, 2026-04-01)", 127,
    "{2026-03-27, 2026-03-28, 2026-03-29, 2026-03-30, 2026-03-31}");
  /* An inclusive upper bound is canonicalized */
  check("[2026-03-27, 2026-03-31]", 127,
    "{2026-03-27, 2026-03-28, 2026-03-29, 2026-03-30, 2026-03-31}");
  /* No date: an empty mask, and a span shorter than a week missing the day */
  check("[2026-01-01, 2026-02-01)", 0, "{}");
  check("[2026-07-13, 2026-07-15)", 4, "{}");
  /* A mask beyond the seven days */
  check("[2026-01-01, 2026-02-01)", 128, NULL);
  check("[2026-01-01, 2026-02-01)", -1, NULL);

  /* Over a year, the number of dates of every mask is the sum of the numbers
   * of dates of its days, and the seven days hold every date once */
  Span *year = datespan_in("[2026-01-01, 2027-01-01)");
  int single[7], total = 0;
  for (int day = 0; day < 7; day++)
  {
    single[day] = count(year, 1 << day);
    total += single[day];
  }
  cases++;
  if (total != 365 || count(year, 127) != 365)
  {
    printf("  the seven days hold %d dates of 365\n", total);
    failures++;
  }
  for (int mask = 0; mask < 128; mask++)
  {
    int sum = 0;
    for (int day = 0; day < 7; day++)
      if (mask & (1 << day))
        sum += single[day];
    cases++;
    if (count(year, mask) != sum)
    {
      printf("  mask %d: %d dates, expected %d\n", mask, count(year, mask),
        sum);
      failures++;
    }
  }
  meos_free(year);

  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
