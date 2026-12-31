-------------------------------------------------------------------------------
-- Tests for the set data type
-- File set.c
-------------------------------------------------------------------------------

-- Send/receive functions

\copy tbl_poseset2d TO 'tbl_poseset2d' (FORMAT BINARY);
DROP TABLE IF EXISTS tbl_poseset2d_tmp;
CREATE TEMP TABLE tbl_poseset2d_tmp AS TABLE tbl_poseset2d WITH NO DATA;
\copy tbl_poseset2d_tmp FROM 'tbl_poseset2d' (FORMAT BINARY);
SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d_tmp t2 WHERE t1.k = t2.k AND t1.s <> t2.s;
DROP TABLE tbl_poseset2d_tmp;

-- Input/output from/to WKB and HexWKB

-- asBinary emits plain WKB (no SRID); setSRID reapplies it before comparing
SELECT COUNT(*) FROM tbl_poseset2d WHERE setSRID(posesetFromBinary(asBinary(s)), 3812) <> s;
SELECT COUNT(*) FROM tbl_poseset2d WHERE SRID(posesetFromBinary(asBinary(s))) <> 0;

-- asEWKB preserves the SRID
SELECT COUNT(*) FROM tbl_poseset2d WHERE posesetFromBinary(asEWKB(s)) <> s;

-- asHexWKB emits plain WKB (no SRID); setSRID reapplies it before comparing
SELECT COUNT(*) FROM tbl_poseset2d WHERE setSRID(posesetFromHexWKB(asHexWKB(s)), 3812) <> s;
SELECT COUNT(*) FROM tbl_poseset2d WHERE posesetFromHexWKB(asHexEWKB(s)) <> s;
SELECT COUNT(*) FROM tbl_poseset2d WHERE posesetFromHexEWKB(asHexEWKB(s)) <> s;

-------------------------------------------------------------------------------
-- Constructor

SELECT numValues(set(array_agg(DISTINCT pose ORDER BY pose))) FROM tbl_pose2d WHERE pose IS NOT NULL;

-------------------------------------------------------------------------------
-- Cast

SELECT round(poseset '{"Pose(Point(1 1),0.5)", "Pose(Point(2 2),0.5)", "Pose(Point(3 3),0.5)"}'::stbox, 6);

-- A pose states its SRID inside itself, which must be the SRID of its set
SELECT asEWKT(poseset 'SRID=3857;{"Pose(SRID=3857;Point(1 1),0.5)"}');
SELECT asEWKT(poseset 'SRID=3857;{"Pose(SRID=4326;Point(1 1),0.5)"}');

SELECT COUNT(*) FROM tbl_pose2d WHERE pose::poseset IS NOT NULL;

-------------------------------------------------------------------------------
-- Transformation functions

SELECT MIN(yaw(startValue(round(s, 3)))) FROM tbl_poseset2d;

-------------------------------------------------------------------------------
-- Accessor functions

SELECT MAX(memSize(s)) FROM tbl_poseset2d;

SELECT MIN(numValues(s)) FROM tbl_poseset2d;
SELECT round(MIN(yaw(startValue(s))), 6) FROM tbl_poseset2d;
SELECT round(MIN(yaw(endValue(s))), 6) FROM tbl_poseset2d;
SELECT round(MIN(yaw(valueN(s, 1))), 6) FROM tbl_poseset2d;
SELECT MIN(array_length(getValues(s), 1)) FROM tbl_poseset2d;

-------------------------------------------------------------------------------
-- Set_union and unnest functions

SELECT numValues(setUnion(pose)) FROM tbl_pose2d;

WITH test1(k, s) AS (
  SELECT k, unnest(s) FROM tbl_poseset2d ),
test2 (k, s) AS (
  SELECT k, setUnion(s) FROM test1 GROUP BY k )
SELECT COUNT(*) FROM test2 t1, tbl_poseset2d t2 WHERE t1.k = t2.k AND t1.s <> t2.s;

-------------------------------------------------------------------------------
-- Comparison functions

SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d t2 WHERE cmp(t1.s, t2.s) = -1;
SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d t2 WHERE t1.s = t2.s;
SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d t2 WHERE t1.s <> t2.s;
SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d t2 WHERE t1.s < t2.s;
SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d t2 WHERE t1.s <= t2.s;
SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d t2 WHERE t1.s > t2.s;
SELECT COUNT(*) FROM tbl_poseset2d t1, tbl_poseset2d t2 WHERE t1.s >= t2.s;

SELECT MAX(hash(s)) FROM tbl_poseset2d;

-------------------------------------------------------------------------------
-- Aggregation functions

SELECT numValues(setUnion(pose)) FROM tbl_pose2d;

-------------------------------------------------------------------------------
-- The value-and-set directions of the difference and the intersection return
-- a set, which is what the functions behind them build
-------------------------------------------------------------------------------

SELECT asText(setMinus(pose 'Pose(Point(1 1),0.5)', poseset '{"Pose(Point(2 2),0.5)"}'));
SELECT asText(setIntersection(pose 'Pose(Point(1 1),0.5)', poseset '{"Pose(Point(1 1),0.5)", "Pose(Point(2 2),0.5)"}'));
SELECT asText(setIntersection(poseset '{"Pose(Point(1 1),0.5)", "Pose(Point(2 2),0.5)"}', pose 'Pose(Point(1 1),0.5)'));

-------------------------------------------------------------------------------
-- Conversion of a set into the geometry and the geography collecting its values
-------------------------------------------------------------------------------

SELECT COUNT(*) > 0 FROM tbl_poseset2d WHERE s IS NOT NULL;
SELECT COUNT(*) FROM tbl_poseset2d WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geometry,
  (SELECT ST_Collect(v::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));

-------------------------------------------------------------------------------
