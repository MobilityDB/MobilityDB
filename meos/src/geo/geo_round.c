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
 * @brief Functions for rounding the float coordinates of geometries
 */

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "geo/geo_funcs.h"
#include "geo/postgis_funcs.h"
#include "geo/tgeo_spatialfuncs.h"

#include <utils/jsonb.h>
#include <utils/numeric.h>
#include <pgtypes.h>

/*****************************************************************************
 * Geometry/Geography
 *****************************************************************************/

/**
 * @brief Set the precision of the coordinates of a point array to a number of
 * decimal places
 * @details Every ordinate of every point is rounded: X, Y and the Z or M
 * values the point array holds
 * @param[in,out] points Point array
 * @param[in] arg Maximum number of decimal digits, an `int`
 */
static void
round_ptarray(POINTARRAY *points, void *arg)
{
  int maxdd = *(int *) arg;
  uint32_t n = points->npoints * (uint32_t) FLAGS_NDIMS(points->flags);
  double *coords = (double *) points->serialized_pointlist;
  for (uint32_t i = 0; i < n; i++)
    coords[i] = float8_round(coords[i], maxdd);
  return;
}

/**
 * @brief Return a geometry with the precision of the coordinates set to a
 * number of decimal places
 * @details The geometry read from a serialization shares its coordinates,
 * which are rounded in place, so it is read from a copy, as in #geo_transform;
 * its point arrays are those #geom_ptarrays_walk visits. An empty geometry is
 * answered by #geo_round, the entry
 */
static GSERIALIZED *
geo_round_copy(const GSERIALIZED *gs, int maxdd)
{
  assert(gs); assert(! gserialized_is_empty(gs));
  GSERIALIZED *copy = geo_copy(gs);
  LWGEOM *geom = lwgeom_from_gserialized(copy);
  if (! geom)
  {
    pfree(copy);
    return NULL;
  }
  geom_ptarrays_walk(geom, &round_ptarray, &maxdd);
  GSERIALIZED *result = geo_serialize(geom);
  lwgeom_free(geom);
  pfree(copy);
  return result;
}

/**
 * @ingroup meos_internal_geo_base_transf
 * @brief Return a point with the coordinates set to a number of decimal places
 * @param[in] gs Geometry/geography
 * @param[in] maxdd Maximum number of decimal digits
 */
GSERIALIZED *
point_round(const GSERIALIZED *gs, int maxdd)
{
  assert(gs); assert(gserialized_get_type(gs) == POINTTYPE);
  assert(! gserialized_is_empty(gs));
  return geo_round_copy(gs, maxdd);
}

/**
 * @ingroup meos_geo_base_transf
 * @brief Return a geometry with the precision of the coordinates set to a
 * number of decimal places
 * @param[in] gs Geometry/geography
 * @param[in] maxdd Maximum number of decimal digits
 * @csqlfn #Geo_round()
 */
GSERIALIZED *
geo_round(const GSERIALIZED *gs, int maxdd)
{
  /* Ensure the validity of the arguments */
  VALIDATE_NOT_NULL(gs, NULL);
  if (! ensure_not_negative(maxdd))
    return NULL;

  if (gserialized_is_empty(gs))
    return geo_copy(gs);
  return geo_round_copy(gs, maxdd);
}

/**
 * @brief Return a geometry with the precision of the coordinates set to a
 * number of decimal places
 */
Datum
datum_geo_round(Datum value, Datum size)
{
  return GserializedPGetDatum(
    geo_round(DatumGetGserializedP(value), DatumGetInt32(size)));
}

/*****************************************************************************/
