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
 * @brief Test that an error of the point cloud library reaches the MEOS
 * error channel
 * @details A program holding the no-exit error handler registers a schema
 * whose compression is LazPerf, which the bundled point cloud library does
 * not carry, and builds a patch of it: the library reports that it cannot
 * compress the patch, and the call answers NULL with the error number set,
 * the program going on to build a patch of an uncompressed schema. It then
 * reads, for a schema compressed by dimension, the Well-Known Binary of a
 * patch of no point, which the library cannot compress, and of a patch whose
 * run-length dimensions cover one of its three points, which the reading
 * refuses; a patch whose runs cover its three points is read. It finally
 * registers under a second identifier a schema the cache holds, one it built
 * and one the cache answered: each is refused, the schema stays registered
 * under its own identifier, and the cache is emptied.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o pointcloud_error_test pointcloud_error_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_pointcloud.h>

static int failures = 0;

static void
check(const char *what, bool ok)
{
  if (! ok)
    failures++;
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

/* Write the Well-Known Binary of a little-endian patch of pcid 3: its header
 * and, when compressed by dimension, three run-length dimensions each holding
 * one run of @p run points of a double */
static size_t
wkb_patch(uint8_t *wkb, uint32_t compression, uint32_t npoints, uint8_t run)
{
  uint32_t pcid = 3, dimsize = 1 + sizeof(double);
  size_t off = 0;
  wkb[off++] = 1;
  memcpy(wkb + off, &pcid, 4); off += 4;
  memcpy(wkb + off, &compression, 4); off += 4;
  memcpy(wkb + off, &npoints, 4); off += 4;
  if (compression == 0)
    return off;
  for (int i = 0; i < 3; i++)
  {
    double v = 1.5 + i;
    wkb[off++] = 1;
    memcpy(wkb + off, &dimsize, 4); off += 4;
    wkb[off++] = run;
    memcpy(wkb + off, &v, sizeof(double)); off += sizeof(double);
  }
  return off;
}

int
main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();

  PCDimensionSpec dims[3] = {
    { "X", NULL, 1, "double", 1, 0, true },
    { "Y", NULL, 2, "double", 1, 0, true },
    { "Z", NULL, 3, "double", 1, 0, true }
  };
  double v1[3] = { 4.35, 50.85, 10.0 }, v2[3] = { 4.36, 50.86, 11.0 };

  /* pcid 1 is compressed with LazPerf, which the library does not carry */
  check("schema compressed with LazPerf registered",
    meos_pc_schema_register_dims(1, 4326, "laz", dims, 3));
  const Pcpoint *laz[2] = { pcpoint_make(1, v1, 3), pcpoint_make(1, v2, 3) };
  check("points of the LazPerf schema built", laz[0] && laz[1]);
  meos_errno_reset();
  Pcpatch *pa = pcpatch_make(laz, 2);
  int err = meos_errno_reset();
  check("patch of the LazPerf schema answers NULL", pa == NULL);
  check("the error number is set", err != 0);

  /* pcid 2 is uncompressed: the program goes on */
  check("uncompressed schema registered",
    meos_pc_schema_register_dims(2, 4326, "none", dims, 3));
  const Pcpoint *none[2] = { pcpoint_make(2, v1, 3), pcpoint_make(2, v2, 3) };
  Pcpatch *pb = pcpatch_make(none, 2);
  check("patch of the uncompressed schema built", pb != NULL &&
    pcpatch_num_points(pb) == 2);
  check("the error number is clear", meos_errno() == 0);

  /* pcid 3 is compressed by dimension */
  check("schema compressed by dimension registered",
    meos_pc_schema_register_dims(3, 4326, "dimensional", dims, 3));
  uint8_t wkb[64];
  size_t size = wkb_patch(wkb, 0, 0, 0);
  Pcpatch *pc = pcpatch_from_wkb(wkb, size);
  err = meos_errno_reset();
  check("patch of no point of a dimensional schema answers NULL", pc == NULL);
  check("the error number is the library's", err == MEOS_ERR_INVALID_ARG_VALUE);
  size = wkb_patch(wkb, 1, 3, 1);
  pc = pcpatch_from_wkb(wkb, size);
  err = meos_errno_reset();
  check("patch whose runs cover one of its three points answers NULL",
    pc == NULL);
  check("the error number is a WKB input error", err == MEOS_ERR_WKB_INPUT);
  size = wkb_patch(wkb, 1, 3, 3);
  pc = pcpatch_from_wkb(wkb, size);
  err = meos_errno_reset();
  check("patch whose runs cover its three points read", pc != NULL &&
    pcpatch_num_points(pc) == 3);
  check("the error number is clear", err == 0);

  /* An accessor answers the maximum of its type on error, a pcid and a number
   * of points UINT32_MAX, and an SRID the SRID_INVALID no SRID is */
  check("pcid of no patch is UINT32_MAX", pcpatch_get_pcid(NULL) == UINT32_MAX &&
    meos_errno_reset() == MEOS_ERR_INVALID_ARG);
  check("points of no patch are UINT32_MAX",
    pcpatch_num_points(NULL) == UINT32_MAX &&
    meos_errno_reset() == MEOS_ERR_INVALID_ARG);
  check("pcid of no point is UINT32_MAX", pcpoint_get_pcid(NULL) == UINT32_MAX &&
    meos_errno_reset() == MEOS_ERR_INVALID_ARG);
  check("pcid of no box is UINT32_MAX", tpcbox_pcid(NULL) == UINT32_MAX &&
    meos_errno_reset() == MEOS_ERR_INVALID_ARG);
  check("SRID of no box is SRID_INVALID", tpcbox_srid(NULL) == SRID_INVALID &&
    meos_errno_reset() == MEOS_ERR_INVALID_ARG);

  /* The cache frees each schema it holds once for each pcid, so a schema is
   * registered under one pcid */
  PCSCHEMA *own = meos_pc_schema_from_dims(5, 4326, "none", dims, 3);
  meos_pc_schema_register(5, own);
  check("schema built registered", meos_errno_reset() == 0 &&
    meos_pc_schema(5) == own);
  meos_pc_schema_register(5, own);
  check("schema registered again under its pcid", meos_errno_reset() == 0 &&
    meos_pc_schema(5) == own);
  meos_pc_schema_register(6, own);
  check("schema built refused under a second pcid",
    meos_errno_reset() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_pc_schema_register_xml(6, meos_pc_schema(2), NULL);
  check("schema of the cache refused under a second pcid",
    meos_errno_reset() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_pc_schema_register(2, own);
  check("schema refused under a pcid holding another one",
    meos_errno_reset() == MEOS_ERR_INVALID_ARG_VALUE &&
    meos_pc_schema(2) != NULL && meos_pc_schema(2) != own);
  check("each schema stays under its pcid", meos_pc_schema(5) == own &&
    meos_pc_schema_ndims(2) == 3 && meos_errno_reset() == 0);
  check("the second pcid names no schema", meos_pc_schema(6) == NULL &&
    meos_errno_reset() != 0);
  meos_pc_schema_clear();
  check("the cache is emptied", meos_pc_schema(5) == NULL &&
    meos_errno_reset() != 0);

  meos_free((void *) laz[0]); meos_free((void *) laz[1]);
  meos_free((void *) none[0]); meos_free((void *) none[1]);
  meos_free(pb); meos_free(pc);
  meos_finalize();
  printf("%d failure(s)\n", failures);
  return failures ? 1 : 0;
}
