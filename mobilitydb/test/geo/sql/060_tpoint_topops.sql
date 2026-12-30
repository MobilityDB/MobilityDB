SELECT geometry 'Point(1 1)'::stbox;
SELECT geometry 'Point(1 1 1)'::stbox;
SELECT round(geography 'Point(1 1)'::stbox, 13);
SELECT round(geography 'Point(1 1 1)'::stbox, 13);
SELECT timestamptz '2001-01-01'::stbox;
SELECT tstzset '{2001-01-01, 2001-01-02}'::stbox;
SELECT tstzspan '[2001-01-01, 2001-01-02]'::stbox;
SELECT tstzspanset '{[2001-01-01, 2001-01-02],[2001-01-03, 2001-01-04]}'::stbox;
SELECT stbox(geometry 'Point(1 1)', timestamptz '2001-01-01');
SELECT stbox(geometry 'Point(1 1 1)', timestamptz '2001-01-01');
SELECT stbox(geometry 'Point(1 1)', tstzspan '[2001-01-01, 2001-01-02]');
SELECT stbox(geometry 'Point(1 1 1)', tstzspan '[2001-01-01, 2001-01-02]');
SELECT round(stbox(geography 'Point(1 1)', timestamptz '2001-01-01'), 13);
SELECT round(stbox(geography 'Point(1 1 1)', timestamptz '2001-01-01'), 13);
SELECT round(stbox(geography 'Point(1 1)', tstzspan '[2001-01-01, 2001-01-02]'), 13);
SELECT round(stbox(geography 'Point(1 1 1)', tstzspan '[2001-01-01, 2001-01-02]'), 13);
-- The box of a polygon that covers a pole reaches it, and that of one that
-- goes around a pole through a hole does not
SELECT geography 'Polygon((0 60,90 60,180 60,-90 60,0 60))'::stbox;
SELECT geography 'Polygon((0 -60,-90 -60,180 -60,90 -60,0 -60))'::stbox;
SELECT geography 'Polygon((0 60,90 60,180 60,-90 60,0 60),(0 80,-90 80,180 80,90 80,0 80))'::stbox;
SELECT geography 'Polygon((170 60,-170 60,-170 70,170 70,170 60))'::stbox;
-- A vertex at the pole and an edge through it
SELECT geography 'Polygon((20 90,40 60,80 65,20 90))'::stbox;
SELECT geography 'Polygon((10 60,-170 70,60 50,10 60))'::stbox;
-- Empty geometry
SELECT geometry 'Point empty'::stbox;
SELECT geography 'Point empty'::stbox;
SELECT stbox(geometry 'Point empty', timestamptz '2001-01-01');
SELECT stbox(geometry 'Point empty', tstzspan '[2001-01-01, 2001-01-02]');
SELECT stbox(geography 'Point empty', timestamptz '2001-01-01');
SELECT stbox(geography 'Point empty', tstzspan '[2001-01-01, 2001-01-02]');

SELECT tgeompoint 'Point(1 1)@2001-01-01'::stbox;
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::stbox;
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'::stbox;
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'::stbox;

SELECT round(tgeogpoint 'Point(1 1)@2001-01-01'::stbox, 13);
SELECT round(tgeogpoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'::stbox, 13);
SELECT round(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'::stbox, 13);
SELECT round(tgeogpoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'::stbox, 13);

-------------------------------------------------------------------------------

SELECT stboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)');
SELECT stboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))');
-- 3D
SELECT stboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))');

-- An empty geometry has no point, so it has no box
SELECT stboxes(geometry 'Linestring empty');

/* Errors */
SELECT stboxes(geometry 'Polygon((1 1,1 2,2 2,2 1,1 1))');

-------------------------------------------------------------------------------

SELECT stboxes(tgeompoint '[Point(1 1)@2001-01-01]');
SELECT stboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT stboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');

SELECT stboxes(tgeompoint 'Point(1 1)@2001-01-01');
SELECT stboxes(tgeompoint '{Point(1 1)@2001-01-01}');

-------------------------------------------------------------------------------

