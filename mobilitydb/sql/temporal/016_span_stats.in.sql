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
 * @brief Statistics of spans: the aggregate that builds them and the functions
 * that estimate from them the fraction of the spans an operator keeps
 */

/******************************************************************************
 * Aggregate functions
 ******************************************************************************/

CREATE FUNCTION statsCombine(internal, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Stats_combinefn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION statsSerialize(internal)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Statsstate_serialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION statsDeserialize(bytea, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Statsstate_deserialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- The functions are not strict
CREATE FUNCTION spanStatsTransition(internal, intspan)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, intspan, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, bigintspan)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, bigintspan, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, floatspan)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, floatspan, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, datespan)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, datespan, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, tstzspan)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION spanStatsTransition(internal, tstzspan, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Span_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION spanStatsFinal(internal)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Span_stats_finalfn'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE AGGREGATE spanStats(intspan) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(intspan, integer) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(bigintspan) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(bigintspan, integer) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(floatspan) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(floatspan, integer) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(datespan) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(datespan, integer) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(tstzspan) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE spanStats(tstzspan, integer) (
  SFUNC = spanStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = spanStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);

/******************************************************************************
 * Accessor and selectivity functions
 ******************************************************************************/

CREATE FUNCTION intspanStatsBounds(bytea)
  RETURNS intspan[]
  AS 'MODULE_PATHNAME', 'Span_stats_bounds'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION bigintspanStatsBounds(bytea)
  RETURNS bigintspan[]
  AS 'MODULE_PATHNAME', 'Span_stats_bounds'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION floatspanStatsBounds(bytea)
  RETURNS floatspan[]
  AS 'MODULE_PATHNAME', 'Span_stats_bounds'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION datespanStatsBounds(bytea)
  RETURNS datespan[]
  AS 'MODULE_PATHNAME', 'Span_stats_bounds'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tstzspanStatsBounds(bytea)
  RETURNS tstzspan[]
  AS 'MODULE_PATHNAME', 'Span_stats_bounds'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spanStatsLengths(bytea)
  RETURNS float[]
  AS 'MODULE_PATHNAME', 'Span_stats_lengths'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION spanStatsSel(bytea, text, intspan)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Span_stats_sel'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spanStatsSel(bytea, text, bigintspan)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Span_stats_sel'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spanStatsSel(bytea, text, floatspan)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Span_stats_sel'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spanStatsSel(bytea, text, datespan)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Span_stats_sel'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION spanStatsSel(bytea, text, tstzspan)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Span_stats_sel'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION spanStatsJoinsel(bytea, text, bytea)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Span_stats_joinsel'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/*****************************************************************************/
