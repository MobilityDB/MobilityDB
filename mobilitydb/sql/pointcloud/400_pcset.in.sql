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
 * @brief Sets over pgpointcloud pcpoint / pcpatch base types
 * @details The pcpoint and pcpatch SQL types are owned by the upstream
 * pgpointcloud extension — MobilityDB reuses them the way it reuses
 * PostGIS `geometry`, not the way it defines its own types. This file
 * adds:
 *
 * - a `pcid(pcpoint)` / `pcid(pcpatch)` SQL accessor, and
 * - set types `pcpointset` / `pcpatchset` over those base values,
 * with strict same-pcid enforcement on every constructor path.
 *
 * Most set-level SQL bindings delegate to the generic `Set_*` C wrappers
 * in `mobilitydb/src/temporal/set.c`, which dispatch on settype → base
 * type through the Oid→MeosType cache. No per-type C wrappers are
 * needed here beyond the pcid accessor.
 */

/******************************************************************************
 * Input and output
 *
 * The Well-Known Binary of a pcpoint and of a pcpatch is the one of
 * pgPointCloud, in the byte order the endian argument states; its hex is the
 * text representation of the type input and output functions of pgPointCloud.
 ******************************************************************************/

CREATE FUNCTION pcpointFromBinary(bytea)
  RETURNS pcpoint
  AS 'MODULE_PATHNAME', 'Pcpoint_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION pcpointFromHexWKB(text)
  RETURNS pcpoint
  AS 'MODULE_PATHNAME', 'Pcpoint_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION pcpatchFromBinary(bytea)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Pcpatch_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION pcpatchFromHexWKB(text)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Pcpatch_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asBinary(pcpoint, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Pcpoint_as_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asHexWKB(pcpoint, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Pcpoint_as_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asBinary(pcpatch, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Pcpatch_as_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asHexWKB(pcpatch, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Pcpatch_as_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * pcid accessor — shared by pcpoint and pcpatch
 ******************************************************************************/

