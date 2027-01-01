-- Pin timezone and datestyle so the tfloat text output is identical across
-- all CI environments (Ubuntu UTC, macOS PST, Windows EST, …).
SET timezone = 'UTC';
SET datestyle = 'ISO, MDY';

-- A 3x3 synthetic raster (SRID 4326, 1° pixels) used throughout this file.
-- Row 1 (lat 2–3): pixel values 10, 20, 30  (left → right)
-- Row 2 (lat 1–2): pixel values 40, 50, 60
-- Row 3 (lat 0–1): pixel values 70, 80, 90

-------------------------------------------------------------------------------
-- rasterValue — basic usage
-------------------------------------------------------------------------------

-- Three non-collinear instants, all inside the raster.
-- POINT(0.5 2.5) → pixel(row=1,col=1) = 10
-- POINT(2.5 2.5) → pixel(row=1,col=3) = 30
-- POINT(0.5 0.5) → pixel(row=3,col=1) = 70
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(2.5 2.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]', r)::text AS result
FROM rast;

-- One instant outside the raster extent is silently dropped.
-- POINT(0.5 2.5) → 10; POINT(5.5 5.5) outside → dropped; POINT(0.5 0.5) → 70
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(5.5 5.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]', r)::text AS result
FROM rast;

-- An instant on a nodata pixel is dropped, as one outside the extent is: the
-- band declares -9999 as its nodata value and pixel(row=1,col=2) holds it.
-- POINT(0.5 2.5) → 10; POINT(1.5 2.5) → nodata → dropped; POINT(0.5 0.5) → 70
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999.0::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, -9999.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(1.5 2.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]', r)::text AS result
FROM rast;

-- All instants outside the raster → NULL.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(5.5 5.5)@2001-01-01,
  POINT(6.5 6.5)@2001-01-02]', r)::text AS result
FROM rast;

-- Single-instant trajectory.
-- POINT(1.5 1.5) → pixel(row=2,col=2) = 50 (non-collinear issue does not
-- apply to a single instant; the instant set format {v@t} is returned).
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r)::text AS result
FROM rast;

-- A trajectory that moves between its instants passes over the pixels between
-- them, and their values belong to the answer: the diagonal below crosses
-- pixel(row=2,col=2) = 50 between its two instants, and each value holds until
-- the trip reaches a pixel holding another.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(2.5 0.5)@2001-01-03]', r)::text AS result
FROM rast;

-- The same three positions stated as an instant set say nothing between them,
-- so the answer holds one value per instant.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(0.5 2.5)@2001-01-01,
  POINT(1.5 1.5)@2001-01-02, POINT(2.5 0.5)@2001-01-03}', r)::text AS result
FROM rast;

-- A trip crossing a nodata pixel answers one sequence per visit: the band
-- declares -9999 as its nodata value and pixel(row=1,col=2) holds it.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999.0::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, -9999.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(2.5 2.5)@2001-01-03]', r)::text AS result
FROM rast;

-- A trip reads each value from the instant it reaches the pixel holding it:
-- the row below crosses x = 1 at 14:46:09.230769 and x = 2 at 09:13:50.769230
-- on the next day.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.2 2.5)@2001-01-01,
  POINT(2.8 2.5)@2001-01-03]', r)::text AS result
FROM rast;

-- A trip clipping the corner of a pixel over a short chord holds its value:
-- the step below passes through pixel(row=3,col=1) = 70 between 40 and 80.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.9 1.05)@2001-01-01,
  POINT(1.05 0.9)@2001-01-02]', r)::text AS result
FROM rast;

-- A trip reaches a pixel at the instant a geometric restriction reaches its
-- edge. The trip below moves at 1 m/s from x = 600020 and crosses the column
-- line x = 600300 of a raster with 100 m pixels at 08:04:40 exactly, the
-- instant atGeometry answers for the same line.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(4, 1, 600000.0, 6400200.0, 100.0, -100.0, 0.0, 0.0,
        25832),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1, ARRAY[[-9.0::float4, -10.0::float4, -12.0::float4, -14.0::float4]]
  ) AS r
), trip AS (
  SELECT tgeompoint 'SRID=25832;[POINT(600020 6400150)@2025-01-01 08:00:00+00,
    POINT(600380 6400150)@2025-01-01 08:06:00+00]' AS t
)
SELECT rasterValue(t, r)::text AS result,
  endTimestamp(atGeometry(t, ST_MakeEnvelope(600000, 6400100, 600300, 6400200,
    25832))) AS edge_reached
FROM rast, trip;

-- On a skewed grid the column lines are oblique, and the trip reaches the
-- pixel it enters at the instant it leaves the polygon of the pixel before.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 1, 0.0, 1.0, 1.0, -1.0, 0.5, 0.0, 3857),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1, ARRAY[[1.0::float4, 2.0::float4, 3.0::float4]]
  ) AS r
), trip AS (
  SELECT tgeompoint 'SRID=3857;[POINT(0.3 0.5)@2001-01-01,
    POINT(2.9 0.5)@2001-01-03]' AS t
)
SELECT rasterValue(t, r)::text AS result,
  endTimestamp(atGeometry(t, ST_PixelAsPolygon(r, 1, 1))) AS left_first_pixel
FROM rast, trip;

-- A single segment crossing pixels that alternate between a value and nodata
-- answers one sequence per visit, six here.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(12, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999.0::float8
    ),
    1, 1, 1,
    ARRAY[[1.0::float4, -9999.0::float4, 2.0::float4, -9999.0::float4,
           3.0::float4, -9999.0::float4, 4.0::float4, -9999.0::float4,
           5.0::float4, -9999.0::float4, 6.0::float4, -9999.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 0.5)@2001-01-01,
  POINT(11.5 0.5)@2001-01-12]', r)::text AS result
FROM rast;

-- A position over a nodata pixel answers the nodata value when the caller
-- keeps it, as ST_Value answers it with exclude_nodata_value false, so a trip
-- crossing the nodata pixel(row=1,col=2) answers one sequence rather than
-- one per visit.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999.0::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, -9999.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(0.5 2.5)@2001-01-01,
    POINT(1.5 2.5)@2001-01-02}', r, 1, false)::text AS kept,
  valueAtTimestamp(rasterValue(tgeompoint 'SRID=4326;{POINT(0.5 2.5)@2001-01-01,
    POINT(1.5 2.5)@2001-01-02}', r, 1, false), '2001-01-02') =
    ST_Value(r, 1, ST_Point(1.5, 2.5, 4326), false) AS kept_as_postgis,
  rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
    POINT(2.5 2.5)@2001-01-03]', r, 1, false)::text AS crossed
FROM rast;

-- A position read by bilinear interpolation answers what ST_Value answers with
-- resample bilinear, the name read without regard to case. The four pixels
-- around POINT(0.75 2.25) hold 10, 20, 40 and 50, weighted 9, 3, 3 and 1
-- sixteenths, so it answers 20 where the pixel it falls in holds 10, and
-- those around POINT(1.25 1.75) weighted the other way answer 40 where the
-- pixel it falls in holds 50.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
), trip AS (
  SELECT tgeompoint 'SRID=4326;{POINT(0.75 2.25)@2001-01-01,
    POINT(1.25 1.75)@2001-01-02}' AS t
)
SELECT rasterValue(t, r, 1, true, 'bilinear')::text AS bilinear,
  rasterValue(t, r)::text AS nearest,
  rasterValue(t, r, 1, true, 'BILINEAR') = rasterValue(t, r, 1, true, 'bilinear')
    AS without_case,
  valueAtTimestamp(rasterValue(t, r, 1, true, 'bilinear'), '2001-01-01') =
    ST_Value(r, 1, ST_Point(0.75, 2.25, 4326), true, 'bilinear') AS first_as_postgis,
  valueAtTimestamp(rasterValue(t, r, 1, true, 'bilinear'), '2001-01-02') =
    ST_Value(r, 1, ST_Point(1.25, 1.75, 4326), true, 'bilinear') AS second_as_postgis
FROM rast, trip;

-- A raster loaded as tiles is read along a trip by merging the reads of its
-- tiles: a position lies in a pixel of one tile, so the merge answers the read
-- of the whole raster. The trips run along both diagonals, along a tile edge,
-- out of the raster and back, through tile corners, at their instants alone
-- and to an exclusive upper bound, inside a tile and on a tile edge, over tiles
-- of 1x1 and of 2x2 pixels.
WITH r AS (
  SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0,
    4326), '32BF'::text, 0.0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4, 40.0::float4],
    [50.0::float4, 60.0::float4, 70.0::float4, 80.0::float4],
    [90.0::float4, 100.0::float4, 110.0::float4, 120.0::float4],
    [130.0::float4, 140.0::float4, 150.0::float4, 160.0::float4]]) AS rast
), trips(id, trip) AS (VALUES
  (1, tgeompoint 'SRID=4326;[POINT(0.5 3.5)@2001-01-01, POINT(3.5 0.5)@2001-01-02]'),
  (2, tgeompoint 'SRID=4326;[POINT(0.2 3.7)@2001-01-01, POINT(3.9 3.1)@2001-01-02,
    POINT(3.2 0.3)@2001-01-03]'),
  (3, tgeompoint 'SRID=4326;[POINT(0.5 2.0)@2001-01-01, POINT(3.5 2.0)@2001-01-02]'),
  (4, tgeompoint 'SRID=4326;[POINT(-1 2.5)@2001-01-01, POINT(5 2.5)@2001-01-02]'),
  (5, tgeompoint 'SRID=4326;{POINT(0.5 0.5)@2001-01-01, POINT(2.5 2.5)@2001-01-02,
    POINT(3.5 3.5)@2001-01-03}'),
  (6, tgeompoint 'SRID=4326;[POINT(1.5 3.5)@2001-01-01, POINT(1.5 0.5)@2001-01-02)'),
  (7, tgeompoint 'SRID=4326;[POINT(2 4)@2001-01-01, POINT(4 2)@2001-01-02]'),
  (8, tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01, POINT(2 2.5)@2001-01-02)'),
  (9, tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01, POINT(2 2.5)@2001-01-02]')
), merged AS (
  SELECT id, s, merge(rasterValue(trip, tile)) AS m
  FROM trips, r, (VALUES (1), (2)) AS v(s), ST_Tile(rast, s, s) AS tile
  GROUP BY id, s
), whole AS (
  SELECT id, rasterValue(trip, rast) AS w FROM trips, r
)
SELECT count(*) AS reads, count(*) FILTER (WHERE m = w) AS as_whole
FROM merged JOIN whole USING (id);

-- A trip ending on the edge of a raster under an exclusive upper bound reaches
-- the raster at the instant it excludes, and holds no value of it; under a
-- closed bound it holds the value of the edge pixel at that instant.
WITH r AS (
  SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(1, 1, 0.0, 1.0, 1.0, -1.0, 0.0,
    0.0, 4326), '8BUI'::text, 0, NULL), 1, 1, 1, ARRAY[[2]]::double precision[][]) AS rast
)
SELECT rasterValue(tgeompoint 'SRID=4326;[Point(-0.5 0.5)@2001-01-01,
    Point(0 0.5)@2001-01-02)', rast) AS exclusive_end,
  asText(rasterValue(tgeompoint 'SRID=4326;[Point(-0.5 0.5)@2001-01-01,
    Point(0 0.5)@2001-01-02]', rast)) AS closed_end
FROM r;
SELECT rasterTileValue(tgeompoint 'SRID=4326;[Point(-90 45)@2001-01-01,
    Point(0 45)@2001-01-02)', raquet('\x14141414'::bytea, 2, 2,
    quadbinTileToCell(1, 0, 1), 'uint8')) AS exclusive_end,
  asText(rasterTileValue(tgeompoint 'SRID=4326;[Point(-90 45)@2001-01-01,
    Point(0 45)@2001-01-02]', raquet('\x14141414'::bytea, 2, 2,
    quadbinTileToCell(1, 0, 1), 'uint8'))) AS closed_end;

-- The restrictions read a trip over a Raquet tile and over an array of tiles:
-- the trip crosses from the western tile (value 10) into the eastern one
-- (value 50) at 12:00.
WITH tiles(w, e) AS (
  SELECT raquet('\x0a0a0a0a'::bytea, 2, 2, quadbinTileToCell(0, 0, 1), 'uint8'),
    raquet('\x32323232'::bytea, 2, 2, quadbinTileToCell(1, 0, 1), 'uint8')
), trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-90 45)@2001-01-01, Point(90 45)@2001-01-02]'
)
SELECT asText(atRasterValue(tp, w, floatspan '[0, 20]')) AS at_tile,
  minusRasterValue(tp, w, floatspan '[0, 20]') IS NULL AS minus_tile,
  eRasterValue(tp, e, floatspan '[40, 60]') AS ever_tile,
  aRasterValue(tp, w, floatspan '[40, 60]') AS always_tile,
  asText(atRasterValue(tp, ARRAY[w, e], floatspan '[40, 60]')) AS at_tiles,
  asText(minusRasterValue(tp, ARRAY[w, e], floatspan '[40, 60]')) AS minus_tiles,
  eRasterValue(tp, ARRAY[w, e], floatspan '[40, 60]') AS ever_tiles,
  aRasterValue(tp, ARRAY[w, e], floatspan '[0, 60]') AS always_tiles,
  aRasterValue(tp, ARRAY[w, e], floatspan '[0, 20]') AS not_always_tiles
FROM tiles, trip;
SELECT atRasterValue(tgeompoint 'SRID=4326;Point(0 0)@2001-01-01',
  '{}'::raquet[], floatspan '[0, 1]');

-- A raster series is read through its rows, each raster over the part of the
-- trip within its validity period. The trip crosses from the western pixel
-- into the eastern one at 12:00; the raster valid until 06:00 holds 10 | 20,
-- the one valid after holds 30 | 40, so the trip reads 10, then 30 from 06:00,
-- then 40 from 12:00. The rows are read in the order of their periods,
-- whatever their order in the arrays, and a time within no period reads no
-- value.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0,
    0.0, 0.0, 4326), '8BUI'::text, 0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[10, 20]]::double precision[][]) AS a,
  ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0,
    0.0, 0.0, 4326), '8BUI'::text, 0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[30, 40]]::double precision[][]) AS b),
trip(t) AS (
  SELECT tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]'),
periods(p) AS (
  SELECT ARRAY[tstzspan '[2001-01-01, 2001-01-01 06:00)',
    tstzspan '[2001-01-01 06:00, 2001-01-02]'])
SELECT asText(rasterValue(t, ARRAY[a, b], p)) AS series,
  asText(rasterValue(t, ARRAY[b, a], ARRAY[p[2], p[1]])) AS unordered,
  asText(rasterValue(t, ARRAY[a, b], ARRAY[p[1],
    tstzspan '[2001-01-01 18:00, 2001-01-02]'])) AS gap,
  asText(atRasterValue(t, ARRAY[a, b], p, floatspan '[25, 35]')) AS at_series,
  asText(minusRasterValue(t, ARRAY[a, b], p, floatspan '[25, 35]')) AS minus_series,
  eRasterValue(t, ARRAY[a, b], p, floatspan '[35, 45]') AS ever_series,
  aRasterValue(t, ARRAY[a, b], p, floatspan '[0, 45]') AS always_series,
  aRasterValue(t, ARRAY[a, b], p, floatspan '[0, 35]') AS not_always_series
FROM rast, trip, periods;
-- Periods that overlap would give two values at one time, and the rasters and
-- their periods are paired one to one.
WITH rast AS (
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
    4326), '8BUI'::text, 1::float8, NULL::float8) AS r)
SELECT rasterValue(tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]',
  ARRAY[r, r], ARRAY[tstzspan '[2001-01-01, 2001-01-01 12:00]',
  tstzspan '[2001-01-01 06:00, 2001-01-02]']) FROM rast;
WITH rast AS (
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
    4326), '8BUI'::text, 1::float8, NULL::float8) AS r)
SELECT rasterValue(tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]',
  ARRAY[r, r], ARRAY[tstzspan '[2001-01-01, 2001-01-02]']) FROM rast;
-- Two rasters of one place valid over one period are one tile given twice:
-- read where they hold one value, refused where they hold two.
WITH rast AS (
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
    4326), '8BUI'::text, 7::float8, NULL::float8) AS r7,
  ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
    4326), '8BUI'::text, 9::float8, NULL::float8) AS r9)
SELECT asText(rasterValue(tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]',
  ARRAY[r7, r7], ARRAY[tstzspan '[2001-01-01, 2001-01-02]',
  tstzspan '[2001-01-01, 2001-01-02]'])) AS one_value FROM rast;
WITH rast AS (
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
    4326), '8BUI'::text, 7::float8, NULL::float8) AS r7,
  ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
    4326), '8BUI'::text, 9::float8, NULL::float8) AS r9)
SELECT rasterValue(tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]',
  ARRAY[r7, r9], ARRAY[tstzspan '[2001-01-01, 2001-01-02]',
  tstzspan '[2001-01-01, 2001-01-02]']) FROM rast;
-- A series of Raquet tiles is read the same way: the western tile holds 10
-- until 06:00 and 30 after it, read along a trip within it.
WITH tiles(w10, w30) AS (
  SELECT raquet('\x0a0a0a0a'::bytea, 2, 2, quadbinTileToCell(0, 0, 1), 'uint8'),
    raquet('\x1e1e1e1e'::bytea, 2, 2, quadbinTileToCell(0, 0, 1), 'uint8')
), trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-90 45)@2001-01-01, Point(-10 45)@2001-01-02]'
), periods(p) AS (
  SELECT ARRAY[tstzspan '[2001-01-01, 2001-01-01 06:00)',
    tstzspan '[2001-01-01 06:00, 2001-01-02]'])
SELECT asText(rasterTileValue(tp, ARRAY[w10, w30], p)) AS tile_series,
  asText(atRasterValue(tp, ARRAY[w10, w30], p, floatspan '[25, 35]')) AS at_tiles,
  asText(minusRasterValue(tp, ARRAY[w10, w30], p, floatspan '[25, 35]')) AS minus_tiles,
  eRasterValue(tp, ARRAY[w10, w30], p, floatspan '[0, 15]') AS ever_tiles,
  aRasterValue(tp, ARRAY[w10, w30], p, floatspan '[0, 15]') AS always_tiles
FROM tiles, trip, periods;

-- Tiles valid over successive half-open periods are read along a trip one
-- period at a time and the reads merged: here the trip crosses from one tile
-- into the other at 12:00, where a period also starts.
WITH tiles(quadbin, period, tile) AS (
  SELECT quadbinTileToCell(x, 0, 1), p.period,
    raquet(decode(repeat(lpad(to_hex(p.v + x), 2, '0'), 4), 'hex'), 2, 2,
      quadbinTileToCell(x, 0, 1), 'uint8')
  FROM generate_series(0, 1) x,
    (VALUES (tstzspan '[2001-01-01 00:00:00, 2001-01-01 06:00:00)', 10),
            (tstzspan '[2001-01-01 06:00:00, 2001-01-01 12:00:00)', 30),
            (tstzspan '[2001-01-01 12:00:00, 2001-01-02 00:00:00]', 50)) AS p(period, v)
), trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-90 45)@2001-01-01, Point(90 45)@2001-01-02]'
)
SELECT asText(merge(array_agg(rasterTileValue(atTime(tp, period), tile)
  ORDER BY period, quadbin) FILTER (WHERE rasterTileValue(atTime(tp, period), tile)
  IS NOT NULL))) AS per_period
FROM trip, tiles
WHERE period && timeSpan(tp);

