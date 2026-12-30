-------------------------------------------------------------------------------
-- Input
-------------------------------------------------------------------------------

-- Maximum decimal digits

SELECT asText(tgeometry 'Point(1.123456789 1.123456789 1.123456789)@2001-01-01', 6);
SELECT asText(tgeometry '{Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03}', 6);
SELECT asText(tgeometry '[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03]', 6);
SELECT asText(tgeometry '{[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03],[Point(3.123456789 3.123456789 3.123456789)@2001-01-04, Point(3.123456789 3.123456789 3.123456789)@2001-01-05]}', 6);
SELECT asText(tgeometry 'Interp=Step;[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03]', 6);
SELECT asText(tgeometry 'Interp=Step;{[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03],[Point(3.123456789 3.123456789 3.123456789)@2001-01-04, Point(3.123456789 3.123456789 3.123456789)@2001-01-05]}', 6);

SELECT asEWKT(tgeography 'Point(1.123456789 1.123456789 1.123456789)@2001-01-01', 6);
SELECT asEWKT(tgeography '{Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03}', 6);
SELECT asEWKT(tgeography '[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03]', 6);
SELECT asEWKT(tgeography '{[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03],[Point(3.123456789 3.123456789 3.123456789)@2001-01-04, Point(3.123456789 3.123456789 3.123456789)@2001-01-05]}', 6);
SELECT asEWKT(tgeography 'Interp=Step;[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03]', 6);
SELECT asEWKT(tgeography 'Interp=Step;{[Point(1.123456789 1.123456789 1.123456789)@2001-01-01, Point(2.123456789 2.123456789 2.123456789)@2001-01-02, Point(1.123456789 1.123456789 1.123456789)@2001-01-03],[Point(3.123456789 3.123456789 3.123456789)@2001-01-04, Point(3.123456789 3.123456789 3.123456789)@2001-01-05]}', 6);

-------------------------------------------------------------------------------

SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry 'Point(1 2)@2001-01-01')));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry '{Point(1 2)@2001-01-01, Point(3 4)@2001-01-02}')));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry '[Point(1 2)@2001-01-01, Point(3 4)@2001-01-02]')));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry '[Point(1 2)@2001-01-01, Point(1 2)@2001-01-02)')));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry '(Point(1 2)@2001-01-01, Point(3 4)@2001-01-02]')));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry '(Point(1 2)@2001-01-01, Point(1 2)@2001-01-02)')));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry '{[Point(1 2)@2001-01-01, Point(3 4)@2001-01-02],[Point(1 2)@2001-01-03, Point(3 4)@2001-01-04]}')));

