-- §1.1 Lat/Lng conversions — five lifts, all backed by adapters in
-- th3index_latlng.c (geo_to_h3index_cell / h3index_cell_to_point /
-- h3index_cell_to_boundary). Round-trip identities are the most
-- robust assertions because they hold without us hard-coding any
-- specific lat/lng coordinates.
--
-- Test cells:
--   590464338553208831 = res 3 hexagon
--   622236750694711295 = res 10 NYC hexagon

-------------------------------------------------------------------------------
-- cellToPoint — geodetic centroid trajectory
-------------------------------------------------------------------------------

-- Result is non-NULL and is a tgeogpoint.
SELECT cellToPoint(th3index '831c02fffffffff@2001-01-01') IS NOT NULL;
SELECT cellToPoint(th3index '8a2a1072b59ffff@2001-01-01') IS NOT NULL;

-- All four temporal subtypes
SELECT cellToPoint(th3index
  '{831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02}') IS NOT NULL;
SELECT cellToPoint(th3index
  '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]') IS NOT NULL;

-- Round trip: latlng -> cell at the same resolution gives the original cell
-- back. This holds because cellToLatLng yields the centroid, and
-- geoToH3Cell maps the centroid to the same cell.
SELECT th3index(
  cellToPoint(th3index '8a2a1072b59ffff@2001-01-01'), 10)
  = th3index '8a2a1072b59ffff@2001-01-01';

-------------------------------------------------------------------------------
-- tgeompoint — planar (SRID 4326) overload
-------------------------------------------------------------------------------

SELECT tgeompoint(th3index
  '831c02fffffffff@2001-01-01') IS NOT NULL;

-------------------------------------------------------------------------------
-- th3index(tgeogpoint, integer)
-------------------------------------------------------------------------------

-- A geodetic point indexed at resolution R yields a cell whose
-- resolution is R.
SELECT getResolution(th3index(
  tgeogpoint 'POINT(-73.96 40.78)@2001-01-01', 9));

-- Sequence form. The densifying conversion resamples the trajectory into the
-- H3 cells its great-circle path crosses. The cell-crossing timestamps are
-- floating-point geometry whose low digits vary across build configurations,
-- so the test asserts the build-stable invariants: the densified sequence
-- preserves the endpoint cells (equal to the direct per-point conversion) and
-- inserts the intermediate cells the path traverses. The path is materialized
-- so that it is computed once and not for each column.
WITH densified AS MATERIALIZED (
  SELECT th3index(
    tgeogpoint '[POINT(-73.96 40.78)@2001-01-01, POINT(2.35 48.86)@2001-01-02]',
    7) AS t
)
SELECT startValue(t) = geoToH3Cell(geometry 'SRID=4326;POINT(-73.96 40.78)', 7) AS start_cell_preserved,
       endValue(t)   = geoToH3Cell(geometry 'SRID=4326;POINT(2.35 48.86)', 7)   AS end_cell_preserved,
       numValues(getValues(t)) > 1000 AS path_densified
FROM densified;

-------------------------------------------------------------------------------
-- th3index(tgeompoint, integer)
--
-- The tgeompoint overload requires SRID 4326; the adapter is
-- expected to raise on mismatch.
-------------------------------------------------------------------------------

SELECT getResolution(th3index(
  tgeompoint 'SRID=4326;POINT(-73.96 40.78)@2001-01-01', 9));

-- Sequence input on the planar (SRID 4326) overload exercises the densify
-- walker through the SRID-guarded first lookup; assert the build-stable
-- endpoint cells equal the direct per-point conversion.
WITH d AS (
  SELECT th3index(
    tgeompoint 'SRID=4326;[POINT(-73.96 40.78)@2001-01-01, POINT(-73.90 40.80)@2001-01-02]', 7) AS t
)
SELECT startValue(t) = geoToH3Cell(geometry 'SRID=4326;POINT(-73.96 40.78)', 7) AS start_cell_preserved,
       endValue(t)   = geoToH3Cell(geometry 'SRID=4326;POINT(-73.90 40.80)', 7) AS end_cell_preserved
FROM d;

