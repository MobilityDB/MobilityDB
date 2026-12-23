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
 * @brief Test that every thread reads the point cloud schemas any thread
 * registers as their dimensions
 * @details The main thread registers pcid 7 with SRID 4326 and the dimensions
 * X, Y and Z; a worker thread, which keeps the schemas it reads in a cache of
 * its own, reads that SRID and three dimensions. The main thread then
 * registers pcid 7 again with SRID 3857 and a fourth dimension M while the
 * worker waits, and the worker reads SRID 3857 and four dimensions. The
 * worker then registers pcid 8 with SRID 5676, and the main thread reads it.
 * The main thread then clears the schemas, and the worker reads no schema of
 * pcid 7 or pcid 8.
 */

#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_pointcloud.h>

/* The dimensions of the schemas, the first three stated by every one */
static PCDimensionSpec DIMS[4] = {
  { "X", NULL, 1, "int32_t", 0.01, 0, true },
  { "Y", NULL, 2, "int32_t", 0.01, 0, true },
  { "Z", NULL, 3, "int32_t", 0.01, 0, true },
  { "M", NULL, 4, "double", 1, 0, true }
};

/* The step the two threads have reached, each waiting for its own */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t moved = PTHREAD_COND_INITIALIZER;
static int step = 0;

static int failures = 0;

static void
wait_step(int want)
{
  pthread_mutex_lock(&lock);
  while (step != want)
    pthread_cond_wait(&moved, &lock);
  pthread_mutex_unlock(&lock);
}

static void
next_step(void)
{
  pthread_mutex_lock(&lock);
  step++;
  pthread_cond_broadcast(&moved);
  pthread_mutex_unlock(&lock);
}

/* The failures are counted under the lock, as both threads count them */
static void
report(bool ok, const char *who, const char *what, int32 srid, int32 ndims)
{
  pthread_mutex_lock(&lock);
  if (! ok)
    failures++;
  printf("%s %s, %s: SRID %d, %d dimensions\n", ok ? "ok  " : "FAIL", who,
    what, srid, ndims);
  pthread_mutex_unlock(&lock);
}

static void
check(const char *who, const char *what, uint32 pcid, int32 want_srid,
  int32 want_ndims)
{
  int32 srid = meos_pc_schema_srid(pcid);
  int32 ndims = meos_pc_schema_ndims(pcid);
  report(srid == want_srid && ndims == want_ndims, who, what, srid, ndims);
}

static void *
worker(void *arg)
{
  (void) arg;
  /* The thread initializes its own collation, the program having initialized
   * MEOS and its error handler once in main */
  meos_initialize_collation();
  wait_step(1);
  check("worker", "pcid 7 the main thread registers", 7, 4326, 3);
  next_step();
  wait_step(3);
  check("worker", "pcid 7 the main thread registers again", 7, 3857, 4);
  bool registered = meos_pc_schema_register_dims(8, 5676, NULL, DIMS, 3);
  report(registered, "worker", "pcid 8 registered", 5676, 3);
  next_step();
  wait_step(5);
  /* A pcid with no schema is not an error for these two questions */
  check("worker", "pcid 7 once the main thread clears", 7, SRID_INVALID, -1);
  check("worker", "pcid 8 once the main thread clears", 8, SRID_INVALID, -1);
  meos_finalize();
  return NULL;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();
  if (! meos_pc_schema_register_dims(7, 4326, "none", DIMS, 3))
    return 1;
  pthread_t tid;
  if (pthread_create(&tid, NULL, worker, NULL) != 0)
    return 1;
  next_step();                                  /* 1: the worker reads 7 */
  wait_step(2);
  if (! meos_pc_schema_register_dims(7, 3857, "none", DIMS, 4))
    return 1;
  next_step();                                  /* 3: the worker reads 7 */
  wait_step(4);
  check("main", "pcid 8 the worker registers", 8, 5676, 3);
  meos_pc_schema_clear();
  next_step();                                  /* 5: the worker reads none */
  pthread_join(tid, NULL);
  meos_finalize();

  printf("%d failure(s)\n", failures);
  return failures ? 1 : 0;
}
