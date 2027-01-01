-------------------------------------------------------------------------------

-- The statistics of the values
SELECT array_length(tstzspanStatsBounds(temporalStatsTime(
  temporalStats(temp))), 1) > 1 AS time
FROM tbl_tjsonb;

-------------------------------------------------------------------------------
