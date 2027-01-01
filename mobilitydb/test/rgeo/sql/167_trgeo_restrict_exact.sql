-------------------------------------------------------------------------------
-- Exact body-extent restriction of a temporal rigid geometry by a geometry
-- and a spatiotemporal box.
--
-- The reference body is the unit square Polygon((0 0,1 0,1 1,0 1,0 0)); under
-- pose Point(x y) with rotation 0 it occupies [x, x+1] x [y, y+1]. The body
-- centroid lies at (x+0.5, y+0.5). The cases below are chosen so the exact
-- body-overlap answer DIFFERS from a centre-point answer.
-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Case 1: body overlaps the target while its centroid is OUTSIDE it.
-- The body slides from [0,1]x[0,1] to [4,5]x[0,1] over 4 days; the target
-- band is x in [1,3]. The body overlaps when x+1 >= 1 and x <= 3, i.e.
-- x in [0,3], i.e. t in [0, 0.75] -> 2001-01-01 .. 2001-01-04. The centroid
-- (x+0.5) is in [1,3] only for x in [0.5,2.5] -> 2001-01-01 12:00 ..
-- 2001-01-03 12:00, a strictly smaller interval.
-------------------------------------------------------------------------------

SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  geometry 'Polygon((1 -1,3 -1,3 1,1 1,1 -1))'));

SELECT getTime(minusGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  geometry 'Polygon((1 -1,3 -1,3 1,1 1,1 -1))'));

-------------------------------------------------------------------------------
-- Case 2: target is fully engulfed by the moving body for part of the trip
-- (no body edge endpoint is inside the target; the small target's vertices
-- are inside the body). A centre-point evaluation only sees the brief instant
-- the centroid coincides; the exact body-overlap covers a wider interval.
-- Body [x,x+1]x[0,1]; small target square [2.4,2.6]x[0.4,0.6]. Overlap when
-- x+1 >= 2.4 and x <= 2.6, i.e. x in [1.4, 2.6], t in [0.35, 0.65].
-------------------------------------------------------------------------------

SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  geometry 'Polygon((2.4 0.4,2.6 0.4,2.6 0.6,2.4 0.6,2.4 0.4))'));

-------------------------------------------------------------------------------
-- Case 3: TINSTANT whose body overlaps the target but whose centroid does not.
-- Body at Point(2 0) occupies [2,3]x[0,1]; the target touches it only on
-- x in [2.9,3.5]. The centroid (2.5,0.5) is outside the target.
-------------------------------------------------------------------------------

SELECT asText(atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(2 0), 0.0)@2001-01-01',
  geometry 'Polygon((2.9 0,3.5 0,3.5 1,2.9 1,2.9 0))'));

-------------------------------------------------------------------------------
-- Oracle validation (TEST-ONLY): a densified ground truth. At 200 sample
-- timestamps spanning the trip, the body-overlap predicate
--   ST_Intersects(valueAtTimestamp(trip, t), target)
-- must agree with membership of t in getTime(atGeometry(trip, target)).
-- The query returns the count of DISAGREEMENTS, which must be 0.
-- Samples are taken at sub-interval interiors to avoid boundary ambiguity.
-------------------------------------------------------------------------------

WITH trip AS (
  SELECT trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]' AS t
),
tgt AS (SELECT geometry 'Polygon((1 -1,3 -1,3 1,1 1,1 -1))' AS g),
res AS (SELECT getTime(atGeometry((SELECT t FROM trip), (SELECT g FROM tgt))) AS ss),
samples AS (
  SELECT timestamptz '2001-01-01' +
    ((i + 0.5) / 200.0) * (timestamptz '2001-01-05' - timestamptz '2001-01-01') AS ts
  FROM generate_series(0, 199) AS i
)
SELECT count(*) AS disagreements
FROM samples s
WHERE ST_Intersects(
        valueAtTimestamp((SELECT t FROM trip), s.ts),
        (SELECT g FROM tgt))
      <> ((SELECT ss FROM res) @> s.ts);

