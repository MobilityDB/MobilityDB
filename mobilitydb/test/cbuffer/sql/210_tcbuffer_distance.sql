-- distance
-------------------------------------------------------------------------------

SELECT round(distance(geometry 'Point(1 0)', cbuffer 'Cbuffer(Point(4 0),0.5)'), 6);
SELECT round(nearestApproachDistance(stbox 'STBOX X((1,-1),(3,1))', cbuffer 'Cbuffer(Point(4 0),0.5)'), 6);
SELECT round(distance(cbuffer 'Cbuffer(Point(4 0),0.5)', geometry 'Point(1 0)'), 6);
SELECT round(nearestApproachDistance(cbuffer 'Cbuffer(Point(4 0),0.5)', stbox 'STBOX X((1,-1),(3,1))'), 6);
SELECT round(stbox 'STBOX X((1,-1),(3,1))' |=| cbuffer 'Cbuffer(Point(4 0),0.5)', 6);
SELECT round(cbuffer 'Cbuffer(Point(4 0),0.5)' |=| stbox 'STBOX X((1,-1),(3,1))', 6);
SELECT round(distance(cbuffer 'Cbuffer(Point(0 0),0.5)', cbuffer 'Cbuffer(Point(3 4),0.5)'), 6);

SELECT round(geometry 'Point(1 0)' <-> cbuffer 'Cbuffer(Point(4 0),0.5)', 6);
\set VERBOSITY terse
SELECT round(stbox 'STBOX X((1,-1),(3,1))' <-> cbuffer 'Cbuffer(Point(4 0),0.5)', 6);
\set VERBOSITY default
SELECT round(cbuffer 'Cbuffer(Point(4 0),0.5)' <-> geometry 'Point(1 0)', 6);
\set VERBOSITY terse
SELECT round(cbuffer 'Cbuffer(Point(4 0),0.5)' <-> stbox 'STBOX X((1,-1),(3,1))', 6);
\set VERBOSITY default
SELECT round(cbuffer 'Cbuffer(Point(0 0),0.5)' <-> cbuffer 'Cbuffer(Point(3 4),0.5)', 6);

-- The radii cover the gap between the centres, so the distance is zero
SELECT round(cbuffer 'Cbuffer(Point(0 0),3)' <-> cbuffer 'Cbuffer(Point(3 4),3)', 6);
SELECT round(cbuffer 'Cbuffer(Point(0 0),0)' <-> cbuffer 'Cbuffer(Point(0 0),0)', 6);
SELECT round(cbuffer 'SRID=5676;Cbuffer(Point(0 0),0.5)' <->
  cbuffer 'SRID=5676;Cbuffer(Point(3 4),0.5)', 6);
SELECT round(geometry 'Point empty' <-> cbuffer 'Cbuffer(Point(4 0),0.5)', 6);
-- A null argument answers null
SELECT distance(NULL::geometry, cbuffer 'Cbuffer(Point(4 0),0.5)');
SELECT distance(geometry 'Point(1 0)', NULL::cbuffer);
SELECT distance(NULL::cbuffer, geometry 'Point(1 0)');
SELECT distance(cbuffer 'Cbuffer(Point(4 0),0.5)', NULL::geometry);
SELECT NULL::geometry <-> cbuffer 'Cbuffer(Point(4 0),0.5)';
SELECT cbuffer 'Cbuffer(Point(4 0),0.5)' <-> NULL::geometry;

-------------------------------------------------------------------------------
-- tDistance
-------------------------------------------------------------------------------

SELECT round(geometry 'Point(1 1)' <-> tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01', 6);
SELECT round(geometry 'Point(1 1)' <-> tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}', 6);
SELECT round(geometry 'Point(1 1)' <-> tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]', 6);
SELECT round(geometry 'Point(1 1)' <-> tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}', 6);

SELECT round(geometry 'Point empty' <-> tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01', 6);
SELECT round(geometry 'Point empty' <-> tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}', 6);
SELECT round(geometry 'Point empty' <-> tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]', 6);
SELECT round(geometry 'Point empty' <-> tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}', 6);

SELECT round(cbuffer 'Cbuffer(Point(1 1), 0.2)' <-> tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01', 6);
SELECT round(cbuffer 'Cbuffer(Point(1 1), 0.2)' <-> tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}', 6);
SELECT round(cbuffer 'Cbuffer(Point(1 1), 0.2)' <-> tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]', 6);
SELECT round(cbuffer 'Cbuffer(Point(1 1), 0.2)' <-> tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}', 6);

SELECT round(tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01' <-> cbuffer 'Cbuffer(Point(1 1), 0.2)', 6);
SELECT round(tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}' <-> cbuffer 'Cbuffer(Point(1 1), 0.2)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]' <-> cbuffer 'Cbuffer(Point(1 1), 0.2)', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}' <-> cbuffer 'Cbuffer(Point(1 1), 0.2)', 6);

SELECT round(tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01' <-> geometry 'Point(1 1)', 6);
SELECT round(tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}' <-> geometry 'Point(1 1)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]' <-> geometry 'Point(1 1)', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}' <-> geometry 'Point(1 1)', 6);

-- A buffer whose radius grows past a point: the distance turns only at its
-- minimum, and the point and the circular buffer of radius zero at the same
-- place answer the same instants
SELECT round(tcbuffer '[Cbuffer(Point(4 4), 2)@2001-01-01, Cbuffer(Point(16 15), 5)@2001-01-04]' <-> geometry 'Point(14 3)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(4 4), 2)@2001-01-01, Cbuffer(Point(16 15), 5)@2001-01-04]' <-> cbuffer 'Cbuffer(Point(14 3), 0)', 6);
-- A buffer whose radius shrinks: the companion root of the squared equation
-- lies past the minimum, where the distance rises
SELECT round(tcbuffer '[Cbuffer(Point(4 4), 5)@2001-01-01, Cbuffer(Point(16 15), 2)@2001-01-04]' <-> geometry 'Point(14 3)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(4 4), 5)@2001-01-01, Cbuffer(Point(16 15), 2)@2001-01-04]' <-> cbuffer 'Cbuffer(Point(14 3), 0)', 6);
-- A buffer passing over a point: the distance is zero from the instant the
-- disc reaches the point to the instant it leaves it
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-03]' <-> geometry 'Point(5 0)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-03]' <-> cbuffer 'Cbuffer(Point(5 0), 0)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 3)@2001-01-03]' <-> geometry 'Point(5 0)', 6);

