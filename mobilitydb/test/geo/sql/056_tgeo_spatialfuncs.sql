-- Conversions

SELECT asText(tgeompoint(tgeometry 'Point(1 1)@2001-01-01'));
SELECT asText(tgeompoint(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asText(tgeompoint(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asText(tgeompoint(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asText(tgeogpoint(tgeography 'Point(1.5 1.5)@2001-01-01'));
SELECT asText(tgeogpoint(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asText(tgeogpoint(tgeography '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asText(tgeogpoint(tgeography '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
/* Errors */
SELECT tgeompoint(tgeometry 'Linestring(1 1,2 2)@2001-01-01');
SELECT tgeompoint(tgeometry '{Linestring(1 1,2 2)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tgeompoint(tgeometry '[Linestring(1 1,2 2)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tgeompoint(tgeometry '{[Linestring(1 1,2 2)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

-------------------------------------------------------------------------------

SELECT asText(tgeometry(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asText(tgeometry(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asText(tgeometry(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asText(tgeometry(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asText(tgeography(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asText(tgeography(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asText(tgeography(tgeogpoint 'Interp=Step;[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asText(tgeography(tgeogpoint 'Interp=Step;{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
/* Errors */
SELECT tgeography(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT tgeography(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
SELECT tgeompoint(tgeometry 'Linestring(1 1,2 2)@2001-01-01');
SELECT tgeompoint(tgeometry '{Linestring(1 1,2 2)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tgeompoint(tgeometry 'Interp=Step;[Linestring(1 1,2 2)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tgeompoint(tgeometry 'Interp=Step;{[Linestring(1 1,2 2)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

-------------------------------------------------------------------------------
-- Geoset

SELECT SRID(geomset '{"SRID=5676;Point(1 1)", "SRID=5676;Point(2 2)"}');
SELECT asEWKT(setSRID(geomset '{"Point(0 0)", "Point(1 1)"}', 5676));

-- setSRID reads an SRID as ST_SetSRID reads it, an SRID above the maximum
-- folding into the reserved range, and the values and the bounding box of a
-- temporal point or a set state that one SRID
WITH s(srid) AS (VALUES (3857), (1000000), (999999999)),
t AS (SELECT srid, ST_SRID(ST_SetSRID(geometry 'Point(1 1)', srid)) AS expected,
  setSRID(stbox 'STBOX X((1,1),(2,2))', srid) AS box,
  setSRID(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],
    [Point(3 3)@2001-01-03, Point(4 4)@2001-01-04]}', srid) AS temp,
  setSRID(geomset '{"Point(1 1)", "Point(2 2)"}', srid) AS gs FROM s)
SELECT srid, expected, SRID(box), SRID(temp), SRID(temp::stbox),
  ST_SRID(endValue(temp)), SRID(gs), SRID(gs::stbox), ST_SRID(endValue(gs))
FROM t;
-- The invalid SRID is refused, and a negative SRID is set as the unknown SRID
-- 0, on a temporal point and a set as on a geometry
SELECT setSRID(stbox 'STBOX X((1,1),(2,2))', 1000001);
SELECT setSRID(tgeompoint 'Point(1 1)@2001-01-01', 1000001);
SELECT setSRID(tgeompoint 'Point(1 1)@2001-01-01', -1);
SELECT setSRID(geomset '{"Point(1 1)"}', -1);

-- Tests independent of the PROJ version
WITH test(geoset) AS (
  SELECT geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}' )
SELECT asEWKT(transform(transform(geoset, 5676), 4326), 6) FROM test;

-- Noop
SELECT asEWKT(transform(geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}', 4326));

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

-- Robustness tests
SELECT round(transform(transform(stbox 'SRID=4326;STBOX X((1,1),(2,2))', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;STBOX Z((1,1,1),(2,2,2))', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;STBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])', 5676), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;GEODSTBOX Z((1,1,1),(2,2,2))', 4269), 4326), 1);
SELECT round(transform(transform(stbox 'SRID=4326;GEODSTBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])', 4269), 4326), 1);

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
SELECT SRID(tgeometry 'Point(1 1)@2001-01-01');
SELECT SRID(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT SRID(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT SRID(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT SRID(tgeography 'Point(1.5 1.5)@2001-01-01');
SELECT SRID(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT SRID(tgeography '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT SRID(tgeography '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
-- 3D
SELECT SRID(tgeometry 'Point(1 1 1)@2001-01-01');
SELECT SRID(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT SRID(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT SRID(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT SRID(tgeography 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT SRID(tgeography '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT SRID(tgeography '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT SRID(tgeography '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

SELECT asEWKT(setSRID(tgeometry 'Point(1 1 1)@2001-01-01', 5676));
SELECT asEWKT(setSRID(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', 5676));
SELECT asEWKT(setSRID(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', 5676));
SELECT asEWKT(setSRID(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 5676));
SELECT asEWKT(setSRID(tgeography 'Point(1.5 1.5 1.5)@2001-01-01', 4269));
SELECT asEWKT(setSRID(tgeography '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', 4269));
SELECT asEWKT(setSRID(tgeography '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', 4269));
SELECT asEWKT(setSRID(tgeography '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 4269));

SELECT startValue(transform(tgeometry 'SRID=5676;Point(1 2 3)@2001-01-01', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
SELECT startValue(transform(tgeometry 'SRID=5676;{Point(1 2 3)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 2 3)@2001-01-03}', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
SELECT startValue(transform(tgeometry 'SRID=5676;[Point(1 2 3)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 2 3)@2001-01-03]', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
SELECT startValue(transform(tgeometry 'SRID=5676;{[Point(1 2 3)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 2 3)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 4326)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 4326);
-- Noop
SELECT startValue(transform(tgeometry 'SRID=5676;Point(1 2 3)@2001-01-01', 5676)) = st_transform(geometry 'SRID=5676;Point(1 2 3)', 5676);
SELECT startValue(transform(tgeometry 'SRID=5676;Point(1 2 3)@2001-01-01', 4326)) = st_transform(geometry 'SRID=4326;Point(1 2 3)', 4326);

-------------------------------------------------------------------------------
-- Transform with pipeline

WITH test(geoset, pipeline) AS (
  SELECT geomset 'SRID=4326;{"Point(1.0 2.0 3.0)","Point(4.0 5.0 6.0)"}',
   text 'urn:ogc:def:coordinateOperation:EPSG::16031' )
SELECT asText(transformPipeline(transformPipeline(geoset, pipeline, 4326), pipeline, 4326, false), 3) = asText(geoset, 3)
FROM test;

WITH test(box, pipeline) AS (
  SELECT tgeometry 'SRID=4326;[POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02]'::stbox,
   text 'urn:ogc:def:coordinateOperation:EPSG::16031' )
SELECT asText(transformPipeline(transformPipeline(box, pipeline, 4326), pipeline, 4326, false), 3) = asText(box, 3)
FROM test;

-- This test ensure correctness between PostGIS and MobilityDB results.
-- However, it was commented out since not all installations have the latest
-- PostGIS version 3.4
-- SELECT startValue(transformPipeline(tgeometry 'SRID=4326;Point(1 2 3)@2001-01-01',
  -- 'urn:ogc:def:coordinateOperation:EPSG::16031', 5676, true)) =
  -- st_transformpipeline(geometry 'SRID=4326;Point(1 2 3)', 'urn:ogc:def:coordinateOperation:EPSG::16031', 5676);

SELECT asText(transformPipeline(tgeometry 'SRID=4326;POINT(2 49)@2001-01-01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031'));
SELECT asText(transformPipeline(tgeometry 'POINT(426857.9877165967 5427937.523342293)@2001-01-01 00:00:00+01',
  text 'urn:ogc:def:coordinateOperation:EPSG::16031', 4326, false), 3);

--------------------------------------------------------

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeometry 'SRID=4326;POINT(2.123456 49.123456)@2001-01-01' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeometry 'SRID=4326;{POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02}' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeometry 'SRID=4326;[POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02]' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

WITH test1(pipeline) AS (
  SELECT text 'urn:ogc:def:coordinateOperation:EPSG::16031' ),
test2(temp) AS (
  SELECT tgeometry 'SRID=4326;{[POINT(2.123456 49.123456)@2001-01-01, POINT(3.123456 50.123456)@2001-01-02],'
    '[POINT(2.123456 49.123456)@2001-01-03, POINT(3.123456 50.123456)@2001-01-04]}' )
SELECT DISTINCT asText(transformPipeline(transformPipeline(temp, pipeline, 4326), pipeline, 4326, false), 3) = asText(temp, 3)
FROM test1, test2;

--------------------------------------------------------

-- Rounding a geometry leaves the geometry it reads unchanged
SELECT ST_AsText(g), ST_AsText(round(g, 2)), ST_AsText(g)
FROM (VALUES (geometry 'Point(1.123456789 2.987654321)')) t(g);
SELECT ST_AsText(g), ST_AsText(round(g, 2)), ST_AsText(g)
FROM (VALUES (geometry 'Linestring(1.123456789 2.987654321,3.333333333 4.444444444)')) t(g);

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
-- Empty members of a geometry that is not empty
SELECT ST_NPoints(round(geometry 'MultiPoint(EMPTY,(1.123456789 1.123456789))', 6));
SELECT ST_AsText(round(geometry 'MultiLinestring(EMPTY,(1.123456789 1.123456789,2.123456789 2.123456789))', 6));
SELECT ST_AsText(round(geometry 'GeometryCollection(Point Empty,Point(1.123456789 1.123456789))', 6));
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
-- transform(geometry, integer) / transform(geography, integer)
-- MEOS transforms a geometry as PostGIS ST_Transform does, so the two agree
-- exactly.
--------------------------------------------------------

SELECT ST_AsText(transform(geometry 'SRID=4326;Point(4.35 50.85)', 3812)) =
       ST_AsText(ST_Transform(geometry 'SRID=4326;Point(4.35 50.85)', 3812));
SELECT ST_AsText(transform(geometry 'SRID=4326;Linestring(4.35 50.85,4.40 50.90)', 3812)) =
       ST_AsText(ST_Transform(geometry 'SRID=4326;Linestring(4.35 50.85,4.40 50.90)', 3812));
SELECT ST_SRID(transform(geometry 'SRID=3812;Point(150000 170000)', 4326));
-- geography stays in a lon/lat system (MEOS refuses a projected target); a
-- same-system reprojection is a no-op
SELECT ST_SRID(transform(geography 'SRID=4326;Point(4.35 50.85)', 4326));

-- asEWKT(geometry/geography): MobilityDB EWKT serialization, must equal ST_AsEWKT
SELECT asEWKT(geometry 'SRID=4326;Point(4.35 50.85)') =
       ST_AsEWKT(geometry 'SRID=4326;Point(4.35 50.85)');
SELECT asEWKT(geometry 'SRID=3812;Linestring(150000 170000,160000 180000)', 2) =
       ST_AsEWKT(geometry 'SRID=3812;Linestring(150000 170000,160000 180000)', 2);
SELECT asEWKT(geography 'SRID=4326;Point(4.35 50.85)') =
       ST_AsEWKT(geography 'SRID=4326;Point(4.35 50.85)');

-- asHexEWKB(geometry/geography) must equal ST_AsHEXEWKB, and the readers invert it
SELECT asHexEWKB(geometry 'SRID=4326;Point(4.35 50.85)') =
       ST_AsHEXEWKB(geometry 'SRID=4326;Point(4.35 50.85)');
SELECT asHexEWKB(geometry 'SRID=3812;Linestring(150000 170000,160000 180000)', 'XDR') =
       ST_AsHEXEWKB(geometry 'SRID=3812;Linestring(150000 170000,160000 180000)', 'XDR');
SELECT asHexEWKB(geometry 'SRID=3812;Linestring(150000 170000,160000 180000)', 'NDR') =
       ST_AsHEXEWKB(geometry 'SRID=3812;Linestring(150000 170000,160000 180000)', 'NDR');
SELECT asHexEWKB(geography 'SRID=4326;Point(4.35 50.85)') =
       ST_AsHEXEWKB(geography 'SRID=4326;Point(4.35 50.85)'::geometry);
SELECT ST_AsEWKT(geometryFromHexEWKB(asHexEWKB(geometry 'SRID=3812;Linestring(150000 170000,160000 180000)')));
SELECT ST_AsEWKT(geometryFromHexEWKB(asHexEWKB(geometry 'Point(1 1)', 'XDR')));
SELECT ST_AsEWKT(geographyFromHexEWKB(asHexEWKB(geography 'SRID=4326;Point(4.35 50.85)')));
SELECT asHexEWKB(geometry 'SRID=3812;Point(1 2)', 'NDR');
SELECT ST_AsEWKT(geographyFromHexEWKB('0101000020E61000006666666666661140CDCCCCCCCC6C4940'));
/* Errors */
SELECT asHexEWKB(geometry 'Point(1 1)', 'ABC');
SELECT geometryFromHexEWKB('XYZ');

--------------------------------------------------------

-- 2D
SELECT asText(round(tgeometry 'Point(1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeometry '{Point(1.12345 1.12345)@2001-01-01, Point(2 2)@2001-01-02, Point(1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeometry '[Point(1.12345 1.12345)@2001-01-01, Point(2 2)@2001-01-02, Point(1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeometry '{[Point(1.12345 1.12345)@2001-01-01, Point(2 2)@2001-01-02, Point(1.12345 1.12345)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 2));
SELECT asText(round(tgeography 'Point(1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeography '{Point(1.12345 1.12345)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeography '[Point(1.12345 1.12345)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeography '{[Point(1.12345 1.12345)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.12345 1.12345)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 2));
-- 3D
SELECT asText(round(tgeometry 'Point(1.12345 1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeometry '{Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeometry '[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeometry '{[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 2));
SELECT asText(round(tgeography 'Point(1.12345 1.12345 1.12345)@2001-01-01', 2));
SELECT asText(round(tgeography '{Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03}', 2));
SELECT asText(round(tgeography '[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03]', 2));
SELECT asText(round(tgeography '{[Point(1.12345 1.12345 1.12345)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.12345 1.12345 1.12345)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', 2));

SELECT asText(round(ARRAY[tgeometry '[Point(1.55 1.55)@2001-01-01, Point(2.55 2.55)@2001-01-02, Point(1.55 1.55)@2001-01-03]', '[Point(3.55 3.55)@2001-01-04, Point(3.55 3.55)@2001-01-05]'],1));
SELECT round(ARRAY[]::tgeometry[]);

--------------------------------------------------------

SELECT asEWKT(tgeometry 'Point(1 1)@2001-01-01'::tgeography);
SELECT asEWKT(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::tgeography);
SELECT asEWKT(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'::tgeography);
SELECT asEWKT(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'::tgeography);

SELECT asEWKT(tgeography 'Point(1.5 1.5)@2001-01-01'::tgeometry);
SELECT asEWKT(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'::tgeometry);
SELECT asEWKT(tgeography '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'::tgeometry);
SELECT asEWKT(tgeography '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'::tgeometry);

-- A temporal point widened to a temporal geometry keeps its values and its
-- SRID, including the unknown SRID
SELECT asEWKT(tgeompoint 'Point(1 1)@2001-01-01'::tgeometry);
SELECT asEWKT(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::tgeometry);
SELECT asEWKT(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]'::tgeometry);
SELECT asEWKT(tgeompoint 'SRID=3812;Point(1 1)@2001-01-01'::tgeometry);
SELECT asEWKT(tgeogpoint 'SRID=4326;Point(1 1)@2001-01-01'::tgeography);

/* Errors */
SELECT asEWKT(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]'::tgeometry);

--------------------------------------------------------

-- 2D
SELECT ST_AsText(traversedArea(tgeometry 'Point(1 1)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(traversedArea(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(traversedArea(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'))) AS t(dp);
SELECT ST_AsText(traversedArea(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT ST_AsText(traversedArea(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsText(traversedArea(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsText(traversedArea(tgeography 'Point(1.5 1.5)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(traversedArea(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(traversedArea(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}')::geometry)) AS t(dp);
SELECT ST_AsText(traversedArea(tgeography '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT ST_AsText(traversedArea(tgeography '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
-- 3D
SELECT ST_AsText(traversedArea(tgeometry 'Point(1 1 1)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(traversedArea(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(traversedArea(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'))) AS t(dp);
SELECT ST_AsText(traversedArea(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'));
SELECT ST_AsText(traversedArea(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
-- Two discs a rounding step apart cover the area of one
SELECT round(ST_Area(traversedArea(tgeometry '{Curvepolygon(Circularstring(-8 -3,4 -3,-8 -3))@2001-01-01,
  Curvepolygon(Circularstring(-8.000000000000005 -2.9999999999999996,4.000000000000003 -2.9999999999999996,-8.000000000000005 -2.9999999999999996))@2001-01-02}', true))::numeric, 6);
SELECT ST_AsText(traversedArea(tgeography 'Point(1.5 1.5 1.5)@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(traversedArea(tgeography '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(traversedArea(tgeography '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}')::geometry)) AS t(dp);
SELECT ST_AsText(traversedArea(tgeography '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'));
SELECT ST_AsText(traversedArea(tgeography '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'));

-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(traversedArea(tgeometry '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(traversedArea(tgeometry '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}'))) AS t(dp);
-- SELECT ST_AsText(traversedArea(tgeography '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(traversedArea(tgeography '{[Point(1 1)@2001-01-01], [Point(1 1)@2001-02-01], [Point(1 1)@2001-03-01]}')::geometry)) AS t(dp);

-- Space-time volume, the integral of the area over the time in microseconds,
-- read here in days
SELECT spaceTimeVolume(tgeometry '[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Polygon((1 1,3 1,3 3,1 3,1 1))@2001-01-02]') / (24 * 3600 * 1e6);
SELECT spaceTimeVolume(tgeometry '{[Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-02], [Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-03, Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-05]}') / (24 * 3600 * 1e6);
SELECT spaceTimeVolume(tgeometry 'Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01');
SELECT spaceTimeVolume(tgeometry '{Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-01, Polygon((0 0,2 0,2 2,0 2,0 0))@2001-01-02}');
SELECT spaceTimeVolume(tgeometry '[Linestring(0 0,2 2)@2001-01-01, Linestring(0 0,2 2)@2001-01-02]');
SELECT round((spaceTimeVolume(tgeography '[Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-01, Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-02]') / (24 * 3600 * 1e6) / area(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))'))::numeric, 6);
SELECT round((spaceTimeVolume(tgeography '[Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-01, Polygon((0 0,1 0,1 1,0 1,0 0))@2001-01-02]', false) / (24 * 3600 * 1e6) / area(geography 'Polygon((0 0,1 0,1 1,0 1,0 0))', false))::numeric, 6);
/* Errors */
\set VERBOSITY terse
SELECT spaceTimeVolume(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');
\set VERBOSITY default
SELECT spaceTimeVolume(tgeometry '[Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1))@2001-01-01, Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1))@2001-01-02]');

---------------------------------------------------------

SELECT asText(centroid(tgeometry '[Point(1 1)@2001-01-01, Linestring(1 1,3 3)@2001-01-02, Polygon((1 1,4 4,7 1,1 1))@2001-01-03]'));
SELECT asText(centroid(tgeography '[MultiPoint(1 1,4 4,7 1)@2001-01-01, Polygon((1 1,4 4,7 1,1 1))@2001-01-02]'),6);

-- The centroid is a mean, so it is taken in every dimension the value states.
-- The centroid of a single point is that point, ordinates included
SELECT asText(centroid(tgeometry '[Point Z(1 2 3)@2001-01-01]'));
SELECT asText(centroid(tgeometry '[Polygon Z((0 0 5,0 4 5,4 4 5,4 0 5,0 0 5))@2001-01-01]'));
SELECT asText(centroid(tgeometry '[MultiPoint Z(0 0 1,2 0 3,0 2 5)@2001-01-01]'),6);
-- A hole is what its POSITION in the polygon says it is: both rings here run
-- the same way round, so a winding rule would add the hole instead of taking
-- it away, and the centroid would read 1.970588 rather than 2.033333
SELECT asText(centroid(tgeometry '[Polygon((0 0,0 4,4 4,4 0,0 0),(1 1,1 2,2 2,2 1,1 1))@2001-01-01]'),6);
-- An arc is answered by its own closed form rather than by stroking it: the
-- centroid of this semicircle stands 2r/pi = 0.636620 above its ends
SELECT asText(centroid(tgeometry '[Circularstring(0 0,1 1,2 0)@2001-01-01]'),6);

---------------------------------------------------------
-- Only 2D is allowed for atGeometry/minusGeometry on tgeometry

SELECT asText(atGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(atGeometry(tgeometry '[Point(0 3)@2001-01-01, Point(1 1)@2001-01-02, Point(3 2)@2001-01-03, Point(0 3)@2001-01-04]', geometry 'Polygon((0 0,0 2,2 2,2 0,0 0))'));
SELECT astext(atGeometry(tgeometry '[Point(0 0)@2001-01-01, Point(3 3)@2001-01-02, Point(0 3)@2001-01-03, Point(
3 0)@2001-01-04]', 'Polygon((1 1,2 1,2 2,1 2,1 1))'));

SELECT asText(atGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(atGeometry(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));

SELECT asText(atGeometry(tgeometry '[Point(1 1)@2001-01-01]', geometry 'Linestring(0 0,1 1)'));
SELECT asText(atGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02]','Point(2 2)'));
SELECT asText(atGeometry(tgeometry '[Point(0 1)@2001-01-01,Point(5 1)@2001-01-05]', geometry 'Linestring(0 0,2 2,3 1,4 1,5 0)'));
SELECT asText(atGeometry(tgeometry '[Point(0 0)@2001-01-01]', geometry 'Polygon((0 1,1 2,2 1,1 0,0 1))'));
SELECT asText(atGeometry(tgeometry '{[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02],[Point(0 0)@2001-01-03]}', geometry 'Polygon((0 1,1 2,2 1,1 0,0 1))'));
-- A geometry collection value restricted to a multi-geometry
SELECT asText(atGeometry(tgeometry 'GeometryCollection(MultiPoint((1 1),(3 3)),Triangle((0 0,4 0,2 4,0 0)))@2001-01-01', geometry 'MultiSurface(CurvePolygon(CircularString(0 2,2 4,4 2,2 0,0 2)),((3 3,4 3,4 4,3 4,3 3)))'), 6);
SELECT asText(atGeometry(tgeometry 'GeometryCollection(Linestring(0 2,4 2),MultiPolygon(((0 0,2 0,2 2,0 2,0 0)),((3 3,4 3,4 4,3 4,3 3))))@2001-01-01', geometry 'MultiSurface(CurvePolygon(CircularString(0 2,2 4,4 2,2 0,0 2)),((3 3,4 3,4 4,3 4,3 3)))'), 6);
SELECT asText(atGeometry(tgeometry 'GeometryCollection(Triangle((4 7,5 2,7 7,4 7)),MultiPolygon(((0 4,1 4,1 7,0 7,0 4)),((6 0,10 0,10 3,6 3,6 0))))@2001-01-01', geometry 'MultiPolygon(((0 7,1 7,1 9,0 9,0 7)),((3 1,5 1,5 5,3 5,3 1)),((6 1,8 1,8 4,6 4,6 1)))'), 6);
-- A curved surface whose vertex lies a rounding away from an edge of the geometry
SELECT asText(atGeometry(tgeometry 'CurvePolygon(CompoundCurve((2 4,3.6 0.8,4.4 0.8),CircularString(4.4 0.8,4.8 2.8,2 4)))@2001-01-01', geometry 'Triangle((0 0,4 0,2 4,0 0))'), 6);
-- A curved surface whose arc starts a rounding away from an edge of the geometry
SELECT asText(atGeometry(tgeometry 'CurvePolygon(CompoundCurve((2 4,3.6 0.8),CircularString(3.6 0.8,3.8973665961010275 1.367544467966324,4 2),CircularString(4 2,3.414213562373095 3.414213562373095,2 4)))@2001-01-01', geometry 'Triangle((0 0,4 0,2 4,0 0))'), 6);

-- NULL
SELECT asText(atGeometry(tgeometry '[Point(1 1)@2001-01-01]', geometry 'Linestring(2 2,3 3)'));
SELECT asText(atGeometry(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]}', geometry 'Linestring(0 1,1 2)'));
SELECT asText(atGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02)', geometry 'Linestring(1 1,2 2)'));

/* Errors */
SELECT atGeometry(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)');
SELECT atGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Linestring(1 1,2 2)');
SELECT atGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1 1,2 2 2)');

SELECT asText(minusGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(minusGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(minusGeometry(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));

SELECT asText(minusGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02)', geometry 'Linestring(0 1,2 1)'));
SELECT asText(minusGeometry(tgeometry '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02)}', geometry 'Linestring(0 1,2 1)'));
SELECT asText(minusGeometry(tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02]','Point(2 2)'));
SELECT asText(minusGeometry(tgeometry '{[Point(1 1)@2001-01-01, Point(3 3)@2001-01-02],[Point(3 3)@2001-01-03]}','Point(2 2)'));
-- A shape keeps its part outside the geometry as long as it holds its value
SELECT asText(minusGeometry(tgeometry '[Linestring(0 0,10 0)@2001-01-01, Linestring(0 0,10 0)@2001-01-02]', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))'));
SELECT asText(minusGeometry(tgeometry '[Linestring(0 0,10 0)@2001-01-01, Linestring(3 0,10 0)@2001-01-02, Linestring(0 0,10 0)@2001-01-03, Linestring(0 5,10 5)@2001-01-04, Linestring(0 5,10 5)@2001-01-05)', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))'));
SELECT asText(minusGeometry(tgeometry '{[Linestring(0 0,10 0)@2001-01-01, Linestring(3 0,10 0)@2001-01-02],[Linestring(1 0,10 0)@2001-01-03, Linestring(1 0,10 0)@2001-01-04]}', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))'));
SELECT asText(minusGeometry(tgeometry '[Linestring(1 1,10 1)@2001-01-01, Linestring(1 1,4 1)@2001-01-02, Linestring(2 1,8 1)@2001-01-03]', 'Polygon((0 0,0 5,5 5,5 0,0 0))'));
-- Two shapes with the same part outside, or inside, the geometry leave one value
SELECT asText(minusGeometry(tgeometry '[Linestring(0 0,10 0)@2001-01-01, Linestring(0 0,8 0)@2001-01-02, Linestring(1 0,8 0)@2001-01-03]', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))'));
SELECT asText(atGeometry(tgeometry '[Linestring(0 0,10 0)@2001-01-01, Linestring(1 0,10 0)@2001-01-02, Linestring(1 0,8 0)@2001-01-03]', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))'));
SELECT asText(atStbox(tgeometry '[Linestring(0 0,10 0)@2001-01-01, Linestring(1 0,10 0)@2001-01-02, Linestring(1 0,8 0)@2001-01-03]', stbox 'STBOX X((2,-1),(20,1))'));
SELECT asText(minusStbox(tgeometry '[Linestring(0 0,10 0)@2001-01-01, Linestring(3 0,8 0)@2001-01-02, Linestring(1 0,8 0)@2001-01-03]', stbox 'STBOX X((2,-1),(20,1))'));
SELECT asText(minusGeometry(tgeometry '[Linestring(0 5,10 5)@2001-01-01, Linestring(0 6,8 6)@2001-01-02]', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))'));
-- A curved surface whose vertex lies a rounding away from an edge of the geometry
SELECT asText(minusGeometry(tgeometry 'CurvePolygon(CompoundCurve((2 4,3.6 0.8,4.4 0.8),CircularString(4.4 0.8,4.8 2.8,2 4)))@2001-01-01', geometry 'Triangle((0 0,4 0,2 4,0 0))'), 6);

/* Errors */
SELECT minusGeometry(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)');
SELECT minusGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Linestring(1 1,2 2)');
SELECT minusGeometry(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1 1,2 2 2)');

--------------------------------------------------------

-- Equivalences
WITH test(temp, geo) AS (
  SELECT tgeometry '[Point(1 1)@2001-01-01, Point(3 1)@2001-01-03,
    Point(3 1)@2001-01-05]', geometry 'Polygon((2 0,2 2,4 2,4 0,2 0))' )
SELECT temp = merge(atGeometry(temp, geo), minusGeometry(temp, geo))
FROM test;

--------------------------------------------------------

SELECT asText(atStbox(tgeometry 'Point(1 1)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));

SELECT asText(atStbox(tgeometry 'Point(1 1)@2001-01-01', 'STBOX X((1,1),(2,2))'));
SELECT asText(atStbox(tgeometry 'Point(1 1)@2001-01-01', 'STBOX T([2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeometry '(Point(2 2)@2001-01-02, Point(3 3)@2001-01-03]', 'STBOX T([2001-01-01,2001-01-02])'));

-- borderInc set to false
SELECT asText(atStbox(tgeometry '[Point(1 1)@2001-01-01, Point(1 0)@2001-01-02,
  Point(0 0)@2001-01-03, Point(0 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));
SELECT asText(atStbox(tgeometry '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-02,
  Point(2 2)@2001-01-03, Point(2 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));

SELECT asText(minusStbox(tgeometry 'Point(1 1)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
-- Values inside the box's period but outside its spatial extent belong to
-- the complement.
SELECT asText(minusStbox(tgeometry 'Point(5 5)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '{Point(1 1)@2001-01-01, Point(5 5)@2001-01-02}', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-03])'));
-- During the period of the box a shape keeps its part outside the box
SELECT asText(minusStbox(tgeometry 'Linestring(0 0,10 0)@2001-01-01', stbox 'STBOX XT(((2,-1),(20,1)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '{Linestring(0 0,10 0)@2001-01-01, Linestring(3 0,10 0)@2001-01-02, Linestring(3 0,10 0)@2001-01-03}', stbox 'STBOX XT(((2,-1),(20,1)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '[Linestring(0 0,10 0)@2001-01-01, Linestring(0 0,10 0)@2001-01-03]', stbox 'STBOX XT(((2,-1),(20,1)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '{[Linestring(0 0,10 0)@2001-01-01, Linestring(0 0,10 0)@2001-01-03],[Linestring(0 5,10 5)@2001-01-04, Linestring(0 5,10 5)@2001-01-05]}', stbox 'STBOX XT(((2,-1),(20,1)),[2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '[Linestring(3 0,10 0)@2001-01-01, Linestring(3 0,10 0)@2001-01-02]', stbox 'STBOX XT(((2,-1),(20,1)),[2001-01-01,2001-01-02])'));
-- A discrete value stays discrete when one of its instants is restricted
SELECT asText(minusStbox(tgeometry '{Linestring(0 0,10 0)@2001-01-01, Linestring(0 0,8 0)@2001-01-02, Linestring(1 0,30 0)@2001-01-03}', stbox 'STBOX XT(((2,-1),(20,1)),[2001-01-01,2001-01-01])'));
SELECT asText(atStbox(tgeometry '{Linestring(0 0,10 0)@2001-01-01}', stbox 'STBOX X((2,-1),(20,1))')), asText(minusStbox(tgeometry '{Linestring(0 0,10 0)@2001-01-01}', stbox 'STBOX X((2,-1),(20,1))'));
SELECT asText(atGeometry(tgeometry '{Linestring(0 0,10 0)@2001-01-01}', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))')), asText(minusGeometry(tgeometry '{Linestring(0 0,10 0)@2001-01-01}', geometry 'Polygon((2 -1,20 -1,20 1,2 1,2 -1))'));

-- borderInc set to false
SELECT asText(minusStbox(tgeometry '[Point(1 1)@2001-01-01, Point(1 0)@2001-01-02,
  Point(0 0)@2001-01-03, Point(0 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));
SELECT asText(minusStbox(tgeometry '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-02,
  Point(2 2)@2001-01-03, Point(2 1)@2001-01-04, Point(1 1)@2001-01-05]',
  stbox 'STBOX X((0,0),(2,2))', false));

-- Instantaneous sequence
SELECT asText(atStbox(tgeometry '{Point(1 1)@2001-01-01}', stbox 'STBOX X((1 1),(3 3))'));
SELECT asText(atStbox(tgeometry '[Point(1 1)@2001-01-01]', stbox 'STBOX X((1 1),(3 3))'));

-- Edge cases
SELECT astext(atStbox(tgeometry '[Point(1 1)@2001-01-01, Point(1 3)@2001-01-02, Point(1 1)@2001-01-03]', stbox 'STBOX X((0,0),(2 2))'));
SELECT astext(atStbox(tgeometry '[Point(1 1)@2001-01-01, Point(1 2)@2001-01-02, Point(1 1)@2001-01-03]', stbox 'STBOX X((0,0),(2 2))'));
SELECT astext(atStbox(tgeometry '[Point(1 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 1)@2001-01-03]', stbox 'STBOX X((0,0),(1 1))'));
SELECT astext(atStbox(tgeometry '[Point(0 2)@2001-01-01, Point(2 0)@2001-01-02]', stbox 'STBOX X((0,0),(1 1))'));
SELECT astext(atStbox(tgeometry '[Point(0 0)@2001-01-01, Point(2 2)@2001-01-02]', stbox 'STBOX X((0,0),(1 1))'));
SELECT astext(atStbox(tgeometry '[Point(-2 1)@2001-01-01, Point(2 1)@2001-01-02]', stbox 'STBOX X((0,0),(1 1))'));

-- Edge cases with lower_inc / upper_inc = false
SELECT astext(atStbox(tgeometry '(Point(2 1)@2001-01-01, Point(2 1)@2001-01-02)', stbox 'STBOX X((0,0),(2 2))'));
SELECT astext(atStbox(tgeometry '(Point(3 1)@2001-01-01, Point(3 1)@2001-01-02)', stbox 'STBOX X((0,0),(2 2))'));
SELECT astext(atStbox(tgeometry '(Point(1 1)@2001-01-01, Point(3 1)@2001-01-02, Point(3 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));
SELECT astext(atStbox(tgeometry '(Point(3 1)@2001-01-01, Point(2 1)@2001-01-02, Point(2 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));
SELECT astext(atStbox(tgeometry '(Point(1 1)@2001-01-01, Point(3 1)@2001-01-02, Point(3 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));
SELECT astext(atStbox(tgeometry '(Point(3 1)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-04)', stbox 'STBOX X((0,0),(2 2))'));

-- A box holding no coordinates restricts a body having Z in time alone
SELECT asText(atStbox(tgeometry 'Linestring(1 1 1,3 3 3)@2001-01-01', 'STBOX T([2001-01-01,2001-01-02])'));
SELECT asText(minusStbox(tgeometry '{Linestring(1 1 1,3 3 3)@2001-01-01, Linestring(1 1 1,3 3 3)@2001-01-03}', 'STBOX T([2001-01-01,2001-01-02])'));

/* Errors */
SELECT asText(atStbox(tgeometry 'SRID=4326;Point(1 1)@2001-01-01', 'GEODSTBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])'));
SELECT asText(atStbox(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));
-- The body of a temporal geometry is clipped in 2D
SELECT asText(atStbox(tgeometry 'Linestring(1 1 1,3 3 3)@2001-01-01', 'STBOX X((1,1),(2,2))'));
SELECT asText(atStbox(tgeometry 'Linestring(1 1 1,3 3 3)@2001-01-01', 'STBOX Z((1,1,1),(2,2,2))'));
SELECT asText(minusStbox(tgeometry 'Linestring(1 1 1,3 3 3)@2001-01-01', 'STBOX X((1,1),(2,2))'));
SELECT asText(minusStbox(tgeometry 'Linestring(1 1 1,3 3 3)@2001-01-01', 'STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])'));

-------------------------------------------------------------------------------

-- Equivalences
WITH temp(trip, box) AS (
  SELECT tgeometry '[Point(1 1)@2001-01-01, Point(3 1)@2001-01-03,
    Point(3 1)@2001-01-05]', stbox 'STBox X((2 0),(4 2))' )
SELECT trip = merge(atStbox(trip, box), minusStbox(trip,box))
FROM temp;

--------------------------------------------------------


-- The weights of a meridian and a parallel segment differ between the spheroid and the sphere
SELECT asText(centroid(tgeography '{Linestring(0 0,0 1,1 1)@2001-01-01}'), 6);
SELECT asText(centroid(tgeography '{Linestring(0 0,0 1,1 1)@2001-01-01}', false), 6);

-------------------------------------------------------------------------------
-- force2D and force3D
-------------------------------------------------------------------------------

SELECT asEWKT(force2D(tgeometry 'Linestring Z(0 0 1,1 1 2)@2001-01-01'));
SELECT asEWKT(force3D(tgeometry 'Linestring(0 0,1 1)@2001-01-01'));
SELECT asEWKT(force3D(tgeometry 'Linestring(0 0,1 1)@2001-01-01', 50));
SELECT asEWKT(force2D(tgeography 'Linestring Z(0 0 1,1 1 2)@2001-01-01'));
SELECT asEWKT(force3D(tgeography 'Linestring(0 0,1 1)@2001-01-01', 50));

-------------------------------------------------------------------------------
-- Conversion into the shape at each instant, with the time in M
-------------------------------------------------------------------------------

SELECT ST_AsText(tgeometry 'Polygon((0 0,1 0,1 1,0 0))@2001-01-01'::geometry);
SELECT ST_AsText(tgeometry '{Polygon((0 0,1 0,1 1,0 0))@2001-01-01, Polygon((5 0,6 0,6 1,5 0))@2001-01-02}'::geometry);
SELECT ST_AsText(tgeometry '[Polygon((0 0,1 0,1 1,0 0))@2001-01-01, Polygon((5 0,6 0,6 1,5 0))@2001-01-02]'::geometry);
SELECT ST_AsText(tgeometry '{[Polygon((0 0,1 0,1 1,0 0))@2001-01-01, Polygon((5 0,6 0,6 1,5 0))@2001-01-02], [Linestring(0 0,1 1)@2001-01-03]}'::geometry);
-- A shape that stays has one part per instant
SELECT ST_AsText(tgeometry '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03], [Point(1 1)@2001-01-05]}'::geometry);
SELECT ST_AsText(tgeometry '{Linestring Z(0 0 1,1 1 2)@2001-01-01, Linestring Z(2 2 3,3 3 4)@2001-01-02}'::geometry);
SELECT ST_AsText(tgeometry '{Geometrycollection(Point(1 1),Linestring(0 0,1 1))@2001-01-01, Multipoint(1 1,2 2)@2001-01-02}'::geometry);
SELECT ST_AsText(tgeometry '{Curvepolygon(Circularstring(0 0,2 0,0 0))@2001-01-01, Curvepolygon(Circularstring(3 0,5 0,3 0))@2001-01-02}'::geometry);
SELECT ST_AsEWKT(geometry(tgeometry 'SRID=3812;{Polygon((0 0,1 0,1 1,0 0))@2001-01-01, Polygon((5 0,6 0,6 1,5 0))@2001-01-02}'));
SELECT ST_AsEWKT(tgeography '{Polygon((0 0,1 0,1 1,0 0))@2001-01-01, Polygon((5 0,6 0,6 1,5 0))@2001-01-02}'::geography);
SELECT ST_AsEWKT(geography(tgeography 'Linestring Z(0 0 1,1 1 2)@2001-01-01'));
-- Microseconds are kept as for a temporal point
SELECT ST_M(ST_StartPoint(tgeometry 'Linestring(0 0,1 1)@2001-01-01 00:00:00.123456'::geometry)) = ST_M(tgeompoint 'Point(0 0)@2001-01-01 00:00:00.123456'::geometry);

-------------------------------------------------------------------------------
