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
 * @brief Test that a geography contains and touches a temporal geography
 * point exactly on the degrees, ever, always and at each instant
 * @details The square with a hole has the equator and four meridians among
 * its edges, so a path along them, or symmetric about a meridian edge, meets
 * the boundary at an instant known without computation: the path from (-5 5)
 * to (5 5) crosses the meridian 0 at its middle, and the paths along the
 * equator and the meridian 5 move linearly in longitude and latitude.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tgeogpoint_contains_touches_test tgeogpoint_contains_touches_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

static int failures = 0;

static const char *square = "SRID=4326;POLYGON((0 0,10 0,10 10,0 10,0 0))";
static const char *holed = "SRID=4326;POLYGON((0 0,10 0,10 10,0 10,0 0),"
  "(4 4,4 6,6 6,6 4,4 4))";

/* The value of a temporal Boolean at an instant, as 't', 'f' or '-' where it
 * is not defined */
static char
value_at(const Temporal *tb, const char *instant)
{
  bool value;
  if (! tb || ! tbool_value_at_timestamptz(tb, timestamptz_in(instant, -1),
      false, &value))
    return '-';
  return value ? 't' : 'f';
}

/* Whether a geography ever and always contains and touches a temporal point,
 * touches read in both orders, and the values of the temporal contains and
 * touches at three instants, written as three characters each */
static void
check(const char *geog, const char *point, int econ, int acon, int etou,
  int atou, const char *instants[3], const char *tcon, const char *ttou)
{
  GSERIALIZED *gs = geog_in(geog, -1);
  Temporal *temp = tgeogpoint_in(point);
  int ec = econtains_geo_tgeo(gs, temp), ac = acontains_geo_tgeo(gs, temp);
  int et = etouches_geo_tpoint(gs, temp), at = atouches_geo_tpoint(gs, temp);
  int et2 = etouches_tpoint_geo(temp, gs), at2 = atouches_tpoint_geo(temp, gs);
  int et3 = etouches_tgeo_geo(temp, gs), at3 = atouches_tgeo_geo(temp, gs);
  Temporal *tc = tcontains_geo_tgeo(gs, temp);
  Temporal *tt = ttouches_geo_tgeo(gs, temp);
  Temporal *tt2 = ttouches_tgeo_geo(temp, gs);
  char c[4] = {0}, t[4] = {0}, t2[4] = {0};
  for (int i = 0; i < 3; i++)
  {
    c[i] = value_at(tc, instants[i]);
    t[i] = value_at(tt, instants[i]);
    t2[i] = value_at(tt2, instants[i]);
  }
  bool ok = ec == econ && ac == acon && et == etou && at == atou &&
    et2 == etou && at2 == atou && et3 == etou && at3 == atou &&
    strcmp(c, tcon) == 0 && strcmp(t, ttou) == 0 && strcmp(t2, ttou) == 0;
  printf("%s: %s contains %d %d %s touches %d %d %s\n", ok ? "ok  " : "FAIL",
    point, ec, ac, c, et, at, t);
  if (! ok)
    failures++;
  meos_free(tc); meos_free(tt); meos_free(tt2); meos_free(temp); meos_free(gs);
}

