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
 * @brief A program that checks the operators a timestamptz span shares with a
 * spatiotemporal box: a span answers them as its own box does
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o span_stbox_ops_test span_stbox_ops_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>

/* Report the answer of a predicate and check the error code it leaves */
static void
check(const char *call, bool result, bool expected, int errcode)
{
  printf("%s: %s, errno %d\n", call, result ? "true" : "false",
    meos_errno());
  assert(result == expected);
  assert(meos_errno() == errcode);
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

  STBox *box = stbox_in("STBOX XT(((1, 1),(5, 5)),[2001-01-01, 2001-01-02])");
  STBox *geodbox = stbox_in(
    "SRID=4326;GEODSTBOX XT(((1, 1),(5, 5)),[2001-01-01, 2001-01-02])");
  STBox *timebox = stbox_in("STBOX T([2001-01-01, 2001-01-02])");
  STBox *spacebox = stbox_in("STBOX X((1, 1),(5, 5))");
  Span *s15 = intspan_in("[1, 5)");
  Span *ts12 = tstzspan_in("[2001-01-01, 2001-01-02]");
  Span *ts13 = tstzspan_in("[2001-01-01, 2001-01-03]");
  Span *ts23 = tstzspan_in("(2001-01-02, 2001-01-03]");
  Span *ts56 = tstzspan_in("[2001-01-05, 2001-01-06]");
  assert(box && geodbox && timebox && spacebox && s15 && ts12 && ts13 &&
    ts23 && ts56);
  SpanSet *ss14 = tstzspanset_in(
    "{[2001-01-01, 2001-01-02], [2001-01-03, 2001-01-04]}");
  SpanSet *ss58 = tstzspanset_in(
    "{[2001-01-05, 2001-01-06], [2001-01-07, 2001-01-08]}");
  assert(ss14 && ss58);
  meos_errno_reset();

  /* A timestamptz span answers on the time dimension of the box */
  check("overlaps_tstzspan_stbox(ts, box)",
    overlaps_tstzspan_stbox(ts13, box), true, 0);
  check("overlaps_stbox_tstzspan(box, ts)",
    overlaps_stbox_tstzspan(box, ts13), true, 0);
  check("contains_tstzspan_stbox(ts, box)",
    contains_tstzspan_stbox(ts13, box), true, 0);
  check("contains_stbox_tstzspan(box, ts)",
    contains_stbox_tstzspan(box, ts13), false, 0);
  check("contained_stbox_tstzspan(box, ts)",
    contained_stbox_tstzspan(box, ts13), true, 0);
  check("contained_tstzspan_stbox(ts, box)",
    contained_tstzspan_stbox(ts13, box), false, 0);
  check("same_tstzspan_stbox([01,02], box)",
    same_tstzspan_stbox(ts12, box), true, 0);
  check("same_stbox_tstzspan(box, ts)",
    same_stbox_tstzspan(box, ts13), false, 0);
  check("same_tstzspan_stbox(ts, time box)",
    same_tstzspan_stbox(ts13, timebox), false, 0);
  check("adjacent_tstzspan_stbox((02,03], box)",
    adjacent_tstzspan_stbox(ts23, box), true, 0);
  check("adjacent_stbox_tstzspan(box, (02,03])",
    adjacent_stbox_tstzspan(box, ts23), true, 0);

  /* ... and so do its positions */
  check("before_tstzspan_stbox(ts, box)",
    before_tstzspan_stbox(ts13, box), false, 0);
  check("before_stbox_tstzspan(box, [05,06])",
    before_stbox_tstzspan(box, ts56), true, 0);
  check("after_tstzspan_stbox([05,06], box)",
    after_tstzspan_stbox(ts56, box), true, 0);
  check("after_stbox_tstzspan(box, [05,06])",
    after_stbox_tstzspan(box, ts56), false, 0);
  check("overbefore_tstzspan_stbox(ts, box)",
    overbefore_tstzspan_stbox(ts13, box), false, 0);
  check("overbefore_stbox_tstzspan(box, ts)",
    overbefore_stbox_tstzspan(box, ts13), true, 0);
  check("overafter_tstzspan_stbox(ts, box)",
    overafter_tstzspan_stbox(ts13, box), true, 0);
  check("overafter_stbox_tstzspan(box, ts)",
    overafter_stbox_tstzspan(box, ts13), true, 0);

  /* A box of another reference system is compared on the time dimension */
  check("overlaps_tstzspan_stbox(ts, geodetic box)",
    overlaps_tstzspan_stbox(ts13, geodbox), true, 0);

  /* A timestamptz span set answers as the span bounding it */
  check("overlaps_tstzspanset_stbox(ss, box)",
    overlaps_tstzspanset_stbox(ss14, box), true, 0);
  check("contains_tstzspanset_stbox(ss, box)",
    contains_tstzspanset_stbox(ss14, box), true, 0);
  check("contained_stbox_tstzspanset(box, ss)",
    contained_stbox_tstzspanset(box, ss14), true, 0);
  check("contains_stbox_tstzspanset(box, ss)",
    contains_stbox_tstzspanset(box, ss14), false, 0);
  check("same_tstzspanset_stbox(ss, box)",
    same_tstzspanset_stbox(ss14, box), false, 0);
  check("adjacent_tstzspanset_stbox(ss, box)",
    adjacent_tstzspanset_stbox(ss14, box), false, 0);
  check("before_stbox_tstzspanset(box, [05,08])",
    before_stbox_tstzspanset(box, ss58), true, 0);
  check("after_tstzspanset_stbox([05,08], box)",
    after_tstzspanset_stbox(ss58, box), true, 0);
  check("overbefore_tstzspanset_stbox(ss, box)",
    overbefore_tstzspanset_stbox(ss14, box), false, 0);
  check("overafter_stbox_tstzspanset(box, ss)",
    overafter_stbox_tstzspanset(box, ss14), true, 0);

  /* Each function takes the span of its name */
  check("overlaps_tstzspan_stbox([1,5), box)",
    overlaps_tstzspan_stbox(s15, box), false, MEOS_ERR_INVALID_ARG_TYPE);
  /* A box without the dimension of the span shares nothing with it */
  check("overlaps_tstzspan_stbox(ts, space box)",
    overlaps_tstzspan_stbox(ts13, spacebox), false,
    MEOS_ERR_INVALID_ARG_VALUE);
  check("before_tstzspan_stbox(ts, space box)",
    before_tstzspan_stbox(ts13, spacebox), false,
    MEOS_ERR_INVALID_ARG_VALUE);
  /* A null operand is reported rather than read */
  check("overlaps_tstzspan_stbox(NULL, box)",
    overlaps_tstzspan_stbox(NULL, box), false, MEOS_ERR_INVALID_ARG);
  check("before_stbox_tstzspan(NULL, ts)",
    before_stbox_tstzspan(NULL, ts13), false, MEOS_ERR_INVALID_ARG);
  check("overlaps_tstzspanset_stbox(NULL, box)",
    overlaps_tstzspanset_stbox(NULL, box), false, MEOS_ERR_INVALID_ARG);

  meos_free(box); meos_free(geodbox); meos_free(timebox); meos_free(spacebox);
  meos_free(ss14); meos_free(ss58);
  meos_free(s15); meos_free(ts12); meos_free(ts13); meos_free(ts23); meos_free(ts56);

  /* Finalize MEOS */
  meos_finalize();
  printf("span_stbox_ops_test: all checks passed\n");
  return EXIT_SUCCESS;
}
