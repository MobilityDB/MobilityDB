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
 * @brief Whether a 2D pose turns between two instants is decided exactly
 * @details A segment of 2D poses whose two angles differ turns, however small
 * the difference: the pose interpolated on it carries an angle between the
 * two, and the location of that pose on the segment, which compares the
 * angles exactly, finds it at the ratio it was interpolated at where its
 * angle is that ratio exactly, and on no segment where rounding moves it. A
 * segment whose two angles are equal does not turn.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include <meos.h>
#include <meos_pose.h>
#include <pg_timestamp.h>

#include "pose/pose.h"

/* Two days in microseconds */
#define DAYS2 ((int64) 172800000000LL)

static int failures = 0;
static int checks = 0;

static void
check(bool ok, const char *what)
{
  checks++;
  if (! ok)
  {
    failures++;
    printf("FAIL: %s\n", what);
  }
}

/* The microsecond at which a segment of two days from the instant 0 takes a
 * value strictly inside it, where the segment standing still at the value
 * meets it (#posesegms_meet), or -1 */
static int64
locate_at(const Pose *start, const Pose *end, const Pose *value)
{
  TimestampTz t;
  return posesegms_meet(&start, &end, &value, &value, 1, 0, DAYS2, &t) ?
    t : -1;
}

/* The segment from the pose at (0 0) with angle t1 to the pose at (2 0) with
 * angle t2, interpolated at the ratio 1/2 and located back */
static void
check_turn(double t1, double t2, const char *name)
{
  char msg[256];
  Pose *start = pose_make_2d(0, 0, t1, false, 0);
  Pose *end = pose_make_2d(2, 0, t2, false, 0);
  Pose *mid = posesegm_interpolate(start, end, 0.5);
  double theta = mid->data[2];
  if (t1 == t2)
  {
    snprintf(msg, sizeof(msg), "%s: equal angles keep the angle", name);
    check(theta == t1, msg);
  }
  else
  {
    snprintf(msg, sizeof(msg), "%s: the angle at 1/2 lies strictly between "
      "the two (%.17g)", name, theta);
    check(fmin(t1, t2) < theta && theta < fmax(t1, t2), msg);
  }
  /* The position at 1/2 is exact, so the pose lies on the segment where its
   * angle is the exact middle of the two, and rounding puts it off the
   * segment otherwise, as it puts an interpolated point off it */
  int64 r = locate_at(start, end, mid);
  bool middle = theta - t1 == t2 - theta;
  snprintf(msg, sizeof(msg), "%s: the pose at 1/2 is located at 1/2 where "
    "its angle is the exact middle, and not located otherwise (%lld)",
    name, (long long) r);
  check(middle ? r == DAYS2 / 2 : r < 0, msg);
  meos_free(start); meos_free(end); meos_free(mid);
}

int
main(void)
{
  meos_initialize();

  /* Turns smaller than MEOS_EPSILON, 1e-6 */
  check_turn(0.0, 1e-8, "turn of 1e-8");
  check_turn(0.0, -4e-8, "turn of -4e-8");
  check_turn(1.0, 1.0 + 1e-9, "turn of 1e-9 from 1");
  check_turn(0.25, 0.25 + 5e-7, "turn of 5e-7 from 0.25");
  check_turn(-2.0, -2.0 - 6e-8, "turn of -6e-8 from -2");
  /* Controls: a turn above 1e-6 and no turn */
  check_turn(0.0, 1e-5, "turn of 1e-5");
  check_turn(0.5, 0.5, "no turn");

  /* The same through the temporal pose: the value at the middle instant of
   * a segment turning by 1e-8 is a value the temporal pose takes */
  Temporal *temp = tpose_in("[Pose(Point(0 0), 0)@2001-01-01, "
    "Pose(Point(2 0), 0.00000001)@2001-01-03]");
  Pose *value = NULL;
  bool found = tpose_value_at_timestamptz(temp,
    timestamptz_in("2001-01-02", -1), true, &value);
  check(found && value != NULL, "tpose: a value at the middle instant");
  if (found && value)
  {
    check(value->data[2] > 0.0, "tpose: the value at the middle instant "
      "has turned");
    check(ever_eq_tpose_pose(temp, value) == 1, "tpose: the value at the "
      "middle instant is ever equal to the temporal pose");
    meos_free(value);
  }
  meos_free(temp);

  /* A pose lies on a segment where one ratio answers its position and its
   * angle: on the segment from (0 0) at angle 0 to (4 0) at angle 1, the pose
   * (2 0) at angle 1/2 lies at 1/2, and the poses 2^-30 off it in the angle
   * or in the position lie on no segment the temporal pose takes */
  Temporal *line = tpose_in("[Pose(Point(0 0), 0)@2001-01-01, "
    "Pose(Point(4 0), 1)@2001-01-03]");
  Pose *on = pose_make_2d(2, 0, 0.5, false, 0);
  Pose *off_angle = pose_make_2d(2, 0, 0.5 + 0x1p-30, false, 0);
  Pose *off_position = pose_make_2d(2 + 0x1p-30, 0, 0.5, false, 0);
  Pose *p0 = tpose_start_value(line), *p1 = tpose_end_value(line);
  check(locate_at(p0, p1, on) == DAYS2 / 2,
    "the pose on the line is located at 1/2");
  check(locate_at(p0, p1, off_angle) < 0,
    "the pose 2^-30 off the line in its angle is not located");
  check(locate_at(p0, p1, off_position) < 0,
    "the pose 2^-30 off the line in its position is not located");
  meos_free(p0); meos_free(p1);
  check(ever_eq_tpose_pose(line, on) == 1, "tpose: the pose on the line is "
    "a value it takes");
  check(ever_eq_tpose_pose(line, off_angle) == 0, "tpose: the pose off the "
    "line in its angle is no value it takes");
  check(ever_eq_tpose_pose(line, off_position) == 0, "tpose: the pose off "
    "the line in its position is no value it takes");
  meos_free(on); meos_free(off_angle); meos_free(off_position); meos_free(line);

  printf("%d/%d checks passed\n", checks - failures, checks);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
