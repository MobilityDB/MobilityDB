<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Geodetic Operations
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Geodetic Operations — Behaviour Specification

| | |
|---|---|
| Version | v0.4.0 |
| Scope | Every geodetic matter for a user of MEOS: how a geodetic value moves between two instants and is measured, which operations a geography answers and refuses, what is decided exactly, what a geodetic spatiotemporal box holds, what its geography is, how a value is found to lie in it, and how far apart two boxes lie |
| Reference | `meos/src/geo/tpoint_spatialfuncs.c` (path and meetings of a geography point), `meos/src/geo/tspatial_tempspatialrels.c` (within-distance of geography points), `meos/src/geo/stbox.c` (box and its geography), `meos/src/geo/tgeo_restrict.c` (restriction to a box), `meos/src/temporal/tcellindex.c` (box of a geodetic path), `meos/src/h3/h3_geo.c` (an H3 cell meeting a box), `meos/src/geo/geo_trig.c` (the side of a great circle on the degrees), `meos/src/geo/postgis_funcs.c` (the covers, contains and touches of a geography), `meos/src/geo/tgeo_spatialrels.c` and `meos/src/geo/tspatial_tempspatialrels.c` (their ever, always and temporal forms) |

## 1. Scope and intent

A geodetic value lives on the sphere or the spheroid, where the straight line between two points
is a great circle and a constant latitude is not one. This document states, for a user of MEOS, of
MobilityDB or of a binding generated from MEOS, what the geodetic operations answer where that
difference matters: how a value moves and is measured, which operations it answers, what is
decided exactly, what a geodetic box holds and measures, and names the other specifications that state a
geodetic fact of their own subject (section 12). It is descriptive of the engine. The exactness of planar geometry is stated in
[Exact Geometry](meos-exact-geometry.md), which places geodetic distances outside its scope.

## 2. Notation

Longitudes λ and latitudes φ are in degrees, in the coordinate system of SRID 4326. A box is written
`GEODSTBOX X((xmin,ymin),(xmax,ymax))`: `xmin` and `xmax` bound the longitude, `ymin` and `ymax` the
latitude.

## 3. How a geodetic value moves and is measured

### 3.1 The path between two instants is a great circle

A temporal geography point with linear interpolation moves between two instants along the great
circle of its two positions on the unit sphere, at a constant angular speed. At the fraction `f`
of the period it stands at

    A cos(ω f) + C sin(ω f)

where `A` is the unit vector of the start position, `C` the unit vector orthogonal to `A` in the
plane of the great circle toward the end, and `ω` the angle between the two positions. A position
in degrees is read on the unit sphere as `(cos φ cos λ, cos φ sin λ, sin φ)`. The path does not
depend on the ellipsoid of the SRID: every SRID places the same point.

`valueAtTimestamp`, the restrictions in time, the synchronization of two temporal values, the
box of a temporal geography point, its restriction to a geodetic box and its walks through H3,
S2 and quadbin cells all read this path.

The point is the one PostGIS places with `ST_LineInterpolatePoint(geography, fraction,
use_spheroid => false)` on the line of the two positions: both reach the spherical branch of
`interpolate_point4d_spheroid`. With its default `use_spheroid => true`, PostGIS places the point
on the geodesic of the WGS 84 ellipsoid at that fraction of the geodesic length instead. That point
is not on the edge that PostGIS itself reads as a great circle. The two lie apart by the
distances below, measured on WGS 84 with GeographicLib between the great-circle point and the
geodesic point at the fractions 0.1 to 0.9:

| segment | from | to | largest distance between the two points |
|---|---|---|---|
| 3.7 km | `Point(4.35 50.85)` | `Point(4.40 50.86)` | 0.001 m |
| 265 km | `Point(4.35 50.85)` | `Point(2.35 48.85)` | 11.7 m |
| 2198 km | `Point(10 60)` | `Point(50 60)` | 269 m |
| 5905 km | `Point(4.35 50.85)` | `Point(-74 40.7)` | 2722 m |
| 10411 km | `Point(0 10)` | `Point(100 30)` | 8551 m |

### 3.2 Why the great circle

The great circle is how the systems a geography is exchanged with read the line between two
positions:

| system | the line between two positions | where the ellipsoid enters |
|---|---|---|
| PostGIS `geography` | a great-circle arc on the sphere; `ST_Segmentize` adds its vertices along it, and the predicates read it | distance, length and area, on the spheroid by default; the nearest edges are found on the sphere and measured on the spheroid |
| PostGIS `ST_LineInterpolatePoint`, `ST_LineInterpolatePoints`, `ST_LineSubstring` on a geography | a geodesic of the spheroid with `use_spheroid => true`, the default; a great circle with `false` | the fraction of the length |
| Google S2, and BigQuery and DuckDB through it | a great-circle arc on the sphere | none |
| Apache Sedona (`SedonaDB`) | a great-circle arc; its `ST_LineInterpolatePoint` on a geography interpolates on the sphere | none |
| H3 and S2 cells | the edges of a cell are great-circle arcs | none |
| quadbin cells | the edges of a cell are meridians and parallels of the Web Mercator grid | none |
| OGC Moving Features (MF-JSON) | `Linear` interpolation, the default, with no rule for a geographic coordinate system | none |
| GML and ISO 19107 | a `geodesic` curve segment is computed in its coordinate system, a great circle where that system is spherical | the coordinate system |

