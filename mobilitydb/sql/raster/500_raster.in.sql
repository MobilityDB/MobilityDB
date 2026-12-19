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
 * @brief PostGIS raster and Raquet raster sampling along tgeompoint
 * trajectories
 * @details Sampling functions:
 * rasterValue(tgeompoint, raster, band integer DEFAULT 1,
 * exclude_nodata_value boolean DEFAULT true,
 * resample text DEFAULT 'nearest') → tfloat
 * rasterTileValueQuadbin(tgeompoint, bytea, ...) → tfloat
 *
 * Restriction functions (SQL-defined, compose the sampling operators):
 * atRasterValue(tgeompoint, raster, floatspan, band DEFAULT 1) → tgeompoint
 * minusRasterValue(tgeompoint, raster, floatspan, band DEFAULT 1) → tgeompoint
 *
 * Ever/always predicates (SQL-defined):
 * eRasterValue(tgeompoint, raster, floatspan, band DEFAULT 1) → boolean
 * aRasterValue(tgeompoint, raster, floatspan, band DEFAULT 1) → boolean
 *
 * rasterValue and the four functions above also take the path of a raster
 * file on the server in place of the raster, which GDAL reads.
 *
 * This file is compiled into the mobilitydb extension only when
 * MobilityDB is built with `-DQUADBIN=ON -DRASTER=ON`; the generated
 * `mobilitydb.control` then declares `requires = '...postgis_raster'`
 * so the extension stack is created in a single CASCADE:
 *
 * CREATE EXTENSION mobilitydb CASCADE;
 */

/******************************************************************************
 * raquet type: a GDAL-free, self-describing Web-Mercator raster tile
 * identified by a QUADBIN cell and carrying a row-major packed pixel array
 ******************************************************************************/

CREATE TYPE raquet;

CREATE FUNCTION raquet_in(cstring)
  RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_in'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION raquet_out(raquet)
  RETURNS cstring
  AS 'MODULE_PATHNAME', 'Raquet_out'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION raquet_recv(internal)
  RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_recv'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION raquet_send(raquet)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raquet_send'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE raquet (
  internallength = variable,
  input = raquet_in,
  output = raquet_out,
  receive = raquet_recv,
  send = raquet_send,
  storage = extended,
  alignment = double
);

-- GENERATED-REPRESENTATIONS-BEGIN raquet_base — tools/codegen/inherited/generate.py from templates/representations.sql.tmpl;
-- DO NOT EDIT BY HAND; edit the template + manifest.d/representation_families.yaml and re-run.
/******************************************************************************
 * Well-Known Binary representations
 *
 * The tile carries its pixels and its QUADBIN georeferencing in one value, so
 * these round-trip a tile through a portable byte string with no spatial
 * extension involved, as the sibling h3index cell does.
 ******************************************************************************/

