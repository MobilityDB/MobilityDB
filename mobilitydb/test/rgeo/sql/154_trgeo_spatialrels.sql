-------------------------------------------------------------------------------
-- eContains / aContains
-------------------------------------------------------------------------------

-- Big square contains the full traversal of the unit square moving along x
SELECT eContains(
  geometry 'Polygon((-1 -1,5 -1,5 2,-1 2,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aContains(
  geometry 'Polygon((-1 -1,5 -1,5 2,-1 2,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

-- trgeo contains a small geometry point
SELECT eContains(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(2 0.5)');

SELECT aContains(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(2 0.5)');

-- trgeo × trgeo: each traverses the same area
SELECT eContains(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aContains(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

-------------------------------------------------------------------------------
-- eCovers / aCovers
-------------------------------------------------------------------------------

SELECT eCovers(
  geometry 'Polygon((-1 -1,5 -1,5 2,-1 2,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aCovers(
  geometry 'Polygon((-1 -1,5 -1,5 2,-1 2,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT eCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(2 0.5)');

SELECT aCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(2 0.5)');

SELECT eCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

-- A pose covers what lies within it, including a point of its boundary, and
-- covers no region larger than itself
SELECT eCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-05]',
  geometry 'Point(0 0)');
SELECT aCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-05]',
  geometry 'Point(0 0)');
SELECT eCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-05]',
  geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');
-- A body sliding along the x axis covers a point on its path at one pose and
-- not at every one
SELECT eCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(4.5 0.5)');
SELECT aCovers(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(4.5 0.5)');

-------------------------------------------------------------------------------
-- eDisjoint / aDisjoint
-------------------------------------------------------------------------------

-- An empty geometry is a valid operand whose point set is empty, so every
-- relationship over it has the answer the library gives: disjoint true and
-- the rest false
SELECT eDisjoint(trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]', geometry 'Polygon empty');
SELECT eIntersects(trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]', geometry 'Polygon empty');
SELECT eCovers(trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]', geometry 'Polygon empty');
SELECT eTouches(trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]', geometry 'Polygon empty');
SELECT aDisjoint(trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]', geometry 'Polygon empty');

SELECT eDisjoint(
  geometry 'Polygon((10 10,11 10,11 11,10 11,10 10))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aDisjoint(
  geometry 'Polygon((10 10,11 10,11 11,10 11,10 10))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT eDisjoint(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((10 10,11 10,11 11,10 11,10 10))');

SELECT aDisjoint(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((10 10,11 10,11 11,10 11,10 10))');

SELECT eDisjoint(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01',
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(10 10),0)@2001-01-01');

SELECT aDisjoint(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01',
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(10 10),0)@2001-01-01');

-- A body standing on a line meets it at every pose, and one that starts away
-- from a region is disjoint from it at some pose
SELECT eDisjoint(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-05]',
  geometry 'Linestring(0 -5,0 5)');
SELECT eDisjoint(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-5 0),0)@2001-01-01, Pose(Point(5 0),0)@2001-01-05]',
  geometry 'Polygon((-1 -1,-1 1,1 1,1 -1,-1 -1))');

-------------------------------------------------------------------------------
-- eIntersects / aIntersects
-------------------------------------------------------------------------------

SELECT eIntersects(
  geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aIntersects(
  geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT eIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))');

SELECT aIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))');

SELECT eIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

-- A body that never reaches the geometry does not always intersect it, and one
-- that stays within the geometry throughout does
SELECT eIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(20 20),0)@2001-01-01, Pose(Point(30 30),0)@2001-01-05]',
  geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))');
SELECT aIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(20 20),0)@2001-01-01, Pose(Point(30 30),0)@2001-01-05]',
  geometry 'Polygon((-1 -1,2 -1,2 2,-1 2,-1 -1))');
SELECT aIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-05]',
  geometry 'Polygon((-1 -1,4 -1,4 4,-1 4,-1 -1))');
SELECT aIntersects(
  geometry 'Polygon((-1 -1,4 -1,4 4,-1 4,-1 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-05]');
