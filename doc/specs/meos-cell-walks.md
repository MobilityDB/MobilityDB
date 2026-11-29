<!--
   ****************************************************************************
    MobilityDB / MEOS Specification — Cells and Trajectories
    Copyright(c) MobilityDB Contributors

    This documentation is licensed under a Creative Commons Attribution-Share
    Alike 3.0 License: https://creativecommons.org/licenses/by-sa/3.0/
   ****************************************************************************
-->

# Cells and Trajectories — Behaviour Specification

| | |
|---|---|
| Version | v1.2.0 |
| Scope | Which cell of a grid a position, an instant and a boundary point of a trajectory belong to, for the space tiles of a box split, the QUADBIN, S2 and H3 cells and the pixels of a raster, and how the instant a trajectory crosses from one cell to the next is dated |
| Reference | `meos/src/geo/tgeo_tile.c` (space split), `meos/src/quadbin/` (QUADBIN), `meos/src/h3/h3_geo.c` (H3 outline and owner), `meos/src/h3/th3index_latlng.c` (H3 cells of a trajectory), `meos/src/geo/geo_trig.c` (geodetic position, degrees of a vector), `meos/src/geo/geo_funcs.c` (exact signs), `meos/src/s2cell/s2cell.c` (S2 vertices, owner and outline), `meos/src/s2cell/ts2cell_ops.c` (S2 cells of a trajectory), `meos/src/temporal/tcellindex.c` (the walk the grids share), `meos/src/raster/raster_quadbin.c` (the pixels of a trajectory) |

## 1. Scope and intent

A grid partitions space into cells, and a temporal point crossing the grid is
read as the sequence of cells it occupies: `spaceSplit` and `atStbox` for the
tiles of a box grid, `tquadbin`, `ts2cell` and `th3index` for the cells of
the three discrete global grids. This document states the rule every one of
them follows: every position, every boundary point and every instant belongs
to exactly one cell, decided exactly on the input coordinates. It is
prescriptive: MEOS, MobilityDB and every binding generated from MEOS answer
by it.

Each section states what master guarantees, and section 9 lists what the
rule does not yet cover.

## 2. Notation

A **cell** is a tile of a space grid or a cell of a discrete global grid. Its
**boundary** is its edges and its vertices. A **trajectory** is a linear
temporal point; its positions between two instants lie on the segment
joining them, a straight line in longitude and latitude for a `tgeompoint`
and a great-circle arc for a `tgeogpoint`. Timestamps are in microseconds.

## 3. One owner for every boundary point

A cell contains part of its boundary and leaves the rest to its neighbours,
so that every point of the plane or the sphere belongs to exactly one cell,
as a tile contains its lower bounds and excludes its upper ones:

| Grid | A cell holds |
|---|---|
| Space tiles of a box grid | its lower bound on every axis: `[xmin, xmax) x [ymin, ymax)` |
| QUADBIN | its west and north edges and its north-west corner; the last row also its south edge, reaching the south pole |
| S2 | its low-i and low-j edges and the corner between them; of the two cube corners that are the low corner of no cell, each belongs to the cell of the lowest face meeting there |
| H3 | its north and west sides: an edge belongs to the cell south of it, and east of it where it runs north–south; a vertex to the cell whose corner there opens south, or east where an edge runs due south |
| Pixels of a raster | the grid lines of its own column and row and the corner between them: its west and north sides where the rows grow southward |

The H3 rule needs no index frame, so it holds unchanged at the twelve
pentagons and where a cell crosses a face of the icosahedron. The cell around
the north pole holds no point of its ring and the cell around the south pole
its whole ring. A cell need not be convex: an H3 cell crossing a face of the
icosahedron can turn back at its extra vertex.

