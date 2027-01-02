<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Naming
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# MEOS Naming — Interface Specification

| | |
|---|---|
| Version | v1.2.0 |
| Scope | How every name of the MobilityDB ecosystem is spelled and chosen: the MEOS C functions, the MobilityDB C wrappers and their doxygen tags, the SQL functions of MobilityDB and of the SQL engines built on MEOS, the casts and the functions with an additional parameter, the readers and writers, the aggregates, the errors and enumerations, the type names, the programming-language bindings, and how a name is deprecated and renamed |
| Reference | `meos/include` (the public MEOS names, `meos/include/meos.h` and the family headers beside it), `meos/src/temporal/meos_catalog.c` (`MEOS_TYPE_NAMES`), `mobilitydb/src` (the wrappers and their `@sqlfn`, `@sqlop`, `@altsqlfn`, `@sqlaggfn` tags), `mobilitydb/sql` (the SQL names), the `ALIASES` of the Doxygen configuration (the tags), `doc/portable_sql.xml` and `doc/es/portable_sql.xml` (chapter 18 of the manual, the users' statement of this document), `tools/scripts`, `tools/codegen/portable_aliases/generate.py` |

## 1. Scope and intent

One operation of MobilityDB has several names: the MEOS C function that
computes it, the MobilityDB C wrapper that PostgreSQL calls, the SQL function
a query calls in each engine, and the member a program calls in each
programming-language binding. This document states how each of these names is
formed from the others, so that a name in one place determines the names in
every other place, and so that every binding is generated from the MEOS
catalog without a naming rule of its own.

The SQL name is the invariant of the ecosystem. The same query runs unchanged
on PostgreSQL, DuckDB, Spark, Flink and NebulaStream, so the SQL
surface is where a name is decided, and the other layers follow it. A name is
never a heuristic transformation of another name: the SQL name of a function
is read from its `@sqlfn` tag, the type names from `MEOS_TYPE_NAMES`, the
engine names from `@altsqlfn`, the error and enumeration names from the
catalog.

The document is prescriptive. Its aim is a surface without irregularities: an
operation has one name, a family follows the rule its siblings follow, and a
name that departs from a rule stated here is a defect to be renamed, not a
precedent. Chapter 18 of the manual, "Portable Queries and the Functions of
Each Engine" (`doc/portable_sql.xml`, `doc/es/portable_sql.xml`), states to
users the part of this document a query writer meets.

## 2. Notation

`<type>` is a SQL type name as the first string of its row of
`MEOS_TYPE_NAMES` spells it (`tint`, `tstzspan`, `stbox`, `tgeompoint`);
`<Type>` is the same name with its first letter upper case (`Tint`,
`Tstzspan`); `<TypeCamel>` is the second string of the row (`TInt`,
`TsTzSpan`, `STBox`). A *family* is the set of types built on one base type
(`h3index`, `h3indexset`, `th3index`). A *class* is a template of MEOS:
`Set<T>`, `Span<T>`, `SpanSet<T>`, `Temporal<T>`, written `set`, `span`,
`spanset` and `temporal` in a name. *MEOS function* means a function declared
in a public header of `meos/include` (`meos.h`, `meos_geo.h`, …);
*internal* means a function declared in an internal header
(`meos_internal.h`, `meos_internal_geo.h`, …) or in a header of a family
subdirectory of `meos/include`. *Wrapper* means a MobilityDB C function a
`CREATE FUNCTION … AS 'MODULE_PATHNAME', '<wrapper>'` names. *Engine* means a
SQL engine (MobilityDB in PostgreSQL, MobilityDuck, MobilitySpark,
MobilityFlink, MobilityNebula); *binding* means a
programming-language binding (PyMEOS, PyMEOS-CFFI, meos-rs, JMEOS, GoMEOS,
MEOS.NET, MEOS.js). MobilityKafka, a Kafka Streams application, calls MEOS
through JMEOS and is neither.

## 3. One identity, three layers

A function exposed in SQL has three names, one identifier written three ways:

| Layer | Spelling | Example |
|---|---|---|
| MEOS C function | lower case snake case, operand types named | `tpoint_as_mvtgeom`, `contains_tpcbox_tpcbox`, `eintersects_geo_tgeo` |
| MobilityDB C wrapper | the same identifier with its first letter upper case | `Tpoint_as_mvtgeom`, `Contains_tpcbox_tpcbox`, `Eintersects_geo_tgeo` |
| SQL function | lower camel case, overloaded, no type stem | `asMVTGeom`, `tpcboxContains`, `eIntersects` |

The first letter states the layer. A MEOS name never begins with an upper case
letter and a wrapper never begins with a lower case letter: MobilityDB links
MEOS statically, and the case of the first letter is what keeps the two
symbols apart. A wrapper that serves several typed MEOS functions names the
operand classes it admits (`Mul_number_tnumber` over `mul_int_tint`,
`mul_float_tfloat`, …); a wrapper is named after the type its argument check
admits, never after the function it calls.

Three transformations lead from the C names to the SQL name, and none of them
is mechanical: case (`Tpoint_as_mvtgeom` to `asMVTGeom`, acronyms kept upper
case), expansion of an abbreviation (`nad_tgeo_tgeo` to
`nearestApproachDistance`), and the collapse of the operand types into
overloading (`tdistance_tgeo_geo` and `tdistance_tgeo_tgeo` are both
`tDistance`). The SQL name is therefore read from the `@sqlfn` tag of the
wrapper (section 5), never computed from a C name.

## 4. MEOS C names

### 4.1 The forms of a name

A public MEOS name takes one of three forms.

| Form | Meaning | Examples |
|---|---|---|
| `<verb>_<type1>_<type2>` | an operation on two operands, named by the operation and the two operand types in argument order | `add_tnumber_tnumber`, `ever_eq_int_tint`, `contains_jsonb_tjsonb`, `tdistance_tgeo_geo` |
| `<type>_<operation>` | an operation of one type, the receiver first | `tpoint_length`, `tgeo_centroid`, `tcbuffer_traversed_area`, `temporal_round` |
| `<type2>_to_<type1>` | the cast from `type2` to `type1` (4.3) | `tint_to_tfloat`, `temporal_to_tstzspan`, `tnumber_to_span` |

The type of a prefix is the SQL type name, spelled in full in every position,
prefix and operand token alike: `trgeometry_traversed_area`,
`tdistance_trgeometry_trgeometry`, never an abbreviation of the type. The
order of the operands is stated by the name, never by a flag:
`contains_jsonb_tjsonb` and `contains_tjsonb_jsonb` are two functions, each
validating its arguments, over one internal kernel.

### 4.2 The prefix is the class

The prefix of a function names the class at which the operation is defined,
as a method of an object model: `temporal_` for every temporal type,
`tnumber_` for `tint`, `tbigint` and `tfloat`, `tspatial_` for every spatial
temporal type, `tgeo_` for `tgeompoint`, `tgeogpoint`, `tgeometry` and
`tgeography`, `tpoint_` for the two temporal points, and the type itself
where a type overrides or adds an operation (`tcbuffer_`, `tpose_`,
`trgeometry_`, `tnpoint_`). The non-temporal classes are `set_`, `span_`,
`spanset_`, `tbox_` and `stbox_`. An operation lives at the highest class at
which it is defined uniformly (`temporal_round`, `tgeo_at_geom`), and a
point-only operation keeps the point class (`tpoint_length`, `tpoint_speed`).

A supertype token and a concrete token mean different things and are never
abbreviations of each other. `geo` is geometry or geography, `geom` a
geometry, `geog` a geography; `tpoint` is either temporal point, `tgeompoint`
the planar one. A name uses the token of the level its operation works at:
a type that is planar only converts with `_to_tgeompoint`
(`tnpoint_to_tgeompoint`, `tcbuffer_to_tgeompoint`), a type that is planar or
geodetic with `_to_tpoint` (`tpose_to_tpoint`).

### 4.3 `_to_`, `_as_`, `_from_`, `_make` and `_set_`

| Token | Reserved for | Examples |
|---|---|---|
| `_to_` | a cast between two types (section 8) | `tint_to_tfloat`, `geom_to_geog`, `tpose_to_tgeompoint`, `geoset_to_geo` |
| `_as_` | a change of subtype of one type, and the writing of a value in a format | `temporal_as_tinstant`, `temporal_as_tsequence`, `trgeometry_as_tsequence`; `temporal_as_mfjson`, `geo_as_ewkb` |
| `_from_` | the reading of a value from a format, and a constructor from several values | `geo_from_text`, `geo_from_ewkb` |
| `_make` | the constructor of a type from its components | `intset_make`, `geompoint_make2d`, `geogpoint_make2d` |
| `_set_` | an internal function filling a structure the caller owns, beside the public `_to_` returning a new value | `quadbin_set_stbox` beside `quadbin_to_stbox` |

A subtype change is not a cast: an instant, a sequence and a sequence set are
subtypes of one temporal type, so `_as_` answers the subtype asked for or
refuses. A conversion whose target type differs is `_to_`. A geometry is
`geom` or `geo` in a name and never `gs`: a value converts to a point with
`<type>_to_geompoint` (`npoint_to_geompoint`) and a geometry to cells with
`geo_to_<cell>_set` (`geo_to_h3index_set`).

### 4.4 Geometry functions

Each relation and measure of geometries has one public MEOS function `geo_X`
that dispatches to the planar or the geodetic computation and to two or three
dimensions: `geo_intersects`, `geo_disjoint`, `geo_dwithin`, `geo_contains`,
`geo_relate`, `geo_distance`. The computations it dispatches to are internal,
named `geom_X`, `geom_X2d`, `geom_X3d` and `geog_X` (`geom_relate` in
`meos_internal_geo.h`). A `geom_` function refuses a geography; a `geog_`
function answers on the spheroid. An operation that has no geodetic form keeps
the `geom_` token in its public name, since `geo_` would promise a geodetic
answer it cannot give (`geom_buffer`). A temporal operation is never split
into `tgeom_` and `tgeog_`: it is `tgeo_X`, which dispatches on the flags of
its argument.

The number of dimensions ends the word it qualifies, `2d` or `3d`, with no
underscore and no letter of the third dimension: `geom_distance3d`,
`tgeo_force2d`, `geompoint_make3d`, `pose_make2d`.

A MEOS function answering an operation of PostGIS takes the PostGIS name
without `ST_`, written in snake case after its class token (`geo_relate` for
`ST_Relate`).

### 4.5 Public and internal names

A function's group decides whether it is public: the catalog reads `api` from
its `@ingroup`, so a change of group is a change of the public surface of
every binding. A public function validates its arguments; an internal one
asserts them. The internal twin of a public function is named
`<public>_intl` and sits beside it (`cbuffer_set_srid_intl`); an abbreviated
internal name marks a worker that assumes its preconditions and is not a
rename backlog. A function operating on `Datum` is internal; its public face
is one typed function per base type.

Where MEOS copies a PostgreSQL function whose name collides with
PostgreSQL's in the extension build, the copy is named `pg_<name>` and is
internal; standalone MEOS exposes the PostgreSQL name itself (`date_in`), and
every binding uses that name. A vendored symbol that collides with a host
library is renamed `meos_<name>` at its definition.

### 4.6 A new name

A new MEOS function takes the name of the equivalent function of its sibling
family with the family token exchanged, keeping every other token: the
sibling families are the cell families (`h3index`, `quadbin`, `s2cell`) and
the spatial temporal families (`tgeo`, `tcbuffer`, `tpose`, `trgeometry`,
`tnpoint`). A function only one family has takes the closest analogue. One
MEOS function backs one SQL name: where two SQL names would share a C
function, MEOS has two functions (`tjsonb_exists_any` and
`tjsonb_exists_all`). A shorthand that only forwards to a sibling is not
declared, and one algorithm has one public name.

### 4.7 Parameter names and C types

No parameter of a public function is named by a keyword of a language a
binding is written in; such a parameter takes a name every language accepts
(`bbox`, not `box`; `reference`, not `ref`), and no generator escapes or
mangles a name. `tools/scripts/check_param_keywords.py` refuses such a name.

Every integer of a public header is spelled by its PostgreSQL name, at every
width: `int8`, `int16`, `int32`, `int64`, `uint8`, `uint16`, `uint32`,
`uint64`, never the `<stdint.h>` names
(`tools/scripts/check_int64_in_headers.sh`). The value of a SQL integer is
`int32`; a plain `int` is a count, an index or a flag. A count out-parameter
is `int *count`. A cell is its family's type (`H3Index`, `Quadbin`,
`S2CellId`), never a bare integer. Each typedef is declared at one site
(`tools/scripts/check_typedef_sites.py`).

