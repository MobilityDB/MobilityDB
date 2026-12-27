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
 * @brief A simple program that uses the MEOS library for input and output
 * geometry values
 * @details The program can be build as follows
 * @code
 * gcc -Wall -g -I/usr/local/include -o geo_inout geo_inout.c -L/usr/local/lib -lmeos
 * @endcode
 */

#include <stdio.h>  /* for printf */
#include <stdlib.h> /* for free */
/* Include the MEOS API header */
#include <meos.h>
#include <meos_geo.h>

int main()
{
  size_t size_out;
  /* Initialize MEOS */
  meos_initialize();

  /* Input geometries in WKT format */
  char *point_wkt = "POINT(1 1)";
  char *linestring_wkt = "Linestring(1 1,2 2,1 1)";
  char *polygon_wkt = "Polygon((1 1,1 2,2 2,2 1,1 1))";

  /* Read WKT into geometries in SRID 4326, the one a GeoJSON geometry is in */
  GSERIALIZED *point = geo_from_text(point_wkt, 4326);
  GSERIALIZED *linestring = geo_from_text(linestring_wkt, 4326);
  GSERIALIZED *polygon = geo_from_text(polygon_wkt, 4326);

  /* Convert geometries to WKT */
  char *point_text = geo_as_text(point, 6, &size_out);
  char *linestring_text = geo_as_text(linestring, 6, &size_out);
  char *polygon_text = geo_as_text(polygon, 6, &size_out);

  /* Revert generated WKT strings into geometries, in the SRID WKT does not
   * state */
  GSERIALIZED *point1 = geo_from_text(point_text, 4326);
  GSERIALIZED *linestring1 = geo_from_text(linestring_text, 4326);
  GSERIALIZED *polygon1 = geo_from_text(polygon_text, 4326);

  /* Ensure that the reverted types are equal to the original ones */
  if (! geo_same(point, point1))
    printf("ERROR: Distinct input and output geometries in WKT\n%s\n%s\n",
      point_wkt, point_text);
  if (! geo_same(linestring, linestring1))
    printf("ERROR: Distinct input and output geometries in WKT\n%s\n%s\n",
      linestring_wkt, linestring_text);
  if (! geo_same(polygon, polygon1))
    printf("ERROR: Distinct input and output geometries in WKT\n%s\n%s\n",
      polygon_wkt, polygon_text);

  /* Convert geometries to GeoJSON */
  char *point_geojson = geo_as_geojson(point, 1, 6, NULL, &size_out);
  char *linestring_geojson = geo_as_geojson(linestring, 1, 6, NULL, &size_out);
  char *polygon_geojson = geo_as_geojson(polygon, 1, 6, NULL, &size_out);

  /* Revert generated GeoJSON strings into geometries */
  GSERIALIZED *point2 = geo_from_geojson(point_geojson);
  GSERIALIZED *linestring2 = geo_from_geojson(linestring_geojson);
  GSERIALIZED *polygon2 = geo_from_geojson(polygon_geojson);

  /* Ensure that the reverted types are equal to the original ones */
  if (! geo_same(point, point2))
    printf("ERROR: Distinct input and output geometries in GeoJSON\n%s\n%s\n",
      point_wkt, point_geojson);
  if (! geo_same(linestring, linestring2))
    printf("ERROR: Distinct input and output geometries in GeoJSON\n%s\n%s\n",
      linestring_wkt, linestring_geojson);
  if (! geo_same(polygon, polygon2))
    printf("ERROR: Distinct input and output geometries in GeoJSON\n%s\n%s\n",
      polygon_wkt, polygon_geojson);

  /* Convert geometries to HexEWKB */
  char *point_hexwkb = geo_as_hexewkb(point, WKB_XDR, &size_out);
  char *linestring_hexwkb = geo_as_hexewkb(linestring, WKB_XDR, &size_out);
  char *polygon_hexwkb = geo_as_hexewkb(polygon, WKB_XDR, &size_out);

  /* Revert generated HexEWKB strings into geometries */
  GSERIALIZED *point3 = geom_from_hexewkb(point_hexwkb);
  GSERIALIZED *linestring3 = geom_from_hexewkb(linestring_hexwkb);
  GSERIALIZED *polygon3 = geom_from_hexewkb(polygon_hexwkb);

  /* Ensure that the reverted types are equal to the original ones */
  if (! geo_same(point, point3))
    printf("ERROR: Distinct input and output geometries in HexEWKB\n%s\n%s\n",
      point_wkt, point_hexwkb);
  if (! geo_same(linestring, linestring3))
    printf("ERROR: Distinct input and output geometries in HexEWKB\n%s\n%s\n",
      linestring_wkt, linestring_hexwkb);
  if (! geo_same(polygon, polygon3))
    printf("ERROR: Distinct input and output geometries in HexEWKB\n%s\n%s\n",
      polygon_wkt, polygon_hexwkb);

  /* Read WKT into temporal point object */
  printf("\n"
    "--------\n"
    "| Point |\n"
    "--------\n\n"
    "WKT:\n"
    "----\n%s\n\n"
    "Text:\n"
    "-----\n%s\n\n"
    "GeoJSON:\n"
    "--------\n%s\n"
    "HexWKB:\n"
    "-------\n%s\n", point_wkt, point_text, point_geojson, point_hexwkb);
  printf("\n"
    "-------------\n"
    "| Linestring |\n"
    "-------------\n\n"
    "WKT:\n"
    "----\n%s\n\n"
    "Text:\n"
    "-----\n%s\n\n"
    "GeoJSON:\n"
    "--------\n%s\n"
    "HexWKB:\n"
    "-------\n%s\n", linestring_wkt, linestring_text, linestring_geojson, linestring_hexwkb);
  printf("\n"
    "----------\n"
    "| Polygon |\n"
    "----------\n\n"
    "WKT:\n"
    "----\n%s\n\n"
    "Text:\n"
    "-----\n%s\n\n"
    "GeoJSON:\n"
    "--------\n%s\n"
    "HexWKB:\n"
    "-------\n%s\n", polygon_wkt, polygon_text, polygon_geojson, polygon_hexwkb);


  /* Finalize MEOS */
  meos_finalize();

  /* Clean up allocated objects */
  meos_free(point); meos_free(point1); meos_free(point2); meos_free(point3);
  meos_free(point_text); meos_free(point_geojson); meos_free(point_hexwkb);
  meos_free(linestring); meos_free(linestring1); meos_free(linestring2); meos_free(linestring3);
  meos_free(linestring_text); meos_free(linestring_geojson); meos_free(linestring_hexwkb);
  meos_free(polygon); meos_free(polygon1); meos_free(polygon2); meos_free(polygon3);
  meos_free(polygon_text); meos_free(polygon_geojson); meos_free(polygon_hexwkb);

  /* Return */
  return EXIT_SUCCESS;
}
