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
 * @brief A program that gives arrays of temporal values of two types, or with
 * a null value, to the functions that merge them or make a value of them
 * @details The values of an array have one temporal type, as the two arguments
 * of `temporal_merge` have. An array that mixes two of them is refused with the
 * error of an invalid type, one that holds a null value with the error of a
 * null argument, and an array of one type gives an answer.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o temporal_array_test temporal_array_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_rgeo.h>

/* Merge two values of distinct types in both orders, and the first one with the
 * same value ten days later */
static void
check_merge(const char *geo, const char *number)
{
  Temporal *temp1 = tgeometry_in(geo);
  Temporal *temp2 = tfloat_in(number);
  assert(temp1 && temp2);
  for (int i = 0; i < 2; i++)
  {
    Temporal *values[2] = {i ? temp2 : temp1, i ? temp1 : temp2};
    meos_errno_reset();
    Temporal *result = temporal_merge_array(values, 2);
    printf("%s and %s: error %d\n", i ? number : geo, i ? geo : number,
      meos_errno());
    assert(! result && meos_errno() == MEOS_ERR_INVALID_ARG_TYPE);
  }
  for (int i = 0; i < 2; i++)
  {
    Temporal *values[2] = {i ? NULL : temp1, i ? temp1 : NULL};
    meos_errno_reset();
    Temporal *result = temporal_merge_array(values, 2);
    assert(! result && meos_errno() == MEOS_ERR_INVALID_ARG);
  }
  meos_errno_reset();
  Interval *shift = interval_in("10 days", -1);
  Temporal *later = temporal_shift_time(temp1, shift);
  Temporal *values[2] = {temp1, later};
  Temporal *result = temporal_merge_array(values, 2);
  assert(result && meos_errno() == MEOS_SUCCESS);
  assert(temporal_num_instants(result) == 2 * temporal_num_instants(temp1));
  free(result); free(later); free(shift); free(temp1); free(temp2);
}

/* Check that an array is refused with a given error */
static void
check_refused(const char *name, void *result, int error)
{
  printf("%s: error %d\n", name, meos_errno());
  assert(! result && meos_errno() == error);
  meos_errno_reset();
}

/* Check that an array gives an answer and release it */
static void
check_answer(const char *name, void *result)
{
  printf("%s: %s\n", name, result ? "answer" : "null");
  assert(result && meos_errno() == MEOS_SUCCESS);
  free(result);
}

