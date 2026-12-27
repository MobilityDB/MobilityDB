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
 * @brief Test of the order, the equality and the hashes of an empty point,
 * #geo_cmp, #geo_eq, #geo_hash and #geo_hash_extended
 * @details An empty point has no coordinates, so it is read by its sort key,
 * as any other geometry: it precedes every point of its SRID and flags, equals
 * another empty point and hashes as it does, whatever bytes follow it in
 * memory. Each empty point is copied into a buffer whose bytes after the value
 * are 0x00 in one copy and 0xFF in the other, and the two copies, of a
 * geometry and of a geography, in two and three dimensions, must compare,
 * equal and hash alike.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>
#include "geo/geo_funcs.h"

static int failures = 0;
static int checks = 0;

static void
check(bool ok, const char *what)
{
  checks++;
  if (! ok)
  {
    failures++;
    printf("FAIL %s\n", what);
  }
  return;
}

/* A copy of a value followed by 64 bytes set to fill */
static GSERIALIZED *
copy_padded(const GSERIALIZED *gs, int fill)
{
  size_t size = VARSIZE(gs);
  uint8_t *buf = malloc(size + 64);
  if (! buf)
  {
    printf("out of memory\n");
    exit(EXIT_FAILURE);
  }
  memset(buf, fill, size + 64);
  memcpy(buf, gs, size);
  return (GSERIALIZED *) buf;
}

static void
check_empty(const char *empty, const char *point, bool geodetic)
{
  GSERIALIZED *e = geodetic ? geog_in(empty, -1) : geom_in(empty, -1);
  GSERIALIZED *p = geodetic ? geog_in(point, -1) : geom_in(point, -1);
  GSERIALIZED *e0 = copy_padded(e, 0x00), *e1 = copy_padded(e, 0xFF);
  char what[128];
  snprintf(what, sizeof(what), "%s %s: equal", geodetic ? "geog" : "geom",
    empty);
  check(geo_eq(e0, e1) && geo_cmp(e0, e1) == 0, what);
  snprintf(what, sizeof(what), "%s %s: one hash", geodetic ? "geog" : "geom",
    empty);
  check(geo_hash(e0) == geo_hash(e1) &&
    geo_hash_extended(e0, 1) == geo_hash_extended(e1, 1), what);
  snprintf(what, sizeof(what), "%s %s: before %s", geodetic ? "geog" : "geom",
    empty, point);
  check(geo_cmp(e0, p) < 0 && geo_cmp(p, e1) > 0 && ! geo_eq(e1, p), what);
  meos_free(e0); meos_free(e1); meos_free(e); meos_free(p);
  return;
}

int
main(void)
{
  meos_initialize();
  check_empty("POINT EMPTY", "POINT(1 2)", false);
  check_empty("POINT Z EMPTY", "POINT Z (1 2 3)", false);
  check_empty("SRID=4326;POINT EMPTY", "SRID=4326;POINT(1 2)", false);
  check_empty("POINT EMPTY", "POINT(1 2)", true);
  check_empty("POINT Z EMPTY", "POINT Z (1 2 3)", true);
  printf("%d of %d checks passed\n", checks - failures, checks);
  meos_finalize();
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
