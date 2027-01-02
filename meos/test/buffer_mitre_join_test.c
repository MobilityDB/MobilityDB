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
 * @brief The mitre-join buffer of polygons and lines by their exact offset
 * curves
 * @details The buffer of a polygon with mitre joins is the polygon, the
 * rectangle each edge sweeps away from it by the distance and, at each
 * vertex turning away from it, the corner the two offsets make up to their
 * crossing; where the crossing lies further from the vertex than the limit
 * times the distance, the corner is cut by the line square to the bisector
 * at that distance, and where that cut falls behind the chord between the
 * two offsets the join is the chord. The area of such a buffer has a closed
 * form where the polygon is a square, the crossing lying at the square root
 * of 2 times the distance from each vertex: with the default limit 5 the
 * square grown by the distance on every side, with the limit 1.2 that
 * square less four right isosceles triangles of height the square root of
 * 2 less 1.2, and with the limit 0.5 the bevel-join buffer, the square, its
 * perimeter times the distance and four triangles of half the square of
 * the distance. The buffers below answer it, with a hole the buffer leaves
 * open as the square of side less twice the distance and two squares
 * apart, a buffer of two surfaces.
 *
 * A thin triangle of base 1 and height h has a tip whose two edges nearly
 * turn back on each other, cut at 5 times the distance past it: the area
 * tends to that of the rectangle from -1 to 6 by -1 to 1 as h tends to 0,
 * and is computed below with 60 digits.
 *
 * The vertex of a pentagon 4 by 3 that turns by 1.4e-12 is cut at the
 * distance itself under the limit 1. The two ends of the cut written in the
 * wrong order make the outline double back, which its perimeter tells,
 * computed with 80 digits.
 *
 * A point just within the cut of a corner past the limit lies in the
 * buffer. The buffer of a line is the strips of its segments, the corners on
 * the outer side of its turns and its caps, of a closed form where it turns
 * at a right angle, and its corner between two edges of one length is where
 * the tangent of half the turn puts it.
 *
 * To compile and run:
 * @code
 * gcc -Wall -g -I/usr/local/include -o buffer_mitre_join_test \
 *   buffer_mitre_join_test.c -L/usr/local/lib -lmeos -lm
 * ./buffer_mitre_join_test
 * @endcode
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

/* The buffer of @p wkt by 1 with the parameters @p params, as #buffer_area_is
 * of buffer_bevel_join_test.c takes the bevel one, asserted to have the area
 * @p area */
