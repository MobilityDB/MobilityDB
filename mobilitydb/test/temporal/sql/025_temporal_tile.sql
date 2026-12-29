-------------------------------------------------------------------------------
-- Multidimensional tiling
-------------------------------------------------------------------------------

SELECT bins(intspan '[1, 10]', 2) LIMIT 3;
SELECT bins(intspan '[1, 10]', 2, 1) LIMIT 3;
SELECT bins(intspan '[15, 25]', 2);

SELECT bins(bigintspan '[1, 10]', 2) LIMIT 3;
SELECT bins(bigintspan '[1, 10]', 2, 1) LIMIT 3;
SELECT pg_typeof(bins(bigintspan '[1, 10]', 3));
SELECT pg_typeof(b), b FROM unnest(bins(bigintspan '[1, 10]', 3)) AS b;
SELECT b @> 5000000001::bigint FROM unnest(bins(bigintspan '[5000000000, 5000000010]', 4)) AS b;

SELECT bins(floatspan '(1, 10)', 2.5) LIMIT 3;
SELECT bins(floatspan '(1, 10)', 2.5, 1.5) LIMIT 3;

SELECT bins(datespan '[2001-01-01, 2001-01-10]', '1 week') LIMIT 3;
SELECT bins(datespan '[2001-01-01, 2001-01-10]', '1 week', '2001-01-01') LIMIT 3;

SELECT bins(tstzspan '[2001-01-01, 2001-01-10]', '1 week') LIMIT 3;
SELECT bins(tstzspan '[2001-01-01, 2001-01-10]', '1 week', '2001-01-01') LIMIT 3;

/* Errors */
SELECT bins(datespan '[2001-01-01, 2001-01-10]', '-1 week') LIMIT 3;
SELECT bins(intspan '[1, 10]', 0);
SELECT bins(bigintspan '[1, 10]', 0::bigint);
SELECT bins(floatspan '(1, 10)', 0.0);

SELECT getBin(3, 2);
SELECT getBin(3, 2, 1);
SELECT getBin(3::bigint, 2::bigint);
SELECT getBin(3::bigint, 2::bigint, 1::bigint);
SELECT getBin(3.5, 2.5);
SELECT getBin(3.5, 2.5, 1.5);
SELECT getBin(-3, 2, -2);
SELECT getBin(-3.5, 2, -2);
SELECT getBin(date '2001-01-01', '1 week');
SELECT getBin(date '2001-01-01', '1 week', '2001-01-01');
SELECT getBin(timestamptz '2001-01-01', '1 week');
SELECT getBin(timestamptz '2001-01-01', '1 week', '2001-01-01');
SELECT getBin('2020-01-01', '1 month', timestamptz '2001-06-01');
SELECT getBin('infinity'::timestamptz, '1 day');
SELECT getBin('-infinity'::timestamptz, '1 day');
/* Errors */
SELECT getBin(3, -2);
SELECT getBin(3.5, -2.5);
SELECT getBin(-2147483647, 3, 2);
SELECT getBin(2147483646, 3, -2);
SELECT getBin('2020-01-01', '1 month 2 days', timestamptz '2001-06-01');

-------------------------------------------------------------------------------

SELECT bins(intspanset '{[1, 10]}', 2) LIMIT 3;
SELECT bins(intspanset '{[1, 10]}', 2, 1) LIMIT 3;

SELECT pg_typeof(bins(bigintspanset '{[1, 10]}', 3));
SELECT pg_typeof(b), b FROM unnest(bins(bigintspanset '{[1, 3], [7, 10]}', 3)) AS b;

SELECT bins(floatspanset '{(1, 10)}', 2.5) LIMIT 3;
SELECT bins(floatspanset '{(1, 10)}', 2.5, 1.5) LIMIT 3;

SELECT bins(datespanset '{[2001-01-01, 2001-01-10]}', '1 week') LIMIT 3;
SELECT bins(datespanset '{[2001-01-01, 2001-01-10]}', '1 week', '2020-06-15') LIMIT 3;

SELECT bins(tstzspanset '{[2001-01-01, 2001-01-10]}', '1 week') LIMIT 3;
SELECT bins(tstzspanset '{[2001-01-01, 2001-01-10]}', '1 week', '2020-06-15') LIMIT 3;
/* Errors */
SELECT bins(intspanset '{[1, 10]}', 0);
SELECT bins(floatspanset '{(1, 10)}', 0.0);

