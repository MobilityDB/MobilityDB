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
 * @brief A program that tests the points of a temporal value that visits a
 * place more than once
 * @details The points of a temporal pose, a temporal rigid geometry and a
 * temporal circular buffer are a set, in which each place stands once. The
 * values below leave a place and come back to it, and the last of their places
 * in the order of the set comes after the repeated one, as a sequence and as a
 * sequence set. Each set is asked several times, so that a point released
 * twice or read after its release shows.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o points_repeated_test points_repeated_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_cbuffer.h>
#include <meos_pose.h>
#include <meos_rgeo.h>

#define EXPECTED "{\"POINT(0 0)\", \"POINT(3 3)\", \"POINT(5 5)\"}"

/* Ask the points of a value and compare their text */
static void
check(const char *name, const Temporal *temp, Set *(*points)(const Temporal *))
{
  assert(temp);
  for (int i = 0; i < 3; i++)
  {
    Set *set = points(temp);
    assert(set);
    size_t size;
    char *text = spatialset_as_text(set, 15, &size);
    printf("%s: %s\n", name, text);
    assert(strcmp(text, EXPECTED) == 0);
    free(text); free(set);
  }
}

/* Main program */
int main(void)
{
  meos_initialize();

  const char *pose[] = {
    "{Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 5),0)@2001-01-02, "
      "Pose(Point(0 0),0)@2001-01-03, Pose(Point(3 3),0)@2001-01-04}",
    "{[Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 5),0)@2001-01-02], "
      "[Pose(Point(0 0),0)@2001-01-03, Pose(Point(3 3),0)@2001-01-04]}"};
  const char *cbuffer[] = {
    "{Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(5 5),1)@2001-01-02, "
      "Cbuffer(Point(0 0),1)@2001-01-03, Cbuffer(Point(3 3),1)@2001-01-04}",
    "{[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(5 5),1)@2001-01-02], "
      "[Cbuffer(Point(0 0),1)@2001-01-03, Cbuffer(Point(3 3),1)@2001-01-04]}"};
  for (int i = 0; i < 2; i++)
  {
    Temporal *temp = tpose_in(pose[i]);
    check("tpose_points", temp, &tpose_points);
    free(temp);

    char text[512];
    snprintf(text, sizeof(text), "Polygon((0 0,1 0,1 1,0 1,0 0));%s", pose[i]);
    temp = trgeometry_in(text);
    check("trgeometry_points", temp, &trgeometry_points);
    free(temp);

    temp = tcbuffer_in(cbuffer[i]);
    check("tcbuffer_points", temp, &tcbuffer_points);
    free(temp);
  }

  meos_finalize();
  return EXIT_SUCCESS;
}
