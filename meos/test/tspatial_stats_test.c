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
 * @brief Test of the statistics of spatial and spatiotemporal values
 * @details The histogram of arrays of 1 to 400 values of five types counts
 * every value with a box, its cells have the dimensions, the SRID and the
 * geodetic flag of the values, and the number of values it states in a box is
 * near the number of values in the box. The bytes are read back, state the
 * type of the values, and are refused when they are cut at any size, are
 * altered, or state more cells than a histogram has. The cells meet a value
 * whose coordinates no `float4` holds, are one when all the values are equal,
 * and are geodetic when the boxes of the values are.
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_pose.h>
#include <meos_s2cell.h>

/* A handler of a host: it counts the errors */
static int errors = 0;
static void
host_handler(int level, int code, const char *msg)
{
  (void) level; (void) code; (void) msg;
  errors++;
}

static int failures = 0, cases = 0;

/* The call before it raises an error or not, as stated */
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

/* The first types are spatiotemporal */
#define NUM_TYPES 5
#define NUM_TSPATIAL 3
static const char *type_names[] = {"tgeompoint", "tgeompoint Z", "tgeogpoint",
  "geometry", "geography"};

static void *
make_value(int k, int i)
{
  char str[128];
  int x = i % 37, y = i % 41, z = i % 43;
  if (k == 1)
    snprintf(str, sizeof(str), "SRID=5676;Point(%d %d %d)@2001-01-01", x, y, z);
  else
    snprintf(str, sizeof(str), "SRID=%d;Point(%d %d)%s",
      k == 2 || k == 4 ? 4326 : 5676, x, y,
      k < NUM_TSPATIAL ? "@2001-01-01" : "");
  switch (k)
  {
    case 0: case 1: return tgeompoint_in(str);
    case 2: return tgeogpoint_in(str);
    case 3: return geom_in(str, -1);
    default: return geog_in(str, -1);
  }
}

static NDStats *
make_stats(int k, void **values, int count, int nbins)
{
  return k < NUM_TSPATIAL ?
    tspatial_stats_make((Temporal **) values, count, nbins) :
    geo_stats_make((const GSERIALIZED **) values, count, nbins);
}

static uint8 *
write_stats(int k, const NDStats *stats, size_t *size)
{
  return k < NUM_TSPATIAL ? tspatial_stats_serialize(stats, size) :
    geo_stats_serialize(stats, size);
}

static NDStats *
read_stats(int k, const uint8 *bytes, size_t size)
{
  return k < NUM_TSPATIAL ? tspatial_stats_deserialize(bytes, size) :
    geo_stats_deserialize(bytes, size);
}

static void
free_stats(int k, NDStats *stats)
{
  if (k < NUM_TSPATIAL)
    tspatial_stats_free(stats);
  else
    geo_stats_free(stats);
}