SELECT round(tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01' <-> geometry 'Point empty', 6);
SELECT round(tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}' <-> geometry 'Point empty', 6);
SELECT round(tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]' <-> geometry 'Point empty', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}' <-> geometry 'Point empty', 6);

SELECT round(tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01' <-> tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01', 6);
SELECT round(tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}' <-> tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01', 6);
SELECT round(tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]' <-> tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}' <-> tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01', 6);
SELECT round(tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01' <-> tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}', 6);
SELECT round(tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}' <-> tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}', 6);
SELECT round(tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]' <-> tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}' <-> tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}', 6);
SELECT round(tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01' <-> tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]', 6);
SELECT round(tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}' <-> tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]', 6);
SELECT round(tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]' <-> tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}' <-> tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]', 6);
SELECT round(tcbuffer 'Cbuffer(Point(1 1), 0.5)@2001-01-01' <-> tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}', 6);
SELECT round(tcbuffer '{Cbuffer(Point(1 1), 0.3)@2001-01-01, Cbuffer(Point(1 1), 0.5)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03}' <-> tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}', 6);
SELECT round(tcbuffer '[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03]' <-> tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}' <-> tcbuffer '{[Cbuffer(Point(1 1), 0.2)@2001-01-01, Cbuffer(Point(1 1), 0.4)@2001-01-02, Cbuffer(Point(1 1), 0.5)@2001-01-03], [Cbuffer(Point(2 2), 0.6)@2001-01-04, Cbuffer(Point(2 2), 0.6)@2001-01-05]}', 6);

-- A linear and a step operand: the distance is least where the linear buffer
-- passes the step one, as it is against a linear operand
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 0.1)@2001-01-01, Cbuffer(Point(2 0), 0.1)@2001-01-03]' <-> tcbuffer 'Interp=Step;[Cbuffer(Point(1 1), 0.1)@2001-01-01, Cbuffer(Point(1 1), 0.1)@2001-01-03]', 6);
SELECT round(tcbuffer 'Interp=Step;[Cbuffer(Point(1 1), 0.1)@2001-01-01, Cbuffer(Point(1 1), 0.1)@2001-01-03]' <-> tcbuffer '[Cbuffer(Point(0 0), 0.1)@2001-01-01, Cbuffer(Point(2 0), 0.1)@2001-01-03]', 6);
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 0.1)@2001-01-01, Cbuffer(Point(2 0), 0.1)@2001-01-03]' <-> tcbuffer '[Cbuffer(Point(1 1), 0.1)@2001-01-01, Cbuffer(Point(1 1), 0.1)@2001-01-03]', 6);

-------------------------------------------------------------------------------
-- Temporal distance to a non-point geometry: the full geometry is decomposed
-- into its boundary edges, not collapsed to its minimum bounding circle. Every
-- assertion cross-checks the kernel against an INDEPENDENT oracle -- either
-- PostGIS ST_Distance from the sampled centre to the geometry minus the sampled
-- radius, or the already-native nearestApproachDistance/minDistance kernel.
-------------------------------------------------------------------------------

-- A long thin rectangle: its minimum bounding circle has radius about 50
-- centred near (50, 0.5), which encloses the point below even though it is
-- far from the polygon's own boundary (true distance 8.5)
SELECT round(startValue(tcbuffer 'Cbuffer(Point(2 10), 0.5)@2001-01-01' <-> geometry 'Polygon((0 0,100 0,100 1,0 1,0 0))')::numeric, 6);
SELECT round((ST_Distance('Point(2 10)'::geometry, 'Polygon((0 0,100 0,100 1,0 1,0 0))'::geometry) - 0.5)::numeric, 6);

-- A concave L-shaped polygon: the centre sits in the missing corner, close to
-- the notch but far from the bounding circle boundary
SELECT round(startValue(tcbuffer 'Cbuffer(Point(2 7), 0.3)@2001-01-01' <-> geometry 'Polygon((0 0,10 0,10 10,5 10,5 5,0 5,0 0))')::numeric, 6);
SELECT round(GREATEST(ST_Distance('Point(2 7)'::geometry, 'Polygon((0 0,10 0,10 10,5 10,5 5,0 5,0 0))'::geometry) - 0.3, 0)::numeric, 6);

-- A linestring: the bounding-circle composition would measure to the chord's
-- circle rather than the line itself
SELECT round(startValue(tcbuffer 'Cbuffer(Point(50 20), 1)@2001-01-01' <-> geometry 'Linestring(0 0,100 0)')::numeric, 6);
SELECT round((ST_Distance('Point(50 20)'::geometry, 'Linestring(0 0,100 0)'::geometry) - 1)::numeric, 6);

-- A polygon with a hole: the buffer sits inside the hole, closer to the
-- inner ring than the outer bounding circle would suggest
SELECT round(startValue(tcbuffer 'Cbuffer(Point(5 5), 0.2)@2001-01-01' <-> geometry 'Polygon((-10 -10,-10 20,20 20,20 -10,-10 -10),(0 0,10 0,10 10,0 10,0 0))')::numeric, 6);
SELECT round((ST_Distance('Point(5 5)'::geometry, 'Polygon((-10 -10,-10 20,20 20,20 -10,-10 -10),(0 0,10 0,10 10,0 10,0 0))'::geometry) - 0.2)::numeric, 6);

-- A multipolygon: the centre sits in the gap between the two components
SELECT round(startValue(tcbuffer 'Cbuffer(Point(5 15), 0.4)@2001-01-01' <-> geometry 'Multipolygon(((0 0,10 0,10 10,0 10,0 0)),((0 20,10 20,10 30,0 30,0 20)))')::numeric, 6);
SELECT round(GREATEST(ST_Distance('Point(5 15)'::geometry, 'Multipolygon(((0 0,10 0,10 10,0 10,0 0)),((0 20,10 20,10 30,0 30,0 20)))'::geometry) - 0.4, 0)::numeric, 6);

