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
 * @brief Test of the statistics of spans
 * @details The histograms are compared with the entries read at the positions
 * (i * (count - 1)) / (entries - 1), computed in 64 bits, of the bounds and the
 * lengths the program orders itself, for the five types of spans, arrays of 1
 * to 1000 spans and 1 to 100 bins. The bytes are read back in both byte
 * orders and state the type of the spans as the WKB of a span does. The bytes
 * cut at every size or altered are refused.
 */

#include <math.h>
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

static const char *type_names[] = {"intspan", "bigintspan", "floatspan",
  "datespan", "tstzspan"};

/* Span of the k-th type, whose bounds are inclusive and exclusive */
static Span *
make_span(int k, int lower, int length)
{
  switch (k)
  {
    case 0: return intspan_make(lower, lower + length, true, false);
    case 1: return bigintspan_make(lower, lower + length, true, false);
    case 2: return floatspan_make(lower, lower + length, true, false);
    case 3: return datespan_make(lower, lower + length, true, false);
    default: return tstzspan_make((TimestampTz) lower * 1000000,
      (TimestampTz) (lower + length) * 1000000, true, false);
  }
}

static int
int_cmp(const void *a, const void *b)
{
  return *(const int *) a - *(const int *) b;
}

/* Reverse the bytes of a number */
static void
reverse(uint8 *bytes, size_t size)
{
  for (size_t i = 0; i < size / 2; i++)
  {
    uint8 b = bytes[i];
    bytes[i] = bytes[size - 1 - i];
    bytes[size - 1 - i] = b;
  }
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

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(host_handler);

  int counts[] = {1, 2, 3, 100, 101, 102, 1000};
  int bins[] = {1, 2, 7, 100};
  char what[128];
  for (int k = 0; k < 5; k++)
    for (int c = 0; c < 7; c++)
    {
      int count = counts[c];
      Span *spans = malloc(sizeof(Span) * count);
      int *lowers = malloc(sizeof(int) * count);
      int *uppers = malloc(sizeof(int) * count);
      int *lengths = malloc(sizeof(int) * count);
      for (int i = 0; i < count; i++)
      {
        lowers[i] = (i * 3571) % 4999;
        lengths[i] = 1 + (i * 7919) % 720;
        uppers[i] = lowers[i] + lengths[i];
        Span *s = make_span(k, lowers[i], lengths[i]);
        spans[i] = *s;
        free(s);
      }
      qsort(lowers, count, sizeof(int), int_cmp);
      qsort(uppers, count, sizeof(int), int_cmp);
      qsort(lengths, count, sizeof(int), int_cmp);
      for (int b = 0; b < 4; b++)
      {
        SpanStats *stats = span_stats_make(spans, count, bins[b]);
        int expected = count < 2 ? 0 : (count > bins[b] ? bins[b] + 1 : count);
        int nbounds, nlengths;
        Span *hbounds = span_stats_bounds(stats, &nbounds);
        double *hlengths = span_stats_lengths(stats, &nlengths);
        bool ok = nbounds == expected && nlengths == expected &&
          (expected > 0) == (hbounds != NULL) &&
          (expected > 0) == (hlengths != NULL);
        for (int i = 0; ok && i < expected; i++)
        {
          int pos = (int) ((int64_t) i * (count - 1) / (expected - 1));
          Span *s = make_span(k, lowers[pos], uppers[pos] - lowers[pos]);
          ok = span_eq(s, &hbounds[i]) && hlengths[i] == lengths[pos];
          free(s);
        }
        snprintf(what, sizeof(what), "%s, %d spans, %d bins", type_names[k],
          count, bins[b]);
        check(ok, what);
        free(hbounds); free(hlengths);

        /* The bytes give the statistics back */
        size_t size;
        uint8 *bytes = span_stats_serialize(stats, &size);
        SpanStats *read = span_stats_deserialize(bytes, size);
        snprintf(what, sizeof(what), "bytes of %s, %d spans, %d bins",
          type_names[k], count, bins[b]);
        check(read && stats_same(stats, read), what);
        span_stats_free(read);
        /* The bytes of a histogram start alike on every machine */
        check(memcmp(bytes, "MS\1\1\1", 5) == 0, "header");
        /* The byte order and the type are those the WKB of a span starts
         * with, also for the statistics of a single span */
        size_t wkbsize;
        uint8 *wkb = span_as_wkb(&spans[0], WKB_NDR, &wkbsize);
        check(memcmp(bytes + 4, wkb, 3) == 0, "type in the header");
        free(wkb);

        /* The same bytes with the numbers in big endian. The WKB of a span
         * states its own byte order and is kept */
        size_t spansize = (k == 0 || k == 3) ? 12 : 20;
        bytes[4] = 0;
        reverse(bytes + 5, 2);
        reverse(bytes + 7, 4);
        size_t pos = 11 + spansize * expected;
        reverse(bytes + pos, 4);
        for (pos += 4; pos < size; pos += 8)
          reverse(bytes + pos, 8);
        read = span_stats_deserialize(bytes, size);
        check(read && stats_same(stats, read), "bytes in big endian");
        span_stats_free(read);
        free(bytes);
        span_stats_free(stats);
      }
      free(spans); free(lowers); free(uppers); free(lengths);
    }

  /* The bounds of a histogram keep their inclusivity, and the length of a span
   * of floats may be near the largest double */
  Span floats[3];
  const char *strs[] = {"(1, 2]", "[1, 2]", "[-8e307, 8e307]"};
  for (int i = 0; i < 3; i++)
  {
    Span *s = floatspan_in(strs[i]);
    floats[i] = *s;
    free(s);
  }
  SpanStats *stats = span_stats_make(floats, 3, 10);
  int count;
  Span *bounds = span_stats_bounds(stats, &count);
  check(count == 3 && ! span_lower_inc(&bounds[2]) &&
    span_lower_inc(&bounds[1]) && span_upper_inc(&bounds[0]), "inclusivity");
  free(bounds);
  double *lengths = span_stats_lengths(stats, &count);
  check(count == 3 && lengths[0] == 1.0 && lengths[2] == 1.6e308,
    "large length");
  free(lengths);
  size_t size;
  uint8 *bytes = span_stats_serialize(stats, &size);
  SpanStats *read = span_stats_deserialize(bytes, size);
  check(read && stats_same(stats, read), "bytes of a large length");
  span_stats_free(read);

  /* The bytes cut at every size, and those with a byte more, are refused */
  uint8 *copy = malloc(size + 1);
  for (size_t i = 0; i < size; i++)
  {
    /* An exact allocation, so that valgrind sees a read past the end */
    uint8 *cut = malloc(i ? i : 1);
    memcpy(cut, bytes, i);
    check_error(! span_stats_deserialize(cut, i), "cut bytes");
    free(cut);
  }
  memcpy(copy, bytes, size);
  copy[size] = 0;
  check_error(! span_stats_deserialize(copy, size + 1), "a byte more");
  /* Magic, version, kind, byte order, and type of the spans */
  for (int i = 0; i < 6; i++)
  {
    memcpy(copy, bytes, size);
    copy[i] = 99;
    check_error(! span_stats_deserialize(copy, size), "altered header");
  }
  /* No type, a set of floats, a temporal float, and types that do not exist */
  uint8 foreign[][2] = {{0, 0}, {12, 0}, {33, 0}, {255, 0}, {13, 1},
    {255, 255}};
  for (int i = 0; i < 6; i++)
  {
    memcpy(copy, bytes, size);
    memcpy(copy + 5, foreign[i], 2);
    check_error(! span_stats_deserialize(copy, size), "foreign type");
  }
  /* A number of bounds beyond the bytes */
  memcpy(copy, bytes, size);
  memset(copy + 7, 0xFF, 4);
  check_error(! span_stats_deserialize(copy, size), "number of bounds");
  /* The first length above the second one, and a negative one */
  double altered[] = {5.0, -1.0};
  uint16_t one = 1;
  bool little = *(uint8 *) &one == 1;
  for (int i = 0; i < 2; i++)
  {
    memcpy(copy, bytes, size);
    memcpy(copy + size - 24, &altered[i], 8);
    if (! little)
      reverse(copy + size - 24, 8);
    check_error(! span_stats_deserialize(copy, size), "altered length");
  }
  /* Three bounds without lengths: their number is before the 24 last bytes */
  memcpy(copy, bytes, size);
  memset(copy + size - 28, 0, 4);
  check_error(! span_stats_deserialize(copy, size - 24), "bounds only");
  free(copy); free(bytes);
  span_stats_free(stats);

  /* A length that is not finite is refused in the bytes. An infinite one is the
   * last one, which keeps the lengths ordered. */
  stats = span_stats_make(floats, 3, 10);
  bytes = span_stats_serialize(stats, &size);
  double nonfinite[] = {NAN, INFINITY};
  for (int i = 0; i < 2; i++)
  {
    memcpy(bytes + size - 8, &nonfinite[i], 8);
    if (! little)
      reverse(bytes + size - 8, 8);
    check_error(! span_stats_deserialize(bytes, size), "length not finite");
  }
  free(bytes);
  span_stats_free(stats);

  /* A span longer than the largest double is left out of the statistics, which
   * are those of the other spans */
  Span *far = floatspan_in("[-1.7e308, 1.7e308]");
  Span four[4] = {floats[0], *far, floats[1], floats[2]};
  stats = span_stats_make(four, 4, 10);
  read = span_stats_make(floats, 3, 10);
  check(stats && read && stats_same(stats, read), "length out of range");
  span_stats_free(stats); span_stats_free(read);
  /* A single span is left, or none */
  for (int i = 1; i <= 2; i++)
  {
    stats = span_stats_make(&four[2 - i], i, 10);
    lengths = span_stats_lengths(stats, &count);
    check(stats && count == 0, "no histogram");
    free(lengths);
    span_stats_free(stats);
  }
  free(far);

  /* Invalid arguments */
  check_error(! span_stats_make(NULL, 1, 10), "no array");
  check_error(! span_stats_make(floats, 0, 10), "empty array");
  check_error(! span_stats_make(floats, 3, 0), "no bins");
  Span *s = intspan_make(1, 2, true, false);
  floats[2] = *s;
  free(s);
  check_error(! span_stats_make(floats, 3, 10), "mixed types");
  check_error(! span_stats_bounds(NULL, &count), "bounds of NULL");
  check_error(! span_stats_lengths(NULL, &count), "lengths of NULL");
  check_error(! span_stats_serialize(NULL, &size), "bytes of NULL");
  check_error(! span_stats_deserialize(NULL, 0), "statistics of NULL");
  span_stats_free(NULL);
  check(true, "free of NULL");

  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
