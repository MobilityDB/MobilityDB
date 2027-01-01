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
 * @brief Aggregate functions for temporal poses
 */

-- The function is not strict
CREATE FUNCTION tCountTransition(internal, tpose)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_tcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION tCountFinal(internal, tpose)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE tCount(tpose) (
  SFUNC = tCountTransition,
  STYPE = internal,
  COMBINEFUNC = tCountCombine,
  FINALFUNC = tCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

CREATE FUNCTION extentTransition(stbox, tpose)
  RETURNS stbox
  AS 'MODULE_PATHNAME', 'Tspatial_extent_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE extent(tpose) (
  SFUNC = extentTransition,
  STYPE = stbox,
  COMBINEFUNC = extentCombine,
  PARALLEL = safe
);

-- The function is not strict
CREATE FUNCTION wCountTransition(internal, tpose, interval)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_wcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION wCountFinal(internal, tpose, interval)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE wCount(tpose, interval) (
  SFUNC = wCountTransition,
  STYPE = internal,
  COMBINEFUNC = wCountCombine,
  FINALFUNC = wCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

/*****************************************************************************/

-- The function is not strict
CREATE FUNCTION mergeTransition(internal, tpose)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_merge_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION mergeFinal(internal, tpose)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE merge(tpose) (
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

/*****************************************************************************
 * Append tinstant aggregate functions
 *****************************************************************************/

-- The functions are not STRICT, so that one row answers a sequence
CREATE FUNCTION appendInstantTransition(tpose, tpose)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendInstantTransition(tpose, tpose, interp text)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendInstantTransition(tpose, tpose,
    interp text, maxdist float,
    maxt interval)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;


CREATE FUNCTION appendInstantFinal(tpose, tpose)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpose) (
  SFUNC = appendInstantTransition,
  STYPE = tpose,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(tpose, tpose, interp text)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpose, interp text) (
  SFUNC = appendInstantTransition,
  STYPE = tpose,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(tpose, tpose, interp text, maxdist float,
    maxt interval)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpose, interp text, maxdist float,
    maxt interval) (
  SFUNC = appendInstantTransition,
  STYPE = tpose,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

/*****************************************************************************/

-- The function is not STRICT
CREATE FUNCTION appendSequenceTransition(tpose, tpose)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_app_tseq_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendSequenceFinal(tpose, tpose)
  RETURNS tpose
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendSequence(tpose) (
  SFUNC = appendSequenceTransition,
  STYPE = tpose,
  FINALFUNC = appendSequenceFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

/*****************************************************************************/

-- Statistics of the values
-- The functions are not strict
CREATE FUNCTION temporalStatsTransition(internal, tpose)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION temporalStatsTransition(internal, tpose, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE temporalStats(tpose) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE temporalStats(tpose, integer) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);

-- The functions are not strict
CREATE FUNCTION tspatialStatsTransition(internal, tpose)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION tspatialStatsTransition(internal, tpose, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE tspatialStats(tpose) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE tspatialStats(tpose, integer) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);

/*****************************************************************************/
