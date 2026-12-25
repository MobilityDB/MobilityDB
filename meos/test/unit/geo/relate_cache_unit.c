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
 * @brief Test of the cache of the spatial relationships
 * @details MEOS keeps the edges of a geometry that is asked about again. The
 * program installs an allocator that counts the bytes in use, and tests that
 * - every answer is right, whether the geometry is kept, dropped or read again;
 * - geometries whose coordinates are round numbers are kept;
 * - the cache stays below its limit in bytes (#RELATE_CTX_CACHE_MEMORY);
 * - a geometry that is larger than the limit is kept while every question is
 *   about it, instead of being read again each time;
 * - #meos_finalize_relate frees all of it.
 *
 * The geometries are combs: a rectangle of which the upper side is a row of
 * teeth, so all the coordinates are integers and the answers are known.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

/* The limit in meos/src/geo/geo_funcs.c */
#define MB ((size_t) 1024 * 1024)
#define LIMIT (128 * MB)

/*****************************************************************************
 * An allocator that counts the bytes in use, which it writes before each block
 *****************************************************************************/

#define HEAD 16

static size_t used = 0;       /* Bytes in use */
static size_t allocated = 0;  /* Bytes allocated since the start */

static void *
count_malloc(size_t size)
{
  char *block = malloc(size + HEAD);
  if (! block)
    return NULL;
  memcpy(block, &size, sizeof(size_t));
  used += size;
  allocated += size;
  return block + HEAD;
}

static void
count_free(void *ptr)
{
  if (! ptr)
    return;
  size_t size;
  memcpy(&size, (char *) ptr - HEAD, sizeof(size_t));
  used -= size;
  free((char *) ptr - HEAD);
  return;
}

static void *
count_realloc(void *ptr, size_t size)
{
  if (! ptr)
    return count_malloc(size);
  size_t old;
  memcpy(&old, (char *) ptr - HEAD, sizeof(size_t));
  void *result = count_malloc(size);
  if (! result)
    return NULL;
  memcpy(result, ptr, old < size ? old : size);
  count_free(ptr);
  return result;
}

/*****************************************************************************/

static int failures = 0;
static int checks = 0;

static void
check(bool ok, const char *what, double value)
{
  checks++;
  if (! ok)
  {
    failures++;
    printf("FAIL %s: %.1f\n", what, value);
  }
  return;
}

/* Return a comb of n teeth whose lower left corner is (0, base), as a polygon
 * or in a collection with a square that overlaps its left side */
static GSERIALIZED *
comb(int n, int base, bool collection)
{
  char *wkt = malloc((size_t) n * 32 + 200), *p = wkt;
  p += sprintf(p, "%sPOLYGON((0 %d,%d %d",
    collection ? "GEOMETRYCOLLECTION(" : "", base, n, base);
  for (int x = n; x >= 0; x--)
    p += sprintf(p, ",%d %d", x, base + 10 + x % 2);
  p += sprintf(p, ",0 %d))", base);
  if (collection)
    sprintf(p, ",POLYGON((-2 %d,2 %d,2 %d,-2 %d,-2 %d)))", base + 1, base + 1,
      base + 3, base + 3, base + 1);
  GSERIALIZED *result = geom_in(wkt, -1);
  free(wkt);
  return result;
}

/* Ask whether a comb contains a line inside it */
static void
ask_inside(const GSERIALIZED *geom, int base)
{
  char wkt[100];
  sprintf(wkt, "LINESTRING(1 %d,3 %d)", base + 5, base + 10);
  GSERIALIZED *inside = geom_in(wkt, -1);
  check(geom_contains(geom, inside), "contains the line inside", base);
  meos_free(inside);
  return;
}

/* Ask three questions about a comb: about a line inside it, about a line from
 * a tooth to the next, which leaves it in between, and for a matrix, which
 * reads the union of the members of a collection */
static void
ask(const GSERIALIZED *geom, int base)
{
  ask_inside(geom, base);
  char wkt[100];
  sprintf(wkt, "LINESTRING(1 %d,3 %d)", base + 11, base + 11);
  GSERIALIZED *leaves = geom_in(wkt, -1);
  check(! geom_contains(geom, leaves), "contains no line that leaves", base);
  meos_free(leaves);
  sprintf(wkt, "LINESTRING(1 %d,3 %d)", base + 5, base + 6);
  GSERIALIZED *inside = geom_in(wkt, -1);
  check(geom_relate_pattern(geom, inside, "102FF1FF2"), "matrix", base);
  meos_free(inside);
  return;
}

/* Main program */
int
main(void)
{
  meos_initialize_allocator(&count_malloc, &count_realloc, &count_free);
  meos_initialize();
  enum { COUNT = 100, SMALL = 1000, TEETH = 5000, UNION = 1500,
    LARGE = 400000 };
  GSERIALIZED *geoms[COUNT];

  /* One question about each geometry in turn, twice: the second one keeps it.
   * The edges of the 100 geometries take over 30 MB */
  for (int i = 0; i < COUNT; i++)
    geoms[i] = comb(SMALL, 20 * i, false);
  size_t before = used;
  for (int round = 0; round < 2; round++)
    for (int i = 0; i < COUNT; i++)
      ask_inside(geoms[i], 20 * i);
  check(used - before > 25 * MB, "MB kept for 100 geometries",
    (double) (used - before) / MB);
  meos_finalize_relate();
  for (int i = 0; i < COUNT; i++)
    meos_free(geoms[i]);

  /* Geometries that take more than the limit when all are kept. Every third one
   * is a collection */
  for (int i = 0; i < COUNT; i++)
    geoms[i] = i % 3 ? comb(TEETH, 20 * i, false) : comb(UNION, 20 * i, true);
  before = used;
  size_t most = 0;
  for (int round = 0; round < 2; round++)
    for (int i = 0; i < COUNT; i++)
    {
      ask(geoms[i], 20 * i);
      if (used - before > most)
        most = used - before;
    }
  check(most < LIMIT + 5 * MB, "MB in use at most", (double) most / MB);
  check(most > LIMIT / 2, "MB kept at most", (double) most / MB);

  /* A geometry that takes more than the limit by itself. Each question about
   * it would allocate over 130 MB for its edges if it were not kept */
  GSERIALIZED *large = comb(LARGE, 0, false);
  ask(large, 0);
  ask(large, 0);
  size_t start = allocated;
  for (int i = 0; i < 10; i++)
    ask(large, 0);
  check(allocated - start < 30 * 100 * MB,
    "MB allocated for a geometry that is kept",
    (double) (allocated - start) / MB);
  /* It is dropped when other geometries come back */
  ask(geoms[0], 0);
  ask(geoms[1], 20);
  meos_free(large);
  check(used - before < LIMIT, "MB in use after the large geometry",
    (double) (used - before) / MB);
  meos_finalize_relate();
  check(used - before < MB, "MB in use at the end",
    (double) (used - before) / MB);
  for (int i = 0; i < COUNT; i++)
    meos_free(geoms[i]);

  printf("%d checks, %d failures\n", checks, failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
