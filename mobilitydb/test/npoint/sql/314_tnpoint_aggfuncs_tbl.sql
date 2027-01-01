-------------------------------------------------------------------------------

SELECT asText(round(tcentroid(temp), 6)) FROM ( VALUES
  (NULL::tnpoint),
  ('Npoint(1, 0.5)@2001-01-01'),
  ('{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}')) t(temp);
SELECT asText(round(tcentroid(temp), 6)) FROM ( VALUES
  (tnpoint 'Npoint(1, 0.5)@2001-01-01'),
  ('{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}'),
  (NULL)) t(temp);
/* Errors */
SELECT asText(round(tcentroid(temp), 6)) FROM ( VALUES
  (tnpoint '{Npoint(1, 0.3)@2001-01-01, Npoint(1, 0.5)@2001-01-02, Npoint(1, 0.5)@2001-01-03}'),
  ('[Npoint(1, 0.2)@2001-01-01, Npoint(1, 0.4)@2001-01-02, Npoint(1, 0.5)@2001-01-03]')) t(temp);

-------------------------------------------------------------------------------

-- extent(tnpoint): bulk aggregation across the per-subtype tables.
-- round to 10 decimal places to suppress platform floating-point ULP differences
SELECT round(extent(temp), 10) FROM tbl_tnpoint_inst;
SELECT round(extent(temp), 10) FROM tbl_tnpoint_discseq;
SELECT round(extent(temp), 10) FROM tbl_tnpoint_contseq;
SELECT round(extent(temp), 10) FROM tbl_tnpoint_seqset;
SELECT round(extent(temp), 10) FROM tbl_tnpoint;

-- Group-by aggregation (ensures the combine path runs across partial states)
SELECT k%10, round(extent(temp), 10) FROM tbl_tnpoint_inst GROUP BY k%10 ORDER BY k%10;
SELECT k%10, round(extent(temp), 10) FROM tbl_tnpoint GROUP BY k%10 ORDER BY k%10;

-------------------------------------------------------------------------------

SELECT numInstants(tcount(temp)) FROM tbl_tnpoint_inst;
SELECT numInstants(wcount(temp, '1 hour')) FROM tbl_tnpoint_inst;
SELECT numInstants(tcentroid(temp)) FROM tbl_tnpoint_inst;
SELECT k%10, numInstants(tcount(temp)) FROM tbl_tnpoint_inst GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numInstants(wcount(temp, '1 hour')) FROM tbl_tnpoint_inst GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numInstants(tcentroid(temp)) FROM tbl_tnpoint_inst GROUP BY k%10 ORDER BY k%10;

SELECT numInstants(tcount(temp)) FROM tbl_tnpoint_discseq;
SELECT numInstants(wcount(temp, '1 hour')) FROM tbl_tnpoint_discseq;
SELECT numInstants(tcentroid(temp)) FROM tbl_tnpoint_discseq;
SELECT k%10, numInstants(tcount(temp)) FROM tbl_tnpoint_discseq GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numInstants(tcount(temp)) FROM tbl_tnpoint_discseq GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numInstants(tcentroid(temp)) FROM tbl_tnpoint_discseq GROUP BY k%10 ORDER BY k%10;

SELECT numSequences(tcount(temp)) FROM tbl_tnpoint_contseq;
SELECT numSequences(wcount(temp, '1 hour')) FROM tbl_tnpoint_contseq;
SELECT numSequences(tcentroid(temp)) FROM tbl_tnpoint_contseq;
SELECT k%10, numSequences(tcount(temp)) FROM tbl_tnpoint_contseq GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numSequences(wcount(temp, '1 hour')) FROM tbl_tnpoint_contseq GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numSequences(tcentroid(temp)) FROM tbl_tnpoint_contseq GROUP BY k%10 ORDER BY k%10;

SELECT numSequences(tcount(temp)) FROM tbl_tnpoint_seqset;
SELECT numSequences(wcount(temp, '1 hour')) FROM tbl_tnpoint_seqset;
SELECT numSequences(tcentroid(temp)) FROM tbl_tnpoint_seqset;
SELECT k%10, numSequences(tcount(temp)) FROM tbl_tnpoint_seqset GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numSequences(wcount(temp, '1 hour')) FROM tbl_tnpoint_seqset GROUP BY k%10 ORDER BY k%10;
SELECT k%10, numSequences(tcentroid(temp)) FROM tbl_tnpoint_seqset GROUP BY k%10 ORDER BY k%10;

-------------------------------------------------------------------------------

