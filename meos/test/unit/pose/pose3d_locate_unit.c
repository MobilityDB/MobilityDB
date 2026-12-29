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
 * @brief Whether a 3D pose lies on a segment whose position stands still is
 * decided exactly on its quaternion, #posesegms_meet and #ever_eq_tpose_pose
 * @details A 3D pose segment turns its quaternion from q1 to q2 about one
 * axis at one rate by #posesegm_interpolate, at every angle. A segment whose
 * position stands still therefore takes a pose where its quaternion turns
 * from q1 about that axis, in its direction, by less than the segment's
 * angle, a question of signs of the input doubles. On a segment turning about
 * the X axis from q1 = (1, 0, 0, 0), by 0.02 and by 0.5, the quaternion at
 * half the angle is taken, while the quaternion at the same angle to q1 but
 * rotated off the axis, and the one past the end, are not.
 * The quaternions are the doubles of (cos a, sin a cos b, sin a sin b, 0),
 * whose norm lies within the tolerance #pose_make_3d keeps a quaternion
 * unchanged at, so the poses hold exactly these doubles.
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

/* The pose at (1 2 3) whose quaternion turns by a about an axis b off the X
 * axis in the plane of X and Y */
static Pose *
pose_at(double a, double b)
{
  return pose_make_3d(1, 2, 3, cos(a), sin(a) * cos(b), sin(a) * sin(b), 0,
    false, 0);
}

/* The cases of a segment at rest in its position turning by angle about the
 * X axis */
static void
check_turn(double angle, const char *name)
{
  char msg[256];
  Pose *start = pose_at(0, 0), *end = pose_at(angle, 0);
  Pose *half = pose_at(angle / 2, 0), *off = pose_at(angle / 2, 0.5);
  Pose *past = pose_at(angle * 1.5, 0);
  snprintf(msg, sizeof(msg), "%s: the quaternion at half the angle is "
    "located", name);
  check(locate_at(start, end, half) > 0, msg);
  snprintf(msg, sizeof(msg), "%s: the quaternion at the same angle off the "
    "plane is not located", name);
  check(locate_at(start, end, off) < 0, msg);
  snprintf(msg, sizeof(msg), "%s: the quaternion past the end is not "
    "located", name);
  check(locate_at(start, end, past) < 0, msg);
  /* The same through the temporal pose of the segment */
  TimestampTz t0 = timestamptz_in("2001-01-01", -1);
  TimestampTz t1 = timestamptz_in("2001-01-03", -1);
  TInstant *inst[2] = {tposeinst_make(start, t0), tposeinst_make(end, t1)};
  Temporal *seq = (Temporal *) tsequence_make(inst, 2, true, true, LINEAR,
    false);
  snprintf(msg, sizeof(msg), "%s: tpose: the quaternion at half the angle is "
    "a value it takes", name);
  check(ever_eq_tpose_pose(seq, half) == 1, msg);
  snprintf(msg, sizeof(msg), "%s: tpose: the quaternion off the plane is no "
    "value it takes", name);
  check(ever_eq_tpose_pose(seq, off) == 0, msg);
  meos_free(seq); meos_free(inst[0]); meos_free(inst[1]);
  meos_free(start); meos_free(end); meos_free(half); meos_free(off); meos_free(past);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  /* A small turn and a larger one, both at one rate */
  check_turn(0.02, "turn of 0.02");
  check_turn(0.5, "turn of 0.5");

  /* A half turn of 180 degrees about X, from (1, 0, 0, 0) to (0, 1, 0, 0),
   * the position moving from (0 0 0) to (2 0 0): the quaternion (c, c, 0, 0),
   * c the double nearest sqrt(1/2), turns by exactly half the angle whatever
   * the rounding of c, so the pose at (1 0 0) lies on the segment at 1/2,
   * and the same quaternion at (0.5 0 0), a quarter of the way, does not */
  double c = sqrt(0.5);
  Pose *h0 = pose_make_3d(0, 0, 0, 1, 0, 0, 0, false, 0);
  Pose *h1 = pose_make_3d(2, 0, 0, 0, 1, 0, 0, false, 0);
  Pose *hmid = pose_make_3d(1, 0, 0, c, c, 0, 0, false, 0);
  Pose *hquarter = pose_make_3d(0.5, 0, 0, c, c, 0, 0, false, 0);
  check(locate_at(h0, h1, hmid) == DAYS2 / 2, "half turn: the quaternion at "
    "half the turn lies on the segment at 1/2");
  check(locate_at(h0, h1, hquarter) < 0, "half turn: the same "
    "quaternion a quarter of the way lies on no segment");
  meos_free(h0); meos_free(h1); meos_free(hmid); meos_free(hquarter);
  printf("%d/%d checks passed\n", checks - failures, checks);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