-- A moving buffer with a growing radius sweeping through a polygon interior,
-- exercising the interior-crossing (zero-clamp) turning points. The minimum
-- of the temporal distance must equal the analytic nearest-approach distance,
-- computed by the independent nad_tcbuffer_geo kernel.
SELECT round(minValue(tcbuffer '[Cbuffer(Point(-10 5), 0.2)@2001-01-01, Cbuffer(Point(20 5), 1.5)@2001-01-02]' <-> geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))')::numeric, 6);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(-10 5), 0.2)@2001-01-01, Cbuffer(Point(20 5), 1.5)@2001-01-02]', geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))')::numeric, 6);

-- An interior extremum away from the segment's own endpoints: a buffer that
-- passes near, but not through, a polygon corner
SELECT round(minValue(tcbuffer '[Cbuffer(Point(-5 -5), 0.3)@2001-01-01, Cbuffer(Point(15 15), 0.3)@2001-01-02]' <-> geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))')::numeric, 6);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(-5 -5), 0.3)@2001-01-01, Cbuffer(Point(15 15), 0.3)@2001-01-02]', geometry 'Polygon((0 0,10 0,10 10,0 10,0 0))')::numeric, 6);

-- A buffer whose radius changes is nearest a point inside its segment, and the
-- answer is the double nearest the exact least: 6 sqrt(6) / 5 - 1 for a radius
-- growing from 0 to 2, sqrt(1599) / 40 - 1/2 for one growing from 0.25 to 0.75
SELECT nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 3), 0)@2001-01-01, Cbuffer(Point(10 3), 2)@2001-01-02]', geometry 'Point(5 0)') = 1.9393876913398138;
SELECT nearestApproachDistance(tcbuffer '[Cbuffer(Point(-10 1), 0.25)@2001-01-01, Cbuffer(Point(10 1), 0.75)@2001-01-02]', geometry 'Point(0 0)') = 0.49968745115661023;
-- A radius growing from 0 to 1 on a path from (6 -3) to (-7 -3) against the
-- point (-1 -8) is nearest at (5 sqrt(168) - 7) / 13 = 4.4467, and so in
-- units of 2^-1074, where the gap between doubles is 2^-1074 and its half no
-- double: 4 units, 2e-323
SELECT nearestApproachDistance(tcbuffer '[Cbuffer(Point(6 -3), 0)@2001-01-01, Cbuffer(Point(-7 -3), 1)@2001-01-02]', geometry 'Point(-1 -8)') = 4.446723614159892;
SELECT nearestApproachDistance(tcbuffer '[Cbuffer(Point(3e-323 -1.5e-323), 0)@2001-01-01, Cbuffer(Point(-3.5e-323 -1.5e-323), 5e-324)@2001-01-02]', geometry 'Point(-5e-324 -4e-323)') = 2e-323;

-- A circular-arc geometry stays arc-exact, sharing the edge decomposition of
-- the already arc-exact nad_tcbuffer_geo kernel
SELECT round(minValue(tcbuffer 'Cbuffer(Point(0 8), 1)@2001-01-01' <-> geometry 'CircularString(5 0, 0 5, -5 0)')::numeric, 6);
SELECT round(nearestApproachDistance(tcbuffer 'Cbuffer(Point(0 8), 1)@2001-01-01', geometry 'CircularString(5 0, 0 5, -5 0)')::numeric, 6);

-- Discrete, step, and sequence-set dispatch against a non-point geometry:
-- every instant is a stationary disc, so there is no interior turning point
SELECT round(tcbuffer '{Cbuffer(Point(2 10), 0.5)@2001-01-01, Cbuffer(Point(50 20), 1)@2001-01-02}' <-> geometry 'Polygon((0 0,100 0,100 1,0 1,0 0))', 6);
SELECT round(tcbuffer 'Interp=Step;[Cbuffer(Point(2 10), 0.5)@2001-01-01, Cbuffer(Point(50 20), 1)@2001-01-02]' <-> geometry 'Polygon((0 0,100 0,100 1,0 1,0 0))', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(2 10), 0.5)@2001-01-01, Cbuffer(Point(3 10), 0.5)@2001-01-02], [Cbuffer(Point(50 20), 1)@2001-01-03, Cbuffer(Point(51 20), 1)@2001-01-04]}' <-> geometry 'Polygon((0 0,100 0,100 1,0 1,0 0))', 6);

-------------------------------------------------------------------------------
-- nearestApproachInstant
-------------------------------------------------------------------------------

