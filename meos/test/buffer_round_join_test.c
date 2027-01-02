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
 * @brief The round-join buffer of polygons whose joins meet exactly
 * @details A round join is the arc of the circle of centre the vertex and
 * radius the distance. The polygons below make those arcs meet or tie
 * exactly: an axis-aligned square, whose joins on one side reach the same
 * greatest coordinate; a square with a hole that the distance shrinks to
 * exactly a point; and a square at projected coordinates narrower than the
 * distance. Each buffer is a surface that covers the polygon it is taken of,
 * with no error, and the holed square's buffer also covers its hole. A
 * rhombus whose distance lies under one rounding of its coordinates, at 1e17
 * or spanning 2^1000, is declined with an error: no ring of doubles is known
 * to bound its buffer. A band whose ends lie near 1e200, buffered by about
 * 1e183, returns: past the range of the exact signs of its arcs they are
 * declined. A line whose cap
 * is two arcs one unit in the last place apart is answered, its signs held
 * in numbers wider than expansions.
 *
 * The area of a buffer has a closed form where the polygon is a square, and
 * the buffers below answer it: the square at coordinates whose differences
 * with the distance no double holds, a hole within a circle smaller than
 * the distance, which the buffer covers whole, a hole the buffer leaves
 * open, the square its erosion is, and two squares apart, a buffer of two
 * surfaces. So does a surface whose shell winds around no point, which is
 * buffered as the line its shell draws, where a figure of eight, of area 0
 * too, keeps the points of its lobes.
 *
 * To compile and run:
 * @code
 * gcc -Wall -g -I/usr/local/include -o buffer_round_join_test \
 *   buffer_round_join_test.c -L/usr/local/lib -lmeos -lm
 * ./buffer_round_join_test
 * @endcode
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

/* The buffer of @p wkt by 1, asserted to be a surface covering @p cover */
static void
buffer_covers(const char *label, const char *wkt, const char *cover)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  GSERIALIZED *cov = geom_in(cover, -1);
  assert(geo != NULL && cov != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, 1.0, "");
  printf("geom_buffer(%s): %d, errno %d\n", label, buf != NULL, meos_errno());
  assert(buf != NULL);
  assert(meos_errno() == 0);
  char covers_patt[10] = "T*****FF*";
  bool covers = geom_relate_pattern(buf, cov, covers_patt);
  printf("  it covers %s: %d\n", cover == wkt ? "the polygon" : "the hole",
    covers);
  assert(covers);
  meos_free(geo); meos_free(cov); meos_free(buf);
}

/* The buffer of @p wkt by @p dist, asserted to be declined with an error: the
 * distance lies under one rounding of the coordinates, where the rings
 * written in doubles are not known to bound the buffer */
static void
buffer_declined(const char *label, const char *wkt, double dist)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  assert(geo != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, dist, "");
  printf("geom_buffer(%s): %d, errno %d\n", label, buf != NULL, meos_errno());
  assert(buf == NULL);
  assert(meos_errno() == MEOS_ERR_FEATURE_NOT_SUPPORTED);
  meos_errno_reset();
  meos_free(geo);
}

/* The buffer of @p wkt by 1, as #buffer_covers takes it, asserted to have
 * the area @p area to the rounding of the points of its arcs */
static void
buffer_area_is(const char *label, const char *wkt, double area)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  assert(geo != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, 1.0, "");
  assert(buf != NULL);
  assert(meos_errno() == 0);
  double got = geom_area(buf);
  printf("area of geom_buffer(%s): %.15g, closed form %.15g\n", label, got,
    area);
  assert(fabs(got - area) <= 1e-12 * area);
  meos_free(geo); meos_free(buf);
}

/* The buffer by 10^-@p e of a triangle scaled by 10^-@p e, as #buffer_covers
 * takes it, asserted to carry a box reaching the top of the arc about its
 * upper vertex, a tenth of the distance above the origin. The box is read off
 * the geometry as it is stored, four floats after its size and its flags,
 * which #geo_to_stbox does not read */
