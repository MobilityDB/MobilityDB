-------------------------------------------------------------------------------
-- The largest double is an answer and a missing answer is NULL
-------------------------------------------------------------------------------

-- A measure reaching the largest double answers it
SELECT length(geometry 'Linestring(0 0, 1.7976931348623157e+308 0)');
SELECT area(geometry 'Polygon((0 0, 1.7976931348623157e+308 0, 1.7976931348623157e+308 1, 0 1, 0 0))');
SELECT perimeter(geometry 'Polygon((0 0, 8.988465674311579e+307 0, 8.988465674311579e+307 0, 0 0))');
SELECT area(stbox 'STBOX X((0,0),(1.7976931348623157e+308,1))');
SELECT volume(stbox 'STBOX Z((0,0,0),(1.7976931348623157e+308,1,1))');
SELECT perimeter(stbox 'STBOX X((0,0),(8.988465674311579e+307,1))');
SELECT spaceTimeVolume(tgeometry '[Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-01, Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-02]');

-- A distance answers every value up to the largest double
SELECT distance(geometry 'Point(0 0)', geometry 'Point(1.7976931348623157e+308 0)');
SELECT setDistance(geomset '{"Point(0 0)"}', geometry 'Point(3 4)');
SELECT setDistance(geometry 'Point(3 4)', geomset '{"Point(0 0)"}');
SELECT nearestApproachDistance(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', tgeompoint '[Point(1.7976931348623157e+308 0)@2001-01-01, Point(1.7976931348623157e+308 0)@2001-01-02]');

-- An empty geometry has no point to measure a distance from
SELECT distance(geometry 'Point empty', geometry 'Point(1 1)');
SELECT maxDistance(geometry 'Point empty', geometry 'Point(1 1)');
SELECT nearestApproachDistance(geometry 'Point empty', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');
SELECT nearestApproachDistance(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'Point empty');
SELECT nearestApproachDistance(geometry 'Point empty', stbox 'STBOX X((1,1),(2,2))');
SELECT nearestApproachDistance(stbox 'STBOX X((1,1),(2,2))', geometry 'Point empty');

-- A maximum distance is computed for straight edges only
SELECT maxDistance(geometry 'CircularString(0 0,1 1,2 0)', geometry 'Point(1 1)');

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(stbox 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])', stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])');
SELECT nearestApproachDistance(stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])', tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');
SELECT nearestApproachDistance(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])');
SELECT nearestApproachDistance(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint '[Point(1 1)@2001-02-01, Point(2 2)@2001-02-02]');

-- Arrays with no value have no distance
SELECT minDistance(ARRAY[]::tgeompoint[], ARRAY[tgeompoint 'Point(1 1)@2001-01-01']);

-- A nearest-neighbour search orders the values with no nearest approach last
CREATE TEMPORARY TABLE tbl_tgeompoint_knn(k int, temp tgeompoint);
INSERT INTO tbl_tgeompoint_knn VALUES
  (1, tgeompoint '[Point(5 5)@2001-01-01, Point(6 6)@2001-01-02]'),
  (2, tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]'),
  (3, tgeompoint '[Point(1 1)@2001-02-01, Point(2 2)@2001-02-02]'),
  (4, tgeompoint '[Point(3 3)@2001-01-01, Point(4 4)@2001-01-02]'),
  (5, tgeompoint '[Point(0 0)@2001-03-01, Point(0 0)@2001-03-02]');
CREATE INDEX tbl_tgeompoint_knn_gist_idx ON tbl_tgeompoint_knn USING gist(temp);
SET enable_seqscan = off;
SELECT k, nearestApproachDistance(temp, tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]') IS NULL AS none
FROM tbl_tgeompoint_knn
ORDER BY temp |=| tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]', k;
RESET enable_seqscan;
DROP TABLE tbl_tgeompoint_knn;

-------------------------------------------------------------------------------
