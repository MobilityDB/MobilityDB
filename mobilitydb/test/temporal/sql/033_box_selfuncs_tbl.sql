-------------------------------------------------------------------------------
-- The rows that the planner estimates over a column of boxes, from the
-- statistics of each dimension, and the rows kept
-------------------------------------------------------------------------------

CREATE FUNCTION pg_temp.test_estimated_rows(query text)
RETURNS bigint LANGUAGE plpgsql AS $$
DECLARE
  plan json;
BEGIN
  EXECUTE 'EXPLAIN (FORMAT JSON) ' || query INTO plan;
  RETURN (plan -> 0 -> 'Plan' ->> 'Plan Rows')::bigint;
END;
$$;

CREATE FUNCTION pg_temp.test_kept_rows(query text)
RETURNS bigint LANGUAGE plpgsql AS $$
DECLARE
  kept bigint;
BEGIN
  EXECUTE 'SELECT COUNT(*) FROM (' || query || ') t' INTO kept;
  RETURN kept;
END;
$$;

DROP TABLE IF EXISTS tbl_tbox_sel;
CREATE TEMP TABLE tbl_tbox_sel AS
SELECT t1.k * 1000 + t2.k AS k, t1.b
FROM tbl_tboxfloat t1, generate_series(1, 100) t2(k);
ANALYZE tbl_tbox_sel;

SELECT op, pg_temp.test_estimated_rows(format(
  'SELECT * FROM tbl_tbox_sel WHERE b %s tbox %L', op,
  'TBOXFLOAT XT([0, 50],[2001-03-01, 2001-06-01])'))
  AS rows,
  pg_temp.test_kept_rows(format(
  'SELECT * FROM tbl_tbox_sel WHERE b %s tbox %L', op,
  'TBOXFLOAT XT([0, 50],[2001-03-01, 2001-06-01])')) AS kept
FROM unnest(ARRAY['&&', '@>', '<@', '~=', '-|-', '<<', '&<', '>>', '&>',
  '<<#', '&<#', '#>>', '#&>']) WITH ORDINALITY AS t(op, n)
ORDER BY n;

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_tbox_sel WHERE b && tbox ''TBOXFLOAT X([0, 50])''') AS rows,
  pg_temp.test_kept_rows(
  'SELECT * FROM tbl_tbox_sel WHERE b && tbox ''TBOXFLOAT X([0, 50])''') AS kept;
SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_tbox_sel WHERE b && tbox ''TBOX T([2001-03-01, 2001-06-01])''') AS rows,
  pg_temp.test_kept_rows(
  'SELECT * FROM tbl_tbox_sel WHERE b && tbox ''TBOX T([2001-03-01, 2001-06-01])''') AS kept;
-------------------------------------------------------------------------------

DROP TABLE IF EXISTS tbl_stbox_sel;
CREATE TEMP TABLE tbl_stbox_sel AS
SELECT k, stboxXT(xmin(b), xmin(b), xmax(b), xmax(b), b::tstzspan) AS b
FROM tbl_tbox_sel;
ANALYZE tbl_stbox_sel;

SELECT op, pg_temp.test_estimated_rows(format(
  'SELECT * FROM tbl_stbox_sel WHERE b %s stbox %L', op,
  'STBOX XT(((0,0),(50,50)),[2001-03-01, 2001-06-01])'))
  AS rows,
  pg_temp.test_kept_rows(format(
  'SELECT * FROM tbl_stbox_sel WHERE b %s stbox %L', op,
  'STBOX XT(((0,0),(50,50)),[2001-03-01, 2001-06-01])')) AS kept
FROM unnest(ARRAY['&&', '@>', '<@', '~=', '-|-', '<<', '&<', '>>', '&>',
  '<<|', '&<|', '|>>', '|&>', '<<#', '&<#', '#>>', '#&>'])
  WITH ORDINALITY AS t(op, n)
ORDER BY n;

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_stbox_sel WHERE b && stbox ''STBOX X((0,0),(50,50))''') AS rows,
  pg_temp.test_kept_rows(
  'SELECT * FROM tbl_stbox_sel WHERE b && stbox ''STBOX X((0,0),(50,50))''') AS kept;
SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_stbox_sel WHERE b && stbox ''STBOX T([2001-03-01, 2001-06-01])''') AS rows,
  pg_temp.test_kept_rows(
  'SELECT * FROM tbl_stbox_sel WHERE b && stbox ''STBOX T([2001-03-01, 2001-06-01])''') AS kept;
-------------------------------------------------------------------------------
-- The joins of distinct boxes, whose dimensions are independent. The boxes of
-- the columns bv and sv have no time, and those of bt and st only time

DROP TABLE IF EXISTS tbl_join_sel;
CREATE TEMP TABLE tbl_join_sel AS
SELECT k, tbox(span(x, x + w), p) AS b, tbox(span(x, x + w)) AS bv, tbox(p) AS bt,
  stboxXT(x, y, x + w, y + w, p) AS s, stboxX(x, y, x + w, y + w) AS sv, stboxT(p) AS st
FROM (SELECT k, ((k * 7919) % 1009)::float AS x, ((k * 3571) % 1013)::float AS y,
    (1 + (k * 104729) % 199)::float AS w,
    tstzspan(span(timestamptz '2001-01-01' + interval '1 hour' * ((k * 6101) % 8761),
      timestamptz '2001-01-01' + interval '1 hour' * ((k * 6101) % 8761 +
        1 + (k * 15485) % 1499))) AS p
  FROM generate_series(1, 2000) k) t;
ANALYZE tbl_join_sel;

