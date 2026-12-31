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
 * @brief A program that tests the conversion of a spatial set into the
 * geometry and the geography collecting its values, and of a temporal cell
 * into the temporal geometry and geography of its polygon
 * @details A set answers the collection of the geometries of its values, as
 * geoset_to_geo answers it for a geo set: the circles of circular buffers, the
 * positions of poses, pose chains and network points, and the polygons of
 * cells. The polygons of a temporal cell are those cellToBoundary answers. A
 * NULL set, a set whose values have no geometry and a set whose SRID has no
 * geography are refused. The routes of the network points come from the ways
 * file the environment variable MEOS_WAYS_CSV names, by default the one of
 * meos/examples, read from meos/test.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o spatialset_to_geo_test spatialset_to_geo_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_cbuffer.h>
#include <meos_cellindex.h>
#include <meos_geo.h>
#include <meos_h3.h>
#include <meos_npoint.h>
#include <meos_pose.h>
#include <meos_quadbin.h>
#include <meos_s2cell.h>

/* Check that a call answered its error value with the expected error code */
#define REFUSED(label, iserrval, code) \
  do { \
    bool errval = (iserrval); \
    printf("%s: %s, errno %d\n", (label), errval ? "error value" : "a value", \
      meos_errno()); \
    assert(errval && meos_errno() == (code)); \
    meos_errno_reset(); \
  } while (0)

/* Check the EWKT of a geometry, which is freed */
static void
check_ewkt(const char *label, GSERIALIZED *gs, const char *expected)
{
  assert(gs);
  size_t size;
  char *str = geo_as_ewkt(gs, 3, &size);
  printf("%s: %s, errno %d\n", label, str, meos_errno());
  assert(strcmp(str, expected) == 0 && meos_errno() == 0);
  meos_free(str); meos_free(gs);
}

/* Check that a set of one cell converts to the collection of its polygon, in
 * a geometry and in a geography */
static void
check_cellset(const char *label, Set *s, const char *type)
{
  assert(s);
  GSERIALIZED *geom = spatialset_to_geom(s), *geog = spatialset_to_geog(s);
  assert(geom && geog && meos_errno() == 0);
  size_t size1, size2;
  char *str1 = geo_as_ewkt(geom, 6, &size1);
  char *str2 = geo_as_ewkt(geog, 6, &size2);
  printf("%s: %s\n", label, str1);
  assert(strncmp(str1, type, strlen(type)) == 0 && strcmp(str1, str2) == 0);
  meos_free(str1); meos_free(str2); meos_free(geom); meos_free(geog);
  meos_free(s);
}

/* Check that a conversion of a temporal cell equals the conversion of the
 * polygons of cellToBoundary; every value but the operand is freed */