## 5. MobilityDB C wrappers and doxygen tags

### 5.1 The tags

The tags the Doxygen configuration declares carry every name the catalog
reads.

| Tag | Where | States |
|---|---|---|
| `@csqlfn #<Wrapper>()` | a MEOS function | the wrapper or wrappers that call it |
| `@sqlfn <name>()` | a wrapper; a MEOS function with no wrapper | the SQL name |
| `@sqlop @p <op>` | a wrapper | the operator the SQL function backs |
| `@altsqlfn <name>()` | a wrapper | the name an engine takes where it cannot carry the SQL name (section 10) |
| `@csqlaggfn #<agg>Transition()` | the MEOS transition function of an aggregate | its role in the aggregate |
| `@sqlaggfn <agg>()` | the wrapper of an aggregate's transition | the aggregate's SQL name |
| `@csqlrows #<function>()` | a MEOS function whose SQL function returns rows | the MEOS function that finds these rows without building them |
| `@sqlname <name>` | a field of a public struct | the field's SQL name |
| `@errval <value>` | a MEOS function | the value it answers on an error |

The chain runs from MEOS to SQL: a MEOS function names its wrapper by
`@csqlfn`, and the wrapper names its SQL function by `@sqlfn` and its
operator by `@sqlop`. A missing `@sqlfn` drops the function from every
binding; a tag names something only through the chain, and `@sqlop` alone
names nothing.

### 5.2 Grammar

`@sqlfn` gives the bare SQL name with empty parentheses (`atStbox()`), never
an argument list and never a `#C_name()`. A wrapper serving several SQL names
lists them (`@sqlfn tint(), tfloat()`), each name written out. A generic
wrapper is tagged with the generic SQL name (`@sqlfn numInstants()`), never
with per-type names. `@csqlfn` names a real wrapper, never a shared helper; a
MEOS function called by several wrappers names them all on one line
(`@csqlfn #Set_out(), #Set_as_text()`), and the catalog takes the first as the
function's SQL name. `@sqlop` names one operator, unescaped:
`@sqlop @p <->`. A tag sits inside the doxygen block of its function, in the
indentation of its siblings.

