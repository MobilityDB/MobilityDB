-------------------------------------------------------------------------------
-- Statistics of spatial and spatiotemporal values: the aggregates, the
-- accessors, and the estimates
-------------------------------------------------------------------------------

-- Trips that start on a grid of 100 x 100 units and go 1 to 5 units east
-- during 1 to 24 hours
CREATE TABLE tbl_tspatial_stats AS
SELECT tgeompointSeq(ARRAY[
    tgeompoint(ST_Point(x, y, 3812), t),
    tgeompoint(ST_Point(x + 1 + g % 5, y, 3812),
      t + interval '1 hour' * (1 + g % 24))]) AS temp,
  ST_MakeLine(ST_Point(x, y, 3812), ST_Point(x + 1 + g % 5, y, 3812)) AS geom
FROM (SELECT g, (g * 7919) % 100 AS x, (g * 104729 / 100) % 100 AS y,
  timestamptz '2001-01-01' + interval '1 hour' * ((g * 3571) % 8760) AS t
  FROM generate_series(1, 10000) g) v;

-- The values of the cells sum the boxes, and the cells cover their extent
SELECT count(*) > 1 AS cells, round(sum(value)) AS boxes,
  (SELECT extent(temp) FROM tbl_tspatial_stats)::box2d @
    extent(cell)::box2d AS covered
FROM tspatialStatsHistogram(
  (SELECT tspatialStats(temp) FROM tbl_tspatial_stats));

-- The time of the values
SELECT array_length(tstzspanStatsBounds(temporalStatsTime(s)), 1) AS bounds,
  array_length(spanStatsLengths(temporalStatsTime(s)), 1) AS lengths
FROM (SELECT temporalStats(temp) FROM tbl_tspatial_stats) t(s);

-- The estimates are near to the number of values that the operator keeps
SELECT i, o.op, o.kept, tspatialStatsSel(space, time, o.op, box) * 10000 /
  o.kept BETWEEN 0.7 AND 1.4 AS near
