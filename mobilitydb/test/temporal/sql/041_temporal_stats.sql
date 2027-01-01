-------------------------------------------------------------------------------
-- Statistics of temporal values: the aggregate, the accessors, and the
-- estimates
-------------------------------------------------------------------------------

-- Temporal numbers of 1 to 24 hours whose value grows by 1 to 10
CREATE TABLE tbl_temporal_stats AS
SELECT g, tintSeq(ARRAY[tint(v, t), tint(v + 1 + g % 10, t + d)]) AS ti,
  tfloatSeq(ARRAY[tfloat(v, t), tfloat(v + 1 + g % 10, t + d)]) AS tf,
  tboolSeq(ARRAY[tbool(true, t), tbool(false, t + d)]) AS tb
FROM (SELECT g, (g * 7919) % 1000 AS v, interval '1 hour' * (1 + g % 24) AS d,
  timestamptz '2001-01-01' + interval '1 hour' * ((g * 3571) % 8760) AS t
  FROM generate_series(1, 10000) g) x;

-- The statistics of the time and of the value
SELECT array_length(tstzspanStatsBounds(temporalStatsTime(si)), 1) AS time,
  array_length(intspanStatsBounds(temporalStatsValue(si)), 1) AS tint,
  array_length(floatspanStatsBounds(temporalStatsValue(sf)), 1) AS tfloat,
  temporalStatsTime(sb) = temporalStatsTime(si) AS same_time
FROM (SELECT temporalStats(ti), temporalStats(tf), temporalStats(tb)
  FROM tbl_temporal_stats) t(si, sf, sb);
SELECT temporalStatsTime(temporalStats(ti, 10)) =
  spanStats(timeSpan(ti), 10) AS same_statistics
FROM tbl_temporal_stats;

-- The estimates are near to the number of values that the operator keeps
SELECT i, o.op, o.kept,
  temporalStatsSel(stats, o.op, box) * 10000 / o.kept BETWEEN 0.8 AND 1.25
    AS within_a_quarter
FROM (VALUES
  (1, tbox 'TBOXFLOAT X([200, 400])'),
  (2, tbox 'TBOXFLOAT XT([200, 400],[2001-03-01, 2001-07-01])'),
  (3, tbox 'TBOX T([2001-03-01, 2001-07-01])')) b(i, box),
  (SELECT temporalStats(tf) FROM tbl_temporal_stats) s(stats),
  LATERAL (SELECT '&&', count(*) FROM tbl_temporal_stats WHERE tf && box
    UNION ALL
    SELECT '<<', count(*) FROM tbl_temporal_stats WHERE i < 3 AND tf << box
    UNION ALL
    SELECT '<<#', count(*) FROM tbl_temporal_stats WHERE i > 1 AND tf <<# box)
    o(op, kept)
WHERE o.kept > 0
ORDER BY i, o.op COLLATE "C";

-- The estimate of a join between the two halves of the table
SELECT kept, temporalStatsJoinsel(st1, '&&', st2) * 25000000 / kept
  BETWEEN 0.5 AND 2 AS within_a_factor_of_two
FROM (SELECT temporalStats(tf) FILTER (WHERE g <= 5000),
    temporalStats(tf) FILTER (WHERE g > 5000) FROM tbl_temporal_stats)
    s(st1, st2),
  (SELECT count(*) FROM tbl_temporal_stats a, tbl_temporal_stats b
    WHERE a.g <= 5000 AND b.g > 5000 AND a.tf && b.tf) p(kept);

-- Parallel workers build the same statistics
CREATE TEMP TABLE tbl_temporal_stats_serial AS
SELECT temporalStats(tf) AS stats FROM tbl_temporal_stats;
SET parallel_setup_cost = 0;
SET parallel_tuple_cost = 0;
SET min_parallel_table_scan_size = 0;
SET max_parallel_workers_per_gather = 2;
ALTER TABLE tbl_temporal_stats SET (parallel_workers = 2);
EXPLAIN (COSTS OFF) SELECT temporalStats(tf) FROM tbl_temporal_stats;
SELECT p.stats = q.stats FROM tbl_temporal_stats_serial q,
  (SELECT temporalStats(tf) AS stats FROM tbl_temporal_stats) p;
RESET parallel_setup_cost;
RESET parallel_tuple_cost;
RESET min_parallel_table_scan_size;
RESET max_parallel_workers_per_gather;
DROP TABLE tbl_temporal_stats_serial;
DROP TABLE tbl_temporal_stats;

-- NULL values are not counted
SELECT temporalStats(temp) IS NULL FROM (VALUES (NULL::tint)) t(temp);

-- The example of the manual
WITH temps(temp) AS (
  SELECT tfloatSeq(ARRAY[tfloat(g, t), tfloat(g + 1, t + interval '1 day')])
  FROM generate_series(1, 365) g,
    LATERAL (SELECT timestamptz '2001-01-01' + interval '1 day' * g) d(t) ),
  stats(s) AS (SELECT temporalStats(temp) FROM temps)
SELECT round(temporalStatsSel(s, '&&',
    tbox 'TBOXFLOAT X([101, 200])')::numeric, 3) AS value,
  round(spanStatsSel(temporalStatsValue(s), '&&',
    floatspan '[101, 200]')::numeric, 3) AS same
FROM stats;

/* Errors */
SELECT temporalStatsValue(temporalStats(temp))
FROM (VALUES (tbool 'true@2001-01-01'), ('false@2001-01-02')) t(temp);
SELECT temporalStats(temp, 0) FROM (VALUES (tint '1@2001-01-01')) t(temp);
SELECT temporalStatsTime(spanStats(s))
FROM (VALUES (intspan '[1, 3)'), ('[5, 6)')) t(s);
SELECT temporalStatsSel(temporalStats(temp), '&&', tbox 'TBOXFLOAT X([1, 2])')
FROM (VALUES (tint '1@2001-01-01'), ('2@2001-01-02')) t(temp);
SELECT temporalStatsSel(temporalStats(temp), 'abc', tbox 'TBOXINT X([1, 2])')
FROM (VALUES (tint '1@2001-01-01'), ('2@2001-01-02')) t(temp);

-------------------------------------------------------------------------------
