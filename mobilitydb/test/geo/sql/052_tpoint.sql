-------------------------------------------------------------------------------
-- Input/output functions
-------------------------------------------------------------------------------

-- Temporal instant

SELECT asText(tgeompoint 'Point(1 1)@2012-01-01 08:00:00');
SELECT asText(tgeompoint '  Point(2 2)@2012-01-01 08:00:00  ');
SELECT asText(tgeogpoint 'Point(1 1)@2012-01-01 08:00:00');
SELECT asText(tgeogpoint '  Point(2 2) @ 2012-01-01 08:00:00  ');
/* Errors */
SELECT tgeompoint 'TRUE@2012-01-01 08:00:00';
SELECT tgeogpoint 'ABC@2012-01-01 08:00:00';
SELECT tgeompoint 'Point empty@2012-01-01 08:00:00';
SELECT tgeogpoint 'Point empty@2012-01-01 08:00:00';
SELECT tgeompoint 'Point(1 1)@2001-01-01 00:00:00+01 ,';
SELECT tgeogpoint 'Point(1 1)@2001-01-01 00:00:00+01 ,';
SELECT tgeogpoint 'Point M(1 1 1)@2001-01-01 00:00:00+01';

-------------------------------------------------------------------------------

-- Temporal instant set

SELECT asText(tgeompoint ' { Point(1 1)@2001-01-01 08:00:00 , Point(2 2)@2001-01-01 08:05:00 , Point(3 3)@2001-01-01 08:06:00 } ');
SELECT asText(tgeompoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}');
SELECT asText(tgeogpoint ' { Point(1 1)@2001-01-01 08:00:00 , Point(2 2)@2001-01-01 08:05:00 , Point(3 3)@2001-01-01 08:06:00 } ');
SELECT asText(tgeogpoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}');
/* Errors */
SELECT tgeompoint '{Point(1 1)@2001-01-01 08:00:00,Point empty@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeogpoint '{Point(1 1)@2001-01-01 08:00:00,Point empty@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeompoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeogpoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeompoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeogpoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeogpoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00} xxx';
SELECT tgeogpoint '{Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00} xxx';

-------------------------------------------------------------------------------

-- Temporal sequence

SELECT asText(tgeompoint ' [ Point(1 1)@2001-01-01 08:00:00 , Point(2 2)@2001-01-01 08:05:00 , Point(3 3)@2001-01-01 08:06:00 ] ');
SELECT asText(tgeompoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]');
SELECT asText(tgeogpoint ' [ Point(1 1)@2001-01-01 08:00:00 , Point(2 2)@2001-01-01 08:05:00 , Point(3 3)@2001-01-01 08:06:00 ] ');
SELECT asText(tgeogpoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]');
SELECT asText(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03]');
/* Errors */
SELECT tgeompoint '[Point(1 1)@2001-01-01 08:00:00,Point empty@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeogpoint '[Point(1 1)@2001-01-01 08:00:00,Point empty@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeompoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeogpoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeompoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeogpoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeompoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00] xxx';
SELECT tgeogpoint '[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00] xxx';

-------------------------------------------------------------------------------

-- Temporal sequence set

SELECT asText(tgeompoint '  { [ Point(1 1)@2001-01-01 08:00:00 , Point(2 2)@2001-01-01 08:05:00 , Point(3 3)@2001-01-01 08:06:00 ],
 [ Point(1 1)@2001-01-01 09:00:00 , Point(2 2)@2001-01-01 09:05:00 , Point(1 1)@2001-01-01 09:06:00 ] } ');
SELECT asText(tgeompoint '{[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00],
 [Point(1 1)@2001-01-01 09:00:00,Point(2 2)@2001-01-01 09:05:00,Point(1 1)@2001-01-01 09:06:00]}');

SELECT asText(tgeogpoint '  { [ Point(1 1)@2001-01-01 08:00:00 , Point(2 2)@2001-01-01 08:05:00 , Point(3 3)@2001-01-01 08:06:00 ],
 [ Point(1 1)@2001-01-01 09:00:00 , Point(2 2)@2001-01-01 09:05:00 , Point(1 1)@2001-01-01 09:06:00 ] } ');
SELECT asText(tgeogpoint '{[Point(1 1)@2001-01-01 08:00:00,Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00],
 [Point(1 1)@2001-01-01 09:00:00,Point(2 2)@2001-01-01 09:05:00,Point(1 1)@2001-01-01 09:06:00]}');

/* Errors */
SELECT tgeompoint '{[Point(1 1)@2001-01-01 08:00:00, Point(2 2)@2001-01-01 08:05:00, Point(3 3)@2001-01-01 08:06:00],
 [Point(1 1)@2001-01-01 09:00:00, Point empty@2001-01-01 09:05:00, Point(1 1)@2001-01-01 09:06:00]}';
SELECT tgeogpoint '{[Point(1 1)@2001-01-01 08:00:00, Point(2 2)@2001-01-01 08:05:00, Point(3 3)@2001-01-01 08:06:00],
 [Point(1 1)@2001-01-01 09:00:00, Point empty@2001-01-01 09:05:00, Point(1 1)@2001-01-01 09:06:00]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01 08:00:00],[Point(2 2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]}';
SELECT tgeogpoint '{[Point(1 1)@2001-01-01 08:00:00],[Point(2 2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01 08:00:00],[Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeogpoint '{[Point(1 1)@2001-01-01 08:00:00],[Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01 08:00:00],[Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]} xxx';
SELECT tgeogpoint '{[Point(1 1)@2001-01-01 08:00:00],[Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]} xxx';

-------------------------------------------------------------------------------
-- SRID
-------------------------------------------------------------------------------

SELECT asEWKT(tgeompoint 'SRID=4326;[Point(0 1)@2001-01-01, Point(0 1)@2001-01-02]');
SELECT asEWKT(tgeompoint '[SRID=4326;Point(0 1)@2001-01-01, Point(0 1)@2001-01-02]');
SELECT asEWKT(tgeompoint '[SRID=4326;Point(0 1)@2001-01-01, SRID=4326;Point(0 1)@2001-01-02]');

SELECT asEWKT(tgeompoint 'SRID=4326;{[Point(0 1)@2001-01-01], [Point(0 1)@2001-01-02]}');
SELECT asEWKT(tgeompoint '{[SRID=4326;Point(0 1)@2001-01-01], [Point(0 1)@2001-01-02]}');
SELECT asEWKT(tgeompoint '{[SRID=4326;Point(0 1)@2001-01-01], [SRID=4326;Point(0 1)@2001-01-02]}');

/* Errors */
SELECT tgeompoint '{SRID=5676;Point(0 1)@2001-01-01, SRID=3812;Point(0 1)@2001-01-02}';
SELECT tgeompoint 'SRID=5676;{Point(0 1)@2001-01-01, SRID=3812;Point(0 1)@2001-01-02}';
SELECT tgeompoint '[SRID=5676;Point(0 1)@2001-01-01, SRID=3812;Point(0 1)@2001-01-02]';
SELECT tgeompoint 'SRID=5676;[Point(0 1)@2001-01-01, SRID=3812;Point(0 1)@2001-01-02]';
SELECT tgeompoint '{[SRID=5676;Point(0 1)@2001-01-01], [SRID=3812;Point(0 1)@2001-01-02]';
SELECT tgeompoint 'SRID=5676;{[Point(0 1)@2001-01-01], [SRID=3812;Point(0 1)@2001-01-02]}';
SELECT tgeompoint 'SRID=5676;{Point(1 1)@2001-01-01 08:00:00,SRID=3812;Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeompoint 'SRID=5676;[Point(1 1)@2001-01-01 08:00:00,SRID=3812;Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeompoint 'SRID=5676;{[Point(1 1)@2001-01-01 08:00:00],[SRID=3812;Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';

SELECT tgeogpoint 'SRID=5676;Point(1 1)@2001-01-01';
SELECT tgeogpoint '[SRID=7844;Point(0 1)@2001-01-01, SRID=4269;Point(0 1)@2001-01-02]';
SELECT tgeogpoint 'SRID=7844;{Point(1 1)@2001-01-01 08:00:00,SRID=4269;Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00}';
SELECT tgeogpoint 'SRID=7844;[Point(1 1)@2001-01-01 08:00:00,SRID=4269;Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';
SELECT tgeogpoint 'SRID=7844;{[Point(1 1)@2001-01-01 08:00:00],[SRID=4269;Point(2 2)@2001-01-01 08:05:00,Point(3 3)@2001-01-01 08:06:00]';

-------------------------------------------------------------------------------
-- typmod
-------------------------------------------------------------------------------

SELECT format_type(oid, -1) FROM (SELECT oid FROM pg_type WHERE typname = 'tgeompoint') t;
SELECT format_type(oid, tgeometry_typmod_in(ARRAY[cstring 'Instant','PointZ','5676']))
FROM (SELECT oid FROM pg_type WHERE typname = 'tgeompoint') t;
-- Each modifier is written, whichever others the column leaves open
SELECT format_type(oid, tgeompoint_typmod_in(ARRAY[cstring 'SequenceSet','Point','4326']))
FROM (SELECT oid FROM pg_type WHERE typname = 'tgeompoint') t;
SELECT format_type(oid, tgeompoint_typmod_in(ARRAY[cstring 'Sequence','5676']))
FROM (SELECT oid FROM pg_type WHERE typname = 'tgeompoint') t;
SELECT format_type(oid, tgeompoint_typmod_in(ARRAY[cstring '5676']))
FROM (SELECT oid FROM pg_type WHERE typname = 'tgeompoint') t;
SELECT format_type(oid, tgeompoint_typmod_in(ARRAY[cstring 'Sequence']))
FROM (SELECT oid FROM pg_type WHERE typname = 'tgeompoint') t;
SELECT format_type(oid, tgeogpoint_typmod_in(ARRAY[cstring 'Instant']))
FROM (SELECT oid FROM pg_type WHERE typname = 'tgeogpoint') t;
/* Errors */
SELECT tgeometry_typmod_in(ARRAY[cstring 'Instant', NULL,'5676']);
SELECT tgeometry_typmod_in(ARRAY[[cstring 'Instant'],[cstring 'PointZ'],[cstring '5676']]);
SELECT asEWKT(tgeompoint('') 'Point(0 1)@2001-01-01');

SELECT asEWKT(tgeompoint(Instant) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant) 'Point(0 1 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, PointZ) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Point, 4326) 'SRID=4326;Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(PointZ, 4326) 'SRID=4326;Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, Point, 4326) 'SRID=4326;Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, PointZ, 4326) 'SRID=4326;Point(0 1 0)@2001-01-01');

