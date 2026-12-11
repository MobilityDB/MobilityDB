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
 * @brief Quad-tree and k-d tree SP-GiST indexes for temporal types
 */

/******************************************************************************/

CREATE FUNCTION tbox_spgist_config(internal, internal)
  RETURNS void
  AS 'MODULE_PATHNAME', 'Tbox_spgist_config'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tbox_quadtree_choose(internal, internal)
  RETURNS void
  AS 'MODULE_PATHNAME', 'Tbox_quadtree_choose'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tbox_quadtree_picksplit(internal, internal)
  RETURNS void
  AS 'MODULE_PATHNAME', 'Tbox_quadtree_picksplit'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tbox_quadtree_inner_consistent(internal, internal)
  RETURNS void
  AS 'MODULE_PATHNAME', 'Tbox_quadtree_inner_consistent'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tbox_spgist_leaf_consistent(internal, internal)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Tbox_spgist_leaf_consistent'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tnumber_spgist_compress(internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Tnumber_spgist_compress'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************/

-- GENERATED-BOXOPCLASS-BEGIN tbox_quadtree_ops — tools/codegen/inherited/generate.py from templates/boxopclass.sql.tmpl;
-- DO NOT EDIT BY HAND; edit the template + manifest.d/boxtypes.yaml and re-run.
CREATE OPERATOR CLASS tbox_quadtree_ops
  DEFAULT FOR TYPE tbox USING spgist AS
  -- strictly left
  OPERATOR  1    << (tbox, tbox),
  OPERATOR  1    << (tbox, tint),
  OPERATOR  1    << (tbox, tbigint),
  OPERATOR  1    << (tbox, tfloat),
  -- overlaps or left
  OPERATOR  2    &< (tbox, tbox),
  OPERATOR  2    &< (tbox, tint),
  OPERATOR  2    &< (tbox, tbigint),
  OPERATOR  2    &< (tbox, tfloat),
  -- overlaps
  OPERATOR  3    && (tbox, tbox),
  OPERATOR  3    && (tbox, tint),
  OPERATOR  3    && (tbox, tbigint),
  OPERATOR  3    && (tbox, tfloat),
  -- overlaps or right
  OPERATOR  4    &> (tbox, tbox),
  OPERATOR  4    &> (tbox, tint),
  OPERATOR  4    &> (tbox, tbigint),
  OPERATOR  4    &> (tbox, tfloat),
  -- strictly right
  OPERATOR  5    >> (tbox, tbox),
  OPERATOR  5    >> (tbox, tint),
  OPERATOR  5    >> (tbox, tbigint),
  OPERATOR  5    >> (tbox, tfloat),
  -- same
  OPERATOR  6    ~= (tbox, tbox),
  OPERATOR  6    ~= (tbox, tint),
  OPERATOR  6    ~= (tbox, tbigint),
  OPERATOR  6    ~= (tbox, tfloat),
  -- contains
  OPERATOR  7    @> (tbox, tbox),
  OPERATOR  7    @> (tbox, tint),
  OPERATOR  7    @> (tbox, tbigint),
  OPERATOR  7    @> (tbox, tfloat),
  -- contained by
  OPERATOR  8    <@ (tbox, tbox),
  OPERATOR  8    <@ (tbox, tint),
  OPERATOR  8    <@ (tbox, tbigint),
  OPERATOR  8    <@ (tbox, tfloat),
  -- adjacent
  OPERATOR  17    -|- (tbox, tbox),
  OPERATOR  17    -|- (tbox, tint),
  OPERATOR  17    -|- (tbox, tbigint),
  OPERATOR  17    -|- (tbox, tfloat),
  -- nearest approach distance
  OPERATOR  25    |=| (tbox, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbox, tint) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbox, tbigint) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbox, tfloat) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tbox, tbox),
  OPERATOR  28    &<# (tbox, tint),
  OPERATOR  28    &<# (tbox, tbigint),
  OPERATOR  28    &<# (tbox, tfloat),
  -- strictly before
  OPERATOR  29    <<# (tbox, tbox),
  OPERATOR  29    <<# (tbox, tint),
  OPERATOR  29    <<# (tbox, tbigint),
  OPERATOR  29    <<# (tbox, tfloat),
  -- strictly after
  OPERATOR  30    #>> (tbox, tbox),
  OPERATOR  30    #>> (tbox, tint),
  OPERATOR  30    #>> (tbox, tbigint),
  OPERATOR  30    #>> (tbox, tfloat),
  -- overlaps or after
  OPERATOR  31    #&> (tbox, tbox),
  OPERATOR  31    #&> (tbox, tint),
  OPERATOR  31    #&> (tbox, tbigint),
  OPERATOR  31    #&> (tbox, tfloat),
  -- ever overlaps
  OPERATOR  36    ?&& (tbox, tint),
  OPERATOR  36    ?&& (tbox, tbigint),
  OPERATOR  36    ?&& (tbox, tfloat),
  -- always overlaps
  OPERATOR  37    %&& (tbox, tint),
  OPERATOR  37    %&& (tbox, tbigint),
  OPERATOR  37    %&& (tbox, tfloat),
  -- functions
  FUNCTION  1  tbox_spgist_config(internal, internal),
  FUNCTION  2  tbox_quadtree_choose(internal, internal),
  FUNCTION  3  tbox_quadtree_picksplit(internal, internal),
  FUNCTION  4  tbox_quadtree_inner_consistent(internal, internal),
  FUNCTION  5  tbox_spgist_leaf_consistent(internal, internal);
-- GENERATED-BOXOPCLASS-END tbox_quadtree_ops

/*****************************************************************************/

