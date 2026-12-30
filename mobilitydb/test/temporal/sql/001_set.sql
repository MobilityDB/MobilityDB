-------------------------------------------------------------------------------
-- Tests for set data type.
-- File set.c
-------------------------------------------------------------------------------

SELECT intset '{1,2,3}';
SELECT bigintset '{1,2,3}';
SELECT intset '{1, 2147483647}';
SELECT bigintset '{1, 9223372036854775807}';
SELECT floatset '{1.5,2.5,3.5}';
SELECT dateset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT tstzset '{2001-01-01, 2001-01-02, 2001-01-03}';
/* Errors */
SELECT tstzset '2001-01-01, 2001-01-02';
SELECT tstzset '{2001-01-01, 2001-01-02';
-- A set holds finite timestamps and dates only
SELECT tstzset '{2001-01-01, infinity}';
SELECT dateset '{-infinity, 2001-01-01}';

-- The UTC designator of RFC 3339, which every OGC Moving Features datetime is
-- written in, denotes the same instant as the zero offset it abbreviates
SELECT tstzset '{2001-01-01T00:00:00Z, 2001-01-02T00:00:00Z}' =
  tstzset '{2001-01-01 00:00:00+00, 2001-01-02 00:00:00+00}';

-- Output in WKT format

SELECT asText(floatset '{1.12345678, 2.123456789}', 6);
/* Errors */
SELECT asText(floatset '{1.12345678, 2.123456789}', -6);

-------------------------------------------------------------------------------
-- Constructors
-------------------------------------------------------------------------------

SELECT set(ARRAY [date '2001-01-01', '2001-01-02', '2001-01-03']);
SELECT set(ARRAY [date '2001-01-01', '2001-01-01', '2001-01-03']);
SELECT set(ARRAY [timestamptz '2001-01-01', '2001-01-02', '2001-01-03']);
SELECT set(ARRAY [timestamptz '2001-01-01', '2001-01-01', '2001-01-03']);
/* Errors */
SELECT set('{}'::timestamptz[]);

SELECT asText(set(ARRAY[geometry 'Point(1 1)', 'Point(2 2)', 'Point(3 3)']));
SELECT asText(set(ARRAY[geometry 'Point(1 1)', 'Linestring(1 1,2 2)']));
/* Errors */
SELECT set(ARRAY[geometry 'Point(1 1)', 'Point(1 1 1)']);
SELECT set(ARRAY[geometry 'Point(1 1)', 'Point empty']);
SELECT set(ARRAY[geometry 'Point(1 1)', 'SRID=5676;Point(1 1)']);

-------------------------------------------------------------------------------
-- Conversion functions
-------------------------------------------------------------------------------

SELECT set(date '2001-01-01');
SELECT date '2001-01-01'::dateset;

SELECT set(timestamptz '2001-01-01');
SELECT timestamptz '2001-01-01'::tstzset;

-------------------------------------------------------------------------------
-- Accessors
-------------------------------------------------------------------------------

SELECT memSize(dateset '{2001-01-01}');
SELECT memSize(dateset '{2001-01-01, 2001-01-02, 2001-01-03}');
SELECT memSize(tstzset '{2001-01-01}');
SELECT memSize(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}');

SELECT span(dateset '{2001-01-01}');
SELECT span(dateset '{2001-01-01, 2001-01-02, 2001-01-03}');
SELECT span(tstzset '{2001-01-01}');
SELECT span(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}');

SELECT spans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}');

-------------------------------------------------------------------------------

