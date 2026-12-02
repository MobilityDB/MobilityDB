SELECT extent(temp) FROM (VALUES
(NULL::tstzset),(NULL::tstzset)) t(temp);
SELECT extent(temp) FROM (VALUES
(NULL::tstzset),('{2001-01-01}'::tstzset)) t(temp);
SELECT extent(temp) FROM (VALUES
('{2001-01-01}'::tstzset),(NULL::tstzset)) t(temp);

SELECT extent(temp) FROM (VALUES
(NULL::tstzspan),(NULL::tstzspan)) t(temp);
SELECT extent(temp) FROM (VALUES
(NULL::tstzspan),('[2001-01-01, 2001-01-02]'::tstzspan)) t(temp);
SELECT extent(temp) FROM (VALUES
('[2001-01-01, 2001-01-02]'::tstzspan),(NULL::tstzspan)) t(temp);

SELECT extent(temp) FROM (VALUES
(NULL::tstzspanset),(NULL::tstzspanset)) t(temp);
SELECT extent(temp) FROM (VALUES
(NULL::tstzspanset),('{[2001-01-01, 2001-01-02]}'::tstzspanset)) t(temp);
SELECT extent(temp) FROM (VALUES
('{[2001-01-01, 2001-01-02]}'::tstzspanset),(NULL::tstzspanset)) t(temp);

SELECT extent(t) FROM tbl_timestamptz;
SELECT extent(t) FROM tbl_tstzset;
SELECT extent(t) FROM tbl_tstzspan;
SELECT extent(t) FROM tbl_tstzspanset;

SELECT numValues(setUnion(t)) from tbl_tstzset_big;
SELECT extent(temp::tstzspan) FROM tbl_tfloat_big;
SELECT numSpans(spanUnion(temp::tstzspan)) from tbl_tfloat_big;

-------------------------------------------------------------------------------

-- NULL
SELECT extent(NULL::int) FROM generate_series(1,10);
SELECT extent(NULL::bigint) FROM generate_series(1,10);
SELECT extent(NULL::float) FROM generate_series(1,10);
SELECT extent(NULL::timestamptz) FROM generate_series(1,10);

SELECT extent(NULL::intset) FROM generate_series(1,10);
SELECT extent(NULL::bigintset) FROM generate_series(1,10);
SELECT extent(NULL::floatset) FROM generate_series(1,10);
SELECT extent(NULL::tstzset) FROM generate_series(1,10);

SELECT extent(NULL::intspan) FROM generate_series(1,10);
SELECT extent(NULL::bigintspan) FROM generate_series(1,10);
SELECT extent(NULL::floatspan) FROM generate_series(1,10);
SELECT extent(NULL::tstzspan) FROM generate_series(1,10);

SELECT extent(NULL::intspanset) FROM generate_series(1,10);
SELECT extent(NULL::bigintspanset) FROM generate_series(1,10);
SELECT extent(NULL::floatspanset) FROM generate_series(1,10);
SELECT extent(NULL::tstzspanset) FROM generate_series(1,10);

-------------------------------------------------------------------------------

SELECT tcount(temp) FROM (VALUES
(NULL::tstzset),(NULL::tstzset)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::tstzset),('{2001-01-01}'::tstzset)) t(temp);
SELECT tcount(temp) FROM (VALUES
('{2001-01-01}'::tstzset),(NULL::tstzset)) t(temp);

SELECT tcount(temp) FROM (VALUES
(NULL::tstzspan),(NULL::tstzspan)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::tstzspan),('[2001-01-01, 2001-01-02]'::tstzspan)) t(temp);
SELECT tcount(temp) FROM (VALUES
('[2001-01-01, 2001-01-02]'::tstzspan),(NULL::tstzspan)) t(temp);

SELECT tcount(temp) FROM (VALUES
(NULL::tstzspanset),(NULL::tstzspanset)) t(temp);
SELECT tcount(temp) FROM (VALUES
(NULL::tstzspanset),('{[2001-01-01, 2001-01-02]}'::tstzspanset)) t(temp);
SELECT tcount(temp) FROM (VALUES
('{[2001-01-01, 2001-01-02]}'::tstzspanset),(NULL::tstzspanset)) t(temp);

SELECT numInstants(tcount(t)) FROM tbl_timestamptz;
SELECT numInstants(tcount(t)) FROM tbl_tstzset;
SELECT numInstants(tcount(t)) FROM tbl_tstzspan;
SELECT numInstants(tcount(t)) FROM tbl_tstzspanset;

-------------------------------------------------------------------------------

SELECT setUnion(temp) FROM (VALUES
(NULL::tstzset),(NULL::tstzset)) t(temp);
SELECT setUnion(temp) FROM (VALUES
(NULL::tstzset),('{2001-01-01}'::tstzset)) t(temp);
SELECT setUnion(temp) FROM (VALUES
('{2001-01-01}'::tstzset),(NULL::tstzset)) t(temp);

SELECT spanUnion(temp) FROM (VALUES
(NULL::tstzspan),(NULL::tstzspan)) t(temp);
SELECT spanUnion(temp) FROM (VALUES
(NULL::tstzspan),('[2001-01-01, 2001-01-02]'::tstzspan)) t(temp);
SELECT spanUnion(temp) FROM (VALUES
('[2001-01-01, 2001-01-02]'::tstzspan),(NULL::tstzspan)) t(temp);