static void
buffer_area_is(const char *label, const char *wkt, const char *params,
  double area)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  assert(geo != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, 1.0, params);
  assert(buf != NULL);
  assert(meos_errno() == 0);
  double got = geom_area(buf);
  printf("area of geom_buffer(%s, %s): %.15g, closed form %.15g\n", label,
    params, got, area);
  assert(fabs(got - area) <= 1e-12 * area);
  free(geo); free(buf);
  return;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* A square of side 10 by 1: the square of side 12 */
  buffer_area_is("an axis-aligned square",
    "Polygon((0 0,10 0,10 10,0 10,0 0))", "join=mitre", 144.0);
  buffer_area_is("a square off the binary grid",
    "Polygon((0.1 0.1,10.1 0.1,10.1 10.1,0.1 10.1,0.1 0.1))", "join=mitre",
    144.0);
  /* The hole of side 4 eroded by 1 is the square of side 2 */
  buffer_area_is("a square with a hole the buffer leaves open",
    "Polygon((0 0,10 0,10 10,0 10,0 0),(3 3,3 7,7 7,7 3,3 3))", "join=mitre",
    140.0);
  buffer_area_is("two squares apart",
    "MultiPolygon(((0 0,1 0,1 1,0 1,0 0)),((10 0,11 0,11 1,10 1,10 0)))",
    "join=mitre", 18.0);
  /* A right triangle with two sides of 4: its area 8, its perimeter
   * 8 + 4 sqrt(2) and the cotangents of half its angles, 3 + 2 sqrt(2), as a
   * polygon, a triangle and in a TIN, and a square as a polyhedral surface */
  const double triangle = 19.0 + 6.0 * sqrt(2.0);
  buffer_area_is("a right triangle as a polygon",
    "Polygon((0 0,4 0,0 4,0 0))", "join=mitre", triangle);
  buffer_area_is("a right triangle", "Triangle((0 0,4 0,0 4,0 0))",
    "join=mitre", triangle);
  buffer_area_is("two triangles apart",
    "Tin(((0 0,4 0,0 4,0 0)),((20 0,24 0,20 4,20 0)))", "join=mitre",
    2.0 * triangle);
  buffer_area_is("a square as a polyhedral surface",
    "PolyhedralSurface(((0 0,2 0,2 2,0 2,0 0)))", "join=mitre", 16.0);
  /* The limit 1.2 cuts each corner, the triangle beyond the cut of height
   * sqrt(2) - 1.2 and base twice that */
  double h = sqrt(2.0) - 1.2;
  buffer_area_is("an axis-aligned square",
    "Polygon((0 0,10 0,10 10,0 10,0 0))", "join=mitre mitre_limit=1.2",
    144.0 - 4.0 * h * h);
  /* The limit 0.5 puts the cut behind the chord: the bevel join */
  buffer_area_is("an axis-aligned square",
    "Polygon((0 0,10 0,10 10,0 10,0 0))", "join=mitre mitre_limit=0.5",
    142.0);
  /* A line turning once: two strips of area 20 sharing a unit square, the
   * unit square of its corner, the limit 1.2 cutting the same triangle from
   * it, and a strip of area 2 past each end under square caps */
  buffer_area_is("a line turning once", "Linestring(0 0,10 0,10 10)",
    "endcap=flat join=mitre", 40.0);
  buffer_area_is("a line turning once", "Linestring(0 0,10 0,10 10)",
    "endcap=flat join=mitre mitre_limit=1.2", 40.0 - h * h);
  buffer_area_is("a line turning once", "Linestring(0 0,10 0,10 10)",
    "endcap=square join=mitre", 44.0);

  /* The corner between two edges of length sqrt(29) lies at half that
   * length from their vertex, at x = 1 - sqrt(29) / 2, -1.69: a point on
   * each side of it */
  static const struct {const char *wkt; bool in;} corner[] = {
    {"Point(-1.69 2)", true}, {"Point(-1.70 2)", false}};
  GSERIALIZED *line = geom_in("Linestring(6 0,1 2,6 4,1 0,2 5)", -1);
  assert(line != NULL);
  meos_errno_reset();
  GSERIALIZED *lbuf = geom_buffer(line, 1.0, "endcap=square join=mitre");
  assert(lbuf != NULL);
  assert(meos_errno() == 0);
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *p = geom_in(corner[i].wkt, -1);
    assert(p != NULL);
    bool within = geom_contains(lbuf, p);
    printf("geom_buffer(a line with edges of one length, 1, join=mitre) "
      "contains %s: %d\n", corner[i].wkt, within);
    assert(within == corner[i].in);
    free(p);
  }
  free(line); free(lbuf);

  /* A thin tip, cut 5 past its vertex however thin it is */
  buffer_area_is("a triangle of height 1e-4",
    "Polygon((0 0,1 0,0 1e-4,0 0))", "join=mitre", 13.99895002250325);
  buffer_area_is("a triangle of height 1e-6",
    "Polygon((0 0,1 0,0 1e-6,0 0))", "join=mitre", 13.999989500002251);
  buffer_area_is("a triangle of height 1e-8",
    "Polygon((0 0,1 0,0 1e-8,0 0))", "join=mitre", 13.999999895);
  buffer_area_is("a triangle of height 1e-12",
    "Polygon((0 0,1 0,0 1e-12,0 0))", "join=mitre", 13.9999999999895);

  /* A nearly straight vertex cut at the distance itself */
  GSERIALIZED *bent = geom_in("Polygon((0 0,"
    "3.9997087465981536 -0.04826947675527972,"
    "4.035910854164613 2.9515120831933355,"
    "1.0433390381249097 2.9876271817839593,"
    "0.03620210756645979 2.999781559948615,0 0))", -1);
  assert(bent != NULL);
  GSERIALIZED *cut = geom_buffer(bent, 1.0, "join=mitre mitre_limit=1.0");
  assert(cut != NULL);
  double perimeter = geom_perimeter(cut);
  printf("perimeter of the buffer of a pentagon with a nearly straight vertex: "
    "%.17g, with 80 digits 20.627416997969274\n", perimeter);
  assert(fabs(perimeter - 20.627416997969274) <= 1e-12 * perimeter);
  free(bent); free(cut);

  /* A point just within the cut of a corner past the limit 5, buffered by
   * 0.05 */
  GSERIALIZED *geo = geom_in("Polygon((1.0194798976153414 1.2836521331883599,"
    "1.7589914395902062 3.4300899295599172,"
    "-1.2605572437044825 -0.083268549662475516,"
    "-3.0248812873102433 -1.3364087455811977,"
    "0.42620734165304719 -3.2451434894663729,"
    "0.48863640821737786 -0.44402847036568627,"
    "0.76154220720116539 -0.52688660852531788,"
    "1.0194798976153414 1.2836521331883599))", -1);
  GSERIALIZED *pt = geom_in("Point(1.8820712935747888 3.6476989235171664)",
    -1);
  assert(geo != NULL && pt != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, 0.05, "join=mitre");
  assert(buf != NULL);
  assert(meos_errno() == 0);
  bool in = geom_contains(buf, pt);
  printf("geom_buffer(a ring with a corner past the limit, 0.05, join=mitre) "
    "contains the point within its cut: %d\n", in);
  assert(in);
  free(geo); free(pt); free(buf);

  printf("buffer_mitre_join_test: every buffer of the area of its closed "
    "form, the point within the cut in it\n");
  meos_finalize();
  return 0;
}