-- Every overload, against a buffer sweeping from (0 0) to (4 0). Each probe is
-- placed so that a single instant attains the minimum.
SELECT asText(nearestApproachInstant(geometry 'Point(2 3)', tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]'));
SELECT asText(nearestApproachInstant(cbuffer 'Cbuffer(Point(4 9), 0.7)', tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]'));
SELECT asText(nearestApproachInstant(tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]', geometry 'Point(2 3)'));
SELECT asText(nearestApproachInstant(tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]', cbuffer 'Cbuffer(Point(4 9), 0.7)'));
SELECT asText(nearestApproachInstant(
  tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]',
  tcbuffer '[Cbuffer(Point(0 9), 0.5)@2001-01-01, Cbuffer(Point(4 1), 0.5)@2001-01-05]'));

-- The instant answers the same minimisation the distance reports, so measuring
-- the distance at the instant it names gives the distance itself. Taken on the
-- centreline against the circle's defining vertices, the buffer probe would
-- instead name x = 3.3, the probe radius subtracted along x.
WITH d(a, b) AS (
  SELECT nearestApproachDistance(nearestApproachInstant(t, p), p),
         nearestApproachDistance(t, p)
  FROM (SELECT tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]' AS t,
               cbuffer 'Cbuffer(Point(4 9), 0.7)' AS p) v)
SELECT a = b FROM d;
-- The two argument orders name the same instant
SELECT nearestApproachInstant(tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]', cbuffer 'Cbuffer(Point(4 9), 0.7)')
     = nearestApproachInstant(cbuffer 'Cbuffer(Point(4 9), 0.7)', tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]');

-------------------------------------------------------------------------------


-- Analytic nearest approach distance (|=| and nearestApproachDistance):
-- polygons, lines, holes, multi, containing polygon (interior ray-cast),
-- and a curved type (exact traversed-area fallback)
SELECT round(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01' |=| geometry 'Polygon((5 5,5 8,8 8,8 5,5 5))', 6);
SELECT round(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01' |=| geometry 'Polygon((-3 -3,-3 3,3 3,3 -3,-3 -3))', 6);
SELECT round(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01' |=| geometry 'Polygon((-10 -10,-10 10,10 10,10 -10,-10 -10))', 6);
SELECT round(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01' |=| geometry 'Linestring(4 -3,4 6)', 6);
SELECT round(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01' |=| geometry 'Circularstring(5 0,7 2,9 0)', 6);
-- Circular-arc input: on-span bulge, non-vertex arc interior (discriminates native
-- arc-exact from a stroked linearization), off-span endpoint, inside-circle, and moving
SELECT round(tcbuffer 'Cbuffer(Point(0 8), 1)@2001-01-01' |=| geometry 'CircularString(5 0, 0 5, -5 0)', 6);
SELECT round(tcbuffer 'Cbuffer(Point(3 8), 1)@2001-01-01' |=| geometry 'CircularString(5 0, 0 5, -5 0)', 6);
SELECT round(tcbuffer 'Cbuffer(Point(0 -10), 1)@2001-01-01' |=| geometry 'CircularString(5 0, 0 5, -5 0)', 6);
SELECT round(tcbuffer 'Cbuffer(Point(0 0), 5)@2001-01-01' |=| geometry 'CircularString(5 0, 0 5, -5 0)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(0 8), 1)@2001-01-01, Cbuffer(Point(0 5), 1)@2001-01-02]' |=| geometry 'CircularString(5 0, 0 5, -5 0)', 6);
-- Compound curve (arc chained to a line) and multi curve: the arc components are
-- decomposed arc-exactly (a value matching the arc-only case proves native, not
-- a stroked linearization), and the line components are walked too (line nearer than arc)
SELECT round(tcbuffer 'Cbuffer(Point(3 8), 1)@2001-01-01' |=| geometry 'CompoundCurve(CircularString(5 0, 0 5, -5 0),(-5 0, -5 -8))', 6);
SELECT round(tcbuffer 'Cbuffer(Point(-8 -4), 1)@2001-01-01' |=| geometry 'CompoundCurve(CircularString(5 0, 0 5, -5 0),(-5 0, -5 -8))', 6);
SELECT round(tcbuffer 'Cbuffer(Point(8 6), 1)@2001-01-01' |=| geometry 'MultiCurve((6 6, 10 10),CircularString(5 0, 0 5, -5 0))', 6);
-- Curve polygon (arc ring, a disk of radius 5 at the origin): a centre inside
-- the arc ring gives distance 0 (arc-aware interior ray cast), and an outside
-- centre measures to the arc boundary exactly (non-vertex, unreachable by
-- stroking)
SELECT round(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01' |=| geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', 6);
SELECT round(tcbuffer 'Cbuffer(Point(4 4), 0.3)@2001-01-01' |=| geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', 6);
-- A disc of constant radius moving against an arc is answered exactly: a
-- point crossing the whole circle on the diameter from (-2 0) to (2 0), the
-- disc it bounds, or its upper half meets it, at 0, and a disc of radius 0.1
-- passing above it is at the double nearest the distance of its path to the
-- circle less its radius
SELECT tcbuffer '[Cbuffer(Point(-3 0.7), 0)@2001-01-01, Cbuffer(Point(3 1.25), 0)@2001-01-02]' |=| geometry 'CircularString(-2 0, 2 0, -2 0)' = 0;
SELECT tcbuffer '[Cbuffer(Point(-3 0.7), 0)@2001-01-01, Cbuffer(Point(3 1.25), 0)@2001-01-02]' |=| geometry 'CurvePolygon(CircularString(-2 0, 2 0, -2 0))' = 0;
SELECT tcbuffer '[Cbuffer(Point(-3 0.7), 0)@2001-01-01, Cbuffer(Point(3 1.25), 0)@2001-01-02]' |=| geometry 'CircularString(-2 0, 0 2, 2 0)' = 0;
SELECT tcbuffer '[Cbuffer(Point(-5 2.1), 0.1)@2001-01-01, Cbuffer(Point(5 2.2), 0.1)@2001-01-02]' |=| geometry 'CircularString(-2 0, 2 0, -2 0)' = 0.04989250806182831;
SELECT tcbuffer '[Cbuffer(Point(-5 2.1), 0.1)@2001-01-01, Cbuffer(Point(5 2.2), 0.1)@2001-01-02]' |=| geometry 'CircularString(-2 0, 0 2, 2 0)' = 0.04989250806182831;
-- An arc whose doubled area is below the least double is read as the arc:
-- a point and a disc of radius 1e-301 passing above the upper half of a
-- circle of radius 1e-300 are at the double nearest their distance to it
SELECT tcbuffer '[Cbuffer(Point(2e-300 5e-301), 0)@2001-01-01, Cbuffer(Point(5e-301 2e-300), 0)@2001-01-02]' |=| geometry 'CircularString(-1e-300 0, 0 1e-300, 1e-300 0)' = 7.677669529663689e-301;
SELECT tcbuffer '[Cbuffer(Point(2e-300 5e-301), 1e-301)@2001-01-01, Cbuffer(Point(5e-301 2e-300), 1e-301)@2001-01-02]' |=| geometry 'CircularString(-1e-300 0, 0 1e-300, 1e-300 0)' = 6.677669529663688e-301;
-- An arc whose points span binades, so that their differences round, is
-- read on its own circle: a point 10 above the chord of an arc through
-- (1 1), (2^60 0) and (-1 1), centred at (0, 1 - 2^119), is 9.25 from it,
-- as a point is from the arc through (1 1), (4 0) and (-1 1) at unit scale
SELECT tcbuffer 'Cbuffer(Point(576460752303423488 10), 0)@2001-01-01' |=| geometry 'CircularString(1 1, 1152921504606846976 0, -1 1)' = 9.25;
SELECT tcbuffer 'Cbuffer(Point(2 1), 0)@2001-01-01' |=| geometry 'CircularString(1 1, 4 0, -1 1)' = 0.18395350293677146;
-- The arcs of the region within a subnormal distance of a disc of subnormal
-- radius keep their middle points on their circles: a point passing at about
-- 9.4e-310 from a disc of radius 2.6e-310 is within 6.5e-311 of it at no time
SELECT tDwithin(tcbuffer '[Cbuffer(Point(6.3501789940115566e-310 3.4217674429224339e-309),0)@2001-01-01, Cbuffer(Point(2.4009712129209997e-309 -1.2258654090596588e-309),0)@2001-01-02]', geometry 'CURVEPOLYGON(CIRCULARSTRING(2.2978668021204741e-309 1.7295963292999742e-309,2.8193684877080994e-309 1.7295963292999742e-309,2.2978668021204741e-309 1.7295963292999742e-309))', 6.5187710698453166e-311);
SELECT round(geometry 'Polygon((5 5,5 8,8 8,8 5,5 5))' |=| tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01', 6);
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 2)@2001-01-02, Cbuffer(Point(10 10), 1)@2001-01-03]' |=| geometry 'Polygon((20 20,20 24,24 24,24 20,20 20))', 6);
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 2)@2001-01-02, Cbuffer(Point(10 10), 1)@2001-01-03]' |=| geometry 'Linestring(20 -5,20 20)', 6);
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 2)@2001-01-02, Cbuffer(Point(10 10), 1)@2001-01-03]' |=| geometry 'Multipolygon(((200 200,200 210,210 210,210 200,200 200)),((9 -1,9 1,12 1,12 -1,9 -1)))', 6);
SELECT round(tcbuffer 'Interp=Step;[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(5 5), 3)@2001-01-02]' |=| geometry 'Polygon((11 -1,11 3,14 3,14 -1,11 -1))', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(4 0), 1)@2001-01-02], [Cbuffer(Point(20 20), 2)@2001-01-03, Cbuffer(Point(25 20), 1)@2001-01-04]}' |=| geometry 'Polygon((-5 -5,-5 15,15 15,15 -5,-5 -5),(0 0,4 0,4 4,0 4,0 0))', 6);
SELECT round(tcbuffer '{[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(4 0), 1)@2001-01-02], [Cbuffer(Point(20 20), 2)@2001-01-03, Cbuffer(Point(25 20), 1)@2001-01-04]}' |=| geometry 'Multilinestring((50 50,60 60),(2 -3,2 9))', 6);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 2)@2001-01-02, Cbuffer(Point(10 10), 1)@2001-01-03]', geometry 'Polygon((11 -1,11 3,14 3,14 -1,11 -1))'), 6);
SELECT round(nearestApproachDistance(geometry 'Linestring(4 -3,4 6)', tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01'), 6);
SELECT round(nearestApproachDistance(tcbuffer '{Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(8 3), 2)@2001-01-02}', geometry 'Multipolygon(((200 200,200 210,210 210,210 200,200 200)),((9 -1,9 1,12 1,12 -1,9 -1)))'), 6);

-- Perpendicular perfect-square crossing: the buffer centre sweeps across the
-- edge's supporting line at an interior projection, so the squared
-- perpendicular distance is a perfect square whose stationarity discriminant
-- rounds to a small negative; the crossing (overlap) instant must still be
-- taken, giving 0 rather than the edge-endpoint distance.
SELECT round(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(141.4213562373095 173.20508075688772), 1)@2001-01-02]' |=| geometry 'Linestring(173.20508075688772 0, 0 141.4213562373095)', 6);

-- A circular buffer as the other argument, in both orders. The distance between
-- two buffers is the distance between their centres less both radii, so centres
-- sqrt(2) apart with radii 0.5 and 0.7 give sqrt(2) - 0.5 - 0.7 = 0.214214
-- exactly, and the two orders of a commutative operation agree.
SELECT round(nearestApproachDistance(tcbuffer 'Cbuffer(Point(0 0), 0.5)@2001-01-01', cbuffer 'Cbuffer(Point(1 1), 0.7)')::numeric, 6);
SELECT round(nearestApproachDistance(cbuffer 'Cbuffer(Point(1 1), 0.7)', tcbuffer 'Cbuffer(Point(0 0), 0.5)@2001-01-01')::numeric, 6);
SELECT nearestApproachDistance(tcbuffer 'Cbuffer(Point(0 0), 0.5)@2001-01-01', cbuffer 'Cbuffer(Point(1 1), 0.7)')
     = nearestApproachDistance(cbuffer 'Cbuffer(Point(1 1), 0.7)', tcbuffer 'Cbuffer(Point(0 0), 0.5)@2001-01-01');
-- A buffer beside the path: the distance is the centre distance less both radii
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]', cbuffer 'Cbuffer(Point(4 9), 0.7)')::numeric, 6);