/* Whether a call is refused with an error */
static void
check_refused(const char *what, int result)
{
  bool ok = result == -1;
  printf("%s: %s refused %d\n", ok ? "ok  " : "FAIL", what, result);
  if (! ok)
    failures++;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  const char *noon[3] = { "2001-01-01 11:59:59", "2001-01-01 12:00:00",
    "2001-01-01 12:00:01" };
  const char *ends[3] = { "2001-01-01", "2001-01-01 12:00:00",
    "2001-01-02" };
  const char *days[3] = { "2001-01-01", "2001-01-02", "2001-01-03" };

  /* A path crossing the meridian edge at its middle: on the boundary at noon
   * alone, inside the square after it */
  check(square, "SRID=4326;[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]",
    1, 0, 1, 0, noon, "fft", "ftf");
  /* A path along the equator reaching the vertex (0 0) at noon and running
   * along the edge after it: never inside, on the boundary from noon on */
  check(square, "SRID=4326;[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]",
    0, 0, 1, 0, noon, "fff", "ftt");
  /* A path along the meridian 5 through the hole, inside the hole at noon */
  check(holed, "SRID=4326;[Point(5 2)@2001-01-01, Point(5 8)@2001-01-02]",
    1, 0, 1, 0, ends, "tft", "fff");
  /* A path inside the square ending at a vertex of the hole */
  check(holed, "SRID=4326;[Point(2 2)@2001-01-01, Point(4 4)@2001-01-02]",
    1, 0, 1, 0, ends, "ttf", "fft");
  /* A path inside the square throughout */
  check(square, "SRID=4326;[Point(2 2)@2001-01-01, Point(8 8)@2001-01-02]",
    1, 1, 0, 0, ends, "ttt", "fff");
  /* A path along the meridian edge throughout */
  check(square, "SRID=4326;[Point(0 2)@2001-01-01, Point(0 8)@2001-01-02]",
    0, 0, 1, 1, ends, "fff", "ttt");
  /* A step sequence holding a position on the edge up to its last instant */
  check(square,
    "SRID=4326;Interp=Step;[Point(0 5)@2001-01-01, Point(5 5)@2001-01-02]",
    1, 0, 1, 0, ends, "fft", "ttf");
  /* A discrete sequence on the edge, inside, and outside */
  check(square, "SRID=4326;{Point(0 5)@2001-01-01, Point(5 5)@2001-01-02, "
    "Point(20 20)@2001-01-03}", 1, 0, 1, 0, days, "ftf", "tff");
  /* Instants on the edge, inside the square, and inside the hole */
  check(square, "SRID=4326;Point(10 5)@2001-01-01", 0, 0, 1, 1, days,
    "f--", "t--");
  check(square, "SRID=4326;Point(5 5)@2001-01-01", 1, 1, 0, 0, days,
    "t--", "f--");
  check(holed, "SRID=4326;Point(5 5)@2001-01-01", 0, 0, 0, 0, days,
    "f--", "f--");

  /* A temporal geography point contains a geography only where the geography
   * is its position, which is refused as its covers is */
  GSERIALIZED *gs = geog_in(square, -1);
  Temporal *temp = tgeogpoint_in(
    "SRID=4326;[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]");
  check_refused("econtains_tgeo_geo", econtains_tgeo_geo(temp, gs));
  meos_free(gs);
  /* A line has no region whose boundary a point crosses; the restriction to
   * it is refused, and so are its contains and touches */
  gs = geog_in("SRID=4326;LINESTRING(0 0,0 10)", -1);
  check_refused("etouches_geo_tpoint of a line", etouches_geo_tpoint(gs, temp));
  check_refused("econtains_geo_tgeo of a line", econtains_geo_tgeo(gs, temp));
  meos_free(gs); meos_free(temp);
  /* The body of a temporal geography that is not a point shares with a
   * geography a region bounded where great-circle arcs meet: its covers,
   * contains and touches are refused, in the ever and the temporal forms */
  gs = geog_in(square, -1);
  temp = tgeography_in("SRID=4326;[LINESTRING(1 1,2 2)@2001-01-01, "
    "LINESTRING(3 3,4 4)@2001-01-02]");
  check_refused("ecovers_geo_tgeo of a tgeography", ecovers_geo_tgeo(gs, temp));
  check_refused("econtains_geo_tgeo of a tgeography",
    econtains_geo_tgeo(gs, temp));
  check_refused("etouches_geo_tgeo of a tgeography",
    etouches_geo_tgeo(gs, temp));
  Temporal *(*tfn[3])(const GSERIALIZED *, const Temporal *) =
    { &tcovers_geo_tgeo, &tcontains_geo_tgeo, &ttouches_geo_tgeo };
  for (int i = 0; i < 3; i++)
  {
    Temporal *res = tfn[i](gs, temp);
    check_refused("the temporal relationship of a tgeography",
      res ? 0 : -1);
    meos_free(res);
  }
  meos_free(gs); meos_free(temp);

  printf("tgeogpoint_contains_touches_test: %d failure(s)\n", failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
