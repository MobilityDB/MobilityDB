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
 * @brief Names of MobilityDB 1.3 for the temporal types, deprecated in 1.4
 * @details Each function and aggregate below keeps a name or a signature of
 * MobilityDB 1.3 that version 1.4 renames or re-signs, so that queries and
 * restored dumps written for 1.3 keep working during version 1.4. Each calls
 * its 1.4 replacement, which its comment names; a function whose argument is
 * internal, which LANGUAGE SQL refuses, binds the C function of its
 * replacement. The file is removed in MobilityDB 1.5.
 */

/*****************************************************************************/

CREATE FUNCTION atValues(tbool, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(tbool, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(tbool, boolean)';

CREATE FUNCTION atValues(tint, integer)
  RETURNS tint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(tint, integer) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(tint, integer)';

CREATE FUNCTION atValues(tfloat, float)
  RETURNS tfloat
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(tfloat, float) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(tfloat, float)';

CREATE FUNCTION atValues(ttext, text)
  RETURNS ttext
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atValue($1, $2) $$;
COMMENT ON FUNCTION atValues(ttext, text) IS
  'Deprecated, removed in MobilityDB 1.5: use atValue(ttext, text)';

CREATE FUNCTION minusValues(tbool, boolean)
  RETURNS tbool
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(tbool, boolean) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(tbool, boolean)';

CREATE FUNCTION minusValues(tint, integer)
  RETURNS tint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(tint, integer) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(tint, integer)';

CREATE FUNCTION minusValues(tfloat, float)
  RETURNS tfloat
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(tfloat, float) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(tfloat, float)';

CREATE FUNCTION minusValues(ttext, text)
  RETURNS ttext
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusValue($1, $2) $$;
COMMENT ON FUNCTION minusValues(ttext, text) IS
  'Deprecated, removed in MobilityDB 1.5: use minusValue(ttext, text)';

CREATE FUNCTION atValues(tint, intspan)
  RETURNS tint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atSpan($1, $2) $$;
COMMENT ON FUNCTION atValues(tint, intspan) IS
  'Deprecated, removed in MobilityDB 1.5: use atSpan(tint, intspan)';

CREATE FUNCTION atValues(tfloat, floatspan)
  RETURNS tfloat
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atSpan($1, $2) $$;
COMMENT ON FUNCTION atValues(tfloat, floatspan) IS
  'Deprecated, removed in MobilityDB 1.5: use atSpan(tfloat, floatspan)';

CREATE FUNCTION minusValues(tint, intspan)
  RETURNS tint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusSpan($1, $2) $$;
COMMENT ON FUNCTION minusValues(tint, intspan) IS
  'Deprecated, removed in MobilityDB 1.5: use minusSpan(tint, intspan)';

CREATE FUNCTION minusValues(tfloat, floatspan)
  RETURNS tfloat
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusSpan($1, $2) $$;
COMMENT ON FUNCTION minusValues(tfloat, floatspan) IS
  'Deprecated, removed in MobilityDB 1.5: use minusSpan(tfloat, floatspan)';

CREATE FUNCTION atValues(tint, intspanset)
  RETURNS tint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atSpanset($1, $2) $$;
COMMENT ON FUNCTION atValues(tint, intspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use atSpanset(tint, intspanset)';

CREATE FUNCTION atValues(tfloat, floatspanset)
  RETURNS tfloat
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.atSpanset($1, $2) $$;
COMMENT ON FUNCTION atValues(tfloat, floatspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use atSpanset(tfloat, floatspanset)';

CREATE FUNCTION minusValues(tint, intspanset)
  RETURNS tint
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusSpanset($1, $2) $$;
COMMENT ON FUNCTION minusValues(tint, intspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use minusSpanset(tint, intspanset)';

CREATE FUNCTION minusValues(tfloat, floatspanset)
  RETURNS tfloat
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.minusSpanset($1, $2) $$;
COMMENT ON FUNCTION minusValues(tfloat, floatspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use minusSpanset(tfloat, floatspanset)';

CREATE FUNCTION mobilitydb_version()
  RETURNS text
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT @extschema@.mobilitydbVersion() $$;
COMMENT ON FUNCTION mobilitydb_version() IS
  'Deprecated, removed in MobilityDB 1.5: use mobilitydbVersion()';

CREATE FUNCTION mobilitydb_full_version()
  RETURNS text
  LANGUAGE SQL IMMUTABLE PARALLEL SAFE
  AS $$ SELECT @extschema@.mobilitydbFullVersion() $$;
COMMENT ON FUNCTION mobilitydb_full_version() IS
  'Deprecated, removed in MobilityDB 1.5: use mobilitydbFullVersion()';

CREATE FUNCTION _mobdb_span_sel(regclass, text, regoper, intspan)
  RETURNS float
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.spanSel($1, $2, $3, $4) $$;
COMMENT ON FUNCTION _mobdb_span_sel(regclass, text, regoper, intspan) IS
  'Deprecated, removed in MobilityDB 1.5: use spanSel(regclass, text, regoper, intspan)';

CREATE FUNCTION _mobdb_span_sel(regclass, text, regoper, bigintspan)
  RETURNS float
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.spanSel($1, $2, $3, $4) $$;
COMMENT ON FUNCTION _mobdb_span_sel(regclass, text, regoper, bigintspan) IS
  'Deprecated, removed in MobilityDB 1.5: use spanSel(regclass, text, regoper, bigintspan)';

CREATE FUNCTION _mobdb_span_sel(regclass, text, regoper, floatspan)
  RETURNS float
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.spanSel($1, $2, $3, $4) $$;
COMMENT ON FUNCTION _mobdb_span_sel(regclass, text, regoper, floatspan) IS
  'Deprecated, removed in MobilityDB 1.5: use spanSel(regclass, text, regoper, floatspan)';

CREATE FUNCTION _mobdb_span_sel(regclass, text, regoper, datespan)
  RETURNS float
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.spanSel($1, $2, $3, $4) $$;
COMMENT ON FUNCTION _mobdb_span_sel(regclass, text, regoper, datespan) IS
  'Deprecated, removed in MobilityDB 1.5: use spanSel(regclass, text, regoper, datespan)';

CREATE FUNCTION _mobdb_span_sel(regclass, text, regoper, tstzspan)
  RETURNS float
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.spanSel($1, $2, $3, $4) $$;
COMMENT ON FUNCTION _mobdb_span_sel(regclass, text, regoper, tstzspan) IS
  'Deprecated, removed in MobilityDB 1.5: use spanSel(regclass, text, regoper, tstzspan)';

CREATE FUNCTION _mobdb_span_joinsel(regclass, text, regclass, text, regoper)
  RETURNS float
  LANGUAGE SQL IMMUTABLE STRICT PARALLEL SAFE
  AS $$ SELECT @extschema@.spanJoinSel($1, $2, $3, $4, $5) $$;
COMMENT ON FUNCTION _mobdb_span_joinsel(regclass, text, regclass, text, regoper) IS
  'Deprecated, removed in MobilityDB 1.5: use spanJoinSel(regclass, text, regclass, text, regoper)';

CREATE FUNCTION taggstate_serialize(internal)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Taggstate_serialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
COMMENT ON FUNCTION taggstate_serialize(internal) IS
  'Deprecated, removed in MobilityDB 1.5: use temporalAggSerialize(internal)';

CREATE FUNCTION taggstate_deserialize(bytea, internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Taggstate_deserialize'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
COMMENT ON FUNCTION taggstate_deserialize(bytea, internal) IS
  'Deprecated, removed in MobilityDB 1.5: use temporalAggDeserialize(bytea, internal)';

CREATE AGGREGATE spanUnion(intspanset) (
  SFUNC = spansetUnionTransition,
  STYPE = internal,
  COMBINEFUNC = spansetUnionCombine,
  FINALFUNC = spansetUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = spansetUnionSerialize,
  DESERIALFUNC = spansetUnionDeserialize,
  PARALLEL = safe
);
COMMENT ON AGGREGATE spanUnion(intspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use spansetUnion(intspanset)';

CREATE AGGREGATE spanUnion(bigintspanset) (
  SFUNC = spansetUnionTransition,
  STYPE = internal,
  COMBINEFUNC = spansetUnionCombine,
  FINALFUNC = spansetUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = spansetUnionSerialize,
  DESERIALFUNC = spansetUnionDeserialize,
  PARALLEL = safe
);
COMMENT ON AGGREGATE spanUnion(bigintspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use spansetUnion(bigintspanset)';

CREATE AGGREGATE spanUnion(floatspanset) (
  SFUNC = spansetUnionTransition,
  STYPE = internal,
  COMBINEFUNC = spansetUnionCombine,
  FINALFUNC = spansetUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = spansetUnionSerialize,
  DESERIALFUNC = spansetUnionDeserialize,
  PARALLEL = safe
);
COMMENT ON AGGREGATE spanUnion(floatspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use spansetUnion(floatspanset)';

CREATE AGGREGATE spanUnion(datespanset) (
  SFUNC = spansetUnionTransition,
  STYPE = internal,
  COMBINEFUNC = spansetUnionCombine,
  FINALFUNC = spansetUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = spansetUnionSerialize,
  DESERIALFUNC = spansetUnionDeserialize,
  PARALLEL = safe
);
COMMENT ON AGGREGATE spanUnion(datespanset) IS
  'Deprecated, removed in MobilityDB 1.5: use spansetUnion(datespanset)';

CREATE AGGREGATE spanUnion(tstzspanset) (
  SFUNC = spansetUnionTransition,
  STYPE = internal,
  COMBINEFUNC = spansetUnionCombine,
  FINALFUNC = spansetUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = spansetUnionSerialize,
  DESERIALFUNC = spansetUnionDeserialize,
  PARALLEL = safe
);
COMMENT ON AGGREGATE spanUnion(tstzspanset) IS
  'Deprecated, removed in MobilityDB 1.5: use spansetUnion(tstzspanset)';

/*****************************************************************************/