-------------------------------------------------------------------------------

SELECT valueBins(tint '[15@2001-01-15, 25@2001-01-25]', 2);
SELECT valueBins(tint '[15@2001-01-15, 25@2001-01-25]', 2, 15);

SELECT valueBins(tbigint '[15@2001-01-15, 25@2001-01-25]', 2);
SELECT valueBins(tbigint '[15@2001-01-15, 25@2001-01-25]', 2, 15);

SELECT valueBins(tfloat '[15@2001-01-15, 25@2001-01-25]', 2.5);
SELECT valueBins(tfloat '[15@2001-01-15, 25@2001-01-25]', 2.5, 15.5);
SELECT valueBins(tfloat '[15@2001-01-15, 25@2001-01-25)', 2.5);
SELECT valueBins(tfloat '[15@2001-01-15, 25@2001-01-25)', 2.5, 15.5);

SELECT timeBins(tint '[15@2001-01-15, 25@2001-01-25]', '2 days');
SELECT timeBins(tint '[15@2001-01-15, 25@2001-01-25]', '2 days', '2001-01-01');

SELECT timeBins(tfloat '[15@2001-01-15, 25@2001-01-25]', '2 days');
SELECT timeBins(tfloat '[15@2001-01-15, 25@2001-01-25]', '2 days', '2001-01-01');

-------------------------------------------------------------------------------

SELECT valueTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, 2.5) LIMIT 3;
SELECT valueTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, 2.5, 15.5) LIMIT 3;
SELECT valueTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 2) LIMIT 3;
SELECT valueTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 2, 15) LIMIT 3;
SELECT valueTiles(tbox 'TBOXBIGINT XT([15, 25],[2001-01-15, 2001-01-25])', 2::bigint) LIMIT 3;
SELECT valueTiles(tbox 'TBOXBIGINT XT([15, 25],[2001-01-15, 2001-01-25])', 2::bigint, 15::bigint) LIMIT 3;
SELECT valueTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, 2) LIMIT 3;
/* Errors */
SELECT valueTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 2.5);
SELECT valueTiles(tbox 'TBOXBIGINT XT([15, 25],[2001-01-15, 2001-01-25])', 2);
SELECT valueTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 0);
SELECT valueTiles(tbox 'TBOX T([2001-01-15, 2001-01-25])', 2);

SELECT getValueTile(15.5, 2.5);
SELECT getValueTile(15.5, 2.5, 1.5);

-------------------------------------------------------------------------------

SELECT timeTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, '1 week') LIMIT 3;
SELECT timeTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, '1 week', '2020-06-15') LIMIT 3;
SELECT timeTiles(tbox 'TBOX T([2001-01-15, 2001-01-25])', '1 week');

SELECT getTboxTimeTile(timestamptz '2001-01-15', interval '1 week');
SELECT getTboxTimeTile(timestamptz '2001-01-15', interval '1 week', '2020-06-15');

-------------------------------------------------------------------------------

SELECT valueTimeTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, 2.5, '1 week') LIMIT 3;
SELECT valueTimeTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, 2.5, '1 week', 15.5) LIMIT 3;
SELECT valueTimeTiles(tfloat '[15@2001-01-15, 25@2001-01-25]'::tbox, 2.5, '1 week', 15.5, '2001-01-15') LIMIT 3;
SELECT valueTimeTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 2, '1 week') LIMIT 3;
SELECT valueTimeTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 2, '1 week', 15, '2001-01-15') LIMIT 3;
SELECT valueTimeTiles(tbox 'TBOXBIGINT XT([15, 25],[2001-01-15, 2001-01-25])', 2::bigint, '1 week') LIMIT 3;
SELECT valueTimeTiles(tbox 'TBOXBIGINT XT([15, 25],[2001-01-15, 2001-01-25])', 2::bigint, '1 week', 15::bigint, '2001-01-15') LIMIT 3;
/* Errors */
SELECT valueTimeTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 2.5, '1 week');
SELECT valueTimeTiles(tbox 'TBOXBIGINT XT([15, 25],[2001-01-15, 2001-01-25])', 2, '1 week');
SELECT valueTimeTiles(tbox 'TBOXINT XT([15, 25],[2001-01-15, 2001-01-25])', 0, '1 week');
SELECT valueTimeTiles(tbox 'TBOXBIGINT XT([15, 25],[2001-01-15, 2001-01-25])', 0::bigint, '1 week');
SELECT valueTimeTiles(tbox 'TBOXFLOAT XT([15, 25],[2001-01-15, 2001-01-25])', 0.0, '1 week');
SELECT valueTimeTiles(tbox 'TBOXFLOAT XT([15, 25],[2001-01-15, 2001-01-25])', 2.5, '0 days');

