-- The six shared DGGS operations lifted over a temporal value, plus the token.
--
-- Each answer is cross-checked against the static form it lifts: the temporal
-- operation applied to a one-instant value must equal the static operation
-- applied to that instant's cell.

-------------------------------------------------------------------------------
-- Resolution, validity and area
-------------------------------------------------------------------------------

SELECT asText(getResolution(ts2cell '[47c3c3@2001-01-01, 47c3c38705f@2001-01-02]'));
SELECT asText(isValidCell(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]'));
SELECT startValue(getResolution(ts2cell '[47c3c3@2001-01-01]'))
  = getResolution(s2cell '47c3c3');
SELECT round(startValue(cellArea(ts2cell '[47c3c3@2001-01-01]'))::numeric, 6)
  = round(cellArea(s2cell '47c3c3')::numeric, 6);

-------------------------------------------------------------------------------
-- Hierarchy
-------------------------------------------------------------------------------

SELECT asText(cellToParent(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]', 5));
SELECT startValue(cellToParent(ts2cell '[47c3c3@2001-01-01]', 5))
  = cellToParent(s2cell '47c3c3', 5);

-- A parent is no finer than any value
/* Errors */
SELECT cellToParent(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]', 30);

-------------------------------------------------------------------------------
-- Centre and boundary
--
-- An S2 cell is a region of the sphere, so the centre is a tgeogpoint and the
-- boundary a tgeography, both in SRID 4326.
-------------------------------------------------------------------------------

SELECT tempSubtype(cellToPoint(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]'));
SELECT tempBasetype(cellToPoint(ts2cell '[47c3c3@2001-01-01]'));
SELECT tempBasetype(cellToBoundary(ts2cell '[47c3c3@2001-01-01]'));
SELECT startValue(cellToPoint(ts2cell '[47c3c3@2001-01-01]'))::geometry
  = cellToPoint(s2cell '47c3c3')::geometry;
SELECT ST_NPoints(startValue(cellToBoundary(ts2cell '[47c3c3@2001-01-01]'))::geometry);
SELECT ST_SRID(startValue(cellToBoundary(ts2cell '[47c3c3@2001-01-01]'))::geometry);

-------------------------------------------------------------------------------
-- The token
-------------------------------------------------------------------------------

SELECT asText(ts2CellToToken(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]'));
SELECT startValue(ts2CellToToken(ts2cell '[47c3c3@2001-01-01]'))
  = s2CellToToken(s2cell '47c3c3');

-------------------------------------------------------------------------------
-- Conversion from a temporal point: ts2cell(tgeogpoint, integer)
--
-- A crossing is dated by the truncation of its exact fraction at constant
-- angular speed, the same microsecond on every build; the cases below state
-- the invariants of the cover and print whole values where they are short.
-------------------------------------------------------------------------------

-- An instant yields the cell holding its position
SELECT ts2cell(tgeogpoint 'Point(4.35 50.85)@2001-01-01', 10);
SELECT startValue(ts2cell(tgeogpoint 'Point(4.35 50.85)@2001-01-01', 10))
  = geoToS2Cell(geography 'Point(4.35 50.85)', 10);

-- A trajectory staying inside one cell holds it over its whole period
SELECT ts2cell(tgeogpoint
  '[Point(4.3500 50.8500)@2001-01-01, Point(4.3501 50.8501)@2001-01-02]', 10);

-- A trajectory that states nothing between its instants holds the cells of
-- those instants, whether discrete or stepwise
SELECT ts2cell(tgeogpoint '{Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02}', 4);
SELECT ts2cell(tgeogpoint
  'Interp=Step;[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02]', 4);

-- A linear trajectory holds every cell it crosses, each entered once, the
-- first holding the position of its start and the last that of its end. The
-- segment below passes from cube face 0 to cube face 1
SELECT numValues(getValues(t)), numInstants(t),
  startValue(t) = geoToS2Cell(geography 'Point(1 1)', 4),
  endValue(t) = geoToS2Cell(geography 'Point(60 -40)', 4)
FROM (SELECT ts2cell(tgeogpoint
  '[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02]', 4) AS t) AS q;

-- At every sampled timestamp the value is the cell holding the position of the
-- trajectory then, over a path from one cube face to the next, a path across
-- the antimeridian, a path beside the pole, a path along the prime meridian,
-- which on cube face 2 is the line v = 0, an edge between cells at every level,
-- so the path meets each next cell at a vertex, and a path along that line over
-- the pole and down the opposite meridian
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

-- A path along the meridian 90, which cube face 2 maps to the line u = 0, an
-- edge between cells at every level: the path crosses that edge within the
-- rounding of its own position, so the cells it holds do not change there,
-- and at level 16 the value at every sampled timestamp is still the cell
-- holding the position of the trajectory then
SELECT count(*) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    geoToS2Cell(valueAtTimestamp(p, t), 16)) AS other_cell
FROM (SELECT p, ts2cell(p, 16) AS c FROM (VALUES
  (tgeogpoint '[Point(90 89.661652198)@2001-01-01, Point(90 88.678114725)@2001-01-03]'))
  AS v(p)) AS q,
  generate_series(timestamptz '2001-01-01 00:17', timestamptz '2001-01-02 23:00',
    interval '37 minutes') AS t
WHERE valueAtTimestamp(p, t) IS NOT NULL;

-- A geodetic trajectory starting on a cell edge and heading across it leaves
-- the cell at once. The trajectory below is cut at every instant its temporal
-- cell states, where it crosses an edge, and the piece starting at each cut
-- holds the cell of its own position at every sampled timestamp
SELECT count(*) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    geoToS2Cell(valueAtTimestamp(p, t), 14)) AS other_cell
FROM (SELECT p, ts2cell(p, 14) AS c FROM (
  SELECT atTime(tp, span(s, endTimestamp(tp), true, true)) AS p
  FROM (SELECT tp, unnest(timestamps(ts2cell(tp, 14))) AS s FROM (VALUES
    (tgeogpoint '[Point(-116.28019762517894 32.286039843357187)@2001-01-01,
      Point(-116.28174970052753 32.311187184043781)@2001-01-03]')) AS v(tp))
    AS cuts
  WHERE s > startTimestamp(tp) AND s < endTimestamp(tp)) AS pieces) AS q,
  generate_series(timestamptz '2001-01-01 00:07', '2001-01-02 23:53',
    interval '17 minutes') AS t
WHERE valueAtTimestamp(p, t) IS NOT NULL;

-- The last cell holds to the end of the trajectory, so the temporal cell spans
-- the period of the trajectory under an inclusive and an exclusive upper bound
SELECT getTime(ts2cell(p, 10)) = getTime(p) FROM (VALUES
  (tgeogpoint '[Point(4.30 50.80)@2001-01-01, Point(4.40 50.90)@2001-01-02]'),
  (tgeogpoint '[Point(4.30 50.80)@2001-01-01, Point(4.40 50.90)@2001-01-02)'))
  AS v(p);
SELECT endValue(ts2cell(tgeogpoint
  '[Point(4.30 50.80)@2001-01-01, Point(4.40 50.90)@2001-01-02)', 10))
  = geoToS2Cell(geography 'Point(4.40 50.90)', 10);

-- A sequence set yields one sequence per sequence
SELECT numSequences(ts2cell(tgeogpoint
  '{[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02],
  [Point(4.30 50.80)@2001-01-03, Point(4.40 50.90)@2001-01-04]}', 4));

-------------------------------------------------------------------------------
-- Conversion from a temporal point: ts2cell(tgeompoint, integer)
-------------------------------------------------------------------------------

-- An instant yields the cell holding its position, as for a geodetic point
SELECT ts2cell(tgeompoint 'SRID=4326;Point(4.35 50.85)@2001-01-01', 10) =
  ts2cell(tgeogpoint 'Point(4.35 50.85)@2001-01-01', 10);

-- A planar segment follows the straight line in longitude and latitude, and a
-- planar cell is its outline joined by straight lines in longitude and
-- latitude. The outline of cube face 2 at level 0 has its four corners on the
-- latitude 35.26, so the cell is the region north of that parallel and the
-- parallel 44.5 stays in it: one cell from the first instant to the closing
-- one, as the great circle between the same positions stays in face 2
SELECT numInstants(t), numValues(getValues(t)), startValue(t) = endValue(t),
  numValues(getValues(ts2cell(tgeogpoint
    '[Point(-15 44.5)@2001-01-01, Point(15 44.5)@2001-01-02]', 0)))
FROM (SELECT ts2cell(tgeompoint
  'SRID=4326;[Point(-15 44.5)@2001-01-01, Point(15 44.5)@2001-01-02]', 0) AS t)
  AS q;

-- At every sampled timestamp the value is the planar cell holding the position
-- of the planar trajectory then, the cell of that instant, over a diagonal
-- from one cube face to the next, a parallel at high latitude, the parallel
-- 44.5 in face 2, a path near the antimeridian and one along a meridian. The
-- samples lie between the minutes. A planar cell departs from the cell of S2,
-- whose edges are great circles, so the planar cover differs from the
-- geodetic one. The covers are materialized so that each is computed once
-- and not at every sample
WITH q AS MATERIALIZED (
  SELECT p, z, ts2cell(p, z) AS c, ts2cell(p::tgeogpoint, z) AS g FROM (VALUES
  (tgeompoint 'SRID=4326;[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02]', 6),
  (tgeompoint 'SRID=4326;[Point(-170 75)@2001-01-01, Point(170 78)@2001-01-02]', 5),
  (tgeompoint 'SRID=4326;[Point(-15 44.5)@2001-01-01, Point(15 44.5)@2001-01-02]', 7),
  (tgeompoint 'SRID=4326;[Point(179 10)@2001-01-01, Point(175 -30)@2001-01-02]', 8),
  (tgeompoint 'SRID=4326;[Point(4.35 10)@2001-01-01, Point(4.35 50)@2001-01-02]', 9))
  AS v(p, z))
SELECT count(*) AS instants,
  count(*) FILTER (WHERE valueAtTimestamp(c, t) <>
    startValue(ts2cell(atTime(p, t), z))) AS other_cell,
  count(DISTINCT p::text) FILTER (WHERE c <> g) AS other_than_geodetic
FROM q,
  generate_series(timestamptz '2001-01-01 00:00:30',
    timestamptz '2001-01-01 23:59:30', interval '1 minute') AS t;

-- A sequence set yields sequences spanning its period, a crossing whose
-- instant the cell left holds starting a sequence of its own
SELECT numSequences(t), getTime(t) = getTime(p)
FROM (SELECT p, ts2cell(p, 4) AS t FROM (VALUES (tgeompoint
  'SRID=4326;{[Point(1 1)@2001-01-01, Point(60 -40)@2001-01-02],
  [Point(4.30 50.80)@2001-01-03, Point(4.40 50.90)@2001-01-04)}')) AS v(p))
  AS q;

-- A level outside 0 to 30, and a planar reference system other than lon/lat
/* Errors */
SELECT ts2cell(tgeogpoint 'Point(4.35 50.85)@2001-01-01', 31);
SELECT ts2cell(tgeogpoint 'Point(4.35 50.85)@2001-01-01', -1);
SELECT ts2cell(tgeompoint 'SRID=4326;Point(4.35 50.85)@2001-01-01', 31);
SELECT ts2cell(tgeompoint 'SRID=3857;Point(4.35 50.85)@2001-01-01', 10);
SELECT ts2cell(tgeompoint
  'SRID=3857;[Point(4.35 50.85)@2001-01-01, Point(4.36 50.86)@2001-01-02]', 10);

-------------------------------------------------------------------------------
-- eEqual / ?= -- cell set vs ts2cell prefilter
-------------------------------------------------------------------------------

-- A trip read against the cover of a region it crosses, and of one it never
-- reaches, in both argument orders
WITH t(trip) AS (VALUES (ts2cell(tgeogpoint
  '[Point(4.35 50.85)@2001-01-01, Point(4.40 50.90)@2001-01-02]', 12)))
SELECT geoToS2Set(geography 'SRID=4326;POLYGON((4.30 50.80, 4.45 50.80,
    4.45 50.95, 4.30 50.95, 4.30 50.80))', 12) ?= trip,
  trip ?= geoToS2Set(geography 'SRID=4326;POLYGON((4.30 50.80,
    4.45 50.80, 4.45 50.95, 4.30 50.95, 4.30 50.80))', 12),
  eEqual(geoToS2Set(geography 'SRID=4326;POLYGON((10.0 50.0, 10.5 50.0,
    10.5 50.5, 10.0 50.5, 10.0 50.0))', 12), trip),
  eEqual(trip, geoToS2Set(geography 'SRID=4326;POLYGON((10.0 50.0,
    10.5 50.0, 10.5 50.5, 10.0 50.5, 10.0 50.0))', 12))
FROM t;

-- The prefilter answers from the instants of every subtype, and stops at the
-- first instant the set contains. Each subtype is asked for a hit and a miss,
-- and the sequence forms are asked where the hit sits, so a walk that stopped
-- at the wrong place or skipped a composing sequence is refused.

-- Temporal instant
SELECT s2cellset '{47c3c3, 54b5c9}' ?= ts2cell '47c3c3@2001-01-01';
SELECT s2cellset '{47c3c3, 54b5c9}' ?= ts2cell '47c3c4@2001-01-01';

-- Discrete sequence: the hit at the first instant, at the last, and absent
SELECT s2cellset '{47c3c3, 54b5c9}' ?=
  ts2cell '{47c3c3@2001-01-01, 47c3c4@2001-01-02}';
SELECT s2cellset '{47c3c3, 54b5c9}' ?=
  ts2cell '{47c3c4@2001-01-01, 54b5c9@2001-01-02}';
SELECT s2cellset '{47c3c3}' ?=
  ts2cell '{47c3c4@2001-01-01, 54b5c9@2001-01-02}';

-- Step sequence
SELECT s2cellset '{47c3c3, 54b5c9}' ?=
  ts2cell '[47c3c4@2001-01-01, 54b5c9@2001-01-02]';
SELECT s2cellset '{47c3c3}' ?=
  ts2cell '[47c3c4@2001-01-01, 54b5c9@2001-01-02]';

-- Sequence set: the hit in the first composing sequence, in the last, absent
SELECT s2cellset '{47c3c3, 54b5c9}' ?=
  ts2cell '{[47c3c3@2001-01-01], [47c3c4@2001-01-02]}';
SELECT s2cellset '{47c3c3, 54b5c9}' ?=
  ts2cell '{[47c3c4@2001-01-01], [54b5c9@2001-01-02]}';
SELECT s2cellset '{47c3c3}' ?=
  ts2cell '{[47c3c4@2001-01-01], [54b5c9@2001-01-02]}';


-- Always equal to a cell of the set: an instant, a discrete sequence, a step
-- sequence and a sequence set, held whole by the set and leaving it, and the
-- commuted form
SELECT s2cellset '{47c3c3, 54b5c9}' %= ts2cell '47c3c3@2001-01-01';
SELECT s2cellset '{47c3c3, 54b5c9}' %= ts2cell '47c3c4@2001-01-01';
SELECT s2cellset '{47c3c3, 54b5c9}' %=
  ts2cell '{47c3c3@2001-01-01, 54b5c9@2001-01-02}';
SELECT s2cellset '{47c3c3, 54b5c9}' %=
  ts2cell '{47c3c3@2001-01-01, 47c3c4@2001-01-02}';
SELECT s2cellset '{47c3c3, 54b5c9}' %=
  ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]';
SELECT s2cellset '{47c3c3, 54b5c9}' %=
  ts2cell '[47c3c4@2001-01-01, 54b5c9@2001-01-02]';
SELECT s2cellset '{47c3c3, 54b5c9}' %=
  ts2cell '{[47c3c3@2001-01-01], [54b5c9@2001-01-02]}';
SELECT s2cellset '{47c3c3, 54b5c9}' %=
  ts2cell '{[47c3c4@2001-01-01], [54b5c9@2001-01-02]}';
SELECT ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]' %= s2cellset '{47c3c3, 54b5c9}';
SELECT ts2cell '[47c3c4@2001-01-01, 54b5c9@2001-01-02]' %= s2cellset '{47c3c3, 54b5c9}';

-------------------------------------------------------------------------------

-- The cover of a trajectory cut at half-open periods merges into the cover of
-- the whole trajectory, here for a trajectory ending on a cell boundary: the
-- cell reached at the last instant is stated there, as the space split states
-- the tile of the last corner under its default borderInc. At its middle
-- instant the trajectory passes the corner (-90 0) between two cells it
-- touches there alone, and the cell holding the corner holds that instant
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
), periods(period) AS (VALUES
  (tstzspan '[2001-01-01, 2001-01-02)'),
  (tstzspan '[2001-01-02, 2001-01-02 12:00:00)'),
  (tstzspan '[2001-01-02 12:00:00, 2001-01-03]'))
SELECT merge(array_agg(ts2cell(atTime(tp, period), 3) ORDER BY period))
  = ts2cell(tp, 3) AS periods_as_whole
FROM trip, periods GROUP BY tp;
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
)
SELECT count(*) FILTER (WHERE duration((u).time) = interval '0') AS cells_of_an_instant,
  count(*) FILTER (WHERE duration((u).time) > interval '0') AS cells_holding_time
FROM trip, unnest(ts2cell(tp, 3)) u;

-- A trajectory over the pole runs along the edge of a cell, where the closed
-- form of a crossing reads the position of the trajectory itself: every cell
-- of the cover is the cell the trajectory holds just after it is entered
WITH trip(tp) AS (
  SELECT tgeogpoint '[Point(0 89.996498882)@2020-01-01, Point(-180 89.990887383)@2020-01-01 01:00:00]'
)
SELECT count(*) AS cells,
  count(*) FILTER (WHERE (u).value = geoToS2Cell(valueAtTimestamp(tp,
    lower(span((u).time)) + interval '1 microsecond'), 16)) AS cells_the_trip_holds
FROM trip, unnest(ts2cell(tp, 16)) u;

-------------------------------------------------------------------------------
-- Split by the cells of the grid: s2Split(tgeompoint|tgeogpoint, integer)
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
    (SELECT u.time FROM unnest(ts2cell(tp, 3)) u WHERE u.value = s.cell))
  AS fragments_stating_another_period