Each decision is an exact sign computed on the input doubles, never a
comparison within a tolerance, so two neighbouring cells read every shared
point identically and no point is held by none or by two. The tiles of a box
grid, the QUADBIN cells and the planar and geodetic H3 and S2 cells of a
position and of a trajectory follow the rule. For H3, two
neighbours state their shared vertex with the same doubles: the outline of a
cell is read from the vertex index, and the extra vertex of an edge crossing
a face of the icosahedron from the directed edge leaving the lower of the two
cells, each point the double nearest the value H3's formula gives it
(section 7.1).

## 4. Planar and geodetic cells

A cell is read in the model of the trajectory, so a path is only compared
with edges of its own kind:

- **`tgeompoint`:** the edges of a cell are straight in longitude and
  latitude, between the vertices of the cell. Every decision is the sign of a
  2x2 determinant on the input coordinates.
- **`tgeogpoint`:** the edges are great-circle arcs. Every decision is the
  sign of a 3x3 determinant on the geodetic positions of the vertices. The
  great circle is the path of a temporal geography point between two
  instants, as [Geodetic Operations](meos-geodetic-ops.md) states it.

A **geodetic position** is the vector whose components are the doubles
nearest cos(lat)·cos(lon), cos(lat)·sin(lon) and sin(lat) of the input
degrees, rounded to nearest, the same on every platform. A component exactly
0 is +0; the sines and cosines of the multiples of 30 degrees that are
rational (0, ±1/2, ±1) are exact. The vector reads the trigonometry of no
system library, so every platform and every build places a position in the
same cell.

QUADBIN tiles have the same edges in both models, their sides being
meridians and parallels. For H3, the two models differ in the band between a
straight edge and its arc, about 27 km wide at resolution 0 and 0.7 mm at
resolution 9 on average.

The **vertices of an S2 cell** are the exact corners of the cube. At the
dyadic s = i / 2^30 of a corner, its face coordinate is the rational
(4s² − 1)/3, or (1 − 4(1 − s)²)/3 below 1/2, so the corner scaled by 3·4^30
is a vector of integers. Its face coordinates are the doubles nearest those
rationals, and its longitude and latitude the doubles nearest the degrees of
that exact vector, which the trigonometry of no system library computes, so
every platform reads the same vertices. Two corners have no single
longitude, and each takes the one its cell gives it:

- a corner on the antimeridian, 180 and −180 at once, takes the side of its
  cell: −180 where another vertex of the cell lies west of the antimeridian,
  180 otherwise;
- a corner at a pole, every longitude at once, takes the longitude of the
  vertex before it, the meridian along which the edge from that vertex
  arrives.

The longitudes of a cell are then contiguous, and its box holds that cell
alone: the cell of face 3 at level 5 with i = 16 and j = 16, west of the
antimeridian, has the longitudes [−180, −177.539585…], its neighbour east of
it [177.539585…, 180], and a cell touching the north pole between the
meridians 0 and 90 the longitudes [0, 90]. The cell holding a pole, the one
whose low corner it is (section 3), has every longitude, a position at a
pole being stated at any of them.

## 5. The cell of a position

### QUADBIN

- **The cell of a position** is the tile whose box holds it, decided by the
  bounds of the tile compared as doubles: a position on a bound, or one ulp
  beside it, lies in the tile the ownership of section 3 gives it.
- **The first and the last rows reach the poles.** The box, the boundary
  geometry, the `stbox` and the area of a tile of the first row reach the
  north pole and those of the last row the south pole, so the tiles of a zoom
  cover the sphere. The tile of zoom 0 has the area of the sphere:

  ```sql
  SELECT round((cellArea(quadbin '480fffffffffffff') /
    (4 * pi() * 6371007.180918475 ^ 2))::numeric, 6);
  -- 1.000000
  ```

  The fractional Mercator coordinates, the centre of a tile and the footprint
  of a raquet tile keep the latitude limit of Web Mercator.
- **The split by a space grid** keeps the border tile holding the corner of
  the border, decided by the bounds of the tiles.

### Planar H3

