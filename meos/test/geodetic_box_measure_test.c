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
 * @brief Test the area and the perimeter of a geodetic box, those of the
 * region its bounds state
 * @details A geodetic box holds the positions whose longitude lies between
 * its longitude bounds and whose latitude lies between its latitude bounds,
 * so its edges are two meridians and two parallels. Its area is the zone
 * area of that region, R^2 dlon (sin lat2 - sin lat1) on the sphere and its
 * authalic form on the spheroid, and its perimeter the two meridian arcs and
 * the two parallel arcs, a box of every longitude being a band whose
 * boundary is its two parallels. The expected values are the doubles nearest
 * those closed forms, computed at 50 digits by mpmath, on the sphere of the
 * mean WGS 84 radius and on the WGS 84 spheroid. The polygon of the four
 * corners, whose edges are great circles, answers 0.851 of the area and 0.951
 * of the perimeter of the first box on the sphere.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geodetic_box_measure_test geodetic_box_measure_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>

static int failures = 0;

/* Report a measure against its closed form, within a relative 1e-12, the
 * rounding of a few operations on the doubles, and an absolute bound: a
 * nanometre, or the accuracy GeographicLib states for a geodesic, 15
 * nanometres, for each of the two meridian arcs of a perimeter on the
 * spheroid */
static void
check(const char *what, double got, double want, double abs)
{
  bool ok = fabs(got - want) <= 1e-12 * fabs(want) + abs;
  printf("%s: %s %.17g (closed form %.17g)\n", ok ? "ok  " : "FAIL", what,
    got, want);
  if (! ok)
    failures++;
}

/* The four measures of one box: area on the sphere and on the spheroid,
 * perimeter on the sphere and on the spheroid */
static void
box(const char *text, double area_sphere, double area_spheroid,
  double per_sphere, double per_spheroid)
{
  STBox *b = stbox_in(text);
  char what[256];
  snprintf(what, sizeof(what), "area on the sphere of %s", text);
  check(what, stbox_area(b, false), area_sphere, 1e-9);
  snprintf(what, sizeof(what), "area on the spheroid of %s", text);
  check(what, stbox_area(b, true), area_spheroid, 1e-9);
  snprintf(what, sizeof(what), "perimeter on the sphere of %s", text);
  check(what, stbox_perimeter(b, false), per_sphere, 1e-9);
  snprintf(what, sizeof(what), "perimeter on the spheroid of %s", text);
  check(what, stbox_perimeter(b, true), per_spheroid, 3e-8);
  meos_free(b);
}

int
main(void)
{
  meos_initialize();
  box("SRID=4326;GEODSTBOX X((0,40),(90,50))", 7858638095811.386,
    7875879215955.299, 16322868.91468991, 16360700.974383196);
  /* A band of every longitude, whose boundary is its two parallels */
  box("SRID=4326;GEODSTBOX X((-180,-30),(180,60))", 348381472380135.25,
    347705230330841.94, 54682309.32960347, 54823061.45639975);
  /* A bound at the pole, whose parallel has no length */
  box("SRID=4326;GEODSTBOX X((10,80),(20,90))", 107625649642.36014,
    108571465606.57146, 2416989.8243071097, 2427586.570033021);
  /* Boxes of no width and of no height, whose perimeter is twice their arc */
  box("SRID=4326;GEODSTBOX X((5,10),(5,20))", 0.0, 0.0, 2223901.5946926316,
    2213022.8418745226);
  box("SRID=4326;GEODSTBOX X((-10,0),(10,0))", 0.0, 0.0, 4447803.189385263,
    4452779.631730943);
  /* A box of a thousandth of a degree */
  box("SRID=4326;GEODSTBOX X((0,45),(0.001,45.001))", 8742.836433074006,
    8762.31348795735, 379.64237699019156, 379.9558730306816);
  printf("geodetic_box_measure_test: %d failure(s)\n", failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
