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
 * @brief Test of the relationship of two areas where a boundary edge of one
 * meets the other boundary at two points closer than any band, #geom_relate
 * @details The square A from (0, 0) to (4, 4) and the thin triangle B from
 * (2 - e, -1) and (2 + e, -1) to (2, 1), whose tip crosses the bottom side of
 * A at x = 2 - e / 2 and x = 2 + e / 2. The piece of that side between the
 * two crossings, of length e, lies inside B, so the boundary of A meets the
 * interior of B along a line, and the sides of B meet the interior of A the
 * same way: the matrix is 212101212 in both orders, its boundary-interior
 * cells 1. Every coordinate is dyadic, so each crossing is exact on the
 * input, and e is 2^-44, 2^-30 and 2^-20 of the scale, which runs over 1,
 * 2^-20 and 2^-40, so the piece is narrower than any absolute band at the
 * small scales and than any band relative to the edge at the smallest
 * width. The cases mirror those of relate_repeated_vertex_unit.c in being
 * built so that their answer is known.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include <meos.h>
#include <meos_geo.h>
#include <meos_internal_geo.h>

static int failures = 0;
static int checks = 0;

static void
check_matrix(const char *what, double s, double e, const GSERIALIZED *a,
  const GSERIALIZED *b, const char *expected)
{
  checks++;
  size_t sz;
  char *m = geom_relate(a, b, &sz);
  if (! m || strcmp(m, expected) != 0)
  {
    failures++;
    printf("FAIL %-24s scale %-10g width %-10g got %s, expected %s\n", what, s,
      e, m ? m : "NULL", expected);
  }
  meos_free(m);
  return;
}

int
main(void)
{
  meos_initialize();
  const double scales[] = {1.0, 0x1p-20, 0x1p-40};
  const double widths[] = {0x1p-44, 0x1p-30, 0x1p-20};
  char wkt[512];
  for (size_t i = 0; i < sizeof(scales) / sizeof(scales[0]); i++)
  {
    double s = scales[i];
    snprintf(wkt, sizeof(wkt), "POLYGON((0 0,%.17g 0,%.17g %.17g,0 %.17g,"
      "0 0))", 4 * s, 4 * s, 4 * s, 4 * s);
    GSERIALIZED *a = geom_in(wkt, -1);
    for (size_t k = 0; k < sizeof(widths) / sizeof(widths[0]); k++)
    {
      double e = widths[k] * s;
      snprintf(wkt, sizeof(wkt), "POLYGON((%.17g %.17g,%.17g %.17g,%.17g "
        "%.17g,%.17g %.17g))", 2 * s - e, -s, 2 * s + e, -s, 2 * s, s,
        2 * s - e, -s);
      GSERIALIZED *b = geom_in(wkt, -1);
      check_matrix("square against sliver", s, e, a, b, "212101212");
      check_matrix("sliver against square", s, e, b, a, "212101212");
      meos_free(b);
    }
    meos_free(a);
  }
  printf("%d of %d checks pass\n", checks - failures, checks);
  meos_finalize();
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