-- A box carrying a period measures the part of the temporal buffer inside it
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]', stbox 'STBOX XT(((10,-1),(12,1)),[2001-01-01, 2001-01-03])')::numeric, 6);
SELECT round(nearestApproachDistance(stbox 'STBOX XT(((10,-1),(12,1)),[2001-01-01, 2001-01-03])', tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]')::numeric, 6);
-- The same box with no period measures the whole temporal buffer
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]', stbox 'STBOX X((10,-1),(12,1))')::numeric, 6);
-- No part of the temporal buffer is inside the period
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 0.5)@2001-01-01, Cbuffer(Point(4 0), 0.5)@2001-01-05]', stbox 'STBOX XT(((10,-1),(12,1)),[2001-02-01, 2001-02-02])')::numeric, 6);

-- The shortest line against a static circular buffer runs between the two disk
-- boundaries, so its length is the nearest approach distance of the same pair.
-- Reading the disc and the traversed area as polygons measures between two
-- polygonal approximations and answers neither. A disk of radius 1 passing a
-- disk of radius 2 six units away has a nearest approach of 3 at the midpoint,
-- where the line leaves (5 1) and reaches (5 4)
SELECT ST_AsText(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-02]', cbuffer 'Cbuffer(Point(5 6), 2)'));
SELECT round(ST_Length(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-02]', cbuffer 'Cbuffer(Point(5 6), 2)'))::numeric, 6);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-02]', cbuffer 'Cbuffer(Point(5 6), 2)')::numeric, 6);
-- The two argument orders name the same line
SELECT ST_AsText(shortestLine(cbuffer 'Cbuffer(Point(5 6), 2)', tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-02]'));
-- Disks that meet: the line degenerates where the boundary of one reaches the other
SELECT ST_AsText(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 3)@2001-01-01, Cbuffer(Point(10 0), 3)@2001-01-02]', cbuffer 'Cbuffer(Point(5 4), 2)'));
-- A radius that varies over the segment carries the witness off the midpoint,
-- as it does for the nearest approach distance the line must realise
SELECT round(ST_Length(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 5)@2001-01-05]', cbuffer 'Cbuffer(Point(5 6), 0)'))::numeric, 6);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 5)@2001-01-05]', cbuffer 'Cbuffer(Point(5 6), 0)')::numeric, 6);