-- Same oracle for the engulfed-target case of Case 2.
WITH trip AS (
  SELECT trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]' AS t
),
tgt AS (SELECT geometry 'Polygon((2.4 0.4,2.6 0.4,2.6 0.6,2.4 0.6,2.4 0.4))' AS g),
res AS (SELECT getTime(atGeometry((SELECT t FROM trip), (SELECT g FROM tgt))) AS ss),
samples AS (
  SELECT timestamptz '2001-01-01' +
    ((i + 0.5) / 200.0) * (timestamptz '2001-01-05' - timestamptz '2001-01-01') AS ts
  FROM generate_series(0, 199) AS i
)
SELECT count(*) AS disagreements
FROM samples s
WHERE ST_Intersects(
        valueAtTimestamp((SELECT t FROM trip), s.ts),
        (SELECT g FROM tgt))
      <> ((SELECT ss FROM res) @> s.ts);

-------------------------------------------------------------------------------
-- Step interpolation: each instant holds a constant pose over its interval,
-- so the restriction is exact (no rotation within a step). The body holds
-- [2,3]x[0,1] over [01-02,01-03) which overlaps the x in [1,3] band; the
-- final held pose [5,6]x[0,1] does not.
-------------------------------------------------------------------------------

SELECT getTime(atGeometry(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(2 0), 0.0)@2001-01-02, Pose(Point(5 0), 0.0)@2001-01-03]',
  geometry 'Polygon((1 -1,3 -1,3 1,1 1,1 -1))'));

-------------------------------------------------------------------------------
-- Restriction by a spatiotemporal box (exact for the spatial footprint).
-------------------------------------------------------------------------------

-- Spatial box x in [1,3] -> same exact answer as the Case 1 geometry band.
SELECT getTime(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  stbox 'STBOX X((1, -1), (3, 1))'));

SELECT getTime(minusStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  stbox 'STBOX X((1, -1), (3, 1))'));

-- Spatiotemporal box: spatial x in [1,3] intersected with time [01-02, 01-04].
SELECT getTime(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  stbox 'STBOX XT(((1, -1), (3, 1)), [2001-01-02, 2001-01-04])'));

-- Oracle validation for the spatial box (TEST-ONLY): agreement with the
-- ST_Intersects ground truth against the box footprint polygon.
WITH trip AS (
  SELECT trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]' AS t
),
box AS (SELECT stbox 'STBOX X((1, -1), (3, 1))' AS b),
res AS (SELECT getTime(atStbox((SELECT t FROM trip), (SELECT b FROM box))) AS ss),
samples AS (
  SELECT timestamptz '2001-01-01' +
    ((i + 0.5) / 200.0) * (timestamptz '2001-01-05' - timestamptz '2001-01-01') AS ts
  FROM generate_series(0, 199) AS i
)
SELECT count(*) AS disagreements
FROM samples s
WHERE ST_Intersects(
        valueAtTimestamp((SELECT t FROM trip), s.ts),
        (SELECT b::geometry FROM box))
      <> ((SELECT ss FROM res) @> s.ts);

-------------------------------------------------------------------------------
-- Honest NOT_IMPLEMENTED: a segment with rotation cannot be restricted
-- exactly, so it raises an error instead of silently reducing to the centre.
-------------------------------------------------------------------------------

SELECT asText(atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 1.5)@2001-01-05]',
  geometry 'Polygon((1 -1,3 -1,3 1,1 1,1 -1))'), 6);

SELECT asText(minusGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 1.5)@2001-01-05]',
  geometry 'Polygon((1 -1,3 -1,3 1,1 1,1 -1))'), 6);

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 1.5)@2001-01-05]',
  stbox 'STBOX X((1, -1), (3, 1))'), 6);

-------------------------------------------------------------------------------
-- A region with a hole: the body is out of the region while it is inside the
-- hole without touching its border.
-------------------------------------------------------------------------------

-- The body reaches the region below the hole at each time
SELECT atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1,2 1,2 -1))');

SELECT minusGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1,2 1,2 -1))');

