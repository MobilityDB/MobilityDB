-------------------------------------------------------------------------------
-- tContains
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tContains(NULL::geometry, tgeompoint 'Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', NULL::tgeompoint);

SELECT tContains(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tContains(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tContains(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tContains(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tContains(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tContains(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tContains(geometry 'Linestring(1 1,2 2)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');


-- A geography contains a temporal geography point where the point lies inside
-- it and not on its boundary, exactly on the degrees, dated as the restriction
-- of the point to the geography dates its crossings: false up to the noon at
-- which the path crosses the meridian edge, true after it
SELECT tContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT tContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');
SELECT tContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint '[Point(5 2)@2001-01-01, Point(5 8)@2001-01-02]');
SELECT tContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Interp=Step;[Point(0 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT tContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '{Point(0 5)@2001-01-01, Point(5 5)@2001-01-02, Point(20 20)@2001-01-03}');
SELECT tContains(geography 'Point empty', tgeogpoint 'Point(1 1)@2001-01-01');

/* Errors */
SELECT tContains(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tgeompoint 'SRID=5676;Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tContains(geography 'Linestring(0 0,10 0)', tgeogpoint '[Point(5 -1)@2001-01-01, Point(5 1)@2001-01-02]');

-------------------------------------------------------------------------------
-- tCovers
-------------------------------------------------------------------------------

-- A geography covers a temporal geography point exactly on the degrees, its
-- edges the great-circle arcs between its vertices: true where the point lies
-- in the square or on its boundary, and false elsewhere
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Point(5 10.03742304591071)@2001-01-01');
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Point(5 10.037423045910714)@2001-01-01');
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint '{Point(4 5)@2001-01-01, Point(5 5)@2001-01-02, Point(8 8)@2001-01-03}');
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(5 5)@2001-01-01, Point(20 5)@2001-01-02]');
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(15 5)@2001-01-02]');
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '{[Point(2 2)@2001-01-01, Point(8 8)@2001-01-02], [Point(20 20)@2001-01-03, Point(30 30)@2001-01-04]}');
-- A point beside the pole that the polygon covers
SELECT tCovers(geography 'Polygon((0 60,90 60,180 60,-90 60,0 60))', tgeogpoint '[Point(10 80)@2001-01-01, Point(20 80)@2001-01-02]');
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Interp=Step;[Point(5 5)@2001-01-01, Point(20 5)@2001-01-02]');
-- The point leaves the square from its edge, covered at its first instant
SELECT tCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(10 5)@2001-01-01, Point(20 5)@2001-01-02]');
SELECT tCovers(geography 'Point empty', tgeogpoint 'Point(1 1)@2001-01-01');

/* Errors */
SELECT tCovers(geography 'Linestring(0 0,10 0)', tgeogpoint '[Point(5 -1)@2001-01-01, Point(5 1)@2001-01-02]');

-------------------------------------------------------------------------------
-- tDisjoint
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tDisjoint(NULL::geometry, tgeompoint 'Point(1 1)@2001-01-01');
SELECT tDisjoint(geometry 'Point(1 1)', NULL::tgeompoint);
SELECT tDisjoint(NULL::tgeompoint, geometry 'Point(1 1)');
SELECT tDisjoint(tgeompoint 'Point(1 1)@2001-01-01', NULL::geometry);
SELECT tDisjoint(NULL::tgeompoint, tgeompoint 'Point(1 1)@2001-01-01');
SELECT tDisjoint(tgeompoint 'Point(1 1)@2001-01-01', NULL::tgeompoint);

SELECT tDisjoint(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tDisjoint(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tDisjoint(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tDisjoint(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tDisjoint(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tDisjoint(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tDisjoint(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tDisjoint(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tDisjoint(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tDisjoint(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)');
SELECT tDisjoint(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)');
SELECT tDisjoint(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tDisjoint(tgeompoint '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-04]', geometry 'Linestring(1 0,1 1,2 1,2 0)');
SELECT tDisjoint(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-04)', geometry 'Linestring(1 1,2 1)');
SELECT tDisjoint(tgeompoint '[Point(1 1)@2001-01-01, Point(0 0)@2001-01-04)', geometry 'Linestring(0 0,1 1)');

-- Circular arc geometry
SELECT tDisjoint(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CircularString(5 0, 4 3, 0 5)');
SELECT tDisjoint(geometry 'CircularString(5 0, 4 3, 0 5)', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Compound curve (circular arc followed by a line segment)
SELECT tDisjoint(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))');
SELECT tDisjoint(geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Curve polygon (a circle bounded by a circular string)
SELECT tDisjoint(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))');
SELECT tDisjoint(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Multicurve (heterogeneous collection of a circular string and a line string)
SELECT tDisjoint(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'MultiCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))');
SELECT tDisjoint(geometry 'MultiCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Multisurface (collection of a curve polygon)
SELECT tDisjoint(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))');
SELECT tDisjoint(geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

SELECT tDisjoint(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point empty');
SELECT tDisjoint(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty');
SELECT tDisjoint(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT tDisjoint(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty');

--3D
SELECT tDisjoint(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(2 2 2)');
SELECT tDisjoint(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point(2 2 2)');
SELECT tDisjoint(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point(2 2 2)');
SELECT tDisjoint(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point(2 2 2)');

/* Errors */
SELECT tDisjoint(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tDisjoint(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');

-------------------------------------------------------------------------------
-- tIntersects
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tIntersects(NULL::geometry, tgeompoint 'Point(1 1)@2001-01-01');
SELECT tIntersects(geometry 'Point(1 1)', NULL::tgeompoint);
SELECT tIntersects(NULL::tgeompoint, geometry 'Point(1 1)');
SELECT tIntersects(tgeompoint 'Point(1 1)@2001-01-01', NULL::geometry);
SELECT tIntersects(NULL::tgeompoint, tgeompoint 'Point(1 1)@2001-01-01');
SELECT tIntersects(tgeompoint 'Point(1 1)@2001-01-01', NULL::tgeompoint);

SELECT tIntersects(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tIntersects(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tIntersects(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tIntersects(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tIntersects(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tIntersects(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tIntersects(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tIntersects(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tIntersects(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)');
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)');
SELECT tIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)');

-- A temporal point that stands still meets the point it stands on for the
-- whole of the time it stands there
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'Point(1 1)');
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]', geometry 'Point(1 1)');
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'Point(2 2)');

SELECT tIntersects(tgeompoint '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-04]', geometry 'Linestring(1 0,1 1,2 1,2 0)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-04)', geometry 'Linestring(1 1,2 1)');
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(0 0)@2001-01-04)', geometry 'Linestring(0 0,1 1)');

-- Circular arc geometry
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CircularString(5 0, 4 3, 0 5)');
SELECT tIntersects(tgeompoint '[Point(-6 -8)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CircularString(5 0, 4 3, 0 5)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(0 4)@2001-01-05]', geometry 'CircularString(5 0, 4 3, 0 5)');
SELECT tIntersects(geometry 'CircularString(5 0, 4 3, 0 5)', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Compound curve (circular arc followed by a line segment): crossing the arc part
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))');
-- crossing the line part only
SELECT tIntersects(tgeompoint '[Point(-2 0)@2001-01-01, Point(-2 8)@2001-01-05]', geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))');
SELECT tIntersects(geometry 'CompoundCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Curve polygon (circle): starting inside and exiting through the arc
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))');
-- Curve polygon (circle): passing through, entering and exiting the arc boundary
SELECT tIntersects(tgeompoint '[Point(-6 -8)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))');
-- Curve polygon with a mixed ring (arc + line segment): the upper half disk
SELECT tIntersects(tgeompoint '[Point(0 -2)@2001-01-01, Point(0 8)@2001-01-05]', geometry 'CurvePolygon(CompoundCurve(CircularString(5 0, 0 5, -5 0), (-5 0, 5 0)))');
-- Curve polygon with a circular hole: two inside segments across the annulus
SELECT tIntersects(tgeompoint '[Point(-6 0)@2001-01-01, Point(6 0)@2001-01-05]', geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0), CircularString(2 0, 0 2, -2 0, 0 -2, 2 0))');
SELECT tIntersects(geometry 'CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Multicurve (circular string + line string): crossing the arc component
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'MultiCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))');
-- crossing the line component only
SELECT tIntersects(tgeompoint '[Point(-2 0)@2001-01-01, Point(-2 8)@2001-01-05]', geometry 'MultiCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))');
SELECT tIntersects(geometry 'MultiCurve(CircularString(5 0, 4 3, 0 5), (0 5, -3 5))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');

-- Multisurface with a curve polygon (disk): starting inside and exiting through the arc
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))');
-- Multisurface combining a straight polygon and a curve polygon (disjoint regions the trajectory crosses in turn)
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]', geometry 'MultiSurface(Polygon((2 5, 6 5, 6 9, 2 9, 2 5)), CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))');
SELECT tIntersects(geometry 'MultiSurface(CurvePolygon(CircularString(5 0, 0 5, -5 0, 0 -5, 5 0)))', tgeompoint '[Point(0 0)@2001-01-01, Point(6 8)@2001-01-05]');
-- Two polygons of a collection that overlap: the point is in their union
-- from where it enters the first to where it leaves the second
SELECT tIntersects(tgeompoint '[Point(-1 1)@2001-01-01, Point(4 1)@2001-01-06]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 0,3 0,3 2,1 2,1 0)))');
-- The same on the two polygons stated as a multipolygon
SELECT tIntersects(tgeompoint '[Point(-1 1)@2001-01-01, Point(4 1)@2001-01-06]', geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((1 0,3 0,3 2,1 2,1 0)))');
-- The point enters the area between two microseconds: it is in the area from
-- the first microsecond whose position lies in it, the third, to the fourth
SELECT tIntersects(tgeompoint '[Point(-1 0.5)@2001-01-01 00:00:00, Point(2 0.5)@2001-01-01 00:00:00.000007]', geometry 'Polygon((0 0,1 0,1 1,0 1,0 0))');
-- The point leaves a disc an arc bounds between two microseconds
SELECT tIntersects(tgeompoint '[Point(-3 0.5)@2001-01-01 00:00:00, Point(3 0.5)@2001-01-01 00:00:00.00001]', geometry 'CurvePolygon(CircularString(1 0,-1 0,1 0))');
SELECT tIntersects(tgeompoint '[Point(0 0.5)@2001-01-01 00:00:00, Point(3 0.5)@2001-01-01 00:00:03.000001]', geometry 'CurvePolygon(CircularString(1 0,-1 0,1 0))');
-- A point at an instant 1e-7 above the inner vertex of a notched square does not intersect it, one on that vertex does
SELECT tIntersects(tgeompoint '[Point(5 1.0000001)@2001-01-01]', geometry 'Polygon((0 0,10 0,10 10,5 1,0 10,0 0))');
SELECT tIntersects(tgeompoint '[Point(5 1)@2001-01-01]', geometry 'Polygon((0 0,10 0,10 10,5 1,0 10,0 0))');

SELECT tIntersects(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point empty');
SELECT tIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty');
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT tIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty');

SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'Linestring(1 1,2 2)');
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(4 1)@2001-01-02]', geometry 'Linestring(1 2,1 0,2 0,2 2)');

--3D
SELECT tIntersects(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(2 2 2)');
SELECT tIntersects(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point(2 2 2)');
SELECT tIntersects(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point(2 2 2)');
SELECT tIntersects(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point(2 2 2)');

-- Coverage
SELECT tIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-03}', tgeompoint 'Point(2 2)@2001-01-02');
SELECT tIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint '[Point(2 1)@2001-01-01, Point(1 2)@2001-01-02]');

/* Errors */
SELECT tIntersects(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tIntersects(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');

-------------------------------------------------------------------------------
-- tTouches
-------------------------------------------------------------------------------
-- The function does not support 3D

-- Test for NULL inputs since the function is not STRICT
SELECT tTouches(NULL::geometry, tgeompoint 'Point(1 1)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', NULL::tgeompoint);

SELECT tTouches(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tTouches(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tTouches(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tTouches(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tTouches(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tTouches(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tTouches(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

-- Test for NULL inputs since the function is not STRICT
SELECT tTouches(NULL::tgeompoint, geometry 'Point(1 1)');
SELECT tTouches(tgeompoint 'Point(1 1)@2001-01-01', NULL::geometry);

SELECT tTouches(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tTouches(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)');
SELECT tTouches(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)');
SELECT tTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tTouches(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point empty');
SELECT tTouches(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty');
SELECT tTouches(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT tTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty');

SELECT tTouches(geometry 'Linestring(1 1,2 2)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');

-- Coverage of curved types whose boundary the embedded PostGIS lwgeom_boundary
-- does not compute: compound curves (boundary = end points) and multisurfaces
SELECT tTouches(geometry 'CompoundCurve(CircularString(1 1,2 2,3 1),(3 1,4 0))', tgeompoint '[Point(0 0)@2001-01-01, Point(4 4)@2001-01-04]');
SELECT tTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(4 4)@2001-01-04]', geometry 'CompoundCurve(CircularString(1 1,2 2,3 1),(3 1,4 0))');
SELECT tTouches(geometry 'MultiSurface(((1 1,3 1,3 3,1 3,1 1)),CurvePolygon(CircularString(5 5,6 6,7 5,6 4,5 5)))', tgeompoint '[Point(0 0)@2001-01-01, Point(4 4)@2001-01-04]');

-- A geography touches a temporal geography point where the point lies on its
-- boundary, exactly on the degrees, in either order: at the noon at which the
-- path crosses the meridian edge, and from the noon at which the path along
-- the equator reaches the vertex (0 0)
SELECT tTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT tTouches(tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]', geography 'Polygon((0 0,10 0,10 10,0 10,0 0))');
SELECT tTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');
SELECT tTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint '[Point(5 2)@2001-01-01, Point(5 8)@2001-01-02]');
SELECT tTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Interp=Step;[Point(0 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT tTouches(tgeogpoint '{Point(0 5)@2001-01-01, Point(5 5)@2001-01-02, Point(20 20)@2001-01-03}', geography 'Polygon((0 0,10 0,10 10,0 10,0 0))');
SELECT tTouches(geography 'Point empty', tgeogpoint 'Point(1 1)@2001-01-01');

/* Errors */
SELECT tTouches(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tTouches(geography 'Linestring(0 0,10 0)', tgeogpoint '[Point(5 -1)@2001-01-01, Point(5 1)@2001-01-02]');
SELECT tTouches(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT tTouches(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', tgeompoint 'Point(1 1 1)@2001-01-01');

-------------------------------------------------------------------------------
-- tDwithin
-------------------------------------------------------------------------------

-- Test for NULL inputs since the function is not STRICT
SELECT tDwithin(NULL::geometry, tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point(1 1)', NULL::tgeompoint, 2);
SELECT tDwithin(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01', NULL);

SELECT tDwithin(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT tDwithin(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

-- Test for NULL inputs since the function is not STRICT
SELECT tDwithin(NULL::tgeompoint, geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', NULL::geometry, 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1)', NULL);

SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)', 2);
-- A point at an instant just beyond the distance of a line is not within it, one at the distance is
SELECT tDwithin(tgeompoint '[Point(5 1e-7)@2001-01-01]', geometry 'Linestring(0 0,10 0,10 10)', 0);
SELECT tDwithin(tgeompoint '[Point(5 1.0000000000001)@2001-01-01]', geometry 'Linestring(0 0,10 0,10 10)', 1);
SELECT tDwithin(tgeompoint '[Point(5 1)@2001-01-01]', geometry 'Linestring(0 0,10 0,10 10)', 1);
-- A point that is constant between its instants reads the distance at each one:
-- in 3D for two arguments in 3D, and on the arcs of a curve
SELECT tDwithin(tgeompoint 'Point(0 0 100)@2001-01-01', geometry 'Linestring(0 0 0,1 0 0)', 1);
SELECT tDwithin(tgeompoint '{Point(0 0 100)@2001-01-01, Point(0 0 1)@2001-01-02}', geometry 'Linestring(0 0 0,1 0 0)', 1);
SELECT tDwithin(tgeompoint 'Interp=Step;[Point(0 0 100)@2001-01-01, Point(0 0 1)@2001-01-02, Point(0 0 2)@2001-01-03]', geometry 'Linestring(0 0 0,1 0 0)', 1);
SELECT tDwithin(tgeompoint 'Point(0 0 100)@2001-01-01', geometry 'Linestring(0 0,1 0)', 1);
SELECT tDwithin(tgeompoint '{Point(6 0)@2001-01-01, Point(6.5 0)@2001-01-02, Point(0 0)@2001-01-03}', geometry 'CurvePolygon(CircularString(5 0,0 5,-5 0,0 -5,5 0))', 1);
SELECT tDwithin(tgeompoint 'Interp=Step;{[Point(6 0)@2001-01-01, Point(6.5 0)@2001-01-02], [Point(0 6)@2001-01-03, Point(0 6)@2001-01-04]}', geometry 'CurvePolygon(CircularString(5 0,0 5,-5 0,0 -5,5 0))', 1);
-- A point at rest whose distance to another exceeds the bound by less than half
-- a unit in the last place of the bound, then moving away: never within, and
-- within at the next double from the crossing before it comes to rest
SELECT tDwithin(tgeompoint '[Point(527907.3359142023 6071953.819442066)@2025-01-01 15:55:40+01, Point(527907.3359142023 6071953.819442066)@2025-01-01 15:58:26+01, Point(527906.0947782807 6071946.578663754)@2025-01-01 15:58:39+01]', geometry 'Point(669943.2096938204 6231564.277304351)', 213657.8753506359);
SELECT tDwithin(tgeompoint '[Point(527907.3359142023 6071953.819442066)@2025-01-01 15:55:40+01, Point(527907.3359142023 6071953.819442066)@2025-01-01 15:58:26+01, Point(527906.0947782807 6071946.578663754)@2025-01-01 15:58:39+01]', geometry 'Point(669943.2096938204 6231564.277304351)', 213657.87535063594);

SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point empty', 2);
SELECT tDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty', 2);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty', 2);
-- Two polygons of a collection that overlap: a point in their overlap is
-- within any distance of them, and the union is grown by the distance
SELECT tDwithin(tgeompoint '[Point(1.5 1)@2001-01-01, Point(1.6 1)@2001-01-06]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 0,3 0,3 2,1 2,1 0)))', 0.1);
-- The same on the two polygons stated as a multipolygon
SELECT tDwithin(tgeompoint '[Point(1.5 1)@2001-01-01, Point(1.6 1)@2001-01-06]', geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((1 0,3 0,3 2,1 2,1 0)))', 0.1);
SELECT tDwithin(tgeompoint '[Point(-1 1)@2001-01-01, Point(4 1)@2001-01-06]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 0,3 0,3 2,1 2,1 0)))', 0.5);

--3D
SELECT tDwithin(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point(1 1 1)', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point(1 1 1)', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point(1 1 1)', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT tDwithin(geometry 'Point Z empty', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point Z empty', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point Z empty', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point Z empty', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1 1)', 2);
SELECT tDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point(1 1 1)', 2);
SELECT tDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point(1 1 1)', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point(1 1 1)', 2);

SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point Z empty', 2);
SELECT tDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point Z empty', 2);
SELECT tDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point Z empty', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point Z empty', 2);

-- Test for NULL inputs since the function is not STRICT
SELECT tDwithin(NULL::tgeompoint, tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', NULL::tgeompoint, 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01', NULL);

-- Coverage
SELECT tDwithin(tgeompoint '(Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'Point(0 1)', 1);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02)', geometry 'Point(2 3)', 1);
SELECT tDwithin(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02)', geometry 'Point(2 3)', 1);

SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(1 3)@2001-01-03]', geometry 'Point(1 2)', 0);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-03]', geometry 'Point(1 3)', 0);
SELECT tDwithin(tgeompoint '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeompoint '[Point(1 0)@2001-01-01, Point(2 0)@2001-01-02]', 1);
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeompoint '[Point(1 0)@2001-01-01, Point(2 0)@2001-01-02]', 1);
SELECT tDwithin(tgeompoint '[Point(0 1)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '[Point(2 0)@2001-01-01, Point(1 0)@2001-01-02]', 1);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '[Point(2 0)@2001-01-01, Point(1 1)@2001-01-02]', 1);
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeompoint '[Point(0 2)@2001-01-01, Point(1 3)@2001-01-02]', 1);
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeompoint '[Point(4 0)@2001-01-01, Point(3 1)@2001-01-02]', 0);

SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03, Point(3 3)@
2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]
,[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 1);

SELECT tDwithin(tgeompoint 'Interp=Step;[Point(2 0)@2001-01-01, Point(2 2)@2001-01-05]',
  tgeompoint 'Interp=Step;[Point(1 0)@2001-01-01, Point(2 0)@2001-01-05]', 1);
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(2 2)@2001-01-05]',
  tgeompoint 'Interp=Step;[Point(0 1)@2001-01-01, Point(2 0)@2001-01-05]', 1);
SELECT tDwithin(tgeompoint '[Point(1 0)@2001-01-01, Point(1 4)@2001-01-05]',
  tgeompoint 'Interp=Step;[Point(1 2)@2001-01-01, Point(1 3)@2001-01-05]', 1);

-- Step interpolation
SELECT tDwithin(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

-- Mixed 2D/3D
SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01', 2);

-- A zero distance is the intersection relationship, for every interpolation
-- and for a geometry of any dimension
SELECT tDwithin(tgeompoint 'Point(0 0)@2001-01-01', geometry 'Linestring(0 -5,0 5)', 0);
SELECT tDwithin(geometry 'Linestring(0 -5,0 5)', tgeompoint 'Point(0 0)@2001-01-01', 0);
SELECT tDwithin(tgeompoint 'Point(0 0)@2001-01-01', geometry 'MultiPoint(0 0,1 1)', 0);
SELECT tDwithin(tgeompoint 'Point(0 0)@2001-01-01', geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', 0);
SELECT tDwithin(tgeompoint '{Point(-3 0)@2001-01-01, Point(0 0)@2001-01-02}', geometry 'Linestring(0 -5,0 5)', 0);
SELECT tDwithin(tgeompoint 'Interp=Step;[Point(-3 0)@2001-01-01, Point(0 0)@2001-01-03]', geometry 'Linestring(0 -5,0 5)', 0);
SELECT tDwithin(tgeompoint '[Point(-3 0)@2001-01-01, Point(3 0)@2001-01-03]', geometry 'Linestring(0 -5,0 5)', 0);
-- A strictly positive distance keeps the expanded geometry
SELECT tDwithin(tgeompoint 'Point(0 0)@2001-01-01', geometry 'Linestring(3 -5,3 5)', 2);

-- Coverage
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(5 5)@2001-01-05, Point(7 7)@2001-01-07]}', tgeompoint '{Point(3 3)@2001-01-03, Point(4 4)@2001-01-04}', 1);
SELECT tDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02),(Point(2 2)@2001-01-02, Point(3 3)@2001-01-03)}', tgeomPoint '{[Point(2.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02], [Point(2.5 2.5)@2001-01-03,Point(2.5 2.5)@2001-01-04]}', 1);

/* Errors */
SELECT tDwithin(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)', 2);
SELECT tDwithin(tgeompoint 'SRID=5676;Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Linestring(1 1,2 2)', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1,2 2)', 2);
SELECT tDwithin(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(0 0)', -1);
SELECT tDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(0 0 0)', -1);

-- A 3D and a 2D temporal point are within a distance in 2D, in either order
-- and against a geometry, and two 3D temporal points in 3D
SELECT tDwithin(tgeompoint '[Point(0 0 5)@2001-01-01, Point(2 0 5)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03]', 1.2);
SELECT tDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03]', tgeompoint '[Point(0 0 5)@2001-01-01, Point(2 0 5)@2001-01-03]', 1.2);
SELECT tDwithin(tgeompoint '[Point(0 0 5)@2001-01-01, Point(2 0 5)@2001-01-03]', geometry 'Point(1 1)', 1.2);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(2 0 0)@2001-01-03]', tgeompoint '[Point(0 1 5)@2001-01-01, Point(2 1 5)@2001-01-03]', 1.2);

-- Temporal geography points, the crossings of the geodetic distance on the
-- spheroid and on the sphere
SELECT tDwithin(geography 'Point(1 0.1)', tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', 15000);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geography 'Point(1 0.1)', 15000, false);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(0 2)@2001-01-03]', geography 'Point(0.1 1)', 15000);
SELECT tDwithin(tgeogpoint '{[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03], [Point(2 0)@2001-01-04, Point(0 0)@2001-01-06]}', geography 'Point(1 0.1)', 15000);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', tgeogpoint '[Point(1 1)@2001-01-01, Point(1 -1)@2001-01-03]', 20000, false);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', tgeogpoint 'Interp=Step;[Point(1 0.1)@2001-01-01, Point(1 0.1)@2001-01-03]', 15000);
-- A step point far from a linear one during the segment, at its position at
-- the end, on the spheroid and on the sphere
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', tgeogpoint 'Interp=Step;[Point(32 0)@2001-01-01, Point(2 0)@2001-01-03]', 15000);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', tgeogpoint 'Interp=Step;[Point(32 0)@2001-01-01, Point(2 0)@2001-01-03]', 15000, false);
-- Two points beyond the distance over the whole segment
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geography 'Point(1 5)', 15000);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geography 'Point(1 5)', 15000, false);
-- A pass grazing the distance, a distance at a single instant, and no crossing
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geography 'Point(1 0.1)', 11058.42769490227);
SELECT tDwithin(tgeogpoint 'Point(1 0)@2001-01-01', geography 'Point(1 0.1)', 15000);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geography 'Point(1 0.5)', 15000);
-- A segment between antipodal positions states no great circle
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(180 0)@2001-01-03]', geography 'Point(1 0.1)', 15000);
/* Errors */
-- On the sphere such a segment states no great circle
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(180 0)@2001-01-03]', geography 'Point(1 0.1)', 15000, false);
-- At a distance of zero the point is where it is equal: on the equator it
-- reaches Point(1 0) at 2001-01-02 and at no other instant
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geography 'Point(1 0)', 0);
SELECT tDwithin(geography 'Point(1 0)', tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', 0);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', tgeogpoint '[Point(1 0)@2001-01-01, Point(1 0)@2001-01-03]', 0);
-- Against a polygon, on the spheroid
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geography 'Polygon((0 1,1 1,1 2,0 1))', 15000);

-------------------------------------------------------------------------------

-- Two temporal values of different dimensions read the dimensions both have
SELECT tIntersects(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]');
SELECT tDisjoint(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-03]');
SELECT tIntersects(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', geometry 'Point(1 0)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geometry 'Point(1 0 7)');
SELECT tDisjoint(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', geometry 'Point(1 0)');
SELECT tDwithin(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', geometry 'Point(1 1)', 1);
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', geometry 'Point(1 1 9)', 1);
SELECT tDwithin(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-03]', 1);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- tIntersects and tDisjoint of a temporal geography point and a geography
-------------------------------------------------------------------------------

SELECT tIntersects(tgeogpoint 'Interp=Step;[Point(0.5 2.5)@2001-01-01, Point(1.5 2.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))');
SELECT tIntersects(geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', tgeogpoint 'Interp=Step;[Point(0.5 2.5)@2001-01-01, Point(1.5 2.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]');
SELECT tDisjoint(tgeogpoint '{Point(0.5 2.5)@2001-01-01, Point(1.5 2.5)@2001-01-02}', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))');
SELECT tDisjoint(geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', tgeogpoint '{Point(0.5 2.5)@2001-01-01, Point(1.5 2.5)@2001-01-02}');
SELECT tIntersects(tgeogpoint '[Point(1.5 0)@2001-01-01, Point(1.5 1)@2001-01-02]', geography 'Point(1.5 0.5)');
SELECT tDisjoint(geography 'Point(1.5 0.5)', tgeogpoint '[Point(1.5 0)@2001-01-01, Point(1.5 1)@2001-01-02]');
SELECT tDwithin(tgeogpoint 'Interp=Step;[Point(0.5 2.5)@2001-01-01, Point(1.5 2.5)@2001-01-02]', geography 'Linestring(0 0,0 3)', 60000);
/* A linear temporal geography point against a line or a polygon, on the sphere */
SELECT tIntersects(tgeogpoint '[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))');
SELECT tDisjoint(geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', tgeogpoint '[Point(-1 1.5)@2001-01-01, Point(4 1.5)@2001-01-02]');
SELECT tIntersects(tgeogpoint '[Point(-1 1.5)@2001-01-01, Point(1 1.5)@2001-01-02]', geography 'Linestring(0 0,0 3,3 3)');
SELECT tIntersects(tgeogpoint '[Point(0 2)@2001-01-01, Point(0 4)@2001-01-02]', geography 'Linestring(0 0,0 3,3 3)');
SELECT tIntersects(tgeogpoint '[Point(0.5 1.5)@2001-01-01, Point(2.5 1.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,0 3,0 0),(1 1,2 1,2 2,1 2,1 1))');
SELECT tIntersects(tgeogpoint '{[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02], [Point(-1 1.5)@2001-01-03, Point(4 1.5)@2001-01-04]}', geography 'MultiPolygon(((0 0,1 0,1 1,0 1,0 0)),((2 2,3 2,3 3,2 3,2 2)))');
SELECT tDwithin(tgeogpoint '[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', 50000, false);
SELECT tDwithin(tgeogpoint '[Point(-1 -0.0001)@2001-01-01, Point(1 -0.0001)@2001-01-02]', geography 'GeometryCollection(Point(1.5 1.5),Linestring(0 0,3 0))', 10000, false);
-- On the spheroid, the default, and on the sphere, which answer differently at
-- a latitude of 60 degrees
SELECT tDwithin(tgeogpoint '[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', 50000);
SELECT tDwithin(tgeogpoint '[Point(-1 59.7)@2001-01-01, Point(4 59.8)@2001-01-02]', geography 'Polygon((0 60,3 60,3 63,2 63,2 61,1 61,1 63,0 63,0 60))', 22834, true);
SELECT tDwithin(tgeogpoint '[Point(-1 59.7)@2001-01-01, Point(4 59.8)@2001-01-02]', geography 'Polygon((0 60,3 60,3 63,2 63,2 61,1 61,1 63,0 63,0 60))', 22834, false);
-- A point that crosses a line or passes a point meets it at the microsecond
-- nearest to the instant, a tie at the even one, and lies on a line or in a
-- polygon at the whole microseconds it does
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Linestring(3.3 -1,3.3 1)');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Linestring(2.5 -1,2.5 1)');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Linestring(3.5 -1,3.5 1)');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Linestring(0.25 -1,0.25 1)');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'MultiPoint(1.25 0,7.75 0)');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Linestring(2.5 0,5.5 0)');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Linestring(2.25 0,2.75 0)');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.5 -1,5.5 -1,5.5 1,2.5 1,2.5 -1))');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.25 -1,2.75 -1,2.75 1,2.25 1,2.25 -1))');
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Linestring(3.5 -1,3.5 1)', 0, false);
-- Halfway along a parallel, between two opposite latitudes and over a pole, and
-- next to the edge of a polygon
SELECT tIntersects(tgeogpoint '[Point(0 10)@2001-01-01, Point(10 10)@2001-01-01 00:00:00.000007]', geography 'Linestring(5 0,5 20)');
SELECT tIntersects(tgeogpoint '[Point(0 10)@2001-01-01, Point(10 -10)@2001-01-01 00:00:00.000005]', geography 'MultiPoint(5 0,5 1)');
SELECT tIntersects(tgeogpoint '[Point(0 80)@2001-01-01, Point(180 80)@2001-01-01 00:00:00.00001]', geography 'Linestring(90 80,0 90)');
SELECT tIntersects(tgeogpoint '[Point(-175 0)@2001-01-01, Point(-75 0)@2001-01-01 00:00:00.000007]', geography 'Polygon((-117.85714285714286 -1,-116.85714285714286 -1,-116.85714285714286 1,-117.85714285714286 1,-117.85714285714286 -1))');
-- A segment whose half microseconds no double holds
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2201-01-01]', geography 'Polygon((5 -1,20 -1,20 1,5 1,5 -1))');
-- Along a meridian, over an edge on the equator at a microsecond
SELECT tIntersects(tgeogpoint '[Point(0 7)@2001-01-01, Point(0 -18)@2001-01-01 00:01:40]', geography 'Polygon((-1 0,1 0,1 1,-1 1,-1 0))');
-- Along the equator, over an edge at a microsecond whose longitude is no double
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(1.0000000000000002 0)@2001-01-01 00:00:00.000004]', geography 'Polygon((1.5 1,3.3306690738754696e-16 -1,-1 1,1.5 1))', 1);
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(1.0000000000000002 0)@2001-01-01 00:00:00.000004]', geography 'Polygon((1.5 1,3.3306690738754696e-16 -1,-1 1,1.5 1))');
SELECT tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-01 00:00:00.000006]', geography 'Polygon((0 -1,1 1,-1 1,0 -1))');
-- Along a quarter of the equator, a line and a polygon with a border on a meridian
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(90 0)@2001-01-02]', geography 'Linestring(45 -10,45 10)', 1000);
SELECT tDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(90 0)@2001-01-02]', geography 'Polygon((45 -10,60 -10,60 10,45 10,45 -10))', 100000);
-- Over more than a century
SELECT tIntersects(tgeogpoint '[Point(0 1)@1900-01-01, Point(10 1)@2001-01-01]', geography 'Linestring(5 0,5 2)');

-------------------------------------------------------------------------------
-- tDwithin of a temporal point with linear interpolation and a geometry, both
-- in 3D
-------------------------------------------------------------------------------

-- The geometry is above the point by more than the distance
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(10 0 0)@2001-01-11]', geometry 'Linestring(0 0 100,10 0 100)', 2);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(10 0 0)@2001-01-11]', geometry 'MultiPoint((3 0 100),(7 0 100))', 2);
SELECT tDwithin(geometry 'Polygon((0 -1 100,10 -1 100,10 1 100,0 1 100,0 -1 100))', tgeompoint '[Point(0 0 0)@2001-01-01, Point(10 0 0)@2001-01-11]', 2);
-- The point rises towards a line and a polygon and leaves them, and touches the
-- distance of a line at one instant
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-11]', geometry 'Linestring(0 -4 5,0 4 5)', 2);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-11]', geometry 'Linestring(3 -4 5,3 4 5)', 3);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-11]', geometry 'Polygon((-9 -9 5,9 -9 5,9 9 5,-9 9 5,-9 -9 5))', 2);
-- Above the hole of a polygon, the point is farther than the distance
SELECT tDwithin(tgeompoint '[Point(-1 5 1)@2001-01-01, Point(11 5 1)@2001-01-13]', geometry 'Polygon((0 0 0,10 0 0,10 10 0,0 10 0,0 0 0),(3 3 0,3 7 0,7 7 0,7 3 0,3 3 0))', 1);
-- A sloped polygon, a TIN, and a collection
SELECT tDwithin(tgeompoint '[Point(-5 4 5)@2001-01-01, Point(15 4 5)@2001-01-21]', geometry 'Polygon((0 0 0,8 0 6,8 8 6,0 8 0,0 0 0))', 1);
SELECT tDwithin(tgeompoint '[Point(1 1 -5)@2001-01-01, Point(1 1 5)@2001-01-11]', geometry 'TIN Z (((0 0 0,8 0 0,0 8 0,0 0 0)),((0 0 0,8 0 0,0 0 8,0 0 0)))', 1);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 20)@2001-01-21]', geometry 'GeometryCollection(Point(0 1 3),Linestring(0 -4 8,0 4 8),Polygon((-9 -9 15,9 -9 15,9 9 15,-9 9 15,-9 -9 15)))', 1);
-- Inside a closed surface the point is far from it, inside a solid it is not
SELECT tDwithin(tgeompoint '[Point(-8 2 2)@2001-01-01, Point(12 2 2)@2001-01-21]', geometry 'PolyhedralSurface Z (((0 0 0,0 4 0,4 4 0,4 0 0,0 0 0)),((0 0 0,0 4 0,0 4 4,0 0 4,0 0 0)),((0 0 0,4 0 0,4 0 4,0 0 4,0 0 0)),((4 4 4,0 4 4,0 0 4,4 0 4,4 4 4)),((4 4 4,4 0 4,4 0 0,4 4 0,4 4 4)),((4 4 4,4 4 0,0 4 0,0 4 4,4 4 4)))', 0.5);
SELECT tDwithin(tgeompoint '[Point(-8 2 2)@2001-01-01, Point(12 2 2)@2001-01-21]', geometry(stbox 'STBOX Z((0,0,0),(4,4,4))'), 0.5);
-- The point passes within the distance of the faces of the solid between two
-- microseconds
SELECT tDwithin(tgeompoint '[Point(-1 2 2)@2001-01-01 00:00:00, Point(6 2 2)@2001-01-01 00:00:03]', geometry(stbox 'STBOX Z((0,0,0),(4,4,4))'), 0.0000001);
-- Sequence set, exclusive bound, one instant, point at rest
SELECT tDwithin(tgeompoint '{[Point(0 0 0)@2001-01-01, Point(0 0 2)@2001-01-02], [Point(0 0 2)@2001-01-04, Point(0 0 0)@2001-01-05]}', geometry 'Linestring(0 0 3,1 0 3)', 2);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 2)@2001-01-03)', geometry 'Linestring(0 -4 5,0 4 5)', 3);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01]', geometry 'Linestring(0 0 1,1 0 1)', 1);
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 0)@2001-01-02]', geometry 'Linestring(0 0 1,1 0 1)', 1);
/* Errors */
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(5 0 10)@2001-01-11]', geometry 'CircularString(0 0 5,2 2 5,4 0 5)', 1);

