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
 * @brief A program that tests that a serialized geometry whose type word
 * names no type is refused with an error by the functions that read it
 * @details Under an error handler that returns, the reader of a serialized
 * geometry raises the error and answers NULL for a geometry whose own type
 * word names no type and for a multipoint or a geometry collection whose
 * member word does. The program writes the word 260 in each of the three
 * places and checks that every function answers its error value with the
 * error set, for all three:
 * - #geo_as_ewkb, #geo_points and #geo_reverse answer NULL, and
 *   #geo_num_geometries answers -1;
 * - #geo_cmp answers INT_MAX, #geo_hash UINT32_MAX and #temporal_sortkey of
 *   a temporal geometry holding the value NULL;
 * - #geom_convex_hull and #tgeo_minus_geom of a temporal point and the
 *   geometry, which test its emptiness first, raise the error.
 *
 * The sort key of a geometry reads its counts against the end of its
 * serialized form, so that a line whose number of points runs past its end
 * is refused by #geo_cmp, against itself, against a line it differs from
 * before that end and against itself in another SRID, which #geo_cmp orders
 * by their SRIDs before reading their points, and by #geo_hash; and so is a
 * collection whose line runs past its end against one whose point, read
 * before it, differs, and a point stating two points, which #geo_cmp and
 * #geo_hash read by their sort keys rather than by their coordinates. The
 * sort key also refuses a multipoint holding a line, as the reader of
 * PostGIS does, and a value too short to hold its own geometry.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geo_deserialize_error_test geo_deserialize_error_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <assert.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

/* Internal to MEOS (geo/geo_funcs.h), exported by the library */
extern int geo_cmp(const GSERIALIZED *gs1, const GSERIALIZED *gs2);
extern uint32_t geo_hash(const GSERIALIZED *gs);

/* Write a word over the word at the given index of the first run of the
 * three words of a pattern in a value, which the program builds so that the
 * pattern occurs in it */
static void
patch(uint8_t *bytes, size_t size, const uint32_t *pattern, int at,
  uint32_t word)
{
  for (size_t off = 8; off + 12 <= size; off += 4)
    if (memcmp(bytes + off, pattern, 12) == 0)
    {
      memcpy(bytes + off + 4 * at, &word, 4);
      return;
    }
  assert(false);
}

