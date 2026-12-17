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
 * @brief R-tree GiST index for temporal JSONB
 */

/******************************************************************************/

CREATE FUNCTION tjsonb_gist_consistent(internal, tjsonb, smallint, oid, internal)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Span_gist_consistent'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tjsonb_gist_compress(internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_gist_compress'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tjsonb_rtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tjsonb_rtree_ops
  DEFAULT FOR TYPE tjsonb USING gist AS
  STORAGE tstzspan,
  -- overlaps
  OPERATOR  3    && (tjsonb, tstzspan),
  OPERATOR  3    && (tjsonb, tstzspanset),
  OPERATOR  3    && (tjsonb, tjsonb),
  -- same
  OPERATOR  6    ~= (tjsonb, tstzspan),
  OPERATOR  6    ~= (tjsonb, tstzspanset),
  OPERATOR  6    ~= (tjsonb, tjsonb),
  -- contains
  OPERATOR  7    #@> (tjsonb, tstzspan),
  OPERATOR  7    #@> (tjsonb, tstzspanset),
  OPERATOR  7    #@> (tjsonb, tjsonb),
  -- contained by
  OPERATOR  8    <@# (tjsonb, tstzspan),
  OPERATOR  8    <@# (tjsonb, tstzspanset),
  OPERATOR  8    <@# (tjsonb, tjsonb),
  -- adjacent
  OPERATOR  17    -|- (tjsonb, tstzspan),
  OPERATOR  17    -|- (tjsonb, tstzspanset),
  OPERATOR  17    -|- (tjsonb, tjsonb),
  -- overlaps or before
  OPERATOR  28    &<# (tjsonb, tstzspan),
  OPERATOR  28    &<# (tjsonb, tstzspanset),
  OPERATOR  28    &<# (tjsonb, tjsonb),
  -- strictly before
  OPERATOR  29    <<# (tjsonb, tstzspan),
  OPERATOR  29    <<# (tjsonb, tstzspanset),
  OPERATOR  29    <<# (tjsonb, tjsonb),
  -- strictly after
  OPERATOR  30    #>> (tjsonb, tstzspan),
  OPERATOR  30    #>> (tjsonb, tstzspanset),
  OPERATOR  30    #>> (tjsonb, tjsonb),
  -- overlaps or after
  OPERATOR  31    #&> (tjsonb, tstzspan),
  OPERATOR  31    #&> (tjsonb, tstzspanset),
  OPERATOR  31    #&> (tjsonb, tjsonb),
  -- ever overlaps
  OPERATOR  36    ?&& (tjsonb, tstzspan),
  OPERATOR  36    ?&& (tjsonb, tstzspanset),
  -- always overlaps
  OPERATOR  37    %&& (tjsonb, tstzspan),
  OPERATOR  37    %&& (tjsonb, tstzspanset),
  -- functions
  FUNCTION  1 tjsonb_gist_consistent(internal, tjsonb, smallint, oid, internal),
  FUNCTION  2 span_gist_union(internal, internal),
  FUNCTION  3 tjsonb_gist_compress(internal),
  FUNCTION  5 span_gist_penalty(internal, internal, internal),
  FUNCTION  6 span_gist_picksplit(internal, internal),
  FUNCTION  7 span_gist_same(tstzspan, tstzspan, internal),
  FUNCTION 11 span_gist_sortsupport(internal);
-- GENERATED-TEMPOPCLASS-END tjsonb_rtree_ops
