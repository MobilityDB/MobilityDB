-- Table-based tests for the h3indexset type, exercised over tbl_h3indexset.

-------------------------------------------------------------------------------
-- Send / receive
-------------------------------------------------------------------------------

\copy tbl_h3indexset TO 'tbl_h3indexset' (FORMAT BINARY);
DROP TABLE IF EXISTS tbl_h3indexset_tmp;
CREATE TEMP TABLE tbl_h3indexset_tmp AS TABLE tbl_h3indexset WITH NO DATA;
\copy tbl_h3indexset_tmp FROM 'tbl_h3indexset' (FORMAT BINARY);
SELECT COUNT(*) FROM tbl_h3indexset t1, tbl_h3indexset_tmp t2 WHERE t1.k = t2.k AND t1.s <> t2.s;
DROP TABLE tbl_h3indexset_tmp;

-------------------------------------------------------------------------------
-- Accessors
-------------------------------------------------------------------------------

SELECT SUM(numValues(s)) FROM tbl_h3indexset;
SELECT COUNT(*) FROM tbl_h3indexset WHERE memSize(s) IS NOT NULL;

-------------------------------------------------------------------------------
-- Comparisons
-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_h3indexset t1, tbl_h3indexset t2 WHERE t1.s = t2.s;
SELECT COUNT(*) FROM tbl_h3indexset t1, tbl_h3indexset t2 WHERE t1.s <> t2.s;

SELECT MAX(hash(s)) FROM tbl_h3indexset;

SELECT MAX(hashExtended(s, 1)) FROM tbl_h3indexset;

-------------------------------------------------------------------------------
-- Conversion of a set into the geometry and the geography collecting its values
-------------------------------------------------------------------------------

SELECT COUNT(*) > 0 FROM tbl_h3indexset WHERE s IS NOT NULL;
SELECT COUNT(*) FROM tbl_h3indexset WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geometry,
  (SELECT ST_Collect(cellToBoundary(v)::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));
SELECT COUNT(*) FROM tbl_h3indexset WHERE s IS NOT NULL AND NOT ST_OrderingEquals(s::geography::geometry,
  (SELECT ST_Collect(cellToBoundary(v)::geography::geometry ORDER BY i) FROM unnest(getValues(s)) WITH ORDINALITY u(v, i)));

/* Errors */
-- An edge of the grid is no cell and has no polygon
SELECT h3indexset '{115283473fffffff}'::geometry;
SELECT h3indexset '{115283473fffffff}'::geography;

-------------------------------------------------------------------------------
