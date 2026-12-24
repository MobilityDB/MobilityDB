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
 * @brief A program that tests the pluggable allocator hook of the MEOS API
 * @details It installs, through #meos_initialize_allocator and before
 * #meos_initialize, an allocator that knows the blocks it hands out, and keeps
 * it until after #meos_finalize, as a program installing its own allocator
 * does. Every case frees its results with #meos_free and checks that the
 * allocator serves them, frees no block it did not serve and gets back every
 * byte the case asked for: a temporal value, the geometries liblwgeom builds,
 * the text of a 3D box and a lookup of a named time zone. A transformation
 * keeps the projection it reads from `spatial_ref_sys.csv` until
 * #meos_finalize, which then gives back every byte the allocator served over
 * the whole run, the caches #meos_initialize builds included.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o allocator_test allocator_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_pose.h>

/*
 * Owning allocator. It records every pointer it hands out in an open-addressing
 * table, so that a free of a pointer it never allocated, as a host allocator
 * that owns its blocks would see it, is counted rather than released blindly.
 */
#define OWN_SLOTS (1 << 16)
#define OWN_TOMB ((void *) 1)
static void *own_slot[OWN_SLOTS];
static size_t own_live = 0;
static long own_served = 0;
static long own_foreign = 0;

static size_t
own_hash(void *p)
{
  return (size_t) ((((uintptr_t) p) >> 4) * 11400714819323198485ull) &
    (OWN_SLOTS - 1);
}

static void
own_put(void *p)
{
  size_t i = own_hash(p);
  while (own_slot[i] && own_slot[i] != OWN_TOMB)
    i = (i + 1) & (OWN_SLOTS - 1);
  own_slot[i] = p;
  own_live += malloc_usable_size(p);
  own_served++;
}

/* Forget a pointer the allocator handed out; count one it never did */
static void
own_take(void *p)
{
  for (size_t i = own_hash(p); own_slot[i]; i = (i + 1) & (OWN_SLOTS - 1))
  {
    if (own_slot[i] == p)
    {
      own_slot[i] = OWN_TOMB;
      own_live -= malloc_usable_size(p);
      return;
    }
  }
  own_foreign++;
}

static void *
owning_malloc(size_t size)
{
  void *p = malloc(size);
  if (p)
    own_put(p);
  return p;
}

static void *
owning_realloc(void *ptr, size_t size)
{
  if (ptr)
    own_take(ptr);
  void *p = realloc(ptr, size);
  if (p)
    own_put(p);
  return p;
}

static void
owning_free(void *ptr)
{
  if (ptr)
  {
    own_take(ptr);
    free(ptr);
  }
}

/* A temporal value read and written as text */
static void
case_tint_in_out(void)
{
  size_t size_out;
  Temporal *temp = tint_in("[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]");
  char *out = temporal_out(temp, 0, &size_out);
  assert(out != NULL);
  meos_free(out); meos_free(temp);
}

/* Geometry operations whose objects liblwgeom builds */
static void
geo_case_pose_distance(void)
{
  Pose *pose1 = pose_make_2d(1, 1, 0.5, false, 0);
  Pose *pose2 = pose_make_2d(4, 5, 0, false, 0);
  double dist = distance_pose_pose(pose1, pose2);
  assert(dist == 5.0);
  meos_free(pose1); meos_free(pose2);
}

static void
geo_case_pose_to_point(void)
{
  Pose *pose = pose_make_3d(1, 2, 3, 1, 0, 0, 0, false, 0);
  GSERIALIZED *gs = pose_to_point(pose);
  assert(gs != NULL);
  meos_free(gs); meos_free(pose);
}

static void
geo_case_geom_in_out(void)
{
  GSERIALIZED *gs = geom_in("Linestring(1 1,2 2,3 1)", -1);
  size_t size_out;
  char *hexwkb = geo_out(gs, &size_out);
  char *wkt = geo_as_text(gs, 6, &size_out);
  assert(hexwkb != NULL && wkt != NULL);
  meos_free(wkt); meos_free(hexwkb); meos_free(gs);
}

static void
geo_case_trajectory(void)
{
  Temporal *temp = tgeompoint_in(
    "[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02, Point(3 1)@2001-01-03]");
  GSERIALIZED *traj = tpoint_trajectory(temp, false);
  assert(traj != NULL);
  meos_free(traj); meos_free(temp);
}