-- The last cell holds to the end of the trajectory, so the temporal cell spans
-- the period of the trajectory, across several cells and under an exclusive
-- upper bound alike, for both overloads.
SELECT getTime(th3index(p, 10)) = getTime(p) FROM (VALUES
  (tgeompoint 'SRID=4326;[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02]'),
  (tgeompoint 'SRID=4326;[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02)'))
  AS v(p);
SELECT getTime(th3index(p, 10)) = getTime(p) FROM (VALUES
  (tgeogpoint '[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02]'),
  (tgeogpoint '[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02)'))
  AS v(p);

-- A trajectory staying inside one cell holds it over its whole period
SELECT asText(th3index(tgeompoint
  'SRID=4326;[Point(4.3000 50.8000)@2001-01-01, Point(4.3001 50.8001)@2001-01-02]', 7));
SELECT asText(th3index(tgeogpoint
  '[Point(4.3000 50.8000)@2001-01-01, Point(4.3001 50.8001)@2001-01-02]', 7));

-- Under an exclusive upper bound, the trajectory holds the cell of its final
-- position from the time it enters it until the end
SELECT endValue(th3index(tgeompoint
  'SRID=4326;[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02)', 10))
  = geoToH3Cell(geometry 'SRID=4326;POINT(4.31 50.81)', 10);

-- Mismatched SRID — must error once the adapter validates
/* Errors */
SELECT th3index(
  tgeompoint 'SRID=3857;POINT(-73.96 40.78)@2001-01-01', 9);

-- Mismatched SRID on the densify (sequence) path must error too
/* Errors */
SELECT th3index(
  tgeompoint 'SRID=3857;[POINT(-73.96 40.78)@2001-01-01, POINT(-73.90 40.80)@2001-01-02]', 7);

-------------------------------------------------------------------------------
-- cellToBoundary — per-instant polygon as tgeography
-------------------------------------------------------------------------------

SELECT cellToBoundary(th3index '831c02fffffffff@2001-01-01') IS NOT NULL;
SELECT cellToBoundary(th3index '8a2a1072b59ffff@2001-01-01') IS NOT NULL;

SELECT cellToBoundary(th3index
  '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]') IS NOT NULL;

-------------------------------------------------------------------------------
-- Casts — th3index :: tgeogpoint / tgeompoint (sugar over the conversions above)
-------------------------------------------------------------------------------

SELECT (th3index '831c02fffffffff@2001-01-01')::tgeogpoint IS NOT NULL;
SELECT (th3index
  '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]')::tgeogpoint
  IS NOT NULL;
-- Equivalence with the explicit function call
SELECT (th3index '831c02fffffffff@2001-01-01')::tgeogpoint
  ~= cellToPoint(th3index '831c02fffffffff@2001-01-01');

SELECT (th3index '831c02fffffffff@2001-01-01')::tgeompoint IS NOT NULL;
SELECT (th3index
  '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]')::tgeompoint
  IS NOT NULL;
SELECT (th3index '831c02fffffffff@2001-01-01')::tgeompoint
  ~= tgeompoint(th3index '831c02fffffffff@2001-01-01');

-------------------------------------------------------------------------------
-- A moving trajectory holds every cell it crosses
-------------------------------------------------------------------------------

-- A trajectory that states nothing between its instants holds the cells of
-- those instants alone, so a two-instant discrete value answers at most two.
SELECT numInstants(th3index(tgeompoint
  'SRID=4326;{Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02}',
  10));

-- It keeps its interpolation, discrete or stepwise, since it states nothing
-- between its instants
SELECT interp(th3index(tgeompoint
  'SRID=4326;{Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02}',
  10));
SELECT interp(th3index(tgeogpoint
  '{Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02}', 10));
SELECT interp(th3index(setSRID(tgeompoint
  'Interp=Step;[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02]',
  4326), 10));

-- One that moves between them holds every cell along the way, and the count
-- is the cells the segment enters rather than a function of any sampling
-- rate. A cell is entered where the path leaves the previous one, so the
-- answer counts boundary crossings.
SELECT numValues(getValues(th3index(tgeompoint
  'SRID=4326;[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02]',
  10)));

