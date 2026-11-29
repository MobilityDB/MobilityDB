-- Value-level tests for the spatial-relationship functions on
-- tpcpoint — eIntersects / aIntersects / eDisjoint / aDisjoint /
-- eDwithin / aDwithin.

\set p1 'tpcpoint(PC_MakePoint(1, ARRAY[0.0, 0.0, 0.0]::float[]), ''2024-01-01''::timestamptz)'
\set p2 'tpcpoint(PC_MakePoint(1, ARRAY[10.0, 10.0, 10.0]::float[]), ''2024-01-02''::timestamptz)'
\set inst1 ':p1'
\set seq 'tpcpointSeq(ARRAY[:p1, :p2])'

-------------------------------------------------------------------------------
-- eIntersects
-------------------------------------------------------------------------------

SELECT eIntersects(:p1, geometry 'SRID=0;POINT(0 0)');
SELECT eIntersects(geometry 'SRID=0;POINT(0 0)', :p1);
SELECT eIntersects(:p1, geometry 'SRID=0;POINT(99 99)');
SELECT eIntersects(:seq, geometry 'SRID=0;POINT(0 0)');
SELECT eIntersects(:p1, :p1);

-------------------------------------------------------------------------------
-- aIntersects
-------------------------------------------------------------------------------

SELECT aIntersects(:p1, geometry 'SRID=0;POINT(0 0)');
SELECT aIntersects(:seq, geometry 'SRID=0;POINT(0 0)');

-------------------------------------------------------------------------------
-- eDisjoint
-------------------------------------------------------------------------------

SELECT eDisjoint(:p1, geometry 'SRID=0;POINT(99 99)');
SELECT eDisjoint(:p1, geometry 'SRID=0;POINT(0 0)');
SELECT eDisjoint(:seq, geometry 'SRID=0;POINT(99 99)');

-------------------------------------------------------------------------------
-- aDisjoint
-------------------------------------------------------------------------------

SELECT aDisjoint(:p1, geometry 'SRID=0;POINT(99 99)');
SELECT aDisjoint(:seq, geometry 'SRID=0;POINT(99 99)');

-------------------------------------------------------------------------------
-- eDwithin / aDwithin
-------------------------------------------------------------------------------

SELECT eDwithin(:p1, geometry 'SRID=0;POINT(1 1)', 5.0);
SELECT eDwithin(:p1, geometry 'SRID=0;POINT(99 99)', 5.0);
SELECT aDwithin(:p1, geometry 'SRID=0;POINT(0 0)', 1.0);
SELECT eDwithin(:p1, :p1, 1e-9);
SELECT eDwithin(:seq, geometry 'SRID=0;POINT(0 0)', 1.0);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The matrix of the cast target
--
-- A point cloud schema states its dimensions by name, so Z is one of them and
-- not a property of the type: a schema declaring X and Y alone answers every
-- planar relationship, while one carrying Z meets the engine's refusal of a Z
-- value in a planar relationship, as a temporal geometry point does.
-------------------------------------------------------------------------------

INSERT INTO pointcloud_formats (pcid, srid, schema) VALUES (7, 0,
'<?xml version="1.0" encoding="UTF-8"?>
<pc:PointCloudSchema xmlns:pc="http://pointcloud.org/schemas/PC/1.1"
    xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance">
  <pc:dimension>
    <pc:position>1</pc:position>
    <pc:size>4</pc:size>
    <pc:description>X coordinate</pc:description>
    <pc:name>X</pc:name>
    <pc:interpretation>int32_t</pc:interpretation>
    <pc:scale>0.01</pc:scale>
  </pc:dimension>
  <pc:dimension>
    <pc:position>2</pc:position>
    <pc:size>4</pc:size>
    <pc:description>Y coordinate</pc:description>
    <pc:name>Y</pc:name>
    <pc:interpretation>int32_t</pc:interpretation>
    <pc:scale>0.01</pc:scale>
  </pc:dimension>
  <pc:metadata>
    <Metadata name="srid">0</Metadata>
  </pc:metadata>
</pc:PointCloudSchema>')
  ON CONFLICT (pcid) DO NOTHING;

\set flat 'tpcpoint(PC_MakePoint(7, ARRAY[1.0, 1.0]::float[]), ''2024-01-01''::timestamptz)'
\set square 'geometry ''SRID=0;Polygon((0 0,0 4,4 4,4 0,0 0))'''

SELECT eContains(:square, :flat);
SELECT aContains(:square, :flat);
SELECT eCovers(:square, :flat);
SELECT aCovers(:square, :flat);
SELECT eTouches(:square, :flat);
SELECT eTouches(:flat, :square);
SELECT aTouches(:flat, :square);

-- Every new cell agrees with the cast written out by hand
SELECT eContains(:square, :flat) = eContains(:square, (:flat)::tgeompoint) AS ec_agrees,
       eCovers(:square, :flat) = eCovers(:square, (:flat)::tgeompoint) AS ecv_agrees,
       eTouches(:flat, :square) = eTouches((:flat)::tgeompoint, :square) AS etc_agrees,
       aContains(:square, :flat) = aContains(:square, (:flat)::tgeompoint) AS ac_agrees;

/* Errors: a schema carrying Z in a planar relationship */
SELECT eContains(:square, :p1);
SELECT eTouches(:p1, :square);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- eIntersects and nearestApproachDistance with a geometry answer as the
-- temporal geometry point the value casts to, over every subtype
-------------------------------------------------------------------------------

\set ss 'tpcpointSeqSet(ARRAY[tpcpointSeq(ARRAY[:p1]), tpcpointSeq(ARRAY[:p2])])'

SELECT eIntersects(:ss, geometry 'SRID=0;POINT(10 10)');
SELECT eIntersects(:ss, geometry 'SRID=0;POINT(5 5)');
SELECT eIntersects(:seq, geometry 'SRID=0;POINT(10 10)') =
  eIntersects((:seq)::tgeompoint, geometry 'SRID=0;POINT(10 10)');
SELECT eIntersects(:ss, geometry 'SRID=0;POINT(5 5)') =
  eIntersects((:ss)::tgeompoint, geometry 'SRID=0;POINT(5 5)');

SELECT round(nearestApproachDistance(:p1, geometry 'SRID=0;POINT(3 4)')::numeric, 6);
SELECT round(nearestApproachDistance(geometry 'SRID=0;POINT(3 4)', :p1)::numeric, 6);
SELECT round(nearestApproachDistance(:seq, geometry 'SRID=0;POINT(9 9)')::numeric, 6);
SELECT round(nearestApproachDistance(:ss, geometry 'SRID=0;POINT(9 9)')::numeric, 6);
SELECT round((:p1 |=| geometry 'SRID=0;POINT(3 4)')::numeric, 6);
SELECT nearestApproachDistance(:seq, geometry 'SRID=0;POINT(9 9)') =
  nearestApproachDistance((:seq)::tgeompoint, geometry 'SRID=0;POINT(9 9)');
SELECT nearestApproachDistance(:ss, geometry 'SRID=0;LINESTRING(0 5,5 5)') =
  nearestApproachDistance((:ss)::tgeompoint, geometry 'SRID=0;LINESTRING(0 5,5 5)');
SELECT nearestApproachDistance(:seq, geometry 'SRID=0;POINT EMPTY') IS NULL;
