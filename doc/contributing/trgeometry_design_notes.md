<!--
  MobilityDB — Temporal Rigid Geometries: Design Notes
  Copyright(c) MobilityDB Contributors

  This documentation is licensed under a Creative Commons Attribution-Share
  Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
-->

# Temporal Rigid Geometries — Design Notes

The `trgeometry` type pairs one static reference shape with a temporal pose, so
its behaviour follows from two decisions: the shape is rigid and stored once per
row, and the spatial semantics are those of the pose (a point), not of the
materialised shape. The notes below record the conventions the implementation
enforces and the numerical characteristics of the kernels, so that a
deliberate design choice is not mistaken for a defect.

> **Audience**: a contributor or binding author working at the MEOS C level.
> This is design rationale, not user documentation — the user manual
> (`doc/temporal_rigid_geometries.xml`) intentionally does **not** carry these
> internals.

---

## Choosing between trgeometry, tpose and tgeometry

Three temporal types span the rigid-body / arbitrary-shape design space. The
narrowest type that fits a workload pays the least storage and produces the
sharpest bounding boxes for the spatial index.

- **`tpose`** — temporal position and orientation only; the body is a point with
  a heading. Fits a workload where the shape is irrelevant to the query
  (kinematic tracking, heading-only collision proxies).
- **`trgeometry`** — one static reference shape that translates and rotates over
  time per a temporal pose. Fits a workload where the shape *matters* but is
  rigid: ships, vehicles, drones with fixed geometry, body-conforming exclusion
  zones. The reference geometry is stored once per row, not per instant, so
  storage is dominated by the underlying `tpose`.
- **`tgeometry`** — temporal arbitrary geometry whose shape itself varies over
  time. Fits a non-rigid shape: storm wind swaths, expanding plumes, evolving
  polygons.

A `trgeometry` converts to its underlying `tpose` (centroid trajectory) or to a
fully materialised `tgeometry`. The reverse direction is not generally
well-defined, since arbitrary shape changes do not factor cleanly into rotation
plus translation of a fixed reference.

## Frame conventions

- **The reference geometry has the dimension of the pose.** It is a polygon or a
  polyhedral surface, in 2D with a yaw angle or in 3D with a quaternion, as the
  nuScenes use case of Chapter 4 of MobilityBook Vol. 2 uses it, a flat rectangle
  that `ST_Force3D` places in the plane z = 0 of the body. The temporal distance
  and part of the relationships read 2D alone, as the manual states.
- **Single shared reference geometry.** Every instant of a `trgeometry` shares
  the same reference shape and only the pose varies. The shape is stored once
  per row, not per instant.
- **Same-SRID requirement.** The reference geometry and the temporal pose share
  an SRID; the constructor rejects a mismatch with the standard MEOS
  `ensure_same_srid` error. The materialised geometry inherits that SRID.
- **Spatial restriction by the body.** `atGeometry`, `minusGeometry`, `atStbox`
  and `minusStbox` keep the times at which the body, the reference geometry
  placed by the pose, meets the region, or the other times.

## Numerical characteristics

Four characteristics shape what a real rigid-body workload sees. Each is
deliberate, and each has a documented way to work with it.

**Mixed-SRID inputs.** A reference geometry and a `tpose` in different SRIDs
describe positions in different frames, so the geometry materialised from such a
pair belongs to neither. The constructor and every cross-type operator route
through `ensure_same_srid`, which raises an error naming both SRIDs. The error
path is loud and explicit; there is no implicit transform.