-- A body of side 0.5 is in the hole for x between 2 and 3.5
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0,0.5 0,0.5 0.5,0 0.5,0 0));[Pose(Point(0 0.25),0)@2001-01-01, Pose(Point(8 0.25),0)@2001-01-09]',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1,2 1,2 -1))'));
SELECT getTime(minusGeometry(
  trgeometry 'Polygon((0 0,0.5 0,0.5 0.5,0 0.5,0 0));[Pose(Point(0 0.25),0)@2001-01-01, Pose(Point(8 0.25),0)@2001-01-09]',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1,2 1,2 -1))'));
-- A bar longer than the side of the hole that turns about its centre by a
-- quarter turn, from one diagonal to the other
SELECT getTime(atGeometry(
  trgeometry 'Polygon((-1.2 -0.1,1.2 -0.1,1.2 0.1,-1.2 0.1,-1.2 -0.1));[Pose(Point(3 0),0.7853981633974483)@2001-01-01, Pose(Point(3 0),2.356194490192345)@2001-01-02]',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1,2 1,2 -1))'));
-- A body with a hole of its own, which holds a point
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(-8 0),0)@2001-01-09]',
  geometry 'Point(2 2)'));
-- The members of a collection
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-11]',
  geometry 'GeometryCollection(Point(3 0.5),Linestring(5 -1,5 2),Polygon((7 0,8 0,8 1,7 1,7 0)),Point empty)'));
SELECT eIntersects(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-11]',
  geometry 'GeometryCollection(Point(3 5),Linestring(5 -1,5 2))');
SELECT aIntersects(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2 0),0)@2001-01-03]',
  geometry 'GeometryCollection(Point(0.5 0.5),Polygon((1 0,8 0,8 1,1 1,1 0)))');
SELECT aIntersects(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(2 0),0)@2001-01-03]',
  geometry 'GeometryCollection(Point(0.5 0.5),Polygon((2 0,8 0,8 1,2 1,2 0)))');
-- A collection is read whole, as a multi-geometry is: the body leaves one line
-- a nanosecond before it reaches the next, and two polygons overlap
SELECT aIntersects(body, geometry 'GeometryCollection(Linestring(0.5 0.25,0.5 0.75),Linestring(1.500000001 0.25,1.500000001 0.75))'),
  aIntersects(body, geometry 'MultiLinestring((0.5 0.25,0.5 0.75),(1.500000001 0.25,1.500000001 0.75))'),
  eDisjoint(body, geometry 'GeometryCollection(Linestring(0.5 0.25,0.5 0.75),Linestring(1.500000001 0.25,1.500000001 0.75))'),
  aIntersects(body, geometry 'GeometryCollection(Point(5 5),GeometryCollection(Polygon((-3 -3,4 -3,4 4,-3 4,-3 -3)),Point empty),Polygon((-2 -2,5 -2,5 5,-2 5,-2 -2)))')
FROM (SELECT trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01 00:00:00, Pose(Point(1 0),0)@2001-01-01 00:00:01]') t(body);
SELECT tIntersects(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01 00:00:00, Pose(Point(1 0),0)@2001-01-01 00:00:01]',
  geometry 'GeometryCollection(Linestring(0.5 0.25,0.5 0.75),Linestring(1.500000001 0.25,1.500000001 0.75))');

-------------------------------------------------------------------------------
-- A contact beside an instant of the value, dated to its nearest microsecond
-------------------------------------------------------------------------------

SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 -1,2 -1,2 0,0 0,0 -1));[Pose(Point(-2 1),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-01 00:09:21.419329, Pose(Point(-1 2),0)@2001-01-01 00:09:21.505728]',
  geometry 'Polygon((1 0,3 0,3 1,1 1,1 0))'));
SELECT getTime(atGeometry(
  trgeometry 'Polygon((-2 -1,-1 -2,2 -1,2 0,-1 0,-2 0,-2 -1));[Pose(Point(2 -2),0)@2001-01-01, Pose(Point(-1 2),0)@2001-01-01 00:00:00.086399, Pose(Point(2 0),0)@2001-01-01 00:00:01.086399]',
  geometry 'Polygon((0 1,1 0,4 1,4 2,1 2,0 2,0 1))'));

-------------------------------------------------------------------------------
-- A corner of a body that moves and turns stays on a line to the second order,
-- where the step holds a whole turn, and to the third
-------------------------------------------------------------------------------

