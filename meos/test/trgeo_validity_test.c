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
 * @brief A program that tests how the spatiotemporal boxes of a temporal rigid
 * geometry report an erroneous argument under the noexit error handler
 * @details A public MEOS function tests the conditions its internal form
 * asserts, so a
 * binding calling it with a null pointer or a value of another type receives
 * an error it can raise in its host language. An assertion cannot carry that
 * contract: it is compiled out under NDEBUG, which leaves the release build a
 * binding links against with no check at all.
 *
 * The program verifies that #trgeometry_stboxes reports a null temporal value,
 * a null count and a temporal value of another type by returning NULL, setting
 * #meos_errno and leaving the count at zero, and that a valid call still
 * answers with no error left behind. It also verifies that
 * #trgeometry_space_boxes reports a size that is not positive in the same way,
 * and that a positive size still answers. It verifies as well that the
 * temporal distance of a value in three dimensions, a case the type does not
 * yet answer, returns NULL with #meos_errno set to
 * MEOS_ERR_FEATURE_NOT_SUPPORTED, while a value in two dimensions answers.
 * It verifies that #trgeometryinst_make and #trgeometry_in refuse an
 * empty body and a body with M by returning NULL with #meos_errno set, and
 * that #geometry_tpose_to_trgeometry refuses in the same way a body that is
 * empty, that has an M or an infinite coordinate, that is no polygon, or whose dimension is not the one
 * of the pose, for a temporal pose of each subtype.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o trgeo_validity_test trgeo_validity_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_pose.h>
