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
 * @brief Test the bin and the tile that contain a value
 * @details A program that tests the functions answering the SQL functions
 * `getBin`, `getValueTile`, `getTBoxTimeTile` and `getValueTimeTile`, under
 * the noexit error handler.
 *
 * The bin of a value is the half-open span of the size of the bins starting
 * at the initial value of the bin, which the `<type>_get_bin` functions
 * return. The tile of a value and a timestamp is the box whose value span and
 * period are the bins of the value and of the timestamp.
 *
 * The program verifies the answers that the SQL functions give for the same
 * arguments, that each bin starts at the initial value of the bin and has the
 * size of the bins, that each tile is made of the bins of its value and its
 * timestamp, and that a size that is not positive, a missing duration and a
 * bin outside the range of the type are reported by setting #meos_errno.
 *
 * The program also verifies that `tbox_time_tiles`, which answers the SQL
 * function `timeTiles(tbox, ...)`, gives for a box of any number type the
 * time tiles of the function of its value type.
 *
 * The functions tiling and boxing by value and time together take both
 * sizes, so a value size of 0 and a missing duration are refused by them, as
 * `tbox_get_value_time_tile` refuses them.
 *
 * The program also tests the functions answering the SQL function `bins`. The
 * bins of a span are the bins that intersect the span, and the bins of a span
 * set are those bins restricted to the span set. A size that is not positive
 * and a span of another type are refused by these functions.
 *
 * The program also splits a temporal integer, big integer and float into value
 * bins, over a sequence of several bins and a sequence set, and releases what
 * the splits return, so that a leak in a split shows under valgrind.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o bin_tile_test bin_tile_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

static int failures = 0;

/* Report a check and count it when it fails */
static void
check(const char *what, bool ok)
{
  printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
  if (! ok)
    failures++;
  meos_errno_reset();
}

/* A span that must equal the span of a text */
static void
check_span(const char *what, Span *s, Span *expected)
{
  check(what, s && expected && span_eq(s, expected));
  meos_free(s); meos_free(expected);
}

/* A box that must equal the box of a text */
static void
check_box(const char *what, TBox *box, const char *expected)
{
  TBox *exp = tbox_in(expected);
  check(what, box && exp && tbox_eq(box, exp));
  meos_free(box); meos_free(exp);
}

/* An array of boxes that must equal the boxes of the texts */
static void
check_boxes(const char *what, TBox *boxes, int count, const char **expected,
  int nexpected)
{
  bool ok = boxes && count == nexpected;
  for (int i = 0; ok && i < count; i++)
  {
    TBox *exp = tbox_in(expected[i]);
    ok = exp && tbox_eq(&boxes[i], exp);
    meos_free(exp);
  }
  check(what, ok);
  meos_free(boxes);
}

/* Two arrays of boxes that must be equal */
static void
check_same_boxes(const char *what, TBox *boxes1, int count1, TBox *boxes2,
  int count2)
{
  bool ok = boxes1 && boxes2 && count1 == count2;
  for (int i = 0; ok && i < count1; i++)
    ok = tbox_eq(&boxes1[i], &boxes2[i]);
  check(what, ok);
  meos_free(boxes1); meos_free(boxes2);
}

/* An array of bins that must equal the spans of the texts */
static void
check_bins(const char *what, Span *bins, const int *count,
  Span *(*in)(const char *), const char **expected, int nexp)
{
  /* The count is read once the call that sets it has returned */
  bool ok = bins && *count == nexp;
  for (int i = 0; ok && i < nexp; i++)
  {
    Span *exp = in(expected[i]);
    ok = exp && span_eq(&bins[i], exp);
    meos_free(exp);
  }
  check(what, ok);
  meos_free(bins);
}

/* The fragments of a split and their bins, which the caller owns, freed as
 * #check_bins frees the bins it reads */
static void
free_frags(Temporal **frags, int count, void *bins)
{
  for (int i = 0; frags && i < count; i++)
    meos_free(frags[i]);
  meos_free(frags);
  meos_free(bins);
}

