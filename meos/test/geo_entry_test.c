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
 * @brief A program that tests the refusals of the public functions of the
 * relationships and the distances of two geometries or two geographies
 * @details Each public function of a relationship or a distance tests its
 * arguments once and chooses between the geodetic and the planar
 * computation, the planar one in 3D when both geometries have Z. The program
 * checks the refusals no SQL function reaches:
 * - every function refuses a geometry with a geography, answering its error
 *   value with the error set;
 * - #geo_relate, #geo_relate_pattern and #geo_max_distance refuse two
 *   geographies, which PostGIS gives no such operation;
 * and that #geo_intersects of two points with Z one above the other answers
 * in 3D, where the answer in 2D is true.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geo_entry_test geo_entry_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>

int
main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  GSERIALIZED *geom = geom_in("SRID=4326;Point(4.35 50.85)", -1);
  GSERIALIZED *geog = geog_in("SRID=4326;Point(4.35 50.85)", -1);
  GSERIALIZED *geog2 = geog_in("SRID=4326;Point(4.40 50.80)", -1);

  /* A geometry with a geography: every function answers its error value */
  meos_errno_reset();
  bool b = geo_intersects(geom, geog, true);
  printf("geo_intersects(geometry, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() != 0);
  meos_errno_reset();
  b = geo_disjoint(geom, geog, true);
  printf("geo_disjoint(geometry, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() != 0);
  meos_errno_reset();
  b = geo_dwithin(geom, geog, 1.0, true);
  printf("geo_dwithin(geometry, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() != 0);
  meos_errno_reset();
  b = geo_contains(geom, geog);
  printf("geo_contains(geometry, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() != 0);
  meos_errno_reset();
  b = geo_covers(geom, geog);
  printf("geo_covers(geometry, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() != 0);
  meos_errno_reset();
  b = geo_touches(geom, geog);
  printf("geo_touches(geometry, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() != 0);
  meos_errno_reset();
  double d = geo_max_distance(geom, geog);
  printf("geo_max_distance(geometry, geography): %g, errno %d\n", d,
    meos_errno());
  assert(d == -1.0 && meos_errno() != 0);

  /* Two geographies: the DE-9IM and the maximum distance are refused */
  size_t size;
  meos_errno_reset();
  char *matrix = geo_relate(geog, geog2, &size);
  printf("geo_relate(geography, geography): %s, errno %d\n",
    matrix ? matrix : "NULL", meos_errno());
  assert(! matrix && meos_errno() != 0);
  meos_errno_reset();
  b = geo_relate_pattern(geog, geog2, "FF*FF****");
  printf("geo_relate_pattern(geography, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() != 0);
  meos_errno_reset();
  d = geo_max_distance(geog, geog2);
  printf("geo_max_distance(geography, geography): %g, errno %d\n", d,
    meos_errno());
  assert(d == -1.0 && meos_errno() != 0);

  /* Two geographies are answered on the spheroid, with no error */
  meos_errno_reset();
  b = geo_disjoint(geog, geog2, true);
  printf("geo_disjoint(geography, geography): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(b && meos_errno() == 0);

  /* Two points with Z one above the other meet in 2D but not in 3D, and the
   * function answers in 3D */
  GSERIALIZED *low = geom_in("Point Z(1 1 0)", -1);
  GSERIALIZED *high = geom_in("Point Z(1 1 5)", -1);
  meos_errno_reset();
  b = geo_intersects(low, high, true);
  printf("geo_intersects(Point Z(1 1 0), Point Z(1 1 5)): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(! b && meos_errno() == 0);
  GSERIALIZED *low2d = geom_in("Point(1 1)", -1);
  GSERIALIZED *high2d = geom_in("Point(1 1)", -1);
  b = geo_intersects(low2d, high2d, true);
  printf("geo_intersects(Point(1 1), Point(1 1)): %s, errno %d\n",
    b ? "true" : "false", meos_errno());
  assert(b && meos_errno() == 0);

  meos_free(geom); meos_free(geog); meos_free(geog2); meos_free(low); meos_free(high);
  meos_free(low2d); meos_free(high2d);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
