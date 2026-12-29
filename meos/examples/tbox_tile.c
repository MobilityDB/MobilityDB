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
 * @brief Split a temporal box into value tiles or value-time tiles
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tbox_tile tbox_tile.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <meos.h>

/* Maximum length in characters of a line in the output data */
#define MAX_LEN_LINE 1024

/* Main program */
int main(void)
{
  size_t size_out;
  char output_buffer[MAX_LEN_LINE];

  /* Set this parameter to choose between a temporal integer and a temporal 
   * float box */
  bool intspan = false;
  /* Set this parameter to enable/disable value split */
  bool valuesplit = true;
  /* Set this parameter to enable/disable time split */
  bool timesplit = false;

  /* Initialize MEOS */
  meos_initialize();
  text *utc = cstring_to_text("UTC");

  if (! valuesplit && ! timesplit)
  {
    printf("At least one of 'valuesplit' or 'timesplit' must be true\n");
    meos_finalize();
    return EXIT_FAILURE;
  }

  /* Initialize values for tiling */
  TBox *box = intspan ?
    tbox_in("TBOXINT XT([1,10],[2020-03-01, 2020-03-10])") :
    tbox_in("TBOXFLOAT XT([1,10],[2020-03-01, 2020-03-10])");
  Interval *interv = interval_in("5 days", -1);
  TimestampTz torigin = timestamptz_in("2020-03-01", -1);

  /* Perform tiling */
  TBox *boxes;
  Span *spans;
  int count;
  if (valuesplit && timesplit)
    boxes = intspan ?
      tintbox_value_time_tiles(box, 5, interv, 1, torigin, true, utc, &count) :
      tfloatbox_value_time_tiles(box, 5, interv, 1, torigin, true, utc,
        &count);
  else if (valuesplit)
    boxes = intspan ?
      tintbox_value_tiles(box, 5, 1, true, &count) :
      tfloatbox_value_tiles(box, 5, 1, true, &count);
  else
  {
    text *zone = cstring_to_text("UTC");
    spans = tstzspan_bins(&box->period, interv, torigin, true, zone, &count);
    meos_free(zone);
  }

  /* Print the input value to split */
  char *box_str = tbox_out(box, 3, &size_out);
  printf("------------------\n");
  printf("| Value to split |\n");
  printf("------------------\n\n");
  printf("%s\n\n", box_str);
  meos_free(box_str);

  /* Output the resulting tiles */
  printf("--------\n");
  printf("| Tiles |\n");
  printf("--------\n\n");
  for (int i = 0; i < count; i++)
  {
    char *tile_str = valuesplit ?
      tbox_out(&boxes[i], 3, &size_out) : span_out(&spans[i], 0, &size_out);
    snprintf(output_buffer, MAX_LEN_LINE - 1, "%d: %s\n", i + 1, tile_str);
    printf("%s", output_buffer);
    meos_free(tile_str);
  }

  /* Print information about the result */
  printf("\nNumber of tiles: %d\n", count);

  /* Finalize MEOS */
  meos_free(utc);
  meos_finalize();

  /* Clean up allocated objects */
  meos_free(box); meos_free(interv);
  if (valuesplit)
    meos_free(boxes);
  else
    meos_free(spans);

  /* Return */
  return EXIT_SUCCESS;
}
