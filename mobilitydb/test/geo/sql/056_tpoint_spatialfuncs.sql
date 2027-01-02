SELECT round(stbox 'SRID=5676;STBOX X((1.123456789,1.123456789),(2.123456789,2.123456789))', 6);
SELECT round(stbox 'SRID=5676;STBOX XT(((1.123456789,1.123456789),(2.123456789,2.123456789)),[2001-01-01,2001-01-02])', 6);
SELECT round(stbox 'SRID=5676;STBOX Z((1.123456789,1.123456789,1.123456789),(2.123456789,2.123456789,2.123456789))', 6);
SELECT round(stbox 'SRID=5676;STBOX ZT(((1.123456789,1.123456789,1.123456789),(2.123456789,2.123456789,2.123456789)),[2001-01-01,2001-01-02])', 6);
SELECT round(stbox 'SRID=4326;GEODSTBOX Z((1.123456789,1.123456789,1.123456789),(2.123456789,2.123456789,2.123456789))', 6);
SELECT round(stbox 'SRID=4326;GEODSTBOX ZT(((1.123456789,1.123456789,1.123456789),(2.123456789,2.123456789,2.123456789)),[2001-01-01,2001-01-02])', 6);

SELECT round(ARRAY[stbox 'SRID=5676;STBOX X((1.123456789,1.123456789),(2.123456789,2.123456789))'], 6);
SELECT round(ARRAY[]::stbox[], 6);

-------------------------------------------------------------------------------
-- Geoset

SELECT SRID(geomset '{"SRID=5676;Point(1 1)", "SRID=5676;Point(2 2)"}');
SELECT asEWKT(setSRID(geomset '{"Point(0 0)", "Point(1 1)"}', 5676));

-- Tests independent of the PROJ version
WITH test(geoset) AS (
  SELECT geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}' )
SELECT asEWKT(transform(transform(geoset, 5676), 4326), 6) FROM test;