SELECT getValueTimeTile(15.5, timestamptz '2001-01-15', 2.5, interval '1 week');
SELECT getValueTimeTile(15.5, timestamptz '2001-01-15', 2.5, interval '1 week', 1.5, '2020-06-15');
/* Errors */
SELECT getValueTimeTile(15.5, timestamptz '2001-01-15', 0.0, interval '1 week');
SELECT getValueTimeTile(15.5, timestamptz '2001-01-15', 2.5, interval '0 days');

-------------------------------------------------------------------------------
-- valueBoxes
-------------------------------------------------------------------------------

SELECT valueBoxes(tint '1@2001-01-01', 2);
SELECT valueBoxes(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2);
SELECT valueBoxes(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2);
SELECT valueBoxes(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2);

SELECT valueBoxes(tint '1@2001-01-01', 2, 1);
SELECT valueBoxes(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2, 1);
SELECT valueBoxes(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2, 1);
SELECT valueBoxes(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2, 1);

SELECT valueBoxes(tbigint '1@2001-01-01', 2);
SELECT valueBoxes(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2);
SELECT valueBoxes(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2);
SELECT valueBoxes(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2);

SELECT valueBoxes(tbigint '1@2001-01-01', 2, 1);
SELECT valueBoxes(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2, 1);
SELECT valueBoxes(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2, 1);
SELECT valueBoxes(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2, 1);

SELECT valueBoxes(tfloat '1.5@2001-01-01', 0.5);
SELECT valueBoxes(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 0.5);
SELECT valueBoxes(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5);
SELECT valueBoxes(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5);
SELECT valueBoxes(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5);
SELECT valueBoxes(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5);

/* Errors */
SELECT valueBoxes(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 0);
SELECT valueBoxes(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 0);
SELECT valueBoxes(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.0);

-------------------------------------------------------------------------------
-- timeBoxes
-------------------------------------------------------------------------------

