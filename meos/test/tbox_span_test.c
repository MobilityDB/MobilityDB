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
 * @brief A program that checks the value span of a temporal box against the
 * value span of the temporal number the box bounds
 * @details The box of a temporal number (#tnumber_to_tbox) holds the value
 * span of the number, so over a grid of integer, big integer and float
 * temporal numbers #tbox_to_span of the box is #tnumber_to_span of the
 * number, and it is the typed reader of the box's own type (#tbox_to_intspan,
 * #tbox_to_bigintspan, #tbox_to_floatspan); a box without value dimension is
 * refused with #MEOS_ERR_INVALID_ARG_VALUE.
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tbox_span_test tbox_span_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>

/* Check the value span of the box of a temporal number */
static void
check(const char *text, Temporal *temp, Span *(*typed)(const TBox *))
{
  assert(temp);
  TBox *box = tnumber_to_tbox(temp);
  Span *result = tbox_to_span(box);
  Span *expected = tnumber_to_span(temp);
  Span *own = typed(box);
  size_t size;
  char *out = span_out(result, 6, &size);
  printf("tbox_to_span(%s): %s\n", text, out);
  assert(meos_errno() == MEOS_SUCCESS);
  assert(span_eq(result, expected));
  assert(span_eq(result, own));
  meos_free(out); meos_free(own); meos_free(expected); meos_free(result); meos_free(box); meos_free(temp);
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  /* The grid: a sequence, a sequence set and an instant of every number
   * type, the big integers past the 32-bit range */
  const char *seqs[] = {"[%s@2001-01-01, %s@2001-01-03]",
    "{[%s@2001-01-01, %s@2001-01-02], [%s@2001-01-04, %s@2001-01-05]}"};
  const long long scale[] = {1, 1000000000LL};
  char lo[32], hi[32], buf[256];
  int n = 0;
  for (int v = -9; v <= 9; v += 3)
  {
    for (int w = v; w <= v + 6; w += 2)
    {
      for (int i = 0; i < 2; i++)
      {
        for (int k = 0; k < 2; k++)
        {
          snprintf(lo, sizeof(lo), "%lld", v * scale[k]);
          snprintf(hi, sizeof(hi), "%lld", w * scale[k]);
          snprintf(buf, sizeof(buf), seqs[i], lo, hi, hi, lo);
          if (k == 0)
            check(buf, tint_in(buf), tbox_to_intspan);
          check(buf, tbigint_in(buf), tbox_to_bigintspan);
          n += k == 0 ? 2 : 1;
        }
        snprintf(lo, sizeof(lo), "%g", v + 0.25);
        snprintf(hi, sizeof(hi), "%g", w + 0.5);
        snprintf(buf, sizeof(buf), seqs[i], lo, hi, hi, lo);
        check(buf, tfloat_in(buf), tbox_to_floatspan);
        n++;
      }
    }
    snprintf(buf, sizeof(buf), "%d@2001-01-01", v);
    check(buf, tint_in(buf), tbox_to_intspan);
    n++;
  }
  printf("%d boxes\n", n);

  /* A box without value dimension has no value span */
  TBox *tonly = tbox_in("TBOX T([2001-01-01, 2001-01-05])");
  meos_errno_reset();
  Span *none = tbox_to_span(tonly);
  printf("tbox_to_span(TBOX T(...)): %s, errno %d\n", none ? "span" : "NULL",
    meos_errno());
  assert(! none);
  assert(meos_errno() == MEOS_ERR_INVALID_ARG_VALUE);
  meos_errno_reset();
  meos_free(tonly);

  meos_finalize();
  return EXIT_SUCCESS;
}