static bool
stats_same(const NDStats *stats1, const NDStats *stats2)
{
  double *values1, *values2;
  int count1, count2;
  STBox *cells1 = tspatial_stats_histogram(stats1, &values1, &count1);
  /* The two functions answer the same */
  STBox *cells2 = geo_stats_histogram(stats2, &values2, &count2);
  bool result = count1 == count2;
  for (int i = 0; result && i < count1; i++)
    result = stbox_eq(&cells1[i], &cells2[i]) && values1[i] == values2[i];
  free(cells1); free(cells2); free(values1); free(values2);
  return result;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(host_handler);

  int counts[] = {1, 2, 400};
  int bins[] = {1, 100, 10000};
  char what[128];
  for (int k = 0; k < NUM_TYPES; k++)
    for (int c = 0; c < 3; c++)
    {
      int count = counts[c];
      void **values = malloc(sizeof(void *) * count);
      int inside = 0;
      for (int i = 0; i < count; i++)
      {
        values[i] = make_value(k, i);
        inside += (i % 37 < 18 && i % 41 < 20);
      }
      for (int b = 0; b < 3; b++)
      {
        snprintf(what, sizeof(what), "%s, %d values, %d bins", type_names[k],
          count, bins[b]);
        NDStats *stats = make_stats(k, values, count, bins[b]);
        double *shares;
        int ncells;
        STBox *cells = tspatial_stats_histogram(stats, &shares, &ncells);
        check(cells && ncells > 0, false, what);
        double sum = 0, near = 0;
        bool dims = true;
        for (int i = 0; i < ncells; i++)
        {
          sum += shares[i];
          double xmin, ymin;
          stbox_xmin(&cells[i], &xmin); stbox_ymin(&cells[i], &ymin);
          if (xmin < 18 && ymin < 20)
            near += shares[i];
          dims = dims && stbox_hasx(&cells[i]) && ! stbox_hast(&cells[i]) &&
            stbox_hasz(&cells[i]) == (k == 1) &&
            stbox_isgeodetic(&cells[i]) == (k == 2 || k == 4) &&
            stbox_srid(&cells[i]) == (k == 2 || k == 4 ? 4326 : 5676);
        }
        check(fabs(sum - count) < 0.01, false, what);
        check(dims, false, "dimensions of the cells");
        if (count == 400 && b > 0 && k != 1)
          check(near > inside / 2.0 && near < inside * 2.0, false, what);
        free(cells); free(shares);

        /* The bytes give the statistics back */
        size_t size;
        uint8 *bytes = write_stats(k, stats, &size);
        NDStats *back = read_stats(k, bytes, size);
        check(back && stats_same(stats, back), false, what);
        free_stats(k, back);
        check(memcmp(bytes, "MS\1\3", 4) == 0, false, "header");
        /* The bytes of one kind or class are not those of another */
        check(! read_stats(k < NUM_TSPATIAL ? 3 : 0, bytes, size), true,
          "class");
        check(! span_stats_deserialize(bytes, size), true, "kind");

        /* The bytes cut at every size, those with a byte more, and those with
         * an altered field */
        if (count == 2 && b == 0)
        {
          for (size_t i = 0; i < size; i++)
          {
            uint8 *cut = malloc(i ? i : 1);
            memcpy(cut, bytes, i);
            check(! read_stats(k, cut, i), true, "cut bytes");
            free(cut);
          }
          uint8 *copy = malloc(size + 1);
          memcpy(copy, bytes, size);
          copy[size] = 0;
          check(! read_stats(k, copy, size + 1), true, "a byte more");
          /* Magic, version, kind, byte order, geodetic flag, and number of
           * dimensions */
          int at[] = {0, 1, 2, 3, 4, 11, 15};
          for (int i = 0; i < 7; i++)
          {
            memcpy(copy, bytes, size);
            copy[at[i]] = 99;
            check(! read_stats(k, copy, size), true, "altered header");
          }
          /* A NaN, an infinity, a number no float4 holds, and a negative one
           * in place of the last cell */
          double wrong[] = {NAN, INFINITY, 1e300, 0.1, -1.0};
          for (int i = 0; i < 5; i++)
          {
            memcpy(copy, bytes, size);
            uint64_t bits;
            memcpy(&bits, &wrong[i], sizeof(bits));
            for (int j = 0; j < 8; j++)
              copy[size - 8 + j] = (uint8) (bits >> (8 * j));
            check(! read_stats(k, copy, size), true, "altered cell");
          }
          free(copy);
        }
        free(bytes);
        free_stats(k, stats);
      }
      for (int i = 0; i < count; i++)
        free(values[i]);
      free(values);
    }

  /* Equal values whose coordinates no float4 holds lie in one cell */
  int ncells;
  for (int k = 0; k < 2; k++)
  {
    int n = k ? 400 : 1;
    Temporal *point = tgeompoint_in("Point(0.1 0.7)@2001-01-01");
    STBox *box = tspatial_to_stbox(point);
    Temporal *points[400];
    for (int i = 0; i < n; i++)
      points[i] = point;
    NDStats *equal = tspatial_stats_make(points, n, 100);
    double *parts;
    STBox *cell = tspatial_stats_histogram(equal, &parts, &ncells);
    check(cell && ncells == 1 && parts[0] == n &&
      contains_stbox_stbox(&cell[0], box), false, "equal values");
    free(cell); free(parts); free(box); free(point);
    tspatial_stats_free(equal);
  }

  /* The cells are geodetic when the boxes of the values are, whatever the
   * type of the values: those of a geodetic pose and of an S2 cell are, and
   * those of another pose are not */
  Temporal *geodetic[3] = {
    tpose_in("SRID=4326;Pose(Point(8 47), 0.5)@2001-01-01"),
    tpose_in("SRID=4326;GeodPose(Point(8 47), 0.5)@2001-01-01"),
    ts2cell_in("47c3c3@2001-01-01")};
  for (int i = 0; i < 3; i++)
  {
    NDStats *one = tspatial_stats_make(&geodetic[i], 1, 100);
    size_t len;
    uint8 *buf = tspatial_stats_serialize(one, &len);
    NDStats *read = tspatial_stats_deserialize(buf, len);
    double *parts;
    STBox *cell = tspatial_stats_histogram(read, &parts, &ncells);
    STBox *box = tspatial_to_stbox(geodetic[i]);
    check(cell && stbox_isgeodetic(&cell[0]) == stbox_isgeodetic(box) &&
      stbox_isgeodetic(box) == (i > 0) &&
      overlaps_stbox_stbox(&cell[0], box), false, "geodetic cells");
    free(cell); free(parts); free(box); free(buf);
    tspatial_stats_free(one); tspatial_stats_free(read);
  }
  for (int i = 0; i < 3; i++)
    free(geodetic[i]);

  /* The bytes of more cells than a float4 counts, whose size is the one the
   * cells need, and those whose counts contradict each other */
  Temporal *cellpoint = make_value(0, 1);
  NDStats *small = tspatial_stats_make(&cellpoint, 1, 1);
  size_t small_size;
  uint8 *small_bytes = tspatial_stats_serialize(small, &small_size);
  size_t big_size = small_size + ((size_t) 4097 * 4097 - 1) * 8;
  uint8 *big = calloc(big_size, 1);
  memcpy(big, small_bytes, small_size);
  /* The number of cells of the two dimensions, 4097 = 0x1001 */
  big[19] = big[55] = 0x01; big[20] = big[56] = 0x10;
  check(! tspatial_stats_deserialize(big, big_size), true, "too many cells");
  free(big);
  /* The number of values in the histogram is the fourth of the counts */
  memset(&small_bytes[91 + 3 * 8], 0, 8);
  check(! tspatial_stats_deserialize(small_bytes, small_size), true,
    "no value in the histogram");
  free(small_bytes); free(cellpoint);
  tspatial_stats_free(small);

  /* The planar and the geodetic poses do not mix, and the geodetic ones do
   * whatever their subtype */
  Temporal *poses[3] = {
    tpose_in("SRID=4326;GeodPose(Point(8 47), 0.5)@2001-01-01"),
    tpose_in("SRID=4326;[GeodPose(Point(8 47), 0.5)@2001-01-01, "
      "GeodPose(Point(9 48), 0.5)@2001-01-02]"),
    tpose_in("SRID=4326;Pose(Point(8 47), 0.5)@2001-01-01")};
  NDStats *mixed = tspatial_stats_make(poses, 2, 100);
  check(mixed != NULL, false, "an instant and a sequence of geodetic poses");
  tspatial_stats_free(mixed);
  check(! tspatial_stats_make(poses, 3, 100), true,
    "planar and geodetic poses");
  for (int i = 0; i < 3; i++)
    free(poses[i]);

  /* The first three counts are the numbers of values in the table, in the
   * sample, and with a box: an empty geometry is in the first two */
  const GSERIALIZED *some[3] = {make_value(3, 1),
    geom_in("SRID=5676;Point empty", -1), make_value(3, 2)};
  NDStats *partial = geo_stats_make(some, 3, 1);
  size_t partial_size;
  uint8 *partial_bytes = geo_stats_serialize(partial, &partial_size);
  const uint8 numbers[24] = {0, 0, 0, 0, 0, 0, 0x08, 0x40, /* 3.0 */
    0, 0, 0, 0, 0, 0, 0x08, 0x40, 0, 0, 0, 0, 0, 0, 0, 0x40 /* 2.0 */};
  check(memcmp(&partial_bytes[91], numbers, 24) == 0, false,
    "empty geometries are counted");
  /* The box of a geometry is not geodetic */
  partial_bytes[11] = 1;
  check(! geo_stats_deserialize(partial_bytes, partial_size), true,
    "geodetic boxes of geometries");
  free(partial_bytes); geo_stats_free(partial);
  for (int i = 0; i < 3; i++)
    free((void *) some[i]);

  /* Empty geometries have no box and give statistics without cells */
  const GSERIALIZED *empty[1] = {geom_in("Point empty", -1)};
  NDStats *stats = geo_stats_make(empty, 1, 100);
  double *shares;
  int count;
  size_t size;
  check(stats && ! tspatial_stats_histogram(stats, &shares, &count) &&
    count == 0 && ! shares, false, "empty geometry");
  uint8 *bytes = geo_stats_serialize(stats, &size);
  NDStats *back = geo_stats_deserialize(bytes, size);
  check(back && stats_same(stats, back), false, "bytes without cells");
  geo_stats_free(back); geo_stats_free(stats); free(bytes);

  /* Invalid arguments */
  Temporal *point = make_value(0, 1), *other = make_value(2, 1);
  Temporal *srid = tgeompoint_in("SRID=3857;Point(1 1)@2001-01-01");
  Temporal *number = tint_in("1@2001-01-01");
  Temporal *types[2] = {point, other}, *srids[2] = {point, srid};
  Temporal *missing[2] = {point, NULL};
  GSERIALIZED *geom = make_value(3, 1), *geog = make_value(4, 1);
  const GSERIALIZED *geos[2] = {geom, geog};
  check(! tspatial_stats_make(NULL, 1, 10), true, "no array");
  check(! tspatial_stats_make(types, 0, 10), true, "empty array");
  check(! tspatial_stats_make(types, 1, 0), true, "no bins");
  check(! tspatial_stats_make(types, 2, 10), true, "mixed types");
  check(! tspatial_stats_make(srids, 2, 10), true, "mixed SRIDs");
  check(! tspatial_stats_make(missing, 2, 10), true, "a NULL value");
  check(! tspatial_stats_make(&number, 1, 10), true, "not a spatial type");
  check(! geo_stats_make(NULL, 1, 10), true, "no array of geometries");
  check(! geo_stats_make(geos, 2, 10), true, "a geometry and a geography");
  check(! tspatial_stats_histogram(NULL, &shares, &count), true,
    "cells of NULL");
  check(! tspatial_stats_serialize(NULL, &size), true, "bytes of NULL");
  check(! tspatial_stats_deserialize(NULL, 0), true, "statistics of NULL");
  tspatial_stats_free(NULL); geo_stats_free(NULL);
  check(true, false, "free of NULL");
  free(point); free(other); free(srid); free(number); free(geom); free(geog);
  free((void *) empty[0]);

  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