A MEOS function with a wrapper carries `@csqlfn` and never `@sqlfn`. A MEOS
function carries `@sqlfn` directly only when MobilityDB has no wrapper for it,
because its SQL function is declared by a host extension or by another engine
(`meos_pc_schema_register_dims` carries `@sqlfn pointCloudSchemaRegister()`).
A wrapper only PostgreSQL needs (index and planner support, selectivity, type
modifiers, `ANALYZE`) carries no `@csqlfn` (section 5.6). A typed MEOS function whose SQL
function is answered by a generic wrapper cites that wrapper, so it takes the
SQL name of its siblings: `tfloat_at_value` carries
`@csqlfn #Temporal_at_value()`. An operation the generic function answers
for every type has no typed twin: `teq_temporal_temporal` is the temporal
equality of two temporal values of any type.

`@csqlrows` names a MEOS function that takes the input arguments of the tagged
function, in their order, and answers a set with one value per row, or `NULL`
when there is no row. An engine that plans with constant arguments counts the
rows with it: `temporal_occurrences` carries
`@csqlrows #temporal_occurrence_origins()`, the function the PostgreSQL
support function of `occurrences` calls.

### 5.3 Agreement

The `@sqlfn` of a wrapper and the `CREATE FUNCTION` that binds it spell the
same name, letter case included; `tools/scripts/check_sqlfn_names.py` and
`tools/scripts/check_csqlfn.py` check the chain, and
`tools/scripts/check_sqlop_tags.py` that `@sqlop` names the operator the SQL
binds. The letter case of a SQL name exists only in the tags, the SQL
sources and the documentation, since PostgreSQL folds an unquoted name, so two
tags differing only in case are one SQL function and are refused. A rename of
a MEOS function, a wrapper, a SQL function or an operator changes its tags in
the same change.

Two SQL names never share a wrapper: each has its own wrapper with its own
`@sqlfn`. A scalar function and an aggregate of the same name carry `@sqlfn`
and `@sqlaggfn` respectively.

### 5.4 Operator procedures

An operator over a SQL function whose last arguments take a default is backed
by a two-argument SQL function `<function>Opr` over a wrapper
`<Wrapper>_opr`, which answers the function with its defaults, as PostgreSQL
backs `@?` by `jsonb_path_exists_opr`: `tDistanceOpr`,
`nearestApproachDistanceOpr`, `setDistanceOpr`, `jsonbsetObjectFieldOpr`.
An `Opr` function is plumbing of `CREATE OPERATOR`: no `@csqlfn` names its
wrapper, the catalog states no `Opr` name, and no engine or binding registers
one.

### 5.5 Struct fields

A struct field whose SQL name differs from its C name states it with
`@sqlname` at the end of its comment; a binding builds a record's keys from
it. The dimensions of `PCDimensionSpec` are `dim_no`, `dim_name`,
`interpretation`, `dim_scale`, `dim_offset`, `active` and `description` in
SQL.

### 5.6 SQL functions the catalog leaves out

Every SQL function of MobilityDB a user calls is stated by the catalog, from
which the engines and the bindings are generated. A SQL function is left out only when it
falls in one of the following classes, which its declaration tells:

| Class | Why no engine or binding needs it | Functions |
|---|---|---|
| The procedure of an operator | `CREATE OPERATOR` takes a procedure of exactly two arguments; the function it answers for is in the catalog, and the operator with it (section 5.4) | the `<function>Opr`, as `tDistanceOpr` |
| A function PostgreSQL calls by itself | it serves the planner, the statistics, the indexes or the type modifiers of PostgreSQL, which names it in `CREATE TYPE`, `CREATE OPERATOR`, an operator class or a `SUPPORT` clause | the selectivity of an operator, the support of an index or of the planner, the `ANALYZE` function of a type, the input and output of its modifier |
| A trigger or a step of `CREATE EXTENSION` | it acts on a table or on a cache of the PostgreSQL server | `pointCloudFormatsSync`, `pointCloudFormatsInsert`, `fill_oid_cache` |
| An estimate of the PostgreSQL planner | it takes a table and reads the statistics `ANALYZE` keeps of it in `pg_statistic` | `spanSel` and `spanJoinSel` over a table |
| A constructor of a type of PostgreSQL | the type is no MEOS type | `point`, `line`, `lseg`, `box`, `circle`, `path` and `polygon` answering the PostgreSQL types of those names |
| The version of the extension | each engine and binding answers its own (section 10.3) | `mobilitydbVersion`, `mobilitydbFullVersion` |
| A tool of a benchmark | it builds the data of BerlinMOD, or reproduces the projection of Secondo to compare the two systems | `createTrip`, `transformGK` |
| An internal function | it exposes a step of an algorithm to the tests of MobilityDB; its name begins with an underscore | `_trgeometry_geom_clip_polygon`, `_trgeometry_geom_clip_polygon_posed` |
| A deprecated name | section 15 keeps it in MobilityDB for one release | the functions of the `*_deprecated` files |

The input and output functions of a type and the steps of an aggregate are in the
catalog, as what MEOS reads and writes a type with (section 9) and as the steps
of the aggregate (section 11).

A function outside these classes that the catalog does not state is a gap. It is
closed in MobilityDB, by a MEOS function and its `@csqlfn` tag, or in the reader
of MEOS-API, never by a list of exceptions. A name is not enough to leave a
function out: `point(cbuffer)` answers a geometry from a MEOS value and is in
the catalog, whereas `point(float, float)` answers a PostgreSQL `point`.

## 6. SQL names

### 6.1 Spelling

A SQL function name is lower camel case with no underscore: `numInstants`,
`asText`, `nearestApproachDistance`. A name made of words begins with a lower
case letter; a name that is an acronym keeps its case (`SRID`, `setSRID`).
An acronym inside a name stays upper case (`asMFJSON`, `asEWKB`, `asHexWKB`,
`asMVTGeom`, `geoPoseFrameSRID`); a standard name keeps its internal capitals
(`GeoPose`: `asGeoPose`, `poseFromGeoPose`). A predicate is `is` and a word
(`isSimple`, `isEmpty`, `isValidCell`). A name is declared unquoted.

No underscore appears in a SQL function a user calls. The underscore is kept
only where PostgreSQL, not the user, calls the function: type input and
output (`<type>_in`, `<type>_out`, `<type>_recv`, `<type>_send`,
`<type>_typmod_in`), index support (`<type>_gist_consistent`, …),
selectivity (`_sel`, `_joinsel`), and a function whose name begins with an
underscore, which is internal (`_trgeometry_geom_clip_polygon`). A type
modifier is PostgreSQL's: no other engine and no binding names one.

A word of a type position in a signature has one spelling: `boolean`,
`integer`, `float`, `text`, never `bool` or `int4`.

### 6.2 Choosing a name

An operation that several families share takes one bare name, overloaded by
argument type: `radius` over `cbuffer` and `tcbuffer`, `tDistance` over every
temporal type. An operation only one family has takes the family's type stem,
and its temporal form adds `t`. A name carries no suffix invented to tell
overloads apart.