-- Linestring
SELECT splitNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 1);
SELECT splitNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 2);
SELECT splitNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 3);
SELECT splitNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 4);
SELECT splitNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 5);
SELECT splitNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 6);
SELECT mergeNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 1);
SELECT mergeNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 2);
SELECT mergeNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 3);
SELECT mergeNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 4);
SELECT mergeNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 5);
SELECT mergeNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 6);
--3D
SELECT splitNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 1);
SELECT splitNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 2);
SELECT splitNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 3);
SELECT splitNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 4);
SELECT splitNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 5);
SELECT splitNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 6);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 1);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 2);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 3);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 4);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 5);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 6);
--4D
SELECT splitNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 1);
SELECT splitNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 2);
SELECT splitNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 3);
SELECT splitNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 4);
SELECT splitNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 5);
SELECT splitNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 6);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 1);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 2);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 3);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 4);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 5);
SELECT mergeNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 6);

-- Multilinestring
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 5);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 5);

SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 5);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 5);

SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 1);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 2);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 3);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 4);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 5);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 1);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 2);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 3);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 4);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 5);

SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);

SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT splitNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);

-- 3D
SELECT splitNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 1);
SELECT splitNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 2);
SELECT splitNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 3);
SELECT splitNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 4);
SELECT splitNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 5);
SELECT splitNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 6);
SELECT splitNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 12);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 1);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 2);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 3);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 4);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 5);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 6);
SELECT mergeNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 12);

-- An empty geometry has no point, so it has no box
SELECT splitNStboxes(geometry 'Linestring empty', 1);
SELECT mergeNStboxes(geometry 'Linestring empty', 1);

/* Errors */
SELECT splitNStboxes(geometry 'Polygon((1 1,1 2,2 2,2 1,1 1))', 1);
SELECT splitNStboxes(geometry 'Linestring(1 1,1 2,2 2,2 1,1 1)', -1);
SELECT mergeNStboxes(geometry 'Polygon((1 1,1 2,2 2,2 1,1 1))', 1);
SELECT mergeNStboxes(geometry 'Linestring(1 1,1 2,2 2,2 1,1 1)', -1);

-------------------------------------------------------------------------------

-- Sequence
SELECT splitNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 1);
SELECT splitNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 2);
SELECT splitNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 3);
SELECT splitNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 4);
SELECT splitNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 5);
SELECT splitNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 6);
SELECT mergeNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 1);
SELECT mergeNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 2);
SELECT mergeNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 3);
SELECT mergeNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 4);
SELECT mergeNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 5);
SELECT mergeNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 6);
-- Sequence set
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 1);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 2);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 3);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 4);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 5);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 1);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 2);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 3);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 4);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 5);

SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);

SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);

SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);

SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT splitNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT mergeNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);
/* Errors */
SELECT splitNStboxes(tgeompoint 'Point(1 1)@2001-01-01', -1);
SELECT mergeNStboxes(tgeompoint 'Point(1 1)@2001-01-01', -1);

-------------------------------------------------------------------------------

-- Linestring
SELECT splitEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 1);
SELECT splitEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 2);
SELECT splitEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 3);
SELECT splitEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 4);
SELECT splitEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 5);
SELECT splitEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 6);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 1);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 2);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 3);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 4);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 5);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', 6);
SELECT mergeQueryStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Linestring(1 1,2 2,3 1,4 2,5 1)', stbox 'STBOX X((0,0),(20,20))');
--3D
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 1);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 2);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 3);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 4);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 5);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 6);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 1);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 2);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 3);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 4);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 5);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', 6);
SELECT mergeQueryStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Linestring(1 1 1,2 2 1,3 1 1,4 2 1,5 1 1)', stbox 'STBOX X((0,0),(20,20))');
--4D
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 1);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 2);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 3);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 4);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 5);
SELECT splitEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 6);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 1);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 2);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 3);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 4);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 5);
SELECT mergeEachNStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', 6);
SELECT mergeQueryStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Linestring(1 1 1 1,2 2 1 1,3 1 1 1,4 2 1 1,5 1 1 1)', stbox 'STBOX X((0,0),(20,20))');

-- Multilinestring
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 5);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', 5);
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2,5 1,6 2,7 1,8 2,9 1,10 2))', stbox 'STBOX X((0,0),(20,20))');

SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 5);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 1);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 2);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 3);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 4);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', 5);
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2,7 1,8 2,9 1,10 2))', stbox 'STBOX X((0,0),(20,20))');

SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 1);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 2);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 3);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 4);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 5);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 1);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 2);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 3);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 4);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', 5);
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1),(4 2,5 1,6 2),(7 1,8 2,9 1,10 2))', stbox 'STBOX X((0,0),(20,20))');

SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2,3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', stbox 'STBOX X((0,0),(20,20))');

SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 1);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 2);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 3);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 4);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', 5);
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1,2 2),(3 1,4 2),(5 1,6 2),(7 1,8 2),(9 1,10 2))', stbox 'STBOX X((0,0),(20,20))');

-- 3D
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 1);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 2);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 3);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 4);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 5);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 6);
SELECT splitEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 12);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 1);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 2);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 3);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 4);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 5);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 6);
SELECT mergeEachNStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', 12);
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Multilinestring((1 1 1,2 2 1,3 1 1,4 2 1,5 1 1,6 2 1,7 1 1,8 2 1,9 1 1,10 2 1))', stbox 'STBOX X((0,0),(20,20))');

-- An empty geometry has no point, so it has no box
SELECT splitEachNStboxes(geometry 'Linestring empty', 1);
SELECT mergeEachNStboxes(geometry 'Linestring empty', 1);
SELECT mergeQueryStboxes(geometry 'Linestring empty', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Linestring empty', stbox 'STBOX X((0,0),(20,20))');

/* Errors */
SELECT splitEachNStboxes(geometry 'Polygon((1 1,1 2,2 2,2 1,1 1))', 1);
SELECT splitEachNStboxes(geometry 'Linestring(1 1,1 2,2 2,2 1,1 1)', -1);
SELECT mergeEachNStboxes(geometry 'Polygon((1 1,1 2,2 2,2 1,1 1))', 1);
SELECT mergeQueryStboxes(geometry 'Polygon((1 1,1 2,2 2,2 1,1 1))', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Polygon((1 1,1 2,2 2,2 1,1 1))', stbox 'STBOX X((0,0),(20,20))');
SELECT mergeEachNStboxes(geometry 'Linestring(1 1,1 2,2 2,2 1,1 1)', -1);
SELECT mergeQueryStboxes(geometry 'Linestring(1 1,1 2,2 2,2 1,1 1)', stbox 'STBOX X((0,0),(0.5,0.5))');
SELECT mergeQueryStboxes(geometry 'Linestring(1 1,1 2,2 2,2 1,1 1)', stbox 'STBOX X((0,0),(20,20))');

-------------------------------------------------------------------------------

-- Instant and instantaneous sequence and sequence set
SELECT splitEachNStboxes(tgeompoint 'Point(1 1)@2001-01-01', 1);
SELECT splitEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01}', 1);
SELECT splitEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01]', 1);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01]}', 1);
SELECT mergeEachNStboxes(tgeompoint 'Point(1 1)@2001-01-01', 1);
SELECT mergeEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01}', 1);
SELECT mergeQueryStboxes(tgeompoint '{Point(1 1)@2001-01-01}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{Point(1 1)@2001-01-01}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');
SELECT mergeEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01]', 1);
SELECT mergeQueryStboxes(tgeompoint '[Point(1 1)@2001-01-01]', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '[Point(1 1)@2001-01-01]', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01]}', 1);
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01]}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01]}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');
-- Discrete Sequence
SELECT splitEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 1);
SELECT splitEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 2);
SELECT splitEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 3);
SELECT splitEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 4);
SELECT splitEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 5);
SELECT splitEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 6);
SELECT mergeEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 1);
SELECT mergeEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 2);
SELECT mergeEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 3);
SELECT mergeEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 4);
SELECT mergeEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 5);
SELECT mergeEachNStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', 6);
SELECT mergeQueryStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');
-- Sequence
SELECT splitEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 1);
SELECT splitEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 2);
SELECT splitEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 3);
SELECT splitEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 4);
SELECT splitEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 5);
SELECT splitEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 6);
SELECT mergeEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 1);
SELECT mergeEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 2);
SELECT mergeEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 3);
SELECT mergeEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 4);
SELECT mergeEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 5);
SELECT mergeEachNStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', 6);
SELECT mergeQueryStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03, Point(4 2)@2001-01-04, Point(5 1)@2001-01-05]', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');
-- Sequence set
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 1);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 2);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 3);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 4);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 5);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 1);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 2);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 3);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 4);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', 5);
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06, Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09,Point(10 2)@2001-01-10]}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');

SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01], [Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05], [Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07],
[Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');

SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04], [Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08], [Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');

SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 1);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 2);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 3);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 4);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 5);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', 6);
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03],
[Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09], [Point(10 2)@2001-01-10]}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');

SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT splitEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 1);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 2);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 3);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 4);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 5);
SELECT mergeEachNStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', 6);
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(3 1)@2001-01-03,
Point(4 2)@2001-01-04, Point(5 1)@2001-01-05, Point(6 2)@2001-01-06], [Point(7 1)@2001-01-07,
Point(8 2)@2001-01-08, Point(9 1)@2001-01-09, Point(10 2)@2001-01-10]}', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');

/* Errors */
SELECT splitEachNStboxes(tgeompoint 'Point(1 1)@2001-01-01', -1);
SELECT mergeEachNStboxes(tgeompoint 'Point(1 1)@2001-01-01', -1);
SELECT mergeQueryStboxes(tgeompoint 'SRID=4326;Point(1 1)@2001-01-01', stbox 'STBOX X((0,0),(1,1))');
SELECT mergeQueryStboxes(tgeompoint 'SRID=4326;Point(1 1)@2001-01-01', stbox 'SRID=4326;STBOX X((0,0),(1,1))');
-- The boxes a query of the extents of the query box reads least
SELECT mergeQueryStboxes(geometry 'Linestring(1 1,2 2,3 1,10 10,11 11)', stbox 'STBOX X((0,0),(1,1))');
SELECT mergeQueryStboxes(geometry 'Linestring(1 1,2 2,3 1,10 10,11 11)', stbox 'STBOX X((0,0),(20,20))');
SELECT mergeQueryStboxes(tgeompoint 'Point(1 1)@2001-01-01', stbox 'STBOX T([2001-01-01, 2001-01-01 06:00])');
SELECT mergeQueryStboxes(tgeompoint 'Point(1 1)@2001-01-01', stbox 'STBOX XT(((0,0),(20,20)),[2001-01-01, 2001-01-08])');

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_tgeompoint WHERE temp::stbox IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeogpoint WHERE temp::stbox IS NOT NULL;

SELECT COUNT(*) FROM tbl_tgeompoint WHERE splitNStboxes(temp, 1) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE splitNStboxes(temp, 2) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE splitNStboxes(temp, 3) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE splitNStboxes(temp, 4) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE splitNStboxes(temp, 5) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE mergeNStboxes(temp, 1) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE mergeNStboxes(temp, 2) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE mergeNStboxes(temp, 3) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE mergeNStboxes(temp, 4) IS NOT NULL;
SELECT COUNT(*) FROM tbl_tgeompoint WHERE mergeNStboxes(temp, 5) IS NOT NULL;

-------------------------------------------------------------------------------

SELECT expandSpace(stbox 'STBOX X((1.0,2.0),(1.0,2.0))', 0.5);
SELECT expandSpace(stbox 'STBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))', 0.5);
SELECT expandSpace(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])', 0.5);
SELECT expandSpace(stbox 'STBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])', 0.5);
SELECT round(expandSpace(stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))', 0.5), 6);

SELECT expandTime(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])', '1 day');
SELECT expandTime(stbox 'STBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-04,2001-01-04])', '1 day');
SELECT expandTime(stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-04,2001-01-04])', '1 day');
SELECT expandTime(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-03])', '-1 day');
SELECT expandTime(stbox 'STBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-01,2001-01-03])', '-1 day');
SELECT expandTime(stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-01,2001-01-03])', '-1 day');
-- NULL
SELECT expandTime(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-02,2001-01-03])', '-1 day');
/* Errors */
SELECT expandTime(stbox 'STBOX X((1.0,2.0),(1.0,2.0))', '1 day');
SELECT expandTime(stbox 'STBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))', '1 day');
SELECT expandTime(stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))', '1 day');

SELECT expandSpace(geometry 'Linestring(1 1,2 2)', 0.5);
-- NULL
SELECT expandSpace(geometry 'Linestring empty', 0.5);
SELECT expandSpace(geography 'Linestring empty', 0.5);