-- The overload of rasterTileValue over a series reads the same tiles and
-- periods in one walk, the tiles of one period read together, and answers the
-- per-period reads merged above.
WITH tiles(quadbin, period, tile) AS (
  SELECT quadbinTileToCell(x, 0, 1), p.period,
    raquet(decode(repeat(lpad(to_hex(p.v + x), 2, '0'), 4), 'hex'), 2, 2,
      quadbinTileToCell(x, 0, 1), 'uint8')
  FROM generate_series(0, 1) x,
    (VALUES (tstzspan '[2001-01-01 00:00:00, 2001-01-01 06:00:00)', 10),
            (tstzspan '[2001-01-01 06:00:00, 2001-01-01 12:00:00)', 30),
            (tstzspan '[2001-01-01 12:00:00, 2001-01-02 00:00:00]', 50)) AS p(period, v)
), trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(-90 45)@2001-01-01, Point(90 45)@2001-01-02]'
), per_period(v) AS (
  SELECT merge(array_agg(rasterTileValue(atTime(tp, period), tile)
    ORDER BY period, quadbin) FILTER (WHERE rasterTileValue(atTime(tp, period),
    tile) IS NOT NULL))
  FROM trip, tiles
  WHERE period && timeSpan(tp)
)
SELECT asText(rasterTileValue(tp, array_agg(tile ORDER BY quadbin DESC),
    array_agg(period ORDER BY quadbin DESC))) AS series,
  rasterTileValue(tp, array_agg(tile), array_agg(period)) = (SELECT v FROM per_period)
    AS series_is_per_period
FROM trip, tiles
GROUP BY tp;

-- The reads of a trip cut at half-open periods, one of them ending where the
-- trip crosses into the next pixel, merge into the read of the whole trip.
WITH r AS (
  SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(4, 1, 0.0, 1.0, 1.0, -1.0, 0.0,
    0.0, 4326), '8BUI'::text, 0, NULL), 1, 1, 1,
    ARRAY[[1, 2, 3, 4]]::double precision[][]) AS rast
), trip(tp) AS (
  SELECT tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(3.5 0.5)@2001-01-04]'
), periods(period) AS (VALUES
  (tstzspan '[2001-01-01, 2001-01-01 12:00:00)'),
  (tstzspan '[2001-01-01 12:00:00, 2001-01-02 12:00:00)'),
  (tstzspan '[2001-01-02 12:00:00, 2001-01-04]'))
SELECT (SELECT merge(array_agg(rasterValue(atTime(tp, period), rast) ORDER BY period))
    FROM periods) = rasterValue(tp, rast) AS periods_as_whole
FROM r, trip;

-- A bilinear value along a trip that moves between its instants is a
-- polynomial of degree two in time over each half-pixel square it crosses.
-- Along a grid axis it is linear, so the answer is the value itself at every
-- instant: the trip runs along the row of pixels 10, 20, 30 at y = 2.25, a
-- quarter pixel below their centres, and reads what ST_Value reads at the
-- positions of eleven instants, between the crossings as well as at them.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
), trip AS (
  SELECT tgeompoint 'SRID=4326;[POINT(0.25 2.25)@2001-01-01,
    POINT(2.75 2.25)@2001-01-11]' AS t
)
SELECT round(rasterValue(t, r, 1, true, 'bilinear'), 6)::text AS along_row,
  bool_and(round(valueAtTimestamp(rasterValue(t, r, 1, true, 'bilinear'),
    ts)::numeric, 6) = round(ST_Value(r, 1, valueAtTimestamp(t, ts), true,
    'bilinear')::numeric, 6)) AS as_postgis
FROM rast, trip, generate_series(timestamptz '2001-01-01',
  '2001-01-11', interval '1 day') ts
GROUP BY r, t;

-- Along the centres of a row whose values 10, 12 and 14 lie on a line, the
-- crossings of the lines of the grid fall on whole seconds, each dated and read
-- at its instant, so the answer, unrounded, merges the three collinear values:
-- 9 to 10 is linear up to the centre of the second pixel, and 10 to 14 from
-- there on.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 600000, 6400400, 100, -100, 0, 0, 25832),
    '32BF'::text, 0, -9999), 1, 1, 1,
    ARRAY[[12,14,16,18], [11,13,15,17], [9,10,12,14], [6,8,9,11]]::float[][])
    AS r
)
SELECT asText(rasterValue(tgeompoint '[SRID=25832;Point(600020 6400150)@2001-01-01 08:00,
  SRID=25832;Point(600380 6400150)@2001-01-01 08:06]', r, 1, true,
  'bilinear')) AS along_centres
FROM rast;

-- Across a grid axis the value reaches an extremum inside a half-pixel
-- square where its four pixels do not lie on a plane, and the answer holds it
-- beside the instants of the trip and the lines it crosses, linear between
-- those, as the product of two temporal floats holds its extremum. Between
-- the centres of the four pixels the value is 10 + 10u + 10v - 20uv, so the
-- trip, moving by u = s and v = 0.4s, reads 10 + 14s - 8s^2, whose maximum
-- 16.125 it reaches at s = 0.875, past the pixel edge it crosses at s = 0.5.
-- Every instant of the answer reads what ST_Value reads at the position of
-- the trip then.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4],
          [20.0::float4, 10.0::float4]]
  ) AS r
), trip AS (
  SELECT tgeompoint 'SRID=4326;[POINT(0.5 1.5)@2001-01-01,
    POINT(1.5 1.1)@2001-01-03]' AS t
), val AS (
  SELECT r, t, rasterValue(t, r, 1, true, 'bilinear') AS v
  FROM rast, trip
)
SELECT round(v, 6)::text AS across_grid,
  (SELECT bool_and(round(getValue(i)::numeric, 6) =
     round(ST_Value(r, 1, valueAtTimestamp(t, getTimestamp(i)), true,
     'bilinear')::numeric, 6)) FROM unnest(instants(v)) i) AS as_postgis,
  round(maxValue(v)::numeric, 6) AS maximum
FROM val;

-- Across a pixel edge the value jumps where a pixel read there holds nodata,
-- which takes the value of the pixel the position falls in, and a new
-- sequence starts at the instant the trip crosses the edge. A nodata pixel
-- the trip passes over carries no value.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -1.0::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [-1.0::float4, 40.0::float4, -1.0::float4]]
  ) AS r
)
SELECT round(rasterValue(tgeompoint 'SRID=4326;[POINT(0.25 1.25)@2001-01-01,
    POINT(2.75 1.25)@2001-01-11]', r, 1, true, 'bilinear'), 6)::text AS jump,
  round(rasterValue(tgeompoint 'SRID=4326;[POINT(0.25 0.25)@2001-01-01,
    POINT(2.75 0.25)@2001-01-11]', r, 1, true, 'bilinear'), 6)::text AS nodata
FROM rast;

-- A read the raster does not know is refused rather than taken for another.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r, 1,
  true, 'cubic')
FROM rast;

-- A trip over a Raquet tile is read the same way, the tile grid being the
-- pixels of its QUADBIN cell.
SELECT rasterTileValueQuadbin(tgeompoint 'SRID=4326;[Point(45.0 75.0)@2024-01-01,
  Point(135.0 75.0)@2024-01-02]',
  decode('01020304', 'hex'), 2, 2, quadbin '4817ffffffffffff', 'uint8', 0.0,
  false)::text;

-- A band the raster does not have is an error, in either direction.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r, 2)
FROM rast;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r, 0)
FROM rast;

-- A raster and a trajectory in different reference systems state their
-- positions in different units, which is an error and not an empty answer.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=3857;{POINT(1.5 1.5)@2001-01-01}', r)
FROM rast;

-- A band stored outside the database is read from its file, so a file that
-- cannot be opened leaves the band without pixels to read, which is an error
-- and not an empty answer: no value, never and always would each state
-- something about a band nobody read. The band of this 3x3 raster names the
-- file no_such_raster.tif, which does not exist.
CREATE TEMP TABLE tbl_outdb AS
SELECT ('0100000100000000000000f03f000000000000f0bf0000000000000000'
  '000000000000084000000000000000000000000000000000e6100000030003008a'
  '00000000006e6f5f737563685f7261737465722e74696600')::raster AS r;
SELECT ST_BandPath(r, 1) AS band_path FROM tbl_outdb;
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r)
FROM tbl_outdb;
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 1.5)@2001-01-01,
  POINT(2.5 1.5)@2001-01-02]', r)
FROM tbl_outdb;
SELECT atRasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r,
  floatspan '[0, 100]')
FROM tbl_outdb;
SELECT minusRasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r,
  floatspan '[0, 100]')
FROM tbl_outdb;
SELECT eRasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r,
  floatspan '[0, 100]')
FROM tbl_outdb;
SELECT aRasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}', r,
  floatspan '[0, 100]')
FROM tbl_outdb;
DROP TABLE tbl_outdb;

-- The sampling reads the grid the geotransform states, in whatever reference
-- system the pair agrees on: the same raster shape in EPSG:3857 answers what it
-- answers in EPSG:4326, so nothing in the walk assumes lon/lat.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=3857;{POINT(1.5 1.5)@2001-01-01,
  POINT(2.5 1.5)@2001-01-02}', r)::text AS sampled_in_3857
FROM rast;

-- A skewed grid is a different grid: the same two positions fall in different
-- pixels once the geotransform carries a skew, so this cannot pass by reading
-- the unskewed answer. The two rows below are the refuting pair.
WITH plain AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
), skewed AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 1.0, 0.0, 3857),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT rasterValue(tgeompoint 'SRID=3857;{POINT(1.5 1.5)@2001-01-01,
    POINT(2.5 1.5)@2001-01-02}', (SELECT r FROM plain))::text AS plain_values,
  rasterValue(tgeompoint 'SRID=3857;{POINT(1.5 1.5)@2001-01-01,
    POINT(2.5 1.5)@2001-01-02}', (SELECT r FROM skewed))::text AS skewed_values;

-------------------------------------------------------------------------------
-- atRasterValue / minusRasterValue / eRasterValue / aRasterValue
-------------------------------------------------------------------------------

-- Shared fixture: 3x3 raster, pixel values 10..90 (row-major).
-- traj1: three instants sampling values 10, 50, 70.
-- traj2: two instants sampling values 10, 70.

-- atRasterValue([40,90]): value 10 dropped, 50 and 70 kept.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT asText(atRasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(1.5 1.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]', r,
  floatspan '[40, 90]'), 6)::text AS result
FROM rast;

-- minusRasterValue([40,90]): values 50 and 70 dropped, 10 kept.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT asText(minusRasterValue(
  tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01, POINT(1.5 1.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]',
  r, floatspan '[40, 90]'), 6)::text AS result
FROM rast;

-- eRasterValue([70,90]): traj2 samples 10 and 70; 70 in range → true.
-- eRasterValue([80,90]): neither 10 nor 70 in [80,90] → false.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT
  eRasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
    POINT(0.5 0.5)@2001-01-02]', r, floatspan '[70, 90]') AS e_true,
  eRasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
    POINT(0.5 0.5)@2001-01-02]', r, floatspan '[80, 90]') AS e_false
FROM rast;

-- aRasterValue([70,90]): traj2 has 10 not in range → false.
-- aRasterValue([0,100]): all values in range → true.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT
  aRasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
    POINT(0.5 0.5)@2001-01-02]', r, floatspan '[70, 90]') AS a_false,
  aRasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
    POINT(0.5 0.5)@2001-01-02]', r, floatspan '[0, 100]') AS a_true
FROM rast;

-------------------------------------------------------------------------------
-- The tiles a trajectory covers
--
-- The QUADBIN cells a trajectory holds at a zoom are the values of its
-- temporal quadbin cell, the join key of a Raquet table
-------------------------------------------------------------------------------

-- Three distinct longitudes at zoom 3 produce three distinct QUADBIN cells.
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;{Point(-60.0 45.0)@2024-01-01,
  Point(0.0 45.0)@2024-01-02, Point(60.0 45.0)@2024-01-03}', 3))) AS num_distinct_tiles;

-- Two instants in the same tile → deduplicated to 1 cell.
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;{Point(-60.0 45.0)@2024-01-01,
    Point(-61.0 44.0)@2024-01-02}', 3))) AS num_distinct_tiles;

-- A trajectory that moves between its instants covers the tiles it crosses on
-- the way: at zoom 3 a tile spans 45 degrees of longitude, so a trip from
-- 10E to 170E crosses four of them, and the same path sampled every 20 degrees
-- answers the same four.
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;[Point(10.0 10.0)@2024-01-01,
    Point(170.0 10.0)@2024-01-02]', 3))) AS num_crossed_tiles;

SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;{Point(10.0 10.0)@2024-01-01, Point(30.0 10.0)@2024-01-02,
    Point(50.0 10.0)@2024-01-03, Point(70.0 10.0)@2024-01-04,
    Point(90.0 10.0)@2024-01-05, Point(110.0 10.0)@2024-01-06,
    Point(130.0 10.0)@2024-01-07, Point(150.0 10.0)@2024-01-08,
    Point(170.0 10.0)@2024-01-09}', 3))) AS num_sampled_tiles;

-- A diagonal crossing leaves a tile through a corner, over a chord that any
-- sampling step long enough to be economical steps across. At zoom 5 a tile
-- spans 11.25 degrees of longitude, so a trip from (10,10) to (40,40) spans four
-- tile columns and four Mercator rows, and a monotone path across a four by
-- four span visits four plus four minus one of them.
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;[Point(10.0 10.0)@2024-01-01,
    Point(40.0 40.0)@2024-01-02]', 5))) AS num_diagonal_tiles;

-- A trajectory that states nothing between its instants covers the tiles
-- holding them: the two instants below sit in two tiles, while the path
-- between them crosses four.
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;{Point(10.0 10.0)@2024-01-01,
    Point(170.0 10.0)@2024-01-02}', 3))) AS num_instant_tiles;

-- The cover reaches every zoom of the QUADBIN grid. At zoom 20 a tile spans
-- 360 / 2^20 degrees of longitude, so a trip along latitude 0.00005 from
-- longitude 0.0001 to 0.0021 runs from tile column
-- floor(180.0001 / 360 * 2^20) = 524288 to floor(180.0021 / 360 * 2^20) =
-- 524294 within one row, seven tiles, and at zoom 26 the cover holds tiles of
-- that zoom.
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;[Point(0.0001 0.00005)@2024-01-01,
    Point(0.0021 0.00005)@2024-01-02]', 20))) AS num_zoom20_tiles;
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;{Point(0.0001 0.00005)@2024-01-01}', 26)))
  AS num_zoom26_tiles;

-- A zoom beyond the grid raises an error.
SELECT getValues(tquadbin(tgeompoint 'SRID=4326;{Point(0.0 0.0)@2024-01-01}', 27));

-- A trajectory states nothing across the gap between two of its sequences, so
-- the cover crosses no tile there: at zoom 3 the sequence from 10E to 20E
-- lies in one tile and the one from 160E to 170E in another, while the tiles
-- between them, from 45E to 135E, are covered by no sequence.
SELECT numValues(getValues(tquadbin(
  tgeompoint 'SRID=4326;{[Point(10.0 10.0)@2024-01-01, Point(20.0 10.0)@2024-01-02],
    [Point(160.0 10.0)@2024-01-03, Point(170.0 10.0)@2024-01-04]}', 3)))
  AS num_gap_tiles;

-------------------------------------------------------------------------------
-- rasterTileValueQuadbin
-------------------------------------------------------------------------------

-- A 2x2 UINT8 chip for tile (x=1, y=0, zoom=1): lon 0..180 degrees, lat 0..85 degrees.
-- Mercator midpoint ~= 66.5 degrees separates row 0 (upper) from row 1 (lower).
-- Pixel layout (row-major):  [1, 2]   row 0 (lat > 66.5 degrees)
--                            [3, 4]   row 1 (lat < 66.5 degrees)
-- POINT(45  75) → col=0, row=0 → 1
-- POINT(135 75) → col=1, row=0 → 2
-- POINT(45  10) → col=0, row=1 → 3
-- POINT(-45 75) → lon outside 0..180 → dropped
SELECT rasterTileValueQuadbin(tgeompoint 'SRID=4326;{Point(45.0 75.0)@2024-01-01,
  Point(135.0 75.0)@2024-01-02, Point(45.0 10.0)@2024-01-03, Point(-45.0 75.0)@2024-01-04}',
  '\x01020304'::bytea,         -- 4 UINT8 pixels: 1,2,3,4
  2::integer,                  -- width
  2::integer,                  -- height
  quadbin '4817ffffffffffff', -- quadbin_tile_to_cell(1,0,1)
  'UINT8', 0.0, false)::text AS result;

-- A tile key that is not a cell of the QUADBIN grid is no quadbin, so no tile
-- is read or built from it: the Morton code of tile (1,0,1) without the bits
-- below zoom 1 set to one.
SELECT rasterTileValueQuadbin(tgeompoint 'SRID=4326;{Point(45.0 75.0)@2024-01-01}',
  '\x01020304'::bytea, 2::integer, 2::integer, quadbin '4814000000000000',
  'UINT8', 0.0, false);
SELECT raquet('\x01'::bytea, 1, 1, quadbin '4814000000000000', 'UINT8');

-- A pixel array too small for the declared width/height raises an error
-- rather than sampling past the end of the buffer. Point(45 10) maps to
-- col=0, row=1 (byte offset 2), which is past the 2 bytes actually supplied.
SELECT rasterTileValueQuadbin(tgeompoint 'SRID=4326;{Point(45.0 10.0)@2024-01-01}',
  '\x0102'::bytea,             -- 2 bytes, but a 2x2 UINT8 tile needs 4
  2::integer,                  -- width
  2::integer,                  -- height
  quadbin '4817ffffffffffff', -- quadbin_tile_to_cell(1,0,1)
  'UINT8', 0.0, false);

-- The dimensions reach the tile as an unsigned 16-bit width and height. A
-- value outside that range raises an error rather than wrapping to a tile of
-- another size: 65538 would otherwise sample a 2 pixel wide tile, and -1 a
-- 65535 pixel wide one.
SELECT rasterTileValueQuadbin(tgeompoint 'SRID=4326;{Point(45.0 10.0)@2024-01-01}',
  '\x01020304'::bytea, 65538::integer, 2::integer,
  quadbin '4817ffffffffffff', 'UINT8', 0.0, false);
SELECT rasterTileValueQuadbin(tgeompoint 'SRID=4326;{Point(45.0 10.0)@2024-01-01}',
  '\x01020304'::bytea, 2::integer, -1::integer,
  quadbin '4817ffffffffffff', 'UINT8', 0.0, false);
SELECT rasterTileValueQuadbin(tgeompoint 'SRID=4326;{Point(45.0 10.0)@2024-01-01}',
  '\x01020304'::bytea, 0::integer, 2::integer,
  quadbin '4817ffffffffffff', 'UINT8', 0.0, false);

-------------------------------------------------------------------------------
-- raquet type: construction, WKB round-trip, and typed sampling
-------------------------------------------------------------------------------

-- The typed rasterTileValue(tgeompoint, raquet) yields the same result as the
-- untyped rasterTileValueQuadbin(bytea, ...) path on the same 2x2 chip.
WITH t(traj) AS (
  SELECT tgeompoint 'SRID=4326;{Point(45.0 75.0)@2024-01-01, Point(135.0 75.0)@2024-01-02, Point(45.0 10.0)@2024-01-03, Point(-45.0 75.0)@2024-01-04}' )
SELECT rasterTileValue(traj,
         raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8'))::text
     = rasterTileValueQuadbin(traj, 
         '\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8', 0.0, false)::text
       AS typed_equals_untyped
FROM t;

-- rasterTileValue(tgeompoint, raquet[]) samples a trajectory from every tile
-- covering it. The three tiles below carry the same 2x2 pixel array; what
-- distinguishes them is the ground they cover:
--   west  = zoom 1 tile (0,0), lon [-180, 0)
--   east  = zoom 1 tile (1,0), lon [0, 180)
--   fine  = zoom 2 tile (2,0), lon [0, 90), lat (66.51, 85.05]
-- The trajectory visits Point(-45 75) in west only, Point(45 75) in east and
-- in fine, which overlap there, and Point(135 75) in east only.

-- Two tiles of the same zoom partition the plane, so a trajectory crossing
-- from one into the other is sampled from both, with no instant contributed
-- twice. The merged result therefore covers every instant that either tile
-- covers alone.
WITH t AS (
  SELECT tgeompoint 'SRID=4326;{Point(-45.0 75.0)@2024-01-01,
    Point(45.0 75.0)@2024-01-02, Point(135.0 75.0)@2024-01-03}' AS traj,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4813ffffffffffff', 'UINT8') AS west,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8') AS east
)
SELECT rasterTileValue(traj, west)::text AS west_alone,
       rasterTileValue(traj, east)::text AS east_alone,
       rasterTileValue(traj, ARRAY[west, east])::text AS merged
