-------------------------------------------------------------------------------
-- A missing answer is NULL
-------------------------------------------------------------------------------

-- A length and a volume answer where the value has one
SELECT length(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(3 4),0)@2001-01-02]');
SELECT round((spaceTimeVolume(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]') / (24 * 3600 * 1e6))::numeric, 6);

-- An empty geometry has no point to measure a distance from
SELECT nearestApproachDistance(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]', geometry 'Point empty');
SELECT nearestApproachDistance(geometry 'Point empty', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]');

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]', stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])');
SELECT nearestApproachDistance(stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]');
SELECT nearestApproachDistance(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]', tgeompoint '[Point(5 5)@2001-02-01, Point(6 6)@2001-02-02]');
SELECT nearestApproachDistance(tgeompoint '[Point(5 5)@2001-02-01, Point(6 6)@2001-02-02]', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]');
SELECT nearestApproachDistance(trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-01-01, Pose(Point(1 0),0)@2001-01-02]', trgeometry 'Polygon((0 0,1 0,1 1,0 1,0 0));[Pose(Point(0 0),0)@2001-02-01, Pose(Point(1 0),0)@2001-02-02]');

-------------------------------------------------------------------------------
