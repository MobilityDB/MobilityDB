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
 * @brief A simple program that applies multidimensional tiling to a temporal
 * float according to value and/or time bins
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tfloat_tile tfloat_tile.c -L/usr/local/lib -lmeos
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

  /* Initialize MEOS */
  meos_initialize();
  text *utc = cstring_to_text("UTC");

  Temporal *tfloat = tfloat_in("[1@2020-03-01, 10@2020-03-10]");
  Interval *interv = interval_in("2 days", -1);
  double vorigin = 0.0;
  TimestampTz torigin = timestamptz_in("2020-03-01", -1);

  bool valuesplit = true; /* Set this parameter to enable/disable value split */
  bool timesplit = true; /* Set this parameter to enable/disable time split */

  double *value_bins = NULL;
  TimestampTz *time_bins = NULL;
  Temporal **result;
  int count;
  if (valuesplit && timesplit)
    result = tfloat_value_time_split(tfloat, 2.0, interv, vorigin, torigin,
      true, utc, &value_bins, &time_bins, &count);
  else if (valuesplit)
    result = tfloat_value_split(tfloat, 2.0, vorigin, true, &value_bins,
      &count);
  else
    result = temporal_time_split(tfloat, interv, torigin, true, utc,
      &time_bins,
      &count);

  /* Print the input value to split */
  char *tfloat_str = temporal_out(tfloat, 3, &size_out);
  printf("------------------\n");
  printf("| Value to split |\n");
  printf("------------------\n\n");
  printf("%s\n\n", tfloat_str);
  meos_free(tfloat_str);

  /* Output the resulting fragments */
  printf("----------\n");
  printf("Fragments:\n");
  printf("----------\n\n");
  int i;
  for (i = 0; i < count; i++)
  {
    char *time_str = timesplit ? timestamptz_out(time_bins[i], &size_out) : "";
    char *temp_str = temporal_out(result[i], 3, &size_out);
    if (valuesplit)
      snprintf(output_buffer, sizeof(output_buffer), "%f, %s%s%s\n",
        value_bins[i], time_str, timesplit ? ", " : "", temp_str);
    else
      snprintf(output_buffer, sizeof(output_buffer), "%s, %s\n", time_str,
        temp_str);
    printf("%s", output_buffer);
    if (timesplit) meos_free(time_str);
    meos_free(result[i]); meos_free(temp_str);
  }

  /* Print information about the result */
  printf("\nNumber of fragments: %d\n", count);

  /* Finalize MEOS */
  meos_free(utc);
  meos_finalize();

  /* Free memory */
  meos_free(tfloat); meos_free(interv); meos_free(result);
  if (valuesplit)
    meos_free(value_bins);
  meos_free(time_bins);

  /* Return */
  return EXIT_SUCCESS;
}
