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
 * point according to value and/or time bins
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tpoint_tile tpoint_tile.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <meos.h>
#include <meos_geo.h>

/* Maximum length in characters of a line in the output data */
#define MAX_LEN_LINE 1024

/* Main program */
int main(void)
{
  size_t size_out;
  char output_buffer[MAX_LEN_LINE];
  int i;

  /* Initialize MEOS */
  meos_initialize();
  text *utc = cstring_to_text("UTC");

  Temporal *tpoint = tgeompoint_in("[Point(1 1)@2020-03-01, Point(10 10)@2020-03-10]");
  Interval *interv = interval_in("2 days", -1);
  GSERIALIZED *sorigin = geom_in("Point(0 0 0)", -1);
  TimestampTz torigin = timestamptz_in("2020-03-01", -1);

  bool spacesplit = true; /* Set this parameter to enable/disable space split */
  bool timesplit = true; /* Set this parameter to enable/disable time split */
  bool bitmatrix = true; /* Set this parameter to enable/disable the bit matrix */
  bool border_inc = true; /* Set this parameter to include/exclude the upper
                             border of the extent */

  GSERIALIZED **space_bins = NULL;
  TimestampTz *time_bins = NULL;
  Temporal **result;
  int count;
  if (spacesplit && timesplit)
    result = tgeo_space_time_split(tpoint, 2.0, 2.0, 2.0, interv, sorigin,
      torigin, bitmatrix, border_inc, utc, &space_bins, &time_bins, &count);
  else if (spacesplit)
    result = tgeo_space_split(tpoint, 2.0, 2.0, 2.0, sorigin, bitmatrix,
      border_inc, &space_bins, &count);
  else
    result = temporal_time_split(tpoint, interv, torigin, true, utc,
      &time_bins,
      &count);
  meos_free(sorigin); meos_free(interv);

  /* Print the input value to split */
  char *tpoint_str = tspatial_as_ewkt(tpoint, 3, &size_out);
  printf("------------------\n");
  printf("| Value to split |\n");
  printf("------------------\n\n");
  printf("%s\n\n", tpoint_str);
  meos_free(tpoint_str); meos_free(tpoint);

  /* Output the resulting fragments */
  printf("-------------\n");
  printf("| Fragments |\n");
  printf("-------------\n\n");
  for (i = 0; i < count; i++)
  {
    char *space_str = spacesplit ?
      geo_as_ewkt(space_bins[i], 3, &size_out) : "";
    char *time_str = timesplit ? timestamptz_out(time_bins[i], &size_out) : "";
    char *temp_str = tspatial_as_ewkt(result[i], 3, &size_out);
    snprintf(output_buffer, MAX_LEN_LINE - 1,
      "%s%s%s%s%s\n", space_str, spacesplit ? ", " : "",
      time_str, timesplit ? ", " : "", temp_str);
    printf("%s", output_buffer);
    if (spacesplit) meos_free(space_str);
    if (timesplit) meos_free(time_str);
    meos_free(temp_str);
  }

  /* Print information about the result */
  printf("\nNumber of fragments: %d\n", count);
  if (bitmatrix)
    printf("Using a bitmatrix for the fragmentation\n");

  /* Clean up */
  for (i = 0; i < count; i++)
  {
    meos_free(space_bins[i]);
    meos_free(result[i]);
  }
  meos_free(result);
  meos_free(space_bins);
  meos_free(time_bins);

  /* Finalize MEOS */
  meos_free(utc);
  meos_finalize();

  /* Return */
  return EXIT_SUCCESS;
}