SELECT getTime(atGeometry(
  trgeometry 'Polygon((-3 -6,3 -6,3 3,-3 3,-3 -6));[Pose(Point(1 2),-2)@2001-01-01, Pose(Point(-1 2),2)@2001-01-02]',
  geometry 'Polygon((-1 -2,0 -1,1 -2,1 -1,2 1,-1 2,-2 1,-1 -2))'));
SELECT getTime(atGeometry(
  trgeometry 'Polygon((-2 0,1 -1,2 0,1 2,-1 2,-2 0),(-0.4 -0.4,0 -0.4,0 0.4,-0.4 0.4,-0.4 -0.4));[Pose(Point(1 2),-1)@2001-01-01, Pose(Point(1 -2),1)@2001-01-02]',
  geometry 'Polygon((-5 0,10 -10,10 5,5 5,0 10,-5 5,-10 5,-5 0),(-2 0,4 0,4 2,-2 2,-2 0))'));

-- A region with curves, which a value in linear interpolation does not read
SELECT atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(8 0),0)@2001-01-09]',
  geometry 'Curvepolygon(Circularstring(0 0,3 3,6 0,3 -3,0 0))');
SELECT minusGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(8 0),0)@2001-01-09]',
  geometry 'GeometryCollection(Point(3 0.5),Circularstring(5 0,6 1,7 0))');

-------------------------------------------------------------------------------
-- A successful restriction returns a well-formed temporal rigid geometry that
-- still carries its reference geometry (asText round-trips the body).
-------------------------------------------------------------------------------

SELECT asText(atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  geometry 'Polygon((1 -1,3 -1,3 1,1 1,1 -1))'));

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(4 0), 0.0)@2001-01-05]',
  stbox 'STBOX X((1, -1), (3, 1))'));

-------------------------------------------------------------------------------
-- A box asked for without its upper border is half-open, so a body standing
-- entirely at or beyond that border meets the closed box and no point of the
-- half-open one. This is what lets the tiles either side of a grid line claim
-- a body lying on that line once rather than twice. The body below occupies
-- [0,1] x [0,1], so it touches each of the three boxes along a border only.
-------------------------------------------------------------------------------

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01}',
  stbox 'STBOX X((-2, 0), (0, 2))', false));

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01}',
  stbox 'STBOX X((0, -2), (2, 0))', false));

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01}',
  stbox 'STBOX X((-2, -2), (0, 0))', false));

-- Asked for WITH the upper border the same three boxes hold the body, which is
-- what separates the border being honoured from the box being smaller.

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01}',
  stbox 'STBOX X((-2, 0), (0, 2))', true));

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01}',
  stbox 'STBOX X((0, -2), (2, 0))', true));

-- A box the body genuinely enters answers the same either way.

SELECT asText(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01}',
  stbox 'STBOX X((0, 0), (2, 2))', false));

SELECT asText(minusStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01}',
  stbox 'STBOX X((-2, 0), (0, 2))', false));

-------------------------------------------------------------------------------
-- A body that turns carries its vertices along arcs, which the swept-edge
-- clip of a translating segment does not solve, so a rotating segment is read
-- in pieces short enough to hold one answer each. The rod below reaches
-- x in [-3.007, 3.007] as it turns, so it meets a target within that reach
-- and never meets one outside it.
-------------------------------------------------------------------------------

SELECT asText(atGeometry(
  trgeometry 'Polygon((-3 -0.2,3 -0.2,3 0.2,-3 0.2,-3 -0.2));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),1.5707963)@2001-01-02]',
  geometry 'Polygon((-0.4 2,0.4 2,0.4 2.6,-0.4 2.6,-0.4 2))')) IS NOT NULL;

SELECT atGeometry(
  trgeometry 'Polygon((-3 -0.2,3 -0.2,3 0.2,-3 0.2,-3 -0.2));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),1.5707963)@2001-01-02]',
  geometry 'Polygon((-0.5 4,0.5 4,0.5 5,-0.5 5,-0.5 4))') IS NULL;

