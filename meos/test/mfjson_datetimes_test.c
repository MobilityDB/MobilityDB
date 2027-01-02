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
 * @brief A program that reads the datetimes of MF-JSON texts
 * @details The datetimes of an MF-JSON are input. A text of any length is read
 * as a timestamp or refused, and a member that is not a text is refused. A
 * time zone written with its name makes a valid datetime longer than the ones
 * MEOS writes.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o mfjson_datetimes_test mfjson_datetimes_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>

/* Read a temporal value whose single datetime, or second datetime, is given */
static Temporal *
read_datetime(const char *datetime, bool text, bool geo, bool second)
{
  size_t size = strlen(datetime) + 300;
  char *mfjson = malloc(size);
  const char *value = geo ? "[1,1]" : "\"abc\"";
  const char *first = second ? "\"2001-01-01T00:00:00+00\"," : "";
  const char *quote = text ? "\"" : "";
  snprintf(mfjson, size, "{\"type\":\"%s\",\"interpolation\":\"Discrete\","
    "\"%s\":[%s%s%s],\"datetimes\":[%s%s%s%s]}",
    geo ? "MovingPoint" : "MovingText", geo ? "coordinates" : "values", value,
    second ? "," : "", second ? value : "", first, quote, datetime, quote);
  Temporal *result = geo ? tgeompoint_from_mfjson(mfjson) :
    ttext_from_mfjson(mfjson);
  free(mfjson);
  return result;
}

/* Check that a datetime is refused, alone and after a valid one, by a type
 * whose values are released */
static void
check_refused(const char *name, const char *datetime, bool text)
{
  for (int i = 0; i < 4; i++)
  {
    meos_errno_reset();
    Temporal *temp = read_datetime(datetime, text, i % 2, i / 2);
    if (i == 0)
      printf("%s: error %d\n", name, meos_errno());
    assert(! temp && meos_errno() != MEOS_SUCCESS);
  }
  meos_errno_reset();
}

/* Check that a datetime is read as a timestamp */
static void
check_read(const char *datetime, const char *expected)
{
  TimestampTz t = timestamptz_in(expected, -1);
  for (int i = 0; i < 2; i++)
  {
    Temporal *temp = read_datetime(datetime, true, i, false);
    assert(temp && temporal_start_timestamptz(temp) == t);
    free(temp);
  }
  printf("%s\n", datetime);
}

/* Main program */
int main(void)
{
  meos_initialize();
  meos_initialize_timezone("UTC");
  meos_initialize_noexit_error_handler();

  check_read("2001-01-01T08:00:00+00", "2001-01-01 08:00:00+00");
  check_read("2001-01-01 08:00:00+00", "2001-01-01 08:00:00+00");
  check_read("2001-01-01", "2001-01-01 00:00:00+00");
  check_read("20010101T080000Z", "2001-01-01 08:00:00+00");
  check_read("2001-01-01T08:00:00.123456 Europe/Brussels",
    "2001-01-01 07:00:00.123456+00");

  /* One character below the size of 33, at it, above it, and far above */
  const size_t lengths[] = {32, 33, 34, 400, 100000};
  for (size_t i = 0; i < sizeof(lengths) / sizeof(size_t); i++)
  {
    char *datetime = malloc(lengths[i] + 1);
    memset(datetime, 'x', lengths[i]);
    datetime[lengths[i]] = '\0';
    check_refused("text", datetime, true);
    free(datetime);
  }
  check_refused("empty text", "", true);
  check_refused("out of range", "300000-01-01", true);
  check_refused("out of range", "4800-01-01 BC", true);
  check_refused("null", "null", false);
  check_refused("number", "5", false);
  check_refused("array", "[]", false);

  /* The array is missing, or has another number of elements */
  const char *mfjson[] = {
    "{\"type\":\"MovingText\",\"interpolation\":\"Discrete\","
      "\"values\":[\"abc\"]}",
    "{\"type\":\"MovingText\",\"interpolation\":\"Discrete\","
      "\"values\":[\"a\",\"b\"],\"datetimes\":[\"2001-01-01T00:00:00+00\"]}"};
  for (int i = 0; i < 2; i++)
  {
    assert(! ttext_from_mfjson(mfjson[i]) && meos_errno() != MEOS_SUCCESS);
    meos_errno_reset();
  }

  meos_finalize();
  return EXIT_SUCCESS;
}
