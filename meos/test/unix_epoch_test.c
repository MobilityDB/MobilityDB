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
 * @brief A program that tests the conversion of a timestamptz and of a
 * timestamp to and from the microseconds from the Unix epoch, of a timestamptz
 * to and from the milliseconds from it, of a date to and
 * from the days from it, of an interval to and from its months, days and
 * microseconds, and of a time with time zone to and from its microseconds from
 * midnight and its offset east of UTC
 * @details Each count is the one Python's datetime computes for the same
 * instant: a year start clear of the PostgreSQL epoch, the Unix epoch, the
 * microsecond before the Unix epoch, and an instant with a fraction of a
 * second written in two zones, each
 * with its round trip. An infinite timestamp, a count outside the range of
 * timestamps and the last timestamp of the range, whose count exceeds a 64-bit
 * integer, report #MEOS_ERR_DATETIME_OUT_OF_RANGE. The Unix seconds of the
 * Mapbox Vector Tile encoding round towards negative infinity, so the instant
 * half a second before the PostgreSQL epoch has the second before it.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o unix_epoch_test unix_epoch_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <pg_time.h>
#include <meos_geo.h>
#include <pg_timestamp.h>

static int failures;

/* Verify the error the last operation left, then clear it */
static void
check_error(const char *what, int expected)
{
  int err = meos_errno();
  printf("%s: error %d\n", what, err);
  if (err != expected)
  {
    printf("  expected error %d\n", expected);
    failures++;
  }
  meos_errno_reset();
}

/* Verify the count of a timestamp and its round trip */
static void
check_count(const char *text, int64 expected)
{
  TimestampTz t = timestamptz_in(text, -1);
  int64 us = timestamptz_to_unix_us(t);
  TimestampTz back = unix_us_to_timestamptz(us);
  printf("%s: %lld\n", text, (long long) us);
  if (us != expected || back != t || meos_errno() != 0)
  {
    printf("  expected %lld and the same timestamp back\n",
      (long long) expected);
    failures++;
  }
  meos_errno_reset();
}

/* Verify the count of a timestamp without time zone and its round trip, as
 * #check_count does for a timestamptz */
static void
check_count_ts(const char *text, int64 expected)
{
  Timestamp t = timestamp_in(text, -1);
  int64 us = timestamp_to_unix_us(t);
  Timestamp back = unix_us_to_timestamp(us);
  printf("timestamp %s: %lld\n", text, (long long) us);
  if (us != expected || back != t || meos_errno() != 0)
  {
    printf("  expected %lld and the same timestamp back\n",
      (long long) expected);
    failures++;
  }
  meos_errno_reset();
}

/* Verify the milliseconds from the Unix epoch of a timestamptz and its round
 * trip, as #check_count does for its microseconds, the round trip giving back
 * the timestamptz back_text names, the microseconds below a millisecond
 * dropped toward the past */
static void
check_count_ms(const char *text, int64 expected, const char *back_text)
{
  TimestampTz t = timestamptz_in(text, -1);
  int64 ms = timestamptz_to_unix_ms(t);
  TimestampTz back = unix_ms_to_timestamptz(ms);
  printf("ms %s: %lld\n", text, (long long) ms);
  if (ms != expected || back != timestamptz_in(back_text, -1) ||
      meos_errno() != 0)
  {
    printf("  expected %lld and %s back\n", (long long) expected, back_text);
    failures++;
  }
  meos_errno_reset();
}

/* Verify the days from the Unix epoch of a date and its round trip, as
 * #check_count does for a timestamptz */
static void
check_days(const char *text, int32 expected)
{
  DateADT d = date_in(text);
  int32 days = date_to_unix_days(d);
  DateADT back = unix_days_to_date(days);
  printf("date %s: %d\n", text, days);
  if (days != expected || back != d || meos_errno() != 0)
  {
    printf("  expected %d and the same date back\n", expected);
    failures++;
  }
  meos_errno_reset();
}

