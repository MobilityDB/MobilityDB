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
 * @brief Test how the append of an instant to a temporal sequence set reports
 * an error
 * @details The append of an instant to a sequence set appends it to the last
 * sequence of the set. The program verifies, under the noexit error handler
 * that every language binding installs, that an instant that this sequence
 * refuses, one before its end or one on another route, is reported by a NULL
 * answer and #meos_errno, and leaves the set as it is.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o append_instant_error_test append_instant_error_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_npoint.h>

/* Append an instant that the last sequence of the set refuses */
static void
check(const char *what, Temporal *ss, Temporal *inst, interpType interp)
{
  assert(ss); assert(inst);
  int count = temporal_num_instants(ss);
  for (int expand = 0; expand < 2; expand++)
  {
    meos_errno_reset();
    Temporal *result = temporal_append_tinstant(ss, (TInstant *) inst, interp,
      0.0, NULL, expand);
    int err = meos_errno();
    printf("%s, expand %d: %s, errno %d\n", what, expand,
      result ? "a value" : "NULL", err);
    assert(! result);
    assert(err == MEOS_ERR_INVALID_ARG_VALUE);
    assert(temporal_num_instants(ss) == count);
  }
  meos_free(ss); meos_free(inst);
  return;
}

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  check("an instant before the end of the set",
    tfloat_in("{[1@2001-01-01, 2@2001-01-02], [3@2001-01-04, 4@2001-01-05]}"),
    tfloat_in("5@2001-01-03"), LINEAR);
  check("another value at the end of the set",
    tfloat_in("{[1@2001-01-01, 2@2001-01-02], [3@2001-01-04, 4@2001-01-05]}"),
    tfloat_in("5@2001-01-05"), LINEAR);
  check("a network point on another route",
    tnpoint_in("{[Npoint(1, 0.1)@2001-01-01, Npoint(1, 0.2)@2001-01-02]}"),
    tnpoint_in("Npoint(2, 0.5)@2001-01-03"), LINEAR);
  check("a network point on another route, step interpolation",
    tnpoint_in("Interp=Step;{[Npoint(1, 0.1)@2001-01-01, "
      "Npoint(1, 0.1)@2001-01-02)}"),
    tnpoint_in("Npoint(2, 0.5)@2001-01-02"), STEP);

  meos_finalize();
  printf("append_instant_error_test: OK\n");
  return 0;
}
