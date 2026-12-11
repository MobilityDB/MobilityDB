-------------------------------------------------------------------------------
-- The largest double is an answer and a missing answer is NULL
-------------------------------------------------------------------------------

-- A distance reaching the largest double answers it
SELECT distance(posechain 'PoseChain(Pose(Point(0 0),0))', posechain 'PoseChain(Pose(Point(1.7976931348623157e+308 0),0))');
SELECT nearestApproachDistance(posechain 'PoseChain(Pose(Point(0 0),0))', stbox 'STBOX X((1.7976931348623157e+308,0),(1.7976931348623157e+308,0))');
SELECT nearestApproachDistance(stbox 'STBOX X((1.7976931348623157e+308,0),(1.7976931348623157e+308,0))', posechain 'PoseChain(Pose(Point(0 0),0))');
SELECT nearestApproachDistance(posechain 'PoseChain(Pose(Point(1.7976931348623157e+308 0),0))', tposechain 'PoseChain(Pose(Point(0 0),0))@2001-01-01');
SELECT nearestApproachDistance(tposechain 'PoseChain(Pose(Point(0 0),0))@2001-01-01', posechain 'PoseChain(Pose(Point(1.7976931348623157e+308 0),0))');

-- An empty geometry has no point to measure a distance from
SELECT distance(posechain 'PoseChain(Pose(Point(0 0),0))', geometry 'Point empty');
SELECT distance(geometry 'Point empty', posechain 'PoseChain(Pose(Point(0 0),0))');
SELECT nearestApproachDistance(geometry 'Point empty', tposechain '[PoseChain(Pose(Point(1 1),0))@2001-01-01, PoseChain(Pose(Point(2 2),0))@2001-01-02]');
SELECT nearestApproachDistance(tposechain '[PoseChain(Pose(Point(1 1),0))@2001-01-01, PoseChain(Pose(Point(2 2),0))@2001-01-02]', geometry 'Point empty');

-- Operands sharing no time have no nearest approach
SELECT nearestApproachDistance(tposechain '[PoseChain(Pose(Point(1 1),0))@2001-01-01, PoseChain(Pose(Point(2 2),0))@2001-01-02]', stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])');
SELECT nearestApproachDistance(stbox 'STBOX XT(((1,1),(2,2)),[2001-02-01,2001-02-02])', tposechain '[PoseChain(Pose(Point(1 1),0))@2001-01-01, PoseChain(Pose(Point(2 2),0))@2001-01-02]');
SELECT nearestApproachDistance(tposechain '[PoseChain(Pose(Point(1 1),0))@2001-01-01, PoseChain(Pose(Point(2 2),0))@2001-01-02]', tposechain '[PoseChain(Pose(Point(1 1),0))@2001-02-01, PoseChain(Pose(Point(2 2),0))@2001-02-02]');

-------------------------------------------------------------------------------