WITH temp(inst) AS (
  SELECT tnpoint 'Npoint(1, 0.1)@2001-01-01' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT tnpoint 'Npoint(1, 0.3)@2001-01-03' UNION
  SELECT tnpoint 'Npoint(1, 0.4)@2001-01-04' UNION
  SELECT tnpoint 'Npoint(1, 0.5)@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tnpoint 'Npoint(1, 0.1)@2001-01-01' UNION
  SELECT tnpoint 'Npoint(1, 0.1)@2001-01-01' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT tnpoint 'Npoint(1, 0.3)@2001-01-03' UNION
  SELECT tnpoint 'Npoint(1, 0.4)@2001-01-04' UNION
  SELECT tnpoint 'Npoint(1, 0.5)@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

-- Currently it does not expand the structure
WITH temp(inst) AS (
  SELECT tnpoint(Npoint(1, abs(extract(epoch from d) / 1.0e9)), d)
  FROM generate_series(timestamptz '1970-01-01', '2001-01-10', interval '1 day') AS d )
SELECT numInstants(appendInstant(inst ORDER BY inst)) FROM temp;

/* Errors */
WITH temp(inst) AS (
  SELECT tnpoint 'Npoint(1, 0.1)@2001-01-01' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-01' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT tnpoint 'Npoint(1, 0.3)@2001-01-03' UNION
  SELECT tnpoint 'Npoint(1, 0.4)@2001-01-04' UNION
  SELECT tnpoint 'Npoint(1, 0.5)@2001-01-05' )
SELECT appendInstant(inst ORDER BY inst) FROM temp;

-------------------------------------------------------------------------------

WITH temp(inst) AS (
  SELECT tnpoint 'Npoint(1, 0.1)@2001-01-01' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT tnpoint 'Npoint(1, 0.4)@2001-01-04' UNION
  SELECT tnpoint 'Npoint(1, 0.5)@2001-01-05' UNION
  SELECT tnpoint 'Npoint(1, 0.7)@2001-01-07' )
SELECT appendInstant(inst, NULL, 10, NULL ORDER BY inst) FROM temp;

WITH temp(inst) AS (
  SELECT tnpoint 'Npoint(1, 0.1)@2001-01-01' UNION
  SELECT tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT tnpoint 'Npoint(1, 0.4)@2001-01-04' UNION
  SELECT tnpoint 'Npoint(1, 0.5)@2001-01-05' UNION
  SELECT tnpoint 'Npoint(1, 0.7)@2001-01-07' )
SELECT appendInstant(inst, 'step', 10, NULL ORDER BY inst) FROM temp;

-------------------------------------------------------------------------------

WITH temp1(k, inst) AS (
  SELECT 1, tnpoint 'Npoint(1, 0.1)@2001-01-01' UNION
  SELECT 2, tnpoint 'Npoint(1, 0.2)@2001-01-02' UNION
  SELECT 3, tnpoint 'Npoint(1, 0.3)@2001-01-03' UNION
  SELECT 4, tnpoint 'Npoint(1, 0.4)@2001-01-04' UNION
  SELECT 5, tnpoint 'Npoint(1, 0.5)@2001-01-05' UNION
  SELECT 6, tnpoint 'Npoint(1, 0.6)@2001-01-06' UNION
  SELECT 7, tnpoint 'Npoint(1, 0.7)@2001-01-07' UNION
  SELECT 8, tnpoint 'Npoint(1, 0.8)@2001-01-08'  ),
temp2(k, seq) AS (
  SELECT k / 3, appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT astext(appendSequence(seq ORDER BY seq)) FROM temp2;

WITH temp1(k, inst) AS (
  SELECT extract(day from d)::int % 2,
    tnpoint(Npoint(1, abs(extract(epoch from d) / 1.0e9)), d)
  FROM generate_series(timestamptz '1970-01-01', '2001-01-10', interval '1 day') AS d ),
temp2(seq) AS (
  SELECT appendInstant(inst ORDER BY inst)
  FROM temp1
  GROUP BY k / 3)
SELECT numInstants(appendSequence(seq ORDER BY seq)) FROM temp2;

-------------------------------------------------------------------------------

-- The statistics of the values: every value is counted in the time, and the box
-- of the cells of the histogram meets the values
SELECT array_length(tstzspanStatsBounds(temporalStatsTime(time)), 1) > 1
    AS time, c.boxes BETWEEN 1 AND n + 0.5 AS space,
  tspatialStatsSel(space, time, '&&', c.box) BETWEEN 0.9 AND 1 AS meets
FROM (SELECT tspatialStats(temp), temporalStats(temp), count(temp) FROM tbl_tnpoint)
    s(space, time, n),
  LATERAL (SELECT extent(cell), sum(value) FROM tspatialStatsHistogram(space))
    c(box, boxes);

-------------------------------------------------------------------------------
