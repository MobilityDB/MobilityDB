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
 * @brief Test that a geography contains and touches a point or a multipoint
 * exactly on the degrees, as the DE-9IM states them
 * @details A geography contains a point set when none of its points lies
 * outside the geography and one lies inside it, and touches it when one of
 * its points lies on the boundary of the geography and none inside it. The
 * boundary of a polygon is its edges and vertices, those of its holes
 * included; that of a line its two ends, a closed line having none, and that
 * of a multiline the ends of an odd number of its lines; a point has none.
 * The square with a hole, with corners (0 0), (10 0), (10 10), (0 10) and a
 * hole with corners (4 4), (6 4), (6 6), (4 6), has the equator and four
 * meridians among its edges, so a position on them or at a vertex lies on
 * its boundary exactly, and one ulp off them inside it or outside it. The
 * verdicts follow from those positions, with no computation.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geog_contains_touches_test geog_contains_touches_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

static int failures = 0;

/* Whether a geography contains and touches another, against the verdicts,
 * touches read in both orders since it is symmetric */
static void
check(const char *a, const char *b, bool contains, bool touches,
  const char *what)
{
  GSERIALIZED *ga = geog_in(a, -1);
  GSERIALIZED *gb = geog_in(b, -1);
  bool c = geog_contains(ga, gb);
  bool t = geog_touches(ga, gb);
  bool t2 = geog_touches(gb, ga);
  bool ok = (c == contains) && (t == touches) && (t2 == touches);
  printf("%s: %s: contains %s, touches %s, touches swapped %s\n",
    ok ? "ok  " : "FAIL", what, c ? "t" : "f", t ? "t" : "f", t2 ? "t" : "f");
  if (! ok)
    failures++;
  meos_free(ga);
  meos_free(gb);
}

int
main(void)
{
  meos_initialize();
  const char *sq = "SRID=4326;POLYGON((0 0,10 0,10 10,0 10,0 0),"
    "(4 4,6 4,6 6,4 6,4 4))";

  /* A polygon and a point */
  check(sq, "SRID=4326;POINT(2 2)", true, false, "inside the square");
  check(sq, "SRID=4326;POINT(5 0)", false, true, "on the equator");
  check(sq, "SRID=4326;POINT(10 5)", false, true, "on the meridian 10");
  check(sq, "SRID=4326;POINT(10 10)", false, true, "at a vertex");
  check(sq, "SRID=4326;POINT(6 5)", false, true, "on the meridian of the hole");
  check(sq, "SRID=4326;POINT(4 4)", false, true, "at a vertex of the hole");
  check(sq, "SRID=4326;POINT(5 5)", false, false, "inside the hole");
  check(sq, "SRID=4326;POINT(20 20)", false, false, "outside the square");
  check(sq, "SRID=4326;POINT(9.999999999999998 5)", true, false,
    "one ulp inside the meridian 10");
  check(sq, "SRID=4326;POINT(10.000000000000002 5)", false, false,
    "one ulp outside the meridian 10");
  check(sq, "SRID=4326;POINT(5.999999999999999 5)", false, false,
    "one ulp inside the meridian of the hole");
  check(sq, "SRID=4326;POINT(6.000000000000001 5)", true, false,
    "one ulp outside the meridian of the hole");

  /* A polygon and a multipoint */
  check(sq, "SRID=4326;MULTIPOINT((2 2),(5 0))", true, false,
    "one point inside and one on the boundary");
  check(sq, "SRID=4326;MULTIPOINT((5 0),(10 10))", false, true,
    "every point on the boundary");
  check(sq, "SRID=4326;MULTIPOINT((2 2),(20 20))", false, false,
    "one point inside and one outside");
  check(sq, "SRID=4326;MULTIPOINT((5 0),(20 20))", false, true,
    "one point on the boundary and one outside");

  /* A line and a point: the ends of a line are its boundary */
  const char *line = "SRID=4326;LINESTRING(0 0,10 0)";
  check(line, "SRID=4326;POINT(0 0)", false, true, "at an end of a line");
  check(line, "SRID=4326;POINT(5 0)", true, false, "inside a line");
  check(line, "SRID=4326;POINT(5 1)", false, false, "off a line");
  check("SRID=4326;LINESTRING(0 0,10 0,10 10,0 0)", "SRID=4326;POINT(0 0)",
    true, false, "at the closing vertex of a closed line");
  /* The ends of a multiline are those of an odd number of its lines */
  const char *mline = "SRID=4326;MULTILINESTRING((0 0,10 0),(10 0,20 0))";
  check(mline, "SRID=4326;POINT(10 0)", true, false,
    "at an end two lines of a multiline share");
  check(mline, "SRID=4326;POINT(20 0)", false, true,
    "at an end one line of a multiline has");

  /* A point and a point: a point has no boundary */
  check("SRID=4326;POINT(1 1)", "SRID=4326;POINT(1 1)", true, false,
    "a point and itself");
  check("SRID=4326;MULTIPOINT((1 1),(2 2))", "SRID=4326;POINT(2 2)", true,
    false, "a multipoint and one of its points");

  printf("geog_contains_touches_test: %d failure(s)\n", failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