FROM t;

-- Tiles of different zoom levels overlap. Where both sample the same instant
-- the value of the tile of higher zoom is kept, that being the one carrying
-- the finer resolution, and the outcome does not depend on the array order.
WITH t AS (
  SELECT tgeompoint 'SRID=4326;{Point(-45.0 75.0)@2024-01-01, Point(45.0 75.0)@2024-01-02, Point(135.0 75.0)@2024-01-03}' AS traj,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8') AS east,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4824ffffffffffff', 'UINT8') AS fine
)
SELECT rasterTileValue(traj, fine)::text AS fine_alone,
  rasterTileValue(traj, ARRAY[east, fine])::text AS east_then_fine,
  rasterTileValue(traj, ARRAY[fine, east])::text AS fine_then_east
FROM t;

-- A moving trip is read from every tile it crosses, each from the instant it
-- reaches it: west until lon 0, then fine, whose pixels 7 and 8 replace the
-- values of east where the two overlap, then east beyond lon 90. The answer
-- does not depend on the array order.
WITH t AS (
  SELECT tgeompoint 'SRID=4326;[Point(-45.0 75.0)@2024-01-01,
    Point(135.0 75.0)@2024-01-03]' AS traj,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4813ffffffffffff', 'UINT8') AS west,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8') AS east,
    raquet('\x05060708'::bytea, 2, 2, quadbin '4824ffffffffffff', 'UINT8') AS fine
)
SELECT rasterTileValue(traj, ARRAY[west, east, fine])::text AS merged,
  rasterTileValue(traj, ARRAY[fine, east, west])::text =
    rasterTileValue(traj, ARRAY[west, east, fine])::text AS order_free,
  rasterTileValue(traj, ARRAY[east])::text =
    rasterTileValue(traj, east)::text AS singleton_equals_scalar
FROM t;

-- A one-element array agrees with the scalar form, and an array of tiles that
-- the trajectory never enters returns NULL.
WITH t AS (
  SELECT tgeompoint 'SRID=4326;{Point(45.0 75.0)@2024-01-02}' AS traj,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8') AS east,
    raquet('\x01020304'::bytea, 2, 2, quadbin '4813ffffffffffff', 'UINT8') AS west
)
SELECT rasterTileValue(traj, ARRAY[east])::text =
  rasterTileValue(traj, east)::text AS singleton_equals_scalar,
  rasterTileValue(traj, ARRAY[west]) IS NULL AS uncovered_is_null
FROM t;

-- An empty array is rejected.
SELECT rasterTileValue(tgeompoint 'SRID=4326;{Point(45.0 75.0)@2024-01-02}',
  ARRAY[]::raquet[]);

-- The HexWKB text representation round-trips through the raquet type's input
-- and output functions (raquet::text uses raquet_out, text::raquet uses
-- raquet_in).
SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8')::text::raquet::text
     = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8')::text
       AS hexwkb_roundtrip_ok;

-- The constructor rejects a pixel array too small for the given dimensions.
SELECT raquet('\x0102'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8');

-- A raquet large enough to be TOASTed (64 x 64 UINT8 = 4096 pixel bytes) must
-- survive a store-and-read-back cycle: reading the stored value detoasts it, so
-- its HexWKB output equals that of the same tile constructed inline.
CREATE TEMP TABLE raquet_toast (rq raquet);
INSERT INTO raquet_toast
  VALUES (raquet(decode(repeat('01', 4096), 'hex'), 64, 64,
    quadbin '4817ffffffffffff', 'UINT8'));
SELECT (
  SELECT rq FROM raquet_toast)::text = 
    raquet(decode(repeat('01', 4096), 'hex'), 64, 64, 
      quadbin '4817ffffffffffff', 'UINT8')::text AS toasted_roundtrip_ok;

-------------------------------------------------------------------------------
-- raquetRead: GDAL ingest of an in-memory raster file (bytea)
-------------------------------------------------------------------------------

-- raquetRead decodes through GDAL, whose drivers PostGIS disables by default
-- (postgis.gdal_enabled_drivers); enable them for the in-memory ingest.
SET postgis.gdal_enabled_drivers = 'ENABLE_ALL';

-- GDAL decodes a 2 x 2 UINT8 GeoTIFF supplied as bytea (through its /vsimem/
-- virtual filesystem) into the same raquet tile that the constructor builds
-- from the identical row-major pixel bytes 01 02 03 04.
SELECT raquetRead(
         decode('49492a00080000000b000001030001000000020000000101030001000000020000000201030001000000080000000301030001000000010000000601030001000000010000001101040001000000920000001501030001000000010000001601030001000000020000001701040001000000040000001c01030001000000010000005301030001000000010000000000000001020304', 'hex'),
         quadbin '4817ffffffffffff')::text
     = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8')::text
       AS gdal_ingest_equals_constructor;

-------------------------------------------------------------------------------
-- raquetRead: derive the QUADBIN cell from the raster georeferencing
-------------------------------------------------------------------------------

-- Omitting the quadbin argument reads the tile identifier from the raster's
-- EPSG:3857 geotransform. This GeoTIFF georeferences Web-Mercator tile (1, 0)
-- at zoom 1, whose QUADBIN cell is 4817ffffffffffff, so raquetRead(bytes)
-- yields the same tile as raquetRead(bytes, quadbin '4817ffffffffffff').
WITH t(bytes) AS (VALUES (decode('49492a00080000000f0000010300010000000200000001010300010000000200000002010300010000000800000003010300010000000100000006010300010000000100000011010400010000006b0100001501030001000000010000001601030001000000020000001701040001000000040000001c01030001000000010000005301030001000000010000000e830c0003000000c200000082840c0006000000da000000af870300200000000a010000b1870200210000004a0100000000000093107c45f81b634193107c45f81b63410000000000000000000000000000000000000000000000000000000000000000000000000000000093107c45f81b734100000000000000000100010000000700000400000100010001040000010001000204b187190000000108b187070019000608000001008e23000c00000100110f040c000001002923574753203834202f2050736575646f2d4d65726361746f727c5747532038347c0001020304', 'hex')))
SELECT raquetRead(bytes)::text
     = raquetRead(bytes, quadbin '4817ffffffffffff')::text
       AS derived_quadbin_equals_explicit
FROM t;

-- A raster with no Web-Mercator georeferencing has no derivable tile: this
-- 2 x 2 GeoTIFF carries no geotransform, so omitting the quadbin is an error.
SELECT raquetRead(
  decode('49492a00080000000b000001030001000000020000000101030001000000020000000201030001000000080000000301030001000000010000000601030001000000010000001101040001000000920000001501030001000000010000001601030001000000020000001701040001000000040000001c01030001000000010000005301030001000000010000000000000001020304', 'hex'));

-- A raster off the tile grid has no derivable tile either, however little it
-- sits off by: this GeoTIFF is the tile (1, 0) one above moved ten metres
-- east, so its extent is square and its zoom is exactly 1, and only its
-- origin is off. The tile index it states is 1.0000004990640468, which is no
-- tile, and deriving one would answer tile (1, 0) for ground the tile does
-- not cover.
SELECT raquetRead(decode('49492a00080000000f0000010300010000000200000001010300010000000200000002010300010000000800000003010300010000000100000006010300010000000100000011010400010000006b0100001501030001000000010000001601030001000000020000001701040001000000040000001c01030001000000010000005301030001000000010000000e830c0003000000c200000082840c0006000000da000000af870300200000000a010000b1870200210000004a0100000000000093107c45f81b634193107c45f81b63410000000000000000000000000000000000000000000000000000000000000000000000000000244093107c45f81b734100000000000000000100010000000700000400000100010001040000010001000204b187190000000108b187070019000608000001008e23000c00000100110f040c000001002923574753203834202f2050736575646f2d4d65726361746f727c5747532038347c0001020304', 'hex'));

-------------------------------------------------------------------------------
-- The file forms of rasterValue, its restrictions and predicates, and
-- raquetRead: a raster file on the server read through GDAL
-------------------------------------------------------------------------------

-- A raster file on the server is read where PostGIS allows a band stored
-- outside the database to be read. The 3x3 raster of the examples and the
-- 2 x 2 GeoTIFF above are written to files in the data directory, which a
-- relative path names.
SET postgis.gdal_enabled_drivers = 'ENABLE_ALL';
SET postgis.enable_outdb_rasters = true;
SELECT lo_from_bytea(424242, ST_AsGDALRaster(ST_SetValues(ST_AddBand(
  ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
  '32BF'::text, 0.0::float8, NULL::float8), 1, 1, 1,
  ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
        [40.0::float4, 50.0::float4, 60.0::float4],
        [70.0::float4, 80.0::float4, 90.0::float4]]), 'GTiff')) = 424242
  AS written;
SELECT lo_export(424242, 'raster_file_forms.tif') AS exported;
SELECT lo_unlink(424242) AS unlinked;
SELECT lo_from_bytea(424243, decode('49492a00080000000b000001030001000000020000000101030001000000020000000201030001000000080000000301030001000000010000000601030001000000010000001101040001000000920000001501030001000000010000001601030001000000020000001701040001000000040000001c01030001000000010000005301030001000000010000000000000001020304', 'hex')) = 424243
  AS written;
SELECT lo_export(424243, 'raquet_file_form.tif') AS exported;
SELECT lo_unlink(424243) AS unlinked;

-- The file forms answer what the raster forms answer over the same raster.
-- A string literal in the second position names a file, text being the
-- preferred type of an untyped literal.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]) AS r
), trip AS (
  SELECT tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
    POINT(2.5 2.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]' AS t
)
SELECT rasterValue(t, 'raster_file_forms.tif')::text AS file_form,
  rasterValue(t, 'raster_file_forms.tif'::text) = rasterValue(t, r)
    AS value_same,
  atRasterValue(t, 'raster_file_forms.tif'::text, floatspan '[40, 90]') =
    atRasterValue(t, r, floatspan '[40, 90]') AS at_same,
  minusRasterValue(t, 'raster_file_forms.tif'::text, floatspan '[40, 90]') =
    minusRasterValue(t, r, floatspan '[40, 90]') AS minus_same,
  eRasterValue(t, 'raster_file_forms.tif'::text, floatspan '[65, 75]') AS ever_file,
  eRasterValue(t, r, floatspan '[65, 75]') AS ever_raster,
  aRasterValue(t, 'raster_file_forms.tif'::text, floatspan '[0, 100]') AS always_file,
  aRasterValue(t, r, floatspan '[0, 100]') AS always_raster
FROM rast, trip;

-- raquetRead reads the file into the tile it decodes from the same bytes
SELECT raquetRead('raquet_file_form.tif'::text, quadbin '4817ffffffffffff')::text
     = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8')::text
       AS file_form_equals_constructor;

-- The setting PostGIS states for a band stored outside the database decides
-- a file read, also of a statement prepared before it, and so do the GDAL
-- drivers it enables.
PREPARE raster_file AS SELECT rasterValue(
  tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}',
  'raster_file_forms.tif'::text);
EXECUTE raster_file;
SET postgis.enable_outdb_rasters = false;
EXECUTE raster_file;
DEALLOCATE raster_file;
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}',
  'raster_file_forms.tif'::text);
SELECT raquetRead('raquet_file_form.tif'::text, quadbin '4817ffffffffffff');
SET postgis.enable_outdb_rasters = true;
SET postgis.gdal_enabled_drivers = 'DISABLE_ALL';
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}',
  'raster_file_forms.tif'::text);
SET postgis.gdal_enabled_drivers = 'GTiff';
SELECT rasterValue(tgeompoint 'SRID=4326;{POINT(1.5 1.5)@2001-01-01}',
  '/vsicurl/https://example.org/raster.tif'::text);
SET postgis.gdal_enabled_drivers = 'ENABLE_ALL';

-------------------------------------------------------------------------------
-- raquet (Hex)WKB round trip
--
-- The tile carries its pixels and its QUADBIN georeferencing in one value, so
-- it round-trips through a portable byte string with no spatial extension
-- involved, exactly as the sibling h3index cell does.
-------------------------------------------------------------------------------

SELECT raquetFromBinary(asBinary(raquet('\x01020304'::bytea, 2, 2,
         quadbin '4817ffffffffffff', 'UINT8')))
       = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8');

SELECT raquetFromHexWKB(asHexWKB(raquet('\x0102030405060708'::bytea, 2, 2,
         quadbin '4817ffffffffffff', 'INT16', -9999.0)))
       = raquet('\x0102030405060708'::bytea, 2, 2, quadbin '4817ffffffffffff',
         'INT16', -9999.0);

-- The endianness argument is accepted on both output forms.
SELECT raquetFromBinary(asBinary(raquet('\x01020304'::bytea, 2, 2,
         quadbin '4817ffffffffffff', 'UINT8'), 'XDR'))
       = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8');

SELECT raquetFromHexWKB(asHexWKB(raquet('\x01020304'::bytea, 2, 2,
         quadbin '4817ffffffffffff', 'UINT8'), 'NDR'))
       = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8');

-------------------------------------------------------------------------------
-- raster (Hex)WKB round trip
--
-- A raster round-trips through its Well-Known Binary in either byte order,
-- with bands of one, two, four and eight bytes a pixel, and PostGIS reads the
-- big-endian form back to the same raster.
-------------------------------------------------------------------------------

WITH rast AS (
  SELECT ST_AddBand(ST_AddBand(ST_AddBand(ST_AddBand(
    ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.5, 0.25, 3857),
    '8BUI'::text, 200::float8, 255::float8),
    '16BSI'::text, 258::float8, -9999::float8),
    '32BF'::text, 1.5::float8, NULL::float8),
    '64BF'::text, 1e10::float8, -1.5::float8) AS r)
SELECT rasterFromBinary(asBinary(r, 'XDR')) = r AS xdr,
  rasterFromBinary(asBinary(r, 'NDR')) = r AS ndr,
  rasterFromHexWKB(asHexWKB(r, 'XDR')) = r AS hex_xdr,
  rasterFromHexWKB(asHexWKB(r)) = r AS hex_native,
  ST_RastFromWKB(asBinary(r, 'XDR')) = r AS postgis_reads_xdr,
  asBinary(r) = ST_AsBinary(r) AND asHexWKB(r) = ST_AsHexWKB(r)
    AS native_as_postgis,
  get_byte(asBinary(r, 'NDR'), 0) AS ndr_first_byte,
  get_byte(asBinary(r, 'XDR'), 0) AS xdr_first_byte,
  asBinary(r, 'XDR') <> asBinary(r, 'NDR') AS orders_differ
FROM rast;

-- A row of a Raquet file is read into a tile as an engine scanning the
-- Parquet file hands it over: its block, the bytes of a band and the metadata
-- of the file. Raw, gzip and zlib bands give the tile the constructor gives;
-- an interleaved column gives each of its bands; a JPEG image gives its band.
WITH m(meta, inter, img, cell) AS (SELECT
  '{"file_format": "raquet", "version": "0.5.0", "tiling": {"scheme": "quadbin", "block_width": 2, "block_height": 2}, "bands": [{"name": "band_1", "type": "uint8", "nodata": 0}]}'::text,
  '{"file_format": "raquet", "band_layout": "interleaved", "tiling": {"block_width": 2, "block_height": 2}, "bands": [{"name": "r", "type": "uint8", "nodata": null}, {"name": "g", "type": "uint8", "nodata": null}]}'::text,
  '{"file_format": "raquet", "band_layout": "interleaved", "compression": "jpeg", "tiling": {"block_width": 2, "block_height": 2}, "bands": [{"name": "band_1", "type": "uint8", "nodata": null}]}'::text,
  quadbinTileToCell(1, 0, 1)::bigint)
SELECT raquetFromRow(cell, '\x01020304'::bytea, meta) =
    raquet('\x01020304'::bytea, 2, 2, cell::quadbin, 'uint8', 0) AS raw,
  raquetFromRow(cell, '\x1f8b08000000000002ff636462660100cdfb3cb604000000'::bytea,
    replace(meta, '"version"', '"compression": "gzip", "version"')) =
    raquetFromRow(cell, '\x01020304'::bytea, meta) AS gzip,
  raquetFromRow(cell, '\x789c6364626601000018000b'::bytea,
    replace(meta, '"version"', '"compression": "gzip", "version"')) =
    raquetFromRow(cell, '\x01020304'::bytea, meta) AS zlib,
  pixels(raquetFromRow(cell, '\x010a0214031e0428'::bytea, inter, 2)) AS second_band,
  pixels(raquetFromRow(cell, '\xffd8ffe000104a46494600010100000100010000ffdb004300080606070605080707070909080a0c140d0c0b0b0c1912130f141d1a1f1e1d1a1c1c20242e2720222c231c1c2837292c30313434341f27393d38323c2e333432ffc0000b080002000201011100ffc40014000100000000000000000000000000000005ffc40014100100000000000000000000000000000000ffda0008010100003f000dffd9'::bytea, img)) AS jpeg_band
FROM m;
-- The metadata row, a band the metadata does not state, a band of the wrong
-- size and a band stating a scale are refused.
SELECT raquetFromRow(0, '\x01020304'::bytea, '{}');
SELECT raquetFromRow(quadbinTileToCell(1, 0, 1)::bigint, '\x01020304'::bytea,
  '{"tiling": {"block_width": 2, "block_height": 2}, "bands": [{"type": "uint8"}]}', 2);
SELECT raquetFromRow(quadbinTileToCell(1, 0, 1)::bigint, '\x010203'::bytea,
  '{"tiling": {"block_width": 2, "block_height": 2}, "bands": [{"type": "uint8"}]}');
SELECT raquetFromRow(quadbinTileToCell(1, 0, 1)::bigint, '\x01020304'::bytea,
  '{"tiling": {"block_width": 2, "block_height": 2}, "bands": [{"type": "uint8", "scale": 0.5}]}');

-- A raster is a CoverageJSON grid coverage: its axes run from the centre of
-- the first pixel to the centre of the last, a band is a parameter whose
-- values run row by row from the top, a nodata pixel is null.
SELECT asCoverageJSON(ST_SetValues(ST_AddBand(
  ST_MakeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -2.0, 0.0, 0.0, 3857),
  '16BSI'::text, 7::float8, 0::float8), 1, 1, 1,
  ARRAY[[1, 2, 3], [4, -5, 0]]::double precision[][]));
-- EPSG:4326 is stated as OGC CRS84, its longitude first as MEOS states it,
-- and a band of floats has float values.
SELECT (asCoverageJSON(ST_AddBand(
  ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 0.5, -1.0, 0.0, 0.0, 4326),
  '32BF'::text, 1.5::float8, NULL::float8))::json)
  #> '{domain,referencing,0,system,id}' AS crs84;
