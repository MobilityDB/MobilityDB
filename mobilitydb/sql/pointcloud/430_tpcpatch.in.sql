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
 * @brief Temporal pgpointcloud patch type
 * @details `tpcpatch` is a temporal lifting of `pcpatch` — a time series of
 * compressed point clusters (static-position sensors dumping many
 * returns per scan; temporal tiling of LiDAR acquisitions). Each
 * instant's value is the full serialized patch.
 *
 * Structural mirror of 420_tpcpoint.in.sql: bindings delegate almost
 * entirely to the generic `Temporal_*` PG wrappers, default
 * interpolation is STEP (patches don't interpolate — they're
 * snapshots). The only per-type wrappers live in
 * `mobilitydb/src/pointcloud/tpcpatch.c`.
 *
 * Covers type registration, constructors, generic accessors, plus
 * per-type `pcid(tpcpatch)` and `startNumPoints(tpcpatch)`.
 */

-- GENERATED-IO-BEGIN pointcloud_patch — tools/codegen/inherited/generate.py from templates/comparisons.sql.tmpl;
-- DO NOT EDIT BY HAND; edit the template + manifest.d/io_families.yaml and re-run.
CREATE TYPE tpcpatch;

/******************************************************************************
 * Input / output
 ******************************************************************************/

CREATE FUNCTION tpcpatch_in(cstring, oid, integer)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_in'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION temporal_out(tpcpatch)
  RETURNS cstring
  AS 'MODULE_PATHNAME', 'Temporal_out'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatch_recv(internal, oid, integer)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_recv'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION temporal_send(tpcpatch)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Temporal_send'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE tpcpatch (
  internallength = variable,
  input = tpcpatch_in,
  output = temporal_out,
  send = temporal_send,
  receive = tpcpatch_recv,
  typmod_in = tpc_typmod_in,
  typmod_out = tpc_typmod_out,
  storage = extended,
  alignment = double,
  analyze = tspatial_analyze
);

-- Special cast for enforcing the typmod restriction on INSERT / cast.
CREATE FUNCTION tpcpatch(tpcpatch, integer)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tpc_enforce_typmod'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE CAST (tpcpatch AS tpcpatch)
  WITH FUNCTION tpcpatch(tpcpatch, integer) AS IMPLICIT;

-- GENERATED-IO-END pointcloud_patch

-- GENERATED-REPRESENTATIONS-BEGIN pointcloud_patch — tools/codegen/inherited/generate.py from templates/representations.sql.tmpl;
-- DO NOT EDIT BY HAND; edit the template + manifest.d/representation_families.yaml and re-run.
/******************************************************************************
 * WKB / HexWKB helpers
 ******************************************************************************/