/* Verify the parts of an interval and its round trip, as #check_count does
 * for a timestamptz */
static void
check_interval(const char *text, int32 months, int32 days, int64 us)
{
  Interval *iv = interval_in(text, -1);
  int32 m = 0, d = 0;
  int64 u = 0;
  bool ok = interval_to_parts(iv, &m, &d, &u);
  Interval *back = interval_from_parts(m, d, u);
  printf("interval %s: %d %d %lld\n", text, m, d, (long long) u);
  if (! ok || m != months || d != days || u != us || ! back ||
      interval_cmp(back, iv) != 0 || meos_errno() != 0)
  {
    printf("  expected %d %d %lld and the same interval back\n", months, days,
      (long long) us);
    failures++;
  }
  meos_free(iv); meos_free(back);
  meos_errno_reset();
}

/* Verify the microseconds of a time and its round trip, as #check_count
 * does for a timestamptz */
static void
check_time(const char *text, int64 us)
{
  TimeADT t = time_in(text, -1);
  int64 u = 0;
  bool ok = time_to_parts(t, &u);
  TimeADT back = time_from_parts(u);
  printf("time %s: %lld\n", text, (long long) u);
  if (! ok || u != us || back != t || meos_errno() != 0)
  {
    printf("  expected %lld and the same time back\n", (long long) us);
    failures++;
  }
  meos_errno_reset();
}

/* Verify the parts of a time with time zone and its round trip, as
 * #check_count does for a timestamptz */
static void
check_timetz(const char *text, int64 us, int32 offset)
{
  TimeTzADT *t = timetz_in(text, -1);
  int64 u = 0;
  int32 o = 0;
  bool ok = timetz_to_parts(t, &u, &o);
  TimeTzADT *back = timetz_from_parts(u, o);
  printf("timetz %s: %lld %d\n", text, (long long) u, o);
  if (! ok || u != us || o != offset || ! back || ! timetz_eq(back, t) ||
      meos_errno() != 0)
  {
    printf("  expected %lld %d and the same time back\n", (long long) us,
      offset);
    failures++;
  }
  meos_free(t); meos_free(back);
  meos_errno_reset();
}

