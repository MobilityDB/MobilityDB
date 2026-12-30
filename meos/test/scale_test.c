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
 * @brief A program that tests that scaling an extent answers the values its
 * width states
 * @details The width of an extent is the distance from its first to its last
 * value. Scaling places the first value where it is, the last one at the given
 * width from it, and the ones between by their distance to the first one in the
 * proportion of the two widths, whose integer part is taken for the integers,
 * the big integers and the dates. A single value has no
 * width to scale. The values that meet after scaling are stated once.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o scale_test scale_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_internal.h>

/* Number of cases and of cases failed */
static int cases = 0, failures = 0;

/* Verify the text of a value */
static void
answered(const char *name, char *result, const char *expected)
{
  cases++;
  if (! result || strcmp(result, expected) != 0)
  {
    failures++;
    printf("  FAIL %s: %s, expected %s\n", name, result ? result : "NULL",
      expected);
  }
  free(result);
}

/* Return the value span of the bounding box of a scaled temporal float */
static Span *
scaled_span(const Temporal *temp, double width)
{
  Temporal *scaled = tfloat_scale_value(temp, width);
  Span *result = tnumber_to_span(scaled);
  free(scaled);
  return result;
}

/* Scale the value read from a text and verify the text of the result */
#define SCALED(in, scale, out, text, width, expected) \
  do { \
    void *v = in(text); \
    void *r = scale; \
    answered(#in " " text " to " #width, r ? out : NULL, expected); \
    free(v); free(r); \
  } while (0)

#define SPAN(in, fn, text, width, expected) \
  SCALED(in, fn(v, width), span_out(r, 0, &size), text, width, expected)
#define SET(in, fn, text, width, expected) \
  SCALED(in, fn(v, width), set_out(r, 0, &size), text, width, expected)
#define SPANSET(in, fn, text, width, expected) \
  SCALED(in, fn(v, width), spanset_out(r, 0, &size), text, width, expected)
#define TINT(text, width, expected) \
  SCALED(tint_in, tint_scale_value(v, width), \
    temporal_out(r, 0, &size), text, width, expected)
#define TBIGINT(text, width, expected) \
  SCALED(tbigint_in, tbigint_scale_value(v, width), \
    temporal_out(r, 0, &size), text, width, expected)
#define TFLOAT(text, scale, maxdd, expected) \
  SCALED(tfloat_in, scale, temporal_out(r, maxdd, &size), text, scale, \
    expected)
#define TBOX(text, width, expected) \
  SCALED(tbox_in, tintbox_scale_value(v, width), tbox_out(r, 0, &size), \
    text, width, expected)

int
main(void)
{
  size_t size;
  meos_initialize();
  meos_initialize_timezone("UTC");

  /* A single value has no width to scale */
  SPAN(intspan_in, intspan_scale, "[5, 6)", 3, "[5, 6)");
  SPAN(bigintspan_in, bigintspan_scale, "[5, 6)", 3, "[5, 6)");
  SPAN(datespan_in, datespan_scale, "[2001-01-01, 2001-01-02)", 4,
    "[2001-01-01, 2001-01-02)");
  SET(intset_in, intset_scale, "{5}", 3, "{5}");
  SPANSET(intspanset_in, intspanset_scale, "{[5, 6)}", 3, "{[5, 6)}");
  TINT("[5@2001-01-01, 5@2001-01-02]", 3,
    "[5@2001-01-01 00:00:00+00, 5@2001-01-02 00:00:00+00]");
  TBOX("TBOXINT X([5, 5])", 3, "TBOXINT X([5, 6))");

  /* The last value is at the width from the first one */
  SPAN(intspan_in, intspan_scale, "[1, 3)", 4, "[1, 6)");
  SPAN(bigintspan_in, bigintspan_scale, "[1, 3)", 4, "[1, 6)");
  SPAN(datespan_in, datespan_scale, "[2001-01-01, 2001-01-03)", 4,
    "[2001-01-01, 2001-01-06)");
  SET(intset_in, intset_scale, "{1, 2, 3}", 4, "{1, 3, 5}");
  SET(bigintset_in, bigintset_scale, "{1, 2, 3}", 4, "{1, 3, 5}");
  SET(dateset_in, dateset_scale, "{2001-01-01, 2001-01-02, 2001-01-03}", 4,
    "{2001-01-01, 2001-01-03, 2001-01-05}");
  SPANSET(intspanset_in, intspanset_scale, "{[1, 3), [10, 20)}", 5,
    "{[1, 2), [3, 7)}");
  TBOX("TBOXINT X([1, 3])", 4, "TBOXINT X([1, 6))");
  /* 49 times the double nearest to 1/49 is below 1 */
  SET(intset_in, intset_scale, "{0, 49}", 1, "{0, 1}");
  TINT("{0@2001-01-01, 49@2001-01-02}", 1,
    "{0@2001-01-01 00:00:00+00, 1@2001-01-02 00:00:00+00}");
  TINT("[0@2001-01-01, 49@2001-01-02, 0@2001-01-03]", 1,
    "[0@2001-01-01 00:00:00+00, 1@2001-01-02 00:00:00+00, "
    "0@2001-01-03 00:00:00+00]");

  /* The values that meet after scaling are stated once */
  SET(intset_in, intset_scale, "{1, 2, 3, 50}", 10, "{1, 11}");
  SET(bigintset_in, bigintset_scale, "{1, 2, 3, 50}", 10, "{1, 11}");
  SET(dateset_in, dateset_scale, "{2001-01-01, 2001-01-02, 2001-02-19}", 10,
    "{2001-01-01, 2001-01-11}");
  TINT("[1@2001-01-01, 2@2001-01-02, 50@2001-01-03]", 10,
    "[1@2001-01-01 00:00:00+00, 11@2001-01-03 00:00:00+00]");
  TINT("{[1@2001-01-01, 2@2001-01-02, 50@2001-01-03], [3@2001-01-05]}", 10,
    "{[1@2001-01-01 00:00:00+00, 11@2001-01-03 00:00:00+00], "
    "[1@2001-01-05 00:00:00+00]}");
  /* The instants of a discrete sequence are kept, whatever their value */
  TINT("{1@2001-01-01, 2@2001-01-02, 50@2001-01-03}", 10,
    "{1@2001-01-01 00:00:00+00, 1@2001-01-02 00:00:00+00, "
    "11@2001-01-03 00:00:00+00}");

  /* The widths of big integers are exact beyond the integers of a double, up
   * to the one between the smallest and the largest big integer */
  SET(bigintset_in, bigintset_scale,
    "{0, 1152921504606846975, 1152921504606846976}", 1152921504606846976,
    "{0, 1152921504606846975, 1152921504606846976}");
  SET(bigintset_in, bigintset_scale,
    "{545786, 757718, 953894, 1038401, 1329165}", 1080809615442,
    "{545786, 292398150802, 563057572510, 679649896497, 1080810161228}");
  SET(bigintset_in, bigintset_scale, "{-9223372036854775808, "
    "-9223372036854775807, 9223372036854775807}", 10,
    "{-9223372036854775808, -9223372036854775798}");
  SPANSET(bigintspanset_in, bigintspanset_scale,
    "{[-9223372036854775808, -9223372036854775806), "
    "[9223372036854775800, 9223372036854775807)}", 10,
    "{[-9223372036854775808, -9223372036854775807), "
    "[-9223372036854775799, -9223372036854775797)}");
  TBIGINT("{0@2001-01-01, 2940924301540575@2001-01-02}", 695,
    "{0@2001-01-01 00:00:00+00, 695@2001-01-02 00:00:00+00}");
  TBIGINT("{0@2001-01-01, 1152921504606846976@2001-01-02}",
    1152921504606846977, "{0@2001-01-01 00:00:00+00, "
    "1152921504606846977@2001-01-02 00:00:00+00}");
  TBIGINT("{-9223372036854775808@2001-01-01, "
    "9223372036854775806@2001-01-02}", 10,
    "{-9223372036854775808@2001-01-01 00:00:00+00, "
    "-9223372036854775798@2001-01-02 00:00:00+00}");
  /* The floats that meet after scaling are stated once too */
  SCALED(floatset_in, floatset_scale(v, 0.0001), set_out(r, 4, &size),
    "{1, 1.0000000000000002, 3}", 0.0001, "{1, 1.0001}");

  TFLOAT("Interp=Step;[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]",
    tfloat_shift_value(v, 1e300), 1,
    "Interp=Step;[1e+300@2001-01-01 00:00:00+00, "
    "1e+300@2001-01-03 00:00:00+00]");
  /* The rounded last value meets another one at the width of the input */
  SCALED(floatset_in, floatset_scale(v, 1.6397323535934052),
    set_out(r, 15, &size),
    "{-0.74896633080542463, 0.89076602278798056, 0.89076602278798067}",
    1.6397323535934052, "{-0.748966330805425, 0.890766022787981}");
  TFLOAT("Interp=Step;[-0.74896633080542463@2001-01-01, "
    "0.89076602278798056@2001-01-02, 0.89076602278798067@2001-01-03, "
    "-0.74896633080542463@2001-01-04]",
    tfloat_scale_value(v, 1.6397323535934052), 4,
    "Interp=Step;[-0.749@2001-01-01 00:00:00+00, "
    "0.8908@2001-01-02 00:00:00+00, -0.749@2001-01-04 00:00:00+00]");
  TFLOAT("[1@2001-01-01, 1.0000000000000002@2001-01-02, "
    "1.0000000000000004@2001-01-03, 1.0000000000000002@2001-01-04, "
    "3@2001-01-05]", tfloat_scale_value(v, 0.0001), 4,
    "[1@2001-01-01 00:00:00+00, 1@2001-01-04 00:00:00+00, "
    "1.0001@2001-01-05 00:00:00+00]");
  /* The sequences whose bounds meet are joined */
  TFLOAT("{[1@2001-01-01, 1.5@2001-01-02), "
    "[1.5000000000000002@2001-01-02, 3@2001-01-03]}",
    tfloat_scale_value(v, 0.0001), 6,
    "{[1@2001-01-01 00:00:00+00, 1.000025@2001-01-02 00:00:00+00, "
    "1.0001@2001-01-03 00:00:00+00]}");
  /* The ratio of two widths can leave the range of a float they are in */
  TFLOAT("[0@2001-01-01, 1e-10@2001-01-02]", tfloat_scale_value(v, 1e300), 1,
    "[0@2001-01-01 00:00:00+00, 1e+300@2001-01-02 00:00:00+00]");
  SCALED(floatset_in, floatset_scale(v, 1e300), set_out(r, 4, &size),
    "{0, 5e-11, 1e-10}", 1e300, "{0, 5e+299, 1e+300}");
  /* The last value is the one of the bounding box */
  TFLOAT("[0.1@2001-01-01, 0.2@2001-01-02, 0.7@2001-01-03]",
    tfloat_scale_value(v, 0.9), 16, "[0.1@2001-01-01 00:00:00+00, "
    "0.25@2001-01-02 00:00:00+00, 1@2001-01-03 00:00:00+00]");
  /* A span whose bounds meet holds their value, as its floor does */
  SCALED(floatspan_in, floatspan_scale(v, 1e-17), span_out(r, 4, &size),
    "[1, 2)", 1e-17, "[1, 1]");
  SCALED(floatspanset_in, floatspanset_scale(v, 1e-17),
    spanset_out(r, 4, &size), "{[1, 2), [3, 4)}", 1e-17, "{[1, 1]}");
  SCALED(floatspanset_in, floatspanset_shift(v, 5), spanset_out(r, 4, &size),
    "{[0, 1e-20), [1, 2]}", 5, "{[5, 5], [6, 7]}");
  SCALED(tbox_in, tfloatbox_scale_value(v, 1e-17), tbox_out(r, 4, &size),
    "TBOXFLOAT X([1, 2))", 1e-17, "TBOXFLOAT X([1, 1])");
  /* The bounding box holds an instant whose value meets an exclusive bound */
  SCALED(tfloat_in, scaled_span(v, 0.0001), span_out(r, 4, &size),
    "[1@2001-01-01, 2.9999999999999996@2001-01-02, 3@2001-01-03)", 0.0001,
    "[1, 1.0001]");
  SCALED(tfloat_in, scaled_span(v, 0.0001), span_out(r, 4, &size),
    "{[1@2001-01-01, 2@2001-01-02), "
    "[2.9999999999999996@2001-01-03, 3@2001-01-04)}", 0.0001, "[1, 1.0001]");
  /* The width of the input can be beyond the largest float */
  SCALED(floatspan_in, floatspan_scale(v, 10), span_out(r, 4, &size),
    "[-3, 1.5e308]", 10, "[-3, 7]");
  SCALED(floatset_in, floatset_scale(v, 1e308), set_out(r, 4, &size),
    "{-1.5e308, 0, 1.5e308}", 1e308, "{-1.5e+308, -1e+308, -5e+307}");
  /* A value is shifted by the shift given, whatever the first one is */
  SCALED(floatset_in, floatset_shift(v, 1), set_out(r, 4, &size),
    "{-1e17, 0, 1}", 1, "{-1e+17, 1, 2}");
  SCALED(floatset_in, floatset_shift_scale(v, 1e17, 1000),
    set_out(r, 15, &size), "{0, 0.5, 1}", 1000,
    "{1e+17, 1.000000000000005e+17, 1.00000000000001e+17}");

  printf("%d of %d case(s) failed\n", failures, cases);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