SELECT asText(atGeometry(
  trgeometry 'Polygon((-3 -0.2,3 -0.2,3 0.2,-3 0.2,-3 -0.2));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 6),1.5707963)@2001-01-02]',
  geometry 'Polygon((-0.5 4,0.5 4,0.5 5,-0.5 5,-0.5 4))')) IS NOT NULL;

-------------------------------------------------------------------------------
-- A body with holes in linear motion reads its holes: the small square lies in
-- the hole until 02:24 and leaves the body at 06:00
SELECT getTime(atGeometry(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((2 2,2.5 2,2.5 2.5,2 2.5,2 2))'));
SELECT getTime(minusGeometry(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((2 2,2.5 2,2.5 2.5,2 2.5,2 2))'));
SELECT getTime(atStbox(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', stbox 'STBOX X((2,2),(2.5,2.5))'));
SELECT getTime(minusStbox(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', stbox 'STBOX X((2,2),(2.5,2.5))'));
-- a point the hole holds at the start, met by the body from 02:24 to 04:48
SELECT getTime(atGeometry(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(2 2)'));
-- a body whose corner touches the corner of a square at noon alone
SELECT getTime(atGeometry(trgeometry 'Polygon((0 0,4 0,4 6,0 6,0 0),(1 1,3 1,3 5,1 5,1 1));[Pose(Point(-2 2),0)@2001-01-01, Pose(Point(6 4),0)@2001-01-02]', geometry 'Polygon((6 2,7 2,7 3,6 3,6 2))'));
-- in step interpolation it holds each placement, holes included, which answers
SELECT getTime(atGeometry(trgeometry 'Interp=Step;Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((2 2,2.5 2,2.5 2.5,2 2.5,2 2))'));
-- A body in step interpolation holds each placement, which meets a region with
-- holes as the static geometries do: outside the hole at the first and the
-- last pose, inside it at the second
SELECT getTime(atGeometry(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(2.5 0), 0.0)@2001-01-03, Pose(Point(5 0), 0.0)@2001-01-05]',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1.5,2 1.5,2 -1))'));
SELECT getTime(minusGeometry(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(2.5 0), 0.0)@2001-01-03, Pose(Point(5 0), 0.0)@2001-01-05]',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1.5,2 1.5,2 -1))'));
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0), 0.0)@2001-01-01, Pose(Point(2.5 0), 0.0)@2001-01-03}',
  geometry 'Polygon((0 -2,6 -2,6 2,0 2,0 -2),(2 -1,4 -1,4 1.5,2 1.5,2 -1))'));

-------------------------------------------------------------------------------
-- A body in linear motion meets a box where its distance to it is zero: a
-- box flat in x, met from the first instant to a quarter of the day, and a
-- box the body touches on its border at the first instant alone
SELECT getTime(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(3 0), 0.0)@2001-01-01, Pose(Point(7 2), 0.0)@2001-01-02]',
  stbox 'STBOX X((4,0),(4,3))'));
SELECT getTime(atStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(4 1), 0.0)@2001-01-01, Pose(Point(2 -3), 0.0)@2001-01-02]',
  stbox 'STBOX X((5,1),(8,2))'));
SELECT getTime(minusStbox(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(4 1), 0.0)@2001-01-01, Pose(Point(2 -3), 0.0)@2001-01-02]',
  stbox 'STBOX X((5,1),(8,2))'));

-------------------------------------------------------------------------------
-- A box is read on the dimensions it shares with the value: a value with Z in
-- step interpolation against a box without Z on the plane, and against a box
-- with Z in three dimensions, its square at z = 2 above the box; the value
-- with Z translating against a flat box without Z as its projection to the
-- ground; and against a box with Z in linear interpolation, refused
SELECT getTime(atStbox(
  trgeometry 'Interp=Step;Polygon Z((0 0 0,1 0 0,1 1 0,0 1 0,0 0 0));[Pose(Point Z(0 0 2), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(5 0 2), 1, 0, 0, 0)@2001-01-02]',
  stbox 'STBOX X((0,0),(2,2))'));
