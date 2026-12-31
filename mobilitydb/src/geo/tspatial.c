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
#include <meos_internal_geo.h>
#include "temporal/set.h"
#include "temporal/span.h"
#include "temporal/type_util.h"
#include "geo/tgeo_spatialfuncs.h"
#include "geo/stbox.h"
#include "geo/tspatial_parser.h"
/* MobilityDB */
#include "pg_temporal/meos_catalog.h" /* For oid_meostype() */
#include "pg_temporal/temporal.h"
#include "pg_temporal/type_util.h"
#include "pg_geo/postgis.h"

/*****************************************************************************
 * Input in (E)WKT representation
 *****************************************************************************/

PGDLLEXPORT Datum Tpoint_from_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tpoint_from_ewkt);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return a temporal point from its Extended Well-Known Text (EWKT)
 * representation
 * @note This just does the same thing as the tpoint_in function, except it has 
 * to handle a 'text' input. First, unwrap the text into a cstring, then do as 
 * tpoint_in
 * @sqlfn tgeompointFromText(), tgeogpointFromText(), tgeompointFromEWKT(),
 * tgeogpointFromEWKT()
 */
Datum
Tpoint_from_ewkt(PG_FUNCTION_ARGS)
{
  text *wkt_text = PG_GETARG_TEXT_P(0);
  Oid temptypid = get_fn_expr_rettype(fcinfo->flinfo);
  char *wkt = text_to_cstring(wkt_text);
  /* Copy the pointer since it will be advanced during parsing */
  const char *wkt_ptr = wkt;
  Temporal *result = tpoint_parse(&wkt_ptr, oid_meostype(temptypid));
  pfree(wkt);
  PG_FREE_IF_COPY(wkt_text, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tspatial_from_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_from_ewkt);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return a temporal geo from its Extended Well-Known Text (EWKT)
 * representation
 * @note This just does the same thing as the SQL function tgeo_in, except it
 * has to handle a 'text' input. First, unwrap the text into a cstring, then
 * do as tgeo_in
 * @sqlfn tgeometryFromEWKT(), tgeographyFromEWKT()
 */
Datum
Tspatial_from_ewkt(PG_FUNCTION_ARGS)
{
  text *wkt_text = PG_GETARG_TEXT_P(0);
  char *wkt = text_to_cstring(wkt_text);
  /* Copy the pointer since it will be advanced during parsing */
  const char *wkt_ptr = wkt;
  Oid temptypid = get_fn_expr_rettype(fcinfo->flinfo);
  Temporal *result = tspatial_parse(&wkt_ptr, oid_meostype(temptypid));
  pfree(wkt);
  PG_FREE_IF_COPY(wkt_text, 0);
  PG_RETURN_TEMPORAL_P(result);
}

/*****************************************************************************
 * Output in (E)WKT representation
 *****************************************************************************/

/**
 * @brief Return the (Extended) Well-Known Text (WKT or EWKT) representation of
 * a spatiotemporal value
 * @sqlfn asText()
 */
static Datum
Tspatial_as_text_common(FunctionCallInfo fcinfo, bool extended)
{
  size_t size_out;
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int dbl_dig_for_wkt = OUT_DEFAULT_DECIMAL_DIGITS;
  if (PG_NARGS() > 1 && ! PG_ARGISNULL(1))
    dbl_dig_for_wkt = PG_GETARG_INT32(1);
  char *str = extended ? tspatial_as_ewkt(temp, dbl_dig_for_wkt, &size_out) : 
    tspatial_as_text(temp, dbl_dig_for_wkt, &size_out);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEXT_P(result);
}

PGDLLEXPORT Datum Tspatial_as_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_as_text);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the Well-Known Text (WKT) representation of a spatiotemporal
 * value
 * @sqlfn asText()
 */
Datum
Tspatial_as_text(PG_FUNCTION_ARGS)
{
  return Tspatial_as_text_common(fcinfo, false);
}

PGDLLEXPORT Datum Tspatial_as_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_as_ewkt);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a
 * spatiotemporal value
 * @note It is the WKT representation prefixed with the SRID
 * @sqlfn asEWKT()
 */
Datum
Tspatial_as_ewkt(PG_FUNCTION_ARGS)
{
  return Tspatial_as_text_common(fcinfo, true);
}

