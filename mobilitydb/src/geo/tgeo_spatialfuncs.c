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
 * @brief Spatial functions for temporal geos
 */

/* C */
#include <assert.h>
#include <float.h>
/* PostgreSQL */
#include <postgres.h>
#include <funcapi.h>
#include <access/htup_details.h>
/* PostGIS */
#include <liblwgeom.h>
#include <lwgeom_pg.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/temporal.h"
#include "temporal/type_util.h"
#include "geo/tspatial.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/stbox.h"
#include "geo/geo_poly_clip.h"
/* MobilityDB */
#include "pg_temporal/temporal.h"
#include "pg_temporal/type_util.h"
#include "pg_geo/postgis.h"

/*****************************************************************************
 * Trajectory function
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_trajectory(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_trajectory);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the trajectory of a temporal point
 * @sqlfn trajectory()
 */
Datum
Tpoint_trajectory(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool unary_union = false;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    unary_union = PG_GETARG_BOOL(1);
  GSERIALIZED *result = tpoint_trajectory(temp, unary_union);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_traversed_area(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_traversed_area);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the area traversed by a temporal geo
 * @sqlfn traversedArea()
 */
Datum
Tgeo_traversed_area(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool unary_union = false;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    unary_union = PG_GETARG_BOOL(1);
  GSERIALIZED *result = tgeo_traversed_area(temp, unary_union);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_space_time_volume(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_space_time_volume);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the space-time volume of a temporal geo, the integral of its
 * area over its time
 * @sqlfn spaceTimeVolume()
 */
Datum
Tgeo_space_time_volume(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool spheroid = true;
  if (PG_NARGS() > 1)
    spheroid = PG_GETARG_BOOL(1);
  double result = tgeo_space_time_volume(temp, spheroid);
  PG_FREE_IF_COPY(temp, 0);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Tgeo_centroid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_centroid);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the centroid of a temporal geo as a temporal point
 * @sqlfn centroid()
 */
Datum
Tgeo_centroid(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool spheroid = true;
  if (PG_NARGS() > 1)
    spheroid = PG_GETARG_BOOL(1);
  Temporal *result = tgeo_centroid(temp, spheroid);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

PGDLLEXPORT Datum Tgeometry_to_tgeography(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeometry_to_tgeography);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal geometry into a temporal geography
 * @sqlfn tgeography()
 * @sqlop @p ::
 */
Datum
Tgeometry_to_tgeography(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeom_tgeog(temp, TGEOMP_TO_TGEOGP);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeography_to_tgeometry(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeography_to_tgeometry);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal geography into a temporal geometry
 * @sqlfn tgeometry()
 * @sqlop @p ::
 */
Datum
Tgeography_to_tgeometry(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeom_tgeog(temp, TGEOGP_TO_TGEOMP);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeompoint_to_tgeogpoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeompoint_to_tgeogpoint);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal geometry point into a temporal geography point
 * @sqlfn tgeogpoint()
 * @sqlop @p ::
 */
Datum
Tgeompoint_to_tgeogpoint(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeompoint_to_tgeogpoint(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeogpoint_to_tgeompoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeogpoint_to_tgeompoint);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal geography point into a temporal geometry point
 * @sqlfn tgeompoint()
 * @sqlop @p ::
 */
Datum
Tgeogpoint_to_tgeompoint(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeogpoint_to_tgeompoint(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Tgeo_to_tpoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_to_tpoint);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal geo into a temporal point
 * @sqlfn tgeompoint(), tgeogpoint()
 * @sqlop @p ::
 */
Datum
Tgeo_to_tpoint(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_tpoint(temp, TGEO_TO_TPOINT);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tpoint_to_tgeo(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_to_tgeo);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal point into a temporal geo
 * @sqlfn tgeometry(), tgeography()
 * @sqlop @p ::
 */
Datum
Tpoint_to_tgeo(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_tpoint(temp, TPOINT_TO_TGEO);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Set precision of the coordinates
 *****************************************************************************/

PGDLLEXPORT Datum Geo_round(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_round);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a geometry/geography with the precision of the coordinates set
 * to a number of decimal places
 * @sqlfn round()
 * @altsqlfn geoRound()
 */
Datum
Geo_round(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  int size = PG_GETARG_DATUM(1);
  GSERIALIZED *result = geo_round(gs, size);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

/*****************************************************************************/

PGDLLEXPORT Datum Tgeo_to_geomeas(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_to_geomeas);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal geo into a geometry/geography with M measure
 * @sqlfn geometry(), geography()
 * @sqlop @p ::
 */
Datum
Tgeo_to_geomeas(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *result = tgeo_to_geomeas(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Tpoint_to_geomeas(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_to_geomeas);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a temporal point into a geometry/geography with M
 * measure
 * @sqlfn geometry(), geography()
 * @sqlop @p ::
 */
Datum
Tpoint_to_geomeas(PG_FUNCTION_ARGS)
{
  Temporal *tpoint = PG_GETARG_TEMPORAL_P(0);
  bool segmentize = (PG_NARGS() == 2) ? PG_GETARG_BOOL(1) : false;
  GSERIALIZED *result = tpoint_to_geomeas(tpoint, segmentize);
  PG_FREE_IF_COPY(tpoint, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geomeas_to_tpoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geomeas_to_tpoint);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a geometry/geography with M measure into a temporal point
 * @sqlfn tgeompoint(), tgeogpoint()
 * @sqlop @p ::
 */
Datum
Geomeas_to_tpoint(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  Temporal *result = geomeas_to_tpoint(gs);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tpoint_tfloat_to_geomeas(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_tfloat_to_geomeas);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a geometry/geography with M measure into a temporal point
 * and a temporal float
 * @sqlfn geoMeasure()
 */
Datum
Tpoint_tfloat_to_geomeas(PG_FUNCTION_ARGS)
{
  Temporal *tpoint = PG_GETARG_TEMPORAL_P(0);
  Temporal *measure = PG_GETARG_TEMPORAL_P(1);
  bool segmentize = (PG_NARGS() == 3) ? PG_GETARG_BOOL(2) : false;
  GSERIALIZED *result;
  bool found = tpoint_tfloat_to_geomeas(tpoint, measure, segmentize, &result);
  PG_FREE_IF_COPY(tpoint, 0);
  PG_FREE_IF_COPY(measure, 1);
  if (! found)
    PG_RETURN_NULL();
  PG_RETURN_GSERIALIZED_P(result);
}

/*****************************************************************************
 * Affine transformation for temporal points
 *****************************************************************************/

PGDLLEXPORT Datum Tgeo_affine(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_affine);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return the 3D affine transform of a temporal point to do things like
 * translate, rotate, scale in one step
 * @sqlfn affine()
 * @altsqlfn geoAffine()
 */
Datum
Tgeo_affine(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_affine(temp, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), PG_GETARG_FLOAT8(3), PG_GETARG_FLOAT8(4),
    PG_GETARG_FLOAT8(5), PG_GETARG_FLOAT8(6), PG_GETARG_FLOAT8(7),
    PG_GETARG_FLOAT8(8), PG_GETARG_FLOAT8(9), PG_GETARG_FLOAT8(10),
    PG_GETARG_FLOAT8(11), PG_GETARG_FLOAT8(12));
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_force2d(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_force2d);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo with no Z
 * @sqlfn force2D()
 */
Datum
Tgeo_force2d(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_force2d(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_force3d(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_force3d);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo with a Z
 * @sqlfn force3D()
 */
Datum
Tgeo_force3d(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_force3d(temp, PG_GETARG_FLOAT8(1));
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_scale_geo(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_scale_geo);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo scaled by the factors a point states
 * @sqlfn scale()
 * @altsqlfn geoScale()
 */
Datum
Tgeo_scale_geo(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *scale = PG_GETARG_GSERIALIZED_P(1);
  Temporal *result = tgeo_scale_geo(temp, scale);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(scale, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_scale_geo_origin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_scale_geo_origin);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo scaled by the factors a point states, about a
 * point geometry
 * @sqlfn scale()
 * @altsqlfn geoScale()
 */
Datum
Tgeo_scale_geo_origin(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *scale = PG_GETARG_GSERIALIZED_P(1);
  GSERIALIZED *sorigin = PG_GETARG_GSERIALIZED_P(2);
  Temporal *result = tgeo_scale_geo_origin(temp, scale, sorigin);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(scale, 1);
  PG_FREE_IF_COPY(sorigin, 2);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

/*
 * The wrappers below take the coefficients of an affine transformation as
 * float8 arguments and pass them to the MEOS function of the same name, as
 * #Tgeo_affine passes its twelve to tgeo_affine
 */

PGDLLEXPORT Datum Tgeo_scale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_scale);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo scaled by the given factors along the x, y,
 * and z axes
 * @sqlfn scale()
 * @altsqlfn geoScale()
 */
Datum
Tgeo_scale(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double xfactor = PG_GETARG_FLOAT8(1);
  double yfactor = PG_GETARG_FLOAT8(2);
  /* The form stating two factors leaves the z axis unscaled */
  double zfactor = 1;
  if (PG_NARGS() > 3)
    zfactor = PG_GETARG_FLOAT8(3);
  Temporal *result = tgeo_scale(temp, xfactor, yfactor, zfactor);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_affine_2d(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_affine_2d);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return the 2D affine transformation of a temporal geo
 * @sqlfn affine()
 * @altsqlfn geoAffine()
 */
Datum
Tgeo_affine_2d(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_affine(temp, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), 0, PG_GETARG_FLOAT8(3), PG_GETARG_FLOAT8(4), 0, 0, 0,
    1, PG_GETARG_FLOAT8(5), PG_GETARG_FLOAT8(6), 0);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_translate(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_translate);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo translated by the given offsets
 * @sqlfn translate()
 * @altsqlfn geoTranslate()
 */
Datum
Tgeo_translate(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double deltax = PG_GETARG_FLOAT8(1);
  double deltay = PG_GETARG_FLOAT8(2);
  /* The form stating two offsets leaves the z coordinate unmoved */
  double deltaz = 0;
  if (PG_NARGS() > 3)
    deltaz = PG_GETARG_FLOAT8(3);
  Temporal *result = tgeo_translate(temp, deltax, deltay, deltaz);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_rotate(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_rotate);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo rotated counter-clockwise around a point
 * @sqlfn rotate()
 * @altsqlfn geoRotate()
 */
Datum
Tgeo_rotate(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_rotate(temp, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), PG_GETARG_FLOAT8(3));
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_rotate_origin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_rotate_origin);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo rotated counter-clockwise around a point
 * geometry
 * @sqlfn rotate()
 * @altsqlfn geoRotate()
 */
Datum
Tgeo_rotate_origin(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double angle = PG_GETARG_FLOAT8(1);
  GSERIALIZED *origin = PG_GETARG_GSERIALIZED_P(2);
  Temporal *result = tgeo_rotate_origin(temp, angle, origin);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(origin, 2);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_rotate_x(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_rotate_x);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo rotated counter-clockwise around the x axis
 * @sqlfn rotateX()
 * @altsqlfn geoRotateX()
 */
Datum
Tgeo_rotate_x(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_rotate_x(temp, PG_GETARG_FLOAT8(1));
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_rotate_y(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_rotate_y);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo rotated counter-clockwise around the y axis
 * @sqlfn rotateY()
 * @altsqlfn geoRotateY()
 */
Datum
Tgeo_rotate_y(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_rotate_y(temp, PG_GETARG_FLOAT8(1));
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_rotate_z(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_rotate_z);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo rotated counter-clockwise around the z axis
 * @sqlfn rotateZ(), rotate()
 * @altsqlfn geoRotateZ(), geoRotate()
 */
Datum
Tgeo_rotate_z(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_rotate_z(temp, PG_GETARG_FLOAT8(1));
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_transscale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_transscale);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal geo translated and then scaled
 * @sqlfn transscale()
 * @altsqlfn geoTransscale()
 */
Datum
Tgeo_transscale(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tgeo_transscale(temp, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), PG_GETARG_FLOAT8(3), PG_GETARG_FLOAT8(4));
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Affine functions over a geometry
 *****************************************************************************/

PGDLLEXPORT Datum Geo_affine(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_affine);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return the 3D affine transformation of a geometry
 * @sqlfn affine()
 * @altsqlfn geoAffine()
 */
Datum
Geo_affine(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *result = geo_affine(gs, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), PG_GETARG_FLOAT8(3), PG_GETARG_FLOAT8(4),
    PG_GETARG_FLOAT8(5), PG_GETARG_FLOAT8(6), PG_GETARG_FLOAT8(7),
    PG_GETARG_FLOAT8(8), PG_GETARG_FLOAT8(9), PG_GETARG_FLOAT8(10),
    PG_GETARG_FLOAT8(11), PG_GETARG_FLOAT8(12));
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_affine_2d(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_affine_2d);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return the 2D affine transformation of a geometry
 * @sqlfn affine()
 * @altsqlfn geoAffine()
 */
Datum
Geo_affine_2d(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *result = geo_affine(gs, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), 0, PG_GETARG_FLOAT8(3), PG_GETARG_FLOAT8(4), 0, 0, 0,
    1, PG_GETARG_FLOAT8(5), PG_GETARG_FLOAT8(6), 0);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_translate(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_translate);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry translated by the given offsets
 * @sqlfn translate()
 * @altsqlfn geoTranslate()
 */
Datum
Geo_translate(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  double deltax = PG_GETARG_FLOAT8(1);
  double deltay = PG_GETARG_FLOAT8(2);
  /* The form stating two offsets leaves the z coordinate unmoved */
  double deltaz = 0;
  if (PG_NARGS() > 3)
    deltaz = PG_GETARG_FLOAT8(3);
  GSERIALIZED *result = geo_translate(gs, deltax, deltay, deltaz);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_rotate(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_rotate);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry rotated counter-clockwise around a point
 * @sqlfn rotate()
 * @altsqlfn geoRotate()
 */
Datum
Geo_rotate(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *result = geo_rotate(gs, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), PG_GETARG_FLOAT8(3));
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_rotate_origin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_rotate_origin);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry rotated counter-clockwise around a point geometry
 * @sqlfn rotate()
 * @altsqlfn geoRotate()
 */
Datum
Geo_rotate_origin(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  double angle = PG_GETARG_FLOAT8(1);
  GSERIALIZED *origin = PG_GETARG_GSERIALIZED_P(2);
  GSERIALIZED *result = geo_rotate_origin(gs, angle, origin);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(origin, 2);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_rotate_x(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_rotate_x);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry rotated counter-clockwise around the x axis
 * @sqlfn rotateX()
 * @altsqlfn geoRotateX()
 */
Datum
Geo_rotate_x(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *result = geo_rotate_x(gs, PG_GETARG_FLOAT8(1));
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_rotate_y(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_rotate_y);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry rotated counter-clockwise around the y axis
 * @sqlfn rotateY()
 * @altsqlfn geoRotateY()
 */
Datum
Geo_rotate_y(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *result = geo_rotate_y(gs, PG_GETARG_FLOAT8(1));
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_rotate_z(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_rotate_z);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry rotated counter-clockwise around the z axis
 * @sqlfn rotateZ(), rotate()
 * @altsqlfn geoRotateZ(), geoRotate()
 */
Datum
Geo_rotate_z(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *result = geo_rotate_z(gs, PG_GETARG_FLOAT8(1));
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_scale_geo(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_scale_geo);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry scaled by the factors a point states
 * @sqlfn scale()
 * @altsqlfn geoScale()
 */
Datum
Geo_scale_geo(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *scale = PG_GETARG_GSERIALIZED_P(1);
  GSERIALIZED *result = geo_scale_geo(gs, scale);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(scale, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_scale_geo_origin(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_scale_geo_origin);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry scaled by the factors a point states, about a
 * point geometry
 * @sqlfn scale()
 * @altsqlfn geoScale()
 */
Datum
Geo_scale_geo_origin(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *scale = PG_GETARG_GSERIALIZED_P(1);
  GSERIALIZED *sorigin = PG_GETARG_GSERIALIZED_P(2);
  GSERIALIZED *result = geo_scale_geo_origin(gs, scale, sorigin);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(scale, 1);
  PG_FREE_IF_COPY(sorigin, 2);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_scale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_scale);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry scaled by the given factors along the x, y, and z
 * axes
 * @sqlfn scale()
 * @altsqlfn geoScale()
 */
Datum
Geo_scale(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  double xfactor = PG_GETARG_FLOAT8(1);
  double yfactor = PG_GETARG_FLOAT8(2);
  /* The form stating two factors leaves the z axis unscaled */
  double zfactor = 1;
  if (PG_NARGS() > 3)
    zfactor = PG_GETARG_FLOAT8(3);
  GSERIALIZED *result = geo_scale(gs, xfactor, yfactor, zfactor);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_transscale(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_transscale);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry translated and then scaled
 * @sqlfn transscale()
 * @altsqlfn geoTransscale()
 */
Datum
Geo_transscale(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *result = geo_transscale(gs, PG_GETARG_FLOAT8(1),
    PG_GETARG_FLOAT8(2), PG_GETARG_FLOAT8(3), PG_GETARG_FLOAT8(4));
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

/*****************************************************************************
 * Mapbox Vector Tile functions for temporal points
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_as_mvtgeom(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_as_mvtgeom);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return a temporal point transformed to the Mapbox Vector Tile
 * representation
 * @sqlfn asMVTGeom()
 */
Datum
Tpoint_as_mvtgeom(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  STBox *bounds = PG_GETARG_STBOX_P(1);
  int32_t extent = PG_GETARG_INT32(2);
  int32_t buffer = PG_GETARG_INT32(3);
  bool clip_geom = PG_GETARG_BOOL(4);
  bool syncdist = PG_GETARG_BOOL(5);

  int64 *times; /* Timestamps are returned in Unix time */
  int count;
  GSERIALIZED *geom = tpoint_as_mvtgeom(temp, bounds, extent, buffer,
    clip_geom, syncdist, &times, &count);
  if (! geom)
  {
    PG_FREE_IF_COPY(temp, 0);
    PG_RETURN_NULL();
  }

  ArrayType *timesarr = int64arr_to_array(times, count);
  /* Build a tuple description for the function output */
  TupleDesc resultTupleDesc;
  get_call_result_type(fcinfo, NULL, &resultTupleDesc);
  BlessTupleDesc(resultTupleDesc);

  /* Construct the composite return value */
  Datum values[2];
  /* Store geometry */
  values[0] = PointerGetDatum(geom);
  /* Store timestamp array */
  values[1] = PointerGetDatum(timesarr);
  /* Form tuple */
  bool is_null[2] = {0,0}; /* needed to say no value is null */
  HeapTuple resultTuple = heap_form_tuple(resultTupleDesc, values, is_null);
  Datum result = HeapTupleGetDatum(resultTuple);
  /* Clean up and return */
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_DATUM(result);
}

/*****************************************************************************
 * Functions for extracting coordinates
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_get_x(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_get_x);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the X coordinates of a temporal point as a temporal float
 * @sqlfn getX()
 */
Datum
Tpoint_get_x(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tpoint_get_coord(temp, 0);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tpoint_get_y(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_get_y);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the Y coordinates of a temporal point as a temporal float
 * @sqlfn getY()
 */
Datum
Tpoint_get_y(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tpoint_get_coord(temp, 1);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tpoint_get_z(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_get_z);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the Z coordinates of a temporal point as a temporal float
 * @sqlfn getZ()
 */
Datum
Tpoint_get_z(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tpoint_get_coord(temp, 2);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Length functions
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_length(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_length);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the length traversed by a temporal sequence (set) point
 * @sqlfn length()
 * @altsqlfn geoLength()
 */
Datum
Tpoint_length(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool spheroid = true;
  if (PG_NARGS() > 1)
    spheroid = PG_GETARG_BOOL(1);
  double result = tpoint_length(temp, spheroid);
  PG_FREE_IF_COPY(temp, 0);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Geo_length(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_length);
/**
 * @ingroup mobilitydb_geo_base_accessor
 * @brief Return the length of a geometry or a geography, the one of a
 * geography in meters on the earth model of the optional second argument
 * @sqlfn length()
 * @altsqlfn geoLength()
 */
Datum
Geo_length(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  bool spheroid = true;
  if (PG_NARGS() > 1)
    spheroid = PG_GETARG_BOOL(1);
  double result = geo_length(gs, spheroid);
  PG_FREE_IF_COPY(gs, 0);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Tpoint_speed(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_speed);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the speed of a temporal sequence (set) point
 * @sqlfn speed()
 */
Datum
Tpoint_speed(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool spheroid = true;
  if (PG_NARGS() > 1)
    spheroid = PG_GETARG_BOOL(1);
  Temporal *result = tpoint_speed(temp, spheroid);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tpoint_cumulative_length(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_cumulative_length);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the cumulative length traversed by a temporal sequence (set)
 * point
 * @sqlfn cumulativeLength()
 * @altsqlfn geoCumulativeLength()
 */
Datum
Tpoint_cumulative_length(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool spheroid = true;
  if (PG_NARGS() > 1)
    spheroid = PG_GETARG_BOOL(1);
  Temporal *result = tpoint_cumulative_length(temp, spheroid);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_convex_hull(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_convex_hull);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the convex hull of a temporal geo
 * @sqlfn convexHull()
 */
Datum
Tgeo_convex_hull(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *result = tgeo_convex_hull(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

/*****************************************************************************
 * Direction function
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_direction(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_direction);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the azimuth between the first and the last points a temporal
 * point
 * @sqlfn direction()
 */
Datum
Tpoint_direction(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  double result;
  bool found = tpoint_direction(temp, &result);
  PG_FREE_IF_COPY(temp, 0);
  if (! found)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

/*****************************************************************************
 * Time-weighed centroid for temporal geometry points
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_twcentroid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_twcentroid);
/**
 * @ingroup mobilitydb_geo_agg
 * @brief Return the time-weighed centroid of a temporal point
 * @sqlfn twCentroid()
 */
Datum
Tpoint_twcentroid(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *result = tpoint_twcentroid(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

/*****************************************************************************
 * Temporal azimuth
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_azimuth(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_azimuth);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the temporal azimuth of a temporal geometry point
 * @sqlfn azimuth()
 */
Datum
Tpoint_azimuth(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tpoint_azimuth(temp);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Temporal angular difference
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_angular_difference(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_angular_difference);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the temporal angular difference of a temporal geometry point
 * @sqlfn angularDifference()
 */
Datum
Tpoint_angular_difference(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Temporal *result = tpoint_angular_difference(temp);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Temporal bearing
 *****************************************************************************/

PGDLLEXPORT Datum Bearing_point_point(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Bearing_point_point);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the temporal bearing between two geometry/geography points
 * @note The following function is meant to be included in PostGIS one day
 * @sqlfn bearing()
 */
Datum
Bearing_point_point(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs1 = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *gs2 = PG_GETARG_GSERIALIZED_P(1);
  double result;
  bool found = bearing_point_point(gs1, gs2, &result);
  PG_FREE_IF_COPY(gs1, 0);
  PG_FREE_IF_COPY(gs2, 1);
  if (! found)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Bearing_point_tpoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Bearing_point_tpoint);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the temporal bearing between a geometry/geography point
 * and a temporal point
 * @sqlfn bearing()
 */
Datum
Bearing_point_tpoint(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  Temporal *temp = PG_GETARG_TEMPORAL_P(1);
  Temporal *result = bearing_point_tpoint(gs, temp);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(temp, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Bearing_tpoint_point(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Bearing_tpoint_point);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the temporal bearing between a temporal point and a
 * geometry/geography point
 * @sqlfn bearing()
 */
Datum
Bearing_tpoint_point(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(1);
  Temporal *result = bearing_tpoint_point(temp, gs);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(gs, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Bearing_tpoint_tpoint(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Bearing_tpoint_tpoint);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return the temporal bearing between two temporal points
 * @sqlfn bearing()
 */
Datum
Bearing_tpoint_tpoint(PG_FUNCTION_ARGS)
{
  Temporal *temp1 = PG_GETARG_TEMPORAL_P(0);
  Temporal *temp2 = PG_GETARG_TEMPORAL_P(1);
  Temporal *result = bearing_tpoint_tpoint(temp1, temp2);
  PG_FREE_IF_COPY(temp1, 0);
  PG_FREE_IF_COPY(temp2, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Non self-intersecting (a.k.a. simple) functions
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_is_simple(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_is_simple);
/**
 * @ingroup mobilitydb_geo_accessor
 * @brief Return true if a temporal point does not self-intersect
 * @sqlfn isSimple()
 */
Datum
Tpoint_is_simple(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bool result = tpoint_is_simple(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_BOOL(result);
}

PGDLLEXPORT Datum Tpoint_make_simple(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_make_simple);
/**
 * @ingroup mobilitydb_geo_transf
 * @brief Return the array of non self-intersecting fragments of a temporal point
 * @sqlfn makeSimple()
 */
Datum
Tpoint_make_simple(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int count;
  Temporal **fragments = tpoint_make_simple(temp, &count);
  ArrayType *result = temparr_to_array(fragments, count, FREE_ALL);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_ARRAYTYPE_P(result);
}

/*****************************************************************************
 * Restriction functions
 *****************************************************************************/

/**
 * @brief Return a temporal geo restricted to (the complement of) a geometry
 * @note Mixing 2D/3D is enabled to compute, for example, 2.5D operations.
 * However the geometry must be in 2D.
 */
static Datum
Tgeo_restrict_geom(FunctionCallInfo fcinfo, bool atfunc)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(1);
  Temporal *result = tgeo_restrict_geom(temp, gs, atfunc);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(gs, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_at_geom(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_at_geom);
/**
 * @ingroup mobilitydb_geo_restrict
 * @brief Return a temporal geo restricted to a geometry
 * @sqlfn atGeometry()
 */
inline Datum
Tgeo_at_geom(PG_FUNCTION_ARGS)
{
  return Tgeo_restrict_geom(fcinfo, REST_AT);
}

PGDLLEXPORT Datum Tgeo_minus_geom(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_minus_geom);
/**
 * @ingroup mobilitydb_geo_restrict
 * @brief Return a temporal geo restricted to the complement of a geometry
 * @sqlfn minusGeometry()
 */
inline Datum
Tgeo_minus_geom(PG_FUNCTION_ARGS)
{
  return Tgeo_restrict_geom(fcinfo, REST_MINUS);
}

/*****************************************************************************/

/**
 * @brief Return a temporal geo restricted to a spatiotemporal box
 * @sqlfn atStbox()
 */
static Datum
Tgeo_restrict_stbox(FunctionCallInfo fcinfo, bool atfunc)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  STBox *box = PG_GETARG_STBOX_P(1);
  bool border_inc = PG_GETARG_BOOL(2);
  Temporal *result = tgeo_restrict_stbox(temp, box, border_inc, atfunc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}


PGDLLEXPORT Datum Tgeo_at_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_at_stbox);
/**
 * @ingroup mobilitydb_geo_restrict
 * @brief Return a temporal geo restricted to a spatiotemporal box
 * @sqlfn atStbox()
 */
inline Datum
Tgeo_at_stbox(PG_FUNCTION_ARGS)
{
  return Tgeo_restrict_stbox(fcinfo, REST_AT);
}

PGDLLEXPORT Datum Tgeo_minus_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_minus_stbox);
/**
 * @ingroup mobilitydb_geo_restrict
 * @brief Return a temporal geo restricted to the complement of a
 * spatiotemporal box
 * @sqlfn minusStbox()
 */
inline Datum
Tgeo_minus_stbox(PG_FUNCTION_ARGS)
{
  return Tgeo_restrict_stbox(fcinfo, REST_MINUS);
}

/*****************************************************************************
 * Elevation restriction
 *****************************************************************************/

/**
 * @brief Return a temporal geo restricted to (the complement of) an elevation
 * span
 */
static Datum
Tgeo_restrict_elevation(FunctionCallInfo fcinfo, bool atfunc)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  Span *s = PG_GETARG_SPAN_P(1);
  Temporal *result = tgeo_restrict_elevation(temp, s, atfunc);
  PG_FREE_IF_COPY(temp, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tgeo_at_elevation(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_at_elevation);
/**
 * @ingroup mobilitydb_geo_restrict
 * @brief Return a temporal geo restricted to an elevation span
 * @sqlfn atElevation()
 */
inline Datum
Tgeo_at_elevation(PG_FUNCTION_ARGS)
{
  return Tgeo_restrict_elevation(fcinfo, REST_AT);
}

PGDLLEXPORT Datum Tgeo_minus_elevation(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tgeo_minus_elevation);
/**
 * @ingroup mobilitydb_geo_restrict
 * @brief Return a temporal geo restricted to the complement an elevation span
 * @sqlfn minusElevation()
 */
inline Datum
Tgeo_minus_elevation(PG_FUNCTION_ARGS)
{
  return Tgeo_restrict_elevation(fcinfo, REST_MINUS);
}

/*****************************************************************************
 * Polygon overlays
 *
 * The overlays of two planar (multi)polygons, answered by the native areal
 * overlay of MEOS: #geom_intersection2d, #geom_difference2d, #geom_union2d and
 * #geom_symdifference2d compute the vertices they build from the doubles the
 * operands hold, without rounding them onto a grid.
 *****************************************************************************/

static char
is_poly(const GSERIALIZED *g)
{
  int type = gserialized_get_type(g);
  return type == POLYGONTYPE || type == MULTIPOLYGONTYPE;
}

static Datum
clip_ext(FunctionCallInfo fcinfo, ClipOper operation)
{
  GSERIALIZED *subj = PG_GETARG_GSERIALIZED_P(0);
  GSERIALIZED *clip = PG_GETARG_GSERIALIZED_P(1);
  gserialized_error_if_srid_mismatch(subj, clip, __func__);
  if (! is_poly(subj) || ! is_poly(clip))
    elog(ERROR, "The function only accepts (multi)polygons");
  /* The overlays are planar and 2D */
  if (! ensure_not_geodetic_geo(subj) || ! ensure_not_geodetic_geo(clip) ||
      ! ensure_has_not_Z_geo(subj)    || ! ensure_has_not_Z_geo(clip))
    PG_RETURN_NULL();

  GSERIALIZED *result;
  if (operation == CL_INTERSECTION)
    result = geom_intersection2d(subj, clip);
  else if (operation == CL_DIFFERENCE)
    result = geom_difference2d(subj, clip);
  else if (operation == CL_UNION)
    result = geom_union2d(subj, clip);
  else /* operation == CL_XOR */
    result = geom_symdifference2d(subj, clip);
  PG_FREE_IF_COPY(subj, 0);
  PG_FREE_IF_COPY(clip, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_POINTER(result);
}

PG_FUNCTION_INFO_V1(Geom_intersection);
/**
 * @ingroup mobilitydb_geo_base_spatial
 * @brief Return the region two geometries share
 * @sqlfn intersection()
 */
Datum
Geom_intersection(PG_FUNCTION_ARGS)
{
  return clip_ext(fcinfo, CL_INTERSECTION);
}

PG_FUNCTION_INFO_V1(Geom_union);
/**
 * @ingroup mobilitydb_geo_base_spatial
 * @brief Return the region two geometries cover together
 * @sqlfn geoUnion()
 */
Datum
Geom_union(PG_FUNCTION_ARGS)
{
  return clip_ext(fcinfo, CL_UNION);
}

PG_FUNCTION_INFO_V1(Geom_difference);
/**
 * @ingroup mobilitydb_geo_base_spatial
 * @brief Return the region of the first geometry that the second does not cover
 * @sqlfn difference()
 */
Datum
Geom_difference(PG_FUNCTION_ARGS)
{
  return clip_ext(fcinfo, CL_DIFFERENCE);
}

PG_FUNCTION_INFO_V1(Geom_sym_difference);
/**
 * @ingroup mobilitydb_geo_base_spatial
 * @brief Return the region exactly one of two geometries covers
 * @sqlfn symDifference()
 */
Datum
Geom_sym_difference(PG_FUNCTION_ARGS)
{
  return clip_ext(fcinfo, CL_XOR);
}

/*****************************************************************************/