- **A planar cell is its outline**: the vertices of the vertex index, each
  stated by H3's formula (section 7.1), joined by straight lines in longitude
  and latitude, holding its
  interior and its north and west sides (section 3). The cell around a pole
  is the region between its ring and the pole.
- **The cell of a position** of a `geometry` or a `tgeompoint` is the cell
  whose outline holds it: `latLngToCell` of a geometry names it. The
  geodetic cell below parts from the outline in the band of section 4. The
  point below lies 53 km inside the outline of the resolution-0 cell
  `8009fffffffffff` and outside its geodetic cell:

  ```sql
  SELECT latLngToCell(geometry 'SRID=4326;POINT(-0.8367 59.2711)', 0) = h3index '8009fffffffffff',
    eIntersects(th3index '8009fffffffffff@2001-01-01', geography 'POINT(-0.8367 59.2711)'),
    eDisjoint(th3index '8009fffffffffff@2001-01-01', geography 'POINT(-0.8367 59.2711)');
  -- t | f | t
  ```

### Planar S2

- **A planar cell is its outline**: its four vertices (section 4) joined by
  straight lines in longitude and latitude, holding its interior, its low-i
  and low-j edges and the corner between them (section 3). A corner at a pole
  reads as two vertices on the latitude of the pole, at the longitudes of the
  two meridians meeting there, and a position on that latitude is the pole,
  held by the cell whose held corner it is. The cells of level 0 of the faces
  2 and 5 are the regions between their rings and the poles.
- **The cell of a position** of a `geometry` or a `tgeompoint` is the cell
  whose outline holds it, decided by exact signs on the input coordinates.

### Geodetic H3

- **A geodetic cell is the region its outline bounds on the sphere**, each
  edge the great-circle arc between the geodetic positions of its vertices
  (section 4), holding its interior and its north and west sides (section 3).
- **The cell of a position** of a `geography` or a `tgeogpoint` is the cell
  whose region holds its geodetic position, decided by exact signs on the
  geodetic positions. The H3 library's `latLngToCell` reads its own
  trigonometry in doubles and can name a neighbour of that cell for a
  position within its rounding of an edge.

### Geodetic S2

- **A geodetic cell is the convex spherical quadrilateral** of the points of
  the cube at its corners (section 4), joined by the great-circle arcs of its
  edges, holding its interior and the edges and corner of section 3.
- **The cell of a position** of a `geography` or a `tgeogpoint` is the cell
  whose outline holds its geodetic position (section 4), decided by exact
  signs on the geodetic positions.

### Raster

- **The pixel of a position** on a raster whose georeferencing is affine, a
  PostGIS raster or a raster file, is the pixel of the column and the row its
  exact grid coordinates floor to, read through the six doubles of the
  geotransform: the side of a position of the column line k is the sign of
  gt5·(x − gt0) − gt2·(y − gt3) − k·det, and of the row line k the sign of
  gt1·(y − gt3) − gt4·(x − gt0) − k·det, times the sign of det = gt1·gt5 −
  gt2·gt4, each decided exactly. No inverse of the geotransform is computed,
  and no coordinate within a tolerance of a grid line is taken as on it.
- **The pixel of a position** on a Raquet tile of 2^b columns and 2^c rows
  over the QUADBIN cell of column x and row y at zoom z is the QUADBIN tile
  of that position at the zoom z + b along the columns and z + c along the
  rows: the column line k is the meridian of longitude (x·2^b + k) / 2^(z+b)
  · 360 − 180, exact in doubles, and the row line k the parallel at the
  double nearest the latitude of the Mercator ordinate 1 − 2·(y·2^c + k) /
  2^(z+c), the bounds of section 5 for a QUADBIN tile, compared with the
  position as doubles. A tile whose sides are no powers of 2 reads the pixel
  of a position from its grid coordinates.

## 6. The cells of a trajectory

A cell holds exactly the microseconds whose exact position lies in it. The
sequence of cells of a trajectory therefore names, at every instant, the
cell holding its position at that instant:

