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
 * @brief Aggregate functions for the pgPointCloud temporal types
 */

CREATE FUNCTION extentTransition(tpcbox, tpcbox)
  RETURNS tpcbox
  AS 'MODULE_PATHNAME', 'Tpcbox_extent_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION extentCombine(tpcbox, tpcbox)
  RETURNS tpcbox
  AS 'MODULE_PATHNAME', 'Tpcbox_extent_combinefn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION extentTransition(tpcbox, tpcpoint)
  RETURNS tpcbox
  AS 'MODULE_PATHNAME', 'Tpc_extent_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION extentTransition(tpcbox, tpcpatch)
  RETURNS tpcbox
  AS 'MODULE_PATHNAME', 'Tpc_extent_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE extent(tpcbox) (
  SFUNC = extentTransition,
  STYPE = tpcbox,
  COMBINEFUNC = extentCombine,
  PARALLEL = safe
);

CREATE AGGREGATE extent(tpcpoint) (
  SFUNC = extentTransition,
  STYPE = tpcbox,
  COMBINEFUNC = extentCombine,
  PARALLEL = safe
);

CREATE AGGREGATE extent(tpcpatch) (
  SFUNC = extentTransition,
  STYPE = tpcbox,
  COMBINEFUNC = extentCombine,
  PARALLEL = safe
);

/*****************************************************************************
 * Temporal count and window count
 *****************************************************************************/

