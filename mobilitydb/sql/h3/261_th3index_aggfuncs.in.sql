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
 * @brief Aggregate functions for temporal H3 cells
 */

-- The function is not STRICT
CREATE FUNCTION extentTransition(stbox, th3index)
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Tspatial_extent_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE extent(th3index) (
  SFUNC = extentTransition,
  STYPE = stbox,
  COMBINEFUNC = extentCombine,
  PARALLEL = safe
);

-- The function is not STRICT
CREATE FUNCTION tCountTransition(internal, th3index)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_tcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;


CREATE FUNCTION tCountFinal(internal, th3index)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE tCount(th3index) (
  SFUNC = tCountTransition,
  STYPE = internal,
  COMBINEFUNC = tCountCombine,
  FINALFUNC = tCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

-- The function is not STRICT
CREATE FUNCTION wCountTransition(internal, th3index, interval)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_wcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION wCountFinal(internal, th3index, interval)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE wCount(th3index, interval) (
  SFUNC = wCountTransition,
  STYPE = internal,
  COMBINEFUNC = wCountCombine,
  FINALFUNC = wCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

-- The function is not STRICT
CREATE FUNCTION mergeTransition(internal, th3index)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_merge_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION mergeFinal(internal, th3index)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE merge(th3index) (
  SFUNC = mergeTransition,
  STYPE = internal,
  COMBINEFUNC = mergeCombine,
  FINALFUNC = mergeFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = safe
);

-- The functions are not STRICT, so that one row answers a sequence
CREATE FUNCTION appendInstantTransition(th3index, th3index)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendInstantTransition(th3index, th3index, interp text)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendInstantTransition(th3index, th3index,
    interp text, maxt interval)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;


CREATE FUNCTION appendInstantFinal(th3index, th3index)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(th3index) (
  SFUNC = appendInstantTransition,
  STYPE = th3index,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(th3index, th3index, interp text)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(th3index, interp text) (
  SFUNC = appendInstantTransition,
  STYPE = th3index,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(th3index, th3index, interp text, maxt interval)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(th3index, interp text, maxt interval) (
  SFUNC = appendInstantTransition,
  STYPE = th3index,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

/*****************************************************************************/

-- The function is not STRICT
CREATE FUNCTION appendSequenceTransition(th3index, th3index)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_app_tseq_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendSequenceFinal(th3index, th3index)
  RETURNS th3index
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendSequence(th3index) (
  SFUNC = appendSequenceTransition,
  STYPE = th3index,
  FINALFUNC = appendSequenceFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

/*****************************************************************************/

-- Statistics of the values
-- The functions are not strict
CREATE FUNCTION temporalStatsTransition(internal, th3index)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION temporalStatsTransition(internal, th3index, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE temporalStats(th3index) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE temporalStats(th3index, integer) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);

-- The functions are not strict
CREATE FUNCTION tspatialStatsTransition(internal, th3index)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION tspatialStatsTransition(internal, th3index, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE tspatialStats(th3index) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE tspatialStats(th3index, integer) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);

/*****************************************************************************/