CREATE FUNCTION tbox_kdtree_choose(internal, internal)
  RETURNS void
  AS 'MODULE_PATHNAME', 'Tbox_kdtree_choose'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tbox_kdtree_picksplit(internal, internal)
  RETURNS void
  AS 'MODULE_PATHNAME', 'Tbox_kdtree_picksplit'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION tbox_kdtree_inner_consistent(internal, internal)
  RETURNS void
  AS 'MODULE_PATHNAME', 'Tbox_kdtree_inner_consistent'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************/

-- GENERATED-BOXOPCLASS-BEGIN tbox_kdtree_ops — tools/codegen/inherited/generate.py from templates/boxopclass.sql.tmpl;
-- DO NOT EDIT BY HAND; edit the template + manifest.d/boxtypes.yaml and re-run.
CREATE OPERATOR CLASS tbox_kdtree_ops
  FOR TYPE tbox USING spgist AS
  -- strictly left
  OPERATOR  1    << (tbox, tbox),
  OPERATOR  1    << (tbox, tint),
  OPERATOR  1    << (tbox, tbigint),
  OPERATOR  1    << (tbox, tfloat),
  -- overlaps or left
  OPERATOR  2    &< (tbox, tbox),
  OPERATOR  2    &< (tbox, tint),
  OPERATOR  2    &< (tbox, tbigint),
  OPERATOR  2    &< (tbox, tfloat),
  -- overlaps
  OPERATOR  3    && (tbox, tbox),
  OPERATOR  3    && (tbox, tint),
  OPERATOR  3    && (tbox, tbigint),
  OPERATOR  3    && (tbox, tfloat),
  -- overlaps or right
  OPERATOR  4    &> (tbox, tbox),
  OPERATOR  4    &> (tbox, tint),
  OPERATOR  4    &> (tbox, tbigint),
  OPERATOR  4    &> (tbox, tfloat),
  -- strictly right
  OPERATOR  5    >> (tbox, tbox),
  OPERATOR  5    >> (tbox, tint),
  OPERATOR  5    >> (tbox, tbigint),
  OPERATOR  5    >> (tbox, tfloat),
  -- same
  OPERATOR  6    ~= (tbox, tbox),
  OPERATOR  6    ~= (tbox, tint),
  OPERATOR  6    ~= (tbox, tbigint),
  OPERATOR  6    ~= (tbox, tfloat),
  -- contains
  OPERATOR  7    @> (tbox, tbox),
  OPERATOR  7    @> (tbox, tint),
  OPERATOR  7    @> (tbox, tbigint),
  OPERATOR  7    @> (tbox, tfloat),
  -- contained by
  OPERATOR  8    <@ (tbox, tbox),
  OPERATOR  8    <@ (tbox, tint),
  OPERATOR  8    <@ (tbox, tbigint),
  OPERATOR  8    <@ (tbox, tfloat),
  -- adjacent
  OPERATOR  17    -|- (tbox, tbox),
  OPERATOR  17    -|- (tbox, tint),
  OPERATOR  17    -|- (tbox, tbigint),
  OPERATOR  17    -|- (tbox, tfloat),
  -- nearest approach distance
  OPERATOR  25    |=| (tbox, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbox, tint) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbox, tbigint) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbox, tfloat) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tbox, tbox),
  OPERATOR  28    &<# (tbox, tint),
  OPERATOR  28    &<# (tbox, tbigint),
  OPERATOR  28    &<# (tbox, tfloat),
  -- strictly before
  OPERATOR  29    <<# (tbox, tbox),
  OPERATOR  29    <<# (tbox, tint),
  OPERATOR  29    <<# (tbox, tbigint),
  OPERATOR  29    <<# (tbox, tfloat),
  -- strictly after
  OPERATOR  30    #>> (tbox, tbox),
  OPERATOR  30    #>> (tbox, tint),
  OPERATOR  30    #>> (tbox, tbigint),
  OPERATOR  30    #>> (tbox, tfloat),
  -- overlaps or after
  OPERATOR  31    #&> (tbox, tbox),
  OPERATOR  31    #&> (tbox, tint),
  OPERATOR  31    #&> (tbox, tbigint),
  OPERATOR  31    #&> (tbox, tfloat),
  -- ever overlaps
  OPERATOR  36    ?&& (tbox, tint),
  OPERATOR  36    ?&& (tbox, tbigint),
  OPERATOR  36    ?&& (tbox, tfloat),
  -- always overlaps
  OPERATOR  37    %&& (tbox, tint),
  OPERATOR  37    %&& (tbox, tbigint),
  OPERATOR  37    %&& (tbox, tfloat),
  -- functions
  FUNCTION  1  tbox_spgist_config(internal, internal),
  FUNCTION  2  tbox_kdtree_choose(internal, internal),
  FUNCTION  3  tbox_kdtree_picksplit(internal, internal),
  FUNCTION  4  tbox_kdtree_inner_consistent(internal, internal),
  FUNCTION  5  tbox_spgist_leaf_consistent(internal, internal);
-- GENERATED-BOXOPCLASS-END tbox_kdtree_ops

/******************************************************************************/