-- A body that overlaps the region at every pose without ever being contained
-- in it meets it always
SELECT eIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((0.5 -1,20 -1,20 2,0.5 2,0.5 -1))');
SELECT aIntersects(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((0.5 -1,20 -1,20 2,0.5 2,0.5 -1))');

-------------------------------------------------------------------------------
-- eTouches / aTouches
-------------------------------------------------------------------------------

-- traversal boundary touches the geometry
SELECT eTouches(
  geometry 'Polygon((5 -1,6 -1,6 2,5 2,5 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT aTouches(
  geometry 'Polygon((5 -1,6 -1,6 2,5 2,5 -1))',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]');

SELECT eTouches(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((5 -1,6 -1,6 2,5 2,5 -1))');

SELECT aTouches(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Polygon((5 -1,6 -1,6 2,5 2,5 -1))');

SELECT eTouches(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01',
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(1 0),0)@2001-01-01');

SELECT aTouches(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01',
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(1 0),0)@2001-01-01');

-------------------------------------------------------------------------------
-- eDwithin / aDwithin
-------------------------------------------------------------------------------

SELECT eDwithin(
  geometry 'Point(6 0)',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  2.0);

SELECT aDwithin(
  geometry 'Point(6 0)',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  2.0);

SELECT eDwithin(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(6 0)',
  2.0);

SELECT aDwithin(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-05]',
  geometry 'Point(6 0)',
  2.0);

SELECT eDwithin(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01',
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(3 0),0)@2001-01-01',
  3.0);

SELECT aDwithin(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(0 0),0)@2001-01-01',
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));Pose(Point(3 0),0)@2001-01-01',
  3.0);

-- Two rigid geometries sharing no instant are compared nowhere: the placements
-- each passes through hold at times the other never holds
SELECT eContains(
  trgeometry 'Interp=Step;Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]',
  trgeometry 'Interp=Step;Polygon((1 1,2 1,2 2,1 2,1 1));[Pose(Point(0 0),0)@2001-01-05, Pose(Point(0 0),0)@2001-01-06]');
SELECT aContains(
  trgeometry 'Interp=Step;Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]',
  trgeometry 'Interp=Step;Polygon((1 1,2 1,2 2,1 2,1 1));[Pose(Point(0 0),0)@2001-01-05, Pose(Point(0 0),0)@2001-01-06]');
SELECT eCovers(
  trgeometry 'Interp=Step;Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]',
  trgeometry 'Interp=Step;Polygon((1 1,2 1,2 2,1 2,1 1));[Pose(Point(0 0),0)@2001-01-05, Pose(Point(0 0),0)@2001-01-06]');
SELECT aCovers(
  trgeometry 'Interp=Step;Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]',
  trgeometry 'Interp=Step;Polygon((1 1,2 1,2 2,1 2,1 1));[Pose(Point(0 0),0)@2001-01-05, Pose(Point(0 0),0)@2001-01-06]');
SELECT eTouches(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(1 0),0)@2001-01-05, Pose(Point(1 0),0)@2001-01-06]');
SELECT aTouches(
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]',
  trgeometry 'Interp=Step;Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(1 0),0)@2001-01-05, Pose(Point(1 0),0)@2001-01-06]');
-- Two sets of instants interleaving without sharing one hold no instant in common
SELECT eCovers(
  trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));{Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-03}',
  trgeometry 'Polygon((1 1,2 1,2 2,1 2,1 1));{Pose(Point(0 0),0)@2001-01-02, Pose(Point(0 0),0)@2001-01-04}');
SELECT eTouches(
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-03}',
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(1 0),0)@2001-01-02, Pose(Point(1 0),0)@2001-01-04}');
-- A square that moves away while a small square moves to where it was: neither contains nor
-- covers the other at any instant
SELECT eContains(a, b), aContains(a, b), eCovers(a, b), aCovers(a, b) FROM (SELECT
  trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));{Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02}' AS a,
  trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));{Pose(Point(11.5 1.5),0)@2001-01-01, Pose(Point(1.5 1.5),0)@2001-01-02}' AS b) t;
-- Two bodies that overlap at different poses intersect
SELECT eIntersects(a, b), aDisjoint(a, b) FROM (SELECT
  trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));{Pose(Point(0 0),0)@2001-01-01}' AS a,
  trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));{Pose(Point(1 1),0)@2001-01-01}' AS b) t;
-- A body moving away from a point contains it ever, not always; a point contains no body
SELECT eContains(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));{Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02}', geometry 'Point(2 2)'),
  aContains(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));{Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02}', geometry 'Point(2 2)'),
  eContains(geometry 'Point(2 2)', trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));{Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02}');
