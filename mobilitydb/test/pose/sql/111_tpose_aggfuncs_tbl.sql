-------------------------------------------------------------------------------

-- The statistics of the values: every value is counted in the time, and the box
-- of the cells of the histogram meets the values
SELECT array_length(tstzspanStatsBounds(temporalStatsTime(time)), 1) > 1
    AS time, c.boxes BETWEEN 1 AND n + 0.5 AS space,
  tspatialStatsSel(space, time, '&&', c.box) BETWEEN 0.9 AND 1 AS meets
FROM (SELECT tspatialStats(temp), temporalStats(temp), count(temp) FROM tbl_tpose2d)
    s(space, time, n),
  LATERAL (SELECT extent(cell), sum(value) FROM tspatialStatsHistogram(space))
    c(box, boxes);
SELECT array_length(tstzspanStatsBounds(temporalStatsTime(time)), 1) > 1
    AS time, c.boxes BETWEEN 1 AND n + 0.5 AS space,
  tspatialStatsSel(space, time, '&&', c.box) BETWEEN 0.9 AND 1 AS meets
FROM (SELECT tspatialStats(temp), temporalStats(temp), count(temp) FROM tbl_tpose3d)
    s(space, time, n),
  LATERAL (SELECT extent(cell), sum(value) FROM tspatialStatsHistogram(space))
    c(box, boxes);

-------------------------------------------------------------------------------