/*****************************************************************************
 * Output in (E)WKB representation
 *****************************************************************************/

PGDLLEXPORT Datum Tspatial_as_ewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_as_ewkb);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the Extended Well-Known Binary (WKB) representation of a
 * spatiotemporal value
 * @note This will have 'SRID=#;' for spatiotemporal values
 * @sqlfn asEWKB()
 */
Datum
Tspatial_as_ewkb(PG_FUNCTION_ARGS)
{
  /* Ensure that the value is detoasted if necessary */
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  bytea *result = Datum_as_wkb(fcinfo, PointerGetDatum(temp), temp->temptype,
    true);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Tspatial_as_hexewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_as_hexewkb);
/**
 * @ingroup mobilitydb_geo_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB)
 * representation of a spatiotemporal value
 * @note This will have 'SRID=#;' for spatiotemporal values
 * @sqlfn asHexEWKB()
 */
Datum
Tspatial_as_hexewkb(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  text *result = Datum_as_hexwkb(fcinfo, PointerGetDatum(temp),
    temp->temptype, true);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEXT_P(result);
}

/*****************************************************************************
 * Input and output of a geometry or a geography in HexEWKB representation
 *****************************************************************************/

PGDLLEXPORT Datum Geom_from_hexewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geom_from_hexewkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geometry from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) or Extended Well-Known Binary (HexEWKB) representation
 * @details Read through the public MEOS reader, as #Cbuffer_from_hexwkb reads
 * a circular buffer
 * @sqlfn geometryFromHexWKB(), geometryFromHexEWKB()
 */