A MobilityDB function answering an operation of PostGIS takes the PostGIS name
without `ST_`, first letter lower case: `buffer`, `convexHull`,
`symDifference`, `isSimple`, `asMVTGeom`, `points`, `unaryUnion`, `azimuth`,
`shortestLine`. A host library's operation keeps the library's word
sequence in camel case (`tjsonbExtractPath` for `jsonb_extract_path`), as the
library writes its name in camel-case languages.

A name is checked against the reserved words of PostgreSQL, of DuckDB and of
the SQL standard before it is declared. Where a reserved word forbids the bare
name, the name takes the type or class of its argument, and every member of
its family takes it too, so that a family is never split: `geoUnion`
(`union` is reserved) with `setUnion` and `spanUnion`; `stboxUnion` with
`stboxIntersection`; `poseNormalize` (`normalize` is routed to the standard
function); `getValue` (`value` is reserved). On a collision a name is renamed,
never quoted.

A function that PostGIS declares on the same arguments forbids the bare name
as a reserved word does, and its family follows: `geoEquals`, since PostGIS
declares `equals(geometry, geometry)`, with `geoOrderingEquals`.

A type stem is part of a name only where it tells apart two operations that
would otherwise share a name and argument types (`tjsonbContains`, value
containment, beside the time containment `spanContains`), or where it names a
format inside a wider type (`tjsonArrayLength` over a `ttext` holding JSON).
A suffix forced by PostgreSQL is part of the name: `…Tz` for the stable twin
of an immutable function, `…Text` for a text result over the same arguments,
`…Opr` (5.4).

No second SQL name is declared for an operation that already has one, and a
signature that only commutes or fixes an argument of an existing one is not
declared: new capability is a trailing argument with a default on the
existing signature.

### 6.3 Operators and the functions behind them

Every operator is also a function that runs the same code; the function is
what an engine without the operator calls. The function's name says what it
operates on.

| Operators | Name | Examples |
|---|---|---|
| `+`, `*`, `-` of sets, spans and span sets | the class of the first operand that is not a base value, and `Union`, `Intersection`, `Minus` | `setUnion`, `spanIntersection`, `spansetMinus` |
| `\|\|` | `setConcat`, `tConcat` | |
| `&&`, `@>`, `<@`, `-\|-`, `~=` | the class of the bounding box compared: `set`, `span`, `spanset`, `tbox`, `stbox`, `tpcbox`, and `Overlaps`, `Contains`, `Contained`, `Adjacent`, `Same` | `stboxOverlaps`, `spanContains`, `tboxAdjacent`, `spanSame` |
| the sixteen position operators | the class of the bounding box compared, and the position | `spanBefore`, `stboxLeft`, `tboxOverright`, `stboxBelow` |
| `<->` over temporal values | `tDistance` | |
| `\|=\|` | `nearestApproachDistance` | |
| `<->` over two non-temporal values | `distance`, or the class of a set, span or span set | `distance`, `setDistance`, `spanDistance`, `spansetDistance` |
| `+`, `-`, `*`, `/` of temporal numbers | `tAdd`, `tSub`, `tMul`, `tDiv` | |
| `&`, `\|`, `~` of temporal Booleans | `tAnd`, `tOr`, `tNot` | |
| `=`, `<>`, `<`, `<=`, `>`, `>=` | `eq`, `ne`, `lt`, `le`, `gt`, `ge`, and `cmp` the three-way comparison | |
| `?=`, `?<>`, `?<`, … | `e` and the operation spelled out | `eEqual`, `eNotEqual`, `eLessThan`, `eGreaterEqual` |
| `%=`, `%<>`, … | `a` and the operation spelled out | `aEqual`, `aLessThan` |
| `#=`, `#<>`, … | `t` and the operation spelled out | `tEqual`, `tGreaterThan` |
| `?&&`, `%&&` | `eOverlaps`, `aOverlaps` | |
| `@?`, `?@`, `@@`, `@=` of network points | the relation and `Rid` | `containsRid`, `containedRid`, `overlapsRid`, `sameRid` |

A bounding-box operator takes the class of the box it compares: a temporal
Boolean, text or JSON value is bounded by a time span (`span`), a temporal
number by a `tbox`, a spatial temporal value by an `stbox`, a temporal point
cloud value by a `tpcbox`, whatever the order of the arguments. A position
operator has a time form with `#` (`<<#`) for a value that has a value
dimension as well. An operator is never declared only to complete a family:
the boxes have no `-`, so there is no `stboxMinus`.

The first letter of a comparison or a spatial relationship of a temporal
value says how its condition is read over time: `e` ever, `a` always, `t`
temporal (a temporal Boolean). A name that carries this letter spells its
operation out, since an abbreviation collides with engine functions
(`eLt` reads as `elt` in Spark and Flink). The `t` of an arithmetic
operation or an aggregate (`tAdd`, `tCount`) is the prefix of the temporal
family and not this reading. The spatial relationships are `eContains`,
`eCovers`, `eDisjoint`, `eIntersects`, `eTouches`, `eDwithin`, their `a` and
`t` forms, over every spatial temporal type in both argument orders.

A distance between a box and anything is `nearestApproachDistance`; between
two values that are not boxes it is `distance` (or the class form). A box
reaches no other distance function. In MEOS, `nad_` names the function over a
temporal value (`nad_tcbuffer_stbox`, `nad_tgeo_stbox`) and `distance_` the
one over a static value; one function answers each pair of types:
`distance_pose_stbox` and `distance_cbuffer_stbox` answer
`nearestApproachDistance` of a pose and of a circular buffer with a box.

### 6.4 Names of common operations

| Operation | Names |
|---|---|
| restriction | `atValue`/`minusValue` (one value), `atValues`/`minusValues` (a set of values), `atSpan`/`minusSpan`, `atSpanset`/`minusSpanset`, `atTime`/`minusTime` (any time value), `atTbox`, `atStbox`, `atGeometry`, `atMin`, `atMax` |
| box bounds | `xMin`, `xMax`, `yMin`, `yMax`, `zMin`, `zMax`, `tMin`, `tMax`, `xMinInc`, `xMaxInc`, `tMinInc`, `tMaxInc` |
| box constructors | `stboxX`, `stboxZ`, `stboxT`, `stboxXT`, `stboxZT`, `geodstboxZ`, `geodstboxZT`, `tpcboxT`, `tpcboxZ`, `tpcboxXT`, `tpcboxZT` |
| subtype constructors | `<type>Inst`, `<type>Seq`, `<type>SeqSet`, `<type>SeqSetGaps` (`tintInst`, `th3indexSeq`) |
| values and time | `getValues` (the set, or for a temporal number the span set, of the values every type takes), `valueSet` (the set of values of a temporal number), `getTime`, `timeSpan`, `valueSpan`, `getValue`, `startValue`, `valueAtTimestamp` |
| path | `trajectory` (a type whose value is a point), `traversedArea` (a type whose value has an extent) |
| hash | `hash`, `hashExtended`, over every type |
| comparison | `eq`, `ne`, `lt`, `le`, `gt`, `ge`, `cmp`, over every type, including the types a host provides |
| similarity | `frechetDistance`, `dynTimeWarpDistance`, `hausdorffDistance`, `frechetDistancePath`, `dynTimeWarpPath` |
| version | `meosVersion`, `meosFullVersion`, and the engine's own `<engine>Version`, `<engine>FullVersion` (`mobilitydbVersion`) |