- **A crossing** from one cell to the next is dated by the truncation of its
  exact parameter to the microsecond. Where the crossing falls between two
  microseconds, the cell left holds the earlier one and the cell entered
  starts after it, with an exclusive bound. Where the trajectory lies on the
  boundary exactly at a microsecond, that instant belongs to the cell that
  owns the boundary point (section 3).
- **A cell the trajectory touches only at a boundary point it does not own**
  holds no instant, as a tile touched only at a corner holds none. A cell
  crossed entirely between two microseconds holds no instant either.
- **The order of two crossings** in one segment, through an edge and through
  a vertex or through two edges, is decided by exact signs, so a trajectory
  passing through a corner is walked through the cell the rule gives it.

For example, a trajectory crossing two columns and two rows of zoom-4 QUADBIN
tiles holds five cells, each as a sequence of two instants, beginning in the
cell of its first position and ending in the cell of its last:

```sql
SELECT numValues(getValues(t)), numInstants(t),
  startValue(t) = geoToQuadbinCell(geometry 'SRID=4326;Point(1 1)', 4),
  endValue(t) = geoToQuadbinCell(geometry 'SRID=4326;Point(60 -40)', 4)
FROM (SELECT tquadbin(tgeompoint
  'SRID=4326;[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02]', 4) AS t) AS q;
-- 5 | 10 | t | t
```

The planar H3 cells of a trajectory are walked on the outlines of section 5,
each cell holding one sequence. A trip along the edge between the fifth and
the sixth vertex of `85c4e06bfffffff`, as the linked library places them,
holds at its first instant the cell `85c4e06ffffffff`, which holds that
vertex, and then `85c4e06bfffffff`, which holds the edge:

```sql
WITH ring(r) AS (
  SELECT ST_ExteriorRing(cellToBoundary(h3index '85c4e06bfffffff')))
SELECT th3index(tgeompointSeq(ARRAY[
  tgeompoint(ST_PointN(r, 5), timestamptz '2001-01-01'),
  tgeompoint(ST_PointN(r, 6), timestamptz '2001-01-03')]), 5)
FROM ring;
-- {[85c4e06ffffffff@Mon Jan 01 00:00:00 2001 PST],
--  (85c4e06bfffffff@Mon Jan 01 00:00:00 2001 PST, 85c4e06bfffffff@Wed Jan 03 00:00:00 2001 PST]}
```

The planar S2 cells of a trajectory are walked on the outlines of section 5,
each crossing dated by the truncation of its exact parameter. The outline of
face 2 at level 0 has its four corners on the latitude 35.26, so the parallel
44.5 stays in it, one cell from the first instant to the last, as the great
circle between the same positions stays in face 2:

```sql
SELECT numInstants(t), numValues(getValues(t)), startValue(t) = endValue(t),
  numValues(getValues(ts2cell(tgeogpoint
    '[Point(-15 44.5)@2001-01-01, Point(15 44.5)@2001-01-02]', 0)))
FROM (SELECT ts2cell(tgeompoint
  'SRID=4326;[Point(-15 44.5)@2001-01-01, Point(15 44.5)@2001-01-02]', 0) AS t)
  AS q;
-- 2 | 1 | t | 1
```

The geodetic H3 cells of a trajectory are walked on the regions of section 5,
the position moving at constant angular speed along the great circle of its
segment, so a crossing is dated by the truncation of its exact fraction of
the segment. A trip across the antimeridian at resolution 3 crosses three
cells, each one sequence of two instants:

```sql
SELECT numInstants(th3index(tgeogpoint
  '[Point(179.5 0)@2001-01-01, Point(-179.5 0)@2001-01-02]', 3));
-- 6
```

The geodetic S2 cells of a trajectory are walked on the outlines of section
5 in the same way, at constant angular speed along the great circle of each
segment. A trip from cube face 0 to cube face 1 at level 4 holds 19 cells,
each one sequence of two instants, beginning in the cell of its first
position and ending in the cell of its last:

