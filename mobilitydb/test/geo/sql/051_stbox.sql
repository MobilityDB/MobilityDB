-------------------------------------------------------------------------------
-- STbox
-------------------------------------------------------------------------------

-- This test creates its indexes on copies of the tables of the setup scripts,
-- which hide those tables in its session: every test reads them, and an
-- index on them would change the plans of the other tests.
CREATE TEMP TABLE tbl_stbox3d AS TABLE tbl_stbox3d;
ANALYZE tbl_stbox3d;

SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01, 2001-01-02])';
SELECT stbox 'STBOX T([2001-01-01, 2001-01-02])';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'GEODSTBOX T([2001-01-01, 2001-01-02])';
SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-01, 2001-01-02])';
-- Inverted spatial coordinates
SELECT stbox 'STBOX ZT(((5,6,7),(1,2,3)),[2001-01-01, 2001-01-02])';
SELECT stbox 'SRID=4326;STBOX ZT(((4,5,6),(1,2,3)),[2001-01-01, 2001-01-02])';
SELECT stbox 'SRID=4326;GEODSTBOX ZT(((4,5,6),(1,2,3)),[2001-01-01, 2001-01-02])';

/* Errors */
SELECT stbox 'AAA(1, 2, 3)';
SELECT stbox 'STBOX(1, 2, 3)';
SELECT stbox 'STBOX((AA, 2, 3))';
SELECT stbox 'STBOX((1, AA, 3))';
SELECT stbox 'STBOX((,),(,))';
SELECT stbox 'STBOX X 1,2),(3,4))';
SELECT stbox 'STBOX X(1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX X((1.0,2.0,(3.0,4.0))';
SELECT stbox 'STBOX X((1.0,2.0),3.0,4.0))';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0)';
SELECT stbox 'STBOX Z((1, 2, AA))';
SELECT stbox 'STBOX T((1, 2, AA))';
SELECT stbox 'STBOX((1, 2, 3))';
SELECT stbox 'STBOX T((1, 2, 2001-01-03))';
SELECT stbox 'STBOX T((1, 2, 2001-01-03),()';
SELECT stbox 'STBOX T((1, 2, 2001-01-03),(1)';
SELECT stbox 'STBOX Z((1, 2, 3),(1,2)';
SELECT stbox 'STBOX T((1, 2, 2001-01-03),(1,2)';
SELECT stbox 'STBOX T([2001-01-01, 2001-01-02]';
SELECT stbox 'STBOX T((1, 2, 2001-01-03),(1,2,2001-01-03)';
SELECT stbox 'SRID=4326;STBOX T(((),()),[2001-01-04,2001-01-08])';
SELECT stbox 'SRID=4326;GEODSTBOX ZT(((5,6,7),(1,2,3)),[2001-01-08,2001-01-04])';
SELECT stbox 'STBOX ZT(((5,6,7),(1,2,3)),[2001-01-04,2001-01-08])xxxx';

-- Send/receive functions

\copy tbl_stbox3d TO 'tbl_stbox3d' (FORMAT BINARY);
DROP TABLE IF EXISTS tbl_stbox3d_tmp;
CREATE TEMP TABLE tbl_stbox3d_tmp AS TABLE tbl_stbox3d WITH NO DATA;
\copy tbl_stbox3d_tmp FROM 'tbl_stbox3d' (FORMAT BINARY);
SELECT COUNT(*) FROM tbl_stbox3d t1, tbl_stbox3d_tmp t2 WHERE t1.k = t2.k AND t1.b <> t2.b;
DROP TABLE tbl_stbox3d_tmp;

-------------------------------------------------------------------------------
-- Input/output from WKT, WKB and HexWKB
-------------------------------------------------------------------------------

-- Maximum decimal digits
SELECT asText(stbox 'STBOX XT(((1.123456789,1.23456789),(2.12345678,2.123456789)),[2001-01-01,2001-01-02])', 6);
SELECT asEWKT(stbox 'STBOX XT(((1.123456789,1.23456789),(2.12345678,2.123456789)),[2001-01-01,2001-01-02])', 6);

-- The SRID is written by asEWKT, never by asText
SELECT asText(stbox 'SRID=4326;STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])');
SELECT asEWKT(stbox 'SRID=4326;STBOX XT(((1,1),(2,2)),[2001-01-01,2001-01-02])');
SELECT asText(stbox 'SRID=7844;GEODSTBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])');
SELECT asEWKT(stbox 'SRID=7844;GEODSTBOX ZT(((1,1,1),(2,2,2)),[2001-01-01,2001-01-02])');
SELECT asEWKT(stbox 'SRID=4326;STBOX T([2001-01-01,2001-01-02])');

SELECT stboxFromBinary(asBinary(stbox 'SRID=7844;GEODSTBOX ZT(((1,1,1),(1,1,1)),[2001-01-01, 2001-01-01])'));
SELECT stboxFromHexWKB(asHexWKB(stbox 'SRID=7844;GEODSTBOX ZT(((1,1,1),(1,1,1)),[2001-01-01, 2001-01-01])'));

SELECT stboxFromEWKB(asEWKB(stbox 'SRID=7844;GEODSTBOX ZT(((1,1,1),(1,1,1)),[2001-01-01, 2001-01-01])'));
SELECT stboxFromHexEWKB(asHexEWKB(stbox 'SRID=7844;GEODSTBOX ZT(((1,1,1),(1,1,1)),[2001-01-01, 2001-01-01])'));

SELECT COUNT(*) FROM tbl_stbox WHERE stboxFromEWKB(asEWKB(b)) <> b;
SELECT COUNT(*) FROM tbl_stbox WHERE stboxFromHexEWKB(asHexEWKB(b)) <> b;

SELECT stboxFromText('SRID=7844;GEODSTBOX ZT(((1,1,1),(1,1,1)),[2001-01-01, 2001-01-01])');
SELECT COUNT(*) FROM tbl_stbox WHERE stboxFromText(asText(b)) <> asText(b)::stbox;
SELECT stboxFromEWKT('SRID=7844;GEODSTBOX ZT(((1,1,1),(1,1,1)),[2001-01-01, 2001-01-01])');
SELECT COUNT(*) FROM tbl_stbox WHERE stboxFromEWKT(asEWKT(b)) <> b;

-------------------------------------------------------------------------------
-- Constructors
-------------------------------------------------------------------------------

