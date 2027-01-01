-------------------------------------------------------------------------------

SELECT asText(tcentroid(temp)) FROM (VALUES
(NULL::tgeompoint),('Point(1 1)@2001-01-01'::tgeompoint),(NULL::tgeompoint)) t(temp);

SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02)'),
  (tgeompoint '[Point(3 3)@2001-01-03, Point(4 4)@2001-01-04)'),
  (tgeompoint '[Point(2 2)@2001-01-02, Point(3 3)@2001-01-03)')) t(temp);
SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02)'),
  (tgeompoint '[Point(3 3 3)@2001-01-03, Point(4 4 4)@2001-01-04)'),
  (tgeompoint '[Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03)')) t(temp);

SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint '[Point(1e308 1)@2001-01-01, Point(1e308 1)@2001-01-02]'),
  ('[Point(1e308 3)@2001-01-01, Point(1e308 3)@2001-01-02]')) t(temp);
/* Errors */
SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint 'Point(0 0)@2001-01-01'),
  (tgeompoint 'srid=5676;Point(1 1)@2001-01-01'),
  ('Point(2 2)@2001-01-01')) t(temp);
SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint 'Point(0 0)@2001-01-01'),
  (tgeompoint 'Point(1 1)@2001-01-01'),
  ('Point(2 2 2)@2001-01-01')) t(temp);
SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint 'Point(0 0)@2001-01-01'),
  (tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}'),
  ('Point(2 2 2)@2001-01-01')) t(temp);
SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint 'Point(0 0)@2001-01-01'),
  (tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]'),
  ('Point(2 2 2)@2001-01-01')) t(temp);
SELECT asText(tcentroid(temp)) FROM (VALUES
  (tgeompoint '[Point(0 0)@2001-01-01]'),
  (tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]'),
  ('Point(2 2 2)@2001-01-01')) t(temp);

-------------------------------------------------------------------------------

SELECT extent(temp) FROM (VALUES
(NULL::tgeompoint),('Point(1 1)@2001-01-01'::tgeompoint),(NULL::tgeompoint)) t(temp);

SELECT extent(temp) FROM (VALUES
  (tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02)'),
  (tgeompoint '[Point(3 3)@2001-01-03, Point(4 4)@2001-01-04)'),
  (tgeompoint '[Point(2 2)@2001-01-02, Point(3 3)@2001-01-03)')) t(temp);
SELECT round(extent(temp), 13) FROM (VALUES
  (tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02)'),
  (tgeogpoint '[Point(3 3 3)@2001-01-03, Point(4 4 4)@2001-01-04)'),
  (tgeogpoint '[Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03)')) t(temp);

/* Errors */
SELECT extent(temp) FROM (VALUES
  (tgeompoint 'Point(1 1 1)@2001-01-01'),
  (tgeompoint 'Point(1 1)@2001-01-01')) t(temp);

-------------------------------------------------------------------------------

WITH temp(inst) AS (
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(3 3)@2001-01-03' UNION
  SELECT tgeompoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeompoint 'Point(5 5)@2001-01-05'  )
