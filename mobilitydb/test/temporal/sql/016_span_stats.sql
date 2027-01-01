-------------------------------------------------------------------------------
-- Statistics of spans: the aggregate, the accessors, and the estimates
-------------------------------------------------------------------------------

-- The statistics of few spans hold one entry per span
SELECT intspanStatsBounds(spanStats(s)), spanStatsLengths(spanStats(s))
FROM (VALUES (intspan '[1, 3)'), ('[5, 6)'), ('[2, 10)')) t(s);
SELECT bigintspanStatsBounds(spanStats(s)), spanStatsLengths(spanStats(s))
FROM (VALUES (bigintspan '[1, 3)'), ('[5, 6)'), ('[2, 10)')) t(s);
SELECT floatspanStatsBounds(spanStats(s)), spanStatsLengths(spanStats(s))
FROM (VALUES (floatspan '[1, 3)'), ('(5, 6]'), ('[2, 10]')) t(s);
SELECT datespanStatsBounds(spanStats(s)), spanStatsLengths(spanStats(s))
FROM (VALUES (datespan '[2001-01-01, 2001-01-03)'), ('[2001-01-05, 2001-01-06)'),
  ('[2001-01-02, 2001-01-10)')) t(s);
SELECT tstzspanStatsBounds(spanStats(s)), spanStatsLengths(spanStats(s))
FROM (VALUES (tstzspan '[2001-01-01, 2001-01-03]'), ('(2001-01-05, 2001-01-06)'),
  ('[2001-01-02, 2001-01-10)')) t(s);

-- The number of bins bounds the number of entries, and is 100 by default
SELECT nbins, array_length(intspanStatsBounds(spanStats(s, nbins)), 1),
  array_length(spanStatsLengths(spanStats(s, nbins)), 1)
FROM (SELECT span(g, g + 1 + g % 7) FROM generate_series(1, 1000) g) t(s),
  (VALUES (1), (10), (100), (5000), (NULL)) b(nbins)
GROUP BY nbins ORDER BY nbins;
SELECT spanStats(s) = spanStats(s, 100)
FROM (SELECT span(g, g + 1 + g % 7) FROM generate_series(1, 1000) g) t(s);

-- NULL values are not counted
SELECT spanStats(s) IS NULL FROM (VALUES (NULL::intspan), (NULL)) t(s);
SELECT spanStats(s) IS NULL FROM (VALUES (intspan '[1, 3)')) t(s) WHERE false;
SELECT spanStats(s) = (SELECT spanStats(s) FROM (VALUES (intspan '[1, 3)'),
  ('[5, 6)')) u(s))
FROM (VALUES (intspan '[1, 3)'), (NULL), ('[5, 6)')) t(s);

-- The statistics of a single span have no histogram
SELECT intspanStatsBounds(spanStats(s)), spanStatsLengths(spanStats(s)),
  spanStatsSel(spanStats(s), '&&', intspan '[1, 3)') BETWEEN 0 AND 1
FROM (VALUES (intspan '[1, 3)')) t(s);

-- The statistics in groups and in a window
SELECT k, count(*), spanStats(s) = (SELECT spanStats(span(h, h + 5))
  FROM generate_series(1, 300) h WHERE h % 3 = k) AS same
FROM (SELECT g % 3, span(g, g + 5) FROM generate_series(1, 300) g) t(k, s)
GROUP BY k ORDER BY k;
SELECT i, array_length(intspanStatsBounds(spanStats(s) OVER (ORDER BY i)), 1)
FROM (SELECT g, span(g, g + 5) FROM generate_series(1, 5) g) t(i, s)
ORDER BY i;

-- The estimates are near to the number of spans an operator keeps
CREATE TABLE tbl_span_stats AS
SELECT span(t, t + interval '1 hour' * (1 + (g * 7919) % 720)) AS s
FROM (SELECT g, timestamptz '2001-01-01' + interval '1 hour' * ((g * 3571) % 8760)
  AS t FROM generate_series(1, 20000) g) x;
SELECT o.op, o.kept, spanStatsSel(stats, o.op, c) * 20000 / o.kept
  BETWEEN 0.8 AND 1.25 AS within_a_quarter
