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
 * @brief Test of the statistics of temporal values
 * @details The statistics of the time and of the value dimensions are compared
 * with those #span_stats_make computes from the periods and the value spans
 * the accessors of the values give, for arrays of 1 to 200 values of six
 * types. The bytes are read back, state the type of the values as the WKB of a
 * value does, and are refused when they are cut at any size or altered.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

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

static bool
stats_same(const SpanStats *stats1, const SpanStats *stats2)
{
  int nbounds1, nbounds2, nlengths1, nlengths2;
  Span *bounds1 = span_stats_bounds(stats1, &nbounds1);
  Span *bounds2 = span_stats_bounds(stats2, &nbounds2);
  double *lengths1 = span_stats_lengths(stats1, &nlengths1);
  double *lengths2 = span_stats_lengths(stats2, &nlengths2);
  bool result = nbounds1 == nbounds2 && nlengths1 == nlengths2;
  for (int i = 0; result && i < nbounds1; i++)
    result = span_eq(&bounds1[i], &bounds2[i]);
  for (int i = 0; result && i < nlengths1; i++)
    result = lengths1[i] == lengths2[i];
  free(bounds1); free(bounds2); free(lengths1); free(lengths2);
  return result;
}

static const char *type_names[] = {"tint", "tbigint", "tfloat", "tbool",
  "ttext", "tgeompoint"};

/* The first types are temporal numbers */
#define NUM_TYPES 6
#define NUM_TNUMBERS 3

/* Temporal value of the k-th type: an instant or a sequence of two instants */
static Temporal *
make_temporal(int k, int i)
{
  int v1 = (i * 37) % 101, v2 = (i * 53) % 97;
  int hour = (i * 7) % 24, day = 1 + (i * 11) % 28;
  char val1[64], val2[64], str[256];
  const char *format = k < 2 ? "%d" : (k == 2 ? "%d.5" :
    (k == 3 ? "%d" : (k == 4 ? "\"A%d\"" : "Point(%d 1)")));
  snprintf(val1, sizeof(val1), format, k == 3 ? v1 % 2 : v1);
  snprintf(val2, sizeof(val2), format, k == 3 ? v2 % 2 : v2);
  if (i % 3 == 0)
    snprintf(str, sizeof(str), "%s@2001-01-%02d %02d:00:00", val1, day, hour);
  else
    snprintf(str, sizeof(str),
      "[%s@2001-01-%02d %02d:00:00, %s@2001-02-%02d 00:00:00)", val1, day,
      hour, k < 2 || k > 2 ? val1 : val2, day);
  switch (k)
  {
    case 0: return tint_in(str);
    case 1: return tbigint_in(str);
    case 2: return tfloat_in(str);
    case 3: return tbool_in(str);
    case 4: return ttext_in(str);
    default: return tgeompoint_in(str);
  }
}

