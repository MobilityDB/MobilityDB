-- Table-based tests for the quadbinset type, exercised over tbl_quadbinset.

-------------------------------------------------------------------------------
-- Send / receive
-------------------------------------------------------------------------------

\copy tbl_quadbinset TO 'tbl_quadbinset' (FORMAT BINARY);
DROP TABLE IF EXISTS tbl_quadbinset_tmp;
CREATE TEMP TABLE tbl_quadbinset_tmp AS TABLE tbl_quadbinset WITH NO DATA;
\copy tbl_quadbinset_tmp FROM 'tbl_quadbinset' (FORMAT BINARY);
SELECT COUNT(*) FROM tbl_quadbinset t1, tbl_quadbinset_tmp t2 WHERE t1.k = t2.k AND t1.s <> t2.s;
DROP TABLE tbl_quadbinset_tmp;

-------------------------------------------------------------------------------
-- Accessors
-------------------------------------------------------------------------------

SELECT SUM(numValues(s)) FROM tbl_quadbinset;
SELECT COUNT(*) FROM tbl_quadbinset WHERE memSize(s) IS NOT NULL;

-------------------------------------------------------------------------------
-- Comparisons
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_quadbinset t1, tbl_quadbinset t2 WHERE t1.s = t2.s;
SELECT COUNT(*) FROM tbl_quadbinset t1, tbl_quadbinset t2 WHERE t1.s <> t2.s;

SELECT MAX(hash(s)) FROM tbl_quadbinset;

SELECT MAX(hashExtended(s, 1)) FROM tbl_quadbinset;

-------------------------------------------------------------------------------
-- Conversion of a set into the geometry and the geography collecting its values
-------------------------------------------------------------------------------

SELECT COUNT(*) > 0 FROM tbl_quadbinset WHERE s IS NOT NULL;
SELECT COUNT(*) FROM tbl_quadbinset WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geometry,
  (SELECT ST_Collect(cellToBoundary(v)::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));
-- An edge of 180 degrees, of the cells of resolutions 0 and 1, has no geography
SELECT COUNT(*) FROM tbl_quadbinset WHERE s IS NOT NULL AND
  (SELECT MIN(getResolution(v)) FROM unnest(getValues(s)) v) > 1 AND NOT ST_OrderingEquals(s::geography::geometry,
  (SELECT ST_Collect(cellToBoundary(v)::geography::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));

-------------------------------------------------------------------------------
