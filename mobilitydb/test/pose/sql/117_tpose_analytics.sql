-------------------------------------------------------------------------------
-- Simplification functions
--
-- A temporal pose simplifies the trajectory of its points and keeps its
-- instants at the timestamps that simplification keeps. Each block checks the
-- result against that composition written out by hand.
-------------------------------------------------------------------------------

\set seq 'tpose ''[Pose(Point(1 1), 0.1)@2001-01-01, Pose(Point(2 2), 0.2)@2001-01-02, Pose(Point(3 1), 0.3)@2001-01-03, Pose(Point(4 4), 0.4)@2001-01-04]'''

SELECT minDistSimplify(NULL::tpose, 1.0);
SELECT minTimeDeltaSimplify(NULL::tpose, interval '1 day');

SELECT asText(minDistSimplify(tpose 'Pose(Point(1 1), 0.5)@2001-01-01', 1.0));
SELECT asText(minDistSimplify(tpose '{Pose(Point(1 1), 0.1)@2001-01-01, Pose(Point(2 2), 0.2)@2001-01-02, Pose(Point(1 1), 0.3)@2001-01-03}', 1.0));
SELECT asText(minDistSimplify(:seq, 2.0));
SELECT asText(minTimeDeltaSimplify(:seq, interval '2 days'));
SELECT asText(maxDistSimplify(:seq, 1.0));
SELECT asText(maxDistSimplify(:seq, 1.0, false));
SELECT asText(douglasPeuckerSimplify(:seq, 1.0));
SELECT asText(douglasPeuckerSimplify(:seq, 1.0, false));

SELECT minDistSimplify(:seq, 2.0) = deleteTime(:seq,
  set(timestamps(:seq)) - set(timestamps(minDistSimplify(:seq::tgeompoint, 2.0))),
  true) AS agrees_mindist;
SELECT minTimeDeltaSimplify(:seq, interval '2 days') = deleteTime(:seq,
  set(timestamps(:seq)) -
  set(timestamps(minTimeDeltaSimplify(:seq::tgeompoint, interval '2 days'))),
  true) AS agrees_mintdelta;
SELECT maxDistSimplify(:seq, 1.0) = deleteTime(:seq,
  set(timestamps(:seq)) - set(timestamps(maxDistSimplify(:seq::tgeompoint, 1.0))),
  true) AS agrees_maxdist;
SELECT douglasPeuckerSimplify(:seq, 1.0, false) = deleteTime(:seq,
  set(timestamps(:seq)) -
  set(timestamps(douglasPeuckerSimplify(:seq::tgeompoint, 1.0, false))),
  true) AS agrees_dp;

-------------------------------------------------------------------------------
-- Simplification keeps the interpolation and the sequence segmentation of the
-- value it simplifies
-------------------------------------------------------------------------------

SELECT interp(minDistSimplify(tpose '[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03]', 2.0));
SELECT interp(minTimeDeltaSimplify(tpose '[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03]', interval '2 days'));
SELECT interp(maxDistSimplify(tpose '[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03]', 2.0));
SELECT interp(douglasPeuckerSimplify(tpose '[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03]', 2.0));

-- A step value stays step and comes back unchanged
SELECT asText(minDistSimplify(tpose 'Interp=Step;[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03]', 2.0));

-- When nothing is dropped the value comes back unchanged
SELECT minDistSimplify(tpose '[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03]', 0.5) = tpose '[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03]';

-- The gap of a sequence set survives
SELECT numSequences(minDistSimplify(tpose '{[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03], [Pose(Point(9 0), 0.4)@2001-01-05, Pose(Point(20 0), 0.5)@2001-01-06]}', 2.0));
SELECT asText(minDistSimplify(tpose '{[Pose(Point(0 0), 0.1)@2001-01-01, Pose(Point(1 0), 0.2)@2001-01-02, Pose(Point(4 0), 0.3)@2001-01-03], [Pose(Point(9 0), 0.4)@2001-01-05, Pose(Point(20 0), 0.5)@2001-01-06]}', 2.0));

-- The trajectory of a pose is simplified in the plane, so a geodetic pose
-- raises an error
SELECT minDistSimplify(tpose '[GeodPose(Point(1 1),0.1)@2001-01-01, GeodPose(Point(2 2),0.2)@2001-01-02]', 1.0);

-- The time between two instants does not depend on their values, so a geodetic
-- pose simplifies by time as a planar one, and a pose that turns without
-- moving keeps the instants the time interval keeps
SELECT asText(minTimeDeltaSimplify(tpose '[GeodPose(Point(1 1),0.1)@2001-01-01, GeodPose(Point(2 2),0.2)@2001-01-02, GeodPose(Point(3 1),0.3)@2001-01-03, GeodPose(Point(4 4),0.4)@2001-01-04]', interval '2 days'));
SELECT asText(minTimeDeltaSimplify(tpose '[Pose(Point(1 1),0.1)@2001-01-01, Pose(Point(1 1),0.3)@2001-01-02, Pose(Point(1 1),0.9)@2001-01-04, Pose(Point(1 1),0.2)@2001-01-07]', interval '2 days'));

-------------------------------------------------------------------------------
