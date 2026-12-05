<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Temporal Rigid Geometries
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Temporal Rigid Geometries — Behaviour Specification

| | |
|---|---|
| Version | v1.0.0 |
| Scope | What a temporal rigid geometry is, what its distances, relationships, restrictions and traversed area answer over each body, motion and argument, and what it refuses |
| Reference | `doc/temporal_rigid_geometries.xml` (the manual chapter), `meos/src/rgeo/trgeo_distance.c` and `meos/src/rgeo/trgeo_distwalk.c` (distances), `meos/src/rgeo/trgeo_spatialrels.c` (relationships), `meos/src/rgeo/trgeo_geom_clip.c` (restrictions), `meos/src/rgeo/trgeo_spatialfuncs.c` (traversed area) |

## 1. Scope and intent

A temporal rigid geometry, the type `trgeometry`, is a moving body whose shape
does not change: a reference geometry, fixed in the frame of the body, carried
by a temporal pose that translates and turns it. The body at an instant is the
reference geometry placed by the pose at that instant. A ship whose hull keeps
its outline, a car of a driving dataset, a parcel on a conveyor are such
bodies.

This document states what MEOS, and therefore MobilityDB and every binding
generated from MEOS, answers for a temporal rigid geometry. It is
prescriptive. Every answer it states is the answer of the placed body, never of
the reference geometry at the origin. The distances, and the relationships
read through them, are exact in the sense of section 4.1; the one answer read
at sampled placements is the region a turning body covers, whose bound section
7 states. A case the type does not yet answer is refused with an error; section
10 lists those cases.

## 2. Notation

The *reference geometry* is the geometry the value holds once, in the frame of
the body. The *pose* at an instant is a position and an orientation: an angle
in two dimensions, a unit quaternion in three. A *placement* is the reference
geometry moved and turned by the pose at an instant; the *body* at an instant
is its placement. A value *translates* in a segment where its orientation does
not change, and *turns* where it does. *Linear*, *step* and *discrete* are the
interpolations of the value. In the examples, a time is written without its
time zone, in the zone the regression tests record it in.

## 3. The value

### 3.1 The reference geometry and the pose

The reference geometry is a polygon, of any shape and with any holes, or a
polyhedral surface, and has the dimensions of the pose: a pose with an angle
takes a geometry in two dimensions, a pose with a quaternion a geometry in
three. A closed polyhedral surface bounds a solid, and the body is that solid;
an open one is its faces. The value carries one reference geometry and one
SRID, which the reference geometry and every pose share.

### 3.2 The text form

The text form is the reference geometry, a semicolon, and the temporal pose in
the form of a temporal pose. An SRID given at the head of the text, or before
the first pose, is the SRID of both.

```sql
SELECT asEWKT(trgeometry 'SRID=5676;Polygon((1 1,2 2,3 1,1 1));Pose(Point(1 1), 0.123456789)@2001-01-01', 6);
-- SRID=5676;POLYGON((1 1,2 2,3 1,1 1));Pose(POINT(1 1),0.123457)@2001-01-01 00:00:00
```

### 3.3 The motion between two poses

In linear interpolation the position moves along the segment between two
poses and the orientation turns along the shortest arc between them, both at
constant speed. A point of the body therefore follows a straight line where
the body translates and a curve where it turns. In step interpolation the body
keeps its placement until the next pose; in discrete interpolation it exists
at its poses alone.

## 4. Distances

The temporal distance, the nearest approach distance and instant, the shortest
line and the distance within (`eDwithin`, `aDwithin`, `tDwithin`) read the
distance between the body and the other argument: a geometry, a temporal point
or the body of another temporal rigid geometry.

### 4.1 Exactness

At each instant of the operands the value of the temporal distance is the
double nearest the exact distance of the placed geometries, and between two
instants it is the value the walk of the rigid body computes in doubles, as
[Exact Geometry](meos-exact-geometry.md) states. Where the body turns, the
distance does not change linearly, so the temporal distance carries an instant
at each minimum and maximum of the distance, and the nearest approach distance
and instant are exact. An instant at which a distance crosses a threshold, or
two distances meet, is dated to the nearest microsecond.

### 4.2 The shapes it reads

