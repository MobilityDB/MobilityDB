-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Send and receive: a binary round trip changes no value
-------------------------------------------------------------------------------

\copy tbl_posechain TO 'tbl_posechain' (FORMAT BINARY);
DROP TABLE IF EXISTS tbl_posechain_tmp;
CREATE TEMP TABLE tbl_posechain_tmp AS TABLE tbl_posechain WITH NO DATA;
\copy tbl_posechain_tmp FROM 'tbl_posechain' (FORMAT BINARY);
SELECT COUNT(*) FROM tbl_posechain t1, tbl_posechain_tmp t2 WHERE t1.k = t2.k AND t1.pc <> t2.pc;
DROP TABLE tbl_posechain_tmp;

-------------------------------------------------------------------------------
-- Text and binary round trips
-------------------------------------------------------------------------------

-- The E forms carry the frame and the plain forms do not, so a value read back
-- from a plain form is the same chain in SRID 0 and equals the original once
-- the frame is named again.
-- The text forms state each value at a number of decimal places, so a chain
-- read back from its text writes that same text; the binary forms below read
-- back the chain itself.
SELECT COUNT(*) FROM tbl_posechain WHERE asEWKT(posechainFromEWKT(asEWKT(pc, 17)), 17) <> asEWKT(pc, 17);
SELECT COUNT(*) FROM tbl_posechain WHERE asText(posechainFromText(asText(pc, 17)), 17) <> asText(pc, 17);
SELECT COUNT(*) FROM tbl_posechain WHERE SRID(posechainFromText(asText(pc, 17))) <> 0;
SELECT COUNT(*) FROM tbl_posechain WHERE posechainFromHexEWKB(asHexEWKB(pc)) <> pc;
SELECT COUNT(*) FROM tbl_posechain WHERE setSRID(posechainFromHexEWKB(asHexWKB(pc)), 3812) <> pc;
SELECT COUNT(*) FROM tbl_posechain WHERE posechainFromBinary(asEWKB(pc)) <> pc;

-------------------------------------------------------------------------------
-- Accessors
-------------------------------------------------------------------------------

SELECT MIN(numPoses(pc)), MAX(numPoses(pc)) FROM tbl_posechain;
SELECT COUNT(*) FROM tbl_posechain WHERE poseN(pc, 1) IS NOT NULL;
-- A one-link chain composes to the link it holds
SELECT COUNT(*) FROM tbl_posechain WHERE pose(pc) IS NOT NULL;
SELECT COUNT(*) FROM tbl_posechain WHERE numPoses(pc) = 1 AND pose(pc) <> poseN(pc, 1);

-------------------------------------------------------------------------------
-- Conversions
-------------------------------------------------------------------------------

-- A chain reaches a geometry through the pose it composes to, there being no
-- cast of its own: one topocentric frame sits at the outside of a chain, so
-- what a chain names in that frame is where its last link lands
SELECT COUNT(*) FROM tbl_posechain WHERE pose(pc)::geometry IS NOT NULL;
SELECT COUNT(*) FROM tbl_posechain WHERE pc::posechainset IS NOT NULL;
SELECT COUNT(*) FROM tbl_posechain WHERE stbox(pc) IS NOT NULL;

-------------------------------------------------------------------------------
-- Comparisons: the order is total
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_posechain t1, tbl_posechain t2 WHERE t1.pc = t2.pc;
SELECT COUNT(*) FROM tbl_posechain t1, tbl_posechain t2 WHERE t1.pc <> t2.pc;
SELECT COUNT(*) FROM tbl_posechain t1, tbl_posechain t2 WHERE t1.pc < t2.pc;
SELECT COUNT(*) FROM tbl_posechain t1, tbl_posechain t2 WHERE t1.pc <= t2.pc;
SELECT COUNT(*) FROM tbl_posechain t1, tbl_posechain t2
WHERE (t1.pc < t2.pc)::int + (t1.pc = t2.pc)::int + (t1.pc > t2.pc)::int <> 1;

-------------------------------------------------------------------------------
