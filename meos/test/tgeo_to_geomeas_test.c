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
 * @brief A program that tests the conversion of a temporal geometry, a
 * temporal geography and a temporal circular buffer into the shapes at their
 * instants, whose M coordinate is the time of the instant
 * @details The M coordinate is the Unix time in seconds, as tpoint_to_geomeas
 * writes it for a temporal point. A NULL value and a value of another type are
 * refused.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tgeo_to_geomeas_test tgeo_to_geomeas_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_cbuffer.h>
#include <meos_geo.h>

/* Check that a call answered its error value with the expected error code */
#define REFUSED(label, iserrval, code) \
  do { \
    bool errval = (iserrval); \
    printf("%s: %s, errno %d\n", (label), errval ? "error value" : "a value", \
      meos_errno()); \
    assert(errval && meos_errno() == (code)); \
    meos_errno_reset(); \
  } while (0)

/* Check the EWKT of a geometry; the geometry and the value are freed */
static void
check_ewkt(const char *label, Temporal *temp, GSERIALIZED *gs,
  const char *expected)
{
  assert(temp && gs);
  size_t size;
  char *str = geo_as_ewkt(gs, 3, &size);
  printf("%s: %s, errno %d\n", label, str, meos_errno());
  assert(strcmp(str, expected) == 0 && meos_errno() == 0);
  meos_free(str); meos_free(gs); meos_free(temp);
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* An instant answers its shape, and a sequence one shape per instant */
  Temporal *temp = tgeometry_in("Polygon((0 0,1 0,1 1,0 0))@2001-01-01");
  check_ewkt("tgeometry, instant", temp, tgeo_to_geomeas(temp),
    "POLYGONM((0 0 978307200,1 0 978307200,1 1 978307200,0 0 978307200))");
  temp = tgeometry_in("SRID=3812;{[Linestring(0 0,1 1)@2001-01-01, "
    "Linestring(2 2,3 3)@2001-01-02], [Linestring(2 2,3 3)@2001-01-03]}");
  check_ewkt("tgeometry, sequence set", temp, tgeo_to_geomeas(temp),
    "SRID=3812;MULTILINESTRINGM((0 0 978307200,1 1 978307200),"
    "(2 2 978393600,3 3 978393600),(2 2 978480000,3 3 978480000))");
  temp = tgeography_in("{Linestring Z(0 0 1,1 1 2)@2001-01-01, "
    "Linestring Z(2 2 3,3 3 4)@2001-01-02}");
  check_ewkt("tgeography with Z", temp, tgeo_to_geomeas(temp),
    "SRID=4326;MULTILINESTRING((0 0 1 978307200,1 1 2 978307200),"
    "(2 2 3 978393600,3 3 4 978393600))");
  temp = tcbuffer_in("[Cbuffer(Point(1 1), 0)@2001-01-01, "
    "Cbuffer(Point(5 5), 2)@2001-01-02]");
  check_ewkt("tcbuffer", temp, tcbuffer_to_geomeas(temp),
    "GEOMETRYCOLLECTIONM(POINTM(1 1 978307200),CURVEPOLYGONM("
    "CIRCULARSTRINGM(3 5 978393600,7 5 978393600,3 5 978393600)))");

  /* Refusals */
  Temporal *point = tgeompoint_in("[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]");
  Temporal *ints = tint_in("[1@2001-01-01, 2@2001-01-02]");
  assert(point && ints);
  meos_errno_reset();
  REFUSED("tgeo_to_geomeas(NULL)", tgeo_to_geomeas(NULL) == NULL,
    MEOS_ERR_INVALID_ARG);
  REFUSED("tgeo_to_geomeas(tint)", tgeo_to_geomeas(ints) == NULL,
    MEOS_ERR_INVALID_ARG_TYPE);
  /* A temporal point has a function of its own, tpoint_to_geomeas */
  REFUSED("tgeo_to_geomeas(tgeompoint)", tgeo_to_geomeas(point) == NULL,
    MEOS_ERR_INVALID_ARG_TYPE);
  REFUSED("tcbuffer_to_geomeas(NULL)", tcbuffer_to_geomeas(NULL) == NULL,
    MEOS_ERR_INVALID_ARG);
  REFUSED("tcbuffer_to_geomeas(tint)", tcbuffer_to_geomeas(ints) == NULL,
    MEOS_ERR_INVALID_ARG_TYPE);
  meos_free(point); meos_free(ints);

  printf("all checks passed\n");
  meos_finalize();
  return EXIT_SUCCESS;
}
