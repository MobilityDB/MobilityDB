-------------------------------------------------------------------------------
-- tContains
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tContains(NULL::geometry, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', NULL::tcbuffer);

SELECT tContains(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tContains(geometry 'Point(1 1)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tContains(geometry 'Point(1 1)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT tContains(geometry 'Point empty', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tContains(geometry 'Point empty', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tContains(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tContains(geometry 'Point empty', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT tContains(geometry 'Linestring(1 1,2 2)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');

-- The disc leaves the geometry: containment stops at the internal tangency,
-- when the disc starts poking out, not at the later external tangency where it
-- stops intersecting
SELECT tContains(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
SELECT tContains(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5))', tcbuffer '[Cbuffer(Point(8 0),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-03]');
-- A hole the disc passes over: contained on both sides, not while it overlaps
-- the hole, so containment starts and stops at internal tangencies only
SELECT tContains(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5),(-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
SELECT tCovers(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5),(-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');

-- Curve polygon (arc ring) input, native arc-exact; the ring is the circle of
-- centre (0,0) and radius 5. The disc stays strictly inside the ring
SELECT tContains(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
-- The disc leaves the arc ring at the internal tangency
SELECT tContains(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
-- Internally tangent disc: covered by the ring but not strictly contained
SELECT tContains(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer 'Cbuffer(Point(4.5 0),0.5)@2001-01-01');
-- Multi surface grouping the same curve polygon
SELECT tContains(geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
SELECT tContains(geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');

/* Errors */
SELECT tContains(geometry 'SRID=5676;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tcbuffer 'SRID=5676;Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01');
SELECT tContains(geometry 'Point(1 1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');

-- Two temporal circular buffers: a small disc passing straight through a large
-- stationary one is contained on the interval between the two clearance
-- crossings, not only at the closest-approach instant
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),5)@2001-01-01, Cbuffer(Point(0 0),5)@2001-01-03]', tcbuffer '[Cbuffer(Point(-10 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-03]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),5)@2001-01-01, Cbuffer(Point(0 0),5)@2001-01-03]', tcbuffer '[Cbuffer(Point(-10 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-03]');
-- Identical moving buffers contain and cover each other throughout, as
-- cbuffer_contains and cbuffer_covers read each of their instants
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(4 0),1)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(4 0),1)@2001-01-03]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(4 0),1)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(4 0),1)@2001-01-03]');
-- A moving buffer tangent from inside to the one containing it throughout
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),3)@2001-01-01, Cbuffer(Point(10 0),3)@2001-01-03]', tcbuffer '[Cbuffer(Point(1 0),2)@2001-01-01, Cbuffer(Point(11 0),2)@2001-01-03]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),3)@2001-01-01, Cbuffer(Point(10 0),3)@2001-01-03]', tcbuffer '[Cbuffer(Point(1 0),2)@2001-01-01, Cbuffer(Point(11 0),2)@2001-01-03]');
-- A moving point on the boundary of a moving buffer throughout is covered but
-- not contained, the one case where the two relationships part
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(10 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 2),0)@2001-01-01, Cbuffer(Point(10 2),0)@2001-01-03]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(10 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 2),0)@2001-01-01, Cbuffer(Point(10 2),0)@2001-01-03]');
-- A moving point grazing the boundary of a stationary buffer at one instant
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(-5 2),0)@2001-01-01, Cbuffer(Point(5 2),0)@2001-01-03]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(-5 2),0)@2001-01-01, Cbuffer(Point(5 2),0)@2001-01-03]');
-- Two discs overlapping throughout a segment and tangent at its end are within
-- a distance zero throughout it
SELECT tDwithin(tcbuffer '[Cbuffer(Point(2 2),3)@2001-01-01, Cbuffer(Point(0 2),1)@2001-01-03]', tcbuffer '[Cbuffer(Point(2 -1),2)@2001-01-01, Cbuffer(Point(-2 2),1)@2001-01-03]', 0);
-- A disc inside a stationary one throughout a segment and tangent to it from
-- inside at its end is covered and contained throughout it
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),3)@2001-01-01, Cbuffer(Point(0 0),3)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(2 0),1)@2001-01-03]');
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),3)@2001-01-01, Cbuffer(Point(0 0),3)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(2 0),1)@2001-01-03]');
-- A buffer whose nearest approach to a point exceeds the bound by less than
-- half a unit in the last place: never within at the bound, within at the
-- next double
SELECT tDwithin(tcbuffer '[Cbuffer(Point(527907.1297028208 6071945.5835641585),44.08996977335839)@2025-01-01 15:52:39+01, Cbuffer(Point(527907.3359142023 6071953.819442066),44.08996977335839)@2025-01-01 15:55:40+01]', geometry 'Point(500301.77828158485 6334704.844821885)', 264153.1245317311);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(527907.1297028208 6071945.5835641585),44.08996977335839)@2025-01-01 15:52:39+01, Cbuffer(Point(527907.3359142023 6071953.819442066),44.08996977335839)@2025-01-01 15:55:40+01]', geometry 'Point(500301.77828158485 6334704.844821885)', 264153.1245317312);
-- Crossings inside a segment at projected coordinates: the first centre jumps
-- 330 km in 4 seconds and passes 64.9 m from the second. With constant radii
-- the answers are those of the centres at the radii read as a distance, which
-- the temporal points beside them give
SELECT tDwithin(tcbuffer '[Cbuffer(Point(579857.891 6033318.651),10000)@2025-01-01 16:35:22+01, Cbuffer(Point(907012.682 6077040.908),10000)@2025-01-01 16:35:26+01]', tcbuffer '[Cbuffer(Point(861632.965 6071043.606),10000)@2025-01-01 16:35:21+01, Cbuffer(Point(861552.021 6071027.955),10000)@2025-01-01 16:35:32+01]', 100);
SELECT tDwithin(tgeompoint '[Point(579857.891 6033318.651)@2025-01-01 16:35:22+01, Point(907012.682 6077040.908)@2025-01-01 16:35:26+01]', tgeompoint '[Point(861632.965 6071043.606)@2025-01-01 16:35:21+01, Point(861552.021 6071027.955)@2025-01-01 16:35:32+01]', 20100);
SELECT tCovers(tcbuffer '[Cbuffer(Point(579857.891 6033318.651),20000)@2025-01-01 16:35:22+01, Cbuffer(Point(907012.682 6077040.908),20000)@2025-01-01 16:35:26+01]', tcbuffer '[Cbuffer(Point(861632.965 6071043.606),100)@2025-01-01 16:35:21+01, Cbuffer(Point(861552.021 6071027.955),100)@2025-01-01 16:35:32+01]');
SELECT tContains(tcbuffer '[Cbuffer(Point(579857.891 6033318.651),20000)@2025-01-01 16:35:22+01, Cbuffer(Point(907012.682 6077040.908),20000)@2025-01-01 16:35:26+01]', tcbuffer '[Cbuffer(Point(861632.965 6071043.606),100)@2025-01-01 16:35:21+01, Cbuffer(Point(861552.021 6071027.955),100)@2025-01-01 16:35:32+01]');
SELECT tDwithin(tgeompoint '[Point(579857.891 6033318.651)@2025-01-01 16:35:22+01, Point(907012.682 6077040.908)@2025-01-01 16:35:26+01]', tgeompoint '[Point(861632.965 6071043.606)@2025-01-01 16:35:21+01, Point(861552.021 6071027.955)@2025-01-01 16:35:32+01]', 19900);
-- A step sequence takes the value of its last instant at it: the disc
-- contains the first value up to that instant and not the last one there
SELECT tContains(cbuffer 'Cbuffer(Point(-70.625 -14.25),17.125)', tcbuffer 'Interp=Step;(Cbuffer(Point(-56.5 -8.375),0)@2001-01-01, Cbuffer(Point(-98.125 -25.625),12.75)@2001-01-01 00:00:02]');
SELECT aContains(cbuffer 'Cbuffer(Point(-70.625 -14.25),17.125)', tcbuffer 'Interp=Step;(Cbuffer(Point(-56.5 -8.375),0)@2001-01-01, Cbuffer(Point(-98.125 -25.625),12.75)@2001-01-01 00:00:02]');
-- A period excluding its last instant does not take its value: the disc
-- contains the second value up to that instant, which the result excludes
SELECT tContains(cbuffer 'Cbuffer(Point(-70.625 -14.25),17.125)', tcbuffer 'Interp=Step;[Cbuffer(Point(-98.125 -25.625),12.75)@2001-01-01, Cbuffer(Point(-56.5 -8.375),0)@2001-01-01 00:00:01, Cbuffer(Point(-56.5 -8.375),0)@2001-01-01 00:00:02)');

