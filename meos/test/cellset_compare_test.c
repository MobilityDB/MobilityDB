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
 * @brief A program that tests the ever and always equal of a temporal cell
 * and a set of cells
 * @details For each cell index, the ever equal answers 1 when the temporal
 * cell takes a cell of the set at some instant and the always equal when it
 * takes one at every instant, both forms answering alike with their arguments
 * swapped. The program verifies both over an instant, a step sequence the set
 * holds whole and one leaving it, and a sequence set, and that each function
 * reports a null set with MEOS_ERR_INVALID_ARG and an integer set with
 * MEOS_ERR_INVALID_ARG_TYPE, answering -1, as cellset_values_test checks the
 * values functions of the sets.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o cellset_compare_test cellset_compare_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_h3.h>
#include <meos_quadbin.h>
#include <meos_s2cell.h>

/* The ever and always equal of a set and a temporal cell, in both argument
 * orders, against the answers expected; then the errors of a null set and of
 * an integer set */
#define CHECK(fam, tfam, set, temp, ever, always, other) \
  do { \
    int e1 = ever_eq_##fam##set_t##fam(set, temp); \
    int e2 = ever_eq_t##fam##_##fam##set(temp, set); \
    int a1 = always_eq_##fam##set_t##fam(set, temp); \
    int a2 = always_eq_t##fam##_##fam##set(temp, set); \
    printf(#fam ": ever %d %d, always %d %d\n", e1, e2, a1, a2); \
    assert(e1 == ever && e2 == ever && a1 == always && a2 == always); \
    assert(meos_errno() == 0); \
    assert(always_eq_##fam##set_t##fam(NULL, temp) == -1 && \
      meos_errno() == MEOS_ERR_INVALID_ARG); \
    meos_errno_reset(); \
    assert(always_eq_t##fam##_##fam##set(temp, other) == -1 && \
      meos_errno() == MEOS_ERR_INVALID_ARG_TYPE); \
    meos_errno_reset(); \
  } while (0)

/* Each temporal cell of one family against the set {a, b}, c being no cell
 * of it */
#define FAMILY(fam, a, b, c) \
  do { \
    Set *set = fam##set_in("{" a ", " b "}"); \
    const char *temps[] = { \
      a "@2001-01-01", \
      "[" a "@2001-01-01, " b "@2001-01-02]", \
      "[" a "@2001-01-01, " c "@2001-01-02]", \
      "{[" c "@2001-01-01], [" b "@2001-01-02]}", \
      c "@2001-01-01"}; \
    const int ever[] = {1, 1, 1, 1, 0}; \
    const int always[] = {1, 1, 0, 0, 0}; \
    for (int i = 0; i < 5; i++) \
    { \
      Temporal *temp = t##fam##_in(temps[i]); \
      assert(temp); \
      CHECK(fam, t##fam, set, temp, ever[i], always[i], intset); \
      meos_free(temp); \
    } \
    meos_free(set); \
  } while (0)

/* Main program */
int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  Set *intset = intset_in("{1, 2}");
  assert(intset);

  FAMILY(h3index, "831c02fffffffff", "871fa44a8ffffff", "8a2a1072b59ffff");
  FAMILY(quadbin, "48a6227affffffff", "480fffffffffffff", "48a6227bffffffff");
  FAMILY(s2cell, "47c3c3", "54b5c9", "47c3c4");
  printf("ever and always equal of a cell set and a temporal cell: ok\n");

  meos_free(intset);

  /* Finalize MEOS */
  meos_finalize();
  return EXIT_SUCCESS;
}
