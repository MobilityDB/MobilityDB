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
 * @brief A program that checks the answer of the nearest approach distance
 * of the temporal numbers where the operands share no time
 * @details Over a grid of operands that overlap, meet or lie apart in time,
 * each of #nad_tint_tint, #nad_tbigint_tbigint, #nad_tfloat_tfloat,
 * #nad_tint_tbox, #nad_tbigint_tbox and #nad_tfloat_tbox answers -1 with
 * #meos_errno unset where the operands share no time, and a distance, never
 * negative, where they share it.
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tnumber_distance_no_answer_test tnumber_distance_no_answer_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

/* Tally an answer: -1 with no error where the operands share no time, a
 * distance with no error where they share it */
static long
tally(double answer, bool shares)
{
  bool good = ! meos_errno() && (shares ? answer >= 0.0 : answer == -1.0);
  meos_errno_reset();
  return good ? 0 : 1;
}

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* The first and last day of each operand and its first value: instants and
   * sequences that overlap, meet or lie apart */
  const int start[] = {1, 3, 5, 8};
  const int len[] = {0, 1, 2, 4};
  const int val[] = {-7, 0, 3, 10};
  char a[128], b[128], box[128];
  long n = 0, apart = 0, bad = 0;
  for (int s1 = 0; s1 < 4; s1++)
  for (int l1 = 0; l1 < 4; l1++)
  for (int v1 = 0; v1 < 4; v1++)
  for (int s2 = 0; s2 < 4; s2++)
  for (int l2 = 0; l2 < 4; l2++)
  for (int v2 = 0; v2 < 4; v2++)
  {
    int d1 = start[s1], e1 = d1 + len[l1], d2 = start[s2], e2 = d2 + len[l2];
    if (len[l1] == 0)
      snprintf(a, sizeof(a), "%d@2001-01-%02d", val[v1], d1);
    else
      snprintf(a, sizeof(a), "[%d@2001-01-%02d, %d@2001-01-%02d]", val[v1],
        d1, val[v1] + 3, e1);
    if (len[l2] == 0)
      snprintf(b, sizeof(b), "%d@2001-01-%02d", val[v2], d2);
    else
      snprintf(b, sizeof(b), "[%d@2001-01-%02d, %d@2001-01-%02d]", val[v2],
        d2, val[v2] - 2, e2);
    bool shares = ! (e1 < d2 || e2 < d1);
    Temporal *ti1 = tint_in(a), *ti2 = tint_in(b);
    Temporal *tb1 = tbigint_in(a), *tb2 = tbigint_in(b);
    Temporal *tf1 = tfloat_in(a), *tf2 = tfloat_in(b);
    /* The box of the values of the second operand over its period */
    snprintf(box, sizeof(box), "TBOXINT XT([%d,%d],[2001-01-%02d, 2001-01-%02d])",
      val[v2] - 2, val[v2], d2, e2);
    TBox *bi = tbox_in(box);
    snprintf(box, sizeof(box),
      "TBOXBIGINT XT([%d,%d],[2001-01-%02d, 2001-01-%02d])", val[v2] - 2,
      val[v2], d2, e2);
    TBox *bb = tbox_in(box);
    snprintf(box, sizeof(box),
      "TBOXFLOAT XT([%d,%d],[2001-01-%02d, 2001-01-%02d])", val[v2] - 2,
      val[v2], d2, e2);
    TBox *bf = tbox_in(box);

    long wrong = 0;
    wrong += tally(nad_tint_tint(ti1, ti2), shares);
    wrong += tally((double) nad_tbigint_tbigint(tb1, tb2), shares);
    wrong += tally(nad_tfloat_tfloat(tf1, tf2), shares);
    wrong += tally(nad_tint_tbox(ti1, bi), shares);
    wrong += tally((double) nad_tbigint_tbox(tb1, bb), shares);
    wrong += tally(nad_tfloat_tbox(tf1, bf), shares);
    if (wrong && bad < 5)
      printf("%s %s: %ld of 6 answers wrong\n", a, b, wrong);
    bad += wrong;
    apart += ! shares;
    n += 6;
    meos_free(ti1); meos_free(ti2); meos_free(tb1); meos_free(tb2); meos_free(tf1); meos_free(tf2);
    meos_free(bi); meos_free(bb); meos_free(bf);
  }
  printf("tnumber_distance_no_answer_test: %ld answers, %ld pairs of operands "
    "apart in time, %ld answers wrong\n", n, apart, bad);
  assert(apart > 0);
  assert(bad == 0);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
