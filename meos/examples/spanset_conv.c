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
 * @brief A simple program that creates integer and float spanset values and
 * converts them between float and integer spansets
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o spanset_conv spanset_conv.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdio.h>  /* for printf */
#include <stdlib.h>   /* for free */
/* Include the MEOS API header */
#include <meos.h>

int main()
{
  size_t size_out;
  /* Initialize MEOS */
  meos_initialize();

  /* Input spansets in WKT format */
  char *iss_in = "{[1,3], [4,7]}";
  char *fss_in = "{[1.5,3.5], [4.5,7.5]}";

  /* Read WKT into temporal point object */
  SpanSet *iss = intspanset_in(iss_in);
  SpanSet *fss = floatspanset_in(fss_in);
  char *iss_out = spanset_out(iss, 0, &size_out);
  char *fss_out = spanset_out(fss, 3, &size_out);
  printf("Input integer span set: %s\n", iss_out);
  printf("Input float span set: %s\n", fss_out);

  /* Convert from int <-> float*/
  SpanSet *iss_conv = intspanset_to_floatspanset(iss);
  SpanSet *fss_conv = floatspanset_to_intspanset(fss);
  char *iss_conv_out = spanset_out(iss_conv, 3, &size_out);
  char *fss_conv_out = spanset_out(fss_conv, 0, &size_out);
  printf("Integer span set converted to float span set: %s\n", iss_conv_out);
  printf("Float span set converted to integer span: %s\n", fss_conv_out);

  /* Clean up allocated objects */
  meos_free(iss); meos_free(iss_out); meos_free(iss_conv); meos_free(iss_conv_out);
  meos_free(fss); meos_free(fss_out); meos_free(fss_conv); meos_free(fss_conv_out);

  /* Finalize MEOS */
  meos_finalize();

  /* Return */
  return EXIT_SUCCESS;
}
