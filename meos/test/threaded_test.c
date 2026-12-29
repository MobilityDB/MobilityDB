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
 * @brief Concurrent stress test for MEOS thread-local state
 * @details The program calls meos_initialize() and installs the no-exit
 * error handler once, then each worker thread runs the lifecycle of a
 * thread, as doc/specs/meos-caches.md states it:
 * meos_initialize_collation() and meos_initialize_timezone() →
 * parse a unique WKT temporal point in a hot loop (exercises the
 * per-thread WKT lexer/parser globals + GMT bootstrap) →
 * read-only queries on the parsed value →
 * thread-unique meos_errno round-trip →
 * meos_finalize()
 *
 * Verifies:
 * - the threads initialize and finalize their own state concurrently
 * without racing on shared library state;
 * - WKT parsing (geometry_in / tgeompoint_in / ...) works concurrently
 * because the lwgeom flex/bison globals are now MEOS_TLS;
 * - coordinate transforms (tspatial_transform) work concurrently because
 * each thread drives PROJ through its own per-thread PJ_CONTEXT, never
 * the shared global PJ_DEFAULT_CTX;
 * - float parsing (tfloat_in, through meos_strtod) works concurrently,
 * the C-locale handle it shares being made once per process;
 * - meos_errno reads/writes remain isolated per thread;
 * - the table of time zone abbreviations every thread shares is read
 * concurrently, installed by the first thread and freed by the last;
 * - the GMT timezone bootstrap (postgres/timezone/localtime.c) is
 * no longer racy under concurrent first-use.
 *
 * Build (Linux, after `cmake --install` to a prefix):
 * @code
 * gcc -Wall -g -O2 -I<prefix>/include -pthread \
 * -o threaded_test threaded_test.c -L<prefix>/lib -lmeos
 * ./threaded_test 8 5000   # 8 threads, 5000 iterations each
 * @endcode
 *
 * Run under TSan for race detection: rebuild MEOS and the test with
 * `-fsanitize=thread`.
 */

#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
#include <pg_timestamp.h>

/* ThreadSanitizer reports a race in the PROJ library that the C++ standard
 * rules out, because the edge ordering it lies in a library TSan does not see
 * into. `pj_get_relative_share_proj` (PROJ src/filemanager.cpp) answers from a
 * function-local static, whose initialization C++11 runs once and orders
 * before every later read; the guard doing so lives in libproj, which the
 * build of this test leaves uninstrumented, so TSan sees the write of the
 * initialization against the reads of the cached string and reports them as
 * concurrent. Compiling PROJ 9.8.1 with `-fsanitize=thread` and running this
 * program against it answers clean, which is how the report is read as a blind
 * spot rather than a race: the same MEOS library and the same program report
 * it with the distributed PROJ and never with the instrumented one. The
 * pattern names that one function, so a race anywhere else in PROJ, or one
 * MEOS reaches through it, is still reported.
 *
 * The suppression travels with the program rather than with the command that
 * runs it, so every caller -- the workflow, a local run -- reads the same one.
 */
#if defined(__SANITIZE_THREAD__)
#define MEOS_THREAD_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define MEOS_THREAD_SANITIZER 1
#endif
#endif

#if defined(MEOS_THREAD_SANITIZER)
const char *__tsan_default_suppressions(void);

const char *
__tsan_default_suppressions(void)
{
  return "race:pj_get_relative_share_proj\n";
}
#endif /* ThreadSanitizer */

typedef struct
{
  int id;
  int iters;
  atomic_int errors;
} worker_arg;