Every base type that has a temporal type has a set type `<base>set`, the
answer of `getValues`. A base type a host provides (`jsonb`, `jsonpath`,
`h3index`, `pcpoint`, `pcpatch`) takes, in every engine, the camel-case name
its sibling families give the operation (`jsonbPathExists` beside
`tjsonbPathExists`), the host's own names working beside it in PostgreSQL.

### 6.5 Parameter names

A parameter name is part of the API, since a call may name it, and has one
spelling in the SQL declarations and in the manual in both languages: the
byte order of a WKB writer is `endian`, the number of decimal digits of a
text writer `maxdecimaldigits`, the grid arguments `xsize`, `vsize`,
`vorigin`, `duration`, `torigin`, the time zone of a time grid `zone`, the
border of a grid `borderInc`, the earth model `spheroid` (section 8.4). A name
is the clearest short one and carries no underscore. An enumeration argument is
`text` (`interp text`, `null_handle text`).

## 7. Cell-index names

The cell families are `h3index`, `quadbin` and `s2cell`, with their set and
temporal types. An operation that more than one cell family has carries one
bare name, overloaded by argument type, over the static and the temporal types
alike, in the vocabulary of libh3, which the slots of `DggsCellOps`
(`meos/include/temporal/tcellindex.h`) use: `cellArea`, `cellToBoundary`,
`cellToChildren`, `cellToCover`, `cellToParent`, `cellToPoint`,
`compactCells`, `coverCells`, `getResolution`, `isValidCell`,
`uncompactCells`, `gridDisk`. A shared operation is named by this vocabulary
whatever the library of one family calls it. A family stem appears only in
the name of an operation no other cell family has, and the stem is derived by
one rule in every family, for its static and its temporal type alike:
`th3IsPentagon`, `tquadbinCellToQuadkey`, `ts2CellToToken`.

A cell name answers one quantity in one unit: `cellArea` answers square
metres and takes no unit argument. A cell is its own type: no cast turns an
integer into a cell, and its constructor validates.

A cell type carries the name of its grid's identifier: `h3index`, `quadbin`,
`s2cell`, and `t` before it for the temporal type (`th3index`, `tquadbin`,
`ts2cell`). In MEOS a cell family is `h3index_`, `quadbin_`, `s2cell_` and
their temporal prefixes (`tquadbin_cell_area`, `tquadbin_to_tgeogpoint`), and
the generic entries are `tcellindex_*` (`tcellindex_cell_area`). An entry of H3 carries the `h3index_`
prefix, never a bare `h3_`, which the h3 extension of PostgreSQL exports.

## 8. Casts and functions with an additional parameter

### 8.1 A cast has three faces

A cast from `type2` to `type1` is one MEOS function `type2_to_type1`, the
SQL function `type1(type2)`, and in PostgreSQL the operator form
`type2::type1`, wired by `CREATE CAST (type2 AS type1) WITH FUNCTION
type1(type2)`: `tint_to_tfloat`, `tfloat(tint)`, `tint::tfloat`. A cast lives
in MEOS, so that every engine and binding has it. A cast surfaces in SQL as
its target type's constructor and has no other name; a cast backed by a named
accessor keeps the accessor's name (`timeSpan` backs the cast to `tstzspan`,
`valueSpan` the cast to a span of values). A pose, whose value is planar or
geodetic, has the cast to each temporal point (`tpose_to_tgeompoint`,
`tpose_to_tgeogpoint`) beside the conversion `tpose_to_tpoint`, whose result
the pose decides.

**A spatial value has one conversion to a geometry.** A set of spatial values
converts to the collection of its values with `spatialset_to_geom` and
`spatialset_to_geog`. A temporal cell converts to the temporal point of its
centers (`th3index_to_tgeompoint`, `th3index_to_tgeogpoint`) and to the
temporal geometry or geography of its polygons, the type of `cellToBoundary`
through `cellToBoundary` itself and the other through a function of its own
(`th3index_to_tgeometry`, `tquadbin_to_tgeography`, `ts2cell_to_tgeometry`). A
cell has no cast to a geometry, since the PostGIS extension of h3-pg declares
the cast of `h3index` as the center of the cell: `cellToPoint` and
`cellToBoundary` name the two geometries in every grid. No type has a function
per output format ([Input and output](meos-io.md), section 4).

**The name states whether a geometry carries the time.** The conversion of a
temporal value to a geometry always writes the time of each instant in the M
coordinate, in seconds of Unix time, and its MEOS name ends in `_to_geomeas`:
`tpoint_to_geomeas` for a temporal point, `tgeo_to_geomeas` for a temporal
geometry or geography, and `tcbuffer_to_geomeas` for a temporal circular
buffer. In SQL it is the cast and the functions `geometry` and `geography`. A
shape has one part per instant, in the order of the instants, since the region
between two instants has no single time. The functions `trajectory` and
`traversedArea` never write the time, and `referenceGeometry` names the body of
a temporal rigid geometry, which has no cast to `geometry`. No function has a
parameter that states whether to write the time, and a single value or a set,
which has no time, converts to a geometry without an M coordinate.

### 8.2 Casts in the SQL engines and in the bindings

In every SQL engine a cast is the function `type1(type2)`, and `::` beside it
wherever the engine has the operator. A cast from `text` runs the input
function of the target type, for every type; a cast to `text` runs its output
function. The engines generate their casts from the catalog's `sqlCasts`.

In a binding the cast is the MEOS function itself, its C name written in the
idiom of the language (section 12): `tint_to_tfloat` in Python, Rust and
Java, `TintToTfloat` in Go and C#, `tintToTfloat` in JavaScript. A binding
casts the time types of its host through the MEOS conversions
([MEOS bindings algebra](meos-bindings-algebra.md)).

### 8.3 Additional parameters are part of the signature

An additional parameter is a trailing argument with a default, part of the
SQL signature and not of the name: `asText(…, maxdecimaldigits integer
DEFAULT 15)`, `asBinary(…, endian text DEFAULT '')`,
`traversedArea(…, boolean DEFAULT false)`, `atStbox(…, borderInc boolean
DEFAULT true)`. A binding exposes the SQL arity, filling an omitted argument
with its default. A C argument a wrapper binds to a literal is not a SQL
argument; the catalog states it as a bound argument and every binding passes
the same literal.

The wrapper of a function with a defaulted trailing argument reads it with
the shape the catalog derives the default from:

```c
bool spheroid = true;
if (PG_NARGS() > 2)
  spheroid = PG_GETARG_BOOL(2);
```

### 8.4 The earth model: `spheroid boolean DEFAULT true`

A function computing a measure, a distance or a distance test over
geography or geographic temporal values takes the earth model as its last
argument, `spheroid boolean DEFAULT true`: `true` computes on the spheroid,
`false` on the sphere, as PostGIS's `use_spheroid` does. The argument is named
`spheroid` everywhere. In SQL it is the last argument of `distance`,
`dwithin`, `length`, `cumulativeLength`, `speed`, `area`, `perimeter`,
`centroid`, `shortestLine`, `tDistance`, `nearestApproachDistance`,
`nearestApproachInstant`, `setDistance`, `minDistance`, `eDwithin`,
`aDwithin`, `tDwithin`, `spaceTimeVolume` and the similarity distances over
geography. A topological relationship (`intersects`, `disjoint`, `contains`,
`covers`, `touches`) takes no such argument in SQL.