int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();
  const int DT = MEOS_ERR_DATETIME_OUT_OF_RANGE;

  check_count("2001-01-01 00:00:00+00", 978307200000000);
  check_count("1970-01-01 00:00:00+00", 0);
  check_count("1969-12-31 23:59:59.999999+00", -1);
  check_count("2025-03-01 08:00:00.123456+00", 1740816000123456);
  check_count("2025-03-01 09:00:00.123456+01", 1740816000123456);

  /* An infinite timestamp has no count, nor a count outside the range */
  timestamptz_to_unix_us(timestamptz_in("infinity", -1));
  check_error("timestamptz_to_unix_us(infinity)", DT);
  timestamptz_to_unix_us(timestamptz_in("-infinity", -1));
  check_error("timestamptz_to_unix_us(-infinity)", DT);
  unix_us_to_timestamptz(INT64_MIN);
  check_error("unix_us_to_timestamptz(INT64_MIN)", DT);
  /* The largest count is a timestamp before the end of the range, while the
   * last timestamp of the range has a count beyond the largest one */
  TimestampTz last = unix_us_to_timestamptz(INT64_MAX);
  check_error("unix_us_to_timestamptz(INT64_MAX)", 0);
  if (timestamptz_to_unix_us(last) != INT64_MAX)
  {
    printf("  expected the count of unix_us_to_timestamptz(INT64_MAX) back\n");
    failures++;
  }
  check_error("timestamptz_to_unix_us(unix_us_to_timestamptz(INT64_MAX))", 0);
  timestamptz_to_unix_us(timestamptz_in("294276-12-31 23:59:59.999999+00", -1));
  check_error("timestamptz_to_unix_us(294276-12-31 23:59:59.999999+00)", DT);

  /* A timestamp without time zone counts as a timestamptz in UTC does */
  check_count_ts("2001-01-01 00:00:00", 978307200000000);
  check_count_ts("1970-01-01 00:00:00", 0);
  check_count_ts("1969-12-31 23:59:59.999999", -1);
  check_count_ts("2025-03-01 08:00:00.123456", 1740816000123456);
  timestamp_to_unix_us(timestamp_in("infinity", -1));
  check_error("timestamp_to_unix_us(infinity)", DT);
  unix_us_to_timestamp(INT64_MIN);
  check_error("unix_us_to_timestamp(INT64_MIN)", DT);

  /* A timestamptz counts its milliseconds from the Unix epoch, the
   * microseconds below a millisecond dropped toward the past */
  check_count_ms("2001-01-01 00:00:00+00", 978307200000,
    "2001-01-01 00:00:00+00");
  check_count_ms("1970-01-01 00:00:00+00", 0, "1970-01-01 00:00:00+00");
  check_count_ms("1969-12-31 23:59:59.999999+00", -1,
    "1969-12-31 23:59:59.999+00");
  check_count_ms("2025-03-01 08:00:00.123456+00", 1740816000123,
    "2025-03-01 08:00:00.123+00");
  check_count_ms("2025-03-01 09:00:00.123456+01", 1740816000123,
    "2025-03-01 08:00:00.123+00");
  /* Every timestamptz of the range has a count, the last ones included,
   * whose microseconds exceed a 64-bit integer */
  check_count_ms("4714-11-24 00:00:00+00 BC", -210866803200000,
    "4714-11-24 00:00:00+00 BC");
  check_count_ms("294276-12-31 23:59:59.999999+00", 9224318015999999,
    "294276-12-31 23:59:59.999+00");
  timestamptz_to_unix_ms(timestamptz_in("infinity", -1));
  check_error("timestamptz_to_unix_ms(infinity)", DT);
  timestamptz_to_unix_ms(timestamptz_in("-infinity", -1));
  check_error("timestamptz_to_unix_ms(-infinity)", DT);
  /* A count outside the range is refused, the largest count included,
   * whose microseconds exceed a 64-bit integer */
  unix_ms_to_timestamptz(-210866803200001);
  check_error("unix_ms_to_timestamptz(-210866803200001)", DT);
  unix_ms_to_timestamptz(9224318016000000);
  check_error("unix_ms_to_timestamptz(9224318016000000)", DT);
  unix_ms_to_timestamptz(INT64_MAX);
  check_error("unix_ms_to_timestamptz(INT64_MAX)", DT);
  unix_ms_to_timestamptz(INT64_MIN);
  check_error("unix_ms_to_timestamptz(INT64_MIN)", DT);
  /* Where the microseconds of a count are a 64-bit integer, the count
   * converts as its microseconds do, and a timestamptz counts the
   * microseconds of its count of microseconds divided toward the past */
  int sweep = 0;
  for (int64 ms = -210866803200000; ms < 9223372036854775;
       ms += 4716618234571)
  {
    TimestampTz t = unix_ms_to_timestamptz(ms);
    TimestampTz t_us = unix_us_to_timestamptz(ms * 1000);
    int64 us = timestamptz_to_unix_us(t + 999);
    int64 floored = us / 1000 - (us % 1000 < 0 ? 1 : 0);
    if (t != t_us || timestamptz_to_unix_ms(t + 999) != floored ||
        meos_errno() != 0)
    {
      printf("  ms %lld: the milliseconds and the microseconds disagree\n",
        (long long) ms);
      failures++;
    }
    meos_errno_reset();
    sweep++;
  }
  printf("ms sweep: %d count(s)\n", sweep);

  /* A date counts its days from the Unix epoch */
  check_days("2001-01-01", 11323);
  check_days("1970-01-01", 0);
  check_days("1969-12-31", -1);
  check_days("2025-03-01", 20148);
  date_to_unix_days(date_in("infinity"));
  check_error("date_to_unix_days(infinity)", DT);
  date_to_unix_days(date_in("-infinity"));
  check_error("date_to_unix_days(-infinity)", DT);
  unix_days_to_date(INT32_MIN);
  check_error("unix_days_to_date(INT32_MIN)", DT);
  unix_days_to_date(INT32_MAX);
  check_error("unix_days_to_date(INT32_MAX)", DT);

  /* An interval holds its months, days and microseconds apart */
  check_interval("1 mon 2 days 03:00:00.5", 1, 2, 10800500000);
  check_interval("-1 year", -12, 0, 0);
  check_interval("36 hours", 0, 0, 129600000000);
  check_interval("1 day", 0, 1, 0);
  check_interval("00:00:00.000001", 0, 0, 1);
  int32 m;
  int64 u;
  Interval *inf = interval_in("infinity", -1);
  interval_to_parts(inf, &m, &m, &u);
  check_error("interval_to_parts(infinity)", DT);
  meos_free(inf);
  interval_from_parts(INT32_MAX, INT32_MAX, INT64_MAX);
  check_error("interval_from_parts(INT32_MAX, INT32_MAX, INT64_MAX)", DT);
  interval_from_parts(INT32_MIN, INT32_MIN, INT64_MIN);
  check_error("interval_from_parts(INT32_MIN, INT32_MIN, INT64_MIN)", DT);

  /* A time is its microseconds from midnight */
  check_time("00:00:00", 0);
  check_time("00:00:00.000001", 1);
  check_time("12:34:56.789012", 45296789012);
  check_time("23:59:59.999999", 86399999999);
  check_time("24:00:00", 86400000000);
  time_from_parts(-1);
  check_error("time_from_parts(-1)", DT);
  time_from_parts(86400000001);
  check_error("time_from_parts(86400000001)", DT);
  time_to_parts(-1, &u);
  check_error("time_to_parts(-1)", DT);

  /* A time with time zone has its offset in seconds east of UTC */
  check_timetz("12:00:00+01", 43200000000, 3600);
  check_timetz("12:00:00-05", 43200000000, -18000);
  check_timetz("23:59:59.999999+15:59", 86399999999, 57540);
  check_timetz("24:00:00+00", 86400000000, 0);
  timetz_from_parts(-1, 0);
  check_error("timetz_from_parts(-1, 0)", DT);
  timetz_from_parts(86400000001, 0);
  check_error("timetz_from_parts(86400000001, 0)", DT);
  timetz_from_parts(0, 57601);
  check_error("timetz_from_parts(0, 57601)", DT);

  /* The Unix seconds of the vector tile encoding */
  STBox *bounds = stbox_in("STBOX X((0,0),(1000,1000))");
  const char *points[] = {"Point(10 10)@1999-12-31 23:59:59.5+00",
    "Point(10 10)@2001-01-01 00:00:00+00"};
  const int64 seconds[] = {946684799, 978307200};
  for (int i = 0; i < 2; i++)
  {
    Temporal *temp = tgeompoint_in(points[i]);
    int64 *timesarr;
    int count;
    GSERIALIZED *gs = tpoint_as_mvtgeom(temp, bounds, 4096, 256, true,
      true, &timesarr, &count);
    printf("tpoint_as_mvtgeom(%s): %lld\n", points[i],
      gs && count == 1 ? (long long) timesarr[0] : -1LL);
    if (! gs || count != 1 || timesarr[0] != seconds[i])
    {
      printf("  expected %lld\n", (long long) seconds[i]);
      failures++;
    }
    if (gs)
    {
      meos_free(gs); meos_free(timesarr);
    }
    meos_free(temp);
  }
  meos_free(bounds);

  meos_finalize();
  printf("%d failure(s)\n", failures);
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
