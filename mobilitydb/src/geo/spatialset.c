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
 * @brief Functions for spatial reference systems for spatial values, that is,
 * spatial sets, spatiotemporal boxes, temporal points, and temporal geos
 */

/* C */
#include <assert.h>
/* PostgreSQL */
#include <postgres.h>
#include <pgtypes.h>
#include <funcapi.h>
/* PostGIS */
#include <liblwgeom.h>
#include <liblwgeom_internal.h>
/* MEOS */
#include <meos.h>
#include <meos_internal.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/type_parser.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/stbox.h"
#include "geo/tgeo.h"
#include "geo/tspatial.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h" /* For oid_meostype() */
#include "pg_temporal/temporal.h"
#include "pg_temporal/type_util.h"
#include "pg_geo/postgis.h"

/*****************************************************************************
 * Input in (E)WKT representation
 *****************************************************************************/

PGDLLEXPORT Datum Spatialset_from_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_from_ewkt);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return a spatial set from its Extended Well-Known Text (EWKT)
 * representation, the type read from the return type of the function
 * @note This just does the same thing as the SQL function set_in, except it
 * has to handle a 'text' input. First, unwrap the text into a cstring, then
 * do as set_in
 * @sqlfn geomsetFromText(), geomsetFromEWKT(), ...
 */
Datum
Spatialset_from_ewkt(PG_FUNCTION_ARGS)
{
  text *wkt_text = PG_GETARG_TEXT_P(0);
  char *wkt = text_to_cstring(wkt_text);
  /* Copy the pointer since it will be advanced during parsing */
  const char *wkt_ptr = wkt;
  Oid temptypid = get_fn_expr_rettype(fcinfo->flinfo);
  Set *result = set_parse(&wkt_ptr, oid_meostype(temptypid));
  pfree(wkt);
  PG_FREE_IF_COPY(wkt_text, 0);
  PG_RETURN_SET_P(result);
}

/*****************************************************************************
 * Output in (E)WKT representation
 *****************************************************************************/

PGDLLEXPORT Datum Spatialset_as_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_as_text);
/**
 * @ingroup mobilitydb_geo_set_inout
 * @brief Return the Well-Known Text (WKT) representation of a spatial set
 * @sqlfn asText()
 */
Datum
Spatialset_as_text(PG_FUNCTION_ARGS)
{
  size_t size_out;
  Set *s = PG_GETARG_SET_P(0);
  int dbl_dig_for_wkt = OUT_DEFAULT_DECIMAL_DIGITS;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    dbl_dig_for_wkt = PG_GETARG_INT32(1);
  char *str = spatialset_as_text(s, dbl_dig_for_wkt, &size_out);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_TEXT_P(result);
}

PGDLLEXPORT Datum Spatialset_as_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_as_ewkt);
/**
 * @ingroup mobilitydb_geo_set_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a
 * spatial set
 * @sqlfn asEWKT()
 */
Datum
Spatialset_as_ewkt(PG_FUNCTION_ARGS)
{
  size_t size_out;
  Set *s = PG_GETARG_SET_P(0);
  int dbl_dig_for_wkt = OUT_DEFAULT_DECIMAL_DIGITS;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    dbl_dig_for_wkt = PG_GETARG_INT32(1);
  char *str = spatialset_as_ewkt(s, dbl_dig_for_wkt, &size_out);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_TEXT_P(result);
}

/*****************************************************************************/

/**
 * @brief Return the (Extended) Well-Known Text (WKT or EWKT) representation of
 * an array of spatial values (external function)
 */
