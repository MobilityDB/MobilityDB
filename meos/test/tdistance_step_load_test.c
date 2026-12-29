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
 * @brief Test that the distance of a value with linear interpolation and one
 * with step interpolation answers and leaves no memory behind
 * @details The lifting gives one sequence for each value of the step operand
 * and a last one, which holds the upper bound of the period or is left open
 * at it. The program computes distances ending in each of these ways, in both
 * orders of the operands, and checks their text. Run under valgrind with
 * --errors-for-leak-kinds=definite, as the MEOS smoke workflow runs every
 * load test, an instant of the last sequence left behind fails the run.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>

static int failures = 0;

/**
 * @brief Check the text of the distance of two temporal floats, in both
 * orders, as #check of json_like_regex_load_test.c checks one answer
 */
static void
check(const char *linear, const char *step, const char *expected)
{
  Temporal *temp1 = tfloat_in(linear);
  Temporal *temp2 = tfloat_in(step);
  for (int i = 0; i < 2; i++)
  {
    Temporal *dist = i ? tdistance_tnumber_tnumber(temp2, temp1) :
      tdistance_tnumber_tnumber(temp1, temp2);
    size_t size;
    char *str = dist ? temporal_out(dist, 6, &size) : NULL;
    if (! str || strcmp(str, expected) != 0)
    {
      printf("  FAIL %s and %s: %s, expected %s\n", linear, step,
        str ? str : "NULL", expected);
      failures++;
    }
    meos_free(str); meos_free(dist);
  }
  meos_free(temp1); meos_free(temp2);
}

int
main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");

  /* The last sequence is the instant at the upper bound */
  check("[1@2001-01-01, 3@2001-01-03]",
    "Interp=Step;[0@2001-01-01, 0@2001-01-03]",
    "[1@2001-01-01 00:00:00+00, 3@2001-01-03 00:00:00+00]");
  /* The step operand changes its value at the upper bound */
  check("[1@2001-01-01, 3@2001-01-03]",
    "Interp=Step;[0@2001-01-01, 1@2001-01-03]",
    "{[1@2001-01-01 00:00:00+00, 3@2001-01-03 00:00:00+00), "
    "[2@2001-01-03 00:00:00+00]}");
  /* The last sequence is left open at an exclusive upper bound */
  check("[1@2001-01-01, 3@2001-01-03)",
    "Interp=Step;[0@2001-01-01, 1@2001-01-02, 1@2001-01-05]",
    "{[1@2001-01-01 00:00:00+00, 2@2001-01-02 00:00:00+00), "
    "[1@2001-01-02 00:00:00+00, 2@2001-01-03 00:00:00+00)}");

  if (failures == 0)
    printf("tdistance_step_load test: all tests passed\n");
  meos_finalize();
  return failures ? 1 : 0;
}