**`traversedArea` sampling.** The merged form of a convex body reads it at
placements no more than `TRGEO_TRAVERSED_AREA_ANGLE_TOL` (0.05 rad) of turn
apart, as chapter 4 of the second volume of the book densifies, and covers
what the body sweeps between each consecutive pair. Where the body translates
that is the hull of the pair, exactly. Where it turns, the chapter's walk of the
outer boundary of the two placements and the vertex paths answers the hull too,
and the hull covers ground the body never reaches wherever an edge pivots about
a point near it: on the turning rows of the corpus of the exact rigid distance
it reaches geometries the body stays 0.042 and 0.045 from. The code therefore
reads such a pair by the chapter's definition, the set of points the body
traverses, rather than by its walk: the two placements and the quadrilateral
each edge sweeps. An edge whose two positions cross pivots about their
crossing, a point no double holds, and sweeps the two triangles meeting
there; they are read as the triangles from the paths of its ends to a point
checked to lie strictly inside both placements, which together with the two
placements hold the same ground and put no point near an edge it is not on.
The positions of a pivoting edge, and of any edge of a body that travels far
while it turns, bulge past their straight sweep, so such an interval is read
in halves and the placements are taken nearer where the travel is large.
Every piece is the body's own ground. Over the 400 turning rows, read against
the body at 2048 placements a segment, the area claims no point the body
never reaches and leaves out at most 5.8e-4 of the diameter of the body, the
hull leaving out as much while claiming ground the body never reaches on 164
of them, up to 1.2e-2 of the diameter; the measure and its ledger are in
MobilityDB #3441, TG26.

**Adaptive sub-sampling tolerance in materialised distance.** The
continuous-distance kernels (`tDistance`, `nearestApproachDistance`) materialise
the rigid shape per inter-instant gap and emit intermediate marks where the
distance trajectory deviates from a straight line. The depth cap is 32 marks per
gap, and the LINEAR-interpolated approximation between marks is bounded by `1e-3`
in CRS units. Pure-translation segments converge at depth 0; a rotation-heavy
segment uses the full mark budget. A workload needing sharper precision on a
specific operator pre-processes the input poses to denser instants rather than
relying on tighter recursion.

## Ever within a distance

`eDwithin(trgeometry, trgeometry, d)` answers whether the minimum of the temporal
distance is at most `d`, and it answers without computing that distance. It
walks the segments `tDistance` walks, with the same segment kernel, and stops at
the first value at most `d`. Two values with linear interpolation are not
synchronized first: `tcont_tcont_merge_walk` hands each interval between two
consecutive merged instants to the walk, which reads the pose of an instant of
either value as it is and interpolates a pose inside a segment as the
synchronization interpolates it. The motion of each interval is thus that of the
synchronized segments, bit for bit, and no copy of either value is built.
Instants, discrete sequences and step interpolation are synchronized as for
`tDistance`. Before walking a segment, it bounds the
distance of the two bodies from below by the distance of their rotation centers
minus the largest distance of each body's vertices to its center. The centers
move linearly in a segment, so the smallest distance of the centers in the
segment is the clamped projection of the origin on their relative motion. A
segment whose bound exceeds `d` holds no value at most `d` and is not walked. The
bound is grown by `MEOS_EPSILON` relative to the magnitude of the coordinates, so
the rounding of its computation never skips a segment that the walk would answer
with a value at most `d`.

Two vessels whose boxes meet within `d` mostly keep apart. Of 300 such pairs of
real AIS trips, 4 come within 100 metres. A pair kept apart, which the full
distance walks to its end, is then answered from the motion of the centers.
Measured over those 300 pairs, `eDwithin` gives the same answer as
`nearestApproachDistance(a, b) <= d` at 100, 300 and 500 metres, at the nearest
approach itself and just below it. Over the whole trips of those pairs, at
100, 300 and 500 metres and just either side of the nearest approach, walking
the merged instants executes 0.51 of the instructions of the synchronized walk,
whose synchronization alone is 0.82 of its instructions. Each interval reuses
the poses at the end of the previous one in the same segments. The
always semantics `aDwithin` still needs the maximum of the distance, and computes
it in full.

## Topological relationships in linear motion

`tContains`, `tCovers`, `tTouches`, `tIntersects` and `tDisjoint`, and their ever
and always forms, read the motion of a 2D body in linear interpolation against a
geometry at rest or another body (`trgeo_swept.c`). `tDwithin` at a distance of 0
is `tIntersects`, and `atGeometry` and `atStbox` keep the times at which it holds.

**Events.** Within a segment a body is at `v(t) = R(th0 + om t) u + C0 + (C1 - C0) t`.
The relationship of two bodies can change only when a vertex of one is on an edge
of the other. These times are the events. The relationship is read at each event
and once between every two, and an instant of the value is read as a motion at
rest. The ever and always forms stop at the first answer that decides them.

