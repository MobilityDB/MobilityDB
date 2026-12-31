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
 * @brief Test the points of a geography and the positions along it
 * @details The functions that extract the points of a value build them from
 * its coordinates. The program verifies that those of a geography are a
 * geography and those of a geometry a geometry, with and without Z, that they
 * keep their coordinates and their SRID, and that an index out of range
 * answers NULL. The positions at a fraction of the length of a geography line,
 * the part between two fractions, the fraction of a position and the
 * time-weighed centroid are those on the sphere, not those in the plane of the
 * degrees. The positions along a geometry line of length zero are all its end,
 * and an empty line of a multiline has no part.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geography_points_test geography_points_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

/* Compare a value with the one read from a text, its kind included, and free
 * it */
static void
check(GSERIALIZED *gs, const char *expected, bool geodetic)
{
  assert(gs); assert(meos_errno() == 0);
  GSERIALIZED *exp = geodetic ?
    geog_in(expected, -1) : geom_in(expected, -1);
  size_t size;
  char *str = geo_as_ewkt(gs, 6, &size);
  printf("%s %s\n", FLAGS_GET_GEODETIC(gs->gflags) ? "geography" : "geometry",
    str);
  assert((FLAGS_GET_GEODETIC(gs->gflags) != 0) == geodetic);
  assert(geo_same(gs, exp));
  meos_free(str); meos_free(exp); meos_free(gs);
  return;
}

/* Extract the points of a line of two points with each function */
static void
points(const char *line, const char *multi, const char *first,
  const char *last, bool geodetic)
{
  GSERIALIZED *gs = geodetic ? geog_in(line, -1) : geom_in(line, -1);
  check(geo_points(gs), multi, geodetic);
  check(line_point_n(gs, 1), first, geodetic);
  check(line_point_n(gs, -1), last, geodetic);
  int count;
  GSERIALIZED **array = geo_pointarr(gs, &count);
  assert(array); assert(count == 2);
  check(array[0], first, geodetic);
  check(array[1], last, geodetic);
  meos_free(array);
  /* No point has these numbers */
  assert(! line_point_n(gs, 3)); assert(! line_point_n(gs, -3));
  meos_free(gs);
  return;
}

/* Compare a geography with the one read from a text, at six decimals */
static void
check_round(GSERIALIZED *gs, const char *expected)
{
  assert(gs); assert(meos_errno() == 0);
  assert(FLAGS_GET_GEODETIC(gs->gflags));
  size_t size;
  char *str = geo_as_text(gs, 6, &size);
  printf("%s\n", str);
  assert(strcmp(str, expected) == 0);
  meos_free(str); meos_free(gs);
  return;
}

/* Positions along a geography line and centroid of a moving point */
static void
positions(void)
{
  GSERIALIZED *line = geog_in("Linestring(0 60,90 60)", -1);
  GSERIALIZED *linez = geog_in("Linestring Z(0 0 10,10 0 20)", -1);
  GSERIALIZED *equator = geog_in("Linestring(0 0,10 0)", -1);
  check_round(line_interpolate_point(line, 0.5, false, true),
    "POINT(45 67.792346)");
  check_round(line_interpolate_point(line, 0.5, false, false),
    "POINT(45 67.792346)");
  check_round(line_interpolate_point(linez, 0.5, false, true),
    "POINT Z (5 0 15)");
  check_round(line_interpolate_point(equator, 0.25, true, true),
    "MULTIPOINT((2.5 0),(5 0),(7.5 0),(10 0))");
  check_round(line_substring(line, 0.5, 1.0, true),
    "LINESTRING(45 67.792346,90 60)");
  check_round(line_substring(line, 0.5, 0.5, true), "POINT(45 67.792346)");
  GSERIALIZED *point = geog_in("Point(45 80)", -1);
  assert(fabs(line_locate_point(line, point, true) - 0.5) < 1e-9);
  assert(fabs(line_locate_point(line, point, false) - 0.5) < 1e-9);
  meos_free(line); meos_free(linez); meos_free(equator); meos_free(point);
  /* The first edge is one position, which two longitudes state */
  line = geog_in("Linestring(180 0,-180 0,-170 0)", -1);
  point = geog_in("Point(180 0)", -1);
  assert(line_locate_point(line, point, true) == 0.0);
  meos_free(line); meos_free(point);
  /* An empty line of a multiline has no part */
  line = geog_in("MultiLinestring((0 0,1 0),empty,(2 0,3 0))", -1);
  check_round(line_substring(line, 0.25, 0.75, true),
    "MULTILINESTRING((0.5 0,1 0),(2 0,2.5 0))");
  meos_free(line);
  Temporal *temp = tgeogpoint_in(
    "[Point(170 0)@2001-01-01, Point(-160 0)@2001-01-02]");
  check_round(tpoint_twcentroid(temp), "POINT(-175 0)");
  meos_free(temp);
  return;
}

/* Positions along a line of the plane */
static void
planar_positions(void)
{
  /* Every point of a line of length zero is its end */
  GSERIALIZED *line = geom_in("Linestring(1 1,1 1)", -1);
  check(line_interpolate_point(line, 0.25, true, true),
    "MultiPoint(1 1,1 1,1 1,1 1)", false);
  check(line_interpolate_point(line, 0.25, false, true), "Point(1 1)", false);
  meos_free(line);
  line = geom_in("Linestring Z(1 1 2,1 1 5)", -1);
  check(line_interpolate_point(line, 0.5, true, true),
    "MultiPoint Z(1 1 5,1 1 5)", false);
  meos_free(line);
  line = geom_in("Linestring(0 0,10 0)", -1);
  check(line_interpolate_point(line, 0.25, true, true),
    "MultiPoint(2.5 0,5 0,7.5 0,10 0)", false);
  meos_free(line);
  /* An empty line of a multiline has no part */
  line = geom_in("MultiLinestring((0 0,2 0),empty,(5 0,7 0))", -1);
  check(line_substring(line, 0.25, 0.75, true),
    "MultiLinestring((1 0,2 0),(5 0,6 0))", false);
  meos_free(line);
  return;
}

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  points("Linestring(0 60,90 60)", "Multipoint(0 60,90 60)", "Point(0 60)",
    "Point(90 60)", true);
  points("Linestring Z(0 60 1,90 60 2)", "Multipoint Z(0 60 1,90 60 2)",
    "Point Z(0 60 1)", "Point Z(90 60 2)", true);
  points("SRID=4326;Linestring(0 60,90 60)", "SRID=4326;Multipoint(0 60,90 60)",
    "SRID=4326;Point(0 60)", "SRID=4326;Point(90 60)", false);
  points("Linestring Z(0 60 1,90 60 2)", "Multipoint Z(0 60 1,90 60 2)",
    "Point Z(0 60 1)", "Point Z(90 60 2)", false);

  positions();
  planar_positions();

  meos_finalize();
  printf("geography_points_test: OK\n");
  return 0;
}