/* Make sequences and sequence sets of arrays of instants */
static void
check_make(void)
{
  TInstant *geo = (TInstant *) tgeometry_in("Point(1 1)@2001-01-01");
  TInstant *float1 = (TInstant *) tfloat_in("1.5@2001-01-01");
  TInstant *float2 = (TInstant *) tfloat_in("2.5@2001-01-02");
  TInstant *int2 = (TInstant *) tint_in("2@2001-01-02");
  TInstant *point2 = (TInstant *) tgeompoint_in("Point(2 2)@2001-01-02");
  Interval *maxt = interval_in("10 days", -1);
  TInstant *geo_float[2] = {geo, float2}, *float_int[2] = {float1, int2},
    *float_point[2] = {float1, point2}, *float_null[2] = {float1, NULL},
    *null_float[2] = {NULL, float1}, *floats[2] = {float1, float2};
  const int type = MEOS_ERR_INVALID_ARG_TYPE, null = MEOS_ERR_INVALID_ARG;

  check_refused("tsequence_make", tsequence_make(geo_float, 2, true, false,
    STEP, true), type);
  check_refused("tsequence_make", tsequence_make(float_null, 2, true, false,
    STEP, true), null);
  check_answer("tsequence_make", tsequence_make(floats, 2, true, true, STEP,
    true));
  /* Without gaps, with a maximum time, and with a maximum distance */
  for (int i = 0; i < 3; i++)
  {
    const Interval *t = (i == 1) ? maxt : NULL;
    double dist = (i == 2) ? 5.0 : -1.0;
    check_refused("tsequenceset_make_gaps", tsequenceset_make_gaps(geo_float, 2,
      STEP, t, dist), type);
    check_refused("tsequenceset_make_gaps", tsequenceset_make_gaps(float_int, 2,
      LINEAR, t, dist), type);
    check_refused("tsequenceset_make_gaps", tsequenceset_make_gaps(float_point,
      2, LINEAR, t, dist), type);
    check_refused("tsequenceset_make_gaps", tsequenceset_make_gaps(float_null,
      2, LINEAR, t, dist), null);
    check_refused("tsequenceset_make_gaps", tsequenceset_make_gaps(null_float,
      2, LINEAR, t, dist), null);
    check_answer("tsequenceset_make_gaps", tsequenceset_make_gaps(floats, 2,
      LINEAR, t, dist));
  }

  /* The same for a temporal rigid geometry */
  GSERIALIZED *body = geom_in("Polygon((0 0,1 0,0 1,0 0))", -1);
  TInstant *rgeo1 = (TInstant *) trgeometry_in(
    "Polygon((0 0,1 0,0 1,0 0));Pose(Point(1 1), 0.5)@2001-01-01");
  TInstant *rgeo2 = (TInstant *) trgeometry_in(
    "Polygon((0 0,1 0,0 1,0 0));Pose(Point(2 2), 0.5)@2001-01-02");
  TInstant *rgeo_float[2] = {rgeo1, float2}, *rgeo_null[2] = {rgeo1, NULL},
    *rgeos[2] = {rgeo1, rgeo2}, *unordered[2] = {rgeo2, rgeo1};
  check_refused("trgeometryseq_make", trgeometryseq_make(body, rgeo_float, 2,
    true, true, LINEAR, true), type);
  check_refused("trgeometryseq_make", trgeometryseq_make(body, floats, 2,
    true, true, LINEAR, true), type);
  check_refused("trgeometryseq_make", trgeometryseq_make(body, rgeo_null, 2,
    true, true, LINEAR, true), null);
  for (int i = 0; i < 3; i++)
  {
    const Interval *t = (i == 1) ? maxt : NULL;
    double dist = (i == 2) ? 5.0 : -1.0;
    check_refused("trgeometryseqset_make_gaps", trgeometryseqset_make_gaps(body,
      rgeo_float, 2, LINEAR, t, dist), type);
    check_refused("trgeometryseqset_make_gaps", trgeometryseqset_make_gaps(body,
      rgeo_null, 2, LINEAR, t, dist), null);
    check_answer("trgeometryseqset_make_gaps", trgeometryseqset_make_gaps(body,
      rgeos, 2, LINEAR, t, dist));
  }
  /* The instants of one type are not ordered on time */
  assert(! trgeometryseqset_make_gaps(body, unordered, 2, LINEAR, NULL, -1.0));
  assert(meos_errno() != MEOS_SUCCESS);
  meos_errno_reset();

  TSequence *seq = trgeometryseq_make(body, rgeos, 2, true, true, LINEAR, true);
  TSequence *fseq = tsequence_make(floats, 2, true, true, LINEAR, true);
  TSequence *seq_null[2] = {seq, NULL}, *seq_float[2] = {seq, fseq};
  check_refused("trgeometryseqset_make", trgeometryseqset_make(body, seq_null, 2,
    true), null);
  check_refused("trgeometryseqset_make", trgeometryseqset_make(body, seq_float,
    2, true), type);
  check_refused("trgeometryseqset_make", trgeometryseqset_make(body, &fseq, 1,
    true), type);
  check_answer("trgeometryseqset_make", trgeometryseqset_make(body, &seq, 1,
    true));

  free(seq); free(fseq); free(body); free(rgeo1); free(rgeo2); free(maxt);
  free(geo); free(float1); free(float2); free(int2); free(point2);
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_noexit_error_handler();

  check_merge("Point(1 1)@2001-01-01", "1.5@2001-01-01");
  check_merge("Point(1 1)@2001-01-01", "1.5@2001-01-02");
  check_merge("{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}",
    "{1.5@2001-01-01, 2.5@2001-01-03}");
  check_merge("[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]",
    "Interp=Step;[1.5@2001-01-03, 2.5@2001-01-04]");
  check_merge("{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]}",
    "Interp=Step;{[1.5@2001-01-03, 2.5@2001-01-04]}");

  meos_errno_reset();
  check_make();

  meos_finalize();
  return EXIT_SUCCESS;
}
