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
 * @brief A simple program that uses the MEOS library for creating some
 * temporal geography point values and output them in MF-JSON format
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o 01_hello_world_geodetic 01_hello_world_geodetic.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdio.h>    /* for printf */
#include <stdlib.h>   /* for free */
/* Include the MEOS API header files */
#include <meos.h>
#include <meos_geo.h>

int main()
{
  size_t size_out;
  /* Initialize MEOS */
  meos_initialize();

  char *srs = "EPSG:4326";
  /* Input temporal points in WKT format */
  char *inst_wkt = "POINT(1 1)@2000-01-01";
  char *seq_disc_wkt = "{POINT(1 1)@2000-01-01, POINT(2 2)@2000-01-02}";
  char *seq_linear_wkt = "[POINT(1 1)@2000-01-01, POINT(2 2)@2000-01-02]";
  char *seq_step_wkt = "Interp=Step;[POINT(1 1)@2000-01-01, POINT(2 2)@2000-01-02]";
  char *ss_linear_wkt = "{[POINT(1 1)@2000-01-01, POINT(2 2)@2000-01-02],"
    "[POINT(3 3)@2000-01-03, POINT(3 3)@2000-01-04]}";
  char *ss_step_wkt = "Interp=Step;{[POINT(1 1)@2000-01-01, POINT(2 2)@2000-01-02],"
    "[POINT(3 3)@2000-01-03, POINT(3 3)@2000-01-04]}";

  /* Read WKT into temporal point object */
  Temporal *inst = tgeogpoint_in(inst_wkt);
  Temporal *seq_disc = tgeogpoint_in(seq_disc_wkt);
  Temporal *seq_linear = tgeogpoint_in(seq_linear_wkt);
  Temporal *seq_step = tgeogpoint_in(seq_step_wkt);
  Temporal *ss_linear = tgeogpoint_in(ss_linear_wkt);
  Temporal *ss_step = tgeogpoint_in(ss_step_wkt);

  /* Convert result to MF-JSON */
  char *inst_mfjson = temporal_as_mfjson(inst, 1, 3, 6, srs, &size_out);
  printf("\n"
    "--------------------\n"
    "| Temporal Instant |\n"
    "--------------------\n\n"
    "WKT:\n"
    "----\n%s\n\n"
    "MF-JSON:\n"
    "--------\n%s\n", inst_wkt, inst_mfjson);
  char *seq_disc_mfjson = temporal_as_mfjson(seq_disc, 1, 3, 6, srs, &size_out);
  printf("\n"
    "-------------------------------------------------\n"
    "| Temporal Sequence with Discrete Interpolation |\n"
    "-------------------------------------------------\n"
    "WKT:\n"
    "----\n%s\n\n"
    "MF-JSON:\n"
    "--------\n%s\n", seq_disc_wkt, seq_disc_mfjson);
  char *seq_linear_mfjson = temporal_as_mfjson(seq_linear, 1, 3, 6, srs,
    &size_out);
  printf("\n"
    "-----------------------------------------------\n"
    "| Temporal Sequence with Linear Interpolation |\n"
    "-----------------------------------------------\n"
    "WKT:\n"
    "----\n%s\n\n"
    "MF-JSON:\n"
    "--------\n%s\n", seq_linear_wkt, seq_linear_mfjson);
  char *seq_step_mfjson = temporal_as_mfjson(seq_step, 1, 3, 6, srs, &size_out);
  printf("\n"
    "--------------------------------------------\n"
    "| Temporal Sequence with Step Interpolation |\n"
    "--------------------------------------------\n"
    "WKT:\n"
    "----\n%s\n\n"
    "MF-JSON:\n"
    "--------\n%s\n", seq_step_wkt, seq_step_mfjson);
  char *ss_linear_mfjson = temporal_as_mfjson(ss_linear, 1, 3, 6, srs,
    &size_out);
  printf("\n"
    "---------------------------------------------------\n"
    "| Temporal Sequence Set with Linear Interpolation |\n"
    "---------------------------------------------------\n"
    "WKT:\n"
    "----\n%s\n\n"
    "MF-JSON:\n"
    "--------\n%s\n", ss_linear_wkt, ss_linear_mfjson);
  char *ss_step_mfjson = temporal_as_mfjson(ss_step, 1, 3, 6, srs, &size_out);
  printf("\n"
    "------------------------------------------------\n"
    "| Temporal Sequence Set with Step Interpolation |\n"
    "------------------------------------------------\n"
    "WKT:\n"
    "----\n%s\n\n"
    "MF-JSON:\n"
    "--------\n%s\n", ss_step_wkt, ss_step_mfjson);

  /* Clean up allocated objects */
  meos_free(inst); meos_free(inst_mfjson);
  meos_free(seq_disc); meos_free(seq_disc_mfjson);
  meos_free(seq_linear); meos_free(seq_linear_mfjson);
  meos_free(seq_step); meos_free(seq_step_mfjson);
  meos_free(ss_linear); meos_free(ss_linear_mfjson);
  meos_free(ss_step); meos_free(ss_step_mfjson);

  /* Finalize MEOS */
  meos_finalize();

  /* Return */
  return EXIT_SUCCESS;
}