-------------------------------------------------------------------------------
-- tDisjoint
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tDisjoint(NULL::geometry, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tDisjoint(geometry 'Point(1 1)', NULL::tcbuffer);
SELECT tDisjoint(NULL::tcbuffer, geometry 'Point(1 1)');
SELECT tDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL::geometry);
SELECT tDisjoint(NULL::tcbuffer, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL::tcbuffer);

SELECT tDisjoint(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tDisjoint(geometry 'Point(1 1)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tDisjoint(geometry 'Point(1 1)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tDisjoint(geometry 'Point(1 1)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT tDisjoint(geometry 'Point empty', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tDisjoint(geometry 'Point empty', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tDisjoint(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tDisjoint(geometry 'Point empty', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT tDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point(1 1)');
SELECT tDisjoint(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point(1 1)');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point(1 1)');
SELECT tDisjoint(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tDisjoint(tcbuffer '[Cbuffer(Point(0 1),0.5)@2001-01-01, Cbuffer(Point(2 1),0.5)@2001-01-04]', geometry 'Linestring(1 0,1 1,2 1,2 0)');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-04]', geometry 'Linestring(1 1,2 1)');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-04]', geometry 'Linestring(0 0,1 1)');

SELECT tDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point empty');
SELECT tDisjoint(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point empty');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point empty');
SELECT tDisjoint(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point empty');

-- Circular arc input (native arc-exact); arc centre (0,0) radius 5, upper-right
-- quadrant. Complement of the corresponding tIntersects cases below
SELECT tDisjoint(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(8 6),2.5)@2001-01-01, Cbuffer(Point(4 3),2.5)@2001-01-03]');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(4 3),2.5)@2001-01-01, Cbuffer(Point(8 6),2.5)@2001-01-03]', geometry 'CircularString(5 0, 4 3, 0 5)');
-- Off-span: the disc meets the full circle but not the arc (angular gating)
SELECT tDisjoint(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(5 -3),0.5)@2001-01-01, Cbuffer(Point(5 -1),0.5)@2001-01-03]');
-- Compound curve (arc chained to a line)
SELECT tDisjoint(geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5),(0 5, -4 5))', tcbuffer '[Cbuffer(Point(-2 8),0.5)@2001-01-01, Cbuffer(Point(-2 4),0.5)@2001-01-03]');
-- Curve polygon (arc ring): the disc starts inside the ring and exits it
SELECT tDisjoint(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');

/* Errors */
SELECT tDisjoint(geometry 'SRID=5676;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
-- 3D geometry (cbuffer is 2D only)
SELECT tDisjoint(tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01', geometry 'Point(2 2 2)');
SELECT tDisjoint(tcbuffer '{Cbuffer(Point(1 1 1),0.5)@2001-01-01, Cbuffer(Point(2 2 2),0.5)@2001-01-02, Cbuffer(Point(1 1 1),0.5)@2001-01-03}', geometry 'Point(2 2 2)');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(1 1 1),0.5)@2001-01-01, Cbuffer(Point(2 2 2),0.5)@2001-01-02, Cbuffer(Point(1 1 1),0.5)@2001-01-03]', geometry 'Point(2 2 2)');
SELECT tDisjoint(tcbuffer '{[Cbuffer(Point(1 1 1),0.5)@2001-01-01, Cbuffer(Point(2 2 2),0.5)@2001-01-02, Cbuffer(Point(1 1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3 3),0.5)@2001-01-04, Cbuffer(Point(3 3 3),0.5)@2001-01-05]}', geometry 'Point(2 2 2)');

-------------------------------------------------------------------------------
-- tIntersects
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tIntersects(NULL::geometry, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tIntersects(geometry 'Point(1 1)', NULL::tcbuffer);
SELECT tIntersects(NULL::tcbuffer, geometry 'Point(1 1)');
SELECT tIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL::geometry);
SELECT tIntersects(NULL::tcbuffer, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL::tcbuffer);

SELECT tIntersects(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tIntersects(geometry 'Point(1 1)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tIntersects(geometry 'Point(1 1)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tIntersects(geometry 'Point(1 1)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT tIntersects(geometry 'Point empty', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tIntersects(geometry 'Point empty', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tIntersects(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tIntersects(geometry 'Point empty', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT tIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point(1 1)');
SELECT tIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point(1 1)');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point(1 1)');
SELECT tIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tIntersects(tcbuffer '[Cbuffer(Point(0 1),0.5)@2001-01-01, Cbuffer(Point(2 1),0.5)@2001-01-04]', geometry 'Linestring(1 0,1 1,2 1,2 0)');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-04]', geometry 'Linestring(1 1,2 1)');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-04]', geometry 'Linestring(0 0,1 1)');