CREATE FUNCTION raquetFromBinary(bytea)
  RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION raquetFromHexWKB(text)
  RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asBinary(raquet, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raquet_as_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asHexWKB(raquet, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Raquet_as_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- GENERATED-REPRESENTATIONS-END raquet_base

/******************************************************************************
 * raquet constructor
 ******************************************************************************/

CREATE FUNCTION raquet(pixels bytea, width integer, height integer,
    quadbin quadbin, pixtype text, nodata float DEFAULT NULL)
  RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_constructor'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a Raquet tile decoded from an in-memory raster file via GDAL
 * @param[in] rasterfile Raster file bytes in any GDAL-supported format
 * @param[in] quadbin CARTO QUADBIN cell, or NULL to derive it from the raster
 * geotransform and EPSG:3857 spatial reference
 */
CREATE FUNCTION raquetRead(
    rasterfile bytea,
    quadbin    quadbin DEFAULT NULL
) RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_read_bytes'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a Raquet tile read from a raster file on the server via GDAL
 * @param[in] path Path of a raster file on the server in any GDAL-supported
 * format
 * @param[in] quadbin CARTO QUADBIN cell, or NULL to derive it from the raster
 * geotransform and EPSG:3857 spatial reference
 */
CREATE FUNCTION raquetRead(
    path    text,
    quadbin quadbin DEFAULT NULL
) RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_read'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the tile of one band of a row of a Raquet file, as an engine
 * reading the Parquet file hands its rows over
 * @param[in] block QUADBIN cell of the row, the column block
 * @param[in] band Bytes of the band column of the row, or of the column of
 * the pixels in the interleaved layout
 * @param[in] metadata Metadata of the file, the JSON of the row of block 0
 * @param[in] bandnum Band of the bytes, from 1
 */
CREATE FUNCTION raquetFromRow(block bigint, band bytea, metadata text,
    bandnum integer DEFAULT 1)
  RETURNS raquet
  AS 'MODULE_PATHNAME', 'Raquet_from_row'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * rasterValue
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the values of a raster band read along a trajectory
 * @param[in] traj Trajectory
 * @param[in] rast Raster
 * @param[in] band Band number (1-based, default 1)
 * @param[in] exclude_nodata_value True to leave out the positions over a
 * nodata pixel (default true)
 * @param[in] resample Name of the read of a position, nearest or bilinear
 * (default nearest)
 */
CREATE OR REPLACE FUNCTION rasterValue(
    traj  tgeompoint,
    rast  raster,
    band  integer DEFAULT 1,
    exclude_nodata_value boolean DEFAULT true,
    resample text DEFAULT 'nearest'
) RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Raster_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the values of a band of a raster file on the server read
 * along a trajectory
 * @param[in] traj Trajectory
 * @param[in] path Path of a raster file on the server in any GDAL-supported
 * format
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION rasterValue(
    traj  tgeompoint,
    path  text,
    band  integer DEFAULT 1
) RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Raster_value_gdal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the values a trajectory reads from a raster series, each raster
 * read over the part of the trajectory within its validity period
 * @param[in] traj Trajectory
 * @param[in] rast Rasters of the series
 * @param[in] validtime Validity periods of the rasters, one per raster
 * @param[in] band Band number
 */
CREATE FUNCTION rasterValue(traj tgeompoint, rast raster[],
    validtime tstzspan[], band integer DEFAULT 1)
  RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Raster_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * rasterTileValueQuadbin
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the values of a Raquet raster chip read along a trajectory,
 * using a QUADBIN cell to determine the tile georeferencing
 * @param[in] traj Trajectory (SRID 4326)
 * @param[in] pixels Row-major pixel bytes
 * @param[in] width Tile width in pixels
 * @param[in] height Tile height in pixels
 * @param[in] quadbin CARTO QUADBIN cell identifier
 * @param[in] pixtype Pixel type: uint8, int8, uint16, int16, uint32, int32, uint64, int64, float16, float32, or float64
 * @param[in] nodata Nodata sentinel value
 * @param[in] has_nodata Enable nodata filtering
 */
CREATE OR REPLACE FUNCTION rasterTileValueQuadbin(
    traj       tgeompoint,
    pixels     bytea,
    width      integer,
    height     integer,
    quadbin    quadbin,
    pixtype    text,
    nodata     float,
    has_nodata boolean
) RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Raster_tile_value_quadbin'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * rasterTileValue
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Read a raquet raster tile along a trajectory
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tile
 */
CREATE FUNCTION rasterTileValue(
    traj tgeompoint,
    rast raquet
) RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Raster_tile_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Read an array of raquet raster tiles along a trajectory, keeping
 * the value of the tile of highest zoom where tiles overlap
 * @param[in] traj Trajectory
 * @param[in] rast Array of raquet tiles
 */
CREATE FUNCTION rasterTileValue(
    traj tgeompoint,
    rast raquet[]
) RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Raster_tile_value_array'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the values a trajectory reads from a series of Raquet tiles,
 * each tile read over the part of the trajectory within its validity period
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tiles of the series
 * @param[in] validtime Validity periods of the tiles, one per tile
 */
CREATE FUNCTION rasterTileValue(traj tgeompoint, rast raquet[],
    validtime tstzspan[])
  RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Raster_tile_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * atRasterValue
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the instants of a trajectory where the sampled raster pixel
 * value falls inside a float range
 * @param[in] traj Trajectory (SRID matching the raster)
 * @param[in] rast Raster
 * @param[in] vspan Float value range (inclusive bounds)
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION atRasterValue(traj tgeompoint, rast raster,
    vspan floatspan, band integer DEFAULT 1)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_at_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the instants of a trajectory where the value it reads from a
 * raster file on the server falls inside a float range
 * @param[in] traj Trajectory
 * @param[in] path Path of a raster file on the server in any GDAL-supported
 * format
 * @param[in] vspan Float value range (inclusive bounds)
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION atRasterValue(traj tgeompoint, path text,
    vspan floatspan, band integer DEFAULT 1)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_at_value_gdal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads from a
 * Raquet tile falls inside a float range
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION atRasterValue(traj tgeompoint, rast raquet, vspan floatspan)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_tile_at_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads from an
 * array of Raquet tiles falls inside a float range
 * @param[in] traj Trajectory
 * @param[in] rast Array of Raquet tiles
 * @param[in] vspan Float value range
 */
CREATE FUNCTION atRasterValue(traj tgeompoint, rast raquet[], vspan floatspan)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_tile_at_value_array'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads falls inside a
 * float range, read from a raster series
 * @param[in] traj Trajectory
 * @param[in] rast Rasters of the series
 * @param[in] validtime Validity periods of the rasters, one per raster
 * @param[in] vspan Float value range
 * @param[in] band Band number
 */
CREATE FUNCTION atRasterValue(traj tgeompoint, rast raster[],
    validtime tstzspan[], vspan floatspan, band integer DEFAULT 1)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_at_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads falls inside a
 * float range, read from a series of Raquet tiles
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tiles of the series
 * @param[in] validtime Validity periods of the tiles, one per tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION atRasterValue(traj tgeompoint, rast raquet[],
    validtime tstzspan[], vspan floatspan)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_tile_at_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * minusRasterValue
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the instants of a trajectory where the sampled raster pixel
 * value falls outside a float range
 * @param[in] traj Trajectory (SRID matching the raster)
 * @param[in] rast Raster
 * @param[in] vspan Float value range to exclude
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION minusRasterValue(traj tgeompoint, rast raster,
    vspan floatspan, band integer DEFAULT 1)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_minus_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the instants of a trajectory where the value it reads from a
 * raster file on the server falls outside a float range
 * @param[in] traj Trajectory
 * @param[in] path Path of a raster file on the server in any GDAL-supported
 * format
 * @param[in] vspan Float value range to exclude
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION minusRasterValue(traj tgeompoint, path text,
    vspan floatspan, band integer DEFAULT 1)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_minus_value_gdal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads from a
 * Raquet tile falls outside a float range
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION minusRasterValue(traj tgeompoint, rast raquet, vspan floatspan)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_tile_minus_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads from an
 * array of Raquet tiles falls outside a float range
 * @param[in] traj Trajectory
 * @param[in] rast Array of Raquet tiles
 * @param[in] vspan Float value range
 */
CREATE FUNCTION minusRasterValue(traj tgeompoint, rast raquet[],
    vspan floatspan)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_tile_minus_value_array'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads falls outside a
 * float range, read from a raster series
 * @param[in] traj Trajectory
 * @param[in] rast Rasters of the series
 * @param[in] validtime Validity periods of the rasters, one per raster
 * @param[in] vspan Float value range
 * @param[in] band Band number
 */
CREATE FUNCTION minusRasterValue(traj tgeompoint, rast raster[],
    validtime tstzspan[], vspan floatspan, band integer DEFAULT 1)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_minus_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the times of a trajectory where the value it reads falls outside a
 * float range, read from a series of Raquet tiles
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tiles of the series
 * @param[in] validtime Validity periods of the tiles, one per tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION minusRasterValue(traj tgeompoint, rast raquet[],
    validtime tstzspan[], vspan floatspan)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Raster_tile_minus_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * eRasterValue
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if the trajectory ever samples a raster pixel value
 * inside a float range
 * @param[in] traj Trajectory (SRID matching the raster)
 * @param[in] rast Raster
 * @param[in] vspan Float value range
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION eRasterValue(traj tgeompoint, rast raster,
    vspan floatspan, band integer DEFAULT 1)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Eraster_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if the trajectory ever reads a value inside a float range
 * from a raster file on the server
 * @param[in] traj Trajectory
 * @param[in] path Path of a raster file on the server in any GDAL-supported
 * format
 * @param[in] vspan Float value range
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION eRasterValue(traj tgeompoint, path text,
    vspan floatspan, band integer DEFAULT 1)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Eraster_value_gdal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if the trajectory ever reads a value inside a float range
 * from a Raquet tile
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION eRasterValue(traj tgeompoint, rast raquet, vspan floatspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Eraster_tile_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if the trajectory ever reads a value inside a float range
 * from an array of Raquet tiles
 * @param[in] traj Trajectory
 * @param[in] rast Array of Raquet tiles
 * @param[in] vspan Float value range
 */
CREATE FUNCTION eRasterValue(traj tgeompoint, rast raquet[], vspan floatspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Eraster_tile_value_array'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if a trajectory ever reads a value inside a float range from a raster series
 * @param[in] traj Trajectory
 * @param[in] rast Rasters of the series
 * @param[in] validtime Validity periods of the rasters, one per raster
 * @param[in] vspan Float value range
 * @param[in] band Band number
 */
CREATE FUNCTION eRasterValue(traj tgeompoint, rast raster[],
    validtime tstzspan[], vspan floatspan, band integer DEFAULT 1)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Eraster_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if a trajectory ever reads a value inside a float range from a series of Raquet tiles
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tiles of the series
 * @param[in] validtime Validity periods of the tiles, one per tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION eRasterValue(traj tgeompoint, rast raquet[],
    validtime tstzspan[], vspan floatspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Eraster_tile_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * aRasterValue
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if every in-raster-extent instant of the trajectory
 * samples a pixel value inside a float range
 * @param[in] traj Trajectory (SRID matching the raster)
 * @param[in] rast Raster
 * @param[in] vspan Float value range
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION aRasterValue(traj tgeompoint, rast raster,
    vspan floatspan, band integer DEFAULT 1) RETURNS boolean
  AS 'MODULE_PATHNAME', 'Araster_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if every value the trajectory reads from a raster file on
 * the server falls inside a float range
 * @param[in] traj Trajectory
 * @param[in] path Path of a raster file on the server in any GDAL-supported
 * format
 * @param[in] vspan Float value range
 * @param[in] band Band number (1-based, default 1)
 */
CREATE OR REPLACE FUNCTION aRasterValue(traj tgeompoint, path text,
    vspan floatspan, band integer DEFAULT 1) RETURNS boolean
  AS 'MODULE_PATHNAME', 'Araster_value_gdal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if every value the trajectory reads from a Raquet tile
 * falls inside a float range
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION aRasterValue(traj tgeompoint, rast raquet, vspan floatspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Araster_tile_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if every value the trajectory reads from an array of
 * Raquet tiles falls inside a float range
 * @param[in] traj Trajectory
 * @param[in] rast Array of Raquet tiles
 * @param[in] vspan Float value range
 */
CREATE FUNCTION aRasterValue(traj tgeompoint, rast raquet[], vspan floatspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Araster_tile_value_array'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if every value a trajectory reads falls inside a float range,
 * read from a raster series
 * @param[in] traj Trajectory
 * @param[in] rast Rasters of the series
 * @param[in] validtime Validity periods of the rasters, one per raster
 * @param[in] vspan Float value range
 * @param[in] band Band number
 */
CREATE FUNCTION aRasterValue(traj tgeompoint, rast raster[],
    validtime tstzspan[], vspan floatspan, band integer DEFAULT 1)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Araster_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if every value a trajectory reads falls inside a float range,
 * read from a series of Raquet tiles
 * @param[in] traj Trajectory
 * @param[in] rast Raquet tiles of the series
 * @param[in] validtime Validity periods of the tiles, one per tile
 * @param[in] vspan Float value range
 */
CREATE FUNCTION aRasterValue(traj tgeompoint, rast raquet[],
    validtime tstzspan[], vspan floatspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Araster_tile_value_series'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * numBands
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the number of bands of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION numBands(raster)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raster_num_bands'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Shape of a raster
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the width in pixels of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION width(raster)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raster_width'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the height in pixels of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION height(raster)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raster_height'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the spatial reference system identifier of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION SRID(raster)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raster_srid'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the X coordinate of the upper left corner of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION upperLeftX(raster)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_upper_left_x'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the Y coordinate of the upper left corner of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION upperLeftY(raster)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_upper_left_y'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the pixel width of a raster, that is, the X component of its
 * scale
 * @param[in] rast Raster
 */
CREATE FUNCTION scaleX(raster)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_scale_x'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the pixel height of a raster, that is, the Y component of its
 * scale
 * @param[in] rast Raster
 */
CREATE FUNCTION scaleY(raster)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_scale_y'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the X component of the skew of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION skewX(raster)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_skew_x'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the Y component of the skew of a raster
 * @param[in] rast Raster
 */
CREATE FUNCTION skewY(raster)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_skew_y'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Bands of a raster
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the name of the pixel data type of a raster band
 * @param[in] rast Raster
 * @param[in] band Number of the band, starting at 1
 */
CREATE FUNCTION bandPixelType(raster, integer DEFAULT 1)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Raster_band_pixel_type'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return whether a raster band states a nodata value
 * @param[in] rast Raster
 * @param[in] band Number of the band, starting at 1
 */
CREATE FUNCTION bandHasNoDataValue(raster, integer DEFAULT 1)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raster_band_has_nodata_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the nodata value of a raster band, or NULL when the band
 * states none
 * @param[in] rast Raster
 * @param[in] band Number of the band, starting at 1
 */
CREATE FUNCTION bandNoDataValue(raster, integer DEFAULT 1)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_band_nodata_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- GENERATED-REPRESENTATIONS-BEGIN raster_base — tools/codegen/inherited/generate.py from templates/representations.sql.tmpl;
-- DO NOT EDIT BY HAND; edit the template + manifest.d/representation_families.yaml and re-run.
/******************************************************************************
 * Well-Known Binary representations of a raster
 *
 * A raster round-trips through the Well-Known Binary PostGIS writes for it,
 * in the byte order asked for, so a binding reads and writes the rasters of a
 * PostGIS column with no PostgreSQL in between.
 ******************************************************************************/

CREATE FUNCTION rasterFromBinary(bytea)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION rasterFromHexWKB(text)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asBinary(raster, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raster_as_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asHexWKB(raster, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Raster_as_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- GENERATED-REPRESENTATIONS-END raster_base

/******************************************************************************
 * CoverageJSON
 *
 * A raster and a Raquet tile are written as a CoverageJSON grid coverage, and
 * the values a trajectory reads as a CoverageJSON trajectory coverage, the
 * encoding of OGC API - Coverages and OGC API - EDR.
 ******************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster as a CoverageJSON grid coverage
 * @param[in] rast Raster
 */
CREATE FUNCTION asCoverageJSON(rast raster)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Raster_as_coveragejson'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a Raquet tile as a CoverageJSON grid coverage
 * @param[in] rast Raquet tile
 */
CREATE FUNCTION asCoverageJSON(rast raquet)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Raquet_as_coveragejson'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the values a trajectory reads as a CoverageJSON trajectory
 * coverage
 * @param[in] temp Values read along the trajectory
 * @param[in] traj Trajectory
 */
CREATE FUNCTION asCoverageJSON(temp tfloat, traj tgeompoint)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Tfloat_as_coveragejson'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * The formats of GDAL
 *
 * A raster is written in a format of GDAL and read from the bytes of a file
 * in one, as PostGIS's ST_AsGDALRaster, ST_AsTIFF, ST_AsPNG, ST_AsJPEG and
 * ST_FromGDALRaster write and read it. A NULL SRID when writing is the
 * raster's own, an SRID of 0 when reading the one the file states.
 ******************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster written in a format of GDAL
 * @param[in] rast Raster
 * @param[in] format Short name of the GDAL driver, as GTiff, PNG or JPEG
 * @param[in] options Creation options of the driver, each KEY=VALUE
 * @param[in] srid Spatial reference system the file states
 */
CREATE FUNCTION asGDALRaster(rast raster, format text,
    options text[] DEFAULT NULL, srid integer DEFAULT NULL)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raster_as_gdal'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster written as a GeoTIFF
 * @param[in] rast Raster
 * @param[in] options Creation options of the GTiff driver, each KEY=VALUE
 * @param[in] srid Spatial reference system the file states
 */
CREATE FUNCTION asTIFF(rast raster, options text[] DEFAULT NULL,
    srid integer DEFAULT NULL)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raster_as_tiff'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster written as a PNG image
 * @param[in] rast Raster
 * @param[in] options Creation options of the PNG driver, each KEY=VALUE
 */
CREATE FUNCTION asPNG(rast raster, options text[] DEFAULT NULL)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raster_as_png'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster written as a JPEG image
 * @param[in] rast Raster
 * @param[in] options Creation options of the JPEG driver, each KEY=VALUE
 */
CREATE FUNCTION asJPEG(rast raster, options text[] DEFAULT NULL)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raster_as_jpeg'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster read from the bytes of a file in a format of GDAL
 * @param[in] gdaldata Bytes of the file
 * @param[in] srid Spatial reference system of the result, 0 for the one the
 * file states
 */
CREATE FUNCTION rasterFromGDALRaster(gdaldata bytea, srid integer DEFAULT 0)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_from_gdal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * A raster built from its pixels and its georeferencing
 ******************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the bytes of the pixels of a raster band, row by row,
 * little-endian beyond one byte
 * @param[in] rast Raster
 * @param[in] nband Number of the band, starting at 1
 */
CREATE FUNCTION pixels(rast raster, nband integer DEFAULT 1)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raster_band_pixels'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster of one band from the bytes of its pixels and its
 * georeferencing
 * @note Not STRICT: a nodata value left out states that the band carries none
 */
CREATE FUNCTION raster(pixels bytea, width integer, height integer,
    upperleftx float, upperlefty float, scalex float, scaley float,
    skewx float, skewy float, srid integer, pixeltype text,
    nodataval float DEFAULT NULL)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_make'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster with no band
 */
CREATE FUNCTION makeEmptyRaster(width integer, height integer,
    upperleftx float, upperlefty float, scalex float, scaley float,
    skewx float, skewy float, srid integer DEFAULT 0)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_make_empty'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster with a band added, each of its pixels holding a value
 * @note Not STRICT: a number left out adds the band after the last one, and a
 * nodata value left out states that the band carries none
 */
CREATE FUNCTION addBand(rast raster, index integer, pixeltype text,
    initialvalue float DEFAULT 0, nodataval float DEFAULT NULL)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_add_band'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster with a copy of the band of another raster added
 * @note Not STRICT: a number left out adds the band after the last one
 */
CREATE FUNCTION addBand(torast raster, fromrast raster,
    fromband integer DEFAULT 1, torastindex integer DEFAULT NULL)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_add_band_raster'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster whose band takes the values of an array over a block
 * of pixels
 * @note Not STRICT: the flags left out set every value
 */
CREATE FUNCTION setValues(rast raster, nband integer, x integer, y integer,
    newvalueset float[], noset boolean[] DEFAULT NULL,
    keepnodata boolean DEFAULT FALSE)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_set_values'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster whose band states the classes an expression maps its
 * values onto
 * @param[in] rast Raster
 * @param[in] nband Number of the band, starting at 1
 * @param[in] reclassexpr Reclassification expression
 * @param[in] pixeltype Name of the pixel type of the resulting band
 * @param[in] nodataval Nodata value of the resulting band, absent where the
 * band states none
 * @note Not STRICT: a nodata value left out states that the resulting band
 * carries none, which is a different answer from a band whose nodata value is
 * zero
 */
CREATE FUNCTION reclass(rast raster, nband integer, reclassexpr text,
    pixeltype text, nodataval float DEFAULT NULL)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_reclass'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster keeping the pixels of another that a geometry covers
 * @param[in] rast Raster
 * @param[in] geom Geometry, in the reference system of the raster
 * @param[in] crop True to reduce the result to the extent the two share
 * @param[in] touched True to keep every pixel the geometry touches
 */
CREATE FUNCTION clip(rast raster, geom geometry, crop boolean DEFAULT true,
    touched boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_clip'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster keeping the pixels of some bands of another that a
 * geometry covers
 * @param[in] rast Raster
 * @param[in] nband Numbers of the bands to keep, NULL for every band
 * @param[in] geom Geometry, in the reference system of the raster
 * @param[in] nodataval Nodata values of the bands of the result, one for every
 * band or one per band, NULL for the nodata value of each band
 * @param[in] crop True to reduce the result to the extent the two share
 * @param[in] touched True to keep every pixel the geometry touches
 * @note Not STRICT: a NULL array of bands keeps every band, and a NULL array
 * of nodata values keeps the nodata value of each band
 */
CREATE FUNCTION clip(rast raster, nband integer[], geom geometry,
    nodataval float[] DEFAULT NULL, crop boolean DEFAULT true,
    touched boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_clip_bands'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster stated in another spatial reference system
 * @param[in] rast Raster
 * @param[in] srid Target spatial reference system identifier
 * @param[in] algorithm Name of the resampling algorithm
 * @param[in] maxerr Error in input pixels the warp may commit
 * @param[in] scalex,scaley Pixel size of the result in the units of the target
 * system, 0 to let the warp derive it
 */
CREATE FUNCTION transform(rast raster, srid integer,
    algorithm text DEFAULT 'NearestNeighbour', maxerr float DEFAULT 0.125,
    scalex float DEFAULT 0, scaley float DEFAULT 0)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_transform'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster stated in another spatial reference system through a
 * coordinate operation
 * @param[in] rast Raster
 * @param[in] pipeline Coordinate operation, as a PROJ string, a WKT or an
 * authority code
 * @param[in] srid Spatial reference system identifier of the result
 * @param[in] is_forward True to apply the operation, false its inverse
 * @param[in] algorithm Name of the resampling algorithm
 * @param[in] maxerr Error in input pixels the warp may commit
 * @param[in] scalex,scaley Pixel size of the result in the units of the target
 * system, 0 to let the warp derive it
 */
CREATE FUNCTION transformPipeline(rast raster, pipeline text,
    srid integer DEFAULT 0, is_forward boolean DEFAULT true,
    algorithm text DEFAULT 'NearestNeighbour', maxerr float DEFAULT 0.125,
    scalex float DEFAULT 0, scaley float DEFAULT 0)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_transform_pipeline'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster stated on the grid of another raster
 * @param[in] rast Raster
 * @param[in] alignto Raster whose grid the result lies on
 * @param[in] algorithm Name of the resampling algorithm
 * @param[in] maxerr Error in input pixels the warp may commit
 */
CREATE FUNCTION transform(rast raster, alignto raster,
    algorithm text DEFAULT 'NearestNeighbour', maxerr float DEFAULT 0.125)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_transform_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return a raster resampled to another pixel size
 * @param[in] rast Raster
 * @param[in] scalex,scaley Pixel size in the units of the raster's reference
 * system
 * @param[in] algorithm Name of the resampling algorithm
 * @param[in] maxerr Error in input pixels the warp may commit
 */
CREATE FUNCTION rescale(rast raster, scalex float, scaley float,
    algorithm text DEFAULT 'NearestNeighbour', maxerr float DEFAULT 0.125)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_rescale'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return what the pixels of a raster band amount to
 * @param[in] rast Raster
 * @param[in] nband Number of the band, starting at 1
 * @param[in] exclude_nodata_value True to leave the pixels the band states as
 * nodata out of the statistics
 */
CREATE FUNCTION summaryStats(rast raster, nband integer DEFAULT 1,
    exclude_nodata_value boolean DEFAULT true)
  RETURNS summarystats
  AS 'MODULE_PATHNAME', 'Raster_summary_stats'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the number of pixels of raster band statistics
 * @param[in] stats Statistics, as summaryStats answers them
 */
CREATE FUNCTION summarystatsCount(stats summarystats)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Summarystats_count'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the sum of raster band statistics
 * @param[in] stats Statistics, as summaryStats answers them
 */
CREATE FUNCTION summarystatsSum(stats summarystats)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Summarystats_sum'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the mean of raster band statistics
 * @param[in] stats Statistics, as summaryStats answers them
 */
CREATE FUNCTION summarystatsMean(stats summarystats)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Summarystats_mean'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the standard deviation of raster band statistics
 * @param[in] stats Statistics, as summaryStats answers them
 */
CREATE FUNCTION summarystatsStddev(stats summarystats)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Summarystats_stddev'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the minimum of raster band statistics
 * @param[in] stats Statistics, as summaryStats answers them
 */
CREATE FUNCTION summarystatsMin(stats summarystats)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Summarystats_min'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the maximum of raster band statistics
 * @param[in] stats Statistics, as summaryStats answers them
 */
CREATE FUNCTION summarystatsMax(stats summarystats)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Summarystats_max'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the polygons of a raster band, one for each group of pixels
 * carrying the same value
 * @param[in] rast Raster
 * @param[in] band Number of the band, starting at 1
 * @param[in] exclude_nodata_value True to leave the pixels the band states as
 * nodata out
 */
CREATE FUNCTION dumpAsPolygons(rast raster, band integer DEFAULT 1,
    exclude_nodata_value boolean DEFAULT true)
  RETURNS SETOF geomval
  AS 'MODULE_PATHNAME', 'Raster_dump_as_polygons'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the pixels of a raster band as points, the upper-left corner
 * of each pixel with its value, its column and its row
 * @param[in] rast Raster
 * @param[in] band Number of the band, starting at 1
 * @param[in] exclude_nodata_value True to leave the pixels the band states as
 * nodata out
 */
CREATE FUNCTION pixelAsPoints(rast raster, band integer DEFAULT 1,
    exclude_nodata_value boolean DEFAULT true)
  RETURNS TABLE(geom geometry, val double precision, x integer, y integer)
  AS 'MODULE_PATHNAME', 'Raster_pixel_as_points'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the values of the bands of a raster, one array per band
 * @param[in] rast Raster
 * @param[in] nband Numbers of the bands, starting at 1, or NULL for every band
 * @param[in] exclude_nodata_value True to answer NULL for the pixels the band
 * states as nodata
 */
CREATE FUNCTION dumpValues(rast raster, nband integer[] DEFAULT NULL,
    exclude_nodata_value boolean DEFAULT true)
  RETURNS TABLE(nband integer, valarray double precision[])
  AS 'MODULE_PATHNAME', 'Raster_dump_values'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
/**
 * @ingroup mobilitydb_raster
 * @brief Return the values of a band of a raster as an array
 * @param[in] rast Raster
 * @param[in] nband Number of the band, starting at 1
 * @param[in] exclude_nodata_value True to answer NULL for the pixels the band
 * states as nodata
 */
CREATE FUNCTION dumpValues(rast raster, nband integer,
    exclude_nodata_value boolean DEFAULT true)
  RETURNS double precision[]
  AS 'MODULE_PATHNAME', 'Raster_dump_values_band'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Accessors for raquet tiles
 *****************************************************************************/

CREATE FUNCTION quadbin(raquet)
  RETURNS quadbin
  AS 'MODULE_PATHNAME', 'Raquet_quadbin'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION width(raquet)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raquet_width'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION height(raquet)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raquet_height'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bandPixelType(raquet)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Raquet_band_pixel_type'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bandHasNoDataValue(raquet)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raquet_band_has_nodata_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bandNoDataValue(raquet)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raquet_band_nodata_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pixels(raquet)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Raquet_pixels'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Comparison of raquet tiles
 *****************************************************************************/

CREATE FUNCTION eq(raquet, raquet)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raquet_eq'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ne(raquet, raquet)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raquet_ne'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION lt(raquet, raquet)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raquet_lt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION le(raquet, raquet)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raquet_le'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ge(raquet, raquet)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raquet_ge'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION gt(raquet, raquet)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raquet_gt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION cmp(raquet, raquet)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raquet_cmp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR = (
  LEFTARG = raquet, RIGHTARG = raquet,
  PROCEDURE = eq,
  COMMUTATOR = =, NEGATOR = <>,
  RESTRICT = eqsel, JOIN = eqjoinsel
);
CREATE OPERATOR <> (
  LEFTARG = raquet, RIGHTARG = raquet,
  PROCEDURE = ne,
  COMMUTATOR = <>, NEGATOR = =,
  RESTRICT = neqsel, JOIN = neqjoinsel
);
CREATE OPERATOR < (
  PROCEDURE = lt,
  LEFTARG = raquet, RIGHTARG = raquet,
  COMMUTATOR = >, NEGATOR = >=,
  RESTRICT = areasel, JOIN = areajoinsel
);
CREATE OPERATOR <= (
  PROCEDURE = le,
  LEFTARG = raquet, RIGHTARG = raquet,
  COMMUTATOR = >=, NEGATOR = >,
  RESTRICT = areasel, JOIN = areajoinsel
);
CREATE OPERATOR >= (
  PROCEDURE = ge,
  LEFTARG = raquet, RIGHTARG = raquet,
  COMMUTATOR = <=, NEGATOR = <,
  RESTRICT = areasel, JOIN = areajoinsel
);
CREATE OPERATOR > (
  PROCEDURE = gt,
  LEFTARG = raquet, RIGHTARG = raquet,
  COMMUTATOR = <, NEGATOR = <=,
  RESTRICT = areasel, JOIN = areajoinsel
);

CREATE OPERATOR CLASS raquet_btree_ops
  DEFAULT FOR TYPE raquet USING btree AS
  OPERATOR  1  < ,
  OPERATOR  2  <= ,
  OPERATOR  3  = ,
  OPERATOR  4  >= ,
  OPERATOR  5  > ,
  FUNCTION  1  cmp(raquet, raquet);

/*****************************************************************************/

CREATE FUNCTION hash(raquet)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raquet_hash'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION hashExtended(raquet, bigint)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Raquet_hash_extended'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR CLASS raquet_hash_ops
  DEFAULT FOR TYPE raquet USING hash AS
    OPERATOR    1   = ,
    FUNCTION    1   hash(raquet),
    FUNCTION    2   hashExtended(raquet, bigint);

/*****************************************************************************/

/******************************************************************************
 * Conversions of raquet tiles
 *****************************************************************************/

CREATE FUNCTION stbox(raquet)
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Raquet_to_stbox'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (raquet AS stbox) WITH FUNCTION stbox(raquet);

/******************************************************************************
 * Conversions of rasters
 *
 * PostGIS has no stbox, so this conversion adds the temporal layer's box to
 * the raster a user already holds.
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Convert a raster into a spatiotemporal box
 * @param[in] rast Raster
 */
CREATE FUNCTION stbox(raster)
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Raster_to_stbox'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (raster AS stbox) WITH FUNCTION stbox(raster);

/******************************************************************************
 * Terrain of rasters
 *
 * The slope, the terrain ruggedness index and the topographic position index
 * of PostGIS's ST_Slope, ST_TRI and ST_TPI, under their names without ST_ and
 * with their arguments and defaults, computed by MEOS from each pixel and its
 * eight neighbours.
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the slope of a raster band over the extent of another raster
 * @note Not STRICT: a custom extent left NULL is the extent of the raster
 */
CREATE FUNCTION slope(rast raster, nband integer, customextent raster,
    pixeltype text DEFAULT '32BF', units text DEFAULT 'DEGREES',
    scale float DEFAULT 1.0, interpolate_nodata boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_slope_extent'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the slope of a raster band, pixel by pixel
 */
CREATE FUNCTION slope(rast raster, nband integer DEFAULT 1,
    pixeltype text DEFAULT '32BF', units text DEFAULT 'DEGREES',
    scale float DEFAULT 1.0, interpolate_nodata boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_slope'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the terrain ruggedness index of a band over a custom extent
 * @note Not STRICT: a custom extent left NULL is the extent of the raster
 */
CREATE FUNCTION tri(rast raster, nband integer, customextent raster,
    pixeltype text DEFAULT '32BF', interpolate_nodata boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_tri_extent'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the terrain ruggedness index of a raster band, pixel by pixel
 */
CREATE FUNCTION tri(rast raster, nband integer DEFAULT 1,
    pixeltype text DEFAULT '32BF', interpolate_nodata boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_tri'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the topographic position index of a band over a custom extent
 * @note Not STRICT: a custom extent left NULL is the extent of the raster
 */
CREATE FUNCTION tpi(rast raster, nband integer, customextent raster,
    pixeltype text DEFAULT '32BF', interpolate_nodata boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_tpi_extent'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the topographic position index of a raster band
 */
CREATE FUNCTION tpi(rast raster, nband integer DEFAULT 1,
    pixeltype text DEFAULT '32BF', interpolate_nodata boolean DEFAULT false)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_tpi'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Statistics over a neighbourhood
 *
 * The focal statistics of PostGIS's ST_MapAlgebra with the callbacks
 * st_min4ma, st_max4ma, st_sum4ma, st_mean4ma, st_range4ma and st_stddev4ma,
 * under its name without ST_ and with its arguments and defaults, the
 * callback named by its statistic, computed by MEOS.
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return a statistic of the neighbourhood of each pixel of a band
 * @note Not STRICT: a pixel type and a custom extent left NULL are the pixel
 * type of the band and no custom extent
 */
CREATE FUNCTION mapAlgebra(rast raster, nband integer, stat text,
    pixeltype text DEFAULT NULL, extenttype text DEFAULT 'FIRST',
    customextent raster DEFAULT NULL, distancex integer DEFAULT 0,
    distancey integer DEFAULT 0)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_map_algebra'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/******************************************************************************
 * Value count of rasters
 *
 * The histogram of a band, in the six forms of PostGIS's ST_ValueCount and
 * ST_ValuePercent, under their names without ST_ and with their arguments and
 * defaults: the rows of every distinct value or of the values searched, and
 * the count or the share of one value. The forms reading a raster column of a
 * table stay PostGIS's, since they query the database.
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return the number of pixels of a raster band holding each value
 * @note Not STRICT: search values left NULL count every value
 */
CREATE FUNCTION valueCount(rast raster, nband integer DEFAULT 1,
    exclude_nodata_value boolean DEFAULT true,
    searchvalues float[] DEFAULT NULL, roundto float DEFAULT 0,
    OUT value float, OUT count integer)
  RETURNS SETOF record
  AS 'MODULE_PATHNAME', 'Raster_value_count'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION valueCount(rast raster, nband integer, searchvalues float[],
    roundto float DEFAULT 0, OUT value float, OUT count integer)
  RETURNS SETOF record
  AS 'MODULE_PATHNAME', 'Raster_value_count'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION valueCount(rast raster, searchvalues float[],
    roundto float DEFAULT 0, OUT value float, OUT count integer)
  RETURNS SETOF record
  AS 'MODULE_PATHNAME', 'Raster_value_count'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the number of pixels of a raster band holding a value
 */
CREATE FUNCTION valueCount(rast raster, nband integer,
    exclude_nodata_value boolean, searchvalue float, roundto float DEFAULT 0)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raster_value_count_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueCount(rast raster, nband integer, searchvalue float,
    roundto float DEFAULT 0)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raster_value_count_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueCount(rast raster, searchvalue float,
    roundto float DEFAULT 0)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Raster_value_count_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the share of the pixels of a raster band holding each value
 * @note Not STRICT: search values left NULL count every value
 */
CREATE FUNCTION valuePercent(rast raster, nband integer DEFAULT 1,
    exclude_nodata_value boolean DEFAULT true,
    searchvalues float[] DEFAULT NULL, roundto float DEFAULT 0,
    OUT value float, OUT percent float)
  RETURNS SETOF record
  AS 'MODULE_PATHNAME', 'Raster_value_percent'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION valuePercent(rast raster, nband integer, searchvalues float[],
    roundto float DEFAULT 0, OUT value float, OUT percent float)
  RETURNS SETOF record
  AS 'MODULE_PATHNAME', 'Raster_value_percent'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION valuePercent(rast raster, searchvalues float[],
    roundto float DEFAULT 0, OUT value float, OUT percent float)
  RETURNS SETOF record
  AS 'MODULE_PATHNAME', 'Raster_value_percent'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return the share of the pixels of a raster band holding a value
 */
CREATE FUNCTION valuePercent(rast raster, nband integer,
    exclude_nodata_value boolean, searchvalue float, roundto float DEFAULT 0)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_value_percent_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valuePercent(rast raster, nband integer, searchvalue float,
    roundto float DEFAULT 0)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_value_percent_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valuePercent(rast raster, searchvalue float,
    roundto float DEFAULT 0)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Raster_value_percent_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Alignment of rasters
 *
 * Whether rasters lie on the same grid, the test of PostGIS's
 * ST_SameAlignment and ST_NotSameAlignmentReason and of its aggregate, under
 * their names without ST_. The aggregate carries the Agg suffix, since its
 * name also denotes the function over two rasters, and keeps the bare name.
 *****************************************************************************/

/**
 * @ingroup mobilitydb_raster
 * @brief Return true if two rasters lie on the same grid
 */
CREATE FUNCTION sameAlignment(rast1 raster, rast2 raster)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raster_same_alignment'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/**
 * @ingroup mobilitydb_raster
 * @brief Return why two rasters do not lie on the same grid
 */
CREATE FUNCTION notSameAlignmentReason(rast1 raster, rast2 raster)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Raster_not_same_alignment_reason'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- The functions are not STRICT
CREATE FUNCTION sameAlignmentTransition(internal, raster)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_same_alignment_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION sameAlignmentCombine(internal, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_same_alignment_combinefn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION sameAlignmentSerialize(internal)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Rasteralignstate_serialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION sameAlignmentDeserialize(bytea, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Rasteralignstate_deserialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION sameAlignmentFinal(internal, raster)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Raster_same_alignment_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE sameAlignment(raster) (
  SFUNC = sameAlignmentTransition,
  STYPE = internal,
  COMBINEFUNC = sameAlignmentCombine,
  FINALFUNC = sameAlignmentFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = sameAlignmentSerialize,
  DESERIALFUNC = sameAlignmentDeserialize,
  PARALLEL = safe
);

/******************************************************************************
 * Union of rasters
 *
 * The union of the rasters of a group, the aggregate of PostGIS's ST_Union
 * over a raster, its band and its pixel operation, named as geoUnion names
 * the union of geometries, since union is a keyword of SQL.
 *****************************************************************************/

-- The functions are not STRICT
CREATE FUNCTION rasterUnionTransition(internal, raster)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_union_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION rasterUnionTransition(internal, raster, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_union_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION rasterUnionTransition(internal, raster, text)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_union_uniontype_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION rasterUnionTransition(internal, raster, integer, text)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_union_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION rasterUnionCombine(internal, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_union_combinefn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION rasterUnionSerialize(internal)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Rasterunionstate_serialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterUnionDeserialize(bytea, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Rasterunionstate_deserialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterUnionFinal(internal, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE rasterUnion(raster) (
  SFUNC = rasterUnionTransition,
  STYPE = internal,
  COMBINEFUNC = rasterUnionCombine,
  FINALFUNC = rasterUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = rasterUnionSerialize,
  DESERIALFUNC = rasterUnionDeserialize,
  PARALLEL = safe
);
CREATE FUNCTION rasterUnionFinal(internal, raster, integer)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE rasterUnion(raster, integer) (
  SFUNC = rasterUnionTransition,
  STYPE = internal,
  COMBINEFUNC = rasterUnionCombine,
  FINALFUNC = rasterUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = rasterUnionSerialize,
  DESERIALFUNC = rasterUnionDeserialize,
  PARALLEL = safe
);
CREATE FUNCTION rasterUnionFinal(internal, raster, text)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE rasterUnion(raster, text) (
  SFUNC = rasterUnionTransition,
  STYPE = internal,
  COMBINEFUNC = rasterUnionCombine,
  FINALFUNC = rasterUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = rasterUnionSerialize,
  DESERIALFUNC = rasterUnionDeserialize,
  PARALLEL = safe
);
CREATE FUNCTION rasterUnionFinal(internal, raster, integer, text)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Raster_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE rasterUnion(raster, integer, text) (
  SFUNC = rasterUnionTransition,
  STYPE = internal,
  COMBINEFUNC = rasterUnionCombine,
  FINALFUNC = rasterUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = rasterUnionSerialize,
  DESERIALFUNC = rasterUnionDeserialize,
  PARALLEL = safe
);

/******************************************************************************
 * Summary statistics of many rasters
 *
 * What the pixels of a band amount to over the rasters of a group, the
 * aggregate of PostGIS's ST_SummaryStatsAgg over a raster, its band and
 * whether nodata is excluded, under its name without ST_. Every pixel is
 * read, as for summaryStats, so the forms take no sample percentage.
 *****************************************************************************/

-- The functions are not STRICT
CREATE FUNCTION summaryStatsAggTransition(internal, raster, integer,
    boolean)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_summary_stats_band_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION summaryStatsAggTransition(internal, raster, boolean)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_summary_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION summaryStatsAggCombine(internal, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Raster_summary_stats_combinefn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION summaryStatsAggSerialize(internal)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Rasterstatsstate_serialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION summaryStatsAggDeserialize(bytea, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Rasterstatsstate_deserialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION summaryStatsAggFinal(internal, raster, integer, boolean)
  RETURNS summarystats
  AS 'MODULE_PATHNAME', 'Raster_summary_stats_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE summaryStatsAgg(raster, integer, boolean) (
  SFUNC = summaryStatsAggTransition,
  STYPE = internal,
  COMBINEFUNC = summaryStatsAggCombine,
  FINALFUNC = summaryStatsAggFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = summaryStatsAggSerialize,
  DESERIALFUNC = summaryStatsAggDeserialize,
  PARALLEL = safe
);
CREATE FUNCTION summaryStatsAggFinal(internal, raster, boolean)
  RETURNS summarystats
  AS 'MODULE_PATHNAME', 'Raster_summary_stats_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE summaryStatsAgg(raster, boolean) (
  SFUNC = summaryStatsAggTransition,
  STYPE = internal,
  COMBINEFUNC = summaryStatsAggCombine,
  FINALFUNC = summaryStatsAggFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = summaryStatsAggSerialize,
  DESERIALFUNC = summaryStatsAggDeserialize,
  PARALLEL = safe
);

/******************************************************************************
 * Arithmetic of rasters
 *
 * A raster takes the arithmetic operators of a temporal number, computed
 * pixel by pixel into 64-bit float bands, so a derived raster such as
 * (nir - red) / (nir + red) is written as the expression it is. PostGIS
 * raster defines none of these operators.
 *****************************************************************************/

CREATE FUNCTION rasterAdd(float, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Add_float_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterAdd(raster, float)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Add_raster_float'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterAdd(raster, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Add_raster_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR + (
  PROCEDURE = rasterAdd,
  LEFTARG = float, RIGHTARG = raster,
  COMMUTATOR = +
);
CREATE OPERATOR + (
  PROCEDURE = rasterAdd,
  LEFTARG = raster, RIGHTARG = float,
  COMMUTATOR = +
);
CREATE OPERATOR + (
  PROCEDURE = rasterAdd,
  LEFTARG = raster, RIGHTARG = raster,
  COMMUTATOR = +
);

CREATE FUNCTION rasterSub(float, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Sub_float_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterSub(raster, float)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Sub_raster_float'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterSub(raster, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Sub_raster_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR - (
  PROCEDURE = rasterSub,
  LEFTARG = float, RIGHTARG = raster
);
CREATE OPERATOR - (
  PROCEDURE = rasterSub,
  LEFTARG = raster, RIGHTARG = float
);
CREATE OPERATOR - (
  PROCEDURE = rasterSub,
  LEFTARG = raster, RIGHTARG = raster
);

CREATE FUNCTION rasterMul(float, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Mul_float_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterMul(raster, float)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Mul_raster_float'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterMul(raster, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Mul_raster_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR * (
  PROCEDURE = rasterMul,
  LEFTARG = float, RIGHTARG = raster,
  COMMUTATOR = *
);
CREATE OPERATOR * (
  PROCEDURE = rasterMul,
  LEFTARG = raster, RIGHTARG = float,
  COMMUTATOR = *
);
CREATE OPERATOR * (
  PROCEDURE = rasterMul,
  LEFTARG = raster, RIGHTARG = raster,
  COMMUTATOR = *
);

CREATE FUNCTION rasterDiv(float, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Div_float_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterDiv(raster, float)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Div_raster_float'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION rasterDiv(raster, raster)
  RETURNS raster
  AS 'MODULE_PATHNAME', 'Div_raster_raster'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR / (
  PROCEDURE = rasterDiv,
  LEFTARG = float, RIGHTARG = raster
);
CREATE OPERATOR / (
  PROCEDURE = rasterDiv,
  LEFTARG = raster, RIGHTARG = float
);
CREATE OPERATOR / (
  PROCEDURE = rasterDiv,
  LEFTARG = raster, RIGHTARG = raster
);

/*****************************************************************************/