-------------------------------------------------------------------------------

-- Analytic shortestLine: its length equals the nearest-approach distance;
-- exercises the witness path over polygons, lines, hole, multi, a
-- containing polygon (degenerate) and a curved type (exact fallback)
SELECT geometrytype(shortestLine(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01', geometry 'Polygon((5 5,5 8,8 8,8 5,5 5))'));
SELECT round(ST_Length(shortestLine(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01', geometry 'Polygon((5 5,5 8,8 8,8 5,5 5))'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01', geometry 'Linestring(4 -3,4 6)'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01', geometry 'Polygon((-2 -2,-2 30,30 30,30 -2,-2 -2))'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01', geometry 'Circularstring(5 0,7 2,9 0)'))::numeric, 6);
SELECT round(ST_Length(shortestLine(geometry 'Polygon((5 5,5 8,8 8,8 5,5 5))', tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 2)@2001-01-02, Cbuffer(Point(10 10), 1)@2001-01-03]', geometry 'Polygon((20 20,20 24,24 24,24 20,20 20))'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 2)@2001-01-02, Cbuffer(Point(10 10), 1)@2001-01-03]', geometry 'Multipolygon(((200 200,200 210,210 210,210 200,200 200)),((9 -1,9 1,12 1,12 -1,9 -1)))'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer 'Interp=Step;[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(5 5), 3)@2001-01-02]', geometry 'Polygon((11 -1,11 3,14 3,14 -1,11 -1))'))::numeric, 6);
-- Curved input: the analytic shortest line is arc-exact, so its length equals
-- the arc-exact nearest-approach distance (2.544004, 0, 0.356854 respectively)
SELECT round(ST_Length(shortestLine(tcbuffer 'Cbuffer(Point(3 8), 1)@2001-01-01', geometry 'CircularString(5 0, 0 5, -5 0)'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer 'Cbuffer(Point(0 0), 1)@2001-01-01', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))'))::numeric, 6);

-- The moving shortest line runs between the two disk boundaries, so its length
-- is the nearest approach distance of the same pair rather than the distance of
-- the two centres, which exceeds it by the two radii. The two disks hold a
-- constant separation, so the length is the same wherever the witness is taken
-- and the test does not depend on how equal minima are broken
SELECT round(ST_Length(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-05]', tcbuffer '[Cbuffer(Point(0 6), 2)@2001-01-01, Cbuffer(Point(10 6), 2)@2001-01-05]'))::numeric, 6);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(10 0), 1)@2001-01-05]', tcbuffer '[Cbuffer(Point(0 6), 2)@2001-01-01, Cbuffer(Point(10 6), 2)@2001-01-05]')::numeric, 6);
-- Disks that meet: the line degenerates where the boundary of one reaches the other
SELECT round(ST_Length(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 3)@2001-01-01, Cbuffer(Point(10 0), 3)@2001-01-05]', tcbuffer '[Cbuffer(Point(0 4), 2)@2001-01-01, Cbuffer(Point(10 4), 2)@2001-01-05]'))::numeric, 6);
-- Operands whose time frames do not meet have no nearest approach
SELECT ST_AsText(shortestLine(tcbuffer '[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(1 0), 1)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 6), 2)@2001-01-05, Cbuffer(Point(1 6), 2)@2001-01-06]'));
-- Two moving disks whose closest approach falls INSIDE a segment. One crosses
-- in front of a stationary one six units away, so the gap dips to 6-1-2 = 3 at
-- the midpoint while both endpoints stand sqrt(61)-3 = 4.810250 apart. Reading
-- the endpoints alone reports the larger value and leaves the temporal
-- distance constant
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-05]', tcbuffer '[Cbuffer(Point(5 6),2)@2001-01-01, Cbuffer(Point(5 6),2)@2001-01-05]')::numeric, 6);
SELECT asText(tdistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-05]', tcbuffer '[Cbuffer(Point(5 6),2)@2001-01-01, Cbuffer(Point(5 6),2)@2001-01-05]'), 6);
SELECT asText(nearestApproachInstant(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-05]', tcbuffer '[Cbuffer(Point(5 6),2)@2001-01-01, Cbuffer(Point(5 6),2)@2001-01-05]'));
-- A radius growing over the segment moves the minimiser off the midpoint: with
-- the second radius running 0 to 4 the gap is least at f = 0.761861, where it
-- measures 2.499091 against 2.810250 read at the endpoint
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-05]', tcbuffer '[Cbuffer(Point(5 6),0)@2001-01-01, Cbuffer(Point(5 6),4)@2001-01-05]')::numeric, 6);
-- Disks that keep their separation have no interior minimum to find
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-05]', tcbuffer '[Cbuffer(Point(0 6),2)@2001-01-01, Cbuffer(Point(10 6),2)@2001-01-05]')::numeric, 6);
-- A gap that dips below zero is clamped there by the distance, so the value is
-- flat between the two instants at which the disks meet and those instants, not
-- the minimum, are its breakpoints. One disk passes straight through another,
-- meeting it at f = 0.2 and f = 0.8 of the segment
SELECT asText(tdistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-05]', tcbuffer '[Cbuffer(Point(5 0),2)@2001-01-01, Cbuffer(Point(5 0),2)@2001-01-05]'), 6);
-- Disks that overlap at a bound of the segment and part inside it: the distance
-- is zero until they part, at f = 0.4 against a buffer and at f = 0.3 against a
-- point, and that instant is its breakpoint though the gap has no interior
-- minimum
SELECT asText(tdistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-05]', tcbuffer '[Cbuffer(Point(1 0),2)@2001-01-01, Cbuffer(Point(1 0),2)@2001-01-05]'), 6);
SELECT asText(tdistance(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(10 0),2)@2001-01-02]', cbuffer 'Cbuffer(Point(1 0),0)'), 6);
-- Centres that keep their separation while a radius grows: the gap 2 - 4f
-- reaches zero at f = 0.5, where the disks meet and stay overlapping
SELECT asText(tdistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),5)@2001-01-05]', tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01, Cbuffer(Point(13 0),0)@2001-01-05]'), 6);
-- The same meeting at projected coordinates: the first centre jumps 330 km in
-- 4 seconds and passes 64.9 m from the second, so discs of radius 10 km meet
-- inside a segment whose ends stand 264 km and 26 km apart. The instants at
-- which they meet are those at which the centres, read as temporal points,
-- stand 20 km apart
SELECT asText(tdistance(tcbuffer '[Cbuffer(Point(579857.891 6033318.651),10000)@2025-01-01 16:35:22+01, Cbuffer(Point(907012.682 6077040.908),10000)@2025-01-01 16:35:26+01]', tcbuffer '[Cbuffer(Point(861632.965 6071043.606),10000)@2025-01-01 16:35:21+01, Cbuffer(Point(861552.021 6071027.955),10000)@2025-01-01 16:35:32+01]'), 3);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(579857.891 6033318.651),10000)@2025-01-01 16:35:22+01, Cbuffer(Point(907012.682 6077040.908),10000)@2025-01-01 16:35:26+01]', tcbuffer '[Cbuffer(Point(861632.965 6071043.606),10000)@2025-01-01 16:35:21+01, Cbuffer(Point(861552.021 6071027.955),10000)@2025-01-01 16:35:32+01]')::numeric, 6);
SELECT tDwithin(tgeompoint '[Point(579857.891 6033318.651)@2025-01-01 16:35:22+01, Point(907012.682 6077040.908)@2025-01-01 16:35:26+01]', tgeompoint '[Point(861632.965 6071043.606)@2025-01-01 16:35:21+01, Point(861552.021 6071027.955)@2025-01-01 16:35:32+01]', 20000);
-- A static circular buffer asks the same question as a segment that does not
-- move, so the temporal distance against one carries the same turning point and
-- agrees with the nearest approach distance of the pair
SELECT asText(tdistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),5)@2001-01-05]', cbuffer 'Cbuffer(Point(5 6),0)'), 6);
SELECT round(nearestApproachDistance(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),5)@2001-01-05]', cbuffer 'Cbuffer(Point(5 6),0)')::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer 'Cbuffer(Point(4 4), 0.3)@2001-01-01', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer '{[Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(4 0), 1)@2001-01-02], [Cbuffer(Point(20 20), 2)@2001-01-03, Cbuffer(Point(25 20), 1)@2001-01-04]}', geometry 'Polygon((-5 -5,-5 15,15 15,15 -5,-5 -5),(0 0,4 0,4 4,0 4,0 0))'))::numeric, 6);
SELECT round(ST_Length(shortestLine(tcbuffer '{Cbuffer(Point(0 0), 1)@2001-01-01, Cbuffer(Point(8 3), 2)@2001-01-02}', geometry 'Multipolygon(((200 200,200 210,210 210,210 200,200 200)),((9 -1,9 1,12 1,12 -1,9 -1)))'))::numeric, 6);

