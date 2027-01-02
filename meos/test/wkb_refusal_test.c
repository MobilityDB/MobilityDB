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
 * @brief A program that reads values from a WKB whose bytes are changed
 * @details The bytes of a WKB are input. A flags byte that states no dimension
 * is refused, as is a network point whose route does not exist or whose
 * position is not between 0 and 1. A value read from its own WKB is the value,
 * and each of its shorter prefixes is refused.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o wkb_refusal_test wkb_refusal_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_npoint.h>
#include <meos_pointcloud.h>
#include <meos_pose.h>

/* Position of the flags byte, after the endian flag and the type */
#define FLAGS_POS 3

/* Check that a WKB is refused with an error */
static void
check_refused(const char *name, void *result)
{
  if (result || meos_errno() == MEOS_SUCCESS)
    printf("%s: answer %p, error %d\n", name, result, meos_errno());
  assert(! result && meos_errno() != MEOS_SUCCESS);
  meos_errno_reset();
}

/* Read a value from its WKB, from each prefix of it, and with a flags byte that
 * states no dimension */
#define CHECK_WKB(type, text) \
  do { \
    void *value = type##_in(text); \
    size_t size; \
    uint8 *wkb = type##_as_wkb(value, 0, &size); \
    void *copy = type##_from_wkb(wkb, size); \
    assert(value && copy && type##_eq(value, copy)); \
    free(copy); \
    for (size_t i = 1; i < size; i++) \
      check_refused(#type " cut", type##_from_wkb(wkb, i)); \
    wkb[FLAGS_POS] = 0; \
    check_refused(#type " without dimension", type##_from_wkb(wkb, size)); \
    printf("%s: %zu bytes\n", text, size); \
    free(wkb); free(value); \
  } while (0)

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();

  CHECK_WKB(tbox, "TBOXFLOAT XT([1,2],[2001-01-01,2001-01-02])");
  CHECK_WKB(tbox, "TBOX T([2001-01-01,2001-01-02])");
  CHECK_WKB(stbox, "STBOX X((1,1),(2,2))");
  CHECK_WKB(stbox, "STBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])");
  CHECK_WKB(pose, "Pose(Point(1 1),0.5)");
  CHECK_WKB(posechain, "PoseChain(Pose(Point(1 1),0.5),Pose(Point(2 2),0.25))");
  /* The box of a point cloud names a registered schema */
  PCDimensionSpec dims[2] = {
    { "X", NULL, 1, "double", 1, 0, true },
    { "Y", NULL, 2, "double", 1, 0, true }
  };
  assert(meos_pc_schema_register_dims(1, 0, "none", dims, 2));
  CHECK_WKB(tpcbox, "TPCBOX(XT(((1,1),(3,3)),[2001-01-01,2001-01-02]), 1)");
  CHECK_WKB(npoint, "NPoint(1,0.5)");
  CHECK_WKB(nsegment, "NSegment(1,0.25,0.5)");

  /* The WKB of a network point ends with its route and its position */
  Npoint *np = npoint_in("NPoint(1,0.5)");
  size_t size;
  uint8 *wkb = npoint_as_wkb(np, 0, &size);
  const double positions[] = {5.0, -0.5};
  for (int i = 0; i < 2; i++)
  {
    memcpy(wkb + size - sizeof(double), &positions[i], sizeof(double));
    check_refused("position", npoint_from_wkb(wkb, size));
  }
  free(wkb);
  wkb = npoint_as_wkb(np, 0, &size);
  int64 rid = 999999999;
  memcpy(wkb + size - sizeof(double) - sizeof(int64), &rid, sizeof(int64));
  check_refused("route", npoint_from_wkb(wkb, size));
  free(wkb);

  /* The same for the network points of a set */
  Set *set = npointset_in("{\"NPoint(1,0.25)\", \"NPoint(1,0.5)\"}");
  wkb = set_as_wkb(set, 0, &size);
  memcpy(wkb + size - sizeof(double), &positions[0], sizeof(double));
  check_refused("position in a set", set_from_wkb(wkb, size));
  free(wkb); free(set); free(np);

  meos_finalize();
  return EXIT_SUCCESS;
}