**One family of functions.** For an edge `ab`, an origin `o` on it and a vertex
`v` of the other body, the cross product `(b - a) x (v - o)` and the dot product
`(b - a) . (v - o)` are linear in 1, `t`, and the cosine and the sine of the two
angles, each also times `t`, and of their difference: 12 coefficients that the
input doubles give exactly. An angle that is 0 throughout the segment, and two
angles that are equal throughout it, join their terms.

**Signs.** Every sign is read on enclosures, in doubles and then at 128, 256 and
512 bits, so a sign that is returned is proven. A zero is never read from an
enclosure. It is claimed only where one of these proofs holds:

- at an exact time `n / d`, where the coefficients of the distinct angles all
  vanish, since the exponentials of distinct algebraic numbers are linearly
  independent (Lindemann and Weierstrass). A step of more than a half turn adds a
  part of a whole turn to its angle, which is a number of quarter turns at the
  quarters of the segment and is left apart elsewhere;
- at the root of a proportional function;
- where no angle varies, at the root of a function that is linear in `t`, by a
  product of two functions that vanishes as a polynomial in the exponentials;
- where the centres are at rest to one another, at the root of a function
  `K + C cos a + S sin a`. Two of them vanish together at one rational point,
  which an angle has where it is on the unit circle.

The contact of a body that turns about a fixed centre grazes an edge where
`K^2 = C^2 + S^2`, and its time is then a root of the derivative. A function
with a factor `t - t0`, that of a vertex at the centre of its body, has the exact
time `t0`. At an exact time a zero may be of order 2 or 3: each derivative is a
polynomial in `2 pi`, which a whole turn of a step brings in, whose coefficients
are functions of the same family, and it is zero where each of them is. The first
derivative that is not zero over an interval which that time bounds leaves the
function no other zero there. A zero that none of these proves raises an error,
which takes two contacts that coincide, or one that grazes, while the body both
moves and turns.

**The relationship at a time.** An edge of one body is read against the region of
the other: a proper crossing meets the interior, the boundary and the exterior,
and otherwise the vertices of the region on the edge cut it into stretches, each
located by its middle. A region covers a polygon where no edge of the region
meets the interior of the polygon and one interior point of the polygon is in the
region. Two regions touch where their boundaries meet and no edge, and no such
point, is in the interior of the other.

Two bodies intersect where two of their edges meet, or else where a vertex of one
is in a region of the other. They are closed and move continuously, so the times
at which they intersect are closed: they intersect at an event where they do just
before or just after it, and only an event between two stretches apart is read by
itself. Two events inside a segment that no precision separates are then read as
one where the answer changes there, and raise the error where it does not, since
the bodies may be apart or meet between the two. The ever form stops at the
first vertex that crosses the line of an edge between the two ends of the edge. A
collection is read whole, its points, lines and polygons being parts of one
body, and a vertex is located in each polygon alone since two may overlap.

**Times.** An event is dated to the nearest microsecond, decided at the same
precisions. Events at one microsecond give one answer, the one that differs from
the two sides where there is one, and an instant of the value keeps its own.

The judge is `cgal_trgeo_swept` of the oracle kit, which decides the same
relationships with the exact Boolean operations of CGAL and reads no MEOS code.

## Durability and storage

The on-disk representation is the reference `GSERIALIZED` followed by the
temporal-pose payload. The byte layout is stable: the
`asBinary(trgeometry)` / `trgeometryFromBinary(bytea)` round trip preserves the
value bit for bit — including the reference shape's SRID, Z and M flags, and the
underlying `tpose` subtype — and the WKB / EWKB / HexEWKB serialisations follow
the standard PostGIS endian-flag-then-payload pattern.

`asMFJSON(trgeometry)` / `trgeometryFromMFJSON(text)` are bidirectional. Each
instant renders as `{"geometry":<reference-geojson>,"values":[<pose-payload>]}`:
the reference geometry uses the standard PostGIS GeoJSON shape, and the pose
payload follows the OGC GeoPose Basic-YPR conformance class layout
(`{"position":...,"quaternion":...}` for 3D, `{"position":...,"rotation":...}`
for 2D). The reference geometry is emitted once per instant, so a long sequence
repeats it.

The `pg_dump` output of a table containing `trgeometry` columns uses the WKT
representation by default, and `pg_dump --binary-upgrade` uses the WKB
representation. Both round-trip across PostgreSQL major-version upgrades.
