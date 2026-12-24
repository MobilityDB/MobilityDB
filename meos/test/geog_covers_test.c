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
 * @brief Test that a geography polygon covers a position exactly on the
 * degrees, its edges the great-circle arcs between its vertices
 * @details The square with corners (0 0), (10 0), (10 10) and (0 10) has two
 * meridians and the equator for sides, and for its top the great-circle arc
 * from (10 10) to (0 10), which rises above the parallel 10 between its ends,
 * to about 10.0374230459107 at longitude 5. The restriction of a temporal
 * geography point instant to the square (#tgeo_at_geom) keeps it exactly where
 * the square covers its position: on the equator, on a meridian, at a vertex,
 * on the parallel 10 under the arc, one ulp inside the meridian 10, and one or
 * three ulps under the top of the arc; not one ulp outside the meridian, nor
 * one or three ulps above the top of the arc. The verdicts are the signs of
 * the triple products of the true unit vectors of the degrees, at 200 digits.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geog_covers_test geog_covers_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>

static int failures = 0;

/* Whether the restriction of an instant at (lon lat) to the square keeps it,
 * against the verdict on the degrees */
static void
check(const GSERIALIZED *square, double lon, double lat, bool covered,
  const char *what)
{
  char text[256];
  snprintf(text, sizeof(text), "SRID=4326;Point(%.17g %.17g)@2001-01-01",
    lon, lat);
  Temporal *inst = tgeogpoint_in(text);
  Temporal *at = tgeo_at_geom(inst, square);
  bool kept = at != NULL;
  bool ok = kept == covered;
  printf("%s: %s (%.17g %.17g) %s\n", ok ? "ok  " : "FAIL", what, lon, lat,
    kept ? "kept" : "not kept");
  if (! ok)
    failures++;
  meos_free(at);
  meos_free(inst);
}

int
main(void)
{
  meos_initialize();
  GSERIALIZED *square = geog_in(
    "SRID=4326;POLYGON((0 0,10 0,10 10,0 10,0 0))", -1);
  check(square, 5.0, 0.0, true, "on the equator");
  check(square, 10.0, 5.0, true, "on the meridian 10");
  check(square, 10.0, 10.0, true, "at a vertex");
  check(square, 5.0, 10.0, true, "on the parallel 10 under the arc");
  check(square, 9.999999999999998, 5.0, true, "one ulp inside the meridian");
  check(square, 10.000000000000002, 5.0, false, "one ulp outside the meridian");
  check(square, 5.0, 10.037423045910707, true, "three ulps under the arc");
  check(square, 5.0, 10.03742304591071, true, "one ulp under the arc");
  check(square, 5.0, 10.037423045910714, false, "one ulp above the arc");
  check(square, 5.0, 10.037423045910717, false, "three ulps above the arc");
  meos_free(square);
  printf("geog_covers_test: %d failure(s)\n", failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