SELECT stboxT(timestamptz '2001-01-03');
SELECT stboxT(tstzspan '[2001-01-03,2001-01-06]');
SELECT stboxX(1,2,3,4);
SELECT stboxZ(1,2,3,4,5,6);
SELECT stboxXT(1,2,3,4,timestamptz '2001-01-03');
SELECT stboxXT(1,2,3,4,tstzspan '[2001-01-03,2001-01-06]');
SELECT stboxZT(1,2,3,4,5,6,timestamptz '2001-01-04');
SELECT stboxZT(1,2,3,4,5,6,tstzspan '[2001-01-04,2001-01-08]');

SELECT geodstboxZ(1,2,3,4,5,6);
SELECT geodstboxZT(1,2,3,4,5,6,timestamptz '2001-01-04');
SELECT geodstboxZT(1,2,3,4,5,6,tstzspan '[2001-01-04,2001-01-08]');
-- Ordering the coordinates
SELECT stboxXT(4,3,2,1,tstzspan '[2001-01-01,2001-01-04]');
SELECT stboxZT(6,5,4,3,2,1,tstzspan '[2001-01-01,2001-01-05]');
SELECT geodstboxZT(6,5,4,3,2,1,tstzspan '[2001-01-01,2001-01-05]');

-------------------------------------------------------------------------------
-- Conversions
-------------------------------------------------------------------------------

SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])'::tstzspan;
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])'::tstzspan;
SELECT stbox 'STBOX T([2001-01-01, 2001-01-02])'::tstzspan;

SELECT stbox 'SRID=4326;STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-05])'::box2d;
SELECT stbox 'SRID=4326;STBOX ZT(((1,1,1),(5,5,5)),[2001-01-01,2001-01-05])'::box3d;

SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX XT(((1,1),(1,5)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX XT(((1,1),(5,1)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX XT(((1,1),(1,1)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(5,5,5)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(1,5,5)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(5,1,5)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(5,5,1)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(1,1,5)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(1,5,1)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(5,1,1)),[2001-01-01,2001-01-05])'::geometry);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX ZT(((1,1,1),(1,1,1)),[2001-01-01,2001-01-05])'::geometry);
/* Errors */
SELECT stbox 'STBOX T([2001-01-01, 2001-01-02])'::box2d;
SELECT stbox 'STBOX T([2001-01-01, 2001-01-02])'::box3d;
SELECT stbox 'STBOX T([2001-01-01, 2001-01-02])'::geometry;
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))'::tstzspan;
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))'::tstzspan;

SELECT geomset '{"Point(1 1 1)", "Point(2 2 2)", "Point(3 3 3)"}'::stbox;
SELECT box2d 'BOX(1 1,5 5)'::stbox;
SELECT box3d 'BOX3D(1 1 1,5 5 5)'::stbox;
-- The box of an arc with Z or M holds the arc, and its Z range is that of its vertices
SELECT round(geometry 'CircularString(5 0 2,3 4 9,0 5 2)'::stbox, 6);
SELECT round(geometry 'CircularStringM(5 0 2,3 4 9,0 5 2)'::stbox, 6);
SELECT round(geometry 'CompoundCurve(CircularString(5 0 2,3 4 9,0 5 2),(0 5 2,0 5 2.5))'::stbox, 6);
SELECT round(geometry 'CurvePolygon(CircularString(5 0 2,0 5 9,-5 0 2,0 -5 2,5 0 2))'::stbox, 6);

-------------------------------------------------------------------------------

SELECT MAX(duration(b::tstzspan)) FROM tbl_stbox;

-------------------------------------------------------------------------------
-- Accessor functions
-------------------------------------------------------------------------------