FROM trip, LATERAL s2Split(tp, 3) s;

-- Every cell of the split is a cell of the cover
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
)
SELECT set(array_agg(s.cell)) = getValues(ts2cell(tp, 3)) AS same_cells
FROM trip, LATERAL s2Split(tp, 3) s GROUP BY tp;

-- The fragments of a split merge into the trajectory
WITH trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-45 10)@2001-01-03]'
)
SELECT merge(array_agg(s.tpoint ORDER BY getTime(s.tpoint))) = tp AS merges_back
FROM trip, LATERAL s2Split(tp, 3) s GROUP BY tp;

-- An S2 cell is bounded by arcs of great circles, the path a geodetic
-- trajectory follows, where a planar one follows the straight line in
-- longitude and latitude
SELECT count(*) AS fragments
FROM s2Split(tgeogpoint '[Point(-170 65)@2001-01-01, Point(-100 65)@2001-01-02]', 2);
SELECT count(*) AS fragments
FROM s2Split(tgeompoint
  'SRID=4326;[Point(-170 65)@2001-01-01, Point(-100 65)@2001-01-02]', 2);

-------------------------------------------------------------------------------

-- A trip ending on the corner of four level-3 cells, the face-4 centre
-- (-90 0), enters at its last instant the cell the grid assigns that corner
-- to. Under borderInc the cover states that cell for the instant; without, the
-- cover ends on the cell held before it, with an exclusive bound, and so does
-- the split. A trip ending inside a cell answers alike
SELECT b, asText(ts2cell(tgeogpoint
  'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-90 0)@2001-01-02]', 3, b))
