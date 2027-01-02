-------------------------------------------------------------------------------
-- eContains
-------------------------------------------------------------------------------

SELECT eContains(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eContains(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eContains(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eContains(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT eContains(geometry 'Linestring(1 1,3 3)', tgeompoint '[Point(4 2)@2001-01-01, Point(2 4)@2001-01-02]');
SELECT eContains(geometry 'Linestring(1 1,3 3,1 1)', tgeompoint '[Point(4 2)@2001-01-01, Point(2 4)@2001-01-02]');
SELECT eContains(geometry 'Polygon((1 1,1 3,3 3,3 1,1 1))', tgeompoint '[Point(0 1)@2001-01-01, Point(4 1)@2001-01-02]');
SELECT eContains(geometry 'Polygon((1 1,1 3,3 3,3 1,1 1))', tgeompoint '[Point(1 4)@2001-01-01, Point(4 1)@2001-01-02]');

SELECT eContains(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eContains(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eContains(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eContains(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');


-- A geography contains a temporal geography point where the point lies inside
-- it and not on its boundary, exactly on the degrees: the path across the
-- meridian edge of the square meets the edge at noon and is inside after it,
-- the path along the equator runs along the edge, and the path along the
-- meridian 5 is inside the hole at noon
SELECT eContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT aContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT eContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');
SELECT aContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(2 2)@2001-01-01, Point(8 8)@2001-01-02]');
SELECT aContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint '[Point(5 2)@2001-01-01, Point(5 8)@2001-01-02]');
SELECT eContains(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Point(10 5)@2001-01-01');
SELECT eContains(geography 'Point empty', tgeogpoint 'Point(1 1)@2001-01-01');

/* Errors */
SELECT eContains(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eContains(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eContains(geometry 'Point(1 1)', tgeompoint 'Point(1 1 1)@2001-01-01');
-- A geography that is not polygonal contains a moving point only where the
-- point travels along it, which no exact kernel decides
SELECT eContains(geography 'Linestring(0 0,10 0)', tgeogpoint '[Point(5 -1)@2001-01-01, Point(5 1)@2001-01-02]');

-------------------------------------------------------------------------------
-- eCovers, aCovers
-------------------------------------------------------------------------------

SELECT eCovers(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eCovers(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eCovers(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eCovers(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT eCovers(geometry 'Linestring(1 1,3 3)', tgeompoint '[Point(4 2)@2001-01-01, Point(2 4)@2001-01-02]');
SELECT eCovers(geometry 'Polygon((1 1,1 3,3 3,3 1,1 1))', tgeompoint '[Point(1 4)@2001-01-01, Point(4 1)@2001-01-02]');

-- The point crosses the polygon between two instants and neither of them is
-- inside it, so the relationship holds over the segment although it holds at
-- no instant. It agrees with the ever intersects, a geometry covering a point
-- exactly when it intersects it
SELECT eCovers(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tgeompoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');
SELECT eIntersects(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tgeompoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');
-- The same crossing under step interpolation, where the point holds the value
-- of the first instant over the segment and so never enters the polygon
SELECT eCovers(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))', tgeompoint 'Interp=Step;[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');

-- The always semantics over a geometry that is not convex: both instants are
-- covered and the segment between them leaves through the mouth
SELECT aCovers(geometry 'Polygon((-5 -5,-5 5,5 5,5 3,-3 3,-3 -3,5 -3,5 -5,-5 -5))', tgeompoint '[Point(4 4)@2001-01-01, Point(4 -4)@2001-01-02]');
SELECT aCovers(geometry 'Polygon((-9 -9,-9 9,9 9,9 -9,-9 -9))', tgeompoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');

SELECT eCovers(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');

-- A geography covers a temporal geography point exactly on the degrees, its
-- edges the great-circle arcs between its vertices: the top edge of the
-- square rises to about 10.0374230459107 at longitude 5, so a position one
-- ulp under it is covered and one ulp above it is not, and the boundary of a
-- hole is covered
SELECT eCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Point(5 10.03742304591071)@2001-01-01');
SELECT eCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Point(5 10.037423045910714)@2001-01-01');
SELECT aCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint 'Point(4 5)@2001-01-01');
SELECT aCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint 'Point(5 5)@2001-01-01');
-- The point crosses the square between two instants and neither of them is
-- inside it
SELECT eCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(15 5)@2001-01-02]');
SELECT aCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(15 5)@2001-01-02]');
SELECT eCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Interp=Step;[Point(-5 5)@2001-01-01, Point(15 5)@2001-01-02]');
SELECT aCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(2 2)@2001-01-01, Point(8 8)@2001-01-02]');
-- The point leaves the square from its edge, covered at its first instant
SELECT eCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(10 5)@2001-01-01, Point(20 5)@2001-01-02]');
SELECT aCovers(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(10 5)@2001-01-01, Point(20 5)@2001-01-02]');
SELECT eCovers(geography 'Point empty', tgeogpoint 'Point(1 1)@2001-01-01');

/* Errors */
SELECT eCovers(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
-- A geography that is not polygonal covers a moving point only where the
-- point travels along it, which no exact kernel decides
SELECT eCovers(geography 'Linestring(0 0,10 0)', tgeogpoint '[Point(5 -1)@2001-01-01, Point(5 1)@2001-01-02]');

-------------------------------------------------------------------------------
-- eDisjoint
-------------------------------------------------------------------------------

SELECT eDisjoint(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eDisjoint(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eDisjoint(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eDisjoint(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT eDisjoint(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eDisjoint(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eDisjoint(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eDisjoint(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT eDisjoint(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT eDisjoint(geometry 'Point(1 1 1)', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT eDisjoint(geometry 'Point(1 1 1)', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT eDisjoint(geometry 'Point(1 1 1)', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');

SELECT eDisjoint(geometry 'Point Z empty', tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT eDisjoint(geometry 'Point Z empty', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT eDisjoint(geometry 'Point Z empty', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT eDisjoint(geometry 'Point Z empty', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');

SELECT eDisjoint(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point(1 1)');
SELECT eDisjoint(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point(1 1)');
SELECT eDisjoint(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point(1 1)');
SELECT eDisjoint(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)');

SELECT eDisjoint(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point empty');
SELECT eDisjoint(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point empty');
SELECT eDisjoint(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point empty');
SELECT eDisjoint(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point empty');

SELECT eDisjoint(tgeompoint 'Point(1 1 1)@2001-01-01',  geometry 'Point(1 1 1)');
SELECT eDisjoint(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}',  geometry 'Point(1 1 1)');
SELECT eDisjoint(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]',  geometry 'Point(1 1 1)');
SELECT eDisjoint(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}',  geometry 'Point(1 1 1)');

SELECT eDisjoint(tgeompoint 'Point(1 1 1)@2001-01-01',  geometry 'Point Z empty');
SELECT eDisjoint(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}',  geometry 'Point Z empty');
SELECT eDisjoint(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]',  geometry 'Point Z empty');
SELECT eDisjoint(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}',  geometry 'Point Z empty');
SELECT aContains(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eCovers(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT aCovers(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT aDisjoint(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT aIntersects(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT aDisjoint(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT aIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT aDwithin(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 1);
SELECT aDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty', 1);

SELECT eDisjoint(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT eDisjoint(geometry 'Point(1 1 1)', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT eDisjoint(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)');
SELECT eDisjoint(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}',  geometry 'Point(1 1 1)');

-- Mixed 2D/3D
SELECT eDisjoint(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eDisjoint(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1)');

-- Coverage
SELECT eDisjoint(geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))', tgeompoint '{Point(0 0)@2001-01-01, Point(0 2)@2001-01-02}');
SELECT eDisjoint(geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))', tgeompoint '[Point(0 0)@2001-01-01, Point(0 2)@2001-01-02]');
SELECT eDisjoint(geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))', tgeompoint '{[Point(0 0)@2001-01-01, Point(0 2)@2001-01-02],[Point(0 2)@2001-01-03, Point(0 0)@2001-01-04]}');
SELECT eDisjoint(geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))', tgeompoint '{Point(3 3)@2001-01-01, Point(4 4)@2001-01-02}');
SELECT eDisjoint(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02]');

/* Errors */
SELECT eDisjoint(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eDisjoint(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');

-------------------------------------------------------------------------------
-- eIntersects
-------------------------------------------------------------------------------

------------------------
-- Geo x Temporal
------------------------
-- 2D
SELECT eIntersects(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eIntersects(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eIntersects(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
-- A temporal point that stands still meets the point it stands on, and no other
SELECT eIntersects(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT eIntersects(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eIntersects(geometry 'MultiPoint(1 1,2 2)', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT eDisjoint(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT eIntersects(geometry 'Point(2 2)', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
-- Standing still for one segment and moving on the next
SELECT eIntersects(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]');
-- A point one unit in the last place off an end of a segment, off its line by
-- 1.4e-10, is never met, as the restriction to it is empty; a point the
-- segment holds is met where the restriction finds it
SELECT eIntersects(tgeompoint 'SRID=3857;[Point(11766753.807779608 2430297.6148758945)@2020-06-01 10:03:15.693069+00, Point(11766749.172422219 2430311.880690344)@2020-06-01 10:03:16.464495+00)', geometry 'SRID=3857;Point(11766753.807779608 2430297.614875895)');
SELECT atValue(tgeompoint 'SRID=3857;[Point(11766753.807779608 2430297.6148758945)@2020-06-01 10:03:15.693069+00, Point(11766749.172422219 2430311.880690344)@2020-06-01 10:03:16.464495+00)', geometry 'SRID=3857;Point(11766753.807779608 2430297.614875895)');
SELECT eIntersects(tgeompoint 'SRID=3857;[Point(11766753.255648725 2430299.3141184947)@2020-06-01 17:09:13.432584+00, Point(11766753.807779608 2430297.6148758945)@2020-06-01 17:09:13.554138+00]', geometry 'SRID=3857;Point(11766753.807779608 2430297.614875895)');
SELECT atValue(tgeompoint 'SRID=3857;[Point(11766753.255648725 2430299.3141184947)@2020-06-01 17:09:13.432584+00, Point(11766753.807779608 2430297.6148758945)@2020-06-01 17:09:13.554138+00]', geometry 'SRID=3857;Point(11766753.807779608 2430297.614875895)');
SELECT eIntersects(tgeompoint 'SRID=3857;Point(11766753.807779608 2430297.6148758945)@2020-06-01 10:03:15.693069+00', geometry 'SRID=3857;Point(11766753.807779608 2430297.614875895)');
SELECT tIntersects(tgeompoint 'SRID=3857;[Point(11766753.807779608 2430297.6148758945)@2020-06-01 10:03:15.693069+00, Point(11766749.172422219 2430311.880690344)@2020-06-01 10:03:16.464495+00)', geometry 'SRID=3857;Point(11766753.807779608 2430297.614875895)');
SELECT eIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'Point(1 1)');
SELECT atValue(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'Point(1 1)');
SELECT eIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'Point(3 3)');
-- A point a segment holds is met at its position whatever the size of the
-- segment, one too short or too long for its squared length to be a double
SELECT tIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(1e-170 1e-170)@2001-01-03]', geometry 'Point(5e-171 5e-171)');
SELECT tIntersects(tgeompoint '[Point(-1e200 0)@2001-01-01, Point(1e200 0)@2001-01-05]', geometry 'Point(-5e199 0)');
-- Empty
SELECT eIntersects(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eIntersects(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eIntersects(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
-- 3D
SELECT eIntersects(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT eIntersects(geometry 'Point(1 1 1)', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT eIntersects(geometry 'Point(1 1 1)', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT eIntersects(geometry 'Point(1 1 1)', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
-- Empty
SELECT eIntersects(geometry 'Point Z empty', tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT eIntersects(geometry 'Point Z empty', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT eIntersects(geometry 'Point Z empty', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT eIntersects(geometry 'Point Z empty', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');

-- Geography
SELECT eIntersects(geography 'Point(1.5 1.5)', tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT eIntersects(geography 'Point(1.5 1.5)', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT eIntersects(geography 'Point(1.5 1.5)', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT eIntersects(geography 'Point(1.5 1.5)', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
-- Empty
SELECT eIntersects(geography 'Point empty', tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT eIntersects(geography 'Point empty', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT eIntersects(geography 'Point empty', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT eIntersects(geography 'Point empty', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
-- 3D
SELECT eIntersects(geography 'Point(1.5 1.5 1.5)', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT eIntersects(geography 'Point(1.5 1.5 1.5)', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT eIntersects(geography 'Point(1.5 1.5 1.5)', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT eIntersects(geography 'Point(1.5 1.5 1.5)', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');
-- Empty
SELECT eIntersects(geography 'Point Z empty', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT eIntersects(geography 'Point Z empty', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT eIntersects(geography 'Point Z empty', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT eIntersects(geography 'Point Z empty', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

------------------------
-- Temporal x Geo
------------------------
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point(1 1)');
SELECT eIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point(1 1)');
SELECT eIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point(1 1)');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)');
-- Empty
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point empty');
SELECT eIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point empty');
SELECT eIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point empty');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point empty');
-- 3D
SELECT eIntersects(tgeompoint 'Point(1 1 1)@2001-01-01',  geometry 'Point(1 1 1)');
SELECT eIntersects(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}',  geometry 'Point(1 1 1)');
SELECT eIntersects(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]',  geometry 'Point(1 1 1)');
SELECT eIntersects(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}',  geometry 'Point(1 1 1)');
-- Empty
SELECT eIntersects(tgeompoint 'Point(1 1 1)@2001-01-01',  geometry 'Point Z empty');
SELECT eIntersects(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}',  geometry 'Point Z empty');
SELECT eIntersects(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]',  geometry 'Point Z empty');
SELECT eIntersects(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}',  geometry 'Point Z empty');

-- Geography
SELECT eIntersects(tgeogpoint 'Point(1.5 1.5)@2001-01-01',  geography 'Point(1.5 1.5)');
SELECT eIntersects(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}',  geography 'Point(1.5 1.5)');
SELECT eIntersects(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]',  geography 'Point(1.5 1.5)');
SELECT eIntersects(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}',  geography 'Point(1.5 1.5)');
-- Empty
SELECT eIntersects(tgeogpoint 'Point(1.5 1.5)@2001-01-01',  geography 'Point empty');
SELECT eIntersects(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}',  geography 'Point empty');
SELECT eIntersects(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]',  geography 'Point empty');
SELECT eIntersects(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}',  geography 'Point empty');
-- 3D
SELECT eIntersects(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01',  geography 'Point(1.5 1.5 1.5)');
SELECT eIntersects(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}',  geography 'Point(1.5 1.5 1.5)');
SELECT eIntersects(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]',  geography 'Point(1.5 1.5 1.5)');
SELECT eIntersects(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}',  geography 'Point(1.5 1.5 1.5)');
-- Empty
SELECT eIntersects(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01',  geography 'Point Z empty');
SELECT eIntersects(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}',  geography 'Point Z empty');
SELECT eIntersects(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]',  geography 'Point Z empty');
SELECT eIntersects(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}',  geography 'Point Z empty');

------------------------
-- Temporal x Temporal
------------------------
-- Temporal x Instant
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint 'Point(1 1)@2001-01-01');
-- Temporal x Discrete Sequence
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
-- Temporal x Continuous Sequence
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
-- Temporal x SequenceSet
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT eIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT eIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
-- A piece lying where the other value has no position decides neither
-- quantifier: the two never meet, so they are always disjoint
SELECT aDisjoint(tgeompoint '{[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02], [Point(0 0)@2001-01-05, Point(1 0)@2001-01-06]}', tgeompoint '{[Point(0 5)@2001-01-04, Point(1 5)@2001-01-07]}');
SELECT eIntersects(tgeompoint '{[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02], [Point(0 0)@2001-01-05, Point(1 0)@2001-01-06]}', tgeompoint '{[Point(0 5)@2001-01-04, Point(1 5)@2001-01-07]}');
-- Two discrete values that meet at their second common instant only, and stay apart at their
-- third: every common instant is read
SELECT eIntersects(tgeompoint '{Point(9 9)@2001-01-01, Point(0 0)@2001-01-02, Point(9 9)@2001-01-03}', tgeompoint '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(0 0)@2001-01-03}');
SELECT eDwithin(tgeompoint '{Point(9 9)@2001-01-01, Point(0 0)@2001-01-02, Point(9 9)@2001-01-03}', tgeompoint '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(0 0)@2001-01-03}', 1);
SELECT aDisjoint(tgeompoint '{Point(9 9)@2001-01-01, Point(0 0)@2001-01-02, Point(9 9)@2001-01-03}', tgeompoint '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(0 0)@2001-01-03}');
SELECT aDwithin(tgeompoint '{Point(0 0)@2001-01-01, Point(9 9)@2001-01-02}', tgeompoint '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}', 1);
-- Two step values that meet at their first instant and part at a later one: an always
-- relationship reads every instant
SELECT aIntersects(tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(9 9)@2001-01-02, Point(9 9)@2001-01-03]', tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(0 0)@2001-01-03]');
SELECT aDwithin(tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(9 9)@2001-01-02, Point(9 9)@2001-01-03]', tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(0 0)@2001-01-03]', 1);
SELECT aDisjoint(tgeompoint 'Interp=Step;[Point(9 9)@2001-01-01, Point(0 0)@2001-01-02, Point(0 0)@2001-01-03]', tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(0 0)@2001-01-03]');
SELECT aDwithin(tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(0 0)@2001-01-03]', tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(0 0)@2001-01-03]', 1);

-- Mixed 2D/3D
SELECT eIntersects(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1)');

SELECT eIntersects(geography 'Point(1.5 1.5 1.5)', tgeogpoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(tgeogpoint 'Point(1 1 1)@2001-01-01', geography 'Point(1.5 1.5)');

-- Coverage
SELECT eIntersects(tgeompoint '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-03}', tgeompoint 'Point(1 1)@2001-01-02');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(1 1)@2001-01-04, Point(2 2)@2001-01-05]}', tgeompoint 'Point(1 1)@2001-01-03');
SELECT eIntersects(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint '{Point(2 2)@2001-01-01
, Point(2 2)@2001-01-03}');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02], [Point(1 1)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{Point(2 2)@2001-01-01, Point(2 2)@2001-01-02, Point(2 2)@2001-01-04, Point(2 2)@2001-01-06}');
SELECT eIntersects(tgeompoint '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02], [Point(3 3)@2001-01-03, Point(3 3)@2001-01-04)}', tgeompoint '[Point(2 2)@2001-01-01, Point(2 2)@2001-01-04]');
SELECT eIntersects(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT eIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeompoint 'Interp=Step;[Point(1 0)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT eIntersects(tgeompoint '[Point(1 1)@2019-09-01, Point(2 2)@2019-09-02]', tgeompoint '[Point(2 2)@2019-09-01, Point(1 1)@2019-09-02]');

/* Errors */
SELECT eIntersects(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT eIntersects(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'SRID=5676;Point(1 1)@2001-01-01');

SELECT eIntersects(geography 'SRID=4283;Point(1 1)', tgeogpoint 'Point(1 1)@2001-01-01');
SELECT eIntersects(tgeogpoint 'Point(1 1)@2001-01-01', geography 'SRID=4283;Point(1 1)');
SELECT eIntersects(tgeogpoint 'Point(1 1)@2001-01-01', tgeogpoint 'SRID=4283;Point(1 1)@2001-01-01');

-------------------------------------------------------------------------------
-- eTouches, aTouches
-- The function does not support 3D
-------------------------------------------------------------------------------

SELECT eTouches(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eTouches(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eTouches(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eTouches(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT eTouches(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eTouches(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT eTouches(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT eTouches(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT eTouches(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point(1 1)');
SELECT eTouches(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point(1 1)');
SELECT eTouches(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point(1 1)');
SELECT eTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)');

SELECT eTouches(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point empty');
SELECT eTouches(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point empty');
SELECT eTouches(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point empty');
SELECT eTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point empty');

SELECT eTouches(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT eTouches(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT eTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)');

-- Coverage: Other geometry types
SELECT eTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'Triangle((1 1,1 2,2 1,1 1))');
SELECT eTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'CurvePolygon((1 1,2 2,3 1,2 0,1 1))');
-- Notice that the boundary of a closed linear or circular string is empty !
SELECT eTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'CircularString(1 1,2 2,3 1,2 0,1 1)');
-- The boundary of a compound curve is its two end points, or empty if closed
SELECT eTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'CompoundCurve(CircularString(1 1,2 2,3 1),(3 1,4 0))');
SELECT eTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'CompoundCurve(CircularString(1 1,2 2,3 1),(3 1,1 1))');
-- The boundary of a multisurface is the union of the boundaries of its surfaces
SELECT eTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'MultiSurface(((1 1,3 1,3 3,1 3,1 1)),CurvePolygon(CircularString(5 5,6 6,7 5,6 4,5 5)))');

-- A geography touches a temporal geography point where the point lies on its
-- boundary, exactly on the degrees, in either order
SELECT eTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT eTouches(tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]', geography 'Polygon((0 0,10 0,10 10,0 10,0 0))');
SELECT eTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');
SELECT eTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(0 2)@2001-01-01, Point(0 8)@2001-01-02]');
SELECT eTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(2 2)@2001-01-01, Point(8 8)@2001-01-02]');
SELECT eTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint '[Point(5 2)@2001-01-01, Point(5 8)@2001-01-02]');
SELECT eTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Point(10 5)@2001-01-01');
SELECT eTouches(tgeogpoint 'Point(10 5)@2001-01-01', geography 'Point empty');

/* Errors */
SELECT eTouches(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT eTouches(geography 'Linestring(0 0,10 0)', tgeogpoint '[Point(5 -1)@2001-01-01, Point(5 1)@2001-01-02]');
SELECT eTouches(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT eTouches(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1 1)');

-------------------------------------------------------------------------------

SELECT aTouches(geometry 'Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT aTouches(geometry 'Point(1 1)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT aTouches(geometry 'Point(1 1)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT aTouches(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT aTouches(geometry 'Point empty', tgeompoint 'Point(1 1)@2001-01-01');
SELECT aTouches(geometry 'Point empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT aTouches(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT aTouches(geometry 'Point empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT aTouches(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point(1 1)');
SELECT aTouches(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point(1 1)');
SELECT aTouches(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point(1 1)');
SELECT aTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)');

SELECT aTouches(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Point empty');
SELECT aTouches(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Point empty');
SELECT aTouches(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Point empty');
SELECT aTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point empty');

SELECT aTouches(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT aTouches(geometry 'Point(1 1)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT aTouches(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)');

-- Coverage: Other geometry types
SELECT aTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'Triangle((1 1,1 2,2 1,1 1))');
SELECT aTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-04]', geometry 'CurvePolygon((1 1,2 2,3 1,2 0,1 1))');
-- Notice that the boundary of a closed linear or circular string is empty !
SELECT aTouches(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'CircularString(1 1,2 2,3 1,2 0,1 1)');

SELECT aTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]');
SELECT aTouches(tgeogpoint '[Point(-5 5)@2001-01-01, Point(5 5)@2001-01-02]', geography 'Polygon((0 0,10 0,10 10,0 10,0 0))');
SELECT aTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(-5 0)@2001-01-01, Point(5 0)@2001-01-02]');
SELECT aTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(0 2)@2001-01-01, Point(0 8)@2001-01-02]');
SELECT aTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint '[Point(2 2)@2001-01-01, Point(8 8)@2001-01-02]');
SELECT aTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0),(4 4,4 6,6 6,6 4,4 4))', tgeogpoint '[Point(5 2)@2001-01-01, Point(5 8)@2001-01-02]');
SELECT aTouches(geography 'Polygon((0 0,10 0,10 10,0 10,0 0))', tgeogpoint 'Point(10 5)@2001-01-01');
SELECT aTouches(tgeogpoint 'Point(10 5)@2001-01-01', geography 'Point empty');

/* Errors */
SELECT aTouches(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01');
SELECT aTouches(geography 'Linestring(0 0,10 0)', tgeogpoint '[Point(5 -1)@2001-01-01, Point(5 1)@2001-01-02]');
SELECT aTouches(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT aTouches(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1 1)');

-------------------------------------------------------------------------------
-- eDwithin
-------------------------------------------------------------------------------

SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT eDwithin(geometry 'Linestring(1 1,2 2)', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT eDwithin(geometry 'Linestring empty', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(geometry 'Linestring empty', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT eDwithin(geometry 'Linestring empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT eDwithin(geometry 'Linestring empty', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT eDwithin(geometry 'Linestring(1 1 1,2 2 2)', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT eDwithin(geometry 'Linestring(1 1 1,2 2 2)', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT eDwithin(geometry 'Linestring(1 1 1,2 2 2)', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT eDwithin(geometry 'Linestring(1 1 1,2 2 2)', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT eDwithin(geometry 'Linestring Z empty', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT eDwithin(geometry 'Linestring Z empty', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT eDwithin(geometry 'Linestring Z empty', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT eDwithin(geometry 'Linestring Z empty', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT eDwithin(geography 'Linestring(1.5 1.5,2.5 2.5)', tgeogpoint 'Point(1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(geography 'Linestring(1.5 1.5,2.5 2.5)', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(geography 'Linestring(1.5 1.5,2.5 2.5)', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(geography 'Linestring(1.5 1.5,2.5 2.5)', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2);

SELECT eDwithin(geography 'Linestring empty', tgeogpoint 'Point(1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(geography 'Linestring empty', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(geography 'Linestring empty', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(geography 'Linestring empty', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2);

SELECT eDwithin(geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2);

SELECT eDwithin(geography 'Linestring Z empty', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(geography 'Linestring Z empty', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(geography 'Linestring Z empty', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(geography 'Linestring Z empty', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2);

SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Linestring(1 1,2 2)', 2);
SELECT eDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Linestring(1 1,2 2)', 2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Linestring(1 1,2 2)', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Point(1 1)', 2);

SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01',  geometry 'Linestring empty', 2);
SELECT eDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}',  geometry 'Linestring empty', 2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]',  geometry 'Linestring empty', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}',  geometry 'Linestring empty', 2);

-- A point whose distance to another exceeds the bound by less than half a unit in the last
-- place, so that the distance rounds onto the bound: false at the bound, true at the next double
SELECT eDwithin(tgeompoint 'Point(3521230.2205715757 3699095.11558644)@2001-01-01', geometry 'Point(3520706.499939835 3700978.1645263466)', 1954.522092531518);
SELECT eDwithin(tgeompoint '[Point(3521230.2205715757 3699095.11558644)@2001-01-01, Point(3521230.2205715757 3699095.11558644)@2001-01-02]', geometry 'Point(3520706.499939835 3700978.1645263466)', 1954.522092531518);
SELECT eDwithin(tgeompoint '[Point(3521230.2205715757 3699095.11558644)@2001-01-01, Point(3521230.2205715757 3699095.11558644)@2001-01-02]', geometry 'Point(3520706.499939835 3700978.1645263466)', 1954.5220925315182);
SELECT aDwithin(tgeompoint '[Point(3521230.2205715757 3699095.11558644)@2001-01-01, Point(3521230.2205715757 3699095.11558644)@2001-01-02]', geometry 'Point(3520706.499939835 3700978.1645263466)', 1954.522092531518);
SELECT aDwithin(tgeompoint '[Point(3521230.2205715757 3699095.11558644)@2001-01-01, Point(3521230.2205715757 3699095.11558644)@2001-01-02]', geometry 'Point(3520706.499939835 3700978.1645263466)', 1954.5220925315182);

SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01',  geometry 'Linestring(1 1 1,2 2 2)', 2);
SELECT eDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}',  geometry 'Linestring(1 1 1,2 2 2)', 2);
SELECT eDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]',  geometry 'Linestring(1 1 1,2 2 2)', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}',  geometry 'Linestring(1 1 1,2 2 2)', 2);

SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01',  geometry 'Linestring Z empty', 2);
SELECT eDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}',  geometry 'Linestring Z empty', 2);
SELECT eDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]',  geometry 'Linestring Z empty', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}',  geometry 'Linestring Z empty', 2);

SELECT eDwithin(tgeogpoint 'Point(1.5 1.5)@2001-01-01',  geography 'Linestring(1.5 1.5,2.5 2.5)', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}',  geography 'Linestring(1.5 1.5,2.5 2.5)', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]',  geography 'Linestring(1.5 1.5,2.5 2.5)', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}',  geography 'Linestring(1.5 1.5,2.5 2.5)', 2);

SELECT eDwithin(tgeogpoint 'Point(1.5 1.5)@2001-01-01',  geography 'Linestring empty', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}',  geography 'Linestring empty', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]',  geography 'Linestring empty', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}',  geography 'Linestring empty', 2);

SELECT eDwithin(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01',  geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}',  geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]',  geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}',  geography 'Linestring(1.5 1.5 1.5,2.5 2.5 2.5)', 2);

SELECT eDwithin(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01',  geography 'Linestring Z empty', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}',  geography 'Linestring Z empty', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]',  geography 'Linestring Z empty', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}',  geography 'Linestring Z empty', 2);

-- NULL
SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-02', 2);

SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT eDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-02]', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-03}', 10);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(1 1)@2001-01-05]', tgeompoint '{Point(1 1)@2001-01-04, Point(2 2)@2001-01-06}', 10);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]', tgeompoint '[Point(2 2)@2001-01-01, Point(2 2)@2001-01-02]', 2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '[Point(0 2)@2001-01-01, Point(1 1)@2001-01-02]', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(1 1)@2001-01-05]}', tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-04}', 10);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(1 1)@2001-01-06]}', tgeompoint '[Point(1 1)@2001-01-04, Point(2 2)@2001-01-05]', 10);
SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(1 1)@2001-01-06]}', tgeompoint '{[Point(1 1)@2001-01-01],[Point(1 1)@2001-01-04, Point(2 2)@2001-01-05]}', 10);

-- Two moving points exactly the distance apart, which doubles cannot tell
-- from one unit in the last place nearer or farther: a point passing 1 from
-- one at rest, at the origin and among projected coordinates, and a point
-- whose ends lie on a 3-4-5 triangle 5 from one at rest
SELECT eDwithin(tgeompoint '[Point(-1000000 1)@2001-01-01, Point(1500000 1)@2001-01-02]', tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 1);
SELECT eDwithin(tgeompoint '[Point(-1000000 1)@2001-01-01, Point(1500000 1)@2001-01-02]', tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 0.9999999999999999);
SELECT eDwithin(tgeompoint '[Point(9000000 10000001)@2001-01-01, Point(11500000 10000001)@2001-01-02]', tgeompoint '[Point(10000000 10000000)@2001-01-01, Point(10000000 10000000)@2001-01-02]', 1);
SELECT eDwithin(tgeompoint '[Point(9000000 10000001)@2001-01-01, Point(11500000 10000001)@2001-01-02]', tgeompoint '[Point(10000000 10000000)@2001-01-01, Point(10000000 10000000)@2001-01-02]', 0.9999999999999999);
SELECT aDwithin(tgeompoint '[Point(3 4)@2001-01-01, Point(-4 3)@2001-01-02]', tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 5);
SELECT aDwithin(tgeompoint '[Point(3 4)@2001-01-01, Point(-4 3)@2001-01-02]', tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 4.999999999999999);

SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint 'Point(1 1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT eDwithin(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT eDwithin(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT eDwithin(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT eDwithin(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint 'Point(1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint 'Point(1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint 'Point(1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint 'Point(1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2);

SELECT eDwithin(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 2);
SELECT eDwithin(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 2);
SELECT eDwithin(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2);
SELECT eDwithin(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2);
SELECT eDwithin(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2);
SELECT eDwithin(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2);

SELECT eDwithin(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]}', tgeompoint '{[Point(1 2)@2001-01-01, Point(2 3)@2001-01-02]}', 0.5);

-- Step interpolation
SELECT eDwithin(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

-- Mixed 2D/3D
SELECT eDwithin(geometry 'Point(1 1 1)', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1)', 2);
SELECT eDwithin(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01', 2);

SELECT eDwithin(geography 'Point(1.5 1.5 1.5)', tgeogpoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint 'Point(1 1 1)@2001-01-01', geography 'Point(1.5 1.5)', 2);
SELECT eDwithin(tgeogpoint 'Point(1 1 1)@2001-01-01', tgeogpoint 'Point(1 1)@2001-01-01', 2);

-- Coverage
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint '[Point(4 4)@2001-01-01, Point(2 1)@2001-01-02]', 1);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint '[Point(4 4)@2001-01-01, Point(2 3)@2001-01-02]', 1);
-- Trajectories far apart at both shared endpoints that meet only strictly
-- between the vertices
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]', tgeompoint '[Point(5 -100)@2001-01-01, Point(5 100)@2001-01-02]', 1);
-- Geodetic points within the distance only at a bound of their common period
-- that the period excludes, or apart right after a lower bound that it
-- excludes
SELECT eDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02)', tgeogpoint '[Point(2 0)@2001-01-01, Point(0 0)@2001-01-02)', 0);
SELECT eDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeogpoint '[Point(2 0)@2001-01-01, Point(0 0)@2001-01-02]', 0);
SELECT aDwithin(tgeogpoint '(Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeogpoint '(Point(2 0)@2001-01-01, Point(0 0)@2001-01-02]', 100000);
SELECT eDwithin(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'Interp=Step;[Point(5 0)@2001-01-01, Point(3 2)@2001-01-02]', 1);
SELECT eDwithin(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'Interp=Step;[Point(2 2)@2001-01-01, Point(2 2)@2001-01-02]', 1);

/* Errors */
SELECT eDwithin(geometry 'SRID=5676;Point(1 1)', tgeompoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)', 2);
SELECT eDwithin(tgeompoint 'SRID=5676;Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01', 2);

SELECT eDwithin(geography 'SRID=4283;Point(1 1)', tgeogpoint 'Point(1 1)@2001-01-01', 2);
SELECT eDwithin(tgeogpoint 'Point(1 1)@2001-01-01', geography 'SRID=4283;Point(1 1)', 2);
SELECT eDwithin(tgeogpoint 'SRID=4283;Point(1 1)@2001-01-01', tgeogpoint 'Point(1 1)@2001-01-01', 2);

-------------------------------------------------------------------------------
-- Crossing-value synchronization with non-coincident time spans: two trips
-- that never meet must report eIntersects false / aDisjoint true even when one
-- time span strictly contains the other
SELECT eIntersects(
  tgeompoint '[Point(0 0)@2001-01-01, Point(0 10)@2001-01-02]',
  tgeompoint '[Point(100 0)@2001-01-01, Point(100 10)@2001-01-03]');
SELECT aDisjoint(
  tgeompoint '[Point(0 0)@2001-01-01, Point(0 10)@2001-01-02]',
  tgeompoint '[Point(100 0)@2001-01-01, Point(100 10)@2001-01-03]');
-- A genuine coincidence over the common time is still detected
SELECT eIntersects(
  tgeompoint '[Point(5 5)@2001-01-01, Point(5 5)@2001-01-02]',
  tgeompoint '[Point(0 0)@2001-01-01, Point(10 10)@2001-01-03]');

-- A trajectory that reaches the boundary of a polygon without entering its
-- interior meets it at that instant alone
SELECT eIntersects(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))',
  tgeompoint '[Point(-3 -3)@2001-01-01, Point(-1 -1)@2001-01-02]');
SELECT eIntersects(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))',
  tgeompoint '[Point(-1 -1)@2001-01-01, Point(-3 -3)@2001-01-02]');
SELECT eIntersects(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))',
  tgeompoint '[Point(-3 0)@2001-01-01, Point(-1 0)@2001-01-02]');
SELECT eIntersects(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))',
  tgeompoint '[Point(-3 -1)@2001-01-01, Point(-1 -1)@2001-01-02, Point(-3 -1)@2001-01-03]');
SELECT tIntersects(geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))',
  tgeompoint '[Point(-3 -1)@2001-01-01, Point(-1 -1)@2001-01-02, Point(-3 -1)@2001-01-03]');
SELECT atGeometry(
  tgeompoint '[Point(-3 -1)@2001-01-01, Point(-1 -1)@2001-01-02, Point(-3 -1)@2001-01-03]',
  geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');

-- A 3D and a 2D temporal point are within a distance in 2D, in either order
-- and against a geometry, and two 3D temporal points in 3D
SELECT eDwithin(tgeompoint '[Point(0 0 5)@2001-01-01, Point(2 0 5)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03]', 1.2);
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03]', tgeompoint '[Point(0 0 5)@2001-01-01, Point(2 0 5)@2001-01-03]', 1.2);
SELECT eDwithin(tgeompoint '[Point(0 0 5)@2001-01-01, Point(2 0 5)@2001-01-03]', geometry 'Point(1 1)', 1.2);
SELECT eDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(2 0 0)@2001-01-03]', tgeompoint '[Point(0 1 5)@2001-01-01, Point(2 1 5)@2001-01-03]', 1.2);
SELECT aDwithin(tgeompoint '[Point(0 0 5)@2001-01-01, Point(2 0 5)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03]', 1.5);
SELECT aDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(2 0 0)@2001-01-03]', tgeompoint '[Point(0 1 6)@2001-01-01, Point(2 1 6)@2001-01-03]', 6.1);

-- Two moving points exactly the distance apart are within it, ever and
-- always, their boxes meeting once the second is grown by the distance; one
-- unit in the last place farther apart the grown box misses the first and
-- they are not; two whose periods interleave without sharing an instant
-- answer NULL however far apart their boxes are
SELECT eDwithin(tgeompoint '[Point(0 1)@2001-01-01, Point(10 1)@2001-01-02]', tgeompoint '[Point(0 3)@2001-01-01, Point(10 3)@2001-01-02]', 2);
SELECT aDwithin(tgeompoint '[Point(0 1)@2001-01-01, Point(10 1)@2001-01-02]', tgeompoint '[Point(0 3)@2001-01-01, Point(10 3)@2001-01-02]', 2);
SELECT eDwithin(tgeompoint '[Point(0 1)@2001-01-01, Point(10 1)@2001-01-02]', tgeompoint '[Point(0 3.0000000000000004)@2001-01-01, Point(10 3.0000000000000004)@2001-01-02]', 2);
SELECT aDwithin(tgeompoint '[Point(0 1)@2001-01-01, Point(10 1)@2001-01-02]', tgeompoint '[Point(0 3.0000000000000004)@2001-01-01, Point(10 3.0000000000000004)@2001-01-02]', 2);
SELECT eDwithin(tgeompoint '{[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02],[Point(0 0)@2001-01-05, Point(1 0)@2001-01-06]}', tgeompoint '[Point(100 100)@2001-01-03, Point(101 100)@2001-01-04]', 2);
SELECT aDwithin(tgeompoint '{[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02],[Point(0 0)@2001-01-05, Point(1 0)@2001-01-06]}', tgeompoint '[Point(100 100)@2001-01-03, Point(101 100)@2001-01-04]', 2);

-- Two moving points within the distance only at a bound of their common
-- period that the period excludes are within it at no instant they share,
-- ever, while over inclusive bounds they are; a point that reaches a
-- geometry point only at such a bound is likewise never within it. Always
-- within reads the distance at both bounds, which the instants next to an
-- excluded bound approach
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02)', tgeompoint '[Point(2 0)@2001-01-01, Point(0 0)@2001-01-02)', 0);
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '[Point(2 0)@2001-01-01, Point(0 0)@2001-01-02]', 0);
SELECT eDwithin(tgeompoint '(Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '(Point(0 0)@2001-01-01, Point(2 0)@2001-01-02]', 0);
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02)', tgeompoint '[Point(3 0)@2001-01-01, Point(1 0)@2001-01-02)', 1);
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '[Point(3 0)@2001-01-01, Point(1 0)@2001-01-02]', 1);
SELECT eDwithin(tgeompoint '[Point(2 0)@2001-01-01, Point(0 0)@2001-01-02)', geometry 'Point(0 0)', 0);
SELECT aDwithin(tgeompoint '(Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '(Point(2 0)@2001-01-01, Point(0 0)@2001-01-02]', 2);
SELECT aDwithin(tgeompoint '(Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '(Point(2 0)@2001-01-01, Point(0 0)@2001-01-02]', 1);

-------------------------------------------------------------------------------

-- One degree of meridian near the equator measures about 110575 m on the spheroid and 111195 m on the sphere
SELECT eDwithin(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', geography 'Point(0 0)', 110800);
SELECT eDwithin(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', geography 'Point(0 0)', 110800, false);
SELECT eDwithin(geography 'Point(0 0)', tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', 110800);
SELECT eDwithin(geography 'Point(0 0)', tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', 110800, false);
SELECT eDwithin(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', tgeogpoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 110800);
SELECT eDwithin(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', tgeogpoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 110800, false);
SELECT aDwithin(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 1)@2001-01-02]', tgeogpoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 110800);
SELECT aDwithin(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 1)@2001-01-02]', tgeogpoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', 110800, false);

-- Two temporal values of different dimensions read the dimensions both have
SELECT eIntersects(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]');
SELECT eIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]');
SELECT eIntersects(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-03]');
-- Two points that meet at an instant of neither
SELECT eIntersects(t1, t2), aDisjoint(t1, t2), eDisjoint(t1, t2), aIntersects(t1, t2)
  FROM (SELECT tgeompoint '[Point(2 2)@2001-01-01 00:00:01, Point(2 2)@2001-01-01 00:00:10]', tgeompoint '[Point(1 3)@2001-01-01, Point(3 1)@2001-01-01 00:00:06]') AS t(t1, t2);
SELECT eDisjoint(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-03]');
SELECT aIntersects(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]');
SELECT aDisjoint(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', tgeompoint '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-03]');

-- Two temporal geography points meet where the doubles of their ends prove
-- it: on the equator, three quarters of a day after the start, on one
-- meridian, a segment and its reverse at the middle, a segment and its mirror
-- across the equator, at the microsecond nearest to where the first crosses
-- it, two segments that a half turn proves to stand at one point at the
-- middle, there, on two great circles, through Point(10 0) or the north pole,
-- a segment and its mirror across the plane of a meridian where the first
-- crosses it; a segment off the equator by 1e-6 degrees never meets one on
-- it, nor a segment moved by 1e-6 degrees off the half turn or the mirror of
-- the other
SELECT tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]' ?= tgeogpoint '[Point(3 0)@2001-01-01, Point(0 0)@2001-01-02]';
SELECT tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]' #= tgeogpoint '[Point(3 0)@2001-01-01, Point(0 0)@2001-01-02]';
SELECT eDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]', tgeogpoint '[Point(3 0)@2001-01-01, Point(0 0)@2001-01-02]', 0);
SELECT eIntersects(tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]', tgeogpoint '[Point(3 0)@2001-01-01, Point(0 0)@2001-01-02]');
-- A point one unit in the last place right of the easternmost vertex of a
-- disk of two arcs, at its height, lies outside the disk; the vertex lies on it
SELECT eIntersects(tgeompoint 'Point(4172.87563914993 22.371326551468442)@2001-01-01', geometry 'CurvePolygon(CircularString(4172.875639149929 22.371326551468442,4111.022978394324 149.54934492513257,3983.84496002066 87.69668416952757,4045.6976207762646 -39.481334204136445,4172.875639149929 22.371326551468442))');
SELECT eIntersects(tgeompoint 'Point(4172.875639149929 22.371326551468442)@2001-01-01', geometry 'CurvePolygon(CircularString(4172.875639149929 22.371326551468442,4111.022978394324 149.54934492513257,3983.84496002066 87.69668416952757,4045.6976207762646 -39.481334204136445,4172.875639149929 22.371326551468442))');
SELECT tgeogpoint '[Point(10 0)@2001-01-01, Point(10 4)@2001-01-02]' #= tgeogpoint '[Point(10 1)@2001-01-01, Point(10 2)@2001-01-02]';
SELECT tgeogpoint '[Point(1 1)@2001-01-01, Point(2 3)@2001-01-02]' #= tgeogpoint '[Point(2 3)@2001-01-01, Point(1 1)@2001-01-02]';
SELECT tgeogpoint '[Point(1 1)@2001-01-01, Point(2 -3)@2001-01-02]' ?= tgeogpoint '[Point(1 -1)@2001-01-01, Point(2 3)@2001-01-02]';
SELECT tgeogpoint '[Point(1 1)@2001-01-01, Point(2 -3)@2001-01-02]' #= tgeogpoint '[Point(1 -1)@2001-01-01, Point(2 3)@2001-01-02]';
SELECT eDwithin(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 -3)@2001-01-02]', tgeogpoint '[Point(1 -1)@2001-01-01, Point(2 3)@2001-01-02]', 0);
SELECT tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]' ?= tgeogpoint '[Point(3 0.000001)@2001-01-01, Point(0 0.000001)@2001-01-02]';
SELECT tgeogpoint '[Point(10 3)@2001-01-01, Point(10 -3)@2001-01-02]' #= tgeogpoint '[Point(8 0)@2001-01-01, Point(12 0)@2001-01-02]';
SELECT eDwithin(tgeogpoint '[Point(10 3)@2001-01-01, Point(10 -3)@2001-01-02]', tgeogpoint '[Point(8 0)@2001-01-01, Point(12 0)@2001-01-02]', 0);
SELECT tgeogpoint '[Point(12 3)@2001-01-01, Point(8 -3)@2001-01-02]' ?= tgeogpoint '[Point(9 -5)@2001-01-01, Point(11 5)@2001-01-02]';
SELECT tgeogpoint '[Point(10 80)@2001-01-01, Point(-170 80)@2001-01-02]' #= tgeogpoint '[Point(50 85)@2001-01-01, Point(-130 85)@2001-01-02]';
SELECT tgeogpoint '[Point(10 3)@2001-01-01, Point(10 -3)@2001-01-02]' ?= tgeogpoint '[Point(8 0)@2001-01-01, Point(12.000001 0)@2001-01-02]';
SELECT tgeogpoint '[Point(8 1)@2001-01-01, Point(12 2)@2001-01-02]' ?= tgeogpoint '[Point(12 1)@2001-01-01, Point(8 2)@2001-01-02]';
SELECT tgeogpoint '[Point(8 1)@2001-01-01, Point(12 2)@2001-01-02]' #= tgeogpoint '[Point(12 1)@2001-01-01, Point(8 2)@2001-01-02]';
SELECT tgeogpoint '[Point(8 1)@2001-01-01, Point(12 2)@2001-01-02]' ?= tgeogpoint '[Point(12 1)@2001-01-01, Point(8.000001 2)@2001-01-02]';
SELECT aDwithin(tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]', tgeogpoint '[Point(3 0)@2001-01-01, Point(0 0)@2001-01-02]', 0);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- aDwithin of a temporal geography point and a geography
-------------------------------------------------------------------------------

SELECT aDwithin(tgeogpoint 'Interp=Step;[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', 50000);
SELECT aDwithin(geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', tgeogpoint 'Interp=Step;[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]', 50000);
SELECT aDwithin(tgeogpoint '{Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02}', geography 'Linestring(0 0,0 3)', 50000);
SELECT aDwithin(tgeogpoint 'Point(0.5 2.5)@2001-01-01', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', 0);
SELECT aDwithin(tgeogpoint '[Point(0.5 0.5)@2001-01-01, Point(2.5 0.5)@2001-01-02]', geography 'Point(1.5 0.5)', 50000);
SELECT aDwithin(tgeogpoint '[Point(1.5 0.4)@2001-01-01, Point(1.5 0.6)@2001-01-02]', geography 'Point(1.5 0.5)', 50000);
SELECT aDwithin(tgeogpoint '[Point(1.5 0.4)@2001-01-01, Point(1.5 0.6)@2001-01-02]', geography 'Point(1.5 0.5)', 50000, false);
/* A linear temporal geography point against a line or a polygon, on the sphere */
SELECT aDwithin(tgeogpoint '[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', 50000, false);
SELECT aDwithin(tgeogpoint '[Point(0.5 0.5)@2001-01-01, Point(2.5 0.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', 0, false);
SELECT aDwithin(geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', tgeogpoint '[Point(0.5 0.5)@2001-01-01, Point(2.5 0.5)@2001-01-02]', 0);
-- On the spheroid, the default
SELECT aDwithin(tgeogpoint '[Point(0.5 2.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]', geography 'Polygon((0 0,3 0,3 3,2 3,2 1,1 1,1 3,0 3,0 0))', 50000);

/* A distance of 0 is the intersection relationship, for every value, a point or a line included */
SELECT aDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]', geometry 'Linestring(0 0,2 0)', 0);
SELECT aIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]', geometry 'Linestring(0 0,2 0)');
SELECT aDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-02]', geometry 'Linestring(0 0,1 0)', 0);
SELECT aDwithin(tgeompoint '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-02}', geometry 'Point(1 1)', 0);
SELECT aDwithin(tgeompoint 'Interp=Step;[Point(0.5 0)@2001-01-01, Point(0.7 0)@2001-01-02]', geometry 'Linestring(0 0,1 0)', 0);
/* Two points in 3D, within the distance between two microseconds and not at any */
SELECT eDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(3 3 3)@2001-01-01 00:00:00.000001]', tgeompoint '[Point(3 0 3)@2001-01-01, Point(0 3 0)@2001-01-01 00:00:00.000001]', 0);
SELECT eDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(3 3 3)@2001-01-01 00:00:00.000001]', tgeompoint '[Point(3 0 4)@2001-01-01, Point(0 3 1)@2001-01-01 00:00:00.000001]', 0.5);
SELECT aDwithin(tgeompoint '(Point(0 0 0)@2001-01-01, Point(3 0 0)@2001-01-02]', tgeompoint '(Point(0 0 2)@2001-01-01, Point(3 0 1)@2001-01-02]', 1.999);
SELECT eDwithin(tgeompoint '(Point(0 0 0)@2001-01-01, Point(3 0 0)@2001-01-02]', tgeompoint '(Point(0 0 0)@2001-01-01, Point(3 0 1)@2001-01-02]', 0);
SELECT aDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(3 0 0)@2001-01-02]', tgeompoint '[Point(0 0 2)@2001-01-01, Point(3 0 1)@2001-01-02]', 2);
/* A point in 2D and one in 3D are read in 2D */
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-01 00:00:00.000001]', tgeompoint '[Point(3 0 5)@2001-01-01, Point(0 3 5)@2001-01-01 00:00:00.000001]', 0);
/* Polygons that overlap: a point in the part they share lies in both */
SELECT aDwithin(tgeompoint '[Point(5 5)@2001-01-01, Point(5.5 5)@2001-01-02]', geometry 'GeometryCollection(Polygon((0 0,10 0,10 10,0 10,0 0)),Polygon((1 1,11 1,11 11,1 11,1 1)))', 0.1);
SELECT aDwithin(tgeompoint '[Point(0.5 5)@2001-01-01, Point(10.5 5)@2001-01-02]', geometry 'GeometryCollection(Polygon((0 0,10 0,10 10,0 10,0 0)),Polygon((1 1,11 1,11 11,1 11,1 1)))', 0.1);
SELECT aDwithin(tgeompoint '[Point(5 5)@2001-01-01, Point(12 5)@2001-01-02]', geometry 'GeometryCollection(Polygon((0 0,10 0,10 10,0 10,0 0)),Polygon((1 1,11 1,11 11,1 11,1 1)))', 0.1);

/* The always quantifier reads the value over continuous time: a single instant farther than the distance makes it false */
SELECT aDwithin(tgeompoint '[Point(1.25 0)@2001-01-01, Point(3 0)@2001-01-02]', geometry 'Multilinestring((0 0,1 0),(2 0,3 0))', 0.49999999999999994);
SELECT aDwithin(tgeompoint '[Point(1.25 0)@2001-01-01, Point(3 0)@2001-01-02]', geometry 'Multilinestring((0 0,1 0),(2 0,3 0))', 0.5);
SELECT aDwithin(tgeompoint '[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]', geometry 'Polygon((0 0,1 0,1 1,0 1,0 0))', 0.5);
SELECT aDwithin(tgeompoint '[Point(0.5 0.5)@2001-01-01, Point(1.6 0.5)@2001-01-02]', geometry 'Polygon((0 0,1 0,1 1,0 1,0 0))', 0.5);
SELECT aDwithin(tgeompoint '[Point(-0.1 0)@2001-01-01, Point(0.6 0)@2001-01-02]', geometry 'CircularString(-1 0,0 1,1 0)', 1);
SELECT aDwithin(tgeompoint '[Point(-0.1 0)@2001-01-01, Point(0.6 0)@2001-01-02]', geometry 'CircularString(-1 0,0 1,1 0)', 0.99);

/* The always quantifier in 3D: the box of the line contains the point, which the line climbs away from */
SELECT aDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(10 0 0)@2001-01-11]', geometry 'Linestring(0 0 0,10 0 10)', 2);
SELECT aDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(10 0 0)@2001-01-11]', geometry 'Linestring(0 0 0,10 0 10)', 8);
-- One of the two alone has Z, at the distance exactly: 20, 21, 29
SELECT aDwithin(tgeompoint '[Point Z(-20 21 7)@2001-01-01, Point Z(0 0 7)@2001-01-02]', geometry 'Linestring(0 0,40 -42)', 29);
SELECT aDwithin(tgeompoint '[Point(-20 21)@2001-01-01, Point(0 0)@2001-01-02]', geometry 'Linestring Z(0 0 7,40 -42 7)', 28.999999999999996);

/* A point in 3D under a polygon is disjoint from it, for every interpolation */
SELECT aIntersects(t, g), eDisjoint(t, g), eIntersects(t, g), aDisjoint(t, g), aDwithin(t, g, 0)
FROM (VALUES (tgeompoint 'Point(1 1 1)@2001-01-01'), (tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 1)@2001-01-02}'),
  (tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 1)@2001-01-02]'), (tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 1)@2001-01-02]')) AS v(t),
  (SELECT geometry 'Polygon((0 0 5,4 0 5,4 4 5,0 4 5,0 0 5))' AS g) AS x;
SELECT aIntersects(tgeompoint '[Point(1 1 5)@2001-01-01, Point(2 2 5)@2001-01-02]', geometry 'Polygon((0 0 5,4 0 5,4 4 5,0 4 5,0 0 5))');
SELECT eDisjoint(geometry 'Polygon((0 0 5,4 0 5,4 4 5,0 4 5,0 0 5))', tgeompoint '[Point(1 1 5)@2001-01-01, Point(2 2 5)@2001-01-02]');
SELECT aIntersects(tgeompoint '[Point(1 1 5)@2001-01-01, Point(2 2 6)@2001-01-02]', geometry 'Polygon((0 0 5,4 0 5,4 4 5,0 4 5,0 0 5))');
SELECT aDwithin(tgeompoint '[Point(0 0 0)@2001-01-01, Point(10 0 0)@2001-01-11]', geometry 'Linestring(0 0 0,10 0 10)', 0);

/* The ever quantifier reads the value over continuous time: a line, a point or a polygon crossed between two microseconds is met */
SELECT eIntersects(t, g), aDisjoint(t, g), eDwithin(t, g, 0)
FROM (SELECT tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-01 00:00:00.000001]' AS t) AS x,
  (VALUES (geometry 'Linestring(3.25 -1,3.25 1)'), (geometry 'Point(0.25 0)'), (geometry 'Polygon((2 -1,3 -1,3 1,2 1,2 -1))'),
    (geometry 'CurvePolygon(CircularString(2 0,3 1,4 0,3 -1,2 0))'), (geometry 'GeometryCollection(Point(5 5),Linestring(7 -1,7 1))'),
    (geometry 'Linestring(3.25 1,3.25 2)'), (geometry 'Polygon((2 1,3 1,3 2,2 2,2 1))')) AS y(g);
/* A contact at a bound that the sequence does not hold is not one, and a polygon entered at that bound is met after it */
SELECT eIntersects(tgeompoint '(Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]', geometry 'Linestring(0 -1,0 1)');
SELECT eIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-02)', geometry 'Linestring(10 -1,10 1)');
SELECT eIntersects(tgeompoint '(Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]', geometry 'Polygon((-1 -1,0 -1,0 1,-1 1,-1 -1))');
SELECT eIntersects(tgeompoint '(Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]', geometry 'Polygon((0 -1,20 -1,20 1,0 1,0 -1))');

-- A point beside an edge of a collection of overlapping polygons is outside it, and
-- one on an edge of a polygon and inside another is in its interior
SELECT eIntersects(tgeompoint 'Point(2 -1)@2001-01-01', geometry 'GeometryCollection(Polygon((7 4,7 6,9 3,7 4)),Polygon((5 -3,10 -3,10 -1,5 -1,5 -3)),Polygon((8 5,7 0,-1 3,8 5)),Polygon((9 0,4 -3,10 4,9 0)))');
SELECT eContains(geometry 'GeometryCollection(Polygon((1 -2,5 -2,5 3,1 3,1 -2)),Polygon((9 2,2 6,3 -3,9 2)))', tgeompoint 'Point(3 -2)@2001-01-01');
-- The union of overlapping discs holds the points of each one, and no other
SELECT eIntersects(tgeompoint 'Point(0 4)@2001-01-01', geometry 'GeometryCollection(CurvePolygon(CircularString(0 -5,5 0,0 5,-5 0,0 -5)),CurvePolygon(CircularString(5 -2,7 0,5 2,3 0,5 -2)))');
SELECT eIntersects(tgeompoint 'Point(-1 -5)@2001-01-01', geometry 'GeometryCollection(CurvePolygon(CircularString(0 -5,5 0,0 5,-5 0,0 -5)),CurvePolygon(CircularString(5 -2,7 0,5 2,3 0,5 -2)))');
SELECT eContains(geometry 'GeometryCollection(CurvePolygon(CircularString(2 1,5 4,2 7,-1 4,2 1)),Polygon((1 2,5 2,5 7,1 7,1 2)))', tgeompoint 'Point(3 3)@2001-01-01');

-- A point that goes from one polygon to another it overlaps is always in the
-- collection of both, and one that leaves both is not
SELECT aIntersects(tgeompoint '[Point(0.5 0.5)@2001-01-01, Point(2.5 1.5)@2001-01-02]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 0,3 0,3 2,1 2,1 0)))');
-- The same on the two polygons stated as a multipolygon
SELECT aIntersects(tgeompoint '[Point(0.5 0.5)@2001-01-01, Point(2.5 1.5)@2001-01-02]', geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((1 0,3 0,3 2,1 2,1 0)))');
SELECT eDisjoint(tgeompoint '[Point(0.5 0.5)@2001-01-01, Point(2.5 1.5)@2001-01-02]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 0,3 0,3 2,1 2,1 0)))');
SELECT aIntersects(tgeompoint '[Point(0.5 0.5)@2001-01-01, Point(3.5 1.5)@2001-01-02]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 0,3 0,3 2,1 2,1 0)))');
SELECT aIntersects(tgeompoint '[Point(-3 2.75)@2001-01-01, Point(-1.25 1.25)@2001-01-02]', geometry 'GeometryCollection(CurvePolygon(CircularString(1 1.5,-9 1.5,1 1.5)),CurvePolygon(CompoundCurve(CircularString(0 5,-1 4,7 4),(7 4,0 5))))');
-- A point one rounding step off a line is not on it, whatever the distance
SELECT aIntersects(tgeompoint '[Point(0.9309602777964059 -0.12767626674514143)@2001-01-01, Point(-0.08790145203732469 -0.39688170054471317)@2001-01-02]', geometry 'Linestring(-0.7280622795986622 -0.5660261175337253,0.9309602777964059 -0.12767626674514143)');
SELECT aDwithin(tgeompoint '[Point(0.9309602777964059 -0.12767626674514143)@2001-01-01, Point(-0.08790145203732469 -0.39688170054471317)@2001-01-02]', geometry 'Linestring(-0.7280622795986622 -0.5660261175337253,0.9309602777964059 -0.12767626674514143)', 1e-300);
-- The boundary of several areas is that of their union: an edge within another
-- area, or shared by two, is not on it
SELECT eTouches(tgeompoint '[Point(0.5 1.5)@2001-01-01, Point(2.5 1.5)@2001-01-03]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 1,3 1,3 3,1 3,1 1)))');
SELECT eTouches(tgeompoint '[Point(0.5 1.5)@2001-01-01, Point(3.5 1.5)@2001-01-03]', geometry 'GeometryCollection(Polygon((0 0,2 0,2 2,0 2,0 0)),Polygon((1 1,3 1,3 3,1 3,1 1)))');
SELECT aTouches(tgeompoint '[Point(2 0.5)@2001-01-01, Point(2 1.5)@2001-01-03]', geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))');
SELECT aTouches(tgeompoint '[Point(1 0)@2001-01-01, Point(3 0)@2001-01-03]', geometry 'MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((2 0,4 0,4 2,2 2,2 0)))');
SELECT aTouches(tgeompoint '[Point(3 1)@2001-01-01, Point(6 2)@2001-01-02]', geometry 'GeometryCollection(Polygon((0 0,6 2,0 6,0 0)),Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1)))');
-- A point on the boundary at a bound the sequence excludes alone never touches it
SELECT eTouches(tgeompoint '(Point(2 1)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))');
SELECT aContains(geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', tgeompoint '(Point(2 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT aContains(geometry 'Polygon((0 0,2 0,2 2,0 2,0 0))', tgeompoint '[Point(2 1)@2001-01-01, Point(1 1)@2001-01-02]');
-- A member enclosing no area is on the boundary of a multipolygon where no other
-- one holds it
SELECT eTouches(tgeompoint '[Point(1 0)@2001-01-01, Point(2 0)@2001-01-02]', geometry 'MultiPolygon(((0 0,2 0,4 0,0 0)),((3 -1,6 -1,6 1,3 1,3 -1)))');
SELECT eTouches(tgeompoint '[Point(3.5 0)@2001-01-01, Point(5 0)@2001-01-02]', geometry 'MultiPolygon(((0 0,2 0,4 0,0 0)),((3 -1,6 -1,6 1,3 1,3 -1)))');
SELECT aTouches(tgeompoint '[Point(7 0)@2001-01-01, Point(1 0)@2001-01-07]', geometry 'MultiSurface(Polygon((0 0,4 0,8 0,0 0)))');
SELECT eTouches(tgeompoint '[Point(26 18)@2001-01-01, Point(32 26)@2001-01-02]', geometry 'MultiSurface(CurvePolygon(CircularString(13 34,-17 -6,13 34)),Polygon((23 14,29 22,35 30,23 14)))');
-- The point is on it between two microseconds
SELECT eTouches(tgeompoint '[Point(6 1)@2001-01-01, Point(6 101)@2001-01-01 00:00:00.00001]', geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0)),((2 2,5 2,8 2,2 2)))');
SELECT eTouches(tgeompoint '[Point(3 1)@2001-01-01, Point(3 101)@2001-01-01 00:00:00.00001]', geometry 'MultiPolygon(((0 0,4 0,4 200,0 200,0 0)),((2 2,5 2,8 2,2 2)))');
SELECT eTouches(tgeompoint '(Point(8 3)@2001-01-01, Point(9 12)@2001-01-02)', geometry 'MultiPolygon(((0 0,4 0,4 4,0 4,0 0)),((2 1,12 6,2 1,2 1)))');
-- A trip of one microsecond through an area is not always on its boundary
SELECT aTouches(tgeompoint '[Point(0 1)@2001-01-01, Point(4 3)@2001-01-01 00:00:00.000001]', geometry 'GeometryCollection(Polygon((0 0,4 0,4 4,0 4,0 0)),Linestring(90 0,92 0))');

-------------------------------------------------------------------------------
-- A point in the interior of a line at an end of its path is contained by it,
-- where the sequence holds that end
SELECT eContains(geometry 'Linestring(2 2,2 5,1 1)', tgeompoint '[Point(2 5)@2001-01-01, Point(4 3)@2001-01-03]');
SELECT eContains(geometry 'Linestring(2 2,2 5,1 1)', tgeompoint '(Point(2 5)@2001-01-01, Point(4 3)@2001-01-03]');
SELECT eContains(geometry 'Linestring(0 2,2 0)', tgeompoint '{[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02), (Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]}');
-- A geography point meets a geography at a bound the sequence excludes alone
SELECT eIntersects(tgeogpoint '(Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Polygon((1 0,3 0,3 2,1 2,1 0))'),
  eIntersects(tgeogpoint '[Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Polygon((1 0,3 0,3 2,1 2,1 0))');
SELECT eIntersects(tgeogpoint '[Point(1 4)@2001-01-01, Point(1 2)@2001-01-03)', geography 'Point(1 2)'),
  eIntersects(tgeogpoint '[Point(1 4)@2001-01-01, Point(1 2)@2001-01-03]', geography 'Point(1 2)');
SELECT eIntersects(tgeogpoint '(Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Linestring(0 2,1 2)'),
  eIntersects(tgeogpoint '[Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Linestring(0 2,1 2)');
SELECT eIntersects(tgeogpoint '(Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Linestring(1 2,1 3)'),
  eIntersects(tgeogpoint '[Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Linestring(1 2,1 3)');
SELECT eIntersects(tgeogpoint '(Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Geometrycollection(Point(1 2),Point empty)'),
  eIntersects(tgeogpoint '[Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Geometrycollection(Point(1 2),Point empty)');
SELECT eIntersects(tgeogpoint '(Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Multipoint(1 2,1 4)'),
  eIntersects(tgeogpoint '[Point(1 2)@2001-01-01, Point(1 4)@2001-01-03]', geography 'Multipoint(1 2,1 4)');
SELECT eIntersects(tgeogpoint '(Point(0 0)@2001-01-01, Point(4 0)@2001-01-03)', geography 'Linestring(0 0,2 3,4 0)'),
  eIntersects(tgeogpoint '(Point(0 0)@2001-01-01, Point(4 0)@2001-01-03)', geography 'Linestring(0 0,2 3,2 -3)');
SELECT eIntersects(tgeogpoint '{[Point(5 5)@2001-01-01], (Point(1 2)@2001-01-02, Point(1 4)@2001-01-03]}', geography 'Point(1 2)');
-- A bound the sequence excludes a rounding off a line, which the point crosses
-- after it or moves away from
SELECT eIntersects(tgeogpoint '(Point(-12.487054679928715 13.677387860735859)@2001-01-01, Point(-13.467635355619635 13.873503995874042)@2001-01-03]', geography 'Linestring(-12 16,-16 -4)');
SELECT eIntersects(tgeogpoint '(Point(1.192798809252531 -12.468088463529782)@2001-01-01, Point(0.808688169453843 -12.788180663362022)@2001-01-03]', geography 'Linestring(0 -11,5 -17)');
-- Two values that share the upper bound of a sequence that excludes it
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-02]', tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02), [Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]}', 1);
SELECT aDisjoint(tgeompoint '[Point(1 1)@2001-01-02]', tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02), [Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]}');
SELECT eDwithin(tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02), [Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]}', tgeompoint '[Point(1 1)@2001-01-02]', 1);
SELECT aDisjoint(tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02), [Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]}', tgeompoint '[Point(1 1)@2001-01-02]');
SELECT eDwithin(tgeompoint '{Point(1 1)@2001-01-02, Point(9 9)@2001-01-05}', tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02), [Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]}', 1);
SELECT aDisjoint(tgeompoint '{Point(1 1)@2001-01-02, Point(9 9)@2001-01-05}', tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02), [Point(1 1)@2001-01-02, Point(3 3)@2001-01-03]}');
SELECT eDwithin(tgeompoint '[Point(1 1)@2001-01-02]', tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02)}', 1);
SELECT aDisjoint(tgeompoint '[Point(1 1)@2001-01-02]', tgeompoint '{[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02)}');

-------------------------------------------------------------------------------

-- A bound a point does not hold is not an instant at which it is within the
-- distance, in 3D and in 2D
SELECT eIntersects(tgeompoint '(Point Z(0 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000005]', geometry 'Point Z(0 0 0)');
SELECT aDisjoint(tgeompoint '(Point Z(0 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000005]', geometry 'Point Z(0 0 0)');
SELECT eDwithin(tgeompoint '(Point Z(0 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000005]', geometry 'Point Z(0 0 0)', 0);
SELECT eIntersects(tgeompoint '[Point Z(0 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000005]', geometry 'Point Z(0 0 0)');
SELECT eDwithin(tgeompoint '(Point Z(0 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000005]', geometry 'Linestring Z(0 1 -5,0 1 5)', 1);
SELECT eIntersects(tgeompoint '[Point Z(3 0 0)@2001-01-01, Point Z(0 0 0)@2001-01-01 00:00:00.000005)', geometry 'Polygon Z((0 -1 -1,0 1 -1,0 1 1,0 -1 1,0 -1 -1))');
SELECT eDwithin(tgeompoint '(Point(0 0)@2001-01-01, Point(3 0)@2001-01-01 00:00:00.000005]', geometry 'Linestring(0 1,-1 1)', 1);
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(3 0)@2001-01-01 00:00:00.000005]', geometry 'Linestring(0 1,-1 1)', 1);
SELECT eIntersects(tgeompoint '(Point(0 0)@2001-01-01, Point(3 0)@2001-01-01 00:00:00.000005]', geometry 'Linestring Z(0 -1 5,0 1 5)');
SELECT eIntersects(tgeompoint '[Point(0 0)@2001-01-01, Point(3 0)@2001-01-01 00:00:00.000005]', geometry 'Linestring Z(0 -1 5,0 1 5)');
-- A point is always within the distance over continuous time, not at the whole
-- microseconds alone: here it leaves it between two of them, or just does not
SELECT aDwithin(tgeompoint '[Point Z(-3 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000003]', geometry 'GeometryCollection Z(Point Z(-2 0 0),Point Z(2 0 0))', 1.9);
SELECT aDwithin(tgeompoint '[Point Z(-3 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000003]', geometry 'GeometryCollection Z(Point Z(-2 0 0),Point Z(2 0 0))', 2);
SELECT aIntersects(tgeompoint '[Point Z(-3 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000003]', geometry 'GeometryCollection Z(Linestring Z(-3 0 0,-1 0 0),Linestring Z(1 0 0,3 0 0))');
SELECT eDisjoint(tgeompoint '[Point Z(-3 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000003]', geometry 'GeometryCollection Z(Linestring Z(-3 0 0,-1 0 0),Linestring Z(1 0 0,3 0 0))');
SELECT aIntersects(tgeompoint '[Point Z(-3 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000003]', geometry 'GeometryCollection Z(Polygon Z((-3 -1 0,0 -1 0,0 1 0,-3 1 0,-3 -1 0)),Polygon Z((0 -1 0,3 -1 0,3 1 0,0 1 0,0 -1 0)))');
SELECT eDisjoint(tgeompoint '[Point Z(-3 0 0)@2001-01-01, Point Z(3 0 0)@2001-01-01 00:00:00.000003]', geometry 'GeometryCollection Z(Polygon Z((-3 -1 0,0 -1 0,0 1 0,-3 1 0,-3 -1 0)),Polygon Z((0 -1 0,3 -1 0,3 1 0,0 1 0,0 -1 0)))');
-- A solid holds its inside
SELECT aIntersects(tgeompoint '[Point Z(1 1 1)@2001-01-01, Point Z(3 2 2)@2001-01-01 00:00:00.000001]', geometry(stbox 'STBOX Z((0,0,0),(4,4,4))'));
SELECT aIntersects(tgeompoint '[Point Z(1 1 1)@2001-01-01, Point Z(7 1 1)@2001-01-01 00:00:00.000001)', geometry(stbox 'STBOX Z((0,0,0),(4,4,4))'));
SELECT eIntersects(tgeompoint '[Point Z(1 1 1)@2001-01-01, Point Z(7 1 1)@2001-01-01 00:00:00.000001)', geometry(stbox 'STBOX Z((0,0,0),(4,4,4))'));
SELECT aDwithin(tgeompoint '[Point Z(1 1 1)@2001-01-01, Point Z(7 1 1)@2001-01-01 00:00:00.000001)', geometry(stbox 'STBOX Z((0,0,0),(4,4,4))'), 3);
-- The vertices of the polygon lie in no plane, and the one fitted to them passes
-- under all of them where the point crosses it
SELECT eIntersects(tgeompoint '(Point Z(1 1 -20)@2001-01-01, Point Z(1 1 20)@2001-01-01 00:00:00.00004]', geometry 'Polygon Z((0 0 0,8 0 0,8 8 8,0 8 0,0 0 0))');
-- The foot on the fitted plane enters the polygon far from the edge it crosses
SELECT eDwithin(tgeompoint '[Point Z(-5 1.25 0)@2001-01-01, Point Z(7 1.25 0)@2001-01-01 00:00:00.000012]', geometry 'Polygon Z((0 0 1,10 0 -1,10 10 1,0 10 -1,0 0 1))', 0.25);
SELECT aDwithin(tgeompoint '[Point Z(-5 1.25 0)@2001-01-01, Point Z(7 1.25 0)@2001-01-01 00:00:00.000012]', geometry 'Polygon Z((0 0 1,10 0 -1,10 10 1,0 10 -1,0 0 1))', 0.25);
-- The foot on the fitted plane is on the boundary of the polygon at the start
-- alone
SELECT eDwithin(tgeompoint '[Point Z(7 0 8)@2001-01-01, Point Z(7 -1 8)@2001-01-01 00:00:00.000004]', geometry 'Polygon Z((-2 0 0,0 8 0,7 8 8,9 0 8,-2 0 0))', 0.5);
-- The foot on the fitted plane follows two edges that double back on its line
SELECT aDwithin(tgeompoint '[Point Z(0 8 8)@2001-01-01, Point Z(0 0 8)@2001-01-01 00:00:00.000008]', geometry 'Polygon Z((0 0 0,-2 8 0,0 8 8,1.5 2 8,0 6 8,0.5 0 4,0 0 0))', 0.25);

-------------------------------------------------------------------------------
-- The height of a geography enters the relationships
SELECT eIntersects(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 300,0 1 300)');
SELECT aDisjoint(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 300,0 1 300)');
SELECT eDwithin(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 300,0 1 300)', 200);
SELECT eDwithin(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 300,0 1 300)', 199.999999);
SELECT eIntersects(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', tgeogpoint '[Point Z(0 -1 400)@2001-01-01, Point Z(0 1 400)@2001-01-11]');
SELECT eDwithin(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', tgeogpoint '[Point Z(0 -1 400)@2001-01-01, Point Z(0 1 400)@2001-01-11]', 300);
SELECT eDwithin(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]', tgeogpoint '[Point Z(0 -1 400)@2001-01-01, Point Z(0 1 400)@2001-01-11]', 299.999999);
SELECT eIntersects(tgeogpoint '[Point Z(-1 0 0)@2001-01-01, Point Z(1 0 100)@2001-01-11]', tgeogpoint '[Point Z(0 -1 100)@2001-01-01, Point Z(0 1 0)@2001-01-11]');
SELECT eIntersects(tgeogpoint '[Point Z(-1 0 0)@2001-01-01, Point Z(1 0 100)@2001-01-11]', geography 'Linestring Z(0 -1 100,0 1 0)');
SELECT eIntersects(force2D(tgeogpoint '[Point Z(-1 0 100)@2001-01-01, Point Z(1 0 100)@2001-01-11]'), geography 'Linestring Z(0 -1 300,0 1 300)');

-------------------------------------------------------------------------------