-------------------------------------------------------------------------------
-- tIntersects and tDisjoint of a temporal point with linear interpolation and a
-- geometry, both in 3D
-------------------------------------------------------------------------------

-- The point meets the geometry at one instant, along a part of it, or not at all
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-11]', geometry 'Linestring(0 -4 5,0 4 5)');
SELECT tIntersects(geometry 'Polygon((-1 -4 5,1 -4 5,1 4 5,-1 4 5,-1 -4 5))', tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-11]');
SELECT tIntersects(tgeompoint '[Point(-5 0 5)@2001-01-01, Point(5 0 5)@2001-01-11]', geometry 'Polygon((-1 -4 5,1 -4 5,1 4 5,-1 4 5,-1 -4 5))');
SELECT tIntersects(tgeompoint '[Point(-1 0 0)@2001-01-01, Point(1 0 10)@2001-01-11]', geometry 'MultiLinestring((-1 0 0,-1 1 0),(-0.5 0 100,1 0 100))');
SELECT tDisjoint(tgeompoint '[Point(-1 0 0)@2001-01-01, Point(1 0 10)@2001-01-11]', geometry 'MultiLinestring((-1 0 0,-1 1 0),(-0.5 0 100,1 0 100))');
SELECT tDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-11]', geometry 'Linestring(0 -4 5,0 4 5)', 0);
-- A line crossed, a point passed and a polygon gone through are met at the
-- microsecond nearest to the instant, a tie at the even one
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01 00:00:00, Point(0 0 3)@2001-01-01 00:00:00.000002]', geometry 'Linestring(0 -1 1,0 1 1)');
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry 'Linestring(0 -1 3.5,0 1 3.5)');
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry 'MultiPoint(0 0 1.25,0 0 7.75)');
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry 'Polygon((-1 -1 2.5,2 -1 2.5,-1 2 2.5,-1 -1 2.5))');
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry 'Linestring(0 -1 0.25,0 1 0.25)');
-- A line followed, a polygon in whose plane the point moves and a solid are
-- met during the whole microseconds at which the point is on them
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry 'Linestring(0 0 2.5,0 0 5.5)');
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry 'Linestring(0 0 2.25,0 0 2.75)');
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry 'Polygon((0 -1 2.5,0 1 2.5,0 1 5.5,0 -1 5.5,0 -1 2.5))');
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry(stbox 'STBOX Z((-1,-1,2.5),(1,1,5.5))'));
SELECT tIntersects(tgeompoint '[Point(0 0 0)@2001-01-01, Point(0 0 10)@2001-01-01 00:00:00.00001]', geometry(stbox 'STBOX Z((-1,-1,2.25),(1,1,2.75))'));
-- The plane fitted to the vertices, which lie in none, passes under all of them
-- where the point crosses it
SELECT tIntersects(tgeompoint '[Point(1 1 -20)@2001-01-01, Point(1 1 20)@2001-01-01 00:00:00.00004]', geometry 'Polygon Z((0 0 0,8 0 0,8 8 8,0 8 0,0 0 0))');
-- The foot on the fitted plane enters the polygon far from the edge it crosses
SELECT tDwithin(tgeompoint '[Point Z(-5 1.25 0)@2001-01-01, Point Z(7 1.25 0)@2001-01-01 00:00:00.000012]', geometry 'Polygon Z((0 0 1,10 0 -1,10 10 1,0 10 -1,0 0 1))', 0.25);
-- The foot on the fitted plane is on the boundary of the polygon at the start
-- alone
SELECT tDwithin(tgeompoint '[Point Z(7 0 8)@2001-01-01, Point Z(7 -1 8)@2001-01-01 00:00:00.000004]', geometry 'Polygon Z((-2 0 0,0 8 0,7 8 8,9 0 8,-2 0 0))', 0.5);
-- The foot on the fitted plane follows two edges that double back on its line
SELECT tDwithin(tgeompoint '[Point Z(0 8 8)@2001-01-01, Point Z(0 0 8)@2001-01-01 00:00:00.000008]', geometry 'Polygon Z((0 0 0,-2 8 0,0 8 8,1.5 2 8,0 6 8,0.5 0 4,0 0 0))', 0.25);

