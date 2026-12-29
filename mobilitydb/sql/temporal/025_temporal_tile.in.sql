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
 * @brief Bin and tile functions for temporal types
 * @note The time bin function are inspired from TimescaleDB
 * https://docs.timescale.com/api/latest/hyperfunctions/time_bucket/
 */

/*****************************************************************************
 * Bins
 *****************************************************************************/

CREATE FUNCTION bins(intspan, vsize integer, vorigin integer DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS intspan[]
  AS 'MODULE_PATHNAME', 'Span_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bins(bigintspan, vsize bigint, vorigin bigint DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS bigintspan[]
  AS 'MODULE_PATHNAME', 'Span_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bins(floatspan, vsize float, vorigin float DEFAULT 0.0,
    borderInc boolean DEFAULT TRUE)
  RETURNS floatspan[]
  AS 'MODULE_PATHNAME', 'Span_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION bins(datespan, duration interval,
    torigin date DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE)
  RETURNS datespan[]
  AS 'MODULE_PATHNAME', 'Span_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bins(tstzspan, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Span_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE FUNCTION bins(intspanset, vsize integer, vorigin integer DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS intspan[]
  AS 'MODULE_PATHNAME', 'Spanset_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bins(bigintspanset, vsize bigint, vorigin bigint DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS bigintspan[]
  AS 'MODULE_PATHNAME', 'Spanset_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bins(floatspanset, vsize float, vorigin float DEFAULT 0.0,
    borderInc boolean DEFAULT TRUE)
  RETURNS floatspan[]
  AS 'MODULE_PATHNAME', 'Spanset_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION bins(datespanset, duration interval,
    torigin date DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE)
  RETURNS datespan[]
  AS 'MODULE_PATHNAME', 'Spanset_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bins(tstzspanset, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Spanset_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE FUNCTION getBin("value" integer, vsize integer, vorigin integer DEFAULT 0)
  RETURNS intspan
  AS 'MODULE_PATHNAME', 'Value_bin'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getBin("value" bigint, vsize bigint, vorigin bigint DEFAULT 0)
  RETURNS bigintspan
  AS 'MODULE_PATHNAME', 'Value_bin'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getBin("value" float, vsize float, vorigin float DEFAULT 0.0)
  RETURNS floatspan
  AS 'MODULE_PATHNAME', 'Value_bin'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getBin(date, duration interval, torigin date DEFAULT '-infinity')
  RETURNS datespan
  AS 'MODULE_PATHNAME', 'Date_bin'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getBin(timestamptz, duration interval, torigin timestamptz DEFAULT '-infinity',
    zone text DEFAULT 'UTC')
  RETURNS tstzspan
  AS 'MODULE_PATHNAME', 'Timestamptz_bin'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE FUNCTION timeBins(tbool, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Temporal_time_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeBins(tint, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Temporal_time_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeBins(tbigint, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Temporal_time_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeBins(tfloat, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Temporal_time_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeBins(ttext, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Temporal_time_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION valueBins(tint, vsize integer, vorigin integer DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS intspan[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueBins(tbigint, vsize bigint, vorigin bigint DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS bigintspan[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueBins(tfloat, vsize float, vorigin float DEFAULT 0.0,
    borderInc boolean DEFAULT TRUE)
  RETURNS floatspan[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_bins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************
 * Multidimensional tiling
 *****************************************************************************/

CREATE TYPE index_tbox AS (
  index integer,
  tile tbox
);

CREATE FUNCTION valueTiles(tbox, vsize bigint, vorigin bigint DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_tbox
  AS 'MODULE_PATHNAME', 'Tbox_value_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTiles(tbox, vsize integer, vorigin integer DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_tbox
  AS 'MODULE_PATHNAME', 'Tbox_value_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTiles(tbox, vsize float, vorigin float DEFAULT 0.0,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF index_tbox
  AS 'MODULE_PATHNAME', 'Tbox_value_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION timeTiles(tbox, duration interval,
  torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF index_tbox
  AS 'MODULE_PATHNAME', 'Tbox_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION valueTimeTiles(tbox, vsize bigint, duration interval,
  vorigin bigint DEFAULT 0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF index_tbox
  AS 'MODULE_PATHNAME', 'Tbox_value_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTimeTiles(tbox, vsize integer, duration interval,
  vorigin integer DEFAULT 0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF index_tbox
  AS 'MODULE_PATHNAME', 'Tbox_value_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTimeTiles(tbox, vsize float, duration interval,
  vorigin float DEFAULT 0.0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF index_tbox
  AS 'MODULE_PATHNAME', 'Tbox_value_time_tiles'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE FUNCTION getValueTile(v float, vsize float, vorigin float DEFAULT 0.0)
  RETURNS tbox
  AS 'MODULE_PATHNAME', 'Tbox_get_value_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getTBoxTimeTile(t timestamptz, duration interval,
  torigin timestamptz DEFAULT '-infinity', zone text DEFAULT 'UTC')
  RETURNS tbox
  AS 'MODULE_PATHNAME', 'Tbox_get_time_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getValueTimeTile(v float, t timestamptz, vsize float,
  duration interval, vorigin float DEFAULT 0.0,
  torigin timestamptz DEFAULT '-infinity', zone text DEFAULT 'UTC')
  RETURNS tbox
  AS 'MODULE_PATHNAME', 'Tbox_get_value_time_tile'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************
 * Boxes
 *****************************************************************************/

CREATE FUNCTION valueBoxes(tint, vsize integer, vorigin integer DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueBoxes(tbigint, vsize bigint, vorigin bigint DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueBoxes(tfloat, vsize float, vorigin float DEFAULT 0.0,
    borderInc boolean DEFAULT TRUE)
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION timeBoxes(tint, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeBoxes(tbigint, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeBoxes(tfloat, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION valueTimeBoxes(tint, vsize integer, duration interval,
    vorigin integer DEFAULT 0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTimeBoxes(tbigint, vsize bigint, duration interval,
    vorigin bigint DEFAULT 0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTimeBoxes(tfloat, vsize float, duration interval,
    vorigin float DEFAULT 0.0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS tbox[]
  AS 'MODULE_PATHNAME', 'Tnumber_value_time_boxes'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************
 * Splitting
 *****************************************************************************/

CREATE TYPE number_tint AS (
  number integer,
  tnumber tint
);
CREATE TYPE number_tbigint AS (
  number bigint,
  tnumber tbigint
);
CREATE TYPE number_tfloat AS (
  number float,
  tnumber tfloat
);

CREATE FUNCTION valueSplit(tint, vsize integer, vorigin integer DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF number_tint
  AS 'MODULE_PATHNAME', 'Tnumber_value_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueSplit(tbigint, vsize bigint, vorigin bigint DEFAULT 0,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF number_tbigint
  AS 'MODULE_PATHNAME', 'Tnumber_value_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueSplit(tfloat, vsize float, vorigin float DEFAULT 0.0,
    borderInc boolean DEFAULT TRUE)
  RETURNS SETOF number_tfloat
  AS 'MODULE_PATHNAME', 'Tnumber_value_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE TYPE time_tbool AS (
  time timestamptz,
  temp tbool
);
CREATE TYPE time_tint AS (
  time timestamptz,
  temp tint
);
CREATE TYPE time_tbigint AS (
  time timestamptz,
  temp tbigint
);
CREATE TYPE time_tfloat AS (
  time timestamptz,
  temp tfloat
);
CREATE TYPE time_ttext AS (
  time timestamptz,
  temp ttext
);

CREATE FUNCTION timeSplit(tbool, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF time_tbool
  AS 'MODULE_PATHNAME', 'Temporal_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeSplit(tint, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF time_tint
  AS 'MODULE_PATHNAME', 'Temporal_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeSplit(tbigint, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF time_tbigint
  AS 'MODULE_PATHNAME', 'Temporal_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeSplit(tfloat, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF time_tfloat
  AS 'MODULE_PATHNAME', 'Temporal_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION timeSplit(ttext, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF time_ttext
  AS 'MODULE_PATHNAME', 'Temporal_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/

CREATE TYPE number_time_tint AS (
  number integer,
  time timestamptz,
  tnumber tint
);
CREATE TYPE number_time_tbigint AS (
  number bigint,
  time timestamptz,
  tnumber tbigint
);
CREATE TYPE number_time_tfloat AS (
  number float,
  time timestamptz,
  tnumber tfloat
);

CREATE FUNCTION valueTimeSplit(tint, vsize integer, duration interval,
    vorigin integer DEFAULT 0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF number_time_tint
  AS 'MODULE_PATHNAME', 'Tnumber_value_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTimeSplit(tbigint, vsize bigint, duration interval,
    vorigin bigint DEFAULT 0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF number_time_tbigint
  AS 'MODULE_PATHNAME', 'Tnumber_value_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueTimeSplit(tfloat, vsize float, duration interval,
    vorigin float DEFAULT 0.0, torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS SETOF number_time_tfloat
  AS 'MODULE_PATHNAME', 'Tnumber_value_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/