SELECT tIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point empty');
SELECT tIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point empty');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point empty');
SELECT tIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point empty');

SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', geometry 'Linestring(1 1,2 2)');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(4 1),0.5)@2001-01-02]', geometry 'Linestring(1 2,1 0,2 0,2 2)');

-- Circular arc input (native arc-exact); arc centre (0,0) radius 5, upper-right quadrant
SELECT tIntersects(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(8 6),2.5)@2001-01-01, Cbuffer(Point(4 3),2.5)@2001-01-03]');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(4 3),2.5)@2001-01-01, Cbuffer(Point(8 6),2.5)@2001-01-03]', geometry 'CircularString(5 0, 4 3, 0 5)');
-- Off-span: the disc meets the full circle but not the arc (angular gating)
SELECT tIntersects(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(5 -3),0.5)@2001-01-01, Cbuffer(Point(5 -1),0.5)@2001-01-03]');
-- Compound curve (arc chained to a line): the arc component drives the same
-- result as the arc-only case, and the line component is walked too
SELECT tIntersects(geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5),(0 5, -4 5))', tcbuffer '[Cbuffer(Point(8 6),2.5)@2001-01-01, Cbuffer(Point(4 3),2.5)@2001-01-03]');
SELECT tIntersects(geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5),(0 5, -4 5))', tcbuffer '[Cbuffer(Point(-2 8),0.5)@2001-01-01, Cbuffer(Point(-2 4),0.5)@2001-01-03]');
-- Curve polygon (arc ring): the disc starts inside the ring and exits it
SELECT tIntersects(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
-- Multi curve and multi surface grouping the same arc components
SELECT tIntersects(geometry 'MultiCurve(CircularString(5 0, 4 3, 0 5),(0 5, -4 5))', tcbuffer '[Cbuffer(Point(8 6),2.5)@2001-01-01, Cbuffer(Point(4 3),2.5)@2001-01-03]');
SELECT tIntersects(geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');

-- Coverage
SELECT tIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer 'Cbuffer(Point(2 2),0.5)@2001-01-02');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(2 1),0.5)@2001-01-01, Cbuffer(Point(1 2),0.5)@2001-01-02]');
-- Two moving discs with changing radii, apart at both ends of the segment and
-- meeting in its middle, where their centres coincide
SELECT tIntersects(tcbuffer '[Cbuffer(Point(3 3),0)@2001-01-01, Cbuffer(Point(-2 0),3)@2001-01-03]', tcbuffer '[Cbuffer(Point(-2 1),3)@2001-01-01, Cbuffer(Point(3 2),1)@2001-01-03]');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(3 3),0)@2001-01-01, Cbuffer(Point(-2 0),3)@2001-01-03]', tcbuffer '[Cbuffer(Point(-2 1),3)@2001-01-01, Cbuffer(Point(3 2),1)@2001-01-03]');
-- A moving disc touching a stationary one at a single instant
SELECT tIntersects(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-03]', tcbuffer '[Cbuffer(Point(-5 2),1)@2001-01-01, Cbuffer(Point(5 2),1)@2001-01-03]');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-03]', tcbuffer '[Cbuffer(Point(-5 2),1)@2001-01-01, Cbuffer(Point(5 2),1)@2001-01-03]');
-- A moving disc meeting a stationary one from 08:15:22.3199847 to
-- 15:44:37.6800153: apart at the whole microsecond before it meets and after it
-- leaves, meeting at the ones within
SELECT valueAtTimestamp(tIntersects(tcbuffer '[Cbuffer(Point(343.4469752357655 644.134764860065),0.5)@2001-01-01 00:00:00+00, Cbuffer(Point(348.1833027851398 644.134764860065),0.5)@2001-01-02 00:00:00+00]', tcbuffer '[Cbuffer(Point(345.81513901045264 644.2637366958002),0.25)@2001-01-01 00:00:00+00, Cbuffer(Point(345.81513901045264 644.2637366958002),0.25)@2001-01-02 00:00:00+00]'), t)
FROM unnest(ARRAY[timestamptz '2001-01-01 08:15:22.319984+00', '2001-01-01 08:15:22.319985+00',
  '2001-01-01 15:44:37.680015+00', '2001-01-01 15:44:37.680016+00']) AS t;

