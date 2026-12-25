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
 * @brief A simple program that tests the temporal, ever and always equality
 * of two temporal rigid geometries whose bodies differ, and of a temporal
 * rigid geometry and a geometry
 * @details The value of a temporal rigid geometry is its body placed by its
 * pose, so two values with different bodies are equal where the poses differ
 * by the rigid motion that maps the first body onto the second, and never
 * where no rigid motion maps them onto each other. The program checks
 * #teq_temporal_temporal, #tne_temporal_temporal, #ever_eq_temporal_temporal
 * and #always_eq_temporal_temporal, as the tests of #trgeo_generic_test.c
 * check their functions, on translated, turned and distinct bodies, in 2D
 * and in 3D, against the answers the CGAL judge of the meeting states, and
 * that bodies whose vertices fix no rigid motion are refused. A geometry is
 * a body held still, so the program checks #teq_trgeometry_geo,
 * #teq_geo_trgeometry, #tne_trgeometry_geo, #ever_eq_trgeometry_geo and
 * #always_eq_trgeometry_geo on a body placed on the geometry between its
 * instants, turned onto it, at rest on it, a geometry no rigid motion maps
 * the body onto, and one of another type.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o trgeo_compops_test trgeo_compops_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_rgeo.h>

/* A pair of values, the text of their temporal equality, and their ever and
 * always equality */
typedef struct
{
  const char *a, *b, *teq;
  int ever, always;
} Case;

static const Case CASES[] = {
  /* A translated copy, the first moving past it: one at 12:00 */
  {"Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(2 0), 0)@2001-01-02]",
   "Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(0 0), 0)@2001-01-02]",
   "{[f@2001-01-01 00:00:00+00, t@2001-01-01 12:00:00+00], "
     "(f@2001-01-01 12:00:00+00, f@2001-01-02 00:00:00+00]}", 1, 0},
  /* A body turned a quarter about the origin, the first turning 2 rad a day:
   * one at pi/4 of a day */
  {"Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(0 0), 2)@2001-01-02]",
   "Polygon((0 0,0 1,-1 0,0 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(0 0), 0)@2001-01-02]",
   "{[f@2001-01-01 00:00:00+00, t@2001-01-01 18:50:58.401318+00], "
     "(f@2001-01-01 18:50:58.401318+00, f@2001-01-02 00:00:00+00]}", 1, 0},
  /* Bodies that no rigid motion maps onto each other */
  {"Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(2 0), 1)@2001-01-02]",
   "Polygon((0 0,2 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(2 0), 1)@2001-01-02]",
   "[f@2001-01-01 00:00:00+00, f@2001-01-02 00:00:00+00]", 0, 0},
  /* A translated copy placed alike throughout */
  {"Polygon((0 0,1 0,0 1,0 0));[Pose(Point(1 0), 0)@2001-01-01, "
     "Pose(Point(3 5), 0)@2001-01-02]",
   "Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(2 5), 0)@2001-01-02]",
   NULL, 1, 1},
  /* The same pair turning: the offset turns with the bodies, so they are
   * one at the start alone */
  {"Polygon((0 0,1 0,0 1,0 0));[Pose(Point(1 0), 0)@2001-01-01, "
     "Pose(Point(3 0), 1)@2001-01-02]",
   "Polygon((1 0,2 0,1 1,1 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(2 0), 1)@2001-01-02]",
   "{[t@2001-01-01 00:00:00+00], (f@2001-01-01 00:00:00+00, "
     "f@2001-01-02 00:00:00+00]}", 1, 0},
  /* In 3D, a body turned a quarter about z, the first turning 2 rad a day */
  {"Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)"
     "@2001-01-01, Pose(Point(0 0 0),0.5403023058681398,0,0,"
     "0.8414709848078965)@2001-01-02]",
   "Polygon Z((0 0 0,0 1 0,-1 0 0,0 0 0));[Pose(Point(0 0 0),1,0,0,0)"
     "@2001-01-01, Pose(Point(0 0 0),1,0,0,0)@2001-01-02]",
   "{[f@2001-01-01 00:00:00+00, t@2001-01-01 18:50:58.401318+00], "
     "(f@2001-01-01 18:50:58.401318+00, f@2001-01-02 00:00:00+00]}", 1, 0},
};

/* A temporal rigid geometry, a geometry, the text of their temporal
 * equality, and their ever and always equality */
typedef struct
{
  const char *a, *g, *teq;
  int ever, always;
} GeoCase;

static const GeoCase GEO_CASES[] = {
  /* The body placed on the geometry between the instants: one at 16:00 */
  {"Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, "
     "Pose(Point(4 1), 0)@2001-01-02]", "Polygon((4 2,5 3,6 2,4 2))",
   "{[f@2001-01-01 00:00:00+00, t@2001-01-01 16:00:00+00], "
     "(f@2001-01-01 16:00:00+00, f@2001-01-02 00:00:00+00]}", 1, 0},
  /* The body turned onto the geometry: one at pi/4 of a day */
  {"Polygon((0 0,1 0,0 1,0 0));[Pose(Point(0 0), 0)@2001-01-01, "
     "Pose(Point(0 0), 2)@2001-01-02]", "Polygon((0 0,0 1,-1 0,0 0))",
   "{[f@2001-01-01 00:00:00+00, t@2001-01-01 18:50:58.401318+00], "
     "(f@2001-01-01 18:50:58.401318+00, f@2001-01-02 00:00:00+00]}", 1, 0},
  /* A geometry no rigid motion maps the body onto */
  {"Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, "
     "Pose(Point(4 1), 0)@2001-01-02]", "Polygon((4 2,5 3,7 2,4 2))",
   "[f@2001-01-01 00:00:00+00, f@2001-01-02 00:00:00+00]", 0, 0},
  /* A geometry of another type than the body */
  {"Polygon((1 1,2 2,3 1,1 1));[Pose(Point(1 1), 0)@2001-01-01, "
     "Pose(Point(4 1), 0)@2001-01-02]", "Point(4 2)",
   "[f@2001-01-01 00:00:00+00, f@2001-01-02 00:00:00+00]", 0, 0},
  /* The body at rest on the geometry */
  {"Polygon((1 1,2 2,3 1,1 1));[Pose(Point(3 1), 0)@2001-01-01, "
     "Pose(Point(3 1), 0)@2001-01-02]", "Polygon((4 2,5 3,6 2,4 2))",
   NULL, 1, 1},
};

