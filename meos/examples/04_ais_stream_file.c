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
 * @brief Stream AIS observations read from a CSV file into an output file
 * @details A simple program that reads AIS data from a CSV file, accumulates
 * the
 * observations in main memory and send the temporal values to an output file
 * when they reach a given number of instants in order to free the memory and
 * ingest the newest observations.
 *
 * This program is similar to `04_ais_stream_db` but illustrates the use of
 * an output file. In this setting, the expandable data structures accumulate
 * the observations that have been received so far and append them to the file.
 * Depending on application requirements and the available memory, the
 * accumulated temporal values must be sent regularly to the file.
 *
 * The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o 04_ais_stream_file 04_ais_stream_file.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <meos.h>
#include <meos_geo.h>
/* The expandable functions are in the internal MEOS API */
#include <meos_internal.h>

/* Number of instants to send in batch to the file */
#define NUM_INSTS_BATCH 1000
/* Number of instants to keep when restarting a sequence */
#define NUM_INSTS_KEEP 2
/* Maximum length in characters of a header record in the input CSV file */
#define MAX_LEN_HEADER 1024
/* Maximum length in characters of a point in the input data */
#define MAX_LEN_POINT 64
/* Maximum number of trips */
#define MAX_NUM_TRIPS 5

typedef struct
{
  Timestamp T;
  long int MMSI;
  double Latitude;
  double Longitude;
  double SOG;
} AIS_record;

typedef struct
{
  long int MMSI;   /* Identifier of the trip */
  TSequence *trip; /* Array of latest observations of the trip, by MMSI */
} trip_record;

int
main(int argc, char **argv)
{
  AIS_record rec;
  int num_records = 0;
  int num_nulls = 0;
  char text_buffer[MAX_LEN_HEADER];
  /* Allocate space to build the trips */
  trip_record trips[MAX_NUM_TRIPS] = {0};
  /* Number of ships */
  int num_ships = 0;
  /* Number of writes */
  int num_writes = 0;
  /* Iterator variables */
  int i, j;
  /* The input and output files, closed on exit when opened */
  FILE *file_in = NULL, *file_out = NULL;
  /* Exit value initialized to 1 (i.e., error) to quickly exit upon error */
  int exit_value = EXIT_FAILURE;

  /***************************************************************************
   * Section 1: Open the output file
   ***************************************************************************/

  /* Open/create the output file */
  /* You may substitute the full file path in the first argument of fopen */
  file_out = fopen("data/ais_trips_new.csv", "w+");
  if (! file_out)
  {
    printf("Error creating/opening the output file\n");
    goto cleanup;
  }

  /***************************************************************************
   * Section 2: Initialize MEOS and open the input AIS file
   ***************************************************************************/

  /* Initialize MEOS */
  meos_initialize();

  /* You may substitute the full file path in the first argument of fopen */
  file_in = fopen("data/ais_instants.csv", "r");
  if (! file_in)
  {
    printf("Error opening input file\n");
    goto cleanup;
  }

  /***************************************************************************
   * Section 3: Read input file line by line and append each observation as a
   * temporal point in MEOS
   ***************************************************************************/

  printf("Accumulating %d instants before sending them to the output file\n"
    "(one '*' marker every output file update)\n", NUM_INSTS_BATCH);

  /* Read the first line of the file with the headers */
  fscanf(file_in, "%1023s\n", text_buffer);

  /* Continue reading the file */
  do
  {
    int read = fscanf(file_in, "%32[^,],%ld,%lf,%lf,%lf\n",
      text_buffer, &rec.MMSI, &rec.Latitude, &rec.Longitude, &rec.SOG);
    if (ferror(file_in))
    {
      printf("Error reading input file\n");
      goto cleanup;
    }
    if (read != 5)
    {
      printf("Record with missing values ignored\n");
      num_nulls++;
      continue;
    }

    num_records++;

    /* Find the place to store the new instant */
    j = -1;
    for (i = 0; i < num_ships; i++)
    {
      if (trips[i].MMSI == rec.MMSI)
      {
        j = i;
        break;
      }
    }
    if (j < 0)
    {
      if (num_ships == MAX_NUM_TRIPS)
      {
        printf("The maximum number of ships in the input file is bigger than %d",
          MAX_NUM_TRIPS);
        goto cleanup;
      }
      j = num_ships++;
      trips[j].MMSI = rec.MMSI;
    }

    /* Send to the output file the trip if reached the maximum number of instants */
    if (trips[j].trip && trips[j].trip->count == NUM_INSTS_BATCH)
    {
      char *temp_out = tsequence_out(trips[j].trip, 15, NULL);
      fprintf(file_out, "%ld, %s\n",trips[j].MMSI, temp_out);
      /* Free memory */
      meos_free(temp_out);
      num_writes++;
      printf("*");
      fflush(stdout);
      /* Restart the sequence by only keeping the last instants */
      tsequence_restart(trips[j].trip, NUM_INSTS_KEEP);
    }

    /* Transform the string representing the timestamp into a timestamp value */
    rec.T = timestamp_in(text_buffer, -1);

    /*
     * Append the latest observation to the corresponding ship.
     * In the input file it is assumed that
     * - The coordinates are given in the WGS84 geographic coordinate system
     * - The timestamps are given in GMT time zone
     */
    GSERIALIZED *gs = geogpoint_make2d(4326, rec.Longitude, rec.Latitude);
    TInstant *inst = tpointinst_make(gs, rec.T);
    meos_free(gs);
    if (! trips[j].trip)
      trips[j].trip = tsequence_make_exp(&inst, 1, NUM_INSTS_BATCH, true,
      true, LINEAR, false);
    else
      tsequence_append_tinstant(trips[j].trip, inst, 0.0, NULL, true);
    meos_free(inst);
  } while (! feof(file_in));

  printf("\n%d records read\n%d incomplete records ignored\n"
    "%d writes to the output file\n", num_records, num_nulls, num_writes);

  /* State that the program executed successfully */
  exit_value = EXIT_SUCCESS;
  
/* Clean up */
cleanup:

  /* Close the input file */
  if (file_in)
    fclose(file_in);

  /* Close the connection to the output file */
  if (file_out)
    fclose(file_out);

 /* Free memory */
  for (i = 0; i < num_ships; i++)
    meos_free(trips[i].trip);

  /* Finalize MEOS */
  meos_finalize();

  return exit_value;
}
