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
 * @brief A program that tests how the hash functions of a pose of the MEOS
 * API report a null pose, and the comparisons and the restriction of a
 * temporal pose report a pose of another dimension, under the noexit error
 * handler
 * @details A public MEOS function tests its arguments at entry, so a binding
 * calling it with a null pointer receives an error it can raise in its host
 * language rather than a crash.
 *
 * The program verifies that #pose_hash_extended reports a null pose by
 * returning UINT64_MAX and setting #meos_errno, as #cbuffer_hash_extended
 * does, as #pose_hash reports one by returning UINT32_MAX, and that two equal
 * poses hash to the same value with no error left behind. It also verifies
 * that #ever_eq_tpose_pose, #teq_tpose_pose and #tpose_at_pose report a 2D
 * temporal pose of step interpolation and a 3D pose by setting #meos_errno
 * to MEOS_ERR_INVALID_ARG_VALUE (#ensure_valid_tpose_pose), and that
 * #posearr_points reports a null array and a count that is not positive, as
 * #cbufferarr_to_geom does, and answers the point of a single pose and the
 * points of two.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o pose_validity_test pose_validity_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_pose.h>

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_noexit_error_handler();

  Pose *pose1 = pose_in("Pose(Point(1 1),0.5)");
  Pose *pose2 = pose_in("Pose(Point(1 1),0.5)");
  assert(pose1); assert(pose2); assert(pose_eq(pose1, pose2));
  meos_errno_reset();

  /* A null pose is reported rather than read */
  uint64 h64 = pose_hash_extended(NULL, 1);
  printf("pose_hash_extended(NULL, 1): %llu, errno %d\n",
    (unsigned long long) h64, meos_errno());
  assert(h64 == UINT64_MAX); assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  uint32 h32 = pose_hash(NULL);
  printf("pose_hash(NULL): %u, errno %d\n", (unsigned) h32, meos_errno());
  assert(h32 == UINT32_MAX); assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* Two equal poses hash to the same value, with no error left behind */
  uint64 a = pose_hash_extended(pose1, 1), b = pose_hash_extended(pose2, 1);
  printf("pose_hash_extended(pose, 1) twice: %s, errno %d\n",
    a == b ? "equal" : "different", meos_errno());
  assert(a == b); assert(meos_errno() == 0);
  assert(pose_hash(pose1) == pose_hash(pose2)); assert(meos_errno() == 0);

  meos_free(pose1); meos_free(pose2);

  /* A 2D temporal pose and a 3D pose are of different dimensions, which the
   * comparisons report whatever the interpolation, as the restriction does */
  Temporal *step = tpose_in("Interp=Step;[Pose(Point(0 0),0)@2001-01-01, "
    "Pose(Point(2 0),0.5)@2001-01-03]");
  Pose *pose3d = pose_make_3d(1, 0, 0, 1, 0, 0, 0, false, 0);
  assert(step); assert(pose3d);
  meos_errno_reset();
  int ever = ever_eq_tpose_pose(step, pose3d);
  printf("ever_eq_tpose_pose(2D step, 3D pose): %d, errno %d\n", ever,
    meos_errno());
  assert(ever == -1); assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  Temporal *teq = teq_tpose_pose(step, pose3d);
  printf("teq_tpose_pose(2D step, 3D pose): %s, errno %d\n",
    teq ? "a value" : "NULL", meos_errno());
  assert(! teq); assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  Temporal *at = tpose_at_pose(step, pose3d);
  printf("tpose_at_pose(2D step, 3D pose): %s, errno %d\n",
    at ? "a value" : "NULL", meos_errno());
  assert(! at); assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  meos_free(step); meos_free(pose3d);

  /* The points of an array of poses */
  Pose *p1 = pose_in("Pose(Point(1 1),0.5)");
  Pose *p2 = pose_in("Pose(Point(5 5),1)");
  assert(p1); assert(p2);
  const Pose *posearr[] = { p1, p2 };
  GSERIALIZED *points = posearr_points(NULL, 2);
  printf("posearr_points(NULL, 2): %s, errno %d\n",
    points ? "a geometry" : "NULL", meos_errno());
  assert(! points); assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  points = posearr_points(posearr, 0);
  printf("posearr_points(posearr, 0): %s, errno %d\n",
    points ? "a geometry" : "NULL", meos_errno());
  assert(! points); assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  points = posearr_points(posearr, 1);
  GSERIALIZED *point = pose_to_point(p1);
  printf("posearr_points(posearr, 1): %s, errno %d\n",
    points ? "a geometry" : "NULL", meos_errno());
  assert(points && geo_same(points, point)); assert(meos_errno() == 0);
  meos_free(points); meos_free(point);
  points = posearr_points(posearr, 2);
  printf("posearr_points(posearr, 2): %d geometries, errno %d\n",
    points ? geo_num_geometries(points) : -1, meos_errno());
  assert(points && geo_num_geometries(points) == 2);
  assert(meos_errno() == 0);
  meos_free(points); meos_free(p1); meos_free(p2);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