FROM (VALUES (true), (false)) t(b);
SELECT b, COUNT(*) FROM (VALUES (true), (false)) t(b), s2Split(tgeogpoint
  'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-90 0)@2001-01-02]', 3, b)
GROUP BY b ORDER BY b DESC;
SELECT b, asText(ts2cell(tgeogpoint
  'SRID=4326;[Point(-135 -10)@2001-01-01, Point(-91 -0.5)@2001-01-02]', 3, b))
FROM (VALUES (true), (false)) t(b);

-------------------------------------------------------------------------------

-- The grid distance is the number of steps between edge neighbours: every
-- pair of cells at level 2, on one face, on adjacent faces and on opposite
-- ones, against a breadth-first search over s2EdgeNeighbors
WITH RECURSIVE cells(c) AS (
  SELECT unnest(cellToChildren(f, 2))
  FROM unnest(ARRAY[s2cell '1', s2cell '3', s2cell '5', s2cell '7',
    s2cell '9', s2cell 'b']) f
),
steps(o, c, k) AS (
  SELECT c, c, 0 FROM cells
  UNION
  SELECT s.o, n, s.k + 1
  FROM steps s, LATERAL unnest(s2EdgeNeighbors(s.c)) n
  WHERE s.k < 11
),
pairs(o, d, k) AS (
  SELECT o, c, min(k) FROM steps GROUP BY o, c
)
SELECT count(*) AS pairs, max(k) AS max_distance,
  count(*) FILTER (WHERE startValue(tGridDistance(
    ts2cell(o, timestamptz '2001-01-01'),
    ts2cell(d, timestamptz '2001-01-01'))) <> k) AS mismatches