So a temporal geography point travels the edges its trajectory, a geography line of its positions,
is read by: its path and its trajectory are one set of points, which its box and its cell walks
read. A path on the geodesic of the ellipsoid would leave its trajectory by the distances of
section 3.1.

### 3.3 The measures are taken on the ellipsoid

A distance, a length, an area, an azimuth and a within-distance are measured on the ellipsoid of
the SRID, or on the sphere of its mean radius when the operation is asked for the sphere
(`use_spheroid` false), as PostGIS measures them. The ellipsoid of a geographic SRID is read from
a built-in table of the systems in common use, and from PROJ otherwise
(`spheroid_init_from_srid`). The distance on the ellipsoid is GeographicLib's solution of the
inverse geodesic problem (Karney's `geod_inverse`, through PROJ, accurate to 15 nanometres), which
liblwgeom's `spheroid_distance` calls; the projection of a position by a distance and an azimuth
is its direct problem (`geod_direct`, through `spheroid_project`).

So the positions of a moving point lie on great circles, and the distance between two of them is
the geodesic distance on the ellipsoid. This is the split PostGIS makes between the edges of a
geography and its measurements.

### 3.4 The height enters a distance

A geography may state a height, its Z, in metres. **The distance between two positions that both
state a height is**

    sqrt(s² + (z₂ − z₁)²)

where `s` is their distance on the ellipsoid, or on the sphere when asked (section 3.3). Where one
of the two states no height, the distance is `s`: an operation relating two values reads the
dimensions both have, as it does for geometries. The distance of two geographies made of points
and lines is the least one over their positions, the height along an edge running linearly between
its ends.

The rule is the one the length of a geography already follows: PostGIS's `ST_Length` and MEOS's
`geog_length` add `sqrt(s² + (z₂ − z₁)²)` over the edges (`ptarray_length_spheroid`). So the
distance between two positions is the length of the line that joins them.

Every operation defined by a distance follows it:

| operation | with a height on both sides |
|---|---|
| distance, temporal distance, nearest approach distance and instant, shortest line | the least `sqrt(s² + (z₂ − z₁)²)` |
| within a distance, ever, always and temporal | that distance against the one given |
| intersects, disjoint, ever, always and temporal | two positions meet where their distance is zero, so at one place and one height |
| `expandSpace` of a geodetic box | the heights grow by the distance as the longitudes and latitudes do, so the box holds every position within it |

**This differs from PostGIS.** PostGIS reads no Z in the distance of two geographies
(`ptarray_distance_spheroid` reads 2D points), nor in the functions defined by it, although its
length reads it:

| operation on geographies | PostGIS | MEOS |
|---|---|---|
| distance of `Point Z(0 0 0)` and `Point Z(0 0 1000)` | 0 (`ST_Distance`) | 1000 |
| the same two within 10 metres | true (`ST_DWithin`) | false |
| the same two intersect | true (`ST_Intersects`) | false |
| length of the line that joins them | 1000 (`ST_Length`) | 1000 |
| any of them where one geography has no Z | the distance on the surface | the same |

A user who wants PostGIS's answer drops the height of either operand: the distance is then the one on
the surface. The function `force2D` drops it from a temporal value. MobilityDB has no `force2D` of a
static geography, whose height is dropped by `ST_Force2D(geog::geometry)::geography`.

#### How the closest positions are found

As for a distance without heights, the closest positions are located on the sphere and the distance
between them is measured on the ellipsoid (section 3.3). Without heights, the closest positions of two
edges are an end of one of them or their crossing. With heights they may lie inside both edges, and
MEOS searches for them with a proved bound (`geogz_edge_edge`):

- The pairs of positions of two edges form a rectangle of two fractions, which is cut into cells. Each
  cell has a lower bound of the distance over it, and is halved until that bound shows that the cell
  holds no pair closer than the closest one found.
- The bound comes from a formula and not from sampled positions. On a cell, half the square of the
  distance differs from its quadratic model at the center by at most `R² T s³ / 6`, where `R` is the
  radius, `s` the angular size of the cell, and `T` a function of the greatest angle between two
  positions of the cell. The rounding of the doubles widens the bound.
- The pair found is therefore no farther on the sphere than the closest pair by more than 10⁻⁷ metres
  plus 10⁻¹² of the distance.

The distance answered on the ellipsoid is the one between the two positions found.

#### Whether two lines meet

Two geographies with heights intersect where they share a position at one height. Whether two edges
meet is decided on their degrees and their heights with no tolerance (`geodetic_edges_meet`):

1. **Where the arcs meet.** The side of one arc on which an end of the other lies is exact
   (section 5), so whether the two arcs cross, touch at an end, or share a stretch is read exactly.
2. **The heights differ there.** The difference of the two heights at the common position is enclosed
   in an interval of exact values, at a precision raised until the interval lies clear of 0. The edges
   then do not meet at that position. Along a shared stretch the difference is linear, so opposite
   signs at its two ends prove a meeting between them.
3. **The heights are equal there.** An interval never proves an equality, so it is recognized where the
   degrees and the heights prove it:

   | the common position | why the heights are known exactly |
   |---|---|
   | an end of an edge | the end states its height |
   | any position of an edge at one height | the edge states it |
   | a position of an edge on the equator or on a meridian | the height runs linearly with the degrees |
   | the middle of an edge | the height is the mean of those of its ends |
   | the crossing of an edge and its mirror across the equator or a meridian | both pass it at the same fraction |

4. **Otherwise the question is undecided, and the operation raises an error.** The heights then agree
   to every digit of the greatest precision and nothing proves them equal. MEOS states neither that
   the lines meet nor that they do not, as for the other exact questions it cannot decide.

The proofs of step 3 are those by which two moving geography points are found to meet (section 5). The
distance of two lines is exactly 0 where they are proved to meet, and positive elsewhere. Where the
question is undecided, `distance` answers the positive distance it measures, and `intersects`,
`disjoint` and a within-distance smaller than it raise the error.

#### Moving points

Between two instants the position of a point runs along its great circle at an even angular speed
(section 3.1), and its height runs linearly in time. Both are functions of the fraction `f` of the
segment, and so is the square of the distance, `s(f)² + h(f)²`.

- **Nearest approach of two moving points.** The fraction is searched by intervals whose lower bound
  is proved, as the cells of two edges are, on one variable (`geogz_sync_closest`). The bound reads the
  difference of the two motions, which stays small where the points travel side by side. The temporal
  distance has a turning point at the fraction found.
- **Nearest approach to a line or a point.** The segment of the moving point is an edge with heights,
  and the search is that of two edges. The nearest approach instant is at the fraction found, and the
  shortest line joins the two positions with their heights, so its length is the nearest approach
  distance.
- **The periods within a distance `d`.** A bound of a period is where `s² + h² = d²`. The comparison is
  made on the squares: `h²` and `d²` are exact, `s` is enclosed, and no square root decides a side. The
  microsecond on each side of a bound is placed by that comparison. On an interval of time where
  neither the enclosures nor a proof decide, the operation raises an error.
- **The periods within a distance of a line.** At each instant the nearest position of an edge is
  enclosed. Below a distance of `1.5 b² / a` (`a` and `b` the semi-axes), about 9500 kilometres, the
  square of the distance is convex along the edge, so that position is unique. The periods are answered
  up to that distance, and a greater one raises an error where both operands have heights.
- **The distance 0.** The periods where a moving point meets a line or another point are those of the
  meeting of the arcs, kept where the heights are proved equal by the table above.

Two level operands at one height have the distance they have on the surface, up to the rounding of the
doubles, a few nanometres. A collection is measured as without heights: the closest positions of each
pair of its parts are located on the sphere and measured on the ellipsoid, and the least measure is
the distance.

The distance within of two lines that do not move compares the distance found by the search with `d`.
It is therefore exact to 10⁻⁷ metres plus 10⁻¹² of the distance, and not decided on the squares.

#### How other libraries treat it

| library | the edge | height in a distance | when two lines cross |
|---|---|---|---|
| PostGIS `geography` | great-circle arc | not read | within the tolerances of `edge_intersects` |
| Google S2 | great-circle arc between points stored as vectors | none | exact on those vectors, a tie broken by a symbolic perturbation |
| CGAL, geodesic arcs on the sphere | great-circle arc between directions | none | exact in rational arithmetic |
| GeographicLib | geodesic of the ellipsoid | none | an iterative solution in doubles |
| MEOS | great-circle arc between positions in degrees | read in the search for the closest pair | exact on the degrees and heights, or an error |

MEOS does not take the rounded vectors of the positions as its input, as S2 does, since a geography
states degrees. It does not break a tie by a perturbation either, which answers that two lines meet, or
do not, where neither is known.

Two matters are not settled by this rule:

- **The height inside an area.** The ring of a polygon states heights on its boundary and none
  inside it, so the distance from a height to the interior of a polygon has no definition here.
- **Covers, contains and touches** place a position on the surface (section 5) and read no height.

**State.** The engine answers the distance on the surface, `s`, for every pair of geographies: at
MobilityDB `47729cd2fe`, two temporal geography points at one place, 1000 metres apart in height, are
at distance 0 and within 10 metres of each other. The rule of this section, with the search
and the meeting it describes, is task GO62 of the geodetic operations of MobilityDB #3287.

## 4. Which operations a geography answers

An operation is decided by its meaning on the ellipsoid. Its meaning in the plane of longitudes and
latitudes does not decide it.

### 4.1 Static values

**An operation is answered for geographies where it is defined on the ellipsoid.** These are the
metric operations, the two relationships that a distance states, since two geographies
intersect where their distance is zero, and the covers, contains and touches of a point set,
decided exactly (section 5):

| operation | geography function |
|---|---|
| distance | `geog_distance` |
| within a distance | `geog_dwithin` |
| intersects, disjoint | `geog_intersects`, `geog_disjoint` |
| covers, contains, touches a point or a multipoint | `geog_covers`, `geog_contains`, `geog_touches`, from where the geography places each point: outside it, inside it or on its boundary (section 5); touches in either order |
| length, perimeter, area | `geog_length`, `geog_perimeter`, `geog_area` |
| centroid | `geog_centroid` |
| the line joining the closest points | `geog_shortestline`, the points located on the sphere as `ST_ShortestLine` over geographies locates them |
| union | `geog_array_union`, for an array of points only: their set with the duplicates removed |

Each takes the ellipsoid of the SRID, or the sphere where asked (section 3.3), and the distance, the
within-distance, the intersection and the disjointness read the height both operands state
(section 3.4).

**The other operations raise an error for a geography, each for the reason the table states.**
None of them is answered in the plane of longitudes and latitudes: there a line between two
positions is the segment between their degrees, which is not the great circle the geography
travels, so the plane's answer is not the geography's.

| operation refused for a geography | why it is not provided | where it is defined for a geography |
|---|---|---|
| `relate` | It states the whole DE-9IM matrix of the interiors, boundaries and exteriors of the two shapes, which for two lines or polygons needs the meeting of two great-circle arcs decided exactly; MEOS computes that matrix in the plane only, as GEOS does | not in PostGIS; on the sphere in S2 and BigQuery |
| `covers`, `contains`, `touches` of a line or a polygon | Whether a geography covers, contains or touches a line or a polygon needs the meeting of two great-circle arcs decided exactly, which MEOS does not compute; a point or a multipoint is answered (`geog_covers`, `geog_contains`, `geog_touches`). A collection of members of several types is refused by contains and touches, its boundary not being one the DE-9IM states | covers: PostGIS `ST_Covers` and `ST_CoveredBy` on geography, through `lwgeom_covers_lwgeom_sphere`, with tolerances; contains and touches: not in PostGIS, on the sphere in S2 and BigQuery |
| `buffer`, the intersection of two shapes | They construct a new shape. On the ellipsoid its edges, at a fixed geodesic distance from the input or along the meeting of two shapes, are not great circles, so no geography states the answer exactly. MEOS does not answer in a planar projection, whose answer is the projection's: the difference between the two is a tolerance MEOS would have to state, and it does not build one | PostGIS `ST_Buffer` and `ST_Intersection` on geography, computed in a planar projection chosen for the input and projected back |
| the union and the difference of shapes other than points, `convexHull` | They need an overlay of two shapes whose edges are great circles. Two great-circle edges meet where the segments between their degrees need not, and MEOS has no overlay on the sphere. The union of points, which compares coordinates only, is answered (`geog_array_union`) | not in PostGIS; the union and the difference on the sphere in BigQuery |
| `length`, `area`, `perimeter`, `centroid` of the `geom_*` entries | Not an operation refused: these entries are the planar measures, and the geography measure is its own function, on the ellipsoid (`geog_length`, `geog_area`, `geog_perimeter`, `geog_centroid`) | PostGIS `ST_Length`, `ST_Area`, `ST_Perimeter`, `ST_Centroid` on geography |

### 4.2 Temporal values

**The ever, always and temporal versions of an answered operation are answered.**

- A `tgeography`, and a `tgeogpoint` with discrete or step interpolation, is constant between two
  instants, so the operation is evaluated at each instant.
- A `tgeogpoint` with linear interpolation moves along a great circle (section 3.1). A temporal
  relationship changes at the instants where its distance to the other argument crosses the given
  distance:
  - `tDwithin` finds those crossings;
  - `tIntersects` and `tDisjoint` are `tDwithin` at distance zero;
  - against a geography point, `tIntersects` is the temporal equality, which finds the instant on
    the great circle where the moving point stands at it.
- An ever relationship over a geography reads the geodetic distance to the trajectory, whose edges
  are the path (section 3.2), so a crossing whose two ends lie outside the geography is found.
- `eCovers`, `aCovers` and `tCovers` of a polygonal geography and a `tgeogpoint`, `eContains`,
  `aContains` and `tContains` of the two, and `eTouches`, `aTouches` and `tTouches` of the two in
  either order read one walk of the point (`tgeogpoint_geog_periods`): the periods at which it
  lies in the geography, its boundary included, and those at which it lies on the boundary. The
  geography covers the point on the first, touches it on the second, and contains it on the first
  less the second. A linear segment lies in a polygon between the parameters at which its great
  circle enters and leaves it, and on its boundary where it meets an edge, runs along one or
  passes a vertex, each parameter dated as the restriction of the point to the geography dates
  it, so one crossing states one instant in the restriction and in the three relationships. The
  ever form holds where its periods hold an instant, the always form where they hold the time of
  the point, and the temporal form is true on them and false on the rest of that time. Each
  position is placed as section 5 decides it.

**The relationships refused for static geographies are refused for temporal ones, for the same
reasons.** The covers, contains and touches of a temporal geography value are refused where no
exact kernel decides them: a `tgeogpoint` covering or containing a geography does so only where
the geography is its position, and a geography that is not polygonal covers, contains or touches a
`tgeogpoint` only where the point travels along it, each a meeting of a moving position that MEOS
decides only where its inputs prove it; a `tgeography` that is not a point relates to a geography
where great-circle arcs meet.

## 5. What is decided exactly

A position is a pair of doubles in degrees, so every question about the positions a value holds
has one answer. MEOS decides some of them exactly and states where it does not:

- **Whether two temporal geography points, or one and a geography point, are within a distance on
  the sphere** is decided exactly at each microsecond. The square of the chord between the two
  positions is compared with `4 sin²(d / 2R)`, with the bounds of the correctly rounded
  trigonometry of `core-math`, and no position is constructed (`geog_motion_dwithin_at_exact`).
- **The same question on the ellipsoid** measures the geodesic distance between the two positions
  at a fraction in doubles (`geogsegmpair_dist`). Its answer is as accurate as that measure, not
  decided exactly.
- **Whether two temporal geography points meet, or one takes a geography point**, is stated where
  the positions prove it (`geogpointsegm_meeting`):
  - both segments on the equator or on one meridian;
  - a segment and its reverse;
  - a segment and its mirror across the equator or across the plane of a meridian;
  - two segments that a half turn proves to stand at one point at the middle of the period.

  Elsewhere the meeting would be the coincidence of two angles computed in floating-point
  trigonometry, which no input proves, and none is stated.
- **Where a geography places a position**, outside it, inside it or on its boundary, is decided
  exactly on the degrees (`geog_poly_locate_lonlat`, `geog_lwgeom_place_points`). The side of the great circle of an edge from A to B on
  which a position P lies is the sign of det[A, B, P] of the true unit vectors of the degrees,
  decided in three tiers (`geodetic_side`): the determinant of bounded unit vectors in doubles,
  accepted past the bound their errors add; intervals of exact values at a precision raised until
  they lie clear of 0; and, for a determinant that is 0, its recognition as a sum of roots of
  unity, a position in degrees being a rational multiple of π. By Mann's theorem on linear
  relations between roots of unity, the sum vanishes exactly where each class of its terms 12
  degrees apart is a multiple of the cyclotomic polynomial Φ₃₀. A position lies on an edge where
  that sign is 0 and it lies between the ends, and inside a polygon where the arc to a position
  outside it crosses an odd number of edges, each crossing decided by the four signs S2 reads.
  The position outside is PostGIS's, so a polygon whose box holds the sphere has its interior to
  the left of its outer ring read counterclockwise. A polygon covers the whole of its boundary,
  the boundaries of its holes included, where PostGIS reads a position on the boundary of a hole
  as not covered; and PostGIS decides each crossing within the tolerances of
  `edge_intersects`, so a position a few ulps across an edge may fall on either side. Against
  the sign of det[A, B, P] at 200 digits on 1500 random rows, 1200 of them one or three ulps
  from an edge, the exact cover agrees on every row and PostGIS's kernel answers 600 wrongly.
  A line holds a position on its edges, decided by the same sign and the same test between the
  ends, and a point holds its own position. A position inside a member of the geography is inside
  the geography; any other it holds is on its boundary where it is on the boundary of a polygon or
  at the ends of an odd number of its lines, as the mod-2 rule of the DE-9IM states the boundary
  of a multiline, and inside it where it is on a line at the ends of an even number of them.
- **Whether a geography covers, contains or touches a point set** is read from where it places
  the points (`geog_relate_counts`), as the planar relationships read the DE-9IM: it covers the
  set where no point lies outside it, contains it where besides one lies inside it, and touches it
  where one lies on its boundary and none inside it.
- **A distance on the ellipsoid** is GeographicLib's, accurate to 15 nanometres. It is not the
  double nearest the exact distance, which is not a rational of the coordinates
  ([Exact Geometry](meos-exact-geometry.md), section 9).

## 6. What a geodetic box holds

A geodetic box is the set of points whose longitude lies in `[xmin, xmax]` and whose latitude lies
in `[ymin, ymax]`. Its two vertical edges are meridians and its two horizontal edges are parallels.
`xmin <= xmax` always: a path crossing the antimeridian widens the box to every longitude, from
−180 to 180 (`dggs_lonlat_segment_extend_box`).

The box of a temporal geography point holds its path, the great circles it travels between its
instants included: a trip from `Point(10 60)` to `Point(50 60)` passes through latitude 61.518762,
and its box extends its latitude over that rise (`tgeoinstarr_extend_stbox_geodetic`).

The latitudes of a box are an interval of a line, from −90 to 90, and its longitudes an interval of
a circle. So a geodetic box lies above or below another by its latitudes (`<<|`, `&<|`, `|>>`,
`|&>`), while no geodetic box lies to the left or the right of another: every longitude is both
east and west of every other, and cutting the circle at 180 degrees places
`GEODSTBOX X((-179.5,2),(-179,3))` to the left of `GEODSTBOX X((179,0),(179.5,1))`, which lies a
degree west of it.
`<<`, `&<`, `>>` and `&>` raise on a geodetic box (`left_stbox_stbox` and its three siblings,
`ensure_not_geodetic`), and so do their temporal forms, which compare the boxes of their values; the
ellipsoid of the SRID enters neither, since the boxes are in degrees. `th3index` and `ts2cell`,
whose boxes are geodetic, have no such operators, and `tgeogpoint` and `tgeography` take the four
latitude operators and none of the longitude or Z ones.

## 7. The geography of a box is not the box

A geography joins its vertices by great circles. A meridian is a great circle, but a parallel other
than the equator is not, so no geography polygon states a geodetic box exactly.

The great circle through two points of latitude φ that are Δλ apart rises toward the pole between
them, and at its middle reaches the latitude φm with

    tan φm = tan φ / cos(Δλ / 2)

so it stays on the parallel only on the equator or where the two points coincide.

`geography(stbox)` of a geodetic box is the polygon of its four corners. For the box
`SRID=4326;GEODSTBOX X((0,40),(90,50))` it is `POLYGON((0 40,0 50,90 50,90 40,0 40))`, whose bottom
edge reaches 49.88° at longitude 45° and whose top edge reaches 59.32° there. At that longitude the
polygon covers the latitudes from 49.88° to 59.32° where the box covers those from 40° to 50°:

| point | in the box | in the polygon of its corners |
|---|---|---|
| `Point(45 45)` | yes | no |
| `Point(45 50.5)` | no | yes |
| `Point(45 54)` | no | yes |
| `Point(45 55)` | no | yes |

A polygon whose parallels are densified would follow the box more closely, but only within an
accuracy that MEOS would have to state as a tolerance of its own, and it does not build one.

## 8. A value lies in a box by the bounds of the box

Whether a value lies in a geodetic box, or meets it, is decided on the bounds of the box: the
latitude of the value against `ymin` and `ymax`, extended over its great-circle edges as the box of
a geography is, and its longitude against `xmin` and `xmax`. It is never decided on the geography of
the box. Two operations read the bounds:

- the restriction of a temporal geography point to a geodetic box (`atStbox`, `minusStbox`) and its
  ever and always overlaps (`?&&`, `%&&`): a position lies in the box by its degrees, and a path
  between two instants enters and leaves it where its great circle crosses the meridians and the
  parallels of the box (`tpointseq_linear_at_stbox_geodetic`);
- the same operations on a temporal H3 cell, section 9.

A temporal geography of lines or polygons is not restricted to a geodetic box: its restriction
raises an error, since the piece of a geography inside the box has edges along parallels, which no
geography states (section 7).

## 9. An H3 cell meets a box

A temporal H3 cell lies in a geodetic box at an instant when its cell shares a position with the
box. The cell is the region the cell walks read (see [Cells and Trajectories](meos-cell-walks.md)):
its edges are great-circle arcs between the geodetic positions of its vertices, and it holds its
interior and the boundary points it owns, its north and west sides. The box holds its bounds, or
leaves out its upper ones when the third argument of `atStbox` is false.

Each part of the question is answered as MEOS answers it for a position or for a path, so that a
cell and a geography point travelling along its edges are read alike:

| part | decided as |
|---|---|
| a vertex of the cell lies in the box | a position: by its degrees against the bounds; the cell meets the box there when the vertex lies inside the bounds or the cell owns it |
| an edge of the cell enters the box | a path along that arc: where its great circle crosses the meridians and parallels of the box |
| the box lies inside the cell | a position: the middle of the box, read as its geodetic position |

Two readings meet at a vertex. The box reads a vertex by its degrees, as it reads a position; the
cell walks read the cell on the geodetic positions of its vertices, the vectors of the doubles
nearest their trigonometry, which lie up to 5e-15 degrees from those degrees (4.3e-15 in latitude
and 5.0e-15 in longitude over 509 cells of resolutions 0 to 9). A box whose bound passes within that
distance of a vertex can therefore be read on either side of it. The parallels of the box are not
great circles either, and the crossing of an arc with a parallel is computed in floating-point
trigonometry, as the restriction of a geography point computes it, not as an exact sign. The exact
box, whose parallels are read with their sines enclosed to whatever precision a sign needs, is a
later version of this document, for points and cells alike.

Measured against an oracle computing to 50 digits, on 71896 boxes over those 509 cells, among them
the 16 cells around the two poles, 9 pentagons and 18 cells bent across a face of the
icosahedron: every box at more than 1e-9 degrees from
every vertex and edge of the cell, 40546 of them, is answered as the oracle answers it; of the 31350
boxes touching a cell, the 3560 answered otherwise are all boxes whose bound passes through a
vertex, and each is answered as the oracle answers it once that vertex is read at its degrees.

For the box `SRID=4326;GEODSTBOX X((0,40),(90,50))`, the resolution 3 cell around `Point(45 45)`
lies in the box, and the one around `Point(45 55)` does not, though it lies inside the polygon of
the corners of the box (section 7).

A box holding a single position keeps the cell holding that position: a vertex shared by three
cells is kept by the one owning it alone.

S2 cells are not restricted to a box: MEOS reads no geodetic S2 cell yet, and their restriction
raises an error.

## 10. The distance between two geodetic boxes

The distance between two geodetic boxes, which `stbox |=| stbox` answers and through which a set of
geographies answers its distance to a geography or to another set, is the distance between the
regions their bounds state, as section 8 reads a box, never between the polygons of their corners.
Boxes whose regions meet are at distance 0. Otherwise the nearest points of the two regions are
found on the sphere and measured as PostGIS measures two geography points, on the WGS 84 spheroid
or, when asked, on the sphere, as PostGIS finds the nearest points of two geographies before
measuring them:

- boxes sharing a longitude are nearest along a meridian, between their facing parallels;
- otherwise the nearest points lie on the facing meridians, the bounds the least angle apart
  around the globe, each latitude chosen in closed form against the interval of the other box.

For the geography set `{"Point(28.57 56.03)", ...}` whose box covers the longitudes 28.57 to 79.16
and the latitudes 21.19 to 56.03, the geography `Point(67.99 57.83)`, above that box but inside the
polygon of its corners, lies at 200888.3 metres, the distance along its meridian to the parallel
56.03, where the polygon of the corners answers 0.

Measured against PostGIS on the rectangles of the bounds, their parallels densified to 0.01 degree,
over the 1617 pairs of geography sets of the test tables and the 1617 distances of a set to a
geography: every distance agrees within the densification, the largest relative difference being
1.4e-6 between two sets and 5.1e-5 between a set and a geography.

## 11. The area and the perimeter of a geodetic box

The area and the perimeter of a geodetic box (`area`, `perimeter`) are those of its region, the
positions whose longitude and latitude lie between its bounds (section 6), never of the polygon of
its corners (section 7). They are measured on the ellipsoid of its SRID by default, and on the
sphere of its mean radius when the second argument is false.

The region is bounded by two meridians and two parallels, so both have a closed form, with `Δλ`
the width of the box in radians:

| | on the sphere of radius `R` | on the ellipsoid, semi-axes `a` and `b`, eccentricity `e` |
|---|---|---|
| area | `R² Δλ (sin φ₂ − sin φ₁)` | `(b²/2) Δλ (q(φ₂) − q(φ₁))`, with `q(φ) = sin φ / (1 − e² sin² φ) + atanh(e sin φ) / e` |
| a meridian arc | `R (φ₂ − φ₁)` | the geodesic between its ends, a meridian being a geodesic, as GeographicLib measures it |
| a parallel | `R cos φ Δλ` | `N(φ) cos φ Δλ`, with `N(φ) = a / √(1 − e² sin² φ)` |

The perimeter is the two meridian arcs and the two parallels, and:
- a box of every longitude, from −180 to 180, is a band, whose boundary is its two parallels;
- a parallel at a pole has no length;
- a box of no width or of no height has no area, and its perimeter is twice its arc.

For `SRID=4326;GEODSTBOX X((0,40),(90,50))` on the sphere, the area is 7.8586e12 m² and the
perimeter 16322.87 km. The polygon of its four corners measures 0.851 of that area and 0.951 of
that perimeter, since its edges between two corners are great circles, not the parallels of the
box. Measured against these closed forms computed at 50 digits on the doubles of the bounds, the
area and the perimeter agree within a relative 1e-12, and a perimeter on the ellipsoid within the
15 nanometres GeographicLib states for each of its meridian arcs.

## 12. Geodetic values in the other specifications

The rules above hold for every geodetic value. A few geodetic facts belong to a subject that
another specification states for every type, and are stated there:

| subject | the geodetic fact | stated in |
|---|---|---|
| cells | the edges of a geodetic H3 or S2 cell are great-circle arcs between the geodetic positions of its vertices, the doubles nearest `cos φ cos λ`, `cos φ sin λ` and `sin φ`; QUADBIN tiles have meridians and parallels for edges in both models | [Cells and Trajectories](meos-cell-walks.md), section 4 |
| cells | the cell of a position of a `geography` or a `tgeogpoint`, decided by exact signs on the geodetic positions | [Cells and Trajectories](meos-cell-walks.md), section 5, Geodetic H3 and Geodetic S2 |
| cells | the cells of a trajectory, walked at constant angular speed along the great circle of each segment and dated by the truncation of the exact fraction | [Cells and Trajectories](meos-cell-walks.md), section 6 |
| exactness | the meeting of two temporal geography points reads no band; a fixed tolerance in the turning point of their distance (`tgeogpointsegm_distance_turnpt`) | [Exact Geometry](meos-exact-geometry.md), section 3 |
| exactness | the distance on the spheroid lies outside the exact answer | [Exact Geometry](meos-exact-geometry.md), section 9 |
| SRID | a geodetic value stating no SRID is in SRID 4326 | [Spatial Reference Systems](meos-srid.md), section 5 |
| building points | a geography point states a latitude-longitude SRID; converting a temporal geometry point to a geography point removes the instants redundant on the sphere, which are not those redundant on the plane | [Point Building](meos-point-building.md), sections 4 and 5 |
| order | a geography reads the longitude −180 as 180 and the longitude of a pole as 0, so one point of the sphere is one value | [Sort Keys](meos-sort-keys.md), section 7 |
| boxes and indexes | the geodetic flag of an `stbox`, which its indexes read | [The Boxes of a Value](meos-value-boxes.md), section 10 |
| binary format | the geodetic bit `G` of the flags | [MEOS Well-Known Binary](meos-wkb-0.9.md), section 6 |
| caches | the geodetic positions of the cell walks, cached by their degrees | [Caches](meos-caches.md), section 4 |
| OGC API | the distances in metres on the spheroid of the `radius` and `LENGTH` queries | [MobilityAPI and the OGC API Standards](mobilityapi-ogc-api.md), sections 8 and 9 |

## 13. Out of scope

The distance from a geodetic value to a geodetic box other than through its own box, which a
later version states.

## 14. References

- [Exact Geometry](meos-exact-geometry.md)
- [Cells and Trajectories](meos-cell-walks.md)
- PostGIS, `ST_LineInterpolatePoint`, its geography form and `use_spheroid`:
  <https://postgis.net/docs/manual-3.7/en/ST_LineInterpolatePoint.html>
- PostGIS, `geography_measurement.c`, the spheroid set to a sphere where `use_spheroid` is false:
  <https://postgis.net/docs/doxygen/3.7/dc/d52/geography__measurement_8c_af72d2f71ac7c0b18ebc4f45b4e767067.html>
- PostGIS, `ST_Segmentize` on a geography, vertices added along the great-circle arcs:
  <https://www.postgis.net/docs/ST_Segmentize.html>
- PostGIS, ticket 1962, the geography segmentize along the great circle routes of the edges:
  <https://trac.osgeo.org/postgis/ticket/1962>
- PostGIS FAQ, geography and the spheroid, the nearest edges found on the sphere and measured on
  the spheroid: <https://postgis.net/documentation/faq/geography-spheroid/>
- PostGIS workshop, Geography: <https://postgis.net/workshops/postgis-intro/geography.html>
- Apache SedonaDB, `ST_LineInterpolatePoint` on a geography, interpolated on the sphere:
  <https://sedona.apache.org/sedonadb/latest/reference/sql/st_lineinterpolatepoint/>
- OGC Moving Features Encoding Extension, JSON (19-045r3), the `Linear` interpolation:
  <https://docs.ogc.org/is/19-045r3/19-045r3.html>
- AIXM, GML great circles and rhumb lines, the `geodesic` interpolation computed in the coordinate
  system and a great circle on a spherical one:
  <https://aixm.aero/sites/default/files/imce/library/2006_02_07_aixm_design_review/14a_gml_great_circles_and_rhumb_lines.pdf>
- PostGIS, `ST_Covers`, a geography covering a point since 1.5 and a line or a polygon since 2.4:
  <https://postgis.net/docs/ST_Covers.html>
- H. B. Mann, On linear relations between roots of unity, Mathematika 12 (1965), 107–117
- Google S2, `CrossingSign`, the crossing of two great-circle edges by four orientations:
  <https://github.com/google/s2geometry/blob/master/src/s2/s2edge_crossings.h>
- PostGIS, `ST_Distance`, its geography form, the distance on the spheroid:
  <https://postgis.net/docs/ST_Distance.html>
- C. F. F. Karney, GeographicLib, geodesics on the ellipsoid:
  <https://geographiclib.sourceforge.io/2009-03/geodesic.html>
- Microsoft SQL Server spatial team, edges on the globe, great elliptic arcs and geodesics:
  <https://learn.microsoft.com/en-nz/archive/blogs/isaac/edges-on-the-globe>