-- The walk enters each cell once. Each crossing falls between two
-- microseconds, and the cell left holds the earlier one, so each cell holds a
-- period of its own: the cover is one sequence per cell entered.
SELECT numSequences(t) = numValues(getValues(t)) FROM (SELECT th3index(tgeompoint
  'SRID=4326;[Point(4.30 50.80)@2001-01-01, Point(4.31 50.81)@2001-01-02]',
  10) AS t) AS q;

-- A geodetic trajectory holds the cell of its own position at every instant
-- at the finest resolution too, where a cell edge is under a metre long
SELECT count(*) FILTER (WHERE valueAtTimestamp(c, t) IS NOT NULL) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    startValue(th3index(atTime(p, t), 15))) AS other_cell
FROM (SELECT p, th3index(p, 15) AS c FROM (VALUES (tgeogpoint
  '[Point(37.1124 -29.7116)@2001-01-01, Point(37.1124305 -29.7116247)@2001-01-03]'))
  AS v(p)) AS q, generate_series(timestamptz '2001-01-01 00:17',
    '2001-01-02 23:43', interval '37 minutes') AS t;

-- A geodetic trajectory moves along the great circle between its instants, so
-- one crossing the antimeridian enters the cells along its shortest route.
-- The planar trajectory between the same positions moves along the straight
-- line in longitude and latitude, through every longitude between them.
SELECT numInstants(th3index(tgeogpoint
  '[Point(179.5 0)@2001-01-01, Point(-179.5 0)@2001-01-02]', 3));
SELECT numInstants(th3index(tgeompoint
  'SRID=4326;[Point(179.5 0)@2001-01-01, Point(-179.5 0)@2001-01-02]', 3));

-- At every instant a geodetic trajectory holds the cell of its own position:
-- across the antimeridian, and along the arc between two positions on the
-- 70th parallel, which rises toward the pole between them.
SELECT count(*) FILTER (WHERE valueAtTimestamp(c, t) IS NOT NULL) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    startValue(th3index(atTime(p, t), 3))) AS other_cell
FROM (SELECT p, th3index(p, 3) AS c FROM (VALUES
  (tgeogpoint '[Point(179.5 0)@2001-01-01, Point(-179.5 0)@2001-01-02]'),
  (tgeogpoint '[Point(-60 70)@2001-01-01, Point(60 70)@2001-01-03]')) AS v(p))
  AS q, generate_series(timestamptz '2001-01-01 00:17',
    '2001-01-02 23:43', interval '37 minutes') AS t;

-- So does one moving along a meridian, whose bearing is due north
SELECT count(*) FILTER (WHERE valueAtTimestamp(c, t) IS NOT NULL) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    startValue(th3index(atTime(p, t), 9))) AS other_cell
FROM (SELECT p, th3index(p, 9) AS c FROM (VALUES
  (tgeogpoint '[Point(0 -79.269)@2001-01-01, Point(0 -79.239)@2001-01-03]'))
  AS v(p)) AS q, generate_series(timestamptz '2001-01-01 00:17',
    '2001-01-02 23:43', interval '37 minutes') AS t;