-- A body that moves continuously over a point
SELECT eIntersects(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(2 2)');
SELECT aContains(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(2 2)');

-------------------------------------------------------------------------------

-- A body in linear motion answers between its instants as well: it passes over a
-- polygon that it meets at neither instant
SELECT eIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
SELECT eIntersects(geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT eIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 5,6 5,6 6,5 6,5 5))');
SELECT eIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(10 0),0)@2001-01-01,Pose(Point(0 0),0)@2001-01-02]');
SELECT aIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
SELECT aIntersects(geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT aIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 5,6 5,6 6,5 6,5 5))');
SELECT aIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(10 0),0)@2001-01-01,Pose(Point(0 0),0)@2001-01-02]');
SELECT eDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
SELECT eDisjoint(geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT eDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 5,6 5,6 6,5 6,5 5))');
SELECT eDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(10 0),0)@2001-01-01,Pose(Point(0 0),0)@2001-01-02]');
SELECT aDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
SELECT aDisjoint(geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT aDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 5,6 5,6 6,5 6,5 5))');
SELECT aDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(10 0),0)@2001-01-01,Pose(Point(0 0),0)@2001-01-02]');
-- A long body that turns onto a polygon
SELECT eIntersects(trgeometry 'Polygon((-5 -1,5 -1,5 1,-5 1,-5 -1));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(0 0),3)@2001-01-02]', geometry 'Polygon((0 4,1 4,1 5,0 5,0 4))');
-- The same body with step interpolation holds each pose, and meets it at neither
SELECT eIntersects(trgeometry 'Interp=Step;Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((5 0,6 0,6 1,5 1,5 0))');
-- An empty geometry
SELECT eIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon empty');
SELECT aDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon empty');
-- A body that is not convex, which the distance reads as convex pieces: its
-- side starts on the point
SELECT eIntersects(trgeometry 'Polygon((0 0,5 0,5 3,4 3,4 1,1 1,1 3,0 3,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(5 2)');
/* Errors */ SELECT eIntersects(trgeometry 'Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(5 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1 1)');
-- A value with Z and a geometry with no Z are read on the dimensions both
-- have: the flat body is projected to the ground, which covers the point at
-- the first instant only
SELECT eIntersects(trgeometry 'Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(5 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1)'),
  aIntersects(trgeometry 'Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(5 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1)');