The body may be a polygon of any shape, holes included: it is read as an exact
cover of convex pieces whose vertices are its own, so the distance of the body
is the least distance of a piece, 0 exactly where a piece meets the other
argument. A polygon of the other argument may also have any shape and holes:
the distance to it is 0 while the body has a point in it, and otherwise the
distance to its rings. A geometry of several parts, a collection included, is
read as the lower envelope of the distances to its parts, which has an instant
where the nearest part changes. Two temporal rigid geometries may both turn in
the same segment.

```sql
SELECT round(tDistance(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]',
  geometry 'MultiPoint(0 5,11 5)'), 6);
-- [4@2001-01-01 00:00, 6.403124@2001-01-01 12:00, 4@2001-01-02 00:00]
SELECT tDwithin(
  trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(-20 0),0)@2001-01-01, Pose(Point(20 0),0)@2001-01-02]',
  geometry 'Polygon((-10 -10,10 -10,10 10,5 10,5 -5,-5 -5,-5 10,-10 10,-10 -10))', 1);
-- {[f@2001-01-01 00:00, t@2001-01-01 04:48, t@2001-01-01 10:12],
--  (f@2001-01-01 10:12, t@2001-01-01 13:48, t@2001-01-01 19:12]}
SELECT tDwithin(
  trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(-6 0),0)@2001-01-01, Pose(Point(6 0),1.5)@2001-01-02]',
  geometry 'Point(0 3)', 2.5);
-- {[f@2001-01-01 00:00, t@2001-01-01 07:21:24.284026, t@2001-01-01 16:28:46.723868],
--  (f@2001-01-01 16:28:46.723868, f@2001-01-02 00:00]}
```

The first square passes two points, and the distance has its maximum where the
nearest point changes. The second passes through the arms of a U-shaped
polygon, within 1 of it on two intervals. The third turns while it moves, and
the two instants at which its distance crosses 2.5 are dated to the
microsecond.

## 5. Relationships

The ever, always and temporal relationships read the body placed at each
instant. In step and discrete interpolation they are the relationships of the
temporal geometry that places the reference geometry at each pose and keeps it
until the next one. In linear interpolation the body moves and turns between
its poses, which no temporal geometry states: `eIntersects`, `aIntersects`,
`eDisjoint`, `aDisjoint`, `tIntersects` and `tDisjoint` read that motion
through the temporal distance, as the distance within at a distance of 0, and
answer the shapes section 4.2 reads.

A value in three dimensions reads Z in `eIntersects`, `eDisjoint`, `aDisjoint`,
`tIntersects` and `tDisjoint`, a closed body being the solid it bounds.

```sql
SELECT eIntersects(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]',
  geometry 'Point(0.1 0.1 0.1)');
-- t
```

The body is a tetrahedron, and a point inside it meets the body although it
lies on none of its faces.

## 6. Restrictions

`atGeometry`, `minusGeometry`, `atStbox` and `minusStbox` keep the time at
which the body meets the region, or does not meet it. A value in three
dimensions in step or discrete interpolation is restricted to a geometry with
Z by each placement of its body, read in three dimensions as the
relationships read it, and to a geometry without Z by the footprint of its
body on the ground. A box is read on the dimensions it shares with the value.
A body with holes in linear interpolation is restricted where it meets the
region; a region a hole holds at an instant does not meet it.

## 7. Traversed area and space-time volume

`traversedArea` answers the placements of the body gathered into one geometry,
or, asked for their union, the region the body covers, which a sequence set
covers within each of its sequences and nowhere in the gaps between them. The
union of a body that translates is exact, whatever its shape: the ground its
placements cover and what the edges of its rings sweep between two of them, a
point of a hole being covered where a wall of the body crosses it. A convex
body that turns is read at placements at most 0.05 radians of turn apart, each
vertex moving along the chord of its arc, so the region holds only ground the
body covers. The union of a value in three dimensions is the ground the body
covers, with no Z.

```sql
SELECT ST_Area(traversedArea(
  trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2026-01-01, Pose(Point(10 0),0)@2026-01-02]', TRUE));
-- 56
SELECT ST_Area(traversedArea(
  trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2026-01-01, Pose(Point(10 0),0)@2026-01-02]'));
-- 24
```

A square of side 4 with a hole of side 2 moves 10: its walls sweep the band of
14 by 4, hole included, while its two placements cover 12 each.

`spaceTimeVolume` is the area of the reference geometry times the time the
value holds, in microseconds, since a rigid motion keeps the area of the body.

## 8. Operands of different dimensions

