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
 * @brief Test of the aggregates building the statistics of values
 * @details The statistics an aggregate returns have the same bytes as those
 * the constructor returns for the array of the values: when one state takes
 * every value, and when three states take a part each, are written and read
 * back, and are combined. The values are those of the five types of spans, of
 * temporal numbers, Booleans and texts, of temporal points with and without Z
 * and geodetic, and of geometries, some of them empty, for arrays of 1 to 500
 * values. The bytes of a state cut at every size are refused, and so are a
 * value and a state of another type or SRID, and the bytes of a state of spans
 * or of temporal values that has fewer boxes than values.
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

/* The calls before it raise an error or none */
static void
check(bool ok, bool error, const char *what)
{
  cases++;
  if (! ok || (errors != 0) != error)
  {
    printf("  %s: %s, %d error(s)\n", what, ok ? "true" : "false", errors);
    failures++;
  }
  errors = 0;
}

#define NKINDS 14
static const char *kind_names[NKINDS] = {"intspan", "bigintspan", "floatspan",
  "datespan", "tstzspan", "tint", "tfloat", "tbool", "ttext", "tgeompoint",
  "tgeompoint Z", "tgeogpoint", "geometry", "geography"};

/* The i-th value of the k-th kind */
static void *
make_value(int k, int i)
{
  int lower = (i * 7919) % 1000, length = 1 + (i * 104729) % 97;
  TimestampTz t = (TimestampTz) lower * 1000000;
  char str[128];
  switch (k)
  {
    case 0: return intspan_make(lower, lower + length, true, false);
    case 1: return bigintspan_make(lower, lower + length, true, false);
    case 2: return floatspan_make(lower, lower + length, true, false);
    case 3: return datespan_make(lower, lower + length, true, false);
    case 4: return tstzspan_make(t, t + length, true, false);
    case 5: return tintinst_make(lower, t);
    case 6: return tfloatinst_make(lower / 3.0, t);
    case 7: return tboolinst_make(i % 2 == 0, t);
    case 8:
      snprintf(str, sizeof(str), "abc@2001-01-01 00:00:%02d", i % 60);
      return ttext_in(str);
    case 9:
      snprintf(str, sizeof(str), "SRID=3812;Point(%d %d)@2001-01-01", lower,
        length);
      return tgeompoint_in(str);
    case 10:
      snprintf(str, sizeof(str), "Point(%d %d %d)@2001-01-01", lower, length,
        i % 13);
      return tgeompoint_in(str);
    case 11:
      snprintf(str, sizeof(str), "Point(%d %d)@2001-01-01", lower % 180,
        length % 90);
      return tgeogpoint_in(str);
    case 12:
      if (i % 5 == 3)
        return geom_in("Point empty", -1);
      snprintf(str, sizeof(str), "Linestring(%d %d,%d %d)", lower, length,
        lower + 3, length + 5);
      return geom_in(str, -1);
    default:
      snprintf(str, sizeof(str), "Point(%d %d)", lower % 180, length % 90);
      return geog_in(str, -1);
  }
}

static StatsState *
add(int k, StatsState *state, const void *value, int nbins)
{
  if (k < 5)
    return span_stats_transfn(state, value, nbins);
  if (k < 9)
    return temporal_stats_transfn(state, value, nbins);
  return (k < 12) ? tspatial_stats_transfn(state, value, nbins) :
    geo_stats_transfn(state, value, nbins);
}