static void
geo_case_gaps_by_distance(void)
{
  TInstant *instants[3];
  const char *wkt[3] = {"Point(1 1)", "Point(2 1)", "Point(20 1)"};
  const char *ts[3] = {"2001-01-01", "2001-01-02", "2001-01-03"};
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *gs = geom_in(wkt[i], -1);
    instants[i] = tpointinst_make(gs, timestamptz_in(ts[i], -1));
    meos_free(gs);
  }
  TSequenceSet *ss = tsequenceset_make_gaps(instants, 3, LINEAR, NULL, 5.0);
  assert(ss != NULL && temporal_num_sequences((Temporal *) ss) == 2);
  meos_free(ss);
  for (int i = 0; i < 3; i++)
    meos_free(instants[i]);
}

/* The text of a 3D box */
static void
geo_case_box3d_out(void)
{
  size_t size_out;
  BOX3D *box = box3d_make(1, 2, 3, 4, 5, 6, 0);
  char *out = box3d_out(box, 6, &size_out);
  assert(out != NULL);
  meos_free(out); meos_free(box);
}

/* A time zone named in a timestamp, which the time zone cache keeps */
static void
case_named_timezone(void)
{
  size_t size_out;
  TimestampTz t = timestamptz_in("2001-06-01 12:00:00 Europe/Brussels", -1);
  char *out = timestamptz_out(t, &size_out);
  assert(out != NULL);
  meos_free(out);
}

/* A transformation, whose projection the cache keeps until meos_finalize */
static void
geo_case_transform(void)
{
  GSERIALIZED *gs = geom_in("SRID=4326;Point(4.35 50.85)", -1);
  GSERIALIZED *res = geo_transform(gs, 3857);
  assert(res != NULL);
  meos_free(res); meos_free(gs);
}

/* Main program */
int main(void)
{
  /* The allocator of the program, installed before MEOS allocates anything
   * and kept until MEOS has freed everything */
  meos_initialize_allocator(owning_malloc, owning_realloc, owning_free);
  meos_initialize();
  meos_initialize_timezone("UTC");
  /* meos_initialize keeps the allocator of the program */
  assert(own_served > 0);

  printf("****************************************************************\n");
  printf("* Allocator hook *\n");
  printf("****************************************************************\n");

  /* Each case frees what it allocates, so the allocator gets back every byte
   * it served for the case */
  struct { const char *name; void (*fn)(void); } cases[] = {
    {"tint_in, temporal_out", case_tint_in_out},
    {"distance_pose_pose", geo_case_pose_distance},
    {"pose_to_point", geo_case_pose_to_point},
    {"geom_in, geo_out, geo_as_text", geo_case_geom_in_out},
    {"tpoint_trajectory", geo_case_trajectory},
    {"tsequenceset_make_gaps by distance", geo_case_gaps_by_distance},
    {"box3d_out", geo_case_box3d_out},
  };
  int ncases = (int) (sizeof(cases) / sizeof(cases[0]));
  /* A first run fills the caches the cases read, which live until
   * meos_finalize */
  for (int i = 0; i < ncases; i++)
    cases[i].fn();
  for (int i = 0; i < ncases; i++)
  {
    long served0 = own_served;
    size_t live0 = own_live;
    cases[i].fn();
    printf("%s: %ld block(s) served, %ld foreign free(s), %zu byte(s) left\n",
      cases[i].name, own_served - served0, own_foreign, own_live - live0);
    assert(own_served > served0);
    assert(own_foreign == 0);
    assert(own_live == live0);
  }

  /* Cases filling a cache that lives until meos_finalize */
  case_named_timezone();
  geo_case_transform();
  printf("named time zone, geo_transform: %ld foreign free(s)\n",
    own_foreign);
  assert(own_foreign == 0);

  /* meos_finalize gives back every byte the allocator served */
  meos_finalize();
  printf("meos_finalize: %ld block(s) served, %ld foreign free(s), "
    "%zu byte(s) left\n", own_served, own_foreign, own_live);
  assert(own_foreign == 0);
  assert(own_live == 0);
  printf("The allocator of the program serves and gets back every block: OK\n");
  printf("****************************************************************\n");

  return 0;
}