CREATE FUNCTION temporal_spgist_compress(internal)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Temporal_spgist_compress'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tbool_quadtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tbool_quadtree_ops
  DEFAULT FOR TYPE tbool USING spgist AS
  -- overlaps
  OPERATOR  3    && (tbool, tstzspan),
  OPERATOR  3    && (tbool, tstzspanset),
  OPERATOR  3    && (tbool, tbool),
  -- same
  OPERATOR  6    ~= (tbool, tstzspan),
  OPERATOR  6    ~= (tbool, tstzspanset),
  OPERATOR  6    ~= (tbool, tbool),
  -- contains
  OPERATOR  7    @> (tbool, tstzspan),
  OPERATOR  7    @> (tbool, tstzspanset),
  OPERATOR  7    @> (tbool, tbool),
  -- contained by
  OPERATOR  8    <@ (tbool, tstzspan),
  OPERATOR  8    <@ (tbool, tstzspanset),
  OPERATOR  8    <@ (tbool, tbool),
  -- adjacent
  OPERATOR  17    -|- (tbool, tstzspan),
  OPERATOR  17    -|- (tbool, tstzspanset),
  OPERATOR  17    -|- (tbool, tbool),
  -- overlaps or before
  OPERATOR  28    &<# (tbool, tstzspan),
  OPERATOR  28    &<# (tbool, tstzspanset),
  OPERATOR  28    &<# (tbool, tbool),
  -- strictly before
  OPERATOR  29    <<# (tbool, tstzspan),
  OPERATOR  29    <<# (tbool, tstzspanset),
  OPERATOR  29    <<# (tbool, tbool),
  -- strictly after
  OPERATOR  30    #>> (tbool, tstzspan),
  OPERATOR  30    #>> (tbool, tstzspanset),
  OPERATOR  30    #>> (tbool, tbool),
  -- overlaps or after
  OPERATOR  31    #&> (tbool, tstzspan),
  OPERATOR  31    #&> (tbool, tstzspanset),
  OPERATOR  31    #&> (tbool, tbool),
  -- ever overlaps
  OPERATOR  36    ?&& (tbool, tstzspan),
  OPERATOR  36    ?&& (tbool, tstzspanset),
  -- always overlaps
  OPERATOR  37    %&& (tbool, tstzspan),
  OPERATOR  37    %&& (tbool, tstzspanset),
  -- functions
  FUNCTION  1 tstzspan_spgist_config(internal, internal),
  FUNCTION  2 span_quadtree_choose(internal, internal),
  FUNCTION  3 span_quadtree_picksplit(internal, internal),
  FUNCTION  4 span_quadtree_inner_consistent(internal, internal),
  FUNCTION  5 span_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 temporal_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tbool_quadtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tbool_kdtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tbool_kdtree_ops
  FOR TYPE tbool USING spgist AS
  -- overlaps
  OPERATOR  3    && (tbool, tstzspan),
  OPERATOR  3    && (tbool, tstzspanset),
  OPERATOR  3    && (tbool, tbool),
  -- same
  OPERATOR  6    ~= (tbool, tstzspan),
  OPERATOR  6    ~= (tbool, tstzspanset),
  OPERATOR  6    ~= (tbool, tbool),
  -- contains
  OPERATOR  7    @> (tbool, tstzspan),
  OPERATOR  7    @> (tbool, tstzspanset),
  OPERATOR  7    @> (tbool, tbool),
  -- contained by
  OPERATOR  8    <@ (tbool, tstzspan),
  OPERATOR  8    <@ (tbool, tstzspanset),
  OPERATOR  8    <@ (tbool, tbool),
  -- adjacent
  OPERATOR  17    -|- (tbool, tstzspan),
  OPERATOR  17    -|- (tbool, tstzspanset),
  OPERATOR  17    -|- (tbool, tbool),
  -- overlaps or before
  OPERATOR  28    &<# (tbool, tstzspan),
  OPERATOR  28    &<# (tbool, tstzspanset),
  OPERATOR  28    &<# (tbool, tbool),
  -- strictly before
  OPERATOR  29    <<# (tbool, tstzspan),
  OPERATOR  29    <<# (tbool, tstzspanset),
  OPERATOR  29    <<# (tbool, tbool),
  -- strictly after
  OPERATOR  30    #>> (tbool, tstzspan),
  OPERATOR  30    #>> (tbool, tstzspanset),
  OPERATOR  30    #>> (tbool, tbool),
  -- overlaps or after
  OPERATOR  31    #&> (tbool, tstzspan),
  OPERATOR  31    #&> (tbool, tstzspanset),
  OPERATOR  31    #&> (tbool, tbool),
  -- ever overlaps
  OPERATOR  36    ?&& (tbool, tstzspan),
  OPERATOR  36    ?&& (tbool, tstzspanset),
  -- always overlaps
  OPERATOR  37    %&& (tbool, tstzspan),
  OPERATOR  37    %&& (tbool, tstzspanset),
  -- functions
  FUNCTION  1 tstzspan_spgist_config(internal, internal),
  FUNCTION  2 span_kdtree_choose(internal, internal),
  FUNCTION  3 span_kdtree_picksplit(internal, internal),
  FUNCTION  4 span_kdtree_inner_consistent(internal, internal),
  FUNCTION  5 span_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 temporal_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tbool_kdtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tint_quadtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tint_quadtree_ops
  DEFAULT FOR TYPE tint USING spgist AS
  -- strictly left
  OPERATOR  1    << (tint, intspan),
  OPERATOR  1    << (tint, tbox),
  OPERATOR  1    << (tint, tint),
  -- overlaps or left
  OPERATOR  2    &< (tint, intspan),
  OPERATOR  2    &< (tint, tbox),
  OPERATOR  2    &< (tint, tint),
  -- overlaps
  OPERATOR  3    && (tint, tstzspan),
  OPERATOR  3    && (tint, tstzspanset),
  OPERATOR  3    && (tint, intspan),
  OPERATOR  3    && (tint, tbox),
  OPERATOR  3    && (tint, tint),
  -- overlaps or right
  OPERATOR  4    &> (tint, intspan),
  OPERATOR  4    &> (tint, tbox),
  OPERATOR  4    &> (tint, tint),
  -- strictly right
  OPERATOR  5    >> (tint, intspan),
  OPERATOR  5    >> (tint, tbox),
  OPERATOR  5    >> (tint, tint),
  -- same
  OPERATOR  6    ~= (tint, tstzspan),
  OPERATOR  6    ~= (tint, tstzspanset),
  OPERATOR  6    ~= (tint, intspan),
  OPERATOR  6    ~= (tint, tbox),
  OPERATOR  6    ~= (tint, tint),
  -- contains
  OPERATOR  7    @> (tint, tstzspan),
  OPERATOR  7    @> (tint, tstzspanset),
  OPERATOR  7    @> (tint, intspan),
  OPERATOR  7    @> (tint, tbox),
  OPERATOR  7    @> (tint, tint),
  -- contained by
  OPERATOR  8    <@ (tint, tstzspan),
  OPERATOR  8    <@ (tint, tstzspanset),
  OPERATOR  8    <@ (tint, intspan),
  OPERATOR  8    <@ (tint, tbox),
  OPERATOR  8    <@ (tint, tint),
  -- adjacent
  OPERATOR  17    -|- (tint, tstzspan),
  OPERATOR  17    -|- (tint, tstzspanset),
  OPERATOR  17    -|- (tint, intspan),
  OPERATOR  17    -|- (tint, tbox),
  OPERATOR  17    -|- (tint, tint),
  -- nearest approach distance
  OPERATOR  25    |=| (tint, intspan) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tint, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tint, tint) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tint, tstzspan),
  OPERATOR  28    &<# (tint, tstzspanset),
  OPERATOR  28    &<# (tint, tbox),
  OPERATOR  28    &<# (tint, tint),
  -- strictly before
  OPERATOR  29    <<# (tint, tstzspan),
  OPERATOR  29    <<# (tint, tstzspanset),
  OPERATOR  29    <<# (tint, tbox),
  OPERATOR  29    <<# (tint, tint),
  -- strictly after
  OPERATOR  30    #>> (tint, tstzspan),
  OPERATOR  30    #>> (tint, tstzspanset),
  OPERATOR  30    #>> (tint, tbox),
  OPERATOR  30    #>> (tint, tint),
  -- overlaps or after
  OPERATOR  31    #&> (tint, tstzspan),
  OPERATOR  31    #&> (tint, tstzspanset),
  OPERATOR  31    #&> (tint, tbox),
  OPERATOR  31    #&> (tint, tint),
  -- ever overlaps
  OPERATOR  36    ?&& (tint, tbox),
  -- always overlaps
  OPERATOR  37    %&& (tint, tbox),
  -- functions
  FUNCTION  1 tbox_spgist_config(internal, internal),
  FUNCTION  2 tbox_quadtree_choose(internal, internal),
  FUNCTION  3 tbox_quadtree_picksplit(internal, internal),
  FUNCTION  4 tbox_quadtree_inner_consistent(internal, internal),
  FUNCTION  5 tbox_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 tnumber_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tint_quadtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tint_kdtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tint_kdtree_ops
  FOR TYPE tint USING spgist AS
  -- strictly left
  OPERATOR  1    << (tint, intspan),
  OPERATOR  1    << (tint, tbox),
  OPERATOR  1    << (tint, tint),
  -- overlaps or left
  OPERATOR  2    &< (tint, intspan),
  OPERATOR  2    &< (tint, tbox),
  OPERATOR  2    &< (tint, tint),
  -- overlaps
  OPERATOR  3    && (tint, tstzspan),
  OPERATOR  3    && (tint, tstzspanset),
  OPERATOR  3    && (tint, intspan),
  OPERATOR  3    && (tint, tbox),
  OPERATOR  3    && (tint, tint),
  -- overlaps or right
  OPERATOR  4    &> (tint, intspan),
  OPERATOR  4    &> (tint, tbox),
  OPERATOR  4    &> (tint, tint),
  -- strictly right
  OPERATOR  5    >> (tint, intspan),
  OPERATOR  5    >> (tint, tbox),
  OPERATOR  5    >> (tint, tint),
  -- same
  OPERATOR  6    ~= (tint, tstzspan),
  OPERATOR  6    ~= (tint, tstzspanset),
  OPERATOR  6    ~= (tint, intspan),
  OPERATOR  6    ~= (tint, tbox),
  OPERATOR  6    ~= (tint, tint),
  -- contains
  OPERATOR  7    @> (tint, tstzspan),
  OPERATOR  7    @> (tint, tstzspanset),
  OPERATOR  7    @> (tint, intspan),
  OPERATOR  7    @> (tint, tbox),
  OPERATOR  7    @> (tint, tint),
  -- contained by
  OPERATOR  8    <@ (tint, tstzspan),
  OPERATOR  8    <@ (tint, tstzspanset),
  OPERATOR  8    <@ (tint, intspan),
  OPERATOR  8    <@ (tint, tbox),
  OPERATOR  8    <@ (tint, tint),
  -- adjacent
  OPERATOR  17    -|- (tint, tstzspan),
  OPERATOR  17    -|- (tint, tstzspanset),
  OPERATOR  17    -|- (tint, intspan),
  OPERATOR  17    -|- (tint, tbox),
  OPERATOR  17    -|- (tint, tint),
  -- nearest approach distance
  OPERATOR  25    |=| (tint, intspan) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tint, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tint, tint) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tint, tstzspan),
  OPERATOR  28    &<# (tint, tstzspanset),
  OPERATOR  28    &<# (tint, tbox),
  OPERATOR  28    &<# (tint, tint),
  -- strictly before
  OPERATOR  29    <<# (tint, tstzspan),
  OPERATOR  29    <<# (tint, tstzspanset),
  OPERATOR  29    <<# (tint, tbox),
  OPERATOR  29    <<# (tint, tint),
  -- strictly after
  OPERATOR  30    #>> (tint, tstzspan),
  OPERATOR  30    #>> (tint, tstzspanset),
  OPERATOR  30    #>> (tint, tbox),
  OPERATOR  30    #>> (tint, tint),
  -- overlaps or after
  OPERATOR  31    #&> (tint, tstzspan),
  OPERATOR  31    #&> (tint, tstzspanset),
  OPERATOR  31    #&> (tint, tbox),
  OPERATOR  31    #&> (tint, tint),
  -- ever overlaps
  OPERATOR  36    ?&& (tint, tbox),
  -- always overlaps
  OPERATOR  37    %&& (tint, tbox),
  -- functions
  FUNCTION  1 tbox_spgist_config(internal, internal),
  FUNCTION  2 tbox_kdtree_choose(internal, internal),
  FUNCTION  3 tbox_kdtree_picksplit(internal, internal),
  FUNCTION  4 tbox_kdtree_inner_consistent(internal, internal),
  FUNCTION  5 tbox_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 tnumber_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tint_kdtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tbigint_quadtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tbigint_quadtree_ops
  DEFAULT FOR TYPE tbigint USING spgist AS
  -- strictly left
  OPERATOR  1    << (tbigint, bigintspan),
  OPERATOR  1    << (tbigint, tbox),
  OPERATOR  1    << (tbigint, tbigint),
  -- overlaps or left
  OPERATOR  2    &< (tbigint, bigintspan),
  OPERATOR  2    &< (tbigint, tbox),
  OPERATOR  2    &< (tbigint, tbigint),
  -- overlaps
  OPERATOR  3    && (tbigint, tstzspan),
  OPERATOR  3    && (tbigint, tstzspanset),
  OPERATOR  3    && (tbigint, bigintspan),
  OPERATOR  3    && (tbigint, tbox),
  OPERATOR  3    && (tbigint, tbigint),
  -- overlaps or right
  OPERATOR  4    &> (tbigint, bigintspan),
  OPERATOR  4    &> (tbigint, tbox),
  OPERATOR  4    &> (tbigint, tbigint),
  -- strictly right
  OPERATOR  5    >> (tbigint, bigintspan),
  OPERATOR  5    >> (tbigint, tbox),
  OPERATOR  5    >> (tbigint, tbigint),
  -- same
  OPERATOR  6    ~= (tbigint, tstzspan),
  OPERATOR  6    ~= (tbigint, tstzspanset),
  OPERATOR  6    ~= (tbigint, bigintspan),
  OPERATOR  6    ~= (tbigint, tbox),
  OPERATOR  6    ~= (tbigint, tbigint),
  -- contains
  OPERATOR  7    @> (tbigint, tstzspan),
  OPERATOR  7    @> (tbigint, tstzspanset),
  OPERATOR  7    @> (tbigint, bigintspan),
  OPERATOR  7    @> (tbigint, tbox),
  OPERATOR  7    @> (tbigint, tbigint),
  -- contained by
  OPERATOR  8    <@ (tbigint, tstzspan),
  OPERATOR  8    <@ (tbigint, tstzspanset),
  OPERATOR  8    <@ (tbigint, bigintspan),
  OPERATOR  8    <@ (tbigint, tbox),
  OPERATOR  8    <@ (tbigint, tbigint),
  -- adjacent
  OPERATOR  17    -|- (tbigint, tstzspan),
  OPERATOR  17    -|- (tbigint, tstzspanset),
  OPERATOR  17    -|- (tbigint, bigintspan),
  OPERATOR  17    -|- (tbigint, tbox),
  OPERATOR  17    -|- (tbigint, tbigint),
  -- nearest approach distance
  OPERATOR  25    |=| (tbigint, bigintspan) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbigint, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbigint, tbigint) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tbigint, tstzspan),
  OPERATOR  28    &<# (tbigint, tstzspanset),
  OPERATOR  28    &<# (tbigint, tbox),
  OPERATOR  28    &<# (tbigint, tbigint),
  -- strictly before
  OPERATOR  29    <<# (tbigint, tstzspan),
  OPERATOR  29    <<# (tbigint, tstzspanset),
  OPERATOR  29    <<# (tbigint, tbox),
  OPERATOR  29    <<# (tbigint, tbigint),
  -- strictly after
  OPERATOR  30    #>> (tbigint, tstzspan),
  OPERATOR  30    #>> (tbigint, tstzspanset),
  OPERATOR  30    #>> (tbigint, tbox),
  OPERATOR  30    #>> (tbigint, tbigint),
  -- overlaps or after
  OPERATOR  31    #&> (tbigint, tstzspan),
  OPERATOR  31    #&> (tbigint, tstzspanset),
  OPERATOR  31    #&> (tbigint, tbox),
  OPERATOR  31    #&> (tbigint, tbigint),
  -- ever overlaps
  OPERATOR  36    ?&& (tbigint, tbox),
  -- always overlaps
  OPERATOR  37    %&& (tbigint, tbox),
  -- functions
  FUNCTION  1 tbox_spgist_config(internal, internal),
  FUNCTION  2 tbox_quadtree_choose(internal, internal),
  FUNCTION  3 tbox_quadtree_picksplit(internal, internal),
  FUNCTION  4 tbox_quadtree_inner_consistent(internal, internal),
  FUNCTION  5 tbox_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 tnumber_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tbigint_quadtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tbigint_kdtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tbigint_kdtree_ops
  FOR TYPE tbigint USING spgist AS
  -- strictly left
  OPERATOR  1    << (tbigint, bigintspan),
  OPERATOR  1    << (tbigint, tbox),
  OPERATOR  1    << (tbigint, tbigint),
  -- overlaps or left
  OPERATOR  2    &< (tbigint, bigintspan),
  OPERATOR  2    &< (tbigint, tbox),
  OPERATOR  2    &< (tbigint, tbigint),
  -- overlaps
  OPERATOR  3    && (tbigint, tstzspan),
  OPERATOR  3    && (tbigint, tstzspanset),
  OPERATOR  3    && (tbigint, bigintspan),
  OPERATOR  3    && (tbigint, tbox),
  OPERATOR  3    && (tbigint, tbigint),
  -- overlaps or right
  OPERATOR  4    &> (tbigint, bigintspan),
  OPERATOR  4    &> (tbigint, tbox),
  OPERATOR  4    &> (tbigint, tbigint),
  -- strictly right
  OPERATOR  5    >> (tbigint, bigintspan),
  OPERATOR  5    >> (tbigint, tbox),
  OPERATOR  5    >> (tbigint, tbigint),
  -- same
  OPERATOR  6    ~= (tbigint, tstzspan),
  OPERATOR  6    ~= (tbigint, tstzspanset),
  OPERATOR  6    ~= (tbigint, bigintspan),
  OPERATOR  6    ~= (tbigint, tbox),
  OPERATOR  6    ~= (tbigint, tbigint),
  -- contains
  OPERATOR  7    @> (tbigint, tstzspan),
  OPERATOR  7    @> (tbigint, tstzspanset),
  OPERATOR  7    @> (tbigint, bigintspan),
  OPERATOR  7    @> (tbigint, tbox),
  OPERATOR  7    @> (tbigint, tbigint),
  -- contained by
  OPERATOR  8    <@ (tbigint, tstzspan),
  OPERATOR  8    <@ (tbigint, tstzspanset),
  OPERATOR  8    <@ (tbigint, bigintspan),
  OPERATOR  8    <@ (tbigint, tbox),
  OPERATOR  8    <@ (tbigint, tbigint),
  -- adjacent
  OPERATOR  17    -|- (tbigint, tstzspan),
  OPERATOR  17    -|- (tbigint, tstzspanset),
  OPERATOR  17    -|- (tbigint, bigintspan),
  OPERATOR  17    -|- (tbigint, tbox),
  OPERATOR  17    -|- (tbigint, tbigint),
  -- nearest approach distance
  OPERATOR  25    |=| (tbigint, bigintspan) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbigint, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tbigint, tbigint) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tbigint, tstzspan),
  OPERATOR  28    &<# (tbigint, tstzspanset),
  OPERATOR  28    &<# (tbigint, tbox),
  OPERATOR  28    &<# (tbigint, tbigint),
  -- strictly before
  OPERATOR  29    <<# (tbigint, tstzspan),
  OPERATOR  29    <<# (tbigint, tstzspanset),
  OPERATOR  29    <<# (tbigint, tbox),
  OPERATOR  29    <<# (tbigint, tbigint),
  -- strictly after
  OPERATOR  30    #>> (tbigint, tstzspan),
  OPERATOR  30    #>> (tbigint, tstzspanset),
  OPERATOR  30    #>> (tbigint, tbox),
  OPERATOR  30    #>> (tbigint, tbigint),
  -- overlaps or after
  OPERATOR  31    #&> (tbigint, tstzspan),
  OPERATOR  31    #&> (tbigint, tstzspanset),
  OPERATOR  31    #&> (tbigint, tbox),
  OPERATOR  31    #&> (tbigint, tbigint),
  -- ever overlaps
  OPERATOR  36    ?&& (tbigint, tbox),
  -- always overlaps
  OPERATOR  37    %&& (tbigint, tbox),
  -- functions
  FUNCTION  1 tbox_spgist_config(internal, internal),
  FUNCTION  2 tbox_kdtree_choose(internal, internal),
  FUNCTION  3 tbox_kdtree_picksplit(internal, internal),
  FUNCTION  4 tbox_kdtree_inner_consistent(internal, internal),
  FUNCTION  5 tbox_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 tnumber_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tbigint_kdtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tfloat_quadtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tfloat_quadtree_ops
  DEFAULT FOR TYPE tfloat USING spgist AS
  -- strictly left
  OPERATOR  1    << (tfloat, floatspan),
  OPERATOR  1    << (tfloat, tbox),
  OPERATOR  1    << (tfloat, tfloat),
  -- overlaps or left
  OPERATOR  2    &< (tfloat, floatspan),
  OPERATOR  2    &< (tfloat, tbox),
  OPERATOR  2    &< (tfloat, tfloat),
  -- overlaps
  OPERATOR  3    && (tfloat, tstzspan),
  OPERATOR  3    && (tfloat, tstzspanset),
  OPERATOR  3    && (tfloat, floatspan),
  OPERATOR  3    && (tfloat, tbox),
  OPERATOR  3    && (tfloat, tfloat),
  -- overlaps or right
  OPERATOR  4    &> (tfloat, floatspan),
  OPERATOR  4    &> (tfloat, tbox),
  OPERATOR  4    &> (tfloat, tfloat),
  -- strictly right
  OPERATOR  5    >> (tfloat, floatspan),
  OPERATOR  5    >> (tfloat, tbox),
  OPERATOR  5    >> (tfloat, tfloat),
  -- same
  OPERATOR  6    ~= (tfloat, tstzspan),
  OPERATOR  6    ~= (tfloat, tstzspanset),
  OPERATOR  6    ~= (tfloat, floatspan),
  OPERATOR  6    ~= (tfloat, tbox),
  OPERATOR  6    ~= (tfloat, tfloat),
  -- contains
  OPERATOR  7    @> (tfloat, tstzspan),
  OPERATOR  7    @> (tfloat, tstzspanset),
  OPERATOR  7    @> (tfloat, floatspan),
  OPERATOR  7    @> (tfloat, tbox),
  OPERATOR  7    @> (tfloat, tfloat),
  -- contained by
  OPERATOR  8    <@ (tfloat, tstzspan),
  OPERATOR  8    <@ (tfloat, tstzspanset),
  OPERATOR  8    <@ (tfloat, floatspan),
  OPERATOR  8    <@ (tfloat, tbox),
  OPERATOR  8    <@ (tfloat, tfloat),
  -- adjacent
  OPERATOR  17    -|- (tfloat, tstzspan),
  OPERATOR  17    -|- (tfloat, tstzspanset),
  OPERATOR  17    -|- (tfloat, floatspan),
  OPERATOR  17    -|- (tfloat, tbox),
  OPERATOR  17    -|- (tfloat, tfloat),
  -- nearest approach distance
  OPERATOR  25    |=| (tfloat, floatspan) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tfloat, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tfloat, tfloat) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tfloat, tstzspan),
  OPERATOR  28    &<# (tfloat, tstzspanset),
  OPERATOR  28    &<# (tfloat, tbox),
  OPERATOR  28    &<# (tfloat, tfloat),
  -- strictly before
  OPERATOR  29    <<# (tfloat, tstzspan),
  OPERATOR  29    <<# (tfloat, tstzspanset),
  OPERATOR  29    <<# (tfloat, tbox),
  OPERATOR  29    <<# (tfloat, tfloat),
  -- strictly after
  OPERATOR  30    #>> (tfloat, tstzspan),
  OPERATOR  30    #>> (tfloat, tstzspanset),
  OPERATOR  30    #>> (tfloat, tbox),
  OPERATOR  30    #>> (tfloat, tfloat),
  -- overlaps or after
  OPERATOR  31    #&> (tfloat, tstzspan),
  OPERATOR  31    #&> (tfloat, tstzspanset),
  OPERATOR  31    #&> (tfloat, tbox),
  OPERATOR  31    #&> (tfloat, tfloat),
  -- ever overlaps
  OPERATOR  36    ?&& (tfloat, tbox),
  -- always overlaps
  OPERATOR  37    %&& (tfloat, tbox),
  -- functions
  FUNCTION  1 tbox_spgist_config(internal, internal),
  FUNCTION  2 tbox_quadtree_choose(internal, internal),
  FUNCTION  3 tbox_quadtree_picksplit(internal, internal),
  FUNCTION  4 tbox_quadtree_inner_consistent(internal, internal),
  FUNCTION  5 tbox_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 tnumber_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tfloat_quadtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN tfloat_kdtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS tfloat_kdtree_ops
  FOR TYPE tfloat USING spgist AS
  -- strictly left
  OPERATOR  1    << (tfloat, floatspan),
  OPERATOR  1    << (tfloat, tbox),
  OPERATOR  1    << (tfloat, tfloat),
  -- overlaps or left
  OPERATOR  2    &< (tfloat, floatspan),
  OPERATOR  2    &< (tfloat, tbox),
  OPERATOR  2    &< (tfloat, tfloat),
  -- overlaps
  OPERATOR  3    && (tfloat, tstzspan),
  OPERATOR  3    && (tfloat, tstzspanset),
  OPERATOR  3    && (tfloat, floatspan),
  OPERATOR  3    && (tfloat, tbox),
  OPERATOR  3    && (tfloat, tfloat),
  -- overlaps or right
  OPERATOR  4    &> (tfloat, floatspan),
  OPERATOR  4    &> (tfloat, tbox),
  OPERATOR  4    &> (tfloat, tfloat),
  -- strictly right
  OPERATOR  5    >> (tfloat, floatspan),
  OPERATOR  5    >> (tfloat, tbox),
  OPERATOR  5    >> (tfloat, tfloat),
  -- same
  OPERATOR  6    ~= (tfloat, tstzspan),
  OPERATOR  6    ~= (tfloat, tstzspanset),
  OPERATOR  6    ~= (tfloat, floatspan),
  OPERATOR  6    ~= (tfloat, tbox),
  OPERATOR  6    ~= (tfloat, tfloat),
  -- contains
  OPERATOR  7    @> (tfloat, tstzspan),
  OPERATOR  7    @> (tfloat, tstzspanset),
  OPERATOR  7    @> (tfloat, floatspan),
  OPERATOR  7    @> (tfloat, tbox),
  OPERATOR  7    @> (tfloat, tfloat),
  -- contained by
  OPERATOR  8    <@ (tfloat, tstzspan),
  OPERATOR  8    <@ (tfloat, tstzspanset),
  OPERATOR  8    <@ (tfloat, floatspan),
  OPERATOR  8    <@ (tfloat, tbox),
  OPERATOR  8    <@ (tfloat, tfloat),
  -- adjacent
  OPERATOR  17    -|- (tfloat, tstzspan),
  OPERATOR  17    -|- (tfloat, tstzspanset),
  OPERATOR  17    -|- (tfloat, floatspan),
  OPERATOR  17    -|- (tfloat, tbox),
  OPERATOR  17    -|- (tfloat, tfloat),
  -- nearest approach distance
  OPERATOR  25    |=| (tfloat, floatspan) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tfloat, tbox) FOR ORDER BY pg_catalog.float_ops,
  OPERATOR  25    |=| (tfloat, tfloat) FOR ORDER BY pg_catalog.float_ops,
  -- overlaps or before
  OPERATOR  28    &<# (tfloat, tstzspan),
  OPERATOR  28    &<# (tfloat, tstzspanset),
  OPERATOR  28    &<# (tfloat, tbox),
  OPERATOR  28    &<# (tfloat, tfloat),
  -- strictly before
  OPERATOR  29    <<# (tfloat, tstzspan),
  OPERATOR  29    <<# (tfloat, tstzspanset),
  OPERATOR  29    <<# (tfloat, tbox),
  OPERATOR  29    <<# (tfloat, tfloat),
  -- strictly after
  OPERATOR  30    #>> (tfloat, tstzspan),
  OPERATOR  30    #>> (tfloat, tstzspanset),
  OPERATOR  30    #>> (tfloat, tbox),
  OPERATOR  30    #>> (tfloat, tfloat),
  -- overlaps or after
  OPERATOR  31    #&> (tfloat, tstzspan),
  OPERATOR  31    #&> (tfloat, tstzspanset),
  OPERATOR  31    #&> (tfloat, tbox),
  OPERATOR  31    #&> (tfloat, tfloat),
  -- ever overlaps
  OPERATOR  36    ?&& (tfloat, tbox),
  -- always overlaps
  OPERATOR  37    %&& (tfloat, tbox),
  -- functions
  FUNCTION  1 tbox_spgist_config(internal, internal),
  FUNCTION  2 tbox_kdtree_choose(internal, internal),
  FUNCTION  3 tbox_kdtree_picksplit(internal, internal),
  FUNCTION  4 tbox_kdtree_inner_consistent(internal, internal),
  FUNCTION  5 tbox_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 tnumber_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END tfloat_kdtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN ttext_quadtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS ttext_quadtree_ops
  DEFAULT FOR TYPE ttext USING spgist AS
  -- overlaps
  OPERATOR  3    && (ttext, tstzspan),
  OPERATOR  3    && (ttext, tstzspanset),
  OPERATOR  3    && (ttext, ttext),
  -- same
  OPERATOR  6    ~= (ttext, tstzspan),
  OPERATOR  6    ~= (ttext, tstzspanset),
  OPERATOR  6    ~= (ttext, ttext),
  -- contains
  OPERATOR  7    @> (ttext, tstzspan),
  OPERATOR  7    @> (ttext, tstzspanset),
  OPERATOR  7    @> (ttext, ttext),
  -- contained by
  OPERATOR  8    <@ (ttext, tstzspan),
  OPERATOR  8    <@ (ttext, tstzspanset),
  OPERATOR  8    <@ (ttext, ttext),
  -- adjacent
  OPERATOR  17    -|- (ttext, tstzspan),
  OPERATOR  17    -|- (ttext, tstzspanset),
  OPERATOR  17    -|- (ttext, ttext),
  -- overlaps or before
  OPERATOR  28    &<# (ttext, tstzspan),
  OPERATOR  28    &<# (ttext, tstzspanset),
  OPERATOR  28    &<# (ttext, ttext),
  -- strictly before
  OPERATOR  29    <<# (ttext, tstzspan),
  OPERATOR  29    <<# (ttext, tstzspanset),
  OPERATOR  29    <<# (ttext, ttext),
  -- strictly after
  OPERATOR  30    #>> (ttext, tstzspan),
  OPERATOR  30    #>> (ttext, tstzspanset),
  OPERATOR  30    #>> (ttext, ttext),
  -- overlaps or after
  OPERATOR  31    #&> (ttext, tstzspan),
  OPERATOR  31    #&> (ttext, tstzspanset),
  OPERATOR  31    #&> (ttext, ttext),
  -- ever overlaps
  OPERATOR  36    ?&& (ttext, tstzspan),
  OPERATOR  36    ?&& (ttext, tstzspanset),
  -- always overlaps
  OPERATOR  37    %&& (ttext, tstzspan),
  OPERATOR  37    %&& (ttext, tstzspanset),
  -- functions
  FUNCTION  1 tstzspan_spgist_config(internal, internal),
  FUNCTION  2 span_quadtree_choose(internal, internal),
  FUNCTION  3 span_quadtree_picksplit(internal, internal),
  FUNCTION  4 span_quadtree_inner_consistent(internal, internal),
  FUNCTION  5 span_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 temporal_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END ttext_quadtree_ops