/* A call that must be refused with a given error */
static void
check_refused(const char *what, const void *result, int err)
{
  check(what, result == NULL && meos_errno() == err);
}

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* The bins of the SQL function bins, from 025_temporal_tile.sql */
  int count;
  Span *s = intspan_in("[15, 25]");
  const char *intbins[] = {"[14, 16)", "[16, 18)", "[18, 20)", "[20, 22)",
    "[22, 24)", "[24, 26)"};
  check_bins("intspan_bins([15, 25], 2, 0)",
    intspan_bins(s, 2, 0, true, &count), &count, intspan_in, intbins, 6);
  meos_free(s);
  s = bigintspan_in("[5000000000, 5000000010]");
  const char *bigintbins[] = {"[4999999997, 5000000001)",
    "[5000000001, 5000000005)", "[5000000005, 5000000009)",
    "[5000000009, 5000000013)"};
  check_bins("bigintspan_bins([5000000000, 5000000010], 4, 5000000001)",
    bigintspan_bins(s, 4, 5000000001, true, &count), &count, bigintspan_in,
    bigintbins, 4);
  meos_free(s);
  s = floatspan_in("(1, 10)");
  const char *floatbins[] = {"[-1, 1.5)", "[1.5, 4)", "[4, 6.5)", "[6.5, 9)",
    "[9, 11.5)"};
  check_bins("floatspan_bins((1, 10), 2.5, 1.5)",
    floatspan_bins(s, 2.5, 1.5, true, &count), &count, floatspan_in,
    floatbins, 5);
  meos_free(s);
  Interval *binsize = interval_in("1 week", -1);
  text *utc = cstring_to_text("UTC");
  s = datespan_in("[2001-01-01, 2001-01-10]");
  const char *datebins[] = {"[2001-01-01, 2001-01-08)",
    "[2001-01-08, 2001-01-15)"};
  check_bins("datespan_bins([2001-01-01, 2001-01-10], 1 week, 2001-01-01)",
    datespan_bins(s, binsize, date_in("2001-01-01"), true, &count), &count,
    datespan_in, datebins, 2);
  meos_free(s);
  s = tstzspan_in("[2001-01-01, 2001-01-10]");
  const char *tstzbins[] = {"[2001-01-01, 2001-01-08)",
    "[2001-01-08, 2001-01-15)"};
  check_bins("tstzspan_bins([2001-01-01, 2001-01-10], 1 week, 2001-01-01)",
    tstzspan_bins(s, binsize, timestamptz_in("2001-01-01", -1), true, utc,
      &count), &count, tstzspan_in, tstzbins, 2);
  meos_free(s);

  /* The bins of the calendar, whose origin is the default one: the upper
   * border on a bound, inclusive, exclusive and left out of the grid */
  Interval *bmonth = interval_in("1 month", -1);
  Interval *bday = interval_in("1 day", -1);
  text *brussels = cstring_to_text("Europe/Brussels");
  text *kwajalein = cstring_to_text("Pacific/Kwajalein");
  const DateADT nodate = date_in("-infinity");
  const TimestampTz notime = timestamptz_in("-infinity", -1);
  s = datespan_in("[2026-01-31, 2026-03-01]");
  const char *monthbins[] = {"[2026-01-01, 2026-02-01)",
    "[2026-02-01, 2026-03-01)", "[2026-03-01, 2026-04-01)"};
  check_bins("datespan_bins([2026-01-31, 2026-03-01], 1 month)",
    datespan_bins(s, bmonth, nodate, true, &count), &count, datespan_in,
    monthbins, 3);
  check_bins("datespan_bins([2026-01-31, 2026-03-01], 1 month), no border",
    datespan_bins(s, bmonth, nodate, false, &count), &count, datespan_in,
    monthbins, 2);
  meos_free(s);
  const char *brusselsbins[] = {"[2026-06-01 00:00+02, 2026-07-01 00:00+02)",
    "[2026-07-01 00:00+02, 2026-08-01 00:00+02)",
    "[2026-08-01 00:00+02, 2026-09-01 00:00+02)"};
  s = tstzspan_in("[2026-06-15 00:00+02, 2026-08-01 00:00+02]");
  check_bins("tstzspan_bins, months of a zone",
    tstzspan_bins(s, bmonth, notime, true, brussels, &count), &count,
    tstzspan_in, brusselsbins, 3);
  check_bins("tstzspan_bins, months of a zone, no border",
    tstzspan_bins(s, bmonth, notime, false, brussels, &count), &count,
    tstzspan_in, brusselsbins, 2);
  meos_free(s);
  s = tstzspan_in("[2026-06-15 00:00+02, 2026-08-01 00:00+02)");
  check_bins("tstzspan_bins, months of a zone, exclusive bound",
    tstzspan_bins(s, bmonth, notime, true, brussels, &count), &count,
    tstzspan_in, brusselsbins, 2);
  meos_free(s);
  s = tstzspan_in("[2026-08-01 00:00+02, 2026-08-01 00:00+02]");
  check_bins("tstzspan_bins, months of a zone, an instant, no border",
    tstzspan_bins(s, bmonth, notime, false, brussels, &count), &count,
    tstzspan_in, &brusselsbins[2], 1);
  meos_free(s);
  /* The zone skips 1993-08-21, whose bin is not returned */
  s = tstzspan_in("[1993-08-20 12:00-12, 1993-08-22 12:00+12]");
  const char *skipbins[] = {"[1993-08-20 00:00-12, 1993-08-22 00:00+12)",
    "[1993-08-22 00:00+12, 1993-08-23 00:00+12)"};
  check_bins("tstzspan_bins, a day that the zone skips",
    tstzspan_bins(s, bday, notime, true, kwajalein, &count), &count,
    tstzspan_in, skipbins, 2);
  meos_free(s);
  SpanSet *gapss = tstzspanset_in("{[2026-06-15 00:00+02, "
    "2026-06-20 00:00+02], [2026-08-10 00:00+02, 2026-08-12 00:00+02]}");
  const char *gapbins[] = {"[2026-06-15 00:00+02, 2026-06-20 00:00+02]",
    "[2026-08-10 00:00+02, 2026-08-12 00:00+02]"};
  check_bins("tstzspanset_bins, months of a zone",
    tstzspanset_bins(gapss, bmonth, notime, true, brussels, &count), &count,
    tstzspan_in, gapbins, 2);
  check_refused("tstzspanset_bins, no zone",
    tstzspanset_bins(gapss, bmonth, notime, true, NULL, &count),
    MEOS_ERR_INVALID_ARG);
  meos_free(gapss);
  meos_free(bmonth); meos_free(bday); meos_free(brussels);
  meos_free(kwajalein);

  SpanSet *ss = intspanset_in("{[1, 10]}");
  const char *intssbins[] = {"[1, 2)", "[2, 4)", "[4, 6)", "[6, 8)",
    "[8, 10)", "[10, 11)"};
  check_bins("intspanset_bins({[1, 10]}, 2, 0)",
    intspanset_bins(ss, 2, 0, true, &count), &count, intspan_in, intssbins, 6);
  meos_free(ss);
  ss = bigintspanset_in("{[1, 10]}");
  const char *bigintssbins[] = {"[1, 3)", "[3, 5)", "[5, 7)", "[7, 9)",
    "[9, 11)"};
  check_bins("bigintspanset_bins({[1, 10]}, 2, 1)",
    bigintspanset_bins(ss, 2, 1, true, &count), &count, bigintspan_in,
    bigintssbins, 5);
  meos_free(ss);
  ss = floatspanset_in("{(1, 10)}");
  const char *floatssbins[] = {"(1, 1.5)", "[1.5, 4)", "[4, 6.5)", "[6.5, 9)",
    "[9, 10)"};
  check_bins("floatspanset_bins({(1, 10)}, 2.5, 1.5)",
    floatspanset_bins(ss, 2.5, 1.5, true, &count), &count, floatspan_in,
    floatssbins, 5);
  meos_free(ss);
  ss = datespanset_in("{[2001-01-01, 2001-01-10]}");
  const char *datessbins[] = {"[2001-01-01, 2001-01-08)",
    "[2001-01-08, 2001-01-11)"};
  check_bins("datespanset_bins({[2001-01-01, 2001-01-10]}, 1 week, "
    "2020-06-15)", datespanset_bins(ss, binsize, date_in("2020-06-15"), true,
    &count), &count, datespan_in, datessbins, 2);
  meos_free(ss);
  ss = tstzspanset_in("{[2001-01-01, 2001-01-10]}");
  const char *tstzssbins[] = {"[2001-01-01, 2001-01-08)",
    "[2001-01-08, 2001-01-10]"};
  check_bins("tstzspanset_bins({[2001-01-01, 2001-01-10]}, 1 week, "
    "2001-01-01)", tstzspanset_bins(ss, binsize,
    timestamptz_in("2001-01-01", -1), true, utc, &count), &count, tstzspan_in,
    tstzssbins, 2);
  meos_free(ss);
  meos_free(binsize);

  /* The answers of the SQL functions, from 025_temporal_tile.sql */
  check_span("intspan_get_bin(3, 2, 0)", intspan_get_bin(3, 2, 0),
    intspan_in("[2, 4)"));
  check_span("intspan_get_bin(3, 2, 1)", intspan_get_bin(3, 2, 1),
    intspan_in("[3, 5)"));
  check_span("intspan_get_bin(-3, 2, -2)", intspan_get_bin(-3, 2, -2),
    intspan_in("[-4, -2)"));
  check_span("bigintspan_get_bin(3, 2, 1)", bigintspan_get_bin(3, 2, 1),
    bigintspan_in("[3, 5)"));
  check_span("floatspan_get_bin(3.5, 2.5, 1.5)",
    floatspan_get_bin(3.5, 2.5, 1.5), floatspan_in("[1.5, 4)"));
  check_span("floatspan_get_bin(-3.5, 2, -2)", floatspan_get_bin(-3.5, 2, -2),
    floatspan_in("[-4, -2)"));

  Interval *week = interval_in("1 week", -1);
  Interval *hour = interval_in("1 hour", -1);
  check_span("datespan_get_bin(2001-01-01, 1 week, 2001-01-01)",
    datespan_get_bin(date_in("2001-01-01"), week, date_in("2001-01-01")),
    datespan_in("[2001-01-01, 2001-01-08)"));
  check_span("tstzspan_get_bin(2001-01-01 10:20, 1 hour, 2001-01-01)",
    tstzspan_get_bin(timestamptz_in("2001-01-01 10:20:00", -1), hour,
      timestamptz_in("2001-01-01", -1), utc),
    tstzspan_in("[2001-01-01 10:00:00, 2001-01-01 11:00:00)"));

  /* The bins of the calendar: the width, the origin, the zone, the timestamp
   * and the bin. The origin -infinity is the default one of the width */
  const char *calbins[][5] = {
    {"1 month", "-infinity", "UTC", "2026-06-30 22:30+00",
      "[2026-06-01 00:00+00, 2026-07-01 00:00+00)"},
    {"1 month", "-infinity", "Europe/Brussels", "2026-06-30 22:30+00",
      "[2026-07-01 00:00+02, 2026-08-01 00:00+02)"},
    {"3 months", "-infinity", "UTC", "1999-09-30 23:59:59.999999+00",
      "[1999-07-01 00:00+00, 1999-10-01 00:00+00)"},
    {"1 year", "-infinity", "UTC", "2024-02-29 12:00+00",
      "[2024-01-01 00:00+00, 2025-01-01 00:00+00)"},
    {"1 month", "2026-01-31 00:00+00", "UTC", "2026-02-10 00:00+00",
      "[2026-01-31 00:00+00, 2026-02-28 00:00+00)"},
    {"1 month", "2026-01-31 00:00+00", "UTC", "2026-03-10 00:00+00",
      "[2026-02-28 00:00+00, 2026-03-31 00:00+00)"},
    {"1 week", "-infinity", "UTC", "2026-07-01 12:00+00",
      "[2026-06-29 00:00+00, 2026-07-06 00:00+00)"},
    {"1 day", "-infinity", "Europe/Brussels", "2026-07-01 12:00+02",
      "[2026-07-01 00:00+02, 2026-07-02 00:00+02)"},
    {"24 hours", "-infinity", "Europe/Brussels", "2026-07-01 12:00+02",
      "[2026-07-01 01:00+02, 2026-07-02 01:00+02)"},
    /* A day of 23 hours, and the first of the two hours read as 02:00 */
    {"1 day", "-infinity", "Europe/Brussels", "2026-03-29 12:00+02",
      "[2026-03-29 00:00+01, 2026-03-30 00:00+02)"},
    {"1 hour", "-infinity", "Europe/Brussels", "2026-10-25 02:30+02",
      "[2026-10-25 02:00+02, 2026-10-25 02:00+01)"},
    /* The local time follows the bound of the day while the instant precedes
     * it */
    {"3 months", "2010-10-25 02:30+02", "Europe/Brussels",
      "2054-10-25 02:45+02", "[2054-07-25 02:30+02, 2054-10-25 02:30+01)"},
    /* The zone skips 1993-08-21, whose bin is empty */
    {"1 day", "2001-01-03 02:30+12", "Pacific/Kwajalein",
      "1993-08-22 01:00+12", "[1993-08-20 02:30-12, 1993-08-22 02:30+12)"},
  };
  for (size_t i = 0; i < sizeof(calbins) / sizeof(calbins[0]); i++)
  {
    char what[160];
    snprintf(what, sizeof(what), "tstzspan_get_bin(%s, %s, %s, %s)",
      calbins[i][3], calbins[i][0], calbins[i][1], calbins[i][2]);
    Interval *width = interval_in(calbins[i][0], -1);
    text *zone = cstring_to_text(calbins[i][2]);
    TimestampTz instant = timestamptz_in(calbins[i][3], -1);
    TimestampTz orig = timestamptz_in(calbins[i][1], -1);
    Span *expected = tstzspan_in(calbins[i][4]);
    check("timestamptz_get_bin starts the bin", expected &&
      timestamptz_get_bin(instant, width, orig, zone) ==
        tstzspan_lower(expected));
    check_span(what, tstzspan_get_bin(instant, width, orig, zone), expected);
    meos_free(width); meos_free(zone);
  }
  Interval *month = interval_in("1 month", -1);
  check_span("datespan_get_bin(2026-02-10, 1 month, 2026-01-31)",
    datespan_get_bin(date_in("2026-02-10"), month, date_in("2026-01-31")),
    datespan_in("[2026-01-31, 2026-02-28)"));
  check_span("datespan_get_bin(1999-11-30, 1 month, -infinity)",
    datespan_get_bin(date_in("1999-11-30"), month, date_in("-infinity")),
    datespan_in("[1999-11-01, 1999-12-01)"));
  check_span("datespan_get_bin(2026-07-01, 1 week, -infinity)",
    datespan_get_bin(date_in("2026-07-01"), week, date_in("-infinity")),
    datespan_in("[2026-06-29, 2026-07-06)"));

  /* Each bin starts at the initial value of the bin and has the size of the
   * bins */
  bool ok = true;
  for (int v = -9; v <= 9 && ok; v++)
    for (int size = 1; size <= 4 && ok; size++)
      for (int orig = -2; orig <= 2 && ok; orig++)
      {
        Span *s = intspan_get_bin(v, size, orig);
        int start = int_get_bin(v, size, orig);
        ok = s && intspan_lower(s) == start &&
          intspan_upper(s) == start + size && contains_span_int(s, v);
        meos_free(s);
      }
  check("intspan_get_bin starts at int_get_bin and contains the value", ok);
  ok = true;
  for (double v = -4.75; v <= 4.75 && ok; v += 0.5)
  {
    Span *s = floatspan_get_bin(v, 1.5, 0.25);
    double start = float_get_bin(v, 1.5, 0.25);
    ok = s && floatspan_lower(s) == start && floatspan_upper(s) ==
      start + 1.5 && contains_span_float(s, v);
    meos_free(s);
  }
  check("floatspan_get_bin starts at float_get_bin and contains the value",
    ok);

  /* The tiles, from 025_temporal_tile.sql */
  TimestampTz t = timestamptz_in("2001-01-15", -1);
  TimestampTz torig = timestamptz_in("2001-01-01", -1);
  check_box("tbox_get_value_tile(15.5, 2.5, 1.5)",
    tbox_get_value_tile(15.5, 2.5, 1.5), "TBOXFLOAT X([14, 16.5))");
  check_box("tbox_get_time_tile(2001-01-15, 1 week, 2001-01-01)",
    tbox_get_time_tile(t, week, torig, utc),
    "TBOX T([2001-01-15, 2001-01-22))");
  check_box("tbox_get_value_time_tile(15.5, 2001-01-15, 2.5, 1 week)",
    tbox_get_value_time_tile(15.5, t, 2.5, week, 0.0, torig, utc),
    "TBOXFLOAT XT([15, 17.5),[2001-01-15, 2001-01-22))");

  /* A tile is made of the bins of its value and its timestamp */
  TBox *tile = tbox_get_value_time_tile(7.25, t, 2.5, hour, 1.5, torig, utc);
  Span *xspan = tile ? tbox_to_floatspan(tile) : NULL;
  Span *tspan = tile ? tbox_to_tstzspan(tile) : NULL;
  Span *xbin = floatspan_get_bin(7.25, 2.5, 1.5);
  Span *tbin = tstzspan_get_bin(t, hour, torig, utc);
  check("tbox_get_value_time_tile is made of the bins",
    xspan && tspan && xbin && tbin && span_eq(xspan, xbin) &&
    span_eq(tspan, tbin));
  meos_free(tile); meos_free(xspan); meos_free(tspan); meos_free(xbin); meos_free(tbin);

  /* The time tiles of a box of any number type, the float and time ones
   * from 025_temporal_tile.sql */
  Interval *day = interval_in("1 day", -1);
  TimestampTz sep1 = timestamptz_in("2001-09-01", -1);
  TBox *intbox = tbox_in("TBOXINT XT([1, 5],[2001-09-01, 2001-09-03])");
  TBox *bigintbox = tbox_in("TBOXBIGINT XT([1, 5],[2001-09-01, 2001-09-03])");
  TBox *floatbox = tbox_in("TBOXFLOAT XT([1, 5],[2001-09-01, 2001-09-03])");
  TBox *timebox = tbox_in("TBOX T([2001-01-15, 2001-01-25])");
  int count1, count2;
  const char *float_tiles[] = {
    "TBOXFLOAT XT([1, 5],[2001-09-01, 2001-09-02))",
    "TBOXFLOAT XT([1, 5],[2001-09-02, 2001-09-03))",
    "TBOXFLOAT XT([1, 5],[2001-09-03, 2001-09-04))"};
  TBox *boxes = tbox_time_tiles(floatbox, day, sep1, true, utc, &count1);
  check_boxes("tbox_time_tiles(TBOXFLOAT, 1 day, 2001-09-01, true)", boxes,
    count1, float_tiles, 3);
  boxes = tbox_time_tiles(floatbox, day, sep1, false, utc, &count1);
  check_boxes("tbox_time_tiles(TBOXFLOAT, 1 day, 2001-09-01, false)", boxes,
    count1, float_tiles, 2);
  const char *int_tiles[] = {
    "TBOXINT XT([1, 6),[2001-09-01, 2001-09-02))",
    "TBOXINT XT([1, 6),[2001-09-02, 2001-09-03))",
    "TBOXINT XT([1, 6),[2001-09-03, 2001-09-04))"};
  boxes = tbox_time_tiles(intbox, day, sep1, true, utc, &count1);
  check_boxes("tbox_time_tiles(TBOXINT, 1 day, 2001-09-01, true)", boxes,
    count1, int_tiles, 3);
  const char *bigint_tiles[] = {
    "TBOXBIGINT XT([1, 6),[2001-09-01, 2001-09-02))",
    "TBOXBIGINT XT([1, 6),[2001-09-02, 2001-09-03))",
    "TBOXBIGINT XT([1, 6),[2001-09-03, 2001-09-04))"};
  boxes = tbox_time_tiles(bigintbox, day, sep1, true, utc, &count1);
  check_boxes("tbox_time_tiles(TBOXBIGINT, 1 day, 2001-09-01, true)", boxes,
    count1, bigint_tiles, 3);
  const char *time_tiles[] = {
    "TBOX T([2001-01-15, 2001-01-22))", "TBOX T([2001-01-22, 2001-01-29))"};
  boxes = tbox_time_tiles(timebox, week, torig, true, utc, &count1);
  check_boxes("tbox_time_tiles(TBOX T, 1 week, 2001-01-01, true)", boxes,
    count1, time_tiles, 2);

  /* The time tiles of a box are those of the function of its value type */
  TBox *boxes1 = tbox_time_tiles(intbox, hour, sep1, true, utc, &count1);
  TBox *boxes2 = tintbox_time_tiles(intbox, hour, sep1, true, utc, &count2);
  check_same_boxes("tbox_time_tiles is tintbox_time_tiles", boxes1, count1,
    boxes2, count2);
  boxes1 = tbox_time_tiles(bigintbox, hour, sep1, false, utc, &count1);
  boxes2 = tbigintbox_time_tiles(bigintbox, hour, sep1, false, utc, &count2);
  check_same_boxes("tbox_time_tiles is tbigintbox_time_tiles", boxes1, count1,
    boxes2, count2);
  boxes1 = tbox_time_tiles(floatbox, hour, sep1, true, utc, &count1);
  boxes2 = tfloatbox_time_tiles(floatbox, hour, sep1, true, utc, &count2);
  check_same_boxes("tbox_time_tiles is tfloatbox_time_tiles", boxes1, count1,
    boxes2, count2);

  /* A size that is not positive and a missing duration are refused */
  Interval *zero = interval_in("0 seconds", -1);
  check_refused("intspan_get_bin, size 0", intspan_get_bin(3, 0, 0),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("bigintspan_get_bin, negative size",
    bigintspan_get_bin(3, -2, 0), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("floatspan_get_bin, negative size",
    floatspan_get_bin(3.5, -2.5, 0), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tstzspan_get_bin, duration 0",
    tstzspan_get_bin(t, zero, torig, utc), MEOS_ERR_INVALID_ARG_VALUE);
  Interval *mixed = interval_in("1 month 2 days", -1);
  check_refused("tstzspan_get_bin, months with days",
    tstzspan_get_bin(t, mixed, torig, utc), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("datespan_get_bin, months with days",
    datespan_get_bin(date_in("2001-01-01"), mixed, date_in("2001-01-01")),
    MEOS_ERR_INVALID_ARG_VALUE);
  /* The microseconds of the first width are 2^64 and the ones of the second
   * exceed 2^63 */
  Interval *huge = interval_in("213503982 days 08:01:49.551616", -1);
  check_refused("tstzspan_get_bin, width beyond the integers of 64 bits",
    tstzspan_get_bin(t, huge, torig, utc), MEOS_ERR_VALUE_OUT_OF_RANGE);
  check_refused("tbox_get_time_tile, width beyond the integers of 64 bits",
    tbox_get_time_tile(t, huge, torig, utc), MEOS_ERR_VALUE_OUT_OF_RANGE);
  meos_free(huge);
  huge = interval_in("106751992 days", -1);
  check_refused("datespan_get_bin, width beyond the integers of 64 bits",
    datespan_get_bin(date_in("2001-01-01"), huge, date_in("2001-01-01")),
    MEOS_ERR_VALUE_OUT_OF_RANGE);
  meos_free(huge);
  /* The last month of the timestamps has a start and no end */
  TimestampTz lastt = timestamptz_in("294276-12-15 00:00+00", -1);
  check("timestamptz_get_bin, last month of the timestamps",
    timestamptz_get_bin(lastt, month, torig, utc) ==
      timestamptz_in("294276-12-01 00:00+00", -1));
  check("tstzspan_get_bin, last month of the timestamps",
    tstzspan_get_bin(lastt, month, torig, utc) == NULL && meos_errno() != 0);
  Interval *negative = interval_in("-1 month", -1);
  check_refused("tstzspan_get_bin, negative months",
    tstzspan_get_bin(t, negative, torig, utc), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tstzspan_get_bin, no zone",
    tstzspan_get_bin(t, month, torig, NULL), MEOS_ERR_INVALID_ARG);
  text *nozone = cstring_to_text("Nowhere/Land");
  check("tstzspan_get_bin, unknown zone",
    tstzspan_get_bin(t, month, torig, nozone) == NULL && meos_errno() != 0);
  meos_free(mixed); meos_free(negative); meos_free(nozone);
  meos_free(month);
  check_refused("datespan_get_bin, no duration",
    datespan_get_bin(date_in("2001-01-01"), NULL, date_in("2001-01-01")),
    MEOS_ERR_INVALID_ARG);
  check_refused("tbox_get_value_tile, size 0",
    tbox_get_value_tile(15.5, 0.0, 0.0), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbox_get_value_time_tile, negative size",
    tbox_get_value_time_tile(15.5, t, -2.5, week, 0.0, torig, utc),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbox_get_time_tile, no duration",
    tbox_get_time_tile(t, NULL, torig, utc), MEOS_ERR_INVALID_ARG);
  check_refused("tbox_time_tiles, no duration",
    tbox_time_tiles(floatbox, NULL, sep1, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tbox_time_tiles, duration 0",
    tbox_time_tiles(intbox, zero, sep1, true, utc, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tintbox_value_tiles, size 0",
    tintbox_value_tiles(intbox, 0, 0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tintbox_value_tiles, negative size",
    tintbox_value_tiles(intbox, -2, 0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbigintbox_value_tiles, size 0",
    tbigintbox_value_tiles(bigintbox, 0, 0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbigintbox_value_tiles, negative size",
    tbigintbox_value_tiles(bigintbox, -2, 0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tfloatbox_value_tiles, size 0",
    tfloatbox_value_tiles(floatbox, 0.0, 0.0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tfloatbox_value_tiles, negative size",
    tfloatbox_value_tiles(floatbox, -2.5, 0.0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  /* A positive size still answers the value tiles */
  boxes = tintbox_value_tiles(intbox, 2, 0, true, &count1);
  check("tintbox_value_tiles, size 2", boxes && count1 > 0);
  meos_free(boxes);

  /* The bins, boxes and splits of a temporal number and the time bins of a
   * span refuse a size that is not positive and a missing duration */
  Temporal *tint1 = tint_in("[1@2001-01-01, 5@2001-01-03]");
  Temporal *tbigint1 = tbigint_in("[1@2001-01-01, 5@2001-01-03]");
  Temporal *tfloat1 = tfloat_in("[1@2001-01-01, 5@2001-01-03]");
  Span *tstzspan1 = tstzspan_in("[2001-01-01, 2001-01-03]");
  Span *datespan1 = datespan_in("[2001-01-01, 2001-01-03]");
  SpanSet *tstzspanset1 = tstzspanset_in("{[2001-01-01, 2001-01-03]}");
  SpanSet *datespanset1 = datespanset_in("{[2001-01-01, 2001-01-03]}");
  DateADT dorig = date_in("2001-01-01");
  check_refused("tint_value_bins, size 0",
    tint_value_bins(tint1, 0, 0, true, &count1), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbigint_value_bins, size 0",
    tbigint_value_bins(tbigint1, 0, 0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tfloat_value_bins, negative size",
    tfloat_value_bins(tfloat1, -1.5, 0.0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tint_value_boxes, size 0",
    tint_value_boxes(tint1, 0, 0, true, &count1), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbigint_value_boxes, size 0",
    tbigint_value_boxes(tbigint1, 0, 0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tfloat_value_boxes, size 0",
    tfloat_value_boxes(tfloat1, 0.0, 0.0, true, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tint_time_boxes, no duration",
    tint_time_boxes(tint1, NULL, torig, true, utc,
      &count1), MEOS_ERR_INVALID_ARG);
  check_refused("tbigint_time_boxes, no duration",
    tbigint_time_boxes(tbigint1, NULL, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tfloat_time_boxes, no duration",
    tfloat_time_boxes(tfloat1, NULL, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tstzspan_bins, no duration",
    tstzspan_bins(tstzspan1, NULL, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("datespan_bins, no duration",
    datespan_bins(datespan1, NULL, dorig, true, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tstzspanset_bins, no duration",
    tstzspanset_bins(tstzspanset1, NULL, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("datespanset_bins, no duration",
    datespanset_bins(datespanset1, NULL, dorig, true, &count1),
    MEOS_ERR_INVALID_ARG);
  TimestampTz *split_tbins = NULL;
  check_refused("temporal_time_split, no duration",
    temporal_time_split(tfloat1, NULL, torig, true, utc,
      &split_tbins, &count1),
    MEOS_ERR_INVALID_ARG);
  /* A positive size still answers, a float one below one included */
  Span *vbins = tint_value_bins(tint1, 2, 0, true, &count1);
  check("tint_value_bins, size 2", vbins && count1 > 0);
  meos_free(vbins);
  TBox *vboxes = tfloat_value_boxes(tfloat1, 0.5, 0.0, true, &count1);
  check("tfloat_value_boxes, size 0.5", vboxes && count1 > 0);
  meos_free(vboxes);
  Temporal *tfloatinst = tfloat_in("3.2@2001-01-01");
  double *split_fbins = NULL;
  Temporal **split_frags = tfloat_value_split(tfloatinst, 0.5, 0.0, true,
    &split_fbins, &count1);
  check("tfloat_value_split, size 0.5", split_frags && count1 > 0);
  for (int i = 0; split_frags && i < count1; i++)
    meos_free(split_frags[i]);
  meos_free(split_frags); meos_free(split_fbins);
  split_fbins = NULL;
  split_frags = tfloat_value_time_split(tfloatinst, 0.5, day, 0.0, torig, true,
    utc,
    &split_fbins, &split_tbins, &count1);
  check("tfloat_value_time_split, size 0.5", split_frags && count1 > 0);
  for (int i = 0; split_frags && i < count1; i++)
    meos_free(split_frags[i]);
  meos_free(split_frags); meos_free(split_fbins); meos_free(split_tbins);

  /* The functions tiling and boxing by value and time together take both
   * sizes, so a value size of 0 and a missing duration are refused */
  check_refused("tintbox_value_time_tiles, size 0",
    tintbox_value_time_tiles(intbox, 0, day, 0, sep1, true, utc, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tintbox_value_time_tiles, no duration",
    tintbox_value_time_tiles(intbox, 2, NULL, 0, sep1, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tbigintbox_value_time_tiles, size 0",
    tbigintbox_value_time_tiles(bigintbox, 0, day, 0, sep1, true, utc,
      &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbigintbox_value_time_tiles, no duration",
    tbigintbox_value_time_tiles(bigintbox, 2, NULL, 0, sep1, true, utc,
      &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tfloatbox_value_time_tiles, size 0",
    tfloatbox_value_time_tiles(floatbox, 0.0, day, 0.0, sep1, true, utc,
      &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tfloatbox_value_time_tiles, no duration",
    tfloatbox_value_time_tiles(floatbox, 2.0, NULL, 0.0, sep1, true, utc,
      &count1), MEOS_ERR_INVALID_ARG);
  check_refused("tint_value_time_boxes, size 0",
    tint_value_time_boxes(tint1, 0, day, 0, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tint_value_time_boxes, no duration",
    tint_value_time_boxes(tint1, 2, NULL, 0, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tbigint_value_time_boxes, size 0",
    tbigint_value_time_boxes(tbigint1, 0, day, 0, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tbigint_value_time_boxes, no duration",
    tbigint_value_time_boxes(tbigint1, 2, NULL, 0, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG);
  check_refused("tfloat_value_time_boxes, size 0",
    tfloat_value_time_boxes(tfloat1, 0.0, day, 0.0, torig, true, utc, &count1),
    MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tfloat_value_time_boxes, no duration",
    tfloat_value_time_boxes(tfloat1, 2.0, NULL, 0.0, torig, true, utc,
      &count1),
    MEOS_ERR_INVALID_ARG);
  /* Both sizes still answer, and each function of one dimension answers the
   * grid of its dimension */
  boxes = tintbox_value_time_tiles(intbox, 2, day, 0, sep1, true, utc,
    &count1);
  check("tintbox_value_time_tiles, size 2 and 1 day", boxes && count1 > 0);
  meos_free(boxes);
  vboxes = tfloat_value_time_boxes(tfloat1, 2.0, day, 0.0, torig, true, utc,
    &count1);
  check("tfloat_value_time_boxes, size 2 and 1 day", vboxes && count1 > 0);
  meos_free(vboxes);
  boxes = tintbox_value_tiles(intbox, 2, 0, true, &count1);
  check("tintbox_value_tiles, size 2", boxes && count1 > 0);
  meos_free(boxes);
  boxes = tintbox_time_tiles(intbox, day, sep1, true, utc, &count1);
  check("tintbox_time_tiles, 1 day", boxes && count1 > 0);
  meos_free(boxes);
  meos_free(tint1); meos_free(tbigint1); meos_free(tfloat1); meos_free(tfloatinst);
  meos_free(tstzspan1); meos_free(datespan1); meos_free(tstzspanset1); meos_free(datespanset1);

  /* A size that is not positive and a span of another type are refused by
   * the bins functions */
  s = intspan_in("[15, 25]");
  check_refused("intspan_bins, negative size",
    intspan_bins(s, -2, 0, true, &count), MEOS_ERR_INVALID_ARG_VALUE);
  check_refused("tstzspan_bins, intspan",
    tstzspan_bins(s, week, torig, true, utc, &count),
    MEOS_ERR_INVALID_ARG_TYPE);
  meos_free(s);
  ss = datespanset_in("{[2001-01-01, 2001-01-10]}");
  check_refused("datespanset_bins, duration 0",
    datespanset_bins(ss, zero, date_in("2001-01-01"), true, &count),
    MEOS_ERR_INVALID_ARG_VALUE);
  meos_free(ss);

  /* A bin outside the range of the type is refused */
  check_refused("intspan_get_bin, bin past the greatest integer",
    intspan_get_bin(INT_MAX, 2, 0), MEOS_ERR_VALUE_OUT_OF_RANGE);
  check_refused("bigintspan_get_bin, bin past the greatest big integer",
    bigintspan_get_bin(LLONG_MAX, 3, 0), MEOS_ERR_VALUE_OUT_OF_RANGE);
  check_refused("tstzspan_get_bin, infinite timestamp",
    tstzspan_get_bin(timestamptz_in("infinity", -1), hour, torig,
      utc), MEOS_ERR_VALUE_OUT_OF_RANGE);

  /* The value splits of a continuous sequence over several bins, linear and
   * step, and of a sequence set, whose fragments the caller owns */
  Temporal *tfseq = tfloat_in("[1@2001-01-01, 5@2001-01-03]");
  Temporal *tfstep = tfloat_in("Interp=Step;[1@2001-01-01, 3@2001-01-02, "
    "5@2001-01-03]");
  Temporal *tiseq = tint_in("[1@2001-01-01, 5@2001-01-02, 3@2001-01-03]");
  Temporal *tbseq = tbigint_in("[1@2001-01-01, 5@2001-01-02, 3@2001-01-03]");
  Temporal *tfss = tfloat_in("{[1@2001-01-01, 5@2001-01-03], "
    "[2@2001-01-05, 6@2001-01-06]}");
  double *fbins;
  int *ibins;
  int64 *bbins;
  TimestampTz *tbins;
  int nsplit;
  /* The time splits of a sequence set whose last sequence is the instant at
   * the upper border, on the bound of a bin */
  Temporal *tfborder = tfloat_in("{[1@2001-01-01, 2@2001-01-02], "
    "[3@2001-01-08]}");
  Temporal **tfrags = temporal_time_split(tfborder, week, torig, false, utc,
    &tbins,
    &nsplit);
  check("temporal_time_split, instant at the border left out of the grid",
    tfrags && nsplit == 1 && tbins[0] == torig &&
    temporal_num_instants(tfrags[0]) == 2);
  free_frags(tfrags, nsplit, tbins);
  tfrags = temporal_time_split(tfborder, week, torig, true, utc,
    &tbins, &nsplit);
  check("temporal_time_split, instant at the border in the grid",
    tfrags && nsplit == 2 && temporal_num_instants(tfrags[1]) == 1);
  free_frags(tfrags, nsplit, tbins);
  tfrags = tfloat_value_time_split(tfborder, 5.0, week, 0.0, torig, false, utc,
    &fbins, &tbins, &nsplit);
  check("tfloat_value_time_split, instant at the border left out of the grid",
    tfrags && nsplit == 1);
  meos_free(fbins);
  free_frags(tfrags, nsplit, tbins);
  meos_free(tfborder);

  /* The splits, tiles and boxes by the months of a zone, whose origin is the
   * default one */
  text *zbrussels = cstring_to_text("Europe/Brussels");
  Interval *zmonth = interval_in("1 month", -1);
  TimestampTz zorig = timestamptz_in("-infinity", -1);
  Temporal *tmonths = tfloat_in("{[1@2026-06-15 00:00+02, "
    "4@2026-07-15 00:00+02], [6@2026-09-02 00:00+02, "
    "8@2026-10-01 00:00+02]}");
  const char *monthstarts[] = {"2026-06-01 00:00+02", "2026-07-01 00:00+02",
    "2026-09-01 00:00+02", "2026-10-01 00:00+02"};
  tfrags = temporal_time_split(tmonths, zmonth, zorig, true, zbrussels, &tbins,
    &nsplit);
  bool zok = tfrags && nsplit == 4;
  int zinsts = 0;
  for (int i = 0; zok && i < nsplit; i++)
  {
    zok = tbins[i] == timestamptz_in(monthstarts[i], -1);
    zinsts += temporal_num_instants(tfrags[i]);
  }
  /* The bound of July is an instant of two fragments and the one of October
   * ends the one of September */
  check("temporal_time_split, months of a zone", zok && zinsts == 7);
  free_frags(tfrags, nsplit, tbins);
  tfrags = temporal_time_split(tmonths, zmonth, zorig, false, zbrussels,
    &tbins, &nsplit);
  check("temporal_time_split, months of a zone, no border",
    tfrags && nsplit == 3);
  free_frags(tfrags, nsplit, tbins);
  tfrags = tfloat_value_time_split(tmonths, 5.0, zmonth, 0.0, zorig, true,
    zbrussels, &fbins, &tbins, &nsplit);
  check("tfloat_value_time_split, months of a zone", tfrags && nsplit == 4 &&
    tbins[1] == timestamptz_in(monthstarts[1], -1) && fbins[3] == 5.0);
  meos_free(fbins);
  free_frags(tfrags, nsplit, tbins);
  Span *zbins = temporal_time_bins(tmonths, zmonth, zorig, true, zbrussels,
    &nsplit);
  check("temporal_time_bins, months of a zone", zbins && nsplit == 4 &&
    tstzspan_lower(&zbins[2]) == timestamptz_in(monthstarts[2], -1));
  meos_free(zbins);
  TBox *zboxes = tfloat_time_boxes(tmonths, zmonth, zorig, true, zbrussels,
    &nsplit);
  check("tfloat_time_boxes, months of a zone", zboxes && nsplit == 4);
  meos_free(zboxes);
  /* The tiles of the box hold the month between the two sequences */
  TBox *zbox = tnumber_to_tbox(tmonths);
  zboxes = tfloatbox_value_time_tiles(zbox, 5.0, zmonth, 0.0, zorig, true,
    zbrussels, &nsplit);
  zok = zboxes && nsplit == 10;
  TBox *ztile = tbox_in("TBOXFLOAT XT([5, 10),[2026-08-01 00:00+02, "
    "2026-09-01 00:00+02))");
  check("tfloatbox_value_time_tiles, months of a zone", zok &&
    tbox_eq(&zboxes[5], ztile));
  meos_free(zboxes); meos_free(zbox); meos_free(ztile);
  ztile = tbox_in("TBOX T([2026-07-01 00:00+02, 2026-08-01 00:00+02))");
  zbox = tbox_get_time_tile(timestamptz_in("2026-06-30 22:30+00", -1), zmonth,
    zorig, zbrussels);
  check("tbox_get_time_tile, months of a zone", zbox && tbox_eq(zbox, ztile));
  meos_free(zbox); meos_free(ztile);
  check_refused("temporal_time_split, no zone",
    temporal_time_split(tmonths, zmonth, zorig, true, NULL, &tbins, &nsplit),
    MEOS_ERR_INVALID_ARG);
  text *zunknown = cstring_to_text("Nowhere/Land");
  zbins = temporal_time_bins(tmonths, zmonth, zorig, true, zunknown, &nsplit);
  check("temporal_time_bins, unknown zone", zbins == NULL && nsplit == 0 &&
    meos_errno() != 0);
  meos_free(zunknown);
  /* The start of the last bin of the timestamps is an answer although its end
   * is past the last timestamp */
  TimestampTz zlast = timestamptz_in("294276-12-15", -1);
  TimestampTz zlower = timestamptz_in("294276-12-01", -1);
  text *zutc = cstring_to_text("UTC");
  Set *zset = timestamptz_to_set(zlast);
  Set *zsetprec = tstzset_tprecision(zset, zmonth, zorig, zutc);
  check("tstzset_tprecision, last bin", zsetprec &&
    tstzset_start_value(zsetprec) == zlower);
  Temporal *zinst = tfloat_in("1@294276-12-01");
  Temporal *zinstprec = temporal_tprecision(zinst, zmonth, zorig, zutc);
  check("temporal_tprecision, last bin", zinstprec &&
    temporal_start_timestamptz(zinstprec) == zlower);
  meos_free(zinstprec);
  zinstprec = temporal_tsample(zinst, zmonth, zorig, DISCRETE, zutc);
  check("temporal_tsample, last bin", zinstprec &&
    temporal_start_timestamptz(zinstprec) == zlower);
  meos_free(zset); meos_free(zsetprec); meos_free(zinst); meos_free(zinstprec);
  meos_free(zutc);
  meos_free(tmonths); meos_free(zmonth); meos_free(zbrussels);
  Temporal **frags = tfloat_value_split(tfseq, 2.0, 0.0, true, &fbins, &nsplit);
  check("tfloat_value_split, linear sequence over 3 bins",
    frags && nsplit == 3);
  free_frags(frags, nsplit, fbins);
  frags = tfloat_value_split(tfstep, 2.0, 0.0, true, &fbins, &nsplit);
  check("tfloat_value_split, step sequence over 3 bins", frags && nsplit == 3);
  free_frags(frags, nsplit, fbins);
  frags = tint_value_split(tiseq, 2, 0, true, &ibins, &nsplit);
  check("tint_value_split, sequence over 3 bins", frags && nsplit == 3);
  free_frags(frags, nsplit, ibins);
  frags = tbigint_value_split(tbseq, 2, 0, true, &bbins, &nsplit);
  check("tbigint_value_split, sequence over 3 bins", frags && nsplit == 3);
  free_frags(frags, nsplit, bbins);
  frags = tfloat_value_split(tfss, 2.0, 0.0, true, &fbins, &nsplit);
  check("tfloat_value_split, sequence set over 4 bins", frags && nsplit == 4);
  free_frags(frags, nsplit, fbins);
  /* The bins of a value split are optional: without them the fragments are
   * the same */
  frags = tfloat_value_split(tfseq, 2.0, 0.0, true, NULL, &nsplit);
  check("tfloat_value_split, no bins", frags && nsplit == 3);
  free_frags(frags, nsplit, NULL);
  frags = tint_value_split(tiseq, 2, 0, true, NULL, &nsplit);
  check("tint_value_split, no bins", frags && nsplit == 3);
  free_frags(frags, nsplit, NULL);
  frags = tbigint_value_split(tbseq, 2, 0, true, NULL, &nsplit);
  check("tbigint_value_split, no bins", frags && nsplit == 3);
  free_frags(frags, nsplit, NULL);
  frags = tfloat_value_time_split(tfseq, 2.0, day, 0.0, sep1, true, utc,
    &fbins,
    &tbins, &nsplit);
  check("tfloat_value_time_split, linear sequence", frags && nsplit > 0);
  meos_free(tbins);
  free_frags(frags, nsplit, fbins);
  /* Each fragment of a linear sequence split by value and time is cut on the
   * segments of the sequence, so the fragments merge back into it */
  Temporal *tfcut = tfloat_in("(95.80318544479087@2001-01-12 01:44:00+01, "
    "20.5609181998297572@2001-01-12 01:47:00+01, "
    "31.6651852764189243@2001-01-12 01:51:00+01, "
    "87.5175971132703125@2001-01-12 01:57:00+01)");
  Interval *fivemin = interval_in("5 minutes", -1);
  frags = tfloat_value_time_split(tfcut, 5.0, fivemin, 0.0,
    timestamptz_in("2001-01-01", -1), false, utc, &fbins, &tbins, &nsplit);
  Temporal *merged = frags ? temporal_merge_array(frags, nsplit) : NULL;
  check("tfloat_value_time_split, fragments merging back into the sequence",
    merged && temporal_eq(merged, tfcut));
  meos_free(merged); meos_free(tbins);
  free_frags(frags, nsplit, fbins);
  meos_free(tfcut); meos_free(fivemin);
  meos_free(tfseq); meos_free(tfstep); meos_free(tiseq); meos_free(tbseq); meos_free(tfss);

  meos_free(week); meos_free(hour); meos_free(zero);
  meos_free(day);
  meos_free(intbox); meos_free(bigintbox); meos_free(floatbox); meos_free(timebox);
  meos_free(utc);
  meos_finalize();

  printf("%d check(s) failed\n", failures);
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