In MEOS the earth model is the last `bool spheroid` argument of every public
function with a geography form, ignored for a geometry (`tpoint_length`,
`geo_distance`, `stbox_area`); a `geo_X` function takes it exactly where its
`geog_X` computation does (`geo_intersects`, `geo_disjoint`, `geo_dwithin`,
`geo_distance`), and a SQL function without the argument binds it to `true`.
An operator over geography answers on the spheroid through its `Opr`
function; a caller wanting the sphere calls the function with `false`. The
argument concerns measures; how a temporal geographic point interpolates
between instants is not a parameter.

## 9. Readers and writers

A type is read from a format by `<type>From<Format>` and written by
`as<Format>`; the formats are `Text`, `EWKT`, `Binary`, `HexWKB`, `EWKB`,
`HexEWKB` and `MFJSON`: `tintFromText`, `tgeompointFromBinary`,
`th3indexFromHexWKB`, `tgeompointFromMFJSON`; `asText`, `asBinary`,
`asHexWKB`, `asEWKB`, `asMFJSON`. The `E` forms carry the SRID, and a type
whose SRID its plain forms omit has them; a box writes its SRID in its plain
forms and has none. MF-JSON belongs to the temporal types. A type whose one
string form is its hexadecimal WKB has no text name of its own (`raquet`:
`raquetFromHexWKB` and `asHexWKB`). The text and binary forms are four
formats, never aliases of each other, and the binary forms are `Binary`,
never `WKB`, in a name.

In MEOS a reader is per type (`intset_in`, `tint_in`) and a writer per
template (`set_out`, `span_out`, `spanset_out`, `temporal_out`), since a text
does not state its type; the binary writers are `<type>_as_wkb`,
`<type>_as_hexwkb`, `<type>_as_ewkb`, `<type>_as_hexewkb`
(`geo_as_ewkb`), and the byte order is decoded from `endian` by
`wkb_variant_from_endian`. Every public MEOS function returning `char *` takes
a `size_t *size_out`. The type input and output functions `<type>_in` and
`<type>_out` are the plumbing of `CREATE TYPE`; no engine or binding names
them as user functions. A type a library defines keeps the library's I/O.

A key of an MF-JSON value is the name of the SQL accessor of its component,
never a C field name: a temporal network point writes `route` and `position`.
A key that is not a component of the value keeps the spelling MEOS reads and
writes: the bounds of a sequence are `lower_inc` and `upper_inc`.

## 10. The SQL engines

### 10.1 One query, every engine

Every engine answers MobilityDB's SQL names with MobilityDB's arguments, so
that one query runs unchanged on every engine. Where an engine cannot carry a
MobilityDB name, the name it takes is stated once, by `@altsqlfn` on the
wrapper, read by every engine from the catalog's `altSqlName`, and listed in
chapter 18; nowhere else does a name differ. MobilityDB declares only its own
names and never an `altSqlName`.

An engine cannot carry a name when it defines the name itself, when its
parser accepts the name only quoted, or when its binder owns the name. No
engine, test, example or document calls a function through a quoted
identifier: a name that needs quoting is renamed where it is decided.
`tools/scripts/check_sql_engine_names.py` refuses a name a binding registers
that DuckDB, Spark, Flink or NebulaStream owns, each engine's names measured
with the engine itself, its parser and its built-in functions, at the
version the bindings build against.

### 10.2 The names Spark and Flink take

Spark and Flink resolve a function by its name alone, ignoring case. A
MobilityDB name either engine defines or refuses unquoted takes, in both
engines and only there, the prefix of the class or the base type of its
argument; Spark and Flink carry one name set. The rules of the prefix are:

- an operation that also applies to a base type takes the base type's name
  (`floatRound`, `geoLength`, `textLower`, `intAbs`); over a set, span, span
  set or temporal value of another kind it takes the class (`spanLower`,
  `temporalLowerInc`); over a box or a type of its own it takes the type
  (`stboxRound`, `cbufferTransform`, `rasterWidth`);
- the internal classes `talpha`, `tnumber`, `tspatial`, `tgeo`, `tpoint` are
  never a prefix, and a leaf type (`floatspan`, `intset`) is never the class;
- functions that belong together take the same prefix (`spanLowerInc` with
  `spanLower`, `geoCumulativeLength` with `geoLength`), and one operation
  keeps one spelling across classes;
- `trgeometry` takes `geo`; geometry and geography share `geo`;
- the names a raster and a raquet share take their type even where the
  engine defines no such name (`rasterWidth`, `raquetWidth`);
- a function PostgreSQL provides takes `pg` where its name differs from
  another name only in case (`pgJsonbSet` beside the cast `jsonbset`); a cast
  function keeps its type name;
- a function returning rows returns an array (`setUnnest`, `temporalUnnest`);
- the constructor `set` is `setMake`;
- an aggregate sharing its name with a function takes `Agg` (section 11).

A name no engine owns keeps its MobilityDB spelling. PostgreSQL declares no
function for a Spark or Flink name.

### 10.3 DuckDB and the other engines

DuckDB keys a function by its name and argument types, so it keeps every
MobilityDB name it can overload, its built-ins included (`round(tfloat, 1)`).
It takes the engine name where its binder owns the name (`unnest` is
`setUnnest` and `temporalUnnest`) and where a scalar and an aggregate share
it (section 11). DuckDB accepts no operator containing `#` or `?`, so a
DuckDB query writes those operators' functions. A type registers under its
MEOS name (`tgeompoint`, `quadbin`), and a type of a host extension under the
host's name.

MobilityFlink and MobilityNebula answer Spark's names, each reading the
catalog's `altSqlName` where it states one and the SQL name otherwise. Each engine answers its own version as
`<engine>Version` and `<engine>FullVersion` and MEOS's as `meosVersion` and
`meosFullVersion`, never another engine's. A function only one engine has
keeps its own name in that engine (`temporalFooter`,
`pointCloudSchemaRegister` in MobilityDuck).

### 10.4 The types of Spark and Flink

Spark and Flink carry a MEOS value in the same way. Each SQL type of MobilityDB
is one type of the engine, a user-defined type in Spark and a `RAW` type in
Flink, never a type of bytes or of text that every MobilityDB type shares. Two
rules follow:

- a name is registered once, and the types of the arguments choose the overload
  and its result type while the engine plans the query, so `maxValue` answers an
  integer for a `tint` and a double for a `tfloat`, and a call over types that no
  overload takes is refused before a row is read;
- both types hold the same bytes, read from the catalog: the memory image of the
  value where `typeEncodings` states one for its C type (`image`), and otherwise
  the form its codec writes, the WKB of a cell or the text of a `box2d`. A
  pointer to the memory of MEOS never crosses the engine.

These bytes belong to the engine that runs the query. A value leaves it for a
file, another engine or a program through a writer of section 9, and enters
through a reader. One generator writes the two surfaces, from the same overloads,
so the two engines have the same functions over the same types.

## 11. Aggregates

