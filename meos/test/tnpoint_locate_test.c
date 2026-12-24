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
 * @brief The values a temporal network point takes on a segment of its route,
 * decided exactly on the positions
 * @details A linear segment of a temporal network point moves its position
 * linearly along one route, so it takes a network point of that route
 * wherever the position of the point lies strictly between those of the ends,
 * however close to an end, as a temporal float takes a value. On the segment
 * from position 0 to position 1 over two days, the positions 2^-24 and
 * 1 - 2^-24, about 10 milliseconds from the ends, are taken, as is 1/2, by
 * #ever_eq_tnpoint_npoint and #tnpoint_at_npoint, while a point of another
 * route and a position past an end are not.
 *
 * The route is written to the ways file `tnpoint_locate_ways.csv` in the
 * working directory, read by #meos_set_ways_csv, and removed at the end, as
 * tnpoint_stops_test.c does.
 *
 * The program can be built as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o tnpoint_locate_test tnpoint_locate_test.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <meos.h>
#include <meos_geo.h>
#include <meos_npoint.h>

static const char *WAYS = "tnpoint_locate_ways.csv";

/* Whether the temporal network point takes the network point, by the ever
 * comparison and by the restriction, which must agree */
static int
takes(const Temporal *temp, int64 rid, double pos)
{
  Npoint *np = npoint_make(rid, pos);
  int ever = ever_eq_tnpoint_npoint(temp, np);
  Temporal *at = tnpoint_at_npoint(temp, np);
  printf("NPoint(%lld, %.17g): ever_eq %d, atValue %s\n", (long long) rid,
    pos, ever, at ? "a value" : "empty");
  assert(ever == (at != NULL));
  meos_free(at); meos_free(np);
  return ever;
}

int
main(void)
{
  size_t size_out;
  meos_initialize();

  /* The network: routes 0 and 1, from (0 0) to (100 0) and to (0 100) */
  const char *routes[] = {"SRID=5676;LINESTRING(0 0,100 0)",
    "SRID=5676;LINESTRING(0 0,0 100)"};
  FILE *file = fopen(WAYS, "w");
  assert(file != NULL);
  for (int i = 0; i < 2; i++)
  {
    GSERIALIZED *route = geom_in(routes[i], -1);
    assert(route != NULL);
    char *hex = geo_as_hexewkb(route, WKB_NDR, &size_out);
    fprintf(file, "%d,%s\n", i, hex);
    meos_free(hex); meos_free(route);
  }
  fclose(file);
  meos_set_ways_csv(WAYS);

  Temporal *temp = tnpoint_in("[NPoint(0,0)@2001-01-01, "
    "NPoint(0,1)@2001-01-03]");
  assert(temp != NULL);
  /* Positions strictly inside the segment, however close to an end */
  assert(takes(temp, 0, 0.5) == 1);
  assert(takes(temp, 0, 0x1p-24) == 1);
  assert(takes(temp, 0, 1.0 - 0x1p-24) == 1);
  /* Another route, and a position past an end */
  assert(takes(temp, 1, 0.5) == 0);
  meos_free(temp);
  temp = tnpoint_in("[NPoint(0,0)@2001-01-01, NPoint(0,0.5)@2001-01-03]");
  assert(temp != NULL);
  assert(takes(temp, 0, 0.5 + 0x1p-24) == 0);
  meos_free(temp);

  printf("tnpoint_locate_test: every position strictly inside a segment is a "
    "value the temporal network point takes\n");
  meos_finalize();
  remove(WAYS);
  return 0;
}