-------------------------------------------------------------------------------

SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint 'Point(1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' && tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' && tgeompoint 'Point(1 1)@2001-01-01';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' && tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' && tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' && tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';
/* Errors */
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeompoint 'Point(1 1 1)@2001-01-01';

SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' && tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' && tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' && tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' && tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' && tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' && tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1)@2001-01-01' && stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' && stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' && stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' && stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' && stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1)@2001-01-01' && tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' && tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' && tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' && tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' && tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' && tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' && tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' && tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' && tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' && tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' && tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' && tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' && tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' && tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' && tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' && tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' && tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' && tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' && tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' && tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' && tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' && tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' && tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

-- Mixed 2D/3D
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' && tgeompoint 'Point(1 1)@2001-01-01';

/* Errors */
SELECT tgeompoint 'SRID=5676;Point(1 1)@2001-01-01' && tgeompoint 'Point(1 1)@2001-01-01';
SELECT stbox 'SRID=5676;STBOX XT(((1,1),(2,2)),[2002-01-01,2002-01-02])' && stbox 'STBOX XT(((1,1),(2,2)),[2002-01-01,2002-01-02])';
SELECT stbox 'GEODSTBOX ZT(((1,1,1),(2,2,2)),[2002-01-01,2002-01-02])' && stbox 'STBOX XT(((1,1),(2,2)),[2002-01-01,2002-01-02])';
SELECT tgeompoint 'SRID=5676;Point(1 1)@2001-01-01' && stbox 'STBOX XT(((1,1),(2,2)),[2002-01-01,2002-01-02])';

-------------------------------------------------------------------------------

SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' @> tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' @> tgeompoint 'Point(1 1)@2001-01-01';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' @> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' @> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' @> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' @> tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' @> tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' @> tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' @> tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' @> tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' @> tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1)@2001-01-01' @> stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' @> stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' @> stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' @> stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' @> stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1)@2001-01-01' @> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' @> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' @> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' @> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' @> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' @> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' @> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' @> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' @> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' @> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' @> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' @> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' @> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' @> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' @> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' @> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' @> tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' @> tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' @> tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' @> tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' @> tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' @> tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' @> tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

-- Mixed 2D/3D
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' @> tgeompoint 'Point(1 1)@2001-01-01';

/* Errors */
SELECT tgeompoint 'SRID=5676;Point(1 1)@2001-01-01' @> tgeompoint 'Point(1 1)@2001-01-01';

-------------------------------------------------------------------------------

SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint 'Point(1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' <@ tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' <@ tgeompoint 'Point(1 1)@2001-01-01';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' <@ tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' <@ tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' <@ tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' <@ tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' <@ tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' <@ tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' <@ tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' <@ tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <@ tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1)@2001-01-01' <@ stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <@ stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <@ stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <@ stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' <@ stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1)@2001-01-01' <@ tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <@ tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <@ tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <@ tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <@ tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <@ tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <@ tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <@ tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <@ tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <@ tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <@ tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <@ tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <@ tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <@ tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <@ tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <@ tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' <@ tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' <@ tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' <@ tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' <@ tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' <@ tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' <@ tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' <@ tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

-- Mixed 2D/3D
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' <@ tgeompoint 'Point(1 1)@2001-01-01';

/* Errors */
SELECT tgeompoint 'SRID=5676;Point(1 1)@2001-01-01' <@ tgeompoint 'Point(1 1)@2001-01-01';

-------------------------------------------------------------------------------

SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint 'Point(1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' -|- tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' -|- tgeompoint 'Point(1 1)@2001-01-01';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' -|- tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' -|- tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' -|- tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' -|- tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' -|- tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' -|- tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' -|- tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' -|- tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' -|- tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1)@2001-01-01' -|- stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' -|- stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' -|- stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' -|- stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' -|- stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1)@2001-01-01' -|- tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' -|- tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' -|- tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' -|- tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' -|- tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' -|- tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' -|- tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' -|- tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' -|- tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' -|- tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' -|- tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' -|- tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' -|- tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' -|- tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' -|- tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' -|- tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' -|- tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' -|- tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' -|- tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' -|- tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' -|- tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' -|- tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' -|- tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