SELECT asText(appendInstant(inst ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(3 3)@2001-01-03' UNION
  SELECT tgeompoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeompoint 'Point(5 5)@2001-01-05'  )
SELECT asText(appendInstant(inst ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tgeogpoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeogpoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeogpoint 'Point(3 3)@2001-01-03' UNION
  SELECT tgeogpoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeogpoint 'Point(5 5)@2001-01-05' )
SELECT asText(appendInstant(inst ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tgeompoint(ST_Point(extract(day from d)::int % 2, extract(day from d)::int % 2), d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendInstant(inst ORDER BY inst)) FROM temp;

-- The box of a sequence the aggregate grows holds the geodesic from (0 60) to
-- (90 60), which passes north of latitude 60
WITH temp(inst) AS (
  SELECT tgeogpoint 'Point(0 0)@2001-01-01' UNION
  SELECT tgeogpoint 'Point(0 60)@2001-01-02' UNION
  SELECT tgeogpoint 'Point(90 60)@2001-01-04' )
SELECT stbox(appendInstant(inst ORDER BY inst)),
  stbox(appendInstant(inst ORDER BY inst)) = stbox(tgeogpoint
    '[Point(0 0)@2001-01-01, Point(0 60)@2001-01-02, Point(90 60)@2001-01-04]')
FROM temp;

/* Errors */
WITH temp(inst) AS (
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(3 3)@2001-01-03' UNION
  SELECT tgeompoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeompoint 'Point(5 5)@2001-01-05'  )
SELECT asText(appendInstant(inst ORDER BY inst)) FROM temp;

-------------------------------------------------------------------------------

WITH temp(inst) AS (
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(3 3)@2001-01-03' UNION
  SELECT tgeompoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeompoint 'Point(5 5)@2001-01-05' )
SELECT asText(appendInstant(inst ORDER BY inst, 'discrete')) FROM temp;

WITH temp(inst) AS (
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(3 3)@2001-01-03' UNION
  SELECT tgeompoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeompoint 'Point(5 5)@2001-01-05' )
SELECT asText(appendInstant(inst ORDER BY inst, 'discrete')) FROM temp;

WITH temp(inst) AS (
  SELECT tgeogpoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeogpoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeogpoint 'Point(3 3)@2001-01-03' UNION
  SELECT tgeogpoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeogpoint 'Point(5 5)@2001-01-05' )
SELECT asText(appendInstant(inst ORDER BY inst, 'discrete')) FROM temp;

WITH temp(inst) AS (
  SELECT tgeompoint(ST_Point(extract(day from d)::int % 2, extract(day from d)::int % 2), d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendInstant(inst ORDER BY inst, 'discrete')) FROM temp;

-------------------------------------------------------------------------------

WITH temp(inst) AS (
  SELECT tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(4 4)@2001-01-04' UNION
  SELECT tgeompoint 'Point(5 5)@2001-01-05' UNION
  SELECT tgeompoint 'Point(7 7)@2001-01-07' )
SELECT asText(appendInstant(inst, NULL, sqrt(2), NULL ORDER BY inst)) FROM temp;

WITH temp(inst) AS (
  SELECT tgeompoint 'Point(1 1 1)@2001-01-01' UNION
  SELECT tgeompoint 'Point(2 2 2)@2001-01-02' UNION
  SELECT tgeompoint 'Point(2 2 2)@2001-01-04' UNION
  SELECT tgeompoint 'Point(5 5 5)@2001-01-05' UNION
  SELECT tgeompoint 'Point(7 7 7)@2001-01-07' )
SELECT asText(appendInstant(inst, NULL, sqrt(3), '1 day' ORDER BY inst)) FROM temp;

-------------------------------------------------------------------------------

WITH temp1(k, inst) AS (
  SELECT 1, tgeompoint 'Point(1 1)@2001-01-01' UNION
  SELECT 2, tgeompoint 'Point(2 2)@2001-01-02' UNION
  SELECT 3, tgeompoint 'Point(3 3)@2001-01-03' UNION
  SELECT 4, tgeompoint 'Point(4 4)@2001-01-04' UNION
  SELECT 5, tgeompoint 'Point(5 5)@2001-01-05' UNION
  SELECT 6, tgeompoint 'Point(6 6)@2001-01-06' UNION
  SELECT 7, tgeompoint 'Point(7 7)@2001-01-07' UNION
  SELECT 8, tgeompoint 'Point(8 8)@2001-01-08'  ),
temp2(k, seq) AS (
  SELECT k / 3, appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT astext(appendSequence(seq ORDER BY seq)) FROM temp2;

WITH temp1(k, inst) AS (
  SELECT 1, tgeogpoint 'Point(1 1)@2001-01-01' UNION
  SELECT 2, tgeogpoint 'Point(2 2)@2001-01-02' UNION
  SELECT 3, tgeogpoint 'Point(3 3)@2001-01-03' UNION
  SELECT 4, tgeogpoint 'Point(4 4)@2001-01-04' UNION
  SELECT 5, tgeogpoint 'Point(5 5)@2001-01-05' UNION
  SELECT 6, tgeogpoint 'Point(6 6)@2001-01-06' UNION
  SELECT 7, tgeogpoint 'Point(7 7)@2001-01-07' UNION
  SELECT 8, tgeogpoint 'Point(8 8)@2001-01-08'  ),
temp2(seq) AS (
  SELECT appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT astext(appendSequence(seq ORDER BY seq)) FROM temp2;

WITH temp1(k, inst) AS (
  SELECT extract(day from d)::int % 2,
    tgeompoint(ST_Point(extract(day from d)::int % 2,extract(day from d)::int % 2), d)
  FROM generate_series(timestamptz '1900-01-01', '2001-01-10', interval '1 day') AS d ),
temp2(seq) AS (
  SELECT appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT numInstants(appendSequence(seq ORDER BY seq)) FROM temp2;

-------------------------------------------------------------------------------
-- A direct call expands a copy of the box it is given
DROP TABLE IF EXISTS tbl_extent_state;
CREATE TEMP TABLE tbl_extent_state(b stbox, b0 stbox);
INSERT INTO tbl_extent_state VALUES (stbox 'STBOX XT(((1, 1),(2, 2)),[2001-01-01, 2001-01-02])',
  stbox 'STBOX XT(((1, 1),(2, 2)),[2001-01-01, 2001-01-02])');
SELECT extentTransition(b, tgeompoint 'Point(100 100)@2001-02-01'),
  extentTransition(b, stbox 'STBOX XT(((200, 200),(201, 201)),[2001-03-01, 2001-03-02])'),
  extentCombine(b, stbox 'STBOX XT(((300, 300),(301, 301)),[2001-04-01, 2001-04-02])')
FROM tbl_extent_state;
SELECT b = b0 FROM tbl_extent_state;
DROP TABLE tbl_extent_state;

-------------------------------------------------------------------------------
-- A hashed aggregate on the inner side of a nested loop is rescanned with
-- unchanged parameters: it keeps its hash table and finalizes the same states
-- again, so the final function must leave its state intact. The filter on
-- tbl_rescan_outer is estimated at one row, which puts the aggregate inside
DROP TABLE IF EXISTS tbl_rescan_inner, tbl_rescan_outer;
CREATE TEMP TABLE tbl_rescan_inner AS
SELECT g % 50 AS k, tgeompoint(ST_Point(g % 7, g % 11, 4326),
  timestamptz '2001-01-01' + (g % 300) * interval '1 hour') AS tp
FROM generate_series(1, 3000) g;
CREATE TEMP TABLE tbl_rescan_outer AS SELECT g AS k FROM generate_series(1, 20) g;
ANALYZE tbl_rescan_inner;
ANALYZE tbl_rescan_outer;
SET enable_hashjoin = off;
SET enable_mergejoin = off;
EXPLAIN (COSTS OFF) SELECT count(*) FROM tbl_rescan_outer o
JOIN (SELECT k, tCentroid(tp) AS tc FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(numInstants(a.tc)) FROM tbl_rescan_outer o
JOIN (SELECT k, tCentroid(tp) AS tc FROM tbl_rescan_inner GROUP BY k) a ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
RESET enable_hashjoin;
RESET enable_mergejoin;
DROP TABLE tbl_rescan_inner, tbl_rescan_outer;

-- A hashed aggregate calls the final function for a group after it has computed
-- the output of the previous group, here with another function of MobilityDB
EXPLAIN (COSTS OFF) SELECT k, tCentroid(temp), tfloatSeqSetGaps(ARRAY[
  tfloat(k, timestamptz '2001-01-01'), tfloat(k, timestamptz '2001-01-03')], '1 day')
FROM (SELECT k, tgeompoint(ST_Point(k, k), timestamptz '2001-01-01') AS temp FROM generate_series(1, 3) k) t
GROUP BY k;
SELECT count(c), count(s) FROM (SELECT k, tCentroid(temp) AS c, tfloatSeqSetGaps(ARRAY[
  tfloat(k, timestamptz '2001-01-01'), tfloat(k, timestamptz '2001-01-03')], '1 day') AS s
FROM (SELECT k, tgeompoint(ST_Point(k, k), timestamptz '2001-01-01') AS temp FROM generate_series(1, 3) k) t
GROUP BY k) t;

-------------------------------------------------------------------------------
