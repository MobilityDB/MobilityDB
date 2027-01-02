<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Spatial Reference Systems
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Spatial Reference Systems — Specification

| | |
|---|---|
| Scope | Where every spatial type of MEOS and MobilityDB takes its SRID from, what its readers accept and refuse, what its writers write, and what `SRID`, `setSRID`, `transform` and `transformPipeline` do for it |
| Reference | `meos/src/geo/tspatial_srid.c`, `meos/src/geo/tspatial_parser.c`, `meos/src/temporal/type_in.c`, `meos/src/temporal/type_out.c`, `meos/src/pointcloud/schema_hook.c`, `meos/src/npoint/ways.c` |

## 1. Scope and intent

A spatial value of MEOS states its coordinates in a spatial reference system
named by an SRID. Most types hold their SRID in the value, as a PostGIS
geometry does. Three kinds of type take it from elsewhere and hold none of
their own: a network point takes the SRID of the road network it lies on,
a point cloud value the SRID of the schema its pcid names, and a cell of a
discrete global grid the SRID of WGS84. This document states, for every type,
where its SRID comes from and what each function does with it. It describes
the code; a statement here that the code contradicts is a defect of this
document.

## 2. Notation

*SRID 0* is the unknown reference system. *Known* means a positive SRID.
`meos_geo.h` names the first `SRID_UNKNOWN`, and names `SRID_INVALID` the SRID
above the maximum that a function answering an SRID answers on a miss, as
`meos_pc_schema_srid` does for a pcid naming no schema.
A function is named by its SQL name; the MEOS function that answers it is
given with its source file.

## 3. The source of the SRID

| Types | SRID | Held in |
|---|---|---|
| `geometry`, `geography`, `geomset`, `geogset`, `tgeompoint`, `tgeogpoint`, `tgeometry`, `tgeography` | the value's | the serialized geometry; a set or temporal value also keeps it in its bounding box |
| `stbox` | the box's | the `srid` field of `STBox` |
| `cbuffer`, `cbufferset`, `tcbuffer` | the value's | the `srid` field of `Cbuffer` |
| `pose`, `poseset`, `tpose`, `posechain`, `posechainset`, `tposechain` | the value's | the `srid` field of `Pose` and `PoseChain` |
| `trgeometry` | its poses' | the poses; the reference geometry is placed in their system |
| `raster` | the raster's | the raster header |
| `npoint`, `nsegment`, `npointset`, `nsegmentset`, `tnpoint` | the network's | nowhere: `get_srid_ways` reads the `ways` table in PostgreSQL and the ways CSV in MEOS (`meos_set_ways_csv`) |
| `pcpoint`, `pcpatch`, `pcpointset`, `pcpatchset`, `tpcpoint`, `tpcpatch` | the schema's | nowhere: `meos_pc_schema_srid` reads the schema the pcid names |
| `tpcbox` | the schema's | the box keeps it beside its pcid, and its readers resolve it from the schema |
| `h3index`, `th3index`, `quadbin`, `tquadbin`, `s2cell`, `ts2cell` | 4326 | nowhere: every cell is in WGS84 |
| `tbox`, `raquet` | none / 4326 | a `tbox` has no spatial dimension; a `raquet` tile states its extent in 4326 |

The reference geometry of a `trgeometry` states the SRID of its poses, so the
value states one SRID, and `setSRID` sets both.

### 3.1 The schema of a pcid

pgPointCloud keeps the SRID of a schema in the `srid` column of
`pointcloud_formats` and offers no function to change it. MobilityDB reads a
schema from its own `pointcloud_schemas` and `pointcloud_dimensions` tables
first, then from `pointcloud_formats` (`mobilitydb_pc_schema`); standalone
MEOS reads the schemas registered with `meos_pc_schema_register*` or the
document set with `meos_set_pointcloud_schemas_xml`. The schemas are read
again for each statement, so a change to a schema's row reaches the next
statement.

### 3.2 The road network

In PostgreSQL the SRID of the network is the SRID of the geometries of
`public.ways`; in MEOS it is the SRID of the routes of the ways CSV. A
network whose SRID is 0 accepts any SRID a value states.

## 4. The SQL functions

