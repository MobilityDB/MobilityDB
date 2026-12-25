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
 * @brief Test that a geography polygon ever, always and temporally covers a
 * temporal geography point exactly on the degrees
 * @details The square with corners (0 0), (10 0), (10 10) and (0 10) has for
 * its top the great-circle arc from (10 10) to (0 10), which rises to about
 * 10.0374230459107 at longitude 5, and the square with a hole has the hole
 * (4 4, 6 4, 6 6, 4 6). The square covers a position inside it, on its
 * boundary, one ulp under the top of the arc and on the boundary of the
 * hole, and not one ulp above the top of the arc nor inside the hole. A
 * point moving from (5 5) to (20 5) is covered at its start and not at its
 * end, so ever but not always, its temporal covers starting true and ending
 * false; a point moving from (-5 5) to (15 5) crosses the square with no
 * instant inside it, so ever but not always; a point moving within the
 * square is covered always; a stepwise point at (5 5) that takes (20 5) at
 * its last instant is not covered at that instant.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tgeogpoint_covers_test tgeogpoint_covers_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

static int failures = 0;

/* The first and last values of a temporal Boolean, as text */
static const char *
ends(const Temporal *tc)
{
  if (! tc)
    return "NULL";
  bool f = tbool_start_value(tc), l = tbool_end_value(tc);
  return f ? (l ? "t..t" : "t..f") : (l ? "f..t" : "f..f");
}

/* Whether a polygon ever and always covers a temporal point, and the first
 * and last values of its temporal covers, against the expected ones */
static void
check(const char *poly, const char *point, int ever, int always,
  const char *temporal)
{
  GSERIALIZED *gs = geog_in(poly, -1);
  Temporal *temp = tgeogpoint_in(point);
  int e = ecovers_geo_tgeo(gs, temp), a = acovers_geo_tgeo(gs, temp);
  Temporal *tc = tcovers_geo_tgeo(gs, temp);
  bool ok = e == ever && a == always && strcmp(ends(tc), temporal) == 0;
  printf("%s: %s ever %d always %d temporal %s\n", ok ? "ok  " : "FAIL",
    point, e, a, ends(tc));
  if (! ok)
    failures++;
  meos_free(tc); meos_free(temp); meos_free(gs);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();
  const char *square = "SRID=4326;POLYGON((0 0,10 0,10 10,0 10,0 0))";
  const char *holed = "SRID=4326;POLYGON((0 0,10 0,10 10,0 10,0 0),"
    "(4 4,4 6,6 6,6 4,4 4))";
  check(square, "SRID=4326;Point(5 5)@2001-01-01", 1, 1, "t..t");
  check(square, "SRID=4326;Point(10 5)@2001-01-01", 1, 1, "t..t");
  check(square, "SRID=4326;Point(5 10.03742304591071)@2001-01-01", 1, 1,
    "t..t");
  check(square, "SRID=4326;Point(5 10.037423045910714)@2001-01-01", 0, 0,
    "f..f");
  check(holed, "SRID=4326;Point(4 5)@2001-01-01", 1, 1, "t..t");
  check(holed, "SRID=4326;Point(5 5)@2001-01-01", 0, 0, "f..f");
  check(square, "SRID=4326;[Point(5 5)@2001-01-01, Point(20 5)@2001-01-02]",
    1, 0, "t..f");
  check(square, "SRID=4326;[Point(-5 5)@2001-01-01, Point(15 5)@2001-01-02]",
    1, 0, "f..f");
  check(square, "SRID=4326;[Point(2 2)@2001-01-01, Point(8 8)@2001-01-02]",
    1, 1, "t..t");
  check(square,
    "SRID=4326;Interp=Step;[Point(5 5)@2001-01-01, Point(20 5)@2001-01-02]",
    1, 0, "t..f");
  /* Paths meeting the boundary only at an end, or running along an edge,
   * covered there as the boundary is */
  check(square, "SRID=4326;[Point(10 5)@2001-01-01, Point(20 5)@2001-01-02]",
    1, 0, "t..f");
  check(square, "SRID=4326;[Point(20 5)@2001-01-01, Point(10 5)@2001-01-02]",
    1, 0, "f..t");
  check(square, "SRID=4326;[Point(10 2)@2001-01-01, Point(10 8)@2001-01-02]",
    1, 1, "t..t");
  check(square, "SRID=4326;[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]",
    1, 0, "f..t");
  check("SRID=4326;POLYGON((41 0,49 0,49 1,41 1,41 0))",
    "SRID=4326;[Point(49 0.99992743954602847)@2001-01-01, "
    "Point(49 0.13413890956543151)@2001-01-02]", 1, 1, "t..t");
  /* A path crossing a square of a metre, every edge of which it cuts */
  check("SRID=4326;POLYGON((0 0,0.00001 0,0.00001 0.00001,0 0.00001,0 0))",
    "SRID=4326;[Point(-1 0.000005)@2001-01-01, Point(3 0.000005)@2001-01-02]",
    1, 0, "f..f");
  printf("tgeogpoint_covers_test: %d failure(s)\n", failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