#include <meos_rgeo.h>

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  text *utc = cstring_to_text("UTC");
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  Temporal *trgeo = trgeometry_in("Polygon((1 1,2 2,3 1,1 1));"
    "[Pose(Point(1 2),0.5)@2001-01-01, Pose(Point(2 3),0.5)@2001-01-02]");
  assert(trgeo);
  Temporal *tint = tint_in("[1@2001-01-01, 2@2001-01-03]");
  assert(tint);
  meos_errno_reset();

  /* A null temporal value is reported rather than dereferenced, and the
   * count is left at zero */
  int count = -1;
  STBox *boxes = trgeometry_stboxes(NULL, &count);
  printf("trgeometry_stboxes(NULL, &count): %s, count %d, errno %d\n",
    boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes == NULL);
  assert(count == 0);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* A null count is reported rather than written through */
  boxes = trgeometry_stboxes(trgeo, NULL);
  printf("trgeometry_stboxes(trgeo, NULL): %s, errno %d\n",
    boxes ? "a value" : "NULL", meos_errno());
  assert(boxes == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* A temporal value of another type is reported rather than read as a
   * temporal rigid geometry */
  count = -1;
  boxes = trgeometry_stboxes(tint, &count);
  printf("trgeometry_stboxes([1@2001-01-01, 2@2001-01-03], &count): %s, "
    "count %d, errno %d\n", boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes == NULL);
  assert(count == 0);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();

  /* A valid call still answers one box for the one segment of the sequence,
   * and the guards leave no error behind */
  boxes = trgeometry_stboxes(trgeo, &count);
  printf("trgeometry_stboxes(trgeo, &count): %s, count %d, errno %d\n",
    boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes != NULL);
  assert(count == 1);
  assert(meos_errno() == 0);
  meos_free(boxes);

  /* A size that is not positive is reported rather than read as a missing
   * space dimension, and a positive size still answers */
  GSERIALIZED *origin = geom_in("Point(0 0)", -1);
  assert(origin);
  count = -1;
  boxes = trgeometry_space_boxes(trgeo, 0, 0, 0, origin, false, true, &count);
  printf("trgeometry_space_boxes(trgeo, 0, ...): %s, count %d, errno %d\n",
    boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes == NULL);
  assert(count == 0);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  boxes = trgeometry_space_boxes(trgeo, 1, 0, 0, origin, false, true, &count);
  printf("trgeometry_space_boxes(trgeo, 1, ...): %s, errno %d\n",
    boxes ? "a value" : "NULL", meos_errno());
  assert(boxes != NULL);
  assert(count > 0);
  assert(meos_errno() == 0);
  meos_free(boxes);

  /* The spatiotemporal boxes take both sizes, so an xsize of 0 and a missing
   * duration are refused rather than read as a missing dimension, and both
   * sizes still answer */
  Interval *duration = interval_in("12 hours", -1);
  TimestampTz torigin = timestamptz_in("2001-01-01", -1);
  count = -1;
  boxes = trgeometry_space_time_boxes(trgeo, 0, 0, 0, duration, origin,
    torigin, false, true, utc, &count);
  printf("trgeometry_space_time_boxes(trgeo, 0, ..., 12 hours, ...): %s, "
    "count %d, errno %d\n", boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes == NULL);
  assert(count == 0);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  count = -1;
  boxes = trgeometry_space_time_boxes(trgeo, 1, 0, 0, NULL, origin, torigin,
    false, true, utc, &count);
  printf("trgeometry_space_time_boxes(trgeo, 1, ..., NULL, ...): %s, "
    "count %d, errno %d\n", boxes ? "a value" : "NULL", count, meos_errno());
  assert(boxes == NULL);
  assert(count == 0);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  boxes = trgeometry_space_time_boxes(trgeo, 1, 0, 0, duration, origin,
    torigin, false, true, utc, &count);
  printf("trgeometry_space_time_boxes(trgeo, 1, ..., 12 hours, ...): %s, "
    "errno %d\n", boxes ? "a value" : "NULL", meos_errno());
  assert(boxes != NULL);
  assert(count > 0);
  assert(meos_errno() == 0);
  meos_free(boxes);
  boxes = trgeometry_time_boxes(trgeo, duration, torigin, false, true, utc,
    &count);
  printf("trgeometry_time_boxes(trgeo, 12 hours, ...): %s, errno %d\n",
    boxes ? "a value" : "NULL", meos_errno());
  assert(boxes != NULL);
  assert(count > 0);
  assert(meos_errno() == 0);
  meos_free(boxes);
  meos_free(duration);
  meos_free(origin);

  /* The distance of a value in three dimensions is a case the type does not
   * yet answer: the function answers NULL with the code of a feature not
   * supported, and the same body in two dimensions answers */
  Temporal *trgeo3d = trgeometry_in("Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));"
    "[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, "
    "Pose(Point(5 0 0),1,0,0,0)@2001-01-02]");
  GSERIALIZED *point3d = geom_in("Point(1 1 1)", -1);
  assert(trgeo3d && point3d);
  meos_errno_reset();
  Temporal *dist = tdistance_trgeometry_geo(trgeo3d, point3d);
  printf("tdistance_trgeometry_geo(3D value, 3D point): %s, errno %d\n",
    dist ? "a value" : "NULL", meos_errno());
  assert(dist == NULL);
  assert(meos_errno() == MEOS_ERR_FEATURE_NOT_SUPPORTED);
  meos_errno_reset();
  /* The same body in step interpolation keeps its pose between its instants,
   * so it is at the static distance at each instant: the point lies on the
   * square at the first instant and 4 from its edge at the second */
  Temporal *step3d = trgeometry_in("Interp=Step;"
    "Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));"
    "[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, "
    "Pose(Point(5 0 0),1,0,0,0)@2001-01-02]");
  assert(step3d);
  dist = tdistance_trgeometry_geo(step3d, point3d);
  printf("tdistance_trgeometry_geo(3D step value, 3D point): %s, errno %d\n",
    dist ? "a value" : "NULL", meos_errno());
  assert(dist != NULL);
  assert(meos_errno() == 0);
  assert(tfloat_start_value(dist) == 0.0);
  assert(tfloat_end_value(dist) == 4.0);
  meos_free(dist);
  meos_free(step3d);
  meos_errno_reset();
  GSERIALIZED *point = geom_in("Point(1 3)", -1);
  assert(point);
  dist = tdistance_trgeometry_geo(trgeo, point);
  printf("tdistance_trgeometry_geo(2D value, 2D point): %s, errno %d\n",
    dist ? "a value" : "NULL", meos_errno());
  assert(dist != NULL);
  assert(meos_errno() == 0);
  meos_free(dist);
  meos_free(point);
  meos_free(point3d);
  meos_free(trgeo3d);

  /* An empty body and a body with M are refused by the constructor of an
   * instant and by the parser, rather than read as a body */
  Pose *pose = pose_make_2d(0.0, 0.0, 0.0, false, 0);
  TimestampTz t = timestamptz_in("2001-01-01", -1);
  const char *bodies[] = {"Polygon EMPTY",
    "Polygon M((0 0 0,1 0 0,0 1 0,0 0 0))"};
  const char *values[] = {"Polygon EMPTY;Pose(Point(0 0), 0)@2001-01-01",
    "Polygon M((0 0 0,1 0 0,0 1 0,0 0 0));Pose(Point(0 0), 0)@2001-01-01"};
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *body = geom_in(bodies[i], -1);
    assert(body);
    meos_errno_reset();
    TInstant *inst = trgeometryinst_make(body, pose, t);
    printf("trgeometryinst_make(%s, ...): %s, errno %d\n", bodies[i],
      inst ? "a value" : "NULL", meos_errno());
    assert(inst == NULL);
    assert(meos_errno() != 0);
    meos_errno_reset();
    Temporal *val = trgeometry_in(values[i]);
    printf("trgeometry_in(%s): %s, errno %d\n", values[i],
      val ? "a value" : "NULL", meos_errno());
    assert(val == NULL);
    assert(meos_errno() != 0);
    meos_errno_reset();
    meos_free(body);
  }
  /* So does the constructor of an instant with a body whose coordinate a
   * scaling takes beyond the largest double, which no text writes */
  GSERIALIZED *finite = geom_in("Polygon((0 0,1e300 0,0 1,0 0))", -1);
  assert(finite);
  GSERIALIZED *infinite = geo_scale(finite, 1e300, 1.0, 1.0);
  assert(infinite);
  meos_errno_reset();
  TInstant *infinst = trgeometryinst_make(infinite, pose, t);
  printf("trgeometryinst_make(infinite body, ...): %s, errno %d\n",
    infinst ? "a value" : "NULL", meos_errno());
  assert(infinst == NULL);
  assert(meos_errno() != 0);
  meos_errno_reset();
  meos_free(finite);
  meos_free(pose);

  /* The constructor from a temporal pose refuses a body before it builds an
   * instant, whatever the subtype of the pose, and answers a polygon */
  const char *poses[] = {"Pose(Point(0 0), 0)@2001-01-01",
    "{Pose(Point(0 0), 0)@2001-01-01, Pose(Point(5 0), 1)@2001-01-02}",
    "[Pose(Point(0 0), 0)@2001-01-01, Pose(Point(5 0), 1)@2001-01-02]",
    "{[Pose(Point(0 0), 0)@2001-01-01, Pose(Point(5 0), 1)@2001-01-02], "
    "[Pose(Point(5 0), 1)@2001-01-03]}"};
  const char *refs[] = {"Polygon((0 0,1 0,0 1,0 0))", "Point(5 0)",
    "Linestring(2 0,6 0)", "Multipoint(5 0,6 6)",
    "Multipolygon(((0 0,1 0,0 1,0 0)))",
    "Polygon Z((0 0 0,1 0 0,0 1 0,0 0 0))",
    "Polygon M((0 0 0,1 0 0,0 1 0,0 0 0))", "Polygon EMPTY"};
  for (size_t i = 0; i < sizeof(poses) / sizeof(poses[0]); i++)
  {
    Temporal *tpose = tpose_in(poses[i]);
    assert(tpose);
    for (size_t j = 0; j < sizeof(refs) / sizeof(refs[0]); j++)
    {
      GSERIALIZED *ref = geom_in(refs[j], -1);
      assert(ref);
      meos_errno_reset();
      Temporal *val = geometry_tpose_to_trgeometry(ref, tpose);
      printf("geometry_tpose_to_trgeometry(%s, %s): %s, errno %d\n", refs[j],
        poses[i], val ? "a value" : "NULL", meos_errno());
      assert((val != NULL) == (j == 0));
      assert((meos_errno() == 0) == (j == 0));
      meos_errno_reset();
      if (val)
        meos_free(val);
      meos_free(ref);
    }
    Temporal *infval = geometry_tpose_to_trgeometry(infinite, tpose);
    assert(infval == NULL);
    assert(meos_errno() != 0);
    meos_errno_reset();
    meos_free(tpose);
  }
  meos_free(infinite);

  meos_free(trgeo);
  meos_free(tint);

  /* Finalize MEOS */
  meos_free(utc);
  meos_finalize();
  return EXIT_SUCCESS;
}
