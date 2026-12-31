-- Table-based tests for the s2cellset type, exercised over tbl_s2cellset.

-------------------------------------------------------------------------------
-- Send / receive
-------------------------------------------------------------------------------

\copy tbl_s2cellset TO 'tbl_s2cellset' (FORMAT BINARY);
DROP TABLE IF EXISTS tbl_s2cellset_tmp;
CREATE TEMP TABLE tbl_s2cellset_tmp AS TABLE tbl_s2cellset WITH NO DATA;
\copy tbl_s2cellset_tmp FROM 'tbl_s2cellset' (FORMAT BINARY);
SELECT COUNT(*) FROM tbl_s2cellset t1, tbl_s2cellset_tmp t2 WHERE t1.k = t2.k AND t1.s <> t2.s;
DROP TABLE tbl_s2cellset_tmp;

-------------------------------------------------------------------------------
-- Accessors
-------------------------------------------------------------------------------

SELECT SUM(numValues(s)) FROM tbl_s2cellset;
SELECT COUNT(*) FROM tbl_s2cellset WHERE memSize(s) IS NOT NULL;

-------------------------------------------------------------------------------
-- Comparisons
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_s2cellset t1, tbl_s2cellset t2 WHERE t1.s = t2.s;
SELECT COUNT(*) FROM tbl_s2cellset t1, tbl_s2cellset t2 WHERE t1.s <> t2.s;

SELECT MAX(hash(s)) FROM tbl_s2cellset;

SELECT MAX(hashExtended(s, 1)) FROM tbl_s2cellset;

-------------------------------------------------------------------------------
-- Conversion of a set into the geometry and the geography collecting its values
-------------------------------------------------------------------------------

SELECT COUNT(*) > 0 FROM tbl_s2cellset WHERE s IS NOT NULL;
SELECT COUNT(*) FROM tbl_s2cellset WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geometry,
  (SELECT ST_Collect(cellToBoundary(v)::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));
SELECT COUNT(*) FROM tbl_s2cellset WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geography::geometry,
  (SELECT ST_Collect(cellToBoundary(v)::geography::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));

-------------------------------------------------------------------------------
