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
 * @brief Ever/always and temporal comparison functions and operators for
 * temporal JSONB
 */

/*****************************************************************************
 * Ever/Always Comparison Functions
 *****************************************************************************/

CREATE FUNCTION eEqual(jsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_eq_jsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?= (
  LEFTARG = jsonb, RIGHTARG = tjsonb,
  PROCEDURE = eEqual,
  COMMUTATOR = ?=,
  NEGATOR = %<>,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aEqual(jsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_eq_jsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %= (
  LEFTARG = jsonb, RIGHTARG = tjsonb,
  PROCEDURE = aEqual,
  COMMUTATOR = %=,
  NEGATOR = ?<>,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION eNotEqual(jsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_ne_jsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?<> (
  LEFTARG = jsonb, RIGHTARG = tjsonb,
  PROCEDURE = eNotEqual,
  COMMUTATOR = ?<>,
  NEGATOR = %=,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aNotEqual(jsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_ne_jsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %<> (
  LEFTARG = jsonb, RIGHTARG = tjsonb,
  PROCEDURE = aNotEqual,
  COMMUTATOR = %<>,
  NEGATOR = ?=,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION eOverlaps(tstzspan, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_overlaps_tstzspan_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION eOverlaps(tstzspanset, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_overlaps_tstzspanset_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?&& (
  LEFTARG = tstzspan, RIGHTARG = tjsonb,
  PROCEDURE = eOverlaps,
  COMMUTATOR = ?&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);
CREATE OPERATOR ?&& (
  LEFTARG = tstzspanset, RIGHTARG = tjsonb,
  PROCEDURE = eOverlaps,
  COMMUTATOR = ?&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aOverlaps(tstzspan, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_overlaps_tstzspan_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION aOverlaps(tstzspanset, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_overlaps_tstzspanset_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %&& (
  LEFTARG = tstzspan, RIGHTARG = tjsonb,
  PROCEDURE = aOverlaps,
  COMMUTATOR = %&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);
CREATE OPERATOR %&& (
  LEFTARG = tstzspanset, RIGHTARG = tjsonb,
  PROCEDURE = aOverlaps,
  COMMUTATOR = %&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

/*****************************************************************************/

CREATE FUNCTION eEqual(tjsonb, jsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_eq_tjsonb_jsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?= (
  LEFTARG = tjsonb, RIGHTARG = jsonb,
  PROCEDURE = eEqual,
  COMMUTATOR = ?=,
  NEGATOR = %<>,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aEqual(tjsonb, jsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_eq_tjsonb_jsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %= (
  LEFTARG = tjsonb, RIGHTARG = jsonb,
  PROCEDURE = aEqual,
  COMMUTATOR = %=,
  NEGATOR = ?<>,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION eNotEqual(tjsonb, jsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_ne_tjsonb_jsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?<> (
  LEFTARG = tjsonb, RIGHTARG = jsonb,
  PROCEDURE = eNotEqual,
  COMMUTATOR = ?<>,
  NEGATOR = %=,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aNotEqual(tjsonb, jsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_ne_tjsonb_jsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %<> (
  LEFTARG = tjsonb, RIGHTARG = jsonb,
  PROCEDURE = aNotEqual,
  COMMUTATOR = %<>,
  NEGATOR = ?=,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION eOverlaps(tjsonb, tstzspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_overlaps_tjsonb_tstzspan'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION eOverlaps(tjsonb, tstzspanset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_overlaps_tjsonb_tstzspanset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?&& (
  LEFTARG = tjsonb, RIGHTARG = tstzspan,
  PROCEDURE = eOverlaps,
  COMMUTATOR = ?&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);
CREATE OPERATOR ?&& (
  LEFTARG = tjsonb, RIGHTARG = tstzspanset,
  PROCEDURE = eOverlaps,
  COMMUTATOR = ?&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aOverlaps(tjsonb, tstzspan)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_overlaps_tjsonb_tstzspan'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION aOverlaps(tjsonb, tstzspanset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_overlaps_tjsonb_tstzspanset'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %&& (
  LEFTARG = tjsonb, RIGHTARG = tstzspan,
  PROCEDURE = aOverlaps,
  COMMUTATOR = %&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);
CREATE OPERATOR %&& (
  LEFTARG = tjsonb, RIGHTARG = tstzspanset,
  PROCEDURE = aOverlaps,
  COMMUTATOR = %&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

/*****************************************************************************/

CREATE FUNCTION eEqual(tjsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_eq_tjsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?= (
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  PROCEDURE = eEqual,
  COMMUTATOR = ?=,
  NEGATOR = %<>,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aEqual(tjsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_eq_tjsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %= (
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  PROCEDURE = aEqual,
  COMMUTATOR = %=,
  NEGATOR = ?<>,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION eNotEqual(tjsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_ne_tjsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?<> (
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  PROCEDURE = eNotEqual,
  COMMUTATOR = ?<>,
  NEGATOR = %=,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aNotEqual(tjsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_ne_tjsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %<> (
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  PROCEDURE = aNotEqual,
  COMMUTATOR = %<>,
  NEGATOR = ?=,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION eOverlaps(tjsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Ever_overlaps_tjsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR ?&& (
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  PROCEDURE = eOverlaps,
  COMMUTATOR = ?&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

CREATE FUNCTION aOverlaps(tjsonb, tjsonb)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Always_overlaps_tjsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR %&& (
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  PROCEDURE = aOverlaps,
  COMMUTATOR = %&&,
  RESTRICT = temporal_sel, JOIN = temporal_joinsel
);

/*****************************************************************************
 * Temporal equal
 *****************************************************************************/

CREATE FUNCTION tEqual(jsonb, tjsonb)
  RETURNS tbool
  AS 'MODULE_PATHNAME', 'Teq_jsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tEqual(tjsonb, jsonb)
  RETURNS tbool
  AS 'MODULE_PATHNAME', 'Teq_tjsonb_jsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tEqual(tjsonb, tjsonb)
  RETURNS tbool
  AS 'MODULE_PATHNAME', 'Teq_temporal_temporal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR #= (
  PROCEDURE = tEqual,
  LEFTARG = jsonb, RIGHTARG = tjsonb,
  COMMUTATOR = #=
);
CREATE OPERATOR #= (
  PROCEDURE = tEqual,
  LEFTARG = tjsonb, RIGHTARG = jsonb,
  COMMUTATOR = #=
);
CREATE OPERATOR #= (
  PROCEDURE = tEqual,
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  COMMUTATOR = #=
);

/*****************************************************************************
 * Temporal not equal
 *****************************************************************************/

CREATE FUNCTION tNotEqual(jsonb, tjsonb)
  RETURNS tbool
  AS 'MODULE_PATHNAME', 'Tne_jsonb_tjsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tNotEqual(tjsonb, jsonb)
  RETURNS tbool
  AS 'MODULE_PATHNAME', 'Tne_tjsonb_jsonb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tNotEqual(tjsonb, tjsonb)
  RETURNS tbool
  AS 'MODULE_PATHNAME', 'Tne_temporal_temporal'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR #<> (
  PROCEDURE = tNotEqual,
  LEFTARG = jsonb, RIGHTARG = tjsonb,
  COMMUTATOR = #<>
);
CREATE OPERATOR #<> (
  PROCEDURE = tNotEqual,
  LEFTARG = tjsonb, RIGHTARG = jsonb,
  COMMUTATOR = #<>
);
CREATE OPERATOR #<> (
  PROCEDURE = tNotEqual,
  LEFTARG = tjsonb, RIGHTARG = tjsonb,
  COMMUTATOR = #<>
);
/*****************************************************************************/