A temporal rigid geometry in two dimensions reads a geometry or a temporal
point with Z in two dimensions, in its distances and in its relationships, as
the rule of the manual's section *Operands of Different Dimensions* states for
every spatial type. Two temporal rigid geometries of different dimensions raise
an error, since the shadow in the plane of a body turning in three dimensions
is not a rigid body.

```sql
SELECT asText(tDistance(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2 0),0)@2001-01-02]',
  tgeompoint '[Point(5 0 7)@2001-01-01, Point(5 0 7)@2001-01-02]'));
-- [4@2001-01-01 00:00, 2@2001-01-02 00:00]
SELECT tDistance(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01',
  trgeometry 'PolyhedralSurface Z(((0 0 0,2 0 0,2 2 0,0 0 0)),((0 0 0,2 2 0,0 0 2,0 0 0)));Pose(Point(1 1 5),1,0,0,0)@2001-01-01');
-- ERROR:  The arguments must be of the same dimensionality
```

## 9. The answer in the C API

The public functions of `meos/include/meos_rgeo.h` answer as the SQL
functions of the same name do: `tdistance_trgeometry_geo`,
`tdistance_trgeometry_tpoint` and `tdistance_trgeometry_trgeometry`, their
`nad_`, `nai_` and `shortestline_` siblings, the relationships such as
`eintersects_trgeometry_geo` and `tintersects_trgeometry_trgeometry`,
`trgeometry_traversed_area` and `trgeometry_body_point_trajectory`. The generic
functions of every temporal type, such as the restrictions, the modifications
and the conversions, take a temporal rigid geometry and keep its reference
geometry. A refusal returns the error value of the function with
`meos_errno()` set, and a binding tells a refusal from an answer by that code.

## 10. Future

The cases the type does not yet answer, each refused with an error:

- the distances, and the distance within, of a value in three dimensions;
- the distance to a curve;
- `contains`, `covers` and `touches` of a body in linear interpolation, and
  `tContains`, `tCovers` and `tTouches` of a value in three dimensions;
- the restriction of a value in three dimensions in linear interpolation to a
  geometry with Z or a box with Z, and of a segment that turns in three
  dimensions;
- the union of the traversed area of a body that is not convex and turns, and
  of a value in three dimensions that turns.

## 11. Versioning and stability

This document states the behaviour of MEOS and MobilityDB 1.4. A case of
section 10 that the type comes to answer moves to the section of its function,
with a raised minor version; a change of an answer stated here is a change of
behaviour, stated in the release notes and in the manual chapter.

## 12. Out of scope

The temporal pose itself, its interpolation and its operations are those of the
type `tpose`, stated in its manual chapter. An empty geometry as an argument
answers as [Empty Geometries](meos-empty-geometries.md) states; the numbers a
value may hold are stated by [Finite Values](meos-finite-values.md); the SRID
rules by [SRID](meos-srid.md); the boxes by [Value Boxes](meos-value-boxes.md);
the input and output formats by [Input and Output](meos-io.md).

## 13. References

- `doc/temporal_rigid_geometries.xml` and `doc/es/temporal_rigid_geometries.xml`:
  the manual chapter, which states each function and each refusal where the
  function is documented.
- `doc/temporal_spatial_p2.xml`: the section *Operands of Different Dimensions*.
- [Exact Geometry](meos-exact-geometry.md): the exactness of the distances.
- `doc/contributing/trgeometry_design_notes.md`: the design decisions of the type.
- Chapter 4 of MobilityBook Vol. 2: the algorithms of the traversed area and of
  the temporal distance.

## 14. Consumers

The PostgreSQL extension MobilityDB and every binding generated from MEOS read
this behaviour through the functions of section 9. A binding states a
refusal of section 10 as the error of its host, never as a missing value.

## 15. References to the implementation

`meos/src/rgeo/trgeo_distance.txt` describes the algorithm of the temporal
distance. `meos/src/rgeo/trgeo_distwalk.c` walks the pairs of convex pieces,
`meos/src/rgeo/trgeo_distsolve.c` finds the roots and extrema of the distance
between two poses, and `meos/src/geo/geo_trig.c` settles exactly whether two
placed bodies are apart or meet. The regression tests of `mobilitydb/test/rgeo/`
record every example of this document. An answer that differs from this
document is a defect, reported on the MobilityDB issue tracker.