-- Maximum number of spans in last argument
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 1);
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 2);
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 4);
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 5);
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 6);
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 10);
SELECT splitNspans(bigintset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT splitNspans(floatset '{1.5, 2.5, 3.5, 4.5, 5.5}', 2);
SELECT splitNspans(dateset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);
SELECT splitNspans(tstzset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 1);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 2);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 4);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 5);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 6);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 10);
SELECT mergeNspans(bigintset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT mergeNspans(floatset '{1.5, 2.5, 3.5, 4.5, 5.5}', 2);
SELECT mergeNspans(dateset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);
SELECT mergeNspans(tstzset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);

/* Errors */
SELECT splitNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', -1);
SELECT splitNspans(tstzset '{2001-01-01, 2001-01-03}', 0);
SELECT mergeNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', -1);
SELECT mergeNspans(tstzset '{2001-01-01, 2001-01-03}', 0);

-------------------------------------------------------------------------------

SELECT splitEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 1);
SELECT splitEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 2);
SELECT splitEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT splitEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 4);
SELECT splitEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 5);
SELECT splitEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 6);
SELECT splitEachNspans(bigintset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT splitEachNspans(floatset '{1.5, 2.5, 3.5, 4.5, 5.5}', 2);
SELECT splitEachNspans(dateset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);
SELECT splitEachNspans(tstzset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);
SELECT mergeEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 1);
SELECT mergeEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 2);
SELECT mergeEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT mergeEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 4);
SELECT mergeEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 5);
SELECT mergeEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 6);
SELECT mergeEachNspans(bigintset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', 3);
SELECT mergeQueryspans(bigintset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', bigintspan '[1, 2]');
SELECT mergeQueryspans(bigintset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', bigintspan '[1, 20]');
SELECT mergeEachNspans(floatset '{1.5, 2.5, 3.5, 4.5, 5.5}', 2);
SELECT mergeQueryspans(floatset '{1.5, 2.5, 3.5, 4.5, 5.5}', floatspan '[1, 1.5]');
SELECT mergeQueryspans(floatset '{1.5, 2.5, 3.5, 4.5, 5.5}', floatspan '[1, 20]');
SELECT mergeEachNspans(dateset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);
SELECT mergeQueryspans(dateset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', datespan '[2001-01-01, 2001-01-02]');
SELECT mergeQueryspans(dateset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', datespan '[2001-01-01, 2001-03-01]');
SELECT mergeEachNspans(tstzset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', 2);
SELECT mergeQueryspans(tstzset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', tstzspan '[2001-01-01, 2001-01-01 06:00]');
SELECT mergeQueryspans(tstzset '{2001-01-01, 2001-01-03, 2001-01-05, 2001-01-07}', tstzspan '[2001-01-01, 2001-01-08]');

/* Errors */
SELECT splitEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', -1);
SELECT mergeEachNspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', -1);
SELECT mergeQueryspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', intspan '[1, 2]');
SELECT mergeQueryspans(intset '{1, 2, 3, 4, 5, 6, 7, 8, 9, 10}', intspan '[1, 20]');

-------------------------------------------------------------------------------

SELECT numValues(dateset '{2001-01-01}');
SELECT numValues(dateset '{2001-01-01, 2001-01-02, 2001-01-03}');
SELECT numValues(tstzset '{2001-01-01}');
SELECT numValues(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}');

SELECT startValue(dateset '{2001-01-01}');
SELECT startValue(dateset '{2001-01-01, 2001-01-02, 2001-01-03}');
SELECT startValue(tstzset '{2001-01-01}');
SELECT startValue(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}');

SELECT endValue(dateset '{2001-01-01}');
SELECT endValue(dateset '{2001-01-01, 2001-01-02, 2001-01-03}');
SELECT endValue(tstzset '{2001-01-01}');
SELECT endValue(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}');

SELECT valueN(dateset '{2001-01-01}', 1);
SELECT valueN(dateset '{2001-01-01, 2001-01-02, 2001-01-03}', 1);
SELECT valueN(dateset '{2001-01-01}', 2);
SELECT valueN(dateset '{2001-01-01, 2001-01-02, 2001-01-03}', 4);
SELECT valueN(tstzset '{2001-01-01}', 1);
SELECT valueN(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}', 1);
SELECT valueN(tstzset '{2001-01-01}', 2);
SELECT valueN(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}', 4);

SELECT getValues(dateset '{2001-01-01}');
SELECT getValues(dateset '{2001-01-01, 2001-01-02, 2001-01-03}');
SELECT getValues(tstzset '{2001-01-01}');
SELECT getValues(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}');

SELECT cmp(dateset '{2001-01-01}', dateset '{2001-01-01, 2001-01-02, 2001-01-03}') = -1;
SELECT dateset '{2001-01-01}' = dateset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT dateset '{2001-01-01}' <> dateset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT dateset '{2001-01-01}' < dateset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT dateset '{2001-01-01, 2001-01-02, 2001-01-03}' < dateset '{2001-01-01}';
SELECT dateset '{2001-01-01}' <= dateset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT dateset '{2001-01-01}' > dateset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT dateset '{2001-01-01}' >= dateset '{2001-01-01, 2001-01-02, 2001-01-03}';

SELECT cmp(textset '{"apple"}', textset '{"zebra"}') = -1;

SELECT cmp(tstzset '{2001-01-01}', tstzset '{2001-01-01, 2001-01-02, 2001-01-03}') = -1;
SELECT tstzset '{2001-01-01}' = tstzset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT tstzset '{2001-01-01}' <> tstzset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT tstzset '{2001-01-01}' < tstzset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT tstzset '{2001-01-01, 2001-01-02, 2001-01-03}' < tstzset '{2001-01-01}';
SELECT tstzset '{2001-01-01}' <= tstzset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT tstzset '{2001-01-01}' > tstzset '{2001-01-01, 2001-01-02, 2001-01-03}';
SELECT tstzset '{2001-01-01}' >= tstzset '{2001-01-01, 2001-01-02, 2001-01-03}';

SELECT hash(dateset '{2001-01-01,2001-01-02}') = hash(dateset '{2001-01-01,2001-01-02}');
SELECT hash(dateset '{2001-01-01,2001-01-02}') <> hash(dateset '{2001-01-01,2001-01-02}');
SELECT hash(tstzset '{2001-01-01,2001-01-02}') = hash(tstzset '{2001-01-01,2001-01-02}');
SELECT hash(tstzset '{2001-01-01,2001-01-02}') <> hash(tstzset '{2001-01-01,2001-01-02}');

SELECT hashExtended(dateset '{2001-01-01,2001-01-02}', 1) = hashExtended(dateset '{2001-01-01,2001-01-02}', 1);
SELECT hashExtended(dateset '{2001-01-01,2001-01-02}', 1) <> hashExtended(dateset '{2001-01-01,2001-01-02}', 1);
SELECT hashExtended(tstzset '{2001-01-01,2001-01-02}', 1) = hashExtended(tstzset '{2001-01-01,2001-01-02}', 1);
SELECT hashExtended(tstzset '{2001-01-01,2001-01-02}', 1) <> hashExtended(tstzset '{2001-01-01,2001-01-02}', 1);

-------------------------------------------------------------------------------
-- Transformations
-------------------------------------------------------------------------------

SELECT shift(intset '{1}', 4);
SELECT shift(dateset '{2001-01-01, 2001-01-02, 2001-01-03}', 4);
SELECT shift(tstzset '{2001-01-01}', '5 min');
SELECT shift(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}', '5 min');
/* Every timestamp moves by as much time as the first one */
SELECT shift(tstzset '{2001-01-01, 2001-01-30 23:00, 2001-01-31}', '1 month');
SELECT shiftScale(tstzset '{2001-01-01, 2001-01-30 23:00, 2001-01-31}', '1 month', '30 days');

SELECT scale(intset '{1}', 4);
SELECT scale(intset '{1, 50}', 1);
SELECT scale(intset '{1, 2, 3, 50}', 10);
SELECT scale(dateset '{2001-01-01, 2001-01-02, 2001-01-03}', 4);
SELECT scale(tstzset '{2001-01-01}', '1 hour');
SELECT scale(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}', '1 hour');
-- The timestamps are rounded to the nearest microsecond and those that meet are stated once
SELECT scale(tstzset '{2001-01-01, 2001-01-02, 2001-01-03, 2001-01-04}', '10 microseconds');
SELECT scale(tstzset '{2001-01-01, 2001-01-01 00:00:00.000001, 2001-01-03}', '1 second');

SELECT shiftScale(intset '{1}', 4, 4);
SELECT shiftScale(dateset '{2001-01-01, 2001-01-02, 2001-01-03}', 4, 4);
SELECT shiftScale(tstzset '{2001-01-01}', '1 day', '1 hour');
SELECT shiftScale(tstzset '{2001-01-01, 2001-01-02, 2001-01-03}', '1 day', '1 hour');

SELECT floor(floatset '{0.5, 1.5, 2.5}');
SELECT floor(floatset '{0.5, 1.5, 1.6}');
SELECT ceil(floatset '{0.5, 1.5, 2.5}');
SELECT ceil(floatset '{0.5, 1.5, 1.6}');
SELECT round(floatset '{0.12345, 1.12345, 2.12345}', 3);
SELECT degrees(floatset '{0, 0.5, 1}');
SELECT degrees(floatset '{0, 0.5, 1}', true);
SELECT radians(floatset '{0, 45, 90}');

SELECT lower(textset '{"AAA", "BBB", "CCC"}');
SELECT upper(textset '{"aaa", "bbb", "ccc"}');
SELECT initcap(textset '{"aaa", "bbb", "ccc"}');

SELECT textset '{"aaa", "bbb", "ccc"}' || text 'XXX';
SELECT text 'XXX' || textset '{"aaa", "bbb", "ccc"}';

-------------------------------------------------------------------------------