static void
check_tcell(const char *label, const Temporal *temp, Temporal *conv,
  Temporal *(*cast)(const Temporal *))
{
  Temporal *boundary = tcellindex_cell_to_boundary(temp);
  assert(conv && boundary);
  Temporal *expected = cast(boundary);
  assert(expected);
  printf("%s: %s, %s\n", label, temporal_interp(conv),
    temporal_eq(conv, expected) ? "equal" : "different");
  assert(temporal_eq(conv, expected) && meos_errno() == 0);
  meos_free(boundary); meos_free(expected); meos_free(conv);
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();
  const char *ways = getenv("MEOS_WAYS_CSV");
  meos_set_ways_csv(ways ? ways : "../examples/data/ways1000.csv");

  /* Circular buffers: a circle, and a point for a radius of 0 */
  Set *cb = cbufferset_in("{\"Cbuffer(Point(1 1), 1)\", \"Cbuffer(Point(5 5), 2)\"}");
  Set *cb0 = cbufferset_in("{\"Cbuffer(Point(1 1), 0)\"}");
  assert(cb && cb0);
  check_ewkt("spatialset_to_geom(cbufferset)", spatialset_to_geom(cb),
    "MULTISURFACE(CURVEPOLYGON(CIRCULARSTRING(0 1,2 1,0 1)),"
    "CURVEPOLYGON(CIRCULARSTRING(3 5,7 5,3 5)))");
  check_ewkt("spatialset_to_geom(cbufferset, radius 0)",
    spatialset_to_geom(cb0), "MULTIPOINT(1 1)");

  /* Poses and pose chains */
  Set *p = poseset_in("{\"Pose(Point(1 1), 0.5)\", \"Pose(Point(2 2), 0.5)\"}");
  Set *pc = posechainset_in("{\"PoseChain(Pose(Point(0 0), 0), Pose(Point(10 0), 0))\"}");
  Set *p3857 = poseset_in("SRID=3857;{\"Pose(Point(1 1), 0.5)\"}");
  assert(p && pc && p3857);
  check_ewkt("spatialset_to_geom(poseset)", spatialset_to_geom(p),
    "MULTIPOINT(1 1,2 2)");
  check_ewkt("spatialset_to_geog(poseset)", spatialset_to_geog(p),
    "SRID=4326;MULTIPOINT(1 1,2 2)");
  check_ewkt("spatialset_to_geom(posechainset)", spatialset_to_geom(pc),
    "MULTIPOINT(10 0)");

  /* Network points */
  Set *np = npointset_in("{\"Npoint(1, 0.5)\", \"Npoint(2, 0.3)\"}");
  assert(np);
  GSERIALIZED *gs = spatialset_to_geom(np);
  assert(gs && meos_errno() == 0);
  size_t size;
  char *str = geo_as_text(gs, 3, &size);
  printf("spatialset_to_geom(npointset): %s\n", str);
  assert(strncmp(str, "MULTIPOINT", 10) == 0);
  meos_free(str); meos_free(gs);

  /* A geo set answers as geoset_to_geo does */
  Set *g = geomset_in("{\"Point(1 1)\", \"Linestring(0 0, 1 1)\"}");
  assert(g);
  GSERIALIZED *g1 = spatialset_to_geom(g), *g2 = geoset_to_geo(g);
  assert(g1 && g2 && geo_same(g1, g2));
  meos_free(g1); meos_free(g2);

  /* Cells */
  check_cellset("h3indexset", h3indexset_in("{831c02fffffffff}"),
    "SRID=4326;MULTIPOLYGON(((");
  check_cellset("quadbinset", quadbinset_in("{48a6227affffffff}"),
    "SRID=4326;MULTIPOLYGON(((");
  check_cellset("s2cellset", s2cellset_in("{47c3c3}"),
    "SRID=4326;MULTIPOLYGON(((");

  /* Temporal cells */
  Temporal *th3 = th3index_in("[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]");
  Temporal *tq = tquadbin_in("[48a6227affffffff@2001-01-01, 48a6227bffffffff@2001-01-02]");
  Temporal *ts2 = ts2cell_in("[47c3c3@2001-01-01, 54b5c9@2001-01-02]");
  assert(th3 && tq && ts2);
  check_tcell("th3index_to_tgeometry", th3, th3index_to_tgeometry(th3),
    &tgeography_to_tgeometry);
  check_tcell("tquadbin_to_tgeography", tq, tquadbin_to_tgeography(tq),
    &tgeometry_to_tgeography);
  check_tcell("ts2cell_to_tgeometry", ts2, ts2cell_to_tgeometry(ts2),
    &tgeography_to_tgeometry);

  /* Refusals */
  Set *ints = intset_in("{1, 2}");
  Set *edge = h3indexset_in("{115283473fffffff}");
  assert(ints && edge);
  meos_errno_reset();
  REFUSED("spatialset_to_geom(NULL)", spatialset_to_geom(NULL) == NULL,
    MEOS_ERR_INVALID_ARG);
  REFUSED("spatialset_to_geog(NULL)", spatialset_to_geog(NULL) == NULL,
    MEOS_ERR_INVALID_ARG);
  REFUSED("spatialset_to_geom(intset)", spatialset_to_geom(ints) == NULL,
    MEOS_ERR_INVALID_ARG_TYPE);
  /* An edge of the H3 grid is no cell and has no polygon */
  REFUSED("spatialset_to_geom(edge)", spatialset_to_geom(edge) == NULL,
    MEOS_ERR_INVALID_ARG_VALUE);
  REFUSED("spatialset_to_geog(edge)", spatialset_to_geog(edge) == NULL,
    MEOS_ERR_INVALID_ARG_VALUE);
  GSERIALIZED *bad = spatialset_to_geog(p3857);
  printf("spatialset_to_geog(poseset 3857): %s, errno %d\n",
    bad ? "a value" : "error value", meos_errno());
  assert(! bad && meos_errno() != 0);
  meos_errno_reset();
  REFUSED("th3index_to_tgeometry(NULL)", th3index_to_tgeometry(NULL) == NULL,
    MEOS_ERR_INVALID_ARG);
  REFUSED("tquadbin_to_tgeography(ts2cell)", tquadbin_to_tgeography(ts2) == NULL,
    MEOS_ERR_INVALID_ARG_TYPE);
  REFUSED("ts2cell_to_tgeometry(tquadbin)", ts2cell_to_tgeometry(tq) == NULL,
    MEOS_ERR_INVALID_ARG_TYPE);

  meos_free(cb); meos_free(cb0); meos_free(p); meos_free(pc);
  meos_free(p3857); meos_free(np); meos_free(g); meos_free(ints);
  meos_free(edge);
  meos_free(th3); meos_free(tq); meos_free(ts2);
  meos_finalize();
  return EXIT_SUCCESS;
}