An aggregate keeps its MobilityDB name in every engine: `tCount`, `tSum`,
`tAvg`, `tMin`, `tMax`, `tAnd`, `tOr`, `tCentroid`, `wCount`, `wSum`, `wMin`,
`wMax`, `wAvg`, `extent`, `merge`, `rasterUnion`, `tNumPoints`, `tDensity`.
An aggregate that shares its name with a function keeps the name in
MobilityDB, where PostgreSQL tells them apart by their arguments, and is
`<name>Agg` in DuckDB, Spark and Flink, which hold one function per name:
`tMin`, `tMax`, `merge`, `appendInstant`, `appendSequence`, `sameAlignment`,
`tAnd`, `tOr`, `setUnion`, `spanUnion` and `spansetUnion`. `wAvg` is `wAvgAgg`
there too, since DuckDB defines `wavg`. The `Agg` name is stated by
`@altsqlfn <name>Agg()` on the aggregate's transition wrapper, beside
`@sqlfn <name>Transition()` and `@sqlaggfn <name>()`; MobilityDB declares no
`Agg` twin.

An aggregate is `<name>Agg` in MobilityDB too only when PostgreSQL refuses
the bare name, because a function of that name takes the same argument types:
`reachabilityFilterAgg` beside `reachabilityFilter`, `summaryStatsAgg` beside
`summaryStats`. A new aggregate declares one name.

The functions of an aggregate are named after it and the step:
`<agg>Transition`, `<agg>Combine`, `<agg>Final`, and `<agg>Serialize` and
`<agg>Deserialize` where the state is serialized (`tSumTransition`,
`tSumCombine`, `tSumFinal`, `reachabilityFilterAggTransition`). A transition
has one version per type of value; a combine and a final take only states, so
each is one function per aggregate, and a final is declared once per result
type with `FINALFUNC_EXTRA`. Two aggregates never share a SQL support
function: each (aggregate, step) has its own name over the shared C function.
The MEOS transition carries `@csqlaggfn #<agg>Transition()`, last in its
block; the combine and final functions carry no tag.

## 12. The programming-language bindings

### 12.1 Two layers

A binding has a function layer, one member per MEOS function, and an object
layer of classes, methods and operators. Both are projections of the MEOS
catalog; a binding's generator holds no naming rule beyond the casing of its
language, and a binding never names a function by its own choice nor keeps an
alias of an irregular name.

