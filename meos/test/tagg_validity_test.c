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
 * @brief A program that tests how the transition functions of the temporal
 * aggregates of the MEOS API report a value they cannot aggregate with their
 * state under the noexit error handler
 * @details A temporal aggregate keeps values of one subtype and one
 * interpolation in its state (#temporal_skiplist_common). A binding calling
 * a transition function with a value of another interpolation or subtype
 * receives the error #MEOS_ERR_AGGREGATION_ERROR, as the 040_temporal_aggfuncs
 * test reads it in SQL, and the state keeps the values it holds.
 *
 * The program verifies that #tfloat_tsum_transfn, #tfloat_tmax_transfn and
 * #tnumber_tavg_transfn refuse a temporal float of step interpolation added
 * to a state of linear ones, that #tnumber_tavg_transfn refuses a temporal
 * integer added to a state of temporal floats, whose transformed values are
 * of step and linear interpolation, and that #tint_tsum_transfn refuses a
 * sequence added to a state of instants, each state then answering, as
 * wagg_validity_test.c reads an answer, the aggregate of the value it holds.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tagg_validity_test tagg_validity_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>

/* The transition function of a temporal aggregate */
typedef SkipList *(*tagg_transfn)(SkipList *, const Temporal *);

/* Main program */
int main(void)
{
  size_t size_out;
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  Temporal *linear = tfloat_in("[1@2001-01-01, 3@2001-01-03]");
  Temporal *step = tfloat_in("Interp=Step;[2@2001-01-02, 2@2001-01-04]");
  Temporal *tint = tint_in("[2@2001-01-02, 2@2001-01-04]");
  Temporal *inst = tint_in("1@2001-01-01");
  Temporal *seq = tint_in("[2@2001-01-02, 2@2001-01-04]");
  assert(linear && step && tint && inst && seq);

  static const char *names[] = { "tfloat_tsum_transfn",
    "tfloat_tmax_transfn", "tnumber_tavg_transfn", "tnumber_tavg_transfn",
    "tint_tsum_transfn" };
  tagg_transfn fns[] = { &tfloat_tsum_transfn, &tfloat_tmax_transfn,
    &tnumber_tavg_transfn, &tnumber_tavg_transfn, &tint_tsum_transfn };
  const Temporal *firsts[] = { linear, linear, linear, linear, inst };
  const Temporal *seconds[] = { step, step, step, tint, seq };
  /* The aggregate of the first value alone */
  static const char *expected[] = {
    "{[1@2001-01-01 00:00:00+00, 3@2001-01-03 00:00:00+00]}",
    "{[1@2001-01-01 00:00:00+00, 3@2001-01-03 00:00:00+00]}",
    "{[1@2001-01-01 00:00:00+00, 3@2001-01-03 00:00:00+00]}",
    "{[1@2001-01-01 00:00:00+00, 3@2001-01-03 00:00:00+00]}",
    "{1@2001-01-01 00:00:00+00}" };
  meos_errno_reset();

  for (int i = 0; i < 5; i++)
  {
    SkipList *state = fns[i](NULL, firsts[i]);
    assert(state); assert(meos_errno() == 0);
    /* The second value is refused and the state keeps the first one */
    SkipList *after = fns[i](state, seconds[i]);
    int err = meos_errno();
    printf("%s(state, value of another kind): %s, errno %d\n", names[i],
      after == state ? "the state" : after ? "another state" : "NULL", err);
    assert(err == MEOS_ERR_AGGREGATION_ERROR);
    meos_errno_reset();
    Temporal *res = (fns[i] == &tnumber_tavg_transfn) ?
      tnumber_tavg_finalfn(state) : temporal_tagg_finalfn(state);
    char *out = res ? temporal_out(res, 0, &size_out) : NULL;
    printf("%s final: %s, errno %d\n", names[i], out ? out : "NULL",
      meos_errno());
    assert(out && strcmp(out, expected[i]) == 0); assert(meos_errno() == 0);
    meos_free(out); meos_free(res);
  }

  meos_free(linear); meos_free(step); meos_free(tint); meos_free(inst); meos_free(seq);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