int
main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* The words of a multipoint of one point (its type, its number of points
   * and the type of its point) and of a collection of one multipoint */
  static const uint32_t mpoint[3] = {4, 1, 1}, coll[3] = {7, 1, 4};
  static const struct
  {
    const char *place, *wkt;
    const uint32_t *pattern;
    int at;
  } cases[] = {
    {"geometry", "MULTIPOINT(1 1)", mpoint, 0},
    {"multipoint member", "MULTIPOINT(1 1)", mpoint, 2},
    {"collection member", "GEOMETRYCOLLECTION(MULTIPOINT(1 1))", coll, 2},
  };
  TimestampTz t = timestamptz_in("2001-01-01", -1);
  Temporal *tpoint = tgeompoint_in(
    "[Point(10 10)@2001-01-01, Point(12 12)@2001-01-02]");
  for (int i = 0; i < 3; i++)
  {
    GSERIALIZED *gs = geom_in(cases[i].wkt, -1);
    TInstant *inst = tgeoinst_make(gs, t);
    patch((uint8_t *) gs, (size_t) geo_mem_size(gs), cases[i].pattern,
      cases[i].at, 260);
    patch((uint8_t *) inst, (size_t) temporal_mem_size((Temporal *) inst),
      cases[i].pattern, cases[i].at, 260);

    /* The reader answers NULL for the geometry, so every function reading it
     * stops with the error */
    size_t size;
    meos_errno_reset();
    uint8_t *wkb = geo_as_ewkb(gs, 0, &size);
    printf("geo_as_ewkb(word 260 in the %s): %s, errno %d\n",
      cases[i].place, wkb ? "a value" : "NULL", meos_errno());
    assert(wkb == NULL && meos_errno() != 0);
    meos_errno_reset();
    int n = geo_num_geometries(gs);
    printf("geo_num_geometries(word 260 in the %s): %d, errno %d\n",
      cases[i].place, n, meos_errno());
    assert(n == -1 && meos_errno() != 0);
    meos_errno_reset();
    GSERIALIZED *res = geo_points(gs);
    printf("geo_points(word 260 in the %s): %s, errno %d\n",
      cases[i].place, res ? "a value" : "NULL", meos_errno());
    assert(res == NULL && meos_errno() != 0);
    meos_errno_reset();
    /* The convex hull and the restriction test the emptiness of the geometry
     * first, which raises the error and answers as for an empty geometry, as
     * the PostGIS reader does: the error state is what they answer */
    res = geom_convex_hull(gs);
    printf("geom_convex_hull(word 260 in the %s): errno %d\n",
      cases[i].place, meos_errno());
    assert(meos_errno() != 0);
    meos_free(res);
    meos_errno_reset();
    res = geo_reverse(gs);
    printf("geo_reverse(word 260 in the %s): %s, errno %d\n",
      cases[i].place, res ? "a value" : "NULL", meos_errno());
    assert(res == NULL && meos_errno() != 0);
    meos_errno_reset();
    Temporal *rest = tgeo_minus_geom(tpoint, gs);
    printf("tgeo_minus_geom(temporal point, word 260 in the %s): errno %d\n",
      cases[i].place, meos_errno());
    assert(meos_errno() != 0);
    meos_free(rest);

    /* The sort key, which the comparison, the hash and the sort key of a
     * temporal value read */
    meos_errno_reset();
    int c = geo_cmp(gs, gs);
    printf("geo_cmp(word 260 in the %s): %s, errno %d\n", cases[i].place,
      c == INT_MAX ? "INT_MAX" : "an order", meos_errno());
    assert(c == INT_MAX && meos_errno() != 0);
    meos_errno_reset();
    uint32_t h = geo_hash(gs);
    printf("geo_hash(word 260 in the %s): %s, errno %d\n", cases[i].place,
      h == UINT32_MAX ? "UINT32_MAX" : "a hash", meos_errno());
    assert(h == UINT32_MAX && meos_errno() != 0);
    meos_errno_reset();
    uint8_t *key = temporal_sortkey((Temporal *) inst, &size);
    printf("temporal_sortkey(word 260 in the %s): %s, errno %d\n",
      cases[i].place, key ? "a key" : "NULL", meos_errno());
    assert(key == NULL && meos_errno() != 0);
    meos_free(gs); meos_free(inst);
  }

  /* A line whose number of points runs past the end of its serialized form:
   * the words of its type, its number of points and the low word of its first
   * coordinate, 1, are those of LINESTRING(1 1,2 2) */
  static const uint32_t line[3] = {2, 2, 0};
  GSERIALIZED *trunc = geom_in("LINESTRING(1 1,2 2)", -1);
  GSERIALIZED *other = geom_in("LINESTRING(0 0,2 2)", -1);
  GSERIALIZED *srid = geom_in("SRID=3857;LINESTRING(1 1,2 2)", -1);
  patch((uint8_t *) trunc, (size_t) geo_mem_size(trunc), line, 1, 1000000);
  patch((uint8_t *) srid, (size_t) geo_mem_size(srid), line, 1, 1000000);
  meos_errno_reset();
  int ct = geo_cmp(trunc, trunc);
  printf("geo_cmp(count past the end, itself): %s, errno %d\n",
    ct == INT_MAX ? "INT_MAX" : "an order", meos_errno());
  assert(ct == INT_MAX && meos_errno() != 0);
  meos_errno_reset();
  ct = geo_cmp(trunc, other);
  printf("geo_cmp(count past the end, another line): %s, errno %d\n",
    ct == INT_MAX ? "INT_MAX" : "an order", meos_errno());
  assert(ct == INT_MAX && meos_errno() != 0);
  meos_errno_reset();
  ct = geo_cmp(trunc, srid);
  printf("geo_cmp(count past the end, in another SRID): %s, errno %d\n",
    ct == INT_MAX ? "INT_MAX" : "an order", meos_errno());
  assert(ct == INT_MAX && meos_errno() != 0);
  meos_errno_reset();
  uint32_t ht = geo_hash(trunc);
  printf("geo_hash(count past the end): %s, errno %d\n",
    ht == UINT32_MAX ? "UINT32_MAX" : "a hash", meos_errno());
  assert(ht == UINT32_MAX && meos_errno() != 0);
  meos_free(trunc); meos_free(other); meos_free(srid);
  GSERIALIZED *coll1 = geom_in(
    "GEOMETRYCOLLECTION(POINT(1 1),LINESTRING(1 1,2 2))", -1);
  GSERIALIZED *coll2 = geom_in(
    "GEOMETRYCOLLECTION(POINT(0 0),LINESTRING(1 1,2 2))", -1);
  patch((uint8_t *) coll1, (size_t) geo_mem_size(coll1), line, 1, 1000000);
  meos_errno_reset();
  ct = geo_cmp(coll1, coll2);
  printf("geo_cmp(collection whose line runs past the end, one whose point "
    "differs): %s, errno %d\n", ct == INT_MAX ? "INT_MAX" : "an order",
    meos_errno());
  assert(ct == INT_MAX && meos_errno() != 0);
  meos_free(coll1); meos_free(coll2);
  /* The words of POINT(1 1): its type, its number of points and the low word
   * of its first coordinate */
  static const uint32_t point[3] = {1, 1, 0};
  GSERIALIZED *pt2 = geom_in("POINT(1 1)", -1);
  GSERIALIZED *pt = geom_in("POINT(0 0)", -1);
  patch((uint8_t *) pt2, (size_t) geo_mem_size(pt2), point, 1, 2);
  meos_errno_reset();
  ct = geo_cmp(pt2, pt);
  printf("geo_cmp(point stating two points, another point): %s, errno %d\n",
    ct == INT_MAX ? "INT_MAX" : "an order", meos_errno());
  assert(ct == INT_MAX && meos_errno() != 0);
  meos_errno_reset();
  ht = geo_hash(pt2);
  printf("geo_hash(point stating two points): %s, errno %d\n",
    ht == UINT32_MAX ? "UINT32_MAX" : "a hash", meos_errno());
  assert(ht == UINT32_MAX && meos_errno() != 0);
  meos_free(pt2); meos_free(pt);

  /* A multipoint whose member states the type of a line */
  GSERIALIZED *sub = geom_in("MULTIPOINT(1 1)", -1);
  patch((uint8_t *) sub, (size_t) geo_mem_size(sub), mpoint, 2, 2);
  meos_errno_reset();
  ct = geo_cmp(sub, sub);
  printf("geo_cmp(multipoint holding a line, itself): %s, errno %d\n",
    ct == INT_MAX ? "INT_MAX" : "an order", meos_errno());
  assert(ct == INT_MAX && meos_errno() != 0);
  meos_errno_reset();
  ht = geo_hash(sub);
  printf("geo_hash(multipoint holding a line): %s, errno %d\n",
    ht == UINT32_MAX ? "UINT32_MAX" : "a hash", meos_errno());
  assert(ht == UINT32_MAX && meos_errno() != 0);
  meos_free(sub);

  /* POINT(1 1) of 32 bytes stating a bounding box, which places its geometry
   * 24 bytes in, and 16 bytes: halving the size word halves the size in
   * either byte order; the flag of the box of the serialized form is 0x04 of
   * its flags, the eighth byte */
  GSERIALIZED *shrt = geom_in("POINT(1 1)", -1);
  assert(geo_mem_size(shrt) == 32);
  uint32_t word;
  memcpy(&word, shrt, 4);
  word /= 2;
  memcpy(shrt, &word, 4);
  ((uint8_t *) shrt)[7] |= 0x04;
  meos_errno_reset();
  ht = geo_hash(shrt);
  printf("geo_hash(value shorter than its geometry): %s, errno %d\n",
    ht == UINT32_MAX ? "UINT32_MAX" : "a hash", meos_errno());
  assert(ht == UINT32_MAX && meos_errno() != 0);
  meos_errno_reset();
  ct = geo_cmp(shrt, shrt);
  printf("geo_cmp(value shorter than its geometry, itself): %s, errno %d\n",
    ct == INT_MAX ? "INT_MAX" : "an order", meos_errno());
  assert(ct == INT_MAX && meos_errno() != 0);
  meos_free(shrt);

  /* The functions still answer a geometry whose words name its types, and
   * leave no error behind */
  GSERIALIZED *gs = geom_in("GEOMETRYCOLLECTION(MULTIPOINT(1 1))", -1);
  meos_errno_reset();
  int c = geo_cmp(gs, gs);
  int n = geo_num_geometries(gs);
  printf("geo_cmp(valid, valid): %d, geo_num_geometries(valid): %d, "
    "errno %d\n", c, n, meos_errno());
  assert(c == 0 && n == 1 && meos_errno() == 0);
  meos_free(gs); meos_free(tpoint);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
