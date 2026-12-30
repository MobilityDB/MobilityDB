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
 * @brief Test which value the append functions consume
 * @details #temporal_append_tinstant and #temporal_append_tsequence consume
 * the temporal value they append to exactly when `expand` is true: the value
 * they answer then replaces it, so that the caller frees the answer alone.
 * When `expand` is false, or when the append is refused, the value stays that
 * of the caller. The program counts the blocks that the allocator installed
 * through #meos_initialize_allocator has served and not received back, and
 * verifies that a caller following this rule leaves none, for a temporal value
 * of every subtype and for a temporal rigid geometry.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o append_consumed_test append_consumed_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_rgeo.h>

/* Number of blocks served and not received back */
static long live = 0;

static void *
counting_malloc(size_t size)
{
  void *result = malloc(size);
  if (result)
    live++;
  return result;
}

static void *
counting_realloc(void *ptr, size_t size)
{
  void *result = realloc(ptr, size);
  if (! ptr && result)
    live++;
  return result;
}

static void
counting_free(void *ptr)
{
  if (ptr)
    live--;
  free(ptr);
}

/* Append to a value and free what the caller holds after the call */
static void
append(Temporal *(*input)(const char *), const char *value, const char *next,
  bool instant, bool expand, bool refused)
{
  Temporal *temp = input(value);
  Temporal *temp1 = input(next);
  assert(temp); assert(temp1);
  meos_errno_reset();
  Temporal *result = instant ?
    temporal_append_tinstant(temp, (TInstant *) temp1, LINEAR, 0.0, NULL,
      expand) :
    temporal_append_tsequence(temp, (TSequence *) temp1, expand);
  assert((result == NULL) == refused);
  if (! expand || refused)
    meos_free(temp);
  meos_free(temp1);
  if (result)
    meos_free(result);
  return;
}

/* Verify that an append leaves no block, with and without expansion */
static void
check(const char *what, Temporal *(*input)(const char *), const char *value,
  const char *next, bool instant, bool refused)
{
  for (int expand = 0; expand < 2; expand++)
  {
    /* The first call fills the caches that last until #meos_finalize */
    append(input, value, next, instant, expand, refused);
    long before = live;
    append(input, value, next, instant, expand, refused);
    printf("%s, expand %d: %ld blocks left\n", what, expand, live - before);
    assert(live == before);
  }
  return;
}

#define RIGID "Polygon((0 0,1 0,1 1,0 0));"

/* Main program */
int main(void)
{
  meos_initialize_allocator(counting_malloc, counting_realloc, counting_free);
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  check("an instant to an instant", tfloat_in, "1@2001-01-01",
    "2@2001-01-02", true, false);
  check("an instant to a sequence", tfloat_in,
    "[1@2001-01-01, 2@2001-01-02]", "5@2001-01-03", true, false);
  check("an instant to a sequence set", tfloat_in,
    "{[1@2001-01-01, 2@2001-01-02], [3@2001-01-04, 4@2001-01-05]}",
    "9@2001-01-06", true, false);
  check("an instant before the end of a sequence", tfloat_in,
    "[1@2001-01-01, 2@2001-01-03]", "5@2001-01-02", true, true);
  check("a sequence to an instant", tfloat_in, "1@2001-01-01",
    "[2@2001-01-02, 5@2001-01-03]", false, false);
  check("a sequence to a sequence", tfloat_in,
    "[1@2001-01-01, 2@2001-01-02]", "[5@2001-01-03, 7@2001-01-04]", false,
    false);
  check("a sequence to a sequence it continues", tfloat_in,
    "[1@2001-01-01, 2@2001-01-02]", "(2@2001-01-02, 7@2001-01-04]", false,
    false);
  check("a sequence to a sequence set", tfloat_in,
    "{[1@2001-01-01, 2@2001-01-02], [3@2001-01-04, 4@2001-01-05]}",
    "[5@2001-01-06, 7@2001-01-07]", false, false);
  check("a sequence before the end of a sequence", tfloat_in,
    "[1@2001-01-01, 2@2001-01-03]", "[5@2001-01-02, 7@2001-01-04]", false,
    true);
  check("an instant to a temporal rigid geometry", trgeometry_in,
    RIGID "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 1),0)@2001-01-02]",
    RIGID "Pose(Point(5 1),0)@2001-01-03", true, false);
  check("a sequence to a temporal rigid geometry", trgeometry_in,
    RIGID "[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 1),0)@2001-01-02]",
    RIGID "[Pose(Point(5 1),0)@2001-01-03, Pose(Point(7 1),0)@2001-01-04]",
    false, false);

  meos_finalize();
  printf("append_consumed_test: OK\n");
  return 0;
}
