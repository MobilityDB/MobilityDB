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
 * @brief A program that calls the functions whose answer copies the values
 * they compute, for valgrind to tell that the values are released
 * @details The rounding of a set and its reading from WKB build the values of
 * the set, which copies them. The traversed area of a temporal circular buffer
 * and the trajectory of a temporal network point collect geometries, whose
 * duplicates stand once in the answer. The positions of a temporal network
 * point join the segments of its sequences. The merge of temporal geometries
 * copies their instants, also when it is refused, and so does the reading of a
 * set whose WKB is cut. The points of a tile are those of the trajectory. Each
 * answer is compared with the one expected, so that a value read after its
 * release shows as well.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o release_copied_values_test release_copied_values_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_cbuffer.h>
#include <meos_npoint.h>
#include <meos_pose.h>

/* Compare a set with its expected text and release it */
static void
check_set(const char *name, Set *set, const char *expected)
{
  assert(set);
  size_t size;
  char *text = spatialset_as_text(set, 6, &size);
  printf("%s: %s\n", name, text);
  assert(strcmp(text, expected) == 0);
  free(text); free(set);
}

/* Round a set, and write it and read it again */
static void
check_round(const char *name, Set *set, const char *rounded)
{
  assert(set);
  check_set(name, set_round(set, 1), rounded);
  size_t size, size1;
  char *expected = spatialset_as_text(set, 6, &size);
  uint8 *wkb = set_as_wkb(set, 0, &size1);
  check_set(name, set_from_wkb(wkb, size1), expected);
  free(expected); free(wkb); free(set);
}

/* Count the geometries of an answer and release it */
static void
check_geo(const char *name, GSERIALIZED *geo, int count)
{
  assert(geo);
  int ngeoms = geo_num_geometries(geo);
  printf("%s: %d geometries\n", name, ngeoms);
  assert(ngeoms == count);
  free(geo);
}

/* Main program */
int main(void)
{
  meos_initialize();

  /* Two of the values are equal once rounded */
  check_round("geomset",
    geomset_in("{\"Point(1.11 1)\", \"Point(1.12 1)\", \"Point(2.25 2)\"}"),
    "{\"POINT(1.1 1)\", \"POINT(2.3 2)\"}");
  check_round("cbufferset",
    cbufferset_in("{\"Cbuffer(Point(1 1),0.11)\", \"Cbuffer(Point(1 1),0.12)\"}"),
    "{\"Cbuffer(POINT(1 1),0.1)\"}");
  check_round("poseset",
    poseset_in("{\"Pose(Point(1 1),0.11)\", \"Pose(Point(1 1),0.12)\"}"),
    "{\"Pose(POINT(1 1),0.1)\"}");

  /* A value that leaves a place and comes back sweeps a region twice */
  Temporal *temp = tcbuffer_in("{[Cbuffer(Point(0 0),1)@2001-01-01, "
    "Cbuffer(Point(9 0),1)@2001-01-02], [Cbuffer(Point(0 0),1)@2001-01-03, "
    "Cbuffer(Point(9 0),1)@2001-01-04], [Cbuffer(Point(0 5),1)@2001-01-05, "
    "Cbuffer(Point(9 5),1)@2001-01-06]}");
  check_geo("tcbuffer_traversed_area", tcbuffer_traversed_area(temp, false), 2);
  free(temp);
  temp = tcbuffer_in("{Cbuffer(Point(0 0),1)@2001-01-01, "
    "Cbuffer(Point(9 0),1)@2001-01-02, Cbuffer(Point(0 0),1)@2001-01-03}");
  check_geo("tcbuffer_traversed_area", tcbuffer_traversed_area(temp, false), 2);
  free(temp);

  /* Two distinct places, then a single one */
  temp = tnpoint_in("{NPoint(1,0.1)@2001-01-01, "
    "NPoint(1,0.3)@2001-01-02, NPoint(1,0.1)@2001-01-03}");
  check_geo("tnpoint_trajectory", tnpoint_trajectory(temp), 2);
  free(temp);
  temp = tnpoint_in("{NPoint(1,0.1)@2001-01-01, NPoint(1,0.1)@2001-01-02}");
  check_geo("tnpoint_trajectory", tnpoint_trajectory(temp), 1);
  free(temp);

  /* The points of a tile, where a single one stands alone */
  const char *tpoint[] = {"{Point(1 1)@2001-01-01}",
    "Interp=Step;[Point(1 1)@2001-01-01]",
    "{Point(1 1)@2001-01-01, Point(5 5)@2001-01-02}",
    "[Point(1 1)@2001-01-01, Point(5 5)@2001-01-02]"};
  STBox *bounds = stbox_in("STBOX X((0,0),(10,10))");
  for (int i = 0; i < 4; i++)
  {
    temp = tgeompoint_in(tpoint[i]);
    int64 *times;
    int ntimes;
    GSERIALIZED *geo = tpoint_as_mvtgeom(temp, bounds, 4096, 256, true, false,
      &times, &ntimes);
    assert(ntimes == (i < 2 ? 1 : 2));
    check_geo("tpoint_as_mvtgeom", geo, i == 2 ? 2 : 1);
    free(times); free(temp);
  }
  free(bounds);

  /* The segments of two sequences overlap, the third one stands apart */
  temp = tnpoint_in("{[NPoint(1,0.1)@2001-01-01, NPoint(1,0.3)@2001-01-02], "
    "[NPoint(1,0.2)@2001-01-03, NPoint(1,0.4)@2001-01-04], "
    "[NPoint(1,0.6)@2001-01-05, NPoint(1,0.7)@2001-01-06]}");
  int count;
  Nsegment **segments = tnpoint_positions(temp, &count);
  printf("tnpoint_positions: %d segments\n", count);
  assert(count == 2);
  for (int i = 0; i < count; i++)
    free(segments[i]);
  free(segments); free(temp);

  /* The merge of two types is refused once the instants are copied */
  meos_initialize_noexit_error_handler();
  Temporal *values[2] = {tgeometry_in("Point(1 1)@2001-01-01"),
    tfloat_in("1.5@2001-01-02")};
  temp = temporal_merge_array(values, 2);
  printf("temporal_merge_array: error %d\n", meos_errno());
  assert(! temp && meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  free(values[0]); free(values[1]);

  /* The last value of a set is cut in its WKB */
  Set *set = cbufferset_in(
    "{\"Cbuffer(Point(1 1),0.1)\", \"Cbuffer(Point(1 1),0.2)\"}");
  size_t size;
  uint8 *wkb = set_as_wkb(set, 0, &size);
  meos_errno_reset();
  Set *cut = set_from_wkb(wkb, size - 4);
  printf("set_from_wkb: error %d\n", meos_errno());
  assert(! cut && meos_errno() != MEOS_SUCCESS);
  free(wkb); free(set);
  meos_errno_reset();

  meos_finalize();
  return EXIT_SUCCESS;
}