-- A Raquet tile is a grid of Web Mercator over the bounds of its cell: its
-- axes run between the centres of its pixels, read here to the centimetre.
SELECT j #>> '{domain,domainType}' AS domain,
  round((j #>> '{domain,axes,x,start}')::numeric, 2) AS x_start,
  round((j #>> '{domain,axes,x,stop}')::numeric, 2) AS x_stop,
  round((j #>> '{domain,axes,y,start}')::numeric, 2) AS y_start,
  round((j #>> '{domain,axes,y,stop}')::numeric, 2) AS y_stop,
  j #>> '{domain,axes,x,num}' AS num,
  j #>> '{domain,referencing,0,system,id}' AS crs,
  j #> '{ranges,band1,values}' AS band1
FROM (SELECT asCoverageJSON(raquet('\x01020304'::bytea, 2, 2,
  quadbinTileToCell(1, 0, 1), 'uint8'))::json AS j) t;
-- The values a trip reads are a trajectory coverage, each value at the
-- position of the trip at its instant.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0,
    0.0, 0.0, 4326), '8BUI'::text, 0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[10, 20]]::double precision[][]) AS r),
trip(t) AS (
  SELECT tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]')
SELECT asCoverageJSON(rasterValue(t, r), t) FROM rast, trip;
-- The values a step trajectory reads keep its bounds and its gaps: each
-- sequence is read alone, a run ends at an instant with no value (a nodata
-- pixel or a position outside the raster), its last value holding up to that
-- instant, excluded, and the first and the last runs take the bounds of the
-- sequence. The raster is 3 x 1 over (0, 0)-(3, 1), valued 10, nodata, 30.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(3, 1, 0.0, 1.0, 1.0, -1.0,
    0.0, 0.0, 4326), '8BUI'::text, 0::float8, 0::float8), 1, 1, 1,
    ARRAY[[10, 0, 30]]::double precision[][]) AS r),
trips(name, t) AS (VALUES
  ('01 closed-open', tgeompoint 'SRID=4326;Interp=Step;[Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02)'),
  ('02 open-closed', tgeompoint 'SRID=4326;Interp=Step;(Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02]'),
  ('03 open-open', tgeompoint 'SRID=4326;Interp=Step;(Point(0.5 0.5)@2001-01-01, Point(2.5 0.5)@2001-01-02, Point(2.5 0.5)@2001-01-03)'),
  ('04 two pixels', tgeompoint 'SRID=4326;Interp=Step;[Point(0.5 0.5)@2001-01-01, Point(2.5 0.5)@2001-01-02, Point(2.5 0.5)@2001-01-03]'),
  ('05 nodata in the middle', tgeompoint 'SRID=4326;Interp=Step;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02, Point(2.5 0.5)@2001-01-03]'),
  ('06 nodata at the end', tgeompoint 'SRID=4326;Interp=Step;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]'),
  ('07 nodata at the start', tgeompoint 'SRID=4326;Interp=Step;[Point(1.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02, Point(0.5 0.5)@2001-01-03]'),
  ('08 outside in the middle', tgeompoint 'SRID=4326;Interp=Step;[Point(0.5 0.5)@2001-01-01, Point(5 0.5)@2001-01-02, Point(0.5 0.5)@2001-01-03]'),
  ('09 one instant', tgeompoint 'SRID=4326;Interp=Step;[Point(2.5 0.5)@2001-01-01]'),
  ('10 sequence set', tgeompoint 'SRID=4326;Interp=Step;{[Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02], [Point(2.5 0.5)@2001-01-04, Point(2.5 0.5)@2001-01-05)}'),
  ('11 sequence set, one all nodata', tgeompoint 'SRID=4326;Interp=Step;{[Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02], [Point(1.5 0.5)@2001-01-04, Point(1.5 0.5)@2001-01-05]}'),
  ('12 discrete, unchanged', tgeompoint 'SRID=4326;{Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02, Point(2.5 0.5)@2001-01-03}'),
  ('13 linear, unchanged', tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02)'))
SELECT name, rasterValue(t, r) FROM rast, trips ORDER BY name;
-- A step point held across two adjacent periods of a raster series reads
-- each period's raster over its part, the January part open at February.
WITH series(v, r) AS (VALUES
  (tstzspan '[2024-01-01, 2024-02-01)', ST_AddBand(ST_MakeEmptyRaster(2, 2,
    0, 2, 1, -1, 0, 0, 4326), '8BUI'::text, 1, 0)),
  (tstzspan '[2024-02-01, 2024-03-01)', ST_AddBand(ST_MakeEmptyRaster(2, 2,
    0, 2, 1, -1, 0, 0, 4326), '8BUI'::text, 5, 0)))
SELECT rasterValue(tgeompoint(ST_GeomFromText('POINT(0.5 1)', 4326),
  tstzspan '[2024-01-15, 2024-02-15]', 'Step'), array_agg(r ORDER BY v),
  array_agg(v ORDER BY v), 1)
FROM series;
-- The domain follows the positions of the values: one instant is a Point, a
-- stationary point read over time a PointSeries, a trajectory that moves a
-- Trajectory.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0, -1.0,
    0.0, 0.0, 4326), '8BUI'::text, 0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[10, 20]]::double precision[][]) AS r),
trips(name, t) AS (VALUES
  ('01 instant', tgeompoint 'SRID=4326;Point(1.5 0.5)@2001-01-01'),
  ('02 instant, first pixel', tgeompoint 'SRID=4326;Point(0.25 0.75)@2001-01-01'),
  ('03 stationary, discrete', tgeompoint 'SRID=4326;{Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02, Point(0.5 0.5)@2001-01-03}'),
  ('04 stationary, two instants far apart', tgeompoint 'SRID=4326;{Point(1.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-12-31}'),
  ('05 stationary, linear', tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02]'),
  ('06 stationary, step', tgeompoint 'SRID=4326;Interp=Step;[Point(1.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]'),
  ('07 stationary, with a gap', tgeompoint 'SRID=4326;{[Point(0.5 0.5)@2001-01-01, Point(0.5 0.5)@2001-01-02], [Point(0.5 0.5)@2001-01-04, Point(0.5 0.5)@2001-01-05]}'),
  ('08 moving, discrete', tgeompoint 'SRID=4326;{Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02}'),
  ('09 moving, linear across the pixels', tgeompoint 'SRID=4326;[Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02]'),
  ('10 moving within one pixel', tgeompoint 'SRID=4326;{Point(0.25 0.5)@2001-01-01, Point(0.75 0.5)@2001-01-02}'),
  ('11 moving, then stopped', tgeompoint 'SRID=4326;{Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02, Point(1.5 0.5)@2001-01-03}'),
  ('12 moving, back to the start', tgeompoint 'SRID=4326;{Point(0.5 0.5)@2001-01-01, Point(1.5 0.5)@2001-01-02, Point(0.5 0.5)@2001-01-03}'),
  ('13 moving, one coordinate apart', tgeompoint 'SRID=4326;{Point(0.5 0.5)@2001-01-01, Point(0.5 0.25)@2001-01-02}'))
SELECT name, c::json #>> '{domain,domainType}' AS domain,
  c::json #> '{domain,axes}' AS axes,
  c::json #> '{ranges,value,axisNames}' AS range_axes,
  c::json #> '{ranges,value,values}' AS range_values
FROM (SELECT name, asCoverageJSON(rasterValue(t, r), t) AS c FROM rast, trips) s
ORDER BY name;
-- A raster with a skew and a raster in no reference system are refused.
SELECT asCoverageJSON(ST_MakeEmptyRaster(1, 1, 0.0, 1.0, 1.0, -1.0, 0.5, 0.0,
  4326));
SELECT asCoverageJSON(ST_MakeEmptyRaster(1, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
  0));

-- A raster is written in a format of GDAL as PostGIS writes it and read as
-- PostGIS reads it, and a GeoTIFF read back keeps the values of every band,
-- the georeferencing and the SRID: three bands of 16 signed bits sharing
-- their pixel type and their nodata value, the one of each a TIFF holds for
-- all its bands, in EPSG:3857.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(ST_AddBand(ST_AddBand(
    ST_MakeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -2.0, 0.0, 0.0, 3857),
    '16BSI'::text, 7::float8, 0::float8),
    '16BSI'::text, -3::float8, 0::float8),
    '16BSI'::text, 1::float8, 0::float8), 1, 1, 1,
    ARRAY[[1, 2, 3], [4, -5, 0]]::double precision[][]) AS r),
back AS (
  SELECT r, rasterFromGDALRaster(asTIFF(r)) AS b FROM rast)
SELECT asTIFF(r) = ST_AsTIFF(r) AS writes_as_postgis,
  asGDALRaster(r, 'GTiff') = ST_AsGDALRaster(r, 'GTiff') AS gdal_as_postgis,
  asHexWKB(b) = asHexWKB(ST_FromGDALRaster(ST_AsTIFF(r))) AS reads_as_postgis,
  dumpValues(b, 1) = dumpValues(r, 1) AND dumpValues(b, 2) = dumpValues(r, 2)
    AND dumpValues(b, 3) = dumpValues(r, 3) AS values_kept,
  bandPixelType(b, 1) || ' ' || bandPixelType(b, 2) || ' ' ||
    bandPixelType(b, 3) AS pixel_types,
  width(b) = width(r) AND height(b) = height(r) AND
    upperLeftX(b) = upperLeftX(r) AND upperLeftY(b) = upperLeftY(r) AND
    scaleX(b) = scaleX(r) AND scaleY(b) = scaleY(r) AS grid_kept,
  dumpValues(rasterFromGDALRaster(asTIFF(r, ARRAY['COMPRESS=DEFLATE',
    'TILED=YES'])), 1) = dumpValues(r, 1) AS deflate_kept,
  SRID(b) AS srid_of_file,
  SRID(rasterFromGDALRaster(asTIFF(r), 4326)) AS srid_given,
  SRID(rasterFromGDALRaster(asTIFF(r, NULL, 4326))) AS srid_written
FROM back;

-- An image is written by the drivers that take its bands: PNG and JPEG of one
-- band of 8 unsigned bits, each opening with its own signature.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '8BUI'::text, 0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[0, 64, 128, 255], [0, 64, 128, 255], [0, 64, 128, 255],
          [0, 64, 128, 255]]::double precision[][]) AS r)
SELECT encode(substring(asPNG(r) from 1 for 8), 'hex') AS png_signature,
  encode(substring(asJPEG(r) from 1 for 2), 'hex') AS jpeg_signature,
  dumpValues(rasterFromGDALRaster(asPNG(r)), 1) =
    dumpValues(r, 1) AS png_values
FROM rast;

-- A format whose library writes only through the operating system, as
-- netCDF's, is written as any other: the file opens with the signature of
-- netCDF, and reading it back answers the values and the grid of the raster.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -2.0, 0.0, 0.0, 4326),
    '16BSI'::text, 0::float8, -1::float8), 1, 1, 1,
    ARRAY[[1, 2, 3], [4, -5, 0]]::double precision[][]) AS r),
back AS (
  SELECT r, asGDALRaster(r, 'netCDF') AS f FROM rast)
SELECT encode(substring(f from 1 for 3), 'escape') AS netcdf_signature,
  dumpValues(rasterFromGDALRaster(f), 1) = dumpValues(r, 1) AS values_kept,
  width(rasterFromGDALRaster(f)) = width(r) AND
    height(rasterFromGDALRaster(f)) = height(r) AND
    upperLeftX(rasterFromGDALRaster(f)) = upperLeftX(r) AND
    upperLeftY(rasterFromGDALRaster(f)) = upperLeftY(r) AS grid_kept
FROM back;

-- A VRT states where the pixels of its source are and copies none of them, so
-- it is refused; the statement after it answers, the server having refused
-- the format and not ended.
SELECT asGDALRaster(ST_AddBand(
  ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326),
  '8BUI'::text, 7::float8, 0::float8), 'VRT');
SELECT length(asGDALRaster(ST_AddBand(
  ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326),
  '8BUI'::text, 7::float8, 0::float8), 'GTiff')) > 0 AS answers_after_vrt;

-- The creation options reach the driver as PostGIS hands them, one option an
-- element: a level of compression, a quality, a value holding spaces and
-- quotes, written into the file; an element NULL and an empty array state no
-- option.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '8BUI'::text, 0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[0, 64, 128, 255], [0, 64, 128, 255], [0, 64, 128, 255],
          [0, 64, 128, 255]]::double precision[][]) AS r)
SELECT asPNG(r, ARRAY['ZLEVEL=9']) = ST_AsPNG(r, ARRAY['ZLEVEL=9']) AS png_level,
  asJPEG(r, ARRAY['QUALITY=50']) = ST_AsJPEG(r, ARRAY['QUALITY=50'])
    AS jpeg_quality,
  asPNG(r, ARRAY['COMMENT=two words, "quoted"']) =
    ST_AsPNG(r, ARRAY['COMMENT=two words, "quoted"']) AS png_comment,
  asPNG(r, ARRAY['COMMENT=two words, "quoted"']) <> asPNG(r)
    AS png_comment_written,
  asGDALRaster(r, 'PNG', ARRAY['ZLEVEL=1', NULL]) =
    asGDALRaster(r, 'PNG', ARRAY['ZLEVEL=1']) AS null_element,
  asPNG(r, ARRAY[]::text[]) = asPNG(r) AS empty_array
FROM rast;

-- A format GDAL has no driver of, and bytes that are no raster file, are
-- refused.
SELECT asGDALRaster(ST_MakeEmptyRaster(1, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
  4326), 'NoSuchFormat');
SELECT rasterFromGDALRaster('\x0102030405'::bytea);

-- A string shorter than the raster it states is refused, not read past its end.
SELECT rasterFromHexWKB('0100');

-------------------------------------------------------------------------------
-- raquet accessors
-------------------------------------------------------------------------------

-- The accessors read back the georeferencing and layout the tile carries, so a
-- packaged tile needs none of the loose columns it was built from.
SELECT quadbin(tile), width(tile), height(tile), bandPixelType(tile), bandNoDataValue(tile)
FROM (SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
        'UINT8') AS tile) t;

-- Every pixel type name round-trips through the constructor and bandPixelType.
SELECT bandPixelType(raquet('\x01'::bytea, 1, 1, quadbin '4817ffffffffffff', 'UINT8')),
       bandPixelType(raquet('\x0102'::bytea, 1, 1, quadbin '4817ffffffffffff', 'INT16')),
       bandPixelType(raquet('\x01020304'::bytea, 1, 1, quadbin '4817ffffffffffff', 'INT32')),
       bandPixelType(raquet('\x01020304'::bytea, 1, 1, quadbin '4817ffffffffffff', 'FLOAT32')),
       bandPixelType(raquet('\x0102030405060708'::bytea, 1, 1, quadbin '4817ffffffffffff',
         'FLOAT64')),
       bandPixelType(raquet('\x01'::bytea, 1, 1, quadbin '4817ffffffffffff', 'INT8')),
       bandPixelType(raquet('\x0102'::bytea, 1, 1, quadbin '4817ffffffffffff', 'UINT16')),
       bandPixelType(raquet('\x01020304'::bytea, 1, 1, quadbin '4817ffffffffffff', 'UINT32')),
       bandPixelType(raquet('\x0102030405060708'::bytea, 1, 1, quadbin '4817ffffffffffff',
         'INT64')),
       bandPixelType(raquet('\x0102030405060708'::bytea, 1, 1, quadbin '4817ffffffffffff',
         'UINT64')),
       bandPixelType(raquet('\x0102'::bytea, 1, 1, quadbin '4817ffffffffffff', 'FLOAT16'));

-- The pixel size of a type is the one the specification gives it, so a band of
-- one pixel is exactly as many bytes wide.
SELECT raquet('\x0102030405060708'::bytea, 2, 1, quadbin '4817ffffffffffff',
  'UINT32') IS NOT NULL AS uint32_two_pixels,
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'INT8')
  IS NOT NULL AS int8_two_pixels,
       raquet('\x0102030405060708'::bytea, 1, 1, quadbin '4817ffffffffffff',
  'FLOAT16') IS NOT NULL AS float16_one_pixel_spare_bytes;

-- The pixel type name is read without regard to case, so the lower-case
-- spelling the RaQuet specification gives a tile's type field is accepted as
-- it stands. The name reported back keeps the documented upper case.
SELECT bandPixelType(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
  'uint8'));
SELECT bandPixelType(raquet('\x0102030405060708'::bytea, 2, 1,
  quadbin '4817ffffffffffff', 'float32'));
SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'uint8')
       = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8');

-- A pixel type is also accepted under the name PostGIS raster gives it, so the
-- band type an ST_BandPixelType call reports passes into the constructor as it
-- stands. The tile reports the name of the RaQuet specification.
SELECT bandPixelType(raquet('\x01'::bytea, 1, 1, quadbin '4817ffffffffffff', '8BUI')),
       bandPixelType(raquet('\x0102'::bytea, 1, 1, quadbin '4817ffffffffffff', '16BSI')),
       bandPixelType(raquet('\x01020304'::bytea, 1, 1, quadbin '4817ffffffffffff', '32BF')),
       bandPixelType(raquet('\x0102030405060708'::bytea, 1, 1, quadbin '4817ffffffffffff',
         '64BF')),
       bandPixelType(raquet('\x0102'::bytea, 1, 1, quadbin '4817ffffffffffff', '16BF')),
       bandPixelType(raquet('\x0102030405060708'::bytea, 1, 1, quadbin '4817ffffffffffff',
         '64BSI'));

-- The band type of a PostGIS raster carries into the constructor unchanged.
SELECT bandPixelType(raquet('\x01020304'::bytea, 1, 1, quadbin '4817ffffffffffff',
  ST_BandPixelType(ST_AddBand(ST_MakeEmptyRaster(1, 1, 0, 0, 1), '32BF'), 1)));

-- The two spellings name the same tile.
SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', '8BUI')
       = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'UINT8');

-- A PostGIS pixel type bounded to less than a byte names a uint8 band, since
-- PostGIS stores one a byte a pixel.
SELECT bandPixelType(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', '1BB')),
       bandPixelType(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', '2BUI')),
       bandPixelType(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', '4BUI'));

-- The bound is the only thing such a name adds, so the tile is the uint8 one.
SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', '4BUI')
       = raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'uint8');

-- A band type ST_BandPixelType reports for such a type carries in as it stands.
SELECT bandPixelType(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
  ST_BandPixelType(ST_AddBand(ST_MakeEmptyRaster(1, 1, 0, 0, 1), '4BUI'), 1)));

-- An unknown name is still rejected, whatever its case.
SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff', 'uint12');

-- The nodata value supplied to the constructor is the one reported back.
SELECT bandHasNoDataValue(tile), bandNoDataValue(tile)
FROM (SELECT raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8',
  -9999.0) AS tile) t;

-- A tile built without a nodata value states none, so its nodata value is NULL
-- rather than a number, and the constructor given that NULL rebuilds the tile.
SELECT bandHasNoDataValue(tile), bandNoDataValue(tile),
  raquet(pixels(tile), width(tile), height(tile), quadbin(tile),
    bandPixelType(tile), bandNoDataValue(tile)) = tile AS round_trips
FROM (SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
        'UINT8') AS tile) t;

-- The pixel bytes are returned in the layout the constructor accepts, so a
-- tile rebuilt from its own accessors equals the tile it came from.
SELECT pixels(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
  'UINT8'));

SELECT raquet(pixels(tile), width(tile), height(tile), quadbin(tile),
         bandPixelType(tile), bandNoDataValue(tile)) = tile AS round_trips
FROM (SELECT raquet('\x0102030405060708'::bytea, 2, 2,
        quadbin '4817ffffffffffff', 'INT16', -9999.0) AS tile) t;

-- A wider pixel type returns the whole band, not the pixel count.
SELECT length(pixels(raquet('\x0102030405060708'::bytea, 2, 1,
  quadbin '4817ffffffffffff', 'FLOAT32')));

-------------------------------------------------------------------------------
-- raquet comparison
-------------------------------------------------------------------------------