static void *
worker(void *arg)
{
  worker_arg *w = (worker_arg *) arg;
  char wkt[256];

  /* Each thread initializes its own collation and time zone, the program
   * having initialized MEOS once in main */
  meos_initialize_collation();
  meos_initialize_timezone("UTC");
  /* MSK, which the shared table of abbreviations looks up in Europe/Moscow */
  TimestampTz msk_utc = timestamptz_in("2001-01-15 09:00:00+00", -1);

  /* Each thread uses a coordinate set that's unique to its id; if WKT
   * parsing were still process-shared, parse states would collide and
   * we'd see corrupted geometries or random parse failures. */
  /* Three geographic source CRS x 60 UTM zones x 2 hemispheres = 360 distinct
   * (from,to) pairs, exceeding the 128-item per-thread transform cache so every
   * iteration re-creates a PROJ transform and concurrent workers continually
   * hammer the PJ context. Each source point sits at the central meridian of
   * its target UTM zone, so the projection stays in-domain (no spurious
   * errors). */
  static const int src_srid[3] = { 4326, 4269, 4267 };

  for (int i = 0; i < w->iters; i++)
  {
    int zone = (i + w->id) % 60 + 1;          /* UTM zone 1..60 */
    bool north = ((i + w->id) & 1) != 0;
    double lon = -177.0 + 6.0 * (zone - 1);   /* central meridian of the zone */
    double lat = north ? 45.0 : -45.0;
    int srid_from = src_srid[(i + w->id) % 3];
    int srid_to = (north ? 32600 : 32700) + zone;

    snprintf(wkt, sizeof(wkt),
      "SRID=%d;[POINT(%.3f %.3f)@2024-01-01, POINT(%.3f %.3f)@2024-01-02]",
      srid_from, lon, lat, lon + 0.1, lat + 0.1);

    Temporal *t = (Temporal *) tgeompoint_in(wkt);
    if (! t)
    {
      atomic_fetch_add(&w->errors, 1);
      continue;
    }

    /* Read-only queries that hit per-thread caches. */
    if (tspatial_srid(t) < 0)
      atomic_fetch_add(&w->errors, 1);
    if (temporal_num_instants(t) <= 0)
      atomic_fetch_add(&w->errors, 1);

    /* Transform through PROJ on the per-thread PJ context. A shared global
     * PJ context would race on its proj.db handle here. */
    Temporal *tproj = tspatial_transform(t, srid_to);
    if (! tproj)
      atomic_fetch_add(&w->errors, 1);
    else
      meos_free(tproj);

    meos_free(t);

    /* Parse a float, whose C-locale handle (meos_strtod) every thread
     * shares, and read it back. */
    snprintf(wkt, sizeof(wkt), "%d.5@2024-01-01", i);
    Temporal *tf = tfloat_in(wkt);
    if (! tf || tfloat_start_value(tf) != i + 0.5)
      atomic_fetch_add(&w->errors, 1);
    meos_free(tf);

    /* Read a timestamp through the abbreviation table every thread shares */
    if (timestamptz_in("2001-01-15 12:00:00 MSK", -1) != msk_utc)
      atomic_fetch_add(&w->errors, 1);

    /* Verify per-thread errno isolation in the same hot loop. */
    int marker = w->id * 1000003 + i;
    meos_errno_set(marker);
    if (meos_errno() != marker)
      atomic_fetch_add(&w->errors, 1);
    meos_errno_reset();
  }

  meos_finalize();
  return NULL;
}

int
main(int argc, char **argv)
{
  int nthreads = (argc > 1) ? atoi(argv[1]) : 4;
  int iters = (argc > 2) ? atoi(argv[2]) : 1000;

  if (nthreads <= 0 || iters <= 0)
  {
    fprintf(stderr, "Usage: %s <nthreads> <iters>\n", argv[0]);
    return 2;
  }

  pthread_t *tids = calloc((size_t) nthreads, sizeof(pthread_t));
  worker_arg *args = calloc((size_t) nthreads, sizeof(worker_arg));
  if (! tids || ! args)
  {
    fprintf(stderr, "alloc failed\n");
    return 2;
  }

  /* MEOS and its error handler once for the process: a failing call answers
   * NULL and is counted, rather than ending the process, as in every host
   * binding MEOS */
  meos_initialize();
  meos_initialize_noexit_error_handler();

  for (int i = 0; i < nthreads; i++)
  {
    args[i].id = i;
    args[i].iters = iters;
    atomic_init(&args[i].errors, 0);
    if (pthread_create(&tids[i], NULL, worker, &args[i]) != 0)
    {
      fprintf(stderr, "pthread_create failed for thread %d\n", i);
      return 2;
    }
  }

  int total_errors = 0;
  for (int i = 0; i < nthreads; i++)
  {
    pthread_join(tids[i], NULL);
    total_errors += atomic_load(&args[i].errors);
  }

  free(tids);
  free(args);
  meos_finalize();

  printf("threaded_test: %d threads x %d iters, %d errors\n",
    nthreads, iters, total_errors);
  return total_errors == 0 ? 0 : 1;
}