SELECT hasx(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT hasz(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT hast(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT isGeodetic(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');

SELECT xmin(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT ymin(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT zmin(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT tmin(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT tminInc(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT xmax(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT ymax(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT zmax(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT tmax(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT tmaxInc(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT area(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');
SELECT perimeter(stbox 'STBOX X((1.0,2.0),(3.0,4.0))');

SELECT xmin(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT ymin(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT zmin(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT tmin(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT xmax(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT ymax(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT zmax(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT tmax(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT area(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT volume(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');
SELECT perimeter(stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))');

SELECT xmin(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT ymin(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT zmin(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT tmin(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT tminInc(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT xmax(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT ymax(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT zmax(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT tmax(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT tmaxInc(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT area(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT perimeter(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');

SELECT xmin(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT ymin(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT zmin(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT tmin(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT xmax(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT ymax(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT zmax(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT tmax(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT area(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT volume(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');
SELECT perimeter(stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])');

SELECT xmin(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT ymin(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT zmin(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT tmin(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT xmax(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT ymax(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT zmax(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT tmax(stbox 'STBOX T([2001-01-01, 2001-01-02])');

SELECT round(area(stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])') / 1e6, 3);
SELECT round(area(stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])', false) / 1e6, 3);
SELECT round(perimeter(stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])'), 1);
SELECT round(perimeter(stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])', false), 1);
/* Errors */
SELECT area(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT volume(stbox 'STBOX T([2001-01-01, 2001-01-02])');
SELECT volume(stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01, 2001-01-02])');
SELECT perimeter(stbox 'STBOX T([2001-01-01, 2001-01-02])');

SELECT round(stbox 'STBOX X((1.12345,1.12345),(2.12345,2.12345))', 2);
SELECT round(stbox 'STBOX XT(((1.12345,1.12345),(2.12345,2.12345)),[2001-01-01,2001-01-02])', 2);
SELECT round(stbox 'STBOX Z((1.12345,1.12345,1.12345),(2.12345,2.12345,2.12345))', 2);
SELECT round(stbox 'STBOX ZT(((1.12345,1.12345,1.123451),(2.12345,2.12345,2.12345)),[2001-01-01,2001-01-02])', 2);
SELECT round(stbox 'GEODSTBOX ZT(((1.12345,1.12345,1.12345),(2.12345,2.12345,2.12345)),[2001-01-01,2001-01-02])', 2);
/* Errors */
SELECT round(stbox 'STBOX T([2001-01-01,2001-01-02])', 2);
SELECT round(stbox 'GEODSTBOX T([2001-01-01,2001-01-02])', 2);

-------------------------------------------------------------------------------

SELECT MIN(xmin(b)) FROM tbl_stbox;
SELECT MAX(xmax(b)) FROM tbl_stbox;
SELECT MIN(ymin(b)) FROM tbl_stbox;
SELECT MAX(ymax(b)) FROM tbl_stbox;
SELECT MIN(zmin(b)) FROM tbl_stbox;
SELECT MAX(zmax(b)) FROM tbl_stbox;
SELECT MIN(tmin(b)) FROM tbl_stbox;
SELECT MAX(tmax(b)) FROM tbl_stbox;

-------------------------------------------------------------------------------
-- Transformation function
-------------------------------------------------------------------------------

SELECT shiftTime(stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])', '1 day');
SELECT shiftTime(stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])', '-1 day');

SELECT scaleTime(stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])', '1 day');
SELECT scaleTime(stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])', '1 hour');

SELECT shiftScaleTime(stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])', '1 day', '1 hour');
SELECT shiftScaleTime(stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])', '-1 day', '1 hour');

SELECT getSpace(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])');
/* Errors */
SELECT getSpace(stbox 'STBOX T([2001-01-01,2001-01-01])');

SELECT expandSpace(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])', 2.0);
SELECT expandSpace(stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-01])', -0.5);
SELECT expandTime(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])', '1 day');
SELECT expandTime(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-02])', '-12 hours');
-- NULL
SELECT expandSpace(stbox 'STBOX XT(((1.0,1.0),(1.0,1.0)),[2001-01-01,2001-01-01])', -0.5);
SELECT expandTime(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-02))', '-12 hours');
SELECT expandTime(stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-02])', '-1 day');
-- A geodetic box expands by metres, here about 1/60 of a degree
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX X((10,0),(11,1))', 1852), 6);
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX X((10,60),(11,61))', 1852), 6);
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX X((10,60),(11,61))', -1852), 6);
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX ZT(((10,60,100),(11,61,200)),[2001-01-01,2001-01-02])', 1852), 6);
SELECT expandSpace(stbox 'SRID=4326;GEODSTBOX X((10,60),(11,61))', 0);
-- One that reaches the antimeridian or a pole holds every longitude
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX X((179.99,0),(179.99,0))', 1852), 6);
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX X((5,89.99),(6,89.99))', 1852), 6);
SELECT expandSpace(stbox 'SRID=4326;GEODSTBOX X((180,10),(180,10))', 0);
SELECT expandSpace(stbox 'SRID=4326;GEODSTBOX X((5,90),(5,90))', 0);
SELECT expandSpace(stbox 'SRID=4326;GEODSTBOX X((10,60),(11,61))', 1e300);
-- A box of every longitude has no side to the east or the west
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX X((-180,60),(180,90))', -1852), 6);
-- NULL
SELECT expandSpace(stbox 'SRID=4326;GEODSTBOX X((10,60),(10.03,61))', -1852);
SELECT expandSpace(stbox 'SRID=4326;GEODSTBOX X((10,60),(11,60.03))', -1852);
-- A box stated with latitudes beyond a pole keeps them
SELECT round(expandSpace(stbox 'SRID=4326;GEODSTBOX X((0,95),(1,96))', 1852), 6);
-- The sides of a box that reaches a pole meet there
SELECT expandSpace(stbox 'SRID=4326;GEODSTBOX X((0,0),(100,90))', -1852);
-- The box of a position expanded by a distance holds the positions that
-- ST_Project places at that distance in every direction. The box of a distance
-- smaller by 2% does not
WITH positions AS (
  SELECT ST_SetSRID(ST_MakePoint(lon, lat), 4326)::geography AS g, d
  FROM unnest(ARRAY[-179.5, -77, 0, 33.25, 179.9]) AS lon,
    unnest(ARRAY[-89.9, -60.5, -10, 0, 45, 78, 89.5]) AS lat,
    unnest(ARRAY[0.001, 1, 1000, 100000, 3000000]) AS d ),
answers AS (
  SELECT g, d, bool_and(expandSpace(g, d) @> stbox(ST_Project(g, d, radians(az)))) AS holds,
    bool_and(expandSpace(g, d * 0.98) @> stbox(ST_Project(g, d, radians(az)))) AS smaller
  FROM positions, generate_series(0, 355, 5) AS az GROUP BY g, d )
SELECT count(*), count(*) FILTER (WHERE holds) AS holds, count(*) FILTER (WHERE smaller) AS smaller
FROM answers;
/* Errors */
SELECT expandSpace(stbox 'STBOX T([2001-01-01,2001-01-01])', 2.0);
-- A bound beyond the largest double
SELECT expandSpace(stbox 'STBOX X((0,0),(1e308,1))', 1.5e308);
SELECT expandSpace(stbox 'STBOX Z((0,0,-1e308),(1,1,1))', 1.5e308);
SELECT expandTime(stbox 'STBOX X((1.0,2.0),(1.0,2.0))', '1 day');

-------------------------------------------------------------------------------
-- Topological operators
-------------------------------------------------------------------------------

SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' && stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' @> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' <@ stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' -|- stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' ~= stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' ~= stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,3.0))';

-- The portable spelling of each operator above answers the same
SELECT stboxOverlaps(stbox 'STBOX X((1.0,1.0),(2.0,2.0))', stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])');
SELECT stboxContains(stbox 'STBOX X((1.0,1.0),(2.0,2.0))', stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])');
SELECT stboxContained(stbox 'STBOX X((1.0,1.0),(2.0,2.0))', stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])');
SELECT stboxAdjacent(stbox 'STBOX X((1.0,1.0),(2.0,2.0))', stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])');
SELECT stboxSame(stbox 'STBOX X((1.0,1.0),(2.0,2.0))', stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])');

SELECT stbox 'STBOX Z((0 0 0),(2 2 2))' -|- stbox 'STBOX Z((1 1 1),(3 3 3))';
SELECT tstzspan '[2001-01-01, 2001-01-02]'::stbox -|- tstzspan '[2001-01-02, 2001-01-03]'::stbox;

-- Adjacency reads every dimension the boxes share and asks one of them to
-- touch: periods meeting at an excluded bound are adjacent as their spans are,
-- while a box lying inside another only meets it
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-05))' -|- stbox 'STBOX XT(((1,1),(5,5)),[2001-01-05,2001-01-09])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-05])' -|- stbox 'STBOX XT(((5,1),(9,5)),[2001-06-01,2001-06-05])';
SELECT stbox 'STBOX X((1,1),(5,5))' -|- stbox 'STBOX X((3,3),(3,3))';
SELECT stbox 'STBOX X((1,1),(5,5))' -|- stbox 'STBOX X((5,1),(9,5))';
SELECT stbox 'STBOX X((1,1),(5,5))' -|- stbox 'STBOX X((5,5),(9,9))';

/* Errors */
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' && stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' @> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' <@ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' -|- stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' ~= stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' && stbox 'STBOX T([2001-01-01, 2001-01-02])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' @> stbox 'STBOX T([2001-01-01, 2001-01-02])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' <@ stbox 'STBOX T([2001-01-01, 2001-01-02])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' -|- stbox 'STBOX T([2001-01-01, 2001-01-02])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' ~= stbox 'STBOX T([2001-01-01, 2001-01-02])';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b && t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b @> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b <@ t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b ~= t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b -|- t2.b;

-------------------------------------------------------------------------------
-- Position operators
-------------------------------------------------------------------------------

SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' << stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' &< stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' >> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' &> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';

SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' << stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' &< stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' >> stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' &> stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';

SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' <<| stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' &<| stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' |>> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' |&> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';

SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' <<| stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' &<| stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' |>> stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])' |&> stbox 'STBOX XT(((-inf,-inf),(inf,inf)),[2001-01-01,2001-01-02])';

SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' <</ stbox 'STBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' &</ stbox 'STBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' />> stbox 'STBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' /&> stbox 'STBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

SELECT stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])' <<# stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])' &<# stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])' #>> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';
SELECT stbox 'STBOX XT(((1.0,1.0),(2.0,2.0)),[2001-01-01,2001-01-02])' #&> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-01,2001-01-01])';

SELECT stbox 'STBOX ZT(((1.0,1.0,1.0),(2.0,2.0,2.0)),[2001-01-01,2001-01-02])' <<# stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';
SELECT stbox 'STBOX ZT(((1.0,1.0,1.0),(2.0,2.0,2.0)),[2001-01-01,2001-01-02])' &<# stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';
SELECT stbox 'STBOX ZT(((1.0,1.0,1.0),(2.0,2.0,2.0)),[2001-01-01,2001-01-02])' #>> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';
SELECT stbox 'STBOX ZT(((1.0,1.0,1.0),(2.0,2.0,2.0)),[2001-01-01,2001-01-02])' #&> stbox 'STBOX XT(((1.0,2.0),(1.0,2.0)),[2001-01-03,2001-01-03])';

-- Latitudes are ordered on the sphere: a geodetic box is above or below another
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' <<| stbox 'GEODSTBOX X((179,0),(179.5,1))';
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' &<| stbox 'GEODSTBOX X((179,0),(179.5,1))';
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' |>> stbox 'GEODSTBOX X((179,0),(179.5,1))';
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' |&> stbox 'GEODSTBOX X((179,0),(179.5,1))';

/* Errors */
-- Longitudes wrap at the antimeridian: no geodetic box is left or right of another
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' << stbox 'GEODSTBOX X((179,0),(179.5,1))';
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' &< stbox 'GEODSTBOX X((179,0),(179.5,1))';
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' >> stbox 'GEODSTBOX X((179,0),(179.5,1))';
SELECT stbox 'GEODSTBOX X((-179.5,2),(-179,3))' &> stbox 'GEODSTBOX X((179,0),(179.5,1))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' << stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' &< stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' >> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' &> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' <<| stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' &<| stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' |>> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX X((1.0,1.0),(2.0,2.0))' |&> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' <</ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' &</ stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' />> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'STBOX Z((1.0,1.0,1.0),(2.0,2.0,2.0))' /&> stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b << t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b &< t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b >> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b &> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b <<| t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b &<| t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b |>> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b |&> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b <<# t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b &<# t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b #>> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b #&> t2.b;
-- Errors
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b <</ t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b &</ t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b />> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b /&> t2.b;

-------------------------------------------------------------------------------
-- Operators of a timestamptz span and a spatiotemporal box
-------------------------------------------------------------------------------

-- A timestamptz span answers the operators of a spatiotemporal box as its own
-- box does, on the time dimension
SELECT tstzspan '[2001-01-01,2001-01-03]' && stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' && tstzspan '[2001-01-01,2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-03]' @> stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' <@ tstzspan '[2001-01-01,2001-01-03]';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' @> tstzspan '[2001-01-01,2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-03]' <@ stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT tstzspan '[2001-01-01,2001-01-02]' ~= stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' ~= tstzspan '[2001-01-01,2001-01-02]';
SELECT tstzspan '(2001-01-02,2001-01-03]' -|- stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' -|- tstzspan '(2001-01-02,2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-03]' &<# stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT tstzspan '[2001-01-01,2001-01-03]' #&> stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' &<# tstzspan '[2001-01-01,2001-01-03]';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' #&> tstzspan '[2001-01-01,2001-01-03]';
SELECT tstzspan '[2001-01-05,2001-01-06]' #>> stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' <<# tstzspan '[2001-01-05,2001-01-06]';
SELECT tstzspan '[2001-01-05,2001-01-06]' <<# stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' #>> tstzspan '[2001-01-05,2001-01-06]';
-- The portable spelling of each operator answers the same
SELECT stboxOverlaps(tstzspan '[2001-01-01,2001-01-03]', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxContains(tstzspan '[2001-01-01,2001-01-03]', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxContained(stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])', tstzspan '[2001-01-01,2001-01-03]');
SELECT stboxSame(tstzspan '[2001-01-01,2001-01-02]', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxAdjacent(tstzspan '(2001-01-02,2001-01-03]', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxBefore(stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])', tstzspan '[2001-01-05,2001-01-06]');
SELECT stboxOverbefore(stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])', tstzspan '[2001-01-01,2001-01-03]');
SELECT stboxAfter(tstzspan '[2001-01-05,2001-01-06]', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxOverafter(tstzspan '[2001-01-01,2001-01-03]', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
-- A box of another reference system is compared on the time dimension alone
SELECT tstzspan '[2001-01-01,2001-01-03]' && stbox 'SRID=4326;GEODSTBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
-- A box without the time dimension is refused as two such boxes are
SELECT tstzspan '[2001-01-01,2001-01-03]' && stbox 'STBOX X((1,1),(5,5))';
SELECT stbox 'STBOX X((1,1),(5,5))' @> tstzspan '[2001-01-01,2001-01-03]';
SELECT tstzspan '[2001-01-01,2001-01-03]' <<# stbox 'STBOX X((1,1),(5,5))';
SELECT stbox 'STBOX X((1,1),(5,5))' #&> tstzspan '[2001-01-01,2001-01-03]';
-- Over the tables, each operator answers what it answers on the box of the
-- span, for pairs answering true and pairs answering false
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan && t2.b) <> (t1.b::tstzspan::stbox && t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan && t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan && t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan @> t2.b) <> (t1.b::tstzspan::stbox @> t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan @> t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan @> t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan <@ t2.b) <> (t1.b::tstzspan::stbox <@ t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan <@ t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan <@ t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan ~= t2.b) <> (t1.b::tstzspan::stbox ~= t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan ~= t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan ~= t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan -|- t2.b) <> (t1.b::tstzspan::stbox -|- t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan -|- t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan -|- t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan <<# t2.b) <> (t1.b::tstzspan::stbox <<# t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan <<# t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan <<# t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan &<# t2.b) <> (t1.b::tstzspan::stbox &<# t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan &<# t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan &<# t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan #>> t2.b) <> (t1.b::tstzspan::stbox #>> t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan #>> t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan #>> t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b::tstzspan #&> t2.b) <> (t1.b::tstzspan::stbox #&> t2.b)),
  COUNT(*) FILTER (WHERE t1.b::tstzspan #&> t2.b), COUNT(*) FILTER (WHERE NOT (t1.b::tstzspan #&> t2.b))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b && t2.b::tstzspan) <> (t1.b && t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b && t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b && t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b @> t2.b::tstzspan) <> (t1.b @> t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b @> t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b @> t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b <@ t2.b::tstzspan) <> (t1.b <@ t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b <@ t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b <@ t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b ~= t2.b::tstzspan) <> (t1.b ~= t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b ~= t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b ~= t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b -|- t2.b::tstzspan) <> (t1.b -|- t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b -|- t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b -|- t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b <<# t2.b::tstzspan) <> (t1.b <<# t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b <<# t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b <<# t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b &<# t2.b::tstzspan) <> (t1.b &<# t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b &<# t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b &<# t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b #>> t2.b::tstzspan) <> (t1.b #>> t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b #>> t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b #>> t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.b #&> t2.b::tstzspan) <> (t1.b #&> t2.b::tstzspan::stbox)),
  COUNT(*) FILTER (WHERE t1.b #&> t2.b::tstzspan), COUNT(*) FILTER (WHERE NOT (t1.b #&> t2.b::tstzspan))
FROM tbl_stbox t1, tbl_stbox t2;
-- ... and the planner estimates them over a span column and a box column
SELECT COUNT(*) FROM tbl_tstzspan WHERE t <<# stbox 'STBOX T([2001-06-01,2001-06-02])';
SELECT COUNT(*) FROM tbl_stbox WHERE b && tstzspan '[2001-01-01,2001-07-01]';
SELECT COUNT(*) FROM tbl_tstzspan t1, tbl_stbox t2 WHERE t1.t && t2.b;

-------------------------------------------------------------------------------
-- Operators of a timestamptz span set and a spatiotemporal box
-------------------------------------------------------------------------------

-- A timestamptz span set answers the operators of a spatiotemporal box as its own box,
-- the time span bounding it, does
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' && stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' && tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' @> stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' <@ tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' @> tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' <@ stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' ~= stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' ~= tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
SELECT tstzspanset '{(2001-01-02,2001-01-03],[2001-01-04,2001-01-05]}' -|- stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' -|- tstzspanset '{(2001-01-02,2001-01-03],[2001-01-04,2001-01-05]}';
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' &<# stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' #&> stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' &<# tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' #&> tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
SELECT tstzspanset '{[2001-01-05,2001-01-06],[2001-01-07,2001-01-08]}' #>> stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' <<# tstzspanset '{[2001-01-05,2001-01-06],[2001-01-07,2001-01-08]}';
SELECT tstzspanset '{[2001-01-05,2001-01-06],[2001-01-07,2001-01-08]}' <<# stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])' #>> tstzspanset '{[2001-01-05,2001-01-06],[2001-01-07,2001-01-08]}';
-- The portable spelling of each operator answers the same
SELECT stboxOverlaps(tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxContains(tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxContained(stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}');
SELECT stboxSame(tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxAdjacent(tstzspanset '{(2001-01-02,2001-01-03],[2001-01-04,2001-01-05]}', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxBefore(stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])', tstzspanset '{[2001-01-05,2001-01-06],[2001-01-07,2001-01-08]}');
SELECT stboxOverbefore(stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])', tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}');
SELECT stboxAfter(tstzspanset '{[2001-01-05,2001-01-06],[2001-01-07,2001-01-08]}', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
SELECT stboxOverafter(tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}', stbox 'STBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])');
-- A box of another reference system is compared on the time dimension alone
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' && stbox 'SRID=4326;GEODSTBOX XT(((1,1),(5,5)),[2001-01-01,2001-01-02])';
-- A box without the time dimension is refused as two such boxes are
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' && stbox 'STBOX X((1,1),(5,5))';
SELECT stbox 'STBOX X((1,1),(5,5))' @> tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
SELECT tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}' <<# stbox 'STBOX X((1,1),(5,5))';
SELECT stbox 'STBOX X((1,1),(5,5))' #&> tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';
-- Over the tables, each operator answers what it answers on the box of the
-- span set, for pairs answering true and pairs answering false
SELECT COUNT(*) FILTER (WHERE (t1.t && t2.b) <> (t1.t::stbox && t2.b)),
  COUNT(*) FILTER (WHERE t1.t && t2.b), COUNT(*) FILTER (WHERE NOT (t1.t && t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t @> t2.b) <> (t1.t::stbox @> t2.b)),
  COUNT(*) FILTER (WHERE t1.t @> t2.b), COUNT(*) FILTER (WHERE NOT (t1.t @> t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t <@ t2.b) <> (t1.t::stbox <@ t2.b)),
  COUNT(*) FILTER (WHERE t1.t <@ t2.b), COUNT(*) FILTER (WHERE NOT (t1.t <@ t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t ~= t2.b) <> (t1.t::stbox ~= t2.b)),
  COUNT(*) FILTER (WHERE t1.t ~= t2.b), COUNT(*) FILTER (WHERE NOT (t1.t ~= t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t -|- t2.b) <> (t1.t::stbox -|- t2.b)),
  COUNT(*) FILTER (WHERE t1.t -|- t2.b), COUNT(*) FILTER (WHERE NOT (t1.t -|- t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t <<# t2.b) <> (t1.t::stbox <<# t2.b)),
  COUNT(*) FILTER (WHERE t1.t <<# t2.b), COUNT(*) FILTER (WHERE NOT (t1.t <<# t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t &<# t2.b) <> (t1.t::stbox &<# t2.b)),
  COUNT(*) FILTER (WHERE t1.t &<# t2.b), COUNT(*) FILTER (WHERE NOT (t1.t &<# t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t #>> t2.b) <> (t1.t::stbox #>> t2.b)),
  COUNT(*) FILTER (WHERE t1.t #>> t2.b), COUNT(*) FILTER (WHERE NOT (t1.t #>> t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t1.t #&> t2.b) <> (t1.t::stbox #&> t2.b)),
  COUNT(*) FILTER (WHERE t1.t #&> t2.b), COUNT(*) FILTER (WHERE NOT (t1.t #&> t2.b))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b && t1.t) <> (t2.b && t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b && t1.t), COUNT(*) FILTER (WHERE NOT (t2.b && t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b @> t1.t) <> (t2.b @> t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b @> t1.t), COUNT(*) FILTER (WHERE NOT (t2.b @> t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b <@ t1.t) <> (t2.b <@ t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b <@ t1.t), COUNT(*) FILTER (WHERE NOT (t2.b <@ t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b ~= t1.t) <> (t2.b ~= t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b ~= t1.t), COUNT(*) FILTER (WHERE NOT (t2.b ~= t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b -|- t1.t) <> (t2.b -|- t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b -|- t1.t), COUNT(*) FILTER (WHERE NOT (t2.b -|- t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b <<# t1.t) <> (t2.b <<# t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b <<# t1.t), COUNT(*) FILTER (WHERE NOT (t2.b <<# t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b &<# t1.t) <> (t2.b &<# t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b &<# t1.t), COUNT(*) FILTER (WHERE NOT (t2.b &<# t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b #>> t1.t) <> (t2.b #>> t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b #>> t1.t), COUNT(*) FILTER (WHERE NOT (t2.b #>> t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
SELECT COUNT(*) FILTER (WHERE (t2.b #&> t1.t) <> (t2.b #&> t1.t::stbox)),
  COUNT(*) FILTER (WHERE t2.b #&> t1.t), COUNT(*) FILTER (WHERE NOT (t2.b #&> t1.t))
FROM tbl_tstzspanset t1, tbl_stbox t2;
-- ... and the planner estimates them over a span set column and a box column
SELECT COUNT(*) FROM tbl_tstzspanset WHERE t <<# stbox 'STBOX T([2001-06-01,2001-06-02])';
SELECT COUNT(*) FROM tbl_stbox WHERE b && tstzspanset '{[2001-01-01,2001-01-02],[2001-01-03,2001-01-04]}';

-------------------------------------------------------------------------------
-- Set operators
-------------------------------------------------------------------------------

SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' + stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' + stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' + stbox 'STBOX T([2001-01-01,2001-01-02])';
/* Errors */
SELECT stbox 'SRID=5676;STBOX X((1,2),(3,4))' + stbox 'STBOX X((1,2),(3,4))';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' + stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' + stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' + stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' + stbox 'STBOX T([2001-01-01,2001-01-02])';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' + stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' + stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' + stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' + stbox 'STBOX T([2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX T([2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX T([2001-01-01,2001-01-02])';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' + stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' + stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' + stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' + stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX ZT(((11.0,2.0,3.0),(14.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX ZT(((1.0,12.0,3.0),(4.0,15.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX ZT(((1.0,2.0,13.0),(4.0,5.0,16.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' + stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-02-01,2001-02-02])';
-- Adjacent boxes, one of them has the instant at which they meet
SELECT stbox 'STBOX T([2001-01-01,2001-01-02))' + stbox 'STBOX T([2001-01-02,2001-01-03))';
SELECT stbox 'STBOX T((2001-01-02,2001-01-03])' + stbox 'STBOX T([2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02))' + stbox 'STBOX XT(((2.0,3.0),(5.0,6.0)),[2001-01-02,2001-01-03])';
SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04))' + stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-04,2001-01-05])';
-- Neither of them has it, or they are apart in space
SELECT stbox 'STBOX T([2001-01-01,2001-01-02))' + stbox 'STBOX T((2001-01-02,2001-01-03])';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02))' + stbox 'STBOX XT(((5.0,2.0),(6.0,4.0)),[2001-01-02,2001-01-03])';

SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' + stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])' + stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])';
SELECT stbox 'GEODSTBOX T([2001-01-03,2001-01-03])' + stbox 'GEODSTBOX T([2001-01-03,2001-01-03])';
/* Errors */
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' + stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' + stbox 'GEODSTBOX T([2001-01-03,2001-01-03])';
SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])' + stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])' + stbox 'GEODSTBOX T([2001-01-03,2001-01-03])';
SELECT stbox 'GEODSTBOX T([2001-01-03,2001-01-03])' + stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'GEODSTBOX T([2001-01-03,2001-01-03])' + stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' + stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

-------------------------------------------------------------------------------

SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' * stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' * stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' * stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' * stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' * stbox 'STBOX T([2001-01-01,2001-01-02])';

SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' * stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' * stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' * stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' * stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))' * stbox 'STBOX T([2001-01-01,2001-01-02])';

SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX T([2001-01-01,2001-01-02])';

SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX T([2001-01-01,2001-01-02])';

SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' * stbox 'STBOX X((1.0,2.0),(3.0,4.0))';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' * stbox 'STBOX Z((1.0,2.0,3.0),(4.0,5.0,6.0))';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' * stbox 'STBOX XT(((1.0,2.0),(3.0,4.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' * stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX T([2001-01-01,2001-01-02])' * stbox 'STBOX T([2001-01-01,2001-01-02])';

SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' * stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' * stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])';
SELECT stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))' * stbox 'GEODSTBOX T([2001-01-03,2001-01-03])';

SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])' * stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])' * stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])';
SELECT stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])' * stbox 'GEODSTBOX T([2001-01-03,2001-01-03])';

SELECT stbox 'GEODSTBOX T([2001-01-03,2001-01-03])' * stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';
SELECT stbox 'GEODSTBOX T([2001-01-03,2001-01-03])' * stbox 'GEODSTBOX ZT(((1.0,2.0,3.0),(1.0,2.0,3.0)),[2001-01-03,2001-01-04])';
SELECT stbox 'GEODSTBOX T([2001-01-03,2001-01-03])' * stbox 'GEODSTBOX T([2001-01-03,2001-01-03])';

SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX ZT(((11.0,2.0,3.0),(14.0,5.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX ZT(((1.0,12.0,3.0),(4.0,15.0,6.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX ZT(((1.0,2.0,13.0),(4.0,5.0,16.0)),[2001-01-01,2001-01-02])';
SELECT stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-01-01,2001-01-02])' * stbox 'STBOX ZT(((1.0,2.0,3.0),(4.0,5.0,6.0)),[2001-02-01,2001-02-02])';
/* Errors */
SELECT stbox 'STBOX X((1.0,2.0),(3.0,4.0))' * stbox 'GEODSTBOX Z((1.0,2.0,3.0),(1.0,2.0,3.0))';

-------------------------------------------------------------------------------

SELECT MAX(xmax(t1.b + t2.b)) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b && t2.b;
SELECT MAX(xmax(t1.b * t2.b)) FROM tbl_stbox t1, tbl_stbox t2;

-------------------------------------------------------------------------------
-- Extent aggregation
-------------------------------------------------------------------------------

WITH test(box) AS (
  SELECT NULL::stbox UNION ALL SELECT stbox 'STBOX XT(((1,1),(2,2))[2001-01-01,2001-01-02])' UNION ALL
  SELECT NULL::stbox UNION ALL SELECT stbox 'STBOX XT(((1,1),(3,3))[2001-01-01,2001-01-03])' )
SELECT extent(box) FROM test;

-------------------------------------------------------------------------------
-- Split function
-------------------------------------------------------------------------------

SELECT quadSplit(stbox 'STBOX X((0,0),(4,4))');
SELECT quadSplit(stbox 'STBOX Z((0,0,0),(4,4,4))');

-------------------------------------------------------------------------------
-- Comparison functions
-------------------------------------------------------------------------------

SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((2,2,3),(2,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((2,2,3),(2,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,3,3),(1,3,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,3,3),(1,3,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,4),(1,2,4)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,4),(1,2,4)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-05,2001-01-05])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-05,2001-01-05])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(2,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(2,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,3,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,3,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,4)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,4)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-05])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-05])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');

SELECT cmp(stbox 'SRID=5676;STBOX X((1,1),(2,2))', stbox 'STBOX X((1,1),(2,2))');
SELECT cmp(stbox 'STBOX X((1,1),(2,2))', stbox 'SRID=5676;STBOX X((1,1),(2,2))');
SELECT cmp(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', stbox 'STBOX Z((1,2,3),(1,2,3))');
SELECT cmp(stbox 'STBOX Z((1,2,3),(1,2,3))', stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');

-- Boxes of different dimensions are ordered by their dimensions first
SELECT cmp(stbox 'STBOX XT(((0,0),(0,0)),[2001-01-02,2001-01-02])', stbox 'STBOX X((1,0),(1,0))');
SELECT cmp(stbox 'STBOX X((1,0),(1,0))', stbox 'STBOX XT(((2,0),(2,0)),[2001-01-01,2001-01-01])');
SELECT cmp(stbox 'STBOX XT(((0,0),(0,0)),[2001-01-02,2001-01-02])', stbox 'STBOX XT(((2,0),(2,0)),[2001-01-01,2001-01-01])');
SELECT b FROM (VALUES
  (stbox 'STBOX XT(((0,0),(0,0)),[2001-01-02,2001-01-02])'),
  (stbox 'STBOX X((1,0),(1,0))'),
  (stbox 'STBOX XT(((2,0),(2,0)),[2001-01-01,2001-01-01])'),
  (stbox 'STBOX T([2001-01-01,2001-01-01])'),
  (stbox 'STBOX Z((1,0,5),(1,0,5))'),
  (stbox 'GEODSTBOX X((0,0),(0,0))'),
  (stbox 'SRID=4326;STBOX X((0,0),(0,0))')) t(b)
ORDER BY b;

-------------------------------------------------------------------------------

SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b = t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b <> t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b < t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b <= t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b > t2.b;
SELECT COUNT(*) FROM tbl_stbox t1, tbl_stbox t2 WHERE t1.b >= t2.b;

-------------------------------------------------------------------------------

SELECT hash(stbox 'SRID=5676;STBOX X((1,1),(2,2))');
SELECT hashExtended(stbox 'SRID=5676;STBOX X((1,1),(2,2))', 1);

SELECT hash(stbox 'STBOX T([2001-01-03,2001-01-03])');
SELECT hashExtended(stbox 'STBOX T([2001-01-03,2001-01-03])', 1);

SELECT hash(stbox 'STBOX XT(((1,2),(1,2)),[2001-01-03,2001-01-03])');
SELECT hashExtended(stbox 'STBOX XT(((1,2),(1,2)),[2001-01-03,2001-01-03])', 1);

SELECT hash(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])');
SELECT hashExtended(stbox 'STBOX ZT(((1,2,3),(1,2,3)),[2001-01-04,2001-01-04])', 1);

-------------------------------------------------------------------------------
-- Regression: stbox_level_cmp must not call the time comparators when the
-- centroid has no time dimension. Before the hast guard, an SP-GiST
-- traversal at level mod 4 (for hasz=false) or mod 6/7 (for hasz=true)
-- would call stbox_tmin_cmp / stbox_tmax_cmp on uninitialized period
-- fields. The 200-row table makes the SP-GiST tree deep enough (>= 4
-- levels) to exercise the bug-prone dispatch branches.
-------------------------------------------------------------------------------

DROP TABLE IF EXISTS tbl_stbox_notime;
CREATE TEMP TABLE tbl_stbox_notime AS
SELECT k, stbox(ST_MakeEnvelope(k::float, k::float,
                                (k+1)::float, (k+1)::float)) AS b
FROM generate_series(1, 200) k;

CREATE INDEX tbl_stbox_notime_quadtree_idx ON tbl_stbox_notime USING SPGIST(b);
SELECT COUNT(*) FROM tbl_stbox_notime
  WHERE b && stbox 'STBOX X((50,50),(60,60))';
SELECT COUNT(*) FROM tbl_stbox_notime
  WHERE b @> stbox 'STBOX X((100.5,100.5),(100.5,100.5))';
DROP INDEX tbl_stbox_notime_quadtree_idx;

CREATE INDEX tbl_stbox_notime_kdtree_idx ON tbl_stbox_notime
  USING SPGIST(b stbox_kdtree_ops);
SELECT COUNT(*) FROM tbl_stbox_notime
  WHERE b && stbox 'STBOX X((50,50),(60,60))';
SELECT COUNT(*) FROM tbl_stbox_notime
  WHERE b @> stbox 'STBOX X((100.5,100.5),(100.5,100.5))';
DROP INDEX tbl_stbox_notime_kdtree_idx;

DROP TABLE tbl_stbox_notime;

-------------------------------------------------------------------------------
-- Nearest approach ordering answered by the space-partitioning indexes
-------------------------------------------------------------------------------

DROP INDEX IF EXISTS tbl_stbox3d_rtree_idx;
CREATE INDEX tbl_stbox3d_rtree_idx ON tbl_stbox3d USING GIST(b);
WITH test AS (
  SELECT b |=| stbox 'STBOX ZT(((1,1,1),(2,2,2)),[2001-06-01, 2001-07-01])' AS distance
  FROM tbl_stbox3d ORDER BY 1 LIMIT 3 )
SELECT round(distance, 6) FROM test;
DROP INDEX tbl_stbox3d_rtree_idx;

DROP INDEX IF EXISTS tbl_stbox3d_quadtree_idx;
CREATE INDEX tbl_stbox3d_quadtree_idx ON tbl_stbox3d USING SPGIST(b);
WITH test AS (
  SELECT b |=| stbox 'STBOX ZT(((1,1,1),(2,2,2)),[2001-06-01, 2001-07-01])' AS distance
  FROM tbl_stbox3d ORDER BY 1 LIMIT 3 )
SELECT round(distance, 6) FROM test;
DROP INDEX tbl_stbox3d_quadtree_idx;

DROP INDEX IF EXISTS tbl_stbox3d_kdtree_idx;
CREATE INDEX tbl_stbox3d_kdtree_idx ON tbl_stbox3d USING SPGIST(b stbox_kdtree_ops);
WITH test AS (
  SELECT b |=| stbox 'STBOX ZT(((1,1,1),(2,2,2)),[2001-06-01, 2001-07-01])' AS distance
  FROM tbl_stbox3d ORDER BY 1 LIMIT 3 )
SELECT round(distance, 6) FROM test;
DROP INDEX tbl_stbox3d_kdtree_idx;

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The combine function answers what the aggregate answers
--
-- A COMBINEFUNC is reached only by a parallel plan, and which rows a worker
-- receives is not controllable, so a parallel query cannot state a
-- deterministic expected output. The function is therefore called directly,
-- which is what makes these the first cases to reach it at all.
-------------------------------------------------------------------------------

SELECT extentCombine(stbox 'SRID=4326;STBOX X((0,0),(1,1))',
  stbox 'SRID=4326;STBOX X((5,5),(6,6))');
SELECT extentCombine(stbox 'STBOX T([2001-01-01,2001-01-02])',
  stbox 'STBOX T([2001-01-03,2001-01-04])');
-- Two reference systems have no common extent, so the combine refuses
SELECT extentCombine(stbox 'SRID=4326;STBOX X((0,0),(1,1))',
  stbox 'SRID=3857;STBOX X((5,5),(6,6))');
-- And boxes holding different dimensions are the second refusal
SELECT extentCombine(stbox 'STBOX X((0,0),(1,1))',
  stbox 'STBOX XT(((5,5),(6,6)),[2001-01-01,2001-01-02])');
-- A null state on either side leaves the other untouched
SELECT extentCombine(NULL::stbox, stbox 'STBOX X((5,5),(6,6))');
SELECT extentCombine(stbox 'STBOX X((0,0),(1,1))', NULL::stbox);
SELECT extentCombine(NULL::stbox, NULL::stbox);

-------------------------------------------------------------------------------
-- An extent beyond the largest double whose area or volume is within it
SELECT round((area(stbox 'STBOX X((-1e308,0),(1e308,1e-10))') / 1e298)::numeric, 6);
SELECT round((volume(stbox 'STBOX Z((-1e308,0,0),(1e308,1e-10,1e-10))') / 1e288)::numeric, 6);
SELECT perimeter(stbox 'STBOX X((-1e307,0),(1e307,1))');
SELECT perimeter(stbox 'STBOX X((-1e308,-1e308),(1e308,1e308))');
SELECT perimeter(stbox 'STBOX X((0,0),(5e-324,1e-323))') = 3e-323;
SELECT perimeter(stbox 'STBOX X((1e-150,1e-150),(1.0000000000000002e-150,1.0000000000000002e-150))') > 0;
-- An area, a volume or a perimeter beyond the largest double raises an error
SELECT area(stbox 'STBOX X((-1e308,-1e308),(1e308,1e308))');
SELECT volume(stbox 'STBOX Z((-1e308,-1e308,0),(1e308,1e308,1))');
SELECT perimeter(stbox 'STBOX X((-1e308,0),(1e308,1))');

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- The conversions between geometry and geography
-------------------------------------------------------------------------------

SELECT ST_AsEWKT(stbox 'STBOX X((1,2),(1,2))'::geometry);
SELECT ST_AsEWKT(stbox 'STBOX X((1,2),(1,2))'::geography);
SELECT ST_AsEWKT(stbox 'SRID=4326;STBOX X((1,2),(1,2))'::geography);
SELECT stbox 'SRID=3857;STBOX X((1,2),(1,2))'::geography;
SELECT ST_AsEWKT(stbox 'GEODSTBOX X((1,2),(1,2))'::geometry);
SELECT ST_AsEWKT(stbox 'GEODSTBOX X((1,2),(1,2))'::geography);
-- The polygon of a geodetic box has the corners of the box
SELECT ST_Covers(stbox 'GEODSTBOX X((4.3088501085795237,50.84583267322806),(4.4214185584898926,50.932522756328005))'::geometry,
  ST_Point(4.4214185584898926, 50.84583267322806, 4326));
