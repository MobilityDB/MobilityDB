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
 * @brief A program that tests that a temporal geometry, geography or point
 * refuses a value with an M dimension
 * @details The time of a temporal value is the M of the geometry a temporal
 * point is converted to, so an M of the value itself has no place. Under an
 * error handler that returns, the readers of text and of Well-Known Binary
 * and every constructor must answer NULL and raise one error, that of
 * #ensure_has_not_M_geo. The same values without M must be accepted and raise
 * none, and a set of geometries, which has no time, accepts an M.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o measure_refusal_test measure_refusal_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <pg_timestamp.h>

static int failures;
static int nerrors;
static int first_code;

/* Count the errors raised by a call and keep the code of the first one */
static void
count_errors(int errlevel, int errcode, const char *errmsg)
{
  (void) errlevel; (void) errmsg;
  if (nerrors++ == 0)
    first_code = errcode;
}

/* Check the answer of a function, code being the one of the only error
 * expected, 0 for none; the answer is freed */
static void
check(const char *what, void *result, int code)
{
  if ((result == NULL) != (code != 0) || nerrors != (code ? 1 : 0) ||
      first_code != code)
  {
    printf("%s: %s, %d error(s), code %d, expected code %d\n", what,
      result ? "answer" : "no answer", nerrors, first_code, code);
    failures++;
  }
  free(result);
  nerrors = first_code = 0;
}

/* Check every constructor of a temporal value from a geometry or geography */
static void
check_constructors(const GSERIALIZED *geo, const GSERIALIZED *point, int code)
{
  TimestampTz t = timestamptz_in("2001-01-01", -1);
  Set *s = tstzset_in("{2001-01-01, 2001-01-02}");
  Span *sp = tstzspan_in("[2001-01-01, 2001-01-02]");
  SpanSet *ss = tstzspanset_in("{[2001-01-01, 2001-01-02], [2001-01-03, 2001-01-04]}");
  const char *frames[] = {"1@2001-01-01", "{1@2001-01-01, 2@2001-01-02}",
    "[1@2001-01-01, 2@2001-01-02]",
    "{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03, 3@2001-01-04]}"};

  check("tgeoinst_make", tgeoinst_make(geo, t), code);
  check("tgeoseq_from_base_tstzset", tgeoseq_from_base_tstzset(geo, s), code);
  check("tgeoseq_from_base_tstzspan",
    tgeoseq_from_base_tstzspan(geo, sp, STEP), code);
  check("tgeoseqset_from_base_tstzspanset",
    tgeoseqset_from_base_tstzspanset(geo, ss, STEP), code);
  check("tpointinst_make", tpointinst_make(point, t), code);
  check("tpointseq_from_base_tstzset", tpointseq_from_base_tstzset(point, s),
    code);
  check("tpointseq_from_base_tstzspan",
    tpointseq_from_base_tstzspan(point, sp, LINEAR), code);
  check("tpointseqset_from_base_tstzspanset",
    tpointseqset_from_base_tstzspanset(point, ss, LINEAR), code);
  for (size_t i = 0; i < sizeof(frames) / sizeof(frames[0]); i++)
  {
    Temporal *frame = tint_in(frames[i]);
    check("tgeo_from_base_temp", tgeo_from_base_temp(geo, frame), code);
    check("tpoint_from_base_temp", tpoint_from_base_temp(point, frame), code);
    free(frame);
  }
  free(s); free(sp); free(ss);
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(&count_errors);
  const int refused = MEOS_ERR_INVALID_ARG_VALUE;

  /* Text */
  check("tgeometry_in", tgeometry_in("Linestring M(0 0 5,1 1 6)@2001-01-01"),
    refused);
  check("tgeometry_in, second instant",
    tgeometry_in("{Point(0 0)@2001-01-01, Point M(0 0 5)@2001-01-02}"),
    refused);
  check("tgeography_in", tgeography_in("Point ZM(0 0 1 5)@2001-01-01"),
    refused);
  check("tgeompoint_in", tgeompoint_in("Point M(0 0 5)@2001-01-01"), refused);
  check("tgeogpoint_in", tgeogpoint_in("Point M(0 0 5)@2001-01-01"), refused);
  check("tgeometry_in without M",
    tgeometry_in("Linestring Z(0 0 5,1 1 6)@2001-01-01"), 0);

  /* Well-Known Binary: a line with M at 2001-01-01, and a point with M on
   * [2001-01-01, 2001-01-02] */
  check("tgeometry, temporal_from_hexwkb", temporal_from_hexwkb(
    "013C0001010200004002000000000000000000000000000000000000000000000000001440"
    "000000000000F03F000000000000F03F00000000000018400040EBA9C21C0000"),
    refused);
  check("tgeompoint, temporal_from_hexwkb", temporal_from_hexwkb(
    "012E000E020000000301010000400000000000000000000000000000000000000000000014"
    "400040EBA9C21C0000010100004000000000000000000000000000000000000000000000144"
    "000A0C2C7D61C0000"), refused);

  /* Constructors */
  GSERIALIZED *geo = geom_in("Linestring M(0 0 5,1 1 6)", -1);
  GSERIALIZED *point = geog_in("Point ZM(0 0 1 5)", -1);
  check_constructors(geo, point, refused);
  free(geo); free(point);
  geo = geom_in("Linestring(0 0,1 1)", -1);
  point = geog_in("Point Z(0 0 1)", -1);
  check_constructors(geo, point, 0);
  free(geo); free(point);

  /* A set has no time */
  check("geomset_in", geomset_in("{\"Point M(0 0 5)\"}"), 0);

  printf("%d unexpected answers\n", failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