```sql
SELECT numValues(getValues(t)), numInstants(t),
  startValue(t) = geoToS2Cell(geography 'Point(1 1)', 4),
  endValue(t) = geoToS2Cell(geography 'Point(60 -40)', 4)
FROM (SELECT ts2cell(tgeogpoint
  '[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02]', 4) AS t) AS q;
-- 19 | 38 | t | t
```

The values a raster holds along a trajectory, read with the nearest read,
are the pixels it passes over, walked by the same rule: each pixel holds
exactly the microseconds whose exact position lies in it, each crossing of a
grid line is dated by the truncation of its exact parameter on the doubles
of the positions and of the geotransform, or of the bounds of the QUADBIN
tiles a Raquet tile's pixels are, and a corner the trajectory
passes through exactly gives that instant alone to the pixel the corner
belongs to. A position outside the raster or over a pixel carrying no value
ends a sequence. A trip over a 3x3 raster of unit pixels passes through the
pixel corners (2, 2) and (1, 1), each held at its instant by the pixel of
its column and row, of the values 60 and 80:

```sql
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(2.5 2.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]', r)::text AS result
FROM rast;
-- Interp=Step;{[10@2001-01-01 00:00:00+00, 20@2001-01-01 06:00:00+00,
--   30@2001-01-01 18:00:00+00, 60@2001-01-02 06:00:00+00],
--   (50@2001-01-02 06:00:00+00, 80@2001-01-02 18:00:00+00],
--   (70@2001-01-02 18:00:00+00, 70@2001-01-03 00:00:00+00]}
```

**The cells of a trajectory are those of its exact positions.** The position
a trajectory holds at an instant, read with `valueAtTimestamp`, is
interpolated in doubles, so where the trajectory runs along a cell boundary
it lies a few units in the last place off that boundary, on either side of
it, and the cell of that rounded position can be the cell across the
boundary. The cells of the trajectory hold each instant in the cell of its
exact position. Over five trips at level 8, two of them along the meridian
0, an edge of the cells of cube face 2, 47 of 343 sampled instants read a
cell from `valueAtTimestamp` that is not the one the cells of the
trajectory hold then:

```sql
SELECT count(*) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    geoToS2Cell(valueAtTimestamp(p, t), 8)) AS other_cell
FROM (SELECT p, ts2cell(p, 8) AS c FROM (VALUES
  (tgeogpoint '[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02]'),
  (tgeogpoint '[Point(179 10)@2001-01-01, Point(-179 12)@2001-01-03]'),
  (tgeogpoint '[Point(0 88)@2001-01-01, Point(170 88)@2001-01-03]'),
  (tgeogpoint '[Point(0 86)@2001-01-01, Point(0 89.5)@2001-01-03]'),
  (tgeogpoint '[Point(0 88)@2001-01-01, Point(180 88)@2001-01-03]'))
  AS v(p)) AS q,
  generate_series(timestamptz '2001-01-01 00:17', timestamptz '2001-01-02 23:00',
    interval '37 minutes') AS t
WHERE valueAtTimestamp(p, t) IS NOT NULL;
-- 343 | 47
```

The restriction of a temporal point to a box and its split by a space grid
follow the same rule: each instant belongs to exactly one tile, and a box
holds exactly the instants whose position lies in it.

## 7. Why the rule is what it is

The rule answers questions that the libraries of the grids and the obvious
ways of reading them answer wrongly. Each of the results below is what the
rule removes.

### 7.1 Each vertex is stated once