SELECT asEWKT(tgeompoint(Sequence) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence) '{Point(0 1 1)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, Point) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Point, 4326) 'SRID=4326;{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(PointZ, 4326) 'SRID=4326;{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, Point, 4326) 'SRID=4326;{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, PointZ, 4326) 'SRID=4326;{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');

SELECT asEWKT(tgeompoint(Sequence) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence) '[Point(0 1 1)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, Point) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Point, 4326) 'SRID=4326;[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(PointZ, 4326) 'SRID=4326;[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, Point, 4326) 'SRID=4326;[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, PointZ, 4326) 'SRID=4326;[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');

SELECT asEWKT(tgeompoint(SequenceSet) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02], [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02], [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02], [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02], [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Point, 4326) 'SRID=4326;{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02], [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(PointZ, 4326) 'SRID=4326;{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02], [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, Point, 4326) 'SRID=4326;{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02], [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ, 4326) 'SRID=4326;{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02], [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');

SELECT asEWKT(tgeogpoint(Instant,PointZ,4326) 'SRID=4326;Point(0 0 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(PointZ,4326) 'SRID=4326;Point(0 0 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Point) 'Point(0 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(PointZ) 'Point(0 0 0)@2001-01-01');

/* Errors */
SELECT tgeompoint(Instant,PointZ,5676,1234) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Instan,PointZ,5676) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Instant,PointZZ,5676) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Instant,Point,5676) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Instant,Polygon,5676) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(PointZZ,5676) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Polygon,5676) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Instant,PointZZ) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Instant,Polygon) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(PointZZ) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(Polygon) 'SRID=5676;Point(0 0 0)@2001-01-01';
SELECT tgeompoint(1, 2) '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-02}';

SELECT asEWKT(tgeompoint(Instant, PointZ) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, Point, 4326) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, Point, 4326) 'SRID=5434;Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, PointZ) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, PointZ) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(SequenceSet, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) 'Point(0 1)@2001-01-01');

SELECT asEWKT(tgeompoint(Instant, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, PointZ, 4326) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Instant, PointZ, 4326) 'SRID=5434;Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, PointZ) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(Sequence, PointZ) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(SequenceSet, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) 'Point(0 1 0)@2001-01-01');

SELECT asEWKT(tgeompoint(Instant, Point) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Instant, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, Point, 4326) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, Point, 4326) 'SRID=5434;{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(SequenceSet, Point) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');

SELECT asEWKT(tgeompoint(Instant, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Instant, PointZ) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, PointZ, 4326) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, PointZ, 4326) 'SRID=5434;{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(Sequence, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(SequenceSet, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');

SELECT asEWKT(tgeompoint(Instant, Point) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Instant, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, Point, 4326) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, Point, 4326) 'SRID=5434;[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(SequenceSet, Point) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');

SELECT asEWKT(tgeompoint(Instant, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Instant, PointZ) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, PointZ, 4326) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(Sequence, PointZ, 4326) 'SRID=5434;[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(SequenceSet, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');

SELECT asEWKT(tgeompoint(Instant, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Instant, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, Point, 4326) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, Point, 4326) 'SRID=5434;{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');

SELECT asEWKT(tgeompoint(Instant, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Instant, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(Sequence, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ, 4326) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeompoint(SequenceSet, PointZ, 4326) 'SRID=5434;{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');

-------------------------------------------------------------------------------/

SELECT asEWKT(tgeogpoint(Instant, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeogpoint(Instant, PointZ) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, Point) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Sequence, Point) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');

/* Errors */
SELECT asEWKT(tgeogpoint(Instant, PointZ) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) 'Point(0 1)@2001-01-01');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) 'Point(0 1)@2001-01-01');

SELECT asEWKT(tgeogpoint(Instant, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) 'Point(0 1 0)@2001-01-01');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) 'Point(0 1 0)@2001-01-01');

SELECT asEWKT(tgeogpoint(Instant, Point) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Instant, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) '{Point(0 1)@2001-01-01, Point(1 1)@2001-01-02}');

SELECT asEWKT(tgeogpoint(Instant, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Instant, PointZ) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Sequence, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(Sequence, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) '{Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02}');

SELECT asEWKT(tgeogpoint(Instant, Point) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(Instant, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) '[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02]');

