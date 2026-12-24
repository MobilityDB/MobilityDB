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
 * @brief A program that tests the text input and output of the temporal cell
 * index and point cloud types
 * @details Each temporal type reads its text through a typed function, which
 * the text needs since it does not state its type, and writes it through
 * temporal_out, the writer of every temporal type. The program verifies that
 * temporal_out writes the text th3index_in, tquadbin_in, ts2cell_in,
 * tpcpoint_in and tpcpatch_in read back with no error left behind, that it
 * reports a null value with MEOS_ERR_INVALID_ARG, and that tpcpoint_in and
 * tpcpatch_in report a null string with MEOS_ERR_INVALID_ARG.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o temporal_text_io_test temporal_text_io_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_h3.h>
#include <meos_pointcloud.h>
#include <meos_quadbin.h>
#include <meos_s2cell.h>

/* A pcpoint and a pcpatch of pcid 1 in the hex WKB the type output functions
 * of pgPointCloud write, as tpointcloud_test reads them */
#define TPCPOINT_IN \
  "010100000064000000C80000002C010000@2024-01-01"
#define TPCPATCH_IN \
  "01010000000000000002000000640000006400000064000000C8000000C8000000" \
  "C8000000@2024-01-01"

typedef Temporal *(*text_in_fn)(const char *);

/* Read a value, write it out, read the output back and write it again: the
 * two outputs agree, the first reading back what the input reads. Then the
 * output reports a null value. The sets' version is #check of
 * cellset_text_io_test */
static void
check(const char *name, text_in_fn in, const char *text)
{
  Temporal *temp = in(text);
  assert(temp && meos_errno() == 0);
  size_t size;
  char *str1 = temporal_out(temp, 0, &size);
  Temporal *back = str1 ? in(str1) : NULL;
  char *str2 = back ? temporal_out(back, 0, &size) : NULL;
  printf("%s: %s, errno %d\n", name, str1 ? str1 : "NULL", meos_errno());
  assert(str1 && str2 && strcmp(str1, str2) == 0);
  assert(size == strlen(str2) + 1);
  assert(meos_errno() == 0);
  meos_free(temp); meos_free(back); meos_free(str1); meos_free(str2);

  char *res = temporal_out(NULL, 0, &size);
  printf("temporal_out(NULL): %s, errno %d\n", res ? "a value" : "NULL",
    meos_errno());
  assert(res == NULL && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
}

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* The pcpoint and the pcpatch read below name pcid 1, whose schema lays out
   * their data, so the program registers it as tpointcloud_test does */
  PCDimensionSpec dims[3] = {
    { "X", NULL, 1, "int32_t", 0.01, 0, true },
    { "Y", NULL, 2, "int32_t", 0.01, 0, true },
    { "Z", NULL, 3, "int32_t", 0.01, 0, true }
  };
  assert(meos_pc_schema_register_dims(1, 0, "none", dims, 3));

  check("th3index", th3index_in,
    "{880326b885fffff@2001-01-01, 880326b88dfffff@2001-01-02}");
  check("tquadbin", tquadbin_in,
    "{480fffffffffffff@2001-01-01, 48427fffffffffff@2001-01-02}");
  check("ts2cell", ts2cell_in, "{47c3c3@2001-01-01, 54b5c9@2001-01-02}");
  check("tpcpoint", tpcpoint_in, TPCPOINT_IN);
  check("tpcpatch", tpcpatch_in, TPCPATCH_IN);

  /* A null string is reported rather than parsed */
  Temporal *res = tpcpoint_in(NULL);
  printf("tpcpoint_in(NULL): %s, errno %d\n", res ? "a value" : "NULL",
    meos_errno());
  assert(res == NULL && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  res = tpcpatch_in(NULL);
  printf("tpcpatch_in(NULL): %s, errno %d\n", res ? "a value" : "NULL",
    meos_errno());
  assert(res == NULL && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