| Types | `SRID` | `setSRID` | `transform(·, srid integer)` | `transform(·, pcid integer)` | `transformPipeline` |
|---|---|---|---|---|---|
| geo, stbox, cbuffer, pose, posechain, trgeometry and their sets and temporals | ✓ | ✓ | ✓ | | ✓ |
| raster | ✓ | | ✓, and `transform(rast, alignto raster)` | | ✓ |
| npoint, nsegment, tnpoint | ✓ | | | | |
| pcpoint, pcpatch, tpcpoint, tpcpatch, tpcbox | ✓ | | | ✓ | |
| pcpointset, pcpatchset | | | | ✓ | |
| cell types | | | | | |

A type whose SRID is not its own has no `setSRID`: the SRID of a network
point is changed by its network, and that of a point cloud value by moving it
into another schema. `setSRID` reinterprets the coordinates and never moves
them; `transform` moves them.

Every `setSRID` reads its SRID as `setSRID` of a geometry does, which reads it
as PostGIS's `ST_SetSRID`: the invalid SRID is refused, a negative SRID is the
unknown SRID 0, which is set, and an SRID above the maximum folds into the
reserved range. A value and its bounding box state the SRID set. In MEOS, where
every spatial type has a setter, a network point, a cell and a point cloud value
refuse any SRID other than the one of their network, of WGS84 or of their
schema.

### 4.1 Transforming a point cloud value

`transform(<type>, pcid integer)` moves a point cloud value into the schema of
another pcid, which states the target SRID and how the coordinates are
stored. X, Y and Z are reprojected from the SRID of the source schema to that
of the target schema; the other dimensions are matched by name, and a
dimension the source lacks takes 0, as pgPointCloud's `PC_Transform` fills it.
A coordinate that does not fit its target dimension at its scale and offset
is refused rather than clamped. A `tpcbox` transforms its extent and takes the
target pcid. No `transform(<type>, srid integer)` is declared for these types,
and the transformation of MEOS to an SRID refuses them (`datum_transf_pj`).

### 4.2 Transforming a box

The transform of a box is a region whose sides bend, and its extremes are not
those of the corners. `transform(stbox, srid integer)`, `transformPipeline` of
an `stbox` and `transform(tpcbox, pcid integer)` answer a box that **holds the
transform of every position of the box**, so a filter on a transformed box
loses no value, within the limits stated below for the systems without a proof.
The box is in general larger than the smallest one that does, and transforming
a box and back yields a box that holds the initial one when its longitudes are
between -180 and 180 and each of its positions has a transform. A position
outside the map of a system has none, as one for which PROJ answers a latitude
beyond 90 degrees: the box holds the transform of the others, and a box without
any is an error. A box whose bounds are equal in every dimension is a position,
and is transformed as one. A box with a period alone takes the target SRID.

A transformation between two systems is the composition of three maps, each of
which answers a box holding the image of a box:

1. **From the first system to its longitudes and latitudes.** The projection is
   one to one and smooth within its area, so no coordinate has an extreme
   inside the box, and along an edge one has an extreme only at an end or where
   the image of the edge is parallel to an axis.
   The table states where that happens, and the bounds are read there. A box
   that holds a pole, or reaches the meridian where the map is cut, holds every
   longitude.
2. **From the longitudes and latitudes of one datum to those of the other.**
   PROJ keeps several operations between two systems and chooses one for each
   position, so the displacements of every operation whose area meets the box
   are united, with those of the operation PROJ takes outside every area when
   the box is not within one, or one leaves a position unanswered. The
   displacements are read at 49 positions of the box, at each of its two
   heights, and the interval they span is widened by half its length on each
   side. So is what the inverse of a projection by PROJ leaves, a millimetre
   for the cylindrical equal-area one.
3. **From the longitudes and latitudes to the second system**, as the first.

| Projection | Where the image of an edge is parallel to an axis |
|---|---|
| Mercator, equidistant cylindrical, cylindrical equal-area | along all of it: meridians and parallels are the axes of the map |
| transverse Mercator, Cassini-Soldner | on the central meridian and on the equator |
| Lambert conic conformal, Albers | on the meridians a multiple of `90 / n` degrees off the central one, `n` being the cone constant |
| polar stereographic | as a conic one with `n = 1` |

- *Conic and polar.* A meridian is a line through the point where all meet,
  turned by `n (λ - λ0)` from the vertical, and a parallel is a circle about
  that point, at right angles to it. Either is parallel to an axis where the
  turn is a multiple of 90 degrees.