Datum
Spatialarr_as_text_common(FunctionCallInfo fcinfo, bool extended)
{
  ArrayType *array = PG_GETARG_ARRAYTYPE_P(0);
  /* Return NULL on empty array */
  int count = ArrayGetNItems(ARR_NDIM(array), ARR_DIMS(array));
  if (count == 0)
  {
    PG_FREE_IF_COPY(array, 0);
    PG_RETURN_NULL();
  }
  int dbl_dig_for_wkt = OUT_DEFAULT_DECIMAL_DIGITS;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    dbl_dig_for_wkt = PG_GETARG_INT32(1);

  Datum *datumarr = datumarr_extract(array, &count);
  MeosType basetype = oid_meostype(array->elemtype);
  /* Each array is written by the public writer of its element type */
  int dd = dbl_dig_for_wkt;
  char **strarr = NULL;
  if (temporal_type(basetype))
    strarr = extended ? tspatialarr_as_ewkt((const Temporal **) datumarr, count, dd) :
      tspatialarr_as_text((const Temporal **) datumarr, count, dd);
  else if (geo_basetype(basetype))
    strarr = extended ? geoarr_as_ewkt((const GSERIALIZED **) datumarr, count, dd) :
      geoarr_as_text((const GSERIALIZED **) datumarr, count, dd);
#if CBUFFER
  else if (basetype == T_CBUFFER)
    strarr = extended ? cbufferarr_as_ewkt((const Cbuffer **) datumarr, count, dd) :
      cbufferarr_as_text((const Cbuffer **) datumarr, count, dd);
#endif
#if NPOINT
  else if (basetype == T_NPOINT)
    strarr = extended ? npointarr_as_ewkt((const Npoint **) datumarr, count, dd) :
      npointarr_as_text((const Npoint **) datumarr, count, dd);
#endif
#if POSE
  else if (basetype == T_POSE)
    strarr = extended ? posearr_as_ewkt((const Pose **) datumarr, count, dd) :
      posearr_as_text((const Pose **) datumarr, count, dd);
  else if (basetype == T_POSECHAIN)
    strarr = extended ?
      posechainarr_as_ewkt((const PoseChain **) datumarr, count, dd) :
      posechainarr_as_text((const PoseChain **) datumarr, count, dd);
#endif
  else
    meos_error(ERROR, MEOS_ERR_INTERNAL_TYPE_ERROR,
      "Unknown type for the text of an array: %s", meostype_name(basetype));
  /* We cannot use pfree_array */
  pfree(datumarr);
  ArrayType *result = strarr_to_textarray(strarr, count);
  PG_FREE_IF_COPY(array, 0);
  PG_RETURN_ARRAYTYPE_P(result);
}

PGDLLEXPORT Datum Spatialarr_as_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialarr_as_text);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the Well-Known Text (WKT) representation of an array of
 * spatial values
 * @sqlfn asText()
 */
Datum
Spatialarr_as_text(PG_FUNCTION_ARGS)
{
  return Spatialarr_as_text_common(fcinfo, false);
}

PGDLLEXPORT Datum Spatialarr_as_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialarr_as_ewkt);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation
 * of an array of spatial values
 * @note It is the WKT representation prefixed with the SRID
 * @sqlfn asEWKT()
 */
Datum
Spatialarr_as_ewkt(PG_FUNCTION_ARGS)
{
  return Spatialarr_as_text_common(fcinfo, true);
}

/*****************************************************************************
 * Output in (E)WKB representation
 *****************************************************************************/

PGDLLEXPORT Datum Spatialset_as_ewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_as_ewkb);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the Extended Well-Known Binary (WKB) representation of a
 * spatial set
 * @note This will have 'SRID=#;' for spatial sets
 * @sqlfn asEWKB()
 */
Datum
Spatialset_as_ewkb(PG_FUNCTION_ARGS)
{
  /* Ensure that the value is detoasted if necessary */
  Set *s = PG_GETARG_SET_P(0);
  bytea *result = Datum_as_wkb(fcinfo, PointerGetDatum(s), s->settype, true);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Spatialset_as_hexewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_as_hexewkb);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB)
 * representation of a spatial set
 * @note This will have 'SRID=#;' for spatial sets
 * @sqlfn asHexEWKB()
 */
Datum
Spatialset_as_hexewkb(PG_FUNCTION_ARGS)
{
  /* Ensure that the value is detoasted if necessary */
  Set *s = PG_GETARG_SET_P(0);
  text *result = Datum_as_hexwkb(fcinfo, PointerGetDatum(s), s->settype, true);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_TEXT_P(result);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

PGDLLEXPORT Datum Spatialset_to_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_to_stbox);
/**
 * @ingroup mobilitydb_geo_set_conversion
 * @brief Convert a spatial set into a spatiotemporal box
 * @sqlfn stbox()
 * @sqlop @p ::
 */
Datum
Spatialset_to_stbox(PG_FUNCTION_ARGS)
{
  Set *set = PG_GETARG_SET_P(0);
  STBox *result = spatialset_to_stbox(set);
  PG_FREE_IF_COPY(set, 0);
  PG_RETURN_STBOX_P(result);
}

PGDLLEXPORT Datum Geoset_to_geo(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geoset_to_geo);
/**
 * @ingroup mobilitydb_geo_set_conversion
 * @brief Convert a geo set into the collection of its values
 * @sqlfn geometry(), geography()
 * @sqlop @p ::
 */
