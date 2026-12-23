-------------------------------------------------------------------------------
-- The largest double is an answer and a missing answer is NULL
-------------------------------------------------------------------------------

-- A distance reaching the largest double answers it
SELECT distance(pose 'Pose(Point(0 0),0)', pose 'Pose(Point(1.7976931348623157e+308 0),0)');
SELECT nearestApproachDistance(pose 'Pose(Point(0 0),0)', stbox 'STBOX X((1.7976931348623157e+308,0),(1.7976931348623157e+308,0))');
SELECT nearestApproachDistance(stbox 'STBOX X((1.7976931348623157e+308,0),(1.7976931348623157e+308,0))', pose 'Pose(Point(0 0),0)');
SELECT nearestApproachDistance(pose 'Pose(Point(1.7976931348623157e+308 0),0)', tpose 'Pose(Point(0 0),0)@2001-01-01');
SELECT nearestApproachDistance(tpose 'Pose(Point(0 0),0)@2001-01-01', pose 'Pose(Point(1.7976931348623157e+308 0),0)');

-- An empty geometry has no point to measure a distance from
SELECT distance(pose 'Pose(Point(0 0),0)', geometry 'Point empty');
SELECT distance(geometry 'Point empty', pose 'Pose(Point(0 0),0)');
SELECT nearestApproachDistance(geometry 'Point empty', tpose '[Pose(Point(1 1),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-02]');
SELECT nearestApproachDistance(tpose '[Pose(Point(1 1),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-02]', geometry 'Point empty');

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(tpose '[Pose(Point(1 1),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-02]', stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])');
SELECT nearestApproachDistance(stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])', tpose '[Pose(Point(1 1),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-02]');
SELECT nearestApproachDistance(tpose '[Pose(Point(1 1),0)@2001-01-01, Pose(Point(2 2),0)@2001-01-02]', tpose '[Pose(Point(1 1),0)@2001-02-01, Pose(Point(2 2),0)@2001-02-02]');

-------------------------------------------------------------------------------
