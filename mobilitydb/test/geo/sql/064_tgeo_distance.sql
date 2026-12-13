-------------------------------------------------------------------------------

-- NULL
SELECT round(tgeometry '[Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]' <-> tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04}', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]}' <-> tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04}', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],(Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]}' <-> tgeometry '(Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],(Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]}' <-> tgeometry '{(Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]}', 6);

-- Generic geometries
SELECT round(geometry 'Linestring(1 1,2 2)' <-> tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]' <-> geometry 'Linestring(1 1,2 2)', 6);

/* Errors */
SELECT round(geometry 'srid=5676;Point(2 2)' <-> tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 6);
SELECT round(geometry 'Point(2 2 2)' <-> tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]' <-> geometry 'srid=5676;Point(2 2)', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]' <-> geometry 'Point(2 2 2)', 6);
SELECT round(tgeometry 'SRID=5676;[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]' <-> tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 6);
SELECT round(tgeometry '[Point(1 1 1)@2001-01-01, Point(3 3 3)@2001-01-03]' <-> tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 6);


SELECT round(geometry 'Point(1 1)' <-> tgeometry 'Point(2 2)@2001-01-01', 6);
SELECT round(geometry 'Point(1 1)' <-> tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}', 6);
SELECT round(geometry 'Point(1 1)' <-> tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', 6);
SELECT round(geometry 'Point(2 2)' <-> tgeometry '[Point(1 1)@2001-01-01, Point(3 3)@2001-01-03]', 6);
SELECT round(geometry 'Point(1 1)' <-> tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 6);

SELECT round(geometry 'Point empty' <-> tgeometry 'Point(2 2)@2001-01-01', 6);
SELECT round(geometry 'Point empty' <-> tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}', 6);
SELECT round(geometry 'Point empty' <-> tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', 6);
SELECT round(geometry 'Point empty' <-> tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 6);

SELECT round(geometry 'Point(1 1 1)' <-> tgeometry 'Point(2 2 2)@2001-01-01', 6);
SELECT round(geometry 'Point(1 1 1)' <-> tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}', 6);
SELECT round(geometry 'Point(1 1 1)' <-> tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]', 6);
SELECT round(geometry 'Point(1 1 1)' <-> tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 6);

SELECT round(geometry 'Point Z empty' <-> tgeometry 'Point(2 2 2)@2001-01-01', 6);
SELECT round(geometry 'Point Z empty' <-> tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}', 6);
SELECT round(geometry 'Point Z empty' <-> tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]', 6);
SELECT round(geometry 'Point Z empty' <-> tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 6);

SELECT round(geography 'Point(-90 0)' <-> tgeography 'Point(0 -90)@2001-01-01', 6);
SELECT round(geography 'Point(-90 0)' <-> tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}', 6);
SELECT round(geography 'Point(-90 0)' <-> tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]', 6);
SELECT round(geography 'Point(-90 0)' <-> tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', 6);

SELECT round(geography 'Point empty' <-> tgeography 'Point(0 -90)@2001-01-01', 6);
SELECT round(geography 'Point empty' <-> tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}', 6);
SELECT round(geography 'Point empty' <-> tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]', 6);
SELECT round(geography 'Point empty' <-> tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', 6);

SELECT round(geography 'Point(-90 0 100)' <-> tgeography 'Point(0 -90 100)@2001-01-01', 6);
SELECT round(geography 'Point(-90 0 100)' <-> tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}', 6);
SELECT round(geography 'Point(-90 0 100)' <-> tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]', 6);
SELECT round(geography 'Point(-90 0 100)' <-> tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', 6);

SELECT round(geography 'Point Z empty' <-> tgeography 'Point(0 -90 100)@2001-01-01', 6);
SELECT round(geography 'Point Z empty' <-> tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}', 6);
SELECT round(geography 'Point Z empty' <-> tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]', 6);
SELECT round(geography 'Point Z empty' <-> tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', 6);

SELECT round(tgeometry 'Point(1 1)@2001-01-01' <-> geometry 'Point(1 1)', 6);
SELECT round(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <-> geometry 'Point(1 1)', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <-> geometry 'Point(1 1)', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <-> geometry 'Point(1 1)', 6);

SELECT round(tgeometry 'Point(1 1)@2001-01-01' <-> geometry 'Point empty', 6);
SELECT round(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <-> geometry 'Point empty', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <-> geometry 'Point empty', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <-> geometry 'Point empty', 6);

SELECT round(tgeometry 'Point(1 1 1)@2001-01-01' <-> geometry 'Point(1 1 1)', 6);
SELECT round(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <-> geometry 'Point(1 1 1)', 6);
SELECT round(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <-> geometry 'Point(1 1 1)', 6);
SELECT round(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <-> geometry 'Point(1 1 1)', 6);

SELECT round(tgeometry 'Point(1 1 1)@2001-01-01' <-> geometry 'Point Z empty', 6);
SELECT round(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <-> geometry 'Point Z empty', 6);
SELECT round(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <-> geometry 'Point Z empty', 6);
SELECT round(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <-> geometry 'Point Z empty', 6);

SELECT round(tgeography 'Point(-90 0)@2001-01-01' <-> geography 'Point(-90 0)', 6);
SELECT round(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' <-> geography 'Point(-90 0)', 6);
SELECT round(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' <-> geography 'Point(-90 0)', 6);
SELECT round(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' <-> geography 'Point(-90 0)', 6);

SELECT round(tgeography 'Point(-90 0)@2001-01-01' <-> geography 'Point empty', 6);
SELECT round(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' <-> geography 'Point empty', 6);
SELECT round(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' <-> geography 'Point empty', 6);
SELECT round(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' <-> geography 'Point empty', 6);

SELECT round(tgeography 'Point(-90 0 100)@2001-01-01' <-> geography 'Point(-90 0 100)', 6);
SELECT round(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' <-> geography 'Point(-90 0 100)', 6);
SELECT round(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' <-> geography 'Point(-90 0 100)', 6);
SELECT round(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' <-> geography 'Point(-90 0 100)', 6);

SELECT round(tgeography 'Point(-90 0 100)@2001-01-01' <-> geography 'Point Z empty', 6);
SELECT round(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' <-> geography 'Point Z empty', 6);
SELECT round(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' <-> geography 'Point Z empty', 6);
SELECT round(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' <-> geography 'Point Z empty', 6);

SELECT round(tgeometry 'Point(1 1)@2001-01-01' <-> tgeometry 'Point(2 2)@2001-01-01', 6);
SELECT round(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <-> tgeometry 'Point(2 2)@2001-01-01', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <-> tgeometry 'Point(2 2)@2001-01-01', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <-> tgeometry 'Point(2 2)@2001-01-01', 6);
SELECT round(tgeometry 'Point(1 1)@2001-01-01' <-> tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}', 6);
SELECT round(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <-> tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <-> tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <-> tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}', 6);
SELECT round(tgeometry 'Point(1 1)@2001-01-01' <-> tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', 6);
SELECT round(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <-> tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <-> tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <-> tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]', 6);
SELECT round(tgeometry 'Point(1 1)@2001-01-01' <-> tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 6);
SELECT round(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <-> tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 6);
SELECT round(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <-> tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 6);
SELECT round(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <-> tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 6);

SELECT round(tgeometry 'Point(1 1 1)@2001-01-01' <-> tgeometry 'Point(2 2 2)@2001-01-01', 6);
SELECT round(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <-> tgeometry 'Point(2 2 2)@2001-01-01', 6);
SELECT round(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <-> tgeometry 'Point(2 2 2)@2001-01-01', 6);
SELECT round(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <-> tgeometry 'Point(2 2 2)@2001-01-01', 6);
SELECT round(tgeometry 'Point(1 1 1)@2001-01-01' <-> tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}', 6);
SELECT round(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <-> tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}', 6);
SELECT round(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <-> tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}', 6);
SELECT round(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <-> tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}', 6);
SELECT round(tgeometry 'Point(1 1 1)@2001-01-01' <-> tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]', 6);
SELECT round(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <-> tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]', 6);
SELECT round(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <-> tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]', 6);
SELECT round(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <-> tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]', 6);
SELECT round(tgeometry 'Point(1 1 1)@2001-01-01' <-> tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 6);
SELECT round(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <-> tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 6);
SELECT round(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <-> tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 6);
SELECT round(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <-> tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', 6);

SELECT round(tgeography 'Point(-90 0)@2001-01-01' <-> tgeography 'Point(0 -90)@2001-01-01', 6);
SELECT round(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' <-> tgeography 'Point(0 -90)@2001-01-01', 6);
SELECT round(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' <-> tgeography 'Point(0 -90)@2001-01-01', 6);
SELECT round(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' <-> tgeography 'Point(0 -90)@2001-01-01', 6);
SELECT round(tgeography 'Point(-90 0)@2001-01-01' <-> tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}', 6);
SELECT round(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' <-> tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}', 6);
SELECT round(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' <-> tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}', 6);
SELECT round(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' <-> tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}', 6);
SELECT round(tgeography 'Point(-90 0)@2001-01-01' <-> tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]', 6);
SELECT round(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' <-> tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]', 6);
SELECT round(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' <-> tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]', 6);
SELECT round(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' <-> tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]', 6);
SELECT round(tgeography 'Point(-90 0)@2001-01-01' <-> tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', 6);
SELECT round(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' <-> tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', 6);
SELECT round(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' <-> tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', 6);
SELECT round(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' <-> tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', 6);

SELECT round(tgeography 'Point(-90 0 100)@2001-01-01' <-> tgeography 'Point(0 -90 100)@2001-01-01', 6);
SELECT round(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' <-> tgeography 'Point(0 -90 100)@2001-01-01', 6);
SELECT round(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' <-> tgeography 'Point(0 -90 100)@2001-01-01', 6);
SELECT round(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' <-> tgeography 'Point(0 -90 100)@2001-01-01', 6);
SELECT round(tgeography 'Point(-90 0 100)@2001-01-01' <-> tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}', 6);
SELECT round(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' <-> tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}', 6);
SELECT round(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' <-> tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}', 6);
SELECT round(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' <-> tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}', 6);
SELECT round(tgeography 'Point(-90 0 100)@2001-01-01' <-> tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]', 6);
SELECT round(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' <-> tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]', 6);
SELECT round(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' <-> tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]', 6);
SELECT round(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' <-> tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]', 6);
SELECT round(tgeography 'Point(-90 0 100)@2001-01-01' <-> tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', 6);
SELECT round(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' <-> tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', 6);
SELECT round(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' <-> tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', 6);
SELECT round(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' <-> tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', 6);

-------------------------------------------------------------------------------

SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));
SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));

SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]', geometry 'Linestring(1 1,3 3)'));

SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0)@2001-01-01', geography 'Linestring(90 0,0 60)'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', geography 'Linestring(90 0,0 60)'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', geography 'Linestring(90 0,0 60)'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', geography 'Linestring(90 0,0 60)'),6));
SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0)@2001-01-01', geography 'Linestring empty'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', geography 'Linestring empty'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', geography 'Linestring empty'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', geography 'Linestring empty'),6));

SELECT asText(NearestApproachInstant(geometry 'Linestring(0 0,3 3)', tgeometry 'Point(1 1)@2001-01-01'));
SELECT asText(NearestApproachInstant(geometry 'Linestring(0 0,3 3)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asText(NearestApproachInstant(geometry 'Linestring(0 0,3 3)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asText(NearestApproachInstant(geometry 'Linestring(0 0,3 3)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));

SELECT asText(NearestApproachInstant(geometry 'Linestring empty', tgeometry 'Point(1 1)@2001-01-01'));
SELECT asText(NearestApproachInstant(geometry 'Linestring empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asText(NearestApproachInstant(geometry 'Linestring empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asText(NearestApproachInstant(geometry 'Linestring empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));

SELECT asText(NearestApproachInstant(geography 'Linestring(90 0,0 60)', tgeography 'Point(-90 0)@2001-01-01'));
SELECT asText(NearestApproachInstant(geography 'Linestring(90 0,0 60)', tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}'));
SELECT asText(NearestApproachInstant(geography 'Linestring(90 0,0 60)', tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]'));
SELECT asText(NearestApproachInstant(geography 'Linestring(90 0,0 60)', tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'));

SELECT asText(NearestApproachInstant(geography 'Linestring empty', tgeography 'Point(-90 0)@2001-01-01'));
SELECT asText(NearestApproachInstant(geography 'Linestring empty', tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}'));
SELECT asText(NearestApproachInstant(geography 'Linestring empty', tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]'));
SELECT asText(NearestApproachInstant(geography 'Linestring empty', tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'));

SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry 'Point(2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry 'Point(2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry 'Point(2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));

SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeometry '[Point(3 3)@2001-01-01, Point(2 2)@2001-01-02]'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02], (Point(1 1)@2001-01-03, Point(0 0)@2001-01-04]}', tgeometry '[Point(3 3)@2001-01-01, Point(3 3)@2001-01-02, Point(2 2)@2001-01-03, Point(3 3)@2001-01-04]'));

SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT asText(NearestApproachInstant(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
SELECT asText(NearestApproachInstant(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
SELECT asText(NearestApproachInstant(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
SELECT asText(NearestApproachInstant(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));

SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0)@2001-01-01', tgeography 'Point(0 -90)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography 'Point(0 -90)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography 'Point(0 -90)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography 'Point(0 -90)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0)@2001-01-01', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0)@2001-01-01', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-03]', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0)@2001-01-01', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-03]', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'),6));

SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0 100)@2001-01-01', tgeography 'Point(0 -90 100)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography 'Point(0 -90 100)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography 'Point(0 -90 100)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography 'Point(0 -90 100)@2001-01-01'),6));
SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'),6));
SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-03]', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'),6));
SELECT asText(round(NearestApproachInstant(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-03]', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'),6));
SELECT asText(round(NearestApproachInstant(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'),6));

/* Errors */
SELECT NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Linestring(1 1,2 2)');
SELECT NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1 1,2 2 2)');
SELECT NearestApproachInstant(geometry 'SRID=5676;Linestring(1 1,2 2)', tgeometry 'Point(1 1)@2001-01-01');
SELECT NearestApproachInstant(geometry 'Linestring(1 1 1,2 2 2)', tgeometry 'Point(1 1)@2001-01-01');
SELECT NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'SRID=5676;Point(1 1)@2001-01-01');
SELECT NearestApproachInstant(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(1 1 1)@2001-01-01');

--------------------------------------------------------

SELECT round(NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'), 6);

SELECT round(NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring empty'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring empty'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'), 6);

SELECT round(NearestApproachDistance(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Linestring(0 0 0,3 3 3)'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring(0 0 0,3 3 3)'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring(0 0 0,3 3 3)'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring(0 0 0,3 3 3)'), 6);

SELECT round(NearestApproachDistance(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Linestring Z empty'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring Z empty'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring Z empty'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring Z empty'), 6);

SELECT round(NearestApproachDistance(tgeography 'Point(-90 0)@2001-01-01', geography 'Linestring(90 0,0 60)'), 0);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', geography 'Linestring(90 0,0 60)'), 0);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', geography 'Linestring(90 0,0 60)'), 0);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', geography 'Linestring(90 0,0 60)'), 0);

SELECT round(NearestApproachDistance(tgeography 'Point(-90 0)@2001-01-01', geography 'Linestring empty'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', geography 'Linestring empty'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', geography 'Linestring empty'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', geography 'Linestring empty'), 6);

SELECT round(NearestApproachDistance(tgeography 'Point(-90 0 100)@2001-01-01', geography 'Linestring(90 0 0,0 90 100)'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', geography 'Linestring(90 0 0,0 90 100)'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', geography 'Linestring(90 0 0,0 90 100)'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', geography 'Linestring(90 0 0,0 90 100)'), 6);

SELECT round(NearestApproachDistance(tgeography 'Point(-90 0 100)@2001-01-01', geography 'Linestring Z empty'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', geography 'Linestring Z empty'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', geography 'Linestring Z empty'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', geography 'Linestring Z empty'), 6);

SELECT round(NearestApproachDistance(geometry 'Linestring(0 0,3 3)', tgeometry 'Point(1 1)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring(0 0,3 3)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring(0 0,3 3)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring(0 0,3 3)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(geometry 'Linestring empty', tgeometry 'Point(1 1)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(geometry 'Linestring(0 0 0,3 3 3)', tgeometry 'Point(1 1 1)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring(0 0 0,3 3 3)', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring(0 0 0,3 3 3)', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring(0 0 0,3 3 3)', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(geometry 'Linestring Z empty', tgeometry 'Point(1 1 1)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring Z empty', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring Z empty', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(geometry 'Linestring Z empty', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(geography 'Linestring(90 0,0 60)', tgeography 'Point(-90 0)@2001-01-01'), 0);
SELECT round(NearestApproachDistance(geography 'Linestring(90 0,0 60)', tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}'), 0);
SELECT round(NearestApproachDistance(geography 'Linestring(90 0,0 60)', tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]'), 0);
SELECT round(NearestApproachDistance(geography 'Linestring(90 0,0 60)', tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 0);

SELECT round(NearestApproachDistance(geography 'Linestring empty', tgeography 'Point(-90 0)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring empty', tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring empty', tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring empty', tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(geography 'Linestring(90 0 0,0 90 100)', tgeography 'Point(-90 0 100)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring(90 0 0,0 90 100)', tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring(90 0 0,0 90 100)', tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring(90 0 0,0 90 100)', tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(geography 'Linestring Z empty', tgeography 'Point(-90 0 100)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring Z empty', tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring Z empty', tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(geography 'Linestring Z empty', tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(tgeography 'Point(-90 0)@2001-01-01', tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography 'Point(-90 0)@2001-01-01', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography 'Point(-90 0)@2001-01-01', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography 'Point(-90 0)@2001-01-01', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);

SELECT round(NearestApproachDistance(tgeography 'Point(-90 0 100)@2001-01-01', tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round(NearestApproachDistance(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round(NearestApproachDistance(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round(NearestApproachDistance(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);
SELECT round(NearestApproachDistance(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);

SELECT round((stbox 'STBOX XT(((0,0),(1,1)),[2001-01-01,2001-01-02])' |=| stbox 'STBOX XT(((2,2),(2,3)),[2001-01-01,2001-01-02])'), 6);
SELECT round((stbox 'STBOX XT(((0,0),(1,1)),[2001-01-01,2001-01-02])' |=| stbox 'STBOX XT(((2,2),(3,3)),[2001-01-03,2001-01-04])'), 6);
SELECT round((stbox 'GEODSTBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' |=| stbox 'GEODSTBOX ZT(((2,2,2),(3,3,3)),[2001-01-01,2001-01-02])'), 6);
-- 3D
SELECT round((stbox 'STBOX ZT(((0,0,0),(1,1,1)),[2001-01-01,2001-01-02])' |=| stbox 'STBOX ZT(((2,2,2),(3,3,3)),[2001-01-01,2001-01-02])'), 6);
-- 3D boxes sharing their footprint but separated in Z
SELECT round((stbox 'STBOX ZT(((0,0,0),(1,1,1)),[2001-01-01,2001-01-02])' |=| stbox 'STBOX ZT(((0,0,10),(1,1,11)),[2001-01-01,2001-01-02])'), 6);
SELECT round((stbox 'STBOX Z((0,0,0),(1,1,1))' |=| stbox 'STBOX Z((0,0,10),(1,1,11))'), 6);

SELECT round((stbox 'STBOX XT(((1,1),(1,1)),[2001-01-01,2001-01-02])' |=| geometry 'Point empty'), 6);
SELECT round((stbox 'STBOX XT(((1,1),(1,1)),[2001-01-01,2001-01-02])' |=| geometry 'Point(0 0)'), 6);
SELECT round((stbox 'STBOX ZT(((1,1,1),(1,1,1)),[2001-01-01,2001-01-02])' |=| geometry 'Point (0 0 0)'), 6);

SELECT round((geometry 'Point empty' |=| stbox 'STBOX XT(((1,1),(1,1)),[2001-01-01,2001-01-02])'), 6);
SELECT round((geometry 'Point(0 0)' |=| stbox 'STBOX XT(((1,1),(1,1)),[2001-01-01,2001-01-02])'), 6);
SELECT round((geometry 'Point (0 0 0)' |=| stbox 'STBOX ZT(((1,1,1),(1,1,1)),[2001-01-01,2001-01-02])'), 6);

/* Errors */
SELECT round((stbox 'STBOX XT(((1,1),(1,1)),[2001-01-01,2001-01-02])' |=| geometry 'SRID=5676;Point(0 0)'), 6);
SELECT round((stbox 'STBOX XT(((1,1),(1,1)),[2001-01-01,2001-01-02])' |=| geometry 'Point(0 0 0)'), 6);
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' |=| stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT round((stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])' |=| geography 'Point(0 0)'), 3);

SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| stbox 'STBOX XT(((2,2),(2,2)),[2001-01-01,2001-01-02])'), 6);
SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| stbox 'STBOX XT(((2,2),(2,2)),[2001-01-02,2001-01-03])'), 6);

/* Errors */
SELECT round((tgeometry 'Point(1 1 1)@2001-01-01' |=| stbox 'STBOX XT(((2,2),(2,2)),[2001-01-01,2001-01-02])'), 6);
SELECT round((tgeography 'Point(1 1)@2001-01-01' |=| stbox 'GEODSTBOX ZT(((2,2,2),(2,2,2)),[2001-01-01,2001-01-02])'), 3);

SELECT round((stbox 'STBOX XT(((2,2),(2,2)),[2001-01-01,2001-01-02])' |=| tgeometry 'Point(1 1)@2001-01-01' ), 6);
SELECT round((stbox 'STBOX XT(((2,2),(2,2)),[2001-01-02,2001-01-03])' |=| tgeometry 'Point(1 1)@2001-01-01' ), 6);

SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| geometry 'Linestring(0 0,3 3)'), 6);
SELECT round((tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' |=| geometry 'Linestring(0 0,3 3)'), 6);
SELECT round((tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' |=| geometry 'Linestring(0 0,3 3)'), 6);
SELECT round((tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' |=| geometry 'Linestring(0 0,3 3)'), 6);

SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| geometry 'Linestring empty'), 6);
SELECT round((tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' |=| geometry 'Linestring empty'), 6);
SELECT round((tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' |=| geometry 'Linestring empty'), 6);
SELECT round((tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' |=| geometry 'Linestring empty'), 6);

SELECT round((tgeometry 'Point(1 1 1)@2001-01-01' |=| geometry 'Linestring(0 0 0,3 3 3)'), 6);
SELECT round((tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' |=| geometry 'Linestring(0 0 0,3 3 3)'), 6);
SELECT round((tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' |=| geometry 'Linestring(0 0 0,3 3 3)'), 6);
SELECT round((tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' |=| geometry 'Linestring(0 0 0,3 3 3)'), 6);

SELECT round((tgeometry 'Point(1 1 1)@2001-01-01' |=| geometry 'Linestring Z empty'), 6);
SELECT round((tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' |=| geometry 'Linestring Z empty'), 6);
SELECT round((tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' |=| geometry 'Linestring Z empty'), 6);
SELECT round((tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' |=| geometry 'Linestring Z empty'), 6);

SELECT round((tgeography 'Point(-90 0)@2001-01-01' |=| geography 'Linestring(90 0,0 60)'), 0);
SELECT round((tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' |=| geography 'Linestring(90 0,0 60)'), 0);
SELECT round((tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' |=| geography 'Linestring(90 0,0 60)'), 0);
SELECT round((tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' |=| geography 'Linestring(90 0,0 60)'), 0);

SELECT round((tgeography 'Point(-90 0)@2001-01-01' |=| geography 'Linestring empty'), 6);
SELECT round((tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' |=| geography 'Linestring empty'), 6);
SELECT round((tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' |=| geography 'Linestring empty'), 6);
SELECT round((tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' |=| geography 'Linestring empty'), 6);

SELECT round((tgeography 'Point(-90 0 100)@2001-01-01' |=| geography 'Linestring(90 0 0,0 90 100)'), 6);
SELECT round((tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' |=| geography 'Linestring(90 0 0,0 90 100)'), 6);
SELECT round((tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' |=| geography 'Linestring(90 0 0,0 90 100)'), 6);
SELECT round((tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' |=| geography 'Linestring(90 0 0,0 90 100)'), 6);

SELECT round((tgeography 'Point(-90 0 100)@2001-01-01' |=| geography 'Linestring Z empty'), 6);
SELECT round((tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' |=| geography 'Linestring Z empty'), 6);
SELECT round((tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' |=| geography 'Linestring Z empty'), 6);
SELECT round((tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' |=| geography 'Linestring Z empty'), 6);

SELECT round((geometry 'Linestring(0 0,3 3)' |=| tgeometry 'Point(1 1)@2001-01-01'), 6);
SELECT round((geometry 'Linestring(0 0,3 3)' |=| tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round((geometry 'Linestring(0 0,3 3)' |=| tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round((geometry 'Linestring(0 0,3 3)' |=| tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);

SELECT round((geometry 'Linestring empty' |=| tgeometry 'Point(1 1)@2001-01-01'), 6);
SELECT round((geometry 'Linestring empty' |=| tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'), 6);
SELECT round((geometry 'Linestring empty' |=| tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'), 6);
SELECT round((geometry 'Linestring empty' |=| tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);

SELECT round((geometry 'Linestring(0 0 0,3 3 3)' |=| tgeometry 'Point(1 1 1)@2001-01-01'), 6);
SELECT round((geometry 'Linestring(0 0 0,3 3 3)' |=| tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'), 6);
SELECT round((geometry 'Linestring(0 0 0,3 3 3)' |=| tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round((geometry 'Linestring(0 0 0,3 3 3)' |=| tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);

SELECT round((geometry 'Linestring Z empty' |=| tgeometry 'Point(1 1 1)@2001-01-01'), 6);
SELECT round((geometry 'Linestring Z empty' |=| tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'), 6);
SELECT round((geometry 'Linestring Z empty' |=| tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'), 6);
SELECT round((geometry 'Linestring Z empty' |=| tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);

SELECT round((geography 'Linestring(90 0,0 60)' |=| tgeography 'Point(-90 0)@2001-01-01'), 0);
SELECT round((geography 'Linestring(90 0,0 60)' |=| tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}'), 0);
SELECT round((geography 'Linestring(90 0,0 60)' |=| tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]'), 0);
SELECT round((geography 'Linestring(90 0,0 60)' |=| tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 0);

SELECT round((geography 'Linestring empty' |=| tgeography 'Point(-90 0)@2001-01-01'), 6);
SELECT round((geography 'Linestring empty' |=| tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}'), 6);
SELECT round((geography 'Linestring empty' |=| tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]'), 6);
SELECT round((geography 'Linestring empty' |=| tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);

SELECT round((geography 'Linestring(90 0 0,0 90 100)' |=| tgeography 'Point(-90 0 100)@2001-01-01'), 6);
SELECT round((geography 'Linestring(90 0 0,0 90 100)' |=| tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}'), 6);
SELECT round((geography 'Linestring(90 0 0,0 90 100)' |=| tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]'), 6);
SELECT round((geography 'Linestring(90 0 0,0 90 100)' |=| tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);

SELECT round((geography 'Linestring Z empty' |=| tgeography 'Point(-90 0 100)@2001-01-01'), 6);
SELECT round((geography 'Linestring Z empty' |=| tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}'), 6);
SELECT round((geography 'Linestring Z empty' |=| tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]'), 6);
SELECT round((geography 'Linestring Z empty' |=| tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);

SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round((tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' |=| tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round((tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' |=| tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round((tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' |=| tgeometry 'Point(2 2)@2001-01-01'), 6);
SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round((tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' |=| tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round((tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' |=| tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round((tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' |=| tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'), 6);
SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round((tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' |=| tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round((tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' |=| tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round((tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' |=| tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'), 6);
SELECT round((tgeometry 'Point(1 1)@2001-01-01' |=| tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round((tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' |=| tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round((tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' |=| tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);
SELECT round((tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' |=| tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'), 6);

SELECT round((tgeometry 'Point(1 1 1)@2001-01-01' |=| tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round((tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' |=| tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round((tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' |=| tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round((tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' |=| tgeometry 'Point(2 2 2)@2001-01-01'), 6);
SELECT round((tgeometry 'Point(1 1 1)@2001-01-01' |=| tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round((tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' |=| tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round((tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' |=| tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round((tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' |=| tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'), 6);
SELECT round((tgeometry 'Point(1 1 1)@2001-01-01' |=| tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round((tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' |=| tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round((tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' |=| tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round((tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' |=| tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'), 6);
SELECT round((tgeometry 'Point(1 1 1)@2001-01-01' |=| tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round((tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' |=| tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round((tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' |=| tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);
SELECT round((tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' |=| tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'), 6);

SELECT round((tgeography 'Point(-90 0)@2001-01-01' |=| tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round((tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' |=| tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round((tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' |=| tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round((tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' |=| tgeography 'Point(0 -90)@2001-01-01'), 6);
SELECT round((tgeography 'Point(-90 0)@2001-01-01' |=| tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round((tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' |=| tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round((tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' |=| tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round((tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' |=| tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}'), 6);
SELECT round((tgeography 'Point(-90 0)@2001-01-01' |=| tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round((tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' |=| tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round((tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' |=| tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round((tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' |=| tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]'), 6);
SELECT round((tgeography 'Point(-90 0)@2001-01-01' |=| tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);
SELECT round((tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}' |=| tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);
SELECT round((tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]' |=| tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);
SELECT round((tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}' |=| tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 6);

SELECT round((tgeography 'Point(-90 0 100)@2001-01-01' |=| tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round((tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' |=| tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round((tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' |=| tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round((tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' |=| tgeography 'Point(0 -90 100)@2001-01-01'), 6);
SELECT round((tgeography 'Point(-90 0 100)@2001-01-01' |=| tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round((tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' |=| tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round((tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' |=| tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round((tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' |=| tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}'), 6);
SELECT round((tgeography 'Point(-90 0 100)@2001-01-01' |=| tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round((tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' |=| tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round((tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' |=| tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round((tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' |=| tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]'), 6);
SELECT round((tgeography 'Point(-90 0 100)@2001-01-01' |=| tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);
SELECT round((tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}' |=| tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);
SELECT round((tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]' |=| tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);
SELECT round((tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}' |=| tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}'), 6);

/* Errors */
SELECT NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Linestring(1 1,2 2)');
SELECT NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1 1,2 2 2)');
SELECT NearestApproachDistance(geometry 'SRID=5676;Linestring(1 1,2 2)', tgeometry 'Point(1 1)@2001-01-01');
SELECT NearestApproachDistance(geometry 'Linestring(1 1 1,2 2 2)', tgeometry 'Point(1 1)@2001-01-01');
SELECT NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'SRID=5676;Point(1 1)@2001-01-01');
SELECT NearestApproachDistance(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(1 1 1)@2001-01-01');

--------------------------------------------------------

SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(0 0,3 3)'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring(0 0,3 3)'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring(0 0,3 3)'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring(0 0,3 3)'));

SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring empty'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Linestring empty'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Linestring empty'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Linestring empty'));

SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Linestring(0 0 0,3 3 3)'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring(0 0 0,3 3 3)'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring(0 0 0,3 3 3)'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring(0 0 0,3 3 3)'));

SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1 1)@2001-01-01', geometry 'Linestring Z empty'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', geometry 'Linestring Z empty'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', geometry 'Linestring Z empty'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', geometry 'Linestring Z empty'));

SELECT ST_AsTexT(shortestLine(tgeography 'Point(-90 0)@2001-01-01', geography 'Linestring(90 0,0 60)'), 1);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', geography 'Linestring(90 0,0 60)')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', geography 'Linestring(90 0,0 60)')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', geography 'Linestring(90 0,0 60)')), 6);

SELECT ST_AsTexT(shortestLine(tgeography 'Point(-90 0)@2001-01-01', geography 'Linestring empty'));
SELECT ST_AsTexT(shortestLine(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', geography 'Linestring empty'));
SELECT ST_AsTexT(shortestLine(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', geography 'Linestring empty'));
SELECT ST_AsTexT(shortestLine(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', geography 'Linestring empty'));

SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0,3 3)', tgeometry 'Point(1 1)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0,3 3)', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0,3 3)', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0,3 3)', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));

SELECT ST_AsTexT(shortestLine(geometry 'Linestring empty', tgeometry 'Point(1 1)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring empty', tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring empty', tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring empty', tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));

SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0 0,3 3 3)', tgeometry 'Point(1 1 1)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0 0,3 3 3)', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0 0,3 3 3)', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring(0 0 0,3 3 3)', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));

SELECT ST_AsTexT(shortestLine(geometry 'Linestring Z empty', tgeometry 'Point(1 1 1)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring Z empty', tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring Z empty', tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(geometry 'Linestring Z empty', tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));

SELECT ST_AsTexT(shortestLine(geography 'Linestring(90 0,0 60)', tgeography 'Point(-90 0)@2001-01-01'), 1);
SELECT ST_AsTexT(round(shortestLine(geography 'Linestring(90 0,0 60)', tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(geography 'Linestring(90 0,0 60)', tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(geography 'Linestring(90 0,0 60)', tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}')), 6);

SELECT ST_AsTexT(shortestLine(geography 'Linestring empty', tgeography 'Point(-90 0)@2001-01-01'), 1);
SELECT ST_AsTexT(shortestLine(geography 'Linestring empty', tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}'), 1);
SELECT ST_AsTexT(shortestLine(geography 'Linestring empty', tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]'), 1);
SELECT ST_AsTexT(shortestLine(geography 'Linestring empty', tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}'), 1);

SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry 'Point(2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry 'Point(2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry 'Point(2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1)@2001-01-01', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1)@2001-01-01', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeometry '{[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));

SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry 'Point(2 2 2)@2001-01-01'));
SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03}'));
SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03]'));
SELECT ST_AsTexT(shortestLine(tgeometry 'Point(1 1 1)@2001-01-01', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
SELECT ST_AsTexT(shortestLine(tgeometry '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));
SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeometry '{[Point(2 2 2)@2001-01-01, Point(1 1 1)@2001-01-02, Point(2 2 2)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}'));

SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0)@2001-01-01', tgeography 'Point(0 -90)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography 'Point(0 -90)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography 'Point(0 -90)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography 'Point(0 -90)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0)@2001-01-01', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '{Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0)@2001-01-01', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0)@2001-01-01', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03}', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03]', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0)@2001-01-01, Point(0 0)@2001-01-02, Point(-90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}', tgeography '{[Point(90 0)@2001-01-01, Point(-90 0)@2001-01-02, Point(90 0)@2001-01-03],[Point(90 90)@2001-01-04, Point(90 90)@2001-01-05]}')), 6);

SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0 100)@2001-01-01', tgeography 'Point(0 -90 100)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography 'Point(0 -90 100)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography 'Point(0 -90 100)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography 'Point(0 -90 100)@2001-01-01')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '{Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03]')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography 'Point(-90 0 100)@2001-01-01', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03}', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03]', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}')), 6);
SELECT ST_AsTexT(round(shortestLine(tgeography '{[Point(-90 0 100)@2001-01-01, Point(0 0 100)@2001-01-02, Point(-90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}', tgeography '{[Point(90 0 100)@2001-01-01, Point(-90 0 100)@2001-01-02, Point(90 0 100)@2001-01-03],[Point(90 90 100)@2001-01-04, Point(90 90 100)@2001-01-05]}')), 6);

SELECT ST_AsTexT(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02], (Point(2 2)@2001-01-04, Point(1 1)@2001-01-05]}', tgeometry '{[Point(3 3)@2001-01-01, Point(3 3)@2001-01-02], (Point(2 2)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsText(shortestLine(tgeometry '{[Point(0 0)@2001-01-01, Point(2 0)@2001-01-02]}','{(Point(1 1)@2001-01-01,Point(2 2)@2001-01-02]}'));
SELECT ST_AsText(shortestLine(tgeometry '{[Point(0 0)@2001-01-01],(Point(1 1)@2001-01-02, Point(1 1)@2001-01-03)}','{[Point(1 3)@2001-01-01, Point(1 2)@2001-01-03]}'));
SELECT ST_AsText(shortestLine(tgeometry '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02),[Point(0 0)@2001-01-03]}','{[Point(1 3)@2001-01-01, Point(1 2)@2001-01-03]}'));
SELECT ST_AsText(shortestLine(tgeometry '[Point(2 2)@2001-01-01, Point(1 1)@2001-01-02]', '[Point(4 1)@2001-01-01, Point(2 1)@2001-01-02]'));
-- Values carrying extent: the line joins the two geometries, not two points.
-- The line must be asserted by its text, since its LENGTH alone is satisfied by
-- a line drawn between the wrong two points.
SELECT ST_AsText(shortestLine(tgeometry '[Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-01, Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-02]', tgeometry '[Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-01, Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-02]'));
SELECT ST_AsText(shortestLine(tgeometry '[Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-01, Polygon((10 0,12 0,12 1,10 1,10 0))@2001-01-02]', tgeometry '[Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-01, Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-02]'));
SELECT ST_AsText(shortestLine(tgeometry '[Linestring(0 0,2 2)@2001-01-01, Linestring(0 0,2 2)@2001-01-02]', tgeometry '[Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-01, Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-02]'));
SELECT ST_AsText(shortestLine(tgeometry '[Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-01, Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-02]', tgeometry '[Point(5 3)@2001-01-01, Point(5 3)@2001-01-02]'));
-- A witness measures the distance it reports
SELECT ST_Length(shortestLine(tgeometry '[Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-01, Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-02]', tgeometry '[Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-01, Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-02]')) = nearestApproachDistance(tgeometry '[Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-01, Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-02]', tgeometry '[Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-01, Polygon((5 3,6 3,6 4,5 4,5 3))@2001-01-02]');
-- The two argument forms answer the same question
SELECT ST_AsText(shortestLine(tgeometry '[Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-01, Polygon((0 0,2 0,2 1,0 1,0 0))@2001-01-02]', geometry 'Polygon((5 3,6 3,6 4,5 4,5 3))'));
-- NULL
SELECT shortestline(tgeometry '{[Point(2 2)@2001-01-01, Point(2 2)@2001-01-02),[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]}', tgeometry '[Point(1 1)@2001-01-02, Point(1 1)@2001-01-03)');
SELECT shortestline(tgeometry '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02),[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]}', tgeometry '{[Point(1 1)@2001-01-02, Point(1 1)@2001-01-03)}');
/* Errors */
SELECT shortestLine(tgeometry 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Linestring(1 1,2 2)');
SELECT shortestLine(tgeometry 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1 1,2 2 2)');
SELECT shortestLine(geometry 'SRID=5676;Linestring(1 1,2 2)', tgeometry 'Point(1 1)@2001-01-01');
SELECT shortestLine(geometry 'Linestring(1 1 1,2 2 2)', tgeometry 'Point(1 1)@2001-01-01');
SELECT shortestLine(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'SRID=5676;Point(1 1)@2001-01-01');
SELECT shortestLine(tgeometry 'Point(1 1)@2001-01-01', tgeometry 'Point(1 1 1)@2001-01-01');
SELECT shortestLine(geography 'Linestring(90 0 0,0 90 100)', tgeography 'Point(-90 0 100)@2001-01-01');
SELECT shortestLine(tgeography 'Point(-90 0 100)@2001-01-01', geography 'Linestring(90 0 0,0 90 100)');

--------------------------------------------------------

--------------------------------------------------------
-- minDistance(tgeometry[], tgeometry[]) -- exact set-set spatial min distance
--------------------------------------------------------

-- Two singleton sets, point-valued tgeometry. Tgeometry uses traversed-area
-- semantics so the trajectory of a point sequence is the multipoint of
-- distinct values, not the linestring between them as for tgeompoint.
SELECT minDistance(
  ARRAY[tgeometry '[Point(0 0)@2001-01-01, Point(2 2)@2001-01-02]'],
  ARRAY[tgeometry '[Point(0 2)@2001-01-01, Point(2 0)@2001-01-02]']);

-- Two singleton sets, parallel point trajectories: exact spatial distance
SELECT round(minDistance(
  ARRAY[tgeometry '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]'],
  ARRAY[tgeometry '[Point(0 1)@2001-01-01, Point(10 1)@2001-01-02]']), 6);

-- Multi-element sets, closest pair determines the answer
SELECT round(minDistance(
  ARRAY[tgeometry '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02]',
        tgeometry '[Point(100 100)@2001-01-01, Point(101 100)@2001-01-02]'],
  ARRAY[tgeometry '[Point(0 5)@2001-01-01, Point(1 5)@2001-01-02]',
        tgeometry '[Point(200 200)@2001-01-01, Point(201 200)@2001-01-02]']), 6);

-- tgeometry-specific: trajectories with LineString-valued instants
SELECT round(minDistance(
  ARRAY[tgeometry '[Linestring(0 0,1 1)@2001-01-01, Linestring(2 2,3 3)@2001-01-02]'],
  ARRAY[tgeometry '[Linestring(0 5,1 5)@2001-01-01, Linestring(2 5,3 5)@2001-01-02]']), 6);

-- Errors / NULL handling
SELECT minDistance(ARRAY[]::tgeometry[], ARRAY[tgeometry 'Point(0 0)@2001-01-01']);
SELECT minDistance(ARRAY[tgeometry 'Point(0 0)@2001-01-01'],
                   ARRAY[tgeometry 'SRID=4326;Point(0 0)@2001-01-01']);

-- One degree of meridian near the equator measures about 110575 m on the spheroid and 111195 m on the sphere
SELECT round(tDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)'), 3);
SELECT round(tDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)', false), 3);
SELECT round(tDistance(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}'), 3);
SELECT round(tDistance(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', false), 3);
SELECT round(tDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}'), 3);
SELECT round(tDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}', false), 3);
SELECT round(nearestApproachDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)')::numeric, 3);
SELECT round(nearestApproachDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)', false)::numeric, 3);
SELECT round(nearestApproachDistance(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}')::numeric, 3);
SELECT round(nearestApproachDistance(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', false)::numeric, 3);
SELECT round(nearestApproachDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}')::numeric, 3);
SELECT round(nearestApproachDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}', false)::numeric, 3);
SELECT round(nearestApproachDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', stbox 'SRID=4326;GEODSTBOX X((0,0),(0,0))')::numeric, 3);
SELECT round(nearestApproachDistance(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', stbox 'SRID=4326;GEODSTBOX X((0,0),(0,0))', false)::numeric, 3);
SELECT round(nearestApproachDistance(stbox 'SRID=4326;GEODSTBOX X((0,0),(0,0))', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}')::numeric, 3);
SELECT round(nearestApproachDistance(stbox 'SRID=4326;GEODSTBOX X((0,0),(0,0))', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', false)::numeric, 3);
SELECT asText(nearestApproachInstant(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}'));
SELECT asText(nearestApproachInstant(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', false));
SELECT asText(nearestApproachInstant(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)'));
SELECT asText(nearestApproachInstant(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)', false));
SELECT asText(nearestApproachInstant(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}'));
SELECT asText(nearestApproachInstant(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}', false));
SELECT ST_AsText(shortestLine(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)'), 6);
SELECT ST_AsText(shortestLine(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', geography 'Point(0 0)', false), 6);
SELECT ST_AsText(shortestLine(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}'), 6);
SELECT ST_AsText(shortestLine(geography 'Point(0 0)', tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', false), 6);
SELECT ST_AsText(shortestLine(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}'), 6);
SELECT ST_AsText(shortestLine(tgeography '{Point(0 1)@2001-01-01, Linestring(0 2,1 2)@2001-01-02}', tgeography '{Point(0 0)@2001-01-01, Point(0 0)@2001-01-02}', false), 6);
-- 1 degree north and 0.998 degree east of the end of the line: the spheroid ranks north nearer, the sphere east
SELECT ST_AsText(shortestLine(tgeography '{Point(0 1)@2001-01-01, Point(0.998 0)@2001-01-02}', geography 'Linestring(0 0,0 -0.5)'), 6);
SELECT ST_AsText(shortestLine(tgeography '{Point(0 1)@2001-01-01, Point(0.998 0)@2001-01-02}', geography 'Linestring(0 0,0 -0.5)', false), 6);
SELECT ST_AsText(shortestLine(geography 'Linestring(0 0,0 -0.5)', tgeography '{Point(0 1)@2001-01-01, Point(0.998 0)@2001-01-02}'), 6);
SELECT ST_AsText(shortestLine(geography 'Linestring(0 0,0 -0.5)', tgeography '{Point(0 1)@2001-01-01, Point(0.998 0)@2001-01-02}', false), 6);
SELECT asText(nearestApproachInstant(tgeography '{Point(0 1)@2001-01-01, Point(0.998 0)@2001-01-02}', geography 'Linestring(0 0,0 -0.5)'));
SELECT asText(nearestApproachInstant(tgeography '{Point(0 1)@2001-01-01, Point(0.998 0)@2001-01-02}', geography 'Linestring(0 0,0 -0.5)', false));

-- A point at the mean of the vertices of a polygon, which defines its plane, in a plane
SELECT nearestApproachDistance(tgeometry 'SRID=5676;[Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1))@2001-01-01,Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1))@2001-01-02]', geometry 'SRID=5676;Point(1 1 1)');
SELECT nearestApproachDistance(tgeometry 'SRID=5676;[Polygon((0 0 0,2 0 0,2 0 2,0 0 2,0 0 0))@2001-01-01,Polygon((0 0 0,2 0 0,2 0 2,0 0 2,0 0 0))@2001-01-02]', geometry 'SRID=5676;Point(1 0 1)');
-- A point above it
SELECT nearestApproachDistance(tgeometry 'SRID=5676;[Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1))@2001-01-01,Polygon((0 0 1,2 0 1,2 2 1,0 2 1,0 0 1))@2001-01-02]', geometry 'SRID=5676;Point(1 1 5)');

-- Geometries carrying arcs, read in place: the distance is the double nearest the exact one
-- A point 10 from the centre of an arc of radius 5, its near point inside the arc
SELECT nearestApproachDistance(tgeometry '{Point(6 8)@2001-01-01}', geometry 'CircularString(5 0,3 4,0 5)');
-- An arc that stops short of the near point of its circle: its end (5 0) answers, sqrt(200) away
SELECT round(nearestApproachDistance(tgeometry '{Point(-5 10)@2001-01-01}', geometry 'CircularString(5 0,3 -4,0 -5)')::numeric, 6);
-- A segment normal to the ray through (3 4), its foot (6 8), and one across the arc
SELECT nearestApproachDistance(tgeometry '{Linestring(2 11,10 5)@2001-01-01}', geometry 'CircularString(5 0,3 4,0 5)');
SELECT nearestApproachDistance(tgeometry '{Linestring(0 0,6 8)@2001-01-01}', geometry 'CircularString(5 0,3 4,0 5)');
-- Two arcs whose centres lie 25 apart, of radius 5 and 10: 10 apart
SELECT nearestApproachDistance(tgeometry '{CircularString(5 0,3 4,0 5)@2001-01-01}', geometry 'CircularString(15 15,16 12,20 10)');
-- A circle of radius 1 inside a circle of radius 5: 3 apart
SELECT nearestApproachDistance(tgeometry '{CircularString(5 0,-5 0,5 0)@2001-01-01}', geometry 'CircularString(0 0,2 0,0 0)');
-- A point in the hole of a disc, 1 from its circle, and one in the disc
SELECT nearestApproachDistance(tgeometry '{Point(0 0)@2001-01-01}', geometry 'CurvePolygon(CircularString(5 0,-5 0,5 0),CircularString(1 0,-1 0,1 0))');
SELECT nearestApproachDistance(tgeometry '{Point(3 0)@2001-01-01}', geometry 'CurvePolygon(CircularString(5 0,-5 0,5 0),CircularString(1 0,-1 0,1 0))');
-- An arc inside a polygon, and three collinear points, which are straight
SELECT nearestApproachDistance(tgeometry '{Polygon((-10 -10,10 -10,10 10,-10 10,-10 -10))@2001-01-01}', geometry 'CircularString(5 0,3 4,0 5)');
SELECT nearestApproachDistance(tgeometry '{Point(1 1)@2001-01-01}', geometry 'CircularString(0 0,1 0,2 0)');
-- A multisurface of a disc and a triangle, 7 from the point, and a compound curve 2 below a TIN
SELECT nearestApproachDistance(tgeometry '{Point(12 0)@2001-01-01}', geometry 'MultiSurface(CurvePolygon(CircularString(5 0,-5 0,5 0)),((20 0,30 0,30 10,20 0)))');
SELECT nearestApproachDistance(tgeometry '{CompoundCurve(CircularString(0 0,1 1,2 0),(2 0,4 0))@2001-01-01}', geometry 'TIN(((0 3,4 3,4 5,0 3)),((0 3,4 5,0 5,0 3)))');