CREATE FUNCTION tCountTransition(internal, tpcpoint)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_tcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION tCountTransition(internal, tpcpatch)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_tcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION tCountFinal(internal, tpcpoint)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE tCount(tpcpoint) (
  SFUNC = tCountTransition,
  STYPE = internal,
  COMBINEFUNC = tCountCombine,
  FINALFUNC = tCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

CREATE FUNCTION tCountFinal(internal, tpcpatch)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE tCount(tpcpatch) (
  SFUNC = tCountTransition,
  STYPE = internal,
  COMBINEFUNC = tCountCombine,
  FINALFUNC = tCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

-- tNumPoints(tpcpatch) — running temporal sum of per-instant pcpatch
-- npoints. Distinct from tcount(tpcpatch), which counts the number
-- of patches (always 1 per instant). For drone LiDAR this is "how
-- many points were in the cloud at time t".
CREATE FUNCTION tNumPointsTransition(internal, tpcpatch)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tpcpatch_tnum_points_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION tNumPointsFinal(internal, tpcpatch)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE tNumPoints(tpcpatch) (
  SFUNC = tNumPointsTransition,
  STYPE = internal,
  COMBINEFUNC = tNumPointsCombine,
  FINALFUNC = tNumPointsFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

-- tDensity(tpcpatch) — running temporal sum of per-instant density
-- (npoints / xy-bbox-area). 1-point or co-linear patches yield
-- +Infinity for that instant; filter with isfinite() if needed.
CREATE FUNCTION tDensityTransition(internal, tpcpatch)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tpcpatch_tdensity_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION tDensityFinal(internal, tpcpatch)
  RETURNS tfloat
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE tDensity(tpcpatch) (
  SFUNC = tDensityTransition,
  STYPE = internal,
  COMBINEFUNC = tDensityCombine,
  FINALFUNC = tDensityFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

CREATE FUNCTION wCountTransition(internal, tpcpoint, interval)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_wcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION wCountTransition(internal, tpcpatch, interval)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_wcount_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION wCountFinal(internal, tpcpoint, interval)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE wCount(tpcpoint, interval) (
  SFUNC = wCountTransition,
  STYPE = internal,
  COMBINEFUNC = wCountCombine,
  FINALFUNC = wCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

CREATE FUNCTION wCountFinal(internal, tpcpatch, interval)
  RETURNS tint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE wCount(tpcpatch, interval) (
  SFUNC = wCountTransition,
  STYPE = internal,
  COMBINEFUNC = wCountCombine,
  FINALFUNC = wCountFinal,
  FINALFUNC_EXTRA,
  SERIALFUNC = temporalAggSerialize,
  DESERIALFUNC = temporalAggDeserialize,
  PARALLEL = SAFE
);

/*****************************************************************************
 * Merge — combine multiple temporal values into one
 *****************************************************************************/

CREATE FUNCTION mergeTransition(internal, tpcpoint)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_merge_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION mergeTransition(internal, tpcpatch)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_merge_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;


CREATE FUNCTION mergeFinal(internal, tpcpoint)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE merge(tpcpoint) (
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

CREATE FUNCTION mergeFinal(internal, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_tagg_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE merge(tpcpatch) (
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
 * Append-instant aggregate (streaming trajectory construction)
 *****************************************************************************/

-- The functions are not STRICT, so that one row answers a sequence
CREATE FUNCTION appendInstantTransition(tpcpoint, tpcpoint)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION appendInstantTransition(tpcpatch, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendInstantTransition(tpcpoint, tpcpoint, interp text)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION appendInstantTransition(tpcpatch, tpcpatch, interp text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendInstantTransition(tpcpoint, tpcpoint,
    interp text, maxt interval)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION appendInstantTransition(tpcpatch, tpcpatch,
    interp text, maxt interval)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_app_tinst_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;


CREATE FUNCTION appendInstantFinal(tpcpoint, tpcpoint)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpcpoint) (
  SFUNC = appendInstantTransition,
  STYPE = tpcpoint,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(tpcpoint, tpcpoint, interp text)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpcpoint, interp text) (
  SFUNC = appendInstantTransition,
  STYPE = tpcpoint,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(tpcpoint, tpcpoint, interp text, maxt interval)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpcpoint, interp text, maxt interval) (
  SFUNC = appendInstantTransition,
  STYPE = tpcpoint,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

CREATE FUNCTION appendInstantFinal(tpcpatch, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpcpatch) (
  SFUNC = appendInstantTransition,
  STYPE = tpcpatch,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(tpcpatch, tpcpatch, interp text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpcpatch, interp text) (
  SFUNC = appendInstantTransition,
  STYPE = tpcpatch,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);
CREATE FUNCTION appendInstantFinal(tpcpatch, tpcpatch, interp text, maxt interval)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendInstant(tpcpatch, interp text, maxt interval) (
  SFUNC = appendInstantTransition,
  STYPE = tpcpatch,
  FINALFUNC = appendInstantFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

/*****************************************************************************
 * Append-sequence aggregate
 *****************************************************************************/

-- The function is not STRICT
CREATE FUNCTION appendSequenceTransition(tpcpoint, tpcpoint)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_app_tseq_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION appendSequenceTransition(tpcpatch, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_app_tseq_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE FUNCTION appendSequenceFinal(tpcpoint, tpcpoint)
  RETURNS tpcpoint
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendSequence(tpcpoint) (
  SFUNC = appendSequenceTransition,
  STYPE = tpcpoint,
  FINALFUNC = appendSequenceFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

CREATE FUNCTION appendSequenceFinal(tpcpatch, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_append_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE AGGREGATE appendSequence(tpcpatch) (
  SFUNC = appendSequenceTransition,
  STYPE = tpcpatch,
  FINALFUNC = appendSequenceFinal,
  FINALFUNC_EXTRA,
  PARALLEL = safe
);

/*****************************************************************************/

-- Statistics of the values
-- The functions are not strict
CREATE FUNCTION temporalStatsTransition(internal, tpcpoint)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION temporalStatsTransition(internal, tpcpoint, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION temporalStatsTransition(internal, tpcpatch)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION temporalStatsTransition(internal, tpcpatch, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE temporalStats(tpcpoint) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE temporalStats(tpcpoint, integer) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE temporalStats(tpcpatch) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE temporalStats(tpcpatch, integer) (
  SFUNC = temporalStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = temporalStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);

-- The functions are not strict
CREATE FUNCTION tspatialStatsTransition(internal, tpcpoint)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION tspatialStatsTransition(internal, tpcpoint, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION tspatialStatsTransition(internal, tpcpatch)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION tspatialStatsTransition(internal, tpcpatch, integer)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tspatial_stats_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE tspatialStats(tpcpoint) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE tspatialStats(tpcpoint, integer) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE tspatialStats(tpcpatch) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE tspatialStats(tpcpatch, integer) (
  SFUNC = tspatialStatsTransition,
  STYPE = internal,
  COMBINEFUNC = statsCombine,
  FINALFUNC = tspatialStatsFinal,
  SERIALFUNC = statsSerialize,
  DESERIALFUNC = statsDeserialize,
  PARALLEL = safe
);

/*****************************************************************************/
