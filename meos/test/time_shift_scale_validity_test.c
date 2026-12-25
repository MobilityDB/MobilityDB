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
 * @brief A program that tests how the time shifts and scales of the MEOS API
 * report a null interval under the noexit error handler
 * @details A public MEOS function tests the conditions its internal form
 * asserts, so a binding calling it with a null pointer receives an error it can
 * raise in its host language. An assertion cannot carry that contract: it is
 * compiled out under NDEBUG, which leaves the release build a binding links
 * against with no check at all.
 *
 * The program verifies that #tstzset_shift, #tstzset_scale and
 * #tstzset_shift_scale, #tstzspan_shift, #tstzspan_scale and
 * #tstzspan_shift_scale, #tstzspanset_shift, #tstzspanset_scale,
 * #tstzspanset_shift_scale, #tbox_shift_time, #tbox_scale_time and
 * #tbox_shift_scale_time, and #stbox_shift_time, #stbox_scale_time and
 * #stbox_shift_scale_time, report each null interval they take by returning
 * NULL and setting #meos_errno, and that each answers the shifted and scaled
 * value with no error left behind.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o time_shift_scale_validity_test time_shift_scale_validity_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

/* Main program */
int main(void)
{
  size_t size_out;
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  Interval *shift = interval_in("1 day", -1);
  Interval *duration = interval_in("4 days", -1);
  Set *s = tstzset_in("{2001-01-01, 2001-01-02, 2001-01-03}");
  assert(shift && duration && s);
  meos_errno_reset();

  /* A null interval is reported rather than read as no shift or no scale */
  Set *res = tstzset_shift(s, NULL);
  printf("tstzset_shift(NULL): %s, errno %d\n", res ? "a value" : "NULL",
    meos_errno());
  assert(res == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  res = tstzset_scale(s, NULL);
  printf("tstzset_scale(NULL): %s, errno %d\n", res ? "a value" : "NULL",
    meos_errno());
  assert(res == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  res = tstzset_shift_scale(s, shift, NULL);
  printf("tstzset_shift_scale(1 day, NULL): %s, errno %d\n",
    res ? "a value" : "NULL", meos_errno());
  assert(res == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  res = tstzset_shift_scale(s, NULL, duration);
  printf("tstzset_shift_scale(NULL, 4 days): %s, errno %d\n",
    res ? "a value" : "NULL", meos_errno());
  assert(res == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* The intervals answer the shifted and scaled set */
  res = tstzset_shift(s, shift);
  char *out = set_out(res, 0, &size_out);
  printf("tstzset_shift(1 day): %s, errno %d\n", out, meos_errno());
  assert(res && meos_errno() == 0);
  meos_free(out); meos_free(res);
  res = tstzset_scale(s, duration);
  out = set_out(res, 0, &size_out);
  printf("tstzset_scale(4 days): %s, errno %d\n", out, meos_errno());
  assert(res && meos_errno() == 0);
  meos_free(out); meos_free(res);
  res = tstzset_shift_scale(s, shift, duration);
  out = set_out(res, 0, &size_out);
  printf("tstzset_shift_scale(1 day, 4 days): %s, errno %d\n", out,
    meos_errno());
  assert(res && meos_errno() == 0);
  meos_free(out); meos_free(res);

  /* A null interval given to a timestamptz span is reported */
  Span *sp = tstzspan_in("[2001-01-01, 2001-01-03]");
  assert(sp);
  Span *spres = tstzspan_shift(sp, NULL);
  printf("tstzspan_shift(NULL): %s, errno %d\n", spres ? "a value" : "NULL",
    meos_errno());
  assert(spres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  spres = tstzspan_scale(sp, NULL);
  printf("tstzspan_scale(NULL): %s, errno %d\n", spres ? "a value" : "NULL",
    meos_errno());
  assert(spres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  spres = tstzspan_shift_scale(sp, shift, NULL);
  printf("tstzspan_shift_scale(1 day, NULL): %s, errno %d\n",
    spres ? "a value" : "NULL", meos_errno());
  assert(spres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  spres = tstzspan_shift_scale(sp, NULL, duration);
  printf("tstzspan_shift_scale(NULL, 4 days): %s, errno %d\n",
    spres ? "a value" : "NULL", meos_errno());
  assert(spres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* The intervals answer the shifted and scaled span */
  spres = tstzspan_shift(sp, shift);
  out = span_out(spres, 0, &size_out);
  printf("tstzspan_shift(1 day): %s, errno %d\n", out, meos_errno());
  assert(spres && meos_errno() == 0);
  meos_free(out); meos_free(spres);
  spres = tstzspan_scale(sp, duration);
  out = span_out(spres, 0, &size_out);
  printf("tstzspan_scale(4 days): %s, errno %d\n", out, meos_errno());
  assert(spres && meos_errno() == 0);
  meos_free(out); meos_free(spres);
  spres = tstzspan_shift_scale(sp, shift, duration);
  out = span_out(spres, 0, &size_out);
  printf("tstzspan_shift_scale(1 day, 4 days): %s, errno %d\n", out,
    meos_errno());
  assert(spres && meos_errno() == 0);
  meos_free(out); meos_free(spres);

  /* A null interval given to a timestamptz span set is reported */
  SpanSet *ss = tstzspanset_in(
    "{[2001-01-01, 2001-01-01 12:00], [2001-01-02, 2001-01-03]}");
  assert(ss);
  SpanSet *ssres = tstzspanset_shift(ss, NULL);
  printf("tstzspanset_shift(NULL): %s, errno %d\n", ssres ? "a value" : "NULL",
    meos_errno());
  assert(ssres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  ssres = tstzspanset_scale(ss, NULL);
  printf("tstzspanset_scale(NULL): %s, errno %d\n", ssres ? "a value" : "NULL",
    meos_errno());
  assert(ssres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  ssres = tstzspanset_shift_scale(ss, shift, NULL);
  printf("tstzspanset_shift_scale(1 day, NULL): %s, errno %d\n",
    ssres ? "a value" : "NULL", meos_errno());
  assert(ssres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  ssres = tstzspanset_shift_scale(ss, NULL, duration);
  printf("tstzspanset_shift_scale(NULL, 4 days): %s, errno %d\n",
    ssres ? "a value" : "NULL", meos_errno());
  assert(ssres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* The intervals answer the shifted and scaled span set */
  ssres = tstzspanset_shift(ss, shift);
  out = spanset_out(ssres, 0, &size_out);
  printf("tstzspanset_shift(1 day): %s, errno %d\n", out, meos_errno());
  assert(ssres && meos_errno() == 0);
  meos_free(out); meos_free(ssres);
  ssres = tstzspanset_scale(ss, duration);
  out = spanset_out(ssres, 0, &size_out);
  printf("tstzspanset_scale(4 days): %s, errno %d\n", out, meos_errno());
  assert(ssres && meos_errno() == 0);
  meos_free(out); meos_free(ssres);
  ssres = tstzspanset_shift_scale(ss, shift, duration);
  out = spanset_out(ssres, 0, &size_out);
  printf("tstzspanset_shift_scale(1 day, 4 days): %s, errno %d\n", out,
    meos_errno());
  assert(ssres && meos_errno() == 0);
  meos_free(out); meos_free(ssres);

  /* A null interval given to a temporal box is reported */
  TBox *box = tbox_in("TBOXFLOAT XT([1, 2],[2001-01-01, 2001-01-03])");
  assert(box);
  TBox *boxres = tbox_shift_time(box, NULL);
  printf("tbox_shift_time(NULL): %s, errno %d\n", boxres ? "a value" : "NULL",
    meos_errno());
  assert(boxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  boxres = tbox_scale_time(box, NULL);
  printf("tbox_scale_time(NULL): %s, errno %d\n", boxres ? "a value" : "NULL",
    meos_errno());
  assert(boxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  boxres = tbox_shift_scale_time(box, shift, NULL);
  printf("tbox_shift_scale_time(1 day, NULL): %s, errno %d\n",
    boxres ? "a value" : "NULL", meos_errno());
  assert(boxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  boxres = tbox_shift_scale_time(box, NULL, duration);
  printf("tbox_shift_scale_time(NULL, 4 days): %s, errno %d\n",
    boxres ? "a value" : "NULL", meos_errno());
  assert(boxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* The intervals answer the shifted and scaled temporal box */
  boxres = tbox_shift_time(box, shift);
  out = tbox_out(boxres, 6, &size_out);
  printf("tbox_shift_time(1 day): %s, errno %d\n", out, meos_errno());
  assert(boxres && meos_errno() == 0);
  meos_free(out); meos_free(boxres);
  boxres = tbox_scale_time(box, duration);
  out = tbox_out(boxres, 6, &size_out);
  printf("tbox_scale_time(4 days): %s, errno %d\n", out, meos_errno());
  assert(boxres && meos_errno() == 0);
  meos_free(out); meos_free(boxres);
  boxres = tbox_shift_scale_time(box, shift, duration);
  out = tbox_out(boxres, 6, &size_out);
  printf("tbox_shift_scale_time(1 day, 4 days): %s, errno %d\n", out,
    meos_errno());
  assert(boxres && meos_errno() == 0);
  meos_free(out); meos_free(boxres);

  /* A null interval given to a spatiotemporal box is reported */
  STBox *stbox = stbox_in("STBOX XT(((1,1),(2,2)),[2001-01-01, 2001-01-03])");
  assert(stbox);
  STBox *stboxres = stbox_shift_time(stbox, NULL);
  printf("stbox_shift_time(NULL): %s, errno %d\n",
    stboxres ? "a value" : "NULL", meos_errno());
  assert(stboxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  stboxres = stbox_scale_time(stbox, NULL);
  printf("stbox_scale_time(NULL): %s, errno %d\n",
    stboxres ? "a value" : "NULL", meos_errno());
  assert(stboxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  stboxres = stbox_shift_scale_time(stbox, shift, NULL);
  printf("stbox_shift_scale_time(1 day, NULL): %s, errno %d\n",
    stboxres ? "a value" : "NULL", meos_errno());
  assert(stboxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  stboxres = stbox_shift_scale_time(stbox, NULL, duration);
  printf("stbox_shift_scale_time(NULL, 4 days): %s, errno %d\n",
    stboxres ? "a value" : "NULL", meos_errno());
  assert(stboxres == NULL);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();

  /* The intervals answer the shifted and scaled spatiotemporal box */
  stboxres = stbox_shift_time(stbox, shift);
  out = stbox_out(stboxres, 6, &size_out);
  printf("stbox_shift_time(1 day): %s, errno %d\n", out, meos_errno());
  assert(stboxres && meos_errno() == 0);
  meos_free(out); meos_free(stboxres);
  stboxres = stbox_scale_time(stbox, duration);
  out = stbox_out(stboxres, 6, &size_out);
  printf("stbox_scale_time(4 days): %s, errno %d\n", out, meos_errno());
  assert(stboxres && meos_errno() == 0);
  meos_free(out); meos_free(stboxres);
  stboxres = stbox_shift_scale_time(stbox, shift, duration);
  out = stbox_out(stboxres, 6, &size_out);
  printf("stbox_shift_scale_time(1 day, 4 days): %s, errno %d\n", out,
    meos_errno());
  assert(stboxres && meos_errno() == 0);
  meos_free(out); meos_free(stboxres);

  meos_free(stbox); meos_free(box); meos_free(ss); meos_free(sp); meos_free(s); meos_free(shift);
  meos_free(duration);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
