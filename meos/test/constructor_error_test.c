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
 * @brief A program that tests that a temporal pose and a temporal circular
 * buffer are not built from a temporal float holding an angle or a radius
 * that the type refuses
 * @details Under an error handler that returns, the constructor of a pose
 * answers NULL for an angle outside of ]-pi, pi] and the one of a circular
 * buffer for a negative radius. #tpose_make and #tcbuffer_make must then
 * answer NULL and raise that one error, for an instant, a sequence of one and
 * of two instants, and a sequence set of one and of two sequences. The same
 * points with a valid float must answer and raise none.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o constructor_error_test constructor_error_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_cbuffer.h>
#include <meos_pose.h>

/* A temporal point, a temporal float whose values are angles and radii, and
 * one holding a value that is neither */
static const char *cases[][3] = {
  {"Point(1 1)@2001-01-01", "1@2001-01-01", "-4@2001-01-01"},
  {"[Point(1 1)@2001-01-01]", "[1@2001-01-01]", "[-4@2001-01-01]"},
  {"[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]",
    "[1@2001-01-01, 2@2001-01-02]", "[-4@2001-01-01, 1@2001-01-02]"},
  {"[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]",
    "[1@2001-01-01, 2@2001-01-02]", "[1@2001-01-01, -4@2001-01-02]"},
  {"{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]}",
    "{[1@2001-01-01, 2@2001-01-02]}", "{[1@2001-01-01, -4@2001-01-02]}"},
  {"{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 3)@2001-01-03]}",
    "{[1@2001-01-01, 2@2001-01-02], [3@2001-01-03]}",
    "{[1@2001-01-01, 2@2001-01-02], [-4@2001-01-03]}"},
};

static int failures;
static int nerrors;
static int first_code;

/* Count the errors raised by a call and keep the code of the first one */
static void
count_errors(int errlevel, int errcode, const char *errmsg)
{
  if (nerrors++ == 0)
    first_code = errcode;
  printf("  error of level %d, code %d: %s\n", errlevel, errcode, errmsg);
}

/* Check the answer of a constructor and the errors it raised, where code is
 * the one of the error expected, 0 for none */
static void
check(const char *what, const char *value, Temporal *result, int code)
{
  int expected = code ? 1 : 0;
  printf("%s with %s: %s, %d error(s)\n", what, value,
    result ? "answer" : "no answer", nerrors);
  if ((result == NULL) != (code != 0) || nerrors != expected ||
      first_code != code)
  {
    printf("  expected %s\n", code ? "no answer and the error of the value" :
      "an answer and no error");
    failures++;
  }
  meos_free(result);
  nerrors = first_code = 0;
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_error_handler(&count_errors);

  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
  {
    Temporal *point = tgeompoint_in(cases[i][0]);
    Temporal *valid = tfloat_in(cases[i][1]);
    Temporal *refused = tfloat_in(cases[i][2]);
    check("tpose", cases[i][1], tpose_make(point, valid), 0);
    check("tcbuffer", cases[i][1], tcbuffer_make(point, valid), 0);
    check("tpose", cases[i][2], tpose_make(point, refused),
      MEOS_ERR_VALUE_OUT_OF_RANGE);
    check("tcbuffer", cases[i][2], tcbuffer_make(point, refused),
      MEOS_ERR_INVALID_ARG_VALUE);
    meos_free(point); meos_free(valid); meos_free(refused);
  }

  printf("%d unexpected answers\n", failures);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