-- Tiles agreeing on cell, layout and pixels are equal; any difference orders.
SELECT raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') =
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') AS eq,
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') <>
       raquet('\x0103'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') AS ne;

-- The ordering is on the QUADBIN cell first, then pixel type, width, height and
-- finally the pixel bytes.
SELECT raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') <
       raquet('\x0103'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') AS lt_pixels,
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') <=
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') AS le_equal,
       raquet('\x0103'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') >
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') AS gt_pixels,
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') >=
       raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8') AS ge_equal;

-- cmp returns the three-way comparison the btree operator class uses.
SELECT cmp(raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8'),
           raquet('\x0103'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8')) AS lt,
       cmp(raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8'),
           raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8')) AS eq,
       cmp(raquet('\x0103'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8'),
           raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8')) AS gt;

-- Sorting and deduplication go through the btree and hash operator classes.
WITH tiles(tile) AS (VALUES
  (raquet('\x0103'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8')),
  (raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8')),
  (raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff', 'UINT8')))
SELECT count(*) AS total, count(DISTINCT tile) AS distinct_tiles,
       (SELECT tile::text FROM tiles ORDER BY tile LIMIT 1) =
         raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff',
           'UINT8')::text AS smallest_sorts_first
FROM tiles;

-- Equal tiles hash equally, and the seeded hash varies with the seed.
SELECT hash(raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff',
         'UINT8')) =
       hash(raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff',
         'UINT8')) AS equal_tiles_hash_equally,
       hashExtended(raquet('\x0102'::bytea, 2, 1,
         quadbin '4817ffffffffffff', 'UINT8'), 0) <>
       hashExtended(raquet('\x0102'::bytea, 2, 1,
         quadbin '4817ffffffffffff', 'UINT8'), 1) AS seed_changes_hash;

-------------------------------------------------------------------------------
-- raquet conversion to stbox
-------------------------------------------------------------------------------

-- The footprint of a tile is the lon/lat envelope of its QUADBIN cell, so the
-- cast carries the tile extent without the pixels. The latitude bound is the
-- Web-Mercator limit, a transcendental value, so the box is rounded.
SELECT round(stbox(raquet('\x01020304'::bytea, 2, 2,
  quadbin '4817ffffffffffff', 'UINT8')), 6);

-- The cast form and the function form agree.
SELECT raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
         'UINT8')::stbox =
       stbox(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
         'UINT8')) AS cast_equals_function;

-- The footprint depends only on the QUADBIN cell: tiles differing in pixels,
-- dimensions or pixel type share it.
SELECT stbox(raquet('\x0102'::bytea, 2, 1, quadbin '4817ffffffffffff',
         'UINT8')) =
       stbox(raquet('\x01020304'::bytea, 2, 2, quadbin '4817ffffffffffff',
         'UINT8')) AS footprint_follows_the_cell;

-- Distinct cells give distinct footprints, and the tile is contained in its
-- own footprint envelope.
WITH t(a, b) AS (VALUES (
  raquet('\x01'::bytea, 1, 1, quadbin '4817ffffffffffff', 'UINT8'),
  raquet('\x01'::bytea, 1, 1, quadbin '48333fffffffffff', 'UINT8')))
SELECT stbox(a) <> stbox(b) AS distinct_cells_distinct_footprints,
       stbox(a) && stbox(a) AS overlaps_itself
FROM t;

-------------------------------------------------------------------------------
-- raquet spatial indexing through the tile footprint
-------------------------------------------------------------------------------

CREATE TABLE test_raquet_tiles (id integer, tile raquet);
INSERT INTO test_raquet_tiles
SELECT g, raquet('\x01020304'::bytea, 2, 2, c, 'UINT8')
FROM (VALUES
  (1, quadbin '4817ffffffffffff'), (2, quadbin '48333fffffffffff'),
  (3, quadbin '48363fffffffffff'), (4, quadbin '48367fffffffffff')) v(g, c);

-- The footprint is indexable with the stbox operator classes, so a tile table
-- is searched by spatial overlap rather than by an equality test on the cell.
CREATE INDEX test_raquet_tiles_gist ON test_raquet_tiles USING gist (stbox(tile));
CREATE INDEX test_raquet_tiles_spgist ON test_raquet_tiles
  USING spgist (stbox(tile));

-- The extent of a set of tiles composes the footprint with the stbox extent.
SELECT round(extent(stbox(tile)), 6) FROM test_raquet_tiles;

-- Tiles are selected by overlap with a region of interest.
SELECT count(*) FROM test_raquet_tiles
WHERE stbox(tile) && stbox 'SRID=4326;STBOX X((0,0),(30,30))';

DROP TABLE test_raquet_tiles;

-------------------------------------------------------------------------------
-- numBands
-------------------------------------------------------------------------------

-- A single-band raster reports 1 band; adding a second band reports 2.
WITH rast1 AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8
  ) AS r
), rast2 AS (
  SELECT ST_AddBand(r, '32BF'::text, 0.0::float8, NULL::float8) AS r
  FROM rast1
)
SELECT numBands((SELECT r FROM rast1)) AS num_bands_one,
       numBands((SELECT r FROM rast2)) AS num_bands_two;

-------------------------------------------------------------------------------
-- Shape of a raster
-------------------------------------------------------------------------------

-- The shape of a raster is the one PostGIS reads from the same grid: a banded
-- raster in EPSG:4326, and a band-free one in EPSG:3857 whose grid is skewed,
-- so no two of its nine numbers coincide.
WITH rast(r) AS (VALUES
  (ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8)),
  (ST_MakeEmptyRaster(3, 2, 10.0, 20.0, 1.5, -2.0, 0.5, 0.25, 3857)))
SELECT width(r), height(r), SRID(r), upperLeftX(r), upperLeftY(r), scaleX(r),
  scaleY(r), skewX(r), skewY(r),
  width(r) = ST_Width(r) AND height(r) = ST_Height(r) AND
  SRID(r) = ST_SRID(r) AND upperLeftX(r) = ST_UpperLeftX(r) AND
  upperLeftY(r) = ST_UpperLeftY(r) AND scaleX(r) = ST_ScaleX(r) AND
  scaleY(r) = ST_ScaleY(r) AND skewX(r) = ST_SkewX(r) AND
  skewY(r) = ST_SkewY(r) AS as_postgis
FROM rast;

-------------------------------------------------------------------------------
-- Bands of a raster
-------------------------------------------------------------------------------

-- A band reports its pixel type under the name the RaQuet specification gives
-- it, the name a raquet tile of that type reports, and its nodata value as
-- PostGIS reports it: the value the band states, and NULL for a band stating
-- none.
WITH rast(r) AS (VALUES
  (ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8)),
  (ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '16BSI'::text, 0.0::float8, -9999::float8)))
SELECT bandPixelType(r), ST_BandPixelType(r) AS postgis_name,
  bandHasNoDataValue(r), bandNoDataValue(r),
  bandNoDataValue(r) IS NOT DISTINCT FROM ST_BandNoDataValue(r) AS as_postgis
FROM rast;

-- The band is named by its number, so the second band of a raster answers for
-- itself, and a band the raster does not have is an error.
WITH rast AS (
  SELECT ST_AddBand(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0,
    0.0, 0.0, 4326), '32BF'::text, 0.0::float8, NULL::float8),
    '8BUI'::text, 0::float8, 255::float8) AS r)
SELECT bandPixelType(r, 2), bandHasNoDataValue(r, 2), bandNoDataValue(r, 2)
FROM rast;

WITH rast AS (
  SELECT ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0,
    4326), '32BF'::text, 0.0::float8, NULL::float8) AS r)
SELECT bandNoDataValue(r, 2) FROM rast;

-------------------------------------------------------------------------------
-- reclass
-------------------------------------------------------------------------------

-- A band of values becomes a band of classes. The 3x3 band below holds
-- 10, 20, 30 / 40, 50, 60 / 70, 80, 90, and a range written plainly is HALF
-- OPEN AT THE TOP: 0-50 takes 10, 20, 30 and 40 but NOT 50, which falls in
-- neither range and is left unmapped.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT (s).count AS n, (s).sum AS total, (s).min AS lo, (s).max AS hi
FROM (SELECT ST_SummaryStats(reclass(r, 1, '0-50:1, 51-100:2', '32BF', -9999))
  AS s FROM rast) t;

-- A closing bracket includes the high bound, so [50-100] takes the 50 the
-- plain form dropped and every pixel is mapped.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT (s).count AS n, (s).sum AS total
FROM (SELECT ST_SummaryStats(
  reclass(r, 1, '[0-50):1, [50-100]:2', '32BF', -9999)) AS s FROM rast) t;

-- The pixel type is named in either vocabulary and in any case, the name
-- bandPixelType answers included, so every spelling gives the band one type.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT t, bandPixelType(reclass(r, 1, '0-50:1, 51-100:2', t, 0))
FROM rast, unnest(ARRAY['8BUI', '8bui', 'uint8', 'UINT8',
  bandPixelType(ST_AddBand(ST_MakeEmptyRaster(1, 1, 0, 0, 1), '8BUI'))]) AS t;

-- A band the raster does not have, and an expression stating no mapping, are
-- both errors.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT reclass(r, 2, '0-50:1', '32BF') FROM rast;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT reclass(r, 1, '0-50', '32BF') FROM rast;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT reclass(r, 1, '0-50:1', '8bit') FROM rast;

-------------------------------------------------------------------------------
-- clip
-------------------------------------------------------------------------------

-- A raster keeps the pixels a geometry covers, the others answering nodata.
-- The polygon's edges fall on pixel edges and cover the upper left 2x2 pixels
-- of the band holding 10, 20, 30 / 40, 50, 60 / 70, 80, 90, so the answer is
-- unambiguous; PostGIS's ST_Clip is the oracle, with and without cropping.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
), g AS (
  SELECT ST_GeomFromText('POLYGON((0 1,2 1,2 3,0 3,0 1))', 4326) AS g
)
SELECT ST_DumpValues(clip(r, g), 1) AS cropped,
  ST_DumpValues(clip(r, g, false), 1) AS kept_extent,
  ST_DumpValues(clip(r, g), 1) = ST_DumpValues(ST_Clip(r, g), 1)
    AS cropped_as_postgis,
  ST_DumpValues(clip(r, g, false), 1) = ST_DumpValues(ST_Clip(r, g, false), 1)
    AS kept_as_postgis
FROM rast, g;

-- A geometry away from the upper left corner of the raster keeps the pixels it
-- covers there, at their place: the lower right 2x2 pixels, holding 50, 60 /
-- 80, 90, and the middle column, holding 20 / 50 / 80. PostGIS's ST_Clip is the
-- oracle for the values and for the corner of the result.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
), g(name, g) AS (VALUES
  ('lower right', ST_GeomFromText('POLYGON((1 0,3 0,3 2,1 2,1 0))', 4326)),
  ('middle column', ST_GeomFromText('POLYGON((1 0,2 0,2 3,1 3,1 0))', 4326))
)
SELECT name, ST_DumpValues(clip(r, g), 1) AS cropped,
  ST_UpperLeftX(clip(r, g)) AS ulx, ST_UpperLeftY(clip(r, g)) AS uly,
  ST_DumpValues(clip(r, g), 1) = ST_DumpValues(ST_Clip(r, g), 1) AND
    ST_UpperLeftX(clip(r, g)) = ST_UpperLeftX(ST_Clip(r, g)) AND
    ST_UpperLeftY(clip(r, g)) = ST_UpperLeftY(ST_Clip(r, g))
    AS cropped_as_postgis,
  ST_DumpValues(clip(r, g, false), 1) = ST_DumpValues(ST_Clip(r, g, false), 1)
    AS kept_as_postgis
FROM rast, g ORDER BY name;

-- A geometry in another reference system is refused rather than read as if
-- its coordinates were the raster's.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT clip(r, ST_GeomFromText('POLYGON((0 1,2 1,2 3,0 3,0 1))', 3857))
FROM rast;

-- A pixel the geometry touches is kept where the caller asks for it, where
-- otherwise only a pixel whose centre the geometry covers is. The triangle
-- below covers the centre of the pixel holding 10 alone and touches the ones
-- holding 20 and 40, and spans two pixels each way, since the mask it is burnt
-- into rounds the extent of the geometry to whole pixels; PostGIS's ST_Clip is
-- the oracle, with and without touched.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
), g AS (
  SELECT ST_GeomFromText('POLYGON((0 3,1.8 3,0 1.2,0 3))', 4326) AS g
)
SELECT ST_DumpValues(clip(r, g, false), 1) AS centres,
  ST_DumpValues(clip(r, g, false, true), 1) AS touched,
  ST_DumpValues(clip(r, g, false), 1) = ST_DumpValues(ST_Clip(r, g, false), 1)
    AS centres_as_postgis,
  ST_DumpValues(clip(r, g, false, true), 1) =
    ST_DumpValues(ST_Clip(r, g, false, true), 1) AS touched_as_postgis
FROM rast, g;

-- A clip keeps the bands it names, in the order it names them, and states the
-- nodata value of the pixels the geometry does not cover, one for every band
-- or one per band. PostGIS's ST_Clip over the bands ST_Band extracts is the
-- oracle, and a NULL array of bands keeps every band.
WITH rast AS (
  SELECT ST_SetValues(ST_SetValues(
    ST_AddBand(ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
      '32BF'::text, 0.0::float8, NULL::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]),
    2, 1, 1, ARRAY[ARRAY[1,2,3], ARRAY[4,5,6], ARRAY[7,8,9]]::float8[][]) AS r
), g AS (
  SELECT ST_GeomFromText('POLYGON((0 1,2 1,2 3,0 3,0 1))', 4326) AS g
)
SELECT ST_NumBands(clip(r, ARRAY[2], g)) AS one_band,
  ST_DumpValues(clip(r, ARRAY[2], g), 1) =
    ST_DumpValues(ST_Clip(ST_Band(r, 2), g), 1) AS band_as_postgis,
  ST_DumpValues(c, 1) = ST_DumpValues(p, 1) AND
    ST_DumpValues(c, 2) = ST_DumpValues(p, 2) AS reordered_as_postgis,
  ST_BandNoDataValue(c, 1) AS first_nodata,
  ST_BandNoDataValue(c, 2) AS second_nodata,
  ST_BandNoDataValue(clip(r, ARRAY[1, 2], g, ARRAY[-1]::float8[]), 2)
    AS shared_nodata,
  ST_DumpValues(clip(r, NULL, g), 1) = ST_DumpValues(clip(r, g), 1) AND
    ST_DumpValues(clip(r, NULL, g), 2) = ST_DumpValues(clip(r, g), 2)
    AS every_band
FROM rast, g, LATERAL (
  SELECT clip(r, ARRAY[2, 1], g, ARRAY[-1, -2]::float8[], false) AS c,
    ST_Clip(ST_Band(r, ARRAY[2, 1]), g, ARRAY[-1, -2]::float8[], false) AS p
) AS pair;

-- A band the raster does not have, an empty array of bands and a NULL element
-- are refused rather than read as some other band.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT clip(r, ARRAY[2], ST_GeomFromText('POLYGON((0 1,2 1,2 3,0 3,0 1))', 4326))
FROM rast;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT clip(r, ARRAY[]::integer[],
  ST_GeomFromText('POLYGON((0 1,2 1,2 3,0 3,0 1))', 4326))
FROM rast;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT clip(r, ARRAY[1], ST_GeomFromText('POLYGON((0 1,2 1,2 3,0 3,0 1))', 4326),
  ARRAY[NULL]::float8[])
FROM rast;

-------------------------------------------------------------------------------
-- transform and rescale
-------------------------------------------------------------------------------

-- A raster carried into another reference system states the same coverage
-- read through that system. PostGIS's ST_Transform is the oracle, on the grid
-- and on the values alike, for the default nearest neighbour and for bilinear
-- resampling named without regard to case.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT ST_SRID(transform(r, 3857)) AS srid,
  ST_MetaData(transform(r, 3857)) = ST_MetaData(ST_Transform(r, 3857))
    AS grid_as_postgis,
  ST_DumpValues(transform(r, 3857), 1) = ST_DumpValues(ST_Transform(r, 3857), 1)
    AS values_as_postgis,
  ST_DumpValues(transform(r, 3857, 'bilinear'), 1) =
    ST_DumpValues(ST_Transform(r, 3857, 'Bilinear'), 1) AS bilinear_as_postgis
FROM rast;

-- Halving the pixel size doubles the width and the height. ST_Rescale is the
-- oracle, for a Y scale stated negative as the geotransform states it and
-- positive as PostGIS users write it.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT ST_Width(rescale(r, 0.5, -0.5)) AS w, ST_Height(rescale(r, 0.5, -0.5)) AS h,
  ST_MetaData(rescale(r, 0.5, -0.5)) = ST_MetaData(ST_Rescale(r, 0.5, -0.5))
    AS north_up_grid_as_postgis,
  ST_DumpValues(rescale(r, 0.5, -0.5), 1) =
    ST_DumpValues(ST_Rescale(r, 0.5, -0.5), 1) AS north_up_values_as_postgis,
  ST_MetaData(rescale(r, 0.5, 0.5)) = ST_MetaData(ST_Rescale(r, 0.5, 0.5))
    AS positive_grid_as_postgis,
  ST_DumpValues(rescale(r, 0.5, 0.5), 1) =
    ST_DumpValues(ST_Rescale(r, 0.5, 0.5), 1) AS positive_values_as_postgis
FROM rast;

-- A reprojection needs a target system.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT transform(r, 0) FROM rast;

-- The pixels of the result that lie outside the raster are 0 in a band without a
-- nodata value.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 2, -20.0, 50.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8),
    1, 1, 1, ARRAY[ARRAY[11,12,13], ARRAY[21,22,23]]::float8[][]
  ) AS r
)
SELECT ST_BandNoDataValue(transform(r, 3035), 1) AS nodata,
  ST_DumpValues(transform(r, 3035), 1) AS values
FROM rast;

-- A band is resampled as it is alone, whether the other bands have a nodata
-- value or not.
WITH rast AS (
  SELECT ST_SetValues(ST_SetValues(
    ST_AddBand(ST_AddBand(
      ST_MakeEmptyRaster(3, 2, 0.0, 50.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
      '32BF'::text, 0.0::float8, NULL::float8),
    1, 1, 1, ARRAY[ARRAY[10,-9999,30], ARRAY[40,50,60]]::float8[][]),
    2, 1, 1, ARRAY[ARRAY[1,2,3], ARRAY[4,5,6]]::float8[][]) AS r
)
SELECT b AS band, ST_BandNoDataValue(rescale(r, 0.5, -0.5, 'Bilinear'), b) AS nodata,
  ST_DumpValues(rescale(r, 0.5, -0.5, 'Bilinear'), b) =
    ST_DumpValues(rescale(ST_Band(r, b), 0.5, -0.5, 'Bilinear'), 1) AS as_alone
FROM rast, generate_series(1, 2) b;

-- A pixel size stated for the result fixes its grid, and a raster to align to
-- hands over its reference system, its pixel size, its grid origin and its skew,
-- so every pixel of the result coincides with a pixel of its grid. The grid
-- covers the whole raster, as that of PostGIS since version 3.6.5.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
), result AS (
  SELECT transform(r, 3857, 'NearestNeighbour'::text, 0.125::float8,
      150000.0::float8, -150000.0::float8) AS scaled,
    transform(r, ST_MakeEmptyRaster(1, 1, 50000.0, 350000.0, 100000.0,
      -100000.0, 0.0, 0.0, 3857)) AS aligned
  FROM rast
)
SELECT ST_ScaleX(scaled) AS scalex, ST_ScaleY(scaled) AS scaley,
  ST_DumpValues(scaled, 1) AS scaled, ST_UpperLeftX(aligned) AS aligned_ulx,
  ST_UpperLeftY(aligned) AS aligned_uly, ST_ScaleX(aligned) AS aligned_scalex,
  ST_DumpValues(aligned, 1) AS aligned
FROM result;

-- The last pixel of the result covers the end of the raster, so its value is
-- not lost.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(4, 1, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[1,2,3,9]]::float8[][]
  ) AS r
)
SELECT ST_DumpValues(rescale(r, 3, -3, 'Max'), 1) AS max FROM rast;

-- A raster to align to standing in no reference system states no target.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT transform(r, ST_MakeEmptyRaster(1, 1, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0))
FROM rast;

-- A pixel size giving the result more than 65535 columns or rows, the most a
-- raster holds, states no raster: a pixel of 1 metre over 3 degrees.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT transform(r, 3857, 'NearestNeighbour'::text, 0.125::float8,
  1.0::float8, -1.0::float8)
FROM rast;

-------------------------------------------------------------------------------
-- transformPipeline
-------------------------------------------------------------------------------