Two neighbouring cells must read the vertex they share with the same doubles,
or a position on it, or a trajectory through it, lies in both or in neither.
The H3 library does not guarantee it: `cellToBoundary` states the vertex two
neighbours share with different doubles in 166 of the 360 neighbour pairs at
resolution 0 and in 1213 of the 17640 at resolution 2 (H3 4.5.0), and two
builds of the library place the same vertex at different doubles, so the
count itself depends on the build. MEOS reads every vertex of an H3 cell once,
from the vertex index, and the extra vertex where an edge crosses a face of
the icosahedron from the directed edge leaving the lower of the two cells, so
that every vertex a cell shares with a neighbour has the same doubles in both
outlines, at every cell of the resolutions 0 to 2
(`meos/test/unit/h3/h3_outline_unit.c`). Each point is the double nearest the
degrees of the value the formula of the H3 release MobilityDB requires gives
it, its constants read on their decimal literals, computed by MEOS on the
integer addressing of that release (`h3lib/`) and not by the library's
trigonometry, whose doubles differ from one machine to another; the boundary
and the center of a cell are stated the same way
(`meos/test/unit/h3/h3_vertex_unit.c`). The vertices of an S2 cell are the
exact corners of the cube and the bounds of a QUADBIN tile are computed from
its column, row and zoom, so neither depends on a library's trigonometry.
The vertices of an H3 cell are thus the same doubles on every machine and
every build: on the 48008 cells of the resolutions 0 to 3, an interval
evaluation of the formula of that release, its rounding read exactly with
rational numbers, agrees with every outline MEOS states.

### 7.2 No index frame decides an owner

A tile of a box grid holds its lower bounds because its index coordinates
order its neighbours. The local IJ coordinates of H3 (`cellToLocalIj`) look
like such a frame and are not one: read as the rule that a cell holds the
edges it shares with the neighbours whose local I and J are both no greater
than its own, they leave 1982 of the 123480 edges of resolution 3 with no
owner and 1976 with two, each cell reading its neighbours in a frame of its
own. The rule of section 3 reads the signs of the edges themselves, and
`tools/cell_ownership.py` enumerates every edge and every vertex of the H3
resolutions 0 to 3 in both models, the S2 levels 0 to 4 and the QUADBIN
zooms 0 to 6: each has exactly one owner, the twelve pentagons and the cells
crossing a face of the icosahedron, the edges and the eight corners of the
cube and the poles included, but the south side of the Web Mercator limit,
which section 5 gives to the last row.

### 7.3 Where the frames of a grid break

The rule needs no case of its own where the index frame of a grid breaks:

- an H3 pentagon holds its edges and vertices by the same signs as a hexagon,
  and an H3 cell crossing a face of the icosahedron by the same signs on both
  sides of the face;
- the low-i and low-j sides of each S2 face give every edge of the cube one
  owner, though the axes of two faces point in different directions there;
- of the eight corners of the cube, six are the low corner of one cell, and
  the other two, (1, −1, 1) and (−1, 1, −1), belong to the cell of the lowest
  face meeting there;
- the S2 poles, the centres of the faces 2 and 5, are held as the low corner
  of one cell of the face; no H3 vertex lies on a pole;
- across the antimeridian a planar trajectory and the ring of a cell are read
  in the longitudes of their path, and a geodetic one on the sphere.

### 7.4 The border of an extent

A trajectory ending, or starting, on the border of its extent holds a cell
that holds nothing of it but that border. With `borderInc`, true by default,
the cell is part of the result; with `borderInc` false it is left out, and the
cell beside it holds up to that instant with an exclusive bound, as the split
by a space grid leaves out the tile of the border. A trajectory starting where
four QUADBIN tiles meet, on the parallel bounding its extent to the south,
holds the tile of that corner at its first instant alone, which the cover
without the border leaves out:

```sql
SELECT borderInc, tquadbin(tgeompoint
  'SRID=4326;[Point(0 0)@2001-01-01, Point(45 33.3)@2001-01-03]', 2, borderInc)
FROM (VALUES (true), (false)) AS b(borderInc);
-- t | {[482cffffffffffff@Mon Jan 01 00:00:00 2001 PST],
--      (4826ffffffffffff@Mon Jan 01 00:00:00 2001 PST, 4826ffffffffffff@Wed Jan 03 00:00:00 2001 PST]}
-- f | (4826ffffffffffff@Mon Jan 01 00:00:00 2001 PST, 4826ffffffffffff@Wed Jan 03 00:00:00 2001 PST]
```