SELECT getTime(atStbox(
  trgeometry 'Interp=Step;Polygon Z((0 0 0,1 0 0,1 1 0,0 1 0,0 0 0));[Pose(Point Z(0 0 2), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(5 0 2), 1, 0, 0, 0)@2001-01-02]',
  stbox 'STBOX Z((0,0,0),(2,2,1))'));
SELECT getTime(atStbox(
  trgeometry 'Polygon Z((0 0 0,1 0 0,1 1 0,0 1 0,0 0 0));[Pose(Point Z(3 0 1), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(7 2 1), 1, 0, 0, 0)@2001-01-02]',
  stbox 'STBOX X((4,0),(4,3))'));
SELECT getTime(atStbox(
  trgeometry 'Polygon Z((0 0 0,1 0 0,1 1 0,0 1 0,0 0 0));[Pose(Point Z(3 0 1), 1, 0, 0, 0)@2001-01-01, Pose(Point Z(7 2 1), 1, 0, 0, 0)@2001-01-02]',
  stbox 'STBOX Z((4,0,0),(4,3,2))'));

-- A closed body with Z that translates in linear interpolation, read against
-- a box without Z by its footprint on the ground: a cube crossing a small box,
-- and a body sliding along the upper edge of a box
SELECT getTime(atStbox(
  trgeometry 'PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(-3 0 7),1,0,0,0)@2001-01-01, Pose(Point(3 0 7),1,0,0,0)@2001-01-02]',
  stbox 'STBOX X((-0.5,-0.5),(0.5,0.5))'));
SELECT getTime(atStbox(
  trgeometry 'PolyhedralSurface Z(((0 -2 -2,0 -1 -2,1 -1 -2,1 -2 -2,0 -2 -2)),((0 -2 0,1 -2 0,1 -1 0,0 -1 0,0 -2 0)),((0 -2 -2,1 -2 -2,1 -2 0,0 -2 0,0 -2 -2)),((0 -1 -2,0 -1 0,1 -1 0,1 -1 -2,0 -1 -2)),((0 -2 -2,0 -2 0,0 -1 0,0 -1 -2,0 -2 -2)),((1 -2 -2,1 -1 -2,1 -1 0,1 -2 0,1 -2 -2)));[Pose(Point(-6 6 3),1,0,0,0)@2001-01-01, Pose(Point(5 6 -2),1,0,0,0)@2001-01-02]',
  stbox 'STBOX X((-3,1),(-2,4))'));

-- A body with Z held at each pose meets a geometry with Z in three
-- dimensions, a closed body as the solid it bounds: a point at the centre of
-- the cube, outside it, and on its face; a 2D body reads the geometry in two;
-- a body with Z in linear interpolation, refused; and an empty geometry,
-- which no body meets
SELECT getTime(atGeometry(
  trgeometry 'Interp=Step;PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, Pose(Point(5 0 0),1,0,0,0)@2001-01-02, Pose(Point(1 0 0),1,0,0,0)@2001-01-03, Pose(Point(5 0 0),1,0,0,0)@2001-01-04]',
  geometry 'Point(0 0 0)'));
SELECT getTime(minusGeometry(
  trgeometry 'Interp=Step;PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, Pose(Point(5 0 0),1,0,0,0)@2001-01-02, Pose(Point(1 0 0),1,0,0,0)@2001-01-03, Pose(Point(5 0 0),1,0,0,0)@2001-01-04]',
  geometry 'Point(0 0 0)'));
SELECT getTime(atGeometry(
  trgeometry 'PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));{Pose(Point(0 0 0),1,0,0,0)@2001-01-01, Pose(Point(5 0 0),1,0,0,0)@2001-01-02, Pose(Point(0 0 5),1,0,0,0)@2001-01-03}',
  geometry 'Point(0 0 0)'));
SELECT getTime(atGeometry(
  trgeometry 'Interp=Step;Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(5 0),0)@2001-01-02]',
  geometry 'Point(0 0 7)'));
SELECT getTime(atGeometry(
  trgeometry 'PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, Pose(Point(5 0 0),1,0,0,0)@2001-01-02]',
  geometry 'Point(0 0 0)'));