static int failures = 0, checks = 0;

/* A non-exiting error handler, as #trgeo_generic_test.c installs it, so a
 * refusal answers NULL instead of ending the process */
static void
quiet_error_handler(int errlevel, int errcode, const char *errmsg)
{
  (void) errlevel; (void) errcode; (void) errmsg;
}

/* Check one answer, an integer against its expected value */
static void
check_int(const char *name, int i, int got, int expected)
{
  checks++;
  if (got != expected)
  {
    printf("FAILED: %s of case %d: %d against %d\n", name, i, got, expected);
    failures++;
  }
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(quiet_error_handler);

  int n = (int) (sizeof(CASES) / sizeof(CASES[0]));
  for (int i = 0; i < n; i++)
  {
    Temporal *a = trgeometry_in(CASES[i].a), *b = trgeometry_in(CASES[i].b);
    Temporal *eq = teq_temporal_temporal(a, b);
    Temporal *ne = tne_temporal_temporal(a, b);
    size_t len;
    char *s = eq ? temporal_out(eq, 6, &len) : NULL;
    /* Equal throughout reads as the constant true */
    checks++;
    bool ok = s && (CASES[i].teq ? strcmp(s, CASES[i].teq) == 0 :
      strncmp(s, "[t@", 3) == 0 && ! strstr(s, "f@"));
    if (! ok)
    {
      printf("FAILED: teq of case %d: %s\n", i, s ? s : "NULL");
      failures++;
    }
    /* The inequality is the negation of the equality */
    Temporal *notne = ne ? tnot_tbool(ne) : NULL;
    char *s2 = notne ? temporal_out(notne, 6, &len) : NULL;
    checks++;
    if (! s || ! s2 || strcmp(s, s2) != 0)
    {
      printf("FAILED: tne of case %d: %s\n", i, s2 ? s2 : "NULL");
      failures++;
    }
    check_int("ever_eq", i, ever_eq_temporal_temporal(a, b), CASES[i].ever);
    check_int("always_eq", i, always_eq_temporal_temporal(a, b),
      CASES[i].always);
    meos_free(a); meos_free(b); meos_free(eq); meos_free(ne); meos_free(notne); meos_free(s); meos_free(s2);
  }

  n = (int) (sizeof(GEO_CASES) / sizeof(GEO_CASES[0]));
  for (int i = 0; i < n; i++)
  {
    Temporal *a = trgeometry_in(GEO_CASES[i].a);
    GSERIALIZED *g = geom_in(GEO_CASES[i].g, -1);
    Temporal *eq = teq_trgeometry_geo(a, g);
    Temporal *eq2 = teq_geo_trgeometry(g, a);
    Temporal *ne = tne_trgeometry_geo(a, g);
    size_t len;
    char *s = eq ? temporal_out(eq, 6, &len) : NULL;
    checks++;
    bool ok = s && (GEO_CASES[i].teq ? strcmp(s, GEO_CASES[i].teq) == 0 :
      strncmp(s, "[t@", 3) == 0 && ! strstr(s, "f@"));
    if (! ok)
    {
      printf("FAILED: teq of geometry case %d: %s\n", i, s ? s : "NULL");
      failures++;
    }
    /* The geometry first answers alike, the inequality is the negation */
    char *s1 = eq2 ? temporal_out(eq2, 6, &len) : NULL;
    Temporal *notne = ne ? tnot_tbool(ne) : NULL;
    char *s2 = notne ? temporal_out(notne, 6, &len) : NULL;
    checks++;
    if (! s || ! s1 || ! s2 || strcmp(s, s1) != 0 || strcmp(s, s2) != 0)
    {
      printf("FAILED: symmetry or tne of geometry case %d\n", i);
      failures++;
    }
    check_int("ever_eq of geometry", i, ever_eq_trgeometry_geo(a, g),
      GEO_CASES[i].ever);
    check_int("always_eq of geometry", i, always_eq_trgeometry_geo(a, g),
      GEO_CASES[i].always);
    meos_free(a); meos_free(g); meos_free(eq); meos_free(eq2); meos_free(ne); meos_free(notne);
    meos_free(s); meos_free(s1); meos_free(s2);
  }

  /* Bodies whose vertices are one point fix no rigid motion: refused */
  Temporal *a = trgeometry_in(
    "Polygon((0 0,0 0,0 0,0 0));Pose(Point(0 0), 0)@2001-01-01");
  Temporal *eq = a ? teq_temporal_temporal(a, a) : NULL;
  checks++;
  if (! a || eq || meos_errno() == 0)
  {
    printf("FAILED: a body of one point is not refused\n");
    failures++;
  }
  meos_free(a); meos_free(eq);

  printf("%d checks, %d failures\n", checks, failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