-- A geodetic trajectory starting on a cell edge and heading across it leaves
-- the cell at once. The trajectory below is cut at every instant its temporal
-- cell states, where it crosses an edge, and the piece starting at each cut
-- holds the cell of its own position at every sampled timestamp
SELECT count(*) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    startValue(th3index(atTime(p, t), 9))) AS other_cell
FROM (SELECT p, th3index(p, 9) AS c FROM (
  SELECT atTime(tp, span(s, endTimestamp(tp), true, true)) AS p
  FROM (SELECT tp, unnest(timestamps(th3index(tp, 9))) AS s FROM (VALUES
    (tgeogpoint '[Point(149.45010199900838 27.375474295623718)@2001-01-01,
      Point(149.45471155183114 27.379491831050462)@2001-01-03]')) AS v(tp))
    AS cuts
  WHERE s > startTimestamp(tp) AND s < endTimestamp(tp)) AS pieces) AS q,
  generate_series(timestamptz '2001-01-01 00:07', '2001-01-02 23:53',
    interval '17 minutes') AS t
WHERE valueAtTimestamp(p, t) IS NOT NULL;

-- A planar trajectory moves along the straight line in longitude and latitude,
-- and a planar cell is its outline, the vertices of the vertex index joined by
-- straight lines in longitude and latitude, so the trajectory crosses a cell
-- edge where the straight chord between its vertices lies, not where the
-- great-circle arc of the edge does. At resolution 1 the trajectory below
-- enters cell 811e3ffffffffff, and holds it at 22:00:30
SELECT valueAtTimestamp(th3index(tgeompoint
  'SRID=4326;[Point(-37.3 45)@2001-01-01, Point(22.7 45.5)@2001-01-02]', 1),
  timestamptz '2001-01-01 22:00:30');

-- At every sampled timestamp a planar trajectory holds the cell of its own
-- position, at the coarse resolutions where a cell edge and its chord part
-- by the most
SELECT count(*) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    startValue(th3index(atTime(p, t), r))) AS other_cell
FROM (SELECT p, r, th3index(p, r) AS c FROM (VALUES
  (tgeompoint 'SRID=4326;[Point(-37.3 45)@2001-01-01, Point(22.7 45.5)@2001-01-02]'),
  (tgeompoint 'SRID=4326;[Point(11.9 -65)@2001-01-01, Point(51.9 -62)@2001-01-02]'),
  (tgeompoint 'SRID=4326;[Point(-37.3 5)@2001-01-01, Point(-12.3 -4)@2001-01-02]'),
  (tgeompoint 'SRID=4326;[Point(11.9 -25)@2001-01-01, Point(14.9 15)@2001-01-02]'))
  AS v(p), (VALUES (0), (2)) AS rs(r)) AS q,
  generate_series(timestamptz '2001-01-01 00:07:30',
    timestamptz '2001-01-01 23:52:30', interval '15 minutes') AS t;

-- A planar trajectory from one vertex of an outline to the next runs along
-- the edge joining them the whole way. A position on an edge belongs to the
-- one cell holding the edge, a vertex to the one cell holding the vertex, by
-- the exact signs of the rule of the cell walks. The trajectory below runs
-- from the fifth vertex of 85c4e06bfffffff to the sixth, as the linked H3
-- library places them: it starts at a vertex 85c4e06ffffffff holds and runs
-- along the edge 85c4e06bfffffff holds
WITH ring(r) AS (
  SELECT ST_ExteriorRing(cellToBoundary(h3index '85c4e06bfffffff')))
SELECT th3index(tgeompointSeq(ARRAY[
  tgeompoint(ST_PointN(r, 5), timestamptz '2001-01-01'),
  tgeompoint(ST_PointN(r, 6), timestamptz '2001-01-03')]), 5)
FROM ring;

-------------------------------------------------------------------------------

-- The cover of a trajectory cut at half-open periods merges into the cover of
-- the whole trajectory, and every cell of a cover is held for some time
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
), periods(period) AS (VALUES
  (tstzspan '[2001-01-01, 2001-01-02)'),
  (tstzspan '[2001-01-02, 2001-01-02 12:00:00)'),
  (tstzspan '[2001-01-02 12:00:00, 2001-01-03]'))
SELECT merge(array_agg(th3index(atTime(tp, period), 3) ORDER BY period))
  = th3index(tp, 3) AS periods_as_whole
FROM trip, periods GROUP BY tp;
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
)
SELECT count(*) FILTER (WHERE duration((u).time) = interval '0') AS cells_of_an_instant,
  count(*) FILTER (WHERE duration((u).time) > interval '0') AS cells_holding_time
FROM trip, unnest(th3index(tp, 3)) u;

-------------------------------------------------------------------------------
-- Split by the cells of the grid: h3Split(tgeompoint|tgeogpoint, integer)
-------------------------------------------------------------------------------

-- The split states the cells of the cover and, beside each, the trajectory
-- over the periods the cover states for that cell
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
)
SELECT count(*) AS fragments,
  count(*) FILTER (WHERE s.tpoint <> atTime(tp, getTime(s.tpoint)))
  AS fragments_stating_another_value,
  count(*) FILTER (WHERE getTime(s.tpoint) <>
    (SELECT u.time FROM unnest(th3index(tp, 3)) u WHERE u.value = s.cell))
  AS fragments_stating_another_period