FROM (SELECT tstzspan '[2001-04-01, 2001-04-15]') w(c),
  LATERAL (SELECT spanStats(s) AS stats, count(*) FILTER (WHERE s && c) AS n1,
    count(*) FILTER (WHERE s @> c) AS n2, count(*) FILTER (WHERE s <@ c) AS n3,
    count(*) FILTER (WHERE s <<# c) AS n4, count(*) FILTER (WHERE s &<# c) AS n5,
    count(*) FILTER (WHERE s #>> c) AS n6, count(*) FILTER (WHERE s #&> c) AS n7
    FROM tbl_span_stats) t,
  LATERAL (VALUES ('&&', n1), ('@>', n2), ('<@', n3), ('<<#', n4), ('&<#', n5),
    ('#>>', n6), ('#&>', n7)) o(op, kept)
ORDER BY o.op COLLATE "C";

-- The estimate of a join
WITH sample AS (SELECT s FROM tbl_span_stats ORDER BY md5(s::text) LIMIT 1000),
  stats AS (SELECT spanStats(s) AS st FROM sample),
  pairs AS (SELECT avg((a.s && b.s)::int) AS n1, avg((a.s <<# b.s)::int) AS n2
    FROM sample a, sample b)
SELECT j.op, abs(spanStatsJoinsel(st, j.op, st) - j.kept) <= 0.02
  AS within_two_percent
FROM stats, pairs, LATERAL (VALUES ('&&', n1), ('<<#', n2)) j(op, kept)
ORDER BY j.op COLLATE "C";

-- Parallel workers build the same statistics
CREATE TEMP TABLE tbl_span_stats_serial AS
SELECT spanStats(s) AS stats FROM tbl_span_stats;
SET parallel_setup_cost = 0;
SET parallel_tuple_cost = 0;
SET min_parallel_table_scan_size = 0;
SET max_parallel_workers_per_gather = 2;
ALTER TABLE tbl_span_stats SET (parallel_workers = 2);
EXPLAIN (COSTS OFF) SELECT spanStats(s) FROM tbl_span_stats;
SELECT p.stats = q.stats FROM tbl_span_stats_serial q,
  (SELECT spanStats(s) AS stats FROM tbl_span_stats) p;
RESET parallel_setup_cost;
RESET parallel_tuple_cost;
RESET min_parallel_table_scan_size;
RESET max_parallel_workers_per_gather;
DROP TABLE tbl_span_stats_serial;
DROP TABLE tbl_span_stats;

-- The examples of the manual
WITH periods(p) AS (
  SELECT span(t, t + interval '1 day')
  FROM generate_series(timestamptz '2001-01-01', '2001-12-31', '1 day') t )
SELECT round(spanStatsSel(spanStats(p), '&&',
    tstzspan '[2001-02-01, 2001-03-01]')::numeric, 3) AS estimate,
  round(avg((p && tstzspan '[2001-02-01, 2001-03-01]')::int), 3) AS fraction
FROM periods;
WITH spans(s) AS (SELECT span(g, g + 1 + g % 5) FROM generate_series(1, 100) g)
SELECT intspanStatsBounds(spanStats(s, 4)) AS bounds,
  spanStatsLengths(spanStats(s, 4)) AS lengths
FROM spans;

/* Errors */
SELECT spanStats(s, 0) FROM (VALUES (intspan '[1, 3)')) t(s);
SELECT tstzspanStatsBounds(spanStats(s))
FROM (VALUES (intspan '[1, 3)'), ('[5, 6)')) t(s);
SELECT spanStatsSel(spanStats(s), '&&', tstzspan '[2001-01-01, 2001-01-02]')
FROM (VALUES (intspan '[1, 3)'), ('[5, 6)')) t(s);
SELECT spanStatsSel(spanStats(s), 'abc', intspan '[1, 3)')
FROM (VALUES (intspan '[1, 3)'), ('[5, 6)')) t(s);
SELECT spanStatsLengths('\x0102');

-------------------------------------------------------------------------------
