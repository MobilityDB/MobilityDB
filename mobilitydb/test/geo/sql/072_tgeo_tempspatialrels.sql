-------------------------------------------------------------------------------
-- tContains
-------------------------------------------------------------------------------

SELECT tContains(geometry 'Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tContains(geometry 'Point(1 1)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tContains(geometry 'Point(1 1)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tContains(geometry 'Point empty', tgeometry 'Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tContains(geometry 'Point empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tContains(geometry 'Point empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tContains(geometry 'Linestring(1 1,2 2)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');

/* Errors */
SELECT tContains(geometry 'SRID=5676;Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tgeometry 'SRID=5676;Point(1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1)', tgeometry 'Point(1 1 1)@2001-01-01');
SELECT tContains(geometry 'Point(1 1 1)', tgeometry 'Point(1 1)@2001-01-01');

-------------------------------------------------------------------------------
-- tCovers
-------------------------------------------------------------------------------

SELECT tCovers(geometry 'Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(geometry 'Point(1 1)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tCovers(geometry 'Point(1 1)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tCovers(geometry 'Point(1 1)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

-- Empty geometry
SELECT tCovers(geometry 'Point empty', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(geometry 'Point empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tCovers(geometry 'Point empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tCovers(geometry 'Point empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tCovers(geometry 'Linestring(1 1,2 2)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');

/* Errors */
SELECT tCovers(geometry 'SRID=5676;Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(geometry 'Point(1 1)', tgeometry 'SRID=5676;Point(1 1)@2001-01-01');
SELECT tCovers(geometry 'Point(1 1)', tgeometry 'Point(1 1 1)@2001-01-01');
SELECT tCovers(geometry 'Point(1 1 1)', tgeometry 'Point(1 1)@2001-01-01');

-------------------------------------------------------------------------------

SELECT tCovers(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tCovers(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)');
SELECT tCovers(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)');
SELECT tCovers(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)');

-- Empty geometry
SELECT tCovers(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point empty');
SELECT tCovers(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty');
SELECT tCovers(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT tCovers(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty');

/* Errors */
SELECT tCovers(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tCovers(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT tCovers(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tCovers(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(1 1 1)');

-------------------------------------------------------------------------------

SELECT tCovers(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry 'Point(1 1)@2001-01-01');

/* Errors */
SELECT tCovers(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'SRID=5676;Point(1 1)@2001-01-01');
SELECT tCovers(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry 'Point(1 1)@2001-01-01');
SELECT tCovers(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(1 1 1)@2001-01-01');

-------------------------------------------------------------------------------
-- tDisjoint
-------------------------------------------------------------------------------

SELECT tDisjoint(geometry 'Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tDisjoint(geometry 'Point(1 1)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tDisjoint(geometry 'Point(1 1)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tDisjoint(geometry 'Point(1 1)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tDisjoint(geometry 'Point empty', tgeometry 'Point(1 1)@2001-01-01');
SELECT tDisjoint(geometry 'Point empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tDisjoint(geometry 'Point empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tDisjoint(geometry 'Point empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tDisjoint(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tDisjoint(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)');
SELECT tDisjoint(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)');
SELECT tDisjoint(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tDisjoint(tgeometry '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-04]', geometry 'Linestring(1 0,1 1,2 1,2 0)');
SELECT tDisjoint(tgeometry '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-04]', geometry 'Linestring(1 1,2 1)');
SELECT tDisjoint(tgeometry '[Point(1 1)@2001-01-01, Point(0 0)@2001-01-04]', geometry 'Linestring(0 0,1 1)');

SELECT tDisjoint(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point empty');
SELECT tDisjoint(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty');
SELECT tDisjoint(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT tDisjoint(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty');

--3D
SELECT tDisjoint(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Point(2 2 2)');
SELECT tDisjoint(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point(2 2 2)');
SELECT tDisjoint(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point(2 2 2)');
SELECT tDisjoint(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point(2 2 2)');

/* Errors */
SELECT tDisjoint(geometry 'SRID=5676;Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tDisjoint(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');

-------------------------------------------------------------------------------
-- tIntersects
-------------------------------------------------------------------------------

SELECT tIntersects(geometry 'Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tIntersects(geometry 'Point(1 1)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tIntersects(geometry 'Point(1 1)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tIntersects(geometry 'Point(1 1)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tIntersects(geometry 'Point empty', tgeometry 'Point(1 1)@2001-01-01');
SELECT tIntersects(geometry 'Point empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tIntersects(geometry 'Point empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tIntersects(geometry 'Point empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tIntersects(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tIntersects(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)');
SELECT tIntersects(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)');
SELECT tIntersects(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tIntersects(tgeometry '[Point(0 1)@2001-01-01, Point(2 1)@2001-01-04]', geometry 'Linestring(1 0,1 1,2 1,2 0)');
SELECT tIntersects(tgeometry '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-04]', geometry 'Linestring(1 1,2 1)');
SELECT tIntersects(tgeometry '[Point(1 1)@2001-01-01, Point(0 0)@2001-01-04]', geometry 'Linestring(0 0,1 1)');

SELECT tIntersects(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point empty');
SELECT tIntersects(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty');
SELECT tIntersects(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT tIntersects(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty');

SELECT tIntersects(tgeometry '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'Linestring(1 1,2 2)');
SELECT tIntersects(tgeometry '[Point(1 1)@2001-01-01, Point(4 1)@2001-01-02]', geometry 'Linestring(1 2,1 0,2 0,2 2)');

--3D
SELECT tIntersects(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Point(2 2 2)');
SELECT tIntersects(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point(2 2 2)');
SELECT tIntersects(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point(2 2 2)');
SELECT tIntersects(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point(2 2 2)');

-- Coverage
SELECT tIntersects(tgeometry '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-03}', tgeometry 'Point(2 2)@2001-01-02');
SELECT tIntersects(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeometry '[Point(2 1)@2001-01-01, Point(1 2)@2001-01-02]');

/* Errors */
SELECT tIntersects(geometry 'SRID=5676;Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tIntersects(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');

-------------------------------------------------------------------------------
-- tTouches
-------------------------------------------------------------------------------
-- The function does not support 3D or geographies

SELECT tTouches(geometry 'Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tTouches(geometry 'Point(1 1)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tTouches(geometry 'Point(1 1)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tTouches(geometry 'Point empty', tgeometry 'Point(1 1)@2001-01-01');
SELECT tTouches(geometry 'Point empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tTouches(geometry 'Point empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tTouches(geometry 'Point empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT tTouches(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(1 1)');
SELECT tTouches(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)');
SELECT tTouches(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)');
SELECT tTouches(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)');

SELECT tTouches(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point empty');
SELECT tTouches(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty');
SELECT tTouches(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty');
SELECT tTouches(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty');

SELECT tTouches(geometry 'Linestring(1 1,2 2)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');

/* Errors */
SELECT tTouches(geometry 'SRID=5676;Point(1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tTouches(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT tTouches(geometry 'Point(1 1 1)', tgeometry 'Point(1 1)@2001-01-01');
SELECT tTouches(geometry 'Point(1 1)', tgeometry 'Point(1 1 1)@2001-01-01');

-------------------------------------------------------------------------------
-- tDwithin
-------------------------------------------------------------------------------

SELECT tDwithin(geometry 'Point(1 1)', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point(1 1)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point(1 1)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point(1 1)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT tDwithin(geometry 'Point empty', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)', 2);

SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point empty', 2);
SELECT tDwithin(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty', 2);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty', 2);
SELECT tDwithin(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty', 2);

-- A null argument answers null
SELECT tDwithin(NULL::tgeometry, geometry 'Point(1 1)', 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', NULL::geometry, 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(1 1)', NULL);

--3D
SELECT tDwithin(geometry 'Point(1 1 1)', tgeometry 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point(1 1 1)', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point(1 1 1)', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point(1 1 1)', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT tDwithin(geometry 'Point Z empty', tgeometry 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(geometry 'Point Z empty', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(geometry 'Point Z empty', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(geometry 'Point Z empty', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1 1)', 2);
SELECT tDwithin(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point(1 1 1)', 2);
SELECT tDwithin(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point(1 1 1)', 2);
SELECT tDwithin(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point(1 1 1)', 2);

SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Point Z empty', 2);
SELECT tDwithin(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point Z empty', 2);
SELECT tDwithin(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point Z empty', 2);
SELECT tDwithin(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point Z empty', 2);

-- Coverage
SELECT tDwithin(tgeometry '(Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'Point(0 1)', 1);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'Point(2 3)', 1);

SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03], [Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2);

SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(1 3)@2001-01-03]', geometry 'Point(1 2)', 0);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-03]', geometry 'Point(1 3)', 0);
SELECT tDwithin(tgeometry '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeometry '[Point(1 0)@2001-01-01, Point(2 0)@2001-01-02]', 1);
SELECT tDwithin(tgeometry '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeometry '[Point(1 0)@2001-01-01, Point(2 0)@2001-01-02]', 1);
SELECT tDwithin(tgeometry '[Point(0 1)@2001-01-01, Point(0 0)@2001-01-02]', tgeometry '[Point(2 0)@2001-01-01, Point(1 0)@2001-01-02]', 1);
SELECT tDwithin(tgeometry '[Point(1 1)@2001-01-01, Point(0 0)@2001-01-02]', tgeometry '[Point(2 0)@2001-01-01, Point(1 1)@2001-01-02]', 1);
SELECT tDwithin(tgeometry '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeometry '[Point(0 2)@2001-01-01, Point(1 3)@2001-01-02]', 1);
SELECT tDwithin(tgeometry '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', tgeometry '[Point(4 0)@2001-01-01, Point(3 1)@2001-01-02]', 0);

SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry 'Point(1 1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 2);
SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 2);
SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);
SELECT tDwithin(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03], [Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2);

SELECT tDwithin(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03, Point(3 3)@
2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]
,[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 1);

-- Mixed 2D/3D
SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry 'Point(1 1)@2001-01-01', 2);

SELECT tDwithin(geometry 'Linestring(1 1,2 2)', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1,2 2)', 2);

/* Errors */
SELECT tDwithin(geometry 'SRID=5676;Point(1 1)', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)', 2);
SELECT tDwithin(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', tgeometry 'Point(1 1)@2001-01-01', 2);
SELECT tDwithin(tgeometry 'Point(1 1)@2001-01-01', geometry 'Point(0 0)', -1);
SELECT tDwithin(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Point(0 0 0)', -1);

-------------------------------------------------------------------------------
-- Regions: two temporal geometries or geographies intersect where their values
-- intersect, not only where they are equal; geographies on the ellipsoid
-------------------------------------------------------------------------------

SELECT tIntersects(tgeometry '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]', tgeometry '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT tDisjoint(tgeometry '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]', tgeometry '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT tIntersects(tgeometry '{Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Linestring(5 5,6 6)@2001-01-02}', tgeometry '{Linestring(1 -1,1 3)@2001-01-01, Point(0 0)@2001-01-02}');
SELECT tIntersects(tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]', tgeography '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT tDisjoint(tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]', tgeography '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');

SELECT tIntersects(geography 'Point(1 1)', tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02, Polygon((2 2,4 2,4 4,2 4,2 2))@2001-01-03]');
SELECT tIntersects(tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02, Polygon((2 2,4 2,4 4,2 4,2 2))@2001-01-03]', geography 'Point(1 1)');
SELECT tDisjoint(geography 'Point(1 1)', tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]');
SELECT tDisjoint(tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]', geography 'Point(1 1)');
SELECT tDwithin(geography 'Point(1 1)', tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02, Polygon((2 2,4 2,4 4,2 4,2 2))@2001-01-03]', 200000);
SELECT tDwithin(tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02, Polygon((2 2,4 2,4 4,2 4,2 2))@2001-01-03]', geography 'Point(1 1)', 200000, false);
SELECT tDwithin(tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]', tgeography '[Point(1 3)@2001-01-01, Point(5 5)@2001-01-02]', 200000);

/* Errors */
SELECT tIntersects(tgeography '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Point(3 3)@2001-01-02]', geography 'SRID=4269;Point(1 1)');

-------------------------------------------------------------------------------
-- Set-set spatial join
-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- A point that misses a tilted face by less than a unit in the last place, and one on it
SELECT tIntersects(tgeometry 'Triangle Z((3 -8 9,-9 -3 -3,-9 8 -8,3 -8 9))@2001-01-01', geometry 'Point(-5 -1 -0.6666666666666666)');
SELECT tIntersects(tgeometry 'Triangle Z((5 0 7,6 -3 2,1 -6 6,5 0 7))@2001-01-01', geometry 'Point(4 -3 5)');
-- The arc goes through the hole over a small part of its turn
SELECT tCovers(geometry 'Polygon((-1 -1,3 -1,3 2,-1 2,-1 -1),(1.98 0.08,2.02 0.08,2 0.12,1.98 0.08))', tgeometry 'CircularString(0 0,1 1,2 0)@2001-01-01');