- *Transverse Mercator.* The map is conformal, so the turn of the meridians is
  a harmonic function of the isometric coordinates. It is 0 on the central
  meridian and on the equator and positive on the rest of the boundary of the
  quadrant between them, hence positive inside by the maximum principle, and
  it stays under 90 degrees up to the 80 degrees from the central meridian for
  which the projection is read.
- *Cassini-Soldner.* On the sphere `sin x = cos φ sin λ` and
  `tan y = tan φ / cos λ`, whose derivatives are 0 at `λ = 0`, at `φ = 0` and at
  90 degrees only.

A projection absent from the table, such as an oblique one or the Lambert
azimuthal equal-area one, a system that is not projected nor in longitudes and
latitudes in degrees, such as one in grads, a pipeline, whose systems are not
stated, and a box that reaches outside what is read of a projection, such as
more than 80 degrees from the central meridian of a transverse one, have no such
proof. The box is then the one of 21 positions along every edge, moved outward
by the largest second difference between three consecutive ones, eight times the
distance of a smooth curve from its chord. It may miss positions where the
projection stretches without bound, as for a box of the whole world in a
transverse or an azimuthal projection. The displacements of a change of datum
are likewise measured and not proven.

A geocentric system has extremes inside a box, and the parts of a pipeline are
unknown, so lines through the box along each axis are read as well, 11 of them,
or 11 by 11 with heights, with the same margin. So they are where the map of a
system ends within the box, and the last position of the map on each line is
found by halving. A pole is asked for at 36 longitudes, and at 360 where the map
ends within the box, since it is a line in many maps. A box that holds one holds
every longitude, and every latitude when the map lies between the lines. So does a box within a tenth of a degree of
a pole, about which a change of datum takes any longitude, and one that the end
of the map cuts and that holds three quarters of the turn. A part of the map
between the lines that holds no pole is not found.

The longitudes of a box are one interval. PROJ answers a longitude stated
beyond 180 or -180, as in a box across the antimeridian from 170 to 190, as it
is or in the turn from -180 to 180, according to the operation, so a result
that passes one of them holds both: from -180 to 190.

An `stbox` with a Z dimension transforms its heights with the displacements of
step 2, or with the positions along the edges that join its two heights and
along the lines through the box.

## 5. Readers and writers

### 5.1 What a reader accepts

| Types | A stated SRID |
|---|---|
| SRID held in the value | is stored; within one temporal text, two known SRIDs that differ are refused and an unknown one takes the other's |
| geodetic types (`geography`, `tgeogpoint`, …) | none stated means 4326 |
| network points | must equal the SRID of the network |
| point cloud values | must equal the SRID of the schema; a `tpcbox` keeps the stated SRID when its pcid is 0, names no schema, or names a schema stating SRID 0 |
| cell types | must be 4326 |

The binary readers check the SRID of the WKB header the same way, and the
MF-JSON reader the SRID its `crs` member states: a `crs` stating another SRID
than the one a network point, a cell or a point cloud value takes is refused,
and a `crs` stating the unknown SRID states nothing.

### 5.2 What a writer writes

`asText` and `asBinary` write no SRID. `asEWKT`, `asEWKB` and `asHexEWKB`
write a known SRID, for every type that has these functions, the types whose
SRID is derived included, so that a value written by one database is read by
another whose network or schema states the same SRID. `asMFJSON` writes a
known SRID as its `crs`.

## 6. Values of different SRIDs

An operation on two values of different SRIDs is refused, SRID 0 counting as
different from any known SRID: their coordinates are not in one system, as
metres and yards are not one unit. Two `tpcbox` values must also share their
pcid.

## 7. Related specifications

- [Input and output](meos-io.md), the readers and writers of every type and
  the SRID their extended forms carry.

## 8. References to the implementation

The getters dispatch through `spatial_srid` and `tspatial_srid`, the setters
through `spatial_set_srid`, and the transformations through
`datum_transf_pj`, all in `meos/src/geo/tspatial_srid.c`; the comparison of
two SRIDs is `ensure_same_srid`. A correction to this document cites the
function that contradicts it.

The box holding the transform of a box is `pj_region_box` in
`meos/src/geo/pj_region.c`.