CREATE FUNCTION pcid(pcpoint)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpoint_pcid'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION pcid(pcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpatch_pcid'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION numPoints(pcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpatch_num_points'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION pointN(pcpatch, integer)
  RETURNS pcpoint
  AS 'MODULE_PATHNAME', 'Pcpatch_point_n'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Schema-aware dimension getters for pcpoint
 *
 * Not STRICT: getZ returns NULL when the schema has no Z dimension;
 * getDim returns NULL on unknown dimension names.
 ******************************************************************************/

CREATE FUNCTION getX(pcpoint)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Pcpoint_get_x'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getY(pcpoint)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Pcpoint_get_y'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getZ(pcpoint)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Pcpoint_get_z'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION getDim(pcpoint, text)
  RETURNS float
  AS 'MODULE_PATHNAME', 'Pcpoint_get_dim'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * SRID functions
 *
 * pcpoint and pcpatch: deriving either type's flags needs its schema and
 * only the SRID is available without one (see the T_PCPOINT / T_PCPATCH
 * relaxation in MEOS spatial_srid).
 ******************************************************************************/

CREATE FUNCTION SRID(pcpoint)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpoint_srid'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION SRID(pcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpatch_srid'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

-- A point cloud value takes its SRID from the schema its pcid names, so it is
-- transformed into the schema of another pcid, which states the target SRID
CREATE FUNCTION transform(pcpoint, pcid integer)
  RETURNS pcpoint
  AS 'MODULE_PATHNAME', 'Pcpoint_transform'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION transform(pcpatch, pcid integer)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Pcpatch_transform'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * Conversion of a patch into its geometry
 *
 * A patch is a cluster of points, so its geometry is the multipoint of the
 * positions its points occupy. The schema the pcid names decides the SRID and
 * the Z dimension.
 ******************************************************************************/

CREATE FUNCTION geometry(pcpatch)
  RETURNS geometry
  AS 'MODULE_PATHNAME', 'Pcpatch_to_geom'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (pcpatch AS geometry) WITH FUNCTION geometry(pcpatch);

CREATE FUNCTION geography(pcpatch)
  RETURNS geography
  AS 'MODULE_PATHNAME', 'Pcpatch_to_geog'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (pcpatch AS geography) WITH FUNCTION geography(pcpatch);

/******************************************************************************
 * pcpoint — Comparison / B-tree / hash
 ******************************************************************************/

CREATE FUNCTION eq(pcpoint, pcpoint)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpoint_eq'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ne(pcpoint, pcpoint)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpoint_ne'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION lt(pcpoint, pcpoint)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpoint_lt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION le(pcpoint, pcpoint)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpoint_le'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ge(pcpoint, pcpoint)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpoint_ge'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION gt(pcpoint, pcpoint)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpoint_gt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION cmp(pcpoint, pcpoint)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpoint_cmp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR = (
  PROCEDURE = eq,
  LEFTARG = pcpoint, RIGHTARG = pcpoint,
  COMMUTATOR = =, NEGATOR = <>,
  RESTRICT = eqsel, JOIN = eqjoinsel
);
CREATE OPERATOR <> (
  PROCEDURE = ne,
  LEFTARG = pcpoint, RIGHTARG = pcpoint,
  COMMUTATOR = <>, NEGATOR = =,
  RESTRICT = neqsel, JOIN = neqjoinsel
);
CREATE OPERATOR < (
  PROCEDURE = lt,
  LEFTARG = pcpoint, RIGHTARG = pcpoint,
  COMMUTATOR = >, NEGATOR = >=,
  RESTRICT = scalarltsel, JOIN = scalarltjoinsel
);
CREATE OPERATOR <= (
  PROCEDURE = le,
  LEFTARG = pcpoint, RIGHTARG = pcpoint,
  COMMUTATOR = >=, NEGATOR = >,
  RESTRICT = scalarlesel, JOIN = scalarlejoinsel
);
CREATE OPERATOR >= (
  PROCEDURE = ge,
  LEFTARG = pcpoint, RIGHTARG = pcpoint,
  COMMUTATOR = <=, NEGATOR = <,
  RESTRICT = scalargesel, JOIN = scalargejoinsel
);
CREATE OPERATOR > (
  PROCEDURE = gt,
  LEFTARG = pcpoint, RIGHTARG = pcpoint,
  COMMUTATOR = <, NEGATOR = <=,
  RESTRICT = scalargtsel, JOIN = scalargtjoinsel
);

CREATE OPERATOR CLASS pcpoint_btree_ops
  DEFAULT FOR TYPE pcpoint USING btree AS
  OPERATOR  1 < ,
  OPERATOR  2 <= ,
  OPERATOR  3 = ,
  OPERATOR  4 >= ,
  OPERATOR  5 > ,
  FUNCTION  1 cmp(pcpoint, pcpoint);

/******************************************************************************/

CREATE FUNCTION hash(pcpoint)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpoint_hash'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION hashExtended(pcpoint, bigint)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Pcpoint_hash_extended'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR CLASS pcpoint_hash_ops
  DEFAULT FOR TYPE pcpoint USING hash AS
    OPERATOR    1   = ,
    FUNCTION    1   hash(pcpoint),
    FUNCTION    2   hashExtended(pcpoint, bigint);

/******************************************************************************
 * pcpatch — Comparison / B-tree / hash
 ******************************************************************************/

CREATE FUNCTION eq(pcpatch, pcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpatch_eq'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ne(pcpatch, pcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpatch_ne'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION lt(pcpatch, pcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpatch_lt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION le(pcpatch, pcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpatch_le'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ge(pcpatch, pcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpatch_ge'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION gt(pcpatch, pcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Pcpatch_gt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION cmp(pcpatch, pcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpatch_cmp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR = (
  PROCEDURE = eq,
  LEFTARG = pcpatch, RIGHTARG = pcpatch,
  COMMUTATOR = =, NEGATOR = <>,
  RESTRICT = eqsel, JOIN = eqjoinsel
);
CREATE OPERATOR <> (
  PROCEDURE = ne,
  LEFTARG = pcpatch, RIGHTARG = pcpatch,
  COMMUTATOR = <>, NEGATOR = =,
  RESTRICT = neqsel, JOIN = neqjoinsel
);
CREATE OPERATOR < (
  PROCEDURE = lt,
  LEFTARG = pcpatch, RIGHTARG = pcpatch,
  COMMUTATOR = >, NEGATOR = >=,
  RESTRICT = scalarltsel, JOIN = scalarltjoinsel
);
CREATE OPERATOR <= (
  PROCEDURE = le,
  LEFTARG = pcpatch, RIGHTARG = pcpatch,
  COMMUTATOR = >=, NEGATOR = >,
  RESTRICT = scalarlesel, JOIN = scalarlejoinsel
);
CREATE OPERATOR >= (
  PROCEDURE = ge,
  LEFTARG = pcpatch, RIGHTARG = pcpatch,
  COMMUTATOR = <=, NEGATOR = <,
  RESTRICT = scalargesel, JOIN = scalargejoinsel
);
CREATE OPERATOR > (
  PROCEDURE = gt,
  LEFTARG = pcpatch, RIGHTARG = pcpatch,
  COMMUTATOR = <, NEGATOR = <=,
  RESTRICT = scalargtsel, JOIN = scalargtjoinsel
);

CREATE OPERATOR CLASS pcpatch_btree_ops
  DEFAULT FOR TYPE pcpatch USING btree AS
  OPERATOR  1 < ,
  OPERATOR  2 <= ,
  OPERATOR  3 = ,
  OPERATOR  4 >= ,
  OPERATOR  5 > ,
  FUNCTION  1 cmp(pcpatch, pcpatch);

/******************************************************************************/

CREATE FUNCTION hash(pcpatch)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Pcpatch_hash'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION hashExtended(pcpatch, bigint)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Pcpatch_hash_extended'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR CLASS pcpatch_hash_ops
  DEFAULT FOR TYPE pcpatch USING hash AS
    OPERATOR    1   = ,
    FUNCTION    1   hash(pcpatch),
    FUNCTION    2   hashExtended(pcpatch, bigint);

/******************************************************************************
 * pcpointset — Input / output
 ******************************************************************************/

CREATE TYPE pcpointset;

CREATE FUNCTION pcpointset_in(cstring)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_in'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpointset_out(pcpointset)
  RETURNS cstring
  AS 'MODULE_PATHNAME', 'Set_out'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpointset_recv(internal)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_recv'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpointset_send(pcpointset)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Set_send'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE pcpointset (
  internallength = variable,
  input = pcpointset_in,
  output = pcpointset_out,
  receive = pcpointset_recv,
  send = pcpointset_send,
  alignment = double,
  storage = extended
);

CREATE FUNCTION pcpointsetFromText(text)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Spatialset_from_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpointsetFromEWKT(text)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Spatialset_from_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION pcpointsetFromBinary(bytea)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpointsetFromEWKB(bytea)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpointsetFromHexWKB(text)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpointsetFromHexEWKB(text)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asText(pcpointset)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Spatialset_as_text'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asEWKT(pcpointset)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Spatialset_as_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asBinary(pcpointset, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Set_as_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asEWKB(pcpointset, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Spatialset_as_ewkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asHexWKB(pcpointset, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Set_as_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asHexEWKB(pcpointset, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Spatialset_as_hexewkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * pcpointset — Constructor / conversion
 ******************************************************************************/

CREATE FUNCTION set(pcpoint[])
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_constructor'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION set(pcpoint)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Value_to_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (pcpoint AS pcpointset) WITH FUNCTION set(pcpoint);

CREATE FUNCTION geometry(pcpointset)
  RETURNS geometry
  AS 'MODULE_PATHNAME', 'Spatialset_to_geom'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION geography(pcpointset)
  RETURNS geography
  AS 'MODULE_PATHNAME', 'Spatialset_to_geog'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (pcpointset AS geometry) WITH FUNCTION geometry(pcpointset);
CREATE CAST (pcpointset AS geography) WITH FUNCTION geography(pcpointset);

/******************************************************************************
 * pcpointset — Accessors
 ******************************************************************************/

CREATE FUNCTION memSize(pcpointset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_mem_size'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION numValues(pcpointset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_num_values'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION startValue(pcpointset)
  RETURNS pcpoint
  AS 'MODULE_PATHNAME', 'Set_start_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION endValue(pcpointset)
  RETURNS pcpoint
  AS 'MODULE_PATHNAME', 'Set_end_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueN(pcpointset, integer)
  RETURNS pcpoint
  AS 'MODULE_PATHNAME', 'Set_value_n'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getValues(pcpointset)
  RETURNS pcpoint[]
  AS 'MODULE_PATHNAME', 'Set_values'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION unnest(pcpointset)
  RETURNS SETOF pcpoint
  AS 'MODULE_PATHNAME', 'Set_unnest'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * pcpointset — SRID
 ******************************************************************************/

CREATE FUNCTION transform(pcpointset, pcid integer)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Pointcloudset_transform'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * pcpointset — Aggregate
 ******************************************************************************/

CREATE FUNCTION setUnionTransition(internal, pcpoint)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Value_union_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION setUnionTransition(internal, pcpointset)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Set_union_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION setUnionFinal(internal, pcpoint)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION setUnionFinal(internal, pcpointset)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Set_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE setUnion(pcpoint) (
  SFUNC = setUnionTransition,
  STYPE = internal,
  COMBINEFUNC = setUnionCombine,
  FINALFUNC = setUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = setUnionSerialize,
  DESERIALFUNC = setUnionDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE setUnion(pcpointset) (
  SFUNC = setUnionTransition,
  STYPE = internal,
  COMBINEFUNC = setUnionCombine,
  FINALFUNC = setUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = setUnionSerialize,
  DESERIALFUNC = setUnionDeserialize,
  PARALLEL = safe
);

/******************************************************************************
 * pcpointset — Comparison / B-tree / hash
 ******************************************************************************/

CREATE FUNCTION eq(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_eq'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ne(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_ne'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION lt(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_lt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION le(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_le'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ge(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_ge'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION gt(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_gt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION cmp(pcpointset, pcpointset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_cmp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR = (
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  PROCEDURE = eq,
  COMMUTATOR = =, NEGATOR = <>,
  RESTRICT = eqsel, JOIN = eqjoinsel
);
CREATE OPERATOR <> (
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  PROCEDURE = ne,
  COMMUTATOR = <>, NEGATOR = =,
  RESTRICT = neqsel, JOIN = neqjoinsel
);
CREATE OPERATOR < (
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  PROCEDURE = lt,
  COMMUTATOR = >, NEGATOR = >=,
  RESTRICT = span_sel, JOIN = span_joinsel
);
CREATE OPERATOR <= (
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  PROCEDURE = le,
  COMMUTATOR = >=, NEGATOR = >,
  RESTRICT = span_sel, JOIN = span_joinsel
);
CREATE OPERATOR >= (
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  PROCEDURE = ge,
  COMMUTATOR = <=, NEGATOR = <,
  RESTRICT = span_sel, JOIN = span_joinsel
);
CREATE OPERATOR > (
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  PROCEDURE = gt,
  COMMUTATOR = <, NEGATOR = <=,
  RESTRICT = span_sel, JOIN = span_joinsel
);

CREATE OPERATOR CLASS pcpointset_btree_ops
  DEFAULT FOR TYPE pcpointset USING btree AS
    OPERATOR  1  <,
    OPERATOR  2  <=,
    OPERATOR  3  =,
    OPERATOR  4  >=,
    OPERATOR  5  >,
    FUNCTION  1  cmp(pcpointset, pcpointset);

CREATE FUNCTION hash(pcpointset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_hash'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION hashExtended(pcpointset, bigint)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Set_hash_extended'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR CLASS pcpointset_hash_ops
  DEFAULT FOR TYPE pcpointset USING hash AS
    OPERATOR    1   = ,
    FUNCTION    1   hash(pcpointset),
    FUNCTION    2   hashExtended(pcpointset, bigint);

/******************************************************************************
 * pcpointset — Set operations (value ↔ set, set ↔ set)
 ******************************************************************************/

CREATE FUNCTION setContains(pcpointset, pcpoint)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contains_set_value'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setContains(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contains_set_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR @> (
  PROCEDURE = setContains,
  LEFTARG = pcpointset, RIGHTARG = pcpoint,
  COMMUTATOR = <@
);
CREATE OPERATOR @> (
  PROCEDURE = setContains,
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  COMMUTATOR = <@
);

CREATE FUNCTION setContained(pcpoint, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contained_value_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setContained(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contained_set_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR <@ (
  PROCEDURE = setContained,
  LEFTARG = pcpoint, RIGHTARG = pcpointset,
  COMMUTATOR = @>
);
CREATE OPERATOR <@ (
  PROCEDURE = setContained,
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  COMMUTATOR = @>
);

CREATE FUNCTION setOverlaps(pcpointset, pcpointset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Overlaps_set_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR && (
  PROCEDURE = setOverlaps,
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  COMMUTATOR = &&
);

CREATE FUNCTION setUnion(pcpoint, pcpointset)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Union_value_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setUnion(pcpointset, pcpoint)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Union_set_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setUnion(pcpointset, pcpointset)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Union_set_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR + (
  PROCEDURE = setUnion,
  LEFTARG = pcpoint, RIGHTARG = pcpointset,
  COMMUTATOR = +
);
CREATE OPERATOR + (
  PROCEDURE = setUnion,
  LEFTARG = pcpointset, RIGHTARG = pcpoint,
  COMMUTATOR = +
);
CREATE OPERATOR + (
  PROCEDURE = setUnion,
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  COMMUTATOR = +
);

CREATE FUNCTION setMinus(pcpoint, pcpointset)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Minus_value_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setMinus(pcpointset, pcpoint)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Minus_set_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setMinus(pcpointset, pcpointset)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Minus_set_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR - (
  PROCEDURE = setMinus,
  LEFTARG = pcpoint, RIGHTARG = pcpointset
);
CREATE OPERATOR - (
  PROCEDURE = setMinus,
  LEFTARG = pcpointset, RIGHTARG = pcpoint
);
CREATE OPERATOR - (
  PROCEDURE = setMinus,
  LEFTARG = pcpointset, RIGHTARG = pcpointset
);

CREATE FUNCTION setIntersection(pcpoint, pcpointset)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Intersection_value_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setIntersection(pcpointset, pcpoint)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Intersection_set_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setIntersection(pcpointset, pcpointset)
  RETURNS pcpointset
  AS 'MODULE_PATHNAME', 'Intersection_set_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR * (
  PROCEDURE = setIntersection,
  LEFTARG = pcpoint, RIGHTARG = pcpointset,
  COMMUTATOR = *
);
CREATE OPERATOR * (
  PROCEDURE = setIntersection,
  LEFTARG = pcpointset, RIGHTARG = pcpoint,
  COMMUTATOR = *
);
CREATE OPERATOR * (
  PROCEDURE = setIntersection,
  LEFTARG = pcpointset, RIGHTARG = pcpointset,
  COMMUTATOR = *
);

/******************************************************************************
 * pcpatchset — Input / output
 ******************************************************************************/

CREATE TYPE pcpatchset;

CREATE FUNCTION pcpatchset_in(cstring)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_in'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpatchset_out(pcpatchset)
  RETURNS cstring
  AS 'MODULE_PATHNAME', 'Set_out'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpatchset_recv(internal)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_recv'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpatchset_send(pcpatchset)
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Set_send'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE TYPE pcpatchset (
  internallength = variable,
  input = pcpatchset_in,
  output = pcpatchset_out,
  receive = pcpatchset_recv,
  send = pcpatchset_send,
  alignment = double,
  storage = extended
);

CREATE FUNCTION pcpatchsetFromText(text)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Spatialset_from_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpatchsetFromEWKT(text)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Spatialset_from_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION pcpatchsetFromBinary(bytea)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpatchsetFromEWKB(bytea)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_from_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpatchsetFromHexWKB(text)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION pcpatchsetFromHexEWKB(text)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_from_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asText(pcpatchset)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Spatialset_as_text'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asEWKT(pcpatchset)
  RETURNS text
  AS 'MODULE_PATHNAME', 'Spatialset_as_ewkt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION asBinary(pcpatchset, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Set_as_wkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asEWKB(pcpatchset, endian text DEFAULT '')
  RETURNS bytea
  AS 'MODULE_PATHNAME', 'Spatialset_as_ewkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asHexWKB(pcpatchset, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Set_as_hexwkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION asHexEWKB(pcpatchset, endian text DEFAULT '')
  RETURNS text
  AS 'MODULE_PATHNAME', 'Spatialset_as_hexewkb'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * pcpatchset — Constructor / conversion
 ******************************************************************************/

CREATE FUNCTION set(pcpatch[])
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_constructor'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION set(pcpatch)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Value_to_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (pcpatch AS pcpatchset) WITH FUNCTION set(pcpatch);

CREATE FUNCTION geometry(pcpatchset)
  RETURNS geometry
  AS 'MODULE_PATHNAME', 'Spatialset_to_geom'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION geography(pcpatchset)
  RETURNS geography
  AS 'MODULE_PATHNAME', 'Spatialset_to_geog'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE CAST (pcpatchset AS geometry) WITH FUNCTION geometry(pcpatchset);
CREATE CAST (pcpatchset AS geography) WITH FUNCTION geography(pcpatchset);

/******************************************************************************
 * pcpatchset — Accessors
 ******************************************************************************/

CREATE FUNCTION memSize(pcpatchset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_mem_size'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION numValues(pcpatchset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_num_values'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION startValue(pcpatchset)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Set_start_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION endValue(pcpatchset)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Set_end_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION valueN(pcpatchset, integer)
  RETURNS pcpatch
  AS 'MODULE_PATHNAME', 'Set_value_n'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION getValues(pcpatchset)
  RETURNS pcpatch[]
  AS 'MODULE_PATHNAME', 'Set_values'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE FUNCTION unnest(pcpatchset)
  RETURNS SETOF pcpatch
  AS 'MODULE_PATHNAME', 'Set_unnest'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * pcpatchset — SRID
 ******************************************************************************/

CREATE FUNCTION transform(pcpatchset, pcid integer)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Pointcloudset_transform'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

/******************************************************************************
 * pcpatchset — Aggregate
 ******************************************************************************/

CREATE FUNCTION setUnionTransition(internal, pcpatch)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Value_union_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION setUnionTransition(internal, pcpatchset)
  RETURNS internal
  AS 'MODULE_PATHNAME', 'Set_union_transfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION setUnionFinal(internal, pcpatch)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;
CREATE FUNCTION setUnionFinal(internal, pcpatchset)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Set_union_finalfn'
  LANGUAGE C IMMUTABLE PARALLEL SAFE;

CREATE AGGREGATE setUnion(pcpatch) (
  SFUNC = setUnionTransition,
  STYPE = internal,
  COMBINEFUNC = setUnionCombine,
  FINALFUNC = setUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = setUnionSerialize,
  DESERIALFUNC = setUnionDeserialize,
  PARALLEL = safe
);
CREATE AGGREGATE setUnion(pcpatchset) (
  SFUNC = setUnionTransition,
  STYPE = internal,
  COMBINEFUNC = setUnionCombine,
  FINALFUNC = setUnionFinal,
  FINALFUNC_EXTRA,
  FINALFUNC_MODIFY = READ_WRITE,
  SERIALFUNC = setUnionSerialize,
  DESERIALFUNC = setUnionDeserialize,
  PARALLEL = safe
);

/******************************************************************************
 * pcpatchset — Comparison / B-tree / hash
 ******************************************************************************/

CREATE FUNCTION eq(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_eq'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ne(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_ne'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION lt(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_lt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION le(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_le'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION ge(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_ge'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION gt(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Set_gt'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION cmp(pcpatchset, pcpatchset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_cmp'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR = (
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  PROCEDURE = eq,
  COMMUTATOR = =, NEGATOR = <>,
  RESTRICT = eqsel, JOIN = eqjoinsel
);
CREATE OPERATOR <> (
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  PROCEDURE = ne,
  COMMUTATOR = <>, NEGATOR = =,
  RESTRICT = neqsel, JOIN = neqjoinsel
);
CREATE OPERATOR < (
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  PROCEDURE = lt,
  COMMUTATOR = >, NEGATOR = >=,
  RESTRICT = span_sel, JOIN = span_joinsel
);
CREATE OPERATOR <= (
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  PROCEDURE = le,
  COMMUTATOR = >=, NEGATOR = >,
  RESTRICT = span_sel, JOIN = span_joinsel
);
CREATE OPERATOR >= (
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  PROCEDURE = ge,
  COMMUTATOR = <=, NEGATOR = <,
  RESTRICT = span_sel, JOIN = span_joinsel
);
CREATE OPERATOR > (
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  PROCEDURE = gt,
  COMMUTATOR = <, NEGATOR = <=,
  RESTRICT = span_sel, JOIN = span_joinsel
);

CREATE OPERATOR CLASS pcpatchset_btree_ops
  DEFAULT FOR TYPE pcpatchset USING btree AS
    OPERATOR  1  <,
    OPERATOR  2  <=,
    OPERATOR  3  =,
    OPERATOR  4  >=,
    OPERATOR  5  >,
    FUNCTION  1  cmp(pcpatchset, pcpatchset);

CREATE FUNCTION hash(pcpatchset)
  RETURNS integer
  AS 'MODULE_PATHNAME', 'Set_hash'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION hashExtended(pcpatchset, bigint)
  RETURNS bigint
  AS 'MODULE_PATHNAME', 'Set_hash_extended'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR CLASS pcpatchset_hash_ops
  DEFAULT FOR TYPE pcpatchset USING hash AS
    OPERATOR    1   = ,
    FUNCTION    1   hash(pcpatchset),
    FUNCTION    2   hashExtended(pcpatchset, bigint);

/******************************************************************************
 * pcpatchset — Set operations
 ******************************************************************************/

CREATE FUNCTION setContains(pcpatchset, pcpatch)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contains_set_value'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setContains(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contains_set_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR @> (
  PROCEDURE = setContains,
  LEFTARG = pcpatchset, RIGHTARG = pcpatch,
  COMMUTATOR = <@
);
CREATE OPERATOR @> (
  PROCEDURE = setContains,
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  COMMUTATOR = <@
);

CREATE FUNCTION setContained(pcpatch, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contained_value_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setContained(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Contained_set_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR <@ (
  PROCEDURE = setContained,
  LEFTARG = pcpatch, RIGHTARG = pcpatchset,
  COMMUTATOR = @>
);
CREATE OPERATOR <@ (
  PROCEDURE = setContained,
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  COMMUTATOR = @>
);

CREATE FUNCTION setOverlaps(pcpatchset, pcpatchset)
  RETURNS boolean
  AS 'MODULE_PATHNAME', 'Overlaps_set_set'
  SUPPORT span_supportfn
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR && (
  PROCEDURE = setOverlaps,
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  COMMUTATOR = &&
);

CREATE FUNCTION setUnion(pcpatch, pcpatchset)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Union_value_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setUnion(pcpatchset, pcpatch)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Union_set_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setUnion(pcpatchset, pcpatchset)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Union_set_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR + (
  PROCEDURE = setUnion,
  LEFTARG = pcpatch, RIGHTARG = pcpatchset,
  COMMUTATOR = +
);
CREATE OPERATOR + (
  PROCEDURE = setUnion,
  LEFTARG = pcpatchset, RIGHTARG = pcpatch,
  COMMUTATOR = +
);
CREATE OPERATOR + (
  PROCEDURE = setUnion,
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  COMMUTATOR = +
);

CREATE FUNCTION setMinus(pcpatch, pcpatchset)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Minus_value_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setMinus(pcpatchset, pcpatch)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Minus_set_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setMinus(pcpatchset, pcpatchset)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Minus_set_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR - (
  PROCEDURE = setMinus,
  LEFTARG = pcpatch, RIGHTARG = pcpatchset
);
CREATE OPERATOR - (
  PROCEDURE = setMinus,
  LEFTARG = pcpatchset, RIGHTARG = pcpatch
);
CREATE OPERATOR - (
  PROCEDURE = setMinus,
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset
);

CREATE FUNCTION setIntersection(pcpatch, pcpatchset)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Intersection_value_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setIntersection(pcpatchset, pcpatch)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Intersection_set_value'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;
CREATE FUNCTION setIntersection(pcpatchset, pcpatchset)
  RETURNS pcpatchset
  AS 'MODULE_PATHNAME', 'Intersection_set_set'
  LANGUAGE C IMMUTABLE STRICT PARALLEL SAFE;

CREATE OPERATOR * (
  PROCEDURE = setIntersection,
  LEFTARG = pcpatch, RIGHTARG = pcpatchset,
  COMMUTATOR = *
);
CREATE OPERATOR * (
  PROCEDURE = setIntersection,
  LEFTARG = pcpatchset, RIGHTARG = pcpatch,
  COMMUTATOR = *
);
CREATE OPERATOR * (
  PROCEDURE = setIntersection,
  LEFTARG = pcpatchset, RIGHTARG = pcpatchset,
  COMMUTATOR = *
);

/*****************************************************************************/