SELECT col, op, pg_temp.test_estimated_rows(format(
  'SELECT * FROM tbl_join_sel t1, tbl_join_sel t2 WHERE t1.%s %s t2.%s', col, op, col))
  AS rows,
  pg_temp.test_kept_rows(format(
  'SELECT * FROM tbl_join_sel t1, tbl_join_sel t2 WHERE t1.%s %s t2.%s', col, op, col))
  AS kept
FROM unnest(ARRAY['b', 's']) WITH ORDINALITY AS c(col, m),
  unnest(ARRAY['&&', '@>', '<@', '<<', '&<', '<<#', '&<#']) WITH ORDINALITY AS t(op, n)
ORDER BY m, n;

SELECT col, pg_temp.test_estimated_rows(format(
  'SELECT * FROM tbl_join_sel t1, tbl_join_sel t2 WHERE t1.%s && t2.%s', col, col))
  AS rows,
  pg_temp.test_kept_rows(format(
  'SELECT * FROM tbl_join_sel t1, tbl_join_sel t2 WHERE t1.%s && t2.%s', col, col))
  AS kept
FROM unnest(ARRAY['bv', 'bt', 'sv', 'st']) WITH ORDINALITY AS c(col, m)
ORDER BY m;

-- The statistics of an earlier version, which end with the cells of the
-- histogram and lack the eight numbers on the widths of the boxes, are read as
-- such

UPDATE pg_statistic SET
  stanumbers1 = stanumbers1[1:cardinality(stanumbers1) - 8],
  stanumbers2 = stanumbers2[1:cardinality(stanumbers2) - 8]
WHERE starelid = 'tbl_join_sel'::regclass AND staattnum = (
  SELECT attnum FROM pg_attribute
  WHERE attrelid = 'tbl_join_sel'::regclass AND attname = 'sv');

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_join_sel t1, tbl_join_sel t2 WHERE t1.sv && t2.sv')
  AS rows;

-- The columns of boxes have no statistics, thus one default selectivity

DROP TABLE IF EXISTS tbl_nostats_sel;
CREATE TEMP TABLE tbl_nostats_sel AS SELECT k, b, s FROM tbl_join_sel;
ANALYZE tbl_nostats_sel(k);

SELECT col, pg_temp.test_estimated_rows(format(
  'SELECT * FROM tbl_nostats_sel t1, tbl_nostats_sel t2 WHERE t1.%s && t2.%s', col, col))
  AS rows
FROM unnest(ARRAY['b', 's']) WITH ORDINALITY AS c(col, m)
ORDER BY m;

DROP TABLE tbl_nostats_sel;

DROP TABLE tbl_join_sel;

-------------------------------------------------------------------------------
-- The equality is estimated from the most common boxes

DROP TABLE IF EXISTS tbl_common_sel;
CREATE TEMP TABLE tbl_common_sel AS
SELECT k, CASE WHEN k % 4 = 0 THEN tbox 'TBOXFLOAT X([1, 2])'
    ELSE tbox(k::float) END AS b,
  CASE WHEN k % 4 = 0 THEN stbox 'STBOX X((1,1),(2,2))'
    ELSE stboxX(k, k, k + 1, k + 1) END AS s
FROM generate_series(1, 10000) k;
ANALYZE tbl_common_sel;

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_common_sel WHERE b = tbox ''TBOXFLOAT X([1, 2])''')
  AS tbox_rows,
  pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_common_sel WHERE s = stbox ''STBOX X((1,1),(2,2))''')
  AS stbox_rows;

DROP TABLE tbl_common_sel;

-------------------------------------------------------------------------------
-- A dimension that some boxes lack has no statistics, so an operator on it is
-- estimated with its default selectivity, and one on the other dimension is
-- estimated from its statistics

DROP TABLE IF EXISTS tbl_lack_sel;
CREATE TEMP TABLE tbl_lack_sel AS
SELECT k, CASE WHEN k % 2 = 0 THEN b ELSE tbox(b::tstzspan) END AS b
FROM tbl_tbox_sel;
ANALYZE tbl_lack_sel;

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_lack_sel WHERE b && tbox ''TBOXFLOAT X([0, 50])''')
  AS value_rows,
  pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_lack_sel WHERE b && tbox ''TBOX T([2001-03-01, 2001-06-01])''')
  AS time_rows;

DROP TABLE tbl_lack_sel;

-------------------------------------------------------------------------------
-- A join of boxes of integers and boxes of floats has no estimate on values

DROP TABLE IF EXISTS tbl_int_sel;
CREATE TEMP TABLE tbl_int_sel AS
SELECT k, tbox(k) AS b FROM generate_series(1, 10000) k;
ANALYZE tbl_int_sel;

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_int_sel t1, tbl_tbox_sel t2 WHERE t1.b << t2.b')
  AS mixed_rows;

DROP TABLE tbl_int_sel;

-------------------------------------------------------------------------------
-- The time has statistics when the coordinates are too large for a histogram

DROP TABLE IF EXISTS tbl_large_sel;
CREATE TEMP TABLE tbl_large_sel AS
SELECT k, stboxXT(1e300, 1e300, 1e300, 1e300, b::tstzspan) AS b
FROM tbl_tbox_sel;
SET client_min_messages TO warning;
ANALYZE tbl_large_sel;
RESET client_min_messages;

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_large_sel WHERE b && stbox ''STBOX T([2001-03-01, 2001-06-01])''')
  AS time_rows;

DROP TABLE tbl_large_sel;
DROP TABLE tbl_stbox_sel;
DROP TABLE tbl_tbox_sel;
DROP FUNCTION pg_temp.test_kept_rows(text);
DROP FUNCTION pg_temp.test_estimated_rows(text);

-------------------------------------------------------------------------------