SELECT getTime(atGeometry(
  trgeometry 'PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, Pose(Point(5 0 0),1,0,0,0)@2001-01-02]',
  geometry 'Point Z empty'));
SELECT getTime(minusGeometry(
  trgeometry 'PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01, Pose(Point(5 0 0),1,0,0,0)@2001-01-02]',
  geometry 'Point Z empty'));
-- A body with Z against a geometry without Z, read by its footprint on the
-- ground: held at each pose, and translating
SELECT getTime(atGeometry(
  trgeometry 'Interp=Step;PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(0 0 9),1,0,0,0)@2001-01-01, Pose(Point(5 0 9),1,0,0,0)@2001-01-02]',
  geometry 'Point(0 0)'));
SELECT getTime(atGeometry(
  trgeometry 'PolyhedralSurface Z(((-1 -1 -1,-1 1 -1,1 1 -1,1 -1 -1,-1 -1 -1)),((-1 -1 1,1 -1 1,1 1 1,-1 1 1,-1 -1 1)),((-1 -1 -1,1 -1 -1,1 -1 1,-1 -1 1,-1 -1 -1)),((-1 1 -1,-1 1 1,1 1 1,1 1 -1,-1 1 -1)),((-1 -1 -1,-1 -1 1,-1 1 1,-1 1 -1,-1 -1 -1)),((1 -1 -1,1 1 -1,1 1 1,1 -1 1,1 -1 -1)));[Pose(Point(-3 0 7),1,0,0,0)@2001-01-01, Pose(Point(3 0 7),1,0,0,0)@2001-01-02]',
  geometry 'Polygon((-0.5 -0.5,0.5 -0.5,0.5 0.5,-0.5 0.5,-0.5 -0.5))'));
-- A flat square stood upright by a quarter turn about x and translating
-- along x casts the segment from (x 0) to (x+2 0) on the ground: it never
-- meets the square above that segment nor the point (1 1), and meets the
-- point (3 0) while the segment covers it
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0 0,2 0 0,2 2 0,0 2 0,0 0 0));[Pose(Point(0 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-01, Pose(Point(5 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-02]',
  geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'));
SELECT getTime(minusGeometry(
  trgeometry 'Polygon((0 0 0,2 0 0,2 2 0,0 2 0,0 0 0));[Pose(Point(0 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-01, Pose(Point(5 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-02]',
  geometry 'Polygon((1 1,2 1,2 2,1 2,1 1))'));
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0 0,2 0 0,2 2 0,0 2 0,0 0 0));[Pose(Point(0 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-01, Pose(Point(5 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-02]',
  geometry 'Point(1 1)'));
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0 0,2 0 0,2 2 0,0 2 0,0 0 0));[Pose(Point(0 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-01, Pose(Point(5 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-02]',
  geometry 'Point(3 0)'));
SELECT getTime(minusGeometry(
  trgeometry 'Polygon((0 0 0,2 0 0,2 2 0,0 2 0,0 0 0));[Pose(Point(0 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-01, Pose(Point(5 0 0),0.7071067811865476,0.7071067811865476,0,0)@2001-01-02]',
  geometry 'Point(3 0)'));

-- A bound that a sequence excludes holds nothing at the instant at which
-- another sequence starts at another pose
SELECT getTime(atGeometry(
  trgeometry 'Polygon((0 0,0.1 0,0.1 0.1,0 0.1,0 0));{[Pose(Point(2.5 1),0)@2001-01-01, Pose(Point(2.5 1),0)@2001-01-03), [Pose(Point(9 9),0)@2001-01-03]}',
  geometry 'Polygon((1 0,3 0,3 2,2 1.9,1 2,1 0))'));
SELECT getTime(atGeometry(
  trgeometry 'Interp=Step;Polygon((0 0,0.1 0,0.1 0.1,0 0.1,0 0));{[Pose(Point(9 9),0)@2001-01-01, Pose(Point(9 9),0)@2001-01-03], (Pose(Point(2.5 1),0)@2001-01-03, Pose(Point(2.5 1),0)@2001-01-05]}',
  geometry 'Polygon((1 0,3 0,3 2,2 1.9,1 2,1 0))'));