/******************************************************************************/

-- GENERATED-TEMPOPCLASS-BEGIN ttext_kdtree_ops — tools/codegen/inherited/generate.py;
-- DO NOT EDIT BY HAND; edit manifest.d/boxtypes.yaml or manifest.d/subtypes.yaml and re-run.
CREATE OPERATOR CLASS ttext_kdtree_ops
  FOR TYPE ttext USING spgist AS
  -- overlaps
  OPERATOR  3    && (ttext, tstzspan),
  OPERATOR  3    && (ttext, tstzspanset),
  OPERATOR  3    && (ttext, ttext),
  -- same
  OPERATOR  6    ~= (ttext, tstzspan),
  OPERATOR  6    ~= (ttext, tstzspanset),
  OPERATOR  6    ~= (ttext, ttext),
  -- contains
  OPERATOR  7    @> (ttext, tstzspan),
  OPERATOR  7    @> (ttext, tstzspanset),
  OPERATOR  7    @> (ttext, ttext),
  -- contained by
  OPERATOR  8    <@ (ttext, tstzspan),
  OPERATOR  8    <@ (ttext, tstzspanset),
  OPERATOR  8    <@ (ttext, ttext),
  -- adjacent
  OPERATOR  17    -|- (ttext, tstzspan),
  OPERATOR  17    -|- (ttext, tstzspanset),
  OPERATOR  17    -|- (ttext, ttext),
  -- overlaps or before
  OPERATOR  28    &<# (ttext, tstzspan),
  OPERATOR  28    &<# (ttext, tstzspanset),
  OPERATOR  28    &<# (ttext, ttext),
  -- strictly before
  OPERATOR  29    <<# (ttext, tstzspan),
  OPERATOR  29    <<# (ttext, tstzspanset),
  OPERATOR  29    <<# (ttext, ttext),
  -- strictly after
  OPERATOR  30    #>> (ttext, tstzspan),
  OPERATOR  30    #>> (ttext, tstzspanset),
  OPERATOR  30    #>> (ttext, ttext),
  -- overlaps or after
  OPERATOR  31    #&> (ttext, tstzspan),
  OPERATOR  31    #&> (ttext, tstzspanset),
  OPERATOR  31    #&> (ttext, ttext),
  -- ever overlaps
  OPERATOR  36    ?&& (ttext, tstzspan),
  OPERATOR  36    ?&& (ttext, tstzspanset),
  -- always overlaps
  OPERATOR  37    %&& (ttext, tstzspan),
  OPERATOR  37    %&& (ttext, tstzspanset),
  -- functions
  FUNCTION  1 tstzspan_spgist_config(internal, internal),
  FUNCTION  2 span_kdtree_choose(internal, internal),
  FUNCTION  3 span_kdtree_picksplit(internal, internal),
  FUNCTION  4 span_kdtree_inner_consistent(internal, internal),
  FUNCTION  5 span_spgist_leaf_consistent(internal, internal),
  FUNCTION  6 temporal_spgist_compress(internal);
-- GENERATED-TEMPOPCLASS-END ttext_kdtree_ops

/******************************************************************************/