Datum
Geoset_to_geo(PG_FUNCTION_ARGS)
{
  Set *set = PG_GETARG_SET_P(0);
  GSERIALIZED *result = geoset_to_geo(set);
  PG_FREE_IF_COPY(set, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Spatialset_to_geom(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_to_geom);
/**
 * @ingroup mobilitydb_geo_set_conversion
 * @brief Convert a spatial set into the geometry collecting its values
 * @sqlfn geometry()
 * @sqlop @p ::
 */
Datum
Spatialset_to_geom(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  GSERIALIZED *result = spatialset_to_geom(s);
  PG_FREE_IF_COPY(s, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Spatialset_to_geog(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_to_geog);
/**
 * @ingroup mobilitydb_geo_set_conversion
 * @brief Convert a spatial set into the geography collecting its values
 * @sqlfn geography()
 * @sqlop @p ::
 */
Datum
Spatialset_to_geog(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  GSERIALIZED *result = spatialset_to_geog(s);
  PG_FREE_IF_COPY(s, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geomset_to_geogset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geomset_to_geogset);
/**
 * @ingroup mobilitydb_geo_set_conversion
 * @brief Convert a geometry set into a geography set
 * @sqlfn geogset()
 * @sqlop @p ::
 */
Datum
Geomset_to_geogset(PG_FUNCTION_ARGS)
{
  Set *set = PG_GETARG_SET_P(0);
  Set *result = geomset_to_geogset(set);
  PG_FREE_IF_COPY(set, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Geogset_to_geomset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geogset_to_geomset);
/**
 * @ingroup mobilitydb_geo_set_conversion
 * @brief Convert a geography set into a geometry set
 * @sqlfn geomset()
 * @sqlop @p ::
 */
Datum
Geogset_to_geomset(PG_FUNCTION_ARGS)
{
  Set *set = PG_GETARG_SET_P(0);
  Set *result = geogset_to_geomset(set);
  PG_FREE_IF_COPY(set, 0);
  PG_RETURN_SET_P(result);
}

/*****************************************************************************
 * Spatial reference system functions for spatial sets
 *****************************************************************************/

PGDLLEXPORT Datum Spatialset_srid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_srid);
/**
 * @ingroup mobilitydb_geo_set_srid
 * @brief Return the SRID of a spatial set
 * @sqlfn SRID()
 */
Datum
Spatialset_srid(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  int result = spatialset_srid(s);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_INT32(result);
}

PGDLLEXPORT Datum Spatialset_set_srid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_set_srid);
/**
 * @ingroup mobilitydb_geo_set_srid
 * @brief Return a spatial set with the values set to an SRID
 * @sqlfn setSRID()
 */
Datum
Spatialset_set_srid(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  int32_t srid = PG_GETARG_INT32(1);
  Set *result = spatialset_set_srid(s, srid);
  PG_FREE_IF_COPY(s, 0);
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Spatialset_transform(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_transform);
/**
 * @ingroup mobilitydb_geo_set_srid
 * @brief Return a spatial set transformed to an SRID
 * @sqlfn transform()
 * @altsqlfn geoTransform(), cbufferTransform(), poseTransform(), posechainTransform()
 */
Datum
Spatialset_transform(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  int32_t srid = PG_GETARG_INT32(1);
  Set *result = spatialset_transform(s, srid);
  PG_FREE_IF_COPY(s, 0);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SET_P(result);
}

PGDLLEXPORT Datum Spatialset_transform_pipeline(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Spatialset_transform_pipeline);
/**
 * @ingroup mobilitydb_geo_set_srid
 * @brief Return a spatial set transformed to an SRID using a transformation
 * pipeline
 * @sqlfn transformPipeline()
 * @altsqlfn geoTransformPipeline(), cbufferTransformPipeline(), poseTransformPipeline(), posechainTransformPipeline()
 */
Datum
Spatialset_transform_pipeline(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  text *pipelinetxt = PG_GETARG_TEXT_P(1);
  int32_t srid = PG_GETARG_INT32(2);
  bool is_forward = PG_GETARG_BOOL(3);
  char *pipelinestr = text_to_cstring(pipelinetxt);
  Set *result = spatialset_transform_pipeline(s, pipelinestr, srid, is_forward);
  pfree(pipelinestr);
  PG_FREE_IF_COPY(s, 0);
  PG_FREE_IF_COPY(pipelinetxt, 1);
  if (! result)
    PG_RETURN_NULL();
  PG_RETURN_SET_P(result);
}

/*****************************************************************************
 * Distance functions
 *****************************************************************************/

PGDLLEXPORT Datum Distance_geo_geoset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_geo_geoset);
/**
 * @ingroup mobilitydb_geo_set_dist
 * @brief Return the distance between a geometry/geography and a geo set, the
 * one of geographies on the earth model of the optional third argument
 * @sqlfn setDistance()
 * @sqlop @p <->
 */
Datum
Distance_geo_geoset(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  Set *s = PG_GETARG_SET_P(1);
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  double result = distance_set_geo(s, gs, spheroid);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(s, 1);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Distance_geo_geoset_opr(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_geo_geoset_opr);
/**
 * @ingroup mobilitydb_geo_set_dist
 * @brief Return the distance between a geometry/geography and a geo set
 * @details The procedure of the operator, which answers #Distance_geo_geoset()
 * with the default model of the earth, the one the nearest-neighbour search
 * of an index takes, as PostgreSQL backs @? by jsonb_path_exists_opr
 * beside jsonb_path_exists
 * @sqlfn setDistanceOpr()
 * @sqlop @p <->
 */
Datum
Distance_geo_geoset_opr(PG_FUNCTION_ARGS)
{
  return Distance_geo_geoset(fcinfo);
}

PGDLLEXPORT Datum Distance_geoset_geo(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_geoset_geo);
/**
 * @ingroup mobilitydb_geo_set_dist
 * @brief Return the distance between a geo set and a geometry/geography, the
 * one of geographies on the earth model of the optional third argument
 * @sqlfn setDistance()
 * @sqlop @p <->
 */
Datum
Distance_geoset_geo(PG_FUNCTION_ARGS)
{
  Set *s = PG_GETARG_SET_P(0);
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(1);
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  double result = distance_set_geo(s, gs, spheroid);
  PG_FREE_IF_COPY(s, 0);
  PG_FREE_IF_COPY(gs, 1);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Distance_geoset_geo_opr(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_geoset_geo_opr);
/**
 * @ingroup mobilitydb_geo_set_dist
 * @brief Return the distance between a geo set and a geometry/geography
 * @details The procedure of the operator, which answers #Distance_geoset_geo()
 * with the default model of the earth, the one the nearest-neighbour search
 * of an index takes, as PostgreSQL backs @? by jsonb_path_exists_opr
 * beside jsonb_path_exists
 * @sqlfn setDistanceOpr()
 * @sqlop @p <->
 */
Datum
Distance_geoset_geo_opr(PG_FUNCTION_ARGS)
{
  return Distance_geoset_geo(fcinfo);
}

PGDLLEXPORT Datum Distance_geoset_geoset(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_geoset_geoset);
/**
 * @ingroup mobilitydb_geo_set_dist
 * @brief Return the distance between two geo sets, the one of geographies on
 * the earth model of the optional third argument
 * @sqlfn setDistance()
 * @sqlop @p <->
 */
Datum
Distance_geoset_geoset(PG_FUNCTION_ARGS)
{
  Set *s1 = PG_GETARG_SET_P(0);
  Set *s2 = PG_GETARG_SET_P(1);
  bool spheroid = true;
  if (PG_NARGS() > 2)
    spheroid = PG_GETARG_BOOL(2);
  double result = distance_geoset_geoset(s1, s2, spheroid);
  PG_FREE_IF_COPY(s1, 0);
  PG_FREE_IF_COPY(s2, 1);
  if (result < 0.0)
    PG_RETURN_NULL();
  PG_RETURN_FLOAT8(result);
}

PGDLLEXPORT Datum Distance_geoset_geoset_opr(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Distance_geoset_geoset_opr);
/**
 * @ingroup mobilitydb_geo_set_dist
 * @brief Return the distance between two geo sets
 * @details The procedure of the operator, which answers #Distance_geoset_geoset()
 * with the default model of the earth, the one the nearest-neighbour search
 * of an index takes, as PostgreSQL backs @? by jsonb_path_exists_opr
 * beside jsonb_path_exists
 * @sqlfn setDistanceOpr()
 * @sqlop @p <->
 */
Datum
Distance_geoset_geoset_opr(PG_FUNCTION_ARGS)
{
  return Distance_geoset_geoset(fcinfo);
}

/*****************************************************************************/
