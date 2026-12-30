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
 * @brief A program that tests the moving minimum and maximum of the temporal
 * floats with linear interpolation against their definition
 * @details The moving minimum over a window w has at an instant t the minimum
 * of the values during [t - w, t], and the moving maximum their maximum. A
 * linear value reaches its extremes over a period at the bounds of the period
 * or at one of its instants, from which the program computes each expected
 * value. It compares #tfloat_wmin_transfn and #tfloat_wmax_transfn with them
 * every hour, for windows shorter and longer than the segments.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o window_extremes_test window_extremes_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

/* Microseconds in an hour */
#define USECS_HOUR INT64_C(3600000000)

/* Hours and values of the instants of a sequence */
typedef struct
{
  int count;
  int hours[5];
  double values[5];
} Sample;

/* Value of a sample at a number of hours, which is within its extent */
static double
sample_value(const Sample *s, double hour)
{
  for (int i = 1; i < s->count; i++)
    if (hour <= s->hours[i])
      return s->values[i - 1] + (s->values[i] - s->values[i - 1]) *
        (hour - s->hours[i - 1]) / (s->hours[i] - s->hours[i - 1]);
  return s->values[s->count - 1];
}

/* Extreme of a sample over a period in hours, which intersects its extent */
static double
sample_extreme(const Sample *s, double lower, double upper, bool min)
{
  if (lower < s->hours[0])
    lower = s->hours[0];
  if (upper > s->hours[s->count - 1])
    upper = s->hours[s->count - 1];
  double result = sample_value(s, lower), value = sample_value(s, upper);
  result = min ? fmin(result, value) : fmax(result, value);
  for (int i = 0; i < s->count; i++)
    if (s->hours[i] >= lower && s->hours[i] <= upper)
      result = min ? fmin(result, s->values[i]) : fmax(result, s->values[i]);
  return result;
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");

  static const Sample samples[] = {
    /* A minimum, a maximum, and both */
    { 3, {0, 24, 216}, {5, 1, 10} },
    { 3, {0, 24, 216}, {5, 10, 1} },
    { 4, {0, 10, 30, 70}, {3, 8, 0, 6} },
    /* A constant segment after an extreme */
    { 5, {0, 12, 36, 60, 84}, {4, 1, 1, 7, 7} },
    /* Extremes within one window */
    { 5, {0, 1, 2, 3, 4}, {2, 9, 1, 8, 3} },
    /* Increasing and decreasing */
    { 3, {0, 5, 50}, {1, 2, 30} },
    { 3, {0, 5, 50}, {30, 2, 1} } };
  static const int windows[] = { 1, 6, 24, 100, 300 };
  int nsamples = sizeof(samples) / sizeof(samples[0]);
  int nwindows = sizeof(windows) / sizeof(windows[0]);

  int tested = 0, failed = 0;
  for (int i = 0; i < nsamples; i++)
  {
    const Sample *s = &samples[i];
    char in[256];
    int len = snprintf(in, sizeof(in), "[");
    for (int j = 0; j < s->count; j++)
      len += snprintf(in + len, sizeof(in) - len, "%s%g@2001-01-%02d %02d:00",
        j ? ", " : "", s->values[j], 1 + s->hours[j] / 24, s->hours[j] % 24);
    snprintf(in + len, sizeof(in) - len, "]");
    Temporal *temp = tfloat_in(in);
    TimestampTz start = temporal_start_timestamptz(temp);
    for (int j = 0; j < nwindows; j++)
    {
      char win[32];
      snprintf(win, sizeof(win), "%d hours", windows[j]);
      Interval *interv = interval_in(win, -1);
      for (int min = 0; min < 2; min++)
      {
        SkipList *state = min ? tfloat_wmin_transfn(NULL, temp, interv) :
          tfloat_wmax_transfn(NULL, temp, interv);
        Temporal *result = temporal_tagg_finalfn(state);
        int last = s->hours[s->count - 1] + windows[j];
        for (int hour = 0; hour <= last; hour++)
        {
          double expected = sample_extreme(s, hour - windows[j], hour, min);
          double value = NAN;
          bool found = tfloat_value_at_timestamptz(result,
            start + hour * USECS_HOUR, true, &value);
          tested++;
          if (! found || fabs(value - expected) > 1e-6)
          {
            printf("%s of %s over %s after %d hours: %g instead of %g\n",
              min ? "Minimum" : "Maximum", in, win, hour, value, expected);
            failed++;
          }
        }
        free(result);
      }
      free(interv);
    }
    free(temp);
  }

  /* A month after the end of a segment comes before a month after its start:
   * the start value is the extreme until the window of the start ends */
  static const char *const values[][2] = {
    { "[1@2001-01-30 23:00, 2@2001-01-31 01:00]",
      "[1@2001-01-30 23:00, 1@2001-02-28 23:00]" },
    { "(1@2001-01-30, 2@2001-01-31]", "(1@2001-01-30, 1@2001-02-28)" },
    { "[5@2001-01-29, 1@2001-01-30 23:00, 2@2001-01-31 01:00]",
      "[5@2001-01-29, 1@2001-01-30 23:00, 1@2001-02-28 23:00]" } };
  Interval *month = interval_in("1 month", -1);
  for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
  {
    Temporal *temp = tfloat_in(values[i][0]);
    Temporal *expected = tfloat_in(values[i][1]);
    Temporal *result = temporal_tagg_finalfn(
      tfloat_wmin_transfn(NULL, temp, month));
    tested++;
    if (! result || ! temporal_eq(result, expected))
    {
      printf("Minimum of %s over 1 month: not %s\n", values[i][0],
        values[i][1]);
      failed++;
    }
    free(temp); free(expected); free(result);
  }
  free(month);

  printf("%d of %d values failed\n", failed, tested);

  meos_finalize();
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