The function layer names a MEOS function by its C name in the idiom of the
language. The object layer names a method by the canonical SQL name of its
function, in the idiom of the language: `atGeometry`, `timeSpan`,
`douglasPeuckerSimplify`, never a name derived from the C function, and
never a spelling the language's standard library would choose: `eLessThan`
is `e_less_than` in Rust, not `ever_lt`, and `tEqual` is `t_equal`, not
`temporal_eq`. Where the language's documentation indexes aliases
(Rust's `#[doc(alias)]`), each method lists the C name and the SQL name of
its function, so a search for either finds it. A constructor from a base
value, `<base>_to_<type>`, is the method `from<Base>` of the class it builds:
`int_to_set` is `IntSet.fromInt`, as `float_to_tbox` is `TBox.fromFloat`.

| Binding | Function layer | Example | Object layer | Example | Classes |
|---|---|---|---|---|---|
| PyMEOS, PyMEOS-CFFI | C name | `tint_to_tfloat` | snake case | `at_geometry` | `<TypeCamel>` |
| meos-rs | C name | `tint_to_tfloat` | snake case | `at_geometry` | `<TypeCamel>` |
| JMEOS | C name | `tint_to_tfloat` | lower camel case | `atGeometry` | `<TypeCamel>` |
| GoMEOS | upper camel case | `TintToTfloat` | upper camel case | `AtGeometry` | `<TypeCamel>` |
| MEOS.NET | upper camel case | `TintToTfloat` | upper camel case | `AtGeometry` | `<TypeCamel>` |
| MEOS.js | lower camel case | `tintToTfloat` | lower camel case | `atGeometry` | `<TypeCamel>` |
| MEOS.jl | C name | `tint_to_tfloat` | snake case | `at_geometry` | `<TypeCamel>` |

A type token inside a method name is one word, as the SQL type spells it
(`spanset`, `tstzspan`), although the class is `SpanSet`. A function the
standalone library exposes under a PostgreSQL name is reached by that name
(`date_in`), never by its `pg_` twin. A binding's own version function is
named in its idiom after the binding.

### 12.2 Operators and overloads

A binding whose language overloads (JMEOS, MEOS.NET) declares one overload
per MEOS function with its exact types. A binding whose language does not
(PyMEOS, meos-rs, GoMEOS, MEOS.js) declares one method per name over every
overload, choosing the MEOS function from the type of the operand at run
time. No overload is left out and no name is added for a binding's sake.
Where several functions of one class share a SQL name with different value
types, the method takes the value type as suffix, the same in every language.

The operation onto a right operand follows the SQL commutator: a commutative
operation has no reflected member, an operation with a converse is the
converse's member (`contains` for `<@` reflected), and an operation without
one is a static member of the forward name with the operands in SQL order
(`tSub(5.0, tf)`). An operator whose name collides with an inherited member
of another meaning takes its SQL function name (`tjsonbContains`). The
operator syntax a language offers (Python's dunders, Rust's traits, C#'s
operators) is kept beside the method and calls the same function. Where the
language's standard library pairs an operator with a checked method, the
binding does the same: in Rust, `a - b` (`std::ops::Sub`) panics when MEOS
answers nothing, as `&` and `|` do on `TBool`, and `checked_sub` answers the
`Option`; `PartialEq` and `PartialOrd` compare two values as a whole, through
MEOS's `eq` and `cmp`. A binding whose language imports every trait of a
module at once (Rust's `use meos::*`) declares each method name in one trait
only, so no call needs to name its trait.

A comparison or relationship whose SQL name carries the letter `e`, `a` or
`t` of section 6.3 has, beside its method, a method under the readable name
the catalog derives (`readableName`: `everLessThan`, `alwaysIntersects`,
`temporalDwithin`), calling the canonical one; the import that brings the
canonical method into scope brings the readable one too (Rust's prelude
re-exports the trait that declares it). A size is the member of its
MEOS name, hooked into the language's size protocol where one exists.

The language of MEOS.jl, the binding for Julia, chooses a method from the types
of all its arguments, and a method belongs to no class. Such a binding declares
one function per name, with one method per MEOS function and its exact types.
Every operation takes its operands in SQL order under its one name, whichever
side its value is on (`contained(3, span)`, `adjacent(5, span)`), so none is
static or reflected for its right operand. A member that takes no value of its
class takes the class first (`from_text(TInt, text)`). A name that the standard
library exports with another meaning stays a name of the module, which its
import does not bring (`MEOS.length`).

### 12.3 Aggregates, enumerations, errors

An aggregate is a static member of the class of its values, named
`altSqlName` where the catalog states one and its SQL name otherwise.

An argument or result whose enumeration has a text pair in the catalog
crosses every binding as text, read and written through MEOS's own functions
(`interptype_from_string`, `interptype_name`), as SQL writes it (`'linear'`);
a binding declares no enumeration of its own for it. The constants of an
enumeration a binding carries keep the catalog's names, type and members
(`interpType`, `INTERP_NONE`), with the one change a language forces (Go
exports `InterpType`).

A binding declares the error base `MeosException` and one error type per error
code under the name the catalog's `objectModel.errors` states for it, and
computes none: `Meos` and the words of the code, read without `MEOS_ERR_`,
each capitalized, and `Exception`, an acronym written as the catalog's table
of acronyms writes it (`MeosInvalidArgValueException`,
`MeosMFJSONInputException`, `MeosGeoJSONOutputException`).

## 13. Errors and enumerations in MEOS

An error code is `MEOS_ERR_<WORDS>` in the `errorCode` enumeration
(`MEOS_ERR_FEATURE_NOT_SUPPORTED`). A function states the value it answers on
an error with `@errval`, never in prose
(`tools/scripts/check_error_sentinels.py`): `NULL` for a pointer, `-1` for a
distance or a count, `INT_MAX` for a comparison, whose domain is −1, 0 and 1;
a Boolean that can fail is an `int` answering −1, 0 or 1.

An enumeration a binding crosses has a public pair `<enum>_name` and
`<enum>_from_string`, the enumeration's name in lower case: `interptype_name`,
`tempsubtype_name`, `indexsearchop_name`, `sptreekind_name`,
`nullhandletype_name`, `meospixtype_name`, `meostype_name`,
`meosoper_name`. An unknown name raises `MEOS_ERR_INVALID_ARG_VALUE`. The
tokens of an enumeration are the SQL words (`indexsearchop_name` answers
`overlaps`, `contains`, `left`, …). The type enumeration is `MeosType` and the
operator enumeration `MeosOper`. A member that would collide with a common
token carries its enumeration's prefix.

## 14. Type names

The name of a type is the first string of its row of `MEOS_TYPE_NAMES` in
`meos/src/temporal/meos_catalog.c`, lower case: `intset`, `tstzspanset`,
`tgeompoint`, `h3index`, `trgeometry`. A temporal type is `t` and its base
type; a set type is its base type and `set`. A type constructor function
carries the type name (`th3indexSeq`). Every engine registers a type under
this name.

The class name of a type in a binding is the second string of the row, in
which each capital starts a word: `TInt`, `TBigInt`, `BigInt`, `STBox`,
`TsTzSpanSet`, `GeomSet`, `NPoint`, `CBuffer`, `TRGeometry`, `TPCBox`,
`TPoseChain`; a name an outside owner spells keeps its spelling (`Jsonb`,
`JsonPath`, `Quadbin`, `RaQuet`, `H3Index`, `S2Cell`, `TimestampTz`). A
binding never computes a class name.

In the manual, the time types `timestamptz`, `tstzset`, `tstzspan` and
`tstzspanset` together are written `times`, since `time` is a SQL type; a
constructor or a reader is stated by its metavariable (`ttypeFromText`,
`tspatialFromEWKT`), a concrete type appearing only in an example. A
family chapter opens by binding the manual's metavariables to its own types
("the notation `base` represents a `cbuffer` and the notation `ttype` a
`tcbuffer`") and writes every list of its types with them: the circular
buffer chapter writes `{geometry,base,ttype}`, never
`{geometry,cbuffer,tcbuffer}`. No chapter coins a metavariable of its own, so
a reader learns each one once, and a type that joins a family is covered by
the signatures already written. The prose says "spatiotemporal" and
"periodic temporal values".

## 15. Deprecation and renaming

A name is renamed, not removed: a symbol that does not resolve under its name is first
searched under another name, and a rename reaches every place that spells
the name in one change — the MEOS declaration and definition, the commented
declarations of the same header, the wrapper, the `CREATE FUNCTION`, the
operator `PROCEDURE`, the tags, the manual in English and Spanish, and the
tests. A defect of one member of a family is fixed by making the member
follow the family. A source comment never narrates a rename.

A SQL name of the previous release that a release renames or re-signs lives
one release as a deprecated alias in a `*_deprecated.in.sql` file of its
family, a `LANGUAGE SQL` function calling its successor, whose `COMMENT`
reads `Deprecated, removed in MobilityDB <next>: use <successor>`
(`valueSet(tgeompoint)`, `mobilitydb_version()`). Where PostgreSQL refuses
an SQL function over an argument type, the alias is a `LANGUAGE C` function
of its successor's wrapper (`create_trip(record[], timestamptz, boolean,
text)` of `Create_trip`), and an aggregate alias is an aggregate over its
successor's support functions (`spanUnion(intspanset)`). An alias carries no
tag, and the catalog leaves out an aggregate whose `COMMENT` reads
`Deprecated`, so no binding generates an alias, and new code never calls one. A name no release has
shipped has nothing to deprecate. A renamed MEOS C function is renamed
outright, with no macro or alias, and listed in the release notes; a binding
type renamed by a release is renamed directly. A binding whose users call
released member names keeps them one release as deprecated aliases that warn
and name their successor.

## 16. Versioning and stability

This document is versioned by its own `vX.Y.Z`. A new rule, or a rule a
newer decision changes, raises the minor version and is projected into
chapter 18 in English and Spanish in the same change; a correction of a
statement raises the patch version. A name that departs from this document
is renamed through section 15, not recorded here as an exception.

## 17. Out of scope

The names of SQL tables and columns of applications, of files and
directories of the source tree, of repositories and packages, and of test
fixtures are not stated here; neither is the content of a function, its
semantics or its arguments beyond their names. The SRID of each type, the
formats themselves and the exact geometry are stated by their own
specifications.

## 18. References

- [Input and output](meos-io.md), the readers and writers of every type.
- [Spatial reference systems](meos-srid.md), the functions on SRIDs.
- [MEOS bindings algebra](meos-bindings-algebra.md), how a binding reaches
  its host's types through casts.
- [MEOS API draft](meos-api-0.1-draft.md), the catalog the bindings are
  generated from.
- Chapter 18 of the manual, `doc/portable_sql.xml`, and its Spanish
  translation, `doc/es/portable_sql.xml`.
- The PostGIS reference, for the names of section 6.2 taken from PostGIS, and
  the H3 API reference, for the vocabulary of section 7.

## 19. Consumers

The MEOS-API catalog reads the names of this document from the public
headers, the tags and `meos/src/temporal/meos_catalog.c`, and every engine
and binding generates its surface from the catalog: MobilityDuck,
MobilitySpark, MobilityFlink and MobilityNebula their SQL
functions, PyMEOS, PyMEOS-CFFI, meos-rs, JMEOS, GoMEOS, MEOS.NET and MEOS.js
their function and object layers. The manual states the SQL names; chapter 18
states to users what an engine changes. A new engine or binding derives its
names from the catalog by the rules of sections 10 and 12 and needs no table
of its own.

## 20. References to the implementation

The public headers of `meos/include`, the tags of `mobilitydb/src`, the SQL
declarations of `mobilitydb/sql` and `MEOS_TYPE_NAMES` in
`meos/src/temporal/meos_catalog.c` are authoritative; the checks
`tools/scripts/check_sqlfn_names.py`, `tools/scripts/check_csqlfn.py`,
`tools/scripts/check_sqlop_tags.py`, `tools/scripts/check_param_keywords.py`,
`tools/scripts/check_sql_engine_names.py`,
`tools/scripts/check_int64_in_headers.sh`,
`tools/scripts/check_typedef_sites.py`,
`tools/scripts/check_error_sentinels.py` and
`tools/scripts/check_spatialrel_orthogonality.py` enforce parts of it. A
disagreement between this document and the code is a defect of one of them,
reported as an issue of MobilityDB citing the name that contradicts it.
