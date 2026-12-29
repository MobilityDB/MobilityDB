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
 * @brief Tile functions for temporal points
 */

/******************************************************************************
 * Multidimensional tiling
 ******************************************************************************/

CREATE TYPE index_stbox AS (
  index integer,
  tile stbox
);

CREATE FUNCTION spaceTiles(bounds stbox, xsize float, ysize float, zsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_stbox
  AS 'MODULE_PATHNAME', 'Stbox_space_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTiles(bounds stbox, xsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_stbox
  AS 'MODULE_PATHNAME', 'Stbox_space_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTiles(bounds stbox, xsize float, ysize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_stbox
  AS 'MODULE_PATHNAME', 'Stbox_space_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION timeTiles(bounds stbox, duration interval,
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'MODULE_PATHNAME', 'Stbox_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION spaceTimeTiles(bounds stbox, xsize float, ysize float, zsize float,
  duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'MODULE_PATHNAME', 'Stbox_space_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeTiles(bounds stbox, xsize float,
  duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'MODULE_PATHNAME', 'Stbox_space_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeTiles(bounds stbox, xsize float, ysize float,
  duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'MODULE_PATHNAME', 'Stbox_space_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Convenience overloads taking a tgeompoint directly: derive the bounding
 * stbox via the existing stbox(tgeompoint) cast and delegate to the
 * stbox-typed overloads above.
 ******************************************************************************/

CREATE FUNCTION spaceTiles(tgeompoint, xsize float, ysize float, zsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.spaceTiles(@extschema@.stbox($1), $2, $3, $4, $5, $6)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTiles(tgeompoint, xsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.spaceTiles(@extschema@.stbox($1), $2, 0, 0, $3, $4)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTiles(tgeompoint, xsize float, ysize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.spaceTiles(@extschema@.stbox($1), $2, $3, 0, $4, $5)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION timeTiles(tgeompoint, duration interval,
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.timeTiles(@extschema@.stbox($1), $2, $3, $4, $5)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeTiles(tgeogpoint, duration interval,
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.timeTiles(@extschema@.stbox($1), $2, $3, $4, $5)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION spaceTimeTiles(tgeompoint, xsize float, ysize float,
  zsize float, duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.spaceTimeTiles(@extschema@.stbox($1), $2, $3, $4, $5, $6, $7, $8, $9)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeTiles(tgeompoint, xsize float,
  duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.spaceTimeTiles(@extschema@.stbox($1), $2, 0, 0, $3, $4, $5, $6, $7)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeTiles(tgeompoint, xsize float, ysize float,
  duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
  torigin timestamptz DEFAULT '-infinity', borderInc boolean DEFAULT TRUE,
  zone text DEFAULT 'UTC')
  RETURNS SETOF index_stbox
  AS 'SELECT @extschema@.spaceTimeTiles(@extschema@.stbox($1), $2, $3, 0, $4, $5, $6, $7, $8)'
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************/

CREATE FUNCTION getSpaceTile(point geometry, xsize float, ysize float,
    zsize float, sorigin geometry DEFAULT 'Point(0 0 0)')
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Stbox_get_space_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getSpaceTile(point geometry, xsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)')
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Stbox_get_space_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getSpaceTile(point geometry, xsize float, ysize float,
    sorigin geometry DEFAULT 'Point(0 0 0)')
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Stbox_get_space_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getStboxTimeTile(t timestamptz, duration interval,
    torigin timestamptz DEFAULT '-infinity', zone text DEFAULT 'UTC')
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Stbox_get_time_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getSpaceTimeTile(point geometry, t timestamptz, xsize float,
    ysize float, zsize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', zone text DEFAULT 'UTC')
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Stbox_get_space_time_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getSpaceTimeTile(point geometry, t timestamptz, xsize float,
    duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', zone text DEFAULT 'UTC')
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Stbox_get_space_time_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getSpaceTimeTile(point geometry, t timestamptz, xsize float,
    ysize float, duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', zone text DEFAULT 'UTC')
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Stbox_get_space_time_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE FUNCTION spaceBoxes(tgeompoint, xsize float, ysize float, zsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS stbox[]
  AS 'MODULE_PATHNAME', 'Tgeo_space_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceBoxes(tgeompoint, xsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS stbox[]
  AS 'MODULE_PATHNAME', 'Tgeo_space_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceBoxes(tgeompoint, xsize float, ysize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS stbox[]
  AS 'MODULE_PATHNAME', 'Tgeo_space_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION timeBoxes(tgeompoint, duration interval,
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  AS 'MODULE_PATHNAME', 'Tgeo_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION spaceTimeBoxes(tgeompoint, xsize float, ysize float,
    zsize float, duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeBoxes(tgeompoint, xsize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeBoxes(tgeompoint, xsize float, ysize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE TYPE point_tpoint AS (
  point geometry,
  tpoint tgeompoint
);

CREATE FUNCTION spaceSplit(tgeompoint, xsize float, ysize float, zsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceSplit(tgeompoint, xsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceSplit(tgeompoint, xsize float, ysize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE point_tgeogpoint AS (
  point geography,
  tpoint tgeogpoint
);

CREATE FUNCTION spaceSplit(tgeogpoint, xsize float, ysize float, zsize float,
    sorigin geography DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tgeogpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceSplit(tgeogpoint, xsize float,
    sorigin geography DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tgeogpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceSplit(tgeogpoint, xsize float, ysize float,
    sorigin geography DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tgeogpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE point_time_tpoint AS (
  point geometry,
  time timestamptz,
  tpoint tgeompoint
);

CREATE FUNCTION spaceTimeSplit(tgeompoint, xsize float, ysize float,
    zsize float, duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeSplit(tgeompoint, xsize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeSplit(tgeompoint, xsize float, ysize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE point_time_tgeogpoint AS (
  point geography,
  time timestamptz,
  tpoint tgeogpoint
);

CREATE FUNCTION spaceTimeSplit(tgeogpoint, xsize float, ysize float,
    zsize float, duration interval, sorigin geography DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tgeogpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeSplit(tgeogpoint, xsize float, duration interval,
    sorigin geography DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tgeogpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spaceTimeSplit(tgeogpoint, xsize float, ysize float, duration interval,
    sorigin geography DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tgeogpoint
  AS 'MODULE_PATHNAME', 'Tgeo_space_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/
