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
 * @brief A program that checks the set operators of a set and a span or a
 * span set: a set answers them as its span set does
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o set_span_setops_test set_span_setops_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>

/* Report the answer of an operator, check its text and that it equals the
 * answer of the same operator on the set read as its span set */
static void
check(const char *call, SpanSet *result, const char *expected,
  SpanSet *composed)
{
  size_t size;
  char *out = result ? spanset_out(result, 0, &size) : NULL;
  printf("%s: %s, errno %d\n", call, out ? out : "NULL", meos_errno());
  assert(meos_errno() == 0);
  if (expected)
  {
    assert(out && strcmp(out, expected) == 0);
    assert(composed && spanset_eq(result, composed));
  }
  else
    assert(! result && ! composed);
  meos_free(out); meos_free(result); meos_free(composed);
}

/* Report the refusal of an operator and check the error code it leaves */
static void
refuse(const char *call, SpanSet *result, int errcode)
{
  printf("%s: %s, errno %d\n", call, result ? "answer" : "NULL",
    meos_errno());
  assert(! result);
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

  Set *is135 = intset_in("{1, 3, 5}");
  Set *is311 = intset_in("{3, 11}");
  Span *i24 = intspan_in("[2, 4]");
  Span *i59 = intspan_in("[5, 9]");
  SpanSet *iss = intspanset_in("{[1, 2], [4, 9]}");
  Set *ts135 = tstzset_in("{2001-01-01, 2001-01-03, 2001-01-05}");
  Span *ts24 = tstzspan_in("[2001-01-02, 2001-01-04]");
  SpanSet *tss = tstzspanset_in(
    "{[2001-01-02, 2001-01-04], [2001-01-05, 2001-01-06]}");
  Span *f24 = floatspan_in("[2, 4]");
  Set *txt = textset_in("{a}");
  assert(is135 && is311 && i24 && i59 && iss && ts135 && ts24 && tss && f24 && txt);
  SpanSet *iss135 = set_to_spanset(is135);
  SpanSet *iss311 = set_to_spanset(is311);
  SpanSet *tss135 = set_to_spanset(ts135);
  meos_errno_reset();

  /* The union, in either order */
  check("union_set_span({1,3,5}, [2,4])", union_set_span(is135, i24),
    "{[1, 6)}", union_spanset_span(iss135, i24));
  check("union_span_set([2,4], {1,3,5})", union_span_set(i24, is135),
    "{[1, 6)}", union_span_spanset(i24, iss135));
  check("union_set_spanset({3,11}, {[1,2],[4,9]})",
    union_set_spanset(is311, iss), "{[1, 10), [11, 12)}",
    union_spanset_spanset(iss311, iss));
  check("union_spanset_set({[1,2],[4,9]}, {3,11})",
    union_spanset_set(iss, is311), "{[1, 10), [11, 12)}",
    union_spanset_spanset(iss, iss311));

  /* The intersection, in either order */
  check("intersection_set_span({1,3,5}, [2,4])",
    intersection_set_span(is135, i24), "{[3, 4)}",
    intersection_spanset_span(iss135, i24));
  check("intersection_span_set([2,4], {1,3,5})",
    intersection_span_set(i24, is135), "{[3, 4)}",
    intersection_span_spanset(i24, iss135));
  check("intersection_set_spanset(ts {1,3,5}, ts {[2,4],[5,6]})",
    intersection_set_spanset(ts135, tss),
    "{[2001-01-03 00:00:00+00, 2001-01-03 00:00:00+00], "
    "[2001-01-05 00:00:00+00, 2001-01-05 00:00:00+00]}",
    intersection_spanset_spanset(tss135, tss));
  check("intersection_spanset_set(ts {[2,4],[5,6]}, ts {1,3,5})",
    intersection_spanset_set(tss, ts135),
    "{[2001-01-03 00:00:00+00, 2001-01-03 00:00:00+00], "
    "[2001-01-05 00:00:00+00, 2001-01-05 00:00:00+00]}",
    intersection_spanset_spanset(tss, tss135));
  /* Disjoint operands have no intersection */
  check("intersection_set_span({3,11}, [5,9])",
    intersection_set_span(is311, i59), NULL, NULL);

  /* The difference, in either order */
  check("minus_set_span({1,3,5}, [2,4])", minus_set_span(is135, i24),
    "{[1, 2), [5, 6)}", minus_spanset_span(iss135, i24));
  check("minus_span_set(ts [2,4], ts {1,3,5})", minus_span_set(ts24, ts135),
    "{[2001-01-02 00:00:00+00, 2001-01-03 00:00:00+00), "
    "(2001-01-03 00:00:00+00, 2001-01-04 00:00:00+00]}",
    minus_span_spanset(ts24, tss135));
  check("minus_set_spanset({3,11}, {[1,2],[4,9]})",
    minus_set_spanset(is311, iss), "{[3, 4), [11, 12)}",
    minus_spanset_spanset(iss311, iss));
  check("minus_spanset_set({[1,2],[4,9]}, {3,11})",
    minus_spanset_set(iss, is311), "{[1, 3), [4, 10)}",
    minus_spanset_spanset(iss, iss311));

  /* A set without a span type is refused */
  refuse("union_set_span(textset, [2,4])", union_set_span(txt, i24),
    MEOS_ERR_INVALID_ARG_TYPE);
  /* A set and a span of different base types are refused */
  refuse("union_set_span({1,3,5}, float [2,4])", union_set_span(is135, f24),
    MEOS_ERR_INVALID_ARG_TYPE);
  refuse("minus_span_set(float [2,4], {1,3,5})", minus_span_set(f24, is135),
    MEOS_ERR_INVALID_ARG_TYPE);
  /* A null operand is reported rather than read */
  refuse("intersection_set_span(NULL, [2,4])",
    intersection_set_span(NULL, i24), MEOS_ERR_INVALID_ARG);
  refuse("minus_spanset_set({[1,2],[4,9]}, NULL)",
    minus_spanset_set(iss, NULL), MEOS_ERR_INVALID_ARG);

  /* A set is as far from a span or a span set as its span set is */
  Set *is12 = intset_in("{1, 2}");
  Set *is2030 = intset_in("{20, 30}");
  Set *fs = floatset_in("{1.5, 2.5}");
  Span *f455 = floatspan_in("[4.5, 5]");
  Span *ts79 = tstzspan_in("[2001-01-07, 2001-01-09]");
  SpanSet *iss12 = set_to_spanset(is12);
  SpanSet *iss2030 = set_to_spanset(is2030);
  SpanSet *fss = set_to_spanset(fs);
  meos_errno_reset();
  int d = distance_intset_intspan(is12, i59);
  printf("distance_intset_intspan({1,2}, [5,9]): %d\n", d);
  assert(d == 3 && d == distance_intspanset_intspan(iss12, i59));
  d = distance_intset_intspanset(is2030, iss);
  printf("distance_intset_intspanset({20,30}, {[1,2],[4,9]}): %d\n", d);
  assert(d == 11 && d == distance_intspanset_intspanset(iss2030, iss));
  double fd = distance_floatset_floatspan(fs, f455);
  printf("distance_floatset_floatspan({1.5,2.5}, [4.5,5]): %g\n", fd);
  assert(fd == 2.0 && fd == distance_floatspanset_floatspan(fss, f455));
  Interval *td = distance_tstzset_tstzspan(ts135, ts79);
  Interval *td1 = distance_tstzspanset_tstzspan(tss135, ts79);
  Interval *twodays = interval_in("2 days", -1);
  size_t size;
  char *td_out = interval_out(td, &size);
  printf("distance_tstzset_tstzspan(ts {1,3,5}, ts [7,9]): %s\n", td_out);
  assert(interval_cmp(td, twodays) == 0 && interval_cmp(td, td1) == 0);
  assert(meos_errno() == 0);
  meos_free(td_out); meos_free(td); meos_free(td1); meos_free(twodays);
  /* ... and refuses what its siblings refuse */
  d = distance_intset_intspan(NULL, i24);
  printf("distance_intset_intspan(NULL, [2,4]): %d, errno %d\n", d,
    meos_errno());
  assert(d == -1 && meos_errno() == MEOS_ERR_INVALID_ARG);
  meos_errno_reset();
  d = distance_intset_intspan(is135, f24);
  printf("distance_intset_intspan({1,3,5}, float [2,4]): %d, errno %d\n", d,
    meos_errno());
  assert(d == -1 && meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  td = distance_tstzset_tstzspan(is135, ts24);
  printf("distance_tstzset_tstzspan({1,3,5}, ts [2,4]): %s, errno %d\n",
    td ? "answer" : "NULL", meos_errno());
  assert(! td && meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  meos_errno_reset();
  meos_free(is12); meos_free(is2030); meos_free(fs); meos_free(f455); meos_free(ts79);
  meos_free(iss12); meos_free(iss2030); meos_free(fss);

  meos_free(is135); meos_free(is311); meos_free(i24); meos_free(i59); meos_free(iss); meos_free(ts135);
  meos_free(ts24); meos_free(tss); meos_free(f24); meos_free(txt); meos_free(iss135); meos_free(iss311);
  meos_free(tss135);

  /* Finalize MEOS */
  meos_finalize();
  printf("set_span_setops_test: all checks passed\n");
  return EXIT_SUCCESS;
}
