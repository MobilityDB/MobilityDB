SELECT ST_AsText(tgeompoint 'Point(1 1)@2001-01-01'::geometry);
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::geometry);
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::geometry)) AS t(dp);
SELECT ST_AsText(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'::geometry);
SELECT ST_AsText(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'::geometry);
SELECT ST_AsText(tgeogpoint 'Point(1.5 1.5)@2001-01-01'::geography);
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'::geography);
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints((tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'::geography)::geometry)) AS t(dp);
SELECT ST_AsText(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'::geography);
SELECT ST_AsText(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'::geography);

SELECT ST_AsText(tgeompoint 'Point(1 1 1)@2001-01-01'::geometry);
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'::geometry);
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'::geometry)) AS t(dp);
SELECT ST_AsText(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'::geometry);
SELECT ST_AsText(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'::geometry);
SELECT ST_AsText(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01'::geography);
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}'::geography);
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints((tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}'::geography)::geometry)) AS t(dp);
SELECT ST_AsText(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'::geography);
SELECT ST_AsText(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'::geography);

-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]'::geometry);
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(tgeompoint 'Interp=Step;[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]'::geometry)) AS t(dp);

-------------------------------------------------------------------------------

SELECT ST_AsText(geometry(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', true));
SELECT ST_AsText(geometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', true));
SELECT ST_AsText(geography(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', true));
SELECT ST_AsText(geography(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', true));

SELECT ST_AsText(geometry(tgeompoint '{[Point(1 1)@2001-01-01]}', true));
select ST_AsText(geometry(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(3 3)@2001-01-03]}', true));

SELECT ST_AsText(geometry(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', true));
SELECT ST_AsText(geometry(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', true));
SELECT ST_AsText(geography(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', true));
SELECT ST_AsText(geography(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', true));

-------------------------------------------------------------------------------

SELECT asText((tgeompoint 'Point(1 1)@2001-01-01'::geometry)::tgeompoint);
SELECT asText((tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::geometry)::tgeompoint);
SELECT asText((tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'::geometry)::tgeompoint);
SELECT asText((tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'::geometry)::tgeompoint);
SELECT asText((tgeogpoint 'Point(1.5 1.5)@2001-01-01'::geography)::tgeogpoint);
SELECT asText((tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'::geography)::tgeogpoint);
SELECT asText((tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'::geography)::tgeogpoint);
SELECT asText((tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'::geography)::tgeogpoint);

SELECT asText((tgeompoint 'Point(1 1 1)@2001-01-01'::geometry)::tgeompoint);
SELECT asText((tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'::geometry)::tgeompoint);
SELECT asText((tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'::geometry)::tgeompoint);
SELECT asText((tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'::geometry)::tgeompoint);
SELECT asText((tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01'::geography)::tgeogpoint);
SELECT asText((tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}'::geography)::tgeogpoint);
SELECT asText((tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]'::geography)::tgeogpoint);
SELECT asText((tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}'::geography)::tgeogpoint);

-------------------------------------------------------------------------------

/* Errors */
SELECT geometry 'POINT empty'::tgeompoint;
SELECT geometry 'POINT(1 1)'::tgeompoint;
SELECT geometry 'POLYGON M((1 1 978303600,1 2 978303600,2 2 978303600,2 1 978303600,1 1 978303600))'::tgeompoint;
SELECT geometry 'MULTIPOINT M (1 1 978390000,1 1 978303600)'::tgeompoint;
SELECT geometry 'LINESTRING M (1 1 978390000,1 1 978303600)'::tgeompoint;
SELECT geometry 'GEOMETRYCOLLECTION M (LINESTRING M (1 1 978303600,2 2 978390000), POLYGON M((1 1 978303600,1 2 978303600,2 2 978303600,2 1 978303600,1 1 978303600)))'::tgeompoint;

-------------------------------------------------------------------------------

SELECT ST_AsText(geoMeasure(tgeompoint 'Point(1 1)@2001-01-01', '5@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(geoMeasure(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '{5@2001-01-01, 7@2001-01-02, 5@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(geoMeasure(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '{5@2001-01-01, 7@2001-01-02, 5@2001-01-03}'))) AS t(dp);
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[5@2001-01-01, 7@2001-01-02, 5@2001-01-03]'));
SELECT ST_AsText(geoMeasure(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', '{[5@2001-01-01, 7@2001-01-02, 5@2001-01-03],[5@2001-01-04, 5@2001-01-05]}'));
SELECT ST_AsText(geoMeasure(tgeogpoint 'Point(1.5 1.5)@2001-01-01', '5.5@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(geoMeasure(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', '{5.5@2001-01-01, 7.5@2001-01-02, 5@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(geoMeasure(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', '{5.5@2001-01-01, 7.5@2001-01-02, 5@2001-01-03}')::geometry)) AS t(dp);
SELECT ST_AsText(geoMeasure(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', '[5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03]'));
SELECT ST_AsText(geoMeasure(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', '[5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03]', true));
SELECT ST_AsText(geoMeasure(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', '{[5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03],[5.5@2001-01-04, 5.5@2001-01-05]}'));
SELECT ST_AsText(geoMeasure(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', '{[5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03],[5.5@2001-01-04, 5.5@2001-01-05]}', true));

SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', tfloat '[1@2001-01-01, 1@2001-01-02, 2@2001-01-03]'));
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]', tfloat '[1@2001-01-01, 1@2001-01-02]'));
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01]', tfloat '[1@2001-01-01]'));

SELECT ST_AsText(geoMeasure(tgeompoint 'Point(1 1 1)@2001-01-01', '5@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(geoMeasure(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', '{5@2001-01-01, 7@2001-01-02, 5@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(geoMeasure(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', '{5@2001-01-01, 7@2001-01-02, 5@2001-01-03}'))) AS t(dp);
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', '[5@2001-01-01, 7@2001-01-02, 5@2001-01-03]'));
SELECT ST_AsText(geoMeasure(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', '{[5@2001-01-01, 7@2001-01-02, 5@2001-01-03],[5@2001-01-04, 5@2001-01-05]}'));
SELECT ST_AsText(geoMeasure(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', '5.5@2001-01-01'));
-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(geoMeasure(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', '{5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03}'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(geoMeasure(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', '{5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03}')::geometry)) AS t(dp);
SELECT ST_AsText(geoMeasure(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', '[5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03]'));
SELECT ST_AsText(geoMeasure(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', '{[5.5@2001-01-01, 7.5@2001-01-02, 5.5@2001-01-03],[5.5@2001-01-04, 5.5@2001-01-05]}'));

-- PostGIS 3.3 changed the output of MULTIPOINT
-- SELECT ST_AsText(geoMeasure(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[5@2001-01-01, 7@2001-01-02, 5@2001-01-03]'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(geoMeasure(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[5@2001-01-01, 7@2001-01-02, 5@2001-01-03]'))) AS t(dp);
-- SELECT ST_AsText(geoMeasure(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', '[5@2001-01-01, 7@2001-01-02]'));
SELECT array_agg(ST_AsText((dp).geom)) FROM (SELECT ST_DumpPoints(geoMeasure(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', '[5@2001-01-01, 7@2001-01-02]'))) AS t(dp);
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01]', '[5@2001-01-01]', true));
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[5@2001-01-01, 7@2001-01-02, 5@2001-01-03]', true));
SELECT ST_AsText(geoMeasure(tgeompoint '{[Point(1 1)@2001-01-01]}', '{[5@2001-01-01]}', true));
SELECT ST_AsText(geoMeasure(tgeompoint '{[Point(1 1)@2001-01-01],[Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]}', '{[5@2001-01-01],[6@2001-01-02, 7@2001-01-03]}', true));

-- A step float keeps its value while the point moves: the result starts a new
-- component where the float changes, and none where it repeats its value
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(0 0)@2001-01-01, Point(4 4)@2001-01-05]', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 2@2001-01-05]'));
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(0 0)@2001-01-01, Point(4 4)@2001-01-05]', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 3@2001-01-05]'));
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(0 0)@2001-01-01, Point(4 4)@2001-01-05]', tfloat 'Interp=Step;[1@2001-01-01, 1@2001-01-03, 1@2001-01-05]'));
SELECT ST_AsText(geoMeasure(tgeompoint '{[Point(0 0)@2001-01-01, Point(2 2)@2001-01-03], [Point(4 4)@2001-01-04, Point(6 6)@2001-01-05]}', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-02, 2@2001-01-05]'));
SELECT ST_AsText(geoMeasure(tgeogpoint '[Point(1 1 1)@2001-01-01, Point(1 1 5)@2001-01-05]', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 2@2001-01-05]'));
-- A point that stands still has a point for each value of the float
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-05]', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 2@2001-01-05]'));
SELECT ST_AsText(geoMeasure(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-03, Point(3 3)@2001-01-05]', tfloat 'Interp=Step;[1@2001-01-01, 2@2001-01-03, 2@2001-01-05]'));
-- The speed of each segment
SELECT ST_AsText(geoMeasure(t, round(speed(t) * 3600 * 24, 2), true)) FROM (SELECT tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-05, Point(2 0)@2001-01-08, Point(3 1)@2001-01-10, Point(4 0)@2001-01-11]') AS v(t);

-- NULL
SELECT ST_AsText(geoMeasure(tgeompoint 'Point(1 1)@2001-01-01', '5@2001-01-02'));

-------------------------------------------------------------------------------
-- Affine transforms

-- Rotate a 3D temporal point 180 degrees about the z axis.  Note this is long-hand for doing rotate();
SELECT asEWKT(affine(temp, 
  cos(pi()), -sin(pi()), 0, sin(pi()), cos(pi()), 0, 0, 0, 1, 0, 0, 0)) 
  AS using_affine, asEWKT(rotate(temp, pi())) AS using_rotate
FROM (SELECT tgeompoint '[POINT(1 2 3)@2001-01-01, POINT(1 4 3)@2001-01-02]' AS temp) AS t;

-- Rotate a 3D temporal point 180 degrees in both the x and z axis
SELECT asEWKT(affine(temp, 
  cos(pi()), -sin(pi()), 0, sin(pi()), cos(pi()), -sin(pi()), 0, sin(pi()), cos(pi()), 0, 0, 0))
FROM (SELECT tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 4 3)@2001-01-02]' AS temp) AS t;

-- Rotate a temporal point 180 degrees
SELECT asEWKT(rotate(tgeompoint '[POINT(50 160)@2001-01-01, POINT(50 50)@2001-01-02, POINT(100 50)@2001-01-03]', pi()), 6);
-- Rotate 30 degrees counter-clockwise at x=50, y=160
SELECT asEWKT(rotate(tgeompoint '[POINT(50 160)@2001-01-01, POINT(50 50)@2001-01-02, POINT(100 50)@2001-01-03]', pi()/6, 50, 160), 6);
-- Rotate 60 degrees clockwise from centroid
SELECT asEWKT(rotate(temp, -pi()/3, ST_Centroid(trajectory(temp))), 6)
FROM (SELECT tgeompoint '[POINT(50 160)@2001-01-01, POINT(50 50)@2001-01-02, POINT(100 50)@2001-01-03]' AS temp) AS t;

SELECT asEWKT(scale(tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 1 1)@2001-01-02]', geometry 'POINT(0.5 0.75 0.8)'));
SELECT asEWKT(scale(tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 1 1)@2001-01-02]', 0.5, 0.75, 0.8));
SELECT asEWKT(scale(tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 1 1)@2001-01-02]', 0.5, 0.75));
SELECT asEWKT(scale(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'POINT(2 2)', geometry 'POINT(1 1)'));

-- An empty factor point or origin and an origin of another SRID are refused,
-- as the center of a rotation is
SELECT asEWKT(scale(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'POINT Empty'));
SELECT asEWKT(scale(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'POINT(1 1)', geometry 'POINT Empty'));
SELECT asEWKT(scale(tgeompoint 'SRID=3812;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'POINT(1 1)', geometry 'SRID=5676;Point(1 1)'));
-- Coverage
SELECT asEWKT(scale(tgeompoint 'Point(1 1)@2001-01-01', geometry 'POINT(1 1)'));
SELECT asEWKT(scale(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(3 3)@2001-01-03]}', geometry 'POINT(1 1)'));

-- A rotation about a point geometry is the rotation about its coordinates,
-- and the forms leaving out a translation or a scale along z are the full
-- forms with an offset of 0 and a factor of 1
SELECT rotate(tgeompoint '[Point(50 160)@2001-01-01, Point(50 50)@2001-01-02]', pi()/6, geometry 'Point(50 160)') =
  rotate(tgeompoint '[Point(50 160)@2001-01-01, Point(50 50)@2001-01-02]', pi()/6, 50, 160) AS same;
SELECT rotate(tgeompoint 'SRID=3812;[Point(50 160)@2001-01-01, Point(50 50)@2001-01-02]', pi()/6, geometry 'SRID=3812;Point(50 160)') =
  rotate(tgeompoint 'SRID=3812;[Point(50 160)@2001-01-01, Point(50 50)@2001-01-02]', pi()/6, 50, 160) AS same;
SELECT translate(tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 1 1)@2001-01-02]', 5, 10) =
  translate(tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 1 1)@2001-01-02]', 5, 10, 0) AS same;
SELECT scale(tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 1 1)@2001-01-02]', 0.5, 0.75) =
  scale(tgeompoint '[Point(1 2 3)@2001-01-01, Point(1 1 1)@2001-01-02]', 0.5, 0.75, 1) AS same;
SELECT stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', interval '1 day') =
  stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', 0.0, interval '1 day') AS same;

/* Errors */
SELECT rotate(tgeompoint '[Point(50 160)@2001-01-01, Point(50 50)@2001-01-02]', pi()/6, geometry 'Linestring(0 0,1 1)');
SELECT rotate(tgeompoint '[Point(50 160)@2001-01-01, Point(50 50)@2001-01-02]', pi()/6, geometry 'Point Empty');
SELECT rotate(tgeompoint 'SRID=3812;[Point(50 160)@2001-01-01, Point(50 50)@2001-01-02]', pi()/6, geometry 'SRID=5676;Point(50 160)');

-- A stored value keeps its coordinates after being scaled and moved
DROP TABLE IF EXISTS tbl_transf_arg;
CREATE TEMP TABLE tbl_transf_arg(temp tgeompoint);
INSERT INTO tbl_transf_arg VALUES
  (tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]');
SELECT asEWKT(scale(temp, geometry 'POINT(2 2)')) FROM tbl_transf_arg;
SELECT asEWKT(scale(temp, geometry 'POINT(2 2)', geometry 'POINT(1 1)')) FROM tbl_transf_arg;
SELECT asEWKT(affine(temp, 1, 0, 0, 0, 1, 0, 0, 0, 1, 10, 20, 0)) FROM tbl_transf_arg;
SELECT asEWKT(temp) FROM tbl_transf_arg;
DROP TABLE tbl_transf_arg;

/* Errors */
SELECT asEWKT(scale(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'Linestring(1 1,2 2)'));
SELECT asEWKT(scale(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geometry 'POINT(1 1)', geometry 'Linestring(1 1,2 2)'));

-------------------------------------------------------------------------------
-- Affine transforms of a geometry
-------------------------------------------------------------------------------

-- Each answers as its PostGIS sibling for a geometry the transformation keeps
-- in its plane, or one already in three dimensions
WITH g(geom) AS (VALUES (geometry 'Point(1 2 3)'),
  (geometry 'Linestring(1 1 1,2 2 4)'),
  (geometry 'Polygon((0 0,0 1,1 1,1 0,0 0))'),
  (geometry 'SRID=3812;MultiPoint(50 160,50 50)'))
SELECT
  bool_and(ST_AsEWKT(affine(geom, 1, 2, 3, 4, 5, 6, 0, 0, 1, 5, 6, 0)) =
    ST_AsEWKT(ST_Affine(geom, 1, 2, 3, 4, 5, 6, 0, 0, 1, 5, 6, 0))) AS affine,
  bool_and(ST_AsEWKT(affine(geom, 1, 2, 3, 4, 5, 6)) =
    ST_AsEWKT(ST_Affine(geom, 1, 2, 3, 4, 5, 6))) AS affine_2d,
  bool_and(ST_AsEWKT(rotate(geom, pi()/6)) =
    ST_AsEWKT(ST_Rotate(geom, pi()/6))) AS rotate,
  bool_and(ST_AsEWKT(rotate(geom, pi()/6, 50, 160)) =
    ST_AsEWKT(ST_Rotate(geom, pi()/6, 50, 160))) AS rotate_xy,
  bool_and(ST_AsEWKT(rotate(geom, pi()/6, ST_SetSRID(ST_Point(50, 160), ST_SRID(geom)))) =
    ST_AsEWKT(ST_Rotate(geom, pi()/6, ST_SetSRID(ST_Point(50, 160), ST_SRID(geom))))) AS rotate_geo,
  bool_and(ST_AsEWKT(rotateZ(geom, pi()/6)) =
    ST_AsEWKT(ST_RotateZ(geom, pi()/6))) AS rotate_z,
  bool_and(ST_AsEWKT(translate(geom, 5, 10)) =
    ST_AsEWKT(ST_Translate(geom, 5, 10))) AS translate,
  bool_and(ST_AsEWKT(scale(geom, 0.5, 0.75)) =
    ST_AsEWKT(ST_Scale(geom, 0.5, 0.75))) AS scale,
  bool_and(ST_AsEWKT(scale(geom, ST_MakePoint(2, 3))) =
    ST_AsEWKT(ST_Scale(geom, ST_MakePoint(2, 3)))) AS scale_geo,
  bool_and(ST_AsEWKT(scale(geom, ST_MakePoint(2, 3), ST_MakePoint(1, 1))) =
    ST_AsEWKT(ST_Scale(geom, ST_MakePoint(2, 3), ST_MakePoint(1, 1)))) AS scale_origin,
  bool_and(ST_AsEWKT(transscale(geom, 1, 2, 3, 4)) =
    ST_AsEWKT(ST_TransScale(geom, 1, 2, 3, 4))) AS transscale
FROM g;
WITH g(geom) AS (VALUES (geometry 'Point(1 2 3)'),
  (geometry 'Linestring(1 1 1,2 2 4)'))
SELECT
  bool_and(ST_AsEWKT(rotateX(geom, pi()/6)) =
    ST_AsEWKT(ST_RotateX(geom, pi()/6))) AS rotate_x,
  bool_and(ST_AsEWKT(rotateY(geom, pi()/6)) =
    ST_AsEWKT(ST_RotateY(geom, pi()/6))) AS rotate_y,
  bool_and(ST_AsEWKT(translate(geom, 5, 10, 1)) =
    ST_AsEWKT(ST_Translate(geom, 5, 10, 1))) AS translate_z,
  bool_and(ST_AsEWKT(scale(geom, 0.5, 0.75, 0.8)) =
    ST_AsEWKT(ST_Scale(geom, 0.5, 0.75, 0.8))) AS scale_xyz
FROM g;
-- String and numeric literals keep the translate of a text and the scale of a numeric
SELECT translate('Point(1 1)', '1', '2'), scale(1.250);

-- A two-dimensional geometry moved out of its plane becomes three-dimensional
SELECT ST_AsEWKT(round(rotateX(geometry 'Point(1 1)', pi()/2), 6));
SELECT ST_AsEWKT(round(rotateY(geometry 'Linestring(1 1,2 2)', pi()/2), 6));
SELECT ST_AsEWKT(translate(geometry 'Point(1 1)', 0, 0, 5));
SELECT ST_AsEWKT(affine(geometry 'Point(1 1)', 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0));
SELECT ST_AsEWKT(scale(geometry 'Point(1 1)', geometry 'Point(2 2 2)', geometry 'Point(0 0 1)'));
-- and stays in two dimensions when the transformation keeps the plane
SELECT ST_AsEWKT(rotateZ(geometry 'Point(1 1)', pi()/2), 6);
SELECT ST_AsEWKT(translate(geometry 'Point(1 1)', 0, 0, 0));
SELECT ST_AsEWKT(scale(geometry 'Point(1 1)', geometry 'Point(2 2)', geometry 'Point(0 0 1)'));

-- A temporal point moved out of its plane becomes three-dimensional, as a
-- pose does
SELECT asEWKT(round(rotateX(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', pi()/2), 6));
SELECT asEWKT(round(rotateY(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', pi()/2), 6));
SELECT asEWKT(translate(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', 0, 0, 5));
SELECT asEWKT(rotateZ(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', pi()/2), 6);

-- The examples of the manual
SELECT ST_AsEWKT(affine(geometry 'Point(1 2 3)', cos(pi()), -sin(pi()), 0,
  sin(pi()), cos(pi()), 0, 0, 0, 1, 0, 0, 0));
SELECT asEWKT(round(affine(temp, cos(pi()), -sin(pi()), 0, sin(pi()), cos(pi()), -sin(pi()),
  0, sin(pi()), cos(pi()), 0, 0, 0), 6)) FROM (SELECT tgeometry '[Point(1 1)@2001-01-01,
  Linestring(1 1,2 2)@2001-01-02]' AS temp) t;
SELECT ST_AsEWKT(rotate(geometry 'Linestring(5 10,5 5)', pi()/6, 5, 10), 2);
SELECT ST_AsEWKT(rotateZ(geometry 'Linestring(1 1,2 2)', pi()/2), 6);
SELECT ST_AsEWKT(scale(geometry 'Linestring(1 1,2 2)', geometry 'Point(2 2)',
  geometry 'Point(1 1)'));
SELECT ST_AsEWKT(transscale(geometry 'Point(1 1)', 1, 1, 2, 3));
SELECT ST_AsEWKT(translate(geometry 'Point(1 1)', 10, 20));

/* Errors */
SELECT rotate(geometry 'Point(1 1)', pi()/6, geometry 'Linestring(0 0,1 1)');
SELECT rotate(geometry 'Point(1 1)', pi()/6, geometry 'Point Empty');
SELECT rotate(geometry 'SRID=3812;Point(1 1)', pi()/6, geometry 'SRID=5676;Point(0 0)');
SELECT scale(geometry 'Point(1 1)', geometry 'Linestring(1 1,2 2)');
SELECT scale(geometry 'Point(1 1)', geometry 'Point Empty');
SELECT scale(geometry 'Point(1 1)', geometry 'Point(2 2)', geometry 'Point Empty');
SELECT scale(geometry 'SRID=3812;Point(1 1)', geometry 'Point(2 2)', geometry 'SRID=5676;Point(0 0)');

-------------------------------------------------------------------------------

-- A simplified temporal point keeps the type of its argument
SELECT asText(minDistSimplify(tgeogpoint '[Point(1 1)@2001-01-01, Point(1.000001 1)@2001-01-02, Point(3 3)@2001-01-03]', 1), 6);
SELECT pg_typeof(minDistSimplify(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 1));
SELECT pg_typeof(minDistSimplify(tgeogpoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 1));
SELECT asText(minTimeDeltaSimplify(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 3)@2001-01-03]', interval '2 days'), 6);
SELECT pg_typeof(minTimeDeltaSimplify(tgeompoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', interval '1 day'));
SELECT pg_typeof(minTimeDeltaSimplify(tgeogpoint '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', interval '1 day'));

-- A value without linear interpolation answers a copy of itself, keeping its
-- interpolation, in the sequence and in the sequence set alike
SELECT minDistSimplify(tfloat 'Interp=Step;[1@2001-01-01, 1.1@2001-01-02, 3@2001-01-03]', 1);
SELECT minDistSimplify(tfloat '{1@2001-01-01, 1.1@2001-01-02, 3@2001-01-03}', 1);
SELECT minDistSimplify(tfloat 'Interp=Step;{[1@2001-01-01, 1.1@2001-01-02], [3@2001-01-03, 3.1@2001-01-04]}', 1);
SELECT asText(minDistSimplify(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(1 1.1)@2001-01-02, Point(3 3)@2001-01-03]', 1));
SELECT asText(minDistSimplify(tgeompoint '{Point(1 1)@2001-01-01, Point(1 1.1)@2001-01-02, Point(3 3)@2001-01-03}', 1));
SELECT minTimeDeltaSimplify(tfloat 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]}', interval '2 days');
SELECT maxDistSimplify(tfloat 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', 0.5);
SELECT douglasPeuckerSimplify(tfloat 'Interp=Step;{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]}', 0.5);
-- A distance the tolerance meets within the rounding of the doubles is compared exactly
SELECT numInstants(douglasPeuckerSimplify(tgeompoint '[Point(-833.6694156527074 -340.4480160294412)@2001-01-01 00:00:00, Point(-826.2293733518142 -360.9734205016181)@2001-01-01 00:00:01, Point(-791.3520758349412 -361.6591541165276)@2001-01-01 00:00:03]', 15.015486652026292, false));
SELECT numInstants(maxDistSimplify(tgeompoint '[Point(-833.6694156527074 -340.4480160294412)@2001-01-01 00:00:00, Point(-826.2293733518142 -360.9734205016181)@2001-01-01 00:00:01, Point(-791.3520758349412 -361.6591541165276)@2001-01-01 00:00:03]', 15.015486652026292, false));
SELECT numInstants(douglasPeuckerSimplify(tgeompoint '[Point(-355.23240209911353 843.2541460476298)@2001-01-01 00:00:00, Point(-341.2953469686981 836.7414367399389)@2001-01-01 00:00:01, Point(-326.9346201036168 830.0944574039071)@2001-01-01 00:00:03]', 4.981030888847497, true));
SELECT numInstants(maxDistSimplify(tgeompoint '[Point(-355.23240209911353 843.2541460476298)@2001-01-01 00:00:00, Point(-341.2953469686981 836.7414367399389)@2001-01-01 00:00:01, Point(-326.9346201036168 830.0944574039071)@2001-01-01 00:00:03]', 4.981030888847497, true));
SELECT numInstants(douglasPeuckerSimplify(tfloat '[-0.5017625721191301@2001-01-01 00:00:00, 0.7214663425044219@2001-01-01 00:00:03, -1.3420657822714164@2001-01-01 00:00:10]', 1.4753198776692378));
SELECT numInstants(maxDistSimplify(tfloat '[-0.5017625721191301@2001-01-01 00:00:00, 0.7214663425044219@2001-01-01 00:00:03, -1.3420657822714164@2001-01-01 00:00:10]', 1.4753198776692378));
-- A linear value simplifies
SELECT minTimeDeltaSimplify(tfloat '[1@2001-01-01, 2@2001-01-02, 3@2001-01-03]', interval '2 days');
SELECT asText(minTimeDeltaSimplify(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 3)@2001-01-03]', interval '2 days'));

-------------------------------------------------------------------------------

SELECT numInstants(DouglasPeuckerSimplify(tfloat '[4@2001-01-01, 1@2001-01-02, 3@2001-01-03, 1@2001-01-04, 3@2001-01-05, 0@2001-01-06, 4@2001-01-07]', 1));
SELECT numInstants(DouglasPeuckerSimplify(tfloat '[4@2001-01-01, 1@2001-01-02, 3@2001-01-03, 1@2001-01-04, 3@2001-01-05, 0@2001-01-06, 4@2001-01-07]', 2));
SELECT numInstants(DouglasPeuckerSimplify(tfloat '[4@2001-01-01, 1@2001-01-02, 3@2001-01-03, 1@2001-01-04, 3@2001-01-05, 0@2001-01-06, 4@2001-01-07]', 4));

SELECT DouglasPeuckerSimplify(tfloat '{[4@2001-01-01, 1@2001-01-02, 3@2001-01-03, 1@2001-01-04, 3@2001-01-05, 0@2001-01-06, 4@2001-01-07]}', 4);
SELECT DouglasPeuckerSimplify(tfloat '{[4@2001-01-01, 1@2001-01-02, 3@2001-01-03, 1@2001-01-04], [3@2001-01-05, 0@2001-01-06, 4@2001-01-07]}', 4);
SELECT DouglasPeuckerSimplify(tfloat '{[4@2001-01-01, 1@2001-01-02, 3@2001-01-03, 1@2001-01-04], [3@2001-01-05, 0@2001-01-06, 4@2001-01-07], [4@2001-01-08]}', 4);

-- No simplification, return a copy of the original temporal point
SELECT DouglasPeuckerSimplify(tfloat '4@2001-01-01', 1.5);
SELECT DouglasPeuckerSimplify(tfloat '{4@2001-01-01, 1@2001-01-02}', 1.5);
SELECT DouglasPeuckerSimplify(tfloat '[4@2001-01-01, 1@2001-01-02]', 1.5);
SELECT DouglasPeuckerSimplify(tfloat 'Interp=Step;[4@2001-01-01, 1@2001-01-02, 3@2001-01-03]', 1.5);

-- Big temporal point > 256 instants
SELECT numInstants(DouglasPeuckerSimplify(tfloat '[47@2001-01-01, 69@2001-01-02, 75@2001-01-03, 77@2001-01-04, 73@2001-01-05, 69@2001-01-06, 70@2001-01-07, 65@2001-01-08, 67@2001-01-09, 61@2001-01-10, 54@2001-01-11, 46@2001-01-12, 41@2001-01-13, 48@2001-01-14, 41@2001-01-15, 44@2001-01-16, 48@2001-01-17, 41@2001-01-18, 33@2001-01-19, 37@2001-01-20, 42@2001-01-21, 41@2001-01-22, 47@2001-01-23, 46@2001-01-24, 52@2001-01-25, 50@2001-01-26, 50@2001-01-27, 48@2001-01-28, 53@2001-01-29, 55@2001-01-30, 47@2001-01-31, 45@2001-02-01, 45@2001-02-02, 53@2001-02-03, 63@2001-02-04, 70@2001-02-05, 63@2001-02-06, 63@2001-02-07, 56@2001-02-08, 60@2001-02-09, 65@2001-02-10, 61@2001-02-11, 68@2001-02-12, 76@2001-02-13, 70@2001-02-14, 79@2001-02-15, 81@2001-02-16, 88@2001-02-17, 81@2001-02-18, 85@2001-02-19, 86@2001-02-20, 94@2001-02-21, 87@2001-02-22, 84@2001-02-23, 80@2001-02-24, 89@2001-02-25, 95@2001-02-26, 89@2001-02-27, 86@2001-02-28, 85@2001-03-01, 84@2001-03-02, 92@2001-03-03, 83@2001-03-04, 80@2001-03-05, 88@2001-03-06, 94@2001-03-07, 94@2001-03-08, 92@2001-03-09, 83@2001-03-10, 78@2001-03-11, 70@2001-03-12, 65@2001-03-13, 56@2001-03-14, 48@2001-03-15, 46@2001-03-16, 36@2001-03-17, 40@2001-03-18, 35@2001-03-19, 28@2001-03-20, 25@2001-03-21, 32@2001-03-22, 22@2001-03-23, 22@2001-03-24, 17@2001-03-25, 14@2001-03-26, 13@2001-03-27, 10@2001-03-28, 9@2001-03-29, 15@2001-03-30, 16@2001-03-31, 18@2001-04-01, 13@2001-04-02, 12@2001-04-03, 12@2001-04-04, 14@2001-04-05, 11@2001-04-06, 7@2001-04-07,  16@2001-04-08, 21@2001-04-09, 16@2001-04-10, 12@2001-04-11, 20@2001-04-12, 19@2001-04-13, 17@2001-04-14, 26@2001-04-15, 33@2001-04-16, 31@2001-04-17, 34@2001-04-18, 27@2001-04-19, 28@2001-04-20, 38@2001-04-21, 47@2001-04-22, 49@2001-04-23, 49@2001-04-24, 43@2001-04-25, 51@2001-04-26, 60@2001-04-27, 54@2001-04-28, 45@2001-04-29, 55@2001-05-01, 58@2001-05-02, 68@2001-05-03, 62@2001-05-04, 55@2001-05-05, 57@2001-05-06, 58@2001-05-07, 58@2001-05-08, 61@2001-05-09, 57@2001-05-10, 62@2001-05-11, 71@2001-05-12, 65@2001-05-13, 59@2001-05-14, 56@2001-05-15, 49@2001-05-16, 41@2001-05-17, 51@2001-05-19, 46@2001-05-20, 42@2001-05-21, 47@2001-05-22, 42@2001-05-23, 49@2001-05-24, 44@2001-05-25, 43@2001-05-26, 48@2001-05-27, 42@2001-05-28, 45@2001-05-29, 52@2001-05-30, 61@2001-05-31, 59@2001-06-01, 58@2001-06-02, 67@2001-06-03, 69@2001-06-04, 72@2001-06-05, 72@2001-06-06, 58@2001-06-08, 52@2001-06-09, 50@2001-06-10, 58@2001-06-11, 51@2001-06-12, 53@2001-06-13, 46@2001-06-14, 46@2001-06-15, 51@2001-06-16, 46@2001-06-17, 40@2001-06-18, 40@2001-06-19, 41@2001-06-20, 40@2001-06-21, 36@2001-06-22, 41@2001-06-23, 38@2001-06-24, 38@2001-06-25, 33@2001-06-26, 24@2001-06-27, 29@2001-06-28, 45@2001-06-30, 48@2001-07-01, 44@2001-07-02, 41@2001-07-03, 44@2001-07-04, 51@2001-07-05, 42@2001-07-06, 34@2001-07-07, 25@2001-07-08, 18@2001-07-09, 14@2001-07-10, 13@2001-07-11, 5@2001-07-12, 4@2001-07-13, 13@2001-07-14, 8@2001-07-15, 17@2001-07-16, 22@2001-07-17, 22@2001-07-18, 15@2001-07-19, 11@2001-07-20, 2@2001-07-21, 4@2001-07-22, 5@2001-07-23, 11@2001-07-24, 20@2001-07-25, 12@2001-07-26, 2@2001-07-27, 12@2001-07-28, 19@2001-07-29, 35@2001-07-31, 35@2001-08-01, 29@2001-08-02, 25@2001-08-03, 9@2001-08-05, 5@2001-08-06, 10@2001-08-07, 3@2001-08-08, 3@2001-08-10, 4@2001-08-11, 6@2001-08-12, 15@2001-08-13, 17@2001-08-14, 24@2001-08-15, 32@2001-08-16, 30@2001-08-17, 27@2001-08-18, 18@2001-08-19, 20@2001-08-20, 19@2001-08-21, 22@2001-08-22, 15@2001-08-23, 10@2001-08-24, 12@2001-08-25, 7@2001-08-26, 3@2001-08-27, 5@2001-08-28, 14@2001-08-29, 8@2001-08-30, 8@2001-08-31, 10@2001-09-01, 7@2001-09-02, 14@2001-09-03, 17@2001-09-04, 17@2001-09-05, 9@2001-09-06, 18@2001-09-07, 19@2001-09-08, 22@2001-09-09, 20@2001-09-10, 13@2001-09-11, 8@2001-09-12, 6@2001-09-13, 10@2001-09-14, 2@2001-09-15, 7@2001-09-16, 14@2001-09-17, 14@2001-09-18, 10@2001-09-19, 15@2001-09-20, 22@2001-09-21, 31@2001-09-22, 40@2001-09-23, 32@2001-09-24, 33@2001-09-25, 26@2001-09-26, 24@2001-09-27, 12@2001-09-29, 14@2001-09-30, 24@2001-10-02, 34@2001-10-03, 35@2001-10-04, 33@2001-10-06, 36@2001-10-07, 34@2001-10-08, 24@2001-10-09, 21@2001-10-10, 27@2001-10-11, 20@2001-10-12, 21@2001-10-13, 15@2001-10-14, 22@2001-10-15, 26@2001-10-16, 24@2001-10-17, 15@2001-10-18, 7@2001-10-19, 17@2001-10-21, 27@2001-10-22, 31@2001-10-23, 34@2001-10-24, 26@2001-10-25, 22@2001-10-26, 28@2001-10-27, 28@2001-10-28, 27@2001-10-29, 18@2001-10-30, 10@2001-10-31, 4@2001-11-01, 10@2001-11-02, 1@2001-11-03, 6@2001-11-04, 1@2001-11-05, 2@2001-11-06, 0@2001-11-07, 3@2001-11-08, 3@2001-11-09, 9@2001-11-10, 7@2001-11-11, 11@2001-11-12, 7@2001-11-13, 11@2001-11-15, 20@2001-11-16]', 10));

-------------------------------------------------------------------------------

-- Synchronized Euclidean Distance by default
SELECT ST_AsText(trajectory(DouglasPeuckerSimplify(tgeompoint '[Point(0 4)@2001-01-01,
  Point(1 1)@2001-01-02, Point(2 3)@2001-01-03, Point(3 1)@2001-01-04,
  Point(4 3)@2001-01-05, Point(5 0)@2001-01-06, Point(6 4)@2001-01-07]', 1.5)));
SELECT ST_AsText(trajectory(DouglasPeuckerSimplify(tgeompoint '[Point(0 4)@2001-01-01,
  Point(1 1)@2001-01-02, Point(2 3)@2001-01-03, Point(3 1)@2001-01-04,
  Point(4 3)@2001-01-05, Point(5 0)@2001-01-06, Point(6 4)@2001-01-07]', 4)));

SELECT ST_AsText(trajectory(DouglasPeuckerSimplify(tgeompoint '{[Point(0 4)@2001-01-01,
  Point(1 1)@2001-01-02, Point(2 3)@2001-01-03, Point(3 1)@2001-01-04,
  Point(4 3)@2001-01-05, Point(5 0)@2001-01-06, Point(6 4)@2001-01-07]}', 4)));
SELECT ST_AsText(trajectory(DouglasPeuckerSimplify(tgeompoint '{[Point(0 4)@2001-01-01,
  Point(1 1)@2001-01-02, Point(2 3)@2001-01-03, Point(3 1)@2001-01-04],
  [Point(4 3)@2001-01-05, Point(5 0)@2001-01-06, Point(6 4)@2001-01-07]}', 4)));
SELECT ST_AsText(trajectory(DouglasPeuckerSimplify(tgeompoint '{[Point(0 4)@2001-01-01,
  Point(1 1)@2001-01-02, Point(2 3)@2001-01-03, Point(3 1)@2001-01-04],
  [Point(4 3)@2001-01-05, Point(5 0)@2001-01-06, Point(6 4)@2001-01-07],[Point(7 4)@2001-01-08]}', 4)));

SELECT ST_AsText(trajectory(DouglasPeuckerSimplify(tgeompoint '[Point(0 4 0)@2001-01-01,
  Point(1 1 1)@2001-01-02, Point(2 3 2)@2001-01-03, Point(3 1 3)@2001-01-04,
  Point(4 3 4)@2001-01-05, Point(5 0 5)@2001-01-06, Point(6 4 6)@2001-01-07]', 1.5)));
SELECT ST_AsText(trajectory(DouglasPeuckerSimplify(tgeompoint '[Point(0 4 0)@2001-01-01,
  Point(1 1 1)@2001-01-02, Point(2 3 2)@2001-01-03, Point(3 1 3)@2001-01-04,
  Point(4 3 4)@2001-01-05, Point(5 0 5)@2001-01-06, Point(6 4 6)@2001-01-07]', 4)));

-- No simplification, return a copy of the original temporal point
SELECT asText(DouglasPeuckerSimplify(tgeompoint 'Point(0 4)@2001-01-01', 1.5));
SELECT asText(DouglasPeuckerSimplify(tgeompoint '{Point(0 4)@2001-01-01, Point(1 1)@2001-01-02}', 1.5));
SELECT asText(DouglasPeuckerSimplify(tgeompoint '[Point(0 4)@2001-01-01, Point(1 1)@2001-01-02]', 1.5));
SELECT asText(DouglasPeuckerSimplify(tgeompoint 'Interp=Step;[Point(0 4)@2001-01-01, Point(1 1)@2001-01-02, Point(2 3)@2001-01-03]', 1.5));

-- Coverage of 3d
SELECT asText(DouglasPeuckerSimplify(tgeompoint '[Point(1 3 5)@2001-01-01, Point(1 4 7)@2001-01-02, Point(1 3 5)@2001-01-03]', 2));
SELECT asText(DouglasPeuckerSimplify(tgeompoint '[Point(1 3 5)@2001-01-01, Point(1 3 5)@2001-01-02, Point(1 4 7)@2001-01-03]', 2));
SELECT asText(DouglasPeuckerSimplify(tgeompoint '[Point(1 3 5)@2001-01-01, Point(1 4 7)@2001-01-02, Point(1 3 5)@2001-01-03]', 2, false));
SELECT asText(DouglasPeuckerSimplify(tgeompoint '[Point(1 3 5)@2001-01-01, Point(1 3 5)@2001-01-02, Point(1 4 7)@2001-01-03]', 2, false));

-- Big temporal point > 256 instants
SELECT asText(DouglasPeuckerSimplify(tgeompoint '[POINT(77 69)@2001-01-02, POINT(83 75)@2001-01-03, POINT(85 77)@2001-01-04, POINT(82 73)@2001-01-05, POINT(77 69)@2001-01-06, POINT(78 70)@2001-01-07, POINT(73 65)@2001-01-08, POINT(75 67)@2001-01-09, POINT(69 61)@2001-01-10, POINT(62 54)@2001-01-11, POINT(54 46)@2001-01-12, POINT(49 41)@2001-01-13, POINT(57 48)@2001-01-14, POINT(49 41)@2001-01-15, POINT(52 44)@2001-01-16, POINT(56 48)@2001-01-17, POINT(50 41)@2001-01-18, POINT(41 33)@2001-01-19, POINT(45 37)@2001-01-20, POINT(50 42)@2001-01-21, POINT(49 41)@2001-01-22, POINT(55 47)@2001-01-23, POINT(54 46)@2001-01-24, POINT(60 52)@2001-01-25, POINT(58 50)@2001-01-26, POINT(58 50)@2001-01-27, POINT(56 48)@2001-01-28, POINT(62 53)@2001-01-29, POINT(64 55)@2001-01-30, POINT(56 47)@2001-01-31, POINT(53 45)@2001-02-01, POINT(54 45)@2001-02-02, POINT(61 53)@2001-02-03, POINT(71 63)@2001-02-04, POINT(78 70)@2001-02-05, POINT(71 63)@2001-02-06, POINT(72 63)@2001-02-07, POINT(64 56)@2001-02-08, POINT(69 60)@2001-02-09, POINT(73 65)@2001-02-10, POINT(69 61)@2001-02-11, POINT(76 68)@2001-02-12, POINT(85 76)@2001-02-13, POINT(78 70)@2001-02-14, POINT(87 79)@2001-02-15, POINT(89 81)@2001-02-16, POINT(97 88)@2001-02-17, POINT(89 81)@2001-02-18, POINT(93 85)@2001-02-19, POINT(94 86)@2001-02-20, POINT(87 94)@2001-02-21, POINT(80 87)@2001-02-22, POINT(77 84)@2001-02-23, POINT(74 80)@2001-02-24, POINT(83 89)@2001-02-25, POINT(88 95)@2001-02-26, POINT(95 89)@2001-02-27, POINT(92 86)@2001-02-28, POINT(91 85)@2001-03-01, POINT(90 84)@2001-03-02, POINT(98 92)@2001-03-03, POINT(89 83)@2001-03-04, POINT(86 80)@2001-03-05, POINT(94 88)@2001-03-06, POINT(100 94)@2001-03-07, POINT(100 94)@2001-03-08, POINT(98 92)@2001-03-09, POINT(89 83)@2001-03-10, POINT(84 78)@2001-03-11, POINT(76 70)@2001-03-12, POINT(71 65)@2001-03-13, POINT(62 56)@2001-03-14, POINT(54 48)@2001-03-15, POINT(52 46)@2001-03-16, POINT(42 36)@2001-03-17, POINT(45 40)@2001-03-18, POINT(41 35)@2001-03-19, POINT(34 28)@2001-03-20, POINT(31 25)@2001-03-21, POINT(38 32)@2001-03-22, POINT(28 22)@2001-03-23, POINT(28 22)@2001-03-24, POINT(23 17)@2001-03-25, POINT(20 14)@2001-03-26, POINT(18 13)@2001-03-27, POINT(8 3)@2001-03-28, POINT(2 9)@2001-03-29, POINT(8 15)@2001-03-30, POINT(9 16)@2001-03-31, POINT(10 18)@2001-04-01, POINT(5 13)@2001-04-02, POINT(4 12)@2001-04-03, POINT(5 12)@2001-04-04, POINT(6 14)@2001-04-05, POINT(3 11)@2001-04-06, POINT(7 7)@2001-04-07, POINT(15 16)@2001-04-08, POINT(20 21)@2001-04-09, POINT(15 16)@2001-04-10, POINT(11 12)@2001-04-11, POINT(19 20)@2001-04-12, POINT(18 19)@2001-04-13, POINT(16 17)@2001-04-14, POINT(25 26)@2001-04-15, POINT(32 33)@2001-04-16, POINT(30 31)@2001-04-17, POINT(33 34)@2001-04-18, POINT(26 27)@2001-04-19, POINT(27 28)@2001-04-20, POINT(37 38)@2001-04-21, POINT(46 47)@2001-04-22, POINT(48 49)@2001-04-23, POINT(48 49)@2001-04-24, POINT(42 43)@2001-04-25, POINT(50 51)@2001-04-26, POINT(59 60)@2001-04-27, POINT(53 54)@2001-04-28, POINT(44 45)@2001-04-29, POINT(54 55)@2001-05-01, POINT(57 58)@2001-05-02, POINT(67 68)@2001-05-03, POINT(61 62)@2001-05-04, POINT(54 55)@2001-05-05, POINT(56 57)@2001-05-06, POINT(57 58)@2001-05-07, POINT(57 58)@2001-05-08, POINT(60 61)@2001-05-09, POINT(56 57)@2001-05-10, POINT(61 62)@2001-05-11, POINT(71 71)@2001-05-12, POINT(64 65)@2001-05-13, POINT(59 59)@2001-05-14, POINT(55 56)@2001-05-15, POINT(48 49)@2001-05-16, POINT(40 41)@2001-05-17, POINT(50 51)@2001-05-19, POINT(46 46)@2001-05-20, POINT(41 42)@2001-05-21, POINT(46 47)@2001-05-22, POINT(41 42)@2001-05-23, POINT(48 49)@2001-05-24, POINT(43 44)@2001-05-25, POINT(42 43)@2001-05-26, POINT(47 48)@2001-05-27, POINT(41 42)@2001-05-28, POINT(45 45)@2001-05-29, POINT(51 52)@2001-05-30, POINT(60 61)@2001-05-31, POINT(58 59)@2001-06-01, POINT(58 58)@2001-06-02, POINT(66 67)@2001-06-03, POINT(68 69)@2001-06-04, POINT(71 72)@2001-06-05, POINT(71 72)@2001-06-06, POINT(57 58)@2001-06-08, POINT(51 52)@2001-06-09, POINT(49 50)@2001-06-10, POINT(58 58)@2001-06-11, POINT(51 51)@2001-06-12, POINT(52 53)@2001-06-13, POINT(45 46)@2001-06-14, POINT(45 46)@2001-06-15, POINT(50 51)@2001-06-16, POINT(45 46)@2001-06-17, POINT(39 40)@2001-06-18, POINT(39 40)@2001-06-19, POINT(40 41)@2001-06-20, POINT(40 40)@2001-06-21, POINT(35 36)@2001-06-22, POINT(40 41)@2001-06-23, POINT(37 38)@2001-06-24, POINT(38 38)@2001-06-25, POINT(32 33)@2001-06-26, POINT(23 24)@2001-06-27, POINT(28 29)@2001-06-28, POINT(44 45)@2001-06-30, POINT(47 48)@2001-07-01, POINT(43 44)@2001-07-02, POINT(40 41)@2001-07-03, POINT(43 44)@2001-07-04, POINT(50 51)@2001-07-05, POINT(41 42)@2001-07-06, POINT(33 34)@2001-07-07, POINT(24 25)@2001-07-08, POINT(17 18)@2001-07-09, POINT(13 14)@2001-07-10, POINT(12 13)@2001-07-11, POINT(4 5)@2001-07-12, POINT(3 4)@2001-07-13, POINT(12 13)@2001-07-14, POINT(7 8)@2001-07-15, POINT(16 17)@2001-07-16, POINT(21 22)@2001-07-17, POINT(22 22)@2001-07-18, POINT(14 15)@2001-07-19, POINT(10 11)@2001-07-20, POINT(1 2)@2001-07-21, POINT(3 4)@2001-07-22, POINT(4 5)@2001-07-23, POINT(10 11)@2001-07-24, POINT(19 20)@2001-07-25, POINT(11 12)@2001-07-26, POINT(2 2)@2001-07-27, POINT(11 12)@2001-07-28, POINT(18 19)@2001-07-29, POINT(34 35)@2001-07-31, POINT(34 35)@2001-08-01, POINT(28 29)@2001-08-02, POINT(24 25)@2001-08-03, POINT(8 9)@2001-08-05, POINT(4 5)@2001-08-06, POINT(10 10)@2001-08-07, POINT(2 3)@2001-08-08, POINT(2 3)@2001-08-10, POINT(3 4)@2001-08-11, POINT(5 6)@2001-08-12, POINT(15 15)@2001-08-13, POINT(17 17)@2001-08-14, POINT(24 24)@2001-08-15, POINT(31 32)@2001-08-16, POINT(29 30)@2001-08-17, POINT(26 27)@2001-08-18, POINT(17 18)@2001-08-19, POINT(19 20)@2001-08-20, POINT(18 19)@2001-08-21, POINT(21 22)@2001-08-22, POINT(14 15)@2001-08-23, POINT(9 10)@2001-08-24, POINT(11 12)@2001-08-25, POINT(6 7)@2001-08-26, POINT(2 3)@2001-08-27, POINT(4 5)@2001-08-28, POINT(13 14)@2001-08-29, POINT(7 8)@2001-08-30, POINT(7 8)@2001-08-31, POINT(9 10)@2001-09-01, POINT(6 7)@2001-09-02, POINT(13 14)@2001-09-03, POINT(16 17)@2001-09-04, POINT(16 17)@2001-09-05, POINT(9 9)@2001-09-06, POINT(17 18)@2001-09-07, POINT(18 19)@2001-09-08, POINT(21 22)@2001-09-09, POINT(20 20)@2001-09-10, POINT(12 13)@2001-09-11, POINT(7 8)@2001-09-12, POINT(5 6)@2001-09-13, POINT(10 10)@2001-09-14, POINT(1 2)@2001-09-15, POINT(6 7)@2001-09-16, POINT(14 14)@2001-09-17, POINT(13 14)@2001-09-18, POINT(9 10)@2001-09-19, POINT(14 15)@2001-09-20, POINT(21 22)@2001-09-21, POINT(31 31)@2001-09-22, POINT(39 40)@2001-09-23, POINT(31 32)@2001-09-24, POINT(32 33)@2001-09-25, POINT(25 26)@2001-09-26, POINT(23 24)@2001-09-27, POINT(11 12)@2001-09-29, POINT(13 14)@2001-09-30, POINT(23 24)@2001-10-02, POINT(33 34)@2001-10-03, POINT(34 35)@2001-10-04, POINT(32 33)@2001-10-06, POINT(36 36)@2001-10-07, POINT(33 34)@2001-10-08, POINT(23 24)@2001-10-09, POINT(20 21)@2001-10-10, POINT(26 27)@2001-10-11, POINT(19 20)@2001-10-12, POINT(20 21)@2001-10-13, POINT(14 15)@2001-10-14, POINT(22 22)@2001-10-15, POINT(25 26)@2001-10-16, POINT(24 24)@2001-10-17, POINT(14 15)@2001-10-18, POINT(6 7)@2001-10-19, POINT(16 17)@2001-10-21, POINT(26 27)@2001-10-22, POINT(30 31)@2001-10-23, POINT(33 34)@2001-10-24, POINT(25 26)@2001-10-25, POINT(21 22)@2001-10-26, POINT(27 28)@2001-10-27, POINT(27 28)@2001-10-28, POINT(27 27)@2001-10-29, POINT(17 18)@2001-10-30, POINT(9 10)@2001-10-31, POINT(3 4)@2001-11-01, POINT(9 10)@2001-11-02, POINT(0 1)@2001-11-03, POINT(5 6)@2001-11-04, POINT(0 1)@2001-11-05, POINT(1 2)@2001-11-06, POINT(2 0)@2001-11-07, POINT(5 3)@2001-11-08, POINT(6 3)@2001-11-09, POINT(11 9)@2001-11-10, POINT(9 7)@2001-11-11, POINT(13 11)@2001-11-12, POINT(9 7)@2001-11-13, POINT(13 11)@2001-11-15, POINT(22 20)@2001-11-16]', 10));

-------------------------------------------------------------------------------

-- Standard vs Synchronized Euclidean distance

SELECT asText(DouglasPeuckerSimplify(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-04]', 1));
SELECT asText(DouglasPeuckerSimplify(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-04]', 1, false));

-------------------------------------------------------------------------------

SELECT ST_AsText(round((mvt).geom, 6))
FROM (SELECT asMVTGeom(tgeompoint '{Point(0 0 0)@2001-01-01, Point(100 100 100)@2001-04-10}',
  stbox 'STBOX X((0,0),(1000,1000))') AS mvt ) AS t;
SELECT ST_AsText(round((mvt).geom, 6))
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01, Point(100 100)@2001-04-10]',
  stbox 'STBOX X((40,40),(60,60))', clip := false) AS mvt ) AS t;
SELECT ST_AsText(round((mvt).geom, 6))
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01, Point(100 100)@2001-04-10]',
  stbox 'STBOX X((40,40),(60,60))') AS mvt ) AS t;
SELECT ST_AsText(round((mvt).geom, 6))
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0 0)@2001-01-01, Point(100 100 100)@2001-04-10]',
  stbox 'STBOX X((40,40),(60,60))') AS mvt ) AS t;
SELECT ST_AsText(round((mvt).geom, 6))
FROM (SELECT asMVTGeom(tgeompoint '{[Point(0 0)@2001-01-01], [Point(100 100)@2001-04-10]}',
  stbox 'STBOX X((0,0),(60,60))') AS mvt ) AS t;
SELECT ST_AsText(round((mvt).geom, 6))
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01, Point(0 0)@2001-02-10, Point(100 100)@2001-04-10]',
  stbox 'STBOX X((0,0),(60,60))') AS mvt ) AS t;
SELECT ST_AsText(round((mvt).geom, 6))
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01, Point(100 100)@2001-02-10, Point(100 100)@2001-04-10]',
  stbox 'STBOX X((0,0),(60,60))') AS mvt ) AS t;
-- A point on the tile origin after the second instant
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{Point(5 5)@2001-01-01, Point(9 9)@2001-01-02, Point(0 1000)@2001-01-03}',
  stbox 'STBOX X((0,0),(1000,1000))') AS mvt ) AS t;
-- A sequence snapped to one point, alone and beside another sequence
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(1 1)@2001-01-01, Point(1.05 1.05)@2001-01-02]',
  stbox 'STBOX X((0,0),(1000,1000))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{[Point(1 1)@2001-01-01, Point(1.05 1.05)@2001-01-02], [Point(500 500)@2001-01-03, Point(600 600)@2001-01-04]}',
  stbox 'STBOX X((0,0),(1000,1000))') AS mvt ) AS t;
-- Sequences with step interpolation in one multipoint
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(500 500)@2001-01-03, Point(600 600)@2001-01-04]}',
  stbox 'STBOX X((0,0),(1000,1000))') AS mvt ) AS t;
-- Points on the border of the tile without buffer
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(1.02 1.02)@2001-01-02, Point(1.04 1.04)@2001-01-03]',
  stbox 'STBOX X((0,0),(1000,1000))', 256, 0) AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{Point(0 0)@2001-01-01, Point(1000 1000)@2001-01-02}',
  stbox 'STBOX X((0,0),(1000,1000))', 256, 0) AS mvt ) AS t;
-- A sequence open at its start snapped to one point, after another sequence
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{[Point(10 10)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00], (Point(20 20)@2001-01-01 00:00:10+00, Point(20.001 20)@2001-01-01 00:00:20+00]}',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{[Point(10 10)@2001-01-01 00:00:00+00, Point(10.001 10)@2001-01-01 00:00:10+00], (Point(20 20)@2001-01-01 00:00:10+00, Point(20.001 20)@2001-01-01 00:00:20+00]}',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{[Point(10 10)@2001-01-01 00:00:00+00], (Point(20 20)@2001-01-01 00:00:00+00, Point(20.001 20)@2001-01-01 00:00:20+00), [Point(60 60)@2001-01-01 00:00:20+00]}',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
-- A period that holds no microsecond
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{[Point(10 10)@2001-01-01 00:00:00+00], (Point(20 20)@2001-01-01 00:00:00+00, Point(20.001 20)@2001-01-01 00:00:00.000001+00)}',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '(Point(20 20)@2001-01-01 00:00:00+00, Point(20.001 20)@2001-01-01 00:00:00.000001+00)',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
-- Step interpolation leaving the tile, and open at its end
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00, Point(500 500)@2001-01-01 00:00:20+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00, Point(50 50)@2001-01-01 00:00:20+00)',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
-- The first of the consecutive instants at one position
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00, Point(50 50)@2001-01-01 00:00:20+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{Point(1 1)@2001-01-01 00:00:00+00, Point(1 1)@2001-01-01 00:00:10+00, Point(5 5)@2001-01-01 00:00:20+00, Point(5 5)@2001-01-01 00:00:30+00}',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
-- A point moving in Z alone
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(1 1 0)@2001-01-01 00:00:00+00, Point(1 1 90)@2001-01-01 00:00:10+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
-- A stop separates two lines with the synchronized distance and is lost with the spatial one
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00, Point(50 50)@2001-01-01 00:01:10+00, Point(100 0)@2001-01-01 00:01:20+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00, Point(50 50)@2001-01-01 00:01:10+00, Point(100 0)@2001-01-01 00:01:20+00]',
  stbox 'STBOX X((0,0),(100,100))', syncdist := false) AS mvt ) AS t;
-- A change of speed on a straight line
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(10 0)@2001-01-01 00:01:00+00, Point(100 0)@2001-01-01 00:01:30+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(10 0)@2001-01-01 00:01:00+00, Point(100 0)@2001-01-01 00:01:30+00]',
  stbox 'STBOX X((0,0),(100,100))', syncdist := false) AS mvt ) AS t;
-- A stop at the start and at the end, two stops in a row, a stop within one second, a stop alone
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(0 0)@2001-01-01 00:00:20+00, Point(50 50)@2001-01-01 00:00:30+00, Point(50 50)@2001-01-01 00:00:50+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00, Point(50 50)@2001-01-01 00:00:20+00, Point(60 50)@2001-01-01 00:00:21+00, Point(60 50)@2001-01-01 00:00:40+00, Point(100 0)@2001-01-01 00:00:50+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10.1+00, Point(50 50)@2001-01-01 00:00:10.9+00, Point(100 0)@2001-01-01 00:00:20+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(50 50)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:20+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
-- A stop outside the tile, one in the second sequence, one while the point moves in Z
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00, Point(50 50)@2001-01-01 00:01:10+00, Point(100 0)@2001-01-01 00:01:20+00]',
  stbox 'STBOX X((0,0),(40,40))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '{[Point(0 0)@2001-01-01 00:00:00+00, Point(50 50)@2001-01-01 00:00:10+00], [Point(50 60)@2001-01-01 00:00:20+00, Point(60 60)@2001-01-01 00:00:30+00, Point(60 60)@2001-01-01 00:00:50+00, Point(70 0)@2001-01-01 00:01:00+00]}',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;
SELECT ST_AsText((mvt).geom), (mvt).times
FROM (SELECT asMVTGeom(tgeompoint '[Point(0 0 0)@2001-01-01 00:00:00+00, Point(50 50 0)@2001-01-01 00:00:10+00, Point(50 50 9)@2001-01-01 00:00:20+00, Point(100 0 9)@2001-01-01 00:00:30+00]',
  stbox 'STBOX X((0,0),(100,100))') AS mvt ) AS t;

/* Errors */
SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01, Point(100 100)@2001-04-10]',
  stbox 'STBOX X((40,40),(40,40))');
SELECT asMVTGeom(tgeompoint '[Point(0 0)@2001-01-01, Point(100 100)@2001-04-10]',
  stbox 'STBOX X((40,40),(60,60))', 0);

-------------------------------------------------------------------------------
  -- Extended Kalman Filter (EKF) for tgeompoint

 -- 1) Stationary trajectory: no outliers, drop and fill identical
  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03]', 8, 5e-10, 5e-10, true));

  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(1 1)@2001-01-03]', 8, 5e-10, 5e-10, false));

  -- 2) Smooth linear motion: no outliers, straight 3-point line
  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 3)@2001-01-03]', 8, 5e-10, 5e-10, true));

  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 3)@2001-01-03]', 8, 5e-10, 5e-10, false));

  -- 3) Single large outlier in the middle
  -- drop=true  => middle instant removed   (2 instants)
  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(1 1)@2001-01-01, Point(50 50)@2001-01-02, Point(2 2)@2001-01-03]', 1e-5, 5e-10, 5e-10, true));

  -- drop=false => middle instant filled    (3 instants)
  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(1 1)@2001-01-01, Point(50 50)@2001-01-02, Point(2 2)@2001-01-03]', 1e-5, 5e-10, 5e-10, false));

  -- 4) Sequence set with outliers in both sequences
  -- In both modes the middle instants are treated as outliers. Fill-mode replaces them by predicted endpoints, but normalization removes the redundant middle instants, so drop and fill have only endpoints.
  SELECT asEWKT(extendedKalmanFilter(tgeompoint '{[Point(1 1)@2001-01-01, Point(50 50)@2001-01-02, Point(1 1)@2001-01-03],[Point(2 2)@2001-01-04, Point(50 50)@2001-01-05,Point(2 2)@2001-01-06]}', 1e-5, 5e-10, 5e-10, true));

  SELECT asEWKT(extendedKalmanFilter(tgeompoint '{[Point(1 1)@2001-01-01, Point(50 50)@2001-01-02, Point(1 1)@2001-01-03], [Point(2 2)@2001-01-04, Point(50 50)@2001-01-05, Point(2 2)@2001-01-06]}', 1e-5, 5e-10, 5e-10, false));

  -- 5) Extreme outlier in the middle
  -- Because the predicted value at the middle time is also (0 0), drop/fillfollow different branches but normalize to the same 2-instant result.
  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(0 0)@2001-01-01 00:00:00, Point(1000 0)@2001-01-01 00:00:10, Point(0 0)@2001-01-01 00:00:20]', 1.0, 0, 1, true));

  SELECT asEWKT(extendedKalmanFilter(tgeompoint '[Point(0 0)@2001-01-01 00:00:00, Point(1000 0)@2001-01-01 00:00:10, Point(0 0)@2001-01-01 00:00:20]', 1.0, 0, 1, false));

-------------------------------------------------------------------------------
-- Reachability filter

-- A teleport: the third report is 5 km away one second later at 100 m/s
SELECT asText(reachabilityFilter(tgeompoint '[Point(0 0)@2001-01-01 00:00:00, Point(10 0)@2001-01-01 00:00:01, Point(5000 0)@2001-01-01 00:00:02, Point(30 0)@2001-01-01 00:00:03]', 100));
SELECT asText(reachabilityFilter(tgeompoint '{Point(0 0)@2001-01-01 00:00:00, Point(10 0)@2001-01-01 00:00:01, Point(5000 0)@2001-01-01 00:00:02, Point(30 0)@2001-01-01 00:00:03}', 100));
SELECT asText(reachabilityFilter(tgeompoint '{[Point(0 0)@2001-01-01 00:00:00, Point(10 0)@2001-01-01 00:00:01], [Point(5000 0)@2001-01-01 00:00:02, Point(30 0)@2001-01-01 00:00:03]}', 100));
SELECT asText(reachabilityFilter(tgeompoint 'Point(1 1)@2001-01-01', 100));
SELECT asText(reachabilityFilter(tgeompoint '[Point(0 0 0)@2001-01-01 00:00:00, Point(0 0 10)@2001-01-01 00:00:01, Point(0 0 5000)@2001-01-01 00:00:02, Point(0 0 30)@2001-01-01 00:00:03]', 100));
-- The same teleport on the spheroid at 400 m/s: 0.001 degrees of longitude are about 70 m at this latitude
SELECT asText(reachabilityFilter(tgeogpoint '[Point(4.350 50.85)@2001-01-01 00:00:00, Point(4.351 50.85)@2001-01-01 00:00:01, Point(5.350 50.85)@2001-01-01 00:00:02, Point(4.353 50.85)@2001-01-01 00:00:03]', 400), 3);
SELECT asText(reachabilityFilter(tfloat '[1@2001-01-01 00:00:00, 2@2001-01-01 00:00:01, 1000@2001-01-01 00:00:02, 3@2001-01-01 00:00:03]', 5));
-- The seed is the earliest of the first eleven reports a majority of them can reach, so a first
-- report off the track is dropped; a discrete sequence keeps its twelve reports, which the
-- normalization of a linear one would merge
SELECT asText(reachabilityFilter(tgeompoint '{Point(5000 0)@2001-01-01 00:00:00, Point(10 0)@2001-01-01 00:00:01, Point(20 0)@2001-01-01 00:00:02, Point(30 0)@2001-01-01 00:00:03, Point(40 0)@2001-01-01 00:00:04, Point(50 0)@2001-01-01 00:00:05, Point(60 0)@2001-01-01 00:00:06, Point(70 0)@2001-01-01 00:00:07, Point(80 0)@2001-01-01 00:00:08, Point(90 0)@2001-01-01 00:00:09, Point(100 0)@2001-01-01 00:00:10, Point(110 0)@2001-01-01 00:00:11}', 100));
-- More than half of the reports unreachable from the one before: dropped whole
SELECT reachabilityFilter(tgeompoint '[Point(0 0)@2001-01-01 00:00:00, Point(5000 0)@2001-01-01 00:00:01, Point(0 0)@2001-01-01 00:00:02, Point(5000 0)@2001-01-01 00:00:03]', 100) IS NULL;

-- The aggregate walks the instants one at a time and answers what the function answers
SELECT asText(reachabilityFilterAgg(inst, 100 ORDER BY getTimestamp(inst)))
FROM unnest(instants(tgeompoint '{Point(5000 0)@2001-01-01 00:00:00, Point(10 0)@2001-01-01 00:00:01, Point(20 0)@2001-01-01 00:00:02, Point(30 0)@2001-01-01 00:00:03, Point(40 0)@2001-01-01 00:00:04, Point(50 0)@2001-01-01 00:00:05, Point(60 0)@2001-01-01 00:00:06, Point(70 0)@2001-01-01 00:00:07, Point(80 0)@2001-01-01 00:00:08, Point(90 0)@2001-01-01 00:00:09, Point(100 0)@2001-01-01 00:00:10, Point(5000 0)@2001-01-01 00:00:11, Point(120 0)@2001-01-01 00:00:12}')) AS inst;
SELECT asText(reachabilityFilterAgg(inst, 400 ORDER BY getTimestamp(inst)), 3)
FROM unnest(instants(tgeogpoint '{Point(4.350 50.85)@2001-01-01 00:00:00, Point(4.351 50.85)@2001-01-01 00:00:01, Point(5.350 50.85)@2001-01-01 00:00:02, Point(4.353 50.85)@2001-01-01 00:00:03}')) AS inst;
SELECT asText(reachabilityFilterAgg(inst, 5 ORDER BY getTimestamp(inst)))
FROM unnest(instants(tfloat '{1@2001-01-01 00:00:00, 2@2001-01-01 00:00:01, 1000@2001-01-01 00:00:02, 3@2001-01-01 00:00:03}')) AS inst;
SELECT reachabilityFilterAgg(inst, 100 ORDER BY getTimestamp(inst)) IS NULL
FROM unnest(instants(tgeompoint '{Point(0 0)@2001-01-01 00:00:00, Point(5000 0)@2001-01-01 00:00:01, Point(0 0)@2001-01-01 00:00:02, Point(5000 0)@2001-01-01 00:00:03}')) AS inst;
-- A report at the time of the report before is the same report, walked once
SELECT asText(reachabilityFilterAgg(inst, 100 ORDER BY getTimestamp(inst)))
FROM unnest(ARRAY[tgeompoint 'Point(0 0)@2001-01-01 00:00:00', tgeompoint 'Point(0 0)@2001-01-01 00:00:00', tgeompoint 'Point(10 0)@2001-01-01 00:00:01', tgeompoint 'Point(10 0)@2001-01-01 00:00:01']) AS inst;

/* Errors */
SELECT reachabilityFilterAgg(inst, 100 ORDER BY getTimestamp(inst) DESC)
FROM unnest(instants(tgeompoint '{Point(0 0)@2001-01-01, Point(1 1)@2001-01-02}')) AS inst;
SELECT reachabilityFilterAgg(temp, 100)
FROM (VALUES (tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]')) AS t(temp);
SELECT reachabilityFilter(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', 0);
SELECT reachabilityFilter(tgeompoint '[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02]', -1);

-------------------------------------------------------------------------------
-- Granularity modification with tsample and tprecision

SELECT asText(tsample(tgeompoint '[Point(1 1)@2001-01-01, Point(5 5)@2001-01-05]', interval '2 days', '2001-01-01'));
SELECT asText(tsample(tgeompoint '[Point(1 1)@2001-01-01, Point(5 5)@2001-01-05]', interval '2 days', '2001-01-01', 'linear'));
SELECT asText(tsample(tgeogpoint '[Point(1 1)@2001-01-01, Point(5 5)@2001-01-05]', interval '2 days', '2001-01-01'), 6);
-- A sample at the lower bound of a segment is the start value of the segment,
-- to the last bit, for a geography as for a geometry and a float, and for a
-- constant segment
WITH s(temp) AS (
  SELECT tgeogpoint '[Point(1 1)@2001-01-01, Point(5 5)@2001-01-05]' UNION ALL
  SELECT tgeogpoint '[Point(4.35 50.85)@2001-01-01, Point(4.41 50.83)@2001-01-05]' UNION ALL
  SELECT tgeogpoint '[Point(4.35 50.85)@2001-01-01, Point(4.35 50.85)@2001-01-05]' )
SELECT asText(startValue(tsample(temp, interval '2 days', '2001-01-01')), 17),
  asEWKB(startValue(tsample(temp, interval '2 days', '2001-01-01'))) =
    asEWKB(startValue(temp))
FROM s;
WITH s(temp) AS (
  SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(5 5)@2001-01-05]' UNION ALL
  SELECT tgeompoint '[Point(4.35 50.85)@2001-01-01, Point(4.41 50.83)@2001-01-05]' )
SELECT asText(startValue(tsample(temp, interval '2 days', '2001-01-01')), 17),
  asEWKB(startValue(tsample(temp, interval '2 days', '2001-01-01'))) =
    asEWKB(startValue(temp))
FROM s;
SELECT startValue(tsample(tfloat '[0.1@2001-01-01, 0.7@2001-01-05]',
  interval '2 days', '2001-01-01')) = 0.1;

SELECT asText(tprecision(tgeompoint '[Point(1 1)@2001-01-01, Point(5 5)@2001-01-05]', interval '2 days', '2001-01-01'));
SELECT asText(tprecision(tgeogpoint '[Point(1 1)@2001-01-01, Point(5 5)@2001-01-05]', interval '2 days', '2001-01-01'), 6);
-- A step sequence generates an end-of-bin instant whose base value is passed by
-- reference, which every bin after the first reads
SELECT asText(tprecision(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 3)@2001-01-03, Point(4 4)@2001-01-04, Point(5 5)@2001-01-05]', interval '1 day', '2001-01-01'));

-------------------------------------------------------------------------------