-- Additional attributes
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry 'SRID=4326;Point(1 2 3)@2001-01-01',1,0,2)));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry 'SRID=4326;{Point(1 2 3)@2001-01-01, Point(4 5 6)@2001-01-02}',1,0,2)));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry 'SRID=4326;[Point(1 2 3)@2001-01-01, Point(4 5 6)@2001-01-02]',1,0,2)));
SELECT asEWKT(tgeometryFromMFJSON(asMFJSON(tgeometry 'SRID=4326;{[Point(1 2 3)@2001-01-01, Point(4 5 6)@2001-01-02],[Point(1 2 3)@2001-01-03, Point(4 5 6)@2001-01-04]}',1,0,2)));
/* Errors */
SELECT tgeometryFromMFJSON('ABC');
SELECT tgeometryFromMFJSON('{"types":"MovingGeometry","coordinates":[1,1],"datetimes":"2001-01-01T00:00:00+01","interpolation":"Discrete"}');
SELECT tgeometryFromMFJSON('{"type":"XXX","coordinates":[1],"datetimes":"2001-01-01T00:00:00+01","interpolation":"Discrete"}');
SELECT tgeometryFromMFJSON('{"type":"MovingFloat","values":[1],"datetimes":["2001-01-01T00:00:00+01"],"interpolation":"None"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","coordinates":[1,1],"datetimes":"2001-01-01T00:00:00+01","interp":"Discrete"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","coordinates":[1,1],"datetimes":"2001-01-01T00:00:00+01","interpolation":"XXX"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","valuesxxx":[[1,1]],"datetimes":"2001-01-01T00:00:00+01","interpolation":"None"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","values":[[1,1]],"datetimess":"2001-01-01T00:00:00+01","interpolation":"None"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","values":[{"type":"XXX","coordinates":[1,1]}],"datetimes":"2001-01-01T00:00:00+01","interpolation":"None"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","values":[{"type":"Point","coordinates":[[1,1]]}],"datetimes":"2001-01-01T00:00:00+01","interpolation":"None"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","values":[{"type":"Point","coordinates":[1,1]}],"datetimes":"2001-01-01T00:00:00+01","interpolation":"None"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","values":[{"type":"Point","coordinates":[1,1]}],"datetimes":["XXXX"],"interpolation":"None"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","values":[{"type":"Point","coordinates":[1,1]}],"datetimes":["2001-01-01T00:00:00+01"],"interpolation":"Linear"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","values":[{"type":"Point","coordinates":[1,1]},{"type":"Point","coordinates":[2,2]}],"datetimes":["2001-01-01T00:00:00+01","2001-01-02T00:00:00+01"],"lower_inc":true,"upper_inc":true,"interpolation":"Linear"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","sequences":[{"values":[{"type":"Point","coordinates":[1,1]},{"type":"Point","coordinates":[2,2]}],"datetimes":["2001-01-01T00:00:00+01","2001-01-02T00:00:00+01"],"lower_inc":true,"upper_inc":true}],"interpolation":"Linear"}');
SELECT tgeometryFromMFJSON(
'{"type":"MovingGeometry","sequences":[{"values":{"type":"Point","coordinates":[1,1]},"datetimes":["2001-01-01T00:00:00+01"],"lower_inc":true,"upper_inc":true}],"interpolation":"Step"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","sequences":[],"interpolation":"Step"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","sequences":[{"values":[{"type":"XXX","coordinates":[[1,1]]}],"datetimes":["2001-01-01T00:00:00+01"],"lower_inc":true,"upper_inc":true}],"interpolation":"Step"}');
SELECT tgeometryFromMFJSON('{"type":"MovingGeometry","sequences":[{"values":[{"type":"Point","coordinates":[[1,1]]}],"datetimes":["2001-01-01T00:00:00+01"],"lower_inc":true,"upper_inc":true}],"interpolation":"Step"}');
SELECT tgeometryFromMFJSON(
'{"type":"MovingGeometry","sequences":[{"values":[{"type":"Point","coordinates":[1,1]}],"datetimes":["2001-01-01T00:00:00+01"],"lower_inc":false,"upper_inc":true}],"interpolation":"Step"}');
SELECT tgeometryFromMFJSON(
'{"type":"MovingGeometry","sequences":[{"values":[{"type":"Point","coordinates":[1,1]},{"type":"Point","coordinates":[1,1]}],"datetimes":["2001-01-01T00:00:00+01"],"lower_inc":true,"upper_inc":true}],"interpolation":"Step"}');

-----------------------------------------------------------------------

SELECT asEWKT(tgeographyFromMFJSON(asMFJSON(tgeography 'Point(1 2)@2001-01-01')));
SELECT asEWKT(tgeographyFromMFJSON(asMFJSON(tgeography '{Point(1 2)@2001-01-01, Point(3 4)@2001-01-02}')));
SELECT asEWKT(tgeographyFromMFJSON(asMFJSON(tgeography '[Point(1 2)@2001-01-01, Point(3 4)@2001-01-02]')));
SELECT asEWKT(tgeographyFromMFJSON(asMFJSON(tgeography '{[Point(1 2)@2001-01-01, Point(3 4)@2001-01-02],[Point(1 2)@2001-01-03, Point(3 4)@2001-01-04]}')));
/* Errors */
SELECT tgeographyFromMFJSON('{"type":"MovingGeometry","crs":{"type":"Name","properties":{"name":"EPSG:4326"}},"values":[{"type":"Point","coordinates":[1,1]},{"type":"Point","coordinates":[2,2]}],"datetimes":["2001-01-01T00:00:00+01","2001-01-02T00:00:00+01"],"lower_inc":true,"upper_inc":true,"interpolation":"Linear"}');

-----------------------------------------------------------------------

SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'Point(1 2)@2001-01-01')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry '{Point(1 2)@2001-01-01, Point(3 4)@2001-01-02}')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry '[Point(1 2)@2001-01-01, Point(3 4)@2001-01-02]')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry '[Point(1 2)@2001-01-01, Point(1 2)@2001-01-02)')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry '(Point(1 2)@2001-01-01, Point(3 4)@2001-01-02]')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry '(Point(1 2)@2001-01-01, Point(1 2)@2001-01-02)')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry '{[Point(1 2)@2001-01-01, Point(3 4)@2001-01-02],[Point(1 2)@2001-01-03, Point(3 4)@2001-01-04]}')));

SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=4326;Point(1 2 3)@2001-01-01')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=4326;{Point(1 2 3)@2001-01-01, Point(4 5 6)@2001-01-02}')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=4326;[Point(1 2 3)@2001-01-01, Point(4 5 6)@2001-01-02]')));
SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=4326;{[Point(1 2 3)@2001-01-01, Point(4 5 6)@2001-01-02],[Point(1 2 3)@2001-01-03, Point(4 5 6)@2001-01-04]}')));

select asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', 'XDR')));
select asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=5676;Point(1 1 1)@2001-01-01', 'XDR')));
/* Errors */
select asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', 'ABC')));
-- The hexadecimal WKB of a sequence of a temporal geometry and of a temporal
-- geography whose interpolation flag states linear interpolation
SELECT tgeometryFromHexEWKB('013C000E02000000030101000000000000000000F03F000000000000F03F009C57D3C11C000001010000000000000000000040000000000000004000FC2EF1D51C0000');
SELECT tgeographyFromHexEWKB('013D002E02000000030101000000000000000000F03F000000000000F03F009C57D3C11C000001010000000000000000000040000000000000004000FC2EF1D51C0000');

-------------------------------------------------------------------------------
-- Output
-------------------------------------------------------------------------------