-- A raster carried through a coordinate operation states the coverage the
-- operation maps. The UTM zone 31N projection on the WGS84 ellipsoid is the
-- operation GDAL derives from EPSG:4326 to EPSG:32631, so the pipeline answers
-- as transform to that system does, on the grid and on the values, and its
-- inverse answers as transform back. An operation named by its authority code
-- answers as the PROJ string it stands for: the EPSG conversion 16031 is
-- '+proj=utm +zone=31', which states no ellipsoid and so reads PROJ's default.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
), fwd AS (
  SELECT transformPipeline(r, '+proj=utm +zone=31 +ellps=WGS84', 32631) AS p,
    transform(r, 32631) AS t,
    transformPipeline(r, 'urn:ogc:def:coordinateOperation:EPSG::16031', 32631)
      AS c,
    transformPipeline(r, '+proj=utm +zone=31', 32631) AS s
  FROM rast
)
SELECT ST_SRID(p) AS srid,
  ST_MetaData(p) = ST_MetaData(t) AS grid_as_transform,
  ST_DumpValues(p, 1) = ST_DumpValues(t, 1) AS values_as_transform,
  ST_MetaData(c) = ST_MetaData(s) AS code_grid_as_proj_string,
  ST_DumpValues(c, 1) = ST_DumpValues(s, 1) AS code_values_as_proj_string
FROM fwd;

WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
), utm AS (
  SELECT transform(r, 32631) AS u FROM rast
), inv AS (
  SELECT transformPipeline(u, '+proj=utm +zone=31 +ellps=WGS84', 4326, false)
      AS p,
    transform(u, 4326) AS t
  FROM utm
)
SELECT ST_SRID(p) AS srid,
  ST_MetaData(p) = ST_MetaData(t) AS grid_as_transform,
  ST_DumpValues(p, 1) = ST_DumpValues(t, 1) AS values_as_transform
FROM inv;

-- A raster wider than it is high tells the axes apart, on the grid and on the
-- values.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(4, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30,40], ARRAY[50,60,70,80]]::float8[][]
  ) AS r
), fwd AS (
  SELECT transformPipeline(r, '+proj=utm +zone=31 +ellps=WGS84', 32631) AS p,
    transform(r, 32631) AS t
  FROM rast
)
SELECT ST_Width(p) AS w, ST_Height(p) AS h,
  ST_MetaData(p) = ST_MetaData(t) AS grid_as_transform,
  ST_DumpValues(p, 1) = ST_DumpValues(t, 1) AS values_as_transform
FROM fwd;

-- A coordinate reference system is not an operation, an operation must be one
-- PROJ reads, and a raster standing in no system cannot be carried by one.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT transformPipeline(r, 'EPSG:32631', 32631) FROM rast;
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT transformPipeline(r, 'no such operation', 32631) FROM rast;
SELECT transformPipeline(
  ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 0),
    '32BF'::text, 0.0::float8, NULL::float8),
  'urn:ogc:def:coordinateOperation:EPSG::16031', 32631);

-------------------------------------------------------------------------------
-- summaryStats
-------------------------------------------------------------------------------

-- What a band's pixels amount to, taken in one pass, is the record PostGIS's
-- ST_SummaryStats answers: with the nodata pixel in the centre left out, and
-- counted as the value it holds.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,-9999,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT (s).count, (s).sum, (s).mean, round((s).stddev::numeric, 6) AS stddev,
  (s).min, (s).max, as_postgis, all_pixels_as_postgis
FROM (SELECT summaryStats(r) AS s,
    summaryStats(r) = ST_SummaryStats(r) AS as_postgis,
    summaryStats(r, 1, false) = ST_SummaryStats(r, 1, false)
      AS all_pixels_as_postgis
  FROM rast) t;

-- A band whose every pixel is nodata, beside what ST_SummaryStats answers for
-- it, and a band the raster does not have.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, -9999::float8, -9999::float8) AS r
)
SELECT summaryStats(r) AS stats, ST_SummaryStats(r) AS postgis_stats FROM rast;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT summaryStats(r, 2) FROM rast;

-- The accessors read the fields of the record, each answering the field it
-- names; over a band whose every pixel is nodata the count is 0 and the other
-- accessors answer NULL, as the record states no statistic.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,-9999,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT summarystatsCount(s), summarystatsSum(s), summarystatsMean(s),
  round(summarystatsStddev(s)::numeric, 6) AS stddev, summarystatsMin(s),
  summarystatsMax(s),
  summarystatsCount(s) = (s).count AND summarystatsSum(s) = (s).sum AND
    summarystatsMean(s) = (s).mean AND summarystatsStddev(s) = (s).stddev AND
    summarystatsMin(s) = (s).min AND summarystatsMax(s) = (s).max AS as_fields
FROM (SELECT summaryStats(r) AS s FROM rast) t;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, -9999::float8, -9999::float8) AS r
)
SELECT summarystatsCount(s), summarystatsSum(s), summarystatsMean(s),
  summarystatsStddev(s), summarystatsMin(s), summarystatsMax(s)
FROM (SELECT summaryStats(r) AS s FROM rast) t;
-- The accessors read the record of the aggregate as they read that of a band.
WITH tiles AS (
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 1.0::float8, -9999.0::float8) AS r
  UNION ALL
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 1.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 3.0::float8, -9999.0::float8) )
SELECT summarystatsCount(s), summarystatsSum(s), summarystatsMean(s),
  summarystatsStddev(s), summarystatsMin(s), summarystatsMax(s)
FROM (SELECT summaryStatsAgg(r, 1, true) AS s FROM tiles) t;

-------------------------------------------------------------------------------
-- dumpAsPolygons
-------------------------------------------------------------------------------

-- A band states a value per pixel; its polygons state the regions those values
-- cover, one per group of pixels sharing a value, as PostGIS's
-- ST_DumpAsPolygons answers them. The band holds three regions and a nodata
-- pixel. Each polygon carries the reference system of the raster where
-- ST_DumpAsPolygons states none, so the comparison sets it on PostGIS's
-- answer, and a full join shows a region either answer lacks.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[1,1,2], ARRAY[1,2,2], ARRAY[3,3,-9999]]::float8[][]
  ) AS r
), ours AS (
  SELECT (d).val, (d).geom FROM (SELECT dumpAsPolygons(r) AS d FROM rast) t
), pg AS (
  SELECT (d).val, ST_SetSRID((d).geom, 4326) AS geom
  FROM (SELECT ST_DumpAsPolygons(r) AS d FROM rast) t
)
SELECT o.val, ST_SRID(o.geom) AS srid, ST_Area(o.geom) AS area,
  ST_Equals(o.geom, p.geom) AS as_postgis
FROM ours o FULL JOIN pg p ON o.val = p.val
ORDER BY o.val;

-- With the nodata pixels counted, the nodata pixel is a region of its own, as
-- ST_DumpAsPolygons counts it; a band whose every pixel is nodata covers
-- nothing, which both answer with no polygon.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[1,1,2], ARRAY[1,2,2], ARRAY[3,3,-9999]]::float8[][]
  ) AS r
), empty AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, -9999::float8, -9999::float8) AS r
)
SELECT (SELECT count(*) FROM rast, dumpAsPolygons(r, 1, false)) AS regions,
  (SELECT count(*) FROM rast, ST_DumpAsPolygons(r, 1, false)) AS postgis_regions,
  (SELECT count(*) FROM empty, dumpAsPolygons(r)) AS empty_regions,
  (SELECT count(*) FROM empty, ST_DumpAsPolygons(r)) AS postgis_empty_regions;

-- A band the raster does not have is an error.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8) AS r
)
SELECT count(*) FROM rast, dumpAsPolygons(r, 2);

-------------------------------------------------------------------------------
-- Argument names
-------------------------------------------------------------------------------

-- A raster function takes the names of the arguments of its PostGIS
-- counterpart, so a call naming them reads the same with or without the ST_
-- prefix.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999::float8),
    1, 1, 1, ARRAY[ARRAY[10,20,30], ARRAY[40,50,60], ARRAY[70,80,90]]::float8[][]
  ) AS r
)
SELECT summaryStats(r, nband => 1, exclude_nodata_value => false) =
    ST_SummaryStats(r, nband => 1, exclude_nodata_value => false)
    AS summarystats_named,
  ST_DumpValues(reclass(r, nband => 1, reclassexpr => '0-50:1, 50-100:2',
    pixeltype => '8BUI'), 1) =
  ST_DumpValues(ST_Reclass(r, nband => 1, reclassexpr => '0-50:1, 50-100:2',
    pixeltype => '8BUI'), 1) AS reclass_named,
  ST_MetaData(rescale(r, scalex => 0.5, scaley => -0.5)) =
    ST_MetaData(ST_Rescale(r, scalex => 0.5, scaley => -0.5)) AS rescale_named,
  (SELECT count(*) FROM dumpAsPolygons(r, band => 1,
    exclude_nodata_value => false)) =
  (SELECT count(*) FROM ST_DumpAsPolygons(r, band => 1,
    exclude_nodata_value => false)) AS dumpaspolygons_named
FROM rast;

-------------------------------------------------------------------------------
-- raster conversion to stbox
-------------------------------------------------------------------------------

-- The extent of an axis-aligned raster runs from its origin over its scaled
-- size, and the cast form agrees with the function form.
WITH rast AS (
  SELECT ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS r
)
SELECT stbox(r) AS box, stbox(r) = r::stbox AS cast_agrees FROM rast;

-- The extent bears the rotation of the geotransform, so a skewed grid reaches
-- past the box its scale alone would give and the two disagree.
WITH plain AS (
  SELECT ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326) AS r
), skewed AS (
  SELECT ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 1.0, 0.0, 4326) AS r
)
SELECT stbox((SELECT r FROM plain)) AS plain_box,
       stbox((SELECT r FROM skewed)) AS skewed_box,
       stbox((SELECT r FROM plain)) <> stbox((SELECT r FROM skewed))
         AS skew_moves_the_extent;

-- The box states the reference system the raster is in, not a fixed one.
SELECT stbox(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 3857))
  AS box_in_3857;

-- The footprint carries the stbox operators, so a raster column is searched by
-- spatial overlap.
SELECT stbox(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326)) &&
       stbox 'SRID=4326;STBOX X((1,1),(2,2))' AS overlaps_region;

-------------------------------------------------------------------------------
-- Arithmetic of rasters
-------------------------------------------------------------------------------

-- The normalized difference of two unsigned 16-bit bands is the ratio itself,
-- since the result is a 64-bit float band: a negative difference, a ratio
-- between zero and one, and the 0 where the two bands agree are kept.
WITH bands AS (
  SELECT
    ST_SetValues(ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '16BUI'::text, 0.0::float8, NULL::float8), 1, 1, 1,
      ARRAY[[3000, 500, 2000], [4000, 1000, 6000], [100, 0, 65535]]
        ::double precision[][]) AS nir,
    ST_SetValues(ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '16BUI'::text, 0.0::float8, NULL::float8), 1, 1, 1,
      ARRAY[[1000, 1500, 2000], [1000, 3000, 2000], [300, 1, 0]]
        ::double precision[][]) AS red
)
SELECT ST_BandPixelType((nir - red) / (nir + red), 1) AS pixeltype,
  ST_DumpValues((nir - red) / (nir + red), 1) AS ndvi,
  ST_DumpValues(nir - red, 1) AS difference,
  ST_DumpValues(nir * red, 1) AS product
FROM bands;

-- The function forms answer what the operators answer.
WITH bands AS (
  SELECT
    ST_SetValues(ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '16BUI'::text, 0.0::float8, NULL::float8), 1, 1, 1,
      ARRAY[[3000, 500, 2000], [4000, 1000, 6000], [100, 0, 65535]]
        ::double precision[][]) AS nir,
    ST_SetValues(ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '16BUI'::text, 0.0::float8, NULL::float8), 1, 1, 1,
      ARRAY[[1000, 1500, 2000], [1000, 3000, 2000], [300, 1, 0]]
        ::double precision[][]) AS red
)
SELECT ST_DumpValues(rasterAdd(nir, red), 1) = ST_DumpValues(nir + red, 1)
    AS add_agrees,
  ST_DumpValues(rasterSub(nir, red), 1) = ST_DumpValues(nir - red, 1)
    AS sub_agrees,
  ST_DumpValues(rasterMul(nir, red), 1) = ST_DumpValues(nir * red, 1)
    AS mul_agrees,
  ST_DumpValues(rasterDiv(nir, nir + red), 1) =
    ST_DumpValues(nir / (nir + red), 1)
    AS div_agrees
FROM bands;

-- A raster and a number, the number on either side; an integer literal is
-- read as the float it stands for. The nodata pixel stays nodata, with the
-- nodata value of the raster.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, -9999.0::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, -9999.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS r
)
SELECT ST_DumpValues(r - 10, 1) AS minus_ten,
  ST_DumpValues(100 - r, 1) AS hundred_minus,
  ST_DumpValues(r * 0.5, 1) AS half,
  ST_DumpValues(2520.0 / r, 1) AS divided_into,
  ST_DumpValues(r + r, 1) AS twice,
  ST_BandNoDataValue(r - 10, 1) AS nodata
FROM rast;

-- A derived raster is read along a trajectory as any raster is: the depth
-- minus the draught of a vessel.
WITH rast AS (
  SELECT ST_SetValues(
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 0.0::float8, NULL::float8
    ),
    1, 1, 1,
    ARRAY[[10.0::float4, 20.0::float4, 30.0::float4],
          [40.0::float4, 50.0::float4, 60.0::float4],
          [70.0::float4, 80.0::float4, 90.0::float4]]
  ) AS depth
)
SELECT rasterValue(tgeompoint 'SRID=4326;[POINT(0.5 2.5)@2001-01-01,
  POINT(2.5 2.5)@2001-01-02, POINT(0.5 0.5)@2001-01-03]', depth - 8.5)::text
  AS clearance
FROM rast;

-- Two rasters are operated over the pixels they share: the grid one pixel to
-- the east shares two columns, and grids sharing no pixel have no result.
WITH rast AS (
  SELECT ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 1.0::float8, NULL::float8) AS r,
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 1.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 2.0::float8, NULL::float8) AS east1,
    ST_AddBand(
      ST_MakeEmptyRaster(3, 3, 10.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
      '32BF'::text, 2.0::float8, NULL::float8) AS east10
)
SELECT ST_MetaData(r + east1) AS shared_grid,
  ST_DumpValues(r + east1, 1) AS shared_values,
  (r + east10) IS NULL AS disjoint_is_null
FROM rast;

-- A division by zero is an error, whether the divisor is a number or a pixel.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8) AS r
)
SELECT r / 0 FROM rast;
-- A divisor of a magnitude below 1e-6 is not zero
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '64BF'::text, 1.0::float8, NULL::float8) AS r
)
SELECT ST_DumpValues(r / 0.5e-6, 1) FROM rast;
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8) AS r
)
SELECT r / (r - r) FROM rast;

-- Rasters on different grids, in different reference systems or with
-- different numbers of bands are not operated.
SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8) +
  ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.5, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8);
SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8) +
  ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 1.0::float8, NULL::float8);
SELECT ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8) +
  ST_AddBand(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8),
    '32BF'::text, 1.0::float8, NULL::float8);

-------------------------------------------------------------------------------
-- Terrain of rasters
-------------------------------------------------------------------------------

-- The ruggedness and the topographic position of each pixel from its eight
-- neighbours; the nodata pixel stays nodata, and a nodata neighbour takes the
-- value of the pixel it surrounds.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT ST_DumpValues(tri(r), 1) AS tri, ST_DumpValues(tpi(r), 1) AS tpi,
  ST_BandPixelType(tri(r), 1) AS pixeltype
FROM dem;

-- Interpolating the nodata pixel first gives it the mean of its neighbours
-- weighted by the inverse of their distances, 35.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT ST_DumpValues(tri(r, interpolate_nodata => true), 1) AS tri,
  ST_DumpValues(tpi(r, interpolate_nodata => true), 1) AS tpi
FROM dem;

-- Every function answers what PostGIS answers over the same raster, but the
-- slope in radians: PostGIS compares the units in upper case to 'rad', so its
-- radians are degrees.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT
  round(((ST_SummaryStats(slope(r, 1, '64BF'))).sum)::numeric, 9) =
    round(((ST_SummaryStats(ST_Slope(r, 1, '64BF'))).sum)::numeric, 9)
    AS slope_degrees,
  round(((ST_SummaryStats(slope(r, 1, '64BF', 'PERCENT'))).sum)::numeric, 9) =
    round(((ST_SummaryStats(ST_Slope(r, 1, '64BF', 'PERCENT'))).sum)::numeric,
    9) AS slope_percent,
  round(((ST_SummaryStats(slope(r, 1, '64BF', scale => 2.0))).sum)::numeric,
    9) = round(((ST_SummaryStats(ST_Slope(r, 1, '64BF', scale => 2.0))).sum)
    ::numeric, 9) AS slope_scale,
  round(((ST_SummaryStats(slope(r, 1, '64BF', interpolate_nodata => true)))
    .sum)::numeric, 9) = round(((ST_SummaryStats(ST_Slope(r, 1, '64BF',
    interpolate_nodata => true))).sum)::numeric, 9) AS slope_interpolated,
  ST_DumpValues(tri(r, 1, '64BF'), 1) =
    ST_DumpValues(ST_TRI(r, 1, '64BF'), 1) AS tri,
  ST_DumpValues(tpi(r, 1, '64BF', true), 1) =
    ST_DumpValues(ST_TPI(r, 1, '64BF', true), 1) AS tpi_interpolated
FROM dem;

-- The terrain functions read the pixel type in either vocabulary
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT
  ST_DumpValues(slope(r, 1, 'float64'), 1) =
    ST_DumpValues(slope(r, 1, '64BF'), 1) AS slope,
  ST_DumpValues(tri(r, 1, 'Float64'), 1) =
    ST_DumpValues(tri(r, 1, '64bf'), 1) AS tri
FROM dem;

-- A plane rising by 1 for each pixel to the east: 45 degrees, 100 percent,
-- and pi/4 radians, where PostGIS answers 45.
WITH plane AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[0, 1, 2], [0, 1, 2], [0, 1, 2]]::double precision[][]) AS r
)
SELECT ST_Value(slope(r), 2, 2) AS degrees,
  ST_Value(slope(r, units => 'PERCENT'), 2, 2) AS percent,
  round(ST_Value(slope(r, 1, '64BF', 'RADIANS'), 2, 2)::numeric, 9) =
    round((pi() / 4)::numeric, 9) AS radians_quarter_pi,
  ST_Value(ST_Slope(r, 1, '32BF', 'RADIANS'), 2, 2) AS postgis_radians
FROM plane;

-- A custom extent decides the grid of the result, and one left NULL is the
-- extent of the raster.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT ST_MetaData(tri(r, 1, ST_MakeEmptyRaster(2, 2, 1.0, 3.0, 1.0, -1.0,
    0.0, 0.0, 3857))) AS grid,
  ST_DumpValues(tri(r, 1, ST_MakeEmptyRaster(2, 2, 1.0, 3.0, 1.0, -1.0,
    0.0, 0.0, 3857)), 1) AS tri,
  ST_DumpValues(tri(r, 1, NULL::raster), 1) = ST_DumpValues(tri(r), 1)
    AS null_extent
FROM dem;

-- Units, a pixel type or a band the raster does not have, a zero scale and a
-- custom extent on another grid are refused.
SELECT slope(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), units => 'furlongs');
SELECT slope(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), pixeltype => '99XX');
SELECT tri(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 2);
SELECT slope(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), scale => 0.0);
SELECT tpi(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 1,
  ST_MakeEmptyRaster(2, 2, 0.5, 3.0, 1.0, -1.0, 0.0, 0.0, 4326));

-------------------------------------------------------------------------------
-- Statistics over a neighbourhood
-------------------------------------------------------------------------------

-- The mean of the 3x3 neighbourhood of each pixel, whose nodata pixels and
-- those outside the raster are skipped.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT ST_DumpValues(mapAlgebra(r, 1, 'MEAN', '64BF', distancex => 1,
  distancey => 1), 1)::numeric(20,6)[] AS mean
FROM dem;

