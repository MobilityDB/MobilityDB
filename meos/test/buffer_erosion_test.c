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
 * @brief The buffer of a surface by a negative or a zero distance
 * @details A negative distance answers the erosion of a surface, the points it
 * holds that lie at least the distance from its boundary, and a zero distance
 * the surface itself. A curve polygon and a multisurface are eroded as a
 * polygon is: a square written as either, a disc, a ring between two circles,
 * a half disc and two surfaces apart have erosions of a closed form. The
 * erosion of a surface that a circle of the distance covers is empty, and so
 * is that of a geometry holding no surface. A distance or a surface with no
 * exact answer is refused as a feature the buffer does not support: a curve
 * polygon with mitre or bevel joins, one enclosing no area, a triangle, and a
 * collection holding a surface.
 * With bevel or mitre joins each vertex turning into a polygon takes its
 * corner piece out of it, so a hole grows as the polygon it bounds does.
 *
 * To compile and run:
 * @code
 * gcc -Wall -g -I/usr/local/include -o buffer_erosion_test \
 *   buffer_erosion_test.c -L/usr/local/lib -lmeos -lm
 * ./buffer_erosion_test
 * @endcode
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

#define SQUARE "(0 0,2 0,2 2,0 2,0 0)"
#define DISC "CircularString(5 0,0 5,-5 0,0 -5,5 0)"
#define HOLE "CircularString(1 0,0 1,-1 0,0 -1,1 0)"
#define APART "MultiSurface(CurvePolygon(" DISC \
  "),((10 0,12 0,12 2,10 2,10 0)))"

/* The buffer of @p wkt by @p size in the style @p params, asserted to be
 * answered with the area @p area, as #buffer_area_is of
 * buffer_round_join_test.c, or refused where the area is negative */