SELECT asText(tgeometry 'Point(1 1)@2001-01-01');
SELECT asText(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT asText(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT asText(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT asText(tgeography 'Point(1.5 1.5)@2001-01-01');
SELECT asText(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT asText(tgeography '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT asText(tgeography '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT asText(tgeometry 'Point(1 1 1)@2001-01-01');
SELECT asText(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT asText(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT asText(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT asText(tgeography 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT asText(tgeography '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT asText(tgeography '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT asText(tgeography '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

SELECT asText('{}'::tgeometry[]);
SELECT asText(ARRAY[tgeometry 'Point(1 1)@2001-01-01']);
SELECT asText(ARRAY[geometry 'Point(1 1)', 'Point(2 2)']);

SELECT asEWKT(tgeometry 'Point(1 1)@2001-01-01');
SELECT asEWKT(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT asEWKT(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT asEWKT(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT asEWKT(tgeography 'Point(1.5 1.5)@2001-01-01');
SELECT asEWKT(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT asEWKT(tgeography '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT asEWKT(tgeography '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT asEWKT(tgeometry 'Point(1 1 1)@2001-01-01');
SELECT asEWKT(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT asEWKT(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT asEWKT(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT asEWKT(tgeography 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT asEWKT(tgeography '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT asEWKT(tgeography '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT asEWKT(tgeography '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

SELECT asEWKT('{}'::tgeometry[]);
SELECT asEWKT(ARRAY[tgeometry 'Point(1 1)@2001-01-01']);
SELECT asEWKT(ARRAY[geometry 'Point(1 1)', 'Point(2 2)']);

SELECT asMFJSON(tgeometry 'Point(1 1)@2001-01-01');
SELECT asMFJSON(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT asMFJSON(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT asMFJSON(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT asMFJSON(tgeography 'Point(1.5 1.5)@2001-01-01');
SELECT asMFJSON(tgeography '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT asMFJSON(tgeography '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT asMFJSON(tgeography '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT asMFJSON(tgeometry 'Point(1 1 1)@2001-01-01');
SELECT asMFJSON(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}');
SELECT asMFJSON(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]');
SELECT asMFJSON(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}');
SELECT asMFJSON(tgeography 'Point(1.5 1.5 1.5)@2001-01-01');
SELECT asMFJSON(tgeography '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}');
SELECT asMFJSON(tgeography '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]');
SELECT asMFJSON(tgeography '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}');

SELECT asMFJSON(tgeometry 'Point(1 1)@2001-01-01', 0, 0, 20);
SELECT asMFJSON(tgeometry 'Point(1 1)@2001-01-01', 0, 0, -1);
SELECT asMFJSON(tgeometry 'SRID=4326;Point(50.813810 4.384260)@2019-01-01 18:00:00.15+02', 3, 0, 2);
SELECT asMFJSON(tgeometry 'SRID=4326;Point(50.813810 4.384260)@2019-01-01 18:00:00.15+02', 4, 0, 2);
SELECT asMFJSON(tgeometry '[Point(1 2 3)@2019-01-01, Point(4 5 6)@2019-01-02]', 1, 0, 2);

-- Additional pretty-print attribute
-- Notice that the Linux and Mac versions of json_c produce slightly different versions of the pretty-print JSON
SELECT asText(tgeometryFromMFJSON(asMFJSON(tgeometry 'POINT(1 1)@2001-01-01', 1, 3, 15)));
SELECT asText(tgeometryFromMFJSON(asMFJSON(tgeometry '{POINT(1 1)@2001-01-01, POINT(2 2)@2001-01-02}', 1, 3, 15)));
SELECT asText(tgeometryFromMFJSON(asMFJSON(tgeometry '[POINT(1 1)@2001-01-01, POINT(2 2)@2001-01-02]', 1, 3, 15)));
SELECT asText(tgeometryFromMFJSON(asMFJSON(tgeometry '{[POINT(1 1)@2001-01-01, POINT(2 2)@2001-01-02], [POINT(3 3)@2001-01-03, POINT(3 3)@2001-01-04]}', 1, 3, 15)));

/* Errors */
SELECT asMFJSON(tgeometry 'SRID=123456;Point(50.813810 4.384260)@2019-01-01 18:00:00.15+02', 4, 2);

-------------------------------------------------------------------------------

SELECT asBinary(tgeometry 'Point(1 1)@2001-01-01');
SELECT asBinary(tgeometry 'Point(1 1)@2001-01-01', 'NDR');
SELECT asBinary(tgeometry 'Point(1 1)@2001-01-01', 'XDR');
-- 3D round trip: Z must survive the plain (non-extended) WKB encoding
SELECT asText(tgeometryFromBinary(asBinary(tgeometry 'Point(1 2 3)@2001-01-01')));
SELECT asHexEWKB(tgeometry '[Point(1 1)@2001-01-01]');
SELECT asHexEWKB(tgeometry '[Point(1 1)@2001-01-01]', 'NDR');
SELECT asHexEWKB(tgeometry '[Point(1 1)@2001-01-01]', 'XDR');

SELECT asEWKT(tgeometryFromEWKB(asEWKB(tgeometry 'SRID=4326;Point(1 1)@2001-01-01')));
SELECT asHexEWKB(tgeometry 'SRID=4326;Point(1 1)@2001-01-01');
select asHexEWKB(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', 'NDR');
select asHexEWKB(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', 'XDR');
/* Errors */
select asEWKB(tgeometry 'SRID=5676;Point(1 1)@2001-01-01', 'ABCD');

-------------------------------------------------------------------------------

SELECT astext('{}'::geometry[]);

----------------------------------------------------------------------

-------------------------------------------------------------------------------
-- A solid is written and read as such, SOLID in the text and type 25 in the
-- binary, the one shell that bounds it inside, whereas a closed polyhedral
-- surface is its faces: the point inside is within a unit of the solid of a
-- 3D box and of what its text and its binary read back, and not of the surface

SELECT asText(stbox 'STBOX Z((1,1,1),(5,5,5))'::geometry);
SELECT asEWKT(stbox 'SRID=5676;STBOX Z((1,1,1),(5,5,5))'::geometry);
SELECT asText(geometryFromText('Solid Z((((0 0 0,0 1.123456789 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1.123456789 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1.123456789 0,0 0 1,1 0 0))))'), 3);
WITH g(kind, geom) AS (VALUES
  (1, stbox 'SRID=5676;STBOX Z((1,1,1),(5,5,5))'::geometry),
  (2, geometry 'SRID=5676;PolyhedralSurface Z(((1 1 1,1 5 1,5 5 1,5 1 1,1 1 1)),((1 1 5,5 1 5,5 5 5,1 5 5,1 1 5)),((1 1 1,1 1 5,1 5 5,1 5 1,1 1 1)),((5 1 1,5 5 1,5 5 5,5 1 5,5 1 1)),((1 1 1,5 1 1,5 1 5,1 1 5,1 1 1)),((1 5 1,1 5 5,5 5 5,5 5 1,1 5 1)))'))
SELECT kind, eDwithin(tgeompoint 'SRID=5676;Point(3 3 3)@2001-01-01', geom, 1) AS value,
  eDwithin(tgeompoint 'SRID=5676;Point(3 3 3)@2001-01-01', geometryFromEWKT(asEWKT(geom)), 1) AS text,
  eDwithin(tgeompoint 'SRID=5676;Point(3 3 3)@2001-01-01', geometryFromEWKB(asEWKB(geom)), 1) AS binary,
  eDwithin(tgeompoint 'SRID=5676;Point(3 3 3)@2001-01-01', geometryFromEWKB(asEWKB(geom, 'XDR')), 1) AS xdr,
  eDwithin(tgeompoint 'SRID=5676;Point(3 3 3)@2001-01-01', geometryFromHexEWKB(asHexEWKB(geom)), 1) AS hex
FROM g ORDER BY kind;
-- The binary states the number of shells and each shell as a surface of its own
SELECT asHexEWKB(geometryFromEWKT('SRID=5676;Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))'), 'NDR');
SELECT asHexEWKB(geometryFromEWKT('SRID=5676;Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))'), 'XDR');
-- The SRID of a solid is its own, whatever its shell states
SELECT asEWKT(geometryFromHexEWKB('01190000A02C16000001000000010F0000A0E610000000000000'));
-- A shell of triangles is a TIN and keeps its name, and a solid may be empty
SELECT asText(geometryFromText('Solid Z(Tin Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))'));
SELECT asEWKT(geometryFromEWKB(asEWKB(geometryFromEWKT('SRID=5676;Solid Z(Tin Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))'))));
SELECT asText(geometryFromText('Solid Z empty')), asText(geometryFromEWKB(asEWKB(geometryFromText('Solid Z empty'))));
-- The holes of the faces bound the solid as their outer rings do
WITH g(geom) AS (VALUES (geometryFromText('Solid Z((((0 0 0,0 9 0,9 9 0,9 0 0,0 0 0),(6 3 0,6 6 0,3 6 0,3 3 0,6 3 0)),((9 0 9,9 9 9,0 9 9,0 0 9,9 0 9),(3 3 9,3 6 9,6 6 9,6 3 9,3 3 9)),((0 0 0,9 0 0,9 0 9,0 0 9,0 0 0)),((9 0 0,9 9 0,9 9 9,9 0 9,9 0 0)),((9 9 0,0 9 0,0 9 9,9 9 9,9 9 0)),((0 9 0,0 0 0,0 0 9,0 9 9,0 9 0)),((3 3 9,6 3 9,6 3 0,3 3 0,3 3 9)),((6 3 9,6 6 9,6 6 0,6 3 0,6 3 9)),((6 6 9,3 6 9,3 6 0,6 6 0,6 6 9)),((3 6 9,3 3 9,3 3 0,3 6 0,3 6 9))))')))
SELECT asText(geom) = upper(replace('Solid Z((((0 0 0,0 9 0,9 9 0,9 0 0,0 0 0),(6 3 0,6 6 0,3 6 0,3 3 0,6 3 0)),((9 0 9,9 9 9,0 9 9,0 0 9,9 0 9),(3 3 9,3 6 9,6 6 9,6 3 9,3 3 9)),((0 0 0,9 0 0,9 0 9,0 0 9,0 0 0)),((9 0 0,9 9 0,9 9 9,9 0 9,9 0 0)),((9 9 0,0 9 0,0 9 9,9 9 9,9 9 0)),((0 9 0,0 0 0,0 0 9,0 9 9,0 9 0)),((3 3 9,6 3 9,6 3 0,3 3 0,3 3 9)),((6 3 9,6 6 9,6 6 0,6 3 0,6 3 9)),((6 6 9,3 6 9,3 6 0,6 6 0,6 6 9)),((3 6 9,3 3 9,3 3 0,3 6 0,3 6 9))))', 'Solid Z(', 'Solid Z (')) AS astext,
  geometryFromEWKB(asEWKB(geom)) = geom AS binary,
  eDwithin(tgeompoint 'Point(1.5 1.5 4.5)@2001-01-01', geom, 0.5) AS inside,
  eDwithin(tgeompoint 'Point(4.5 4.5 4.5)@2001-01-01', geom, 0.5) AS tunnel FROM g;
-- What lies inside a solid meets it, whichever surface bounds it
WITH g(kind, geom) AS (VALUES
  (1, geometryFromText('Solid Z((((0 0 0,0 9 0,9 0 0,0 0 0)),((0 0 0,0 0 9,0 9 0,0 0 0)),((0 0 0,9 0 0,0 0 9,0 0 0)),((9 0 0,0 9 0,0 0 9,9 0 0))))')),
  (2, geometryFromText('Solid Z(Tin Z(((0 0 0,0 9 0,9 0 0,0 0 0)),((0 0 0,0 0 9,0 9 0,0 0 0)),((0 0 0,9 0 0,0 0 9,0 0 0)),((9 0 0,0 9 0,0 0 9,9 0 0))))')),
  (3, geometryFromText('Tin Z(((0 0 0,0 9 0,9 0 0,0 0 0)),((0 0 0,0 0 9,0 9 0,0 0 0)),((0 0 0,9 0 0,0 0 9,0 0 0)),((9 0 0,0 9 0,0 0 9,9 0 0)))')))
SELECT kind, eDwithin(tgeompoint 'Point(1.8 1.8 1.8)@2001-01-01', geom, 0.5) FROM g ORDER BY kind;
-- The values of a temporal geometry
SELECT asEWKT(tgeometry 'SRID=5676;[Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))@2001-01-01, Point(1 1 1)@2001-01-02]');
WITH t(temp) AS (SELECT tgeometry 'SRID=5676;[Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))@2001-01-01, Point(1 1 1)@2001-01-02]')
SELECT tgeometryFromEWKT(asEWKT(temp)) = temp AS text, tgeometryFromEWKB(asEWKB(temp)) = temp AS binary,
  tgeometryFromHexEWKB(asHexEWKB(temp)) = temp AS hex, asEWKT(tgeometryFromEWKB(asEWKB(temp))) = asEWKT(temp) AS written
FROM t;
/* Errors */
-- A second shell bounds a cavity, which the shell of a solid does not hold
SELECT geometryFromText('Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))),(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))');
SELECT geometryFromHexEWKB('0119000080020000000000000000');
-- The members of a collection
SELECT geometryFromText('GeometryCollection Z(Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)))))');
SELECT geometryFromText('GeometryCollection Z(Point Z(1 1 1),Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0)))))');
SELECT geometryFromHexEWKB('010700008001000000011900008000000000');
-- What bounds a solid is a polyhedral surface or a TIN of the same dimensions
SELECT geometryFromText('Solid Z(((0 0 0,0 1 0,1 0 0,0 0 0)))');
SELECT geometryFromHexEWKB('0119000080010000000101000080000000000000F03F00000000000000400000000000000840');
SELECT geometryFromHexEWKB('011900008001000000010F00000000000000');
SELECT geometryFromText('Solid M(Tin Z(((0 0 0,0 1 0,1 0 0,0 0 0)),((0 0 0,0 0 1,0 1 0,0 0 0)),((0 0 0,1 0 0,0 0 1,0 0 0)),((1 0 0,0 1 0,0 0 1,1 0 0))))');
-- An open shell does not tell what it bounds
SELECT geometryFromText('Solid Z((((0 0 0,0 9 0,9 9 0,9 0 0,0 0 0),(6 3 0,6 6 0,3 6 0,3 3 0,6 3 0)),((9 0 9,9 9 9,0 9 9,0 0 9,9 0 9),(3 3 9,3 6 9,6 6 9,6 3 9,3 3 9)),((0 0 0,9 0 0,9 0 9,0 0 9,0 0 0)),((9 0 0,9 9 0,9 9 9,9 0 9,9 0 0)),((9 9 0,0 9 0,0 9 9,9 9 9,9 9 0)),((0 9 0,0 0 0,0 0 9,0 9 9,0 9 0)),((3 3 9,6 3 9,6 3 0,3 3 0,3 3 9)),((6 3 9,6 6 9,6 6 0,6 3 0,6 3 9)),((6 6 9,3 6 9,3 6 0,6 6 0,6 6 9))))');
SELECT geometryFromText('Solid Z((((0 0 0,0 1 0,1 0 0,0 0 0))))');
SELECT geometryFromHexEWKB('011900008001000000' || substr(asHexEWKB(geometryFromText('PolyhedralSurface Z(((0 0 0,0 1 0,1 0 0,0 0 0)))'), 'NDR'), 1));
