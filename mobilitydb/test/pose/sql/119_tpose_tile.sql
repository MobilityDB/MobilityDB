-------------------------------------------------------------------------------
-- Regression tests for the tpose tile surface (119_tpose_tile.in.sql).
--
-- Every function converts its pose operand to the temporal geometry point
-- its position resolves to (tpose::tgeompoint) and delegates to the
-- temporal geometry point tile function, so a value keeps the
-- interpolation it carries: a sequence with the default linear
-- interpolation is tiled along its trajectory, and the split functions
-- rebuild the tpose fragment by restricting the original value to the time
-- extent of each tile.
--
-------------------------------------------------------------------------------

-- Test for NULL inputs since the functions are STRICT
SELECT spaceBoxes(NULL::tpose, 2.0);
SELECT spaceBoxes(tpose 'Pose(Point(1 1), 0.1)@2001-01-01', NULL::float);

-------------------------------------------------------------------------------
-- Boxes: a linear sequence is tiled along its trajectory and agrees with the
-- cast written out by hand
-------------------------------------------------------------------------------

SELECT spaceBoxes(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]', 2.0);
SELECT spaceBoxes(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]', 2.0) =
  spaceBoxes(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]'::tgeompoint, 2.0) AS agrees_geo;
SELECT spaceBoxes(tpose '{Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03}', 2.0) AS step_control;
SELECT timeBoxes(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]', interval '1 day', '2001-01-01');
SELECT spaceTimeBoxes(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]', 2.0, interval '1 day',
  geometry 'Point(0 0)', '2001-01-01');

-------------------------------------------------------------------------------
-- Splits: each fragment is a tpose restricted to the time extent of its tile
-------------------------------------------------------------------------------

SELECT (spaceSplit(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]', 2.0)).*;
SELECT (spaceTimeSplit(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]', 2.0, interval '1 day',
  geometry 'Point(0 0)', '2001-01-01')).*;
SELECT (timeSplit(tpose '[Pose(Point(1 1),0.1)@2001-01-01,
  Pose(Point(3 3),0.1)@2001-01-03]', interval '1 day', '2001-01-01')).*;

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Widths of months on the calendar of a time zone: the answers are those of
-- the temporal point, and those of UTC are others
-------------------------------------------------------------------------------

SELECT timeBoxes(temp, '1 month', zone := 'Europe/Brussels') =
  timeBoxes(temp::tgeompoint, '1 month', zone := 'Europe/Brussels') AS agrees_geo,
  timeBoxes(temp, '1 month', zone := 'Europe/Brussels') <>
  timeBoxes(temp, '1 month') AS other_utc
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;
SELECT spaceTimeBoxes(temp, 2.0, '1 month', zone := 'Europe/Brussels') =
  spaceTimeBoxes(temp::tgeompoint, 2.0, '1 month', zone := 'Europe/Brussels') AS agrees_geo,
  spaceTimeBoxes(temp, 2.0, '1 month', zone := 'Europe/Brussels') <>
  spaceTimeBoxes(temp, 2.0, '1 month') AS other_utc
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;
SELECT spaceTimeBoxes(temp, 2.0, 2.0, '1 month', zone := 'Europe/Brussels') =
  spaceTimeBoxes(temp::tgeompoint, 2.0, 2.0, '1 month', zone := 'Europe/Brussels') AS agrees_geo,
  spaceTimeBoxes(temp, 2.0, 2.0, '1 month', zone := 'Europe/Brussels') <>
  spaceTimeBoxes(temp, 2.0, 2.0, '1 month') AS other_utc
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;
SELECT spaceTimeBoxes(temp, 2.0, 2.0, 2.0, '1 month', zone := 'Europe/Brussels') =
  spaceTimeBoxes(temp::tgeompoint, 2.0, 2.0, 2.0, '1 month', zone := 'Europe/Brussels') AS agrees_geo,
  spaceTimeBoxes(temp, 2.0, 2.0, 2.0, '1 month', zone := 'Europe/Brussels') <>
  spaceTimeBoxes(temp, 2.0, 2.0, 2.0, '1 month') AS other_utc
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;
SELECT (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, '1 month', zone := 'Europe/Brussels')) =
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp::tgeompoint, 2.0, '1 month', zone := 'Europe/Brussels')) AS agrees_geo,
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, '1 month', zone := 'Europe/Brussels')) <>
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, '1 month')) AS other_utc
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;
SELECT (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, 2.0, '1 month', zone := 'Europe/Brussels')) =
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp::tgeompoint, 2.0, 2.0, '1 month', zone := 'Europe/Brussels')) AS agrees_geo,
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, 2.0, '1 month', zone := 'Europe/Brussels')) <>
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, 2.0, '1 month')) AS other_utc
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;
SELECT (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, 2.0, 2.0, '1 month', zone := 'Europe/Brussels')) =
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp::tgeompoint, 2.0, 2.0, 2.0, '1 month', zone := 'Europe/Brussels')) AS agrees_geo,
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, 2.0, 2.0, '1 month', zone := 'Europe/Brussels')) <>
  (SELECT array_agg(time ORDER BY time, ST_AsText(point)) FROM spaceTimeSplit(temp, 2.0, 2.0, 2.0, '1 month')) AS other_utc
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;
/* Errors */
SELECT timeBoxes(temp, '1 month', zone := 'Nowhere/Land')
FROM (SELECT tpose '[Pose(Point(1 1),0.1)@2026-01-15, Pose(Point(3 3),0.1)@2026-03-15]' AS temp) t;

-------------------------------------------------------------------------------