-------------------------------------------------------------------------------
-- Only the bounds of a sequence are excluded, never the instants between them
-------------------------------------------------------------------------------

-- The point touches the polygon, or the distance to it, at the second instant
SELECT tIntersects(tgeompoint '(Point(-3 1)@2001-01-01, Point(0 1)@2001-01-02, Point(-3 1)@2001-01-03]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT tDisjoint(tgeompoint '(Point(-3 1)@2001-01-01, Point(0 1)@2001-01-02, Point(-3 1)@2001-01-03]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT tDwithin(tgeompoint '(Point(-3 1)@2001-01-01, Point(-1 1)@2001-01-02, Point(-3 1)@2001-01-03]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', 1);
-- The point reaches a line, or a point, at the second instant
SELECT tIntersects(tgeompoint '(Point(-3 1)@2001-01-01, Point(0 1)@2001-01-02, Point(-3 1)@2001-01-03)', geometry 'Linestring(0 0,0 2)');
SELECT tIntersects(tgeompoint '(Point(-3 1)@2001-01-01, Point(0 1)@2001-01-02, Point(3 1)@2001-01-03)', geometry 'Point(0 1)');
SELECT atGeometry(tgeompoint '(Point(-3 1)@2001-01-01, Point(0 1)@2001-01-02, Point(-3 1)@2001-01-03)', geometry 'Linestring(0 0,0 2)');
-- The point is in the polygon up to an excluded bound
SELECT tIntersects(tgeompoint '(Point(1 1)@2001-01-01, Point(5 1)@2001-01-05]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT tDwithin(tgeompoint '[Point(5 1)@2001-01-01, Point(1 1)@2001-01-05)', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', 1);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- A temporal point that crosses a line or passes a point meets it at the
-- microsecond nearest to the instant, a tie at the even one, and lies on a
-- line or in a polygon at the whole microseconds it does
-------------------------------------------------------------------------------

SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(3.3 -1,3.3 1)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(2.5 -1,2.5 1)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(3.5 -1,3.5 1)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(0.25 -1,0.25 1)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'MultiPoint(1.25 0,7.75 0)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(2.5 0,5.5 0)');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(2.25 0,2.75 0)');
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(2.5 0,5.5 0)', 0);
SELECT tDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Point(3.5 0)', 0);
SELECT whenTrue(tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(2.5 0,5.5 0)')) = getTime(atGeometry(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Linestring(2.5 0,5.5 0)'));
-- A collection answers as its parts: the corner of the triangle touched
-- between two microseconds is met at none, the line crossed is met at the
-- nearest one
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'Polygon((2.25 0,3 1,2 1,2.25 0))');
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geometry 'GeometryCollection(Polygon((2.25 0,3 1,2 1,2.25 0)),Linestring(7.75 -1,7.75 1))');
-- A bound that a sequence excludes holds nothing at the instant at which
-- another sequence starts, or ends, at another position
SELECT tIntersects(tgeompoint '{[Point(2.5 1)@2001-01-01, Point(2.5 1)@2001-01-03), [Point(9 9)@2001-01-03]}', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))');
SELECT tDwithin(tgeompoint '{[Point(9 9)@2001-01-01, Point(9 9)@2001-01-03], (Point(4 1)@2001-01-03, Point(4 1)@2001-01-05]}', geometry 'Polygon((1 0,3 0,3 2,1 2,1 0))', 1);
SELECT tIntersects(tgeompoint '{[Point(2.5 1 0)@2001-01-01, Point(2.5 1 0)@2001-01-03), [Point(9 9 0)@2001-01-03]}', geometry 'Polygon((1 0 0,3 0 0,3 2 0,1 2 0,1 0 0))');
SELECT tCovers(geography 'Polygon((1 0,3 0,3 2,1 2,1 0))', tgeogpoint '{[Point(9 9)@2001-01-01, Point(9 9)@2001-01-03], (Point(2.5 1)@2001-01-03, Point(2.5 1)@2001-01-05]}');
-- The boundary of several areas is that of their union: an edge within another
-- area, or shared by two, is not on it
SELECT tContains(geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 1,3 1,3 3,1 3,1 1)))', tgeompoint '[Point(0.5 1.5)@2001-01-01, Point(3.5 1.5)@2001-01-04]');
SELECT tTouches(tgeompoint '[Point(0.5 1.5)@2001-01-01, Point(3.5 1.5)@2001-01-04]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 1,3 1,3 3,1 3,1 1)))');
SELECT tTouches(tgeompoint '[Point(2 0)@2001-01-01, Point(2 3)@2001-01-04]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 1,3 1,3 3,1 3,1 1)))');
SELECT tContains(geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))', tgeompoint '[Point(1 1)@2001-01-01, Point(3 1)@2001-01-03]');
SELECT tTouches(tgeompoint '{Point(2 1)@2001-01-01, Point(2 2)@2001-01-02}', geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))');
-- So for areas bounded by arcs
SELECT tTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(12 0)@2001-01-13]', geometry 'GeometryCollection(CurvePolygon(CircularString(0 0,5 5,10 0,5 -5,0 0)),Polygon((8 -2,12 -2,12 2,8 2,8 -2)))');
SELECT tTouches(tgeompoint '[Point(13 4)@2001-01-01, Point(-11 -8)@2001-01-13]', geometry 'GeometryCollection(CurvePolygon(CircularString(5 0,-5 0,5 0)))');
SELECT tContains(geometry 'GeometryCollection(CurvePolygon(CircularString(5 0,-5 0,5 0)))', tgeompoint '[Point(13 4)@2001-01-01, Point(-11 -8)@2001-01-13]');
SELECT tTouches(tgeompoint '[Point(500279.59 6000346.44)@2001-01-01, Point(500291.59 6000346.35)@2001-01-01 01:00:00]', geometry 'GeometryCollection(CurvePolygon(CircularString(500292 6000349,500287 6000354,500282 6000349,500287 6000344,500292 6000349)))');
SELECT tTouches(tgeompoint '[Point(5 0)@2001-01-01, Point(1 8)@2001-01-01 00:00:00.0002]', geometry 'GeometryCollection(CurvePolygon(CircularString(5 0,0 5,-5 0,0 -5,5 0)),Polygon((5 0,1 8,1 -2,5 0)))');
SELECT tContains(geometry 'GeometryCollection(CurvePolygon(CircularString(5 0,0 5,-5 0,0 -5,5 0)),Polygon((5 0,1 8,1 -2,5 0)))', tgeompoint '[Point(5 0)@2001-01-01, Point(1 8)@2001-01-01 00:00:00.0002]');
SELECT tTouches(tgeompoint '[Point(-50 0)@2001-01-01, Point(31 0)@2001-01-01 00:00:01]', geometry 'GeometryCollection(Polygon((-50 0,50 0,0 50,-50 0)),CurvePolygon(CircularString(5 1,-5 1,5 1)))');
SELECT tContains(geometry 'GeometryCollection(Polygon((-50 0,50 0,0 50,-50 0)),CurvePolygon(CircularString(5 1,-5 1,5 1)))', tgeompoint '[Point(-50 0)@2001-01-01, Point(31 0)@2001-01-01 00:00:01]');
SELECT tTouches(tgeompoint '[Point(-2 4)@2001-01-01, Point(16 -2)@2001-01-01 00:00:00.001001)', geometry 'GeometryCollection(CurvePolygon(CompoundCurve(CircularString(2 -1,5 -2,5 8),(5 8,2 -1))),CurvePolygon(CompoundCurve(CircularString(10 0,5 5,1 3),(1 3,10 0))))');
-- The boundary of lines is the points at which an odd number of them end
SELECT tTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(4 0)@2001-01-05]', geometry 'GeometryCollection(Linestring(0 0,2 0),Linestring(2 0,3 0),Linestring(3 -1,3 1))');
SELECT tContains(geometry 'GeometryCollection(Linestring(0 0,2 0),Linestring(2 0,3 0),Linestring(3 -1,3 1))', tgeompoint '[Point(0 0)@2001-01-01, Point(4 0)@2001-01-05]');
-- A point in the interior of the areas or of the lines is in that of a
-- collection of both
SELECT tTouches(tgeompoint '[Point(-1 1)@2001-01-01, Point(5 1)@2001-01-07]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Linestring(1 1,4 1))');
SELECT tContains(geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Linestring(1 1,4 1))', tgeompoint '[Point(-1 1)@2001-01-01, Point(5 1)@2001-01-07]');
-- A member enclosing no area is on the boundary of a multipolygon where no other
-- one holds it, and is a line of a collection
SELECT tTouches(tgeompoint '[Point(-1 0)@2001-01-01, Point(7 0)@2001-01-09]', geometry 'MultiPolygon(((0 0,2 0,4 0,0 0)),((3 -1,6 -1,6 1,3 1,3 -1)))');
SELECT tTouches(tgeompoint '[Point(-1 0)@2001-01-01, Point(4 5)@2001-01-01 00:00:01.000002]', geometry 'MultiPolygon(((2 2,3 2,3 5,2 5,2 2)),((2 3,4 5,3 4,2 3)))');
SELECT tTouches(tgeompoint '[Point(3 0)@2001-01-01, Point(6 0)@2001-01-01 00:00:00.001001]', geometry 'MultiSurface(CurvePolygon(CircularString(5 0,-5 0,5 0)),Polygon((5 0,7 0,9 0,5 0)))');
SELECT tTouches(tgeompoint '[Point(0 6000084)@2001-01-01, Point(0 6000094)@2001-01-01 23:59:59.999999]', geometry 'GeometryCollection(Polygon((0 5998000,0 6002000,2000 6000000,0 5998000)),CurvePolygon(CircularString(2 6000099,2 6000089,2 6000099)))');
SELECT tTouches(tgeompoint '[Point(499998 5999996)@2001-01-01, Point(500002 6000000)@2001-01-01 00:00:02]', geometry 'GeometryCollection(CurvePolygon(CircularString(500006 6000006,499999 6000004,500005 5999998,500007 6000005,500006 6000006)),CurvePolygon(CircularString(499994 6000004,500000 5999991,499994 6000004)))');
SELECT tContains(geometry 'GeometryCollection(CurvePolygon(CircularString(500006 6000006,499999 6000004,500005 5999998,500007 6000005,500006 6000006)),CurvePolygon(CircularString(499994 6000004,500000 5999991,499994 6000004)))', tgeompoint '[Point(499998 5999996)@2001-01-01, Point(500002 6000000)@2001-01-01 00:00:02]');
SELECT tTouches(tgeompoint '[Point(7 0)@2001-01-01, Point(1 0)@2001-01-07]', geometry 'MultiSurface(Polygon((0 0,4 0,8 0,0 0)))');
SELECT tContains(geometry 'MultiSurface(CurvePolygon(CircularString(13 34,-17 -6,13 34)),Polygon((23 14,29 22,35 30,23 14)))', tgeompoint '[Point(26 18)@2001-01-01, Point(32 26)@2001-01-02]');
SELECT tTouches(tgeompoint '[Point(26 18)@2001-01-01, Point(32 26)@2001-01-02]', geometry 'MultiSurface(CurvePolygon(CircularString(13 34,-17 -6,13 34)),Polygon((23 14,29 22,35 30,23 14)))');
SELECT tTouches(tgeompoint '[Point(-1 0)@2001-01-01, Point(7 0)@2001-01-09]', geometry 'GeometryCollection(Polygon((0 0,2 0,4 0,0 0)),Polygon((3 -1,6 -1,6 1,3 1,3 -1)))');
-- A run along two edges is one, whether or not a microsecond is at their end
SELECT tTouches(tgeompoint '[Point(9 4)@2001-01-01, Point(4 4)@2001-01-01 00:00:10.000001]', geometry 'MultiPolygon(((3 4,6 4,6 6,3 6,3 4)),((6 4,9 4,9 6,6 6,6 4)))');
SELECT tTouches(tgeompoint '(Point(0 0)@2001-01-01, Point(9 0)@2001-01-01 00:00:00.000002]', geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0)),((4 0,9 0,9 4,4 4,4 0)))');
SELECT tContains(geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0)),((4 0,9 0,9 4,4 4,4 0)))', tgeompoint '[Point(0 0)@2001-01-01, Point(9 0)@2001-01-01 00:00:00.000001]');
SELECT tTouches(tgeompoint '[Point(4 3)@2001-01-01, Point(4 10)@2001-01-01 00:00:00.0001]', geometry 'MultiPolygon(((2 3,4 3,4 7,2 7,2 3)),((4 7,4 8,4 10,4 7)))');