SELECT spansetUnion(temp) FROM (VALUES
(NULL::tstzspanset),(NULL::tstzspanset)) t(temp);
SELECT spansetUnion(temp) FROM (VALUES
(NULL::tstzspanset),('{[2001-01-01, 2001-01-02]}'::tstzspanset)) t(temp);
SELECT spansetUnion(temp) FROM (VALUES
('{[2001-01-01, 2001-01-02]}'::tstzspanset),(NULL::tstzspanset)) t(temp);

-------------------------------------------------------------------------------

SELECT setUnion(temp) FROM (VALUES
('{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}'::tstzset),
('{2001-01-02, 2001-01-06}'::tstzset)) t(temp);

SELECT spanUnion(temp) FROM (VALUES
('[2001-01-01, 2001-01-03]'::tstzspan),
('[2001-01-02, 2001-01-06]'::tstzspan)) t(temp);

SELECT spansetUnion(temp) FROM (VALUES
('{[2001-01-01, 2001-01-03]}'::tstzspanset),
('{[2001-01-02, 2001-01-06]}'::tstzspanset)) t(temp);

WITH Temp(t) AS (
  SELECT tstzset '{2001-01-01}' UNION
  SELECT tstzset '{2001-01-01, 2001-01-02, 2001-01-04}'
)
SELECT setUnion(t) FROM Temp;

WITH Temp(t) AS (
  SELECT set(array_agg(t))
  FROM generate_series(timestamp '2001-01-01 00:00', timestamp '2001-01-01 00:30', interval '1 sec') t
  UNION
  SELECT set(array_agg(t))
  FROM generate_series(timestamp '2001-01-01 00:15', timestamp '2001-01-01 00:45', interval '1 sec') t
)
SELECT startValue(setUnion(t)) FROM Temp;

-------------------------------------------------------------------------------

SELECT numValues(setUnion(t)) FROM tbl_timestamptz;
SELECT numValues(setUnion(t)) FROM tbl_tstzset;
SELECT numSpans(spanUnion(t)) FROM tbl_tstzspan;
SELECT numSpans(spansetUnion(t)) FROM tbl_tstzspanset;

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The combine function answers what the aggregate answers
--
-- A COMBINEFUNC is reached only by a parallel plan, and which rows a worker
-- receives is not controllable, so a parallel query cannot state a
-- deterministic expected output. The function is therefore called directly,
-- which is what makes these the first cases to reach it at all.
-------------------------------------------------------------------------------

SELECT extentCombine(intspan '[1,3)', intspan '[5,7)');
SELECT extentCombine(bigintspan '[1,3)', bigintspan '[5,7)');
SELECT extentCombine(floatspan '[1.5,3.5)', floatspan '[5.5,7.5)');
SELECT extentCombine(datespan '[2001-01-01,2001-01-03)',
  datespan '[2001-01-05,2001-01-07)');
SELECT extentCombine(tstzspan '[2001-01-01,2001-01-03)',
  tstzspan '[2001-01-05,2001-01-07)');
-- A null state on either side leaves the other untouched
SELECT extentCombine(NULL::intspan, intspan '[5,7)');
SELECT extentCombine(intspan '[1,3)', NULL::intspan);
SELECT extentCombine(NULL::intspan, NULL::intspan);

-------------------------------------------------------------------------------
-- A direct call expands a copy of the span it is given
DROP TABLE IF EXISTS tbl_extent_state;
CREATE TEMP TABLE tbl_extent_state(s intspan, s0 intspan);
INSERT INTO tbl_extent_state VALUES (intspan '[1, 3]', intspan '[1, 3]');
SELECT extentTransition(s, intspan '[10, 20]'), extentTransition(s, 30),
  extentTransition(s, intset '{40}'),
  extentTransition(s, intspanset '{[50, 60]}'),
  extentCombine(s, intspan '[70, 80]')
FROM tbl_extent_state;
SELECT s = s0 FROM tbl_extent_state;
DROP TABLE tbl_extent_state;

-------------------------------------------------------------------------------
-- A hashed aggregate on the inner side of a nested loop is rescanned with
-- unchanged parameters: it keeps its hash table and finalizes the same states
-- again, so the final function must leave its state intact. The filter on
-- tbl_rescan_outer is estimated at one row, which puts the aggregate inside
DROP TABLE IF EXISTS tbl_rescan_inner, tbl_rescan_outer;
CREATE TEMP TABLE tbl_rescan_inner AS
SELECT g % 500 AS k, date '2020-01-01' + (g % 3000) AS d
FROM generate_series(1, 50000) g;
CREATE TEMP TABLE tbl_rescan_outer AS SELECT g AS k FROM generate_series(1, 100) g;
ANALYZE tbl_rescan_inner;
ANALYZE tbl_rescan_outer;
SET enable_hashjoin = off;
SET enable_mergejoin = off;
EXPLAIN (COSTS OFF) SELECT count(*) FROM tbl_rescan_outer o
JOIN (SELECT k, setUnion(d) AS ds FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(numValues(a.ds)) FROM tbl_rescan_outer o
JOIN (SELECT k, setUnion(d) AS ds FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(numValues(a.ts)) FROM tbl_rescan_outer o
JOIN (SELECT k, setUnion(d::timestamptz) AS ts FROM tbl_rescan_inner GROUP BY k) a
  ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(numSpans(a.ss)) FROM tbl_rescan_outer o
JOIN (SELECT k, spanUnion(span(d, d + 1)) AS ss FROM tbl_rescan_inner GROUP BY k) a
  ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
RESET enable_hashjoin;
RESET enable_mergejoin;
DROP TABLE tbl_rescan_inner, tbl_rescan_outer;

-------------------------------------------------------------------------------