-------------------------------------------------------------------------------
-- Set-set minimum distance
-------------------------------------------------------------------------------

-- The distance ignores time: two capsules of radii 1 and 0.5 whose centre
-- lines run 5 apart, crossed on different days, are 5 - 1 - 0.5 apart, and a
-- far buffer in the first set does not lower it
SELECT round(minDistance(
  ARRAY[tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(2 0),1)@2001-01-02]',
    tcbuffer '[Cbuffer(Point(20 20),1)@2001-01-01, Cbuffer(Point(22 20),1)@2001-01-02]'],
  ARRAY[tcbuffer '[Cbuffer(Point(0 5),0.5)@2001-01-03, Cbuffer(Point(2 5),0.5)@2001-01-04]'])::numeric, 6);
-- Buffers whose swept discs overlap are at distance 0
SELECT round(minDistance(
  ARRAY[tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(4 0),1)@2001-01-02]'],
  ARRAY[tcbuffer '[Cbuffer(Point(2 1.5),1)@2001-01-05, Cbuffer(Point(2 3),1)@2001-01-06]'])::numeric, 6);
-- A radius that grows along the segment: the discs of radius 1 and 3 at the
-- ends of a segment from (0 0) to (10 0) against a disc of radius 1 at (10 5),
-- which the end disc of radius 3 reaches within 5 - 3 - 1
SELECT round(minDistance(
  ARRAY[tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),3)@2001-01-02]'],
  ARRAY[tcbuffer 'Cbuffer(Point(10 5),1)@2001-01-03'])::numeric, 6);