static void
buffer_box_reaches(int e)
{
  char wkt[256], num[16];
  snprintf(wkt, sizeof(wkt),
    "Polygon((-1e-%d -1.9e-%d,1e-%d -1.9e-%d,0.5e-%d -0.9e-%d,"
    "-1e-%d -1.9e-%d))", e, e, e, e, e, e, e, e);
  snprintf(num, sizeof(num), "1e-%d", e);
  GSERIALIZED *geo = geom_in(wkt, -1);
  assert(geo != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, atof(num), "");
  assert(buf != NULL);
  assert(meos_errno() == 0);
  /* The flags are the last byte before the box, their third bit set where
   * the geometry carries one */
  assert(((const unsigned char *) buf)[7] & 0x04);
  float box[4];
  memcpy(box, (const char *) buf + 8, sizeof(box));
  bool reaches = (double) box[3] >= 0.1 * atof(num);
  printf("box of geom_buffer(a triangle of size %s, %s) reaches the top of "
    "its arc: %d\n", num, num, reaches);
  assert(reaches);
  meos_free(geo); meos_free(buf);
}

/** Seconds of processor time within which #buffer_returns asks a buffer to
 * return */
#define RETURN_SECS        5.0
/** Seconds within which it asks it where MEOS_TEST_SMALL is set, as a run
 * under valgrind sets it: valgrind runs the buffer about 25 times slower,
 * and more beside the other programs it runs, while a buffer whose signs
 * are not declined runs for minutes even without valgrind */
#define RETURN_SECS_SMALL  60.0
/** Seconds within which a buffer returns in this run */
static double return_secs = RETURN_SECS;

/* The buffer of @p wkt by @p dist, at coordinates whose squares no
 * double holds, asserted to return within a
 * few seconds of processor time: there the products of the exact signs of
 * an arc meeting an offset pass 2^1000, and the signs are declined rather
 * than carried on in expansions that only grow. What answers the buffer
 * then is not judged here */
static void
buffer_returns(const char *label, const char *wkt, double dist)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  assert(geo != NULL);
  meos_errno_reset();
  clock_t start = clock();
  GSERIALIZED *buf = geom_buffer(geo, dist, "");
  double secs = (double) (clock() - start) / CLOCKS_PER_SEC;
  printf("geom_buffer(%s): returned in %s %g s\n", label,
    secs < return_secs ? "under" : "not under", return_secs);
  assert(secs < return_secs);
  meos_free(geo);
  if (buf)
    meos_free(buf);
}

/* The buffer by 1 of a circle of radius 10 drawn as @p n consecutive arcs,
 * asserted to return as #buffer_returns asks it and to have the area of its
 * closed form (#buffer_area_is): every crossing of its offsets is a quotient
 * whose terms cancel */
static void
buffer_circle_of_arcs(int n, double pi)
{
  char wkt[8192];
  size_t len = (size_t) snprintf(wkt, sizeof(wkt), "CircularString(");
  for (int i = 0; i <= 2 * n; i++)
    len += (size_t) snprintf(wkt + len, sizeof(wkt) - len, "%s%.17g %.17g",
      i == 0 ? "" : ",", 3.0 + 10.0 * cos(pi * (i % (2 * n)) / n),
      7.0 + 10.0 * sin(pi * (i % (2 * n)) / n));
  snprintf(wkt + len, sizeof(wkt) - len, ")");
  buffer_returns("a circle drawn as consecutive arcs", wkt, 1.0);
  buffer_area_is("a circle drawn as consecutive arcs", wkt, 40.0 * pi);
}

/* The buffer of @p wkt by @p dist, asserted
 * to be answered with no error and to contain a point of the geometry, as the
 * first vertex of a line, which stands the whole distance inside it */
