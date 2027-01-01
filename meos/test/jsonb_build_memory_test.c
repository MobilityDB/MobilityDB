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
 * @brief A program that tests that the operations answering a JSONB value
 * free what they build it with
 * @details An operation builds its answer in memory before converting it, as
 * a parsing does. No parsing runs between the operations here, so that each
 * one frees its own containers: the memory in use after many calls is that
 * before them.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o jsonb_build_memory_test jsonb_build_memory_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __GLIBC__
  #include <malloc.h>
#endif
#include <meos.h>
#include <meos_json.h>
#include <pg_text.h>

#define JB "{\"a\": 1, \"b\": {\"c\": [1, 2, 3]}, \"d\": \"text\", \"e\": null}"

/* Number of calls of each operation, and the bytes they may leave in use */
#define CALLS 1000
#define SLACK 32768

/* Number of operations tested */
#define OPERATIONS 9

/* The arguments of the operations */
static Jsonb *jb, *arr, *three;
static text *key, *path[1];

/**
 * @brief Return the bytes in use, 0 where the C library does not state them
 */
static size_t
bytes_in_use(void)
{
#if defined(__GLIBC__) && (__GLIBC__ > 2 || __GLIBC_MINOR__ >= 33)
  return mallinfo2().uordblks;
#else
  return 0;
#endif
}

/**
 * @brief Return the answer of an operation
 */
static Jsonb *
operation(int op)
{
  switch (op)
  {
    case 0: return jsonb_delete(jb, key);
    case 1: return jsonb_delete_array(jb, path, 1);
    case 2: return jsonb_delete_index(arr, 0);
    case 3: return jsonb_delete_path(jb, path, 1);
    case 4: return jsonb_concat(jb, jb);
    case 5: return jsonb_set(jb, path, 1, three, true);
    case 6: return jsonb_strip_nulls(jb, false);
    case 7: return jsonb_object_field(jb, key);
    default: return jsonb_array_element(arr, 1);
  }
}

/* Main program */
int main(void)
{
  static const char *expected[OPERATIONS] = {
    "{\"b\": {\"c\": [1, 2, 3]}, \"d\": \"text\", \"e\": null}",
    "{\"b\": {\"c\": [1, 2, 3]}, \"d\": \"text\", \"e\": null}",
    "[2, 3]",
    "{\"b\": {\"c\": [1, 2, 3]}, \"d\": \"text\", \"e\": null}",
    "{\"a\": 1, \"b\": {\"c\": [1, 2, 3]}, \"d\": \"text\", \"e\": null}",
    "{\"a\": 3, \"b\": {\"c\": [1, 2, 3]}, \"d\": \"text\", \"e\": null}",
    "{\"a\": 1, \"b\": {\"c\": [1, 2, 3]}, \"d\": \"text\"}",
    "1", "2"};

  meos_initialize();
  jb = jsonb_in(JB); arr = jsonb_in("[1, 2, 3]"); three = jsonb_in("3");
  key = cstring_to_text("a");
  path[0] = key;

  for (int op = 0; op < OPERATIONS; op++)
  {
    /* The first call allocates what the operation keeps for the next ones */
    Jsonb *res = operation(op);
    size_t size_out;
    char *out = jsonb_out(res, &size_out);
    assert(strcmp(out, expected[op]) == 0);
    meos_free(out); meos_free(res);
    size_t before = bytes_in_use();
    for (int i = 0; i < CALLS; i++)
      meos_free(operation(op));
    size_t after = bytes_in_use();
    printf("operation %d: %zu bytes in use before %d calls, %zu after\n", op,
      before, CALLS, after);
    assert(after <= before + SLACK);
  }

  meos_free(jb); meos_free(arr); meos_free(three); meos_free(key);
  meos_finalize();
  printf("jsonb_build_memory_test: all checks passed\n");
  return 0;
}