/* Bytes of the statistics of a state or, without one, of an array */
static uint8 *
stats_bytes(int k, const StatsState *state, void **values, int count,
  int nbins, size_t *size)
{
  uint8 *result = NULL;
  if (k < 5)
  {
    Span *spans = malloc(sizeof(Span) * (count ? count : 1));
    for (int i = 0; i < count; i++)
      spans[i] = *((Span *) values[i]);
    SpanStats *stats = state ? span_stats_finalfn(state) :
      span_stats_make(spans, count, nbins);
    if (stats)
      result = span_stats_serialize(stats, size);
    span_stats_free(stats);
    free(spans);
  }
  else if (k < 9)
  {
    TemporalStats *stats = state ? temporal_stats_finalfn(state) :
      temporal_stats_make((Temporal **) values, count, nbins);
    if (stats)
      result = temporal_stats_serialize(stats, size);
    temporal_stats_free(stats);
  }
  else if (k < 12)
  {
    NDStats *stats = state ? tspatial_stats_finalfn(state) :
      tspatial_stats_make((Temporal **) values, count, nbins);
    if (stats)
      result = tspatial_stats_serialize(stats, size);
    tspatial_stats_free(stats);
  }
  else
  {
    NDStats *stats = state ? geo_stats_finalfn(state) :
      geo_stats_make((const GSERIALIZED **) values, count, nbins);
    if (stats)
      result = geo_stats_serialize(stats, size);
    geo_stats_free(stats);
  }
  return result;
}

static bool
same_bytes(const uint8 *bytes1, size_t size1, const uint8 *bytes2,
  size_t size2)
{
  return bytes1 && bytes2 && size1 == size2 &&
    memcmp(bytes1, bytes2, size1) == 0;
}

static void
test_kind(int k, int count, int nbins)
{
  char what[128];
  void **values = malloc(sizeof(void *) * count);
  for (int i = 0; i < count; i++)
    values[i] = make_value(k, i);
  size_t size1 = 0, size2 = 0;
  uint8 *bytes1 = stats_bytes(k, NULL, values, count, nbins, &size1);

  /* One state */
  StatsState *state = NULL;
  for (int i = 0; i < count; i++)
    state = add(k, state, values[i], nbins);
  for (int i = 0; i < 2; i++)
  {
    /* The final function leaves the state as it is */
    uint8 *bytes2 = stats_bytes(k, state, NULL, 0, 0, &size2);
    snprintf(what, sizeof(what), "%s, %d values, %d bins, one state",
      kind_names[k], count, nbins);
    check(same_bytes(bytes1, size1, bytes2, size2), false, what);
    free(bytes2);
  }

  /* Three states, those of few values having no one */
  StatsState *all = NULL;
  for (int part = 0; part < 3; part++)
  {
    StatsState *partial = NULL;
    for (int i = count * part / 3; i < count * (part + 1) / 3; i++)
      partial = add(k, partial, values[i], nbins);
    if (! partial)
      continue;
    size_t size;
    uint8 *bytes = statsstate_serialize(partial, &size);
    StatsState *read = statsstate_deserialize(bytes, size);
    all = stats_combinefn(all, read);
    free(bytes); free(partial); free(read);
  }
  all = stats_combinefn(all, NULL);
  uint8 *bytes3 = stats_bytes(k, all, NULL, 0, 0, &size2);
  snprintf(what, sizeof(what), "%s, %d values, %d bins, three states",
    kind_names[k], count, nbins);
  check(same_bytes(bytes1, size1, bytes3, size2), false, what);

  /* Bytes cut at every size, or followed by another one */
  if (count == 4)
  {
    size_t size;
    uint8 *bytes = statsstate_serialize(state, &size);
    for (size_t i = 0; i < size; i++)
    {
      uint8 *cut = malloc(i + 1);
      memcpy(cut, bytes, i);
      StatsState *read = statsstate_deserialize(cut, i);
      snprintf(what, sizeof(what), "%s, state cut at %zu bytes",
        kind_names[k], i);
      check(read == NULL, true, what);
      free(read); free(cut);
    }
    uint8 *more = calloc(1, size + 1);
    memcpy(more, bytes, size);
    check(statsstate_deserialize(more, size + 1) == NULL, true,
      "a byte after the state");
    free(more);
    /* The readers of the statistics refuse the bytes of a state */
    check(span_stats_deserialize(bytes, size) == NULL, true,
      "state read as statistics");
    free(bytes);
    check(statsstate_deserialize(bytes1, size1) == NULL, true,
      "statistics read as a state");
  }

  for (int i = 0; i < count; i++)
    free(values[i]);
  free(values); free(bytes1); free(bytes3); free(state); free(all);
}

