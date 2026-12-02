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
 * @brief Names of MobilityDB 1.3 for the spatiotemporal types, deprecated in 1.4
 * @details Each function and aggregate below keeps a name or a signature of
 * MobilityDB 1.3 that version 1.4 renames or re-signs, so that queries and
 * restored dumps written for 1.3 keep working during version 1.4. Each calls
 * its 1.4 replacement, which its comment names. The file is removed in
 * MobilityDB 1.5.
 */

/*****************************************************************************/

CREATE FUNCTION atValues(tgeompoint, geometry)
  RETURNS tgeompoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(tgeompoint, geometry) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(tgeompoint, geometry)';

CREATE FUNCTION atValues(tgeogpoint, geography)
  RETURNS tgeogpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(tgeogpoint, geography) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(tgeogpoint, geography)';

CREATE FUNCTION atValues(tgeometry, geometry)
  RETURNS tgeometry
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(tgeometry, geometry) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(tgeometry, geometry)';

CREATE FUNCTION atValues(tgeography, geography)
  RETURNS tgeography
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(tgeography, geography) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(tgeography, geography)';

CREATE FUNCTION minusValues(tgeompoint, geometry)
  RETURNS tgeompoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(tgeompoint, geometry) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(tgeompoint, geometry)';

CREATE FUNCTION minusValues(tgeogpoint, geography)
  RETURNS tgeogpoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(tgeogpoint, geography) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(tgeogpoint, geography)';

CREATE FUNCTION minusValues(tgeometry, geometry)
  RETURNS tgeometry
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(tgeometry, geometry) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(tgeometry, geometry)';

CREATE FUNCTION minusValues(tgeography, geography)
  RETURNS tgeography
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(tgeography, geography) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(tgeography, geography)';

CREATE FUNCTION valueSet(tgeompoint)
  RETURNS geomset
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.getValues($1) $$;
COMMENT ON FUNCTION valueSet(tgeompoint) IS
  'Deprecated, removed in MobilityDB 1.5: use getValues(tgeompoint)';

CREATE FUNCTION valueSet(tgeogpoint)
  RETURNS geogset
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.getValues($1) $$;
COMMENT ON FUNCTION valueSet(tgeogpoint) IS
  'Deprecated, removed in MobilityDB 1.5: use getValues(tgeogpoint)';

CREATE FUNCTION valueSet(tgeometry)
  RETURNS geomset
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.getValues($1) $$;
COMMENT ON FUNCTION valueSet(tgeometry) IS
  'Deprecated, removed in MobilityDB 1.5: use getValues(tgeometry)';

CREATE FUNCTION valueSet(tgeography)
  RETURNS geogset
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.getValues($1) $$;
COMMENT ON FUNCTION valueSet(tgeography) IS
  'Deprecated, removed in MobilityDB 1.5: use getValues(tgeography)';

CREATE FUNCTION transform_gk(geometry)
  RETURNS geometry
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.transformGK($1) $$;
COMMENT ON FUNCTION transform_gk(geometry) IS
  'Deprecated, removed in MobilityDB 1.5: use transformGK(geometry)';

CREATE FUNCTION transform_gk(tgeompoint)
  RETURNS tgeompoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.transformGK($1) $$;
COMMENT ON FUNCTION transform_gk(tgeompoint) IS
  'Deprecated, removed in MobilityDB 1.5: use transformGK(tgeompoint)';

CREATE FUNCTION create_trip(record[], timestamptz, boolean, text)
  RETURNS tgeompoint
  AS 'MODULE_PATHNAME', 'Create_trip'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
COMMENT ON FUNCTION create_trip(record[], timestamptz, boolean, text) IS
  'Deprecated, removed in MobilityDB 1.5: use createTrip(record[], timestamptz, boolean, text)';

CREATE FUNCTION atGeometry(tgeompoint, geometry, floatspan)
  RETURNS tgeompoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atElevation(@extschema@.atGeometry($1, $2), $3) $$;
