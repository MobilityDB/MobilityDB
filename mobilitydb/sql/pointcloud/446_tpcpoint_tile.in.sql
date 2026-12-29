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
 * @brief Tile functions for temporal pcpoint
 * @details All functions delegate to the temporal geometry point equivalents
 * by casting tpcpoint → tgeompoint for the spatial computation, so a
 * value keeps the interpolation it carries. Split functions
 * reconstruct the tpcpoint fragment by restricting the original tpcpoint to
 * the time extent of each returned tile.
 */

/******************************************************************************
 * Box functions
 ******************************************************************************/

CREATE FUNCTION spaceBoxes(tpcpoint, xsize float, ysize float, zsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS stbox[]
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceBoxes(
      $1::@extschema@.tgeompoint, $2, $3, $4, $5, $6, $7)
  $$;
CREATE FUNCTION spaceBoxes(tpcpoint, xsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS stbox[]
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceBoxes($1, $2, 0, 0, $3, $4, $5)
  $$;
CREATE FUNCTION spaceBoxes(tpcpoint, xsize float, ysize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS stbox[]
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceBoxes($1, $2, $3, 0, $4, $5, $6)
  $$;

CREATE FUNCTION timeBoxes(tpcpoint, duration interval,
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.timeBoxes(
      $1::@extschema@.tgeompoint, $2, $3, $4, $5, $6)
  $$;

CREATE FUNCTION spaceTimeBoxes(tpcpoint, xsize float, ysize float,
    zsize float, duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceTimeBoxes(
      $1::@extschema@.tgeompoint, $2, $3, $4, $5, $6, $7, $8, $9, $10)
  $$;
CREATE FUNCTION spaceTimeBoxes(tpcpoint, xsize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceTimeBoxes($1, $2, 0, 0, $3, $4, $5, $6, $7, $8)
  $$;
CREATE FUNCTION spaceTimeBoxes(tpcpoint, xsize float, ysize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS stbox[]
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceTimeBoxes($1, $2, $3, 0, $4, $5, $6, $7, $8, $9)
  $$;

/******************************************************************************
 * Split functions
 ******************************************************************************/

CREATE TYPE point_tpcpoint AS (
  point geometry,
  tpcpoint tpcpoint
);

CREATE FUNCTION spaceSplit(tpcpoint, xsize float, ysize float, zsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tpcpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT r.point, @extschema@.atTime($1, @extschema@.getTime(r.tpoint))
    FROM @extschema@.spaceSplit(
      $1::@extschema@.tgeompoint, $2, $3, $4, $5, $6, $7) AS r
  $$;
CREATE FUNCTION spaceSplit(tpcpoint, xsize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tpcpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceSplit($1, $2, 0, 0, $3, $4, $5)
  $$;
CREATE FUNCTION spaceSplit(tpcpoint, xsize float, ysize float,
    sorigin geometry DEFAULT 'Point(0 0 0)', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF point_tpcpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceSplit($1, $2, $3, 0, $4, $5, $6)
  $$;

CREATE TYPE point_time_tpcpoint AS (
  point geometry,
  time timestamptz,
  tpcpoint tpcpoint
);

CREATE FUNCTION spaceTimeSplit(tpcpoint, xsize float, ysize float,
    zsize float, duration interval, sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tpcpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT r.point, r.time, @extschema@.atTime($1, @extschema@.getTime(r.tpoint))
    FROM @extschema@.spaceTimeSplit(
      $1::@extschema@.tgeompoint, $2, $3, $4, $5, $6, $7, $8, $9, $10) AS r
  $$;
CREATE FUNCTION spaceTimeSplit(tpcpoint, xsize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tpcpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceTimeSplit($1, $2, 0, 0, $3, $4, $5, $6, $7, $8)
  $$;
CREATE FUNCTION spaceTimeSplit(tpcpoint, xsize float, ysize float, duration interval,
    sorigin geometry DEFAULT 'Point(0 0 0)',
    torigin timestamptz DEFAULT '-infinity', bitmatrix boolean DEFAULT TRUE,
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF point_time_tpcpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE AS $$
    SELECT @extschema@.spaceTimeSplit($1, $2, $3, 0, $4, $5, $6, $7, $8, $9)
  $$;

/*****************************************************************************/