SELECT asEWKT(tgeogpoint(Instant, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(Instant, PointZ) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(Sequence, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(Sequence, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) '[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02]');

SELECT asEWKT(tgeogpoint(Instant, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Instant, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, Point) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(SequenceSet, PointZ) '{[Point(0 1)@2001-01-01, Point(1 1)@2001-01-02],
  [Point(0 1)@2001-01-03, Point(1 1)@2001-01-04]}');

SELECT asEWKT(tgeogpoint(Instant, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Instant, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(Sequence, PointZ) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');
SELECT asEWKT(tgeogpoint(SequenceSet, Point) '{[Point(0 1 0)@2001-01-01, Point(1 1 1)@2001-01-02],
  [Point(0 1 0)@2001-01-03, Point(1 1 1)@2001-01-04]}');

-------------------------------------------------------------------------------
-- Constructor functions
-------------------------------------------------------------------------------

SELECT asEWKT(tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'));
SELECT asEWKT(tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'));
-- NULL
SELECT asEWKT(tgeompoint(NULL, timestamptz '2012-01-01 08:00:00'));
SELECT asEWKT(tgeogpoint(NULL, timestamptz '2012-01-01 08:00:00'));
/* Errors */
SELECT asEWKT(tgeompoint(geometry 'point empty', timestamptz '2001-01-01'));
SELECT asEWKT(tgeogpoint(geography 'point empty', timestamptz '2001-01-01'));

SELECT asEWKT(tgeompoint(ST_Point(1,1), tstzset '{2012-01-01, 2012-01-02, 2012-01-03}'));
SELECT asEWKT(tgeogpoint(ST_Point(1,1), tstzset '{2012-01-01, 2012-01-02, 2012-01-03}'));
-- NULL
SELECT asEWKT(tgeompoint(NULL, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}'));
SELECT asEWKT(tgeompoint(NULL, tstzset '{2012-01-01, 2012-01-02, 2012-01-03}'));

SELECT asEWKT(tgeompoint(ST_Point(1,1), tstzspan '[2012-01-01, 2012-01-03]'));
SELECT asEWKT(tgeogpoint(ST_Point(1,1), tstzspan '[2012-01-01, 2012-01-03]'));
SELECT asEWKT(tgeompoint(ST_Point(1,1), tstzspan '[2012-01-01, 2012-01-03]', 'step'));
SELECT asEWKT(tgeogpoint(ST_Point(1,1), tstzspan '[2012-01-01, 2012-01-03]', 'step'));
-- NULL
SELECT asEWKT(tgeompoint(NULL, tstzspan '[2012-01-01, 2012-01-03]'));
SELECT asEWKT(tgeogpoint(NULL, tstzspan '[2012-01-01, 2012-01-03]'));
/* Errors: the M coordinate states the time in the conversion to a geometry */
SELECT tgeompoint(geometry 'Point M(0 0 5)', timestamptz '2001-01-01');
SELECT tgeompoint(geometry 'Point M(0 0 5)', tstzset '{2001-01-01, 2001-01-02}');
SELECT tgeompoint(geometry 'Point M(0 0 5)', tstzspan '[2001-01-01, 2001-01-02]');
SELECT tgeogpoint(geography 'Point ZM(0 0 1 5)', tstzspanset '{[2001-01-01, 2001-01-02]}');
-- The M of the geometry an operation is given is not read
SELECT eDwithin(tgeompoint '[Point(0 0)@2001-01-01, Point(10 0)@2001-01-02]', geometry 'Point M(5 1 7)', 1),
  aDwithin(tgeompoint '[Point(0 0 1)@2001-01-01, Point(10 0 1)@2001-01-02]', geometry 'Point ZM(5 1 1 7)', 1);
SELECT tIntersects(tgeogpoint 'Point(5 0)@2001-01-01', geography 'Point M(5 0 7)'), eIntersects(tgeogpoint 'Point(5 0)@2001-01-01', geography 'Point M(5 0 7)'), tDistance(tgeompoint 'Point(5 0)@2001-01-01', geometry 'Point M(5 3 7)');

SELECT asEWKT(tgeompoint(ST_Point(1,1), tstzspanset '{[2012-01-01, 2012-01-03]}'));
SELECT asEWKT(tgeogpoint(ST_Point(1,1), tstzspanset '{[2012-01-01, 2012-01-03]}'));
SELECT asEWKT(tgeompoint(ST_Point(1,1), tstzspanset '{[2012-01-01, 2012-01-03]}', 'step'));
SELECT asEWKT(tgeogpoint(ST_Point(1,1), tstzspanset '{[2012-01-01, 2012-01-03]}', 'step'));
-- NULL
SELECT asEWKT(tgeompoint(NULL, tstzspanset '{[2012-01-01, 2012-01-03]}'));
SELECT asEWKT(tgeompoint(NULL, tstzspanset '{[2012-01-01, 2012-01-03]}'));

-------------------------------------------------------------------------------

DROP TABLE IF EXISTS tbl_tgeompointinst_test;
CREATE TEMP TABLE tbl_tgeompointinst_test AS SELECT k, unnest(instants(temp)) AS inst FROM tbl_tgeompoint_contseq;
WITH temp AS (
  SELECT numSequences(tgeompointSeqSetGaps(array_agg(inst ORDER BY getTime(inst)), '5 minutes'::interval, 5.0))
  FROM tbl_tgeompointinst_test GROUP BY k )
SELECT MAX(numSequences) FROM temp;
DROP TABLE tbl_tgeompointinst_test;

DROP TABLE IF EXISTS tbl_tgeogpointinst_test;
CREATE TEMP TABLE tbl_tgeogpointinst_test AS SELECT k, unnest(instants(temp)) AS inst FROM tbl_tgeogpoint_contseq;
WITH temp AS (
  SELECT numSequences(tgeogpointSeqSetGaps(array_agg(inst ORDER BY getTime(inst)), '5 minutes'::interval, 5.0))
  FROM tbl_tgeogpointinst_test GROUP BY k )
SELECT MAX(numSequences) FROM temp;
DROP TABLE tbl_tgeogpointinst_test;

-------------------------------------------------------------------------------

SELECT asEWKT(tgeompointSeq(ARRAY[
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'),
tgeompoint(ST_Point(2,2), timestamptz '2012-01-01 08:10:00'),
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 08:20:00')
], 'discrete'));
SELECT asEWKT(tgeogpointSeq(ARRAY[
tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'),
tgeogpoint(ST_Point(2,2), timestamptz '2012-01-01 08:10:00'),
tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 08:20:00')
], 'discrete'));

/* Errors */
SELECT tgeompointSeq(ARRAY[tgeompoint 'SRID=5676;Point(1 1)@2001-01-01', 'SRID=4326;Point(2 2)@2001-01-02'], 'discrete');
SELECT tgeompointSeq(ARRAY[tgeompoint 'Point(1 1)@2001-01-01', 'Point(2 2 2)@2001-01-02'], 'discrete');

-------------------------------------------------------------------------------

SELECT asEWKT(tgeompointSeq(ARRAY[
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'),
tgeompoint(ST_Point(2,2), timestamptz '2012-01-01 08:10:00'),
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 08:20:00')
]));
SELECT asEWKT(tgeogpointSeq(ARRAY[
tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'),
tgeogpoint(ST_Point(2,2), timestamptz '2012-01-01 08:10:00'),
tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 08:20:00')
]));

/* Errors */
SELECT tgeompointSeq(ARRAY[tgeompoint 'SRID=5676;Point(1 1)@2001-01-01', 'SRID=4326;Point(2 2)@2001-01-02']);
SELECT tgeompointSeq(ARRAY[tgeompoint 'Point(1 1)@2001-01-01', 'Point(2 2 2)@2001-01-02']);

-------------------------------------------------------------------------------

SELECT asEWKT(tgeompointSeqSet(ARRAY[
tgeompointSeq(ARRAY[
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'),
tgeompoint(ST_Point(2,2), timestamptz '2012-01-01 08:10:00'),
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 08:20:00')
]),
tgeompointSeq(ARRAY[
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 09:00:00'),
tgeompoint(ST_Point(2,2), timestamptz '2012-01-01 09:10:00'),
tgeompoint(ST_Point(1,1), timestamptz '2012-01-01 09:20:00')
])]));
SELECT asEWKT(tgeogpointSeqSet(ARRAY[
tgeogpointSeq(ARRAY[
tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 08:00:00'),
tgeogpoint(ST_Point(2,2), timestamptz '2012-01-01 08:10:00'),
tgeogpoint(ST_Point(3,3), timestamptz '2012-01-01 08:20:00')
]),
tgeogpointSeq(ARRAY[
tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 09:00:00'),
tgeogpoint(ST_Point(2,2), timestamptz '2012-01-01 09:10:00'),
tgeogpoint(ST_Point(1,1), timestamptz '2012-01-01 09:20:00')
])]));

/* Errors */
SELECT tgeompointSeqSet(ARRAY[tgeompoint '[SRID=5676;Point(1 1)@2001-01-01]', '[SRID=4326;Point(2 2)@2001-01-02]']);
SELECT tgeompointSeqSet(ARRAY[tgeompoint '[Point(1 1)@2001-01-01]', '[Point(2 2 2)@2001-01-02]']);

-------------------------------------------------------------------------------
-- Cast functions
-------------------------------------------------------------------------------

SELECT asEWKT(tgeogpoint(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(tgeogpoint(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}'));
SELECT asEWKT(tgeogpoint(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]'));
SELECT asEWKT(tgeogpoint(tgeompoint '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02], [Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]}'));

-------------------------------------------------------------------------------
-- Transformation functions
-------------------------------------------------------------------------------

SELECT asEWKT(tgeompointInst(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(setInterp(tgeompoint 'Point(1 1)@2001-01-01', 'discrete'));
SELECT asEWKT(setInterp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 'discrete'));
SELECT asEWKT(tgeompointSeq(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(tgeompointSeq(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(tgeompointSeqSet(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(tgeompointSeqSet(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(tgeompointSeqSet(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(tgeompointSeqSet(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
/* Errors */
SELECT asEWKT(tgeompointInst(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(tgeompointInst(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(tgeompointInst(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(setInterp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 'discrete'));
SELECT asEWKT(setInterp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 'discrete'));
SELECT asEWKT(tgeompointSeq(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));

SELECT asEWKT(tgeogpointInst(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(setInterp(tgeogpoint 'Point(1.5 1.5)@2001-01-01', 'discrete'));
SELECT asEWKT(setInterp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 'discrete'));
SELECT asEWKT(tgeogpointSeq(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(tgeogpointSeq(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(tgeogpointSeqSet(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(tgeogpointSeqSet(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asEWKT(tgeogpointSeqSet(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(tgeogpointSeqSet(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
/* Errors */
SELECT asEWKT(tgeogpointInst(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asEWKT(tgeogpointInst(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(tgeogpointInst(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
SELECT asEWKT(setInterp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 'discrete'));
SELECT asEWKT(setInterp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 'discrete'));
SELECT asEWKT(tgeogpointSeq(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

-------------------------------------------------------------------------------

SELECT asText(setInterp(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01]', 'linear'));
SELECT asText(setInterp(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03, Point(2 2)@2001-01-04]', 'linear'));
SELECT asText(setInterp(tgeompoint 'Interp=Step;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03, Point(2 2)@2001-01-04], [Point(3 3)@2001-01-05, Point(4 4)@2001-01-06]}', 'linear'));

-------------------------------------------------------------------------------
-- Modification functions
-------------------------------------------------------------------------------

SELECT asText(appendInstant(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-02'));
SELECT asText(appendInstant(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint 'Point(1 1)@2001-01-04'));
SELECT asText(appendInstant(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint 'Point(1 1)@2001-01-04'));
SELECT asText(appendInstant(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tgeompoint 'Point(1 1)@2001-01-06'));
SELECT asText(appendInstant(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint 'Point(1.5 1.5)@2001-01-02'));
SELECT asText(appendInstant(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint 'Point(1.5 1.5)@2001-01-04'));
SELECT asText(appendInstant(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint 'Point(1.5 1.5)@2001-01-04'));
SELECT asText(appendInstant(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tgeogpoint 'Point(1.5 1.5)@2001-01-06'));
-- The box of the appended sequence holds the geodesic of its last edge
SELECT stbox(appendInstant(tgeogpoint '[Point(0 50)@2001-01-01]', tgeogpoint 'Point(100 50)@2001-01-02')) = stbox(tgeogpoint '[Point(0 50)@2001-01-01, Point(100 50)@2001-01-02]');

SELECT asText(appendInstant(tgeompoint 'Point(1 1 1)@2001-01-01', tgeompoint 'Point(1 1 1)@2001-01-02'));
SELECT asText(appendInstant(tgeompoint '{Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03}', tgeompoint 'Point(1 1 1)@2001-01-04'));
SELECT asText(appendInstant(tgeompoint '[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint 'Point(1 1 1)@2001-01-04'));
SELECT asText(appendInstant(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03]', tgeompoint 'Point(1 1 1)@2001-01-04'));
SELECT asText(appendInstant(tgeompoint '{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint 'Point(1 1 1)@2001-01-06'));
SELECT asText(appendInstant(tgeompoint 'Interp=Step;{[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(1 1 1)@2001-01-03],[Point(3 3 3)@2001-01-04, Point(3 3 3)@2001-01-05]}', tgeompoint 'Point(1 1 1)@2001-01-06'));
SELECT asText(appendInstant(tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-01', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-02'));
SELECT asText(appendInstant(tgeogpoint '{Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03}', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-04'));
SELECT asText(appendInstant(tgeogpoint '[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03]', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-04'));
SELECT asText(appendInstant(tgeogpoint '{[Point(1.5 1.5 1.5)@2001-01-01, Point(2.5 2.5 2.5)@2001-01-02, Point(1.5 1.5 1.5)@2001-01-03],[Point(3.5 3.5 3.5)@2001-01-04, Point(3.5 3.5 3.5)@2001-01-05]}', tgeogpoint 'Point(1.5 1.5 1.5)@2001-01-06'));

SELECT asText(appendInstant(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'Point(3 3)@2001-01-03'));
SELECT asText(appendInstant(tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'Point(3 3)@2001-01-04'));
/* Errors */
SELECT asText(appendInstant(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}', tgeompoint 'Point(3 3)@2001-01-02'));
SELECT asText(appendInstant(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}', tgeompoint 'Point(3 3 3)@2001-01-03'));
SELECT asText(appendInstant(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}', tgeompoint 'SRID=5676;Point(3 3)@2001-01-03'));
SELECT asText(appendInstant(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'Point(3 3)@2001-01-02'));
SELECT asText(appendInstant(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'Point(3 3 3)@2001-01-03'));
SELECT asText(appendInstant(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', tgeompoint 'SRID=5676;Point(3 3)@2001-01-03'));
-- An instant at an excluded end takes its place, and an excluded start stays excluded
SELECT asText(appendInstant(tgeogpoint '[Point(1 5)@2001-01-01, Point(3 1)@2001-01-02)', tgeogpoint 'Point(3 1)@2001-01-02'));
SELECT asText(appendInstant(tgeogpoint '(Point(1 5)@2001-01-01, Point(3 1)@2001-01-02)', tgeogpoint 'Point(3 1)@2001-01-02'));

-------------------------------------------------------------------------------

SELECT asText(merge(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-02'));
SELECT asText(merge(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}'));
SELECT asText(merge(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}'));
SELECT asText(merge(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05]'));
SELECT asText(merge(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(2 2)@2001-01-04, Point(1 1)@2001-01-05]'));
SELECT asText(merge(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', tgeompoint '{[Point(1 1)@2001-01-05, Point(2 2)@2001-01-06, Point(1 1)@2001-01-07],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}'));
SELECT asText(merge(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', tgeompoint '{[Point(2 2)@2001-01-06, Point(1 1)@2001-01-07],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}'));

SELECT asText(merge(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tgeogpoint 'Point(1.5 1.5)@2001-01-02'));
SELECT asText(merge(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '{Point(1.5 1.5)@2001-01-03, Point(2.5 2.5)@2001-01-04, Point(1.5 1.5)@2001-01-05}'));
SELECT asText(merge(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tgeogpoint '{Point(2.5 2.5)@2001-01-04, Point(1.5 1.5)@2001-01-05}'));
SELECT asText(merge(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '[Point(1.5 1.5)@2001-01-03, Point(2.5 2.5)@2001-01-04, Point(1.5 1.5)@2001-01-05]'));
SELECT asText(merge(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tgeogpoint '[Point(2.5 2.5)@2001-01-04, Point(1.5 1.5)@2001-01-05]'));
SELECT asText(merge(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(1.5 1.5)@2001-01-04, Point(1.5 1.5)@2001-01-05]}', tgeogpoint '{[Point(1.5 1.5)@2001-01-05, Point(2.5 2.5)@2001-01-06, Point(1.5 1.5)@2001-01-07],[Point(1.5 1.5)@2001-01-08, Point(1.5 1.5)@2001-01-09]}'));
SELECT asText(merge(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(1.5 1.5)@2001-01-04, Point(1.5 1.5)@2001-01-05]}', tgeogpoint '{[Point(2.5 2.5)@2001-01-06, Point(1.5 1.5)@2001-01-07],[Point(1.5 1.5)@2001-01-08, Point(1.5 1.5)@2001-01-09]}'));

SELECT asText(merge(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asText(merge(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}'));
SELECT asText(merge(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint '{Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}'));
SELECT asText(merge(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-01'));

-- Merging step sequences that meet at a shared timestamp keeps the
-- inclusive side's value at the seam: splitting a step sequence with
-- atTime/minusTime at an interior timestamp and merging the pieces back
-- together must return the original value
SELECT tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03]' =
  merge(atTime(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'),
    minusTime(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT st_astext(valueAtTimestamp(merge(atTime(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'),
    minusTime(tgeompoint 'Interp=Step;[Point(1 1 1)@2001-01-01, Point(2 2 2)@2001-01-02, Point(3 3 3)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]')), timestamptz '2001-01-02'));

/* Errors */
SELECT merge(tgeompoint 'SRID=5676;Point(1 1)@2001-01-01', tgeompoint 'Point(1 1)@2001-01-02');
SELECT merge(tgeompoint 'Point(1 1)@2001-01-01', tgeompoint 'Point(1 1 1)@2001-01-02');
SELECT merge(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(2 2)@2001-01-02, Point(2 2)@2001-01-03, Point(1 1)@2001-01-04}');
SELECT merge(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(2 2)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}');
SELECT merge(tgeompoint 'SRID=5676;{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}');
SELECT merge(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tgeompoint '{Point(1 1 1)@2001-01-03, Point(2 2 2)@2001-01-04, Point(1 1 1)@2001-01-05}');
SELECT merge(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(2 2)@2001-01-02, Point(2 2)@2001-01-03, Point(1 1)@2001-01-04]');
SELECT merge(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(2 2)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05]');
SELECT merge(tgeompoint 'SRID=5676;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05]');
SELECT merge(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tgeompoint '[Point(1 1 1)@2001-01-03, Point(2 2 2)@2001-01-04, Point(1 1 1)@2001-01-05]');
SELECT merge(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', tgeompoint '{[Point(2 2)@2001-01-04, Point(2 2)@2001-01-05, Point(1 1)@2001-01-06],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}');
SELECT merge(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', tgeompoint '{[Point(2 2)@2001-01-05, Point(2 2)@2001-01-06, Point(1 1)@2001-01-07],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}');
SELECT merge(tgeompoint 'SRID=5676;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', tgeompoint '{[Point(1 1)@2001-01-05, Point(1 1)@2001-01-06],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}');
SELECT merge(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', tgeompoint '{[Point(1 1 1)@2001-01-05, Point(1 1 1)@2001-01-06],[Point(1 1 1)@2001-01-08, Point(1 1 1)@2001-01-09]}');

-------------------------------------------------------------------------------

SELECT asText(merge(ARRAY[tgeompoint 'Point(1 1)@2001-01-01', 'Point(1 1)@2001-01-02']));
SELECT asText(merge(ARRAY[tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}', '{Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}']));
SELECT asText(merge(ARRAY[tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}', '{Point(3 3)@2001-01-03, Point(4 4)@2001-01-04}']));
SELECT asText(merge(ARRAY[tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', '[Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]']));
SELECT asText(merge(ARRAY[tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', '[Point(3 3)@2001-01-03, Point(4 4)@2001-01-04]']));
SELECT asText(merge(ARRAY[tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 3)@2001-01-03, Point(4 4)@2001-01-04]}',
  '{[Point(4 4)@2001-01-04, Point(5 5)@2001-01-05], [Point(6 6)@2001-01-06, Point(7 7)@2001-01-07]}']));
SELECT asText(merge(ARRAY[tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]}', '{[Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]}']));
SELECT asText(merge(ARRAY [tgeompoint 'Point(1 1)@2001-01-01', '{Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}']));
SELECT asText(merge(ARRAY [tgeompoint 'Point(1 1)@2001-01-01', 'Point(1 1)@2001-01-01']));
SELECT asText(merge(ARRAY [tgeompoint 'Point(1 1)@2001-01-01', 'Point(1 1)@2001-01-01']));

/* Errors */
SELECT merge(ARRAY [tgeompoint 'SRID=5676;Point(1 1)@2001-01-01', 'Point(1 1)@2001-01-02']);
SELECT merge(ARRAY [tgeompoint 'Point(1 1)@2001-01-01', 'Point(1 1 1)@2001-01-02']);
SELECT merge(ARRAY [tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '{Point(2 2)@2001-01-02, Point(2 2)@2001-01-03, Point(1 1)@2001-01-04}']);
SELECT merge(ARRAY [tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '{Point(2 2)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}']);
SELECT merge(ARRAY [tgeompoint 'SRID=5676;{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '{Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05}']);
SELECT merge(ARRAY [tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '{Point(1 1 1)@2001-01-03, Point(2 2 2)@2001-01-04, Point(1 1 1)@2001-01-05}']);
SELECT merge(ARRAY [tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[Point(2 2)@2001-01-02, Point(2 2)@2001-01-03, Point(1 1)@2001-01-04]']);
SELECT merge(ARRAY [tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[Point(2 2)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05]']);
SELECT merge(ARRAY [tgeompoint 'SRID=5676;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[Point(1 1)@2001-01-03, Point(2 2)@2001-01-04, Point(1 1)@2001-01-05]']);
SELECT merge(ARRAY [tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '[Point(1 1 1)@2001-01-03, Point(2 2 2)@2001-01-04, Point(1 1 1)@2001-01-05]']);
SELECT merge(ARRAY [tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', '{[Point(2 2)@2001-01-04, Point(2 2)@2001-01-05, Point(1 1)@2001-01-06],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}']);
SELECT merge(ARRAY [tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', '{[Point(2 2)@2001-01-05, Point(2 2)@2001-01-06, Point(1 1)@2001-01-07],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}']);
SELECT merge(ARRAY [tgeompoint 'SRID=5676;{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', '{[Point(1 1)@2001-01-05, Point(1 1)@2001-01-06],[Point(1 1)@2001-01-08, Point(1 1)@2001-01-09]}']);
SELECT merge(ARRAY [tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(1 1)@2001-01-04, Point(1 1)@2001-01-05]}', '{[Point(1 1 1)@2001-01-05, Point(1 1 1)@2001-01-06],[Point(1 1 1)@2001-01-08, Point(1 1 1)@2001-01-09]}']);

-------------------------------------------------------------------------------
-- Accessor functions
-------------------------------------------------------------------------------

SELECT tempSubtype(tgeompoint 'Point(1 1)@2001-01-01');
SELECT tempBasetype(tgeompoint 'Point(1 1)@2001-01-01');
SELECT tempSubtype(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT tempSubtype(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT tempSubtype(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT tempSubtype(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT tempSubtype(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT tempSubtype(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT tempSubtype(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT memSize(tgeompoint 'Point(1 1)@2001-01-01') > 0;
SELECT memSize(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}') > 0;
SELECT memSize(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]') > 0;
SELECT memSize(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}') > 0;
SELECT memSize(tgeogpoint 'Point(1.5 1.5)@2001-01-01') > 0;
SELECT memSize(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}') > 0;
SELECT memSize(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]') > 0;
SELECT memSize(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}') > 0;

SELECT stbox(tgeompoint 'Point(1 1)@2001-01-01');
SELECT round(stbox(tgeogpoint 'Point(1.5 1.5)@2001-01-01'), 13);

-- The box of a geodetic temporal point holds the great circles it travels: a
-- trip from Point(10 60) to Point(50 60) reaches latitude 61.518762, which
-- neither of its positions states, and one whose positions lie more than half
-- the globe apart in longitude crosses the antimeridian and spans them all
SELECT stbox(tgeogpoint '[Point(10 60)@2001-01-01, Point(50 60)@2001-01-02]');
SELECT stbox(tgeogpoint '[Point(-170 60)@2001-01-01, Point(170 60)@2001-01-02]');
SELECT stbox(tgeogpoint '[Point(10 60)@2001-01-01, Point(50 60)@2001-01-02]')
  && stbox 'SRID=4326;GEODSTBOX X((20 61),(40 62))' AS the_box_meets_what_the_trip_reaches;
-- A step interpolation holds each position until the next, and a planar point
-- travels the straight line in longitude and latitude, so each keeps the box
-- of its positions
SELECT stbox(tgeogpoint 'Interp=Step;[Point(10 60)@2001-01-01, Point(50 60)@2001-01-02]');
SELECT stbox(tgeompoint 'SRID=4326;[Point(10 60)@2001-01-01, Point(50 60)@2001-01-02]');

SELECT ST_AsEWKT(getValue(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT ST_AsEWKT(getValue(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
/* Errors */
SELECT ST_AsEWKT(getValue(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT ST_AsEWKT(getValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT ST_AsEWKT(getValue(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsEWKT(getValue(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT ST_AsEWKT(getValue(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT ST_AsEWKT(getValue(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

SELECT asEWKT(getValues(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(getValues(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(getValues(tgeompoint '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-02}'));
SELECT asEWKT(getValues(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(getValues(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(getValues(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(getValues(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asEWKT(getValues(tgeogpoint '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-02}'));
SELECT asEWKT(getValues(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(getValues(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

SELECT ST_AsEWKT(startValue(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT ST_AsEWKT(startValue(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT ST_AsEWKT(startValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT ST_AsEWKT(startValue(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsEWKT(startValue(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT ST_AsEWKT(startValue(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT ST_AsEWKT(startValue(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT ST_AsEWKT(startValue(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

SELECT ST_AsEWKT(endValue(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT ST_AsEWKT(endValue(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT ST_AsEWKT(endValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT ST_AsEWKT(endValue(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT ST_AsEWKT(endValue(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT ST_AsEWKT(endValue(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT ST_AsEWKT(endValue(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT ST_AsEWKT(endValue(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

SELECT ST_AsEWKT(valueN(tgeompoint 'Point(1 1)@2001-01-01', 1));
SELECT ST_AsEWKT(valueN(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 1));
SELECT ST_AsEWKT(valueN(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 1));
SELECT ST_AsEWKT(valueN(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 1));
SELECT ST_AsEWKT(valueN(tgeogpoint 'Point(1.5 1.5)@2001-01-01', 1));
SELECT ST_AsEWKT(valueN(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 1));
SELECT ST_AsEWKT(valueN(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 1));
SELECT ST_AsEWKT(valueN(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 1));

SELECT getTimestamp(tgeompoint 'Point(1 1)@2001-01-01');
SELECT getTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
/* Errors */
SELECT getTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT getTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT getTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT getTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT getTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT getTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT getTime(tgeompoint 'Point(1 1)@2001-01-01');
SELECT getTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT getTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT getTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT getTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT getTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT getTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT getTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT timeSpan(tgeompoint 'Point(1 1)@2001-01-01');
SELECT timeSpan(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT timeSpan(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT timeSpan(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT timeSpan(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT timeSpan(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT timeSpan(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT timeSpan(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT duration(tgeompoint 'Point(1 1)@2001-01-01', true);
SELECT duration(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', true);
SELECT duration(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', true);
SELECT duration(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', true);
SELECT duration(tgeogpoint 'Point(1.5 1.5)@2001-01-01', true);
SELECT duration(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', true);
SELECT duration(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', true);
SELECT duration(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', true);

SELECT duration(tgeompoint 'Point(1 1)@2001-01-01');
SELECT duration(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT duration(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT duration(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT duration(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT duration(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT duration(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT duration(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT numSequences(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT numSequences(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT numSequences(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT numSequences(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
/* Errors */
SELECT numSequences(tgeompoint 'Point(1 1)@2001-01-01');
SELECT numSequences(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT numSequences(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT numSequences(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');

SELECT asEWKT(startSequence(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(startSequence(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(startSequence(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(startSequence(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
/* Errors */
SELECT asEWKT(startSequence(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(startSequence(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(startSequence(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(startSequence(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));

SELECT asEWKT(endSequence(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(endSequence(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(endSequence(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(endSequence(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
/* Errors */
SELECT asEWKT(endSequence(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(endSequence(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(endSequence(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(endSequence(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));

SELECT asEWKT(sequenceN(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 1));
SELECT asEWKT(sequenceN(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 1));
SELECT asEWKT(sequenceN(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 1));
SELECT asEWKT(sequenceN(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 1));
/* Errors */
SELECT asEWKT(sequenceN(tgeompoint 'Point(1 1)@2001-01-01', 1));
SELECT asEWKT(sequenceN(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 1));
SELECT asEWKT(sequenceN(tgeogpoint 'Point(1.5 1.5)@2001-01-01', 1));
SELECT asEWKT(sequenceN(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 1));

SELECT asEWKT(sequences(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(sequences(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(sequences(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(sequences(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));
/* Errors */
SELECT asEWKT(sequences(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(sequences(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(sequences(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(sequences(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));

SELECT numInstants(tgeompoint 'Point(1 1)@2001-01-01');
SELECT numInstants(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT numInstants(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT numInstants(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT numInstants(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT numInstants(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT numInstants(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT numInstants(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');
-- A geography sequence drops a middle instant where the doubles prove it on the
-- path: on the equator, on one meridian and at the middle a half turn proves,
-- and keeps one only floating trigonometry places on its arc; two pieces cut
-- at an instant a restriction constructs merge back into one segment
SELECT numInstants(tgeogpoint '[Point(0 0)@2001-01-01, Point(1 0)@2001-01-02, Point(2 0)@2001-01-03]');
SELECT numInstants(tgeogpoint '[Point(5 0)@2001-01-01, Point(5 1)@2001-01-02, Point(5 2)@2001-01-03]');
SELECT numInstants(tgeogpoint '[Point(12 3)@2001-01-01, Point(10 0)@2001-01-02, Point(8 -3)@2001-01-03]');
SELECT numInstants(tgeogpoint '[Point(1 1)@2001-01-01, Point(1.4996952201137808 2.0000760948915994)@2001-01-02, Point(2 3)@2001-01-03]');
SELECT numInstants(merge(atTime(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 3)@2001-01-02]', tstzspan '[2001-01-01, 2001-01-01 07:00]'), atTime(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 3)@2001-01-02]', tstzspan '[2001-01-01 07:00, 2001-01-02]')));

SELECT asEWKT(startInstant(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(startInstant(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(startInstant(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(startInstant(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(startInstant(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(startInstant(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asEWKT(startInstant(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(startInstant(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

SELECT asEWKT(endInstant(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(endInstant(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(endInstant(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(endInstant(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(endInstant(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(endInstant(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asEWKT(endInstant(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(endInstant(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

SELECT asEWKT(instantN(tgeompoint 'Point(1 1)@2001-01-01', 1));
SELECT asEWKT(instantN(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 1));
SELECT asEWKT(instantN(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 1));
SELECT asEWKT(instantN(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 1));
SELECT asEWKT(instantN(tgeogpoint 'Point(1.5 1.5)@2001-01-01', 1));
SELECT asEWKT(instantN(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 1));
SELECT asEWKT(instantN(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 1));
SELECT asEWKT(instantN(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 1));

SELECT asEWKT(instants(tgeompoint 'Point(1 1)@2001-01-01'));
SELECT asEWKT(instants(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}'));
SELECT asEWKT(instants(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]'));
SELECT asEWKT(instants(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}'));
SELECT asEWKT(instants(tgeogpoint 'Point(1.5 1.5)@2001-01-01'));
SELECT asEWKT(instants(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}'));
SELECT asEWKT(instants(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]'));
SELECT asEWKT(instants(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}'));

SELECT numTimestamps(tgeompoint 'Point(1 1)@2001-01-01');
SELECT numTimestamps(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT numTimestamps(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT numTimestamps(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT numTimestamps(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT numTimestamps(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT numTimestamps(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT numTimestamps(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT startTimestamp(tgeompoint 'Point(1 1)@2001-01-01');
SELECT startTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT startTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT startTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT startTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT startTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT startTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT startTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT endTimestamp(tgeompoint 'Point(1 1)@2001-01-01');
SELECT endTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT endTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT endTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT endTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT endTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT endTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT endTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

SELECT timestampN(tgeompoint 'Point(1 1)@2001-01-01', 1);
SELECT timestampN(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', 1);
SELECT timestampN(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', 1);
SELECT timestampN(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', 1);
SELECT timestampN(tgeogpoint 'Point(1.5 1.5)@2001-01-01', 1);
SELECT timestampN(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', 1);
SELECT timestampN(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', 1);
SELECT timestampN(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', 1);

SELECT timestamps(tgeompoint 'Point(1 1)@2001-01-01');
SELECT timestamps(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT timestamps(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT timestamps(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT timestamps(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT timestamps(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT timestamps(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT timestamps(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

-------------------------------------------------------------------------------
-- Shift and scale functions
-------------------------------------------------------------------------------

SELECT asEWKT(shiftTime(tgeompoint 'Point(1 1)@2001-01-01', '5 min'));
SELECT asEWKT(shiftTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '5 min'));
SELECT asEWKT(shiftTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '5 min'));
SELECT asEWKT(shiftTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', '5 min'));
SELECT asEWKT(shiftTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', '5 min'));
SELECT asEWKT(shiftTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', '5 min'));
SELECT asEWKT(shiftTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', '5 min'));
SELECT asEWKT(shiftTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', '5 min'));

SELECT asEWKT(scaleTime(tgeompoint 'Point(1 1)@2001-01-01', '1 day'));
SELECT asEWKT(scaleTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '1 day'));
SELECT asEWKT(scaleTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '1 day'));
SELECT asEWKT(scaleTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', '1 day'));
SELECT asEWKT(scaleTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', '1 day'));
SELECT asEWKT(scaleTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', '1 day'));
SELECT asEWKT(scaleTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', '1 day'));
SELECT asEWKT(scaleTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', '1 day'));

SELECT asEWKT(shiftScaleTime(tgeompoint 'Point(1 1)@2001-01-01', '1 day', '1 day'));
SELECT asEWKT(shiftScaleTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', '1 day', '1 day'));
SELECT asEWKT(shiftScaleTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', '1 day', '1 day'));
SELECT asEWKT(shiftScaleTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', '1 day', '1 day'));
SELECT asEWKT(shiftScaleTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', '1 day', '1 day'));
SELECT asEWKT(shiftScaleTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', '1 day', '1 day'));
SELECT asEWKT(shiftScaleTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', '1 day', '1 day'));
SELECT asEWKT(shiftScaleTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', '1 day', '1 day'));

/* Errors */
SELECT asEWKT(scaleTime(tgeompoint 'Point(1 1)@2001-01-01', '0'));
SELECT asEWKT(scaleTime(tgeompoint 'Point(1 1)@2001-01-01', '-1 day'));

-- Occurrences of a trip at the origins of three days
SELECT asEWKT(occurrence(tgeompoint '[Point(0 0)@2026-01-14 23:30:00+00, Point(2 0)@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00', '2026-01-16 23:00:00+00'));
SELECT occurrenceOrigins(tgeogpoint '[Point(4.35 50.85)@2026-01-14 23:30:00+00, Point(4.40 50.85)@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00',
  tstzset '{2026-01-14 23:00:00+00, 2026-01-15 23:00:00+00, 2026-01-16 23:00:00+00}',
  tstzspan '[2026-01-16 00:00:00+00, 2026-01-17 00:00:00+00]');
SELECT origin, asEWKT(occurrence) FROM occurrences(
  tgeompoint '[Point(0 0)@2026-01-14 23:30:00+00, Point(2 0)@2026-01-15 00:30:00+00]',
  '2026-01-14 23:00:00+00',
  tstzset '{2026-01-14 23:00:00+00, 2026-01-15 23:00:00+00, 2026-01-16 23:00:00+00}',
  tstzspan '[2026-01-15 00:00:00+00, 2026-01-16 00:00:00+00]');

-------------------------------------------------------------------------------
-- Stops function
-------------------------------------------------------------------------------

SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]')));
SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]')));

SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', 50.0)));
SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', 50.0)));

SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', interval '1 min')));
SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', interval '1 min')));

SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', 50.0, '1 min')));
SELECT MAX(numInstants(stops(tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]', 50.0, '1 min')));

SELECT MAX(numInstants(stops(tgeompoint '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]}', 10.0, '1 min')));
SELECT MAX(numInstants(stops(tgeompoint '{[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02, Point(2 2)@2001-01-03, Point(2 2)@2001-01-04]}', 10.0, '1 min')));

-- The size of the region is the greatest distance between two of its points.
-- The three fixes below are the corners of an equilateral triangle of side 10,
-- so every pair is 10 apart and the region they occupy is 10 across. A
-- rectangle drawn around them is larger than that -- the one on any side
-- measures 10 by 8.660254, a diagonal of 13.228757 -- which is the figure and
-- not the points.
SELECT numInstants(stops(tgeompoint '[Point(0 0)@2001-01-01,
  Point(10 0)@2001-01-02, Point(5 8.660254)@2001-01-03]', 11.0, '1 day'));
-- No pair is within 9, so no stretch of it stays within 9
SELECT stops(tgeompoint '[Point(0 0)@2001-01-01,
  Point(10 0)@2001-01-02, Point(5 8.660254)@2001-01-03]', 9.0, '1 day');

-- The same triangle in a geography, with sides of about 1000 m at latitude 60,
-- where a degree of longitude is half a degree of latitude: the region is
-- about 1000 m across whatever the shape of the axes, and the distance is
-- read on the spheroid
SELECT numInstants(stops(tgeogpoint '[Point(0 60)@2001-01-01,
  Point(0.0179664 60)@2001-01-02, Point(0.0089832 60.0077795)@2001-01-03]',
  1100.0, '1 day'));
SELECT stops(tgeogpoint '[Point(0 60)@2001-01-01,
  Point(0.0179664 60)@2001-01-02, Point(0.0089832 60.0077795)@2001-01-03]',
  900.0, '1 day');

-- A stop that begins at the first instant takes the lower bound of the
-- sequence, and one that ends at the last instant its upper bound. The first
-- stay reaches the 2 days only by counting from its excluded first instant,
-- since the span (t1, t3] lasts t3 - t1.
SELECT asText(stops(tgeompoint '(Point(0 0)@2001-01-01, Point(5 0)@2001-01-02,
  Point(8 0)@2001-01-03, Point(900 0)@2001-01-04]', 154.0, '2 days'));
SELECT asText(stops(tgeompoint '[Point(900 0)@2001-01-01, Point(0 0)@2001-01-02,
  Point(5 0)@2001-01-03, Point(8 0)@2001-01-04)', 154.0, '2 days'));
SELECT asText(stops(tgeompoint '(Point(0 0)@2001-01-01, Point(5 0)@2001-01-02,
  Point(8 0)@2001-01-03)', 154.0, '2 days'));
-- A stop inside the sequence keeps both of its bounds
SELECT asText(stops(tgeompoint '(Point(900 0)@2001-01-01, Point(0 0)@2001-01-02,
  Point(5 0)@2001-01-03, Point(8 0)@2001-01-04, Point(900 0)@2001-01-05)',
  154.0, '2 days'));
-- Each sequence of a sequence set gives its own bounds to its stops
SELECT asText(stops(tgeompoint '{(Point(0 0)@2001-01-01, Point(5 0)@2001-01-02,
  Point(8 0)@2001-01-03), [Point(900 0)@2001-01-05, Point(0 0)@2001-01-06,
  Point(5 0)@2001-01-07, Point(8 0)@2001-01-08)}', 154.0, '2 days'));
-- Two sequences meeting at one timestamp keep their stops apart there
SELECT asText(stops(tgeompoint '{[Point(0 0)@2001-01-01, Point(0 0)@2001-01-02),
  [Point(100 0)@2001-01-02, Point(100 0)@2001-01-03]}', 1.0, '12 hours'));
-- A stay beginning after the value leaves the area of an earlier instant is
-- found from its first instant, alone, followed by more of the stay, and
-- after a stay too short to be a stop
SELECT asText(stops(tgeompoint '[Point(900 0)@2001-01-01, Point(0 0)@2001-01-02,
  Point(5 0)@2001-01-05, Point(8 0)@2001-01-09]', 154.0, '5 days'));
SELECT asText(stops(tgeompoint '[Point(900 0)@2001-01-01, Point(0 0)@2001-01-02,
  Point(5 0)@2001-01-05, Point(8 0)@2001-01-09, Point(6 0)@2001-01-13,
  Point(900 0)@2001-01-14]', 154.0, '5 days'));
SELECT asText(stops(tgeompoint '[Point(0 0)@2001-01-01, Point(5 0)@2001-01-02,
  Point(500 0)@2001-01-03, Point(505 0)@2001-01-04, Point(508 0)@2001-01-09]',
  154.0, '5 days'));

-------------------------------------------------------------------------------
-- Ever/always comparison functions
-------------------------------------------------------------------------------

SELECT tgeompoint 'Point(1 1)@2001-01-01' ?= ST_Point(1,1);
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ?= ST_Point(1,1);
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(1 1)@2001-01-02}' ?= ST_Point(2,2);
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ?= ST_Point(1,1);
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ?= ST_Point(1,1);
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' ?= ST_Point(1.5,1.5);
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' ?= ST_Point(1.5,1.5);
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' ?= ST_Point(1.5,1.5);
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' ?= ST_Point(1.5,1.5);

SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02}' ?= geometry 'Point(1.5 1.5)';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(1 1)@2001-01-02]' ?= geometry 'Point(1 1)';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]' ?= geometry 'Point(2 2)';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]' ?= geometry 'Point(1.5 1.5)';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(2 2)@2001-01-03, Point(1 1)@2001-01-04]}' ?= geometry 'Point(0 0)';
SELECT tgeompoint 'Interp=Step;[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]' ?= geometry 'Point(1.5 1.5)';

SELECT tgeompoint '[Point(1 1 1)@2001-01-01, Point(3 3 3)@2001-01-03]' ?= geometry 'Point(2 2 2)';

SELECT tgeompoint 'Point(1 1)@2001-01-01' ?= geometry 'Point empty';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' ?= geometry 'Point empty';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' ?= geometry 'Point empty';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' ?= geometry 'Point empty';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' ?= geography 'Point empty';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' ?= geography 'Point empty';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' ?= geography 'Point empty';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' ?= geography 'Point empty';
SELECT tgeogpoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]' ?= geography 'POINT(1.49988573656168 1.5000570914792)';

SELECT tgeompoint 'Point(1 1)@2001-01-01' ?<> geometry 'Point(1 1)';
SELECT tgeompoint 'Point(1 1)@2001-01-01' ?<> geometry 'Point empty';

SELECT tgeompoint 'Point(1 1)@2001-01-01' ?= geometry 'Linestring(1 1,2 2)';
SELECT tgeogpoint 'Point(1 1)@2001-01-01' ?= geography 'Linestring(1 1,2 2)';

/* Errors */
SELECT tgeompoint 'Point(1 1)@2001-01-01' ?= geometry 'SRID=5676;Point(1 1)';
SELECT tgeompoint 'Point(1 1)@2001-01-01' ?= geometry 'Point(1 1 1)';
SELECT tgeogpoint 'Point(1 1)@2001-01-01' ?= geography 'SRID=4283;Point(1 1)';
SELECT tgeogpoint 'Point(1 1)@2001-01-01' ?= geography 'Point(1 1 1)';

SELECT tgeompoint 'Point(1 1)@2001-01-01' %= ST_Point(1,1);
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' %= ST_Point(1,1);
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' %= ST_Point(1,1);
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' %= ST_Point(1,1);
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' %= ST_Point(1.5,1.5);
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' %= ST_Point(1.5,1.5);
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' %= ST_Point(1.5,1.5);
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' %= ST_Point(1.5,1.5);

SELECT tgeompoint 'Point(1 1)@2001-01-01' %= geometry 'Point empty';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' %= geometry 'Point empty';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' %= geometry 'Point empty';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' %= geometry 'Point empty';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' %= geography 'Point empty';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' %= geography 'Point empty';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' %= geography 'Point empty';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' %= geography 'Point empty';

SELECT tgeompoint 'Point(1 1)@2001-01-01' %<> geometry 'Point(1 1)';
SELECT tgeompoint 'Point(1 1)@2001-01-01' %<> geometry 'Point empty';

SELECT tgeompoint 'Point(1 1)@2001-01-01' %= geometry 'Linestring(1 1,2 2)';
SELECT tgeogpoint 'Point(1 1)@2001-01-01' %= geography 'Linestring(1 1,2 2)';

/* Errors */
SELECT tgeompoint 'Point(1 1)@2001-01-01' %= geometry 'SRID=5676;Point(1 1)';
SELECT tgeompoint 'Point(1 1)@2001-01-01' %= geometry 'Point(1 1 1)';
SELECT tgeogpoint 'Point(1 1)@2001-01-01' %= geography 'SRID=4283;Point(1 1)';
SELECT tgeogpoint 'Point(1 1)@2001-01-01' %= geography 'Point(1 1 1)';

-------------------------------------------------------------------------------
-- Restriction functions
-------------------------------------------------------------------------------

SELECT asText(atValue(tgeompoint 'Point(1 1)@2001-01-01', ST_Point(1,1)));
SELECT asText(atValue(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', ST_Point(1,1)));
SELECT asText(atValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', ST_Point(1,1)));
SELECT asText(atValue(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', ST_Point(1,1)));
SELECT asText(atValue(tgeogpoint 'Point(1.5 1.5)@2001-01-01', ST_Point(1.5,1.5)));
SELECT asText(atValue(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', ST_Point(1.5,1.5)));
SELECT asText(atValue(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', ST_Point(1.5,1.5)));
SELECT asText(atValue(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', ST_Point(1.5,1.5)));

SELECT asText(atValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point empty'));
SELECT asText(atValue(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty'));
SELECT asText(atValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty'));
SELECT asText(atValue(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty'));
SELECT asText(atValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'Point empty'));
SELECT asText(atValue(tgeogpoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geography 'Point empty'));
SELECT asText(atValue(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geography 'Point empty'));
SELECT asText(atValue(tgeogpoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geography 'Point empty'));

/* Roundoff errors */
SELECT asText(atValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', ST_MakePoint(1.0 - 1e-16, 1.0 - 1e-16)));
SELECT asText(atValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', ST_MakePoint(1.0 - 1e-17, 1.0 - 1e-17)));
SELECT asText(atValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', ST_MakePoint(1.0 + 1e-16, 1.0 + 1e-16)));

SELECT asText(atValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1,2 2)'));
SELECT asText(atValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'Linestring(1 1,2 2)'));

/* Errors */
SELECT atValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT atValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1 1)');
SELECT atValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'SRID=4283;Point(1 1)');
SELECT atValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'Point(1 1 1)');

SELECT asText(minusValue(tgeompoint 'Point(1 1)@2001-01-01', ST_Point(1,1)));
SELECT asText(minusValue(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', ST_Point(1,1)));
SELECT asText(minusValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', ST_Point(1,1)));
SELECT asText(minusValue(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', ST_Point(1,1)));
SELECT asText(minusValue(tgeogpoint 'Point(1.5 1.5)@2001-01-01', ST_Point(1.5,1.5)));
SELECT asText(minusValue(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', ST_Point(1.5,1.5)));
SELECT asText(minusValue(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', ST_Point(1.5,1.5)));
SELECT asText(minusValue(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', ST_Point(1.5,1.5)));

SELECT asText(minusValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point empty'));
SELECT asText(minusValue(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geometry 'Point empty'));
SELECT asText(minusValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geometry 'Point empty'));
SELECT asText(minusValue(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geometry 'Point empty'));
SELECT asText(minusValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'Point empty'));
SELECT asText(minusValue(tgeogpoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geography 'Point empty'));
SELECT asText(minusValue(tgeogpoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geography 'Point empty'));
SELECT asText(minusValue(tgeogpoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geography 'Point empty'));

/* Roundoff errors */
SELECT asText(minusValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', ST_MakePoint(1.0 - 1e-16, 1.0 - 1e-16)));
SELECT asText(minusValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', ST_MakePoint(1.0 - 1e-17, 1.0 - 1e-17)));
SELECT asText(minusValue(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', ST_MakePoint(1.0 + 1e-16, 1.0 + 1e-16)));

SELECT asText(minusValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Linestring(1 1,2 2)'));
SELECT asText(minusValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'Linestring(1 1,2 2)'));

/* Errors */
SELECT minusValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'SRID=5676;Point(1 1)');
SELECT minusValue(tgeompoint 'Point(1 1)@2001-01-01', geometry 'Point(1 1 1)');
SELECT minusValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'SRID=4283;Point(1 1)');
SELECT minusValue(tgeogpoint 'Point(1 1)@2001-01-01', geography 'Point(1 1 1)');

SELECT asText(atValues(tgeompoint 'Point(1 1)@2001-01-01', geomset '{"Point(1 1)"}'));
SELECT asText(atValues(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geomset '{"Point(1 1)"}'));
SELECT asText(atValues(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geomset '{"Point(1 1)"}'));
SELECT asText(atValues(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geomset '{"Point(1 1)"}'));
-- A set element outside the extent of the temporal point must not discard the
-- elements inside it: a restriction to a larger set answers at least as much
SELECT asText(atValues(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geomset '{"Point(1 1)", "Point(9 9)"}'));
SELECT asText(atValues(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geomset '{"Point(9 9)", "Point(8 8)"}'));
SELECT asText(minusValues(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]', geomset '{"Point(1 1)", "Point(9 9)"}'));
SELECT asText(atValues(tgeogpoint 'Point(1.5 1.5)@2001-01-01', geogset '{"Point(1.5 1.5)"}'));
SELECT asText(atValues(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', geogset '{"Point(1.5 1.5)"}'));
SELECT asText(atValues(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', geogset '{"Point(1.5 1.5)"}'));
SELECT asText(atValues(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', geogset '{"Point(1.5 1.5)"}'));

SELECT asText(atValues(tgeompoint 'Point(1 1)@2001-01-01', set(geometry 'Linestring(1 1,2 2)')));
SELECT asText(atValues(tgeogpoint 'Point(1 1)@2001-01-01', set(geography 'Linestring(1 1,2 2)')));

/* Errors */
SELECT atValues(tgeompoint 'Point(1 1)@2001-01-01', set(geometry 'SRID=5676;Point(1 1)'));
SELECT atValues(tgeompoint 'Point(1 1)@2001-01-01', set(geometry 'Point(1 1 1)'));
SELECT atValues(tgeogpoint 'Point(1 1)@2001-01-01', set(geography 'SRID=4283;Point(1 1)'));
SELECT atValues(tgeogpoint 'Point(1 1)@2001-01-01', set(geography 'Point(1 1 1)'));

SELECT asText(minusValues(tgeompoint 'Point(1 1)@2001-01-01', geomset '{"Point(1 1)"}'));
SELECT asText(minusValues(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', geomset '{"Point(1 1)"}'));
SELECT asText(minusValues(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', geomset '{"Point(1 1)"}'));
SELECT asText(minusValues(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', geomset '{"Point(1 1)"}'));
SELECT asText(minusValues(tgeogpoint 'Point(1.5 1.5)@2001-01-01', geogset '{"Point(1.5 1.5)"}'));
SELECT asText(minusValues(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', geogset '{"Point(1.5 1.5)"}'));
SELECT asText(minusValues(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', geogset '{"Point(1.5 1.5)"}'));
SELECT asText(minusValues(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', geogset '{"Point(1.5 1.5)"}'));

SELECT asText(minusValues(tgeompoint 'Point(1 1)@2001-01-01', set(geometry 'Linestring(1 1,2 2)')));
SELECT asText(minusValues(tgeogpoint 'Point(1 1)@2001-01-01', set(geography 'Linestring(1 1,2 2)')));

/* Errors */
SELECT minusValues(tgeompoint 'Point(1 1)@2001-01-01', set(geometry 'SRID=5676;Point(1 1)'));
SELECT minusValues(tgeompoint 'Point(1 1)@2001-01-01', set(geometry 'Point(1 1 1)'));
SELECT minusValues(tgeogpoint 'Point(1 1)@2001-01-01', set(geography 'SRID=4283;Point(1 1)'));
SELECT minusValues(tgeogpoint 'Point(1 1)@2001-01-01', set(geography 'Point(1 1 1)'));

SELECT asText(atTime(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(atTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(atTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(atTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01'));
SELECT asText(atTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(atTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(atTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(atTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT st_astext(valueAtTimestamp(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01'));
SELECT st_astext(valueAtTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01'));
SELECT st_astext(valueAtTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01'));
SELECT st_astext(valueAtTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01'));
SELECT st_astext(valueAtTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT st_astext(valueAtTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT st_astext(valueAtTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT st_astext(valueAtTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01'));
-- A geodetic trajectory along a meridian passes over the pole and runs down the opposite meridian
SELECT st_astext(valueAtTimestamp(tgeogpoint '[Point(0 88)@2001-01-01, Point(180 88)@2001-01-03]', timestamptz '2001-01-02 12:00'), 6);
-- A geodetic trajectory a few centimetres from the pole keeps its distance to the pole
SELECT st_astext(valueAtTimestamp(tgeogpoint '[Point(0 89.999999)@2001-01-01, Point(0 89.9999999)@2001-01-03]', timestamptz '2001-01-02'), 8);
-- A path that starts next to a pole runs along the meridian of its other end
SELECT ST_AsText(valueAtTimestamp(tgeogpoint '[Point(0 89.99999999999999)@2001-01-01, Point(90 0)@2001-01-03]', timestamptz '2001-01-02'), 6);
SELECT ST_AsText(valueAtTimestamp(tgeogpoint '[Point(90 0)@2001-01-01, Point(0 89.99999999999999)@2001-01-03]', timestamptz '2001-01-02'), 6);
SELECT ST_AsText(valueAtTimestamp(tgeogpoint '[Point(0 -89.99999999999999)@2001-01-01, Point(90 0)@2001-01-03]', timestamptz '2001-01-02'), 6);
SELECT ST_AsText(valueAtTimestamp(tgeogpoint '[Point(0 90)@2001-01-01, Point(90 0)@2001-01-03]', timestamptz '2001-01-02'), 6);
-- A geodetic trajectory leaving the pole runs along the meridian of its end,
-- whichever longitude states the pole; one between two positions of a
-- meridian keeps that longitude, one between two positions of the equator
-- keeps its latitude, and one between two equal positions keeps that position
SELECT ST_X(valueAtTimestamp(tgeogpoint
    '[Point(0 90)@2001-01-01, Point(-60 30)@2001-01-02]',
    timestamptz '2001-01-01 12:00')::geometry) = -60 AS leaves_the_pole_on_its_meridian,
  ST_X(valueAtTimestamp(tgeogpoint
    '[Point(60 30)@2001-01-01, Point(60 -15)@2001-01-03]',
    timestamptz '2001-01-02 03:17')::geometry) = 60 AS keeps_its_meridian,
  ST_Y(valueAtTimestamp(tgeogpoint
    '[Point(-60 0)@2001-01-01, Point(45 0)@2001-01-03]',
    timestamptz '2001-01-02 03:17')::geometry) = 0 AS keeps_the_equator,
  valueAtTimestamp(tgeogpoint
    '[Point(60 30)@2001-01-01, Point(60 30)@2001-01-02]',
    timestamptz '2001-01-01 03:17')::geometry ~= geometry 'SRID=4326;Point(60 30)'
    AS keeps_its_position;

SELECT asText(minusTime(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(minusTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(minusTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(minusTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01'));
SELECT asText(minusTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(minusTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(minusTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(minusTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(atTime(tgeompoint 'Point(1 1)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(atTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(atTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(atTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzset '{2001-01-01}'));
SELECT asText(atTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(atTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(atTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(atTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzset '{2001-01-01}'));

SELECT asText(minusTime(tgeompoint 'Point(1 1)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(minusTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzset '{2001-01-01}'));

SELECT asText(atTime(tgeompoint 'Point(1 1)@2001-01-01', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(atTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(atTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(atTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(atTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(atTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(atTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(atTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]'));

SELECT asText(minusTime(tgeompoint 'Point(1 1)@2001-01-01', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(minusTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(minusTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(minusTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(minusTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(minusTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(minusTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(minusTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]'));

SELECT asText(atTime(tgeompoint 'Point(1 1)@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(atTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(atTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(atTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(atTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(atTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(atTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(atTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}'));

SELECT asText(minusTime(tgeompoint 'Point(1 1)@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(minusTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(minusTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(minusTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(minusTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(minusTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(minusTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(minusTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}'));

-------------------------------------------------------------------------------

SELECT asText(beforeTimestamp(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(beforeTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(beforeTimestamp(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01', false));
SELECT asText(beforeTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01', false));

SELECT asText(afterTimestamp(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(afterTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(afterTimestamp(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01', false));
SELECT asText(afterTimestamp(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01', false));

-------------------------------------------------------------------------------
-- Modification functions
-------------------------------------------------------------------------------

SELECT asText(insert(
  tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02], [Point(3 3)@2001-01-03, Point(4 4)@2001-01-04]}',
  tgeompoint '{[Point(2 2)@2001-01-02, Point(3 3)@2001-01-03]}'));
SELECT asText(insert(
  tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02], [Point(3.5 3.5)@2001-01-03, Point(4.5 4.5)@2001-01-04]}',
  tgeogpoint '{[Point(2.5 2.5)@2001-01-02, Point(3.5 3.5)@2001-01-03]}'));
/* Errors: insert vs update distinguishing case (disagreeing value at common timestamp) */
SELECT asText(insert(
  tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02]',
  tgeompoint '[Point(3 3)@2001-01-02, Point(3 3)@2001-01-03]'));
SELECT asText(insert(
  tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02]',
  tgeogpoint '[Point(3.5 3.5)@2001-01-02, Point(3.5 3.5)@2001-01-03]'));

SELECT asText(deleteTime(tgeompoint 'Point(1 1)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', timestamptz '2001-01-01'));
SELECT asText(deleteTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', timestamptz '2001-01-01'));

SELECT asText(deleteTime(tgeompoint 'Point(1 1)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzset '{2001-01-01}'));
SELECT asText(deleteTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzset '{2001-01-01}'));

SELECT asText(deleteTime(tgeompoint 'Point(1 1)@2001-01-01', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(deleteTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(deleteTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(deleteTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(deleteTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(deleteTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(deleteTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzspan '[2001-01-01,2001-01-02]'));
SELECT asText(deleteTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzspan '[2001-01-01,2001-01-02]'));

SELECT asText(deleteTime(tgeompoint 'Point(1 1)@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(deleteTime(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(deleteTime(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(deleteTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(deleteTime(tgeogpoint 'Point(1.5 1.5)@2001-01-01', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(deleteTime(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(deleteTime(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]', tstzspanset '{[2001-01-01,2001-01-02]}'));
SELECT asText(deleteTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}', tstzspanset '{[2001-01-01,2001-01-02]}'));
-- Delete a span/spanset covering an entire composing sequence of a sequence set
SELECT asText(deleteTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(3 3)@2001-01-04, Point(4 4)@2001-01-05]}', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(deleteTime(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02],[Point(3 3)@2001-01-04, Point(4 4)@2001-01-05]}', tstzspanset '{[2001-01-01, 2001-01-02]}'));
SELECT asText(deleteTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02],[Point(3.5 3.5)@2001-01-04, Point(4.5 4.5)@2001-01-05]}', tstzspan '[2001-01-01, 2001-01-02]'));
SELECT asText(deleteTime(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02],[Point(3.5 3.5)@2001-01-04, Point(4.5 4.5)@2001-01-05]}', tstzspanset '{[2001-01-01, 2001-01-02]}'));
-- Delete a whole MIDDLE composing sequence: the surviving outer sequences stay disjoint (no bridge across the pre-existing gaps)
SELECT asText(deleteTime(tgeompoint '{[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02],[Point(3 3)@2001-01-04, Point(4 4)@2001-01-05],[Point(6 6)@2001-01-07, Point(7 7)@2001-01-08]}', tstzspan '[2001-01-04, 2001-01-05]'));
SELECT asText(deleteTime(tgeompoint '{[Point(0 0)@2001-01-01, Point(1 1)@2001-01-02],[Point(3 3)@2001-01-04, Point(4 4)@2001-01-05],[Point(6 6)@2001-01-07, Point(7 7)@2001-01-08]}', tstzspanset '{[2001-01-04, 2001-01-05]}'));

-------------------------------------------------------------------------------
-- Comparison functions and B-tree indexing
-------------------------------------------------------------------------------

SELECT tgeompoint 'Point(1 1)@2001-01-01' = tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' = tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' = tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' = tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' = tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' = tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' = tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' = tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' = tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' = tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' = tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' = tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' = tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' = tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' = tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' = tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' <> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <> tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <> tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <> tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <> tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' < tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' < tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' < tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' < tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' < tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' < tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' < tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' < tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' < tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' < tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' < tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' < tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' < tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' < tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' < tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' < tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' <= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' <= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' <= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' <= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' <= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' > tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' > tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' > tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' > tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' > tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' > tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' > tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' > tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' > tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' > tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' > tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' > tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' > tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' > tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' > tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' > tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeompoint 'Point(1 1)@2001-01-01' >= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' >= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' >= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' >= tgeompoint 'Point(1 1)@2001-01-01';
SELECT tgeompoint 'Point(1 1)@2001-01-01' >= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' >= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' >= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' >= tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}';
SELECT tgeompoint 'Point(1 1)@2001-01-01' >= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' >= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' >= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' >= tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]';
SELECT tgeompoint 'Point(1 1)@2001-01-01' >= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}' >= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]' >= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';
SELECT tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}' >= tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}';

SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' = tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' = tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' = tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' = tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' = tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' = tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' = tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' = tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' = tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' = tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' = tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' = tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' = tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' = tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' = tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' = tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' <> tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <> tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <> tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <> tgeogpoint 'Point(1.5 1.5)@2001-01-01';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' <> tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <> tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <> tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <> tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' <> tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <> tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <> tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <> tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]';
SELECT tgeogpoint 'Point(1.5 1.5)@2001-01-01' <> tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';
SELECT tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <> tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';
SELECT tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <> tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';
SELECT tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <> tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}';

-- PostGIS changed the function of the function lwgeom_hash from version 3

SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' < tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' < tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' < tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' < tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' < tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' < tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' < tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' < tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' < tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' < tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' < tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' < tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' < tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' < tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' < tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' < tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;

SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' <= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' <= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' <= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' <= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' <= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' <= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' <= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;

SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' > tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' > tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' > tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' > tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' > tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' > tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' > tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' > tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' > tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' > tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' > tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' > tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' > tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' > tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' > tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' > tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;

SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' >= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' >= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' >= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' >= tgeogpoint 'Point(1.5 1.5)@2001-01-01' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' >= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' >= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' >= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' >= tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' >= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' >= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' >= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' >= tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' IS NOT NULL;
SELECT 1 WHERE tgeogpoint 'Point(1.5 1.5)@2001-01-01' >= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}' >= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]' >= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;
SELECT 1 WHERE tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' >= tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}' IS NOT NULL;

-------------------------------------------------------------------------------

SELECT hash(tgeompoint 'Point(1 1)@2001-01-01');
SELECT hash(tgeompoint '{Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03}');
SELECT hash(tgeompoint '[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03]');
SELECT hash(tgeompoint '{[Point(1 1)@2001-01-01, Point(2 2)@2001-01-02, Point(1 1)@2001-01-03],[Point(3 3)@2001-01-04, Point(3 3)@2001-01-05]}');
SELECT hash(tgeogpoint 'Point(1.5 1.5)@2001-01-01');
SELECT hash(tgeogpoint '{Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03}');
SELECT hash(tgeogpoint '[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03]');
SELECT hash(tgeogpoint '{[Point(1.5 1.5)@2001-01-01, Point(2.5 2.5)@2001-01-02, Point(1.5 1.5)@2001-01-03],[Point(3.5 3.5)@2001-01-04, Point(3.5 3.5)@2001-01-05]}');

------------------------------------------------------------------------------
-- A restriction returns its result in normal form, so the value read back
-- from its binary form is the value the restriction returns. A geodetic point
-- whose middle position lies within the rounding of the great circle through
-- the position interpolated one second before it and the last position, and
-- a planar point whose position interpolated where it enters the box rounds
-- onto the line of the instants after it

WITH s(temp) AS (
  SELECT atTime(tgeogpoint '[POINT(4 50)@2001-01-01,
    POINT(4.98941239 50.50428283)@2001-01-02, POINT(6 51)@2001-01-03]',
    tstzspan '[2001-01-01 23:59:59, 2001-01-03]') )
SELECT numInstants(temp), asBinary(tgeogpointFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;
WITH s(temp) AS (
  SELECT minusTime(tgeogpoint '[POINT(4 50)@2001-01-01,
    POINT(4.98941239 50.50428283)@2001-01-02, POINT(6 51)@2001-01-03]',
    timestamptz '2001-01-01 23:59:59') )
SELECT numInstants(temp), asBinary(tgeogpointFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;
WITH s(temp) AS (
  SELECT minusTime(tgeogpoint '[POINT(4 50)@2001-01-01,
    POINT(4.98941239 50.50428283)@2001-01-02, POINT(6 51)@2001-01-03]',
    tstzset '{2001-01-01 12:00, 2001-01-01 23:59:59}') )
SELECT numInstants(temp), asBinary(tgeogpointFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;
WITH s(temp) AS (
  SELECT atStbox(tgeompoint '[POINT(0 1.0000000000000004)@2001-01-01,
    POINT(1 1)@2001-01-02, POINT(2 1)@2001-01-03]',
    stbox 'STBOX X((0.75,0),(3,2))') )
SELECT numInstants(temp), asBinary(tgeompointFromBinary(asBinary(temp))) = asBinary(temp)
FROM s;

-------------------------------------------------------------------------------

-- Values stored compressed out of line, of which only the header is read

-- A long sequence, and a sequence set made of two of them
CREATE TEMP TABLE tbl_tgeompoint_toast(k int, temp tgeompoint);
INSERT INTO tbl_tgeompoint_toast
SELECT 1, tgeompointSeq(array_agg(tgeompoint(ST_Point((i * i) % 97, i % 7, 5676),
  timestamptz '2001-01-01' + i * interval '1 minute') ORDER BY i))
FROM generate_series(1, 5000) i;
INSERT INTO tbl_tgeompoint_toast
SELECT 2, merge(temp, shiftTime(temp, interval '10 days'))
FROM tbl_tgeompoint_toast WHERE k = 1;
SELECT k, pg_column_compression(temp) IS NOT NULL FROM tbl_tgeompoint_toast ORDER BY k;

-- Call each function that uses temporal_slice, so that the tests fail if one
-- of them reads past the header
SELECT k, SRID(temp) FROM tbl_tgeompoint_toast ORDER BY k;
SELECT k, stbox(temp) FROM tbl_tgeompoint_toast ORDER BY k;
SELECT extent(temp) FROM tbl_tgeompoint_toast;
DROP TABLE tbl_tgeompoint_toast;

-------------------------------------------------------------------------------
