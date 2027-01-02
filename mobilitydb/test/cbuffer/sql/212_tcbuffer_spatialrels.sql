-------------------------------------------------------------------------------
-- eContains
-------------------------------------------------------------------------------

SELECT eContains(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eContains(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eContains(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eContains(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT eContains(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eContains(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eContains(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eContains(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', cbuffer 'Cbuffer(Point(1 1),0.5)');

SELECT eContains(tcbuffer '[Cbuffer(Point(4 2),0.5)@2001-01-01, Cbuffer(Point(2 4),0.5)@2001-01-02]', geometry 'Linestring(1 1,3 3)');
SELECT eContains(tcbuffer '[Cbuffer(Point(4 2),0.5)@2001-01-01, Cbuffer(Point(2 4),0.5)@2001-01-02]', geometry 'Linestring(1 1,3 3,1 1)');
SELECT eContains(tcbuffer '[Cbuffer(Point(0 1),0.5)@2001-01-01, Cbuffer(Point(4 1),0.5)@2001-01-02]', geometry 'Polygon((1 1,1 3,3 3,3 1,1 1))');
SELECT eContains(tcbuffer '[Cbuffer(Point(1 4),0.5)@2001-01-01, Cbuffer(Point(4 1),0.5)@2001-01-02]', geometry 'Polygon((1 1,1 3,3 3,3 1,1 1))');

-- A hole the disc passes over: it is contained on both sides of the hole, so
-- the ever semantics hold and the always semantics do not, both decided at
-- internal tangencies where the disc starts and stops overlapping the hole
SELECT eContains(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5),(-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
SELECT aContains(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5),(-1 -1,-1 1,1 1,1 -1,-1 -1))', tcbuffer '[Cbuffer(Point(-3 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
-- The disc is contained only strictly inside the segment, at no vertex
SELECT eContains(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5))', tcbuffer '[Cbuffer(Point(-8 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');

-- Curve polygon (arc ring) input, native arc-exact; the ring is the circle of
-- centre (0,0) and radius 5. The disc starts strictly inside and leaves it
SELECT eContains(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
SELECT aContains(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
-- The disc stays strictly inside the ring
SELECT aContains(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
-- Internally tangent disc: covered by the ring but not strictly contained
SELECT eContains(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer 'Cbuffer(Point(4.5 0),0.5)@2001-01-01');

SELECT eContains(tcbuffer 'Cbuffer(Point(1 1),1)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eContains(tcbuffer '[Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(2 2),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
-- Two moving discs with changing radii: the second is outside the first at
-- both ends and inside it in the middle of the segment, where the centres are
-- 0.5 apart with radii 2.5 and 1.5
SELECT eContains(tcbuffer '[Cbuffer(Point(-1 1),3)@2001-01-01, Cbuffer(Point(1 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(-2 3),2)@2001-01-01, Cbuffer(Point(1 -2),1)@2001-01-03]');
SELECT aContains(tcbuffer '[Cbuffer(Point(-1 1),3)@2001-01-01, Cbuffer(Point(1 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(-2 3),2)@2001-01-01, Cbuffer(Point(1 -2),1)@2001-01-03]');
-- A point touching the boundary of the disc at a single instant strictly
-- inside the segment, at the vertex of the gap: covered there and not
-- contained, unless the disc is the point itself
SELECT eContains(cbuffer 'Cbuffer(Point(0 0),1)', tcbuffer '[Cbuffer(Point(-1 1),0)@2001-01-01, Cbuffer(Point(1 1),0)@2001-01-01 00:00:02]');
SELECT eCovers(cbuffer 'Cbuffer(Point(0 0),1)', tcbuffer '[Cbuffer(Point(-1 1),0)@2001-01-01, Cbuffer(Point(1 1),0)@2001-01-01 00:00:02]');
SELECT eContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-01 00:00:02]', tcbuffer '[Cbuffer(Point(-1 1),0)@2001-01-01, Cbuffer(Point(1 1),0)@2001-01-01 00:00:02]');
SELECT eContains(cbuffer 'Cbuffer(Point(0 0),0)', tcbuffer '[Cbuffer(Point(-1 0),0)@2001-01-01, Cbuffer(Point(1 0),0)@2001-01-01 00:00:02]');
-- The contained disc grows past the radius of the container: the relation
-- holds only at the instant the two discs coincide, where the difference of
-- the radii vanishes, rising or falling, and never where the centres are apart
-- there
SELECT eContains(cbuffer 'Cbuffer(Point(0 0),1)', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01, Cbuffer(Point(-2 0),2)@2001-01-01 00:00:02]');
SELECT eContains(cbuffer 'Cbuffer(Point(0 0),1)', tcbuffer '[Cbuffer(Point(-2 0),2)@2001-01-01, Cbuffer(Point(2 0),0)@2001-01-01 00:00:02]');
SELECT eContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-01 00:00:02]', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01, Cbuffer(Point(-2 0),2)@2001-01-01 00:00:02]');
SELECT eCovers(cbuffer 'Cbuffer(Point(0 0),1)', tcbuffer '[Cbuffer(Point(2 0.5),0)@2001-01-01, Cbuffer(Point(-2 0.5),2)@2001-01-01 00:00:02]');
-- Decided next to a bound the period excludes: contained right after the
-- excluded start, and not right before the excluded end
SELECT eContains(cbuffer 'Cbuffer(Point(0 0),1)', tcbuffer '(Cbuffer(Point(0 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-01 00:00:02]');
SELECT aContains(cbuffer 'Cbuffer(Point(0 0),1)', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-01 00:00:02)');
SELECT aContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-01 00:00:02]', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01, Cbuffer(Point(3 0),0)@2001-01-01 00:00:02)');

-- A multipart geometry is contained only when every one of its parts is. The
-- disc of radius 1 sweeps the strip between (-5 0) and (5 0), which contains
-- the parts near the origin and none of the far ones
SELECT aContains(tcbuffer '[Cbuffer(Point(-5 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', geometry 'MultiPoint(0 0,0.5 0.5)');
SELECT aContains(tcbuffer '[Cbuffer(Point(-5 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', geometry 'MultiPoint(0 0,100 100)');

/* Errors */
SELECT eContains(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=3812;Point(1 1)');

-------------------------------------------------------------------------------
-- eCovers
-------------------------------------------------------------------------------

SELECT eCovers(cbuffer 'Cbuffer(Point(1 1),1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eCovers(cbuffer 'Cbuffer(Point(1 1),1)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eCovers(cbuffer 'Cbuffer(Point(1 1),1)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eCovers(cbuffer 'Cbuffer(Point(1 1),1)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT eCovers(tcbuffer 'Cbuffer(Point(1 1),1)@2001-01-01', cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eCovers(tcbuffer '{Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(2 2),1)@2001-01-02, Cbuffer(Point(1 1),1)@2001-01-03}', cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(2 2),1)@2001-01-02, Cbuffer(Point(1 1),1)@2001-01-03]', cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eCovers(tcbuffer '{[Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(2 2),1)@2001-01-02, Cbuffer(Point(1 1),1)@2001-01-03],[Cbuffer(Point(3 3),1)@2001-01-04, Cbuffer(Point(3 3),1)@2001-01-05]}', cbuffer 'Cbuffer(Point(1 1),0.5)');

SELECT eCovers(tcbuffer 'Cbuffer(Point(1 1),1)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eCovers(tcbuffer '[Cbuffer(Point(1 1),1)@2001-01-01, Cbuffer(Point(2 2),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
-- Covered in the middle of the segment only
SELECT eCovers(tcbuffer '[Cbuffer(Point(-1 1),3)@2001-01-01, Cbuffer(Point(1 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(-2 3),2)@2001-01-01, Cbuffer(Point(1 -2),1)@2001-01-03]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(-1 1),3)@2001-01-01, Cbuffer(Point(1 0),2)@2001-01-03]', tcbuffer '[Cbuffer(Point(-2 3),2)@2001-01-01, Cbuffer(Point(1 -2),1)@2001-01-03]');
-- Covered only at a bound of the common period that the period excludes, and
-- not covered right after a lower bound that it excludes
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-02)', tcbuffer '[Cbuffer(Point(5 0),1)@2001-01-01, Cbuffer(Point(1 0),1)@2001-01-02)');
SELECT eContains(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-02)', tcbuffer '[Cbuffer(Point(5 0),1)@2001-01-01, Cbuffer(Point(1 0),1)@2001-01-02)');
SELECT eCovers(tcbuffer '(Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-02]', tcbuffer '(Cbuffer(Point(1 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]');
SELECT aCovers(tcbuffer '(Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-02]', tcbuffer '(Cbuffer(Point(4 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
SELECT aContains(tcbuffer '(Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-02]', tcbuffer '(Cbuffer(Point(4 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 0),2)@2001-01-01, Cbuffer(Point(0 0),2)@2001-01-02]', tcbuffer '[Cbuffer(Point(5 0),1)@2001-01-01, Cbuffer(Point(1 0),1)@2001-01-02]');

-- Curve polygon (arc ring) input, native arc-exact; the ring is the circle of
-- centre (0,0) and radius 5. The internally tangent disc is covered but not
-- strictly contained, unlike the eContains case above
SELECT eCovers(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer 'Cbuffer(Point(4.5 0),0.5)@2001-01-01');
SELECT eCovers(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
SELECT aCovers(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');

-- A multipart geometry is covered only when every one of its parts is. The
-- disc of radius 1 sweeps the strip between (-5 0) and (5 0), which covers the
-- parts near the origin and none of the far ones
SELECT eCovers(tcbuffer '[Cbuffer(Point(-5 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', geometry 'MultiPoint(0 0,0.5 0.5)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(-5 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', geometry 'MultiPoint(0 0,100 100)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(-5 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', geometry 'MultiLinestring((-1 0,1 0),(100 100,101 101))');
SELECT eCovers(tcbuffer '[Cbuffer(Point(-5 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', geometry 'GeometryCollection(Point(0 0),Linestring(100 100,101 101))');
SELECT aCovers(tcbuffer '[Cbuffer(Point(-5 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', geometry 'MultiPoint(0 0,100 100)');

/* Errors */
SELECT eCovers(tcbuffer 'Cbuffer(Point(1 1),1)@2001-01-01', geometry 'SRID=3812;Point(1 1)');

-------------------------------------------------------------------------------
-- eDisjoint
-------------------------------------------------------------------------------

SELECT eDisjoint(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eDisjoint(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eDisjoint(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eDisjoint(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT eDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eDisjoint(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eDisjoint(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eDisjoint(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}',  cbuffer 'Cbuffer(Point(1 1),0.5)');

-- Ever and always disjoint and intersects with a static circular buffer. The
-- radius is the double below sqrt(2)/2, so the two discs, sqrt(2) apart, do
-- not meet
SELECT eDisjoint(tcbuffer '[Cbuffer(Point(0 0),0.70710678118654746)@2001-01-01, Cbuffer(Point(0 0),0.70710678118654746)@2001-01-02]', cbuffer 'Cbuffer(Point(1 1),0.70710678118654746)');
SELECT aDisjoint(tcbuffer '[Cbuffer(Point(0 0),0.70710678118654746)@2001-01-01, Cbuffer(Point(0 0),0.70710678118654746)@2001-01-02]', cbuffer 'Cbuffer(Point(1 1),0.70710678118654746)');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(0 0),0.70710678118654746)@2001-01-01, Cbuffer(Point(0 0),0.70710678118654746)@2001-01-02]', cbuffer 'Cbuffer(Point(1 1),0.70710678118654746)');
SELECT aIntersects(tcbuffer '[Cbuffer(Point(0 0),0.70710678118654746)@2001-01-01, Cbuffer(Point(0 0),0.70710678118654746)@2001-01-02]', cbuffer 'Cbuffer(Point(1 1),0.70710678118654746)');
SELECT eDisjoint(cbuffer 'Cbuffer(Point(1 1),0.70710678118654746)', tcbuffer 'Cbuffer(Point(0 0),0.70710678118654746)@2001-01-01');
SELECT aIntersects(cbuffer 'Cbuffer(Point(1 1),0.70710678118654746)', tcbuffer 'Cbuffer(Point(0 0),0.70710678118654746)@2001-01-01');
-- The disc meets the static one in the middle of the segment only
SELECT eDisjoint(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', cbuffer 'Cbuffer(Point(5 1.5),1)');
SELECT aDisjoint(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', cbuffer 'Cbuffer(Point(5 1.5),1)');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', cbuffer 'Cbuffer(Point(5 1.5),1)');
SELECT aIntersects(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', cbuffer 'Cbuffer(Point(5 1.5),1)');
SELECT eDisjoint(cbuffer 'Cbuffer(Point(5 1.5),1)', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]');
SELECT aIntersects(cbuffer 'Cbuffer(Point(5 1.5),1)', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]');
-- The boxes are apart
SELECT eDisjoint(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', cbuffer 'Cbuffer(Point(20 20),1)');
SELECT aIntersects(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', cbuffer 'Cbuffer(Point(20 20),1)');

-- Curved input, native arc-exact; the curve polygon ring is the circle of
-- centre (0,0) and radius 5. The disc starts inside the ring and exits it
SELECT eDisjoint(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
-- The disc stays inside the ring
SELECT eDisjoint(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
-- The disc stays outside the ring
SELECT aDisjoint(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(8 0),0.5)@2001-01-01, Cbuffer(Point(8 8),0.5)@2001-01-03]');
-- Circular arc, off-span: the disc meets the full circle but not the arc
SELECT aDisjoint(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(5 -3),0.5)@2001-01-01, Cbuffer(Point(5 -1),0.5)@2001-01-03]');

/* Errors */
SELECT eDisjoint(geometry 'SRID=3812;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=3812;Point(1 1)');

-------------------------------------------------------------------------------
-- eIntersects
-------------------------------------------------------------------------------

------------------------
-- Geo x Temporal
------------------------

SELECT eIntersects(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eIntersects(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eIntersects(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eIntersects(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

------------------------
-- Temporal x Geo
------------------------
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}',  cbuffer 'Cbuffer(Point(1 1),0.5)');

------------------------
-- Temporal x Temporal
------------------------
-- Temporal x Instant
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
-- Temporal x Discrete Sequence
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
-- Temporal x Continuous Sequence
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
-- Temporal x SequenceSet
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');
SELECT eIntersects(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');
SELECT eIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');
-- Two discs apart at both instants that meet in between, their centres 1.5 apart at mid-day
SELECT eIntersects(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(5 1.5),1)@2001-01-01, Cbuffer(Point(5 1.5),1)@2001-01-02]');
SELECT aDisjoint(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(5 1.5),1)@2001-01-01, Cbuffer(Point(5 1.5),1)@2001-01-02]');
-- The growing disc is outside the constant one at the start, and enters it
-- inside the first microsecond: they do not always intersect
SELECT aIntersects(tcbuffer '[Cbuffer(Point(1.875675456414295 7.8468308903233321),4.3825316238376075)@2001-01-01, Cbuffer(Point(1.875675456414295 7.8468308903233321),9.1148048021369767)@2001-01-02]', tcbuffer '[Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-01, Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-02]');
SELECT aDwithin(tcbuffer '[Cbuffer(Point(1.875675456414295 7.8468308903233321),4.3825316238376075)@2001-01-01, Cbuffer(Point(1.875675456414295 7.8468308903233321),9.1148048021369767)@2001-01-02]', tcbuffer '[Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-01, Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-02]', 0);
SELECT eDisjoint(tcbuffer '[Cbuffer(Point(1.875675456414295 7.8468308903233321),4.3825316238376075)@2001-01-01, Cbuffer(Point(1.875675456414295 7.8468308903233321),9.1148048021369767)@2001-01-02]', tcbuffer '[Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-01, Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-02]');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(1.875675456414295 7.8468308903233321),4.3825316238376075)@2001-01-01, Cbuffer(Point(1.875675456414295 7.8468308903233321),9.1148048021369767)@2001-01-02]', tcbuffer '[Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-01, Cbuffer(Point(0.51928608403408916 2.6943117993570143),0.94553041711859154)@2001-01-02]');
------------------------
-- Curved geometry input (native arc-exact)
------------------------
-- Arc centre (0,0) radius 5, upper-right quadrant
SELECT eIntersects(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(8 6),2.5)@2001-01-01, Cbuffer(Point(4 3),2.5)@2001-01-03]');
-- Off-span: the disc meets the full circle but not the arc (angular gating)
SELECT eIntersects(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(5 -3),0.5)@2001-01-01, Cbuffer(Point(5 -1),0.5)@2001-01-03]');
-- Compound curve (arc chained to a line) and the multi types grouping them
SELECT eIntersects(geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5),(0 5, -4 5))', tcbuffer '[Cbuffer(Point(-2 8),0.5)@2001-01-01, Cbuffer(Point(-2 4),0.5)@2001-01-03]');
SELECT eIntersects(geometry 'MultiCurve(CircularString(5 0, 4 3, 0 5),(0 5, -4 5))', tcbuffer '[Cbuffer(Point(8 6),2.5)@2001-01-01, Cbuffer(Point(4 3),2.5)@2001-01-03]');
SELECT eIntersects(geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]');
-- The disc stays inside the curve polygon ring
SELECT aIntersects(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]');
SELECT aIntersects(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(8 0),0.5)@2001-01-03]', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))');

/* Errors */
SELECT eIntersects(geometry 'SRID=3812;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=3812;Point(1 1)');
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer 'SRID=3812;Cbuffer(Point(1 1),0.5)@2001-01-01');

-------------------------------------------------------------------------------
-- eTouches
-------------------------------------------------------------------------------

SELECT eTouches(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eTouches(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}');
SELECT eTouches(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]');
SELECT eTouches(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');

SELECT eTouches(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eTouches(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eTouches(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]',  cbuffer 'Cbuffer(Point(1 1),0.5)');
SELECT eTouches(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}',  cbuffer 'Cbuffer(Point(1 1),0.5)');

SELECT eTouches(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');
SELECT eTouches(cbuffer 'Cbuffer(Point(1 1),0.5)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}');
SELECT eTouches(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}',  cbuffer 'Cbuffer(Point(1 1),0.5)');

-- tcbuffer x tcbuffer (circles touch when distance between centers = sum of radii)
SELECT eTouches(tcbuffer 'Cbuffer(Point(0 0),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 0),0.5)@2001-01-01');
SELECT eTouches(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 0),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(1 0),0.5)@2001-01-01, Cbuffer(Point(2 0),0.5)@2001-01-02]');
-- A disc leaving another touches it once, strictly inside the segment
SELECT eTouches(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
SELECT aTouches(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
-- A disc passing tangent touches at its nearest approach, and passing one
-- unit in the last place farther never touches
SELECT eTouches(tcbuffer '[Cbuffer(Point(-5 2),1)@2001-01-01, Cbuffer(Point(5 2),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
SELECT eTouches(tcbuffer '[Cbuffer(Point(-5 2.0000000000000004),1)@2001-01-01, Cbuffer(Point(5 2.0000000000000004),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
-- Moving away as the radius grows keeps the discs tangent throughout
SELECT aTouches(tcbuffer '[Cbuffer(Point(2 0),1)@2001-01-01, Cbuffer(Point(5 0),4)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
SELECT aTouches(tcbuffer '[Cbuffer(Point(2 0),1)@2001-01-01, Cbuffer(Point(5 0),4.0000000000000009)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
-- A step value touches only where it holds a tangent disc
SELECT eTouches(tcbuffer 'Interp=Step;[Cbuffer(Point(5 0),1)@2001-01-01, Cbuffer(Point(2 0),1)@2001-01-02]', tcbuffer 'Interp=Step;[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
SELECT aTouches(tcbuffer 'Interp=Step;[Cbuffer(Point(5 0),1)@2001-01-01, Cbuffer(Point(2 0),1)@2001-01-02]', tcbuffer 'Interp=Step;[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
-- A contact at an excluded bound alone is no contact
SELECT eTouches(tcbuffer '(Cbuffer(Point(2 0),1)@2001-01-01, Cbuffer(Point(5 0),1)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');
-- A point touches a disc on its circle; two points never touch; internal
-- tangency is not touching
SELECT eTouches(tcbuffer 'Cbuffer(Point(3 4),0)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),5)@2001-01-01');
SELECT eTouches(tcbuffer 'Cbuffer(Point(1 1),0)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0)@2001-01-01');
SELECT eTouches(tcbuffer 'Cbuffer(Point(2 0),3)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),5)@2001-01-01');

-- Curve polygon (arc ring) input, native arc-exact; the ring is the circle of
-- centre (0,0) and radius 5. The disc of radius 1 is externally tangent to the
-- ring when its centre is at distance 6
SELECT eTouches(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer 'Cbuffer(Point(6 0),1)@2001-01-01');
SELECT eTouches(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(10 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-03]');
SELECT aTouches(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer 'Cbuffer(Point(6 0),1)@2001-01-01');
-- The disc stays away from the ring
SELECT eTouches(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(10 0),1)@2001-01-01, Cbuffer(Point(10 10),1)@2001-01-03]');

-- A temporal circular buffer whose discs have a zero radius is a temporal
-- point, and touches a geometry wherever that point does: crossing a polygon
-- meets its boundary, crossing the interior of a line does not touch it, and
-- ending on a vertex or on a tangency to an arc does touch
SELECT eTouches(tcbuffer '[Cbuffer(Point(-5 0),0)@2001-01-01, Cbuffer(Point(5 0),0)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT eTouches(tcbuffer '[Cbuffer(Point(-5 0),0)@2001-01-01, Cbuffer(Point(5 0),0)@2001-01-02]', geometry 'Linestring(-1 -1,1 1)');
SELECT eTouches(tcbuffer '[Cbuffer(Point(-3 -3),0)@2001-01-01, Cbuffer(Point(-1 -1),0)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT eTouches(tcbuffer '[Cbuffer(Point(-1 -1),0)@2001-01-01, Cbuffer(Point(-1 1),0)@2001-01-02]', geometry 'CurvePolygon(CircularString(-1 0,0 1,1 0,0 -1,-1 0))');
SELECT aTouches(tcbuffer '[Cbuffer(Point(-5 0),0)@2001-01-01, Cbuffer(Point(5 0),0)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
-- Running along an edge of the polygon touches it at every instant
SELECT aTouches(tcbuffer '[Cbuffer(Point(-1 -1),0)@2001-01-01, Cbuffer(Point(-1 1),0)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT aTouches(tcbuffer '[Cbuffer(Point(-1 -1),0)@2001-01-01, Cbuffer(Point(-1 1),0)@2001-01-02]', geometry 'Triangle((-1 -1,-1 1,1 1,-1 -1))');
-- A disc crossing a square is externally tangent to it twice in one segment;
-- passing above it, never
SELECT eTouches(tcbuffer '[Cbuffer(Point(-3 1),1)@2001-01-01, Cbuffer(Point(5 1),1)@2001-01-09]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT eTouches(tcbuffer '[Cbuffer(Point(-3 3.5),1)@2001-01-01, Cbuffer(Point(5 3.5),1)@2001-01-09]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
-- the same four relationships asked of the trajectory as a temporal point
SELECT eTouches(tgeompoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT eTouches(tgeompoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]', geometry 'Linestring(-1 -1,1 1)');
SELECT eTouches(tgeompoint '[Point(-3 -3)@2001-01-01, Point(-1 -1)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT eTouches(tgeompoint '[Point(-1 -1)@2001-01-01, Point(-1 1)@2001-01-02]', geometry 'CurvePolygon(CircularString(-1 0,0 1,1 0,0 -1,-1 0))');
SELECT aTouches(tgeompoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT aTouches(tgeompoint '[Point(-1 -1)@2001-01-01, Point(-1 1)@2001-01-02]', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
SELECT aTouches(tgeompoint '[Point(-1 -1)@2001-01-01, Point(-1 1)@2001-01-02]', geometry 'Triangle((-1 -1,-1 1,1 1,-1 -1))');

/* Errors */
SELECT eTouches(geometry 'SRID=3812;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01');
SELECT eTouches(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=3812;Point(1 1)');
-- unsupported geometry type
SELECT eTouches(tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]',
  geometry 'POLYHEDRALSURFACE( ((0 0 0, 0 0 1, 0 1 1, 0 1 0, 0 0 0)),
  ((0 0 0, 0 1 0, 1 1 0, 1 0 0, 0 0 0)), ((0 0 0, 1 0 0, 1 0 1, 0 0 1, 0 0 0)),
  ((1 1 0, 1 1 1, 1 0 1, 1 0 0, 1 1 0)),
  ((0 1 0, 0 1 1, 1 1 1, 1 1 0, 0 1 0)), ((0 0 1, 1 0 1, 1 1 1, 0 1 1, 0 0 1)) )');

-------------------------------------------------------------------------------
-- eDwithin
-------------------------------------------------------------------------------

SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);

-- A buffer whose nearest approach to a point exceeds the bound by less than
-- half a unit in the last place, so that the distance rounds onto the bound:
-- never within at the bound, within at the next double
SELECT eDwithin(tcbuffer '[Cbuffer(Point(527907.1297028208 6071945.5835641585),44.08996977335839)@2025-01-01 15:52:39+01, Cbuffer(Point(527907.3359142023 6071953.819442066),44.08996977335839)@2025-01-01 15:55:40+01]', geometry 'Point(500301.77828158485 6334704.844821885)', 264153.1245317311);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(527907.1297028208 6071945.5835641585),44.08996977335839)@2025-01-01 15:52:39+01, Cbuffer(Point(527907.3359142023 6071953.819442066),44.08996977335839)@2025-01-01 15:55:40+01]', geometry 'Point(500301.77828158485 6334704.844821885)', 264153.1245317312);
SELECT aDwithin(tcbuffer '[Cbuffer(Point(527907.1297028208 6071945.5835641585),44.08996977335839)@2025-01-01 15:52:39+01, Cbuffer(Point(527907.3359142023 6071953.819442066),44.08996977335839)@2025-01-01 15:55:40+01]', geometry 'Point(500301.77828158485 6334704.844821885)', 264153.1245317311);

SELECT eDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT eDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT eDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT eDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', 2);
SELECT eDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT eDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', 2);
SELECT eDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);
SELECT eDwithin(tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03]', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);

SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-02]', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-03}', 10);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-02, Cbuffer(Point(2 2),0.5)@2001-01-03, Cbuffer(Point(1 1),0.5)@2001-01-05]', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-04, Cbuffer(Point(2 2),0.5)@2001-01-06}', 10);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(2 2),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', 2);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 2),0.5)@2001-01-01, Cbuffer(Point(1 1),0.5)@2001-01-02]', 2);
-- A centre whose coordinates differ by more than the largest double, read at
-- an instant of the other buffer inside its segment: the two buffers meet there
SELECT eDwithin(tcbuffer '[Cbuffer(Point(-1e308 0),1)@2001-01-01, Cbuffer(Point(1e308 0),1)@2001-01-03]', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-02, Cbuffer(Point(0 0),1)@2001-01-02 00:00:01]', 1);
SELECT aDwithin(tcbuffer '[Cbuffer(Point(-1e308 0),1)@2001-01-01, Cbuffer(Point(1e308 0),1)@2001-01-03]', tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-02', 1);
SELECT eDwithin(atTime(tcbuffer '[Cbuffer(Point(-1e308 0),1)@2001-01-01, Cbuffer(Point(1e308 0),1)@2001-01-03]', timestamptz '2001-01-02'), tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-02', 1);

-- Two buffers apart at both ends of a segment and meeting only inside it, at
-- projected coordinates: the first centre jumps 330 km in 4 seconds and passes
-- 64.9 m from the second, so the discs of radius 10 km overlap mid-segment
SELECT eDwithin(tcbuffer '[Cbuffer(Point(579857.891 6033318.651),10000)@2025-01-01 16:35:22+01, Cbuffer(Point(907012.682 6077040.908),10000)@2025-01-01 16:35:26+01]', tcbuffer '[Cbuffer(Point(861632.965 6071043.606),10000)@2025-01-01 16:35:21+01, Cbuffer(Point(861552.021 6071027.955),10000)@2025-01-01 16:35:32+01]', 100);
SELECT eIntersects(tcbuffer '[Cbuffer(Point(579857.891 6033318.651),10000)@2025-01-01 16:35:22+01, Cbuffer(Point(907012.682 6077040.908),10000)@2025-01-01 16:35:26+01]', tcbuffer '[Cbuffer(Point(861632.965 6071043.606),10000)@2025-01-01 16:35:21+01, Cbuffer(Point(861552.021 6071027.955),10000)@2025-01-01 16:35:32+01]');

/* Two discs meet where the distance of their centres is the sum of their radii:
 * a disc passing a disc at exactly that distance midway through three
 * microseconds touches it at 1.5 microseconds, one passing 2^-40 nearer meets
 * it during a few microseconds of a day, and one passing 2^-40 farther never
 * meets it */
SELECT eIntersects(tcbuffer '[Cbuffer(Point(-1 1),0.5)@2001-01-01 00:00:00, Cbuffer(Point(1 1),0.5)@2001-01-01 00:00:00.000003]', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01 00:00:00, Cbuffer(Point(0 0),0.5)@2001-01-01 00:00:00.000003]');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(-10 0.9999999999990905),0.5)@2001-01-01, Cbuffer(Point(10 0.9999999999990905),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-02]');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(-10 1.0000000000009095),0.5)@2001-01-01, Cbuffer(Point(10 1.0000000000009095),0.5)@2001-01-02]', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(0 0),0.5)@2001-01-02]');

-- No shared time (active periods fall in the other's gap) is NULL for every
-- box-short-circuited predicate, not a spurious value.
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02],[Cbuffer(Point(1 1),0.5)@2001-01-05, Cbuffer(Point(2 2),0.5)@2001-01-06]}', tcbuffer '[Cbuffer(Point(100 100),0.5)@2001-01-03, Cbuffer(Point(101 101),0.5)@2001-01-04]', 10);
SELECT eIntersects(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02],[Cbuffer(Point(1 1),0.5)@2001-01-05, Cbuffer(Point(2 2),0.5)@2001-01-06]}', tcbuffer '[Cbuffer(Point(100 100),0.5)@2001-01-03, Cbuffer(Point(101 101),0.5)@2001-01-04]');
SELECT eDisjoint(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02],[Cbuffer(Point(1 1),0.5)@2001-01-05, Cbuffer(Point(2 2),0.5)@2001-01-06]}', tcbuffer '[Cbuffer(Point(100 100),0.5)@2001-01-03, Cbuffer(Point(101 101),0.5)@2001-01-04]');
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-02, Cbuffer(Point(2 2),0.5)@2001-01-03],[Cbuffer(Point(1 1),0.5)@2001-01-05]}', tcbuffer '{Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-04}', 10);
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-02, Cbuffer(Point(2 2),0.5)@2001-01-03],[Cbuffer(Point(1 1),0.5)@2001-01-06]}', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-04, Cbuffer(Point(2 2),0.5)@2001-01-05]', 10);
SELECT eDwithin(tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-02, Cbuffer(Point(2 2),0.5)@2001-01-03],[Cbuffer(Point(1 1),0.5)@2001-01-06]}', tcbuffer '{[Cbuffer(Point(1 1),0.5)@2001-01-01],[Cbuffer(Point(1 1),0.5)@2001-01-04, Cbuffer(Point(2 2),0.5)@2001-01-05]}', 10);

-- Step interpolation
SELECT eDwithin(tcbuffer 'Interp=Step;{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', tcbuffer 'Interp=Step;{[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02, Cbuffer(Point(1 1),0.5)@2001-01-03],[Cbuffer(Point(3 3),0.5)@2001-01-04, Cbuffer(Point(3 3),0.5)@2001-01-05]}', 2);

-- Curved input (native arc-exact); arc centre (0,0) radius 5, upper-right
-- quadrant. The distance is folded into the disc radius by the same kernel
SELECT eDwithin(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(8 6),0.5)@2001-01-01, Cbuffer(Point(4 3),0.5)@2001-01-03]', 2);
-- Off-span: within the full circle but not the arc (angular gating)
SELECT eDwithin(geometry 'CircularString(5 0, 4 3, 0 5)', tcbuffer '[Cbuffer(Point(5 -3),0.5)@2001-01-01, Cbuffer(Point(5 -1),0.5)@2001-01-03]', 0.3);
-- The disc stays inside the curve polygon ring, hence within any distance
SELECT aDwithin(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tcbuffer '[Cbuffer(Point(0 0),0.5)@2001-01-01, Cbuffer(Point(3 0),0.5)@2001-01-03]', 1);
SELECT aDwithin(tcbuffer '[Cbuffer(Point(8 0),0.5)@2001-01-01, Cbuffer(Point(8 8),0.5)@2001-01-03]', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', 1);

-- A disk far wider than the geometry it sits on. The distance is the one to
-- the NEAREST point of the disk, so the disk is always within it while its
-- radius-aware box exceeds the geometry box grown by the distance a
-- hundredfold; a prefilter demanding that box be CONTAINED in the grown one,
-- which is what the temporal point families may soundly demand, answers false
-- here and the answer is true
SELECT aDwithin(tcbuffer '[Cbuffer(Point(0 0),100)@2001-01-01, Cbuffer(Point(0 0),100)@2001-01-02]', geometry 'Point(0 0)', 1);
SELECT eDwithin(tcbuffer '[Cbuffer(Point(0 0),100)@2001-01-01, Cbuffer(Point(0 0),100)@2001-01-02]', geometry 'Point(0 0)', 1);
-- The same with the wide disk in motion, so the test reads a moving unit
SELECT aDwithin(tcbuffer '[Cbuffer(Point(0 0),100)@2001-01-01, Cbuffer(Point(20 0),100)@2001-01-02]', geometry 'Point(0 0)', 1);
-- A disk that leaves the neighbourhood is not always within it
SELECT aDwithin(tcbuffer '[Cbuffer(Point(0 0),100)@2001-01-01, Cbuffer(Point(500 0),100)@2001-01-02]', geometry 'Point(0 0)', 1);
-- Contact needs the boundary: a geometry strictly inside the disk interior is
-- met, not touched
SELECT aTouches(tcbuffer '[Cbuffer(Point(0 0),100)@2001-01-01, Cbuffer(Point(0 0),100)@2001-01-02]', geometry 'Point(0 0)');
-- A disk wider than the geometry fits in no part of it, so it is covered at no
-- instant; a narrow one sitting inside is covered throughout
SELECT eCovers(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5))', tcbuffer '[Cbuffer(Point(0 0),100)@2001-01-01, Cbuffer(Point(0 0),100)@2001-01-02]');
SELECT aCovers(geometry 'Polygon((-5 -5,-5 5,5 5,5 -5,-5 -5))', tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(0 0),1)@2001-01-02]');

/* Errors */
SELECT eDwithin(geometry 'SRID=3812;Point(1 1)', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);
SELECT eDwithin(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'SRID=3812;Point(1 1)', 2);
SELECT eDwithin(tcbuffer 'SRID=3812;Cbuffer(Point(1 1),0.5)@2001-01-01', tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', 2);

-------------------------------------------------------------------------------
-- Containment of a disc asks that it be covered and that the interiors meet,
-- so a disc of a strictly positive radius that is covered is contained, and a
-- disc of a zero radius is the point at its centre
-------------------------------------------------------------------------------

-- A disc contains itself, and covers itself
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01');
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01');
-- A disc that meets the boundary of the containing one from inside is contained
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),2)@2001-01-01', tcbuffer 'Cbuffer(Point(1 0),1)@2001-01-01');
-- A disc reaching outside is neither contained nor covered
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),2)@2001-01-01', tcbuffer 'Cbuffer(Point(1.5 0),1)@2001-01-01');
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),2)@2001-01-01', tcbuffer 'Cbuffer(Point(1.5 0),1)@2001-01-01');
-- A point on the boundary is covered but not contained, and one strictly
-- inside is both
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', tcbuffer 'Cbuffer(Point(1 0),0)@2001-01-01');
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', tcbuffer 'Cbuffer(Point(1 0),0)@2001-01-01');
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', tcbuffer 'Cbuffer(Point(0.5 0),0)@2001-01-01');
-- A point contains the point it coincides with
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01', tcbuffer 'Cbuffer(Point(0 0),0)@2001-01-01');
-- The distance of the centres equals the difference of the radii throughout
-- the segment, and the first disc covers the second one where that
-- difference is not negative. A point on the boundary at the start is
-- contained right after it
SELECT eContains(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)');
SELECT aContains(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)');
SELECT aCovers(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00)');
SELECT eContains(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(0 2),1)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]', tcbuffer '[Cbuffer(Point(1 2),0)@2001-01-01 06:00, Cbuffer(Point(0 2),1)@2001-01-01 08:00]');
-- The difference of the radii changes sign at 04:00, where the centres meet:
-- the first disc covers the second one after it, and the second the first
-- before it
SELECT eContains(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)');
SELECT aContains(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)');
SELECT aCovers(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)');
SELECT eContains(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00]', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00]', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00]', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00]', tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00]');
SELECT eContains(tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)');
SELECT aContains(tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)');
SELECT aCovers(tcbuffer '[Cbuffer(Point(3 1),1)@2001-01-01 03:00, Cbuffer(Point(3 0),0)@2001-01-01 05:00)', tcbuffer '[Cbuffer(Point(3 0),0)@2001-01-01 03:00, Cbuffer(Point(3 1),1)@2001-01-01 05:00)');
-- The second disc is covered from 03:00, after the middle of the segment
SELECT eContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00)');
SELECT aContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00)');
SELECT aCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00)');
SELECT eContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(-3 0),4)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 04:00]');
-- Concentric discs: the first covers the second one until 02:40, while its
-- radius is not the smaller one
SELECT eContains(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00)');
SELECT aContains(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00)');
SELECT aCovers(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00)', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00)');
SELECT eContains(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(2 1),2)@2001-01-01 02:00, Cbuffer(Point(0 2),0)@2001-01-01 04:00]', tcbuffer '[Cbuffer(Point(2 1),1)@2001-01-01 02:00, Cbuffer(Point(0 2),2)@2001-01-01 04:00]');
-- A point leaving the boundary for the centre is contained after the start,
-- and one reaching the boundary at the end is contained before the end
SELECT eContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(1 0),0)@2001-01-01 00:00, Cbuffer(Point(0 0),0)@2001-01-01 01:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(1 0),0)@2001-01-01 00:00, Cbuffer(Point(0 0),0)@2001-01-01 01:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(1 0),0)@2001-01-01 00:00, Cbuffer(Point(0 0),0)@2001-01-01 01:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(1 0),0)@2001-01-01 00:00, Cbuffer(Point(0 0),0)@2001-01-01 01:00]');
SELECT eContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 01:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 01:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 01:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01 00:00, Cbuffer(Point(0 0),1)@2001-01-01 01:00]', tcbuffer '[Cbuffer(Point(0 0),0)@2001-01-01 00:00, Cbuffer(Point(1 0),0)@2001-01-01 01:00]');
-- A point on the boundary at a start the period excludes is always contained
-- over the period, and is not where the period includes the start
SELECT eContains(tcbuffer '(Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '(Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT eCovers(tcbuffer '(Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '(Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT aContains(tcbuffer '(Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '(Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT aCovers(tcbuffer '(Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '(Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT eContains(tcbuffer '[Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT eCovers(tcbuffer '[Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT aContains(tcbuffer '[Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
SELECT aCovers(tcbuffer '[Cbuffer(Point(2 3),3)@2001-01-01 01:00, Cbuffer(Point(3 3),2)@2001-01-01 02:00]', tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(3 2),1)@2001-01-01 02:00)');
-- A cover at a single instant inside a segment: the discs touch from inside
-- at 01:48, and the centres meet at 02:20 where the radii are equal
SELECT eContains(tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(2 2),0)@2001-01-01 01:00, Cbuffer(Point(0 0),1)@2001-01-01 03:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(2 2),0)@2001-01-01 01:00, Cbuffer(Point(0 0),1)@2001-01-01 03:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(2 2),0)@2001-01-01 01:00, Cbuffer(Point(0 0),1)@2001-01-01 03:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(2 0),0)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(2 2),0)@2001-01-01 01:00, Cbuffer(Point(0 0),1)@2001-01-01 03:00]');
SELECT eContains(tcbuffer '[Cbuffer(Point(3 2),3)@2001-01-01 01:00, Cbuffer(Point(1 2),2)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(1 0),1)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]');
SELECT eCovers(tcbuffer '[Cbuffer(Point(3 2),3)@2001-01-01 01:00, Cbuffer(Point(1 2),2)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(1 0),1)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]');
SELECT aContains(tcbuffer '[Cbuffer(Point(3 2),3)@2001-01-01 01:00, Cbuffer(Point(1 2),2)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(1 0),1)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]');
SELECT aCovers(tcbuffer '[Cbuffer(Point(3 2),3)@2001-01-01 01:00, Cbuffer(Point(1 2),2)@2001-01-01 03:00]', tcbuffer '[Cbuffer(Point(1 0),1)@2001-01-01 01:00, Cbuffer(Point(2 3),3)@2001-01-01 03:00]');

-------------------------------------------------------------------------------
-- The containment of a geometry by the disc is read from the distances of the
-- geometry to the centre, so a geometry meeting the circle is covered
-------------------------------------------------------------------------------

-- A point on the circle is covered, and intersects, and is not contained
SELECT eIntersects(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Point(1 0)');
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Point(1 0)');
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Point(1 0)');
-- The same holds where the circle meets an axis other than the one the
-- rendered disc carries a vertex on
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Point(0 1)');
-- A point strictly inside is covered and contained, one outside neither
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Point(0.5 0)');
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Point(0.5 0)');
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Point(1.5 0)');
-- A segment whose far end meets the circle is covered and not contained
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Linestring(0 0,1 0)');
SELECT eContains(tcbuffer 'Cbuffer(Point(0 0),1)@2001-01-01', geometry 'Linestring(0 0,1 0)');
-- A geometry carrying a circular arc keeps the path that renders the disc
SELECT eCovers(tcbuffer 'Cbuffer(Point(0 0),5)@2001-01-01', geometry 'CircularString(1 0, 0 1, -1 0)');

-- An empty geometry is a valid operand whose point set is empty, so every
-- relationship over it has the answer the library gives: disjoint true and
-- the rest false
SELECT eDisjoint(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Polygon empty');
SELECT eIntersects(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Polygon empty');
SELECT eContains(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Polygon empty');
SELECT eCovers(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Polygon empty');
SELECT eTouches(tcbuffer 'Cbuffer(Point(1 1),0.5)@2001-01-01', geometry 'Polygon empty');
SELECT eDisjoint(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty');
SELECT eIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty');
SELECT aDisjoint(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty');
SELECT aIntersects(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty');
SELECT aContains(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty');
SELECT aCovers(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty');
SELECT aTouches(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty');
SELECT eDisjoint(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT aDisjoint(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT eIntersects(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT aIntersects(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT eContains(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT aContains(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT eCovers(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT aCovers(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT eTouches(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT aTouches(geometry 'Polygon empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]');
SELECT eDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty', 1);
SELECT eDwithin(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', 1);
-- The M of the geometry an operation is given is not read
SELECT eDwithin(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),2)@2001-01-02]', geometry 'Point M(5 0 7)', 1),
  aDwithin(tcbuffer '[Cbuffer(Point(0 0),1)@2001-01-01, Cbuffer(Point(10 0),2)@2001-01-02]', geometry 'Point M(5 0 7)', 1);
SELECT aDwithin(tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', geometry 'Polygon empty', 1);
SELECT aDwithin(geometry 'Point empty', tcbuffer '[Cbuffer(Point(1 1),0.5)@2001-01-01, Cbuffer(Point(2 2),0.5)@2001-01-02]', 1);

-- A contact at a bound the sequence excludes alone is at no instant it holds
SELECT eIntersects(tcbuffer '(Cbuffer(Point(1.5 2.25),0.25)@2001-01-01, Cbuffer(Point(1.5 4),0.25)@2001-01-03]', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))'),
  eIntersects(tcbuffer '[Cbuffer(Point(1.5 2.25),0.25)@2001-01-01, Cbuffer(Point(1.5 4),0.25)@2001-01-03]', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))');
SELECT eTouches(tcbuffer '(Cbuffer(Point(1.5 2.25),0.25)@2001-01-01, Cbuffer(Point(1.5 4),0.25)@2001-01-03]', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))'),
  eTouches(tcbuffer '[Cbuffer(Point(1.5 2.25),0.25)@2001-01-01, Cbuffer(Point(1.5 4),0.25)@2001-01-03]', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))');
SELECT eDwithin(tcbuffer '(Cbuffer(Point(1 2.5),0.25)@2001-01-01, Cbuffer(Point(1 4),0.25)@2001-01-03]', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))', 0.25),
  eDwithin(tcbuffer '[Cbuffer(Point(1 2.5),0.25)@2001-01-01, Cbuffer(Point(1 4),0.25)@2001-01-03]', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))', 0.25);
SELECT eDwithin(tcbuffer '(Cbuffer(Point(1 2.5),0.25)@2001-01-01, Cbuffer(Point(2 2.5),0.25)@2001-01-03)', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))', 0.25);

-------------------------------------------------------------------------------