### 7.5 A computed instant is never moved

An instant of a cell is decided by the exact position at that microsecond,
and the bound of two pieces is the crossing truncated to the microsecond, the
piece whose cell holds that microsecond including it. No crossing is moved to
the end of a segment, rounded to make a piece longer, or nudged off a
boundary: a crossing in the last microsecond of a segment leaves that
microsecond to the cell left, the cell entered starting after it, and a cell
crossed entirely between two microseconds holds no instant, as section 6
states. The position a value read in doubles names at an instant can leave
that cell on a boundary, as the example of section 6 shows.

## 8. Versioning and stability

The minor number rises with each part of the rule master gains, the patch
number with corrections of wording.

| Version | Content |
|---|---|
| v0.1.0 | The box grid, the rule and owners of the four grids and the geodetic H3 owner, the geodetic position, the QUADBIN grid and its cover |
| v0.2.0 | The planar H3 cell of a position and the planar H3 cells of a trajectory, walked and dated on the outlines |
| v0.3.0 | The geodetic H3 cell of a position and the geodetic H3 cells of a trajectory, walked on great-circle outlines and dated at constant angular speed |
| v0.4.0 | The vertices of an S2 cell, the exact corners of the cube, a corner on the antimeridian or at a pole taking the longitude its cell gives it |
| v0.5.0 | The planar S2 cell of a position and the planar S2 cells of a trajectory, walked and dated on the straight-edged outlines |
| v0.6.0 | The geodetic S2 cell of a position and the geodetic S2 cells of a trajectory, walked on great-circle outlines and dated at constant angular speed |
| v0.7.0 | The pixel of a position on a raster whose georeferencing is affine and the pixels of a trajectory, walked and dated exactly on the geotransform |
| v0.8.0 | The pixel of a position on a Raquet tile whose sides are powers of 2, read as the QUADBIN tiles of its zoom plus the logarithms of its sides, and its pixels along a trajectory |
| v1.0.0 | The rule complete over the space tiles, the QUADBIN, S2 and H3 cells and the pixels of a raster, in both models; the cells of a trajectory are those of its exact positions, which a position read in doubles at an instant can leave on a boundary |
| v1.1.0 | Why the rule is what it is: each vertex stated once, no index frame deciding an owner, the places where the frames of a grid break, the border of an extent, and an instant never moved |
| v1.2.0 | The vertices, the boundary and the center of an H3 cell, each the double nearest the value H3's formula gives it, the same on every machine |

## 9. Out of scope

Future: the rule extends to these, each added here with its version:

- the pixels of a Raquet tile whose sides are no powers of 2, decided
  exactly.

Not specified: the cells of the grids at resolutions the libraries refuse,
and the temporal relationships of a trajectory with a closed cell, which are
questions of the spatial relationships.

## 10. References

- [Exact geometry](meos-exact-geometry.md), the exact arithmetic the
  decisions read.
- [Finite values](meos-finite-values.md), whose doubles every position and
  every vertex of a cell is.
- [H3](https://h3geo.org/docs/core-library/overview/), its cells, vertices
  and directed edges.
- [S2](https://s2geometry.io/), its cube faces and cell coordinates.
- [QUADBIN](https://docs.carto.com/data-and-analysis/analytics-toolbox-for-bigquery/key-concepts/spatial-indexes#quadbin),
  the encoding of the Web Mercator tiles.

## 11. Consumers

Every binding generated from the MEOS catalog inherits the rule without code
of its own: the cells of a position and of a trajectory are answered by MEOS
and reach the binding unchanged.

## 12. References to the implementation

The source files of the reference line are authoritative. A disagreement
between this document and the code is a defect of one of them, reported as an
issue of MobilityDB.