SELECT timeBoxes(tint '1@2001-01-01', '1 week');
SELECT timeBoxes(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '1 week');
SELECT timeBoxes(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '1 week');
SELECT timeBoxes(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '1 week');
SELECT timeBoxes(tbigint '1@2001-01-01', '1 week');
SELECT timeBoxes(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '1 week');
SELECT timeBoxes(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '1 week');
SELECT timeBoxes(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '1 week');
SELECT timeBoxes(tfloat '1.5@2001-01-01', '1 week');
SELECT timeBoxes(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', '1 week');
SELECT timeBoxes(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 week');
SELECT timeBoxes(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 week');
SELECT timeBoxes(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 week');
SELECT timeBoxes(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 week');

-------------------------------------------------------------------------------
-- valueTimeBoxes
-------------------------------------------------------------------------------

SELECT valueTimeBoxes(tint '1@2001-01-01', 2, '1 week');
SELECT valueTimeBoxes(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2, '1 week');
SELECT valueTimeBoxes(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2, '1 week');
SELECT valueTimeBoxes(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2, '1 week');
SELECT valueTimeBoxes(tbigint '1@2001-01-01', 2, '1 week');
SELECT valueTimeBoxes(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2, '1 week');
SELECT valueTimeBoxes(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2, '1 week');
SELECT valueTimeBoxes(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2, '1 week');
SELECT valueTimeBoxes(tfloat '1.5@2001-01-01', 0.5, '1 week');
SELECT valueTimeBoxes(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 0.5, '1 week');
SELECT valueTimeBoxes(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5, '1 week');
SELECT valueTimeBoxes(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5, '1 week');
SELECT valueTimeBoxes(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5, '1 week');
SELECT valueTimeBoxes(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5, '1 week');

/* Errors */
SELECT valueTimeBoxes(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 0, '1 week');
SELECT valueTimeBoxes(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 0, '1 week');
SELECT valueTimeBoxes(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.0, '1 week');
SELECT valueTimeBoxes(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5, '0 days');

-------------------------------------------------------------------------------
-- valueSplit
-------------------------------------------------------------------------------

SELECT valueSplit(tint '1@2001-01-01', 2);
SELECT valueSplit(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2);
SELECT valueSplit(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2);
SELECT valueSplit(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2);
SELECT valueSplit(tbigint '1@2001-01-01', 2);
SELECT valueSplit(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2);
SELECT valueSplit(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2);
SELECT valueSplit(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2);
SELECT valueSplit(tfloat '1.5@2001-01-01', 0.5);
SELECT valueSplit(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 0.5);
SELECT valueSplit(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5);
SELECT valueSplit(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5);
SELECT valueSplit(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5);
SELECT valueSplit(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5);
-- A bin bound crossed is dated by the microsecond nearest to it, at which the
-- segment takes the bin bound, and one whose nearest microsecond is a bound of
-- the segment belongs to the bound
SELECT number, round(tnumber, 6) FROM valueSplit(tfloat '[1@2001-01-01 00:00:00, 2@2001-01-01 00:00:00.000003]', 0.25);
SELECT valueSplit(tfloat '[0@2001-01-01 00:00:00, 1@2001-01-01 00:00:00.000002]', 0.25);
SELECT valueSplit(tfloat '[2@2001-01-01, 0.9999999999999999@2001-01-02]', 0.5);

-------------------------------------------------------------------------------
-- timeSplit
-------------------------------------------------------------------------------

SELECT timeSplit(tbool 't@2001-01-01', '1 week');
SELECT timeSplit(tbool '{t@2001-01-01, f@2001-01-02, t@2001-01-03}', '1 week');
SELECT timeSplit(tbool '[t@2001-01-01, f@2001-01-02, t@2001-01-03]', '1 week');
SELECT timeSplit(tbool '{[t@2001-01-01, f@2001-01-02, t@2001-01-03],[t@2001-01-04, t@2001-01-05]}', '1 week');
SELECT timeSplit(tint '1@2001-01-01', '1 week');
SELECT timeSplit(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', '1 week');
SELECT timeSplit(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', '1 week');
SELECT timeSplit(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', '1 week');
SELECT timeSplit(tfloat '1.5@2001-01-01', '1 week');
SELECT timeSplit(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', '1 week');
SELECT timeSplit(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 week');
SELECT timeSplit(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', '1 week');
SELECT timeSplit(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 week');
SELECT timeSplit(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', '1 week');
SELECT timeSplit(ttext 'AAA@2001-01-01', '1 week');
SELECT timeSplit(ttext '{AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03}', '1 week');
SELECT timeSplit(ttext '[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03]', '1 week');
SELECT timeSplit(ttext '{[AAA@2001-01-01, BBB@2001-01-02, AAA@2001-01-03],[CCC@2001-01-04, CCC@2001-01-05]}', '1 week');

-- Every fragment is the value restricted to its bin, also on segments
-- crossing many bins
SELECT count(*) AS fragments,
  count(*) FILTER (WHERE atTime(t.tf, span((s).time,
    (s).time + interval '7 minutes')) <> (s).temp)
  AS fragments_stating_another_value
FROM (SELECT tfloat '[0.1@2001-01-01, 1000.3@2001-01-03, -77.7@2001-01-09 13:17:19.123]' AS tf) t,
  LATERAL timeSplit(t.tf, interval '7 minutes', timestamptz '2001-01-01') s;

/* Errors */
SELECT timeSplit(tbool 't@2001-01-01', '-1 week');

-------------------------------------------------------------------------------
-- valueTimeSplit
-------------------------------------------------------------------------------

SELECT valueTimeSplit(tint '1@2001-01-01', 2, '1 week');
SELECT valueTimeSplit(tint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2, '1 week');
SELECT valueTimeSplit(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2, '1 week');
SELECT valueTimeSplit(tint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2, '1 week');
SELECT valueTimeSplit(tbigint '1@2001-01-01', 2, '1 week');
SELECT valueTimeSplit(tbigint '{1@2001-01-01, 2@2001-01-02, 1@2001-01-03}', 2, '1 week');
SELECT valueTimeSplit(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 2, '1 week');
SELECT valueTimeSplit(tbigint '{[1@2001-01-01, 2@2001-01-02, 1@2001-01-03],[3@2001-01-04, 3@2001-01-05]}', 2, '1 week');
SELECT valueTimeSplit(tfloat '1.5@2001-01-01', 0.5, '1 week');
SELECT valueTimeSplit(tfloat '{1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03}', 0.5, '1 week');
SELECT valueTimeSplit(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5, '1 week');
SELECT valueTimeSplit(tfloat 'Interp=Step;[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5, '1 week');
SELECT valueTimeSplit(tfloat '{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5, '1 week');
SELECT valueTimeSplit(tfloat 'Interp=Step;{[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03],[3.5@2001-01-04, 3.5@2001-01-05]}', 0.5, '1 week');

/* Errors */
SELECT valueTimeSplit(tint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 0, '1 week');
SELECT valueTimeSplit(tbigint '[1@2001-01-01, 2@2001-01-02, 1@2001-01-03]', 0, '1 week');
SELECT valueTimeSplit(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.0, '1 week');
SELECT valueTimeSplit(tfloat '[1.5@2001-01-01, 2.5@2001-01-02, 1.5@2001-01-03]', 0.5, '0 days');

-- Grid arguments named by their dimension
SELECT bins(bigintspan '[5000000000, 5000000010]', vsize := 4, vorigin := 5000000001);
SELECT getBin(15, vsize := 2, vorigin := 1);
SELECT getBin(timestamptz '2001-01-05', duration := '1 week', torigin := '2001-01-01');
SELECT timeBins(tint '[1@2001-01-01, 5@2001-01-05]', duration := '2 days', torigin := '2001-01-01');
SELECT valueSplit(tint '[1@2001-01-01, 5@2001-01-05]', vsize := 2, vorigin := 1);
SELECT valueTimeSplit(tint '[1@2001-01-01, 5@2001-01-05]', vsize := 2, duration := '2 days',
  vorigin := 1, torigin := '2001-01-01');
SELECT timeSplit(tint '[1@2001-01-01, 5@2001-01-05]', duration := '2 days', torigin := '2001-01-01');
SELECT tsample(tint '[1@2001-01-01, 5@2001-01-05]', duration := '2 days', torigin := '2001-01-01');
SELECT tprecision(tint '[1@2001-01-01, 5@2001-01-05]', duration := '2 days', torigin := '2001-01-01');

-- A value reaching the upper border of a grid: the values 1 to 5 end on the
-- border 5 of the value bins of size 2 from 1, and the times on the border
-- 2001-09-03 of the day bins. Under borderInc the bin starting at the border
-- holds it; without, that bin is left out. A value with an exclusive end
-- reaches no border and answers alike
SELECT b, bins(floatspan '[1, 5]', 2, 1, b) FROM (VALUES (true), (false)) t(b);
SELECT b, bins(intspan '[1, 5]', 2, 1, b) FROM (VALUES (true), (false)) t(b);
SELECT b, bins(tstzspan '[2001-09-01, 2001-09-03]', '1 day', '2001-09-01', b)
  FROM (VALUES (true), (false)) t(b);
SELECT b, bins(datespan '[2001-09-01, 2001-09-03]', '1 day', '2001-09-01', b)
  FROM (VALUES (true), (false)) t(b);
SELECT b, bins(floatspanset '{[1, 2], [4, 5]}', 2, 1, b) FROM (VALUES (true), (false)) t(b);
SELECT b, timeBins(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', duration := '1 day', torigin := '2001-09-01', borderInc := b) FROM (VALUES (true), (false)) t(b);
SELECT b, valueBins(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', 2, 1, b) FROM (VALUES (true), (false)) t(b);
SELECT b, valueBoxes(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', 2, 1, b) FROM (VALUES (true), (false)) t(b);
SELECT b, timeBoxes(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', duration := '1 day', torigin := '2001-09-01', borderInc := b) FROM (VALUES (true), (false)) t(b);
SELECT b, valueTimeBoxes(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', 2, '1 day', 1, '2001-09-01', b) FROM (VALUES (true), (false)) t(b);
SELECT b, (valueTiles(tbox 'TBOXFLOAT XT([1, 5],[2001-09-01, 2001-09-03])', 2.0, 1.0, b)).*
  FROM (VALUES (true), (false)) t(b);
SELECT b, (timeTiles(tbox 'TBOXFLOAT XT([1, 5],[2001-09-01, 2001-09-03])', duration := '1 day', torigin := '2001-09-01', borderInc := b)).*
  FROM (VALUES (true), (false)) t(b);
SELECT (timeTiles(tbox 'TBOXFLOAT XT((1, 5),[2001-09-01, 2001-09-02])', '1 day', '2001-09-01')).*;
SELECT (timeTiles(tbox 'TBOXINT XT([1, 5],[2001-09-01, 2001-09-02])', '1 day', '2001-09-01')).*;
SELECT (timeTiles(tbox 'TBOXBIGINT XT([1, 5],[2001-09-01, 2001-09-02])', '1 day', '2001-09-01')).*;
SELECT b, COUNT(*) FROM (VALUES (true), (false)) t(b),
  valueTimeTiles(tbox 'TBOXFLOAT XT([1, 5],[2001-09-01, 2001-09-03])', 2.0, '1 day', 1.0,
    '2001-09-01', b) GROUP BY b ORDER BY b DESC;
SELECT b, (valueSplit(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', 2, 1, b)).* FROM (VALUES (true), (false)) t(b);
SELECT b, (valueSplit(tint '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', 2, 1, b)).* FROM (VALUES (true), (false)) t(b);
SELECT b, (timeSplit(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', duration := '1 day', torigin := '2001-09-01', borderInc := b)).* FROM (VALUES (true), (false)) t(b);
SELECT b, (timeSplit(tint '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', duration := '1 day', torigin := '2001-09-01', borderInc := b)).* FROM (VALUES (true), (false)) t(b);
SELECT b, (timeSplit(tint '{1@2001-09-01, 3@2001-09-02, 5@2001-09-03}', duration := '1 day', torigin := '2001-09-01', borderInc := b)).* FROM (VALUES (true), (false)) t(b);
SELECT b, (timeSplit(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03)', duration := '1 day', torigin := '2001-09-01', borderInc := b)).* FROM (VALUES (true), (false)) t(b);
SELECT b, (timeSplit(tfloat '{[1@2001-09-01, 2@2001-09-02], [3@2001-09-08]}', duration := '1 week', torigin := '2001-09-01', borderInc := b)).* FROM (VALUES (true), (false)) t(b);
SELECT b, (valueTimeSplit(tfloat '[1@2001-09-01, 3@2001-09-02, 5@2001-09-03]', 2, '1 day', 1, '2001-09-01', b)).*
  FROM (VALUES (true), (false)) t(b);

-------------------------------------------------------------------------------
-- The float bins of a span are counted by the nearest whole number of sizes
-- between the bins of its bounds, which lie a whole number of sizes apart up
-- to the rounding of the bins: the values 1 to 2 meet four bins of size 0.3,
-- the last one starting near 1.8 and holding 2
SELECT bins(floatspan '[1, 2]', 0.3);
SELECT bins(floatspanset '{[1, 1.2], [1.9, 2]}', 0.3);
SELECT (valueTiles(tbox 'TBOXFLOAT X([1, 2])', 0.3)).*;
SELECT round(number::numeric, 6) AS bin,
  round(minValue(tnumber)::numeric, 6) AS minvalue,
  round(maxValue(tnumber)::numeric, 6) AS maxvalue
FROM valueSplit(tfloat '[1@2001-01-01, 2@2001-01-02]', 0.3);

-------------------------------------------------------------------------------
-- A tile whose upper bound exceeds the largest double raises an error
SELECT getValueTile(1.7976931348623157e308, 1.7976931348623157e308, 1.7976931348623157e308);

-------------------------------------------------------------------------------

-------------------------------------------------------------------------------
-- Widths of months and of days on the calendar of a time zone. The answers are
-- read as UTC, so that they do not depend on the time zone of the session
SET timezone = 'UTC';
-- The zone decides the month, and the bins of years start in January
SELECT getBin(timestamptz '2026-06-30 22:30:00', '1 month');
SELECT getBin(timestamptz '2026-06-30 22:30:00', '1 month', zone := 'Europe/Brussels');
SELECT getBin(timestamptz '2026-06-30 22:30:00', '3 months', zone := 'Europe/Brussels');
SELECT getBin(timestamptz '2026-06-30 22:30:00', '10 years');
SELECT getBin(date '2026-06-30', '1 month'), getBin(date '2026-06-30', '1 year');
SELECT getBin(date '2026-02-28', '1 month', '2026-01-31');
-- A day of a change of the clock has 23 or 25 hours, 24 hours never do
SELECT z, d, getBin(t, d, zone := z)
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z),
  (VALUES (interval '1 day'), (interval '24 hours'), (interval '1 week')) d(d),
  (VALUES (timestamptz '2026-03-29 10:00:00'), (timestamptz '2026-10-25 10:00:00')) t(t);
-- The day that the zone skipped is in no list
SELECT bins(tstzspan '[2011-12-29 12:00:00, 2011-12-31 12:00:00]', '1 day', zone := 'Pacific/Apia');
SELECT z, bins(tstzspan '[2026-01-15, 2026-04-15]', '1 month', zone := z)
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z);
SELECT z, bins(tstzspanset '{[2026-01-15, 2026-01-16], [2026-03-31 23:00:00, 2026-04-15]}', '1 month', zone := z)
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z);
SELECT bins(datespan '[2026-01-15, 2026-04-15]', '1 month');
SELECT z, timeBins(tint '[1@2026-01-15, 2@2026-04-15]', '1 month', zone := z)
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z);
SELECT z, (timeTiles(tbox 'TBOXINT XT([1,3],[2026-01-15, 2026-03-15])', '1 month', zone := z)).*
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z);
SELECT (valueTimeTiles(tbox 'TBOXINT XT([1,3],[2026-01-15, 2026-02-15])', 2, '1 month', zone := 'Europe/Brussels')).*;
SELECT getTBoxTimeTile('2026-06-30 22:30:00', '1 month', zone := 'Europe/Brussels');
SELECT getValueTimeTile(1.5, '2026-06-30 22:30:00', 2, '1 month', zone := 'Europe/Brussels');
SELECT timeBoxes(tint '[1@2026-01-15, 2@2026-03-15]', '1 month', zone := 'Europe/Brussels');
SELECT valueTimeBoxes(tint '[1@2026-01-15, 2@2026-03-15]', 2, '1 month', zone := 'Europe/Brussels');
SELECT z, time, round(temp, 6) AS temp
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z),
  timeSplit(tfloat '[1@2026-01-15, 60@2026-03-15]', '1 month', zone := z);
SELECT (valueTimeSplit(tint '[1@2026-01-15, 2@2026-02-10, 3@2026-03-15]', 2, '1 month', zone := 'Europe/Brussels')).*;
SELECT tprecision(timestamptz '2026-06-30 22:30:00', '1 month', zone := 'Europe/Brussels');
SELECT tprecision(tstzset '{2026-06-30 21:30:00, 2026-06-30 22:30:00}', '1 month', zone := 'Europe/Brussels');
SELECT tprecision(tstzspan '[2026-06-30 21:30:00, 2026-06-30 22:30:00]', '1 month', zone := 'Europe/Brussels');
SELECT tprecision(tstzspanset '{[2026-06-30 21:30:00, 2026-06-30 22:30:00]}', '1 month', zone := 'Europe/Brussels');
SELECT z, round(tprecision(tint '[1@2026-01-01, 2@2026-02-01, 3@2026-03-01]', '1 month', zone := z), 6) AS tprecision
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z);
SELECT z, round(tsample(tfloat '[0@2026-01-01, 90@2026-04-01]', '1 month', zone := z), 6) AS tsample
FROM (VALUES ('UTC'), ('Europe/Brussels')) z(z);
/* Errors */
SELECT getBin(timestamptz '2026-06-30', '1 month 1 day');
SELECT getBin(timestamptz '2026-06-30', '1 month', zone := 'Europe/Nowhere');
SELECT getBin(timestamptz '2026-06-30', '-1 month');
RESET timezone;

-------------------------------------------------------------------------------
