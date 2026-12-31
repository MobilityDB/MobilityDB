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

DROP TABLE IF EXISTS tbl_tpcbox_sel;
CREATE TEMP TABLE tbl_tpcbox_sel AS
SELECT t1.k * 1000 + t2.k AS k, t1.b
FROM tbl_tpcbox t1, generate_series(1, 100) t2(k);
ANALYZE tbl_tpcbox_sel;

SELECT op, pg_temp.test_estimated_rows(format(
  'SELECT * FROM tbl_tpcbox_sel WHERE b %s tpcboxZT(0, 0, 0, 50, 50, 50, '
  'tstzspan ''[2001-03-01, 2001-06-01]'', 1)', op))
  AS rows,
  pg_temp.test_kept_rows(format(
  'SELECT * FROM tbl_tpcbox_sel WHERE b %s tpcboxZT(0, 0, 0, 50, 50, 50, '
  'tstzspan ''[2001-03-01, 2001-06-01]'', 1)', op)) AS kept
FROM unnest(ARRAY['&&', '@>', '<@', '~=', '-|-', '<<', '&<', '>>', '&>',
  '<<|', '&<|', '|>>', '|&>', '<</', '&</', '/>>', '/&>', '<<#', '&<#', '#>>',
  '#&>']) WITH ORDINALITY AS t(op, n)
ORDER BY n;

SELECT pg_temp.test_estimated_rows(
  'SELECT * FROM tbl_tpcbox_sel t1, tbl_tpcbox_sel t2 WHERE t1.b && t2.b')
  AS rows,
  100 * 100 * pg_temp.test_kept_rows(
  'SELECT * FROM tbl_tpcbox t1, tbl_tpcbox t2 WHERE t1.b && t2.b')
  AS kept;

DROP TABLE tbl_tpcbox_sel;
DROP FUNCTION pg_temp.test_kept_rows(text);
DROP FUNCTION pg_temp.test_estimated_rows(text);

-------------------------------------------------------------------------------