COMMENT ON FUNCTION atGeometry(tgeompoint, geometry, floatspan) IS
  'Deprecated, removed in MobilityDB 1.5: use atElevation(atGeometry(tgeompoint, geometry), floatspan)';

CREATE FUNCTION minusGeometry(tgeompoint, geometry, floatspan)
  RETURNS tgeompoint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.merge(@extschema@.minusGeometry($1, $2),
    @extschema@.minusElevation(@extschema@.atGeometry($1, $2), $3)) $$;
COMMENT ON FUNCTION minusGeometry(tgeompoint, geometry, floatspan) IS
  'Deprecated, removed in MobilityDB 1.5: use merge(minusGeometry(t, g), minusElevation(atGeometry(t, g), floatspan))';

CREATE FUNCTION tContains(geometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tContains($1, $2)
    ELSE @extschema@.atValue(@extschema@.tContains($1, $2), $3) END $$;
COMMENT ON FUNCTION tContains(geometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tContains(geometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tContains(geometry, tgeompoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tContains($1, $2)
    ELSE @extschema@.atValue(@extschema@.tContains($1, $2), $3) END $$;
COMMENT ON FUNCTION tContains(geometry, tgeompoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tContains(geometry, tgeompoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tContains(tgeometry, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tContains($1, $2)
    ELSE @extschema@.atValue(@extschema@.tContains($1, $2), $3) END $$;
COMMENT ON FUNCTION tContains(tgeometry, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tContains(tgeometry, geometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tContains(tgeometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tContains($1, $2)
    ELSE @extschema@.atValue(@extschema@.tContains($1, $2), $3) END $$;
COMMENT ON FUNCTION tContains(tgeometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tContains(tgeometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tCovers(geometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tCovers($1, $2)
    ELSE @extschema@.atValue(@extschema@.tCovers($1, $2), $3) END $$;
COMMENT ON FUNCTION tCovers(geometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tCovers(geometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tCovers(tgeometry, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tCovers($1, $2)
    ELSE @extschema@.atValue(@extschema@.tCovers($1, $2), $3) END $$;
COMMENT ON FUNCTION tCovers(tgeometry, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tCovers(tgeometry, geometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tCovers(tgeometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tCovers($1, $2)
    ELSE @extschema@.atValue(@extschema@.tCovers($1, $2), $3) END $$;
COMMENT ON FUNCTION tCovers(tgeometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tCovers(tgeometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(geometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(geometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(geometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(geometry, tgeompoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(geometry, tgeompoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(geometry, tgeompoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(tgeogpoint, tgeogpoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(tgeogpoint, tgeogpoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(tgeogpoint, tgeogpoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(tgeography, tgeography, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(tgeography, tgeography, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(tgeography, tgeography), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(tgeometry, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(tgeometry, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(tgeometry, geometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(tgeometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(tgeometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(tgeometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(tgeompoint, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(tgeompoint, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(tgeompoint, geometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDisjoint(tgeompoint, tgeompoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tDisjoint($1, $2)
    ELSE @extschema@.atValue(@extschema@.tDisjoint($1, $2), $3) END $$;
COMMENT ON FUNCTION tDisjoint(tgeompoint, tgeompoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDisjoint(tgeompoint, tgeompoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDwithin(geometry, tgeometry, float, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $4 IS NULL THEN @extschema@.tDwithin($1, $2, $3)
    ELSE @extschema@.atValue(@extschema@.tDwithin($1, $2, $3), $4) END $$;
COMMENT ON FUNCTION tDwithin(geometry, tgeometry, float, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDwithin(geometry, tgeometry, float), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDwithin(geometry, tgeompoint, float, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $4 IS NULL THEN @extschema@.tDwithin($1, $2, $3)
    ELSE @extschema@.atValue(@extschema@.tDwithin($1, $2, $3), $4) END $$;
COMMENT ON FUNCTION tDwithin(geometry, tgeompoint, float, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDwithin(geometry, tgeompoint, float), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDwithin(tgeometry, geometry, float, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $4 IS NULL THEN @extschema@.tDwithin($1, $2, $3)
    ELSE @extschema@.atValue(@extschema@.tDwithin($1, $2, $3), $4) END $$;
COMMENT ON FUNCTION tDwithin(tgeometry, geometry, float, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDwithin(tgeometry, geometry, float), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDwithin(tgeometry, tgeometry, float, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $4 IS NULL THEN @extschema@.tDwithin($1, $2, $3)
    ELSE @extschema@.atValue(@extschema@.tDwithin($1, $2, $3), $4) END $$;
COMMENT ON FUNCTION tDwithin(tgeometry, tgeometry, float, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDwithin(tgeometry, tgeometry, float), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDwithin(tgeompoint, geometry, float, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $4 IS NULL THEN @extschema@.tDwithin($1, $2, $3)
    ELSE @extschema@.atValue(@extschema@.tDwithin($1, $2, $3), $4) END $$;
COMMENT ON FUNCTION tDwithin(tgeompoint, geometry, float, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDwithin(tgeompoint, geometry, float), restricted by atValue(..., atvalue)';

CREATE FUNCTION tDwithin(tgeompoint, tgeompoint, float, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $4 IS NULL THEN @extschema@.tDwithin($1, $2, $3)
    ELSE @extschema@.atValue(@extschema@.tDwithin($1, $2, $3), $4) END $$;
COMMENT ON FUNCTION tDwithin(tgeompoint, tgeompoint, float, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tDwithin(tgeompoint, tgeompoint, float), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(geometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(geometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(geometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(geometry, tgeompoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(geometry, tgeompoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(geometry, tgeompoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(tgeogpoint, tgeogpoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(tgeogpoint, tgeogpoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(tgeogpoint, tgeogpoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(tgeography, tgeography, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(tgeography, tgeography, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(tgeography, tgeography), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(tgeometry, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(tgeometry, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(tgeometry, geometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(tgeometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(tgeometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(tgeometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(tgeompoint, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(tgeompoint, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(tgeompoint, geometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tIntersects(tgeompoint, tgeompoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tIntersects($1, $2)
    ELSE @extschema@.atValue(@extschema@.tIntersects($1, $2), $3) END $$;
COMMENT ON FUNCTION tIntersects(tgeompoint, tgeompoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tIntersects(tgeompoint, tgeompoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tTouches(geometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tTouches($1, $2)
    ELSE @extschema@.atValue(@extschema@.tTouches($1, $2), $3) END $$;
COMMENT ON FUNCTION tTouches(geometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tTouches(geometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tTouches(geometry, tgeompoint, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tTouches($1, $2)
    ELSE @extschema@.atValue(@extschema@.tTouches($1, $2), $3) END $$;
COMMENT ON FUNCTION tTouches(geometry, tgeompoint, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tTouches(geometry, tgeompoint), restricted by atValue(..., atvalue)';

CREATE FUNCTION tTouches(tgeometry, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tTouches($1, $2)
    ELSE @extschema@.atValue(@extschema@.tTouches($1, $2), $3) END $$;
COMMENT ON FUNCTION tTouches(tgeometry, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tTouches(tgeometry, geometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tTouches(tgeometry, tgeometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tTouches($1, $2)
    ELSE @extschema@.atValue(@extschema@.tTouches($1, $2), $3) END $$;
COMMENT ON FUNCTION tTouches(tgeometry, tgeometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tTouches(tgeometry, tgeometry), restricted by atValue(..., atvalue)';

CREATE FUNCTION tTouches(tgeompoint, geometry, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT CASE WHEN $3 IS NULL THEN @extschema@.tTouches($1, $2)
    ELSE @extschema@.atValue(@extschema@.tTouches($1, $2), $3) END $$;
COMMENT ON FUNCTION tTouches(tgeompoint, geometry, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use tTouches(tgeompoint, geometry), restricted by atValue(..., atvalue)';

/*****************************************************************************/