FROM pairs;

-- The cells of level 30 at the centres of two opposite faces are a path
-- around the cube apart, two half faces and a face of 2^30 cells a side
SELECT asText(tGridDistance(
  ts2cell(geoToS2Cell(geography 'Point(0 0)', 30), timestamptz '2001-01-01'),
  ts2cell(geoToS2Cell(geography 'Point(180 0)', 30),
    timestamptz '2001-01-01')));

-- The distance is taken over the time the two values share
SELECT asText(tGridDistance(
  ts2cell(s2cell '47c3c', tstzspan '[2001-01-01, 2001-01-03]'),
  ts2cell(s2cell '47c34', tstzspan '[2001-01-02, 2001-01-04]')));

-- The `<->` operator is the function, and the distance is symmetric
SELECT ts2cell(s2cell '47c3c', timestamptz '2001-01-01') <->
    ts2cell(s2cell '47c34', timestamptz '2001-01-01') =
  tGridDistance(ts2cell(s2cell '47c34', timestamptz '2001-01-01'),
    ts2cell(s2cell '47c3c', timestamptz '2001-01-01'));

-- Two cells of different levels have no grid distance
/* Errors */
SELECT tGridDistance(ts2cell(s2cell '47c3c', timestamptz '2001-01-01'),
  ts2cell(s2cell '47c3', timestamptz '2001-01-01'));

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The conversions between geometry and geography
-------------------------------------------------------------------------------

SELECT asEWKT(ts2cell '47c3c3@2001-01-01'::tgeompoint, 6);
SELECT asEWKT(ts2cell '47c3c3@2001-01-01'::tgeogpoint, 6);

-------------------------------------------------------------------------------
-- Conversion of a temporal cell into the temporal geometry and geography of its polygon
-------------------------------------------------------------------------------

SELECT asEWKT(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]'::tgeometry, 6);
SELECT asEWKT(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]'::tgeography, 6);
SELECT interp(tgeometry(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]'));
SELECT ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]'::tgeography = cellToBoundary(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]');
SELECT tgeometry(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]') = cellToBoundary(ts2cell '[47c3c3@2001-01-01, 54b5c9@2001-01-02]')::tgeometry;

-------------------------------------------------------------------------------