static void
erosion_area_is(const char *wkt, double size, const char *params, double area)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  assert(geo != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, size, params);
  int err = meos_errno();
  double got = buf ? geom_area(buf) : -1.0;
  printf("geom_buffer(%s, %g, \"%s\"): errno %d, area %.15g, "
    "closed form %.15g\n", wkt, size, params, err, got, area);
  if (area < 0.0)
  {
    assert(buf == NULL);
    assert(err == MEOS_ERR_FEATURE_NOT_SUPPORTED);
  }
  else
  {
    assert(buf != NULL);
    assert(err == 0);
    assert(fabs(got - area) <= 1e-12 * fmax(area, 1.0));
  }
  meos_free(geo); meos_free(buf);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();
  const double pi = 3.14159265358979323846;

  /* A square of side 2, as a polygon, a curve polygon and a multisurface */
  erosion_area_is("Polygon(" SQUARE ")", -0.1, "", 3.24);
  erosion_area_is("CurvePolygon(" SQUARE ")", -0.1, "", 3.24);
  erosion_area_is("CurvePolygon(CompoundCurve((2 0,0 0,0 2),(0 2,2 2,2 0)))",
    -0.1, "", 3.24);
  erosion_area_is("MultiSurface((" SQUARE "))", -0.1, "", 3.24);
  erosion_area_is("CurvePolygon(" SQUARE ")", 0.0, "", 4.0);
  erosion_area_is("CurvePolygon(" SQUARE ")", -1.5, "", 0.0);

  /* A disc of radius 5, whole, and with a hole of radius 1 about its centre */
  erosion_area_is("CurvePolygon(" DISC ")", 0.0, "", 25.0 * pi);
  erosion_area_is("CurvePolygon(" DISC ")", -1.0, "", 16.0 * pi);
  erosion_area_is("CurvePolygon(" DISC ")", -5.0, "", 0.0);
  erosion_area_is("CurvePolygon(" DISC ")", -6.0, "", 0.0);
  erosion_area_is("CurvePolygon(" DISC "," HOLE ")", -1.0, "", 12.0 * pi);
  erosion_area_is("CurvePolygon(" DISC "," HOLE ")", -2.5, "", 0.0);

  /* A half disc of radius 1 by 0.1, walked either way: the part above 0.1 of
   * the disc of radius 0.9 */
  const double h = 0.1 / 0.9;
  const double half = 0.81 * (acos(h) - h * sqrt(1.0 - h * h));
  erosion_area_is("CurvePolygon(CompoundCurve(CircularString(-1 0,0 1,1 0),"
    "(1 0,-1 0)))", -0.1, "", half);
  erosion_area_is("CurvePolygon(CompoundCurve((-1 0,1 0),"
    "CircularString(1 0,0 1,-1 0)))", -0.1, "", half);

  /* A disc and a square apart, and at a distance the disc alone outlasts */
  erosion_area_is(APART, 0.0, "", 25.0 * pi + 4.0);
  erosion_area_is(APART, -0.5, "", 20.25 * pi + 1.0);
  erosion_area_is(APART, -1.0, "", 16.0 * pi);

  /* No surface, so nothing to erode */
  erosion_area_is("Linestring(0 0,1 1)", -0.1, "", 0.0);
  erosion_area_is("GeometryCollection(Point(9 9),Linestring(0 0,1 1))", -0.1,
    "", 0.0);

  /* A square of side 10 with a square hole standing on a corner, of side
   * sqrt(2), whose grown outline touches the shrunk square at one point of each
   * of its four sides in turn, and of two at once */
  #define BOX10 "(0 0,10 0,10 10,0 10,0 0)"
  const double grown = 2.0 + 2.0 * sqrt(2.0) + pi / 4.0;
  erosion_area_is("Polygon(" BOX10 ",(8 4,9 5,8 6,7 5,8 4))", -0.5, "",
    81.0 - grown);
  erosion_area_is("Polygon(" BOX10 ",(2 4,3 5,2 6,1 5,2 4))", -0.5, "",
    81.0 - grown);
  erosion_area_is("Polygon(" BOX10 ",(5 7,6 8,5 9,4 8,5 7))", -0.5, "",
    81.0 - grown);
  erosion_area_is("Polygon(" BOX10 ",(5 1,6 2,5 3,4 2,5 1))", -0.5, "",
    81.0 - grown);
  erosion_area_is("Polygon(" BOX10 ",(8 7,9 8,8 9,7 8,8 7))", -0.5, "",
    81.0 - grown);
  /* A hole of 2 by 4 at twice the distance from two sides, whose
   * grown outline touches each of them along a segment */
  erosion_area_is("Polygon(" BOX10 ",(9 9,7 9,7 5,9 5,9 9))", -0.5, "",
    81.0 - 14.0 - pi / 4.0);
  /* An L of area 12 and perimeter 16 by 0.3 with each join: the strips of its
   * edges overlap in the square of side 0.3 at five vertices, and its vertex
   * turning inward takes that square whole with a mitre join, half of it with
   * a bevel join, and the square less the triangle beyond the cut at 0.3, of
   * height 0.3 (sqrt(2) - 1) and base twice that, at the limit 1 */
  #define ELL "Polygon((0 0,4 0,4 2,2 2,2 4,0 4,0 0))"
  const double h1 = sqrt(2.0) - 1.0;
  erosion_area_is(ELL, -0.3, "join=mitre", 7.56);
  erosion_area_is(ELL, -0.3, "join=bevel", 7.605);
  erosion_area_is(ELL, -0.3, "join=mitre mitre_limit=1",
    7.56 + 0.09 * h1 * h1);
  /* A square of side 10 by 1 with a hole of side 2, which grows by its strips
   * of area 8 and its corners; by 2 the bevelled hole touches the contracted
   * square, whose four corners it leaves, and by 3 nothing is left */
  #define HOLED "Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,6 4,6 6,4 6,4 4))"
  erosion_area_is(HOLED, -1.0, "join=mitre", 48.0);
  erosion_area_is(HOLED, -1.0, "join=bevel", 50.0);
  erosion_area_is(HOLED, -1.0, "join=mitre mitre_limit=1",
    48.0 + 4.0 * h1 * h1);
  erosion_area_is(HOLED, -2.0, "join=bevel", 8.0);
  erosion_area_is(HOLED, -3.0, "join=mitre", 0.0);
  /* Two squares of side 3 joined by a corridor of width 1, which 0.6 closes:
   * the square of side 1.8 of each, and under bevel joins the triangle of
   * area 1/4 between the corners of each mouth */
  #define CORRIDOR "(0 0,3 0,3 1,5 1,5 0,8 0,8 3,5 3,5 2,3 2,3 3,0 3,0 0)"
  erosion_area_is("Polygon(" CORRIDOR ")", -0.6, "join=mitre", 6.48);
  erosion_area_is("Polygon(" CORRIDOR ")", -0.6, "join=bevel", 6.98);
  /* A square beside a sliver thinner than the distance, whose strips reach
   * across the gap and erode the sliver alone */
  erosion_area_is("MultiPolygon((" SQUARE "),"
    "((2.01 0,2.03 0,2.03 2,2.01 2,2.01 0)))", -0.3, "join=mitre", 1.96);
  erosion_area_is("MultiPolygon((" SQUARE "),((3 0,5 0,5 2,3 2,3 0)))", -0.5,
    "join=bevel", 2.0);
  /* The corridor closes into two surfaces beside a third one */
  erosion_area_is("MultiPolygon((" CORRIDOR "),"
    "((20 0,22 0,22 2,20 2,20 0)))", -0.6, "join=mitre", 7.12);
  erosion_area_is("Polygon(" SQUARE ")", -1.0, "join=mitre", 0.0);
  /* A slit only as wide as the rounding of its vertices, whose second edge is
   * shorter than the distance: the offset of that edge starts at the cut corner
   * of the tip, past the end of the edge, and meets the next offset there. The
   * areas are those the strips of the edges and the corners leave */
  #define SLIT "(-2.5 -5.2,2.2 5.6,2.655814194587886 4.313114670105287," \
    "2.71467407969755 3.599253613632433," \
    "2.7028819434109654 3.742270319355345,8.9 0.8,-2.5 -5.2)"
  erosion_area_is("Polygon(" SLIT ")", -1.0, "join=mitre", 8.915696441694736);
  erosion_area_is("Polygon(" SLIT ")", -1.0, "join=mitre mitre_limit=2",
    14.356809571320825);
  erosion_area_is("Polygon(" SLIT ")", -0.3, "join=mitre mitre_limit=1.3",
    33.01779992983771);
  /* The same ring as the hole of a square of side 20 that grows */
  erosion_area_is("Polygon((-10 -10,10 -10,10 10,-10 10,-10 -10)," SLIT ")",
    1.0, "join=mitre", 484.0 - 8.915696441694736);
  /* Two triangles sharing a vertex, where an offset of each reaches past it to
   * its own corner and the two cross there, as holes eroded and grown as two
   * polygons: the areas of the half planes of the offsets and the cuts in 50
   * digits */
  #define TRI1 "(0 0,600 0,527 336,0 0)"
  #define TRI2 "(0 0,400 400,300 400,0 0)"
  #define AROUND "(-1000 -1000,1000 -1000,1000 1000,-1000 1000,-1000 -1000)"
  erosion_area_is("MultiPolygon((" TRI1 "),(" TRI2 "))", 100.0,
    "join=mitre mitre_limit=2.2", 403357.02458323653);
  erosion_area_is("MultiPolygon((" TRI1 "),(" TRI2 "))", 10.0,
    "join=mitre mitre_limit=2.2", 148210.56970443662);
  erosion_area_is("Polygon(" AROUND "," TRI1 "," TRI2 ")", -100.0,
    "join=mitre mitre_limit=2.2", 2836642.9754167635);
  erosion_area_is("Polygon(" AROUND "," TRI1 "," TRI2 ")", -10.0,
    "join=mitre mitre_limit=2.2", 3772189.4302955634);
  /* A square with a hole out and back along a segment of length 4, or of one
   * point repeated, which takes the buffer of that segment or the disc about
   * the point out of the eroded square */
  #define SEG4 "(3 5,7 5,5 5,3 5)"
  erosion_area_is("Polygon(" BOX10 "," SEG4 ")", -1.0, "", 56.0 - pi);
  erosion_area_is("Polygon(" BOX10 "," SEG4 ")", -1.0, "join=bevel", 56.0);
  erosion_area_is("Polygon(" BOX10 "," SEG4 ")", -1.0, "join=mitre", 56.0);
  erosion_area_is("Polygon(" BOX10 ",(5 5,5 5,5 5,5 5))", -1.0, "",
    64.0 - pi);
  /* One point repeated on the right side of another hole, of a square the
   * distance leaves nothing of, being more than half its side */
  #define DOT "Polygon((0 0,2 0,2 2,0 2,0 0)," \
    "(0.8 0.7,1.8 0.7,1.8 1.2,0.8 0.7),(1.8 0.9,1.8 0.9,1.8 0.9,1.8 0.9))"
  erosion_area_is(DOT, -1.1, "", 0.0);
  erosion_area_is(DOT, -1.1, "join=bevel", 0.0);
  erosion_area_is(DOT, -1.1, "join=mitre", 0.0);
  /* A distance of half the side leaves nothing of a square, nor does one
   * holding the whole square, and a smaller one leaves the rest of each */
  erosion_area_is("MultiPolygon((" BOX10 ",(5 5,5 5,5 5,5 5)),"
    "((20 0,22 0,22 2,20 2,20 0)))", -5.0, "", 0.0);
  erosion_area_is("Polygon(" BOX10 "," SEG4 ")", -7.5, "", 0.0);
  erosion_area_is("MultiPolygon((" BOX10 "," SEG4 "),"
    "((20 0,22 0,22 2,20 2,20 0)))", -0.5, "", 82.0 - 4.0 - pi / 4.0);
  /* A distance far beyond the polygon leaves nothing of it */
  erosion_area_is(HOLED, -1e15, "join=mitre", 0.0);
  erosion_area_is(HOLED, -1e300, "join=bevel", 0.0);
  erosion_area_is(HOLED, -1e20, "join=mitre mitre_limit=0.3", 0.0);

  /* No exact answer */
  erosion_area_is("CurvePolygon(" DISC ")", -1.0, "join=mitre", -1.0);
  erosion_area_is("CurvePolygon(" DISC ")", -1.0, "join=bevel", -1.0);
  erosion_area_is("CurvePolygon((0 0,1 1,2 2,0 0))", -0.1, "", -1.0);
  erosion_area_is("CurvePolygon((0 0,1 1,2 2,0 0))", 0.0, "", -1.0);
  erosion_area_is("Triangle((0 0,4 0,0 3,0 0))", -0.1, "", -1.0);
  erosion_area_is("GeometryCollection(Polygon(" SQUARE "),Point(9 9))", -0.1,
    "", -1.0);

  printf("buffer_erosion_test: every erosion of the area of its closed form "
    "or refused\n");
  meos_finalize();
  return 0;
}