-- An empty array has no minimum
SELECT minDistance(ARRAY[]::tcbuffer[], ARRAY[tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01']);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Coordinates near the largest double

-- A distance beyond the largest double raises an error
SELECT distance(cbuffer 'Cbuffer(Point(-1e308 0),1)', geometry 'Point(1e308 0)');
SELECT tcbuffer '[Cbuffer(Point(-1e308 0),1)@2001-01-01, Cbuffer(Point(-1e308 4),1)@2001-01-02]' |=| geometry 'Linestring(1e308 -1,1e308 1)';
SELECT tcbuffer '[Cbuffer(Point(-1e308 0),1)@2001-01-01, Cbuffer(Point(-1e308 4),1)@2001-01-02]' <-> geometry 'Linestring(1e308 -1,1e308 1)';
-- A distance beyond the largest double less a radius within it
SELECT distance(cbuffer 'Cbuffer(Point(-1e308 0),1.5e308)', geometry 'Point(1e308 0)');
SELECT tcbuffer '[Cbuffer(Point(-1e308 0),1.5e308)@2001-01-01, Cbuffer(Point(-1e308 4),1.5e308)@2001-01-02]' |=| geometry 'Linestring(1e308 -1,1e308 1)';
SELECT tcbuffer '[Cbuffer(Point(-1e308 0),1.5e308)@2001-01-01, Cbuffer(Point(-1e308 4),1.5e308)@2001-01-02]' <-> geometry 'Linestring(1e308 -1,1e308 1)';
SELECT ST_AsText(shortestLine(tcbuffer '[Cbuffer(Point(-1e308 0),1.5e308)@2001-01-01, Cbuffer(Point(-1e308 4),1.5e308)@2001-01-02]', geometry 'Linestring(1e308 -1,1e308 1)'));
SELECT getTimestamp(nearestApproachInstant(tcbuffer '[Cbuffer(Point(-1e308 0),1.5e308)@2001-01-01, Cbuffer(Point(-1e308 4),1.5e308)@2001-01-02]', geometry 'Linestring(1e308 -1,1e308 1)'));
-- Centres whose coordinates differ by more than the largest double: the
-- distance turns at the closest approach, at the middle of the segment
SELECT tDistance(tcbuffer '[Cbuffer(Point(-1e308 0),1)@2001-01-01, Cbuffer(Point(1e308 0),1)@2001-01-03]', geometry 'Point(0 5)');

-- Coordinates near 2^-66, read back by 2^66: the distance turns where the
-- growing radius outpaces the approach of the centre, at 01:12:21.763361
-- as at magnitude 1
SELECT round(tDistance(tcbuffer '[Cbuffer(Point(-1.3552527156068805e-19 0),1.3552527156068805e-20)@2001-01-01, Cbuffer(Point(1.3552527156068805e-19 0),4.0657581468206416e-20)@2001-01-03]', geometry 'Point(0 6.776263578034403e-20)') * 7.378697629483821e19, 6);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Coordinates whose products fall below the doubles

-- A disc whose radius changes, moving from (-(1 - 2^-10) 2^-541, 2^500) to
-- ((1 + 2^-10) 2^-541, -2^500), passes the origin at about 2^-551, where a
-- square of its motion falls below the doubles before a larger factor scales
-- it, beside a disc at unit scale whose centre passes the origin at 0.2
SELECT tcbuffer '[Cbuffer(Point(-1.3878675541523647e-163 3.273390607896142e+150),2.409919865102884e-181)@2001-01-01, Cbuffer(Point(1.3905808827039822e-163 -3.273390607896142e+150),1.204959932551442e-181)@2001-01-02]' |=| geometry 'Point(0 0)' > 0,
  tcbuffer '[Cbuffer(Point(-1 0.2),0.1)@2001-01-01, Cbuffer(Point(1 0.2),0.05)@2001-01-02]' |=| geometry 'Point(0 0)' > 0;

-------------------------------------------------------------------------------
-- The nearest approach at the bound a sequence excludes and the next one includes
SELECT tcbuffer '{[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-03), [Cbuffer(Point(10 0),1)@2001-01-03, Cbuffer(Point(10 0),1)@2001-01-05]}' |=| tcbuffer '{[Cbuffer(Point(10 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-03], [Cbuffer(Point(100 0),1)@2001-01-04, Cbuffer(Point(100 0),1)@2001-01-05]}';

-------------------------------------------------------------------------------
-- The nearest approach at a timestamp where two sequences meet: the value is the
-- one of the nearest sequence, also when that one excludes the timestamp
SELECT asText(nearestApproachInstant(tcbuffer '{[Cbuffer(Point(20 0),0.5)@2001-01-01, Cbuffer(Point(20 0),0.5)@2001-01-03], (Cbuffer(Point(5 0),0.5)@2001-01-03, Cbuffer(Point(0 0),0.5)@2001-01-05]}', geometry 'Point(6 0)'));
SELECT asText(nearestApproachInstant(tcbuffer '{[Cbuffer(Point(20 0),0.5)@2001-01-01, Cbuffer(Point(20 0),0.5)@2001-01-03], (Cbuffer(Point(5 0),0.5)@2001-01-03, Cbuffer(Point(0 0),0.5)@2001-01-05]}', tcbuffer '{[Cbuffer(Point(50 0),0.5)@2001-01-01, Cbuffer(Point(50 0),0.5)@2001-01-02, Cbuffer(Point(50 0),0.5)@2001-01-03), [Cbuffer(Point(6 0),0.5)@2001-01-03, Cbuffer(Point(6 0),0.5)@2001-01-05]}'));
SELECT ST_AsText(shortestLine(tcbuffer '{[Cbuffer(Point(20 0),0.5)@2001-01-01, Cbuffer(Point(20 0),0.5)@2001-01-03], (Cbuffer(Point(5 0),0.5)@2001-01-03, Cbuffer(Point(0 0),0.5)@2001-01-05]}', tcbuffer '{[Cbuffer(Point(50 0),0.5)@2001-01-01, Cbuffer(Point(50 0),0.5)@2001-01-02, Cbuffer(Point(50 0),0.5)@2001-01-03), [Cbuffer(Point(6 0),0.5)@2001-01-03, Cbuffer(Point(6 0),0.5)@2001-01-05]}'));

-------------------------------------------------------------------------------