-- Mixed 2D/3D
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' -|- tgeompoint 'Point(1 1)@2001-01-01';

/* Errors */
SELECT tgeompoint 'SRID=5676;Point(1 1)@2001-01-01' -|- tgeompoint 'Point(1 1)@2001-01-01';

-------------------------------------------------------------------------------

SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' ~= tgeompoint 'Point(1 1)@2001-01-01';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' ~= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' ~= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT stbox 'STBOX X((1.0,2.0),(1.0,2.0))' ~= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' ~= tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' ~= tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' ~= tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))' ~= tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint 'Point(1 1 1)@2001-01-01';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' ~= tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' ~= tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= tstzspan '[2001-01-01,2001-01-02]';

SELECT tgeompoint 'Point(1 1)@2001-01-01' ~= stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ~= stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ~= stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ~= stbox 'STBOX X((1.0,2.0),(1.0,2.0))';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' ~= stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= stbox 'STBOX Z((1.0,2.0,2.0),(1.0,2.0,2.0))';
SELECT tgeogpoint 'Point(1 1 1)@2001-01-01' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT tgeogpoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT tgeompoint 'Point(1 1)@2001-01-01' ~= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ~= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ~= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ~= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' ~= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ~= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ~= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ~= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' ~= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ~= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ~= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ~= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' ~= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ~= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ~= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ~= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1 1)@2001-01-01' ~= tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= tgeompoint 'Point(1 1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' ~= tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' ~= tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' ~= tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}' ~= tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]' ~= tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}' ~= tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}';

-- Mixed 2D/3D
SELECT tgeompoint 'Point(1 1 1)@2001-01-01' ~= tgeompoint 'Point(1 1)@2001-01-01';

/* Errors */
SELECT tgeompoint 'SRID=5676;Point(1 1)@2001-01-01' ~= tgeompoint 'Point(1 1)@2001-01-01';

-------------------------------------------------------------------------------

-- Values stored compressed out of line: the operators read the box in their header
CREATE TEMP TABLE tbl_tgeompoint_toast(k int, temp tgeompoint);
INSERT INTO tbl_tgeompoint_toast
SELECT 1, tgeompointSeq(array_agg(tgeompoint(ST_MakePoint(i, i % 7, i % 11),
  timestamptz '2001-01-01' + i * interval '1 minute') ORDER BY i))
FROM generate_series(1, 5000) i
UNION ALL
SELECT 2, tgeompointSeqSet(array_agg(seq ORDER BY j))
FROM (SELECT j, tgeompointSeq(array_agg(tgeompoint(ST_MakePoint(i, j, i % 5),
  timestamptz '2001-01-01' + (j * 1000 + i) * interval '1 minute') ORDER BY i)) AS seq
  FROM generate_series(1, 5) j, generate_series(1, 900) i GROUP BY j) s;
SELECT k, pg_column_compression(temp) IS NOT NULL FROM tbl_tgeompoint_toast ORDER BY k;
SELECT k, temp && b, b @> temp, temp &< b, temp && b = temp::stbox && b, b && temp = b && temp::stbox,
  temp @> b = temp::stbox @> b, b <@ temp = b <@ temp::stbox,
  temp ~= b = temp::stbox ~= b, temp -|- b = temp::stbox -|- b,
  temp << b = temp::stbox << b, temp &> b = temp::stbox &> b
FROM tbl_tgeompoint_toast, (VALUES
  (stbox 'STBOX ZT(((100,0,0),(200,3,4)),[2001-01-01, 2001-01-03])'),
  (stbox 'STBOX ZT(((-10,-10,-10),(-1,-1,-1)),[2001-01-01, 2001-01-03])'),
  (stbox 'STBOX ZT(((0,0,0),(6000,7000,11)),[2001-01-01, 2001-01-30])')) v(b)
ORDER BY k;
SELECT t1.k, t2.k, t1.temp && t2.temp = t1.temp::stbox && t2.temp::stbox,
  t1.temp @> t2.temp = t1.temp::stbox @> t2.temp::stbox,
  t1.temp ~= t2.temp = t1.temp::stbox ~= t2.temp::stbox
FROM tbl_tgeompoint_toast t1, tbl_tgeompoint_toast t2 ORDER BY 1, 2;
DROP TABLE tbl_tgeompoint_toast;

-------------------------------------------------------------------------------
