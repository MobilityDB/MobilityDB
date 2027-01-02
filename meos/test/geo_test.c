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
 * @brief A program that tests the WKT input functions of the geo API on
 * malformed input, and the text representation of the PostGIS @p box3d type
 * @details A parse failure is only observable once
 * #meos_initialize_noexit_error_handler is installed — the handler every
 * language binding uses, since a binding must return an exception to its host
 * rather than terminate it. Under it the parse-failure branch of the input
 * functions is reached, and the program verifies that they return NULL and set
 * #meos_errno rather than dereferencing the null geometry the parser leaves
 * behind. The default handler ends the process inside the failing check, so
 * this path is exercised only here.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geo_test geo_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_internal.h>
#include <meos_geo.h>
#include <meos_h3.h>
#include <meos_quadbin.h>
#include <meos_internal_geo.h>
#include <meos_s2cell.h>

/* Main program */
int main(void)
{
  size_t size_out;
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* A malformed WKT geography returns NULL and sets the error status, rather
   * than dereferencing the null geometry the parser leaves in its result */
  meos_errno_reset();
  GSERIALIZED *bad_geog = geog_in("this is not well-known text", -1);
  printf("geog_in(bad WKT): %s, errno %d\n", bad_geog ? "non-NULL" : "NULL",
    meos_errno());
  assert(bad_geog == NULL);
  assert(meos_errno() != 0);

  /* Same for the geometry/geography from-text constructor */
  meos_errno_reset();
  GSERIALIZED *bad_geo = geo_from_text("this is not well-known text", 0);
  printf("geo_from_text(bad WKT): %s, errno %d\n",
    bad_geo ? "non-NULL" : "NULL", meos_errno());
  assert(bad_geo == NULL);
  assert(meos_errno() != 0);

  /* A valid WKT geography still parses */
  meos_errno_reset();
  GSERIALIZED *good = geog_in("Point(1 1)", -1);
  printf("geog_in(\"Point(1 1)\"): %s, errno %d\n",
    good ? "non-NULL" : "NULL", meos_errno());
  assert(good != NULL);
  assert(meos_errno() == 0);
  meos_free(good);

  /* The text representation of a box3d is the one PostGIS gives the type it
   * declares, so that the value crosses between a PostgreSQL session and any
   * other binding. PostGIS prints the ordinates with at most 15 decimal
   * digits, the value of maxdd that reproduces its output */
  const char *box3d_strs[][2] = {
    /* Three dimensions, the form a PostgreSQL session prints for
     * stbox 'STBOX Z((1,1,1),(5,5,5))'::box3d */
    {"BOX3D(1 1 1,5 5 5)", "BOX3D(1 1 1,5 5 5)"},
    /* The Z ordinates may be left out on input and are then zero, and they
     * are printed back, as PostGIS does */
    {"BOX3D(1 2,3 4)", "BOX3D(1 2 0,3 4 0)"},
    /* Negative and fractional ordinates */
    {"BOX3D(-1.5 -2.25 -3.125,5 5 5)", "BOX3D(-1.5 -2.25 -3.125,5 5 5)"},
    /* The bounds are ordered on input */
    {"BOX3D(5 5 5,1 1 1)", "BOX3D(1 1 1,5 5 5)"},
    /* The format written by previous versions is still read, and the SRID it
     * carries is not printed back, as PostGIS never prints one */
    {"BOX3D((1,2,3),(4,5,6))", "BOX3D(1 2 3,4 5 6)"},
    {"SRID=4326;BOX3D((1,2,3),(4,5,6))", "BOX3D(1 2 3,4 5 6)"}
  };
  for (size_t i = 0; i < sizeof(box3d_strs) / sizeof(box3d_strs[0]); i++)
  {
    meos_errno_reset();
    BOX3D *box = box3d_in(box3d_strs[i][0]);
    assert(box != NULL);
    assert(meos_errno() == 0);
    char *str = box3d_out(box, 15, &size_out);
    printf("box3d_in(\"%s\") -> \"%s\"\n", box3d_strs[i][0], str);
    assert(strcmp(str, box3d_strs[i][1]) == 0);
    /* The output of box3d_out is read back by box3d_in */
    BOX3D *box1 = box3d_in(str);
    assert(box1 != NULL);
    char *str1 = box3d_out(box1, 15, &size_out);
    assert(strcmp(str, str1) == 0);
    meos_free(str); meos_free(str1); meos_free(box); meos_free(box1);
  }

  /* A box3d whose SRID is set still prints without one, as PostGIS does */
  meos_errno_reset();
  BOX3D *box_srid = box3d_make(1, 5, 1, 5, 1, 5, 4326);
  assert(box_srid != NULL);
  char *str_srid = box3d_out(box_srid, 15, &size_out);
  printf("box3d_out(box3d_make(..., 4326)): \"%s\"\n", str_srid);
  assert(strcmp(str_srid, "BOX3D(1 1 1,5 5 5)") == 0);
  meos_free(str_srid); meos_free(box_srid);

  /* A pattern is matched against the native matrix, which relates a collection
   * of mixed dimensions like any other geometry, so the answer carries no
   * error status. A line far from the collection does not meet it, and a line
   * through it meets it in their interiors */
  GSERIALIZED *coll = geom_in(
    "GeometryCollection(Point(0 0),Linestring(2 2,3 3))", -1);
  assert(coll != NULL);
  GSERIALIZED *away = geom_in("Linestring(10 10,20 20)", -1);
  assert(away != NULL);
  char patt[10] = "T********";
  meos_errno_reset();
  bool rel = geom_relate_pattern(away, coll, patt);
  int rel_errno = meos_errno();
  printf("geom_relate_pattern(away, collection): %d, errno %d\n", rel,
    rel_errno);
  assert(rel == false);
  assert(rel_errno == 0);
  GSERIALIZED *through = geom_in("Linestring(0 0,3 3)", -1);
  assert(through != NULL);
  meos_errno_reset();
  bool rel_ok = geom_relate_pattern(through, coll, patt);
  int errno_ok = meos_errno();
  printf("geom_relate_pattern(through, collection): %d, errno %d\n", rel_ok,
    errno_ok);
  assert(rel_ok == true);
  assert(errno_ok == 0);
  /* A TIN decomposes into the triangles it collects, so the edges answer it */
  GSERIALIZED *tin = geom_in(
    "Tin(((0 0,0 1,1 1,0 0)),((0 0,1 0,1 1,0 0)))", -1);
  assert(tin != NULL);
  meos_errno_reset();
  bool rel_tin = geom_relate_pattern(through, tin, patt);
  int errno_tin = meos_errno();
  printf("geom_relate_pattern(line, tin): %d, errno %d\n", rel_tin,
    errno_tin);
  assert(rel_tin == true);
  assert(errno_tin == 0);
  /* A polyhedral surface decomposes into its faces the same way, so the edges
   * answer it */
  GSERIALIZED *phs = geom_in(
    "PolyhedralSurface Z (((0 0 0,0 1 0,1 1 0,1 0 0,0 0 0)),"
    "((0 0 0,0 1 0,0 1 1,0 0 1,0 0 0)))", -1);
  assert(phs != NULL);
  meos_errno_reset();
  bool rel_phs = geom_relate_pattern(through, phs, patt);
  int errno_phs = meos_errno();
  printf("geom_relate_pattern(line, polyhedral surface): %d, errno %d\n",
    rel_phs, errno_phs);
  assert(rel_phs == true);
  assert(errno_phs == 0);
  /* A pattern is read in any case and left as the caller wrote it, so a
   * string constant is a pattern like any other */
  meos_errno_reset();
  bool rel_lower = geom_relate_pattern(through, coll, "t********");
  int errno_lower = meos_errno();
  printf("geom_relate_pattern(through, collection, lower case): %d, errno %d\n",
    rel_lower, errno_lower);
  assert(rel_lower == true);
  assert(errno_lower == 0);
  /* A pattern of any length but nine, or with a symbol outside the DE-9IM
   * alphabet, is refused */
  const char *badpatts[] = {"T*F", "T********F", "T*******X", ""};
  for (size_t i = 0; i < sizeof(badpatts) / sizeof(badpatts[0]); i++)
  {
    meos_errno_reset();
    bool rel_bad = geom_relate_pattern(through, coll, badpatts[i]);
    int errno_bad = meos_errno();
    printf("geom_relate_pattern(through, collection, \"%s\"): %d, errno %d\n",
      badpatts[i], rel_bad, errno_bad);
    assert(rel_bad == false);
    assert(errno_bad == MEOS_ERR_INVALID_ARG_VALUE);
  }
  meos_free(coll); meos_free(away); meos_free(through); meos_free(tin); meos_free(phs);
  meos_errno_reset();

  /* A geometry shares a point with a collection wherever it shares one with a
   * member, whether or not the members overlap. Each line below has a vertex
   * lying exactly on an edge of one member of an overlapping multipolygon and
   * inside no member, so the two meet there and nowhere else */
  const char *touch[3][2] = {
    {"MultiPolygon(((6 0,2 3,2 0,6 0)),((6 0,2 6,1 4,6 0)),"
       "((5 5,6 4,2 6,5 5)),((0 5,6 5,6 6,0 6,0 5)))",
     "Linestring(6 0.5,3 4.5,6 3.5)"},
    {"MultiPolygon(((5 5,2 5,2 4,5 5)),((0 0,4 5,1 0,0 0)),"
       "((3 4,4 4,4 6,3 6,3 4)))",
     "Linestring(5.5 4.5,4.5 0.5,2.5 2.5)"},
    {"MultiPolygon(((4 5,0 4,6 5,4 5)),((3 0,2 2,5 1,3 0)),"
       "((5 5,4 5,1 2,5 5)))",
     "Linestring(3.5 4.5,0 3.5,1.5 2.5)"}};
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *members = geom_in(touch[i][0], -1);
    GSERIALIZED *line = geom_in(touch[i][1], -1);
    assert(members != NULL); assert(line != NULL);
    bool meet = geom_intersects2d(members, line);
    printf("geom_intersects2d(overlapping members, %s): %d, errno %d\n",
      touch[i][1], meet, meos_errno());
    assert(meet);
    assert(geom_intersects2d(line, members));
    meos_free(members); meos_free(line);
  }
  meos_errno_reset();

  /* A collection contains each of its members, and when the members overlap
   * its boundary is that of their union, which runs along part of a member's
   * edge and leaves it where another member crosses it. The member P below is
   * a sliver of four slanted edges, and its copy moved by (0.04, 0.26) crosses
   * it: the union then keeps a piece of the edge from (1 31) to (5 5) that
   * ends where the copy crosses it, at a point no double holds, so the piece
   * read off its rounded ends leaves the line of P's own edge and P reads as
   * reaching outside the collection. The truth is 212F11FF2: the boundary of
   * the collection meets P only along that edge, and nothing of P lies outside
   * the collection. The last record is the same shape in projected metres,
   * thinned from a real protected area */
  const char *member_wkt[][2] = {
    {"GeometryCollection(Polygon((1 31,5 5,3 16,1 30,1 31)),"
       "Polygon((1.04 31.26,5.04 5.26,3.04 16.26,1.04 30.26,1.04 31.26)))",
     "Polygon((1 31,5 5,3 16,1 30,1 31))"},
    {"GeometryCollection(Polygon((1 31,5 5,3 16,1 30,1 31)),"
       "Polygon((1.04 31.26,5.04 5.26,3.04 16.26,1.04 30.26,1.04 31.26)))",
     "Polygon((1.04 31.26,5.04 5.26,3.04 16.26,1.04 30.26,1.04 31.26))"},
    {"GeometryCollection(MultiPolygon(((591135.223367782 6360069.366158976,"
       "591474.242942395 6357471.075010731,591294.252716372 6358609.023431268,"
       "591135.0419414708 6360023.755448561,"
       "591135.223367782 6360069.366158976))),"
       "MultiPolygon(((591138.6153777912 6360095.349070459,"
       "591477.6349524043 6357497.057922213,"
       "591297.6447263813 6358635.00634275,"
       "591138.4339514801 6360049.738360044,"
       "591138.6153777912 6360095.349070459))))",
     "MultiPolygon(((591135.223367782 6360069.366158976,"
       "591474.242942395 6357471.075010731,591294.252716372 6358609.023431268,"
       "591135.0419414708 6360023.755448561,"
       "591135.223367782 6360069.366158976)))"}};
  for (size_t i = 0; i < sizeof(member_wkt) / sizeof(member_wkt[0]); i++)
  {
    GSERIALIZED *members = geom_in(member_wkt[i][0], -1);
    GSERIALIZED *member = geom_in(member_wkt[i][1], -1);
    assert(members != NULL); assert(member != NULL);
    meos_errno_reset();
    char *mm = geom_relate(members, member, &size_out);
    bool holds = geom_contains(members, member);
    printf("geom_relate(overlapping members, member %zu): %s, contains %d, "
      "errno %d\n", i, mm ? mm : "(NULL)", holds, meos_errno());
    assert(mm != NULL);
    assert(strcmp(mm, "212F11FF2") == 0);
    assert(holds);
    assert(meos_errno() == 0);
    meos_free(mm); meos_free(members); meos_free(member);
  }
  meos_errno_reset();

  /* The relationship of two areas depends on their shapes, never on how thin
   * a part of them is. The triangle below has its base along the bottom side
   * of the square and runs out of it to x = L, so inside the square it is at
   * most 1000/L high: 1e-12 at L = 1e15. For every L each boundary crosses
   * the other's interior and the matrix is 212111212, as CGAL decides it with
   * exact rational midpoints */
  for (int e = 3; e <= 15; e++)
  {
    char sliver_wkt[128];
    snprintf(sliver_wkt, sizeof(sliver_wkt),
      "Polygon((100 100,1e%d 110,1e%d 100,100 100))", e, e);
    GSERIALIZED *square =
      geom_in("Polygon((100 100,100 200,200 200,200 100,100 100))", -1);
    GSERIALIZED *sliver = geom_in(sliver_wkt, -1);
    assert(square != NULL); assert(sliver != NULL);
    meos_errno_reset();
    char *mm = geom_relate(square, sliver, &size_out);
    printf("geom_relate(square, sliver to 1e%d): %s, errno %d\n", e,
      mm ? mm : "(NULL)", meos_errno());
    assert(mm != NULL);
    assert(strcmp(mm, "212111212") == 0);
    assert(meos_errno() == 0);
    meos_free(mm); meos_free(square); meos_free(sliver);
  }
  meos_errno_reset();

  /* A geometry covers itself, whatever its coordinates are and however short
   * its edges. Both records below answered otherwise: the first is a five
   * metre feature in a projected CRS, where the engine split its own edges at
   * points that are not there and answered 2F2F11212; the second is the
   * boundary of an H3 cell, whose edges are a few hundredths of a degree, where
   * the interior went missing and it answered FFFF1FFF2 -- a matrix under which
   * a cell touches itself and contains nothing. Neither is exotic: the two
   * cover the ranges every projected dataset and every cell index live in */
  const char *self_wkt[] = {
    "POLYGON((509005 6617000,509002.5 6617004.3301270185,"
      "508997.5 6617004.3301270185,508995 6617000,"
      "508997.5 6616995.6698729815,509002.5 6616995.6698729815,"
      "509005 6617000))",
    "POLYGON((110.56363551525037 -23.502418506349507,"
      "110.56870217314606 -23.532108271018778,"
      "110.5941357885684 -23.54380157929298,"
      "110.61448404730675 -23.525811891613976,"
      "110.60940975095393 -23.49613923666697,"
      "110.58399482710622 -23.48443916400023,"
      "110.56363551525037 -23.502418506349507))"
  };
  char covers[10] = "T*****FF*";
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *self = geom_in(self_wkt[i], -1);
    assert(self != NULL);
    meos_errno_reset();
    bool self_covers = geom_relate_pattern(self, self, covers);
    printf("geom_relate_pattern(self %d, self %d, covers): %d, errno %d\n",
      i, i, self_covers, meos_errno());
    assert(self_covers == true);
    assert(meos_errno() == 0);
    meos_free(self);
  }

  /* Two areas whose boundaries CROSS share area, however little of it, so
   * they do not merely touch. Every route the engine had to a two-dimensional
   * interior meeting answers by LOCATING A POINT -- a vertex of one geometry
   * inside the other, a point sampled along a boundary edge, an interior
   * witness stepped off the boundary -- and each of those is classified within
   * a band that grows with the size of the coordinates. Where the shared
   * region is thinner than that band no such point can be placed inside it, so
   * every route declines and the interiors read as disjoint.
   * The record below is that case at its smallest: a rectangle, and a thin
   * triangle above it whose apex dips TWO UNITS IN THE LAST PLACE below the
   * rectangle's top edge, at projected coordinates near 6.2e6 where one unit
   * in the last place is 9.3e-10. The apex lies inside the rectangle and
   * nearer to its boundary than the on-boundary band, so it is located ON the
   * boundary and no vertex test can answer; the shared sliver is real all the
   * same, and exact rational arithmetic puts its area strictly above zero.
   * Answering otherwise tells a user that two overlapping areas TOUCH, which
   * is the opposite of the truth. A real protected-area pair fails the same
   * way for the same reason, at a sliver 2.1 units in the last place wide */
  const char *sliver_a =
    "POLYGON((711278.96999999997 6212855.6200000001,"
    "711278.98999999999 6212855.6200000001,"
    "711278.98999999999 6212854.6200000001,"
    "711278.96999999997 6212854.6200000001,"
    "711278.96999999997 6212855.6200000001))";
  const char *sliver_b =
    "POLYGON((711278.97499999998 6212856.6200000001,"
    "711278.98499999999 6212856.6200000001,"
    "711278.97999999998 6212855.6199999982,"
    "711278.97499999998 6212856.6200000001))";
  char sliver_patt[10] = "2********";
  GSERIALIZED *sliver_geo_a = geom_in(sliver_a, -1);
  GSERIALIZED *sliver_geo_b = geom_in(sliver_b, -1);
  assert(sliver_geo_a != NULL);
  assert(sliver_geo_b != NULL);
  meos_errno_reset();
  bool sliver_overlaps = geom_relate_pattern(sliver_geo_a, sliver_geo_b,
    sliver_patt);
  printf("geom_relate_pattern(rectangle, crossing triangle, interiors meet in "
    "area): %d, errno %d\n", sliver_overlaps, meos_errno());
  assert(sliver_overlaps == true);
  assert(meos_errno() == 0);
  meos_errno_reset();
  bool sliver_touches = geom_touches(sliver_geo_a, sliver_geo_b);
  printf("geom_touches(rectangle, crossing triangle): %d, errno %d\n",
    sliver_touches, meos_errno());
  assert(sliver_touches == false);
  assert(meos_errno() == 0);
  meos_free(sliver_geo_a); meos_free(sliver_geo_b);
  meos_errno_reset();

  /* Two areas that share a boundary edge meet along a LINE, however short
   * that edge is. The engine reads the shared stretch from the segment
   * kernel, whose collinear branch first rejects a segment of no length by
   * comparing rx*rx + ry*ry against the geometry tolerance -- a length SQUARED
   * against a length. The threshold therefore stands at the square root of the
   * constant, so every edge shorter than 1e-6 is treated as having no length
   * and reports no overlap, even against an identical copy of itself. Two
   * areas sharing such an edge are then said to meet at a POINT.
   * The record below is that case at projected metres, with the shared edge
   * taken from real protected-area data where it is 3.3e-9 long, beside the
   * same construction at one unit which the engine has always read correctly */
  const char *tiny_a =
    "POLYGON((605623.93903347489 6235507.9605894219,"
    "605623.93903347803 6235507.9605894228,"
    "605624.5 6235508.5,605623.93903347489 6235507.9605894219))";
  const char *tiny_b =
    "POLYGON((605623.93903347489 6235507.9605894219,"
    "605623.93903347803 6235507.9605894228,"
    "605624.5 6235507.0,605623.93903347489 6235507.9605894219))";
  const char *long_a = "POLYGON((0 0,1 0,0.5 1,0 0))";
  const char *long_b = "POLYGON((0 0,1 0,0.5 -1,0 0))";
  char meet_line[10] = "****1****";
  const char *shared_wkt[2][2] = {{long_a, long_b}, {tiny_a, tiny_b}};
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *sa = geom_in(shared_wkt[i][0], -1);
    GSERIALIZED *sb = geom_in(shared_wkt[i][1], -1);
    assert(sa != NULL);
    assert(sb != NULL);
    meos_errno_reset();
    bool meets_line = geom_relate_pattern(sa, sb, meet_line);
    printf("geom_relate_pattern(two areas sharing %s edge, meet along a "
      "line): %d, errno %d\n", i ? "a 3.3e-9" : "a one-unit", meets_line,
      meos_errno());
    assert(meets_line == true);
    assert(meos_errno() == 0);
    meos_free(sa); meos_free(sb);
  }
  meos_errno_reset();

  /* Two GPS steps of about 1e-6 in degrees leaving one vertex in different
   * directions share that vertex and nothing else: they intersect, and their
   * interiors do not meet. Both pairs are real AIS steps: in the first the two
   * start at one vertex, in the second the end of one is the start of the
   * other */
  struct { const char *a, *b; } gpssteps[] = {
    { "LINESTRING(11.198253 55.211805,11.198252 55.211803)",
      "LINESTRING(11.198253 55.211805,11.19825 55.2118)" },
    { "LINESTRING(11.198253 55.211805,11.198252 55.211803)",
      "LINESTRING(11.19825 55.2118,11.198253 55.211805)" },
  };
  for (size_t i = 0; i < sizeof(gpssteps) / sizeof(gpssteps[0]); i++)
  {
    GSERIALIZED *ga = geom_in(gpssteps[i].a, -1);
    GSERIALIZED *gb = geom_in(gpssteps[i].b, -1);
    assert(ga != NULL);
    assert(gb != NULL);
    meos_errno_reset();
    char *gm = geom_relate(ga, gb, &size_out);
    bool gi = geom_intersects(ga, gb);
    printf("geom_relate(%s, %s): %s, intersects %d, errno %d\n",
      gpssteps[i].a, gpssteps[i].b, gm ? gm : "(NULL)", gi, meos_errno());
    assert(gm != NULL);
    assert(strcmp(gm, "FF1F00102") == 0);
    assert(gi == true);
    assert(meos_errno() == 0);
    meos_free(gm); meos_free(ga); meos_free(gb);
  }
  meos_errno_reset();

  /* Where an end of one line lies relative to the other line is a question
   * on three input vertices, with one exact answer. An end half a unit in the
   * last place off the other line, or a few units in the last place from its
   * end, lies off it, which is what CGAL's exact kernel answers for each of
   * these pairs: in the first two the lines share their first vertex and
   * nothing else, and in the other three an end of the second line lies
   * inside the first and nothing else is shared. The pairs run at
   * coordinates near 4.5e15, 4.8e14, 3.3e8, 290 and 0.03 */
  struct { const char *a, *b, *matrix; } lineends[] = {
    { "LINESTRING(0 0,9007199254740990 9007199254740988)",
      "LINESTRING(0 0,4503599627370495 4503599627370495)", "FF1F00102" },
    { "LINESTRING(-283144758449940 485509397516197,"
        "-284886900263520 481648740423073)",
      "LINESTRING(-283144758449940 485509397516197,"
        "-284886900263521 481648740423072)", "FF1F00102" },
    { "LINESTRING(-327175204.0343151 -97720966.76015949,"
        "-327816177.3798351 -97936883.91283894)",
      "LINESTRING(-327335447.3706951 -97774946.04832935,"
        "-327816177.3798342 -97936883.91283894)", "F01FF0102" },
    { "LINESTRING(286.8830701420029 -413.570565510352,"
        "290.10594642651085 -410.84838066357406)",
      "LINESTRING(287.6887820147749 -412.89002537870874,"
        "290.1059464265127 -410.84838066357406)", "F01FF0102" },
    { "LINESTRING(0.030081357121877428 0.00023621927371220153,"
        "0.036577042090003786 0.005648444167555056)",
      "LINESTRING(0.03170527655384636 0.0015892739890230878,"
        "0.036577042090003564 0.005648444167555056)", "F01FF0102" },
  };
  for (size_t i = 0; i < sizeof(lineends) / sizeof(lineends[0]); i++)
  {
    GSERIALIZED *ga = geom_in(lineends[i].a, -1);
    GSERIALIZED *gb = geom_in(lineends[i].b, -1);
    assert(ga != NULL);
    assert(gb != NULL);
    meos_errno_reset();
    char *gm = geom_relate(ga, gb, &size_out);
    printf("geom_relate(two lines meeting at one point, %zu): %s, errno %d\n",
      i, gm ? gm : "(NULL)", meos_errno());
    assert(gm != NULL);
    assert(strcmp(gm, lineends[i].matrix) == 0);
    assert(meos_errno() == 0);
    meos_free(gm); meos_free(ga); meos_free(gb);
  }
  meos_errno_reset();

  /* The first line crosses the slanted edge of the triangle at a point the
   * doubles cannot hold, and the second line ends at (3.05 0.95), the double
   * nearest that crossing, which lies off the edge, inside the triangle. The
   * crossing is in the interior of the lines and the end is not on the
   * boundary of the triangle: the interior meets the boundary at a point, and
   * no boundary meets a boundary. In the second pair the second line ends at
   * the crossing itself, (3 1), which is then in the boundary of the lines,
   * on the boundary of the triangle. CGAL's exact kernel answers both */
  struct { const char *a, *b, *matrix; } crossends[] = {
    { "MULTILINESTRING((1.1 0.3,5.3 1.7),(3.05 0.95,2.68 0.44))",
      "POLYGON((0 0,4 0,1 3,0 0))", "1010F0212" },
    { "MULTILINESTRING((1 0.5,5 1.5),(3 1,2.5 0.5))",
      "POLYGON((0 0,4 0,1 3,0 0))", "1F1000212" },
  };
  for (size_t i = 0; i < sizeof(crossends) / sizeof(crossends[0]); i++)
  {
    GSERIALIZED *ga = geom_in(crossends[i].a, -1);
    GSERIALIZED *gb = geom_in(crossends[i].b, -1);
    assert(ga != NULL);
    assert(gb != NULL);
    meos_errno_reset();
    char *gm = geom_relate(ga, gb, &size_out);
    printf("geom_relate(a line end near a crossing, %zu): %s, errno %d\n",
      i, gm ? gm : "(NULL)", meos_errno());
    assert(gm != NULL);
    assert(strcmp(gm, crossends[i].matrix) == 0);
    assert(meos_errno() == 0);
    meos_free(gm); meos_free(ga); meos_free(gb);
  }
  meos_errno_reset();

  /* A line starting four units in the last place outside the slanted edge of
   * the triangle and running inwards, and one starting four units inside and
   * running outwards: each has a stretch of positive length on the side of
   * its start, however short, so its interior meets both the interior and the
   * exterior of the triangle. CGAL's exact kernel answers both */
  struct { const char *a, *b, *matrix; } nearstarts[] = {
    { "LINESTRING(3.0500000000000016 0.95,2.68 0.44)",
      "POLYGON((0 0,4 0,1 3,0 0))", "1010F0212" },
    { "LINESTRING(3.049999999999998 0.95,3.46 1.24)",
      "POLYGON((0 0,4 0,1 3,0 0))", "1010F0212" },
  };
  for (size_t i = 0; i < sizeof(nearstarts) / sizeof(nearstarts[0]); i++)
  {
    GSERIALIZED *ga = geom_in(nearstarts[i].a, -1);
    GSERIALIZED *gb = geom_in(nearstarts[i].b, -1);
    assert(ga != NULL);
    assert(gb != NULL);
    meos_errno_reset();
    char *gm = geom_relate(ga, gb, &size_out);
    printf("geom_relate(a line starting near an edge, %zu): %s, errno %d\n",
      i, gm ? gm : "(NULL)", meos_errno());
    assert(gm != NULL);
    assert(strcmp(gm, nearstarts[i].matrix) == 0);
    assert(meos_errno() == 0);
    meos_free(gm); meos_free(ga); meos_free(gb);
  }
  meos_errno_reset();

  /* A line runs along the boundary of an area only where it lies on the line
   * of a boundary edge. Traced one unit in the last place outside the slanted
   * edge of the triangle, the line lies outside it; traced one unit inside,
   * it lies inside and ends on the bottom edge; traced exactly, the whole ring
   * lies on the boundary, which it covers. CGAL's exact kernel answers the
   * first two */
  struct { const char *a, *b, *matrix; } alongs[] = {
    { "LINESTRING(4.000000000000001 0,1.0000000000000002 3)",
      "POLYGON((0 0,4 0,1 3,0 0))", "FF1FF0212" },
    { "LINESTRING(3.9999999999999996 0,0.9999999999999999 3)",
      "POLYGON((0 0,4 0,1 3,0 0))", "101F00212" },
    { "LINESTRING(0 0,4 0,1 3,0 0)",
      "POLYGON((0 0,4 0,1 3,0 0))", "F1FFFF2F2" },
  };
  for (size_t i = 0; i < sizeof(alongs) / sizeof(alongs[0]); i++)
  {
    GSERIALIZED *ga = geom_in(alongs[i].a, -1);
    GSERIALIZED *gb = geom_in(alongs[i].b, -1);
    assert(ga != NULL);
    assert(gb != NULL);
    meos_errno_reset();
    char *gm = geom_relate(ga, gb, &size_out);
    printf("geom_relate(a line along an edge, %zu): %s, errno %d\n",
      i, gm ? gm : "(NULL)", meos_errno());
    assert(gm != NULL);
    assert(strcmp(gm, alongs[i].matrix) == 0);
    assert(meos_errno() == 0);
    meos_free(gm); meos_free(ga); meos_free(gb);
  }
  meos_errno_reset();

  /* Two input points are one point exactly where their coordinates are
   * equal, and an input point lies on a segment exactly where it lies on its
   * line within its span. Points 1e-13 apart are two points: the two are
   * disjoint, a point 1e-13 off a segment is off it, and a line 1e-13 long has
   * both of its ends in its boundary, one of them the point and the other
   * outside it. The matrix and the intersects predicate, which reads the
   * points of one geometry against the other without the matrix, answer
   * alike */
  struct { const char *a, *b, *matrix; bool intersects; } tinypts[] = {
    { "POINT(0 0)", "POINT(1e-13 0)", "FF0FFF0F2", false },
    { "LINESTRING(0 0,1e-13 0)", "POINT(1e-13 0)", "FF10F0FF2", true },
    { "POINT(0.5 1e-13)", "LINESTRING(0 0,1 0)", "FF0FFF102", false },
  };
  for (size_t i = 0; i < sizeof(tinypts) / sizeof(tinypts[0]); i++)
  {
    GSERIALIZED *ga = geom_in(tinypts[i].a, -1);
    GSERIALIZED *gb = geom_in(tinypts[i].b, -1);
    assert(ga != NULL);
    assert(gb != NULL);
    meos_errno_reset();
    char *gm = geom_relate(ga, gb, &size_out);
    bool gi = geom_intersects2d(ga, gb);
    printf("geom_relate(%s, %s): %s, intersects %d, errno %d\n", tinypts[i].a,
      tinypts[i].b, gm ? gm : "(NULL)", gi, meos_errno());
    assert(gm != NULL);
    assert(strcmp(gm, tinypts[i].matrix) == 0);
    assert(gi == tinypts[i].intersects);
    assert(meos_errno() == 0);
    meos_free(gm); meos_free(ga); meos_free(gb);
  }
  meos_errno_reset();

  /* Two areas lying on OPPOSITE SIDES of one line share no area, so neither
   * interior holds a point of the other's boundary, however near the two
   * boundaries run. Deciding that from a boundary portion means classifying a
   * point built at the middle of it, and the portion is delimited by crossings
   * solved from the coordinates of both edges: where the two boundaries run
   * within their own rounding of one another, a crossing lands a fraction of a
   * unit in the last place from the edge's own endpoint and leaves a portion
   * shorter than the coordinates resolve. The midpoint of such a portion falls
   * on whichever side of the other boundary the rounding puts it, and reading
   * it as interior reports a boundary inside an area that does not reach it.
   * The interiors settle it instead, and they are decided from the operands'
   * own vertices before any portion is classified.
   * The record below is that case at its smallest: a rectangle whose top edge
   * lies along y = Y0 and one above it whose bottom edge rises ONE UNIT IN THE
   * LAST PLACE off that line at its middle vertex, at projected coordinates
   * near 6.2e6 where one unit in the last place is 9.3e-10. Every vertex of
   * the first satisfies y <= Y0 and every vertex of the second y >= Y0, so the
   * two meet at the two points where both reach the line and nowhere else --
   * which is what makes the answer owed here a property of the construction
   * rather than a comparison with another engine. A real protected-area pair
   * fails the same way for the same reason */
  const char *apart_a =
    "POLYGON((711277 6212854.6200000001,711277 6212855.6200000001,"
    "711279 6212855.6200000001,711281 6212855.6200000001,"
    "711281 6212854.6200000001,711277 6212854.6200000001))";
  const char *apart_b =
    "POLYGON((711277 6212856.6200000001,711281 6212856.6200000001,"
    "711281 6212855.6200000001,711279 6212855.620000001,"
    "711277 6212855.6200000001,711277 6212856.6200000001))";
  GSERIALIZED *apart_geo_a = geom_in(apart_a, -1);
  GSERIALIZED *apart_geo_b = geom_in(apart_b, -1);
  assert(apart_geo_a != NULL);
  assert(apart_geo_b != NULL);
  meos_errno_reset();
  char apart_patt[10] = "F***T****";
  bool apart_touches = geom_relate_pattern(apart_geo_a, apart_geo_b,
    apart_patt);
  printf("geom_relate_pattern(two areas on opposite sides of a line, they only "
    "touch): %d, errno %d\n", apart_touches, meos_errno());
  assert(apart_touches == true);
  assert(meos_errno() == 0);
  meos_errno_reset();
  char apart_interiors[10] = "T********";
  bool apart_overlaps = geom_relate_pattern(apart_geo_a, apart_geo_b,
    apart_interiors);
  printf("geom_relate_pattern(two areas on opposite sides of a line, interiors "
    "meet): %d, errno %d\n", apart_overlaps, meos_errno());
  assert(apart_overlaps == false);
  assert(meos_errno() == 0);
  meos_free(apart_geo_a); meos_free(apart_geo_b);
  meos_errno_reset();

  /* The same construction with one of the two boundaries CIRCULAR. An area
   * below the line y = 0 meets an area above it whose lower boundary is an
   * arc through (4 0), (2 1e-9) and (0 0) -- an arc that touches the line at
   * its two endpoints and stands above it everywhere between, so the two
   * areas share those two points and nothing else, whatever the arithmetic
   * reads. The answer is again a property of the construction.
   * It is the interiors that have to settle it, and until they can be decided
   * for a pair carrying an arc the classification of a boundary portion falls
   * back on that portion's midpoint, which lands on either side of the arc by
   * the residue of the arithmetic that solved the split. #relate_edges_cross
   * decides two straight boundaries from four determinants; the quadratic
   * that meets a line with a circle decides a straight boundary against a
   * circular one just as exactly, which is what lets the interiors answer
   * here. The engine used to contradict itself on this record, reporting an
   * OVERLAP from the matrix while its own overlay answered the two points and
   * no area at all */
  const char *arctouch_a = "POLYGON((0 -1,0 0,2 0,4 0,4 -1,0 -1))";
  const char *arctouch_b =
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(4 0,2 1e-9,0 0),"
    "(0 0,0 1,4 1,4 0)))";
  GSERIALIZED *arctouch_geo_a = geom_in(arctouch_a, -1);
  GSERIALIZED *arctouch_geo_b = geom_in(arctouch_b, -1);
  assert(arctouch_geo_a != NULL);
  assert(arctouch_geo_b != NULL);
  meos_errno_reset();
  char arctouch_patt[10] = "F***T****";
  bool arctouch_touches = geom_relate_pattern(arctouch_geo_a, arctouch_geo_b, arctouch_patt);
  printf("geom_relate_pattern(an area and one bounded below by an arc that "
    "touches it, they only touch): %d, errno %d\n", arctouch_touches,
    meos_errno());
  assert(arctouch_touches == true);
  assert(meos_errno() == 0);
  meos_errno_reset();
  char arctouch_interiors[10] = "T********";
  bool arctouch_overlaps = geom_relate_pattern(arctouch_geo_a, arctouch_geo_b,
    arctouch_interiors);
  printf("geom_relate_pattern(an area and one bounded below by an arc that "
    "touches it, interiors meet): %d, errno %d\n", arctouch_overlaps,
    meos_errno());
  assert(arctouch_overlaps == false);
  assert(meos_errno() == 0);
  meos_free(arctouch_geo_a); meos_free(arctouch_geo_b);
  meos_errno_reset();

  /* The same construction with BOTH boundaries circular. The area below the
   * line y = 0 is bounded above by an arc through (0 0), (2 -1e-9), (4 0),
   * bulging DOWN and away; the area above it is bounded below by an arc
   * through (4 0), (2 1e-9), (0 0), bulging UP and away. The two arcs meet at
   * the two points they share and nowhere else, so the areas share those
   * points and no area, whatever the arithmetic reads.
   * Two arcs are the last pair the crossing route left undecided, and it is
   * the HALF-CHORD of their supporting circles that decides them: it vanishes
   * exactly at a tangency, which touches without passing through. Until this
   * pair could be decided, the interiors could not be settled for two operands
   * that both carry an arc, and the classification of a boundary portion fell
   * back on that portion's midpoint -- which lands on either side of the other
   * boundary by the residue of the arithmetic that solved the split */
  const char *aatouch_a =
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(0 0,2 -1e-9,4 0),"
    "(4 0,4 -1,0 -1,0 0)))";
  const char *aatouch_b =
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(4 0,2 1e-9,0 0),"
    "(0 0,0 1,4 1,4 0)))";
  GSERIALIZED *aatouch_geo_a = geom_in(aatouch_a, -1);
  GSERIALIZED *aatouch_geo_b = geom_in(aatouch_b, -1);
  assert(aatouch_geo_a != NULL);
  assert(aatouch_geo_b != NULL);
  meos_errno_reset();
  char aatouch_patt[10] = "F***T****";
  bool aatouch_touches = geom_relate_pattern(aatouch_geo_a, aatouch_geo_b,
    aatouch_patt);
  printf("geom_relate_pattern(two areas bounded by arcs that touch, they only "
    "touch): %d, errno %d\n", aatouch_touches, meos_errno());
  assert(aatouch_touches == true);
  assert(meos_errno() == 0);
  meos_errno_reset();
  char aatouch_interiors[10] = "T********";
  bool aatouch_overlaps = geom_relate_pattern(aatouch_geo_a, aatouch_geo_b,
    aatouch_interiors);
  printf("geom_relate_pattern(two areas bounded by arcs that touch, interiors "
    "meet): %d, errno %d\n", aatouch_overlaps, meos_errno());
  assert(aatouch_overlaps == false);
  assert(meos_errno() == 0);
  meos_free(aatouch_geo_a); meos_free(aatouch_geo_b);
  meos_errno_reset();

  /* A line clipped by a surface reads the surface's edges out of an R-tree
   * once there are enough of them to index, and that index only answers a
   * query carrying the SRID its own entries carry. Where the query states a
   * different one the search reports -1 rather than a count, which a loop
   * bounded by the answer does not enter at all.
   * The record below is that case at its smallest: an arc clipped by a
   * polygon of 200 sides, both carrying a projected SRID, which is the shape
   * a real projected corpus takes. The answer is the SAME geometry the pair
   * has with no SRID at all -- an SRID names the frame the coordinates are
   * read in and cannot move the points -- so the pair carries its own oracle
   * and needs no reference engine */
  int32 pip_srid = 3812;
  /* A diamond of 200 sides, walked as four straight runs of 50 so the ring
   * needs arithmetic only: the step that compiles and runs meos/test links no
   * math library, and a vertex placed with a trigonometric function fails it
   * at the linker rather than in any test */
  int pip_per_side = 50;
  int pip_sides = 4 * pip_per_side;
  size_t pip_cap = (size_t) pip_sides * 48 + 64;
  char *pip_wkt = malloc(pip_cap);
  int pip_off = snprintf(pip_wkt, pip_cap, "SRID=%d;POLYGON((", pip_srid);
  for (int i = 0; i <= pip_sides; i++)
  {
    int k = i % pip_sides;
    int side = k / pip_per_side;
    double f = (double) (k % pip_per_side) / pip_per_side;
    /* (100,0) -> (0,100) -> (-100,0) -> (0,-100) -> back */
    double xs[4] = { 100.0, 0.0, -100.0, 0.0 };
    double ys[4] = { 0.0, 100.0, 0.0, -100.0 };
    double xe = xs[(side + 1) % 4], ye = ys[(side + 1) % 4];
    pip_off += snprintf(pip_wkt + pip_off, pip_cap - pip_off, "%s%.9f %.9f",
      i ? "," : "", xs[side] + f * (xe - xs[side]),
      ys[side] + f * (ye - ys[side]));
  }
  snprintf(pip_wkt + pip_off, pip_cap - pip_off, "))");
  char pip_arc[192];
  snprintf(pip_arc, sizeof pip_arc,
    "SRID=%d;CIRCULARSTRING(-200 0,0 20,200 0)", pip_srid);
  GSERIALIZED *pip_poly = geom_in(pip_wkt, -1);
  GSERIALIZED *pip_line = geom_in(pip_arc, -1);
  assert(pip_poly != NULL);
  assert(pip_line != NULL);
  meos_errno_reset();
  GSERIALIZED *pip_res = geom_intersection2d(pip_line, pip_poly);
  printf("geom_intersection2d(an arc, a 200-sided polygon, both with an "
    "SRID): %s, errno %d\n", pip_res ? "answered" : "NULL", meos_errno());
  assert(pip_res != NULL);
  assert(meos_errno() == 0);
  /* The same pair in the unnamed frame answers the same points */
  char *pip_res_wkt = geo_as_text(pip_res, 6, &size_out);
  char *pip_plain_wkt = pip_wkt + strlen("SRID=3812;");
  GSERIALIZED *pip_poly0 = geom_in(pip_plain_wkt, -1);
  GSERIALIZED *pip_line0 = geom_in("CIRCULARSTRING(-200 0,0 20,200 0)", -1);
  GSERIALIZED *pip_res0 = geom_intersection2d(pip_line0, pip_poly0);
  char *pip_res0_wkt = pip_res0 ? geo_as_text(pip_res0, 6, &size_out) : NULL;
  printf("  the same pair carrying no SRID answers the same points: %d\n",
    (pip_res_wkt && pip_res0_wkt && strcmp(pip_res_wkt, pip_res0_wkt) == 0));
  assert(pip_res_wkt && pip_res0_wkt);
  assert(strcmp(pip_res_wkt, pip_res0_wkt) == 0);
  assert(meos_errno() == 0);
  meos_free(pip_res_wkt); meos_free(pip_res0_wkt);
  meos_free(pip_res); meos_free(pip_res0);
  meos_free(pip_poly); meos_free(pip_line); meos_free(pip_poly0); meos_free(pip_line0);
  free(pip_wkt);
  meos_errno_reset();

  /* An arc of radius 1 at magnitude 1e5 sweeping 1e-3 and rising from Z 1 to
   * 3, crossed by a line along its radius at Z 9. The crossing lies on both,
   * which determine two elevations there, so the answer carries none: the
   * arc reads its own crossing within the rounding of the construction */
  GSERIALIZED *lift_arc = geom_in("CIRCULARSTRING Z ("
    "100000.92106099401 60000.389418342311 1, "
    "100000.9208661697 60000.389878824106 2, "
    "100000.92067111519 60000.390339208439 3)", -1);
  GSERIALIZED *lift_line = geom_in("LINESTRING Z ("
    "100000.92004264702 60000.389258946787 9, "
    "100000.92188457424 60000.390038243982 9)", -1);
  assert(lift_arc != NULL);
  assert(lift_line != NULL);
  GSERIALIZED *lift_res = geom_intersection2d(lift_arc, lift_line);
  assert(lift_res != NULL);
  char *lift_wkt = geo_as_text(lift_res, 17, &size_out);
  printf("geom_intersection2d(a flat arc rising from Z 1 to 3, a line across "
    "it at Z 9): %s\n", lift_wkt);
  assert(strncmp(lift_wkt, "POINT(", 6) == 0);
  meos_free(lift_wkt); meos_free(lift_res); meos_free(lift_arc); meos_free(lift_line);
  meos_errno_reset();

  /* Two parallel lines 1e-13 apart, at Z 1 and Z 5. Neither passes within the
   * rounding of a construction, 4 epsilon of 2, of a vertex of the other, so
   * each vertex of the union takes the elevation of its own line */
  GSERIALIZED *lift_low = geom_in("LINESTRING Z (0 0 1, 1 0 1)", -1);
  GSERIALIZED *lift_high = geom_in("LINESTRING Z (0.5 1e-13 5, 2 1e-13 5)",
    -1);
  assert(lift_low != NULL);
  assert(lift_high != NULL);
  GSERIALIZED *lift_un = geom_union2d(lift_low, lift_high);
  assert(lift_un != NULL);
  char *lift_un_wkt = geo_as_text(lift_un, 17, &size_out);
  printf("geom_union2d(a line at Z 1, a parallel one 1e-13 away at Z 5): %s\n",
    lift_un_wkt);
  assert(strcmp(lift_un_wkt,
    "MULTILINESTRING Z ((0 0 1,1 0 1),(0.5 1e-13 5,2 1e-13 5))") == 0);
  meos_free(lift_un_wkt); meos_free(lift_un); meos_free(lift_low); meos_free(lift_high);
  meos_errno_reset();

  /* Two triangles whose edges cross at a point no double holds: each vertex
   * of the intersection is an input vertex or the double nearest the exact
   * crossing of two edges, here (0.7071216151430605 0.46451628906371) */
  GSERIALIZED *near_a = geom_in("POLYGON((0.7955903636001161 "
    "0.5727817318599232,-0.43175203819581276 0.8491234530557167,"
    "-0.09442255849364178 -0.516389809338109,0.7955903636001161 "
    "0.5727817318599232))", -1);
  GSERIALIZED *near_b = geom_in("POLYGON((0.6340843022934508 "
    "1.0853538143171477,0.4817653623610816 0.4088454218578439,"
    "1.23443322478657 0.5947806781551266,0.6340843022934508 "
    "1.0853538143171477))", -1);
  assert(near_a != NULL);
  assert(near_b != NULL);
  GSERIALIZED *near_res = geom_intersection2d(near_a, near_b);
  assert(near_res != NULL);
  char *near_wkt = geo_as_text(near_res, 17, &size_out);
  printf("geom_intersection2d(two triangles whose edges cross at a point no "
    "double holds): %s\n", near_wkt);
  assert(strcmp(near_wkt, "POLYGON((0.7955903636001161 0.5727817318599232,"
    "0.5320370876822902 0.6321219500316013,0.4817653623610816 "
    "0.4088454218578439,0.7071216151430605 0.46451628906371,"
    "0.7955903636001161 0.5727817318599232))") == 0);
  meos_free(near_wkt); meos_free(near_res); meos_free(near_a); meos_free(near_b);
  meos_errno_reset();

  /* Two lines meet where their segments do: at the crossing, written in each
   * coordinate as the double nearest the exact point, and at a shared end, as
   * that end. The first pair crosses at an angle near 1e-8, where the first
   * line read back at a rounded parameter stands 1.2e8 doubles from the
   * crossing; the second meets at an end, which the first line read back at
   * the parameter 1 misses by 256 doubles */
  const char *clip_lines[2][2] = {
    { "LINESTRING(0.45751931334057844 -0.181372601208388,"
        "1.0898390479539732 0.521430542749709)",
      "LINESTRING(0.10419740748424167 -0.5740786073692647,"
        "1.1377233477071886 0.5746524142926592)" },
    { "LINESTRING(-1124630.0372259333 -1825166.1680862259,"
        "3444.073664133786 -173667.21248874068)",
      "LINESTRING(3444.073664133786 -173667.21248874068,"
        "31589.535620937706 757587.245557281)" } };
  const double clip_meet[2][2] = {
    { 0.905890263510826, 0.3169773571901015 },
    { 3444.073664133786, -173667.21248874068 } };
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *la = geom_in(clip_lines[i][0], -1);
    GSERIALIZED *lb = geom_in(clip_lines[i][1], -1);
    assert(la != NULL);
    assert(lb != NULL);
    GSERIALIZED *meet = geom_intersection2d(la, lb);
    GSERIALIZED *want = geompoint_make2d(0, clip_meet[i][0], clip_meet[i][1]);
    assert(meet != NULL);
    assert(want != NULL);
    char *meet_hex = geo_as_hexewkb(meet, WKB_NDR, &size_out);
    char *want_hex = geo_as_hexewkb(want, WKB_NDR, &size_out);
    printf("geom_intersection2d(two lines %s): %s\n",
      i ? "sharing an end" : "crossing at an angle near 1e-8",
      strcmp(meet_hex, want_hex) == 0 ? "the point they determine" : meet_hex);
    assert(strcmp(meet_hex, want_hex) == 0);
    meos_free(meet_hex); meos_free(want_hex); meos_free(meet); meos_free(want);
    meos_free(la); meos_free(lb);
  }
  meos_errno_reset();

  /* Where two lines carrying Z meet, the point carries the elevation both
   * hold there, exactly where they hold one. The first pair lies on the plane
   * z = 2^20 x, so the two hold one elevation at their crossing, its nearest
   * double 882.1446861201454, which each line read back in doubles at the
   * crossing misses by more than any band of the elevation; the second lies on
   * two planes a few doubles apart, which hold two elevations there, so the
   * point is the planar one */
  const char *lift_lines[2][2] = {
    { "LINESTRING Z (-0.9649002594580663 -0.2657647316960138 "
        "-1011771.2544615014, 0.9630669391407999 0.2661586473040449 "
        "1009848.8787765034)",
      "LINESTRING Z (0.0673869799156356 -0.9971668705990755 "
        "70660.36985201751, -0.06569572975847816 0.9984004653697702 "
        "-68886.965527226)" },
    { "LINESTRING Z (-0.9801068926702747 -0.19929084071540887 "
        "-0.9801068926702747, 0.9794404500367355 0.20092686465242537 "
        "0.9794404500367355)",
      "LINESTRING Z (-0.9995086210300382 -0.022446779089349868 "
        "-0.999508621030038, 0.9999545075414508 0.023891083216899478 "
        "0.999954507541451)" } };
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *la = geom_in(lift_lines[i][0], -1);
    GSERIALIZED *lb = geom_in(lift_lines[i][1], -1);
    assert(la != NULL);
    assert(lb != NULL);
    GSERIALIZED *meet = geom_intersection2d(la, lb);
    GSERIALIZED *want = i ?
      geompoint_make2d(0, -0.000933830321879449, 0.0006953436600629695) :
      geompoint_make3d(0, 0.0008412787305070356, 0.0006819706168199973,
        882.1446861201454);
    assert(meet != NULL);
    assert(want != NULL);
    char *meet_hex = geo_as_hexewkb(meet, WKB_NDR, &size_out);
    char *want_hex = geo_as_hexewkb(want, WKB_NDR, &size_out);
    printf("geom_intersection2d(two lines carrying Z %s): %s\n",
      i ? "on planes a few doubles apart" : "on one steep plane",
      strcmp(meet_hex, want_hex) == 0 ? "the point they determine" : meet_hex);
    assert(strcmp(meet_hex, want_hex) == 0);
    meos_free(meet_hex); meos_free(want_hex); meos_free(meet); meos_free(want);
    meos_free(la); meos_free(lb);
  }
  meos_errno_reset();

  /* The box of an arc takes its size from the arc. A semicircle through
   * (0 0), (s s) and (2s 0) is 2s wide and s high, and it holds its own middle
   * vertex (s s), so it intersects that point at every s. A box read off the
   * circumcentre with an absolute bound is, at s = 2^-16, the box of the
   * chord, of height 0, which the point lies outside, and at s = 2^-28 the
   * box of a circle on the two ends. Halving a double is exact, so the box at
   * s is the box at 1 times s to the last bit; it may hold a rounding more
   * than the arc, and never less */
  double semi_s = 1.0, semi_unit[4] = {0, 0, 0, 0};
  int semi_ok = 0;
  for (int k = 0; k >= -40; k--, semi_s *= 0.5)
  {
    char semi_wkt[160], apex_wkt[96];
    snprintf(semi_wkt, sizeof semi_wkt,
      "CIRCULARSTRING(0 0,%.17g %.17g,%.17g 0)", semi_s, semi_s, 2 * semi_s);
    snprintf(apex_wkt, sizeof apex_wkt, "POINT(%.17g %.17g)", semi_s, semi_s);
    GSERIALIZED *semi = geom_in(semi_wkt, -1);
    GSERIALIZED *apex = geom_in(apex_wkt, -1);
    assert(semi != NULL); assert(apex != NULL);
    STBox *semi_box = geo_to_stbox(semi);
    assert(semi_box != NULL);
    double b[4] = {semi_box->xmin, semi_box->ymin, semi_box->xmax,
      semi_box->ymax};
    if (k == 0)
      memcpy(semi_unit, b, sizeof b);
    assert(geom_intersects2d(semi, apex));
    assert(b[0] <= 0.0 && b[1] <= 0.0);
    assert(b[2] >= 2 * semi_s && b[3] >= semi_s);
    assert(b[2] - b[0] <= 2 * semi_s * (1.0 + 1e-13));
    assert(b[3] - b[1] <= semi_s * (1.0 + 1e-13));
    for (int i = 0; i < 4; i++)
      assert(b[i] == semi_unit[i] * semi_s);
    semi_ok++;
    meos_free(semi_box); meos_free(semi); meos_free(apex);
  }
  printf("the box of a semicircle holds it, and meets its middle vertex, at "
    "%d scales from 1 to 2^-40, the same box to the last bit\n", semi_ok);
  assert(semi_ok == 41);
  meos_errno_reset();

  /* The distance from a point to an arc takes its size from the arc too. The
   * same semicircle has its centre at (s 0) and its radius s, so the point
   * (s 2s) above its top lies at distance s from it, exactly: the power of
   * the point over its distance to the centre plus the radius is 3s^2 / 3s.
   * Its middle vertex (s s) lies on it, at distance 0. A distance read off
   * the circumcentre with an absolute bound is, at s = 2^-16, the distance
   * to the chord, 2s */
  double dist_s = 1.0;
  int dist_ok = 0;
  for (int k = 0; k >= -40; k--, dist_s *= 0.5)
  {
    char semi_wkt[160], above_wkt[96], apex_wkt[96];
    snprintf(semi_wkt, sizeof semi_wkt,
      "CIRCULARSTRING(0 0,%.17g %.17g,%.17g 0)", dist_s, dist_s, 2 * dist_s);
    snprintf(above_wkt, sizeof above_wkt, "POINT(%.17g %.17g)", dist_s,
      2 * dist_s);
    snprintf(apex_wkt, sizeof apex_wkt, "POINT(%.17g %.17g)", dist_s, dist_s);
    GSERIALIZED *semi = geom_in(semi_wkt, -1);
    GSERIALIZED *above = geom_in(above_wkt, -1);
    GSERIALIZED *apex = geom_in(apex_wkt, -1);
    assert(semi != NULL); assert(above != NULL); assert(apex != NULL);
    assert(geom_distance2d(semi, above) == dist_s);
    assert(geom_distance2d(semi, apex) == 0.0);
    assert(geom_dwithin2d(semi, apex, 0.0));
    dist_ok++;
    meos_free(semi); meos_free(above); meos_free(apex);
  }
  printf("the distance from a point to a semicircle is its closed form, and "
    "its middle vertex lies on it, at %d scales from 1 to 2^-40\n", dist_ok);
  assert(dist_ok == 41);
  meos_errno_reset();
  /* The box of an arc with Z or M holds the arc, and its Z range is that of its
   * three vertices. A temporal point within reach of an arc with Z by their boxes
   * reaches the error of its 3D distance */
  {
    static const char *const arc_box_wkt[] = {
      "CIRCULARSTRING Z(5 0 2,3 4 9,0 5 2)",
      "CIRCULARSTRING M(5 0 2,3 4 9,0 5 2)",
      "CIRCULARSTRING ZM(5 0 2 1,3 4 9 1,0 5 2 1)",
      "COMPOUNDCURVE Z(CIRCULARSTRING Z(5 0 2,3 4 9,0 5 2),(0 5 2,0 5 2.5))",
      "MULTICURVE Z(CIRCULARSTRING Z(5 0 2,3 4 9,0 5 2))",
      "CURVEPOLYGON Z(CIRCULARSTRING Z(5 0 2,0 5 9,-5 0 2,0 -5 2,5 0 2))",
      "GEOMETRYCOLLECTION Z(CIRCULARSTRING Z(5 0 2,3 4 9,0 5 2))",
    };
    for (size_t i = 0; i < sizeof arc_box_wkt / sizeof arc_box_wkt[0]; i++)
    {
      GSERIALIZED *arc = geom_in(arc_box_wkt[i], -1);
      assert(arc != NULL);
      STBox *box = geo_to_stbox(arc);
      assert(box->xmin <= box->xmax && box->ymin <= box->ymax);
      assert(box->xmax >= 5.0 && box->xmax < 5.000001);
      assert(box->ymax >= 5.0 && box->ymax < 5.000001);
      if (MEOS_FLAGS_GET_Z(box->flags))
        assert(box->zmin == 2.0 && box->zmax == 9.0);
      meos_free(box); meos_free(arc);
    }
    GSERIALIZED *arc = geom_in("CIRCULARSTRING Z(5 0 2,3 4 2,0 5 2)", -1);
    Temporal *trip = tgeompoint_in(
      "[POINT Z(0 0 0)@2001-01-01, POINT Z(1 1 1)@2001-01-02]");
    meos_errno_reset();
    edwithin_tgeo_geo(trip, arc, 100.0, false);
    assert(meos_errno() != 0);
    meos_errno_reset();
    meos_free(arc); meos_free(trip);
    printf("the box of an arc with Z or M holds the arc\n");
  }

  /* A segment and an arc take their distance to an arc from its size in the
   * same way. The segment from (0 2s) to (2s 2s) and the arc through (0 3s),
   * (s 2s) and (2s 3s), whose centre is (s 3s) and whose lowest point is
   * (s 2s), each lie at distance s from the semicircle, exactly: the nearest
   * point of the semicircle is its top (s s). A circle read as its chord below
   * an absolute bound on twice the area of the arc, 4s^2 against 1e-8 from
   * s = 2^-16, puts them at 2s and 3s, and a whole circle read from ends
   * closer than 1e-8, from s = 2^-28, at 0.79s and 0.59s */
  double seg_s = 1.0;
  int seg_ok = 0;
  for (int k = 0; k >= -40; k--, seg_s *= 0.5)
  {
    char semi_wkt[160], seg_wkt[128], arc_wkt[160];
    snprintf(semi_wkt, sizeof semi_wkt,
      "CIRCULARSTRING(0 0,%.17g %.17g,%.17g 0)", seg_s, seg_s, 2 * seg_s);
    snprintf(seg_wkt, sizeof seg_wkt, "LINESTRING(0 %.17g,%.17g %.17g)",
      2 * seg_s, 2 * seg_s, 2 * seg_s);
    snprintf(arc_wkt, sizeof arc_wkt,
      "CIRCULARSTRING(0 %.17g,%.17g %.17g,%.17g %.17g)", 3 * seg_s, seg_s,
      2 * seg_s, 2 * seg_s, 3 * seg_s);
    GSERIALIZED *semi = geom_in(semi_wkt, -1);
    GSERIALIZED *seg = geom_in(seg_wkt, -1);
    GSERIALIZED *arc = geom_in(arc_wkt, -1);
    assert(semi != NULL); assert(seg != NULL); assert(arc != NULL);
    assert(geom_distance2d(semi, seg) == seg_s);
    assert(geom_distance2d(seg, semi) == seg_s);
    assert(geom_distance2d(semi, arc) == seg_s);
    seg_ok++;
    meos_free(semi); meos_free(seg); meos_free(arc);
  }
  printf("the distance from a segment and from an arc to a semicircle is its "
    "closed form at %d scales from 1 to 2^-40\n", seg_ok);
  assert(seg_ok == 41);
  meos_errno_reset();

  /* Three pairs relate the same way at every scale, fixed by construction:
   * the segment from (s/2 s/2) to (s s) crosses the right half of the circle
   * of radius s about the origin at 45 degrees, away from its vertices; that
   * circle relates to itself as equal; and the square of half side s/2 about
   * the origin lies strictly inside it. Whether a segment has no length,
   * whether a line or a ray is tangent to a circle and whether three points of
   * an arc lie on one line are questions on input vertices, and each is
   * decided exactly. Read against an absolute bound, a squared length or the
   * square of a half-chord drops the segment from s = 2^-20, and the ray from
   * a witness a step inside the circle from s = 2^-11, which leaves the
   * interior of the circle empty. The step the interior witness takes, the
   * band within which a point lies on an edge and the band within which an
   * edge end lies on a ray are each sized from the edge's own coordinates, so
   * none of them crosses the circle at any scale, and whether the square
   * encloses area is the exact sign of its shoelace sum, which no scale
   * turns to zero */
  double exs_s = 1.0;
  int exs_ok = 0;
  for (int k = 0; k >= -40; k--, exs_s *= 0.5)
  {
    char arc_wkt[160], seg_wkt[128], circ_wkt[160], sq_wkt[256];
    snprintf(arc_wkt, sizeof arc_wkt,
      "CIRCULARSTRING(0 %.17g,%.17g 0,0 %.17g)", -exs_s, exs_s, exs_s);
    snprintf(seg_wkt, sizeof seg_wkt, "LINESTRING(%.17g %.17g,%.17g %.17g)",
      exs_s / 2, exs_s / 2, exs_s, exs_s);
    snprintf(circ_wkt, sizeof circ_wkt,
      "CURVEPOLYGON(CIRCULARSTRING(%.17g 0,%.17g 0,%.17g 0))", -exs_s, exs_s,
      -exs_s);
    double h = exs_s / 2;
    snprintf(sq_wkt, sizeof sq_wkt,
      "POLYGON((%.17g %.17g,%.17g %.17g,%.17g %.17g,%.17g %.17g,%.17g %.17g))",
      -h, -h, h, -h, h, h, -h, h, -h, -h);
    GSERIALIZED *arc = geom_in(arc_wkt, -1);
    GSERIALIZED *seg = geom_in(seg_wkt, -1);
    GSERIALIZED *circ = geom_in(circ_wkt, -1);
    GSERIALIZED *sq = geom_in(sq_wkt, -1);
    assert(arc != NULL); assert(seg != NULL);
    assert(circ != NULL); assert(sq != NULL);
    assert(geom_intersects2d(seg, arc));
    assert(geom_intersects2d(arc, seg));
    char *self = geom_relate(circ, circ, &size_out);
    char *inside = geom_relate(circ, sq, &size_out);
    assert(self != NULL); assert(inside != NULL);
    assert(strcmp(self, "2FFF1FFF2") == 0);
    assert(strcmp(inside, "212FF1FF2") == 0);
    exs_ok++;
    meos_free(self); meos_free(inside); meos_free(arc); meos_free(seg); meos_free(circ); meos_free(sq);
  }
  printf("a segment crossing an arc, a circle against itself and a square "
    "inside it relate alike at %d scales from 1 to 2^-40\n", exs_ok);
  assert(exs_ok == 41);
  meos_errno_reset();

  /* Two members of a multi-surface bound one region where they share a stretch
   * of boundary and two regions where they do not. The square of side s and
   * the rectangle whose left side stands 5e-13 s to the right of the square's
   * right side share none: the gap is hundreds of times the rounding of their
   * coordinates at every scale, so the centre of the square lies in the
   * interior of their union. Read against an absolute distance, the two facing
   * sides are one stretch the union keeps once, the square loses its right
   * side and its centre falls outside. Two squares sharing a side exactly are
   * one region, and the middle of that side lies in its interior */
  double sp_s = 1.0;
  int sp_ok = 0;
  for (int k = 0; k >= -40; k--, sp_s *= 0.5)
  {
    char gap_wkt[512], shared_wkt[512], centre_wkt[96], side_wkt[96];
    double g = sp_s + 5e-13 * sp_s, s2 = 2 * sp_s;
    snprintf(gap_wkt, sizeof gap_wkt,
      "MULTIPOLYGON(((0 0,%.17g 0,%.17g %.17g,0 %.17g,0 0)),"
      "((%.17g 0,%.17g 0,%.17g %.17g,%.17g %.17g,%.17g 0)))",
      sp_s, sp_s, sp_s, sp_s, g, s2, s2, sp_s, g, sp_s, g);
    snprintf(shared_wkt, sizeof shared_wkt,
      "MULTIPOLYGON(((0 0,%.17g 0,%.17g %.17g,0 %.17g,0 0)),"
      "((%.17g 0,%.17g 0,%.17g %.17g,%.17g %.17g,%.17g 0)))",
      sp_s, sp_s, sp_s, sp_s, sp_s, s2, s2, sp_s, sp_s, sp_s, sp_s);
    snprintf(centre_wkt, sizeof centre_wkt, "POINT(%.17g %.17g)", sp_s / 2,
      sp_s / 2);
    snprintf(side_wkt, sizeof side_wkt, "POINT(%.17g %.17g)", sp_s, sp_s / 2);
    GSERIALIZED *gap = geom_in(gap_wkt, -1);
    GSERIALIZED *shared = geom_in(shared_wkt, -1);
    GSERIALIZED *centre = geom_in(centre_wkt, -1);
    GSERIALIZED *side = geom_in(side_wkt, -1);
    assert(gap != NULL); assert(shared != NULL);
    assert(centre != NULL); assert(side != NULL);
    char *apart = geom_relate(centre, gap, &size_out);
    char *joined = geom_relate(side, shared, &size_out);
    assert(apart != NULL); assert(joined != NULL);
    assert(strcmp(apart, "0FFFFF212") == 0);
    assert(strcmp(joined, "0FFFFF212") == 0);
    sp_ok++;
    meos_free(apart); meos_free(joined); meos_free(gap); meos_free(shared); meos_free(centre);
    meos_free(side);
  }
  printf("a point relates alike to two members apart by 5e-13 s and to two "
    "sharing a side at %d scales from 1 to 2^-40\n", sp_ok);
  assert(sp_ok == 41);
  meos_errno_reset();

  /* Two circles cross where the distance between their centres lies between
   * the difference and the sum of their radii, and touch where it equals one
   * of them, which the input points fixing the circles decide exactly rather
   * than centres and radii constructed from them. Two semicircles of radius s
   * whose centres stand 1e-6 s apart cross, and two facing each other 1e-6 s
   * short of touching meet nowhere, at every scale: read against an absolute
   * distance on constructed centres and radii, the first pair reads as
   * disjoint and the second as touching once 1e-6 s falls under 1e-12. The
   * coordinates are scaled by ldexp, which is exact */
  double ac_s = 1.0;
  int ac_ok = 0;
  for (int k = 0; k >= -40; k--, ac_s *= 0.5)
  {
    char cross_a[256], cross_b[256], near_a[256], near_b[256];
    snprintf(cross_a, sizeof cross_a,
      "CIRCULARSTRING(%.17g 0,0 %.17g,%.17g 0)", -ac_s, ac_s, ac_s);
    snprintf(cross_b, sizeof cross_b,
      "CIRCULARSTRING(%.17g 0,%.17g %.17g,%.17g 0)",
      ldexp(-0.99999899999999997, k), ldexp(9.9999999999999995e-07, k),
      ac_s, ldexp(1.0000009999999999, k));
    snprintf(near_a, sizeof near_a,
      "CIRCULARSTRING(0 %.17g,%.17g 0,0 %.17g)", -ac_s, ac_s, ac_s);
    snprintf(near_b, sizeof near_b,
      "CIRCULARSTRING(%.17g %.17g,%.17g 0,%.17g %.17g)",
      ldexp(2.0000010000000001, k), ac_s, ldexp(1.0000009999999999, k),
      ldexp(2.0000010000000001, k), -ac_s);
    GSERIALIZED *ca = geom_in(cross_a, -1), *cb = geom_in(cross_b, -1);
    GSERIALIZED *na = geom_in(near_a, -1), *nb = geom_in(near_b, -1);
    assert(ca != NULL); assert(cb != NULL);
    assert(na != NULL); assert(nb != NULL);
    assert(geom_intersects2d(ca, cb) == true);
    assert(geom_intersects2d(na, nb) == false);
    ac_ok++;
    meos_free(ca); meos_free(cb); meos_free(na); meos_free(nb);
  }
  printf("two semicircles 1e-6 s apart cross and two 1e-6 s short of touching "
    "meet nowhere, at %d scales from 1 to 2^-40\n", ac_ok);
  assert(ac_ok == 41);
  meos_errno_reset();

  /* A segment has no direction only where its two ends are one vertex, and
   * any other segment, however short, gives each point along it a parameter
   * of its own. The square of side s with a fifth vertex 5e-13 s from a
   * corner, on its top side or on its left side, is a region and relates to
   * itself as one at every scale. Read against an absolute length, the short
   * side takes every point to its start, the portions the matrix walks along
   * it are misplaced, and the square reads as crossing itself */
  double se_s = 1.0;
  int se_ok = 0;
  for (int k = 0; k >= -40; k--, se_s *= 0.5)
  {
    char top_wkt[256], left_wkt[256];
    double se_e = 5e-13 * se_s;
    snprintf(top_wkt, sizeof top_wkt,
      "POLYGON((0 0,%.17g 0,%.17g %.17g,%.17g %.17g,0 %.17g,0 0))",
      se_s, se_s, se_s, se_e, se_s, se_s);
    snprintf(left_wkt, sizeof left_wkt,
      "POLYGON((0 0,%.17g 0,%.17g %.17g,0 %.17g,0 %.17g,0 0))",
      se_s, se_s, se_s, se_s, se_e);
    GSERIALIZED *top = geom_in(top_wkt, -1);
    GSERIALIZED *left = geom_in(left_wkt, -1);
    assert(top != NULL); assert(left != NULL);
    char *m_top = geom_relate(top, top, &size_out);
    char *m_left = geom_relate(left, left, &size_out);
    assert(m_top != NULL); assert(m_left != NULL);
    assert(strcmp(m_top, "2FFF1FFF2") == 0);
    assert(strcmp(m_left, "2FFF1FFF2") == 0);
    se_ok++;
    meos_free(m_top); meos_free(m_left); meos_free(top); meos_free(left);
  }
  printf("a square with a side 5e-13 s long relates to itself as a region at "
    "%d scales from 1 to 2^-40\n", se_ok);
  assert(se_ok == 41);
  meos_errno_reset();

  /* A ring encloses area exactly where the shoelace sum of its vertices is
   * not zero. The triangle (0 0), (s 0), (s/2 1e-13 s) encloses 5e-14 s^2, so
   * at every scale it is a region holding the point (s/2 2.5e-14 s) in its
   * interior. Read against a band that area is none, and the triangle is
   * taken for the linework it traces, on which the point does not lie */
  double sl_s = 1.0;
  int sl_ok = 0;
  for (int k = 0; k >= -40; k--, sl_s *= 0.5)
  {
    char tri_wkt[256], pt_wkt[96];
    snprintf(tri_wkt, sizeof tri_wkt,
      "POLYGON((0 0,%.17g 0,%.17g %.17g,0 0))", sl_s, sl_s / 2, 1e-13 * sl_s);
    snprintf(pt_wkt, sizeof pt_wkt, "POINT(%.17g %.17g)", sl_s / 2,
      2.5e-14 * sl_s);
    GSERIALIZED *tri = geom_in(tri_wkt, -1);
    GSERIALIZED *pt = geom_in(pt_wkt, -1);
    assert(tri != NULL); assert(pt != NULL);
    char *m = geom_relate(tri, pt, &size_out);
    assert(m != NULL);
    assert(strcmp(m, "0F2FF1FF2") == 0);
    sl_ok++;
    meos_free(m); meos_free(tri); meos_free(pt);
  }
  printf("a triangle enclosing 5e-14 s^2 holds its point at %d scales from 1 "
    "to 2^-40\n", sl_ok);
  assert(sl_ok == 41);
  meos_errno_reset();

  /* The distance between curves is checked on the cases PostGIS gives its
   * own unit tests for the distance fixes of its 3.6 line (ticket 5989): a
   * point outside a curve polygon beside its arc, a point beside the arc of a
   * compound-curve polygon at projected coordinates, a multisurface of
   * compound curves against a polygon, an arc inside the circle of a
   * semicircle, and a closed circle against that semicircle, each to the
   * tolerance its test gives. The last pair is a segment whose line crosses
   * the circle of an arc away from the arc: the nearest point of the arc is
   * its end (-51.606 11.029), 21.134199125017 from the segment, which a
   * stroke of the arc into a million points gives too. With the crossings of
   * the line built from the end of the segment nearest the centre of the arc,
   * they lie off the circle and the pair reads 0. The seventh pair is a
   * segment and an arc whose end (1 50) lies at distance 1 from the segment,
   * which reads 50.01 while the kernel measures only the ends of the segment
   * against the arc */
  static const struct { const char *a, *b; double dist, tol; } curve_dist[] =
  {
    {"CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(0 0,-1 5,0 10),"
       "(0 10,-10 10,-10 0,0 0)))", "POINT(-0.5 5)", 0.5, 1e-6},
    {"CURVEPOLYGON(COMPOUNDCURVE((129296 142584,94722 100435,91618 97138,"
       "57306 60686,26874 28357,13059 34228,14572 65506,14593 65948,"
       "14616 66389),CIRCULARSTRING(14616 66389,17955 101124,24417 135415,"
       "24655 136418,24895 137421),(24895 137421,25472 139809,19354 141285,"
       "0 0,148000 142000,129296 142584)))", "POINT(19925 112376)", 199.655,
       1e-3},
    {"MULTISURFACE(CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING("
       "25493681.3085 6678739.6419,25493637.8256 6678776.2541,"
       "25493599.9716 6678818.6604),(25493599.9716 6678818.6604,"
       "25493583.8816 6678839.494,25493590.9591 6678844.9594,"
       "25493566.9698 6678851.9051,25493526.5793 6678861.0985,"
       "25493487.3853 6678868.2546,25493447.392 6678871.7846,"
       "25493429.5033 6678876.6846,25493435.0147 6678857.4594,"
       "25493454.9254 6678821.6192,25493452.4867 6678816.1292,"
       "25493402.3226 6678828.2153,25493354.7526 6678837.8291,"
       "25493349.0217 6678838.9873,25493310.914 6678843.6926,"
       "25493306.3784 6678859.9295,25493294.1011 6678858.7864,"
       "25493169.9028 6678847.2212,25493127.549 6678843.2773,"
       "25493057.8888 6678834.6763,25493017.4547 6678826.7261,"
       "25492928.2395 6678821.5524,25492909.1067 6678795.0681,"
       "25492946.9544 6678794.8193,25492967.1292 6678794.6866,"
       "25493010.8878 6678795.9163,25493111.5564 6678804.3109,"
       "25493113.4069 6678799.5694,25493134.2375 6678806.0729),"
       "CIRCULARSTRING(25493134.2375 6678806.0729,25493223.038 6678812.0533,"
       "25493311.4919 6678802.1948,25493317.3589 6678800.9679,"
       "25493323.2107 6678799.6707),(25493323.2107 6678799.6707,"
       "25493362.6615 6678792.3924,25493364.6948 6678785.173,"
       "25493375.0512 6678781.6008,25493404.9736 6678771.2798),"
       "CIRCULARSTRING(25493404.9736 6678771.2798,25493486.8049 6678737.6728,"
       "25493566.8862 6678700.0859),(25493566.8862 6678700.0859,"
       "25493574.903 6678714.0761,25493600.2214 6678702.8803,"
       "25493654.1114 6678670.2493,25493669.7219 6678659.2147,"
       "25493677.0288 6678653.353,25493684.6468 6678648.4119,"
       "25493724.0447 6678623.7638,25493800.1925 6678583.5847,"
       "25493805.6261 6678586.1292,25493811.9258 6678582.3016,"
       "25493812.8413 6678583.0522,25493846.581 6678558.6541,"
       "25493884.2653 6678531.6272,25493900.9168 6678580.1258,"
       "25493830.7852 6678630.9518,25493789.0848 6678661.2736,"
       "25493746.1612 6678692.485,25493686.5413 6678735.8369,"
       "25493681.3085 6678739.6419))))",
     "POLYGON((25492929.752797972 6678919.124091367,"
       "25493008.675235115 6678876.783133076,"
       "25493098.02917443 6678854.33589699,"
       "25493139.669701554 6678977.913508233,"
       "25493122.946292613 6679011.427315322,"
       "25493050.53388224 6679068.791126598,"
       "25493140.33593199 6679140.958135231,"
       "25492931.688606273 6679401.2946243705,"
       "25492799.289171 6679295.949040241,"
       "25492651.5177725 6679115.144800108,"
       "25492929.752797972 6678919.124091367))", 14.5, 1.0},
    {"CIRCULARSTRING(0 0.5,-0.3 0.5,0 0.6)", "CIRCULARSTRING(-1 0,0 1,1 0)",
       0.271798, 1e-6},
    {"CIRCULARSTRING(-2 -0.1,1.5 -0.1,-2 -0.1)",
       "CIRCULARSTRING(-1 0,0 1,1 0)", 0.480742, 1e-4},
    {"LINESTRING(-68.783742 -2.494091,-60.061866 -9.05758)",
       "CIRCULARSTRING(-44.366 20.140,-46.412 17.269,-51.606 11.029)",
       21.134199125017, 1e-9},
    {"LINESTRING(0 -100,0 100)", "CIRCULARSTRING(40 60,20 52,1 50)", 1.0,
       0.0},
  };
  int curve_ok = 0;
  for (size_t i = 0; i < sizeof curve_dist / sizeof curve_dist[0]; i++)
  {
    GSERIALIZED *ga = geom_in(curve_dist[i].a, -1);
    GSERIALIZED *gb = geom_in(curve_dist[i].b, -1);
    assert(ga != NULL); assert(gb != NULL);
    assert(fabs(geom_distance2d(ga, gb) - curve_dist[i].dist) <=
      curve_dist[i].tol);
    curve_ok++;
    meos_free(ga); meos_free(gb);
  }
  printf("the distance between curves is the value PostGIS's tests give, or "
    "the closed form, on %d pairs\n", curve_ok);
  assert(curve_ok == 7);
  meos_errno_reset();

  /* The shortest line between two geometries runs from the first to the
   * second, whichever of the two a curve kernel measures first: the ring of a
   * curve polygon against a line, a point against the nearest end of an arc
   * in either order, a segment against the end of an arc, a point arc at the
   * centre of another arc, an arc against a straight arc and against a point
   * arc, and two point arcs. The last three pairs are the same shapes in the
   * order the kernels already record them, which the line keeps */
  static const struct { const char *a, *b, *line; } curve_line[] =
  {
    {"CURVEPOLYGON(CIRCULARSTRING(0 0,1 1,2 0,1 -1,0 0))",
       "LINESTRING(1 3,2 3)", "LINESTRING(1 1,1 3)"},
    {"POINT(3 -1)", "CIRCULARSTRING(0 0,1 1,2 0)", "LINESTRING(3 -1,2 0)"},
    {"CIRCULARSTRING(0 0,1 1,2 0)", "POINT(3 -1)", "LINESTRING(2 0,3 -1)"},
    {"LINESTRING(1 2,3 2)",
       "CIRCULARSTRING(-1 0,-0.70710678 0.70710678,0 1)",
       "LINESTRING(1 2,0 1)"},
    {"CIRCULARSTRING(1 0,1 0,1 0)", "CIRCULARSTRING(0 0,1 1,2 0)",
       "LINESTRING(1 0,0 0)"},
    {"CIRCULARSTRING(0 0,1 1,2 0)", "CIRCULARSTRING(5 0,6 0,7 0)",
       "LINESTRING(2 0,5 0)"},
    {"CIRCULARSTRING(0 0,1 1,2 0)", "CIRCULARSTRING(5 0,5 0,5 0)",
       "LINESTRING(2 0,5 0)"},
    {"CIRCULARSTRING(0 0,0 0,0 0)", "CIRCULARSTRING(5 0,5 0,5 0)",
       "LINESTRING(0 0,5 0)"},
    {"LINESTRING(1 3,2 3)",
       "CURVEPOLYGON(CIRCULARSTRING(0 0,1 1,2 0,1 -1,0 0))",
       "LINESTRING(1 3,1 1)"},
    {"CIRCULARSTRING(5 0,6 0,7 0)", "CIRCULARSTRING(0 0,1 1,2 0)",
       "LINESTRING(5 0,2 0)"},
    {"CIRCULARSTRING(5 0,5 0,5 0)", "CIRCULARSTRING(0 0,1 1,2 0)",
       "LINESTRING(5 0,2 0)"},
  };
  int line_ok = 0;
  for (size_t i = 0; i < sizeof curve_line / sizeof curve_line[0]; i++)
  {
    GSERIALIZED *ga = geom_in(curve_line[i].a, -1);
    GSERIALIZED *gb = geom_in(curve_line[i].b, -1);
    assert(ga != NULL); assert(gb != NULL);
    GSERIALIZED *sl = geom_shortestline2d(ga, gb);
    assert(sl != NULL);
    char *wkt = geo_as_text(sl, 6, &size_out);
    assert(strcmp(wkt, curve_line[i].line) == 0);
    line_ok++;
    meos_free(wkt); meos_free(sl); meos_free(ga); meos_free(gb);
  }
  printf("the shortest line runs from the first geometry to the second on %d "
    "pairs of curves\n", line_ok);
  assert(line_ok == 11);
  meos_errno_reset();

  /* A GEOMETRYCOLLECTION is the union of its components, so what it shares
   * with another geometry is the union of what the components share. The
   * overlay reads it that way now, which is how the matrix has always read a
   * collection.
   * The record below is the case the previous route could not answer at all:
   * a square meeting a collection whose two components OVERLAP each other.
   * The square [2,6]x[2,6] shares [2,4]x[2,4] with the first component and
   * [3,6]x[3,6] with the second, and those two share [3,4]x[3,4], so what it
   * shares with the collection has area 4 + 9 - 1 = 12 and what remains of it
   * is 16 - 12 = 4. The closed form is the oracle; the previous route answered
   * NULL, and with errno 0, so the absence was not even reported */
  const char *coll_subject = "POLYGON((2 2,6 2,6 6,2 6,2 2))";
  const char *coll_clip = "GEOMETRYCOLLECTION("
    "POLYGON((0 0,4 0,4 4,0 4,0 0)),POLYGON((3 3,8 3,8 8,3 8,3 3)))";
  GSERIALIZED *coll_geo_a = geom_in(coll_subject, -1);
  GSERIALIZED *coll_geo_b = geom_in(coll_clip, -1);
  assert(coll_geo_a != NULL);
  assert(coll_geo_b != NULL);
  meos_errno_reset();
  GSERIALIZED *coll_inter = geom_intersection2d(coll_geo_a, coll_geo_b);
  printf("geom_intersection2d(a square, a collection whose parts overlap): "
    "%s, area %.6f, errno %d\n", coll_inter ? "answered" : "NULL",
    coll_inter ? geom_area(coll_inter) : -1.0, meos_errno());
  assert(coll_inter != NULL);
  assert(fabs(geom_area(coll_inter) - 12.0) < 1e-9);
  assert(meos_errno() == 0);
  meos_errno_reset();
  GSERIALIZED *coll_diff = geom_difference2d(coll_geo_a, coll_geo_b);
  printf("geom_difference2d(a square, a collection whose parts overlap): "
    "%s, area %.6f, errno %d\n", coll_diff ? "answered" : "NULL",
    coll_diff ? geom_area(coll_diff) : -1.0, meos_errno());
  assert(coll_diff != NULL);
  assert(fabs(geom_area(coll_diff) - 4.0) < 1e-9);
  assert(meos_errno() == 0);
  meos_free(coll_inter); meos_free(coll_diff);
  meos_free(coll_geo_a); meos_free(coll_geo_b);
  meos_errno_reset();

  /* Two polygons crossing where no grid holds the crossing: the edge from
   * (0 0) to (3 1) leaves the unit square at (1, 1/3), and both overlays carry
   * that vertex as the double nearest 1/3, which an overlay rounding its
   * vertices to a grid of 1e-7 answers as 0.3333333 */
  GSERIALIZED *third_sq = geom_in("POLYGON((0 0,1 0,1 1,0 1,0 0))", -1);
  GSERIALIZED *third_tr = geom_in("POLYGON((0 0,3 1,0 1,0 0))", -1);
  assert(third_sq != NULL);
  assert(third_tr != NULL);
  GSERIALIZED *third_inter = geom_intersection2d(third_sq, third_tr);
  GSERIALIZED *third_diff = geom_difference2d(third_sq, third_tr);
  assert(third_inter != NULL);
  assert(third_diff != NULL);
  char *third_inter_wkt = geo_as_text(third_inter, 17, &size_out);
  char *third_diff_wkt = geo_as_text(third_diff, 17, &size_out);
  printf("geom_intersection2d(the unit square, a triangle leaving it at "
    "(1, 1/3)): %s\n", third_inter_wkt);
  printf("geom_difference2d(the unit square, the same triangle): %s\n",
    third_diff_wkt);
  assert(strstr(third_inter_wkt, "1 0.3333333333333333") != NULL);
  assert(strstr(third_diff_wkt, "1 0.3333333333333333") != NULL);
  meos_free(third_inter_wkt); meos_free(third_diff_wkt);
  meos_free(third_inter); meos_free(third_diff);
  meos_free(third_sq); meos_free(third_tr);
  meos_errno_reset();

  /* A subject drawing NOTHING has nothing for a clip to take, whatever the
   * clip draws. The rule above answers a region unchanged where the clip is of
   * lower dimension, and an empty subject reaches it the same way: it keeps
   * the answer it already gives, without the overlay being asked */
  const char *mtsub[] = { "POLYGON EMPTY", "MULTIPOLYGON EMPTY" };
  const char *mtclip[] = { "LINESTRING(0 0,5 5)", "POINT(1 1)" };
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++)
    {
      GSERIALIZED *ms = geom_in(mtsub[i], -1);
      GSERIALIZED *mc = geom_in(mtclip[j], -1);
      assert(ms != NULL); assert(mc != NULL);
      meos_errno_reset();
      GSERIALIZED *md = geom_difference2d(ms, mc);
      printf("an empty subject minus %s: %s, errno %d\n", mtclip[j],
        md ? (geo_is_empty(md) ? "empty" : "NOT EMPTY") : "NULL",
        meos_errno());
      assert(md != NULL);
      assert(geo_is_empty(md));
      assert(meos_errno() == 0);
      meos_free(md); meos_free(ms); meos_free(mc);
      meos_errno_reset();
    }

  /* Two areas whose boundaries run PARALLEL never touch, however close they
   * come. Deciding that means asking whether the two lines are one line, and
   * the engine answers it from the cross product of the offset between them
   * with one of their directions -- a separation TIMES a length, bounded by a
   * plain length. The bound therefore stands for a separation of that length
   * divided by the segment's, so two lines far apart read as one whenever the
   * segments are short enough, and the areas are then said to meet.
   * The record below is a rectangle and a copy of it offset by 2e-8, both a
   * ten-millionth across, at coordinates near 1e-7. They are disjoint, and
   * their boundaries are 2e-8 apart -- twenty times the geometry tolerance.
   * The same pair scaled up by 1e8 sits beside it as the control: the defect
   * is the LENGTH of the segments and nothing else about the configuration */
  const char *par_small_a =
    "POLYGON((0 0,1e-07 1e-07,1.1e-07 9e-08,1e-08 -1e-08,0 0))";
  const char *par_small_b =
    "POLYGON((1.414213562373095e-08 -1.414213562373095e-08,"
    "1.1414213562373095e-07 8.585786437626905e-08,"
    "1.2414213562373095e-07 7.585786437626905e-08,"
    "2.414213562373095e-08 -2.414213562373095e-08,"
    "1.414213562373095e-08 -1.414213562373095e-08))";
  const char *par_big_a =
    "POLYGON((0 0,10 10,11 9,1 -1,0 0))";
  const char *par_big_b =
    "POLYGON((1.414213562373095 -1.414213562373095,"
    "11.414213562373095 8.585786437626905,"
    "12.414213562373095 7.585786437626905,"
    "2.414213562373095 -2.414213562373095,"
    "1.414213562373095 -1.414213562373095))";
  const char *par_wkt[2][2] = {{par_big_a, par_big_b},
                               {par_small_a, par_small_b}};
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *pa = geom_in(par_wkt[i][0], -1);
    GSERIALIZED *pb = geom_in(par_wkt[i][1], -1);
    assert(pa != NULL);
    assert(pb != NULL);
    meos_errno_reset();
    bool par_int = geom_intersects2d(pa, pb);
    printf("geom_intersects2d(two areas %s apart along parallel boundaries): "
      "%d, errno %d\n", i ? "2e-8" : "2 units", par_int, meos_errno());
    assert(par_int == false);
    assert(meos_errno() == 0);
    meos_free(pa); meos_free(pb);
  }

  /* Where two boundaries cross, each one runs through the other's interior on
   * one side of the crossing, so both boundary-interior cells of the matrix
   * are a line. The engine finds those pieces by splitting a boundary edge at
   * its crossings and classifying the midpoint of each piece -- and it asks
   * first whether that midpoint lies ON the other boundary, which is a
   * question a tolerance decides. A piece shorter than that band reads as
   * carried by the very edge it provably misses, and is then counted in
   * neither cell. The record below is a rectangle and a wide triangle whose
   * apex dips TWO UNITS IN THE LAST PLACE below the rectangle's top edge at
   * coordinates near 6.2e6. Its shape is deliberate: the triangle is as wide
   * as it is tall, so the piece of the top edge lying inside it is about 32
   * units in the last place long -- a region doubles express perfectly well,
   * unlike the same construction with a narrow triangle, where that piece
   * falls below one unit in the last place and no sampled point can ever land
   * in it. Exact rational arithmetic puts a one-dimensional piece of each
   * boundary strictly inside the other */
  const char *cross_a =
    "POLYGON((711277 6212855.6200000001,"
    "711281 6212855.6200000001,"
    "711281 6212854.6200000001,"
    "711277 6212854.6200000001,"
    "711277 6212855.6200000001))";
  const char *cross_b =
    "POLYGON((711277.97999999998 6212856.6200000001,"
    "711279.97999999998 6212856.6200000001,"
    "711278.97999999998 6212855.6199999982,"
    "711277.97999999998 6212856.6200000001))";
  char cross_patt[10] = "*1*1*****";
  GSERIALIZED *cross_geo_a = geom_in(cross_a, -1);
  GSERIALIZED *cross_geo_b = geom_in(cross_b, -1);
  assert(cross_geo_a != NULL);
  assert(cross_geo_b != NULL);
  meos_errno_reset();
  bool cross_cells = geom_relate_pattern(cross_geo_a, cross_geo_b, cross_patt);
  printf("geom_relate_pattern(rectangle, crossing triangle, each boundary "
    "inside the other): %d, errno %d\n", cross_cells, meos_errno());
  assert(cross_cells == true);
  assert(meos_errno() == 0);
  meos_free(cross_geo_a); meos_free(cross_geo_b);
  meos_errno_reset();

  /* A boundary node that two pieces of a buffer meet at is computed twice,
   * once by each of them, and on projected coordinates the two results sit
   * apart by far more than a coordinate is stored to. Reading them as two
   * nodes leaves a ring whose pieces are all present unable to close, and the
   * buffer of a geometry carrying a hole is refused. The witness is one real
   * protected area of thirteen vertices and one hole, at coordinates near 9e5
   * and 6.1e6, whose buffer exists and covers the geometry it is taken of */
  const char *holed =
    "MULTIPOLYGON(((898914.9403076661 6122116.964651632,"
    "892000.0000313906 6128240.709886038,881878.7649123298 6134742.834215,"
    "895337.2320800173 6149482.958137999,911403.2986009999 6138679.914453,"
    "898914.9403076661 6122116.964651632),"
    "(907236.5285999999 6136625.731400001,894477.7245000005 6145526.389400002,"
    "891484.5062000006 6142245.358900003,893274.0940000005 6139118.099300001,"
    "900857.8630000008 6128190.306200001,903017.3059000005 6131044.047500003,"
    "907236.5285999999 6136625.731400001)))";
  char holed_covers_patt[10] = "T*****FF*";
  GSERIALIZED *holed_geo = geom_in(holed, -1);
  assert(holed_geo != NULL);
  meos_errno_reset();
  GSERIALIZED *holed_buf = geom_buffer(holed_geo, 1.0, "");
  printf("geom_buffer(a holed area at projected coordinates): %d, errno %d\n",
    holed_buf != NULL, meos_errno());
  assert(holed_buf != NULL);
  assert(meos_errno() == 0);
  bool holed_covers = geom_relate_pattern(holed_buf, holed_geo,
    holed_covers_patt);
  printf("  it covers the geometry it is taken of: %d\n", holed_covers);
  assert(holed_covers == true);
  assert(meos_errno() == 0);
  meos_free(holed_geo); meos_free(holed_buf);
  meos_errno_reset();

  /* An erosion at projected coordinates erodes: the buffer of a 0.02 square
   * at 6.4e6 by -0.001 is the square of side 0.018 inside it, its area
   * 3.24e-4, whichever way its ring runs. Read about the origin, the area of
   * the ring at 6.4e6 is lost in the rounding of terms near 4e13, the ring's
   * orientation with it, and the erosion grows the square instead */
  const char *erode_rings[2] = {
    "POLYGON((6400000 6400000,6400000.02 6400000,6400000.02 6400000.02,"
      "6400000 6400000.02,6400000 6400000))",
    "POLYGON((6400000 6400000,6400000 6400000.02,6400000.02 6400000.02,"
      "6400000.02 6400000,6400000 6400000))" };
  char erode_covers_patt[10] = "T*****FF*";
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *sq = geom_in(erode_rings[i], -1);
    assert(sq != NULL);
    GSERIALIZED *eroded = geom_buffer(sq, -0.001, "");
    assert(eroded != NULL);
    double sq_area = geom_area(sq), eroded_area = geom_area(eroded);
    bool covers = geom_relate_pattern(sq, eroded, erode_covers_patt);
    printf("geom_buffer(a 0.02 square at 6.4e6 running %s, -0.001): area %.6g, "
      "covered by the square %d\n", i ? "clockwise" : "counter-clockwise",
      eroded_area, covers);
    assert(eroded_area < sq_area);
    assert(fabs(eroded_area - 3.24e-4) < 1e-9);
    assert(covers == true);
    meos_free(sq); meos_free(eroded);
  }
  meos_errno_reset();

  /* The round join at a vertex spans the angle the two edges meeting there
   * turn by, and at a vertex turning by less than about 2e-4 radians it bulges
   * from its chord by less than the rounding of coordinates near 6e6. Such a
   * join is no arc of the answer: its three rounded points name a circle of
   * another radius, or one across the chord, and the offset beyond it does not
   * meet it exactly. It is written as its chord, or as nothing where the chord
   * itself is within the rounding. The witnesses are two real protected areas
   * at coordinates near 4e5 to 9e5 and 6.1e6 to 6.3e6, each with a hole vertex
   * turning by under 1e-8 radians, and the first of them with that vertex
   * moved by 1e-6 along its normal, where the join's chord is just over the
   * rounding. Each buffer at radius 1 covers the geometry it is taken of, and
   * every arc it carries bulges from its chord by more than the rounding of
   * its own coordinates */
  const char *straight_joints[] = {
    "MULTIPOLYGON(((898914.9403076661 6122116.964651632,"
    "892000.0000313906 6128240.709886038,881878.7649123298 6134742.834215424,"
    "895337.2320802852 6149482.958137969,911403.2986007167 6138679.914452544,"
    "898914.9403076661 6122116.964651632),"
    "(907237.9528864882 6136624.956954372,894477.5768949464 6145528.711752129,"
    "891483.2765023337 6142244.494390287,893273.247674003 6139116.564902924,"
    "900857.8283076342 6128187.6022518305,903018.1035232148 6131044.4443305535,"
    "907237.9528864882 6136624.956954372)))",
    "MULTIPOLYGON(((427476.90227913705 6289481.157459412,"
    "430837.72147431236 6289481.963124866,430916.2857289751 6276994.411554065,"
    "430917.8166187645 6276751.080126724,425577.2465192299 6276753.74492519,"
    "425474.3087710385 6271012.617867712,416077.0768295746 6272295.634823122,"
    "417158.4882763424 6295836.6436494235,427477.49727490137 6294083.592144184,"
    "427476.90227913705 6289481.157459412),"
    "(430183.978312475 6276753.744946178,430183.97828800324 6288132.508823933,"
    "416409.7076745876 6276753.744863464,425577.2465192299 6276753.74492519,"
    "430183.978312475 6276753.744946178)))",
    "MULTIPOLYGON(((898914.9403076661 6122116.964651632,"
    "892000.0000313906 6128240.709886038,881878.7649123298 6134742.834215424,"
    "895337.2320802852 6149482.958137969,911403.2986007167 6138679.914452544,"
    "898914.9403076661 6122116.964651632),"
    "(907237.9528864882 6136624.956954372,894477.5768949464 6145528.711752129,"
    "891483.2765023337 6142244.494390287,893273.247674003 6139116.564902924,"
    "900857.8283076342 6128187.6022518305,903018.1035224171 6131044.444331157,"
    "907237.9528864882 6136624.956954372)))"
  };
  char straight_patt[10] = "T*****FF*";
  for (size_t i = 0; i < sizeof(straight_joints) / sizeof(straight_joints[0]);
      i++)
  {
    GSERIALIZED *g = geom_in(straight_joints[i], -1);
    assert(g != NULL);
    meos_errno_reset();
    GSERIALIZED *b = geom_buffer(g, 1.0, "");
    printf("geom_buffer(a real area with a nearly straight hole vertex, %zu): "
      "answered %d, errno %d\n", i, b != NULL, meos_errno());
    assert(b != NULL);
    assert(meos_errno() == 0);
    bool covers = geom_relate_pattern(b, g, straight_patt);
    printf("  it covers the geometry it is taken of: %d\n", covers);
    assert(covers == true);
    assert(meos_errno() == 0);
    meos_free(b); meos_free(g);
    meos_errno_reset();
  }

  /* An input point lies on the circle of a disc, inside it or outside it
   * exactly where its coordinates say so, at every scale. The disc has a
   * radius of 1000, at the origin and at projected coordinates. The point
   * (600, 800) from the centre lies on the circle. The nearest doubles to the
   * point of the circle on the diagonal, 707.10678118654755 from the centre in
   * both coordinates, lie outside it at the origin and inside it at the
   * projected coordinates, each within a few units in the last place of the
   * circle, where a band on the radial distance reads both as on it */
  struct { const char *disc, *pt, *matrix; } discpts[] = {
    { "CURVEPOLYGON(CIRCULARSTRING(-1000 0,1000 0,-1000 0))",
      "POINT(600 800)", "FF20F1FF2" },
    { "CURVEPOLYGON(CIRCULARSTRING(6399000 4600000,6401000 4600000,"
      "6399000 4600000))", "POINT(6400600 4600800)", "FF20F1FF2" },
    { "CURVEPOLYGON(CIRCULARSTRING(-1000 0,1000 0,-1000 0))",
      "POINT(707.10678118654755 707.10678118654755)", "FF2FF10F2" },
    { "CURVEPOLYGON(CIRCULARSTRING(6399000 4600000,6401000 4600000,"
      "6399000 4600000))", "POINT(6400707.1067811865 4600707.1067811865)",
      "0F2FF1FF2" },
  };
  for (size_t i = 0; i < sizeof(discpts) / sizeof(discpts[0]); i++)
  {
    GSERIALIZED *disc = geom_in(discpts[i].disc, -1);
    GSERIALIZED *pt = geom_in(discpts[i].pt, -1);
    assert(disc != NULL); assert(pt != NULL);
    meos_errno_reset();
    char *disc_matrix = geom_relate(disc, pt, &size_out);
    printf("a disc against %s: %s\n", discpts[i].pt, disc_matrix);
    assert(disc_matrix != NULL);
    assert(strcmp(disc_matrix, discpts[i].matrix) == 0);
    assert(meos_errno() == 0);
    meos_free(disc); meos_free(pt); meos_free(disc_matrix);
    meos_errno_reset();
  }

  /* A circle is read as the two arcs between one pair of points, so a portion
   * of it is told from the complementary one by a point strictly inside it
   * and never by the endpoints alone. What locates a point against a
   * collection of two or more surfaces is the union of their boundaries, and
   * a circle contributing one half of itself there bounds nothing: every
   * point of the surface reads as lying outside it. The buffer of a geometry
   * of several parts is such a collection, each part bounded by a circle */
  char pair_covers_patt[10] = "T*****FF*";
  GSERIALIZED *pair_geo = geom_in("MULTIPOINT(0 0,10 0)", -1);
  assert(pair_geo != NULL);
  meos_errno_reset();
  GSERIALIZED *pair_buf = geom_buffer(pair_geo, 1.0, "");
  printf("geom_buffer(a geometry of two points): %d, errno %d\n",
    pair_buf != NULL, meos_errno());
  assert(pair_buf != NULL);
  assert(meos_errno() == 0);
  bool pair_covers = geom_relate_pattern(pair_buf, pair_geo, pair_covers_patt);
  printf("  it covers the geometry it is taken of: %d\n", pair_covers);
  assert(pair_covers == true);
  char *pair_matrix = geom_relate(pair_buf, pair_geo, &size_out);
  printf("  its matrix against the two points: %s\n", pair_matrix);
  assert(pair_matrix != NULL);
  assert(strcmp(pair_matrix, "0F2FF1FF2") == 0);
  assert(meos_errno() == 0);
  meos_free(pair_geo); meos_free(pair_buf); meos_free(pair_matrix);
  meos_errno_reset();

  /* Two computations of one node read as one node when they lie nearer than
   * the tolerance the buffer allows a node, and that tolerance takes the
   * square root of the machine epsilon and scales it by the COORDINATES. The
   * root belongs to the rounding those coordinates carry instead, so the
   * scaled form bounds a node by 0.318 metres at a projected 6.4e6 and reads
   * two crossings a centimetre apart as one. The witness is a rectangle with
   * a notch narrower than that. A buffer is the same shape wherever the
   * geometry sits, so the two copies below answer the SAME surface: the
   * rounded 32 by 22 rectangle of area 703.14, the notch being too narrow for
   * the offset to reach into. The copy at the origin, where every tolerance
   * is far from its limits, is what the projected one is read against */
  const char *notched[] = {
    "Polygon((0 0,30 0,30 20,15.025 20,15.025 18,14.975 18,14.975 20,"
      "0 20,0 0))",
    "Polygon((600000 6360000,600030 6360000,600030 6360020,"
      "600015.025 6360020,600015.025 6360018,600014.975 6360018,"
      "600014.975 6360020,600000 6360020,600000 6360000))"
  };
  char notched_patt[10] = "T*****FF*";
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *g = geom_in(notched[i], -1);
    assert(g != NULL);
    meos_errno_reset();
    GSERIALIZED *b = geom_buffer(g, 1.0, "");
    printf("geom_buffer(a notched rectangle %s the origin): answered %d, "
      "errno %d\n", i ? "away from" : "at", b != NULL, meos_errno());
    assert(b != NULL);
    assert(meos_errno() == 0);
    bool covers = geom_relate_pattern(b, g, notched_patt);
    printf("  it covers the geometry it is taken of: %d\n", covers);
    assert(covers == true);
    assert(meos_errno() == 0);
    meos_free(b); meos_free(g);
    meos_errno_reset();
  }

  /* Contracting a closed ring by more than it encloses carries the contraction
   * through itself, and it re-emerges inverted at the distance it overshot by.
   * That curve lies NEARER the input than the buffer distance, so it bounds
   * nothing and the hole it stands for is gone rather than uncovered; kept, it
   * punches a hole out of the answer and the buffer stops containing the very
   * geometry it is taken of. The closed LINESTRING branch tests for it; the
   * closed CURVE branch is the same shape and asked nothing, so a compound
   * curve buffered past its inradius answered a surface missing its middle.
   * The witness is a closed curve about 10 by 2, so its inradius is near 1,
   * buffered on both sides of that. A buffer contains its own input at EVERY
   * radius, which needs no oracle to check */
  const char *closed_curve =
    "CompoundCurve((0 0,10 0),CircularString(10 0,5 2,0 0))";
  const double closed_radius[] = {0.5, 3.0};
  char closed_patt[10] = "T*****FF*";
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *g = geom_in(closed_curve, -1);
    assert(g != NULL);
    meos_errno_reset();
    GSERIALIZED *b = geom_buffer(g, closed_radius[i], "");
    printf("geom_buffer(a closed curve, %s its inradius): answered %d, "
      "errno %d\n", i ? "past" : "within", b != NULL, meos_errno());
    assert(b != NULL);
    assert(meos_errno() == 0);
    bool covers = geom_relate_pattern(b, g, closed_patt);
    printf("  it covers the geometry it is taken of: %d\n", covers);
    assert(covers == true);
    assert(meos_errno() == 0);
    meos_free(b); meos_free(g);
    meos_errno_reset();
  }

  /* The junction between two offsets is settled from the cross product of the
   * directions the two edges meeting there run in, and that product is a sine
   * only where both directions are of unit length. An arc answers a sine and
   * a cosine and is; a straight edge answered its whole chord and was not, so
   * the product was a length where a straight edge met an arc and an area
   * where two straight edges met, and both shrink with the geometry until a
   * genuine turn falls under the tolerance and reads as one edge continuing
   * into the next. The witness is a compound curve of a straight run closing
   * through an arc, whose junctions are exactly those two kinds. A buffer is
   * the same shape wherever the geometry sits and whatever its size, so the
   * two copies below answer the same surface scaled: the copy at unit size,
   * where every tolerance is far from its limits, is what the small one is
   * read against. Before the directions were normalized the small copy lost
   * both junctions and its buffer read zero wide */
  const char *turning[] = {
    "CompoundCurve((0 0,10 0),CircularString(10 0,5 2,0 0))",
    "CompoundCurve((0 0,1e-06 0),CircularString(1e-06 0,5e-07 2e-07,0 0))"
  };
  const double turning_radius[] = {1.0, 1e-07};
  char turning_patt[10] = "T*****FF*";
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *g = geom_in(turning[i], -1);
    assert(g != NULL);
    meos_errno_reset();
    GSERIALIZED *b = geom_buffer(g, turning_radius[i], "");
    printf("geom_buffer(a curve turning twice, %s): answered %d, errno %d\n",
      i ? "a millionth the size" : "at unit size", b != NULL, meos_errno());
    assert(b != NULL);
    assert(meos_errno() == 0);
    bool covers = geom_relate_pattern(b, g, turning_patt);
    printf("  it covers the geometry it is taken of: %d\n", covers);
    assert(covers == true);
    assert(meos_errno() == 0);
    meos_free(b); meos_free(g);
    meos_errno_reset();
  }

  /* A boundary piece kept by the resolve lies AT the buffer distance, and the
   * distance deciding that is read from the coordinates, so what it is rounded
   * to is the size of THEIR last bits and not of the radius. At a projected
   * 6.4e6 a piece lying exactly on the offset reads about 1e-09 below the
   * radius, and a bound calibrated to the radius drops it; the ring it belongs
   * to then reaches a point nothing continues and the buffer is refused. The
   * witness is one real protected area of 65 vertices at coordinates near
   * 4.2e5 and 6.5e6, whose buffer exists and covers the geometry it is taken
   * of */
  const char *keepbound =
    "Polygon(("
    "489953.4199511388 6097648.881000896,489920.84889343055 6097658.879044168,489907.729716571 6097663.488146533,"
    "489892.72231515805 6097667.9771457305,489870.4503575071 6097675.7256820435,489859.96157083136 6097676.045579018,"
    "489849.0358225395 6097678.075084536,489837.83791321533 6097680.934604656,489826.9451779598 6097683.58414084,"
    "489810.4288334197 6097687.8132292535,489795.86665023636 6097691.8723328905,489768.812026859 6097699.550729225,"
    "489729.4958934359 6097711.248388912,489704.64294093545 6097714.867743733,489682.1976839783 6097720.606457519,"
    "489648.57111331774 6097724.45570251,489635.85600250604 6097725.905431924,489633.8192796183 6097725.405500338,"
    "489541.375137292 6097976.914247721,489524.2155058065 6098023.974789903,489497.2763028761 6098100.419156248,"
    "489495.32210642466 6098105.838188812,489481.8895747158 6098143.380379892,489456.76452312607 6098217.35544213,"
    "489455.89868972416 6098217.285486622,489293.3978580587 6098139.811078393,489223.5473194059 6098238.461127255,"
    "489164.869909644 6098383.271651909,489198.8262683569 6098399.768292302,489215.57353442116 6098407.666678409,"
    "489216.4889075318 6098408.546475426,489218.7646880301 6098433.77129485,489219.04507516406 6098450.667942926,"
    "489220.33147313143 6098464.345168544,489221.5271011598 6098470.813889468,489223.0030441293 6098476.002770108,"
    "489225.4191173709 6098481.61158111,489228.68442376313 6098487.320390267,489234.86879830575 6098494.898907694,"
    "489252.96025164 6098507.02640009,489266.4669000705 6098515.094794869,489268.29751055 6098518.794133615,"
    "489270.2765390384 6098522.92310304,489269.31174154114 6098523.113149199,489277.21127267333 6098529.961726897,"
    "489358.7049713157 6098514.7148460625,489367.94032394246 6098512.98527085,489524.89995898225 6098481.511698607,"
    "489549.9095684035 6098492.649365734,489565.31286089146 6098494.089168399,489613.4520515562 6098492.719445756,"
    "489628.0142421348 6098493.439323186,489648.85145946336 6098494.578923416,489664.2959753024 6098493.769111497,"
    "489668.2621250196 6098484.301024237,489672.0799681452 6098466.934625475,489797.2519702689 6098449.798070793,"
    "489902.7658147407 6098435.351075934,489914.5326199415 6098433.101463734,489918.3998888076 6098410.596145976,"
    "489972.07205796684 6098409.806260057,490046.7381531224 6098408.666528126,490096.93891947356 6098407.746552396,"
    "490123.7709086013 6098406.296952407,489953.4199511388 6097648.881000896"
    "))";
  char keepbound_patt[10] = "T*****FF*";
  GSERIALIZED *keepbound_geo = geom_in(keepbound, -1);
  assert(keepbound_geo != NULL);
  meos_errno_reset();
  GSERIALIZED *keepbound_buf = geom_buffer(keepbound_geo, 1.0, "");
  printf("geom_buffer(a real area whose offset lies on the buffer distance): "
    "%d, errno %d\n", keepbound_buf != NULL, meos_errno());
  assert(keepbound_buf != NULL);
  assert(meos_errno() == 0);
  bool keepbound_covers = geom_relate_pattern(keepbound_buf, keepbound_geo,
    keepbound_patt);
  printf("  it covers the geometry it is taken of: %d\n", keepbound_covers);
  assert(keepbound_covers == true);
  assert(meos_errno() == 0);
  meos_free(keepbound_geo); meos_free(keepbound_buf);
  meos_errno_reset();

  /* A ring of a polygon can enclose no area at all -- a slit that runs out to
   * a point and comes back along itself -- and real survey data carries them.
   * A hole is what a positive buffer ERODES, and a slit holds no disc of any
   * radius, so it closes completely and the answer is the buffer of the
   * rectangle alone: the rounded 32 by 22 of area 703.14. Offsetting the slit
   * instead sweeps a band of the buffer distance about it and punches that
   * band out, leaving a hole the geometry never had and 26.9 of the 600 the
   * rectangle covers outside its own buffer */
  const char *slit =
    "Polygon((0 0,30 0,30 20,0 20,0 0),(10 10,20 10,20 12,20 10,10 10))";
  char slit_patt[10] = "T*****FF*";
  GSERIALIZED *slit_geo = geom_in(slit, -1);
  assert(slit_geo != NULL);
  meos_errno_reset();
  GSERIALIZED *slit_buf = geom_buffer(slit_geo, 1.0, "");
  printf("geom_buffer(a rectangle whose hole encloses no area): %d, errno %d\n",
    slit_buf != NULL, meos_errno());
  assert(slit_buf != NULL);
  assert(meos_errno() == 0);
  bool slit_covers = geom_relate_pattern(slit_buf, slit_geo, slit_patt);
  printf("  it covers the geometry it is taken of: %d\n", slit_covers);
  assert(slit_covers == true);
  assert(meos_errno() == 0);
  meos_free(slit_geo); meos_free(slit_buf);
  meos_errno_reset();

  /* A hole enclosing more than the disc of the buffer distance can still be
   * narrower than that disc everywhere, and then it closes as completely as a
   * slit does. Contracting it instead carries the contraction through itself
   * and out inverted, and that ring punches a hole out of the answer that
   * leaves part of the geometry outside its own buffer. The witnesses are a
   * real protected area at coordinates near 6e5 and 6.2e6 with a triangular
   * hole of area 26 and inradius 0.27, and a 40 by 1.9 hole in a rectangle at
   * projected coordinates: at radius 1 each buffer is one ring. The third is
   * a hole of two 10 by 10 squares joined by a corridor 0.5 wide, its ring
   * starting in the corridor: the corridor closes and the two squares remain,
   * so the buffer is three rings */
  struct { const char *wkt; int rings; } thin_holes[] = {
    { "POLYGON((598748.431908384 6231972.612348927,"
      "598725.9789901585 6231992.14297339,598736.132026755 6231996.785020689,"
      "598749.7700310068 6232003.676951672,"
      "598767.0550227865 6232011.118754201,"
      "598782.0606100154 6232005.904304087,"
      "598801.6145847357 6232017.452975724,"
      "598795.1840637308 6232025.589429581,"
      "598800.5282135725 6232029.60860161,"
      "598807.9140115813 6232031.788037166,"
      "598821.3009848295 6232039.589984702,"
      "598821.694021919 6232039.766981951,"
      "598838.3410314263 6232047.3389637545,"
      "598855.6739823949 6232057.305979122,"
      "598876.1419834822 6232070.423953169,"
      "598884.540030279 6232078.230026512,598902.8329745892 6232090.47897214,"
      "598923.1100209871 6232101.939963522,"
      "598937.0410075549 6232111.960952927,"
      "598955.803996217 6232122.971956091,"
      "598971.0720083194 6232138.862045685,"
      "598980.4260034026 6232145.353992017,"
      "598997.2419830085 6232162.572974423,"
      "599000.7051666592 6232165.78767751,"
      "599019.4539806957 6232183.191052728,"
      "599049.4820152846 6232145.658973159,599063.268993503 6232157.90004712,"
      "599033.1090148184 6232195.98703301,"
      "599043.6989960822 6232205.342051839,"
      "599058.1770015014 6232221.5369507605,"
      "599070.596005946 6232233.548039008,"
      "599088.2560091332 6232252.561031305,"
      "599097.9380317861 6232263.823961932,"
      "599110.8763387129 6232246.947918306,"
      "599104.3450099735 6232229.72805305,"
      "599097.9887581593 6232205.021322581,"
      "599092.4433277263 6232163.82065649,"
      "599089.5190218221 6232111.712000776,"
      "599076.9689942431 6232099.955038149,"
      "599063.5940120309 6232087.426967074,"
      "599046.4339847305 6232077.412880268,"
      "598983.6839852863 6232046.105971506,"
      "598927.8571005123 6232021.490983588,"
      "598902.795072532 6232003.349122802,"
      "598815.0781221815 6231962.202547334,"
      "598795.0659008787 6231955.095444741,"
      "598777.4549110628 6231947.366859418,"
      "598748.431908384 6231972.612348927),"
      "(598821.8112078012 6232003.1620914405,"
      "598844.06773823 6232018.872609331,598900.2439986852 6232060.862979959,"
      "598821.8112078012 6232003.1620914405))", 1 },
    { "POLYGON((600000 6200000,600100 6200000,600100 6200060,600000 6200060,"
      "600000 6200000),(600030 6200030,600030 6200031.9,600070 6200031.9,"
      "600070 6200030,600030 6200030))", 1 },
    { "POLYGON((0 0,100 0,100 60,0 60,0 0),(30 30.25,50 30.25,50 35,60 35,"
      "60 25,50 25,50 29.75,30 29.75,30 25,20 25,20 35,30 35,30 30.25))", 3 },
  };
  char thin_patt[10] = "T*****FF*";
  for (size_t i = 0; i < sizeof(thin_holes) / sizeof(thin_holes[0]); i++)
  {
    GSERIALIZED *g = geom_in(thin_holes[i].wkt, -1);
    assert(g != NULL);
    meos_errno_reset();
    GSERIALIZED *b = geom_buffer(g, 1.0, "");
    printf("geom_buffer(an area with a hole narrower than the radius, %zu): "
      "answered %d, errno %d\n", i, b != NULL, meos_errno());
    assert(b != NULL);
    assert(meos_errno() == 0);
    bool covers = geom_relate_pattern(b, g, thin_patt);
    char *text = geo_as_text(b, 17, &size_out);
    assert(text != NULL);
    int rings = 0;
    for (const char *s = strstr(text, "COMPOUNDCURVE("); s;
        s = strstr(s + 1, "COMPOUNDCURVE("))
      rings++;
    printf("  it covers the geometry it is taken of: %d, rings %d\n", covers,
      rings);
    assert(covers == true);
    assert(rings == thin_holes[i].rings);
    assert(meos_errno() == 0);
    meos_free(text); meos_free(b); meos_free(g);
    meos_errno_reset();
  }

  /* An offset that degenerates at one exact radius: the two offsets of a U
   * meet with no width left where the radius is half the gap between its arms,
   * and the inward offset of an arc lands on the centre where the radius
   * equals the arc's own. Both bound a buffer that exists on either side of
   * that radius, so the answer has to exist AT it too, and it has to sit
   * between its neighbours: a buffer grows with its radius, so the critical
   * one covers the smaller and is covered by the larger. That sandwich is the
   * oracle -- a buffer that merely answers proves nothing about its shape */
  const char *degenerate[] = {
    "Linestring(0 0,2 0,2 2,0 2)",      /* arms 2 apart, critical radius 1 */
    "Circularstring(20 0,21 1,22 0)"    /* radius 1, critical radius 1 */
  };
  char covers_patt[10] = "T*****FF*";
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *g = geom_in(degenerate[i], -1);
    assert(g != NULL);
    meos_errno_reset();
    GSERIALIZED *below = geom_buffer(g, 0.999, "");
    GSERIALIZED *at = geom_buffer(g, 1.0, "");
    GSERIALIZED *above = geom_buffer(g, 1.001, "");
    printf("geom_buffer(%s) below %d at %d above %d, errno %d\n",
      degenerate[i], below != NULL, at != NULL, above != NULL, meos_errno());
    assert(below != NULL); assert(at != NULL); assert(above != NULL);
    assert(meos_errno() == 0);
    bool grows = geom_relate_pattern(at, below, covers_patt);
    bool grown = geom_relate_pattern(above, at, covers_patt);
    printf("  covers(at, below): %d, covers(above, at): %d\n", grows, grown);
    assert(grows == true);
    assert(grown == true);
    meos_free(g); meos_free(below); meos_free(at); meos_free(above);
    meos_errno_reset();
  }

  /* The erosion of a polygon is the set of its points at least the radius
   * from its boundary. The square of side 1024 eroded by 500 is the square of
   * side 24; eroded by its half-width or more it holds nothing, where its
   * contracted ring comes back out inverted or where its box cannot hold the
   * disc. The square with a centred hole of half-width 64, eroded by 100, is
   * the square of side 824 less the hole grown by 100, of area
   * 4 64^2 + 8 64 100 + pi 100^2; eroded by 300 the grown hole lies around
   * the contracted exterior and the erosion is empty */
  const struct { const char *wkt; double radius; double area; } erosions[] = {
    { "POLYGON((0 0,1024 0,1024 1024,0 1024,0 0))", 500.0, 576.0 },
    { "POLYGON((0 0,1024 0,1024 1024,0 1024,0 0))", 600.0, 0.0 },
    { "POLYGON((0 0,1024 0,1024 1024,0 1024,0 0))", 1024.0, 0.0 },
    { "POLYGON((0 0,1024 0,1024 1024,0 1024,0 0))", 2048.0, 0.0 },
    { "POLYGON((0 0,1024 0,1024 1024,0 1024,0 0),"
      "(448 448,448 576,576 576,576 448,448 448))", 100.0,
      824.0 * 824.0 - (4.0 * 64.0 * 64.0 + 8.0 * 64.0 * 100.0 +
        M_PI * 100.0 * 100.0) },
    { "POLYGON((0 0,1024 0,1024 1024,0 1024,0 0),"
      "(448 448,448 576,576 576,576 448,448 448))", 300.0, 0.0 },
  };
  for (size_t i = 0; i < sizeof(erosions) / sizeof(erosions[0]); i++)
  {
    GSERIALIZED *g = geom_in(erosions[i].wkt, -1);
    assert(g != NULL);
    meos_errno_reset();
    GSERIALIZED *e = geom_buffer(g, - erosions[i].radius, "");
    printf("geom_buffer(an erosion by %g, %zu): answered %d, errno %d\n",
      erosions[i].radius, i, e != NULL, meos_errno());
    assert(e != NULL);
    assert(meos_errno() == 0);
    bool empty = geo_is_empty(e);
    double area = empty ? 0.0 : geom_area(e);
    printf("  empty %d, area %.10g, expected %.10g\n", empty, area,
      erosions[i].area);
    if (erosions[i].area == 0.0)
      assert(empty);
    else
      assert(fabs(area - erosions[i].area) <= 1e-6 * erosions[i].area);
    meos_free(e); meos_free(g);
    meos_errno_reset();
  }

  /* A repeated vertex draws an edge of no length, and such an edge lies under
   * every point of the plane unless the test that reads a point against it
   * rejects the ones its bounding box cannot hold. The witness is a square
   * that repeats a vertex and is contained in a larger one: the same square
   * written without the repetition is the control, and answers alike either
   * way, so what the pair isolates is the degenerate edge and nothing else */
  GSERIALIZED *outer = geom_in("POLYGON((0 0,0 2,2 2,2 0,0 0))", -1);
  GSERIALIZED *plain = geom_in("POLYGON((0 0,0 1,1 1,1 0,0 0))", -1);
  GSERIALIZED *repeated = geom_in("POLYGON((0 0,0 1,0 1,1 1,1 0,0 0))", -1);
  assert(outer != NULL); assert(plain != NULL); assert(repeated != NULL);
  meos_errno_reset();
  int has_plain = geom_contains(outer, plain);
  int has_repeated = geom_contains(outer, repeated);
  printf("geom_contains(outer, plain): %d, geom_contains(outer, repeated): "
    "%d, errno %d\n", has_plain, has_repeated, meos_errno());
  assert(has_plain == 1);
  assert(has_repeated == 1);
  assert(meos_errno() == 0);
  meos_free(outer); meos_free(plain); meos_free(repeated);

  /* A line whose vertices all coincide draws one point, so it relates to
   * every geometry exactly as that point does: its interior is the point and
   * its boundary is empty. The witness is the pair the GEOS validate suite
   * asserts, a point against a line of no length at the same place, then the
   * same line against a line through the point, a polygon cornered on it and
   * an empty geometry, each read in both orders. The point itself is the
   * control: every spelling of the line answers what the point answers */
  const char *zl_partners[] = {"POINT(110 200)",
    "LINESTRING(100 200,120 200)",
    "POLYGON((110 200,110 220,130 220,130 200,110 200))",
    "LINESTRING EMPTY"};
  const char *zl_spellings[] = {"LINESTRING(110 200,110 200)",
    "LINESTRING(110 200,110 200,110 200)",
    "MULTILINESTRING((110 200,110 200))",
    "GEOMETRYCOLLECTION(LINESTRING(110 200,110 200))"};
  GSERIALIZED *zl_point = geom_in("POINT(110 200)", -1);
  assert(zl_point != NULL);
  for (size_t i = 0; i < sizeof(zl_partners) / sizeof(zl_partners[0]); i++)
  {
    GSERIALIZED *partner = geom_in(zl_partners[i], -1);
    assert(partner != NULL);
    meos_errno_reset();
    char *want = geom_relate(zl_point, partner, &size_out);
    char *want_rev = geom_relate(partner, zl_point, &size_out);
    assert(want != NULL); assert(want_rev != NULL);
    for (size_t j = 0; j < sizeof(zl_spellings) / sizeof(zl_spellings[0]); j++)
    {
      GSERIALIZED *line = geom_in(zl_spellings[j], -1);
      assert(line != NULL);
      char *got = geom_relate(line, partner, &size_out);
      char *got_rev = geom_relate(partner, line, &size_out);
      printf("geom_relate(%s, %s): %s, reversed %s, the point %s and %s, "
        "errno %d\n", zl_spellings[j], zl_partners[i], got, got_rev, want,
        want_rev, meos_errno());
      assert(got != NULL); assert(got_rev != NULL);
      assert(strcmp(got, want) == 0);
      assert(strcmp(got_rev, want_rev) == 0);
      assert(meos_errno() == 0);
      meos_free(got); meos_free(got_rev); meos_free(line);
    }
    meos_free(want); meos_free(want_rev); meos_free(partner);
  }
  meos_free(zl_point);

  /* A cell of the matrix holds the largest dimension the geometries meet in,
   * whatever order their edges are read in. The witness is the pair the GEOS
   * validate suite asserts: a line runs along a polygon edge, so its interior
   * meets the polygon boundary along a stretch, then leaves the boundary at a
   * vertex, where the two meet in a point as well. The same line spelled
   * backwards is the control, and so is the pair read in the other order */
  const char *ib_poly = "POLYGON((150 150,410 150,280 20,20 20,150 150))";
  const char *ib_lines[] = {"LINESTRING(200 150,310 150,360 220)",
    "LINESTRING(360 220,310 150,200 150)"};
  GSERIALIZED *ib_area = geom_in(ib_poly, -1);
  assert(ib_area != NULL);
  for (size_t i = 0; i < sizeof(ib_lines) / sizeof(ib_lines[0]); i++)
  {
    GSERIALIZED *line = geom_in(ib_lines[i], -1);
    assert(line != NULL);
    meos_errno_reset();
    char *got = geom_relate(line, ib_area, &size_out);
    char *got_rev = geom_relate(ib_area, line, &size_out);
    printf("geom_relate(%s, %s): %s, reversed %s, errno %d\n", ib_lines[i],
      ib_poly, got, got_rev, meos_errno());
    assert(got != NULL); assert(got_rev != NULL);
    assert(strcmp(got, "F11F00212") == 0);
    assert(strcmp(got_rev, "FF2101102") == 0);
    assert(meos_errno() == 0);
    meos_free(got); meos_free(got_rev); meos_free(line);
  }
  meos_free(ib_area);

  /* Equality is read from the native DE-9IM matrix, so two circular strings
   * describing the SAME arc through DIFFERENT defining points are equal. The
   * three points lie on the circle of centre (0 0) and radius 5, which they
   * determine exactly, so the answer rests on the arcs rather than on the
   * rounding of a circumcentre. A linearization answers about the chords and
   * calls the two different */
  GSERIALIZED *arc1 = geom_in("Circularstring(5 0,4 3,0 5)", -1);
  GSERIALIZED *arc2 = geom_in("Circularstring(5 0,3 4,0 5)", -1);
  assert(arc1 != NULL); assert(arc2 != NULL);
  meos_errno_reset();
  bool arc_eq = geo_equals(arc1, arc2);
  printf("geo_equals(Circularstring(5 0,4 3,0 5), "
    "Circularstring(5 0,3 4,0 5)): %d, errno %d\n", arc_eq, meos_errno());
  assert(arc_eq);
  assert(meos_errno() == 0);
  /* The same arc read backwards is the same point set */
  GSERIALIZED *arc3 = geom_in("Circularstring(0 5,3 4,5 0)", -1);
  assert(arc3 != NULL);
  assert(geo_equals(arc1, arc3));
  /* A part of that arc is not the whole of it, and a polyline on the three
   * points is not the arc through them */
  GSERIALIZED *part = geom_in("Circularstring(5 0,4 3,3 4)", -1);
  GSERIALIZED *chords = geom_in("Linestring(5 0,4 3,0 5)", -1);
  assert(part != NULL); assert(chords != NULL);
  assert(! geo_equals(arc1, part));
  assert(! geo_equals(arc1, chords));
  /* A geometry and a geography are refused, as by the other relationships */
  GSERIALIZED *eqgeog = geog_in("Linestring(0 0,1 1)", -1);
  GSERIALIZED *eqgeom = geom_in("SRID=4326;Linestring(0 0,1 1)", -1);
  assert(eqgeog != NULL); assert(eqgeom != NULL);
  assert(! geo_equals(eqgeom, eqgeog)); assert(meos_errno() != 0);
  /* So are two geographies and two geometries with Z, for which the matrix is
   * not defined */
  meos_errno_reset();
  assert(! geo_equals(eqgeog, eqgeog)); assert(meos_errno() != 0);
  GSERIALIZED *eqz1 = geom_in("Linestring Z(0 0 0,1 1 1)", -1);
  GSERIALIZED *eqz2 = geom_in("Linestring Z(0 0 1,1 1 0)", -1);
  assert(eqz1 != NULL); assert(eqz2 != NULL);
  meos_errno_reset();
  assert(! geo_equals(eqz1, eqz2)); assert(meos_errno() != 0);
  meos_free(eqz1); meos_free(eqz2);
  /* An M coordinate is no part of the place of a point: it is not read,
   * whether the box or the matrix decides. The boxes of the last two, one of
   * which is stored and the other computed, are the same */
  const char *eqm[][2] = {
    {"Point M(1 1 1)", "Point M(1 1 2)"},
    {"Linestring M(0 0 1,1 1 2)", "Linestring(0 0,1 1)"},
    {"Linestring M(0 0 1,1 1 2)", "Linestring M(1 1 3,0 0 4)"},
    {"Linestring(0 0,0.1 0.1)", "Linestring(0 0,0.05 0.05,0.1 0.1)"}};
  for (int i = 0; i < 4; i++)
  {
    GSERIALIZED *eqm1 = geom_in(eqm[i][0], -1);
    GSERIALIZED *eqm2 = geom_in(eqm[i][1], -1);
    assert(eqm1 != NULL); assert(eqm2 != NULL);
    meos_errno_reset();
    assert(geo_equals(eqm1, eqm2)); assert(meos_errno() == 0);
    assert(! geo_eq(eqm1, eqm2));
    meos_free(eqm1); meos_free(eqm2);
  }
  printf("geo_equals compares the sets of points in 2D: OK\n");
  meos_free(eqgeog); meos_free(eqgeom);
  meos_free(arc1); meos_free(arc2); meos_free(arc3); meos_free(part); meos_free(chords);
  meos_errno_reset();

  /* The minimum area does not name ONE rectangle. Every side of an acute
   * triangle carries a rectangle of area twice the triangle's, so all three
   * tie: the triangle below has area 35 and each of its three rectangles has
   * area 70. They are not the same rectangle -- their perimeters are 34,
   * 33.622 and 33.489 -- and the diagonal a caller reads as the size of the
   * region differs with them. The tightest is the answer, so that the envelope
   * is a function of its points rather than of the order in which the
   * candidate directions are visited */
  GSERIALIZED *tri = geom_in("Multipoint(0 0,10 0,4 7)", -1);
  assert(tri != NULL);
  meos_errno_reset();
  GSERIALIZED *env = geom_oriented_envelope(tri);
  assert(env != NULL);
  double env_perimeter = geom_perimeter(env);
  printf("geom_oriented_envelope(acute triangle) perimeter: %.6f, errno %d\n",
    env_perimeter, meos_errno());
  assert(env_perimeter > 33.48 && env_perimeter < 33.50);
  assert(meos_errno() == 0);
  meos_free(tri); meos_free(env);
  meos_errno_reset();

  /* An EMPTY geometry draws no line and bounds no area, so it measures 0.
   * That is an ANSWER: nothing is raised, and a caller reading the error
   * return would have no error to read it by */
  const char *emptywkt[] = {
    "LINESTRING EMPTY",
    "POLYGON EMPTY",
    "GEOMETRYCOLLECTION EMPTY",
  };
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *e = geom_in(emptywkt[i], -1);
    assert(e != NULL);
    meos_errno_reset();
    double elen = geom_length(e);
    double eper = geom_perimeter(e);
    double ear = geom_area(e);
    printf("%s: length %g, perimeter %g, area %g, errno %d\n", emptywkt[i],
      elen, eper, ear, meos_errno());
    assert(elen == 0.0);
    assert(eper == 0.0);
    assert(ear == 0.0);
    assert(meos_errno() == 0);
    meos_free(e);
    meos_errno_reset();
  }
  /* The measures a NON-empty geometry carries are what says the removed guard
   * took the empty case alone */
  GSERIALIZED *meas = geom_in("POLYGON((0 0,3 0,3 4,0 4,0 0))", -1);
  assert(meas != NULL);
  meos_errno_reset();
  printf("the 3 by 4 rectangle: length %g, perimeter %g, area %g\n",
    geom_length(meas), geom_perimeter(meas), geom_area(meas));
  assert(geom_length(meas) == 0.0);
  assert(geom_perimeter(meas) == 14.0);
  assert(geom_area(meas) == 12.0);
  assert(meos_errno() == 0);
  meos_free(meas);
  meos_errno_reset();

  /* The area a geometry of each dimension carries: a point and a line enclose
   * nothing, a ring encloses what it bounds less its holes, and a geodetic
   * geometry is measured by #geog_area rather than by this one */
  GSERIALIZED *apt = geom_in("POINT(1 1)", -1);
  GSERIALIZED *aln = geom_in("LINESTRING(0 0,3 4)", -1);
  GSERIALIZED *ahole = geom_in(
    "POLYGON((0 0,10 0,10 10,0 10,0 0),(2 2,4 2,4 4,2 4,2 2))", -1);
  GSERIALIZED *amulti = geom_in(
    "MULTIPOLYGON(((0 0,2 0,2 2,0 2,0 0)),((5 5,8 5,8 9,5 9,5 5)))", -1);
  assert(apt && aln && ahole && amulti);
  meos_errno_reset();
  printf("area: point %g, line %g, holed square %g, multipolygon %g\n",
    geom_area(apt), geom_area(aln), geom_area(ahole), geom_area(amulti));
  assert(geom_area(apt) == 0.0);
  assert(geom_area(aln) == 0.0);
  assert(geom_area(ahole) == 96.0);
  assert(geom_area(amulti) == 16.0);
  assert(meos_errno() == 0);
  meos_free(apt); meos_free(aln); meos_free(ahole); meos_free(amulti);
  meos_errno_reset();

  /* The area of a geometry of straight edges is the double nearest its exact
   * value, a tie going to the even one, at every magnitude of its coordinates.
   * A square at projected coordinates less a hole within 1e-9 of it encloses
   * 3.927212674136797e-07, which a sum of its terms in doubles reads as
   * 3.9272163121495396e-07; a triangle reaching from subnormal coordinates to
   * 1e307 encloses 3.3118017121875465e-17, its products leaving the doubles
   * at both ends; a unit square and a triangle of legs 2^-26 enclose
   * 1 + 2^-53, a tie that goes to 1, and with legs 3 2^-26 and 2^-26
   * 1 + 3 2^-53, a tie that goes to 1 + 2^-51; a rectangle of 1e154 by
   * 1.7e154 encloses their product, twice of which leaves the doubles, and a
   * square of side 1.5e154 an area beyond them, which raises */
  struct { const char *wkt; double area; } exact_areas[] = {
    {"POLYGON((500000.1 6000000.3,500100.8 6000000.3,500100.8 6000101.0,"
      "500000.1 6000101.0,500000.1 6000000.3),(500000.10000000097 "
      "6000000.300000001,500100.79999999894 6000000.300000001,"
      "500100.79999999894 6000100.999999999,500000.10000000097 "
      "6000100.999999999,500000.10000000097 6000000.300000001))",
      0x1.a5ae666656c00p-22},
    {"POLYGON((-2.4194e-319 -2.4194e-319,1.584721628692562e+307 "
      "9.264240401570348e+307,-2.41944e-319 -2.41964e-319,"
      "-2.4194e-319 -2.4194e-319))", 0x1.3175b4ff1d11bp-55},
    {"MULTIPOLYGON(((0 0,1 0,1 1,0 1,0 0)),((0 0,1.4901161193847656e-08 0,"
      "0 1.4901161193847656e-08,0 0)))", 1.0},
    {"MULTIPOLYGON(((0 0,1 0,1 1,0 1,0 0)),((0 0,4.470348358154297e-08 0,"
      "0 1.4901161193847656e-08,0 0)))", 0x1.0000000000002p+0},
    {"POLYGON((0 0,1e154 0,1e154 1.7e154,0 1.7e154,0 0))", 1e154 * 1.7e154},
  };
  for (size_t i = 0; i < sizeof(exact_areas) / sizeof(exact_areas[0]); i++)
  {
    GSERIALIZED *g = geom_in(exact_areas[i].wkt, -1);
    assert(g != NULL);
    meos_errno_reset();
    double a = geom_area(g);
    printf("exact area %zu: %a, nearest %a, errno %d\n", i, a,
      exact_areas[i].area, meos_errno());
    assert(a == exact_areas[i].area);
    assert(meos_errno() == 0);
    meos_free(g);
  }
  GSERIALIZED *aover = geom_in(
    "POLYGON((0 0,1.5e154 0,1.5e154 1.5e154,0 1.5e154,0 0))", -1);
  assert(aover != NULL);
  meos_errno_reset();
  double aov = geom_area(aover);
  printf("area beyond the doubles: %g, errno %d\n", aov, meos_errno());
  assert(aov == -1.0);
  assert(meos_errno() == MEOS_ERR_VALUE_OUT_OF_RANGE);
  meos_free(aover);
  meos_errno_reset();

  /* A geodetic geometry is refused, as it is by the other planar measures */
  GSERIALIZED *ageog = geog_in("SRID=4326;POLYGON((0 0,1 0,1 1,0 1,0 0))", -1);
  assert(ageog != NULL);
  meos_errno_reset();
  double gar = geom_area(ageog);
  printf("area of a geography: %g, errno %d\n", gar, meos_errno());
  assert(gar == -1.0);
  assert(meos_errno() != 0);
  meos_free(ageog);
  meos_errno_reset();

  /* A relationship of a curved geometry is read on the arc itself. The
   * polygon below is a circle of centre (49.092934300 -78.568502344) and
   * radius 17.469913928; the segment's ends lie 1.646e-3 and 5.64 INSIDE it,
   * so the circle contains and covers the segment. A linearization answers
   * about the chords it puts in the arc's place, and its chord at that angle
   * dips about 5e-3 in -- three times the clearance the near end has -- so it
   * places that end outside and answers neither */
  GSERIALIZED *circle = geom_in(
    "Curvepolygon(Circularstring("
    "66.56284822756567 -78.56850234445656,63.22639155760828 -68.29994457883014,"
    "54.491434593668544 -61.953626864231325,43.69443400570384 -61.95362686423132,"
    "34.9594770417641 -68.29994457883012,31.62302037180671 -78.56850234445656,"
    "34.9594770417641 -88.83706011008299,43.69443400570384 -95.1833778246818,"
    "54.49143459366854 -95.1833778246818,63.22639155760828 -88.83706011008299,"
    "66.56284822756567 -78.56850234445656))", -1);
  GSERIALIZED *inside = geom_in(
    "Linestring(43.28384893138511 -95.04256998228166,"
    "50.64080603370938 -90.29607546387359)", -1);
  assert(circle != NULL); assert(inside != NULL);
  meos_errno_reset();
  bool arc_contains = geom_contains(circle, inside);
  bool arc_covers = geom_covers(circle, inside);
  printf("geom_contains(circle, segment inside it): %d, "
    "geom_covers: %d, errno %d\n", arc_contains, arc_covers, meos_errno());
  assert(arc_contains == true);
  assert(arc_covers == true);
  assert(meos_errno() == 0);
  meos_free(circle); meos_free(inside);
  meos_errno_reset();

  /* A malformed box3d returns NULL and sets the error status */
  meos_errno_reset();
  BOX3D *bad_box3d = box3d_in("BOX3D(1 2 3)");
  printf("box3d_in(\"BOX3D(1 2 3)\"): %s, errno %d\n",
    bad_box3d ? "non-NULL" : "NULL", meos_errno());
  assert(bad_box3d == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();

  /* The clustering entries partition an array of geometries: the three points
   * about the origin and the line string joining two of them meet, the far
   * point stands alone, and a member carrying another SRID is refused */
  meos_errno_reset();
  const GSERIALIZED *cl[4];
  cl[0] = geom_in("SRID=4326;Point(0 0)", -1);
  cl[1] = geom_in("SRID=4326;Point(1 1)", -1);
  cl[2] = geom_in("SRID=4326;Linestring(0 0,1 1)", -1);
  cl[3] = geom_in("SRID=4326;Point(50 50)", -1);
  int nclusters = 0;
  GSERIALIZED **clusters = geo_cluster_intersecting(cl, 4, &nclusters);
  printf("clusterIntersecting of 4 geometries: %d clusters, errno %d\n",
    nclusters, meos_errno());
  assert(clusters != NULL);
  assert(nclusters == 2);
  assert(meos_errno() == 0);
  meos_errno_reset();

  /* The same array within a distance reaching every member is one cluster */
  int nwithin = 0;
  GSERIALIZED **within = geo_cluster_within(cl, 4, 100.0, &nwithin);
  printf("clusterWithin of the same 4 at distance 100: %d cluster(s)\n",
    nwithin);
  assert(within != NULL);
  assert(nwithin == 1);
  assert(meos_errno() == 0);
  /* Both entries answer a fresh array of fresh collections, so the array and
   * every collection in it belong to this caller. The geometries themselves
   * are released once the entries reading them are done, further down */
  for (int i = 0; i < nclusters; i++)
    meos_free(clusters[i]);
  meos_free(clusters);
  for (int i = 0; i < nwithin; i++)
    meos_free(within[i]);
  meos_free(within);
  meos_errno_reset();

  /* Clustering geometries of different SRIDs is an error */
  const GSERIALIZED *mixed[2];
  mixed[0] = geom_in("SRID=4326;Point(0 0)", -1);
  mixed[1] = geom_in("SRID=3812;Point(0 1)", -1);
  int nmixed = 0;
  GSERIALIZED **bad = geo_cluster_intersecting(mixed, 2, &nmixed);
  printf("clusterIntersecting on mixed SRID: %s, errno %d\n",
    bad ? "non-NULL" : "NULL", meos_errno());
  assert(bad == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();

  /* Every entry taking an array of geometries reads one reference system, so
   * each of them reports the mixture rather than answering about it */
  int nbad = 0;
  assert(geo_cluster_kmeans(mixed, 2, 1, &nbad) == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();
  assert(geo_cluster_dbscan(mixed, 2, 1.0, 1, &nbad) == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();
  assert(geo_cluster_within(mixed, 2, 1.0, &nbad) == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();
  GSERIALIZED *mixedarr[2];
  mixedarr[0] = (GSERIALIZED *) mixed[0];
  mixedarr[1] = (GSERIALIZED *) mixed[1];
  assert(geom_array_union(mixedarr, 2) == NULL);
  printf("the five array entries all report a mixture of SRIDs\n");
  assert(meos_errno() != 0);
  meos_errno_reset();

  /* The clustering seeds itself from the CENTROID of every input that is not a
   * point, so an array carrying a line reaches the native centroid. The two
   * clusters here are the pair at the origin
   * and the point far from it */
  int nkmeans = 0;
  int *kmeans = geo_cluster_kmeans(cl, 4, 2, &nkmeans);
  assert(kmeans != NULL);
  assert(nkmeans == 4);
  assert(kmeans[0] == kmeans[1] && kmeans[1] == kmeans[2]);
  assert(kmeans[3] != kmeans[0]);
  printf("clusterKMeans over a line and three points: %d %d %d %d\n",
    kmeans[0], kmeans[1], kmeans[2], kmeans[3]);
  meos_free(kmeans);
  meos_errno_reset();

  /* The k-means clustering reports a missing output parameter, which it reads
   * before the count of clusters is written to it */
  assert(geo_cluster_kmeans(cl, 4, 2, NULL) == NULL);
  printf("clusterKMeans without an output parameter: errno %d\n",
    meos_errno());
  assert(meos_errno() != 0);
  /* The last entry reading them has answered, so the parsed geometries go */
  for (int i = 0; i < 4; i++)
    meos_free((GSERIALIZED *) cl[i]);
  for (int i = 0; i < 2; i++)
    meos_free((GSERIALIZED *) mixed[i]);
  meos_errno_reset();

  /* A ring that encloses no area draws its own linework and bounds no
   * region, so it relates as a line and never as a surface. The square that
   * does enclose area is the control */
  GSERIALIZED *square2 = geom_in("POLYGON((0 0,0 2,2 2,2 0,0 0))", -1);
  GSERIALIZED *noarea = geom_in("POLYGON((3 0,3 1,3 1,3 0,3 0))", -1);
  GSERIALIZED *realsq = geom_in("POLYGON((3 0,3 1,4 1,4 0,3 0))", -1);
  /* The interior of the slit lies in the exterior of the square and is one
   * dimensional; a surface there would make it two */
  assert(geom_relate_pattern(noarea, square2, "**1******") == true);
  assert(geom_relate_pattern(noarea, square2, "**2******") == false);
  /* The control keeps the two dimensions of a surface */
  assert(geom_relate_pattern(realsq, square2, "**2******") == true);
  printf("a ring enclosing no area relates as the linework it draws\n");
  assert(meos_errno() == 0);
  meos_free(square2); meos_free(noarea); meos_free(realsq);
  meos_errno_reset();

  /* Two members of a multipolygon may share a boundary edge, and that edge
   * lies in the INTERIOR of what they cover together. The same region written
   * as one polygon is the control: both must report a line running along that
   * edge as meeting their interior */
  GSERIALIZED *adjmp = geom_in("MULTIPOLYGON(((0 0,0 1,1 1,0 0)),"
    "((0 0,1 1,1 0,0 0)))", -1);
  GSERIALIZED *adjsq = geom_in("POLYGON((0 0,0 1,1 1,1 0,0 0))", -1);
  GSERIALIZED *diag = geom_in("LINESTRING(0 0,2 2)", -1);
  assert(geom_relate_pattern(adjmp, diag, "1********") == true);
  assert(geom_relate_pattern(adjsq, diag, "1********") == true);
  printf("the members of a multipolygon share the interior they cover\n");
  assert(meos_errno() == 0);
  meos_errno_reset();

  /* A TIN is a set of triangles, so it covers what the same triangles cover
   * written any other way */
  GSERIALIZED *adjtin = geom_in("TIN Z (((0 0 0,0 1 0,1 1 0,0 0 0)),"
    "((0 0 0,1 1 0,1 0 0,0 0 0)))", -1);
  assert(geom_relate_pattern(adjtin, diag, "1********") == true);
  printf("a TIN covers what its triangles cover written any other way\n");
  assert(meos_errno() == 0);
  meos_free(adjmp); meos_free(adjtin);
  meos_errno_reset();

  /* A polyhedral surface covers what its faces cover, and the unit cube is the
   * case that says so about a WATERTIGHT SOLID: four of its six faces stand
   * perpendicular to the plane, so each projects to a ring enclosing no area.
   * What the cube covers in the plane is the unit square, which is exactly the
   * control the two assertions above already use, so the identity is read
   * against a geometry this test has independently checked */
  GSERIALIZED *cube = geom_in("POLYHEDRALSURFACE Z ("
    "((0 0 0,0 1 0,1 1 0,1 0 0,0 0 0)),"
    "((0 0 0,0 0 1,0 1 1,0 1 0,0 0 0)),"
    "((0 0 0,1 0 0,1 0 1,0 0 1,0 0 0)),"
    "((1 1 1,1 0 1,0 0 1,0 1 1,1 1 1)),"
    "((1 1 1,1 1 0,1 0 0,1 0 1,1 1 1)),"
    "((1 1 1,0 1 1,0 1 0,1 1 0,1 1 1)))", -1);
  assert(cube != NULL);
  assert(geom_relate_pattern(cube, diag, "1********") == true);
  /* And it is areal, not the linework its perpendicular faces draw */
  assert(geom_relate_pattern(cube, diag, "2********") == false);
  assert(geom_relate_pattern(adjsq, diag, "2********") == false);
  printf("a closed polyhedral surface covers what it projects to\n");
  assert(meos_errno() == 0);
  meos_errno_reset();
  /* The square and the diagonal are read by the cube as well as by the
   * surfaces above, so they go with the last reader of them */
  meos_free(cube); meos_free(adjsq); meos_free(diag);

  /* The faces of a polyhedral surface are dissolved on the plane: the
   * vertical face projects onto an edge of the horizontal one, so the union is
   * the unit square, and it is planar since the vertical face carries two
   * elevations at each point of that edge */
  GSERIALIZED *phsurf = geom_in("PolyhedralSurface Z ("
    "((0 0 0,0 1 0,1 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 1,0 1 0,0 0 0)))", -1);
  assert(phsurf != NULL);
  meos_errno_reset();
  GSERIALIZED *uu = geom_unary_union(phsurf);
  assert(uu != NULL);
  assert(meos_errno() == 0);
  char *uutext = geo_as_text(uu, 6, &size_out);
  printf("geom_unary_union of a polyhedral surface: %s\n", uutext);
  assert(strstr(uutext, " Z") == NULL);
  assert(fabs(geom_area(uu) - 1.0) < 1e-12);
  meos_free(uutext); meos_free(uu);
  /* The control is a geometry the overlay does read */
  meos_errno_reset();
  GSERIALIZED *mp = geom_in("MULTIPOLYGON(((0 0,0 1,1 1,1 0,0 0)),"
    "((1 0,1 1,2 1,2 0,1 0)))", -1);
  GSERIALIZED *uu2 = geom_unary_union(mp);
  assert(uu2 != NULL);
  assert(meos_errno() == 0);
  printf("the union of a multipolygon is answered as before\n");
  meos_free(phsurf); meos_free(mp); meos_free(uu2);
  meos_errno_reset();

  /* A geography is answered on the spheroid, so it is #geog_array_union() that
   * takes it and #geom_array_union() that turns it away. The union of a set of
   * positions is the set with its duplicates removed, and two positions are
   * the same when their coordinates are, so the answer is read without
   * measuring anything and is the same on the spheroid as on the plane */
  GSERIALIZED *gg1 = geog_in("POINT(1 1)", -1);
  GSERIALIZED *gg2 = geog_in("POINT(2 2)", -1);
  assert(gg1 != NULL); assert(gg2 != NULL);
  GSERIALIZED *ggarr[2] = {gg1, gg2};
  meos_errno_reset();
  GSERIALIZED *ggu = geog_array_union(ggarr, 2);
  assert(ggu != NULL);
  char *ggwkt = geo_as_ewkt(ggu, 6, &size_out);
  printf("the union of two geography points: %s\n", ggwkt);
  assert(strcmp(ggwkt, "SRID=4326;MULTIPOINT(1 1,2 2)") == 0);
  meos_free(ggu); meos_free(ggwkt);
  meos_errno_reset();

  /* The planar entry turns a geography away rather than reading its degrees as
   * cartesian coordinates */
  GSERIALIZED *ggrefused = geom_array_union(ggarr, 2);
  assert(ggrefused == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  printf("the planar union refuses a geography\n");
  meos_errno_reset();

  /* And the geodetic entry answers no more than the spheroid answers: an array
   * carrying anything but positions awaits an overlay that works there */
  GSERIALIZED *ggp1 = geog_in("POLYGON((0 0,0 1,1 1,1 0,0 0))", -1);
  GSERIALIZED *ggp2 = geog_in("POLYGON((2 2,2 3,3 3,3 2,2 2))", -1);
  GSERIALIZED *ggparr[2] = {ggp1, ggp2};
  meos_errno_reset();
  assert(geog_array_union(ggparr, 2) == NULL);
  assert(meos_errno() == MEOS_ERR_FEATURE_NOT_SUPPORTED);
  printf("the geodetic union answers positions and declines the rest\n");
  meos_free(gg1); meos_free(gg2); meos_free(ggp1); meos_free(ggp2);
  meos_errno_reset();

  /* An array whose members fall on BOTH sides of the areal boundary is
   * answered by the two native arms together: the surfaces are dissolved, the
   * linework and the points are dissolved, and a piece the surfaces COVER is
   * left out of the answer.  A piece they cover only in PART stays WHOLE,
   * which is where the answer differs from the one GEOS gives -- both
   * spellings cover the same points, and keeping the piece whole keeps a
   * circular arc on its own circle */
  const char *msq = "POLYGON((0 0,0 2,2 2,2 0,0 0))";
  struct { const char *piece; const char *result; } mixcases[] = {
    /* the point is outside, so it stands beside the surface */
    { "POINT(5 5)",
      "GEOMETRYCOLLECTION(POINT(5 5),POLYGON((0 0,0 2,2 2,2 0,0 0)))" },
    /* the point is inside, so the surface is the whole answer */
    { "POINT(1 1)", "POLYGON((0 0,0 2,2 2,2 0,0 0))" },
    /* a point ON the boundary is covered as well */
    { "POINT(0 1)", "POLYGON((0 0,0 2,2 2,2 0,0 0))" },
    /* the line is covered, and contributes nothing of its own */
    { "LINESTRING(0.5 0.5,1.5 1.5)", "POLYGON((0 0,0 2,2 2,2 0,0 0))" },
    /* the line is covered only in part and stays whole */
    { "LINESTRING(1 1,5 5)",
      "GEOMETRYCOLLECTION(LINESTRING(1 1,5 5),POLYGON((0 0,0 2,2 2,2 0,0 0)))" },
    /* the arc stays on its own circle rather than being linearized */
    { "CIRCULARSTRING(5 5,6 6,7 5)",
      "GEOMETRYCOLLECTION(CIRCULARSTRING(5 5,6 6,7 5),"
        "POLYGON((0 0,0 2,2 2,2 0,0 0)))" },
  };
  for (size_t i = 0; i < sizeof(mixcases) / sizeof(mixcases[0]); i++)
  {
    GSERIALIZED *mx1 = geom_in(mixcases[i].piece, -1);
    GSERIALIZED *mx2 = geom_in(msq, -1);
    assert(mx1 != NULL); assert(mx2 != NULL);
    GSERIALIZED *mxarr[2] = {mx1, mx2};
    meos_errno_reset();
    GSERIALIZED *mxu = geom_array_union(mxarr, 2);
    assert(mxu != NULL);
    assert(meos_errno() == 0);
    char *mxwkt = geo_as_text(mxu, 3, &size_out);
    assert(mxwkt != NULL);
    printf("%s united with the square: %s\n", mixcases[i].piece, mxwkt);
    assert(strcmp(mxwkt, mixcases[i].result) == 0);
    meos_free(mx1); meos_free(mx2); meos_free(mxu); meos_free(mxwkt);
  }
  meos_errno_reset();

  /* The members of an array need not share their dimensions, and the answer is
   * read on the ones they do: a member carrying no elevation determines none
   * for the points it contributes, so an answer declaring one would publish a
   * value the array does not hold. Every arm is given a mixture here -- the
   * surfaces, the linework, and an array spanning the areal boundary -- and
   * the answer covers the same points whichever member the array lists first */
  const char *dimcases[][3] = {
    /* the linear arm, whose members are points */
    { "POINT Z(0 0 1)", "POINT(1 1)", "MULTIPOINT((0 0),(1 1))" },
    /* the same members in the other order cover the same points: the answer
     * is read from what the array holds, not from what it lists first */
    { "POINT(1 1)", "POINT Z(0 0 1)", "MULTIPOINT((1 1),(0 0))" },
    /* the linear arm, whose members are curves */
    { "LINESTRING Z(0 0 1,1 1 1)", "LINESTRING(5 5,6 6)",
      "MULTILINESTRING((0 0,1 1),(5 5,6 6))" },
    /* the areal arm, whose surfaces stay apart */
    { "POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1))",
      "POLYGON((9 9,9 11,11 11,11 9,9 9))",
      "MULTIPOLYGON(((9 9,11 9,11 11,9 11,9 9)),((0 0,2 0,2 2,0 2,0 0)))" },
    /* the areal arm, dissolving a pair whose interiors meet */
    { "POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1))",
      "POLYGON((1 1,1 3,3 3,3 1,1 1))",
      "POLYGON((2 1,3 1,3 3,1 3,1 2,0 2,0 0,2 0,2 1))" },
    /* both arms together, each half sharing its dimensions and the two halves
     * not sharing them with each other */
    { "POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1))", "LINESTRING(5 5,6 6)",
      "GEOMETRYCOLLECTION(LINESTRING(5 5,6 6),"
        "POLYGON((0 0,0 2,2 2,2 0,0 0)))" },
    /* a measure is a dimension of the answer as an elevation is, and the two
     * are read one by one: the elevation both members carry is kept */
    { "POINT ZM(0 0 1 2)", "POINT Z(1 1 1)", "MULTIPOINT Z ((0 0 1),(1 1 1))" },
    { "POINT M(0 0 1)", "POINT(1 1)", "MULTIPOINT((0 0),(1 1))" },
    /* an EMPTY member contributes no points, so it takes no ordinate away
     * from the members that do carry one */
    { "POINT Z(0 0 1)", "POLYGON EMPTY", "POINT Z (0 0 1)" },
  };
  for (size_t i = 0; i < sizeof(dimcases) / sizeof(dimcases[0]); i++)
  {
    GSERIALIZED *dm1 = geom_in(dimcases[i][0], -1);
    GSERIALIZED *dm2 = geom_in(dimcases[i][1], -1);
    assert(dm1 != NULL); assert(dm2 != NULL);
    GSERIALIZED *dmarr[2] = {dm1, dm2};
    meos_errno_reset();
    GSERIALIZED *dmu = geom_array_union(dmarr, 2);
    assert(dmu != NULL);
    assert(meos_errno() == 0);
    char *dmwkt = geo_as_text(dmu, 3, &size_out);
    assert(dmwkt != NULL);
    printf("union of %s with %s: %s\n", dimcases[i][0], dimcases[i][1], dmwkt);
    assert(strcmp(dmwkt, dimcases[i][2]) == 0);
    meos_free(dm1); meos_free(dm2); meos_free(dmu); meos_free(dmwkt);
    meos_errno_reset();
  }

  /* The control is the same array with its members sharing one dimension,
   * which is answered exactly as before */
  GSERIALIZED *dmz1 = geom_in("POINT Z(0 0 1)", -1);
  GSERIALIZED *dmz2 = geom_in("POINT Z(1 1 1)", -1);
  GSERIALIZED *dmzarr[2] = {dmz1, dmz2};
  GSERIALIZED *dmzu = geom_array_union(dmzarr, 2);
  assert(dmzu != NULL);
  assert(meos_errno() == 0);
  char *dmzwkt = geo_as_text(dmzu, 3, &size_out);
  printf("union of two elevated positions: %s\n", dmzwkt);
  assert(strcmp(dmzwkt, "MULTIPOINT Z ((0 0 1),(1 1 1))") == 0);
  meos_free(dmz1); meos_free(dmz2); meos_free(dmzu); meos_free(dmzwkt);
  meos_errno_reset();

  /* A union is computed on the PLANE while the Z and M its members carry are a
   * lift of that plane: the ordinates are given at their vertices and read
   * between them along the curve joining them. Every vertex of the answer lies
   * on the boundary of a member, so a member determines an ordinate there --
   * unless two of them determine DIFFERENT ones, as two surfaces crossing at
   * different elevations do, when the point has none the members give. The
   * answer therefore carries an ordinate exactly where that lift is unique */
  struct { const char *first; const char *second; const char *result; }
    liftcases[] = {
    /* two surfaces crossing on ONE plane: the nodes the overlay adds are
     * elevated by the edges carrying them, which agree */
    { "POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1))",
      "POLYGON Z((1 1 1,1 3 1,3 3 1,3 1 1,1 1 1))",
      "POLYGON Z ((2 1 1,3 1 1,3 3 1,1 3 1,1 2 1,0 2 1,0 0 1,2 0 1,2 1 1))" },
    /* the same pair on the sloping plane Z = x, which the added nodes are
     * read onto: (1 2) takes 1 and (2 1) takes 2 */
    { "POLYGON Z((0 0 0,0 2 0,2 2 2,2 0 2,0 0 0))",
      "POLYGON Z((1 1 1,1 3 1,3 3 3,3 1 3,1 1 1))",
      "POLYGON Z ((2 1 2,3 1 3,3 3 3,1 3 1,1 2 1,0 2 0,0 0 0,2 0 2,2 1 2))" },
    /* two surfaces crossing at DIFFERENT elevations: the nodes have none, so
     * the answer is the planar figure rather than one carrying a mean */
    { "POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1))",
      "POLYGON Z((1 1 7,1 3 7,3 3 7,3 1 7,1 1 7))",
      "POLYGON((2 1,3 1,3 3,1 3,1 2,0 2,0 0,2 0,2 1))" },
    /* two surfaces MEETING along an edge at different elevations: the shared
     * edge is where they disagree, and the shell is traversed counter-clockwise
     * as #buffer_normalize_ring_orientation() leaves every shell it builds */
    { "POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1))",
      "POLYGON Z((2 0 7,2 2 7,4 2 7,4 0 7,2 0 7))",
      "POLYGON((2 0,4 0,4 2,2 2,0 2,0 0,2 0))" },
    /* linework coinciding over a stretch, dissolved into one curve that keeps
     * the elevation both members carry */
    { "LINESTRING Z(0 0 1,6 6 1)", "LINESTRING Z(3 3 1,10 10 1)",
      "LINESTRING Z (0 0 1,6 6 1,10 10 1)" },
    /* the elevations agree and the measures do not, so the answer keeps the
     * one that is determined and drops the one that is not */
    { "POLYGON ZM((0 0 1 5,0 2 1 5,2 2 1 5,2 0 1 5,0 0 1 5))",
      "POLYGON ZM((1 1 1 9,1 3 1 9,3 3 1 9,3 1 1 9,1 1 1 9))",
      "POLYGON Z ((2 1 1,3 1 1,3 3 1,1 3 1,1 2 1,0 2 1,0 0 1,2 0 1,2 1 1))" },
    /* and the other way round */
    { "POLYGON ZM((0 0 1 5,0 2 1 5,2 2 1 5,2 0 1 5,0 0 1 5))",
      "POLYGON ZM((1 1 7 5,1 3 7 5,3 3 7 5,3 1 7 5,1 1 7 5))",
      "POLYGON M ((2 1 5,3 1 5,3 3 5,1 3 5,1 2 5,0 2 5,0 0 5,2 0 5,2 1 5))" },
  };
  for (size_t i = 0; i < sizeof(liftcases) / sizeof(liftcases[0]); i++)
  {
    GSERIALIZED *lf1 = geom_in(liftcases[i].first, -1);
    GSERIALIZED *lf2 = geom_in(liftcases[i].second, -1);
    assert(lf1 != NULL); assert(lf2 != NULL);
    GSERIALIZED *lfarr[2] = {lf1, lf2};
    meos_errno_reset();
    GSERIALIZED *lfu = geom_array_union(lfarr, 2);
    assert(lfu != NULL);
    assert(meos_errno() == 0);
    char *lfwkt = geo_as_text(lfu, 3, &size_out);
    assert(lfwkt != NULL);
    printf("%s united with %s: %s\n", liftcases[i].first, liftcases[i].second,
      lfwkt);
    assert(strcmp(lfwkt, liftcases[i].result) == 0);
    meos_free(lf1); meos_free(lf2); meos_free(lfu); meos_free(lfwkt);
    meos_errno_reset();
  }

  /* An edge shorter than the square root of the coordinate tolerance, about
   * 1e-6, is an edge like any other: a vessel at anchor reports steps of that
   * size in degrees, and the union keeps them. The far point makes the line
   * one member of an array, so the union reads it through the dissolve of a
   * single line. A stretch the line walks twice is still counted once, which
   * the second case asserts. In the third, a step walks straight back over
   * the first and the last leaves in another direction: the doubled step
   * counts once and the last one is kept, where a band on the cross product
   * reads it as running along the first. The fourth doubles back in its
   * decimal text only: in binary the third vertex lies off the line of the
   * first two, so the two steps share no stretch and both are kept */
  struct { const char *line, *result; } shortcases[] = {
    { "LINESTRING(12.272392 57.058987,12.272393 57.058987,12.272393 57.05899)",
      "GEOMETRYCOLLECTION(POINT(-170 -80),LINESTRING(12.272392 57.058987,"
      "12.272393 57.058987,12.272393 57.05899))" },
    { "LINESTRING(0 0,0.000003 0,0.000001 0)",
      "GEOMETRYCOLLECTION(POINT(-170 -80),LINESTRING(0 0,0.000003 0))" },
    { "LINESTRING(11.198253 55.211805,11.19825 55.2118,11.198253 55.211805,"
      "11.198252 55.211803)",
      "GEOMETRYCOLLECTION(POINT(-170 -80),LINESTRING(11.19825 55.2118,"
      "11.198253 55.211805,11.198252 55.211803))" },
    { "LINESTRING(9.241645 57.790927,9.242395 57.790767,9.24127 57.791007)",
      "GEOMETRYCOLLECTION(POINT(-170 -80),LINESTRING(9.241645 57.790927,"
      "9.242395 57.790767,9.24127 57.791007))" },
  };
  GSERIALIZED *farpt = geom_in("POINT(-170 -80)", -1);
  assert(farpt != NULL);
  for (size_t i = 0; i < sizeof(shortcases) / sizeof(shortcases[0]); i++)
  {
    GSERIALIZED *sl = geom_in(shortcases[i].line, -1);
    assert(sl != NULL);
    GSERIALIZED *slarr[2] = {sl, farpt};
    meos_errno_reset();
    GSERIALIZED *slu = geom_array_union(slarr, 2);
    assert(slu != NULL);
    assert(meos_errno() == 0);
    char *slwkt = geo_as_text(slu, 6, &size_out);
    assert(slwkt != NULL);
    printf("%s with a far point: %s\n", shortcases[i].line, slwkt);
    assert(strcmp(slwkt, shortcases[i].result) == 0);
    meos_free(sl); meos_free(slu); meos_free(slwkt);
    meos_errno_reset();
  }
  /* The first vertex of this line lies off the line of its second edge by
   * less than the rounding of the determinant that decides it, so the
   * filtered sign cannot tell. The exact determinant is not zero: the two
   * edges share only their common vertex, and the union walks the whole line */
  GSERIALIZED *fz = geom_in("LINESTRING(0 0,9007199254740990 9007199254740988,"
    "4503599627370495 4503599627370495)", -1);
  assert(fz != NULL);
  GSERIALIZED *fzarr[2] = {fz, farpt};
  meos_errno_reset();
  GSERIALIZED *fzu = geom_array_union(fzarr, 2);
  assert(fzu != NULL);
  assert(meos_errno() == 0);
  printf("union of a line whose sign the filter cannot tell: length %.17g of "
    "%.17g\n", geom_length(fzu), geom_length(fz));
  assert(geom_length(fzu) == geom_length(fz));
  meos_free(fz); meos_free(fzu);
  meos_errno_reset();
  /* The fourth vertex of this line lies 5e-13 from the first, a distinct
   * point: the last edge walks back over that stretch of the first, and the
   * pieces the union keeps are sewn at the vertices they share exactly */
  GSERIALIZED *sw = geom_in("LINESTRING(0 0,1e-9 0,1e-9 1e-9,5e-13 0,-1e-9 0)",
    -1);
  assert(sw != NULL);
  GSERIALIZED *swarr[2] = {sw, farpt};
  meos_errno_reset();
  GSERIALIZED *swu = geom_array_union(swarr, 2);
  assert(swu != NULL);
  assert(meos_errno() == 0);
  char *swwkt = geo_as_text(swu, 15, &size_out);
  assert(swwkt != NULL);
  printf("union of a line with two vertices 5e-13 apart: %s\n", swwkt);
  assert(strcmp(swwkt, "GEOMETRYCOLLECTION(POINT(-170 -80),LINESTRING(5e-13 0,"
    "1e-9 1e-9,1e-9 0,0 0,-1e-9 0))") == 0);
  meos_free(sw); meos_free(swu); meos_free(swwkt);
  meos_errno_reset();
  /* A trajectory split in two where it turns back: the second half walks back
   * over the first along two edges, then leaves across it. The union of the
   * halves is the point set the trajectory covers, which forks at (3 0) --
   * two curves -- and whose last edge crosses the first half at x = 44/7,
   * a point no double holds, so the answer is drawn with the input vertices
   * alone. Its length is 11 + sqrt(13) + sqrt(58) = 22.221324381327896 */
  GSERIALIZED *fk1 = geom_in("LINESTRING(0 0,10 0,10 1)", -1);
  GSERIALIZED *fk2 = geom_in("LINESTRING(10 1,10 0,3 0,5 3,8 -4)", -1);
  assert(fk1 != NULL); assert(fk2 != NULL);
  GSERIALIZED *fkarr[2] = {fk1, fk2};
  meos_errno_reset();
  GSERIALIZED *fku = geom_array_union(fkarr, 2);
  assert(fku != NULL);
  assert(meos_errno() == 0);
  char *fkwkt = geo_as_text(fku, 15, &size_out);
  assert(fkwkt != NULL);
  printf("union of the two halves of a trajectory that turns back: %s, "
    "length %.17g\n", fkwkt, geom_length(fku));
  assert(strcmp(fkwkt, "MULTILINESTRING((0 0,10 0,10 1),(3 0,5 3,8 -4))") == 0);
  assert(fabs(geom_length(fku) - 22.221324381327896) < 1e-12);
  meos_free(fk1); meos_free(fk2); meos_free(fku); meos_free(fkwkt);
  meos_errno_reset();
  meos_free(farpt);

  /* An arc is a curve, and the lift along it is read by ANGLE rather than by
   * the chord joining its ends. These two discs are mirror images about the
   * line through the points where they cross, and each carries elevations
   * linear in the angle around its own centre, so the two determine the SAME
   * elevation at each crossing node -- 0.2301, the node's 41.41 degrees over
   * 180 -- and the answer carries it. Read along the chord, one disc gives
   * 0.209 there and the other 0.25: they would conflict and the answer would
   * come back flat, so its dimension is what this asserts */
  GSERIALIZED *dsc1 = geom_in(
    "CURVEPOLYGON(CIRCULARSTRING Z(0 0 1,2 2 0.5,4 0 0,2 -2 0.5,0 0 1))", -1);
  GSERIALIZED *dsc2 = geom_in(
    "CURVEPOLYGON(CIRCULARSTRING Z(3 0 0,5 2 0.5,7 0 1,5 -2 0.5,3 0 0))", -1);
  assert(dsc1 != NULL); assert(dsc2 != NULL);
  GSERIALIZED *dscarr[2] = {dsc1, dsc2};
  meos_errno_reset();
  GSERIALIZED *dscu = geom_array_union(dscarr, 2);
  assert(dscu != NULL);
  assert(meos_errno() == 0);
  char *dscwkt = geo_as_text(dscu, 4, &size_out);
  printf("two mirrored discs elevated by the angle: %s\n", dscwkt);
  assert(strcmp(dscwkt,
    "CURVEPOLYGON Z (COMPOUNDCURVE Z ("
    "CIRCULARSTRING Z (3.5 -1.3229 0.2301,5.7071 -1.8708 0.615,7 0 1),"
    "CIRCULARSTRING Z (7 0 1,5.7071 1.8708 0.615,3.5 1.3229 0.2301),"
    "CIRCULARSTRING Z (3.5 1.3229 0.2301,1.2929 1.8708 0.615,0 0 1),"
    "CIRCULARSTRING Z (0 0 1,1.2929 -1.8708 0.615,3.5 -1.3229 0.2301)))") == 0);
  meos_free(dsc1); meos_free(dsc2); meos_free(dscu); meos_free(dscwkt);
  meos_errno_reset();

  /* The dissolve of ONE geometry reads its ordinates back the same way: its
   * components determine them where they agree and leave the answer planar
   * where they do not */
  GSERIALIZED *uz1 = geom_in(
    "MULTISURFACE(POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1)),"
    "POLYGON Z((1 1 1,1 3 1,3 3 1,3 1 1,1 1 1)))", -1);
  GSERIALIZED *uz2 = geom_in(
    "MULTISURFACE(POLYGON Z((0 0 1,0 2 1,2 2 1,2 0 1,0 0 1)),"
    "POLYGON Z((1 1 7,1 3 7,3 3 7,3 1 7,1 1 7)))", -1);
  assert(uz1 != NULL); assert(uz2 != NULL);
  GSERIALIZED *uzu1 = geom_unary_union(uz1);
  GSERIALIZED *uzu2 = geom_unary_union(uz2);
  assert(uzu1 != NULL); assert(uzu2 != NULL);
  assert(meos_errno() == 0);
  char *uzwkt1 = geo_as_text(uzu1, 3, &size_out);
  char *uzwkt2 = geo_as_text(uzu2, 3, &size_out);
  printf("the dissolve of two surfaces at one elevation: %s\n", uzwkt1);
  printf("the dissolve of two surfaces at two elevations: %s\n", uzwkt2);
  assert(strcmp(uzwkt1,
    "POLYGON Z ((2 1 1,3 1 1,3 3 1,1 3 1,1 2 1,0 2 1,0 0 1,2 0 1,2 1 1))")
    == 0);
  assert(strcmp(uzwkt2,
    "POLYGON((2 1,3 1,3 3,1 3,1 2,0 2,0 0,2 0,2 1))") == 0);
  meos_free(uz1); meos_free(uz2); meos_free(uzu1); meos_free(uzu2); meos_free(uzwkt1); meos_free(uzwkt2);
  meos_errno_reset();

  /* Three placements of a vessel turning slowly at a berth, as the traversed
   * area of a temporal rigid geometry unites them: they share their stern
   * vertices exactly and run along each other over the stretches between
   * them, so the dissolve reads the stretches two boundaries share and the
   * crossings of edges meeting at a shallow angle, each exactly. The answer
   * is written by the native dissolve, its shell counter-clockwise */
  GSERIALIZED *berth = geom_in("MULTIPOLYGON("
    "((593200.9222788501 6367186.415668754,593196.6244864528 6367210.789660641,"
    "593201.5931393816 6367220.043037758,593202.3734409399 6367220.06086347,"
    "593210.2072888003 6367213.064912662,593214.5050811976 6367188.690920775,"
    "593201.7025804084 6367186.433494465,593200.9222788501 6367186.415668754)),"
    "((593200.9222788501 6367186.415668754,593196.6244864528 6367210.789660641,"
    "593201.5931393816 6367220.043037758,593209.426987242 6367213.04708695,"
    "593213.7247796393 6367188.673095063,593200.9222788501 6367186.415668754)),"
    "((593200.9222788501 6367186.415668754,593196.6244864528 6367210.789660641,"
    "593201.5931393816 6367220.043037758,593201.7131857754 6367220.045780165,"
    "593209.5470336358 6367213.049829357,593213.8448260331 6367188.67583747,"
    "593201.0423252439 6367186.418411161,593200.9222788501 6367186.415668754)))",
    -1);
  assert(berth != NULL);
  GSERIALIZED *berthu = geom_unary_union(berth);
  assert(berthu != NULL);
  assert(meos_errno() == 0);
  char *berthwkt = geo_as_text(berthu, 3, &size_out);
  printf("the dissolve of three placements at a berth: %s\n", berthwkt);
  assert(strcmp(berthwkt,
    "POLYGON((593201.703 6367186.433,593214.505 6367188.691,"
    "593210.207 6367213.065,593202.373 6367220.061,593201.593 6367220.043,"
    "593196.624 6367210.79,593200.922 6367186.416,593201.042 6367186.418,"
    "593201.042 6367186.418,593201.703 6367186.433))") == 0);
  meos_free(berth); meos_free(berthu); meos_free(berthwkt);
  meos_errno_reset();

  /* Which positions of a set are equal is read from their coordinates, on the
   * spheroid as on the plane, and an elevation one of them does not carry is
   * no more available there: the geodetic entry reads the shared dimensions
   * as the planar one does */
  GSERIALIZED *ggd1 = geog_in("POINT Z(1 1 1)", -1);
  GSERIALIZED *ggd2 = geog_in("POINT(2 2)", -1);
  assert(ggd1 != NULL); assert(ggd2 != NULL);
  GSERIALIZED *ggdarr[2] = {ggd1, ggd2};
  GSERIALIZED *ggdu = geog_array_union(ggdarr, 2);
  assert(ggdu != NULL);
  assert(meos_errno() == 0);
  char *ggdwkt = geo_as_ewkt(ggdu, 6, &size_out);
  printf("the union of an elevated geography position with a flat one: %s\n",
    ggdwkt);
  assert(strcmp(ggdwkt, "SRID=4326;MULTIPOINT(1 1,2 2)") == 0);
  meos_free(ggd1); meos_free(ggd2); meos_free(ggdu); meos_free(ggdwkt);
  meos_errno_reset();

  /* Every base type #spatial_basetype admits renders in WKT. A cell index
   * value carries no coordinate, so the digits argument is vacuous and the
   * text is the cell identifier -- which is what the generic output function
   * writes for that same value, an identity independent of the session zone */
  meos_errno_reset();
  Temporal *cell = th3index_in("[831c02fffffffff@2001-01-01, "
    "880326b885fffff@2001-01-02]");
  assert(cell != NULL);
  char *cell_text = tspatial_as_text(cell, 6, &size_out);
  char *cell_out = temporal_out(cell, 6, &size_out);
  assert(cell_text != NULL); assert(cell_out != NULL);
  assert(meos_errno() == 0);
  printf("the WKT of a temporal cell index: %s\n", cell_text);
  assert(strcmp(cell_text, cell_out) == 0);
  meos_free(cell_text); meos_free(cell_out); meos_free(cell);
  meos_errno_reset();

  /* A trajectory crosses cells that hold none of its instants, so the
   * conversion densifies each segment and emits one instant per cell
   * entered. What it emits is a property of the grid, not of the input
   * cardinality: the same two-instant trajectory sits inside a single
   * coarse cell and crosses three finer ones */
  Temporal *tp = tgeompoint_in("SRID=4326;[POINT(2.30 48.85)@2001-01-01, "
    "POINT(2.40 48.90)@2001-01-02]");
  assert(tp != NULL);
  Temporal *coarse = tgeompoint_to_th3index(tp, 3, true);
  Temporal *fine = tgeompoint_to_th3index(tp, 6, true);
  assert(coarse != NULL); assert(fine != NULL);
  assert(meos_errno() == 0);
  int ncoarse, nfine;
  H3Index *vcoarse = th3index_values(coarse, &ncoarse);
  H3Index *vfine = th3index_values(fine, &nfine);
  assert(vcoarse != NULL); assert(vfine != NULL);
  printf("the cells a trajectory crosses at resolutions 3 and 6: %d %d\n",
    ncoarse, nfine);

  /* The centroid of two partial aggregates combined is the centroid of one
   * aggregate over both values */
  Temporal *tp2 = tgeompoint_in("SRID=4326;[POINT(2.32 48.86)@2001-01-01, "
    "POINT(2.42 48.91)@2001-01-02]");
  SkipList *cs1 = tpoint_tcentroid_transfn(NULL, tp);
  SkipList *cs2 = tpoint_tcentroid_transfn(NULL, tp2);
  SkipList *csall = tpoint_tcentroid_transfn(NULL, tp);
  csall = tpoint_tcentroid_transfn(csall, tp2);
  SkipList *cscomb = tpoint_tcentroid_combinefn(cs1, cs2);
  /* The combine answers the state it keeps, and the other is the caller's */
  if (cs1 != cscomb)
    skiplist_free(cs1);
  if (cs2 != cscomb)
    skiplist_free(cs2);
  Temporal *ccomb = tpoint_tcentroid_finalfn(cscomb);
  Temporal *call = tpoint_tcentroid_finalfn(csall);
  assert(ccomb != NULL && call != NULL && temporal_eq(ccomb, call));
  assert(meos_errno() == 0);
  printf("tpoint_tcentroid_combinefn answers the centroid of both values\n");
  meos_free(ccomb); meos_free(call); meos_free(tp2);
  assert(ncoarse == 1); assert(nfine == 3);
  meos_free(vcoarse); meos_free(vfine);
  meos_free(coarse); meos_free(fine); meos_free(tp);
  meos_errno_reset();

  /* A set reads its elements through that same renderer, and a cell set
   * carries no timestamp, so the three grids are stated exactly */
  Set *h3s = h3index_to_set((H3Index) 0x831c02fffffffffULL);
  Set *qbs = quadbin_to_set((Quadbin) 5209574053332910079ULL);
  Set *s2s = s2cell_to_set((S2CellId) 0x47c3cULL);
  assert(h3s != NULL); assert(qbs != NULL); assert(s2s != NULL);
  char *h3t = spatialset_as_text(h3s, 6, &size_out);
  char *qbt = spatialset_as_text(qbs, 6, &size_out);
  char *s2t = spatialset_as_text(s2s, 6, &size_out);
  assert(h3t != NULL); assert(qbt != NULL); assert(s2t != NULL);
  assert(meos_errno() == 0);
  printf("the WKT of a cell set: %s %s %s\n", h3t, qbt, s2t);
  assert(strcmp(h3t, "{\"831c02fffffffff\"}") == 0);
  assert(strcmp(qbt, "{\"484c1fffffffffff\"}") == 0);
  assert(strcmp(s2t, "{\"0000000000047c3c\"}") == 0);
  meos_free(h3t); meos_free(qbt); meos_free(s2t);
  meos_free(h3s); meos_free(qbs); meos_free(s2s);
  meos_errno_reset();

  /* A second surface lying clear of the first takes nothing away from what
   * the first covers, so a point interior to one member is interior to the
   * union of both. A single component answers without reading the union at
   * all, which makes its answer the reference the two-member spelling is held
   * to. Both members carry arcs at projected coordinates, where the point the
   * engine places on an edge misses it by the rounding unit of those
   * coordinates rather than by nothing */
  meos_errno_reset();
  GSERIALIZED *ubm = geom_in("CURVEPOLYGON(CIRCULARSTRING("
    "448320.7 6180616.3,448330.1 6180626.9,448340.3 6180616.7,"
    "448330.9 6180606.1,448320.7 6180616.3))", -1);
  GSERIALIZED *ubu = geom_in("MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING("
    "448320.7 6180616.3,448330.1 6180626.9,448340.3 6180616.7,"
    "448330.9 6180606.1,448320.7 6180616.3)),CURVEPOLYGON(CIRCULARSTRING("
    "448400.3 6180616.1,448410.7 6180626.3,448420.9 6180616.9,"
    "448410.1 6180606.7,448400.3 6180616.1)))", -1);
  GSERIALIZED *ubp = geom_in("POINT(448330.5 6180616.5)", -1);
  assert(ubm != NULL); assert(ubu != NULL); assert(ubp != NULL);
  char *ubmm = geom_relate(ubm, ubp, &size_out);
  char *ubum = geom_relate(ubu, ubp, &size_out);
  assert(ubmm != NULL); assert(ubum != NULL);
  assert(meos_errno() == 0);
  printf("a point interior to one surface, alone and in the union: %s %s\n",
    ubmm, ubum);
  assert(strcmp(ubmm, "0F2FF1FF2") == 0);
  assert(strcmp(ubum, ubmm) == 0);
  /* and the predicates the matrix answers say the same */
  assert(geom_covers(ubu, ubp));
  assert(geom_intersects(ubu, ubp));
  assert(meos_errno() == 0);
  meos_free(ubmm); meos_free(ubum); meos_free(ubm); meos_free(ubu); meos_free(ubp);
  meos_errno_reset();
  /* Whether a geometry is simple is a question about the curves it draws
   * meeting themselves, and an arc meets a curve along an arc as well as at
   * isolated points. A closed circular string passes through no point twice,
   * a compound curve crossing its own earlier segment does, and a multi-curve
   * asks the further question its straight twin asks -- that the members meet
   * only on their boundaries */
  meos_errno_reset();
  const char *simple_wkt[] = {
    "CIRCULARSTRING(0 0,2 2,4 0,2 -2,0 0)",
    "COMPOUNDCURVE((0 0,10 0),CIRCULARSTRING(10 0,5 2,0 0))",
    "CURVEPOLYGON(CIRCULARSTRING(0 0,2 2,4 0,2 -2,0 0))",
    "COMPOUNDCURVE((0 0,4 0),(4 0,2 2),(2 2,2 -2))",
    "MULTICURVE((0 0,4 4),(4 4,4 0),(4 0,0 4))",
  };
  const bool simple_exp[] = { true, true, true, false, false };
  for (int i = 0; i < 5; i++)
  {
    GSERIALIZED *sg = geom_in(simple_wkt[i], -1);
    assert(sg != NULL);
    meos_errno_reset();
    bool simple = geom_is_simple(sg);
    printf("isSimple(%.44s): %d\n", simple_wkt[i], simple);
    assert(meos_errno() == 0);
    assert(simple == simple_exp[i]);
    meos_free(sg);
    meos_errno_reset();
  }

  /* The intersection and the difference of two geometries that are not both
   * polygonal. A point set meets another geometry where that geometry covers
   * a point of it; a line meets one along the stretches the segment kernels
   * answer, which read an arc of the other geometry exactly rather than as
   * the chain of chords a stroke would draw. The circle here has radius 2
   * about (2 2), so a line at y = 3 enters and leaves it at 2 -/+ sqrt(3) */
  meos_errno_reset();
  const char *clip_a[] = {
    "MULTIPOINT((1 1),(9 9),(3 3))",
    "LINESTRING(-2 2,6 2)",
    "LINESTRING(-2 3,6 3)",
  };
  const char *clip_b[] = {
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
  };
  const char *clip_inter[] = {
    "MULTIPOINT((1 1),(3 3))",
    "LINESTRING(0 2,4 2)",
    "LINESTRING(0.267949 3,3.732051 3)",
  };
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *ca = geom_in(clip_a[i], -1);
    GSERIALIZED *cb = geom_in(clip_b[i], -1);
    assert(ca != NULL); assert(cb != NULL);
    meos_errno_reset();
    GSERIALIZED *ci = geom_intersection2d(ca, cb);
    assert(ci != NULL);
    assert(meos_errno() == 0);
    char *cw = geo_as_text(ci, 6, &size_out);
    printf("intersection: %s\n", cw);
    assert(strcmp(cw, clip_inter[i]) == 0);
    meos_free(cw); meos_free(ci);
    /* The difference answers the rest of the first geometry, so the two
     * together give it back */
    meos_errno_reset();
    GSERIALIZED *cd = geom_difference2d(ca, cb);
    assert(cd != NULL);
    assert(meos_errno() == 0);
    meos_free(cd); meos_free(ca); meos_free(cb);
    meos_errno_reset();
  }

  /* A geometry that is ITSELF a curve keeps its arcs through the clip, so the
   * pieces come back as arcs rather than as the chords a stroke would draw.
   * The circle is again the one of radius 2 about (2 2), and the clip cuts it
   * at y = 3, so the two pieces reach 2 -/+ sqrt(3) exactly. The second row
   * meets the clip at a single point, which no stretch of the arc reports */
  const char *arc_a[] = {
    "CIRCULARSTRING(0 2,2 4,4 2)",
    "CIRCULARSTRING(0 2,2 4,4 2)",
    "CIRCULARSTRING(0 2,2 4,4 2)",
    "CIRCULARSTRING(0 2,2 4,4 2)",
    "CIRCULARSTRING(0 2,2 4,4 2)",
  };
  const char *arc_b[] = {
    "POLYGON((0 0,4 0,4 3,0 3,0 0))",
    "LINESTRING(2 0,2 5)",
    /* Three quarters of the SAME circle, from (2 0) through (0 2) to (2 4),
     * every point of it exactly on that circle: the subject runs ALONG it,
     * rather than crosses it, over the quarter from (0 2) to (2 4) */
    "CIRCULARSTRING(2 0,0 2,2 4)",
    /* A clip the arc MEETS at a point BEFORE the stretch it runs inside, so
     * the two kinds of answer arrive in the opposite of their order along
     * the arc. The difference reads the gaps between them and a wrong order
     * makes those gaps overlap */
    "GEOMETRYCOLLECTION(LINESTRING(0.1 0,0.1 5),"
      "POLYGON((3 -1,5 -1,5 5,3 5,3 -1)))",
    /* A quarter written with decimal roundings of points of the circle,
     * which lie exactly on another circle 4e-16 away: the arc crosses it at
     * (1.1e-31 2.000000000000001), inside both, and meets it at its end
     * (2 4), sharing no stretch */
    "CIRCULARSTRING(0 2.0000000000000004,"
      "0.58578643762690508 3.4142135623730949,2 4)",
  };
  const char *arc_inter[] = {
    "MULTICURVE(CIRCULARSTRING(0 2,0.068148 2.517638,0.267949 3),"
      "CIRCULARSTRING(3.732051 3,3.931852 2.517638,4 2))",
    "POINT(2 4)",
    "CIRCULARSTRING(0 2,0.585786 3.414214,2 4)",
    "GEOMETRYCOLLECTION(CIRCULARSTRING(3 3.732051,3.732051 3,4 2),"
      "POINT(0.1 2.6245))",
    "MULTIPOINT((0 2),(2 4))",
  };
  const char *arc_diff[] = {
    "CIRCULARSTRING(0.267949 3,2 4,3.732051 3)",
    "MULTICURVE(CIRCULARSTRING(0 2,0.585786 3.414214,2 4),"
      "CIRCULARSTRING(2 4,3.414214 3.414214,4 2))",
    "CIRCULARSTRING(2 4,3.414214 3.414214,4 2)",
    "MULTICURVE(CIRCULARSTRING(0 2,0.025158 2.316228,0.1 2.6245),"
      "CIRCULARSTRING(0.1 2.6245,1.28644 3.868377,3 3.732051))",
    "MULTICURVE(CIRCULARSTRING(0 2,0.585786 3.414214,2 4),"
      "CIRCULARSTRING(2 4,3.414214 3.414214,4 2))",
  };
  for (int i = 0; i < 5; i++)
  {
    GSERIALIZED *aa = geom_in(arc_a[i], -1);
    GSERIALIZED *ab = geom_in(arc_b[i], -1);
    assert(aa != NULL); assert(ab != NULL);
    meos_errno_reset();
    GSERIALIZED *ai = geom_intersection2d(aa, ab);
    assert(ai != NULL);
    assert(meos_errno() == 0);
    char *aw = geo_as_text(ai, 6, &size_out);
    printf("arc intersection: %s\n", aw);
    assert(strcmp(aw, arc_inter[i]) == 0);
    meos_free(aw);
    meos_errno_reset();
    GSERIALIZED *ad = geom_difference2d(aa, ab);
    assert(ad != NULL);
    assert(meos_errno() == 0);
    aw = geo_as_text(ad, 6, &size_out);
    printf("arc difference: %s\n", aw);
    assert(strcmp(aw, arc_diff[i]) == 0);
    meos_free(aw);
    /* The clip PARTITIONS its subject, so the two pieces give back the length
     * the whole curve draws. That holds of the arcs themselves rather than of
     * a drawing of them, which is what the exact answer buys */
    double whole = geom_length(aa);
    double part = geom_length(ai) + geom_length(ad);
    printf("arc length: %.9f against %.9f\n", part, whole);
    assert(fabs(part - whole) < 1e-9);
    meos_free(ai); meos_free(ad); meos_free(aa); meos_free(ab);
    meos_errno_reset();
  }

  /* An overlay of a geometry the native overlay cannot read answers NOTHING
   * rather than an empty geometry, and serializing what is absent reads a null
   * pointer. A polyhedral surface is the type it refuses, and the error the
   * refusal raises is what a caller reads the absence by. Under the handler
   * that EXITS these lines are unreachable, so only a binding meets them.
   * Each clip here COVERS AREA, which is what carries the pair to the overlay:
   * a clip of no area is answered from the subject and never reaches it */
  const char *ps = "POLYHEDRALSURFACE(((0 0,4 0,4 4,0 4,0 0)))";
  const char *ovl[] = {
    "POLYGON((1 1,2 1,2 2,1 2,1 1))",
    "POLYHEDRALSURFACE(((0 0,4 0,4 4,0 4,0 0)))",
  };
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *pa = geom_in(ps, -1);
    GSERIALIZED *pb = geom_in(ovl[i], -1);
    assert(pa != NULL); assert(pb != NULL);
    meos_errno_reset();
    GSERIALIZED *pd = geom_difference2d(pa, pb);
    int ed = meos_errno();
    printf("difference of a polyhedral surface: %s, errno %d\n",
      pd ? "answered" : "nothing", ed);
    /* A FLAT polyhedral surface is a region, and its faces are read as the
     * region they cover between them, so the pair is answered here and never
     * reaches the route that refuses the type */
    assert(pd != NULL);
    assert(ed == 0);
    if (pd) meos_free(pd);
    meos_errno_reset();
    GSERIALIZED *pi = geom_intersection2d(pa, pb);
    int ei = meos_errno();
    printf("intersection of a polyhedral surface: %s, errno %d\n",
      pi ? "answered" : "nothing", ei);
    assert(pi != NULL);
    assert(ei == 0);
    if (pi) meos_free(pi);
    meos_free(pa); meos_free(pb);
    meos_errno_reset();
  }
  /* WHERE TWO BOUNDARIES ARE TANGENT the walk that welds the answer's rings
   * meets a node FOUR piece-ends share, and two of them leave it in the very
   * direction the walk arrived in: the arc's tangent there equals the
   * segment's. Those two are no turn at all and must be the LAST the walk
   * considers, or it crosses to the other boundary and closes ONE ring that
   * visits the node twice instead of the several that are really there.
   * The disc below is inscribed in the square and touches it at all four side
   * midpoints, and the small square meets the disc tangentially as well, so
   * the pair asks the question five times over.
   * What the answer must satisfy is that the two overlays PARTITION the
   * subject: what the pair shares and what the subject keeps cover between
   * them exactly the area the subject covers, with nothing counted twice by a
   * ring that crosses itself. The identity is what an area that STROKES can
   * still decide -- both terms pass through the same measure, so the stroking
   * cancels -- and it is therefore an assertion about the RINGS rather than
   * about the exactness of either area. The exactness is witnessed elsewhere:
   * the answer here reads 2.748776129 under an arc-exact measure, against the
   * same figure from exact circle-segment Boolean operations */
  const char *tan_a = "POLYHEDRALSURFACE(((0 0,4 0,4 4,0 4,0 0)))";
  const char *tan_b = "MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,"
    "2 0,0 2)),((3 3,4 3,4 4,3 4,3 3)))";
  GSERIALIZED *tan_ga = geom_in(tan_a, -1);
  GSERIALIZED *tan_gb = geom_in(tan_b, -1);
  assert(tan_ga != NULL); assert(tan_gb != NULL);
  meos_errno_reset();
  GSERIALIZED *tan_gi = geom_intersection2d(tan_ga, tan_gb);
  GSERIALIZED *tan_gk = geom_difference2d(tan_ga, tan_gb);
  assert(tan_gi != NULL); assert(tan_gk != NULL);
  assert(meos_errno() == 0);
  double tan_whole = geom_area(tan_ga);
  double tan_parts = geom_area(tan_gi) + geom_area(tan_gk);
  printf("a tangent pair partitions its subject: %.9f against %.9f\n",
    tan_parts, tan_whole);
  assert(fabs(tan_parts - tan_whole) < 1e-9);
  /* Each lobe the square keeps is a region of its own, and the arcs bounding
   * them are kept as arcs rather than as a drawing of them */
  char *tan_gw = geo_as_text(tan_gk, 6, &size_out);
  printf("a tangent pair keeps: %s\n", tan_gw);
  assert(strstr(tan_gw, "CIRCULARSTRING") != NULL);
  meos_free(tan_gw);
  meos_free(tan_gi); meos_free(tan_gk); meos_free(tan_ga); meos_free(tan_gb);
  meos_errno_reset();

  /* KEEPING EVERY PIECE OF BOTH BOUNDARIES IS AN ANSWER, NOT A REFUSAL, FOR
   * EVERY OPERATION BUT THE UNION. A pair whose boundaries meet without their
   * interiors overlapping leaves every piece of both on the union boundary,
   * and the union reports that as "these do not merge into one surface" -- a
   * report only the union asks for. The other two operations have an answer
   * there and it is the ordinary one: a disc inscribed in a square, touching
   * it at all four side midpoints, is INSIDE it, so the square keeps the four
   * lobes around it and the two share the disc.
   * The closed form is what makes this checkable: the disc has area 4*pi and
   * the square 16, so what is kept is exactly 16 - 4*pi. That figure cannot be
   * read from geom_area(), which linearizes a curve polygon, so the assertion
   * here is the PARTITION identity -- both terms pass through the same
   * measure, so the stroking cancels -- plus the arcs surviving as arcs, which
   * is what says the answer was assembled rather than approximated */
  GSERIALIZED *insq_a = geom_in("POLYGON((0 0,4 0,4 4,0 4,0 0))", -1);
  GSERIALIZED *insq_b = geom_in(
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))", -1);
  assert(insq_a != NULL); assert(insq_b != NULL);
  meos_errno_reset();
  GSERIALIZED *insq_i = geom_intersection2d(insq_a, insq_b);
  GSERIALIZED *insq_k = geom_difference2d(insq_a, insq_b);
  assert(insq_i != NULL); assert(insq_k != NULL);
  assert(meos_errno() == 0);
  double insq_whole = geom_area(insq_a);
  double insq_parts = geom_area(insq_i) + geom_area(insq_k);
  printf("an inscribed disc partitions its square: %.9f against %.9f\n",
    insq_parts, insq_whole);
  assert(fabs(insq_parts - insq_whole) < 1e-9);
  /* What the pair shares is the disc itself, so the meet keeps its arcs and
   * the four lobes kept around it keep theirs */
  char *insq_wi = geo_as_text(insq_i, 6, &size_out);
  char *insq_wk = geo_as_text(insq_k, 6, &size_out);
  printf("an inscribed disc shares: %s\n", insq_wi);
  printf("an inscribed disc leaves: %s\n", insq_wk);
  assert(strstr(insq_wi, "CIRCULARSTRING") != NULL);
  assert(strstr(insq_wk, "CIRCULARSTRING") != NULL);
  meos_free(insq_wi); meos_free(insq_wk);
  meos_free(insq_i); meos_free(insq_k); meos_free(insq_a); meos_free(insq_b);
  meos_errno_reset();

  /* AND THE UNION STILL REPORTS THE TOUCH. Two discs meeting at one point do
   * not merge, and what they share is that point rather than a region of no
   * area -- a region answer cannot state a meeting */
  GSERIALIZED *tdisc_a = geom_in(
    "CURVEPOLYGON(CIRCULARSTRING(0 1,1 2,2 1,1 0,0 1))", -1);
  GSERIALIZED *tdisc_b = geom_in(
    "CURVEPOLYGON(CIRCULARSTRING(2 1,3 2,4 1,3 0,2 1))", -1);
  assert(tdisc_a != NULL); assert(tdisc_b != NULL);
  meos_errno_reset();
  GSERIALIZED *tdisc_i = geom_intersection2d(tdisc_a, tdisc_b);
  assert(tdisc_i != NULL);
  char *tdisc_w = geo_as_text(tdisc_i, 6, &size_out);
  printf("two discs touching share: %s\n", tdisc_w);
  assert(strcmp(tdisc_w, "POINT(2 1)") == 0);
  meos_free(tdisc_w);
  meos_free(tdisc_i); meos_free(tdisc_a); meos_free(tdisc_b);
  meos_errno_reset();

  /* WHAT THE REFUSAL IS STILL FOR. A collection is a region only when every
   * member draws one, and one holding a point and a line draws neither, so it
   * reaches the route that reads the type. WHICH of the two answers that route
   * gives is a property of the build -- a geometry where the fall-through
   * draws one, an absence where it is compiled out -- and what holds of both
   * is that an absence is ANNOUNCED: a caller never reads a null pointer with
   * nothing set beside it. That is the assertion, so it fails on either build
   * the moment a refusal goes unreported */
  GSERIALIZED *nra = geom_in("GEOMETRYCOLLECTION(POINT(1 1),"
    "LINESTRING(0 2,4 2))", -1);
  GSERIALIZED *nrb = geom_in("POLYGON((0 0,4 0,4 4,0 4,0 0))", -1);
  assert(nra != NULL); assert(nrb != NULL);
  meos_errno_reset();
  GSERIALIZED *nrd = geom_difference2d(nra, nrb);
  int nrerrno = meos_errno();
  printf("a collection that draws no region: %s\n",
    nrd ? "answered" : "reported the refusal");
  assert(nrd != NULL || nrerrno != 0);
  if (nrd) meos_free(nrd);
  meos_free(nra); meos_free(nrb);
  meos_errno_reset();
  /* A region loses no area to a clip that covers none, so the difference is
   * the subject itself -- kept as the subject was WRITTEN, where the overlay
   * would return a curve as the chain of chords it reads it by and a triangle
   * as a polygon. The rule needs the subject to enclose something: a flat ring
   * is its own boundary, and the line it lies along removes all of it */
  const char *ar_subj[] = {
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "TRIANGLE((0 0,4 0,2 4,0 0))",
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    /* A surface of one flat face bounds a region as much as a polygon does,
     * and it is the region the overlay refuses to read at all, so here
     * the rule answers where reaching the overlay has nothing to answer */
    "POLYHEDRALSURFACE(((0 0,4 0,4 4,0 4,0 0)))",
  };
  const char *ar_clip[] = {
    "POINT(2 2)",
    "LINESTRING(0 2,4 2)",
    "CIRCULARSTRING(0 2,2 4,4 2)",
  };
  for (int i = 0; i < 4; i++)
  {
    GSERIALIZED *as = geom_in(ar_subj[i], -1);
    assert(as != NULL);
    char *aw = geo_as_text(as, 6, &size_out);
    for (int j = 0; j < 3; j++)
    {
      GSERIALIZED *ac = geom_in(ar_clip[j], -1);
      assert(ac != NULL);
      meos_errno_reset();
      GSERIALIZED *ad = geom_difference2d(as, ac);
      assert(ad != NULL);
      char *dw = geo_as_text(ad, 6, &size_out);
      printf("%.28s minus %.24s: %s\n", ar_subj[i], ar_clip[j],
        strcmp(dw, aw) == 0 ? "the subject" : dw);
      assert(strcmp(dw, aw) == 0);
      meos_free(dw); meos_free(ad); meos_free(ac);
      meos_errno_reset();
    }
    meos_free(aw); meos_free(as);
  }
  /* THE RULE IS ABOUT EVERY PART, NOT ABOUT A TOTAL. A subject mixing a
   * region with a ring that encloses no area is not a region throughout: the
   * ring traces the segment (3 0)-(5 0), so a clip covering that segment takes
   * it, and only the square is left. Reading a total area instead would answer
   * the subject unchanged and keep a segment the clip covers -- and would
   * answer one point set two ways, since the same members spelled as a
   * collection stay outside the guard and lose the segment */
  const char *pt_subj[] = {
    "MULTIPOLYGON(((0 0,1 0,1 1,0 1,0 0)),((3 0,5 0,5 0,3 0,3 0)))",
    "GEOMETRYCOLLECTION(POLYGON((0 0,1 0,1 1,0 1,0 0)),"
      "POLYGON((3 0,5 0,5 0,3 0,3 0)))",
  };
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *ps1 = geom_in(pt_subj[i], -1);
    GSERIALIZED *ps2 = geom_in("LINESTRING(3 0,5 0)", -1);
    assert(ps1 != NULL); assert(ps2 != NULL);
    meos_errno_reset();
    GSERIALIZED *pr = geom_difference2d(ps1, ps2);
    assert(pr != NULL);
    double pa_area = geom_area(pr);
    char *pw = geo_as_text(pr, 6, &size_out);
    printf("a subject carrying a part of no area, minus that part: %s\n", pw);
    /* The square alone: the part of no area is gone, and both spellings of
     * the same point set answer it the same way */
    assert(strstr(pw, "3 0") == NULL);
    assert(strstr(pw, "5 0") == NULL);
    assert(fabs(pa_area - 1.0) < 1e-12);
    meos_free(pw); meos_free(pr); meos_free(ps1); meos_free(ps2);
    meos_errno_reset();
  }
  /* A hole enclosing no area removes nothing from the surface it sits in, so
   * the subject IS a region and the rule holds of it: the answer is the
   * subject, of the subject's own area */
  GSERIALIZED *dh = geom_in("POLYGON((0 0,10 0,10 10,0 10,0 0),"
    "(3 5,7 5,7 5,3 5,3 5))", -1);
  GSERIALIZED *dl = geom_in("LINESTRING(3 5,7 5)", -1);
  assert(dh != NULL); assert(dl != NULL);
  meos_errno_reset();
  GSERIALIZED *dr = geom_difference2d(dh, dl);
  assert(dr != NULL);
  printf("a shell carrying a hole of no area, minus that hole's line: "
    "area %.6f\n", geom_area(dr));
  assert(fabs(geom_area(dr) - 100.0) < 1e-12);
  meos_free(dr); meos_free(dh); meos_free(dl);
  meos_errno_reset();

  /* Only the DIFFERENCE of such a pair is answered from the subject. The
   * intersection of the same surface with the same line keeps its own arm,
   * which reads the line as the subject it clips and answers it, so the two
   * overlays part company on this pair and each says so here */
  GSERIALIZED *ps_s = geom_in("POLYHEDRALSURFACE(((0 0,4 0,4 4,0 4,0 0)))", -1);
  GSERIALIZED *ps_l = geom_in("LINESTRING(0 2,4 2)", -1);
  assert(ps_s != NULL); assert(ps_l != NULL);
  meos_errno_reset();
  GSERIALIZED *ps_i = geom_intersection2d(ps_s, ps_l);
  int ps_e = meos_errno();
  printf("intersection of a polyhedral surface and a line: %s, errno %d\n",
    ps_i ? "answered" : "nothing", ps_e);
  assert(ps_i != NULL);
  assert(ps_e == 0);
  meos_free(ps_i); meos_free(ps_s); meos_free(ps_l);
  meos_errno_reset();
  /* A subject enclosing nothing is NOT one of them: the line it lies along
   * takes all of it, and the answer is the region of no area */
  GSERIALIZED *flat = geom_in("POLYGON((0 0,2 0,4 0,0 0))", -1);
  GSERIALIZED *along = geom_in("LINESTRING(0 0,4 0)", -1);
  assert(flat != NULL); assert(along != NULL);
  meos_errno_reset();
  GSERIALIZED *fd = geom_difference2d(flat, along);
  assert(fd != NULL);
  char *fw = geo_as_text(fd, 6, &size_out);
  printf("a flat ring minus the line it lies along: %s\n", fw);
  assert(strstr(fw, "EMPTY") != NULL);
  meos_free(fw); meos_free(fd); meos_free(flat); meos_free(along);
  meos_errno_reset();

  /* An areal pair is overlaid on the circles its operands carry. The two
   * discs of radius 2 about (2,2) and (4,2) cross where both circles pass,
   * at x = 3 and y = 2 +- sqrt(3), and the answer names those points and
   * keeps the two arcs between them rather than the chords a linearization
   * of both circles puts in their place */
  const char *d1w = "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))";
  const char *d2w = "CURVEPOLYGON(CIRCULARSTRING(2 2,4 4,6 2,4 0,2 2))";
  const char *inw = "CURVEPOLYGON(CIRCULARSTRING(1 2,2 3,3 2,2 1,1 2))";
  const char *awayw = "POLYGON((100 100,101 100,101 101,100 101,100 100))";
  const char *ov_exp[] = {
    /* the lens the two discs share */
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(4 2,3.732051 3,3 3.732051),"
      "CIRCULARSTRING(3 3.732051,2.267949 3,2 2),"
      "CIRCULARSTRING(2 2,2.267949 1,3 0.267949),"
      "CIRCULARSTRING(3 0.267949,3.732051 1,4 2)))",
    /* the first disc with that lens taken out of it */
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(3 3.732051,1 3.732051,0 2),"
      "CIRCULARSTRING(0 2,1 0.267949,3 0.267949),"
      "CIRCULARSTRING(3 0.267949,2.267949 1,2 2),"
      "CIRCULARSTRING(2 2,2.267949 3,3 3.732051)))",
    /* a disc inside a disc: the intersection is the inner one ... */
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(3 2,2 3,1 2),"
      "CIRCULARSTRING(1 2,2 1,3 2)))",
    /* ... and the difference is the outer one carrying it as a HOLE */
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(0 2,2 0,4 2),"
      "CIRCULARSTRING(4 2,2 4,0 2)),"
      "COMPOUNDCURVE(CIRCULARSTRING(1 2,2 3,3 2),"
      "CIRCULARSTRING(3 2,2 1,1 2)))",
    /* a disc inside a disc, the other way round: nothing is left */
    "POLYGON EMPTY",
    /* and two regions that never meet share no area */
    "POLYGON EMPTY",
  };
  const char *ov_a[] = { d1w, d1w, d1w, d1w, inw, d1w };
  const char *ov_b[] = { d2w, d2w, inw, inw, d1w, awayw };
  const int ov_op[] =  { 0,   1,   0,   1,   1,   0 };
  for (int i = 0; i < 6; i++)
  {
    GSERIALIZED *oa = geom_in(ov_a[i], -1);
    GSERIALIZED *ob = geom_in(ov_b[i], -1);
    assert(oa != NULL); assert(ob != NULL);
    meos_errno_reset();
    GSERIALIZED *ores = ov_op[i] ? geom_difference2d(oa, ob) :
      geom_intersection2d(oa, ob);
    assert(ores != NULL);
    char *ow = geo_as_text(ores, 6, &size_out);
    printf("areal overlay %d: %.60s\n", i, ow);
    assert(strcmp(ow, ov_exp[i]) == 0);
    meos_free(ow); meos_free(ores); meos_free(oa); meos_free(ob);
    meos_errno_reset();
  }
  /* THE REGION OF NO AREA IS SPELLED ONE WAY, whichever operand is empty and
   * whatever type it carries. That is the rule #clip_empty_areal states for
   * the polygonal arm -- what an empty result is drawn as follows from the
   * OPERATION, never from which trivial case reached it -- and an empty
   * CURVEPOLYGON operand is the one route by which the other spelling still
   * came back */
  const char *em_a[] = { "CURVEPOLYGON EMPTY", "POLYGON EMPTY",
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))", "POLYGON EMPTY" };
  const char *em_b[] = { "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    "MULTISURFACE EMPTY", "CURVEPOLYGON EMPTY" };
  const int em_op[] = { 0, 0, 0, 1 };
  for (int i = 0; i < 4; i++)
  {
    GSERIALIZED *ea = geom_in(em_a[i], -1);
    GSERIALIZED *eb = geom_in(em_b[i], -1);
    assert(ea != NULL); assert(eb != NULL);
    meos_errno_reset();
    GSERIALIZED *er = em_op[i] ? geom_difference2d(ea, eb) :
      geom_intersection2d(ea, eb);
    assert(er != NULL);
    char *ew = geo_as_text(er, 6, &size_out);
    printf("an empty areal operand answers: %s\n", ew);
    assert(strcmp(ew, "POLYGON EMPTY") == 0);
    meos_free(ew); meos_free(er); meos_free(ea); meos_free(eb);
    meos_errno_reset();
  }
  /* TWO SURFACES SHARING NO AREA STILL SHARE WHAT THEY MEET AT. Two discs
   * touching at one point share that point, and a point is of lower dimension
   * than the surfaces the arm assembles -- so the meeting is read off the
   * nodes the overlay already solved on the two circles, which is exact,
   * rather than answered as the region of no area, which would drop a point
   * set that is really there */
  GSERIALIZED *tg1 = geom_in("CURVEPOLYGON(CIRCULARSTRING(0 0,1 1,2 0,1 -1,"
    "0 0))", -1);
  GSERIALIZED *tg2 = geom_in("CURVEPOLYGON(CIRCULARSTRING(2 0,3 1,4 0,3 -1,"
    "2 0))", -1);
  assert(tg1 != NULL); assert(tg2 != NULL);
  meos_errno_reset();
  GSERIALIZED *tgi = geom_intersection2d(tg1, tg2);
  assert(tgi != NULL);
  char *tgw = geo_as_text(tgi, 6, &size_out);
  printf("two discs touching at one point share: %s\n", tgw);
  assert(strcmp(tgw, "POINT(2 0)") == 0);
  meos_free(tgw); meos_free(tgi);
  /* The DIFFERENCE of the same pair takes a point set of no area from a
   * region, so it is the region -- and it keeps its arcs */
  meos_errno_reset();
  GSERIALIZED *tgd = geom_difference2d(tg1, tg2);
  assert(tgd != NULL);
  char *tgdw = geo_as_text(tgd, 6, &size_out);
  printf("the first of them less the second: %.44s\n", tgdw);
  assert(strstr(tgdw, "CIRCULARSTRING") != NULL);
  meos_free(tgdw); meos_free(tgd); meos_free(tg1); meos_free(tg2);
  meos_errno_reset();
  /* AND THE POINT IS NOT A VERTEX ANY READING KEEPS BY LUCK. Turned off the
   * axes, the tangent point of the pair above is an ordinary point of both
   * arcs rather than a cardinal point of either circle, and a reading that
   * replaces an arc by chords loses it -- the chords of two circles touching
   * at such a point do not meet at all. Solved on the circles it is exactly
   * the midpoint of the segment joining the two centres, which is what this
   * asserts: radius 2 about the origin and about (2*sqrt(3), 2) touch at
   * (sqrt(3), 1) */
  GSERIALIZED *rt1 = geom_in("CURVEPOLYGON(CIRCULARSTRING(-2 0,0 2,2 0,0 -2,"
    "-2 0))", -1);
  GSERIALIZED *rt2 = geom_in("CURVEPOLYGON(CIRCULARSTRING("
    "1.4641016151377544 2,3.4641016151377544 4,5.4641016151377544 2,"
    "3.4641016151377544 0,1.4641016151377544 2))", -1);
  assert(rt1 != NULL); assert(rt2 != NULL);
  meos_errno_reset();
  GSERIALIZED *rti = geom_intersection2d(rt1, rt2);
  assert(rti != NULL);
  char *rtw = geo_as_text(rti, 6, &size_out);
  printf("two discs touching off the axes share: %s\n", rtw);
  assert(strcmp(rtw, "POINT(1.732051 1)") == 0);
  meos_free(rtw); meos_free(rti); meos_free(rt1); meos_free(rt2);
  meos_errno_reset();
  /* THE MEETING IS NOT ALWAYS A POINT SET, AND THAT IS WHAT THE NODES CANNOT
   * SAY. Two half discs glued along their diameter meet along the whole of
   * it, and the nodes bounding that stretch are its two ENDS -- they state
   * where the meeting begins and ends, never what it draws. What draws it is
   * the piece of boundary both carry, so that piece is the answer, read off
   * the first one's boundary as two polygons' meeting is below */
  GSERIALIZED *hd1 = geom_in("CURVEPOLYGON(COMPOUNDCURVE("
    "CIRCULARSTRING(-2 0,0 2,2 0),(2 0,-2 0)))", -1);
  GSERIALIZED *hd2 = geom_in("CURVEPOLYGON(COMPOUNDCURVE("
    "CIRCULARSTRING(2 0,0 -2,-2 0),(-2 0,2 0)))", -1);
  assert(hd1 != NULL); assert(hd2 != NULL);
  meos_errno_reset();
  GSERIALIZED *hdi = geom_intersection2d(hd1, hd2);
  assert(hdi != NULL);
  char *hdw = geo_as_text(hdi, 6, &size_out);
  printf("two half discs sharing their diameter answer: %s\n", hdw);
  assert(strcmp(hdw, "LINESTRING(2 0,-2 0)") == 0);
  meos_free(hdw); meos_free(hdi); meos_free(hd1); meos_free(hd2);
  meos_errno_reset();
  /* AND THE STRETCH KEEPS THE CIRCLE IT IS AN ARC OF. The disc and the lune
   * outside it share the upper semicircle and their interiors lie apart, so
   * the meeting is that arc; read as chords it comes back a chain of segments
   * along it, and read on the circle it comes back the arc itself */
  GSERIALIZED *sa1 = geom_in("CURVEPOLYGON(CIRCULARSTRING(-2 0,0 2,2 0,0 -2,"
    "-2 0))", -1);
  GSERIALIZED *sa2 = geom_in("CURVEPOLYGON(COMPOUNDCURVE("
    "CIRCULARSTRING(-2 0,0 2,2 0),CIRCULARSTRING(2 0,0 3,-2 0)))", -1);
  assert(sa1 != NULL); assert(sa2 != NULL);
  meos_errno_reset();
  GSERIALIZED *sai = geom_intersection2d(sa1, sa2);
  assert(sai != NULL);
  char *saw = geo_as_text(sai, 6, &size_out);
  printf("a disc and a lune sharing an arc answer: %s\n", saw);
  assert(strstr(saw, "CIRCULARSTRING") != NULL);
  assert(strstr(saw, "(-2 0,") != NULL);
  meos_free(saw); meos_free(sai); meos_free(sa1); meos_free(sa2);
  meos_errno_reset();
  /* A BOUNDARY THE TWO SHARE IS PLACED, NOT DECLINED. Every piece of the
   * stretch they share lies on both boundaries, so which side each interior
   * occupies is what decides it: on the SAME side the two overlap and a union
   * and an intersection are bounded by it, on OPPOSITE sides they merely meet
   * and a difference is. A disc against itself shares the whole of its
   * boundary, and keeps its own circle rather than the chords the route below
   * would put there */
  const char *cw_a[] = {
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    "POLYGON((0 0,2 0,2 2,0 2,0 0))",
    "POLYGON((0 0,2 0,2 2,0 2,0 0))",
  };
  const char *cw_b[] = {
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    "POLYGON((2 0,4 0,4 2,2 2,2 0))",
    "POLYGON((2 0,4 0,4 2,2 2,2 0))",
  };
  const int cw_op[] = { 0, 0, 1 };
  const char *cw_exp[] = {
    /* the disc, on its own circle */
    "CURVEPOLYGON(COMPOUNDCURVE(CIRCULARSTRING(0 2,2 0,4 2),"
      "CIRCULARSTRING(4 2,2 4,0 2)))",
    /* two squares meeting along an edge share the edge they meet along ... */
    "LINESTRING(2 0,2 2)",
    /* ... and neither takes any area from the other */
    "POLYGON((0 0,2 0,2 2,0 2,0 0))",
  };
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *ca = geom_in(cw_a[i], -1);
    GSERIALIZED *cb = geom_in(cw_b[i], -1);
    assert(ca != NULL); assert(cb != NULL);
    meos_errno_reset();
    GSERIALIZED *cr = cw_op[i] ? geom_difference2d(ca, cb) :
      geom_intersection2d(ca, cb);
    assert(cr != NULL);
    char *cwt = geo_as_text(cr, 6, &size_out);
    printf("a shared boundary %d: %.58s\n", i, cwt);
    assert(strcmp(cwt, cw_exp[i]) == 0);
    meos_free(cwt); meos_free(cr); meos_free(ca); meos_free(cb);
    meos_errno_reset();
  }
  /* AND A PAIR OF PLAIN POLYGONS IS ASKED THE SAME QUESTION THROUGH ANOTHER
   * ENGINE, so the two spellings of one region have to answer alike. Where
   * they share no area the region answer is empty and what they meet along is
   * read off the first one's boundary: a whole edge, a part of one, or the
   * single point two corners meet at. The rows after them are the ones this
   * must leave alone -- a pair that meets in nothing, a pair one contains,
   * and a pair sharing area, which never reach the question at all */
  const char *pm_a[] = {
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "MULTIPOLYGON(((0 0,4 0,4 4,0 4,0 0)),((0 6,4 6,4 9,0 9,0 6)))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "POLYGON((0 0,4 0,0 4,0 0))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
  };
  const char *pm_b[] = {
    "POLYGON((4 0,8 0,8 4,4 4,4 0))",
    "POLYGON((4 1,8 1,8 3,4 3,4 1))",
    "POLYGON((4 4,8 4,8 8,4 8,4 4))",
    "POLYGON((4 0,8 0,8 4,4 4,4 0))",
    "POLYGON((20 20,24 20,24 24,20 24,20 20))",
    "POLYGON((3 3,7 3,7 7,3 7,3 3))",
    "POLYGON((1 1,3 1,3 3,1 3,1 1))",
    "POLYGON((2 0,6 0,6 4,2 4,2 0))",
  };
  const char *pm_exp[] = {
    /* the whole edge the two squares share */
    "LINESTRING(4 0,4 4)",
    /* the part of that edge the shorter one reaches */
    "LINESTRING(4 1,4 3)",
    /* two corners meeting is one point, and a point is what it answers */
    "POINT(4 4)",
    /* the part a multipolygon shares is its own member's edge */
    "LINESTRING(4 0,4 4)",
    /* apart, so there is nothing to meet along */
    "POLYGON EMPTY",
    /* boxes that meet over shapes that do not is still nothing */
    "POLYGON EMPTY",
    /* one region inside another shares that region, which has area */
    "POLYGON((1 1,3 1,3 3,1 3,1 1))",
    /* and two overlapping squares share the region they overlap in */
    "POLYGON((2 0,4 0,4 4,2 4,2 0))",
  };
  for (int i = 0; i < 8; i++)
  {
    GSERIALIZED *pa = geom_in(pm_a[i], -1);
    GSERIALIZED *pb = geom_in(pm_b[i], -1);
    assert(pa != NULL); assert(pb != NULL);
    meos_errno_reset();
    GSERIALIZED *pr2 = geom_intersection2d(pa, pb);
    assert(pr2 != NULL);
    char *pmt = geo_as_text(pr2, 6, &size_out);
    printf("two polygons meeting %d: %.52s\n", i, pmt);
    assert(strcmp(pmt, pm_exp[i]) == 0);
    meos_free(pmt); meos_free(pr2); meos_free(pa); meos_free(pb);
    meos_errno_reset();
  }
  /* WHERE THE ANSWER LEAVES TWO REGIONS TOUCHING AT ONE POINT, four piece-ends
   * meet on that node and the walk takes the nearest piece round rather than
   * the first it finds: the two regions close as two rings, where the first it
   * finds closes one ring that visits the node twice and is not simple */
  GSERIALIZED *pz_a = geom_in("POLYGON((0 0,4 0,4 4,0 4,0 0))", -1);
  GSERIALIZED *pz_b = geom_in("TRIANGLE((0 0,4 0,2 4,0 0))", -1);
  assert(pz_a != NULL); assert(pz_b != NULL);
  meos_errno_reset();
  GSERIALIZED *pz = geom_difference2d(pz_a, pz_b);
  assert(pz != NULL);
  char *pzw = geo_as_text(pz, 6, &size_out);
  printf("two regions touching at a point: %.46s\n", pzw);
  assert(strncmp(pzw, "MULTIPOLYGON", 12) == 0);
  assert(fabs(geom_area(pz) - 8.0) < 1e-12);
  meos_free(pzw); meos_free(pz); meos_free(pz_a); meos_free(pz_b);
  meos_errno_reset();

  /* THE SAME PINCH WITH THE OTHER OPERAND CURVED, which is what says the walk
   * reads the side from the answer rather than from the direction an operand
   * happens to be written in. The triangle's apex (2 4) sits EXACTLY on the
   * circle, so four piece-ends meet there again -- but the disc arrives as
   * arcs carrying their own sense while the square above arrives as segments,
   * and a walk taking each piece as written keeps the answer on one side for
   * one operand and on the other for the other.
   * The disc is partitioned by the triangle, so what the two overlays cover
   * between them is the disc, and each keeps its arcs.
   * THE IDENTITY IS ONLY APPROXIMATE HERE AND THE REASON IS THE MEASURE, not
   * the answer: geom_area() strokes each PART separately, and the chords it
   * lays across two half-arcs are not the chords it lays across the whole
   * circle, so the two sides differ by about 2.3e-05 where the subject itself
   * carries the arcs. Under an area that integrates the arcs the two sides are
   * 6.909180872 and 5.657189742, summing to 4*pi exactly. What discriminates
   * here is therefore the ARCS SURVIVING, which the fall-through cannot do;
   * the sum is a sanity bound on top of it */
  GSERIALIZED *cz_a = geom_in(
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))", -1);
  GSERIALIZED *cz_b = geom_in("TRIANGLE((0 0,4 0,2 4,0 0))", -1);
  assert(cz_a != NULL); assert(cz_b != NULL);
  meos_errno_reset();
  GSERIALIZED *cz_i = geom_intersection2d(cz_a, cz_b);
  GSERIALIZED *cz_k = geom_difference2d(cz_a, cz_b);
  assert(cz_i != NULL); assert(cz_k != NULL);
  assert(meos_errno() == 0);
  double cz_whole = geom_area(cz_a);
  double cz_parts = geom_area(cz_i) + geom_area(cz_k);
  printf("a curved pinch partitions its disc: %.9f against %.9f\n", cz_parts,
    cz_whole);
  assert(fabs(cz_parts - cz_whole) < 1e-4 * cz_whole);
  char *cz_w = geo_as_text(cz_k, 6, &size_out);
  printf("a curved pinch keeps: %.60s\n", cz_w);
  assert(strstr(cz_w, "CIRCULARSTRING") != NULL);
  meos_free(cz_w);
  meos_free(cz_i); meos_free(cz_k); meos_free(cz_a); meos_free(cz_b);
  meos_errno_reset();

  /* A REGION WHOLLY INSIDE ANOTHER LEAVES NOTHING BEHIND, and it leaves
   * nothing behind whether or not the two boundaries touch on the way: what
   * they share along the touch is of no area, and a difference of regions does
   * not answer one. The pairs below all touch -- a disc inscribed in a square
   * meets it at four points, and a geometry against itself shares the whole of
   * its boundary -- so each is a difference that keeps no piece of either
   * boundary and covers nothing */
  const char *ins_a[] = {
    "TRIANGLE((0 0,4 0,2 4,0 0))",
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    /* A multisurface is a region the route below declines to read at all, so
     * these two are answered where nothing answered them */
    "MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2)),"
      "((3 3,4 3,4 4,3 4,3 3)))",
    "MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2)),"
      "((3 3,4 3,4 4,3 4,3 3)))",
  };
  const char *ins_b[] = {
    "TRIANGLE((0 0,4 0,2 4,0 0))",
    "CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "POLYGON((0 0,4 0,4 4,0 4,0 0))",
    "MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING(0 2,2 4,4 2,2 0,0 2)),"
      "((3 3,4 3,4 4,3 4,3 3)))",
  };
  for (int i = 0; i < 5; i++)
  {
    GSERIALIZED *ia = geom_in(ins_a[i], -1);
    GSERIALIZED *ib = geom_in(ins_b[i], -1);
    assert(ia != NULL); assert(ib != NULL);
    meos_errno_reset();
    GSERIALIZED *ir = geom_difference2d(ia, ib);
    assert(ir != NULL);
    assert(meos_errno() == 0);
    char *iw = geo_as_text(ir, 6, &size_out);
    printf("a region inside another leaves: %s\n", iw);
    assert(strcmp(iw, "POLYGON EMPTY") == 0);
    meos_free(iw); meos_free(ir); meos_free(ia); meos_free(ib);
    meos_errno_reset();
  }

  /* EVERY MEMBER OF A DISSOLVED COLLECTION IS A TYPE ITS READERS ANSWER.
   * A triangle draws a region a polygon draws, but @c lwmsurface_linearize
   * answers a CURVEPOLYGON and a POLYGON and has no arm for anything else, so
   * a triangle left in the collection leaves its slot of that reader's output
   * array unset and the collection built from it reads whatever the
   * allocation held. The union of surfaces that do not merge into one is
   * where such a collection is built, so a pair that stays apart is the
   * shortest way to ask for it */
  const char *tri_a[] = {
    "TRIANGLE((0 0,1 0,0 1,0 0))",
    "TRIANGLE((0 0,1 0,0 1,0 0))",
    "POLYGON((0 0,1 0,1 1,0 1,0 0))",
  };
  const char *tri_b[] = {
    "TRIANGLE((5 5,6 5,5 6,5 5))",
    "POLYGON((5 5,6 5,6 6,5 6,5 5))",
    "POLYGON((5 5,6 5,6 6,5 6,5 5))",
  };
  const double tri_area[] = { 1.0, 1.5, 2.0 };
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *ta[2];
    ta[0] = geom_in(tri_a[i], -1);
    ta[1] = geom_in(tri_b[i], -1);
    assert(ta[0] != NULL); assert(ta[1] != NULL);
    meos_errno_reset();
    GSERIALIZED *tu = geom_array_union(ta, 2);
    assert(tu != NULL);
    char *tuw = geo_as_text(tu, 6, &size_out);
    printf("surfaces that stay apart dissolve to: %.46s\n", tuw);
    /* Both parts are there, and every member is a polygon */
    assert(fabs(geom_area(tu) - tri_area[i]) < 1e-12);
    assert(strstr(tuw, "TRIANGLE") == NULL);
    meos_free(tuw); meos_free(tu); meos_free(ta[0]); meos_free(ta[1]);
    meos_errno_reset();
  }

  /* A TIN AND A POLYHEDRAL SURFACE ARE COLLECTIONS OF FACES, so what they
   * draw is read the way their multi- siblings are. The faces of one SHARE
   * edges, and a shared edge bounds nothing -- it is interior to the region
   * the faces cover together -- so the parts are dissolved before the boundary
   * is walked. Reading them without that dissolve splits one region into the
   * faces it happens to be written as */
  const char *fc_a[] = {
    "TIN(((0 0,4 0,4 4,0 0)),((0 0,4 4,0 4,0 0)))",
    "TIN(((0 0,4 0,4 4,0 0)),((0 0,4 4,0 4,0 0)))",
    /* A polyhedral surface is a region the existing route refuses to read */
    "POLYHEDRALSURFACE(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))",
  };
  const char *fc_b[] = {
    "POLYGON((1 1,3 1,3 3,1 3,1 1))",
    "POLYGON((2 2,6 2,6 6,2 6,2 2))",
    "POLYGON((1 0,3 0,3 2,1 2,1 0))",
  };
  const double fc_area[] = { 4.0, 4.0, 4.0 };
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *fa = geom_in(fc_a[i], -1);
    GSERIALIZED *fb = geom_in(fc_b[i], -1);
    assert(fa != NULL); assert(fb != NULL);
    meos_errno_reset();
    GSERIALIZED *fr = geom_intersection2d(fa, fb);
    assert(fr != NULL);
    assert(meos_errno() == 0);
    char *fw = geo_as_text(fr, 6, &size_out);
    printf("a geometry of faces meets a region: %.44s\n", fw);
    assert(fabs(geom_area(fr) - fc_area[i]) < 1e-12);
    /* ONE region, not the faces it is written as */
    assert(strncmp(fw, "MULTI", 5) != 0);
    meos_free(fw); meos_free(fr); meos_free(fa); meos_free(fb);
    meos_errno_reset();
  }

  /* ONE REGION, TWO SPELLINGS, AND THEY MUST AGREE. A pair of POLYGONs and
   * the same region spelled TRIANGLE reach the native overlay. Neither
   * carries an arc, so the two answer the same polygon and the areas are
   * exact */
  const char *sp_tri = "TRIANGLE((0 0,4 0,2 4,0 0))";
  const char *sp_pol = "POLYGON((0 0,4 0,2 4,0 0))";
  const char *sp_cl  = "POLYGON((1 1,5 1,5 5,1 5,1 1))";
  for (int op = 0; op < 2; op++)
  {
    GSERIALIZED *ta = geom_in(sp_tri, -1);
    GSERIALIZED *pa2 = geom_in(sp_pol, -1);
    GSERIALIZED *cb2 = geom_in(sp_cl, -1);
    assert(ta != NULL); assert(pa2 != NULL); assert(cb2 != NULL);
    meos_errno_reset();
    GSERIALIZED *rn = op ? geom_difference2d(ta, cb2) :
      geom_intersection2d(ta, cb2);
    GSERIALIZED *rc = op ? geom_difference2d(pa2, cb2) :
      geom_intersection2d(pa2, cb2);
    assert(rn != NULL); assert(rc != NULL);
    double an = geom_area(rn), ac = geom_area(rc);
    printf("triangle and polygon spellings of one region, %s: %.12f %.12f\n",
      op ? "minus" : "meet", an, ac);
    assert(fabs(an - ac) < 1e-12);
    meos_free(rn); meos_free(rc); meos_free(ta); meos_free(pa2); meos_free(cb2);
    meos_errno_reset();
  }

  /* A clip enclosing no point is more apart from a line than a clip that
   * merely keeps away from it, so it shares nothing with the line and takes
   * nothing from it. The pair that keeps apart is the oracle the engine
   * already carries: it answers the empty geometry for what the two share and
   * the whole line for what the line keeps, and a clip drawing nothing gets
   * the same pair of answers for the same reason. Reading it as an absent
   * answer instead is what an errno of 0 beside a NULL says nobody meant */
  const char *ec_line = "LINESTRING(-1 2,9 2)";
  const char *ec_clips[] = { "POLYGON EMPTY", "MULTIPOLYGON EMPTY",
    "LINESTRING EMPTY", "MULTILINESTRING EMPTY" };
  for (int i = 0; i < 4; i++)
  {
    GSERIALIZED *ecl = geom_in(ec_line, -1);
    GSERIALIZED *ecc = geom_in(ec_clips[i], -1);
    assert(ecl != NULL); assert(ecc != NULL);
    meos_errno_reset();
    GSERIALIZED *ecshared = geom_intersection2d(ecl, ecc);
    GSERIALIZED *eckept = geom_difference2d(ecl, ecc);
    assert(ecshared != NULL); assert(eckept != NULL);
    assert(geo_is_empty(ecshared));
    assert(! geo_is_empty(eckept));
    assert(geom_length(eckept) > 0);
    printf("a line against %s: shares nothing, keeps a length of %.6f, "
      "errno %d\n", ec_clips[i], geom_length(eckept), meos_errno());
    assert(meos_errno() == 0);
    meos_free(ecshared); meos_free(eckept); meos_free(ecl); meos_free(ecc);
    meos_errno_reset();
  }

  /* The coordinates of a value are read in its reference system. One point
   * stated in two systems is two different geometries, and a distance between
   * boxes in two systems has no answer, so it reports the mixture */
  GSERIALIZED *sr1 = geom_in("SRID=4326;Point(1 1)", -1);
  GSERIALIZED *sr2 = geom_in("SRID=5676;Point(1 1)", -1);
  assert(sr1 != NULL); assert(sr2 != NULL);
  meos_errno_reset();
  assert(geo_eq(sr1, sr1));
  assert(! geo_eq(sr1, sr2));
  assert(meos_errno() == 0);
  printf("geo_eq on one point stated in two reference systems: false\n");
  meos_free(sr1); meos_free(sr2);

  STBox *sb1 = stbox_in("SRID=4326;STBOX X((0,0),(2,2))");
  STBox *sb2 = stbox_in("SRID=4326;STBOX X((5,5),(7,7))");
  STBox *sb3 = stbox_in("SRID=5676;STBOX X((5,5),(7,7))");
  STBox *sbt = stbox_in("STBOX T([2001-01-01, 2001-01-02])");
  assert(sb1 != NULL); assert(sb2 != NULL); assert(sb3 != NULL);
  assert(sbt != NULL);
  meos_errno_reset();
  double sbd = stbox_spatial_distance(sb1, sb2);
  assert(fabs(sbd * sbd - 18.0) < 1e-9);
  assert(meos_errno() == 0);
  assert(stbox_spatial_distance(sb1, sb3) == -1.0);
  printf("stbox_spatial_distance across two reference systems: errno %d\n",
    meos_errno());
  assert(meos_errno() != 0);
  meos_errno_reset();
  assert(stbox_spatial_distance(sb1, sbt) == -1.0);
  assert(meos_errno() != 0);
  meos_errno_reset();

  /* The extent of two boxes expands a copy of the first into the state, and
   * two boxes of different reference systems are refused */
  STBox *sbext = stbox_extent_transfn(NULL, sb1);
  sbext = stbox_extent_transfn(sbext, sb2);
  char *sbext_txt = stbox_out(sbext, 6, &size_out);
  printf("stbox_extent_transfn: %s\n", sbext_txt);
  assert(meos_errno() == 0);
  assert(stbox_extent_transfn(sbext, sb3) == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();
  meos_free(sbext); meos_free(sbext_txt);

  /* The text of a box writes no SRID, its EWKT writes it, as for every
   * spatial type, and each states its size */
  char *sb1_txt = stbox_as_text(sb1, 6, &size_out);
  assert(sb1_txt != NULL);
  assert(size_out == strlen(sb1_txt) + 1);
  char *sb1_ewkt = stbox_out(sb1, 6, &size_out);
  assert(sb1_ewkt != NULL);
  assert(size_out == strlen(sb1_ewkt) + 1);
  printf("stbox_as_text: %s, stbox_out: %s\n", sb1_txt, sb1_ewkt);
  assert(strcmp(sb1_txt, "STBOX X((0,0),(2,2))") == 0);
  assert(strcmp(sb1_ewkt, "SRID=4326;STBOX X((0,0),(2,2))") == 0);
  meos_free(sb1_txt); meos_free(sb1_ewkt);
  meos_free(sb1); meos_free(sb2); meos_free(sb3); meos_free(sbt);

  /* A reversed line is a new geometry: the line it reverses keeps its vertex
   * order */
  GSERIALIZED *fwd = geom_in("Linestring(1 1,2 2,3 5)", -1);
  assert(fwd != NULL);
  GSERIALIZED *rev = geo_reverse(fwd);
  assert(rev != NULL);
  char *fwd_txt = geo_as_text(fwd, 6, &size_out);
  char *rev_txt = geo_as_text(rev, 6, &size_out);
  printf("geo_reverse: %s, argument after the call %s\n", rev_txt, fwd_txt);
  assert(strcmp(rev_txt, "LINESTRING(3 5,2 2,1 1)") == 0);
  assert(strcmp(fwd_txt, "LINESTRING(1 1,2 2,3 5)") == 0);
  meos_free(fwd); meos_free(rev); meos_free(fwd_txt); meos_free(rev_txt);

  /* A line is densified in the plane and on the sphere, a point is returned
   * unchanged whatever the length, and a length that is not positive is
   * refused where a segment reads it */
  GSERIALIZED *sline = geom_in("Linestring(0 0,3 0)", -1);
  GSERIALIZED *sgline = geog_in("Linestring(4.35 50.85,2.35 48.85)", -1);
  GSERIALIZED *sgpoint = geog_in("Point(4.35 50.85)", -1);
  assert(sline && sgline && sgpoint);
  GSERIALIZED *seg = geo_segmentize(sline, 1);
  char *seg_txt = geo_as_text(seg, 6, &size_out);
  printf("geo_segmentize: %s\n", seg_txt);
  assert(strcmp(seg_txt, "LINESTRING(0 0,1 0,2 0,3 0)") == 0);
  meos_free(seg); meos_free(seg_txt);
  seg = geo_segmentize(sgline, 100000);
  seg_txt = geo_as_text(seg, 4, &size_out);
  printf("geo_segmentize: %s\n", seg_txt);
  assert(strcmp(seg_txt, "LINESTRING(4.35 50.85,3.8343 50.3533,3.3293 49.8543,"
    "2.8347 49.3532,2.35 48.85)") == 0);
  meos_free(seg); meos_free(seg_txt);
  seg = geo_segmentize(sgpoint, -1);
  assert(seg != NULL && meos_errno() == 0);
  meos_free(seg);
  assert(geo_segmentize(sline, 0) == NULL && meos_errno() != 0);
  meos_errno_reset();
  assert(geo_segmentize(sgline, 0) == NULL && meos_errno() != 0);
  meos_errno_reset();
  meos_free(sline); meos_free(sgline); meos_free(sgpoint);

  /* The affine family answers through its own functions, each the
   * transformation its SQL function names. A rotation by pi/2 leaves the
   * residue of cos(pi/2) in the coordinates, so every answer is read rounded
   * to 6 decimal digits */
  Temporal *trip = tgeompoint_in(
    "[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]");
  assert(trip != NULL);
  struct { const char *name; Temporal *res; const char *expected; } aff[] = {
    {"tgeo_translate", tgeo_translate(trip, 10, 20, 0),
     "[POINT(11 21)@2001-01-01 00:00:00+00, POINT(12 22)@2001-01-02 00:00:00+00]"},
    {"tgeo_rotate_z", tgeo_rotate_z(trip, M_PI_2),
     "[POINT(-1 1)@2001-01-01 00:00:00+00, POINT(-2 2)@2001-01-02 00:00:00+00]"},
    {"tgeo_rotate", tgeo_rotate(trip, M_PI_2, 1, 1),
     "[POINT(1 1)@2001-01-01 00:00:00+00, POINT(0 2)@2001-01-02 00:00:00+00]"},
    {"tgeo_rotate_x", tgeo_rotate_x(trip, M_PI_2),
     "[POINT Z (1 0 1)@2001-01-01 00:00:00+00, POINT Z (2 0 2)@2001-01-02 00:00:00+00]"},
    {"tgeo_rotate_y", tgeo_rotate_y(trip, M_PI_2),
     "[POINT Z (0 1 -1)@2001-01-01 00:00:00+00, POINT Z (0 2 -2)@2001-01-02 00:00:00+00]"},
    {"tgeo_scale", tgeo_scale(trip, 2, 3, 1),
     "[POINT(2 3)@2001-01-01 00:00:00+00, POINT(4 6)@2001-01-02 00:00:00+00]"},
    {"tgeo_transscale", tgeo_transscale(trip, 1, 1, 2, 3),
     "[POINT(4 6)@2001-01-01 00:00:00+00, POINT(6 9)@2001-01-02 00:00:00+00]"},
    {"tgeo_affine", tgeo_affine(trip, 1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 5, 0),
     "[POINT(6 6)@2001-01-01 00:00:00+00, POINT(7 7)@2001-01-02 00:00:00+00]"},
    {"tgeo_affine", tgeo_affine(trip, 1, 0, 0, 0, 0, -1, 0, 1, 0, 0, 0, 5),
     "[POINT Z (1 0 6)@2001-01-01 00:00:00+00, POINT Z (2 0 7)@2001-01-02 00:00:00+00]"},
  };
  for (size_t k = 0; k < sizeof(aff) / sizeof(aff[0]); k++)
  {
    assert(aff[k].res != NULL);
    Temporal *rounded = temporal_round(aff[k].res, 6);
    char *txt = tspatial_as_text(rounded, 6, &size_out);
    printf("%s: %s\n", aff[k].name, txt);
    assert(strcmp(txt, aff[k].expected) == 0);
    meos_free(txt); meos_free(rounded); meos_free(aff[k].res);
  }
  meos_free(trip);

  /* A geometry moved out of its plane by geo_affine becomes three-dimensional,
   * as the temporal value is */
  GSERIALIZED *affpt = geom_in("Point(1 1)", -1);
  assert(affpt != NULL);
  GSERIALIZED *affres = geo_affine(affpt, 1, 0, 0, 0, 0, -1, 0, 1, 0, 0, 0, 5);
  assert(affres != NULL);
  char *affres_txt = geo_as_text(affres, 6, &size_out);
  printf("geo_affine: %s\n", affres_txt);
  assert(strcmp(affres_txt, "POINT Z (1 0 6)") == 0);
  meos_free(affpt); meos_free(affres); meos_free(affres_txt);

  /* The affine family refuses a geodetic value: an affine map of longitude
   * and latitude is no transformation of the sphere */
  Temporal *gtrip = tgeogpoint_in(
    "[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]");
  assert(gtrip != NULL);
  meos_errno_reset();
  Temporal *gres = tgeo_translate(gtrip, 10, 20, 0);
  assert(gres == NULL && meos_errno() != 0);
  printf("tgeo_translate(tgeogpoint) is refused\n");
  meos_errno_reset();
  GSERIALIZED *ggeo = geog_in("Point(1 1)", -1);
  assert(ggeo != NULL);
  GSERIALIZED *gmoved = geo_translate(ggeo, 10, 20, 0);
  assert(gmoved == NULL && meos_errno() != 0);
  printf("geo_translate(geography) is refused\n");
  meos_free(ggeo); meos_free(gtrip);
  meos_errno_reset();

  /* geo_length measures a geometry as geom_length does and a geography as
   * geog_length does on the spheroid, which a sphere measures otherwise */
  GSERIALIZED *lgeom = geom_in("Linestring(0 0,3 4)", -1);
  GSERIALIZED *lgeog = geog_in("Linestring(0 0,0 1)", -1);
  assert(lgeom != NULL && lgeog != NULL);
  double glen = geo_length(lgeom, true), gglen = geo_length(lgeog, true);
  printf("geo_length: geometry %.17g, geography %.17g\n", glen, gglen);
  assert(glen == 5.0 && glen == geom_length(lgeom));
  assert(gglen == geog_length(lgeog, true));
  assert(gglen != geog_length(lgeog, false));
  meos_free(lgeom); meos_free(lgeog);

  /* A relationship is tested in 3D when both geometries have Z and in 2D
   * otherwise, as the temporal relationships decide it at every instant, and
   * so are a distance and a shortest line */
  GSERIALIZED *dz1 = geom_in("Point(0 0 0)", -1);
  GSERIALIZED *dz2 = geom_in("Point(0 1 5)", -1);
  GSERIALIZED *dz3 = geom_in("Point(0 0 5)", -1);
  GSERIALIZED *d2 = geom_in("Point(0 1)", -1);
  GSERIALIZED *d0 = geom_in("Point(0 0)", -1);
  assert(dz1 && dz2 && dz3 && d2 && d0);
  assert(! geom_dwithin(dz1, dz2, 1.2));
  assert(geom_dwithin(dz1, d2, 1.2) && geom_dwithin(d2, dz1, 1.2));

  /* A distance is compared with the exact one, whatever double that rounds to:
   * sqrt(13) lies above the double nearest it and sqrt(5) below, and a point
   * the least double from a segment, or nearer than half of it, which rounds
   * to 0, is apart from the segment at 0 */
  GSERIALIZED *e23 = geom_in("Point(2 3)", -1);
  GSERIALIZED *e12 = geom_in("Point(1 2)", -1);
  GSERIALIZED *eln = geom_in("Linestring(0 0,1 4.9406564584124654e-324)", -1);
  GSERIALIZED *eax = geom_in("Linestring(0 0,1 0)", -1);
  GSERIALIZED *ept = geom_in("Point(0.5 4.9406564584124654e-324)", -1);
  GSERIALIZED *esq = geom_in("Polygon((0 0,4 0,4 4,0 4,0 0))", -1);
  GSERIALIZED *ein = geom_in("Point(2 2)", -1);
  assert(e23 && e12 && eln && eax && ept && esq && ein);
  assert(! geom_dwithin(d0, e23, 3.605551275463989));
  assert(geom_dwithin(d0, e23, 3.6055512754639896));
  assert(geom_dwithin(d0, e12, 2.23606797749979));
  assert(! geom_dwithin(ept, eln, 0.0));
  assert(! geom_dwithin(ept, eax, 0.0));
  assert(geom_dwithin(esq, ein, 0.0) && geom_dwithin(ein, esq, 0.0));
  meos_free(e23); meos_free(e12); meos_free(eln); meos_free(eax); meos_free(ept); meos_free(esq);
  meos_free(ein);

  /* The same in 3D: the distance is an exact 3, or sqrt(13), and two skew
   * segments are nearest inside both, 3 apart, or apart by the least double
   * over the root of 5, which rounds to 0 */
  GSERIALIZED *f122 = geom_in("Point(1 2 2)", -1);
  GSERIALIZED *f230 = geom_in("Point(2 3 0)", -1);
  GSERIALIZED *fs1 = geom_in("Linestring(0 0 0,2 0 0)", -1);
  GSERIALIZED *fs2 = geom_in("Linestring(1 -1 3,1 1 3)", -1);
  GSERIALIZED *ft1 = geom_in("Linestring(-1 0 -2,1 0 2)", -1);
  GSERIALIZED *ft2 = geom_in(
    "Linestring(0 -1 4.9406564584124654e-324,0 1 4.9406564584124654e-324)", -1);
  assert(f122 && f230 && fs1 && fs2 && ft1 && ft2);
  assert(geom_dwithin3d(dz1, f122, 3.0));
  assert(! geom_dwithin3d(dz1, f122, 2.9999999999999996));
  assert(! geom_dwithin3d(dz1, f230, 3.605551275463989));
  assert(geom_dwithin3d(dz1, f230, 3.6055512754639896));
  assert(geom_dwithin3d(fs1, fs2, 3.0));
  assert(! geom_dwithin3d(fs1, fs2, 2.9999999999999996));
  assert(geom_distance3d(ft1, ft2) == 0.0);
  assert(! geom_dwithin3d(ft1, ft2, 0.0));
  assert(geom_dwithin3d(ft1, ft2, 4.9406564584124654e-324));
  /* A geometry with no Z is answered on the common dimensions */
  assert(geom_dwithin3d(dz1, d2, 1.2) && geom_dwithin3d(d2, dz1, 1.2));
  meos_free(f122); meos_free(f230); meos_free(fs1); meos_free(fs2); meos_free(ft1); meos_free(ft2);

  /* Faces lying in a plane: the origin is 1/sqrt(3) from the triangle on the
   * plane x + y + z = 1, its foot inside; a square lies 3 below a larger
   * triangle parallel to it; a point above a hole is sqrt(3.25) from its edge;
   * a segment crossing a triangle meets it */
  GSERIALIZED *go = geom_in("Point(0 0 0)", -1);
  GSERIALIZED *gdiag = geom_in("Triangle((1 0 0,0 1 0,0 0 1,1 0 0))", -1);
  GSERIALIZED *gsq = geom_in("Polygon((0 0 0,9 0 0,9 9 0,0 9 0,0 0 0))", -1);
  GSERIALIZED *groof = geom_in("Triangle((-1 -1 3,20 -1 3,-1 20 3,-1 -1 3))",
    -1);
  GSERIALIZED *gholed = geom_in("Polygon((0 0 0,9 0 0,9 9 0,0 9 0,0 0 0),"
    "(3 3 0,6 3 0,6 6 0,3 6 0,3 3 0))", -1);
  GSERIALIZED *gabove = geom_in("Point(4.5 4.5 1)", -1);
  GSERIALIZED *gtri = geom_in("Triangle((0 0 0,4 0 0,0 4 0,0 0 0))", -1);
  GSERIALIZED *gpierce = geom_in("Linestring(1 1 -5,1 1 5)", -1);
  assert(go && gdiag && gsq && groof && gholed && gabove && gtri && gpierce);
  assert(! geom_dwithin3d(go, gdiag, 0.5773502691896257));
  assert(geom_dwithin3d(go, gdiag, 0.5773502691896258));
  assert(geom_dwithin3d(gsq, groof, 3.0));
  assert(! geom_dwithin3d(gsq, groof, 2.9999999999999996));
  assert(! geom_dwithin3d(gabove, gholed, 1.8027756377319946));
  assert(geom_dwithin3d(gholed, gabove, 1.8027756377319948));
  assert(geom_dwithin3d(gpierce, gtri, 0.0));
  /* Their distances are the doubles nearest the exact ones: 1/sqrt(3), 3 at
   * every vertex of the square, sqrt(3.25) to the edge of the hole, and 0 */
  assert(geom_distance3d(go, gdiag) == 0.5773502691896257);
  assert(geom_distance3d(gsq, groof) == 3.0);
  assert(geom_distance3d(groof, gsq) == 3.0);
  assert(geom_distance3d(gabove, gholed) == 1.8027756377319946);
  assert(geom_distance3d(gpierce, gtri) == 0.0);
  /* A point 3 above a triangle, its foot inside; a segment crossing a square
   * of side 2e60 far from its edges */
  GSERIALIZED *gtop = geom_in("Point(1 1 3)", -1);
  GSERIALIZED *gbigsq = geom_in("Polygon((0 0 0,0 2e60 0,2e60 2e60 0,"
    "2e60 0 0,0 0 0))", -1);
  GSERIALIZED *gbigpierce = geom_in("Linestring(1e60 1e60 -1e60,"
    "1e60 1e60 4e60)", -1);
  assert(gtop && gbigsq && gbigpierce);
  assert(geom_distance3d(gtri, gtop) == 3.0);
  assert(geom_distance3d(gbigpierce, gbigsq) == 0.0);
  meos_free(go); meos_free(gdiag); meos_free(gsq); meos_free(groof); meos_free(gholed); meos_free(gabove);
  meos_free(gtri); meos_free(gpierce); meos_free(gtop); meos_free(gbigsq); meos_free(gbigpierce);

  /* An arc of radius 5 about the origin in the first quadrant. A point inside
   * the disk lies 5 - sqrt(2) from it, a segment on the far side 5 sqrt(2) - 5,
   * another arc 10 sqrt(2) - 10 and an arc about the same centre exactly 4 */
  GSERIALIZED *ac = geom_in("CircularString(5 0,3 4,0 5)", -1);
  GSERIALIZED *ap = geom_in("Point(1 1)", -1);
  GSERIALIZED *apn = geom_in("Point(3.0000000000000004 4)", -1);
  GSERIALIZED *apo = geom_in("Point(3 4)", -1);
  GSERIALIZED *as = geom_in("Linestring(0 10,10 0)", -1);
  GSERIALIZED *asc = geom_in("Linestring(0 0,10 10)", -1);
  GSERIALIZED *aa = geom_in("CircularString(5 10,7 6,10 5)", -1);
  GSERIALIZED *ai = geom_in("CircularString(1 0,0.6 0.8,0 1)", -1);
  GSERIALIZED *ax = geom_in("CircularString(0 0,4 3,0 6)", -1);
  GSERIALIZED *ad = geom_in("CurvePolygon(CircularString(1 0,-1 0,1 0))", -1);
  GSERIALIZED *ao = geom_in("Point(0 0)", -1);
  GSERIALIZED *aq = geom_in("Point(1.0000000000000002 0)", -1);
  GSERIALIZED *acc = geom_in("CompoundCurve(CircularString(5 0,3 4,0 5),(0 5,0 9))",
    -1);
  assert(ac && ap && apn && apo && as && asc && aa && ai && ax && ad && ao && aq &&
    acc);
  assert(! geom_dwithin2d(ap, ac, 3.5857864376269046));
  assert(geom_dwithin2d(ap, ac, 3.585786437626905));
  assert(geom_dwithin2d(acc, ap, 3.585786437626905));
  assert(geom_dwithin2d(apo, ac, 0.0));
  assert(! geom_dwithin2d(apn, ac, 0.0));
  assert(! geom_dwithin2d(as, ac, 2.071067811865475));
  assert(geom_dwithin2d(as, ac, 2.0710678118654755));
  assert(geom_dwithin2d(asc, ac, 0.0));
  assert(! geom_dwithin2d(ac, aa, 4.14213562373095));
  assert(geom_dwithin2d(ac, aa, 4.142135623730951));
  assert(! geom_dwithin2d(ac, ai, 3.9999999999999996));
  assert(geom_dwithin2d(ac, ai, 4.0));
  assert(geom_dwithin2d(ac, ax, 0.0));
  /* Inside a curved polygon, and the least double outside its circle */
  assert(geom_dwithin2d(ao, ad, 0.0));
  assert(! geom_dwithin2d(aq, ad, 0.0));
  assert(geom_dwithin2d(aq, ad, 2.220446049250313e-16));
  meos_free(ac); meos_free(ap); meos_free(apn); meos_free(apo); meos_free(as); meos_free(asc); meos_free(aa);
  meos_free(ai); meos_free(ax); meos_free(ad); meos_free(ao); meos_free(aq); meos_free(acc);
  /* A triangle, a TIN and a polyhedral surface: the foot on a hypotenuse is 9/5
   * from the point, which no double holds, and a hole and the face filling it */
  GSERIALIZED *sp = geom_in("Point(3 3)", -1);
  GSERIALIZED *st = geom_in("Triangle((0 0,4 0,0 3,0 0))", -1);
  GSERIALIZED *stz = geom_in("Triangle((0 0 5,4 0 5,0 3 5,0 0 5))", -1);
  GSERIALIZED *si = geom_in("Tin(((0 0,4 0,0 3,0 0)),((20 0,24 0,20 3,20 0)))", -1);
  GSERIALIZED *ss = geom_in("Polyhedralsurface(((0 0,4 0,0 3,0 0)))", -1);
  GSERIALIZED *sc = geom_in("GeometryCollection(Point(20 20),Triangle((0 0,4 0,0 3,0 0)))", -1);
  GSERIALIZED *sn = geom_in("Point(1 1)", -1);
  GSERIALIZED *sm = geom_in("Point(4.5 4.5)", -1);
  GSERIALIZED *sh = geom_in(
    "Polyhedralsurface(((0 0,9 0,9 9,0 9,0 0),(3 3,6 3,6 6,3 6,3 3)))", -1);
  GSERIALIZED *sf = geom_in(
    "Polyhedralsurface(((0 0,9 0,9 9,0 9,0 0),(3 3,6 3,6 6,3 6,3 3)),"
    "((3 3,6 3,6 6,3 6,3 3)))", -1);
  assert(! geom_dwithin2d(sp, st, 1.7999999999999998));
  assert(geom_dwithin2d(sp, st, 1.8));
  assert(! geom_dwithin2d(st, sp, 1.7999999999999998));
  assert(! geom_dwithin2d(sp, si, 1.7999999999999998));
  assert(geom_dwithin2d(sp, si, 1.8));
  assert(! geom_dwithin2d(sp, ss, 1.7999999999999998));
  assert(geom_dwithin2d(sp, ss, 1.8));
  assert(! geom_dwithin2d(sp, sc, 1.7999999999999998));
  assert(geom_dwithin2d(sp, sc, 1.8));
  assert(! geom_dwithin(sp, stz, 1.7999999999999998));
  assert(geom_dwithin(sp, stz, 1.8));
  assert(geom_dwithin2d(sn, st, 0.0));
  assert(geom_dwithin2d(sn, si, 0.0));
  assert(! geom_dwithin2d(sm, sh, 1.4999999999999998));
  assert(geom_dwithin2d(sm, sh, 1.5));
  assert(geom_dwithin2d(sm, sf, 0.0));
  meos_free(sp); meos_free(st); meos_free(stz); meos_free(si); meos_free(ss); meos_free(sc); meos_free(sn); meos_free(sm);
  meos_free(sh); meos_free(sf);

  assert(! geom_intersects(dz1, dz3) && geom_disjoint(dz1, dz3));
  assert(geom_intersects(dz1, d0) && ! geom_disjoint(dz3, d0));
  assert(geom_distance(dz1, dz2) == sqrt(26.0));
  GSERIALIZED *dline = geom_shortestline(dz1, dz2);
  char *dline_wkt = geo_as_text(dline, 6, &size_out);
  printf("shortest line in 3D: %s\n", dline_wkt);
  assert(strcmp(dline_wkt, "LINESTRING Z (0 0 0,0 1 5)") == 0);
  assert(meos_errno() == 0);
  assert(geom_distance(dz1, d2) == 1.0 && geom_distance(d2, dz1) == 1.0);
  /* A triangle, a TIN and a polyhedral surface are the polygons their faces
   * draw: the triangle on the axes is sqrt(2) from the square [3,5]^2, its
   * corner (3 3) facing the hypotenuse x + y = 4, as the polygon of its ring */
  GSERIALIZED *dsq = geom_in("Polygon((3 3,5 3,5 5,3 5,3 3))", -1);
  const char *dfaces[3] = {"Triangle((0 0,4 0,0 4,0 0))",
    "Tin(((0 0,4 0,0 4,0 0)))", "PolyhedralSurface(((0 0,4 0,0 4,0 0)))"};
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *dface = geom_in(dfaces[i], -1);
    assert(dface && dsq);
    assert(geom_distance(dface, dsq) == sqrt(2.0));
    assert(geom_distance(dsq, dface) == sqrt(2.0));
    meos_free(dface);
  }
  meos_free(dsq);
  /* A point facing a segment along an axis is at the difference of the other
   * coordinate, here 1 - 2^-54, a midpoint of two doubles rounded to the even
   * one, 1 */
  GSERIALIZED *dpt = geom_in("Point(5.551115123125783e-17 1)", -1);
  GSERIALIZED *dvert = geom_in("Linestring(1 0,1 2)", -1);
  assert(dpt && dvert);
  assert(geom_distance(dpt, dvert) == 1.0 &&
    geom_distance(dvert, dpt) == 1.0);
  meos_free(dpt); meos_free(dvert);
  /* A distance answers -1.0, a value no distance has, where its operands have
   * no distance, an empty geometry or values sharing no time, with no error,
   * and where it raises one, which meos_errno() tells apart */
  GSERIALIZED *dempty = geom_in("Point empty", -1);
  assert(geom_distance(dempty, d2) == -1.0 && meos_errno() == 0);
  STBox *dbox = stbox_in("STBOX X((1,1),(2,2))");
  assert(nad_stbox_geo(dbox, dempty, true) == -1.0 && meos_errno() == 0);
  meos_free(dbox);
  Temporal *tjan = tgeompoint_in("[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]");
  Temporal *tjun = tgeompoint_in("[Point(1 1)@2001-06-01, Point(2 2)@2001-06-02]");
  Temporal *t3857 = tgeompoint_in(
    "SRID=3857;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]");
  assert(nad_tgeo_tgeo(tjan, tjun, true) == -1.0 && meos_errno() == 0);
  assert(nad_tgeo_tgeo(tjan, t3857, true) == -1.0 && meos_errno() != 0);
  meos_errno_reset();
  assert(temporal_lcss_distance(tjan, tjan, -1.0, true) == -1.0 &&
    meos_errno() == 0);
  Temporal *tnum = tint_in("1@2001-01-01");
  assert(temporal_lcss_distance(tjan, tnum, 1.0, true) == -1.0 &&
    meos_errno() != 0);
  meos_errno_reset();
  meos_free(tnum);
  printf("a distance with no answer: -1.0 with no error, a distance raising "
    "an error: -1.0 with an error\n");
  meos_free(dempty); meos_free(tjan); meos_free(tjun); meos_free(t3857);
  GSERIALIZED *dmix = geom_shortestline(dz1, d2);
  assert(dmix && ! FLAGS_GET_Z(dmix->gflags) && meos_errno() == 0);
  meos_free(dmix);
  meos_free(dline_wkt); meos_free(dline);
  meos_free(dz1); meos_free(dz2); meos_free(dz3); meos_free(d2); meos_free(d0);

  /* Values in two reference systems are not comparable: every similarity
   * distance raises the error that a nearest approach distance raises, the same
   * coordinates in one reference system answering with no error */
  meos_errno_reset();
  Temporal *s4326 = tgeompoint_in(
    "SRID=4326;[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]");
  Temporal *s3857 = tgeompoint_in(
    "SRID=3857;[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]");
  int spath;
  temporal_frechet_distance(s4326, s4326, true);
  temporal_dyn_time_warp_distance(s4326, s4326, true);
  temporal_hausdorff_distance(s4326, s4326, true);
  temporal_average_hausdorff_distance(s4326, s4326, true);
  temporal_lcss_distance(s4326, s4326, 1.0, true);
  assert(meos_errno() == 0);
  temporal_frechet_distance(s4326, s3857, true);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  temporal_dyn_time_warp_distance(s4326, s3857, true);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  temporal_hausdorff_distance(s4326, s3857, true);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  temporal_average_hausdorff_distance(s4326, s3857, true);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  temporal_lcss_distance(s4326, s3857, 1.0, true);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  assert(temporal_frechet_distance_path(s4326, s3857, true, &spath) == NULL &&
    meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  assert(temporal_dyn_time_warp_path(s4326, s3857, true, &spath) == NULL &&
    meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  printf("a similarity distance over two SRIDs raises an error\n");
  meos_free(s4326); meos_free(s3857);

  /* A value with no Z has any Z, so the distance is the 2D one whatever the
   * order of the operands, and no Z is read from a 2D point */
  GSERIALIZED *mp2 = geom_in("Point(0 0)", -1);
  GSERIALIZED *mp2b = geom_in("Point(3 4)", -1);
  GSERIALIZED *mp3 = geom_in("Point(3 4 12)", -1);
  assert(geom_distance3d(mp2, mp2b) == 5.0);
  assert(geom_distance3d(mp2, mp3) == 5.0);
  assert(geom_distance3d(mp3, mp2) == 5.0);
  meos_free(mp2); meos_free(mp2b); meos_free(mp3);
  Temporal *mt2 = tgeompoint_in("[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]");
  Temporal *mt3 = tgeompoint_in(
    "[Point(3 4 12)@2001-01-01, Point(3 4 12)@2001-01-02]");
  assert(temporal_hausdorff_distance(mt2, mt3, true) == 5.0);
  assert(temporal_hausdorff_distance(mt3, mt2, true) == 5.0);
  assert(temporal_average_hausdorff_distance(mt2, mt3, true) == 5.0);
  assert(temporal_average_hausdorff_distance(mt3, mt2, true) == 5.0);
  assert(temporal_frechet_distance(mt2, mt3, true) == 5.0);
  assert(temporal_frechet_distance(mt3, mt2, true) == 5.0);
  assert(temporal_dyn_time_warp_distance(mt2, mt3, true) == 10.0);
  assert(temporal_dyn_time_warp_distance(mt3, mt2, true) == 10.0);
  assert(temporal_lcss_distance(mt2, mt3, 6.0, true) == 2.0);
  assert(temporal_lcss_distance(mt3, mt2, 6.0, true) == 2.0);
  printf("a distance over 2D and 3D operands is the 2D one in either order\n");
  meos_free(mt2); meos_free(mt3);

  /* Operands of different dimensions read the dimensions both have: the answer
   * is the one over the operand with no Z, in either order, with no error, and
   * two operands with Z are read in 3D */
  GSERIALIZED *r2 = geom_in("Point(1 1)", -1);
  GSERIALIZED *r3 = geom_in("Point(1 1 9)", -1);
  Temporal *c2 = tgeompoint_in("[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]");
  Temporal *c3 = tgeompoint_in(
    "[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]");
  Temporal *p2 = tgeompoint_in("[Point(0 1)@2001-01-01, Point(2 1)@2001-01-03]");
  Temporal *p3 = tgeompoint_in(
    "[Point(0 1 9)@2001-01-01, Point(2 1 9)@2001-01-03]");
  STBox *b2 = stbox_in("STBOX X((5,0),(6,1))");
  STBox *b3 = stbox_in("STBOX Z((5,0,100),(6,1,200))");
  assert(nad_tgeo_tgeo(c3, p3, true) == sqrt(5.0));
  assert(nad_tgeo_tgeo(c2, p3, true) == 1.0);
  assert(nad_tgeo_tgeo(p3, c2, true) == 1.0);
  assert(nad_tgeo_geo(c3, r2, true) == 1.0);
  assert(nad_tgeo_geo(c2, r3, true) == 1.0);
  Temporal *wd2 = tdistance_tgeo_tgeo(c2, p2, true);
  Temporal *wd1 = tdistance_tgeo_tgeo(c3, p2, true);
  Temporal *wdb = tdistance_tgeo_tgeo(p2, c3, true);
  assert(wd1 && wdb && temporal_eq(wd1, wd2) == 1 && temporal_eq(wdb, wd2) == 1);
  meos_free(wd1); meos_free(wd2); meos_free(wdb);
  Temporal *wg2 = tdistance_tgeo_geo(c2, r2, true);
  Temporal *wg1 = tdistance_tgeo_geo(c3, r2, true);
  Temporal *wgb = tdistance_tgeo_geo(c2, r3, true);
  assert(wg1 && wgb && temporal_eq(wg1, wg2) == 1 && temporal_eq(wgb, wg2) == 1);
  meos_free(wg1); meos_free(wg2); meos_free(wgb);
  /* The nearest approach instant is one of the value given, with its Z */
  TInstant *ni2 = nai_tgeo_geo(c2, r2, true);
  TInstant *ni3 = nai_tgeo_geo(c3, r2, true);
  TInstant *nig = nai_tgeo_geo(c2, r3, true);
  assert(ni3 && ni3->t == ni2->t && MEOS_FLAGS_GET_Z(ni3->flags));
  assert(nig && nig->t == ni2->t && ! MEOS_FLAGS_GET_Z(nig->flags));
  meos_free(ni2); meos_free(ni3); meos_free(nig);
  TInstant *nit = nai_tgeo_tgeo(c3, p2, true);
  assert(nit && MEOS_FLAGS_GET_Z(nit->flags));
  meos_free(nit);
  /* A shortest line of operands of different dimensions has no Z */
  GSERIALIZED *sl1 = shortestline_tgeo_tgeo(c3, p2, true);
  GSERIALIZED *sl2 = shortestline_tgeo_geo(c3, r2, true);
  GSERIALIZED *sl3 = shortestline_tgeo_geo(c2, r3, true);
  assert(sl1 && sl2 && sl3 && ! FLAGS_GET_Z(sl1->gflags) &&
    ! FLAGS_GET_Z(sl2->gflags) && ! FLAGS_GET_Z(sl3->gflags));
  meos_free(sl1); meos_free(sl2); meos_free(sl3);
  /* The shortest line of geographies is a geography, whose length is the
   * distance between them */
  GSERIALIZED *glp1 = geog_in("Point(1 1)", -1);
  GSERIALIZED *glp2 = geog_in("Point(1 0)", -1);
  Temporal *gltp = tgeogpoint_in("[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]");
  GSERIALIZED *glline1 = geog_shortestline(glp1, glp2, true);
  GSERIALIZED *glline2 = shortestline_tgeo_geo(gltp, glp2, true);
  assert(glline1 && glline2 && FLAGS_GET_GEODETIC(glline1->gflags) &&
    FLAGS_GET_GEODETIC(glline2->gflags));
  double gldist = geog_distance(glp1, glp2, true);
  assert(fabs(geog_length(glline1, true) - gldist) < 1e-6 &&
    fabs(geog_length(glline2, true) - gldist) < 1e-6);
  meos_free(glp1); meos_free(glp2); meos_free(gltp);
  meos_free(glline1); meos_free(glline2);
  /* The boxes, whose Z a box of no Z does not read */
  assert(nad_stbox_stbox(b2, b3, true) == 0.0);
  assert(nad_stbox_stbox(b3, b2, true) == 0.0);
  assert(nad_tgeo_stbox(c3, b2, true) == 3.0);
  assert(nad_tgeo_stbox(c2, b3, true) == 3.0);
  assert(nad_stbox_geo(b3, r2, true) == 4.0);
  assert(nad_stbox_geo(b2, r3, true) == 4.0);
  /* The time distance of a timestamptz span or span set and a box is the one
   * to the time span of the box, and a box without time has none */
  Span *ts = tstzspan_in("[2001-01-05, 2001-01-06]");
  SpanSet *tss = tstzspanset_in("{[2001-01-05, 2001-01-06], [2001-01-08, 2001-01-09]}");
  STBox *bt = stbox_in("STBOX XT(((1,1),(2,2)),[2001-01-01, 2001-01-03])");
  Span *bp = stbox_to_tstzspan(bt);
  Interval *di1 = distance_tstzspan_stbox(ts, bt);
  Interval *di2 = distance_tstzspanset_stbox(tss, bt);
  Interval *di0 = distance_tstzspan_tstzspan(ts, bp);
  assert(di1 && di2 && di0 && memcmp(di1, di0, sizeof(Interval)) == 0 &&
    memcmp(di2, di0, sizeof(Interval)) == 0 &&
    (di0->time != 0 || di0->day != 0));
  meos_free(di1); meos_free(di2); meos_free(di0); meos_free(bp); meos_free(bt);
  STBox *bx = stbox_in("STBOX X((1,1),(2,2))");
  meos_errno_reset();
  assert(distance_tstzspan_stbox(ts, bx) == NULL && meos_errno() != 0);
  meos_errno_reset();
  assert(distance_tstzspanset_stbox(tss, bx) == NULL && meos_errno() != 0);
  meos_errno_reset();
  meos_free(bx); meos_free(ts); meos_free(tss);
  /* The geometries, and the greatest distance */
  GSERIALIZED *o2 = geom_in("Point(0 0)", -1);
  assert(geom_max_distance(r3, o2) == sqrt(2.0));
  assert(geom_max_distance(o2, r3) == sqrt(2.0));
  meos_free(o2);
  /* A relationship between two temporal values */
  assert(eintersects_tgeo_tgeo(c3, c2) == 1);
  assert(eintersects_tgeo_tgeo(c2, c3) == 1);
  assert(eintersects_tgeo_tgeo(c3, p2) == 0);
  assert(edisjoint_tgeo_tgeo(c3, p2) == 1);
  assert(edisjoint_tgeo_tgeo(p2, c3) == 1);
  Temporal *ti2 = tintersects_tgeo_tgeo(c2, c2);
  Temporal *ti1 = tintersects_tgeo_tgeo(c3, c2);
  Temporal *tib = tintersects_tgeo_tgeo(c2, c3);
  assert(ti1 && tib && temporal_eq(ti1, ti2) == 1 && temporal_eq(tib, ti2) == 1);
  meos_free(ti1); meos_free(ti2); meos_free(tib);
  /* Two arrays, each of one dimension */
  const Temporal *arr3[] = { c3 };
  const Temporal *arr2[] = { p2 };
  assert(mindistance_tgeoarr_tgeoarr(arr3, 1, arr2, 1, true) == 1.0);
  assert(mindistance_tgeoarr_tgeoarr(arr2, 1, arr3, 1, true) == 1.0);
  /* A temporal geometry, and a temporal geography */
  Temporal *wg3 = tgeometry_in("Point(0 0 1)@2001-01-01");
  assert(wg3 && nad_tgeo_geo(wg3, r2, true) == sqrt(2.0));
  meos_free(wg3);
  Temporal *ga2 = tgeogpoint_in("Point(1 1)@2001-01-01");
  Temporal *ga3 = tgeogpoint_in("Point(1 1 500)@2001-01-01");
  assert(ga2 && ga3 && nad_tgeo_tgeo(ga3, ga2, true) == 0.0);
  assert(nad_tgeo_tgeo(ga2, ga3, true) == 0.0);
  meos_free(ga2); meos_free(ga3);
  assert(meos_errno() == 0);
  /* The rule reads dimensions, never reference systems */
  Temporal *z3857 = tgeompoint_in(
    "SRID=3857;[Point(0 1)@2001-01-01, Point(2 1)@2001-01-03]");
  assert(nad_tgeo_tgeo(c3, z3857, true) == -1.0 && meos_errno() != 0);
  meos_errno_reset();
  meos_free(z3857);
  printf("operands of different dimensions read the dimensions both have\n");
  meos_free(r2); meos_free(r3); meos_free(c2); meos_free(c3); meos_free(p2); meos_free(p3); meos_free(b2); meos_free(b3);

  /* A temporal geo with no Z and with a Z: the type, the interpolation and the
   * box follow, a Z the value has stays, and force3D chooses the dimensions a
   * relationship reads */
  Temporal *f2 = tgeompoint_in("[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]");
  Temporal *f3 = tgeompoint_in(
    "[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]");
  Temporal *fflat = tgeo_force2d(f3);
  assert(fflat && ! MEOS_FLAGS_GET_Z(fflat->flags) && temporal_eq(fflat, f2) == 1);
  STBox *fbox = tspatial_to_stbox(fflat);
  assert(! MEOS_FLAGS_GET_Z(fbox->flags));
  meos_free(fbox);
  Temporal *flift = tgeo_force3d(f2, 50.0);
  assert(flift && MEOS_FLAGS_GET_Z(flift->flags));
  fbox = tspatial_to_stbox(flift);
  assert(MEOS_FLAGS_GET_Z(fbox->flags) && fbox->zmin == 50.0 && fbox->zmax == 50.0);
  meos_free(fbox);
  Temporal *fkept = tgeo_force3d(f3, 50.0);
  assert(fkept && temporal_eq(fkept, f3) == 1);
  /* Dropping Z leaves an instant that a linear motion in 2D does not need */
  Temporal *fbend = tgeompoint_in("[Point(0 0 0)@2001-01-01, "
    "Point(1 1 50)@2001-01-02, Point(2 2 0)@2001-01-03]");
  Temporal *fnorm = tgeo_force2d(fbend);
  assert(temporal_num_instants(fnorm) == 2);
  /* The planar and the geodetic value keep their type */
  Temporal *fg3 = tgeogpoint_in(
    "[Point(0 0 100)@2001-01-01, Point(1 1 200)@2001-01-02]");
  Temporal *fg2 = tgeo_force2d(fg3);
  assert(fg2 && fg2->temptype == T_TGEOGPOINT && ! MEOS_FLAGS_GET_Z(fg2->flags) &&
    MEOS_FLAGS_GET_GEODETIC(fg2->flags));
  Temporal *fg3b = tgeo_force3d(fg2, 1.0);
  assert(fg3b && fg3b->temptype == T_TGEOGPOINT && MEOS_FLAGS_GET_Z(fg3b->flags) &&
    MEOS_FLAGS_GET_GEODETIC(fg3b->flags));
  /* The public functions validate their arguments */
  assert(tgeo_force2d(NULL) == NULL && meos_errno() != 0);
  meos_errno_reset();
  assert(tgeo_force3d(NULL, 0.0) == NULL && meos_errno() != 0);
  meos_errno_reset();
  assert(tgeo_force3d(f2, INFINITY) == NULL && meos_errno() != 0);
  meos_errno_reset();
  assert(tgeo_force3d(f2, NAN) == NULL && meos_errno() != 0);
  meos_errno_reset();
  Temporal *ffloat = tfloat_in("1@2001-01-01");
  assert(tgeo_force2d(ffloat) == NULL && meos_errno() != 0);
  meos_errno_reset();
  assert(tgeo_force3d(ffloat, 0.0) == NULL && meos_errno() != 0);
  meos_errno_reset();
  printf("force2D and force3D keep the type, the interpolation and the box: OK\n");
  meos_free(f2); meos_free(f3); meos_free(fflat); meos_free(flift); meos_free(fkept); meos_free(fbend);
  meos_free(fnorm); meos_free(fg3); meos_free(fg2); meos_free(fg3b); meos_free(ffloat);

  /* A temporal point contains and covers a geometry that is one point, in
   * every spelling of it, where and when it is at that point, and no other
   * geometry. A line whose vertices coincide is one point and a polygon whose
   * vertices coincide is not, as GEOS answers ST_Contains of a point */
  Temporal *opseq = tgeompoint_in(
    "[Point(0 0)@2001-01-01, Point(2 2)@2001-01-03]");
  GSERIALIZED *oppt = geom_in("Point(1 1)", -1);
  Temporal *opref = tintersects_tgeo_geo(opseq, oppt);
  const char *oneps[] = {"MultiPoint((1 1),(1 1))", "MultiPoint(EMPTY,(1 1))",
    "MultiPoint((1 1),EMPTY)", "GeometryCollection(Point(1 1))",
    "GeometryCollection(Point empty,Point(1 1))",
    "GeometryCollection(Linestring empty,Point(1 1))",
    "GeometryCollection(GeometryCollection(Point(1 1)),MultiPoint(EMPTY,(1 1)))",
    "Linestring(1 1,1 1)", "MultiLinestring((1 1,1 1),EMPTY)",
    "GeometryCollection(Linestring(1 1,1 1),Point(1 1))"};
  for (size_t i = 0; i < sizeof(oneps) / sizeof(oneps[0]); i++)
  {
    GSERIALIZED *op = geom_in(oneps[i], -1);
    assert(econtains_tgeo_geo(opseq, op) == 1 && meos_errno() == 0);
    assert(acontains_tgeo_geo(opseq, op) == 0 && meos_errno() == 0);
    assert(ecovers_tgeo_geo(opseq, op) == 1 && meos_errno() == 0);
    Temporal *opc = tcontains_tgeo_geo(opseq, op);
    Temporal *opv = tcovers_tgeo_geo(opseq, op);
    assert(opc && temporal_eq(opc, opref) == 1);
    assert(opv && temporal_eq(opv, opref) == 1);
    meos_free(opc); meos_free(opv); meos_free(op);
  }
  const char *notoneps[] = {"MultiPoint(EMPTY,(1 1),(2 2))",
    "GeometryCollection(Point(1 1),Linestring(0 0,1 1))",
    "Polygon((1 1,1 1,1 1,1 1))",
    "GeometryCollection(Polygon((1 1,1 1,1 1,1 1)),Point(1 1))"};
  for (size_t i = 0; i < sizeof(notoneps) / sizeof(notoneps[0]); i++)
  {
    GSERIALIZED *op = geom_in(notoneps[i], -1);
    assert(econtains_tgeo_geo(opseq, op) == 0 && meos_errno() == 0);
    assert(ecovers_tgeo_geo(opseq, op) == 0 && meos_errno() == 0);
    Temporal *opc = tcontains_tgeo_geo(opseq, op);
    Temporal *opv = tcovers_tgeo_geo(opseq, op);
    assert(opc && ever_eq_tbool_bool(opc, true) == 0);
    assert(opv && ever_eq_tbool_bool(opv, true) == 0);
    meos_free(opc); meos_free(opv); meos_free(op);
  }
  printf("a temporal point contains a geometry that is one point: OK\n");
  meos_free(opseq); meos_free(oppt); meos_free(opref);

  /* Finalize MEOS */
  meos_finalize();

  return 0;
}