FROM (VALUES
  (1, stbox 'SRID=3812;STBOX X((20,20),(60,60))'),
  (2, stbox 'SRID=3812;STBOX XT(((20,20),(60,60)),[2001-03-01, 2001-07-01])'),
  (3, stbox 'SRID=3812;STBOX T([2001-03-01, 2001-07-01])')) b(i, box),
  (SELECT tspatialStats(temp), temporalStats(temp) FROM tbl_tspatial_stats)
    s(space, time),
  LATERAL (SELECT '&&', count(*) FROM tbl_tspatial_stats WHERE temp && box
    UNION ALL
    SELECT '<<', count(*) FROM tbl_tspatial_stats
    WHERE i < 3 AND temp << box
    UNION ALL
    SELECT '<<#', count(*) FROM tbl_tspatial_stats
    WHERE i > 1 AND temp <<# box) o(op, kept)
WHERE o.kept > 0
ORDER BY i, o.op COLLATE "C";
SELECT kept, geoStatsSel(stats, '&&', box) * 10000 / kept
  BETWEEN 0.7 AND 1.4 AS near
FROM (VALUES (stbox 'SRID=3812;STBOX X((20,20),(60,60))')) b(box),
  (SELECT geoStats(geom) FROM tbl_tspatial_stats) s(stats),
  LATERAL (SELECT count(*) FROM tbl_tspatial_stats WHERE temp && box) o(kept);

-- The estimates of a join lie between 0 and 1 and grow with the operands
SELECT tspatialStatsJoinsel(space, time, '&&', space, time) > 0 AS positive,
  tspatialStatsJoinsel(space, time, '&&', space, time) <
    geoStatsJoinsel(geo, '&&', geo) AS time_reduces,
  geoStatsJoinsel(geo, '&&', geo) <= 1 AS fraction
FROM (SELECT tspatialStats(temp), temporalStats(temp), geoStats(geom)
  FROM tbl_tspatial_stats) s(space, time, geo);

-- Parallel workers build statistics of the same values
SET parallel_setup_cost = 0;
SET parallel_tuple_cost = 0;
SET min_parallel_table_scan_size = 0;
SET max_parallel_workers_per_gather = 2;
ALTER TABLE tbl_tspatial_stats SET (parallel_workers = 2);
EXPLAIN (COSTS OFF) SELECT tspatialStats(temp) FROM tbl_tspatial_stats;
SELECT round(sum(value)) AS boxes
FROM tspatialStatsHistogram(
  (SELECT tspatialStats(temp) FROM tbl_tspatial_stats));
RESET parallel_setup_cost;
RESET parallel_tuple_cost;
RESET min_parallel_table_scan_size;
RESET max_parallel_workers_per_gather;
DROP TABLE tbl_tspatial_stats;

-- A geometry that is not finite is not in the histogram and is counted
CREATE TABLE tbl_geo_stats AS
SELECT ST_Point(i % 100, i / 100) AS g FROM generate_series(0, 9999) i;
INSERT INTO tbl_geo_stats VALUES (ST_Point('Infinity', 1)), ('Point empty');
SELECT geoStats(g) AS serial FROM tbl_geo_stats \gset
SELECT count(*) > 0 AS cells, round(sum(value)) AS boxes
FROM geoStatsHistogram(:'serial');
SET parallel_setup_cost = 0;
SET parallel_tuple_cost = 0;
SET min_parallel_table_scan_size = 0;
SET max_parallel_workers_per_gather = 2;
ALTER TABLE tbl_geo_stats SET (parallel_workers = 2);
EXPLAIN (COSTS OFF) SELECT geoStats(g) FROM tbl_geo_stats;
SELECT round(sum(value)) AS boxes
FROM geoStatsHistogram((SELECT geoStats(g) FROM tbl_geo_stats));
RESET parallel_setup_cost;
RESET parallel_tuple_cost;
RESET min_parallel_table_scan_size;
RESET max_parallel_workers_per_gather;
DROP TABLE tbl_geo_stats;

-- NULL values are not counted
SELECT tspatialStats(temp) IS NULL, temporalStats(temp) IS NULL
FROM (VALUES (NULL::tgeompoint)) t(temp);
SELECT geoStats(g) IS NULL FROM (VALUES (NULL::geometry)) t(g);

-- The examples of the manual
WITH points(temp) AS (
  SELECT tgeompoint(ST_Point(x, y), timestamptz '2001-01-01' + x * interval '1 day')
  FROM generate_series(1, 30) x, generate_series(1, 30) y ),
  stats(space, time) AS (SELECT tspatialStats(temp), temporalStats(temp) FROM points)
SELECT round(tspatialStatsSel(space, time, '&&',
  stbox 'STBOX X((1,1),(15,15))')::numeric, 2) AS estimate
FROM stats;
WITH points(temp) AS (
  SELECT tgeompoint(ST_Point(x, y), timestamptz '2001-01-01')
  FROM generate_series(1, 30) x, generate_series(1, 30) y )
SELECT count(*) AS cells, round(sum(value)) AS boxes
FROM tspatialStatsHistogram((SELECT tspatialStats(temp) FROM points));

/* Errors */
SELECT tspatialStats(temp) FROM (VALUES
  (tgeompoint 'SRID=3812;Point(1 1)@2001-01-01'),
  ('SRID=4326;Point(1 1)@2001-01-01')) t(temp);
SELECT geoStats(g, -1) FROM (VALUES (geometry 'Point(1 1)')) t(g);
SELECT tspatialStatsHistogram(temporalStats(temp)) FROM (VALUES
  (tgeompoint 'Point(1 1)@2001-01-01')) t(temp);
SELECT tspatialStatsHistogram(geoStats(g))
FROM (VALUES (geometry 'Point(1 1)')) t(g);
SELECT geoStatsHistogram(tspatialStats(temp)) FROM (VALUES
  (tgeompoint 'Point(1 1)@2001-01-01')) t(temp);
SELECT geoStatsSel(geoStats(g), 'abc', stbox 'STBOX X((1,1),(2,2))')
FROM (VALUES (geometry 'Point(1 1)'), ('Point(2 2)')) t(g);

-------------------------------------------------------------------------------