static void
buffer_holds_start(const char *label, const char *wkt, const char *start,
  double dist)
{
  GSERIALIZED *geo = geom_in(wkt, -1);
  GSERIALIZED *pt = geom_in(start, -1);
  assert(geo != NULL && pt != NULL);
  meos_errno_reset();
  GSERIALIZED *buf = geom_buffer(geo, dist, "");
  printf("geom_buffer(%s): %d, errno %d\n", label, buf != NULL, meos_errno());
  assert(buf != NULL);
  assert(meos_errno() == 0);
  bool holds = geom_contains(buf, pt);
  printf("  it contains %s: %d\n", start, holds);
  assert(holds);
  meos_free(geo); meos_free(pt); meos_free(buf);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();
  if (getenv("MEOS_TEST_SMALL"))
    return_secs = RETURN_SECS_SMALL;

  const char *square = "Polygon((0 0,10 0,10 10,0 10,0 0))";
  buffer_covers("an axis-aligned square", square, square);

  const char *holed = "Polygon((0 0,10 0,10 10,0 10,0 0),"
    "(4 4,4 6,6 6,6 4,4 4))";
  buffer_covers("a square whose hole shrinks to a point", holed, holed);
  buffer_covers("a square whose hole shrinks to a point", holed,
    "Polygon((4 4,6 4,6 6,4 6,4 4))");

  const char *narrow = "Polygon((6400000 6400000,6400000.02 6400000,"
    "6400000.02 6400000.02,6400000 6400000.02,6400000 6400000))";
  buffer_covers("a square narrower than the distance", narrow, narrow);

  const char *spread = "Polygon((-1.0715086071862673e+301 1,0 0,"
    "1.0715086071862673e+301 1,0 2,-1.0715086071862673e+301 1))";
  buffer_declined("a rhombus whose coordinates span 2^1000", spread, 1.0);
  buffer_declined("a rhombus 2e17 wide, by a quarter",
    "Polygon((-1e17 1,0 0,1e17 1,0 2,-1e17 1))", 0.25);
  buffer_declined("the same rhombus in a curve polygon",
    "CurvePolygon((-1e17 1,0 0,1e17 1,0 2,-1e17 1))", 0.25);
  buffer_declined("the same rhombus in a collection",
    "GeometryCollection(Point(0 0),Polygon((-1e17 1,0 0,1e17 1,0 2,-1e17 1)))",
    0.25);
  /* A disc a thousand times wider than its points stand from the origin, by a
   * distance its own size hides, at scales past the range of its products */
  buffer_declined("a wide arc by a hidden distance",
    "CurvePolygon(CompoundCurve(CircularString("
    "0.00012499999729698175 0.4999999791666669,"
    "0.001124999789112735 1.4999994375000631,"
    "0.00012499999729698175 -0.4999999791666669),"
    "(0.00012499999729698175 -0.4999999791666669,"
    "0.00012499999729698175 0.4999999791666669)))", 2e-14);
  buffer_declined("the same arc scaled by 2^520",
    "CurvePolygon(CompoundCurve(CircularString("
    "4.290498444803264e+152 1.7161993435243442e+156,"
    "3.861447959974266e+153 5.148596314373832e+156,"
    "4.290498444803264e+152 -1.7161993435243442e+156),"
    "(4.290498444803264e+152 -1.7161993435243442e+156,"
    "4.290498444803264e+152 1.7161993435243442e+156)))", 6.86479766013061e+142);
  buffer_declined("the same arc scaled by 2^-900",
    "CurvePolygon(CompoundCurve(CircularString("
    "1.478815200730352e-275 5.915260684364671e-272,"
    "1.3309334599469817e-274 1.774577613783382e-271,"
    "1.478815200730352e-275 -5.915260684364671e-272),"
    "(1.478815200730352e-275 -5.915260684364671e-272,"
    "1.478815200730352e-275 5.915260684364671e-272)))", 2.3661043723335494e-285);
  buffer_declined("a triangle with a thin tip, by 33 roundings",
    "Polygon((1 1,0.2 0.4,0.2000003 0.3999996,1 1))", 33 * 0x1p-52);
  /* An empty member is no surface: the point beside it is buffered */
  GSERIALIZED *lone = geom_in("GeometryCollection(Point(1 1),Polygon empty)",
    -1);
  GSERIALIZED *disc = geom_buffer(lone, 5e-15, "");
  assert(disc != NULL);
  meos_free(lone); meos_free(disc);

  buffer_returns("a band 2e200 wide with a notch, by 2e183",
    "Polygon((-1e200 -1,1e200 -1,1e200 1,0.1 1,0 0.5,-0.1 1,-1e200 1,"
    "-1e200 -1))", 2.1245519712670684e+183);

  /* The cap at its start is two arcs of one circle whose centres the
   * offsets round one unit in the last place apart: the sign of their
   * meeting is held only by numbers wider than expansions */
  buffer_holds_start("a line whose cap is two arcs one ulp apart",
    "LineString(979403.0128193274 814667.1888555789,"
    "977964.507578686 815985.468285189,978638.7202668741 815940.6542353164,"
    "979693.8684792126 814189.2127569565,"
    "978005.5565088153 815192.5834514729,"
    "979027.7235275264 815974.5523308413)",
    "Point(979403.0128193274 814667.1888555789)", 0.054522116184764186);

  /* Below about 1e-54 the squared sides of an arc multiply to no normal
   * double, and below about 1e-77 neither do the products of the angle at its
   * middle */
  const int sizes[] = {0, 20, 53, 54, 58, 61, 70, 80, 82, 100, 150};
  for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++)
    buffer_box_reaches(sizes[i]);

  /* A square of side 10 by 1: its area, its perimeter by 1 and the disc */
  const double pi = 3.14159265358979323846;
  buffer_area_is("an axis-aligned square", square, 140.0 + pi);

  /* The larger part of the disc of centre (8192, 16384) cut by the chord from
   * (0, 0) to (16384, 0): its area, its perimeter by 1 and the disc. The arc
   * leaves (0, 0) along (-2, 1), where its middle point stands: the products
   * of the chord between the two underflow from about 1e-159 */
  const double r2 = 8192.0 * 8192.0 + 16384.0 * 16384.0;
  const double sweep = 2.0 * pi - 2.0 * atan(0.5);
  const double part = 0.5 * r2 * sweep + 8192.0 * 16384.0 +
    sqrt(r2) * sweep + 16384.0 + pi;
  const int exps[] = {150, 159, 200, 300};
  for (size_t i = 0; i < sizeof(exps) / sizeof(exps[0]); i++)
  {
    char label[64], wkt[256];
    snprintf(label, sizeof(label), "a disc cut by a chord, 1e-%d", exps[i]);
    snprintf(wkt, sizeof(wkt), "CurvePolygon(CompoundCurve(CircularString("
      "0 0,-2e-%d 1e-%d,16384 0),(16384 0,0 0)))", exps[i], exps[i]);
    buffer_area_is(label, wkt, part);
  }
  /* A disc cut by a chord whose sides are as small as the doubles state keeps
   * its arcs: four are written, that of the disc in two and one at each
   * corner */
  GSERIALIZED *least = geom_in("CurvePolygon(CompoundCurve(CircularString("
    "0 0,1e-250 4.23606797749979e-250,2e-250 0),(2e-250 0,0 0)))", -1);
  GSERIALIZED *grown = geom_buffer(least, 1e-250, "");
  assert(grown != NULL);
  size_t least_size;
  char *written = geo_as_text(grown, 15, &least_size);
  int narcs = 0;
  for (const char *at = written; (at = strstr(at, "CIRCULARSTRING")); at++)
    narcs++;
  printf("a disc cut by a chord, 1e-250: %d arcs written\n", narcs);
  assert(narcs == 4);
  meos_free(least); meos_free(grown); meos_free(written);
  /* The strip of an arc of next to no bulge under a flat cap has the area of
   * the arc's length by twice the distance, that of its chord here: one
   * rounding off it, 1e-12 of it, with a middle point next to an end, and
   * bulging to the left, through the point of its circle furthest that way */
  const char *flats[] = {
    "CircularString(0.8004478385429662 0.19343561801924003,"
      "1.6376211819064004 0.594158814103196,"
      "2.1102977958425018 0.8204112204323701)",
    "CircularString(0 0,1 1e-12,2 0)", "CircularString(0 0,1e-160 1e-167,1 0)",
    "CircularString(1 1,0.9999999999999999 2,1 3)",
    "CircularString(1 1,0.999999999999 2,1 3)"};
  const double chords[] = {hypot(2.1102977958425018 - 0.8004478385429662,
    0.8204112204323701 - 0.19343561801924003), 2.0, 1.0, 2.0, 2.0};
  for (int i = 0; i < 5; i++)
  {
    GSERIALIZED *flat = geom_in(flats[i], -1);
    GSERIALIZED *strip = geom_buffer(flat, 0.5, "endcap=flat");
    assert(strip != NULL);
    assert(fabs(geom_area(strip) - chords[i]) < 1e-9);
    meos_free(flat); meos_free(strip);
  }
  /* The strip of an arc of radius R under a flat cap at a distance one rounding
   * off R is the sector of radius 2 R, its inner offset a circle smaller than
   * the rounding of its centre: of area 2 R^2 times the sweep, for arcs from
   * the point of their circle furthest to the left */
  const char *sectors[] = {
    "CircularString(-2944 -5376,-2304 -3456,-640 -2304)",
    "CircularString(0.04296875 -0.0419921875,0.0439453125 -0.044921875,"
      "0.044921875 -0.0458984375)",
    "CircularString(-0.00390625 -0.0068359375,-0.001953125 -0.0107421875,"
      "0.0009765625 -0.01171875)"};
  const double sector_radii[] = {3200.0, 5.0 / 1024, 5.0 / 1024};
  const double sweeps[] = {atan2(24.0, 7.0), atan2(4.0, 3.0), pi / 2.0};
  for (int i = 0; i < 9; i++)
  {
    double r = sector_radii[i / 3], area = 2.0 * r * r * sweeps[i / 3];
    double dist = (i % 3 == 0) ? nextafter(r, 0.0) :
      (i % 3 == 1) ? r : nextafter(r, INFINITY);
    GSERIALIZED *arc = geom_in(sectors[i / 3], -1);
    GSERIALIZED *sector = geom_buffer(arc, dist, "endcap=flat");
    assert(sector != NULL);
    assert(fabs(geom_area(sector) - area) < 1e-12 * area);
    meos_free(arc); meos_free(sector);
  }
  /* An arc of all but a rounding of its circle, whose ends nearly meet */
  buffer_area_is("a disc whose arc ends one rounding off its start",
    "CurvePolygon(CompoundCurve(CircularString(1 1,1000 1,1 1.0000000000000002),"
    "(1 1.0000000000000002,1 1)))", M_PI * 500.5 * 500.5);
  buffer_area_is("a square off the binary grid",
    "Polygon((0.1 0.1,10.1 0.1,10.1 10.1,0.1 10.1,0.1 0.1))", 140.0 + pi);
  buffer_area_is("a square whose hole shrinks to a point", holed,
    140.0 + pi);
  buffer_area_is("a square with a hole a smaller circle encloses",
    "Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 5,5 5,5 4,4 4))", 140.0 + pi);
  /* The hole of side 4 eroded by 1 is the square of side 2 */
  buffer_area_is("a square with a hole the buffer leaves open",
    "Polygon((0 0,10 0,10 10,0 10,0 0),(3 3,3 7,7 7,7 3,3 3))",
    136.0 + pi);
  buffer_circle_of_arcs(10, pi);
  /* A polygon whose ring runs out and back along itself holds the points of
   * that line: a segment of length 4, two of 4 and 3 at a right angle, whose
   * strips share the unit square inside their corner and whose corner adds the
   * quarter disc outside it, and one point */
  buffer_area_is("a polygon out and back along a segment",
    "Polygon((0 0,2 0,4 0,0 0))", 8.0 + pi);
  buffer_area_is("a polygon turning back twice along a segment",
    "Polygon((0 0,4 0,1 0,3 0,0 0))", 8.0 + pi);
  buffer_area_is("a polygon out and back along two segments",
    "Polygon((0 0,4 0,4 3,4 0,0 0))", 14.0 + pi - 1.0 + pi / 4.0);
  buffer_area_is("a polygon of one point", "Polygon((5 5,5 5,5 5,5 5))", pi);
  buffer_area_is("a curve polygon out and back along a segment",
    "CurvePolygon((0 0,2 0,4 0,0 0))", 8.0 + pi);
  buffer_area_is("a compound curve out and back along a segment",
    "CurvePolygon(CompoundCurve((0 0,2 0),(2 0,4 0,0 0)))", 8.0 + pi);
  buffer_area_is("a circular string out and back along a segment",
    "CurvePolygon(CircularString(0 0,2 0,4 0,2 0,0 0))", 8.0 + pi);
  /* The half circle of radius 2: half a ring from 1 to 3 and two half discs */
  buffer_area_is("an arc out and back",
    "CurvePolygon(CircularString(0 0,2 2,4 0,2 2,0 0))", 5.0 * pi);
  /* A point within a lobe, farther from its edges than the distance */
  buffer_holds_start("a figure of eight of area 0",
    "Polygon((0 0,10 10,10 0,0 10,0 0))", "Point(8.5 5)", 1.0);
  buffer_area_is("a polygon out and back beside a square",
    "MultiPolygon(((0 0,2 0,4 0,0 0)),((20 0,22 0,22 2,20 2,20 0)))",
    8.0 + pi + 12.0 + pi);
  buffer_area_is("two squares apart",
    "MultiPolygon(((0 0,1 0,1 1,0 1,0 0)),((10 0,11 0,11 1,10 1,10 0)))",
    10.0 + 2.0 * pi);

  /* An arc whose ends are one rounding apart turns once about its circle, and
   * its buffer is the ring about it */
  buffer_area_is("an arc of a whole turn but for a rounding",
    "CircularString(0 0,1 2,2e-16 -1e-16)", 2.0 * sqrt(5.0) * pi);
  buffer_area_is("the same arc walked the other way",
    "CircularString(2e-16 -1e-16,1 2,0 0)", 2.0 * sqrt(5.0) * pi);
  buffer_area_is("one whose middle stands beside its ends",
    "CircularString(8 -30,85 -45,8 -30.000000000000004)",
    4.0 * pi * hypot(77.0, 15.0) * hypot(77.0, 15.0) / (2.0 * 77.0));
  /* The ring of such an arc, 4 pi R r: with a hole whose circle is written
   * from one point back to it, and with a cap no wider than a hundredth of
   * the circle */
  const char *rings[] = {
    "CircularString(-43.00667272586439 -6.932261377051196,"
      "44.83014556222285 7.01144431531909,"
      "-43.00667272586439 -6.932261377051189)",
    "CircularString(78.91275338908284 85.89386318778058,"
      "119.35875043003367 113.70035222720064,"
      "78.91275338908203 85.89386318778175)"};
  const double radii[] = {45.025159890625524, 24.54151401828944};
  const double sizes_ring[] = {40.02150733069038, 0.24541187366017922};
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *arc = geom_in(rings[i], -1);
    GSERIALIZED *ring = geom_buffer(arc, sizes_ring[i], "");
    assert(ring != NULL);
    double want = 4.0 * pi * radii[i] * sizes_ring[i];
    printf("area of the ring of a nearly closed arc: %.15g, closed form "
      "%.15g\n", geom_area(ring), want);
    assert(fabs(geom_area(ring) - want) < 1e-9 * want);
    meos_free(arc); meos_free(ring);
  }

  printf("buffer_round_join_test: every buffer a surface covering its "
    "polygon, of the area of its closed form\n");
  meos_finalize();
  return 0;
}