-------------------------------------------------------------------------------
-- The restriction and the covers hold the microseconds that tIntersects states,
-- the touches those at which the point meets the edges, and the contains the
-- first without the second
SELECT getTime(atGeometry(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.5 -1,5.5 -1,5.5 1,2.5 1,2.5 -1))'));
SELECT getTime(atGeometry(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((3 -1,6 -1,6 1,3 1,3 -1))'));
SELECT atGeometry(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.25 -1,2.75 -1,2.75 1,2.25 1,2.25 -1))') IS NULL;
SELECT whenTrue(tCovers(geography 'Polygon((3 -1,6 -1,6 1,3 1,3 -1))', tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]'));
SELECT whenTrue(tContains(geography 'Polygon((2.5 -1,5.5 -1,5.5 1,2.5 1,2.5 -1))', tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]'));
SELECT whenTrue(tContains(geography 'Polygon((3 -1,6 -1,6 1,3 1,3 -1))', tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]'));
SELECT whenTrue(tTouches(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.5 -1,5.5 -1,5.5 1,2.5 1,2.5 -1))'));
SELECT whenTrue(tTouches(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((3 -1,6 -1,6 1,3 1,3 -1))'));
SELECT whenTrue(tTouches(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.25 -1,2.75 -1,2.75 1,2.25 1,2.25 -1))'));
SELECT getTime(atGeometry(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.5 -1,5.5 -1,5.5 1,2.5 1,2.5 -1))')) = whenTrue(tIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.00001]', geography 'Polygon((2.5 -1,5.5 -1,5.5 1,2.5 1,2.5 -1))'));
-- A pole has every longitude, and the meridian at 180 degrees is that at -180
SELECT whenTrue(tCovers(geography 'Polygon((4 -87,-19 -89,4 -90,26 -89,4 -87))', tgeogpoint '[Point(60 -90)@2001-01-01, Point(60 -80)@2001-01-02]'));
SELECT whenTrue(tTouches(tgeogpoint '[Point(170 0)@2001-01-01, Point(180 0)@2001-01-02]', geography 'Polygon((-180 -1,-170 -1,-170 1,-180 1,-180 -1))'));
SELECT eTouches(tgeogpoint '[Point(170 0)@2001-01-01, Point(180 0)@2001-01-02]', geography 'Polygon((-180 -1,-170 -1,-170 1,-180 1,-180 -1))');

-------------------------------------------------------------------------------
-- The height of a geography enters the temporal relationships
-- Rising by 100 meters a day at one place
SELECT tDwithin(tgeogpoint '[Point Z(0 0 0)@2001-01-01, Point Z(0 0 1000)@2001-01-11]', geography 'Point Z(0 0 500)', 100);
SELECT tDwithin(tgeogpoint '[Point Z(0 0 0)@2001-01-01, Point Z(0 0 1000)@2001-01-11]', geography 'Point Z(0 0 2000)', 1000);
SELECT tDwithin(tgeogpoint '[Point Z(0 0 0)@2001-01-01, Point Z(0 0 1000)@2001-01-11]', geography 'Point Z(0 0 2000)', 999);
SELECT tDwithin(tgeogpoint '[Point Z(0 0 0)@2001-01-01, Point Z(0 0 1000)@2001-01-11]', tgeogpoint '[Point Z(0 0 1000)@2001-01-01, Point Z(0 0 0)@2001-01-11]', 200);
SELECT tDwithin(tgeogpoint '[Point Z(0 0 0)@2001-01-01, Point Z(0 0 1000)@2001-01-11]', geography 'Linestring Z(0 0 300,0 0.01 300)', 100);
SELECT tIntersects(tgeogpoint '[Point Z(0 0 0)@2001-01-01, Point Z(0 0 1000)@2001-01-11]', geography 'Linestring Z(0 0 300,0 0.01 300)');
-- Above a route, and through it
SELECT tIntersects(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 300,0 1 300)');
SELECT tDwithin(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 300,0 1 300)', 199);
SELECT tIntersects(tgeogpoint '[Point Z(-1 0 0)@2001-01-01, Point Z(1 0 100)@2001-01-11]', tgeogpoint '[Point Z(0 -1 100)@2001-01-01, Point Z(0 1 0)@2001-01-11]');
SELECT tIntersects(tgeogpoint '[Point Z(-1 0 0)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 100,0 1 0)');
-- A line with heights at a distance of a quarter of the earth
SELECT tDwithin(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 300,0 1 300)', 9600000);

-------------------------------------------------------------------------------