/* Errors */
SELECT tIntersects(geometry 'SRID=5676;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
-- 3D geometry (cbuffer is 2D only)
SELECT tIntersects(tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01', geometry 'Point(2 2 2)');
SELECT tIntersects(tcbuffer '{Cbuffer(Point(1 1 1),0.5)@2001-01-01, Cbuffer(Point(2 2 2),0.5)@2001-01-02, Cbuffer(Point(1 1 1),0.5)@2001-01-03}', geometry 'Point(2 2 2)');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1 1),0.5)@2001-01-01, Cbuffer(Point(2 2 2),0.5)@2001-01-02, Cbuffer(Point(1 1 1),0.5)@2001-01-03]', geometry 'Point(2 2 2)');
SELECT tIntersects(tcbuffer '{[Cbuffer(Point(1 1 1),0.5)@2001-01-01, Cbuffer(Point(2 2 2),0.5)@2001-01-02, Cbuffer(Point(1 1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3 3),0.5)@2001-01-04, Cbuffer(Point(3 3 3),0.5)@2001-01-05]}', geometry 'Point(2 2 2)');

-------------------------------------------------------------------------------
-- tTouches
-------------------------------------------------------------------------------
-- The function does not support 3D or geographies

-- Test for NULL inputs since the function is not STRICT
SELECT tTouches(NULL::geometry, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', NULL::tcbuffer);

SELECT tTouches(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tTouches(geometry 'Point(1 1)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tTouches(geometry 'Point(1 1)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT tTouches(geometry 'Point empty', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tTouches(geometry 'Point empty', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT tTouches(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT tTouches(geometry 'Point empty', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

-- Test for NULL inputs since the function is not STRICT
SELECT tTouches(NULL::tcbuffer, geometry 'Point(1 1)');
SELECT tTouches(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL::geometry);

SELECT tTouches(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point(1 1)');
SELECT tTouches(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point(1 1)');
SELECT tTouches(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point(1 1)');
SELECT tTouches(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tTouches(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point empty');
SELECT tTouches(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point empty');
SELECT tTouches(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point empty');
SELECT tTouches(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point empty');

SELECT tTouches(geometry 'Linestring(1 1,2 2)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');

-- Curve polygon (arc ring) input, native arc-exact; the ring is the circle of
-- centre (0,0) and radius 5. The disc of radius 1 comes from outside and is
-- externally tangent to the ring at the instant its centre is at distance 6
SELECT tTouches(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(10 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-03]');
-- The disc stays outside the ring and never reaches it
SELECT tTouches(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(10 0),1)@2001-01-01, Cbuffer(Point(10 10),1)@2001-01-03]');
-- Circular arc (a curve, not a region): the disc grazes the arc
SELECT tTouches(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(10 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-03]');
-- A disc crossing a square touches it at the two instants it is externally
-- tangent, its centre at x = -1 and x = 3, and overlaps it in between
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 1),1)@2001-01-01, Cbuffer(Point(5 1),1)@2001-01-09]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
-- A disc tangent to the circle of radius 1 at (1 0), where its two arcs meet
SELECT tTouches(tcbuffer '[Cbuffer(Point(1.5 -2),0.5)@2001-01-01, Cbuffer(Point(1.5 3),0.5)@2001-01-06]', geometry 'CurvePolygon(CircularString(1 0,0 1,-1 0,0 -1,1 0))');
-- A disc passing an arc of the circle of radius 1 along y = 0.5 is tangent to
-- it at the four instants its centre is at distance 1.25 and 0.75 from the
-- origin, irrational fractions of the segment, each dated to the nearest
-- microsecond
SELECT tTouches(tcbuffer '[Cbuffer(Point(-2 0.5),0.25)@2001-01-01, Cbuffer(Point(2 0.5),0.25)@2001-01-02]', geometry 'CircularString(1 0,0 1,-1 0)');

/* Errors */
SELECT tTouches(geometry 'SRID=5676;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tTouches(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT tTouches(geometry 'Point(1 1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01');

-------------------------------------------------------------------------------
-- tDwithin
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tDwithin(NULL::geometry, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point(1 1)', NULL::tcbuffer, 2);
SELECT tDwithin(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL);

SELECT tDwithin(geometry 'Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point(1 1)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point(1 1)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point(1 1)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);

SELECT tDwithin(geometry 'Point empty', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point empty', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point empty', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);

-- Test for NULL inputs since the function is not STRICT
SELECT tDwithin(NULL::tcbuffer, geometry 'Point(1 1)', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL::geometry, 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point(1 1)', NULL);

SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point(1 1)', 2);
SELECT tDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point(1 1)', 2);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point(1 1)', 2);
SELECT tDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point(1 1)', 2);

SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point empty', 2);
SELECT tDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', geometry 'Point empty', 2);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', geometry 'Point empty', 2);
SELECT tDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', geometry 'Point empty', 2);

-- Test for NULL inputs since the function is not STRICT
SELECT tDwithin(NULL::tcbuffer, tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL::tcbuffer, 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', NULL);

-- Coverage
SELECT tDwithin(tcbuffer '(Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Point(0 1)', 1);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1 2),0.5)@2001-01-03]', geometry 'Point(2 3)', 1);

SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT tDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT tDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT tDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT tDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);
SELECT tDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);
SELECT tDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03], [Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);

SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1 3),0.5)@2001-01-03]', geometry 'Point(1 2)', 0);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1 2),0.5)@2001-01-03]', geometry 'Point(1 3)', 0);
SELECT tDwithin(tcbuffer '(Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(1 0),0.5)@2001-01-01, Cbuffer(Point(2 0),0.5)@2001-01-02]', 1);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(1 0),0.5)@2001-01-01, Cbuffer(Point(2 0),0.5)@2001-01-02]', 1);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(0 1),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(2 0),0.5)@2001-01-01, Cbuffer(Point(1 0),0.5)@2001-01-02]', 1);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(2 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', 1);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 2),0.5)@2001-01-01, Cbuffer(Point(1 3),0.5)@2001-01-02]', 1);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(4 0),0.5)@2001-01-01, Cbuffer(Point(3 1),0.5)@2001-01-02]', 0);

SELECT tDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03, Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 1);

SELECT tDwithin(geometry 'Linestring(1 1,2 2)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Linestring(1 1,2 2)', 2);

-- Circular arc input (native arc-exact); arc centre (0,0) radius 5, upper-right quadrant
SELECT tDwithin(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(8 6),0.5)@2001-01-01, Cbuffer(Point(4 3),0.5)@2001-01-03]', 2);
-- Moving radius (dr != 0): the growing disc reaches within-distance of the arc
SELECT tDwithin(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(10 0),0.5)@2001-01-01, Cbuffer(Point(10 0),4.5)@2001-01-03]', 2.5);
-- Off-span: within the full circle but not the arc (angular gating)
SELECT tDwithin(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(5 -3),0.5)@2001-01-01, Cbuffer(Point(5 -1),0.5)@2001-01-03]', 0.3);

