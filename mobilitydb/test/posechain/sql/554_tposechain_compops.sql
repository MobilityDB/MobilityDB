-------------------------------------------------------------------------------
-- Temporal equal
-------------------------------------------------------------------------------

-- The outer links meet a third of the way in, and the inner turn of the
-- second chain reaches the angle of the first there
SELECT tposechain '[PoseChain(Pose(Point(0 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00, PoseChain(Pose(Point(3 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00.000002]' #= tposechain '[PoseChain(Pose(Point(1 -2), 0), Pose(Point(1 0), -0.3))@2001-01-01 00:00:00, PoseChain(Pose(Point(1 4), 0), Pose(Point(1 0), 0.6))@2001-01-01 00:00:00.000002]';
SELECT tposechain '[PoseChain(Pose(Point(0 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00, PoseChain(Pose(Point(3 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00.000002]' #= tposechain '[PoseChain(Pose(Point(1 -2), 0), Pose(Point(1 0), -0.3))@2001-01-01 00:00:00, PoseChain(Pose(Point(1 4), 0), Pose(Point(1 0), 0.61))@2001-01-01 00:00:00.000002]';
SELECT tposechain '[PoseChain(Pose(Point(0 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00, PoseChain(Pose(Point(3 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00.000002]' #= posechain 'PoseChain(Pose(Point(1 0), 0), Pose(Point(1 0), 0))';
SELECT tposechain '[PoseChain(Pose(Point(0 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00, PoseChain(Pose(Point(3 0), 0), Pose(Point(1 0), 0))@2001-01-01 00:00:00.000002]' ?= posechain 'PoseChain(Pose(Point(1 0), 0), Pose(Point(1 0), 0))';

-- The outer links meet as two temporal 3D poses do, the inner links are one
-- throughout, and an inner rotation turned by 1e-9 at the end refutes it
SELECT tposechain '[PoseChain(Pose(Point Z(0 0 0), 1, 0, 0, 0), Pose(Point Z(0 0 1), 1, 0, 0, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(3 0 0), 0, 0, 0, 1), Pose(Point Z(0 0 1), 1, 0, 0, 0))@2001-01-01 00:00:00.000002]' #= tposechain '[PoseChain(Pose(Point Z(1 -2 0), 1, 0, 0, 0), Pose(Point Z(0 0 1), 1, 0, 0, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(1 4 0), 0, 0, 0, 1), Pose(Point Z(0 0 1), 1, 0, 0, 0))@2001-01-01 00:00:00.000002]';
SELECT tposechain '[PoseChain(Pose(Point Z(0 0 0), 1, 0, 0, 0), Pose(Point Z(0 0 1), 1, 0, 0, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(3 0 0), 0, 0, 0, 1), Pose(Point Z(0 0 1), 1, 0, 0, 0))@2001-01-01 00:00:00.000002]' #= tposechain '[PoseChain(Pose(Point Z(1 -2 0), 1, 0, 0, 0), Pose(Point Z(0 0 1), 1, 0, 0, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(1 4 0), 0, 0, 0, 1), Pose(Point Z(0 0 1), 1, 0, 0, 1e-9))@2001-01-01 00:00:00.000002]';

-- The positions are one throughout: each link of the first chain turns about
-- one axis while the second holds a rotation on that turn, and both links
-- reach it at one irrational ratio of half-angles
SELECT tposechain '[PoseChain(Pose(Point Z(0 0 0), 1, 0, 0, 0), Pose(Point Z(0 0 0), 0, 1, 0, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(0 0 0), 0.7648421872844885, 0, 0, 0.644217687237691), Pose(Point Z(0 0 0), 0, 0.7648421872844885, -0.644217687237691, 0))@2001-01-01 00:00:02]' #= tposechain '[PoseChain(Pose(Point Z(0 0 0), 0.955336489125606, 0, 0, 0.29552020666133955), Pose(Point Z(0 0 0), 0, 0.955336489125606, -0.29552020666133955, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(0 0 0), 0.955336489125606, 0, 0, 0.29552020666133955), Pose(Point Z(0 0 0), 0, 0.955336489125606, -0.29552020666133955, 0))@2001-01-01 00:00:02]';
SELECT tposechain '[PoseChain(Pose(Point Z(0 0 0), 1, 0, 0, 0), Pose(Point Z(0 0 0), 0, 1, 0, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(0 0 0), 0.7648421872844885, 0, 0, 0.644217687237691), Pose(Point Z(0 0 0), 0, 0.7648421872844885, -0.644217687237691, 0))@2001-01-01 00:00:02]' #= tposechain '[PoseChain(Pose(Point Z(0 0 0), 0.955336489125606, 0, 0, 0.29552020666133955), Pose(Point Z(0 0 0), 0, 0.955336489125606, -0.2955202066613396, 0))@2001-01-01 00:00:00, PoseChain(Pose(Point Z(0 0 0), 0.955336489125606, 0, 0, 0.29552020666133955), Pose(Point Z(0 0 0), 0, 0.955336489125606, -0.2955202066613396, 0))@2001-01-01 00:00:02]';

-------------------------------------------------------------------------------