static bool
temporal_stats_same(const TemporalStats *stats1, const TemporalStats *stats2,
  bool tnumber)
{
  SpanStats *time1 = temporal_stats_time(stats1);
  SpanStats *time2 = temporal_stats_time(stats2);
  bool result = stats_same(time1, time2);
  span_stats_free(time1); span_stats_free(time2);
  if (tnumber)
  {
    SpanStats *value1 = temporal_stats_value(stats1);
    SpanStats *value2 = temporal_stats_value(stats2);
    result = result && stats_same(value1, value2);
    span_stats_free(value1); span_stats_free(value2);
  }
  return result;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(host_handler);

  int counts[] = {1, 2, 60, 200};
  int bins[] = {1, 10, 100};
  char what[128];
  for (int k = 0; k < NUM_TYPES; k++)
    for (int c = 0; c < 4; c++)
    {
      int count = counts[c];
      bool tnumber = k < NUM_TNUMBERS;
      Temporal **values = malloc(sizeof(Temporal *) * count);
      Span *periods = malloc(sizeof(Span) * count);
      Span *spans = malloc(sizeof(Span) * count);
      for (int i = 0; i < count; i++)
      {
        values[i] = make_temporal(k, i);
        Span *s = temporal_to_tstzspan(values[i]);
        periods[i] = *s;
        free(s);
        if (tnumber)
        {
          s = tnumber_to_span(values[i]);
          spans[i] = *s;
          free(s);
        }
      }
      for (int b = 0; b < 3; b++)
      {
        snprintf(what, sizeof(what), "%s, %d values, %d bins", type_names[k],
          count, bins[b]);
        TemporalStats *stats = temporal_stats_make(values, count, bins[b]);
        SpanStats *expected = span_stats_make(periods, count, bins[b]);
        SpanStats *read = temporal_stats_time(stats);
        check(read && stats_same(read, expected), what);
        span_stats_free(read); span_stats_free(expected);
        read = temporal_stats_value(stats);
        if (tnumber)
        {
          expected = span_stats_make(spans, count, bins[b]);
          check(read && stats_same(read, expected), what);
          span_stats_free(read); span_stats_free(expected);
        }
        else
          check_error(! read, "value of a type without value spans");

        /* The bytes give the statistics back */
        size_t size, wkbsize;
        uint8 *bytes = temporal_stats_serialize(stats, &size);
        TemporalStats *back = temporal_stats_deserialize(bytes, size);
        check(back && temporal_stats_same(stats, back, tnumber), what);
        temporal_stats_free(back);
        /* The byte order and the type are those of the WKB of a value, also
         * for the statistics of a single value */
        uint8 *wkb = temporal_as_wkb(values[0], WKB_NDR, &wkbsize);
        check(memcmp(bytes, "MS\1\2", 4) == 0 && memcmp(bytes + 4, wkb, 3) == 0,
          "header");
        free(wkb);
        /* The bytes of one kind of statistics are not those of the other */
        check_error(! span_stats_deserialize(bytes, size), "kind");

        /* The bytes cut at every size, and those with a byte more */
        if (count == 2 && b == 0)
        {
          for (size_t i = 0; i < size; i++)
          {
            uint8 *cut = malloc(i ? i : 1);
            memcpy(cut, bytes, i);
            check_error(! temporal_stats_deserialize(cut, i), "cut bytes");
            free(cut);
          }
          uint8 *copy = malloc(size + 1);
          memcpy(copy, bytes, size);
          copy[size] = 0;
          check_error(! temporal_stats_deserialize(copy, size + 1),
            "a byte more");
          /* Magic, version, kind, and byte order */
          for (int i = 0; i < 5; i++)
          {
            memcpy(copy, bytes, size);
            copy[i] = 99;
            check_error(! temporal_stats_deserialize(copy, size),
              "altered header");
          }
          /* No type, the type of the spans of floats, and no such type */
          uint8 foreign[] = {0, 13, 255};
          for (int i = 0; i < 3; i++)
          {
            memcpy(copy, bytes, size);
            copy[5] = foreign[i];
            check_error(! temporal_stats_deserialize(copy, size),
              "foreign type");
          }
          free(copy);
        }
        free(bytes);
        temporal_stats_free(stats);
      }
      for (int i = 0; i < count; i++)
        free(values[i]);
      free(values); free(periods); free(spans);
    }

  /* Invalid arguments */
  size_t size;
  Temporal *mixed[2] = {make_temporal(0, 1), make_temporal(2, 1)};
  Temporal *missing[2] = {mixed[0], NULL};
  check_error(! temporal_stats_make(NULL, 1, 10), "no array");
  check_error(! temporal_stats_make(mixed, 0, 10), "empty array");
  check_error(! temporal_stats_make(mixed, 1, 0), "no bins");
  check_error(! temporal_stats_make(mixed, 2, 10), "mixed types");
  check_error(! temporal_stats_make(missing, 2, 10), "a NULL value");
  check_error(! temporal_stats_time(NULL), "time of NULL");
  check_error(! temporal_stats_value(NULL), "value of NULL");
  check_error(! temporal_stats_serialize(NULL, &size), "bytes of NULL");
  check_error(! temporal_stats_deserialize(NULL, 0), "statistics of NULL");
  /* A span of values longer than the largest double */
  Temporal *far = tfloat_in("[-1.7e308@2001-01-01, 1.7e308@2001-01-02]");
  TemporalStats *farstats = temporal_stats_make(&far, 1, 10);
  check(farstats != NULL, "length out of range");
  temporal_stats_free(farstats);
  free(far);
  temporal_stats_free(NULL);
  check(true, "free of NULL");
  free(mixed[0]); free(mixed[1]);

  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