/* Errors */
SELECT tDwithin(geometry 'SRID=5676;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=5676;Point(1 1)', 2);
SELECT tDwithin(tcbuffer 'SRID=5676;Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Point(0 0)', -1);
-- 3D geometry (cbuffer is 2D only)
SELECT tDwithin(geometry 'Point(1 1 1)', tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01', geometry 'Point(1 1 1)', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01', 2);
SELECT tDwithin(tcbuffer 'Cbuffer(Point(1 1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);

-------------------------------------------------------------------------------
-- Discs of a zero radius: the value is a temporal point
--
-- A disc of a zero radius is the point at its centre, so the answers below are
-- those of the temporal point the value converts to. The contact is at a zero
-- clearance, which is the disc boundary the disc kernels read a touch from
-------------------------------------------------------------------------------

-- A point running through the position of a point geometry meets it at the
-- single instant it passes through
SELECT tIntersects(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Point(0 0)');
SELECT tIntersects(geometry 'Point(0 0)', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
SELECT tDisjoint(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Point(0 0)');
-- The same point crossing a line, and running along it
SELECT tIntersects(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Linestring(0 -5,0 5)');
SELECT tIntersects(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Linestring(-5 0,5 0)');
-- Entering and leaving a polygon
SELECT tIntersects(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT tDisjoint(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
-- A point standing still on the position of a point geometry
SELECT tIntersects(tcbuffer '[Cbuffer(Point(1 1),0)@2001-01-01, Cbuffer(Point(1 1),0)@2001-01-03]', geometry 'Point(1 1)');
-- Within a distance of a line the point approaches and leaves
SELECT tDwithin(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Linestring(0 -5,0 5)', 2);
SELECT tDwithin(geometry 'Linestring(0 -5,0 5)', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', 2);
-- A point touches a geometry where it lies on the boundary of the geometry,
-- so it touches a polygon it crosses at the two boundary crossings
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT tTouches(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
-- A geometry whose boundary is empty is touched nowhere, even at the instant
-- the point passes through it
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Point(0 0)');
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'MultiPoint(0 0,1 1)');
-- The boundary of a line is its two end points, which a point crossing the
-- line never reaches
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', geometry 'Linestring(0 -5,0 5)');
-- A point reaching an end point of the line touches it there
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(5 0),0)@2001-01-03]', geometry 'Linestring(-5 0,5 0)');
-- A geometry contains a point where the point lies in its open interior, and
-- covers it where the point lies in the closed geometry, so the two differ at
-- the boundary crossings
SELECT tContains(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
SELECT tCovers(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
-- A geometry whose boundary is empty contains the point wherever it covers it
SELECT tContains(geometry 'Point(0 0)', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
SELECT tCovers(geometry 'Point(0 0)', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
-- A line covers the point it carries, and contains it away from its end points
SELECT tCovers(geometry 'Linestring(-5 0,5 0)', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]');
SELECT tContains(geometry 'Linestring(-5 0,5 0)', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(5 0),0)@2001-01-03]');
-- Two points that coincide do not touch, since their interiors coincide,
-- while each contains and covers the other
SELECT tTouches(tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01');
SELECT tContains(tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01');
SELECT tCovers(tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01');
SELECT tTouches(tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01', tcbuffer 'Cbuffer(Point(5 5),0)@2001-01-01');
SELECT tContains(tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01', tcbuffer 'Cbuffer(Point(5 5),0)@2001-01-01');
-- Two points crossing meet at a single instant, which they contain and cover
-- each other at and touch at nowhere
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 -3),0)@2001-01-01, Cbuffer(Point(0 3),0)@2001-01-03]');
SELECT tContains(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 -3),0)@2001-01-01, Cbuffer(Point(0 3),0)@2001-01-03]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 -3),0)@2001-01-01, Cbuffer(Point(0 3),0)@2001-01-03]');
-- Discs of a strictly positive radius keep the disc kernels
SELECT tTouches(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', tcbuffer 'Cbuffer(Point(2 0),1)@2001-01-01');
SELECT tCovers(tcbuffer 'Cbuffer(Point(0 0),2)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01');
-- The distance of the centres equals the difference of the radii throughout
-- the segment, and the first disc covers the second one where that
-- difference is not negative. A point on the boundary at the start is
-- contained right after it
SELECT tContains(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)');
SELECT tContains(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]');
-- The difference of the radii changes sign at 04:00, where the centres meet:
-- the first disc covers the second one after it, and the second the first
-- before it
SELECT tContains(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)');
SELECT tCovers(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)');
SELECT tContains(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00]', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00]', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00]');
SELECT tContains(tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)');
SELECT tCovers(tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)');
-- The second disc is covered from 03:00, after the middle of the segment
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00)');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00)');
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00]');
-- Concentric discs: the first covers the second one until 02:40, while its
-- radius is not the smaller one
SELECT tContains(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00)');
SELECT tCovers(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00)');
SELECT tContains(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00]');
-- A point leaving the boundary for the centre is contained after the start,
-- and one reaching the boundary at the end is contained before the end
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(1 0),0)@2001-01-01 00:00, Cbuffer(Point(0 0),0)@2001-01-01 01:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(1 0),0)@2001-01-01 00:00, Cbuffer(Point(0 0),0)@2001-01-01 01:00]');
SELECT tContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 01:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 01:00]');
-- A point on the boundary at a start the period excludes is always contained
-- over the period, and is not where the period includes the start
SELECT tContains(tcbuffer '(Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '(Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT tCovers(tcbuffer '(Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '(Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT tContains(tcbuffer '[Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT tCovers(tcbuffer '[Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
-- A cover at a single instant inside a segment: the discs touch from inside
-- at 01:48, and the centres meet at 02:20 where the radii are equal
SELECT tContains(tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(2 2),0)@2001-01-01 01:00, Cbuffer(Point(0 0),1)@2001-01-01 03:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(2 2),0)@2001-01-01 01:00, Cbuffer(Point(0 0),1)@2001-01-01 03:00]');
SELECT tContains(tcbuffer '[Cbuffer(Point(3 2),3)@2001-01-01 01:00, Cbuffer(Point(1 2),2)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(1 0),1)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]');
SELECT tCovers(tcbuffer '[Cbuffer(Point(3 2),3)@2001-01-01 01:00, Cbuffer(Point(1 2),2)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(1 0),1)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]');
-- A single disc of a strictly positive radius keeps the disc semantics
SELECT tIntersects(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]', geometry 'Point(0 0)');
SELECT tContains(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
SELECT tTouches(tcbuffer '[Cbuffer(Point(-3 0),0)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
-- A disc of radius 0 beside discs of a positive radius is its centre: on the
-- boundary of a polygon it touches it and is covered, not contained, and
-- against a line it touches at an end only
SELECT tTouches(tcbuffer '{Cbuffer(Point(0 -1),0)@2001-01-01, Cbuffer(Point(0 -5),1)@2001-01-02}', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT tCovers(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '{Cbuffer(Point(0 -1),0)@2001-01-01, Cbuffer(Point(0 -5),1)@2001-01-02}');
SELECT tContains(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '{Cbuffer(Point(0 -1),0)@2001-01-01, Cbuffer(Point(0 -5),1)@2001-01-02}');
SELECT tCovers(geometry 'CurvePolygon(CircularString(-5 0,0 5,5 0,0 -5,-5 0))', tcbuffer '{Cbuffer(Point(3 4),0)@2001-01-01, Cbuffer(Point(0 9),1)@2001-01-02}');
SELECT tTouches(tcbuffer '{Cbuffer(Point(0 0),0)@2001-01-01, Cbuffer(Point(0 5),1)@2001-01-02}', geometry 'Linestring(-1 0,1 0)');
SELECT tTouches(tcbuffer '{Cbuffer(Point(-1 0),0)@2001-01-01, Cbuffer(Point(0 5),1)@2001-01-02}', geometry 'Linestring(-1 0,1 0)');

-------------------------------------------------------------------------------
-- The relationship holds against the geometry, not against a circle enclosing
-- it: the farthest point of the geometry from the centre of the disc lies off
-- the line joining the two centres, so a circle enclosing the geometry reaches
-- outside the disc while the geometry itself does not
-------------------------------------------------------------------------------

SELECT tCovers(tcbuffer 'Cbuffer(Point(0 0),3.2)@2001-01-01', geometry 'Linestring(3 0,3 1)');
SELECT tContains(tcbuffer 'Cbuffer(Point(0 0),3.2)@2001-01-01', geometry 'Linestring(3 0,3 1)');
-- The same value against a disc that the geometry reaches outside of
SELECT tCovers(tcbuffer 'Cbuffer(Point(0 0),3)@2001-01-01', geometry 'Linestring(3 0,3 1)');
-- A disc that stops covering the geometry as it moves away
SELECT tCovers(tcbuffer '{Cbuffer(Point(0 0),3.2)@2001-01-01, Cbuffer(Point(9 9),1)@2001-01-03}', geometry 'Linestring(3 0,3 1)');
SELECT tCovers(tcbuffer '{[Cbuffer(Point(0 0),3.2)@2001-01-01, Cbuffer(Point(0 0),3.2)@2001-01-02],[Cbuffer(Point(9 9),1)@2001-01-04, Cbuffer(Point(9 9),1)@2001-01-05]}', geometry 'Linestring(3 0,3 1)');
-- A disc touching a line it is tangent to
SELECT tTouches(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Linestring(1 -5,1 5)');
-- A disc moving inside the overlap of two polygons is within their union
-- throughout
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1.5 1),0.1)@2001-01-01, Cbuffer(Point(1.6 1),0.1)@2001-01-06]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 0,3 0,3 2,1 2,1 0)))', 0.1);
-- The same on the two polygons stated as a multipolygon
SELECT tDwithin(tcbuffer '[Cbuffer(Point(1.5 1),0.1)@2001-01-01, Cbuffer(Point(1.6 1),0.1)@2001-01-06]', geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((1 0,3 0,3 2,1 2,1 0)))', 0.1);
-- A disc is within two squares sharing an edge as it passes it, and enters the
-- first of two that stand apart
SELECT tContains(geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0)),((4 0,8 0,8 4,4 4,4 0)))', tcbuffer '[Cbuffer(Point(1 2),0.5)@2001-01-01, Cbuffer(Point(7 2),0.5)@2001-01-05]');
SELECT tContains(geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0)),((10 0,14 0,14 4,10 4,10 0)))', tcbuffer '[Cbuffer(Point(-2 2),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-05]');
SELECT tDwithin(tcbuffer '[Cbuffer(Point(0.5 3),0.1)@2001-01-01, Cbuffer(Point(0.6 3),0.1)@2001-01-03]', geometry 'GeometryCollection(Polygon((-1 3,1 3,1 4,-1 4,-1 3)),Polygon((0 3,2 3,2 4,0 4,0 3)))', 0);

-------------------------------------------------------------------------------
-- Coordinates far from magnitude 1 are dated as at magnitude 1
-------------------------------------------------------------------------------

-- Coordinates near 2^-66: the disc comes within the distance of two
-- overlapping polygons from 21:36 to 04:48, and slides tangent to the edge
-- of a polygon from 21:36 to 02:24
SELECT tDwithin(tcbuffer '[Cbuffer(Point(-1.3552527156068805e-19 0),1.3552527156068805e-20)@2001-01-01, Cbuffer(Point(1.3552527156068805e-19 0),1.3552527156068805e-20)@2001-01-03]', geometry 'GeometryCollection(Polygon((-1.3552527156068805e-20 4.0657581468206416e-20,1.3552527156068805e-20 4.0657581468206416e-20,1.3552527156068805e-20 5.421010862427522e-20,-1.3552527156068805e-20 5.421010862427522e-20,-1.3552527156068805e-20 4.0657581468206416e-20)),Polygon((0 4.0657581468206416e-20,2.710505431213761e-20 4.0657581468206416e-20,2.710505431213761e-20 5.421010862427522e-20,0 5.421010862427522e-20,0 4.0657581468206416e-20)))', 2.710505431213761e-20);
SELECT tTouches(tcbuffer '[Cbuffer(Point(-1.3552527156068805e-19 0),1.3552527156068805e-20)@2001-01-01, Cbuffer(Point(1.3552527156068805e-19 0),1.3552527156068805e-20)@2001-01-03]', geometry 'Polygon((-1.3552527156068805e-20 1.3552527156068805e-20,1.3552527156068805e-20 1.3552527156068805e-20,1.3552527156068805e-20 5.421010862427522e-20,-1.3552527156068805e-20 5.421010862427522e-20,-1.3552527156068805e-20 1.3552527156068805e-20))');

-- A disc sliding tangent to an edge touches it over the whole stretch
SELECT tTouches(tcbuffer '[Cbuffer(Point(-0.5 0),1)@2001-01-01, Cbuffer(Point(0.5 0),1)@2001-01-03]', geometry 'Polygon((-1 1,1 1,1 4,-1 4,-1 1))');
SELECT aTouches(tcbuffer '[Cbuffer(Point(-0.5 0),1)@2001-01-01, Cbuffer(Point(0.5 0),1)@2001-01-03]', geometry 'Polygon((-1 1,1 1,1 4,-1 4,-1 1))');
-- Tangent to the top edge while the centre lies under it, up to 12:00
SELECT tTouches(tcbuffer '[Cbuffer(Point(-0.5 0),1)@2001-01-01, Cbuffer(Point(1.5 0),1)@2001-01-03]', geometry 'Polygon((-1 1,1 1,1 4,-1 4,-1 1))');
-- Tangent to the edge from (0 0) to (6 8), of direction (3 4)/5
SELECT tTouches(tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01, Cbuffer(Point(5 5),1)@2001-01-03]', geometry 'Polygon((0 0,6 8,0 8,0 0))');
-- Growing away from a circle at the rate it moves away: tangent at (5 0)
SELECT aTouches(tcbuffer '[Cbuffer(Point(6 0),1)@2001-01-01, Cbuffer(Point(8 0),3)@2001-01-03]', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))');
SELECT tTouches(tcbuffer '[Cbuffer(Point(-0.5 0),1)@2001-01-01, Cbuffer(Point(0.5 0),1)@2001-01-03]', geometry 'Linestring(-1 1,1 1)');
-- At coordinates of 2^20 to 2^25, growing and shrinking at the rate the centre
-- moves away from the edge of direction (3 4)/5: tangent from 08:00 on the
-- first day to 16:00 on the second
SELECT tTouches(tcbuffer '[Cbuffer(Point(-6291456 -3145728),5242880)@2001-01-01, Cbuffer(Point(8388608 25165824),10485760)@2001-01-03]', geometry 'Polygon((1048576 -2097152,13631488 14680064,30408704 2097152,17825792 -14680064,1048576 -2097152))');
SELECT tTouches(tcbuffer '[Cbuffer(Point(-10485760 0),10485760)@2001-01-01, Cbuffer(Point(12582912 22020096),5242880)@2001-01-03]', geometry 'Polygon((1048576 -2097152,13631488 14680064,30408704 2097152,17825792 -14680064,1048576 -2097152))');
-- Sliding tangent, then leaving the edge
SELECT tTouches(tcbuffer '[Cbuffer(Point(-0.5 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02, Cbuffer(Point(0 -1),1)@2001-01-03]', geometry 'Polygon((-1 1,1 1,1 4,-1 4,-1 1))');
-- Tangent inside the polygon, and passing clear of the edge: never touches
SELECT tTouches(tcbuffer '[Cbuffer(Point(-0.5 2),1)@2001-01-01, Cbuffer(Point(0.5 2),1)@2001-01-03]', geometry 'Polygon((-3 1,3 1,3 4,-3 4,-3 1))');
SELECT tTouches(tcbuffer '[Cbuffer(Point(-0.5 -0.5),1)@2001-01-01, Cbuffer(Point(0.5 -0.5),1)@2001-01-03]', geometry 'Polygon((-1 1,1 1,1 4,-1 4,-1 1))');
-- Centres whose coordinates differ by more than the largest double: the disc
-- touches the polygon at the middle of the segment
SELECT tTouches(tcbuffer '[Cbuffer(Point(-1e308 0),1)@2001-01-01, Cbuffer(Point(1e308 0),1)@2001-01-03]', geometry 'Polygon((-1 1,1 1,1 4,-1 4,-1 1))');
-- Centres near 1e20 passing two overlapping polygons in less than a
-- microsecond: within the distance of their union at the middle of the
-- segment, as of the single polygon they cover
SELECT tDwithin(tcbuffer '[Cbuffer(Point(-1e20 0),1)@2001-01-01, Cbuffer(Point(1e20 0),1)@2001-01-03]', geometry 'GeometryCollection(Polygon((-1 3,1 3,1 4,-1 4,-1 3)),Polygon((0 3,2 3,2 4,0 4,0 3)))', 2);
SELECT tDwithin(tcbuffer '[Cbuffer(Point(-1e20 0),1)@2001-01-01, Cbuffer(Point(1e20 0),1)@2001-01-03]', geometry 'Polygon((-1 3,2 3,2 4,-1 4,-1 3))', 2);
SELECT tIntersects(tcbuffer '[Cbuffer(Point(-1e20 3.5),1)@2001-01-01, Cbuffer(Point(1e20 3.5),1)@2001-01-03]', geometry 'GeometryCollection(Polygon((-1 3,1 3,1 4,-1 4,-1 3)),Polygon((0 3,2 3,2 4,0 4,0 3)))');
-- A disc crossing a curve polygon whose arcs leave gaps between its contacts
SELECT tTouches(tcbuffer '[Cbuffer(Point(19.4 9),0.1)@2001-01-01, Cbuffer(Point(13.6 3.4),0.1)@2001-01-02]', geometry 'CurvePolygon(CircularString(14.6 7.6,12.1 11.4,12.9 9.7,11.4 10.3,14.6 7.6))');
SELECT eTouches(tcbuffer '[Cbuffer(Point(19.4 9),0.1)@2001-01-01, Cbuffer(Point(13.6 3.4),0.1)@2001-01-02]', geometry 'CurvePolygon(CircularString(14.6 7.6,12.1 11.4,12.9 9.7,11.4 10.3,14.6 7.6))');