/* Geometries with an infinite coordinate, which the histogram leaves out */
static void
test_infinite(void)
{
  void *values[6];
  for (int i = 0; i < 5; i++)
    values[i] = make_value(12, i);
  /* MEOS refuses such a point on input and a host may have one: the ordinates
   * follow the header, the type, and the number of points */
  values[5] = geom_in("Point(1 1)", -1);
  const double inf = HUGE_VAL, one = 1.0;
  check(memcmp((char *) values[5] + 16, &one, sizeof(double)) == 0, false,
    "place of the first ordinate of a point");
  memcpy((char *) values[5] + 16, &inf, sizeof(double));
  size_t size, size1, size2;
  uint8 *bytes1 = stats_bytes(12, NULL, values, 6, 10, &size1);
  StatsState *state = NULL;
  for (int i = 0; i < 6; i++)
    state = add(12, state, values[i], 10);
  uint8 *bytes = statsstate_serialize(state, &size);
  StatsState *read = statsstate_deserialize(bytes, size);
  check(read != NULL, false, "state of values with an infinite one");
  uint8 *bytes2 = stats_bytes(12, read, NULL, 0, 0, &size2);
  check(same_bytes(bytes1, size1, bytes2, size2), false,
    "statistics of values with an infinite one");
  for (int i = 0; i < 6; i++)
    free(values[i]);
  free(bytes1); free(bytes2); free(bytes); free(state); free(read);
}

/* A state of spans or of temporal values stating more values than boxes */
static void
test_missing_boxes(int k)
{
  void *value = make_value(k, 1);
  StatsState *state = add(k, NULL, value, 10);
  size_t size;
  uint8 *bytes = statsstate_serialize(state, &size);
  /* The number of values is the fourth number after the 7 bytes of the
   * header */
  check(bytes[19] == 1, false, "number of values of the state");
  bytes[19] = 100;
  StatsState *read = statsstate_deserialize(bytes, size);
  check(read == NULL, true, "state with more values than boxes");
  free(read);
  /* The geodetic flag is the second number */
  bytes[19] = 1; bytes[11] = 1;
  read = statsstate_deserialize(bytes, size);
  check(read == NULL, true, "geodetic state of values that are not spatial");
  free(value); free(state); free(bytes); free(read);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(host_handler);

  const int counts[] = {1, 2, 4, 63, 64, 65, 500};
  for (int k = 0; k < NKINDS; k++)
    for (size_t i = 0; i < sizeof(counts) / sizeof(int); i++)
      for (int nbins = 1; nbins <= 100; nbins *= 10)
        test_kind(k, counts[i], nbins);

  /* Values and states that are not of the same statistics */
  void *values[NKINDS];
  StatsState *states[NKINDS];
  for (int k = 0; k < NKINDS; k++)
  {
    values[k] = make_value(k, 1);
    states[k] = add(k, NULL, values[k], 10);
    check(states[k] != NULL, false, "state of one value");
    check(add(k, NULL, values[k], 0) == NULL, true, "no bin");
  }
  for (int k = 0; k < NKINDS; k++)
    for (int l = 0; l < NKINDS; l++)
    {
      /* The points with and without Z have the same type, not the same SRID */
      if (k == l)
        continue;
      char what[128];
      snprintf(what, sizeof(what), "%s after %s", kind_names[l],
        kind_names[k]);
      check(add(l, states[k], values[l], 10) == NULL, true, what);
      check(stats_combinefn(states[k], states[l]) == NULL, true, what);
    }
  check(temporal_stats_finalfn(states[0]) == NULL, true,
    "state of spans read as one of temporal values");
  check(geo_stats_finalfn(states[9]) == NULL, true,
    "state of temporal points read as one of geometries");
  check(tspatial_stats_finalfn(states[12]) == NULL, true,
    "state of geometries read as one of temporal points");
  test_infinite();
  for (int k = 0; k < 9; k++)
    test_missing_boxes(k);
  for (int k = 0; k < NKINDS; k++)
  {
    free(values[k]); free(states[k]);
  }

  printf("%d cases, %d failures\n", cases, failures);
  meos_finalize();
  return failures ? 1 : 0;
}