-- Noop
SELECT asEWKT(transform(geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}', 4326));

-- A stored value keeps its coordinates after being transformed
DROP TABLE IF EXISTS tbl_transform_arg;
CREATE TEMP TABLE tbl_transform_arg(temp tgeompoint, gs geomset);
INSERT INTO tbl_transform_arg VALUES
  (tgeompoint 'SRID=4326;[Point(1.0 2.0 3.0)@2001-01-01, Point(4.0 5.0 6.0)@2001-01-02]',
   geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}');
SELECT asEWKT(transform(transform(temp, 5676), 4326), 6),
  asEWKT(transform(transform(gs, 5676), 4326), 6) FROM tbl_transform_arg;
SELECT asEWKT(temp), asEWKT(gs) FROM tbl_transform_arg;
DROP TABLE tbl_transform_arg;

-- Transform to ESRI:102004
WITH test(geoset) AS (
  SELECT geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}' )
SELECT asEWKT(transform(transform(geoset, 102004), 4326), 6) FROM test;

-- Coverage for erroneous from/to SRID
WITH test(geoset) AS (
  SELECT geomset 'SRID=909090;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}' )
SELECT asEWKT(transform(transform(geoset, 102004), 909090), 6) FROM test;
WITH test(geoset) AS (
  SELECT geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}' )
SELECT asEWKT(transform(transform(geoset, 909090), 4326), 6) FROM test;

-------------------------------------------------------------------------------
-- STBOX

SELECT SRID(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT SRID(stbox 'SRID=4326;STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
/* Errors */
SELECT SRID(stbox 'STBOX T([2001-01-01,2001-01-02])');

SELECT setSRID(stbox 'STBOX X((1,1),(2,2))', 5676);
SELECT setSRID(stbox 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])', 5676);
SELECT setSRID(stbox 'STBOX Z((1,1,1),(2,2,2))', 5676);
SELECT setSRID(stbox 'STBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])', 5676);
SELECT setSRID(stbox 'GEODSTBOX Z((1,1,1),(2,2,2))', 4326);
SELECT setSRID(stbox 'GEODSTBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])', 4326);
/* Errors */
SELECT setSRID(stbox 'STBOX T([2001-01-01,2001-01-02])', 5676);
SELECT setSRID(stbox 'GEODSTBOX T([2001-01-01,2001-01-02])', 4326);

-- Tests independent of the PROJ version
SELECT round(transform(transform(stbox 'SRID=4326;STBOX X((1,1),(2,2))', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;STBOX Z((1,1,1),(2,2,2))', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;STBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;GEODSTBOX Z((1,1,1),(2,2,2))', 4269), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;GEODSTBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])', 4269), 4326), 1);
-- The transformed box holds the transform of every position of the box
SELECT srid, bool_and(transform(stbox 'SRID=4326;STBOX X((2.5,49.5),(6.4,51.5))', srid) @>
  stbox(ST_Transform(ST_SetSRID(ST_Point(2.5 + 3.9 * i / 20, 49.5 + 2.0 * j / 20), 4326), srid)))
FROM (VALUES (3812), (3035), (3857), (25832)) AS s(srid), generate_series(0, 20) i, generate_series(0, 20) j
GROUP BY srid ORDER BY srid;

SELECT DISTINCT SRID(b) FROM tbl_stbox;
SELECT MIN(xmin(setSRID(b,4326))) FROM tbl_stbox;

SELECT ROUND(MIN(xmin(transform(transform(setSRID(b,5676), 4326), 5676))), 1) FROM tbl_stbox;
SELECT MIN(xmin(round(transform(transform(setSRID(b,5676), 4326), 5676), 1))) FROM tbl_stbox;

-- Noop
SELECT transform(stbox 'SRID=4326;STBOX X((1,1),(2,2))', 4326);

/* Errors */
SELECT transform(stbox 'SRID=4326;STBOX X((1,1),(2,2))', 0);

-------------------------------------------------------------------------------
-- 2D
SELECT SRID(tgeompoint 'Point(1 1)@2001-01-01');
SELECT SRID(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT SRID(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT SRID(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT SRID(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT SRID(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT SRID(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT SRID(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
-- 3D
SELECT SRID(tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT SRID(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT SRID(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT SRID(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT SRID(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT SRID(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT SRID(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT SRID(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

SELECT asEWKT(setSRID(tgeompoint 'Point(1 1 1)@2001-01-01', 5676));
SELECT asEWKT(setSRID(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 5676));
SELECT asEWKT(setSRID(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 5676));
SELECT asEWKT(setSRID(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 5676));
SELECT asEWKT(setSRID(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', 4269));
SELECT asEWKT(setSRID(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 4269));
SELECT asEWKT(setSRID(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 4269));
SELECT asEWKT(setSRID(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 4269));

SELECT startValue(transform(tgeompoint 'SRID=5676;Point(1 2 3)@2001-01-01', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
SELECT startValue(transform(tgeompoint 'SRID=5676;{Point(1 2 3)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 2 3)@2001-01-03}', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
SELECT startValue(transform(tgeompoint 'SRID=5676;[Point(1 2 3)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 2 3)@2001-01-03]', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
SELECT startValue(transform(tgeompoint 'SRID=5676;{[Point(1 2 3)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 2 3)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
-- Noop
SELECT startValue(transform(tgeompoint 'SRID=5676;Point(1 2 3)@2001-01-01', 5676)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 5676);
SELECT startValue(transform(tgeompoint 'SRID=5676;Point(1 2 3)@2001-01-01', 4326)) = st_transform(geometry 'SRID=4326;Point(1 2 3)', 4326);
-- Coverage
SELECT asEWKT(transform(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]',7844));

-------------------------------------------------------------------------------
-- Transform with pipeline

WITH test(geoset, pipeline) AS (
  SELECT geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}',
   text 'urn:ogc:def:coordinateOperation:EPSG::16031' )
SELECT asText(transformPipeline(transformPipeline(geoset, pipeline, 4326), pipeline, 4326, false), 3) = asText(geoset, 3)
FROM test;

WITH test(box, pipeline) AS (
  SELECT tgeompoint 'SRID=4326;[POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02]'::stbox,
   text 'urn:ogc:def:coordinateOperation:EPSG::16031' )
SELECT transformPipeline(transformPipeline(box, pipeline, 4326), pipeline, 4326, false) @> box
FROM test;

-- This test ensure correctness between PostGIS and MobilityDB results.
-- However, it was commented out since not all installations have the latest
-- PostGIS version 3.4
-- SELECT startValue(transformPipeline(tgeompoint 'SRID=4326;Point(1 2 3)@2001-01-01',
  -- 'urn:ogc:def:coordinateOperation:EPSG::16031', 5676, true)) =
  -- st_transformpipeline(geometry 'SRID=4326;Point(1 2 3)', 'urn:ogc:def:coordinateOperation:EPSG::16031', 5676);

SELECT asText(transformPipeline(tgeompoint 'SRID=4326;POINT(2 49)@2001-01-01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031'));
SELECT asText(transformPipeline(tgeompoint 'POINT(426857.9877165967 5427937.523342293)@2001-01-01 00:00:00+01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031', 4326, false), 3);

-- The pipeline states both coordinate systems, so neither SRID is read: a
-- geometry, a set and a temporal value of the same point may each take the
-- unknown SRID as the SRID of the result, or have it as their own
SELECT ST_SRID(transformPipeline(geometry 'SRID=4326;Point(2 49)',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031'));
SELECT asEWKT(transformPipeline(geomset 'SRID=4326;{"Point(2 49)"}',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031'), 3);
SELECT asEWKT(transformPipeline(tgeompoint 'SRID=4326;Point(2 49)@2001-01-01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031'), 3);
SELECT asEWKT(transformPipeline(geomset '{"Point(2 49)"}',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031', 32631), 3);
SELECT asEWKT(transformPipeline(tgeompoint 'Point(2 49)@2001-01-01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031', 32631), 3);

--------------------------------------------------------

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeompoint 'SRID=4326;POINT(2.123456 49.123456)@2001-01-01' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeompoint 'SRID=4326;{POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02}' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeompoint 'SRID=4326;[POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02]' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeompoint 'SRID=4326;{[POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02],'
    '[POINT(2.123456 49.123456)@2001-01-03, POINT(3.123456 50.123456)@2001-01-04]}' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

--------------------------------------------------------

-- Temporal type
SELECT asEWKT(round(transformGK(tgeompoint 'Point(13.43593 52.41721)@2018-12-20'), 6));
SELECT asEWKT(round(transformGK(tgeompoint '{Point(13.43593 52.41721)@2018-12-20 10:00:00, Point(13.43605 52.41723)@2018-12-20 10:01:00}'), 6));
SELECT asEWKT(round(transformGK(tgeompoint '[Point(13.43593 52.41721)@2018-12-20 10:00:00, Point(13.43605 52.41723)@2018-12-20 10:01:00]'), 6));
SELECT asEWKT(round(transformGK(tgeompoint '{[Point(13.43593 52.41721)@2018-12-20 10:00:00, Point(13.43605 52.41723)@2018-12-20 10:01:00],[Point(13.43705 52.41724)@2018-12-20 10:02:00,Point(13.43805 52.41730)@2018-12-20 10:03:00]}'), 6));

-- PostGIS geometry
SELECT ST_AsText(round(transformGK(geometry 'Point Empty'), 6));
SELECT ST_AsText(round(transformGK(geometry 'Point(13.43593 52.41721)'), 6));
SELECT ST_AsText(round(geometry 'Linestring empty', 6));
SELECT ST_AsText(round(transformGK(geometry 'Linestring(13.43593 52.41721,13.43593 52.41723)'), 6));

/* Error */
SELECT transformGK(round(geometry 'Polygon((0 0,0 10,10 10,10 0,0 0))', 6));

--------------------------------------------------------

-- 2D
SELECT ST_AsText(round(geometry 'Point(1.123456789 1.123456789)', 6));
SELECT ST_AsText(round(geometry 'Linestring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789)', 6));
SELECT ST_AsText(round(geometry 'Triangle((1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 1.123456789,1.123456789 1.123456789))', 6));
SELECT ST_AsText(round(geometry 'Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789)', 6));
SELECT ST_AsText(round(geometry 'CompoundCurve(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(3.123456789 3.123456789, 4.123456789 4.123456789))', 6));
SELECT ST_AsText(round(geometry 'Multicurve(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(3.123456789 3.123456789,2.123456789 2.123456789,1.123456789 1.123456789),CompoundCurve(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(3.123456789 3.123456789, 4.123456789 4.123456789)))', 6));
SELECT ST_AsText(round(geometry 'Polygon((1.123456789 1.123456789,4.123456789 4.123456789,7.123456789 1.123456789,1.123456789 1.123456789),(3.123456789 2.123456789,4.123456789 3.123456789,5.123456789 2.123456789,3.123456789 2.123456789))', 6));
SELECT ST_AsText(round(geometry 'CurvePolygon(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,1.123456789 1.123456789),(2.123456789 2.123456789,1.123456789 2.123456789,2.123456789 1.123456789,2.123456789 2.123456789))', 6));
SELECT ST_AsText(round(geometry 'CurvePolygon(CompoundCurve(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(3.123456789 3.123456789, 4.123456789 4.123456789,1.123456789 1.123456789)))', 6));
-- PostGIS 3.3 changed the output of MULTIPOINT
SELECT ST_NPoints(round(geometry 'MultiPoint((1.123456789 1.123456789),(2.123456789 2.123456789),(3.123456789 3.123456789))', 6));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(round(geometry 'MultiPoint((1.123456789 1.123456789),(2.123456789 2.123456789),(3.123456789 3.123456789))', 6))) AS t(dp);
SELECT ST_AsText(round(geometry 'MultiLinestring((1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(4.123456789 4.123456789,5.123456789 5.123456789))', 6));
SELECT ST_AsText(round(geometry 'MultiPolygon(((1.123456789 1.123456789,4.123456789 4.123456789,7.123456789 1.123456789,1.123456789 1.123456789)),((3.123456789 2.123456789,4.123456789 3.123456789,5.123456789 2.123456789,3.123456789 2.123456789)))', 6));
SELECT ST_AsText(round(geometry 'GeometryCollection(Point(1.123456789 1.123456789),
  Linestring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),
  Triangle((1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 1.123456789,1.123456789 1.123456789)),
  Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),
  Polygon((1.123456789 1.123456789,4.123456789 4.123456789,7.123456789 1.123456789,1.123456789 1.123456789),(3.123456789 2.123456789,4.123456789 3.123456789,5.123456789 2.123456789,3.123456789 2.123456789)))', 6));
SELECT ST_AsText(round(geometry 'GeometryCollection(
  MultiPoint(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),
  MultiLinestring((1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(4.123456789 4.123456789,5.123456789 5.123456789)),
  MultiPolygon(((1.123456789 1.123456789,4.123456789 4.123456789,7.123456789 1.123456789,1.123456789 1.123456789)),((3.123456789 2.123456789,4.123456789 3.123456789,5.123456789 2.123456789,3.123456789 2.123456789))))', 6));
SELECT ST_AsText(round(geometry 'GeometryCollection(
  Multicurve(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(3.123456789 3.123456789,2.123456789 2.123456789,1.123456789 1.123456789)), 
  CompoundCurve(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,3.123456789 3.123456789),(3.123456789 3.123456789, 4.123456789 4.123456789)), 
  CurvePolygon(Circularstring(1.123456789 1.123456789,2.123456789 2.123456789,1.123456789 1.123456789)))', 6));

SELECT ST_AsText(round(geometry 'Point Empty', 6));
SELECT ST_AsText(round(geometry 'Linestring Empty', 6));
SELECT ST_AsText(round(geometry 'Triangle Empty', 6));
SELECT ST_AsText(round(geometry 'Circularstring Empty', 6));
SELECT ST_AsText(round(geometry 'CompoundCurve Empty', 6));
SELECT ST_AsText(round(geometry 'Polygon Empty', 6));
SELECT ST_AsText(round(geometry 'CurvePolygon Empty', 6));
SELECT ST_AsText(round(geometry 'MultiPoint Empty', 6));
SELECT ST_AsText(round(geometry 'MultiLinestring Empty', 6));
SELECT ST_AsText(round(geometry 'MultiPolygon Empty', 6));
-- 3D
SELECT ST_AsText(round(geometry 'Point Z(1.123456789 1.123456789 1.123456789)', 6));
SELECT ST_AsText(round(geometry 'Linestring Z(1.123456789 1.123456789 1.123456789,2.123456789 2.123456789 2.123456789,3.123456789 3.123456789 3.123456789)', 6));
SELECT ST_AsText(round(geometry 'Triangle Z((1.123456789 1.123456789 1.123456789,2.123456789 2.123456789 2.123456789,3.123456789 1.123456789 1.123456789,1.123456789 1.123456789 1.123456789))', 6));
SELECT ST_AsText(round(geometry 'Circularstring Z(1.123456789 1.123456789 1.123456789,2.123456789 2.123456789 2.123456789,3.123456789 3.123456789 3.123456789)', 6));
SELECT ST_AsText(round(geometry 'Polygon Z((1.123456789 1.123456789 1.123456789,4.123456789 4.123456789 4.123456789,7.123456789 1.123456789 1.123456789,1.123456789 1.123456789 1.123456789),(3.123456789 2.123456789 2.123456789,4.123456789 3.123456789 3.123456789,5.123456789 2.123456789 2.123456789,3.123456789 2.123456789 2.123456789))', 6));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(round(geometry 'MultiPoint Z(1.123456789 1.123456789 1.123456789,2.123456789 2.123456789 2.123456789,3.123456789 3.123456789 3.123456789)', 6));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(round(geometry 'MultiPoint Z(1.123456789 1.123456789 1.123456789,2.123456789 2.123456789 2.123456789,3.123456789 3.123456789 3.123456789)', 6))) AS t(dp);
SELECT ST_AsText(round(geometry 'MultiLinestring Z((1.123456789 1.123456789 1.123456789,2.123456789 2.123456789 2.123456789,3.123456789 3.123456789 3.123456789),(4.123456789 4.123456789 4.123456789,5.123456789 5.123456789 5.123456789))', 6));
SELECT ST_AsText(round(geometry 'MultiPolygon Z(((1.123456789 1.123456789 1.123456789,4.123456789 4.123456789 4.123456789,7.123456789 1.123456789 1.123456789,1.123456789 1.123456789 1.123456789)),((3.123456789 2.123456789 2.123456789,4.123456789 3.123456789 3.123456789,5.123456789 2.123456789 2.123456789,3.123456789 2.123456789 2.123456789)))', 6));

SELECT ST_AsText(round(geometry 'PolyhedralSurface Z(((0 0 0,0 1.123456789 0,1.123456789 1.123456789 0,1.123456789 0 0,0 0 0)),((0 0 0,0 1.123456789 0,0 1.123456789 1.123456789,0 0 1.123456789,0 0 0)))', 6));
SELECT ST_AsText(round(geometry 'Tin Z(((0 0 0,0 1.123456789 0,1.123456789 1.123456789 0,0 0 0)),((0 0 0,1.123456789 1.123456789 0,1.123456789 0 1.123456789,0 0 0)))', 6));
SELECT ST_AsText(round(geometry 'MultiSurface(((0 0,0 1.123456789,1.123456789 1.123456789,0 0)),CurvePolygon(CircularString(2 0,3.123456789 1.123456789,4 0,3.123456789 -1.123456789,2 0)))', 6));
SELECT ST_AsText(round(geometry 'GeometryCollection Z(Point(1.123456789 1.123456789 1.123456789),PolyhedralSurface Z(((0 0 0,0 1.123456789 0,1.123456789 1.123456789 0,1.123456789 0 0,0 0 0))),GeometryCollection Z(Point(2.123456789 2.123456789 2.123456789)))', 6));

--------------------------------------------------------

-- 2D
SELECT asText(round(tgeompoint 'Point(1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeompoint '{Point(1.12345 1.12345)@2001-01-01, Point(2 2)@2001-01-02, Point(1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeompoint '[Point(1.12345 1.12345)@2001-01-01, Point(2 2)@2001-01-02, Point(1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeompoint '{[Point(1.12345 1.12345)@2001-01-01, Point(2 2)@2001-01-02, Point(1.12345 1.12345)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2));
SELECT asText(round(tgeogpoint 'Point(1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeogpoint '{Point(1.12345 1.12345)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeogpoint '[Point(1.12345 1.12345)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeogpoint '{[Point(1.12345 1.12345)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.12345 1.12345)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2));
-- 3D
SELECT asText(round(tgeompoint 'Point(1.12345 1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeompoint '{Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeompoint '[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeompoint '{[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2));
SELECT asText(round(tgeogpoint 'Point(1.12345 1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeogpoint '{Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeogpoint '[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeogpoint '{[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2));

SELECT asText(round(ARRAY[tgeompoint '[Point(1.55 1.55)@2001-01-01, Point(2.55 2.55)@2001-01-02, Point(1.55 1.55)@2001-01-03]', '[Point(3.55 3.55)@2001-01-04, Point(3.55 3.55)@2001-01-05]'],1));
SELECT round(ARRAY[]::tgeompoint[]);

--------------------------------------------------------

SELECT asEWKT(tgeompoint 'Point(1 1)@2001-01-01'::tgeogpoint);
SELECT asEWKT(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::tgeogpoint);
SELECT asEWKT(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'::tgeogpoint);
SELECT asEWKT(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'::tgeogpoint);
SELECT asEWKT(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'::tgeogpoint);
SELECT asEWKT(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'::tgeogpoint);

SELECT asEWKT(tgeogpoint 'Point(1.5 1.5)@2001-01-01'::tgeompoint);
SELECT asEWKT(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'::tgeompoint);
SELECT asEWKT(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'::tgeompoint);
SELECT asEWKT(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'::tgeompoint);
SELECT asEWKT(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'::tgeompoint);
SELECT asEWKT(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'::tgeompoint);

--------------------------------------------------------
--2D
SELECT getX(tgeompoint 'Point(1 1)@2001-01-01');
SELECT getX(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT getX(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT getX(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT getX(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT getX(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT getX(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT getX(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT getX(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT getX(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
SELECT getX(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT getX(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT getY(tgeompoint 'Point(1 1)@2001-01-01');
SELECT getY(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT getY(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT getY(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT getY(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT getY(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT getY(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT getY(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT getY(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT getY(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
SELECT getY(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT getY(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

/* Errors */
SELECT getZ(tgeompoint 'Point(1 1)@2001-01-01');
SELECT getZ(tgeogpoint 'Point(1.5 1.5)@2001-01-01');

-- 3D
SELECT getX(tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT getX(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT getX(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT getX(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT getX(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT getX(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');

SELECT getX(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT getX(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT getX(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT getX(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');
SELECT getX(tgeogpoint 'Interp=Step;[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT getX(tgeogpoint 'Interp=Step;{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

SELECT getY(tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT getY(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT getY(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT getY(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT getY(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT getY(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');

SELECT getY(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT getY(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT getY(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT getY(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');
SELECT getY(tgeogpoint 'Interp=Step;[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT getY(tgeogpoint 'Interp=Step;{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

SELECT getZ(tgeompoint 'Point(1 1 1)@2001-01-01');
SELECT getZ(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT getZ(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT getZ(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT getZ(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT getZ(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');

SELECT getZ(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT getZ(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT getZ(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT getZ(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');
SELECT getZ(tgeogpoint 'Interp=Step;[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT getZ(tgeogpoint 'Interp=Step;{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

--------------------------------------------------------

-- 2D
SELECT ST_AsText(trajectory(tgeompoint 'Point(1 1)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(trajectory(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'))) AS t(dp);
SELECT ST_AsText(trajectory(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT ST_AsText(trajectory(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsText(trajectory(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(trajectory(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'))) AS t(dp);
-- SELECT ST_AsText(trajectory(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'))) AS t(dp);
SELECT ST_AsText(trajectory(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(trajectory(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}')::geometry)) AS t(dp);
SELECT ST_AsText(trajectory(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT ST_AsText(trajectory(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(trajectory(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]')::geometry)) AS t(dp);
-- SELECT ST_AsText(trajectory(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')::geometry)) AS t(dp);
-- 3D
SELECT ST_AsText(trajectory(tgeompoint 'Point(1 1 1)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(trajectory(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'))) AS t(dp);
SELECT ST_AsText(trajectory(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'));
SELECT ST_AsText(trajectory(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
SELECT ST_AsText(trajectory(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(trajectory(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}')::geometry)) AS t(dp);
SELECT ST_AsText(trajectory(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'));
SELECT ST_AsText(trajectory(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'));

-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(trajectory(tgeompoint '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeompoint '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}'))) AS t(dp);
-- SELECT ST_AsText(trajectory(tgeogpoint '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeogpoint '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}')::geometry)) AS t(dp);
-- SELECT ST_AsText(trajectory(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(trajectory(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]}'))) AS t(dp);

-------------------------------------------------------------------------------
-- twCentroid
-------------------------------------------------------------------------------

SELECT ST_AsText(twCentroid(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-02]'), 6);
-- The centroid of a temporal geography point is on the sphere: across the
-- antimeridian, over a pole, with an instant, a step, a gap and a height
SELECT ST_AsText(twCentroid(tgeogpoint 'Point(1 1)@2001-01-01'));
SELECT ST_AsText(twCentroid(tgeogpoint '[Point(170 0)@2001-01-01, Point(-160 0)@2001-01-02]'), 6);
SELECT ST_AsText(twCentroid(tgeogpoint '[Point(0 80)@2001-01-01, Point(180 60)@2001-01-02]'), 6);
SELECT ST_AsText(twCentroid(tgeogpoint '{Point(170 0)@2001-01-01, Point(-160 0)@2001-01-02}'), 6);
SELECT ST_AsText(twCentroid(tgeogpoint 'Interp=Step;[Point(10 0)@2001-01-01, Point(20 0)@2001-01-03, Point(90 0)@2001-01-05]'), 6);
SELECT ST_AsText(twCentroid(tgeogpoint '{[Point(10 0)@2001-01-01, Point(10 0)@2001-01-02], [Point(20 0)@2001-01-03, Point(20 0)@2001-01-04]}'), 6);
SELECT ST_AsText(twCentroid(tgeogpoint '{[Point(10 0)@2001-01-01], [Point(20 0)@2001-01-03]}'), 6);
SELECT ST_AsText(twCentroid(tgeogpoint '[Point Z(0 0 0)@2001-01-01, Point Z(10 0 100)@2001-01-02, Point Z(10 0 100)@2001-01-03]'), 6);
SELECT ST_AsText(twCentroid(tgeogpoint '[Point(4.35 50.85)@2001-01-01, Point(4.35 50.85)@2001-01-05]'));

--------------------------------------------------------

-- 2D
SELECT round(length(tgeompoint 'Point(1 1)@2001-01-01'), 6);
SELECT round(length(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round(length(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round(length(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(length(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round(length(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(length(tgeogpoint 'Point(1.5 1.5)@2001-01-01'), 6);
SELECT round(length(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'), 6);
SELECT round(length(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'), 6);
SELECT round(length(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'), 6);
SELECT round(length(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'), 6);
SELECT round(length(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'), 6);
-- Positions a microdegree apart are distinct vertices of the path
SELECT round(length(tgeogpoint '[Point(10 56)@2001-01-01 08:00:00, Point(10.000001 56)@2001-01-01 08:00:10, Point(10 56)@2001-01-01 08:00:20]'), 9);
SELECT length(t) = ST_Length(ST_MakeLine(ARRAY(SELECT getValue(i)::geometry FROM unnest(instants(t)) i))::geography, true) FROM (SELECT tgeogpoint '[Point(10.308492 56.990237)@2001-01-01 08:00:00, Point(10.308492 56.990238)@2001-01-01 08:00:10, Point(10.308492 56.990237)@2001-01-01 08:00:20]' AS t) AS x;
SELECT ST_AsText(trajectory(tgeogpoint '[Point(10 56)@2001-01-01 08:00:00, Point(10.000001 56)@2001-01-01 08:00:10, Point(10 56)@2001-01-01 08:00:20]'));
SELECT ST_AsText(trajectory(tgeompoint '[Point(1 1)@2001-01-01 08:00:00, Point(1.000001 1)@2001-01-01 08:00:10, Point(1 1)@2001-01-01 08:00:20]'));
-- 3D
SELECT round(length(tgeompoint 'Point(1 1 1)@2001-01-01'), 6);
SELECT round(length(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'), 6);
SELECT round(length(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(length(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(length(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(length(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(length(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01'), 6);
SELECT round(length(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}'), 6);
SELECT round(length(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'), 6);
SELECT round(length(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'), 6);
SELECT round(length(tgeogpoint 'Interp=Step;[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'), 6);
SELECT round(length(tgeogpoint 'Interp=Step;{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'), 6);

-- 2D
SELECT round(cumulativeLength(tgeompoint 'Point(1 1)@2001-01-01'), 6);
SELECT round(cumulativeLength(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round(cumulativeLength(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(cumulativeLength(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(cumulativeLength(tgeogpoint 'Point(1.5 1.5)@2001-01-01'), 6);
SELECT round(cumulativeLength(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'), 6);
SELECT round(cumulativeLength(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'), 6);
SELECT round(cumulativeLength(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'), 6);
-- 3D
SELECT round(cumulativeLength(tgeompoint 'Point(1 1 1)@2001-01-01'), 6);
SELECT round(cumulativeLength(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'), 6);
SELECT round(cumulativeLength(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(cumulativeLength(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(cumulativeLength(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01'), 6);
SELECT round(cumulativeLength(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}'), 6);
SELECT round(cumulativeLength(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'), 6);
SELECT round(cumulativeLength(tgeogpoint 'Interp=Step;[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'), 6);
SELECT round(cumulativeLength(tgeogpoint 'Interp=Step;{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'), 6);

-- 2D
SELECT round(speed(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round(speed(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(speed(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'), 6);
SELECT round(speed(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'), 6);
-- 3D
SELECT round(speed(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(speed(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(speed(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'), 6);
SELECT round(speed(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'), 6);
/* Errors */
SELECT round(speed(tgeompoint 'Point(1 1)@2001-01-01'), 6);
SELECT round(speed(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round(speed(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(speed(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(speed(tgeogpoint 'Point(1.5 1.5)@2001-01-01'), 6);
SELECT round(speed(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round(speed(tgeogpoint 'Interp=Step;[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'), 6);
SELECT round(speed(tgeogpoint 'Interp=Step;{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'), 6);

SELECT direction(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT direction(tgeompoint '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]}');

-- 2D
SELECT ST_AsText(round(twcentroid(tgeompoint 'Point(1 1)@2001-01-01'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6));
-- 3D
SELECT ST_AsText(round(twcentroid(tgeompoint 'Point(1 1 1)@2001-01-01'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6));
SELECT ST_AsText(round(twcentroid(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6));

-- 2D
SELECT round(degrees(azimuth(tgeompoint 'Point(1 1)@2001-01-01')), 6);
SELECT round(degrees(azimuth(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}')), 6);
SELECT round(degrees(azimuth(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);
SELECT round(degrees(azimuth(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);
-- Return negative result in PostGIS 2.5.5
-- SELECT round(degrees(azimuth(tgeogpoint 'Point(1.5 1.5)@2001-01-01')), 6);
-- SELECT round(degrees(azimuth(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}')), 6);
-- SELECT round(degrees(azimuth(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]')), 6);
-- SELECT round(degrees(azimuth(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);
-- SELECT round(degrees(azimuth(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]')), 6);
-- SELECT round(degrees(azimuth(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);
-- 3D
SELECT round(degrees(azimuth(tgeompoint 'Point(1 1 1)@2001-01-01')), 6);
SELECT round(degrees(azimuth(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}')), 6);
SELECT round(degrees(azimuth(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);
SELECT round(degrees(azimuth(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);

SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02]')), 6);

SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]')), 6);
SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02)')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02)')), 6);

SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(1 1)@2001-01-03)')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(1 1)@2001-01-03)')), 6);

SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03)')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03]')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03)')), 6);

SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03, Point(0 0)@2001-01-04]')), 6);
SELECT round(degrees(azimuth(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03, Point(0 0)@2001-01-04)')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03, Point(0 0)@2001-01-04]')), 6);
SELECT round(degrees(azimuth(tgeompoint '(Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03, Point(0 0)@2001-01-04)')), 6);

-- Return negative result in PostGIS 2.5.5, return erroneous value in PostGIS 3.1.1
-- 2D
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint 'Point(1.5 1.5)@2001-01-01')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6) IS NOT NULL;
-- 3D
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint 'Interp=Step;[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint 'Interp=Step;{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6) IS NOT NULL;

SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]}')), 6) IS NOT NULL;
SELECT 1 WHERE round(degrees(azimuth(tgeogpoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(1 1)@2001-01-03]}')), 6) IS NOT NULL;

--------------------------------------------------------

SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(0 0)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(1 0)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(1 1)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(0 1)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(-1 1)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(-1 0)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(-1 -1)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(0 -1)'));
SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point(1 -1)'));

SELECT degrees(bearing(geometry 'Point(0 0)', geometry 'Point empty'));

SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(0 0)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(1 0)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(1 1)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(0 1)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(-1 1)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(-1 0)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(-1 -1)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(0 -1)')), 6);
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(1 -1)')), 6);
-- The bearing is the azimuth on the ellipsoid, as PostGIS computes it
SELECT round(degrees(bearing(geography 'Point(4.35 50.85)', geography 'Point(2.35 48.86)')), 6);
SELECT bearing(p, q) = ST_Azimuth(p, q) FROM (VALUES
  (geography 'Point(4.35 50.85)', geography 'Point(2.35 48.86)')) AS t(p, q);
-- Two points a few centimetres apart
SELECT round(degrees(bearing(geography 'Point(0 0)', geography 'Point(5e-7 0)')), 6);
-- Two points on either side of the antimeridian
SELECT round(degrees(bearing(geography 'Point(179 0)', geography 'Point(-179 0)')), 6);
-- From the north pole every direction is a southern one
SELECT round(degrees(bearing(geography 'Point(0 90)', geography 'Point(0 80)')), 6);

SELECT round(degrees(bearing(geometry 'Point(1 1)', tgeompoint 'Point(2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(geometry 'Point(1 1)', tgeompoint '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geometry 'Point(1 1)', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geometry 'Point(2 2)', tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geometry 'Point(1 1)', tgeompoint '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(geometry 'Point empty', tgeompoint 'Point(2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(geometry 'Point empty', tgeompoint '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geometry 'Point empty', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geometry 'Point empty', tgeompoint '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(geometry 'Point(1 1 1)', tgeompoint 'Point(2 2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(geometry 'Point(1 1 1)', tgeompoint '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geometry 'Point(1 1 1)', tgeompoint '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geometry 'Point(1 1 1)', tgeompoint '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(geometry 'Point Z empty', tgeompoint 'Point(2 2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(geometry 'Point Z empty', tgeompoint '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geometry 'Point Z empty', tgeompoint '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geometry 'Point Z empty', tgeompoint '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(geography 'Point(1 1)', tgeogpoint 'Point(2.5 2.5)@2001-01-01')), 6);
SELECT round(degrees(bearing(geography 'Point(1 1)', tgeogpoint '{Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geography 'Point(1 1)', tgeogpoint '[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geography 'Point(1 1)', tgeogpoint '{[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(geography 'Point empty', tgeogpoint 'Point(2.5 2.5)@2001-01-01')), 6);
SELECT round(degrees(bearing(geography 'Point empty', tgeogpoint '{Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geography 'Point empty', tgeogpoint '[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geography 'Point empty', tgeogpoint '{[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(geography 'Point(1 1 1)', tgeogpoint 'Point(2.5 2.5 2.5)@2001-01-01')), 6);
SELECT round(degrees(bearing(geography 'Point(1 1 1)', tgeogpoint '{Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geography 'Point(1 1 1)', tgeogpoint '[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geography 'Point(1 1 1)', tgeogpoint '{[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(geography 'Point Z empty', tgeogpoint 'Point(2.5 2.5 2.5)@2001-01-01')), 6);
SELECT round(degrees(bearing(geography 'Point Z empty', tgeogpoint '{Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03}')), 6);
SELECT round(degrees(bearing(geography 'Point Z empty', tgeogpoint '[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03]')), 6);
SELECT round(degrees(bearing(geography 'Point Z empty', tgeogpoint '{[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1)')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point(1 1)')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point(1 1)')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point(1 1)')), 6);

SELECT round(degrees(bearing(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point empty')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty')), 6);

SELECT round(degrees(bearing(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point(1 1 1)')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point(1 1 1)')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point(1 1 1)')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point(1 1 1)')), 6);

SELECT round(degrees(bearing(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Point Z empty')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Point Z empty')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Point Z empty')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Point Z empty')), 6);

-- Test for adding a turning point if the point to the North of the line
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', geometry 'Point(2 3)')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', geometry 'Point(2 2)')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', geometry 'Point(2 1)')), 6);

SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5)@2001-01-01', geography 'Point(1 1)')), 6);
SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', geography 'Point(1 1)')), 6);
SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', geography 'Point(1 1)')), 6);
SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', geography 'Point(1 1)')), 6);

SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5)@2001-01-01', geography 'Point empty')), 6);
SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', geography 'Point empty')), 6);
SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', geography 'Point empty')), 6);
SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', geography 'Point empty')), 6);

SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', geography 'Point(1 1 1)')), 6);
SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', geography 'Point(1 1 1)')), 6);
SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', geography 'Point(1 1 1)')), 6);
SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', geography 'Point(1 1 1)')), 6);

SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', geography 'Point Z empty')), 6);
SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', geography 'Point Z empty')), 6);
SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', geography 'Point Z empty')), 6);
SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', geography 'Point Z empty')), 6);

SELECT round(degrees(bearing(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint 'Point(2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint 'Point(2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint 'Point(2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}')), 6);

SELECT round(degrees(bearing(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint 'Point(2 2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint 'Point(2 2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint 'Point(2 2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint 'Point(2 2 2)@2001-01-01')), 6);
SELECT round(degrees(bearing(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}')), 6);
SELECT round(degrees(bearing(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);
SELECT round(degrees(bearing(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);
SELECT round(degrees(bearing(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}')), 6);

-- Test for adding a turning point if the second point is to the North of the first
SELECT round(degrees(bearing(tgeompoint '[Point(0 0)@2001-01-01, Point(4 0)@2001-01-03]', tgeompoint '[Point(3 1)@2001-01-01, Point(1 1)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(-1 0)@2001-01-01, Point(1 0)@2001-01-03]', tgeompoint '[Point(0 1)@2001-01-01, Point(0 1)@2001-01-03]')), 6);
SELECT round(degrees(bearing(tgeompoint '[Point(-1 1)@2001-01-01, Point(1 1)@2001-01-04]', tgeompoint '[Point(1 0)@2001-01-01, Point(-3 0)@2001-01-04]')), 6);

SELECT round(degrees(bearing(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'Interp=Step;[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02]')), 6);

-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint 'Point(2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint 'Point(2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint 'Point(2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint 'Point(2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint '{Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '{Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '{Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint '{Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint '[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint '[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint '{[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '{[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '{[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint '{[Point(2.5 2.5)@2001-01-01, Point(1.5 1.5)@2001-01-02, Point(2.5 2.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}')), 6);

-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint 'Point(2.5 2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint 'Point(2.5 2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint 'Point(2.5 2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint 'Point(2.5 2.5 2.5)@2001-01-01')), 6);
-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint '{Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint '{Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint '{Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint '{Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint '[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint '[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint '[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint '[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03]')), 6);
-- SELECT round(degrees(bearing(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint '{[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint '{[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint '{[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6);
-- SELECT round(degrees(bearing(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint '{[Point(2.5 2.5 2.5)@2001-01-01, Point(1.5 1.5 1.5)@2001-01-02, Point(2.5 2.5 2.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}')), 6);

/* Errors */
SELECT bearing(geometry 'Point(1 1)', geometry 'PointZ(2 2 2)');

--------------------------------------------------------

SELECT isSimple(tgeompoint '{Point(0 0)@2001-01-01}');
SELECT isSimple(tgeompoint '{Point(0 0)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT isSimple(tgeompoint '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}');
SELECT isSimple(tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT isSimple(tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(2 0)@2001-01-03]');
SELECT isSimple(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT isSimple(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT isSimple(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02, Point(1 1)@2001-01-03, Point(1 1)@2001-01-04]');

SELECT isSimple(tgeompoint '{Point(0 0 0)@2001-01-01}');
SELECT isSimple(tgeompoint '{Point(0 0 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT isSimple(tgeompoint '{Point(0 0 0)@2001-01-01, Point(0 0 0)@2001-01-02}');

SELECT astext(unnest(makeSimple(tgeompoint '{Point(0 0)@2001-01-01}')));
SELECT astext(unnest(makeSimple(tgeompoint '{Point(0 0)@2001-01-01, Point(1 1)@2001-01-02}')));
SELECT astext(unnest(makeSimple(tgeompoint '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}')));
SELECT astext(unnest(makeSimple(tgeompoint '{Point(0 0)@2001-01-01, Point(1 1)@2001-01-02, Point(0 0)@2001-01-03}')));

SELECT astext(unnest(makeSimple(tgeompoint '{Point(0 0 0)@2001-01-01}')));
SELECT astext(unnest(makeSimple(tgeompoint '{Point(0 0 0)@2001-01-01, Point(1 1 1)@2001-01-02}')));
SELECT astext(unnest(makeSimple(tgeompoint '{Point(0 0 0)@2001-01-01, Point(0 0 0)@2001-01-02}')));

-- Collinear tests
SELECT asText(makeSimple(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT asText(makeSimple(tgeompoint '[Point(1 1)@2001-01-01, Point(1 3)@2001-01-02, Point(1 2)@2001-01-03]'));
SELECT asText(makeSimple(tgeompoint '[Point(1 1)@2001-01-01, Point(3 1)@2001-01-02, Point(2 1)@2001-01-03]'));
SELECT asText(unnest(makeSimple(tgeompoint '[Point(1 1)@2001-01-01, Point(2 1)@2001-01-02, Point(3 2)@2001-01-03, Point(3 1)@2001-01-04, Point(2 1)@2001-01-05]')));
SELECT asText(unnest(makeSimple(tgeompoint '[Point(1 1)@2001-01-01, Point(2 1)@2001-01-02, Point(2 2)@2001-01-03, Point(0 1)@2001-01-04, Point(1 1)@2001-01-05]')));

-- Exhaustive tests
SELECT asText(makeSimple(tgeompoint
  '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-02}'));
SELECT asText(makeSimple(tgeompoint
  '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asText(makeSimple(tgeompoint
  '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asText(makeSimple(tgeompoint
  '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03, Point(2 2)@2001-01-04}'));

SELECT asText(makeSimple(tgeompoint
  'Interp=Step;[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03]'));
SELECT asText(makeSimple(tgeompoint
  'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asText(makeSimple(tgeompoint
  'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]'));

SELECT asText(makeSimple(tgeompoint
  '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03]'));
SELECT asText(makeSimple(tgeompoint
  '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asText(makeSimple(tgeompoint
  '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]'));

--------------------------------------------------------

-- 2D
SELECT asText(atGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint '[Point(0 3)@2001-01-01, Point(1 1)@2001-01-02, Point(3 2)@2001-01-03, Point(0 3)@2001-01-04]', geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))'));
-- The point enters the area between two microseconds: it is restricted from
-- the first microsecond whose position lies in it, the third, to the fourth
SELECT asText(atGeometry(tgeompoint '[Point(-1 0.5)@2001-01-01 00:00:00, Point(2 0.5)@2001-01-01 00:00:00.000007]', geometry 'Polygon((0 0,1 0,1 1,0 1,0 0))'), 6);
SELECT astext(atGeometry(tgeompoint '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-02, Point(0 3)@2001-01-03, Point(
3 0)@2001-01-04]', 'Polygon((1 1,2 1,2 2,1 2,1 1))'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(0 3)@2001-01-01, Point(1 1)@2001-01-02, Point(3 2)@2001-01-03, Point(0 3)@2001-01-04]', geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))'));

SELECT asText(atGeometry(tgeompoint 'Interp=Step;(Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(2 2)@2001-01-03)', geometry 'Linestring(1 1,2 2)'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;(Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(2 2)@2001-01-03)', geometry 'Point(2 2)'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(4 4)@2001-01-01, Point(3 3)@2001-01-02]', geometry 'Polygon((0 0,0 3,3 3,3 0,0 0))'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(4 4)@2001-01-01, Point(5 5)@2001-01-02, Point(3 3)@2001-01-03]', geometry 'Polygon((00 0,0 3,3 3,3 0,0 0))'));

SELECT asText(atGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));

-- 3D
SELECT asText(atGeometry(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring Z empty'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring empty'));

SELECT asText(atGeometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(1 1 1)@2001-01-02]', geometry 'Linestring(0 0,0 2,2 2)'));

SELECT asText(atGeometry(tgeompoint '[Point(1 1)@2001-01-01]', geometry 'Linestring(0 0,1 1)'));
SELECT asText(atGeometry(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02]','Point(2 2)'));
SELECT asText(atGeometry(tgeompoint '[Point(0 1)@2001-01-01,Point(5 1)@2001-01-05]', geometry 'Linestring(0 0,2 2,3 1,4 1,5 0)'));
SELECT atGeometry(tgeompoint '[Point(0 0)@2001-01-01]', geometry 'Polygon((0 1,1 2,2 1,1 0,0 1))');
SELECT atGeometry(tgeompoint '{[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02],[Point(0 0)@2001-01-03]}', geometry 'Polygon((0 1,1 2,2 1,1 0,0 1))');

-- NULL
SELECT asText(atGeometry(tgeompoint '[Point(1 1)@2001-01-01]', geometry 'Linestring(2 2,3 3)'));
SELECT asText(atGeometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]}', geometry 'Linestring(0 1,1 2)'));
SELECT asText(atGeometry(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02)', geometry 'Linestring(1 1,2 2)'));

/* Errors */
SELECT atGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Linestring(1 1,2 2)');
SELECT atGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1 1,2 2 2)');

-- 2D
SELECT asText(minusGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));
-- 3D
SELECT asText(minusGeometry(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeompoint 'Point(1 1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring empty'));

SELECT asText(minusGeometry(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02)', geometry 'Linestring(0 1,2 1)'));
SELECT asText(minusGeometry(tgeompoint '{[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02)}', geometry 'Linestring(0 1,2 1)'));
SELECT asText(minusGeometry(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02]','Point(2 2)'));
SELECT asText(minusGeometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02],[Point(3 3)@2001-01-03]}','Point(2 2)'));

/* Errors */
SELECT minusGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Linestring(1 1,2 2)');
SELECT minusGeometry(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1 1,2 2 2)');

--------------------------------------------------------

-- Equivalences
WITH temp(trip, geo) AS (
  SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(3 1 1)@2001-01-03,
    Point(3 1 3)@2001-01-05]', geometry 'Polygon((2 0,2 2,4 2,4 0,2 0))' )
SELECT trip = merge(atGeometry(trip, geo), minusGeometry(trip, geo))
FROM temp;

-------------------------------------------------------------------------------
-- atGeometry, minusGeometry on a geodetic point
-------------------------------------------------------------------------------

SELECT asText(atGeometry(tgeogpoint 'SRID=4326;Point(1 1)@2001-01-01', geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))'), 6);
SELECT asText(atGeometry(tgeogpoint 'SRID=4326;Point(5 5)@2001-01-01', geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))'), 6);
SELECT asText(minusGeometry(tgeogpoint 'SRID=4326;Point(5 5)@2001-01-01', geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))'), 6);

-- A trip crossing a region leaves it where its own great circle meets the edge
SELECT asText(round(atGeometry(tgeogpoint 'SRID=4326;[Point(-1 1)@2001-01-01, Point(3 1)@2001-01-05]', geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))'), 6));
SELECT asText(round(minusGeometry(tgeogpoint 'SRID=4326;[Point(-1 1)@2001-01-01, Point(3 1)@2001-01-05]', geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))'), 6));

-- A high-latitude crossing, where the great circle departs most from the
-- straight line in longitude and latitude
SELECT asText(atGeometry(tgeogpoint 'SRID=4326;[Point(-170 65)@2001-01-01, Point(-100 65)@2001-01-03]', geography 'SRID=4326;Polygon((-150 60,-150 70,-120 70,-120 60,-150 60))'), 6);

-- The at and minus restrictions partition the trip
WITH temp(trip, geo) AS (
  SELECT tgeogpoint 'SRID=4326;[Point(-1 1)@2001-01-01, Point(3 1)@2001-01-05]',
    geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))' )
SELECT trip = merge(atGeometry(trip, geo), minusGeometry(trip, geo))
FROM temp;

-- A multipolygon states two regions
SELECT asText(round(atGeometry(tgeogpoint 'SRID=4326;[Point(-1 1)@2001-01-01, Point(7 1)@2001-01-09]', geography 'SRID=4326;Multipolygon(((0 0,0 2,2 2,2 0,0 0)),((4 0,4 2,6 2,6 0,4 0)))'), 6));

-- A sequence that does not interpolate holds the position of each instant
SELECT asText(atGeometry(tgeogpoint 'SRID=4326;Interp=Step;[Point(1 1)@2001-01-01, Point(5 5)@2001-01-02, Point(1 1)@2001-01-03]', geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))'), 6);
SELECT asText(atGeometry(tgeogpoint 'SRID=4326;{Point(1 1)@2001-01-01, Point(5 5)@2001-01-02}', geography 'SRID=4326;Polygon((0 0,0 2,2 2,2 0,0 0))'), 6);

-- A point with Z held at each instant meets a geometry with Z in three
-- dimensions: on the tilted triangle, a quarter above it, at its vertex and on
-- the middle of an edge; a point without Z reads the geometry in two
SELECT asText(atGeometry(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(1 1 1.25)@2001-01-02, Point(3 0 0)@2001-01-03, Point(1.5 1.5 0)@2001-01-04]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(minusGeometry(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(1 1 1.25)@2001-01-02, Point(3 0 0)@2001-01-03, Point(1.5 1.5 0)@2001-01-04]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint '{Point(1 1 1)@2001-01-01, Point(1 1 1.25)@2001-01-02, Point(0 0 3)@2001-01-03}', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint 'Point(1 1 1.25)@2001-01-01', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint '{Point(1 1)@2001-01-01, Point(4 4)@2001-01-02}', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));

-- A point with Z in linear interpolation meets a geometry with Z when
-- tIntersects holds: it leaves the tilted triangle, goes through it, runs in its
-- plane across it, follows an edge, and passes beside it
SELECT asText(atGeometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(1 1 2)@2001-01-02]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(minusGeometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(1 1 2)@2001-01-02]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint '[Point(1 1 0)@2001-01-01, Point(1 1 4)@2001-01-05]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint '[Point(-1 1 3)@2001-01-01, Point(3 1 -1)@2001-01-05]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(minusGeometry(tgeompoint '[Point(1 1 0)@2001-01-01, Point(1 1 4)@2001-01-05]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(minusGeometry(tgeompoint '[Point(-1 1 3)@2001-01-01, Point(3 1 -1)@2001-01-05]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint '(Point(3 0 0)@2001-01-01, Point(0 3 0)@2001-01-04)', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint '[Point(3 3 0)@2001-01-01, Point(3 3 4)@2001-01-05]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(minusGeometry(tgeompoint '[Point(3 3 0)@2001-01-01, Point(3 3 4)@2001-01-05]', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
-- Two sequences, a line, a point, an empty geometry, a face with a hole, and a
-- closed surface, which is met where the point goes through its faces
SELECT asText(atGeometry(tgeompoint '{[Point(1 1 0)@2001-01-01, Point(1 1 4)@2001-01-05], [Point(1 1 1)@2001-01-06, Point(0 1 2)@2001-01-08]}', geometry 'Triangle Z((0 0 3,3 0 0,0 3 0,0 0 3))'));
SELECT asText(atGeometry(tgeompoint '[Point(0 0 0)@2001-01-01, Point(4 4 4)@2001-01-05]', geometry 'Linestring Z(1 1 1,2 2 2,2 2 5)'));
SELECT asText(atGeometry(tgeompoint '[Point(0 0 0)@2001-01-01, Point(4 4 4)@2001-01-05]', geometry 'Point Z(3 3 3)'));
SELECT asText(atGeometry(tgeompoint '[Point(0 0 0)@2001-01-01, Point(4 4 4)@2001-01-05]', geometry 'Polygon Z empty'));
SELECT asText(atGeometry(tgeompoint '[Point(0 2 1)@2001-01-01, Point(8 2 1)@2001-01-09]', geometry 'Polygon Z((1 0 1,7 0 1,7 4 1,1 4 1,1 0 1),(3 1 1,5 1 1,5 3 1,3 3 1,3 1 1))'));
SELECT asText(atGeometry(tgeompoint '[Point(-1 1 1)@2001-01-01, Point(3 1 1)@2001-01-05]', geometry 'PolyhedralSurface Z(((0 0 0,0 2 0,2 2 0,2 0 0,0 0 0)),((0 0 2,2 0 2,2 2 2,0 2 2,0 0 2)),((0 0 0,2 0 0,2 0 2,0 0 2,0 0 0)),((0 2 0,0 2 2,2 2 2,2 2 0,0 2 0)),((0 0 0,0 0 2,0 2 2,0 2 0,0 0 0)),((2 0 0,2 2 0,2 2 2,2 0 2,2 0 0)))'));
SELECT asText(minusGeometry(tgeompoint '[Point(-1 1 1)@2001-01-01, Point(3 1 1)@2001-01-05]', geometry 'PolyhedralSurface Z(((0 0 0,0 2 0,2 2 0,2 0 0,0 0 0)),((0 0 2,2 0 2,2 2 2,0 2 2,0 0 2)),((0 0 0,2 0 0,2 0 2,0 0 2,0 0 0)),((0 2 0,0 2 2,2 2 2,2 2 0,0 2 0)),((0 0 0,0 0 2,0 2 2,0 2 0,0 0 0)),((2 0 0,2 2 0,2 2 2,2 0 2,2 0 0)))'));

/* Errors */
SELECT asText(atGeometry(tgeogpoint 'SRID=4326;Point(1 1)@2001-01-01', geography 'SRID=4326;Linestring(0 0,2 2)'));
SELECT asText(atGeometry(tgeogpoint 'SRID=4326;Point(1 1)@2001-01-01', geography 'SRID=4269;Polygon((0 0,0 2,2 2,2 0,0 0))'));
SELECT asText(atGeometry(tgeompoint '[Point(0 0 0)@2001-01-01, Point(4 4 4)@2001-01-05]', geometry 'CircularString Z(0 0 0,1 1 0,2 0 0)'));

--------------------------------------------------------

SELECT asText(atStbox(tgeompoint 'Point(1 1)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));

SELECT asText(atStbox(tgeompoint 'Point(1 1)@2001-01-01', 'STBOX X((1,1),(2,2))'));
SELECT asText(atStbox(tgeompoint 'Point(1 1)@2001-01-01', 'STBOX T([2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint '(Point(2 2)@2001-01-02, Point(3 3)@2001-01-03]', 'STBOX T([2001-01-01,2001-01-02])'));

-- borderInc set to false
SELECT asText(atStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(1 0)@2001-01-02,
  Point(0 0)@2001-01-03, Point(0 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));
SELECT asText(atStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-02,
  Point(2 2)@2001-01-03, Point(2 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));

SELECT asText(minusStbox(tgeompoint 'Point(1 1)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
-- Values inside the box's period but outside its spatial extent belong to
-- the complement.
SELECT asText(minusStbox(tgeompoint 'Point(5 5)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeompoint '{Point(1 1)@2001-01-01, Point(5 5)@2001-01-02}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-03])'));

-- borderInc set to false
SELECT asText(minusStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(1 0)@2001-01-02,
  Point(0 0)@2001-01-03, Point(0 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));
SELECT asText(minusStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-02,
  Point(2 2)@2001-01-03, Point(2 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));

-- Instantaneous sequence
SELECT asText(atStbox(tgeompoint '{Point(1 1)@2001-01-01}', stbox 'STBOX X((1 1),(3 3))'));
SELECT asText(atStbox(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01]', stbox 'STBOX X((1 1),(3 3))'));
SELECT asText(atStbox(tgeompoint '[Point(1 1)@2001-01-01]', stbox 'STBOX X((1 1),(3 3))'));

-- 3D
SELECT asText(atStbox(tgeompoint '[Point(2 0 2)@2001-01-01, Point(2 4 2)@2001-01-02]', stbox 'STBOX Z((1 1 1),(3
3 3))'));
SELECT atStbox (tgeompoint '{Point(1 2 1)@2001-01-01, Point(1 1 3)@2001-01-02}', stbox 'STBOX Z((0 0 0),(1 1 1))');

-- Mix 2D/3D
SELECT asText(atStbox(tgeompoint 'Point(1 1)@2001-01-01', 'STBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint '[Point(1 3 2)@2001-01-01, Point(3 1 2)@2001-01-03]', stbox 'STBOX X((0 0),(2 2)
)'));

-- Edge cases
select astext(atStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(1 3)@2001-01-02, Point(1 1)@2001-01-03]', stbox 'STBOX X((0,0),(2 2))'));
select astext(atStbox(tgeompoint '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-02, Point(1 1)@2001-01-03]', stbox 'STBOX X((0,0),(2 2))'));
select astext(atStbox(tgeompoint '[Point(1 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 1)@2001-01-03]', stbox 'STBOX X((0,0),(1 1))'));
select astext(atStbox(tgeompoint '[Point(0 2)@2001-01-01, Point(2 0)@2001-01-02]', stbox 'STBOX X((0,0),(1 1))'));
select astext(atStbox(tgeompoint '[Point(0 0)@2001-01-01, Point(2 2)@2001-01-02]', stbox 'STBOX X((0,0),(1 1))'));
select astext(atStbox(tgeompoint '[Point(-2 1)@2001-01-01, Point(2 1)@2001-01-02]', stbox 'STBOX X((0,0),(1 1))'));

-- Edge cases with lower_inc / upper_inc = false
select astext(atStbox(tgeompoint '(Point(2 1)@2001-01-01, Point(3 1)@2001-01-02)', stbox 'STBOX X((0,0),(2 2))'));
select astext(atStbox(tgeompoint '(Point(3 1)@2001-01-01, Point(2 1)@2001-01-02)', stbox 'STBOX X((0,0),(2 2))'));
select astext(atStbox(tgeompoint '(Point(1 1)@2001-01-01, Point(2 1)@2001-01-02, Point(3 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));
select astext(atStbox(tgeompoint '(Point(3 1)@2001-01-01, Point(2 1)@2001-01-02, Point(1 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));
select astext(atStbox(tgeompoint '(Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(3 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));
select astext(atStbox(tgeompoint '(Point(3 1)@2001-01-01, Point(3 1)@2001-01-02, Point(1 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));


-- A geodetic point travels the great circle between two positions, and the
-- box is met where that circle crosses it: a trip across the antimeridian
-- sweeps the longitudes the short way round, and the two boxes meeting there
-- state the same crossing
SELECT asText(atStbox(tgeogpoint '[Point(-170 60)@2001-01-01, Point(170 60)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((-180 55),(-157.5 67))', false), 6);
SELECT asText(atStbox(tgeogpoint '[Point(-170 60)@2001-01-01, Point(170 60)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((157.5 55),(180 67))', false), 6);
-- so the pieces hold the period of the trip and its positions, the crossing
-- being an instant of the merge that the trip states by interpolation
WITH trip(tp) AS (
  SELECT tgeogpoint '[Point(-170 60)@2001-01-01, Point(170 60)@2001-01-02]'
), pieces(piece) AS (
  SELECT atStbox(tp, stbox 'SRID=4326;GEODSTBOX X((-180 55),(-157.5 67))', false) FROM trip
  UNION ALL
  SELECT atStbox(tp, stbox 'SRID=4326;GEODSTBOX X((157.5 55),(180 67))', false) FROM trip)
SELECT timeSpan(merge(array_agg(piece))) = (SELECT timeSpan(tp) FROM trip)
    AS pieces_hold_the_period,
  valueAtTimestamp(merge(array_agg(piece)), '2001-01-01 06:00:00') =
    (SELECT valueAtTimestamp(tp, '2001-01-01 06:00:00') FROM trip)
    AS pieces_hold_the_position
FROM pieces;
-- The trip from Point(10 60) to Point(50 60) passes through latitude
-- 61.518762, which a straight line in longitude and latitude never reaches, so
-- the box below it holds the trip at its two ends and not in between
SELECT asText(atStbox(tgeogpoint '[Point(10 60)@2001-01-01, Point(50 60)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((0 55),(60 61))', false), 6);
-- and the trip is what the box holds together with what it does not
WITH trip(tp) AS (
  SELECT tgeogpoint '[Point(10 60)@2001-01-01, Point(50 60)@2001-01-02]')
SELECT timeSpan(merge(atStbox(tp, stbox 'SRID=4326;GEODSTBOX X((0 55),(60 61))', false),
  minusStbox(tp, stbox 'SRID=4326;GEODSTBOX X((0 55),(60 61))', false))) = timeSpan(tp)
  AS at_and_minus_make_the_trip FROM trip;
-- A box leaving its upper border out holds the trip as the planar box does:
-- the trip ending on the east meridian leaves that end out, the trip leaving
-- the box through the west meridian holds its first instant, and the trip
-- running along the east meridian lies on the border and nowhere else
SELECT asText(atStbox(tgeogpoint '[Point(45 30)@2001-01-01, Point(90 30)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((0 0),(90 60))', false), 6);
SELECT asText(atStbox(tgeogpoint '[Point(45 30)@2001-01-01, Point(90 30)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((0 0),(90 60))', true), 6);
SELECT asText(atStbox(tgeogpoint '[Point(0 30)@2001-01-01, Point(-45 30)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((0 0),(90 60))', false), 6);
SELECT asText(atStbox(tgeogpoint '[Point(90 10)@2001-01-01, Point(90 50)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((0 0),(90 60))', false), 6);
SELECT asText(atStbox(tgeogpoint '[Point(90 10)@2001-01-01, Point(90 50)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((0 0),(90 60))', true), 6);
-- A trip through the corner of a box crosses its meridian and its parallel at
-- that instant, and the box holding the corner holds the trip there though it
-- holds no stretch of it
SELECT getTime(atStbox(tgeogpoint '[Point(-45 30)@2001-01-01, Point(45 -30)@2001-01-03]',
  stbox 'SRID=4326;GEODSTBOX X((0 0),(90 60))', false));
SELECT getTime(atStbox(tgeogpoint '[Point(-45 30)@2001-01-01, Point(45 -30)@2001-01-03]',
  stbox 'SRID=4326;GEODSTBOX X((-90 0),(0 60))', false));
SELECT getTime(atStbox(tgeogpoint '[Point(-45 30)@2001-01-01, Point(45 -30)@2001-01-03]',
  stbox 'SRID=4326;GEODSTBOX X((0 -60),(90 0))', false));
-- The trip from Point(-30 0) to Point(60 -30) ends at the southernmost
-- position of its great circle, so it runs south throughout and never passes
-- below the parallel of its end: the box south of that parallel holds none of
-- it, as the box bounding the trip states
SELECT asText(atStbox(tgeogpoint '[Point(-30 0)@2001-01-01, Point(60 -30)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((30 -60),(60 -30))', true), 6);
SELECT asText(atStbox(tgeogpoint '[Point(-30 0)@2001-01-01, Point(60 -30)@2001-01-02]',
  stbox 'SRID=4326;GEODSTBOX X((30 -30),(60 0))', false), 6);
SELECT ymin(tgeogpoint '[Point(-30 0)@2001-01-01, Point(60 -30)@2001-01-02]'::stbox);

/* Errors */
SELECT asText(atStbox(tgeompoint 'SRID=4326;Point(1 1)@2001-01-01', 'GEODSTBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeompoint 'SRID=5676;Point(1 1)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));

-------------------------------------------------------------------------------

-- Equivalences
WITH temp(trip, box) AS (
  SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(3 1 1)@2001-01-03,
    Point(3 1 3)@2001-01-05]', stbox 'STBox Z((2 0 0),(4 2 2))' )
SELECT trip = merge(atStbox(trip, box), minusStbox(trip,box))
FROM temp;

-- A chord of the box shorter than a microsecond, entered through a border the
-- box leaves out, holds no instant and is no part of the answer. The segment
-- reaches y = 0 at 00:00:00.000003 and x = 90 at 00:00:00.0000035, which
-- truncates to the same microsecond
SELECT asText(atStbox(tgeompoint
  '[Point(135 45)@2001-01-01 00:00:00.000002+00, Point(75 -45)@2001-01-01 00:00:00.000004+00]',
  stbox 'STBOX X((90,-90),(180,0))', false));
SELECT count(*) AS fragments
FROM spaceSplit(tgeompoint
  '[Point(135 45)@2001-01-01 00:00:00.000002+00, Point(75 -45)@2001-01-01 00:00:00.000004+00]',
  90.0);
-- The same holds for a chord dated at the instant the segment starts at,
-- though it starts inside the segment: the segment below reaches x = 90 and
-- x = 0 within its single microsecond
SELECT asText(atStbox(tgeompoint
  '[Point(165 0)@2001-01-01 00:00:00.000001+00, Point(-45 -30)@2001-01-01 00:00:00.000002+00]',
  stbox 'STBOX X((0,-90),(90,0))', false));
-- A trip whose lower bound is exclusive holds every later instant it starts a
-- segment at. The first segment below never meets the box, and the chord of
-- the second, entered through the border y = 0 the box holds and left
-- through y = 90 within its single microsecond, is dated at the instant that
-- segment starts at, which the trip holds
SELECT asText(atStbox(tgeompoint
  '(Point(120 -45)@2001-01-01 00:00:00.000001+00, Point(-45 -45)@2001-01-01 00:00:00.000002+00, Point(-45 150)@2001-01-01 00:00:00.000003+00]',
  stbox 'STBOX X((-90,0),(0,90))', false));

-------------------------------------------------------------------------------
-- atElevation, minusElevation
-------------------------------------------------------------------------------

SELECT astext(atElevation(tgeompoint '[Point(1 1 1)@2001-01-01, Point(4 4 4)@2001-01-04, Point(1 1 1)@2001-01-07]', floatspan '[2,3]'));
SELECT astext(minusElevation(tgeompoint '[Point(1 1 1)@2001-01-01, Point(4 4 4)@2001-01-04, Point(1 1 1)@2001-01-07]', floatspan '[2,3]'));

-- The elevation of a geodetic point admits the same periods as the planar one,
-- while its positions follow the great circle
SELECT asText(atElevation(tgeogpoint 'SRID=4326;[Point(1 1 1)@2001-01-01, Point(4 4 4)@2001-01-04, Point(1 1 1)@2001-01-07]', floatspan '[2,3]'), 6);
SELECT asText(minusElevation(tgeogpoint 'SRID=4326;[Point(1 1 1)@2001-01-01, Point(4 4 4)@2001-01-04, Point(1 1 1)@2001-01-07]', floatspan '[2,3]'), 6);
SELECT getTime(atElevation(tgeogpoint 'SRID=4326;[Point(1 1 1)@2001-01-01, Point(4 4 4)@2001-01-04, Point(1 1 1)@2001-01-07]', floatspan '[2,3]')) =
  getTime(atElevation(tgeompoint '[Point(1 1 1)@2001-01-01, Point(4 4 4)@2001-01-04, Point(1 1 1)@2001-01-07]', floatspan '[2,3]'));

SELECT asText(atElevation(tgeogpoint 'SRID=4326;{Point(1 1 1)@2001-01-01, Point(2 2 5)@2001-01-02}', floatspan '[0,2]'), 6);
SELECT asText(atElevation(tgeogpoint 'SRID=4326;Point(1 1 1)@2001-01-01', floatspan '[0,2]'), 6);
SELECT asText(minusElevation(tgeogpoint 'SRID=4326;Point(1 1 1)@2001-01-01', floatspan '[5,6]'), 6);

/* Errors */
SELECT asText(atElevation(tgeogpoint 'SRID=4326;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', floatspan '[0,2]'));

--------------------------------------------------------

-------------------------------------------------------------------------------
-- Length and pipeline transformation of a geometry or a geography

SELECT length(geometry 'Linestring(0 0,3 4)');
SELECT length(geometry 'Linestring(0 0,3 4,3 0)') = ST_Length(geometry 'Linestring(0 0,3 4,3 0)');
SELECT length(geometry 'Polygon((0 0,1 0,1 1,0 0))') = ST_Length(geometry 'Polygon((0 0,1 0,1 1,0 0))');
SELECT length(geometry 'Point(1 1)');
SELECT round(length(geography 'Linestring(4.35 50.85,4.40 50.85)'), 6);
SELECT length(geography 'Linestring(4.35 50.85,4.40 50.85)') = ST_Length(geography 'Linestring(4.35 50.85,4.40 50.85)');
SELECT length(geography 'Polygon((4.35 50.85,4.40 50.85,4.40 50.90,4.35 50.85))');
-- A string literal keeps the length of a text
SELECT length('Linestring(0 0,3 4)');

WITH test(geom, pipeline) AS (
  SELECT geometry 'SRID=4326;Point(2.123456 49.123456)',
   text 'urn:ogc:def:coordinateOperation:EPSG::16031' )
SELECT ST_AsText(transformPipeline(transformPipeline(geom, pipeline, 4326), pipeline, 4326, false), 3) = ST_AsText(geom, 3)
FROM test;
SELECT ST_AsText(transformPipeline(geometry 'SRID=4326;POINT(2 49)',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031'), 6) =
  ST_AsText(startValue(transformPipeline(tgeompoint 'SRID=4326;POINT(2 49)@2001-01-01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031')), 6);
SELECT ST_SRID(transformPipeline(geometry 'SRID=4326;POINT(2 49)',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031'));
SELECT ST_AsText(transformPipeline(geography 'SRID=4326;POINT(2 49)',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031', 4326, true)::geometry, 6) =
  ST_AsText(startValue(transformPipeline(tgeogpoint 'SRID=4326;POINT(2 49)@2001-01-01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031', 4326, true))::geometry, 6);

-- One degree of meridian near the equator measures about 110575 m on the spheroid and 111195 m on the sphere
SELECT round(length(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]'), 3);
SELECT round(length(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', false), 3);
SELECT round(cumulativeLength(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]'), 3);
SELECT round(cumulativeLength(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', false), 3);
SELECT round(speed(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]'), 6);
SELECT round(speed(tgeogpoint '[Point(0 1)@2001-01-01, Point(0 2)@2001-01-02]', false), 6);
SELECT round(length(geography 'Linestring(0 1,0 2)')::numeric, 3);
SELECT round(length(geography 'Linestring(0 1,0 2)', false)::numeric, 3);

-------------------------------------------------------------------------------
-- force2D and force3D
-------------------------------------------------------------------------------

SELECT asEWKT(force2D(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]'));
SELECT asEWKT(force2D(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]'));
SELECT asEWKT(force2D(tgeompoint '[Point(0 0 0)@2001-01-01, Point(1 1 50)@2001-01-02, Point(2 2 0)@2001-01-03]'));
SELECT asEWKT(force2D(tgeompoint '{[Point(0 0 1)@2001-01-01, Point(1 1 1)@2001-01-02), [Point(1 1 5)@2001-01-02, Point(2 2 5)@2001-01-03]}'));
SELECT asEWKT(force2D(tgeompoint 'Interp=Step;[Point(0 0 1)@2001-01-01, Point(0 0 2)@2001-01-02]'));
SELECT asEWKT(force2D(tgeompoint '{Point(0 0 1)@2001-01-01, Point(0 0 2)@2001-01-02}'));
SELECT asEWKT(force2D(tgeogpoint 'SRID=4326;[Point(0 0 100)@2001-01-01, Point(1 1 200)@2001-01-02]'));
SELECT asEWKT(force3D(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]'));
SELECT asEWKT(force3D(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', 50));
SELECT asEWKT(force3D(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]', 50));
SELECT asEWKT(force3D(tgeogpoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', 50));
SELECT force3D(tgeompoint 'Point(0 0)@2001-01-01', 'Infinity');
/* The box follows the dimensions of the result */
SELECT stbox(force2D(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]'));
SELECT stbox(force3D(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]', 50));
SELECT stbox(force2D(tgeogpoint '[Point(0 0 100)@2001-01-01, Point(1 1 200)@2001-01-02]'));
/* The way to choose the dimensions a relation between two values reads */
SELECT tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]' |=| tgeompoint '[Point(0 0 10000)@2001-01-01, Point(10 0 10000)@2001-01-02]';
SELECT force3D(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]') |=| tgeompoint '[Point(0 0 10000)@2001-01-01, Point(10 0 10000)@2001-01-02]';
SELECT force3D(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]', 50) |=| tgeompoint '[Point(0 0 10000)@2001-01-01, Point(10 0 10000)@2001-01-02]';
/* The turning point of the temporal distance reads the rule as well */
SELECT round(tgeompoint '[Point(0 0 7)@2001-01-01, Point(2 0 7)@2001-01-03]' <-> geometry 'Point(1 1)', 6);
SELECT round(tgeompoint '[Point(0 0)@2001-01-01, Point(2 0)@2001-01-03]' <-> geometry 'Point(1 1 9)', 6);