-------------------------------------------------------------------------------
-- Only the bounds of a sequence are excluded, never the instants between them
-------------------------------------------------------------------------------

-- The disc is in the polygon throughout, and touches it at the second instant
SELECT tIntersects(tcbuffer '(Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1.5 1),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03)', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT aIntersects(tcbuffer '(Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1.5 1),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03)', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT tDisjoint(tcbuffer '(Cbuffer(Point(-3 1),1)@2001-01-01, Cbuffer(Point(-1 1),1)@2001-01-02, Cbuffer(Point(-3 1),1)@2001-01-03)', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT tDwithin(tcbuffer '(Cbuffer(Point(-5 1),1)@2001-01-01, Cbuffer(Point(-2 1),1)@2001-01-02, Cbuffer(Point(-5 1),1)@2001-01-03)', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', 1);
-- With step interpolation a disc holds up to the next instant excluded, and the
-- last one holds at its instant
SELECT tIntersects(tcbuffer 'Interp=Step;[Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(9 1),1)@2001-01-02, Cbuffer(Point(1 1),1)@2001-01-03]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT tDwithin(tcbuffer 'Interp=Step;(Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(4 1),1)@2001-01-02, Cbuffer(Point(9 1),1)@2001-01-03, Cbuffer(Point(9 1),1)@2001-01-04)', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', 1);
-- The M of the geometry an operation is given is not read
SELECT tDwithin(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),2)@2001-01-02]', geometry 'Point M(5 0 7)', 1);
SELECT tTouches(tcbuffer 'Interp=Step;[Cbuffer(Point(-1 1),1)@2001-01-01, Cbuffer(Point(9 1),1)@2001-01-02, Cbuffer(Point(-1 1),1)@2001-01-03]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
-- The instants at which the disc touches the circle and the edges are ordered by
-- halving the intervals of their roots past the digits of a double
SELECT tTouches(geometry 'GeometryCollection(CurvePolygon(CircularString(2 5.5,5 5.5,2 5.5)),Polygon((4 4,8 4,8 6,4 6,4 4)))',
  tcbuffer '[Cbuffer(Point(5.5 9.5),0.5)@2001-01-01, Cbuffer(Point(8.5 1.5),0.5)@2001-01-05, Cbuffer(Point(-0.5 7.5),0.5)@2001-01-09)');

-------------------------------------------------------------------------------

-- Two values that differ do not touch for that
SELECT tTouches(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(2 2),1)@2001-01-03]', tcbuffer '[Cbuffer(Point(50 50),1)@2001-01-02, Cbuffer(Point(70 70),1)@2001-01-04]');