FROM trip, LATERAL h3Split(tp, 3) s;

-- Every cell of the split is a cell of the cover
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
)
SELECT set(array_agg(s.cell)) = getValues(th3index(tp, 3)) AS same_cells
FROM trip, LATERAL h3Split(tp, 3) s GROUP BY tp;

-- The fragments of a split merge into the trajectory
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
)
SELECT merge(array_agg(s.tpoint ORDER BY getTime(s.tpoint))) = tp AS merges_back
FROM trip, LATERAL h3Split(tp, 3) s GROUP BY tp;

-- A geodetic trajectory is split along its great circles, where a planar one
-- follows the straight line in longitude and latitude
SELECT count(*) AS fragments
FROM h3Split(tgeogpoint '[Point(-170 65)@2001-01-01, Point(-100 65)@2001-01-02]', 2);
SELECT count(*) AS fragments
FROM h3Split(tgeompoint
  'SRID=4326;[Point(-170 65)@2001-01-01, Point(-100 65)@2001-01-02]', 2);

-- A cell bent across a face of the icosahedron is not convex, and a geodetic
-- trajectory leaves it through an edge whose two vertices its great circle
-- separates. The trajectory below crosses the bent cell 850aad43fffffff at
-- resolution 5; it is cut at every instant its temporal cell states, and the
-- piece starting at each cut holds the cell of its own position at every
-- sampled timestamp
SELECT count(*) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    startValue(th3index(atTime(p, t), 5))) AS other_cell
FROM (SELECT p, th3index(p, 5) AS c FROM (
  SELECT atTime(tp, span(s, endTimestamp(tp), true, true)) AS p
  FROM (SELECT tp, unnest(timestamps(th3index(tp, 5))) AS s FROM (VALUES
    (tgeogpoint '[Point(96.66541614764914 61.740097256632552)@2001-01-01,
      Point(96.704586592854426 61.600263880361084)@2001-01-03]')) AS v(tp))
    AS cuts
  WHERE s > startTimestamp(tp) AND s < endTimestamp(tp)) AS pieces) AS q,
  generate_series(timestamptz '2001-01-01 00:07', '2001-01-02 23:53',
    interval '17 minutes') AS t
WHERE valueAtTimestamp(p, t) IS NOT NULL;

-------------------------------------------------------------------------------

-- A trip ending on a vertex of its cell that the grid assigns to a neighbour
-- enters that neighbour at its last instant. Under borderInc the cover states
-- the neighbour for that instant; without, the cover ends on the cell held
-- before it, with an exclusive bound, and so does the split
WITH v AS (
  SELECT (dp).path[2] AS k, (dp).geom AS vtx, cell, ctr
  FROM (SELECT h3index '8a2a1072b59ffff' AS cell,
    cellToPoint(h3index '8a2a1072b59ffff') AS ctr,
    ST_DumpPoints(cellToBoundary(h3index '8a2a1072b59ffff')) AS dp) d),
t AS (
  SELECT k, tgeompointSeq(ARRAY[
    tgeompoint(ST_SetSRID(ctr, 4326), timestamptz '2001-01-01'),
    tgeompoint(ST_SetSRID(vtx, 4326), timestamptz '2001-01-02')], 'linear') AS trip
  FROM v WHERE k = 3)
SELECT b, asText(th3index(trip, 10, b)),
  (SELECT COUNT(*) FROM h3Split(trip, 10, b)) AS fragments
FROM t, (VALUES (true), (false)) bb(b);

-------------------------------------------------------------------------------
-- Conversion of a temporal cell into the temporal geometry and geography of its polygon
-------------------------------------------------------------------------------

SELECT asEWKT(th3index '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]'::tgeometry, 6);
SELECT asEWKT(th3index '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]'::tgeography, 6);
SELECT interp(tgeometry(th3index '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]'));
SELECT th3index '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]'::tgeography = cellToBoundary(th3index '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]');
SELECT tgeometry(th3index '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]') = cellToBoundary(th3index '[831c02fffffffff@2001-01-01, 8a2a1072b59ffff@2001-01-02]')::tgeometry;

-------------------------------------------------------------------------------
