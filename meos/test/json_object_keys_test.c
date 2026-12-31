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
 * @brief A program that tests that the keys of a JSON object are answered in
 * the order the object states them
 * @details Each object is asked its keys through #json_object_keys, which
 * reads the text of a JSON value, and through #jsonb_object_keys, whose keys
 * are sorted as JSONB holds them. The keys of a nested object are none of its
 * parent's, an object of no key answers none, and an object of more keys than
 * the array first allocated answers each of them. Run under valgrind, which
 * the MEOS workflow does, the program also asks that each key is the caller's
 * to free.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o json_object_keys_test json_object_keys_test.c -L/usr/local/lib -lmeos -lm
 * @endcode
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_json.h>

/* The number of keys of an object the array is enlarged for */
#define MANY 300

static int failures;

/* Verify that the keys joined by a space are the expected text and free them,
 * the twin of #check of jsonpath_error_path_test.c */
static void
check(const char *what, text **keys, int count, const char *expected)
{
  char joined[256] = "";
  for (int i = 0; i < count; i++)
  {
    char *key = text_to_cstring(keys[i]);
    size_t len = strlen(joined);
    snprintf(joined + len, sizeof(joined) - len, "%s%s", i ? " " : "", key);
    meos_free(key); meos_free(keys[i]);
  }
  meos_free(keys);
  printf("%s: %d keys, %s\n", what, count, joined);
  if (meos_errno() != 0 || strcmp(joined, expected) != 0)
  {
    printf("  expected no error and %s\n", expected);
    failures++;
  }
  meos_errno_reset();
}

/* Verify the keys of an object read as JSON and as JSONB */
static void
keys_of(const char *json, const char *expected, const char *expectedb)
{
  int count = -1;
  text *js = json_in(json);
  Jsonb *jb = jsonb_in(json);
  char what[128];
  snprintf(what, sizeof(what), "json_object_keys of %s", json);
  text **keys = json_object_keys(js, &count);
  check(what, keys, count, expected);
  snprintf(what, sizeof(what), "jsonb_object_keys of %s", json);
  keys = jsonb_object_keys(jb, &count);
  check(what, keys, count, expectedb);
  meos_free(js); meos_free(jb);
}

int main(void)
{
  /* Initialize MEOS and install the error handler that reports through
   * meos_errno instead of exiting */
  meos_initialize();
  meos_initialize_noexit_error_handler();

  keys_of("{\"b\": 1, \"a\": \"x\", \"c\": null}", "b a c", "a b c");
  keys_of("{\"a\": {\"z\": 1}, \"b\": [{\"y\": 2}]}", "a b", "a b");
  keys_of("{\"a\\tb\": 1}", "a\tb", "a\tb");
  keys_of("{}", "", "");

  /* An object of more keys than the array first allocated */
  char many[MANY * 12 + 3] = "{";
  size_t len = 1;
  for (int i = 0; i < MANY; i++)
    len += (size_t) snprintf(many + len, sizeof(many) - len, "%s\"k%d\": 1",
      i ? ", " : "", i);
  snprintf(many + len, sizeof(many) - len, "}");
  text *js = json_in(many);
  int count = -1;
  text **keys = json_object_keys(js, &count);
  printf("json_object_keys of %d keys: %d\n", MANY, count);
  if (count != MANY)
  {
    printf("  expected %d keys\n", MANY);
    failures++;
  }
  for (int i = 0; i < count; i++)
  {
    char expected[16];
    snprintf(expected, sizeof(expected), "k%d", i);
    char *key = text_to_cstring(keys[i]);
    if (strcmp(key, expected) != 0)
    {
      printf("  expected %s, not %s\n", expected, key);
      failures++;
    }
    meos_free(key); meos_free(keys[i]);
  }
  meos_free(keys); meos_free(js);

  meos_finalize();
  printf("%d failure(s)\n", failures);
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