CREATE FUNCTION tpcpatchFromText(text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tspatial_from_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tpcpatchFromEWKT(text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tspatial_from_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tpcpatchFromBinary(bytea)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatchFromEWKB(bytea)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatchFromHexWKB(text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatchFromHexEWKB(text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asBinary(tpcpatch, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Temporal_as_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asEWKB(tpcpatch, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Tspatial_as_ewkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asHexWKB(tpcpatch, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Temporal_as_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asHexEWKB(tpcpatch, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Tspatial_as_hexewkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatchFromMFJSON(text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_from_mfjson'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asMFJSON(tpcpatch, options integer DEFAULT 0,
    flags integer DEFAULT 0, maxdecimaldigits integer DEFAULT 15)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Temporal_as_mfjson'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- asText takes no maxdecimaldigits argument: a pcpatch prints as the hex-WKB
-- of its serialized form, which has no decimal places to round. This mirrors
-- th3index, the other spatial temporal type whose base value has no
-- coordinate text form.
CREATE FUNCTION asText(tpcpatch)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Temporal_as_text'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asText(tpcpatch[])
  RETURNS text[]
  AS 'MODULE_PATHNAME', 'Temporalarr_as_text'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asEWKT(tpcpatch)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Tspatial_as_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asEWKT(tpcpatch[])
  RETURNS text[]
  AS 'MODULE_PATHNAME', 'Spatialarr_as_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (tpcpatch AS text) WITH FUNCTION asText(tpcpatch);

-- GENERATED-REPRESENTATIONS-END pointcloud_patch

/******************************************************************************
 * pcpatch constructor
 *
 * The points state the schema of the patch they form, so the patch takes no
 * identifier of its own: one stated beside them could only contradict them.
 * The schema is resolved through the MEOS cache, which reads the
 * pointcloud_schemas and pointcloud_dimensions tables and falls back to the
 * XML document pgPointCloud's own catalog carries, so a schema stated either
 * way builds a value.
 *
 * Every point is of one schema, which the constructor enforces.
 ******************************************************************************/

CREATE FUNCTION pcpatch(VARIADIC points pcpoint[])
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Pcpatch_make'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/* The coordinates of every point, one point after another, every dimension of
 * the schema's LAYOUT given for each point, inactive dimensions included. That
 * count is NOT the count of ACTIVE dimensions pointCloudSchemaNDims reports,
 * and a count that divides evenly by the wrong one of the two builds a patch
 * of the wrong points rather than reporting an error. A patch built this way
 * states the schema itself, there being no point to read it from, and the
 * shape is the one pgPointCloud's own PC_MakePatch takes. */
CREATE FUNCTION pcpatch(pcid integer, coordinates double precision[])
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Pcpatch_make_coords'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Constructors
 ******************************************************************************/

CREATE FUNCTION tpcpatch(pcpatch, timestamptz)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tinstant_constructor'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tpcpatch(pcpatch, tstzset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tsequence_from_base_tstzset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tpcpatch(pcpatch, tstzspan)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tsequence_from_base_tstzspan'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tpcpatch(pcpatch, tstzspanset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tsequenceset_from_base_tstzspanset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tpcpatchSeq(tpcpatch[], text DEFAULT 'step',
    lower_inc boolean DEFAULT true, upper_inc boolean DEFAULT true)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tsequence_constructor'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tpcpatchSeqSet(tpcpatch[])
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tsequenceset_constructor'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Accessors
 ******************************************************************************/

-- GENERATED-ACCESSORS-BEGIN pointcloud_patch — tools/codegen/inherited/generate.py from templates/accessors.sql.tmpl;
-- DO NOT EDIT BY HAND; edit the template + manifest.d/accessor_families.yaml and re-run.

CREATE FUNCTION tempSubtype(tpcpatch)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Temporal_subtype'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tempBasetype(tpcpatch)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Temporal_basetype_name'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION interp(tpcpatch)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Temporal_interp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION memSize(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Temporal_mem_size'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- value is a reserved word in SQL
CREATE FUNCTION getValue(tpcpatch)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Tinstant_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- timestamp is a reserved word in SQL
CREATE FUNCTION getTimestamp(tpcpatch)
  RETURNS timestamptz
  AS 'MODULE_PATHNAME', 'Tinstant_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- values is a reserved word in SQL
CREATE FUNCTION getValues(tpcpatch)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Temporal_valueset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- time is a reserved word in SQL
CREATE FUNCTION getTime(tpcpatch)
  RETURNS tstzspanset
  AS 'MODULE_PATHNAME', 'Temporal_time'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- timeSpan is the bounding period, the tstzspan extent of the temporal value
CREATE FUNCTION timeSpan(tpcpatch)
  RETURNS tstzspan
  AS 'MODULE_PATHNAME', 'Temporal_to_tstzspan'
  COST 5
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION startValue(tpcpatch)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Temporal_start_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION endValue(tpcpatch)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Temporal_end_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION valueN(tpcpatch, integer)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Temporal_value_n'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION valueAtTimestamp(tpcpatch, timestamptz)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Temporal_value_at_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION duration(tpcpatch, boundspan boolean DEFAULT FALSE)
  RETURNS interval
  AS 'MODULE_PATHNAME', 'Temporal_duration'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION lowerInc(tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_lower_inc'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION upperInc(tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_upper_inc'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION numInstants(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Temporal_num_instants'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION startInstant(tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_start_instant'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION endInstant(tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_end_instant'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION instantN(tpcpatch, integer)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_instant_n'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION instants(tpcpatch)
  RETURNS tpcpatch[]
  AS 'MODULE_PATHNAME', 'Temporal_instants'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION numTimestamps(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Temporal_num_timestamps'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION startTimestamp(tpcpatch)
  RETURNS timestamptz
  AS 'MODULE_PATHNAME', 'Temporal_start_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION endTimestamp(tpcpatch)
  RETURNS timestamptz
  AS 'MODULE_PATHNAME', 'Temporal_end_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION timestampN(tpcpatch, integer)
  RETURNS timestamptz
  AS 'MODULE_PATHNAME', 'Temporal_timestamptz_n'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION timestamps(tpcpatch)
  RETURNS timestamptz[]
  AS 'MODULE_PATHNAME', 'Temporal_timestamps'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION numSequences(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Temporal_num_sequences'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION startSequence(tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_start_sequence'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION endSequence(tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_end_sequence'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION sequenceN(tpcpatch, integer)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_sequence_n'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION sequences(tpcpatch)
  RETURNS tpcpatch[]
  AS 'MODULE_PATHNAME', 'Temporal_sequences'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION segments(tpcpatch)
  RETURNS tpcpatch[]
  AS 'MODULE_PATHNAME', 'Temporal_segments'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
-- GENERATED-ACCESSORS-END pointcloud_patch

-- Type-specific
CREATE FUNCTION pcid(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Tpcpatch_pcid'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION startNumPoints(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Tpcpatch_start_num_points'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION endNumPoints(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Tpcpatch_end_num_points'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION numPoints(tpcpatch)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Tpcpatch_num_points'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- Swath: the region of the plane the patches sweep, the union of the convex
-- hulls of the footprints of consecutive instants not more than maxt apart.
-- The function is not strict, since maxt is optional
CREATE FUNCTION swath(tpcpatch, maxt interval DEFAULT NULL)
  RETURNS geometry
  AS 'MODULE_PATHNAME', 'Tpcpatch_swath'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

-- Conversion to tgeometry: each instant's patch becomes the multipoint of the
-- positions its points occupy, read through the schema its pcid names. The
-- temporal spatial relationships of the type delegate through this cast.
CREATE FUNCTION tgeometry(tpcpatch)
  RETURNS tgeometry
  AS 'MODULE_PATHNAME', 'Tpcpatch_to_tgeometry'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (tpcpatch AS tgeometry) WITH FUNCTION tgeometry(tpcpatch);

CREATE FUNCTION tgeography(tpcpatch)
  RETURNS tgeography
  AS 'MODULE_PATHNAME', 'Tpcpatch_to_tgeography'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (tpcpatch AS tgeography) WITH FUNCTION tgeography(tpcpatch);

-- The tstzspan cast is backed by the generated timeSpan accessor.
CREATE CAST (tpcpatch AS tstzspan) WITH FUNCTION timeSpan(tpcpatch);

CREATE FUNCTION tpcbox(tpcpatch)
  RETURNS tpcbox
  AS 'MODULE_PATHNAME', 'Tpointcloud_to_tpcbox'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (tpcpatch AS tpcbox) WITH FUNCTION tpcbox(tpcpatch);

/******************************************************************************
 * Transformation functions
 ******************************************************************************/

CREATE FUNCTION tpcpatchInst(tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_as_tinstant'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatchSeq(tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_as_tsequence'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatchSeq(tpcpatch, text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_as_tsequence'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tpcpatchSeqSet(tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_as_tsequenceset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION setInterp(tpcpatch, text)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_set_interp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION shiftTime(tpcpatch, interval)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_shift_time'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION scaleTime(tpcpatch, interval)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_scale_time'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION shiftScaleTime(tpcpatch, interval, interval)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_shift_scale_time'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION occurrence(tpcpatch, ref timestamptz, origin timestamptz)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_occurrence'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION occurrenceOrigins(tpcpatch, ref timestamptz, origins tstzset,
  period tstzspan)
  RETURNS tstzset
  AS 'MODULE_PATHNAME', 'Temporal_occurrence_origins'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION occurrences(tpcpatch, ref timestamptz, origins tstzset,
  period tstzspan)
  RETURNS TABLE(origin timestamptz, occurrence tpcpatch)
  AS 'MODULE_PATHNAME', 'Temporal_occurrences'
  SUPPORT temporal_occurrences_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION tsample(tpcpatch, duration interval,
  torigin timestamptz DEFAULT '-infinity', interp text DEFAULT 'discrete',
  zone text DEFAULT 'UTC')
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_tsample'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Restrictions
 ******************************************************************************/

CREATE FUNCTION atValue(tpcpatch, pcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_at_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION minusValue(tpcpatch, pcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_minus_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION atValues(tpcpatch, pcpatchset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_at_values'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION minusValues(tpcpatch, pcpatchset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_minus_values'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION atTime(tpcpatch, timestamptz)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_at_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION atTime(tpcpatch, tstzset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_at_tstzset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION atTime(tpcpatch, tstzspan)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_at_tstzspan'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION atTime(tpcpatch, tstzspanset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_at_tstzspanset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION minusTime(tpcpatch, timestamptz)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_minus_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION minusTime(tpcpatch, tstzset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_minus_tstzset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION minusTime(tpcpatch, tstzspan)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_minus_tstzspan'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION minusTime(tpcpatch, tstzspanset)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_minus_tstzspanset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION beforeTimestamp(tpcpatch, timestamptz,
    strict boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_before_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION afterTimestamp(tpcpatch, timestamptz,
    strict boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_after_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * TPCBox-based restrictions (patch-level / coarse)
 ******************************************************************************/

CREATE FUNCTION atTpcbox(tpcpatch, tpcbox, border_inc boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tpcpatch_at_tpcbox'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION minusTpcbox(tpcpatch, tpcbox, border_inc boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tpcpatch_minus_tpcbox'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * TPCBox-based restrictions (per-point / fine)
 *
 * Same arguments as the patch-level variants, but each surviving instant
 * carries a freshly-built pcpatch holding only the points inside (or
 * outside, for minus) the box. Instants whose patches have zero
 * surviving points are dropped.
 ******************************************************************************/

CREATE FUNCTION atTpcboxFine(tpcpatch, tpcbox,
    border_inc boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tpcpatch_at_tpcbox_fine'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION minusTpcboxFine(tpcpatch, tpcbox,
    border_inc boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tpcpatch_minus_tpcbox_fine'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Geometry-based restrictions (per-point)
 *
 * Keep the points whose XY projection intersects (or doesn't, for
 * minus) the supplied geometry. Z is ignored. SRID compatibility
 * between the patch schema and the geometry must be ensured by the
 * caller.
 ******************************************************************************/

CREATE FUNCTION atGeometry(tpcpatch, geometry)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tpcpatch_at_geometry'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION minusGeometry(tpcpatch, geometry)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Tpcpatch_minus_geometry'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Per-point access (SRF)
 ******************************************************************************/

CREATE FUNCTION points(tpcpatch)
  RETURNS TABLE(t timestamptz, point pcpoint)
  AS 'MODULE_PATHNAME', 'Tpcpatch_points'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Modification functions
 ******************************************************************************/

CREATE FUNCTION insert(tpcpatch, tpcpatch, connect boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_insert'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION update(tpcpatch, tpcpatch, connect boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_update'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION deleteTime(tpcpatch, timestamptz, connect boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_delete_timestamptz'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION deleteTime(tpcpatch, tstzset, connect boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_delete_tstzset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION deleteTime(tpcpatch, tstzspan, connect boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_delete_tstzspan'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION deleteTime(tpcpatch, tstzspanset, connect boolean DEFAULT TRUE)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_delete_tstzspanset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION appendInstant(tpcpatch, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_append_tinstant'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION appendSequence(tpcpatch, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_append_tsequence'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
-- The function is not strict
CREATE FUNCTION merge(tpcpatch, tpcpatch)
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_merge'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION merge(tpcpatch[])
  RETURNS tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_merge_array'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Unnest
 ******************************************************************************/

CREATE TYPE pcpatch_tstzspanset AS (
  value pcpatch,
  time tstzspanset
);

CREATE FUNCTION unnest(tpcpatch)
  RETURNS SETOF pcpatch_tstzspanset
  AS 'MODULE_PATHNAME', 'Temporal_unnest'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Multidimensional tiling
 ******************************************************************************/

CREATE TYPE time_tpcpatch AS (
  time timestamptz,
  temp tpcpatch
);

CREATE FUNCTION timeSplit(tpcpatch, duration interval,
    torigin timestamptz DEFAULT '-infinity',
    borderInc boolean DEFAULT TRUE, zone text DEFAULT 'UTC')
  RETURNS setof time_tpcpatch
  AS 'MODULE_PATHNAME', 'Temporal_time_split'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Comparison functions and B-tree indexing
 ******************************************************************************/

CREATE FUNCTION lt(tpcpatch, tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_lt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION le(tpcpatch, tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_le'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION eq(tpcpatch, tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_eq'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ne(tpcpatch, tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_ne'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ge(tpcpatch, tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_ge'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION gt(tpcpatch, tpcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Temporal_gt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION cmp(tpcpatch, tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Temporal_cmp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR < (
  LEFTARG = tpcpatch, RIGHTARG = tpcpatch,
  PROCEDURE = lt,
  COMMUTATOR = >, NEGATOR = >=,
  RESTRICT = tspatial_sel, JOIN = tspatial_joinsel
);
CREATE OPERATOR <= (
  LEFTARG = tpcpatch, RIGHTARG = tpcpatch,
  PROCEDURE = le,
  COMMUTATOR = >=, NEGATOR = >,
  RESTRICT = tspatial_sel, JOIN = tspatial_joinsel
);
CREATE OPERATOR = (
  LEFTARG = tpcpatch, RIGHTARG = tpcpatch,
  PROCEDURE = eq,
  COMMUTATOR = =, NEGATOR = <>,
  RESTRICT = eqsel, JOIN = eqjoinsel
);
CREATE OPERATOR <> (
  LEFTARG = tpcpatch, RIGHTARG = tpcpatch,
  PROCEDURE = ne,
  COMMUTATOR = <>, NEGATOR = =,
  RESTRICT = neqsel, JOIN = neqjoinsel
);
CREATE OPERATOR >= (
  LEFTARG = tpcpatch, RIGHTARG = tpcpatch,
  PROCEDURE = ge,
  COMMUTATOR = <=, NEGATOR = <,
  RESTRICT = tspatial_sel, JOIN = tspatial_joinsel
);
CREATE OPERATOR > (
  LEFTARG = tpcpatch, RIGHTARG = tpcpatch,
  PROCEDURE = gt,
  COMMUTATOR = <, NEGATOR = <=,
  RESTRICT = tspatial_sel, JOIN = tspatial_joinsel
);

CREATE OPERATOR CLASS tpcpatch_btree_ops
  DEFAULT FOR TYPE tpcpatch USING btree AS
    OPERATOR  1 <,
    OPERATOR  2 <=,
    OPERATOR  3 =,
    OPERATOR  4 >=,
    OPERATOR  5 >,
    FUNCTION  1 cmp(tpcpatch, tpcpatch);

/******************************************************************************/

CREATE FUNCTION hash(tpcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Temporal_hash'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION hashExtended(tpcpatch, bigint)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Temporal_hash_extended'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR CLASS tpcpatch_hash_ops
  DEFAULT FOR TYPE tpcpatch USING hash AS
    OPERATOR    1   = ,
    FUNCTION    1   hash(tpcpatch),
    FUNCTION    2   hashExtended(tpcpatch, bigint);

/*****************************************************************************/
