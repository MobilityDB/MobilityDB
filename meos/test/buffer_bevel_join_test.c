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
 * @brief The bevel-join buffer of polygons and lines by their exact offset
 * curves
 * @details The buffer of a polygon with bevel joins is the polygon, the
 * rectangle each edge sweeps away from it by the distance and the triangle
 * each vertex turning away from it makes with the ends of its two offsets.
 * The area of such a buffer has a closed form where the polygon is a
 * square: the square, its perimeter times the distance and four triangles
 * of half the square of the distance. The buffers below answer it: the
 * square at the origin and off the binary grid, a hole the buffer closes
 * exactly, a hole it leaves open as the square of side less twice the
 * distance, and two squares apart, a buffer of two surfaces. So has that of a
 * line turning at a right angle, the strips of its segments, the triangle on
 * the outer side of its turn and the halves of the discs about its ends, of
 * two such lines, and of a collection of a point, a line and a square.
 *
 * A point lying in the rectangle of an edge arriving at a vertex where the
 * ring turns towards the offsets, which the chord between the two offsets
 * there would leave out of the region the curves wind around, lies in the
 * buffer.
 *
 * The buffers of lines and of a half circle with square caps, under bevel and
 * mitre joins, have closed forms too.
 *
 * To compile and run:
 * @code
 * gcc -Wall -g -I/usr/local/include -o buffer_bevel_join_test \
 *   buffer_bevel_join_test.c -L/usr/local/lib -lmeos -lm
 * ./buffer_bevel_join_test
 * @endcode
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

/* The buffer of @p wkt by 1 with bevel joins, as #buffer_area_is of
 * buffer_round_join_test.c takes the round one, asserted to have the area
 * @p area */
static void
buffer_area_is(const char *label, const char *wkt, double area)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  assert(geo != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, 1.0, "join=bevel");
  assert(buf != NULL);
  assert(meos_errno() == 0);
  double got = geom_area(buf);
  printf("area of geom_buffer(%s, join=bevel): %.15g, closed form %.15g\n",
    label, got, area);
  assert(fabs(got - area) <= 1e-12 * area);
  free(geo); free(buf);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* A square of side 10 by 1: its area, its perimeter by 1 and four
   * triangles of area 1/2 */
  buffer_area_is("an axis-aligned square",
    "Polygon((0 0,10 0,10 10,0 10,0 0))", 142.0);
  buffer_area_is("a square off the binary grid",
    "Polygon((0.1 0.1,10.1 0.1,10.1 10.1,0.1 10.1,0.1 0.1))", 142.0);
  buffer_area_is("a square whose hole the buffer closes exactly",
    "Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))", 142.0);
  /* The hole of side 4 eroded by 1 is the square of side 2 */
  buffer_area_is("a square with a hole the buffer leaves open",
    "Polygon((0 0,10 0,10 10,0 10,0 0),(3 3,3 7,7 7,7 3,3 3))", 138.0);
  buffer_area_is("two squares apart",
    "MultiPolygon(((0 0,1 0,1 1,0 1,0 0)),((10 0,11 0,11 1,10 1,10 0)))",
    14.0);
  /* Two strips of area 20 sharing a unit square, the triangle of the join
   * and the halves of two discs about the ends */
  buffer_area_is("a line turning once", "Linestring(0 0,10 0,10 10)",
    39.5 + M_PI);
  buffer_area_is("two lines apart",
    "MultiLinestring((0 0,10 0,10 10),(20 0,30 0,30 10))",
    2.0 * (39.5 + M_PI));
  buffer_area_is("a point, a line and a square apart",
    "GeometryCollection(Point(20 0),Linestring(0 0,10 0,10 10),"
    "Polygon((30 0,40 0,40 10,30 10,30 0)))", 181.5 + 2.0 * M_PI);

  /* A square cap goes on past the end of a line or a curve by the distance:
   * the line of length 10 is a rectangle of 12 by 2, the one turning by a
   * right angle two rectangles of 11 by 2 sharing a square of side 1 with the
   * triangle of the join, and the half circle of radius 10 half a ring with a
   * rectangle of 1 by 2 at each end */
  const struct { const char *wkt, *params; double area; } capped[] = {
    {"Linestring(0 0,10 0)", "endcap=square join=bevel", 24.0},
    {"Linestring(0 0,10 0)", "endcap=square join=mitre", 24.0},
    {"Linestring(0 0,10 0,10 10)", "endcap=square join=bevel", 43.5},
    {"Circularstring(10 0,0 10,-10 0)", "endcap=square join=bevel",
      20.0 * M_PI + 4.0},
    {"Circularstring(10 0,0 10,-10 0)", "endcap=square join=mitre",
      20.0 * M_PI + 4.0}};
  for (int i = 0; i < 5; i++)
  {
    GSERIALIZED *line = geom_in(capped[i].wkt, -1);
    assert(line != NULL);
    GSERIALIZED *buf = geom_buffer(line, 1.0, capped[i].params);
    assert(buf != NULL);
    double got = geom_area(buf);
    printf("area of geom_buffer(%s, %s): %.15g, closed form %.15g\n",
      capped[i].wkt, capped[i].params, got, capped[i].area);
    assert(fabs(got - capped[i].area) <= 1e-12 * capped[i].area);
    free(line); free(buf);
  }

  /* A point 0.087 within the rectangle of an edge of a ring turning towards
   * its offsets at the next vertex, buffered by 2 */
  GSERIALIZED *geo = geom_in("Polygon((6400001.7205346785 6400001.3467180617,"
    "6400000.9897081889 6400001.4495475814,6400000.186594327 6400003.5467610229,"
    "6399999.8360069469 6400000.6551150624,6399998.0836987533 6399999.4428638034,"
    "6400001.7205346785 6400001.3467180617))", -1);
  GSERIALIZED *pt = geom_in("Point(6400002.273202225 6400002.251420827)", -1);
  assert(geo != NULL && pt != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, 2.0, "join=bevel");
  assert(buf != NULL);
  assert(meos_errno() == 0);
  bool in = geom_contains(buf, pt);
  printf("geom_buffer(a ring turning towards its offsets, 2, join=bevel) "
    "contains the point in the rectangle of its edge: %d\n", in);
  assert(in);
  free(geo); free(pt); free(buf);

  printf("buffer_bevel_join_test: every buffer of the area of its closed "
    "form, the point of the rectangle within it\n");
  meos_finalize();
  return 0;
}