-- A value in three dimensions in step interpolation is ever within 1 of a
-- point above the cube, and always within 10 but not within 1
SELECT eDwithin(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 2 0,2 2 0,2 0 0,0 0 0)),((0 0 2,2 0 2,2 2 2,0 2 2,0 0 2)),((0 0 0,2 0 0,2 0 2,0 0 2,0 0 0)),((0 2 0,0 2 2,2 2 2,2 2 0,0 2 0)),((0 0 0,0 0 2,0 2 2,0 2 0,0 0 0)),((2 0 0,2 2 0,2 2 2,2 0 2,2 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1 3)', 1),
  aDwithin(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 2 0,2 2 0,2 0 0,0 0 0)),((0 0 2,2 0 2,2 2 2,0 2 2,0 0 2)),((0 0 0,2 0 0,2 0 2,0 0 2,0 0 0)),((0 2 0,0 2 2,2 2 2,2 2 0,0 2 0)),((0 0 0,0 0 2,0 2 2,0 2 0,0 0 0)),((2 0 0,2 2 0,2 2 2,2 0 2,2 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1 3)', 1),
  aDwithin(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 2 0,2 2 0,2 0 0,0 0 0)),((0 0 2,2 0 2,2 2 2,0 2 2,0 0 2)),((0 0 0,2 0 0,2 0 2,0 0 2,0 0 0)),((0 2 0,0 2 2,2 2 2,2 2 0,0 2 0)),((0 0 0,0 0 2,0 2 2,0 2 0,0 0 0)),((2 0 0,2 2 0,2 2 2,2 0 2,2 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1 3)', 10);
-- A body in two dimensions reads a geometry in three dimensions in two
SELECT eIntersects(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(5 1 7)');
SELECT eIntersects(geometry 'Point(5 1 7)', trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]');
SELECT aDisjoint(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(5 5 7)');
SELECT eDwithin(trgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(5 3 7)', 1.5);
SELECT eContains(trgeometry 'Interp=Step;Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(11 1 7)');
SELECT eTouches(trgeometry 'Interp=Step;Polygon((0 0,2 0,2 2,0 2,0 0));[Pose(Point(0 0),0)@2001-01-01,Pose(Point(10 0),0)@2001-01-02]', geometry 'Polygon((2 0 7,3 0 7,3 1 7,2 1 7,2 0 7))');
-- A closed polyhedral surface bounds a solid: a point inside the body meets it
SELECT eIntersects(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(0.1 0.1 0.1)');
SELECT aDisjoint(trgeometry 'Interp=Step;PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(10 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(0.1 0.1 0.1)');
-- A point above a flat body, and on it
SELECT eIntersects(trgeometry 'Interp=Step;Polygon Z((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(5 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1 5)');
SELECT eIntersects(trgeometry 'Interp=Step;Polygon Z((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1));[Pose(Point(0 0 0),1,0,0,0)@2001-01-01,Pose(Point(5 0 0),1,0,0,0)@2001-01-02]', geometry 'Point(1 1 1)');
-- In linear motion the relationships read the temporal distance, so they
-- answer a geometry and a body of any shape, holes included: a square crossing
-- the arms of a U-shaped polygon, and a square with a hole around a point,
-- which it meets once a wall of the body crosses the point
SELECT eIntersects(trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(-20 0),0)@2001-01-01, Pose(Point(20 0),0)@2001-01-02]', geometry 'Polygon((-10 -10,10 -10,10 10,5 10,5 -5,-5 -5,-5 10,-10 10,-10 -10))');
SELECT aDisjoint(trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(-20 0),0)@2001-01-01, Pose(Point(20 0),0)@2001-01-02]', geometry 'Polygon((-10 -10,10 -10,10 10,5 10,5 -5,-5 -5,-5 10,-10 10,-10 -10))');
SELECT eIntersects(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),0)@2001-01-02]', geometry 'Point(2 2)');
SELECT eIntersects(trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0),(1 1,3 1,3 3,1 3,1 1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(10 0),0)@2001-01-02]', geometry 'Point(2 2)');

-- A body in linear motion ever covers, contains or touches a geometry between
-- its instants: a U-shaped body moves over a point that is between its arms
-- from 03:00 to 21:00, and a square goes through a region
SELECT eCovers(a, p), aCovers(a, p), eContains(a, p), aContains(a, p), eTouches(a, p), aTouches(a, p) FROM (SELECT
  trgeometry 'Polygon((0 0,5 0,5 3,4 3,4 1,1 1,1 3,0 3,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(-4 0),0)@2001-01-02]' AS a, geometry 'Point(0.5 2)' AS p) t;
SELECT eCovers(a, b), eCovers(b, a), aCovers(a, b), eContains(a, b), eContains(b, a), aContains(a, b), eTouches(a, b), eTouches(b, a), aTouches(a, b) FROM (SELECT
  geometry 'Polygon((0 -1,4 -1,4 2,0 2,0 -1))' AS a, trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]' AS b) t;
SELECT eCovers(a, b), aCovers(a, b), eContains(a, b), aContains(a, b), eTouches(a, b), aTouches(a, b) FROM (SELECT
  trgeometry 'Polygon((0 0,4 0,4 4,0 4,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02]' AS a, trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-4 1),0)@2001-01-01, Pose(Point(12 1),0)@2001-01-02]' AS b) t;
-- A square that turns in a box it stays inside, and one that moves along a side
SELECT aCovers(geometry 'Polygon((-1.5 -1.5,1.5 -1.5,1.5 1.5,-1.5 1.5,-1.5 -1.5))', trgeometry 'Polygon((-1 -1,1 -1,1 1,-1 1,-1 -1));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(0 0),1.5707963267948966)@2001-01-02]');
SELECT aTouches(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(4 0),0)@2001-01-02]', geometry 'Polygon((-5 -5,9 -5,9 0,-5 0,-5 -5))');
-- An empty geometry
SELECT eCovers(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]', geometry 'Polygon empty'), eTouches(geometry 'Polygon empty', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(-2 0),0)@2001-01-01, Pose(Point(6 0),0)@2001-01-02]');