-- Every statistic, over every neighbourhood up to 2 pixels on each side, is
-- the raster PostGIS answers by ST_MapAlgebra with its 4ma callback, byte for
-- byte. The distance is zero along both axes or along none, since PostGIS
-- before 3.6.5 reads the pixel alone where it is zero along one of them.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT stat, count(*) AS cases,
  count(*) FILTER (WHERE ST_AsHexWKB(mapAlgebra(r, 1, stat, '64BF', 'FIRST',
    NULL, dx, dy)) = ST_AsHexWKB(ST_MapAlgebra(r, 1,
    ('st_' || lower(stat) || '4ma(double precision[], integer[], text[])')
    ::regprocedure, '64BF', 'FIRST', NULL, dx, dy))) AS same
FROM dem, unnest(ARRAY['MIN', 'MAX', 'SUM', 'MEAN', 'RANGE', 'STDDEV']) stat,
  generate_series(0, 2) dx, generate_series(0, 2) dy
WHERE (dx = 0) = (dy = 0)
GROUP BY stat ORDER BY stat;

-- A neighbourhood whose distance is zero along one axis only is a part of the
-- column or of the row of the pixel, whose nodata pixels are skipped.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT ST_DumpValues(mapAlgebra(r, 1, 'SUM', '64BF', distancex => 0,
  distancey => 2), 1) AS column_sum,
  ST_DumpValues(mapAlgebra(r, 1, 'SUM', '64BF', distancex => 1,
  distancey => 0), 1) AS row_sum
FROM dem;

-- A pixel type left NULL is the one of the band, every extent type but CUSTOM
-- is the extent of the raster, and CUSTOM takes the grid of its extent.
WITH dem AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(4, 4, 0.0, 4.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[10, 20, 30, 40], [15, 25, -9999, 45], [20, 30, 40, 50],
          [25, 35, 45, 55]]::double precision[][]) AS r
)
SELECT ST_BandPixelType(mapAlgebra(r, 1, 'mean', distancex => 1,
    distancey => 1), 1) AS pixeltype,
  ST_MetaData(mapAlgebra(r, 1, 'MEAN', '64BF', 'union', NULL, 1, 1)) AS union,
  ST_MetaData(mapAlgebra(r, 1, 'SUM', '64BF', 'CUSTOM',
    ST_MakeEmptyRaster(2, 2, 1.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857), 1, 1))
    AS custom,
  ST_DumpValues(mapAlgebra(r, 1, 'SUM', '64BF', 'CUSTOM',
    ST_MakeEmptyRaster(2, 2, 1.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857), 1, 1), 1)
    AS custom_sum
FROM dem;

-- A band stating no nodata value lends its minimum value to the result.
WITH plane AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[0, 1, 2], [0, 1, 2], [0, 1, 2]]::double precision[][]) AS r
)
SELECT ST_BandNoDataValue(mapAlgebra(r, 1, 'MAX', '64BF', distancex => 1,
    distancey => 1), 1)::float4 AS nodata,
  ST_DumpValues(mapAlgebra(r, 1, 'MAX', '64BF', distancex => 1,
    distancey => 1), 1) AS max
FROM plane;

-- A statistic, an extent type, a pixel type or a band the raster does not
-- have, a negative distance, CUSTOM without an extent and a custom extent on
-- another grid are refused.
SELECT mapAlgebra(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 1, 'DISTINCT');
SELECT mapAlgebra(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 1, 'MEAN',
  extenttype => 'BOGUS');
SELECT mapAlgebra(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 1, 'MEAN', '99XX');
SELECT mapAlgebra(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 2, 'MEAN');
SELECT mapAlgebra(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 1, 'MEAN',
  distancex => -1);
SELECT mapAlgebra(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 1, 'MEAN',
  extenttype => 'CUSTOM');
SELECT mapAlgebra(ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0,
  0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 1, 'MEAN',
  extenttype => 'CUSTOM',
  customextent => ST_MakeEmptyRaster(2, 2, 0.5, 3.0, 1.0, -1.0, 0.0, 0.0,
  4326));

-------------------------------------------------------------------------------
-- Value count of rasters
-------------------------------------------------------------------------------

-- The rows of every distinct value of a band, with nodata left out and kept,
-- rounded to tenths, and of the values searched.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[1.24, 1.26, -9999], [2, 2, 2], [3, 1.24, 2]]::double precision[][])
    AS r
)
SELECT 'all' AS form, round(value::numeric, 6) AS value, count
FROM rast, valueCount(r)
UNION ALL
SELECT 'nodata kept', round(value::numeric, 6), count
FROM rast, valueCount(r, 1, false)
UNION ALL
SELECT 'tenths', round(value::numeric, 6), count
FROM rast, valueCount(r, 1, true, NULL::float[], 0.1)
UNION ALL
SELECT 'searched', round(value::numeric, 6), count
FROM rast, valueCount(r, ARRAY[2, 7]::float[])
ORDER BY 1, 2;

-- Every form answers what PostGIS answers over the same raster.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[1.24, 1.26, -9999], [2, 2, 2], [3, 1.24, 2]]::double precision[][])
    AS r
)
SELECT
  (SELECT array_agg((value, count) ORDER BY value) FROM valueCount(r)) =
  (SELECT array_agg((value, count) ORDER BY value) FROM ST_ValueCount(r))
    AS count_rows,
  (SELECT array_agg((value, count) ORDER BY value)
     FROM valueCount(r, 1, ARRAY[2, 3]::float[])) =
  (SELECT array_agg((value, count) ORDER BY value)
     FROM ST_ValueCount(r, 1, ARRAY[2, 3]::double precision[]))
    AS count_band_searched,
  (SELECT array_agg((value, percent) ORDER BY value)
     FROM valuePercent(r, 1, false)) =
  (SELECT array_agg((value, percent) ORDER BY value)
     FROM ST_ValuePercent(r, 1, false)) AS percent_rows,
  (SELECT array_agg((value, percent) ORDER BY value)
     FROM valuePercent(r, ARRAY[2]::float[], 0.5)) =
  (SELECT array_agg((value, percent) ORDER BY value)
     FROM ST_ValuePercent(r, ARRAY[2]::double precision[], 0.5))
    AS percent_searched,
  valueCount(r, 2::float) = ST_ValueCount(r, 2::double precision)
    AS count_value,
  valueCount(r, 1, 7::float) = ST_ValueCount(r, 1, 7::double precision)
    AS count_absent_value,
  valuePercent(r, 1, false, 2::float) =
    ST_ValuePercent(r, 1, false, 2::double precision) AS percent_value
FROM rast;

-- The share of each value, and of one value.
WITH rast AS (
  SELECT ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[1.24, 1.26, -9999], [2, 2, 2], [3, 1.24, 2]]::double precision[][])
    AS r
)
SELECT round(value::numeric, 6) AS value, percent,
  valuePercent(r, 2::float) AS percent_of_two
FROM rast, valuePercent(r)
ORDER BY 1;

-- A band stating that every pixel is nodata answers no row where nodata is
-- left out, and the nodata value over every pixel where it is kept.
WITH rast AS (
  SELECT ST_AddBand(
    ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, -9999.0::float8, -9999.0::float8) AS r
)
SELECT (SELECT count(*) FROM valueCount(r)) AS rows_nodata_left_out,
  (SELECT array_agg((value, count)) FROM valueCount(r, 1, false))
    AS rows_nodata_kept,
  valueCount(r, -9999::float) AS count_of_nodata
FROM rast;

-- A band the raster does not have is an error, where PostGIS answers NULL.
SELECT * FROM valueCount(ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0,
  -1.0, 0.0, 0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8), 2);

-- A search value is a finite number, alone and in an array.
SELECT valueCount(ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0,
  -1.0, 0.0, 0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8),
  float 'NaN');
SELECT valuePercent(ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0,
  -1.0, 0.0, 0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8),
  float 'Infinity');
SELECT * FROM valueCount(ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0,
  -1.0, 0.0, 0.0, 4326), '32BF'::text, 1.0::float8, NULL::float8),
  ARRAY[1, 'NaN']::float[]);

-------------------------------------------------------------------------------
-- Alignment of rasters
-------------------------------------------------------------------------------

-- Whether two rasters lie on the same grid, and why not, as PostGIS answers:
-- the grid one pixel to the east is aligned, the one half a pixel to the east
-- and the one with another scale are not.
WITH r AS (SELECT
  ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS base,
  ST_MakeEmptyRaster(3, 3, 1.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS east1,
  ST_MakeEmptyRaster(3, 3, 0.5, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS easthalf,
  ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 2.0, -1.0, 0.0, 0.0, 4326) AS scalex2)
SELECT sameAlignment(base, east1) AS east1,
  sameAlignment(base, easthalf) AS easthalf,
  notSameAlignmentReason(base, east1) AS reason_east1,
  notSameAlignmentReason(base, easthalf) AS reason_easthalf,
  notSameAlignmentReason(base, scalex2) AS reason_scalex2,
  notSameAlignmentReason(base, scalex2) =
    ST_NotSameAlignmentReason(base, scalex2) AS reason_as_postgis
FROM r;

-- The aggregate over a column of tiles, under its canonical name and its
-- bare one; an aggregate over no raster answers NULL.
WITH r AS (SELECT
  ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS base,
  ST_MakeEmptyRaster(3, 3, 1.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS east1,
  ST_MakeEmptyRaster(3, 3, 0.5, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS easthalf)
SELECT
  (SELECT sameAlignment(x) FROM (VALUES (base), (east1)) t(x))
    AS aligned,
  (SELECT sameAlignment(x) FROM (VALUES (base), (east1), (easthalf)) t(x))
    AS misaligned,
  (SELECT sameAlignment(x) FROM (VALUES (base), (east1)) t(x)) AS bare_name,
  (SELECT sameAlignment(x) FROM (VALUES (base), (east1), (easthalf)) t(x))
    = (SELECT ST_SameAlignment(x) FROM (VALUES (base), (east1), (easthalf))
    t(x)) AS as_postgis,
  (SELECT sameAlignment(x) FROM (SELECT base WHERE false) t(x)) IS NULL
    AS empty_is_null
FROM r;

-- A NULL raster of the column is skipped, as setUnion skips a NULL set,
-- where PostGIS answers NULL; a column of NULL rasters answers NULL.
WITH r AS (SELECT
  ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS base,
  ST_MakeEmptyRaster(3, 3, 1.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326) AS east1)
SELECT
  (SELECT sameAlignment(x) FROM (VALUES (base), (NULL::raster), (east1))
    t(x)) AS null_skipped,
  (SELECT ST_SameAlignment(x) FROM (VALUES (base), (NULL::raster), (east1))
    t(x)) IS NULL AS postgis_null,
  (SELECT sameAlignment(x) FROM (VALUES (NULL::raster), (NULL::raster))
    t(x)) IS NULL AS all_null_is_null
FROM r;

-- Two reference systems are refused, where PostGIS answers false.
SELECT sameAlignment(
  ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326),
  ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857));
SELECT sameAlignment(x) FROM (VALUES
  (ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 4326)),
  (ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857))) t(x);


-------------------------------------------------------------------------------
-- Pixels as points and values as arrays
-------------------------------------------------------------------------------

-- A 3x2 raster over 2x1 unit pixels from (10, 20): a 32BF band holding 1.5,
-- nodata, 3 / 4, 5, 6 with -9999 as its nodata value, and an 8BUI band
-- holding 7 without one.
CREATE TEMP TABLE tbl_pixels AS
SELECT ST_SetValues(ST_AddBand(ST_AddBand(
    ST_MakeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8),
    '8BUI'::text, 7.0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[1.5, -9999, 3], [4, 5, 6]]::double precision[][]) AS r;

SELECT ST_AsText(geom), val, x, y FROM tbl_pixels, pixelAsPoints(r);
SELECT dumpValues(r, 1) AS band1, dumpValues(r, 1, false) AS band1_nodata
FROM tbl_pixels;
SELECT d.* FROM tbl_pixels, dumpValues(r) d;

-- Every pixel and every array is the one PostGIS answers, the points byte
-- for byte, over each band, keeping or leaving out the nodata pixels, and
-- the arrays in the order of the bands asked for.
SELECT b, e,
  (SELECT array_agg(ROW(ST_AsHEXEWKB(geom), val, x, y)::text ORDER BY y, x)
    FROM pixelAsPoints(r, b, e)) =
  (SELECT array_agg(ROW(ST_AsHEXEWKB(geom), val, x, y)::text ORDER BY y, x)
    FROM ST_PixelAsPoints(r, b, e)) AS points,
  dumpValues(r, b, e) IS NOT DISTINCT FROM ST_DumpValues(r, b, e) AS band,
  (SELECT array_agg(ROW(nband, valarray)::text) FROM dumpValues(r,
    ARRAY[b, 3 - b], e)) =
  (SELECT array_agg(ROW(nband, valarray)::text) FROM ST_DumpValues(r,
    ARRAY[b, 3 - b], e)) AS bands
FROM tbl_pixels, generate_series(1, 2) b, unnest(ARRAY[true, false]) e
ORDER BY b, e;

-- The corner of a pixel of a skewed raster carries the skew.
SELECT ST_AsText(geom), val, x, y FROM pixelAsPoints(ST_AddBand(
  ST_MakeEmptyRaster(2, 1, 0.0, 0.0, 1.0, -1.0, 0.5, 0.0, 3857), '8BUI'::text,
  1.0::float8, NULL::float8));

-- A band the raster does not have is refused, where PostGIS answers no row.
SELECT count(*) FROM tbl_pixels, pixelAsPoints(r, 3);
SELECT dumpValues(r, 3) FROM tbl_pixels;
SELECT count(*) FROM tbl_pixels, dumpValues(r, ARRAY[3]);
-- A NULL band number is refused, where PostGIS skips it.
SELECT count(*) FROM tbl_pixels, dumpValues(r, ARRAY[1, NULL]);

DROP TABLE tbl_pixels;

-------------------------------------------------------------------------------
-- Union of rasters
-------------------------------------------------------------------------------

-- Three tiles: the second overlaps the first one pixel east and one south,
-- the third holds one band and touches the second at one pixel.
CREATE TEMP TABLE tbl_union_tiles AS
SELECT 1 AS id, ST_SetValues(ST_SetValues(ST_AddBand(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8),
    '16BUI'::text, 0.0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[1, 2, 3], [4, -9999, 6], [7, 8, 9]]::double precision[][]),
    2, 1, 1, ARRAY[[10, 20, 30], [40, 50, 60], [70, 80, 90]]
    ::double precision[][]) AS r
UNION ALL
SELECT 2, ST_SetValues(ST_SetValues(ST_AddBand(ST_AddBand(
    ST_MakeEmptyRaster(3, 3, 1.0, 2.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8),
    '16BUI'::text, 0.0::float8, NULL::float8), 1, 1, 1,
    ARRAY[[5, 5, 5], [5, 5, -9999], [5, 5, 5]]::double precision[][]),
    2, 1, 1, ARRAY[[1, 1, 1], [1, 1, 1], [1, 1, 1]]::double precision[][])
UNION ALL
SELECT 3, ST_SetValues(ST_AddBand(
    ST_MakeEmptyRaster(2, 2, 3.0, 3.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1, 1,
    ARRAY[[2, 4], [6, 8]]::double precision[][]);

SELECT ST_DumpValues(rasterUnion(r, 'MAX' ORDER BY id), 1) AS max,
  ST_DumpValues(rasterUnion(r, 'MEAN' ORDER BY id), 1) AS mean
FROM tbl_union_tiles;

-- The example of the manual: the mean of two overlapping tiles.
WITH tiles AS (
  SELECT 1 AS id, ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
    0.0, 0.0, 3857), '32BF'::text, 1.0::float8, -9999.0::float8) AS r
  UNION ALL
  SELECT 2, ST_AddBand(ST_MakeEmptyRaster(2, 2, 1.0, 1.0, 1.0, -1.0, 0.0,
    0.0, 3857), '32BF'::text, 3.0::float8, -9999.0::float8) )
SELECT ST_DumpValues(rasterUnion(r, 'MEAN' ORDER BY id), 1) FROM tiles;

-- Every pixel operation, over every band or over the first one, is the
-- raster PostGIS's ST_Union answers, byte for byte, regardless of case.
SELECT t,
  ST_AsHexWKB(rasterUnion(r, t ORDER BY id)) =
    ST_AsHexWKB(ST_Union(r, t ORDER BY id)) AS every_band,
  ST_AsHexWKB(rasterUnion(r, 1, t ORDER BY id)) =
    ST_AsHexWKB(ST_Union(r, 1, t ORDER BY id)) AS band1,
  ST_AsHexWKB(rasterUnion(r, lower(t) ORDER BY id)) =
    ST_AsHexWKB(ST_Union(r, t ORDER BY id)) AS lower_case
FROM tbl_union_tiles,
  unnest(ARRAY['LAST', 'FIRST', 'MIN', 'MAX', 'COUNT', 'SUM', 'MEAN',
    'RANGE']) t
GROUP BY t ORDER BY t;

-- Without a pixel operation, LAST; without a band, every band.
SELECT ST_AsHexWKB(rasterUnion(r ORDER BY id)) =
    ST_AsHexWKB(ST_Union(r ORDER BY id)) AS every_band,
  ST_AsHexWKB(rasterUnion(r, 1 ORDER BY id)) =
    ST_AsHexWKB(ST_Union(r, 1 ORDER BY id)) AS band1,
  ST_AsHexWKB(rasterUnion(r, 2, 'SUM' ORDER BY id)
    FILTER (WHERE id < 3)) =
    ST_AsHexWKB(ST_Union(r, 2, 'SUM' ORDER BY id) FILTER (WHERE id < 3))
    AS band2
FROM tbl_union_tiles;

-- A NULL raster is skipped, and a group of no raster answers NULL.
SELECT ST_AsHexWKB(rasterUnion(r, 'SUM' ORDER BY id)) =
    ST_AsHexWKB(ST_Union(r, 'SUM' ORDER BY id) FILTER (WHERE r IS NOT NULL))
    AS null_skipped,
  rasterUnion(r, 'SUM') FILTER (WHERE r IS NULL) IS NULL AS all_null,
  rasterUnion(r) FILTER (WHERE false) IS NULL AS none
FROM (SELECT id, r FROM tbl_union_tiles UNION ALL SELECT 4, NULL) t;

-- The states of parallel workers are combined into the union of every
-- raster, which an operation independent of the order of the rasters answers
-- whatever the plan.
SET parallel_setup_cost = 0;
SET parallel_tuple_cost = 0;
SET min_parallel_table_scan_size = 0;
SET max_parallel_workers_per_gather = 2;
CREATE TABLE tbl_union_many AS
SELECT i, ST_AddBand(ST_MakeEmptyRaster(2, 2, (i % 10)::float8,
    (i / 10)::float8, 1.0, -1.0, 0.0, 0.0, 3857), '32BF'::text,
    (i % 7)::float8, -9999.0::float8) AS r
FROM generate_series(1, 200) i;
EXPLAIN (COSTS OFF) SELECT rasterUnion(r, 'SUM') FROM tbl_union_many;
SELECT
  ST_AsHexWKB(rasterUnion(r, 'MIN')) = (SELECT ST_AsHexWKB(ST_Union(r, 'MIN'
    ORDER BY i)) FROM tbl_union_many) AS min,
  ST_AsHexWKB(rasterUnion(r, 'MAX')) = (SELECT ST_AsHexWKB(ST_Union(r, 'MAX'
    ORDER BY i)) FROM tbl_union_many) AS max,
  ST_AsHexWKB(rasterUnion(r, 'COUNT')) = (SELECT ST_AsHexWKB(ST_Union(r,
    'COUNT' ORDER BY i)) FROM tbl_union_many) AS count,
  ST_AsHexWKB(rasterUnion(r, 'SUM')) = (SELECT ST_AsHexWKB(ST_Union(r, 'SUM'
    ORDER BY i)) FROM tbl_union_many) AS sum,
  ST_AsHexWKB(rasterUnion(r, 'MEAN')) = (SELECT ST_AsHexWKB(ST_Union(r,
    'MEAN' ORDER BY i)) FROM tbl_union_many) AS mean,
  ST_AsHexWKB(rasterUnion(r, 'RANGE')) = (SELECT ST_AsHexWKB(ST_Union(r,
    'RANGE' ORDER BY i)) FROM tbl_union_many) AS range
FROM tbl_union_many;
RESET parallel_setup_cost;
RESET parallel_tuple_cost;
RESET min_parallel_table_scan_size;
RESET max_parallel_workers_per_gather;
DROP TABLE tbl_union_many;

-- A pixel operation outside those named, a band a raster lacks, a negative
-- band, two reference systems and two grids are refused.
SELECT rasterUnion(r, 'BOGUS') FROM tbl_union_tiles;
SELECT rasterUnion(r, 2) FROM tbl_union_tiles;
SELECT rasterUnion(r, -1) FROM tbl_union_tiles;
SELECT rasterUnion(r) FROM (VALUES
  (ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 4326),
    '32BF'::text, 1.0::float8, NULL::float8)),
  (ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 1.0::float8, NULL::float8))) t(r);