Datum
Geom_from_hexewkb(PG_FUNCTION_ARGS)
{
  text *hexwkb_text = PG_GETARG_TEXT_P(0);
  char *hexwkb = text_to_cstring(hexwkb_text);
  GSERIALIZED *result = geom_from_hexewkb(hexwkb);
  pfree(hexwkb);
  PG_FREE_IF_COPY(hexwkb_text, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geog_from_hexewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geog_from_hexewkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geography from its ASCII hex-encoded Well-Known Binary
 * (HexWKB) or Extended Well-Known Binary (HexEWKB) representation
 * @details Read through the public MEOS reader, as #Cbuffer_from_hexwkb reads
 * a circular buffer
 * @sqlfn geographyFromHexWKB(), geographyFromHexEWKB()
 */
Datum
Geog_from_hexewkb(PG_FUNCTION_ARGS)
{
  text *hexwkb_text = PG_GETARG_TEXT_P(0);
  char *hexwkb = text_to_cstring(hexwkb_text);
  GSERIALIZED *result = geog_from_hexewkb(hexwkb);
  pfree(hexwkb);
  PG_FREE_IF_COPY(hexwkb_text, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_as_ewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_as_ewkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return the Extended Well-Known Binary (EWKB) representation of a
 * geometry or a geography
 * @details Written through the public MEOS writer, with the variant
 * #get_endian_variant reads from the byte order, as #Datum_as_wkb writes it
 * @sqlfn asEWKB()
 */
Datum
Geo_as_ewkb(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  text *endian_text = PG_GETARG_TEXT_P(1);
  uint8_t variant = get_endian_variant(endian_text);
  size_t wkb_size;
  uint8_t *wkb = geo_as_ewkb(gs, variant, &wkb_size);
  bytea *result = bstring2bytea(wkb, wkb_size);
  pfree(wkb);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(endian_text, 1);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Geo_as_hexewkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_as_hexewkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return the ASCII hex-encoded Extended Well-Known Binary (HexEWKB)
 * representation of a geometry or a geography
 * @details Written through the public MEOS writer, with the variant
 * #get_endian_variant reads from the byte order, as #Geo_as_ewkb writes it
 * @note It is the HexWKB representation prefixed with the SRID
 * @sqlfn asHexEWKB()
 */
Datum
Geo_as_hexewkb(PG_FUNCTION_ARGS)
{
  size_t size_out;
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  text *endian_text = PG_GETARG_TEXT_P(1);
  uint8_t variant = get_endian_variant(endian_text);
  char *hexwkb = geo_as_hexewkb(gs, variant, &size_out);
  text *result = cstring_to_text(hexwkb);
  pfree(hexwkb);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(endian_text, 1);
  PG_RETURN_TEXT_P(result);
}

PGDLLEXPORT Datum Geo_as_hexwkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_as_hexwkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return the ASCII hex-encoded Well-Known Binary (HexWKB)
 * representation of a geometry or a geography
 * @details Written through the public MEOS writer, as #Geo_as_hexewkb writes
 * the HexEWKB representation
 * @sqlfn asHexWKB()
 */
Datum
Geo_as_hexwkb(PG_FUNCTION_ARGS)
{
  size_t size_out;
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  text *endian_text = PG_GETARG_TEXT_P(1);
  uint8_t variant = get_endian_variant(endian_text);
  char *hexwkb = geo_as_hexwkb(gs, variant, &size_out);
  text *result = cstring_to_text(hexwkb);
  pfree(hexwkb);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(endian_text, 1);
  PG_RETURN_TEXT_P(result);
}

PGDLLEXPORT Datum Geo_as_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_as_wkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return the Well-Known Binary (WKB) representation of a geometry or a
 * geography
 * @details Written through the public MEOS writer, as #Geo_as_ewkb writes the
 * EWKB representation
 * @sqlfn asBinary()
 */
Datum
Geo_as_wkb(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  text *endian_text = PG_GETARG_TEXT_P(1);
  uint8_t variant = get_endian_variant(endian_text);
  size_t wkb_size;
  uint8_t *wkb = geo_as_wkb(gs, variant, &wkb_size);
  bytea *result = bstring2bytea(wkb, wkb_size);
  pfree(wkb);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(endian_text, 1);
  PG_RETURN_BYTEA_P(result);
}

PGDLLEXPORT Datum Geo_as_text(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_as_text);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return the Well-Known Text (WKT) representation of a geometry or a
 * geography
 * @details Written through the public MEOS writer, as #Geo_as_hexewkb writes
 * the HexEWKB representation
 * @sqlfn asText()
 */
Datum
Geo_as_text(PG_FUNCTION_ARGS)
{
  size_t size_out;
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  int precision = PG_GETARG_INT32(1);
  char *str = geo_as_text(gs, precision, &size_out);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_TEXT_P(result);
}

PGDLLEXPORT Datum Geo_as_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_as_ewkt);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return the Extended Well-Known Text (EWKT) representation of a
 * geometry or a geography
 * @details Written through the public MEOS writer, as #Geo_as_text writes the
 * WKT representation
 * @sqlfn asEWKT()
 */
Datum
Geo_as_ewkt(PG_FUNCTION_ARGS)
{
  size_t size_out;
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  int precision = PG_GETARG_INT32(1);
  char *str = geo_as_ewkt(gs, precision, &size_out);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_TEXT_P(result);
}

PGDLLEXPORT Datum Geo_as_geojson(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_as_geojson);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return the GeoJSON representation of a geometry or a geography
 * @details Written through the public MEOS writer, which names the coordinate
 * reference system the options ask for from the Proj object cache of MEOS
 * @sqlfn asGeoJSON()
 */
Datum
Geo_as_geojson(PG_FUNCTION_ARGS)
{
  size_t size_out;
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  int precision = PG_GETARG_INT32(1);
  int option = PG_GETARG_INT32(2);
  char *str = geo_as_geojson(gs, option, precision, NULL, &size_out);
  text *result = cstring_to_text(str);
  pfree(str);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_TEXT_P(result);
}

PGDLLEXPORT Datum Geom_from_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geom_from_ewkt);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geometry from its Well-Known Text (WKT) or Extended
 * Well-Known Text (EWKT) representation
 * @details Read through the public MEOS reader, as #Geom_from_hexewkb reads
 * the HexEWKB representation
 * @sqlfn geometryFromText(), geometryFromEWKT()
 */
Datum
Geom_from_ewkt(PG_FUNCTION_ARGS)
{
  text *str_text = PG_GETARG_TEXT_P(0);
  char *str = text_to_cstring(str_text);
  GSERIALIZED *result = geom_from_ewkt(str);
  pfree(str);
  PG_FREE_IF_COPY(str_text, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geog_from_ewkt(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geog_from_ewkt);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geography from its Well-Known Text (WKT) or Extended
 * Well-Known Text (EWKT) representation
 * @details Read through the public MEOS reader, as #Geog_from_hexewkb reads
 * the HexEWKB representation
 * @sqlfn geographyFromText(), geographyFromEWKT()
 */
Datum
Geog_from_ewkt(PG_FUNCTION_ARGS)
{
  text *str_text = PG_GETARG_TEXT_P(0);
  char *str = text_to_cstring(str_text);
  GSERIALIZED *result = geog_from_ewkt(str);
  pfree(str);
  PG_FREE_IF_COPY(str_text, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geom_from_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geom_from_wkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geometry from its Well-Known Binary (WKB) or Extended
 * Well-Known Binary (EWKB) representation
 * @details Read through the public MEOS reader, as #Set_from_wkb reads a set
 * @sqlfn geometryFromBinary(), geometryFromEWKB()
 */
Datum
Geom_from_wkb(PG_FUNCTION_ARGS)
{
  bytea *bytea_wkb = PG_GETARG_BYTEA_P(0);
  uint8_t *wkb = (uint8_t *) VARDATA(bytea_wkb);
  GSERIALIZED *result = geo_from_ewkb(wkb, VARSIZE(bytea_wkb) - VARHDRSZ, 0);
  PG_FREE_IF_COPY(bytea_wkb, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geog_from_wkb(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geog_from_wkb);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geography from its Well-Known Binary (WKB) or Extended
 * Well-Known Binary (EWKB) representation
 * @details Read through the public MEOS reader, as #Geom_from_wkb reads a
 * geometry
 * @sqlfn geographyFromBinary(), geographyFromEWKB()
 */
Datum
Geog_from_wkb(PG_FUNCTION_ARGS)
{
  bytea *bytea_wkb = PG_GETARG_BYTEA_P(0);
  uint8_t *wkb = (uint8_t *) VARDATA(bytea_wkb);
  GSERIALIZED *result = geog_from_ewkb(wkb, VARSIZE(bytea_wkb) - VARHDRSZ);
  PG_FREE_IF_COPY(bytea_wkb, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geom_from_geojson(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geom_from_geojson);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geometry from its GeoJSON representation
 * @details Read through the public MEOS reader, as #Geom_from_ewkt reads the
 * EWKT representation
 * @sqlfn geometryFromGeoJSON()
 */
Datum
Geom_from_geojson(PG_FUNCTION_ARGS)
{
  text *str_text = PG_GETARG_TEXT_P(0);
  char *str = text_to_cstring(str_text);
  GSERIALIZED *result = geo_from_geojson(str);
  pfree(str);
  PG_FREE_IF_COPY(str_text, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geog_from_geojson(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geog_from_geojson);
/**
 * @ingroup mobilitydb_geo_base_inout
 * @brief Return a geography from its GeoJSON representation
 * @details Read through the public MEOS reader, as #Geog_from_ewkt reads the
 * EWKT representation
 * @sqlfn geographyFromGeoJSON()
 */
Datum
Geog_from_geojson(PG_FUNCTION_ARGS)
{
  text *str_text = PG_GETARG_TEXT_P(0);
  char *str = text_to_cstring(str_text);
  GSERIALIZED *result = geog_from_geojson(str);
  pfree(str);
  PG_FREE_IF_COPY(str_text, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

/*****************************************************************************
 * Conversion functions
 *****************************************************************************/

PGDLLEXPORT Datum Tspatial_to_stbox(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_to_stbox);
/**
 * @ingroup mobilitydb_geo_conversion
 * @brief Convert a spatiotemporal value into a spatiotemporal box
 * @sqlfn stbox()
 * @sqlop @p ::
 */
Datum
Tspatial_to_stbox(PG_FUNCTION_ARGS)
{
  Datum tempdatum = PG_GETARG_DATUM(0);
  Temporal *temp = temporal_slice(tempdatum);
  STBox *result = palloc(sizeof(STBox));
  tspatial_set_stbox(temp, result);
  PG_RETURN_STBOX_P(result);
}

/*****************************************************************************
 * Spatial reference system functions for spatiotemporal types
 *****************************************************************************/

PGDLLEXPORT Datum Tspatial_srid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_srid);
/**
 * @ingroup mobilitydb_geo_srid
 * @brief Return the SRID of a spatiotemporal value
 * @sqlfn SRID()
 */
Datum
Tspatial_srid(PG_FUNCTION_ARGS)
{
  Temporal *temp = temporal_slice(PG_GETARG_DATUM(0));
  int result = tspatial_srid(temp);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_INT32(result);
}

PGDLLEXPORT Datum Tspatial_set_srid(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_set_srid);
/**
 * @ingroup mobilitydb_geo_srid
 * @brief Return a spatiotemporal value with the coordinates set to an SRID
 * @sqlfn setSRID()
 */
Datum
Tspatial_set_srid(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32_t srid = PG_GETARG_INT32(1);
  Temporal *result = tspatial_set_srid(temp, srid);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tspatial_transform(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_transform);
/**
 * @ingroup mobilitydb_geo_srid
 * @brief Return a spatiotemporal value transformed to an SRID
 * @sqlfn transform()
 * @altsqlfn geoTransform(), cbufferTransform(), poseTransform(), posechainTransform()
 */
Datum
Tspatial_transform(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  int32_t srid = PG_GETARG_INT32(1);
  Temporal *result = tspatial_transform(temp, srid);
  PG_FREE_IF_COPY(temp, 0);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Tspatial_transform_pipeline(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Tspatial_transform_pipeline);
/**
 * @ingroup mobilitydb_geo_srid
 * @brief Return a spatiotemporal value transformed to an SRID using a
 * pipeline
 * @sqlfn transformPipeline()
 * @altsqlfn geoTransformPipeline(), cbufferTransformPipeline(), poseTransformPipeline(), posechainTransformPipeline()
 */
Datum
Tspatial_transform_pipeline(PG_FUNCTION_ARGS)
{
  Temporal *temp = PG_GETARG_TEMPORAL_P(0);
  text *pipelinetxt = PG_GETARG_TEXT_P(1);
  int32_t srid = PG_GETARG_INT32(2);
  bool is_forward = PG_GETARG_BOOL(3);
  char *pipelinestr = text_to_cstring(pipelinetxt);
  Temporal *result = tspatial_transform_pipeline(temp, pipelinestr, srid,
    is_forward);
  pfree(pipelinestr);
  PG_FREE_IF_COPY(temp, 0);
  PG_FREE_IF_COPY(pipelinetxt, 1);
  PG_RETURN_TEMPORAL_P(result);
}

PGDLLEXPORT Datum Geo_transform(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_transform);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry or a geography transformed to an SRID
 * @details A geography is transformed only into a lon/lat coordinate system
 * @sqlfn transform()
 * @altsqlfn geoTransform()
 */
Datum
Geo_transform(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  int32_t srid = PG_GETARG_INT32(1);
  GSERIALIZED *result = geo_transform(gs, srid);
  PG_FREE_IF_COPY(gs, 0);
  PG_RETURN_GSERIALIZED_P(result);
}

PGDLLEXPORT Datum Geo_transform_pipeline(PG_FUNCTION_ARGS);
PG_FUNCTION_INFO_V1(Geo_transform_pipeline);
/**
 * @ingroup mobilitydb_geo_base_transf
 * @brief Return a geometry or a geography transformed to an SRID using a
 * pipeline
 * @sqlfn transformPipeline()
 * @altsqlfn geoTransformPipeline()
 */
Datum
Geo_transform_pipeline(PG_FUNCTION_ARGS)
{
  GSERIALIZED *gs = PG_GETARG_GSERIALIZED_P(0);
  text *pipelinetxt = PG_GETARG_TEXT_P(1);
  int32_t srid = PG_GETARG_INT32(2);
  bool is_forward = PG_GETARG_BOOL(3);
  char *pipelinestr = text_to_cstring(pipelinetxt);
  GSERIALIZED *result = geo_transform_pipeline(gs, pipelinestr, srid,
    is_forward);
  pfree(pipelinestr);
  PG_FREE_IF_COPY(gs, 0);
  PG_FREE_IF_COPY(pipelinetxt, 1);
  PG_RETURN_GSERIALIZED_P(result);
}

/*****************************************************************************/