SELECT rasterUnion(r) FROM (VALUES
  (ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 1.0::float8, NULL::float8)),
  (ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.5, 2.0, 1.0, -1.0, 0.0, 0.0, 3857),
    '32BF'::text, 1.0::float8, NULL::float8))) t(r);

-------------------------------------------------------------------------------
-- Summary statistics of many rasters
-------------------------------------------------------------------------------

-- What the pixels of a band amount to over the tiles of the union.
SELECT (s).count, (s).sum, round((s).mean::numeric, 6) AS mean,
  round((s).stddev::numeric, 6) AS stddev, (s).min, (s).max
FROM (SELECT summaryStatsAgg(r, 1, true ORDER BY id) AS s
  FROM tbl_union_tiles) t;
SELECT (s).count, (s).sum, round((s).mean::numeric, 6) AS mean,
  round((s).stddev::numeric, 6) AS stddev, (s).min, (s).max
FROM (SELECT summaryStatsAgg(r, 2, false ORDER BY id) AS s
  FROM tbl_union_tiles WHERE id < 3) t;

-- The example of the manual: the statistics of two overlapping tiles.
WITH tiles AS (
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0,
    3857), '32BF'::text, 1.0::float8, -9999.0::float8) AS r
  UNION ALL
  SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 1.0, 1.0, 1.0, -1.0, 0.0, 0.0,
    3857), '32BF'::text, 3.0::float8, -9999.0::float8) )
SELECT (summaryStatsAgg(r, 1, true)).* FROM tiles;

-- Every band, leaving nodata out or counting it, is the record PostGIS's
-- ST_SummaryStatsAgg answers reading every pixel, and so is the form without
-- a band.
SELECT b, e, summaryStatsAgg(r, b, e ORDER BY id) =
    ST_SummaryStatsAgg(r, b, e, 1.0 ORDER BY id) AS postgis
FROM tbl_union_tiles,
  (VALUES (1, true), (1, false), (2, true), (2, false)) v(b, e)
WHERE b = 1 OR id < 3
GROUP BY b, e ORDER BY b, e;
SELECT summaryStatsAgg(r, false ORDER BY id) =
    ST_SummaryStatsAgg(r, false, 1.0 ORDER BY id) AS without_band
FROM tbl_union_tiles;

-- Over one raster, the statistics of summaryStats.
SELECT t.id, summaryStatsAgg(t.r, 1, true) = (SELECT summaryStats(u.r, 1,
    true) FROM tbl_union_tiles u WHERE u.id = t.id) AS one
FROM tbl_union_tiles t GROUP BY t.id ORDER BY t.id;

-- A NULL raster is skipped, a group of no raster answers NULL, and a band
-- whose every pixel is nodata counts none, as for PostGIS.
SELECT summaryStatsAgg(r, 1, true ORDER BY id) =
    ST_SummaryStatsAgg(r, 1, true, 1.0 ORDER BY id) AS null_skipped
FROM (SELECT id, r FROM tbl_union_tiles UNION ALL SELECT 4, NULL) t;
SELECT summaryStatsAgg(r, 1, true) IS NULL AS none
FROM tbl_union_tiles WHERE false;
SELECT (summaryStatsAgg(r, 1, true)).*
FROM (VALUES (ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0, 0.0,
  0.0, 3857), '32BF'::text, -9999.0::float8, -9999.0::float8))) t(r);

-- The states of parallel workers are combined into the statistics of every
-- pixel: the count, sum, smallest and largest value are those of PostGIS,
-- and the mean and the standard deviation agree to ten decimals.
SET parallel_setup_cost = 0;
SET parallel_tuple_cost = 0;
SET min_parallel_table_scan_size = 0;
SET max_parallel_workers_per_gather = 2;
CREATE TABLE tbl_stats_many AS
SELECT i, ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0,
    -1.0, 0.0, 0.0, 3857), '32BF'::text, 0.0::float8, -9999.0::float8), 1, 1,
    1, ARRAY[[i % 7, i % 5], [i % 3, -9999]]::double precision[][]) AS r
FROM generate_series(1, 200) i;
EXPLAIN (COSTS OFF) SELECT summaryStatsAgg(r, 1, true) FROM tbl_stats_many;
WITH s AS (SELECT summaryStatsAgg(r, 1, true) AS a FROM tbl_stats_many),
  p AS (SELECT ST_SummaryStatsAgg(r, 1, true, 1.0 ORDER BY i) AS b
    FROM tbl_stats_many)
SELECT (a).count = (b).count AS count, (a).sum = (b).sum AS sum,
  (a).min = (b).min AS min, (a).max = (b).max AS max,
  round((a).mean::numeric, 10) = round((b).mean::numeric, 10) AS mean,
  round((a).stddev::numeric, 10) = round((b).stddev::numeric, 10) AS stddev
FROM s, p;
RESET parallel_setup_cost;
RESET parallel_tuple_cost;
RESET min_parallel_table_scan_size;
RESET max_parallel_workers_per_gather;
DROP TABLE tbl_stats_many;

-- A band a raster lacks is refused, where PostGIS skips the raster, and so
-- is a band below 1.
SELECT summaryStatsAgg(r, 2, true) FROM tbl_union_tiles;
SELECT summaryStatsAgg(r, 0, true) FROM tbl_union_tiles;

DROP TABLE tbl_union_tiles;

-------------------------------------------------------------------------------
-- A raster built from its pixels and its georeferencing
-------------------------------------------------------------------------------

-- makeEmptyRaster, addBand and setValues answer the raster PostGIS answers,
-- byte for byte.
SELECT asHexWKB(makeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -2.0, 0.1, 0.2, 3857))
  = asHexWKB(ST_MakeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -2.0, 0.1, 0.2, 3857));
SELECT asHexWKB(makeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -2.0, 0.0, 0.0))
  = asHexWKB(ST_MakeEmptyRaster(3, 2, 10.0, 20.0, 2.0, -2.0, 0.0, 0.0, 0));
WITH r AS (SELECT ST_MakeEmptyRaster(3, 2, 0.0, 2.0, 1.0, -1.0, 0.0, 0.0,
  3857) AS r)
SELECT asHexWKB(addBand(r, NULL::integer, '16BSI', 7, -1))
    = asHexWKB(ST_AddBand(r, '16BSI'::text, 7, -1)),
  asHexWKB(addBand(r, NULL::integer, '32BF'))
    = asHexWKB(ST_AddBand(r, '32BF'::text)),
  asHexWKB(addBand(addBand(r, NULL::integer, '8BUI', 1), 1, '64BF', 2.5))
    = asHexWKB(ST_AddBand(ST_AddBand(r, '8BUI'::text, 1), 1, '64BF', 2.5))
FROM r;
WITH r AS (SELECT ST_AddBand(ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0,
  1.0, -1.0, 0.0, 0.0, 3857), '8BUI'::text, 1), '16BUI'::text, 2) AS r)
SELECT asHexWKB(addBand(r, r)) = asHexWKB(ST_AddBand(r, r)),
  asHexWKB(addBand(r, r, 2, 1)) = asHexWKB(ST_AddBand(r, r, 2, 1)),
  numBands(addBand(r, r, 2, 3))
FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0,
  0.0, 0.0, 3857), '16BSI'::text, 5, -1) AS r)
SELECT
  asHexWKB(setValues(r, 1, 2, 1, ARRAY[[1, 2], [NULL, 4]]))
    = asHexWKB(ST_SetValues(r, 1, 2, 1, ARRAY[[1, 2], [NULL, 4]]::float8[])),
  asHexWKB(setValues(r, 1, 1, 3, ARRAY[7, 8, 9]))
    = asHexWKB(ST_SetValues(r, 1, 1, 3, ARRAY[7, 8, 9]::float8[])),
  asHexWKB(setValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]],
      ARRAY[[false, true], [true, false]]))
    = asHexWKB(ST_SetValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]]::float8[],
      ARRAY[[false, true], [true, false]])),
  asHexWKB(setValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]], ARRAY[[true]]))
    = asHexWKB(ST_SetValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]]::float8[],
      ARRAY[[true]]))
FROM r;
-- Flags wider and taller than the values are read over the block of the
-- values, the first flags of each of its rows, a NULL flag setting its value.
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(3, 3, 0.0, 3.0, 1.0, -1.0,
  0.0, 0.0, 3857), '16BSI'::text, 5, -1) AS r)
SELECT
  asHexWKB(setValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]],
      ARRAY[[false, false, false], [true, true, true], [true, true, true]]))
    = asHexWKB(ST_SetValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]]::float8[],
      ARRAY[[false, false, false], [true, true, true], [true, true, true]])),
  dumpValues(setValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]],
      ARRAY[[false, false, false], [true, true, true], [true, true, true]]), 1),
  dumpValues(setValues(r, 1, 1, 1, ARRAY[[1, 2], [3, 4]],
      ARRAY[[NULL, true], [false, NULL]]), 1)
FROM r;
-- The pixels holding the nodata value keep it, and a band stating no nodata
-- value takes the least value of its type for a NULL.
WITH r AS (SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0,
  1.0, -1.0, 0.0, 0.0, 3857), '16BSI'::text, 5, -1), 1, 1, 1,
  ARRAY[-1]::float8[]) AS r)
SELECT
  asHexWKB(setValues(r, 1, 1, 1, ARRAY[8, 9], NULL, true))
    = asHexWKB(ST_SetValues(r, 1, 1, 1, ARRAY[8, 9]::float8[],
      NULL::boolean[], true)),
  (dumpValues(setValues(r, 1, 1, 1, ARRAY[8, 9], NULL, true), 1)),
  (dumpValues(setValues(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0, 1.0,
    -1.0, 0.0, 0.0, 3857), '8BSI'::text, 5), 1, 1, 1, ARRAY[NULL, 3]), 1))
FROM r;
-- A block reaching beyond the raster sets the pixels it shares with it.
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT dumpValues(setValues(r, 1, 2, 2, ARRAY[[1, 2], [3, 4]]), 1) FROM r;

-- The pixels of a band, row by row, each in the bytes of its type,
-- little-endian beyond one byte.
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '16BSI'::text, 0) AS r)
SELECT pixels(setValues(r, 1, 1, 1, ARRAY[[1, -2], [300, -32768]])),
  pixels(setValues(addBand(r, NULL::integer, '32BF'), 2, 1, 1,
    ARRAY[[1.5, -2], [0.25, 1e10]]), 2),
  pixels(setValues(addBand(r, NULL::integer, '64BF'), 2, 1, 1,
    ARRAY[[0.1, -0.0::float8], [1e300, 3]]), 2),
  pixels(addBand(r, NULL::integer, '4BUI', 9), 2)
FROM r;

-- A raster built from the pixels and the georeferencing of another is that
-- raster, for every pixel type, with or without a nodata value.
WITH r AS (
  SELECT t, ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(3, 2, 10.5, -4.0, 0.5,
    -0.25, 0.01, 0.02, 3857), t, 1, nd), 1, 1, 1,
    ARRAY[[0, 1, 0], [1, 1, 0]]::float8[]) AS r
  FROM (VALUES ('1BB', NULL), ('2BUI', 3), ('4BUI', NULL), ('8BSI', -128),
    ('8BUI', 255), ('16BSI', NULL), ('16BUI', 0), ('32BSI', -1),
    ('32BUI', NULL), ('32BF', -9999), ('64BF', NULL)) AS v(t, nd))
SELECT t, asHexWKB(raster(pixels(r), width(r), height(r), upperLeftX(r),
  upperLeftY(r), scaleX(r), scaleY(r), skewX(r), skewY(r), SRID(r), t,
  bandNoDataValue(r))) = asHexWKB(r)
FROM r ORDER BY t;
-- The pixel type is read under the name bandPixelType answers as well.
WITH r AS (SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0,
  1.0, -1.0, 0.0, 0.0, 3857), '32BUI'::text, 0), 1, 1, 1,
  ARRAY[4294967295, 7]::float8[]) AS r)
SELECT bandPixelType(r), asHexWKB(raster(pixels(r), 2, 1, 0.0, 1.0, 1.0, -1.0,
  0.0, 0.0, 3857, bandPixelType(r))) = asHexWKB(r)
FROM r;
-- A band bounding a pixel to less than a byte is named uint8, so it is rebuilt
-- as 8BUI with the same bytes.
WITH r AS (SELECT ST_SetValues(ST_AddBand(ST_MakeEmptyRaster(3, 1, 0.0, 1.0,
  1.0, -1.0, 0.0, 0.0, 3857), '4BUI'::text, 0), 1, 1, 1,
  ARRAY[1, 15, 7]::float8[]) AS r)
SELECT bandPixelType(r), ST_BandPixelType(s), pixels(s) = pixels(r)
FROM r, LATERAL (SELECT raster(pixels(r), 3, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
  3857, bandPixelType(r)) AS s) t;
SELECT bandHasNoDataValue(raster('\x0102'::bytea, 2, 1, 0.0, 1.0, 1.0, -1.0,
  0.0, 0.0, 0, '8BUI')), bandNoDataValue(raster('\x0102'::bytea, 2, 1, 0.0,
  1.0, 1.0, -1.0, 0.0, 0.0, 0, '8BUI', 2));
-- A band whose every pixel holds the nodata value is stated as such, as
-- PostGIS states it.
SELECT asHexWKB(raster('\x0505'::bytea, 2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0,
  3857, '8BUI', 5)) = asHexWKB(ST_AddBand(ST_MakeEmptyRaster(2, 1, 0.0, 1.0,
  1.0, -1.0, 0.0, 0.0, 3857), '8BUI'::text, 5, 5));
SELECT raster(NULL, 2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857, '8BUI') IS NULL,
  addBand(NULL::raster, 1, '8BUI') IS NULL;
SELECT raster('\x0102'::bytea, NULL, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857,
  '8BUI') IS NULL,
  raster('\x0102'::bytea, 2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857,
  NULL) IS NULL;
-- A null raster counts no value, in every form
SELECT (SELECT count(*) FROM valueCount(NULL::raster)),
  (SELECT count(*) FROM valueCount(NULL::raster, 1, ARRAY[1.0]::float[])),
  (SELECT count(*) FROM valueCount(NULL::raster, ARRAY[1.0]::float[])),
  (SELECT count(*) FROM valuePercent(NULL::raster)),
  (SELECT count(*) FROM valuePercent(NULL::raster, 1, ARRAY[1.0]::float[])),
  (SELECT count(*) FROM valuePercent(NULL::raster, ARRAY[1.0]::float[]));

-- What no raster states is refused.
SELECT raster('\x010203'::bytea, 2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857,
  '8BUI');
SELECT raster('\x0102'::bytea, 2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857,
  '1BB');
SELECT raster('\x0102'::bytea, 2, 1, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857,
  '8BX');
SELECT raster('\x0102030405060708'::bytea, 1, 1, 0.0, 1.0, 1.0, -1.0, 0.0,
  0.0, 3857, 'int64');
SELECT raster(''::bytea, 0, 0, 0.0, 1.0, 1.0, -1.0, 0.0, 0.0, 3857, '8BUI');
SELECT makeEmptyRaster(-1, 2, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0);
SELECT makeEmptyRaster(70000, 2, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0);
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT addBand(r, 0, '8BUI') FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT addBand(r, 3, '8BUI') FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT addBand(r, ST_AddBand(ST_MakeEmptyRaster(3, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0)) FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT addBand(r, r, 2) FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT addBand(r, r, 1, 0) FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT setValues(r, 1, 3, 1, ARRAY[1]) FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT setValues(r, 2, 1, 1, ARRAY[1]) FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT setValues(r, 1, 1, 1, ARRAY[[[1]]]) FROM r;
WITH r AS (SELECT ST_AddBand(ST_MakeEmptyRaster(2, 2, 0.0, 2.0, 1.0, -1.0,
  0.0, 0.0, 3857), '8BUI'::text, 0) AS r)
SELECT pixels(r, 2) FROM r;

-- The examples the manual states
SELECT dumpValues(raster('\x0100feff2c010080'::bytea, 2, 2, 0, 2, 1, -1, 0, 0,
  3857, '16BSI'), 1);
SELECT pixels(raster('\x0100feff2c010080'::bytea, 2, 2, 0, 2, 1, -1, 0, 0,
  3857, '16BSI'));
SELECT width(r), height(r), numBands(r), scaleX(r)
FROM (SELECT makeEmptyRaster(3, 2, 10, 20, 2, -1, 0, 0, 3857) AS r) t;
SELECT numBands(r), bandPixelType(r, 1), bandNoDataValue(r, 2)
FROM (SELECT addBand(addBand(makeEmptyRaster(2, 2, 0, 2, 1, -1, 0, 0, 3857),
  NULL::integer, '8BUI', 1), 1, '32BF', 0, -9999) AS r) t;
SELECT numBands(addBand(r, r))
FROM (SELECT addBand(makeEmptyRaster(2, 2, 0, 2, 1, -1, 0, 0, 3857),
  NULL::integer, '8BUI', 1) AS r) t;
SELECT dumpValues(setValues(addBand(makeEmptyRaster(3, 2, 0, 2, 1, -1, 0, 0,
  3857), NULL::integer, '16BSI', 0, -1), 1, 2, 1, ARRAY[[1, 2], [NULL, 4]]), 1);

/*****************************************************************************/

-- A hashed aggregate on the inner side of a nested loop is rescanned with
-- unchanged parameters: it keeps its hash table and finalizes the same states
-- again, so the final function must leave its state intact. The filter on
-- tbl_rescan_outer is estimated at one row, which puts the aggregate inside
DROP TABLE IF EXISTS tbl_rescan_inner, tbl_rescan_outer;
CREATE TEMP TABLE tbl_rescan_inner AS
SELECT g % 50 AS k, addBand(makeEmptyRaster(2, 2, 0, 2, 1, -1, 0, 0, 3857),
  NULL::integer, '8BUI', g % 200) AS r
FROM generate_series(1, 2000) g;
CREATE TEMP TABLE tbl_rescan_outer AS SELECT g AS k FROM generate_series(1, 20) g;
ANALYZE tbl_rescan_inner;
ANALYZE tbl_rescan_outer;
SET enable_hashjoin = off;
SET enable_mergejoin = off;
EXPLAIN (COSTS OFF) SELECT count(*) FROM tbl_rescan_outer o
JOIN (SELECT k, sameAlignment(r) AS sa FROM tbl_rescan_inner GROUP BY k) a
  ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum(a.sa::int) FROM tbl_rescan_outer o
JOIN (SELECT k, sameAlignment(r) AS sa FROM tbl_rescan_inner GROUP BY k) a
  ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
SELECT count(*), sum((a.ss).count) FROM tbl_rescan_outer o
JOIN (SELECT k, summaryStatsAgg(r, 1, true) AS ss FROM tbl_rescan_inner GROUP BY k) a
  ON a.k = o.k
WHERE o.k + 0 = o.k AND o.k * 1 = o.k;
RESET enable_hashjoin;
RESET enable_mergejoin;
DROP TABLE tbl_rescan_inner, tbl_rescan_outer;

/*****************************************************************************/
